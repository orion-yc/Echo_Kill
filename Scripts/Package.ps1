param([Parameter(Mandatory)][ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Version)
. "$PSScriptRoot/Environment.ps1"
& "$PSScriptRoot/Build.ps1" -Clean -Version $Version
$source = Join-Path $buildRoot $Version
$file = Join-Path $buildRoot "Echo_Kill-$Version-win64.zip"
Add-Type -AssemblyName System.IO.Compression.FileSystem
$relative=@('Echo_Kill.exe','raylib-LICENSE.txt','Content/SOUND.txt',
    'Content/Steel/Diffuse.jpg','Content/Steel/nor_gl.jpg','Content/Steel/Rough.jpg','Content/Steel/SOURCE.txt',
    'Content/Fonts/SourceHanSansCN-Regular.otf','Content/Fonts/SourceHanSans-OFL.txt','Content/Fonts/FONT.txt',
    'Content/Licenses/LLVM.txt','Content/Licenses/COPYING.MinGW-w64.txt',
    'Content/Licenses/COPYING.MinGW-w64-runtime.txt','Content/Licenses/COPYING.winpthreads.txt',
    '中文操作说明.txt','已知问题.md','资源与构建.md','版本.txt')
foreach($doc in '中文操作说明.txt','已知问题.md','资源与构建.md'){
    Copy-Item -LiteralPath "$root/Docs/$doc" -Destination $source
}
$binary=(Get-FileHash -LiteralPath "$source/Echo_Kill.exe").Hash
@("Echo_Kill / 锈潮作坊：七号泊位","Windows 64 位测试版 $Version","EXE SHA-256: $binary",
    "请完整解压，先阅读中文操作说明。现场验收条件见已知问题。") | Set-Content -LiteralPath "$source/版本.txt" -Encoding utf8
$manifest=foreach($path in $relative) {
    "$((Get-FileHash -LiteralPath "$source/$path").Hash)  $path"
}
$manifest | Set-Content -LiteralPath "$source/SHA256.txt" -Encoding utf8
$relative+='SHA256.txt'
$tmp="$file.$([guid]::NewGuid().ToString('N')).tmp"
$archive=[IO.Compression.ZipFile]::Open($tmp,[IO.Compression.ZipArchiveMode]::Create)
try {
    foreach($path in $relative) {
        [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive,"$source/$path",$path)
    }
} finally { $archive.Dispose() }
$testDir = Get-LocalFolder "Builds/解压 验证/$Version-$([guid]::NewGuid().ToString('N').Substring(0,8))"
[IO.Compression.ZipFile]::ExtractToDirectory($tmp,$testDir)
$exe = Join-Path $testDir 'Echo_Kill.exe'
foreach($path in $relative) {
    if((Get-FileHash -LiteralPath "$testDir/$path").Hash -ne (Get-FileHash -LiteralPath "$source/$path").Hash) {
        throw "Extracted file differs: $path"
    }
}
if (Test-Path -LiteralPath "$testDir/UserData") { throw 'Package contains local data' }
foreach ($attempt in 1,2) {
    $p = Start-Process -FilePath $exe -ArgumentList '--smoke' -WorkingDirectory $localTemp -WindowStyle Hidden -PassThru
    if (!$p.WaitForExit(30000)) { throw "Game still running: $($p.Id)" }
    if ($p.ExitCode) { throw "Start $attempt failed: $($p.ExitCode)" }
}
$log = Get-Content -LiteralPath "$testDir/UserData/Test/boot.log"
if (@($log -match 'exit \| cjk=1 \| capture=1').Count -ne 2) { throw 'Incomplete launch log' }
Write-Host "Verified two launches: $testDir"
foreach($mode in '--save-test','--restore-test','--interface-test'){
    $worker=Start-Process -FilePath $exe -ArgumentList $mode -WorkingDirectory $localTemp -WindowStyle Hidden -PassThru
    if(!$worker.WaitForExit(30000) -or $worker.ExitCode){throw "Extracted package failed: $mode ($($worker.ExitCode))"}
}
& "$PSScriptRoot/TestRoom.ps1" -NoBuild -Extracted (Split-Path -Leaf $testDir)
Move-Item -LiteralPath $tmp -Destination $file -Force
Write-Host "Verified $($relative.Count) files including EXE $binary"
Get-FileHash -LiteralPath $file | Format-List Path,Hash
