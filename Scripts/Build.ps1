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
foreach ($unit in $sources) {
    $obj = Join-Path $objDir ($unit.BaseName + '.o')
    $objects += $obj
    $prev = Get-Item -LiteralPath $obj -ErrorAction SilentlyContinue
    if ($Clean -or !$prev -or (($deps + $unit) | Where-Object LastWriteTimeUtc -gt $prev.LastWriteTimeUtc) -or
        ($unit.Name -eq 'main.cpp' -and (Get-Item -LiteralPath $fontList).LastWriteTimeUtc -gt $prev.LastWriteTimeUtc)) {
        Write-Host "Compiling $($unit.Name)"
        & $compiler -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror=return-type -Wno-missing-field-initializers -DNOMINMAX -DWIN32_LEAN_AND_MEAN -I "$engineRoot/include" -I $objDir -c $unit.FullName -o $obj
        if ($LASTEXITCODE) { throw "Compile failed: $unit" }
    }
}
$exe = Join-Path $outputDir 'Echo_Kill.exe'
& $compiler -static -mwindows '-Wl,--no-insert-timestamp' @objects "$engineRoot/lib/libraylib.a" -lopengl32 -lgdi32 -lwinmm -lws2_32 -o $exe
if ($LASTEXITCODE) { throw 'Link failed' }
Copy-Item -LiteralPath "$engineRoot/LICENSE" -Destination "$outputDir/raylib-LICENSE.txt"
Write-Host "Built $exe"
