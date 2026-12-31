param([ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Version='Dev', [switch]$Clean)
. "$PSScriptRoot/Environment.ps1"
if (!(Test-Path -LiteralPath $compiler)) { throw 'Run Scripts/Setup.ps1 first.' }
$outputDir = Get-LocalFolder "Builds/$Version"
$objDir = Get-LocalFolder 'Cache/obj'
$sources = @(Get-ChildItem -LiteralPath "$root/Game" -File -Filter '*.cpp' | Sort-Object Name)
$deps = @(Get-ChildItem -LiteralPath "$root/Game" -File -Filter '*.hpp') + (Get-Item -LiteralPath $PSCommandPath)
$fontList = Join-Path $objDir 'glyphs.inc'
$charset = [Collections.Generic.SortedSet[char]]::new()
foreach ($file in $sources + $deps) {
    foreach ($char in [regex]::Matches([IO.File]::ReadAllText($file.FullName), '[^\x00-\x7f]')) {
        [void]$charset.Add($char.Value[0])
    }
}
$literal = '"' + ($charset -join '') + '"'
if (!(Test-Path -LiteralPath $fontList) -or [IO.File]::ReadAllText($fontList) -cne $literal) {
    [IO.File]::WriteAllText($fontList,$literal)
}
$objects = @()
$running = [Collections.Generic.Queue[object]]::new()
function Finish-One {
    $p=$running.Dequeue()
    $p.WaitForExit()
    $err=$p.ExitCode
    $p.Dispose()
    if($err) {throw "Compile failed ($err)"}
}
foreach ($unit in $sources) {
    $obj = Join-Path $objDir ($unit.BaseName + '.o')
    $objects += $obj
    $prev = Get-Item -LiteralPath $obj -ErrorAction SilentlyContinue
    $depFile="$obj.d"
    $changed=$Clean -or !$prev -or !(Test-Path -LiteralPath $depFile)
    if (!$changed) {
        $paths=[IO.File]::ReadAllText($depFile) -replace '\\\r?\n',' ' -replace '\\ ',' '
        $tracked=@($unit,(Get-Item -LiteralPath $PSCommandPath))
        $tracked+=@($deps | Where-Object { $paths.Contains($_.Name) })
        if ($paths.Contains('glyphs.inc')) {$tracked+=Get-Item -LiteralPath $fontList}
        $changed=[bool]($tracked | Where-Object LastWriteTimeUtc -gt $prev.LastWriteTimeUtc)
    }
    if ($changed) {
        Write-Host "Compiling $($unit.Name)"
        $flags=@('-std=c++20','-O2','-Wall','-Wextra','-Wpedantic','-Werror=return-type',
            '-Wno-missing-field-initializers','-DNOMINMAX','-DWIN32_LEAN_AND_MEAN',
            '-MMD','-MF',$depFile,'-I',"$engineRoot/include",'-I',$objDir,'-c',$unit.FullName,'-o',$obj)
        if ($PSVersionTable.PSVersion.Major -lt 7) {
            & $compiler @flags
            if ($LASTEXITCODE) {throw "Compile failed: $unit"}
        } else {
            if($running.Count -ge 4) {Finish-One}
            $info=[Diagnostics.ProcessStartInfo]::new($compiler)
            $info.UseShellExecute=$false
            $info.CreateNoWindow=$true
            $info.WindowStyle='Hidden'
            foreach($flag in $flags){$info.ArgumentList.Add($flag)}
            $running.Enqueue([Diagnostics.Process]::Start($info))
        }
    }
}
while($running.Count) {Finish-One}
$exe = Join-Path $outputDir 'Echo_Kill.exe'
& $compiler -static -mwindows '-Wl,--no-insert-timestamp' @objects "$engineRoot/lib/libraylib.a" -lopengl32 -lgdi32 -lwinmm -lws2_32 -limm32 -o $exe
if ($LASTEXITCODE) { throw 'Link failed' }
Copy-Item -LiteralPath "$engineRoot/LICENSE" -Destination "$outputDir/raylib-LICENSE.txt"
$materialDir=Get-LocalFolder "Builds/$Version/Content/Steel"
$notices=Get-LocalFolder "Builds/$Version/Content/Licenses"
Copy-Item -LiteralPath "$toolRoot/LICENSE.TXT" -Destination "$notices/LLVM.txt"
foreach($lib in 'MinGW-w64','MinGW-w64-runtime','winpthreads') {
    Copy-Item -LiteralPath "$toolRoot/x86_64-w64-mingw32/share/mingw32/COPYING.$lib.txt" -Destination $notices
}
Copy-Item -LiteralPath "$root/Assets/SOUND.txt" -Destination "$outputDir/Content"
$fontDir=Get-LocalFolder "Builds/$Version/Content/Fonts"
foreach($line in Get-Content -LiteralPath "$root/Assets/FONT.txt" -Encoding UTF8) {
    if($line -match '^(SourceHanSans[A-Za-z0-9.-]+) ([A-F0-9]{64})$') {
        $inputFile="$root/Assets/$($Matches[1])"
        if((Get-FileHash -LiteralPath $inputFile).Hash -ne $Matches[2]) {throw 'Font or license changed'}
        Copy-Item -LiteralPath $inputFile -Destination $fontDir
    }
}
Copy-Item -LiteralPath "$root/Assets/FONT.txt" -Destination $fontDir
foreach($item in 'Diffuse.jpg','nor_gl.jpg','Rough.jpg') {
    $hash=(Get-FileHash -LiteralPath "$root/Assets/Steel/$item").Hash
    $expected='^'+[regex]::Escape($item)+'\s+'+$hash+'$'
    if(!(Select-String -LiteralPath "$root/Assets/Steel/SOURCE.txt" -Pattern $expected)){throw "Steel texture changed: $item"}
    Copy-Item -LiteralPath "$root/Assets/Steel/$item" -Destination $materialDir
}
Copy-Item -LiteralPath "$root/Assets/Steel/SOURCE.txt" -Destination $materialDir
Write-Host "Built $exe"
