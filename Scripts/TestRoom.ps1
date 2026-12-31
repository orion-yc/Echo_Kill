param([ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Version='Dev',[switch]$NoBuild,[switch]$Relay,
    [ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Extracted)
. "$PSScriptRoot/Environment.ps1"
if (!$NoBuild) { & "$PSScriptRoot/Build.ps1" -Version $Version }
$source=if($Extracted) { Join-Path $buildRoot "解压 验证/$Extracted" } else { Join-Path $buildRoot $Version }
$exe=Join-Path $source 'Echo_Kill.exe'
$port=Get-Random -Minimum 32000 -Maximum 48000
$logDir=Join-Path $source 'UserData/Test'
$begin=[datetime]::UtcNow
$prefix=''
if ($Relay) {
    $prefix='relay-'
    $broker=Start-Process -FilePath $exe -ArgumentList '--relay-test',$port -WorkingDirectory $localTemp -WindowStyle Hidden -PassThru
    for($i=0;$i -lt 100;$i++) {
        if($broker.HasExited) { throw "Relay startup failed $($broker.ExitCode)" }
        if((Test-Path -LiteralPath "$logDir/relay.log") -and (Select-String -LiteralPath "$logDir/relay.log" -SimpleMatch "ready $port")) {break}
        Start-Sleep -Milliseconds 50
    }
} else {
    $invite=Start-Process -FilePath $exe -ArgumentList '--invite-test',($port+1) -WorkingDirectory $localTemp -WindowStyle Hidden -PassThru
    if(!$invite.WaitForExit(15000) -or $invite.ExitCode) {throw "Invite test failed $($invite.ExitCode)"}
    Get-Content -LiteralPath "$logDir/invite.log"
}
$server=Start-Process -FilePath $exe -ArgumentList '--room-test',"${prefix}host",$port -WorkingDirectory $localTemp -WindowStyle Hidden -PassThru
for($i=0;$i -lt 100;$i++) {
    $log=Get-Item -LiteralPath "$logDir/${prefix}host.log" -ErrorAction SilentlyContinue
    if($server.HasExited) { throw "Host exited: $($server.ExitCode)" }
    if($log -and $log.LastWriteTimeUtc -ge $begin -and (Select-String -LiteralPath $log.FullName -SimpleMatch "connecting $port")) { break }
    Start-Sleep -Milliseconds 50
}
$client=Start-Process -FilePath $exe -ArgumentList '--room-test',"${prefix}peer",$port -WorkingDirectory $localTemp -WindowStyle Hidden -PassThru
foreach($proc in @($client,$server)){
    if (!$proc.WaitForExit(24000)) { throw "Process $($proc.Id) is still active" }
    Write-Output "PID $($proc.Id) exited $($proc.ExitCode)"
}
Get-Content -LiteralPath "$logDir/${prefix}host.log","$logDir/${prefix}peer.log"
if($Relay){
    if(!$broker.WaitForExit(14000) -or $broker.ExitCode) {throw "Relay failed $($broker.ExitCode)"}
    Get-Content -LiteralPath "$logDir/relay.log"
}
if($server.ExitCode -or $client.ExitCode) { throw 'Two-process test failed' }
