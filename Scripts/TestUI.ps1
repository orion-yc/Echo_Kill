param([ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Version='Dev',[switch]$NoBuild)
. "$PSScriptRoot/Environment.ps1"
if (!$NoBuild) { & "$PSScriptRoot/Build.ps1" -Version $Version }
$exe=Join-Path $buildRoot "$Version/Echo_Kill.exe"
$worker=Start-Process -FilePath $exe -ArgumentList '--interface-test' -WorkingDirectory $localTemp -WindowStyle Hidden -PassThru
if(!$worker.WaitForExit(24000)) {throw "UI test stalled: $($worker.Id)"}
Get-Content -LiteralPath "$buildRoot/$Version/UserData/Test/Interface/boot.log" -Tail 25
if($worker.ExitCode) {throw "UI test failed: $($worker.ExitCode)"}
$title=Start-Process -FilePath $exe -ArgumentList '--menu-test' -WorkingDirectory $localTemp -WindowStyle Hidden -PassThru
if(!$title.WaitForExit(24000)) {throw "Title test stalled: $($title.Id)"}
Get-Content -LiteralPath "$buildRoot/$Version/UserData/Test/Title/boot.log" -Tail 18
if($title.ExitCode) {throw "Title test failed: $($title.ExitCode)"}
