param([ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Version='Dev',[switch]$NoBuild)
. "$PSScriptRoot/Environment.ps1"
if(!$NoBuild){& "$PSScriptRoot/Build.ps1" -Version $Version}
$app=Join-Path $buildRoot "$Version/Echo_Kill.exe"
$data=Get-LocalFolder "Builds/$Version/UserData/Test"
$port=Get-Random -Minimum 32400 -Maximum 47000
function Start-Broker {
    $started=[datetime]::UtcNow
    $p=Start-Process -FilePath $app -ArgumentList '--relay-test',$port -WorkingDirectory $localTemp -WindowStyle Hidden -PassThru
    for($i=0;$i -lt 120;$i++){
        if($p.HasExited){throw "Loopback broker failed: $($p.ExitCode)"}
        $file=Get-Item -LiteralPath "$data/relay.log" -ErrorAction SilentlyContinue
        if($file -and $file.LastWriteTimeUtc -ge $started -and
           (Select-String -LiteralPath $file.FullName -SimpleMatch "ready $port")){return $p}
        Start-Sleep -Milliseconds 50
    }
    throw 'Loopback broker did not become ready'
}
$first=Start-Broker
$test=Start-Process -FilePath $app -ArgumentList '--relay-recovery-test',$port -WorkingDirectory $localTemp -WindowStyle Hidden -PassThru
if(!$first.WaitForExit(20000) -or $first.ExitCode){throw 'First broker did not close normally'}
Copy-Item -LiteralPath "$data/relay.log" -Destination "$data/relay-before.log"
Start-Sleep -Milliseconds 1250
if(!$test.HasExited){$second=Start-Broker}
if(!$test.WaitForExit(20000)){throw "Recovery client stalled: $($test.Id)"}
Get-Content -LiteralPath "$data/relay-recovery.log"
if($test.ExitCode){throw "Broker recovery failed: $($test.ExitCode)"}
if(!$second -or !$second.WaitForExit(10000) -or $second.ExitCode){throw 'Second broker did not close normally'}
Copy-Item -LiteralPath "$data/relay.log" -Destination "$data/relay-after.log"
foreach($phase in 'before','after'){
    $pairs=@(Select-String -LiteralPath "$data/relay-$phase.log" -Pattern '^connected$')
    if($pairs.Count -ne 2){throw "Expected two TCP pairs $phase recovery"}
}
Write-Host "Two successive loopback brokers port=$port PIDs $($first.Id), $($second.Id) PASS"
# Reserve a local port without listening; never connect to a real user's room.
$unused=[Net.Sockets.Socket]::new([Net.Sockets.AddressFamily]::InterNetwork,[Net.Sockets.SocketType]::Stream,[Net.Sockets.ProtocolType]::Tcp)
try{
    $unused.ExclusiveAddressUse=$true
    $unused.Bind([Net.IPEndPoint]::new([Net.IPAddress]::Loopback,0))
    $probe=Start-Process -FilePath $app -ArgumentList '--refusal-ui-test',$unused.LocalEndPoint.Port -WorkingDirectory $localTemp -WindowStyle Hidden -PassThru
    if(!$probe.WaitForExit(24000) -or $probe.ExitCode){throw "Local order recovery failed: $($probe.ExitCode)"}
    Get-Content -LiteralPath "$data/RefusalUI/boot.log" -Tail 5
}finally{$unused.Dispose()}
