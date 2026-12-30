param([ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Version='Dev', [switch]$NoBuild)
. "$PSScriptRoot/Environment.ps1"
if (!$NoBuild) { & "$PSScriptRoot/Build.ps1" -Version $Version }
$exe = Join-Path $buildRoot "$Version/Echo_Kill.exe"
$base = Split-Path -Parent $exe
$when = [datetime]::UtcNow
$test = Start-Process -FilePath $exe -ArgumentList '--smoke' -WorkingDirectory $localTemp -WindowStyle Hidden -PassThru
if (!$test.WaitForExit(30000)) { throw "Game still running, process $($test.Id)" }
if ($test.ExitCode) { throw "Smoke test failed with exit code $($test.ExitCode)" }
$shot = Get-Item -LiteralPath "$base/UserData/Test/view.png"
if ($shot.LastWriteTimeUtc -lt $when) { throw 'Screenshot missing or stale' }
Get-Content -LiteralPath "$base/UserData/Test/boot.log" -Tail 2
Write-Host "PASS: $($shot.FullName)"
