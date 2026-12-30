param([ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Version='Dev',[switch]$NoBuild)
. "$PSScriptRoot/Environment.ps1"
if (!$NoBuild) { & "$PSScriptRoot/Build.ps1" -Version $Version }
$exe=Join-Path $buildRoot "$Version/Echo_Kill.exe"
$port=Get-Random -Minimum 32000 -Maximum 48000
$logDir=Join-Path $buildRoot "$Version/UserData/Test"
$begin=[datetime]::UtcNow
$server=Start-Process -FilePath $exe -ArgumentList '--room-test','host',$port -WorkingDirectory $localTemp -WindowStyle Hidden -PassThru
for($i=0;$i -lt 100;$i++) {
    $log=Get-Item -LiteralPath "$logDir/host.log" -ErrorAction SilentlyContinue
    if($server.HasExited) { throw "Host exited: $($server.ExitCode)" }
    if($log -and $log.LastWriteTimeUtc -ge $begin -and (Select-String -LiteralPath $log.FullName -SimpleMatch "connecting $port")) { break }
    Start-Sleep -Milliseconds 50
}
$client=Start-Process -FilePath $exe -ArgumentList '--room-test','peer',$port -WorkingDirectory $localTemp -WindowStyle Hidden -PassThru
foreach($proc in @($client,$server)){
    if (!$proc.WaitForExit(24000)) { throw "Process $($proc.Id) is still active" }
    Write-Output "PID $($proc.Id) exited $($proc.ExitCode)"
}
Get-Content -LiteralPath "$logDir/host.log","$logDir/peer.log"
if($server.ExitCode -or $client.ExitCode) { throw 'Two-process test failed' }
