param([Parameter(Mandatory)][ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Version)
. "$PSScriptRoot/Environment.ps1"
& "$PSScriptRoot/Build.ps1" -Clean -Version $Version
$source = Join-Path $buildRoot $Version
$file = Join-Path $buildRoot "Echo_Kill-$Version-win64.zip"
$contents = @("$source/Echo_Kill.exe", "$source/raylib-LICENSE.txt")
if ($Version -eq 'M1') { $contents += "$root/Docs/双人试航.txt" }
if (Test-Path -LiteralPath "$source/Content") { $contents += "$source/Content" }
Compress-Archive -LiteralPath $contents -DestinationPath $file -Force

Add-Type -AssemblyName System.IO.Compression.FileSystem
$testDir = Get-LocalFolder "Builds/解压 验证/$Version-$([guid]::NewGuid().ToString('N').Substring(0,8))"
[IO.Compression.ZipFile]::ExtractToDirectory($file,$testDir)
$exe = Join-Path $testDir 'Echo_Kill.exe'
if ((Get-FileHash -LiteralPath $exe).Hash -ne (Get-FileHash -LiteralPath $contents[0]).Hash) {
    throw 'Packaged executable differs from original'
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
Get-FileHash -LiteralPath $file | Format-List Path,Hash
