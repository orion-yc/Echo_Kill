param([ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Version='Dev',[switch]$NoBuild)
. "$PSScriptRoot/Environment.ps1"
if (!$NoBuild) { & "$PSScriptRoot/Build.ps1" -Version $Version }
$exe=Join-Path $buildRoot "$Version/Echo_Kill.exe"
$worker=Start-Process -FilePath $exe -ArgumentList '--audio-test' -WorkingDirectory $localTemp -WindowStyle Hidden -PassThru
if(!$worker.WaitForExit(15000)) {throw "Audio test stalled: $($worker.Id)"}
Get-Content -LiteralPath "$buildRoot/$Version/UserData/Test/audio.log"
if($worker.ExitCode) {throw "Audio test failed: $($worker.ExitCode)"}
