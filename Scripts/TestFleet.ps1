param([ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Version='Dev',[switch]$NoBuild)
. "$PSScriptRoot/Environment.ps1"
if (!$NoBuild) { & "$PSScriptRoot/Build.ps1" -Version $Version }
$exe=Join-Path $buildRoot "$Version/Echo_Kill.exe"
$logDir=Join-Path $buildRoot "$Version/UserData/Test"
foreach($count in 2,3,4) {
    $port=Get-Random -Minimum 32400 -Maximum 47000
    $members=@()
    $start=[datetime]::UtcNow
    foreach($slot in 0..($count-1)){
        $members+=Start-Process -FilePath $exe -ArgumentList '--fleet',$count,$slot,$port -WorkingDirectory $localTemp -PassThru -WindowStyle Hidden
        if($slot -eq 0) {
            for($n=0;$n -lt 100;$n++){
                if ($members[0].HasExited) {throw "Host exit code $($members[0].ExitCode)"}
                $log=Get-Item -LiteralPath "$logDir/fleet-$count-0.log" -ErrorAction SilentlyContinue
                if($log -and $log.LastWriteTimeUtc -ge $start -and (Select-String -LiteralPath $log.FullName -SimpleMatch "listening $port")) {break}
                Start-Sleep -Milliseconds 50
            }
        }
    }
    $seats=@()
    foreach($slot in 0..($count-1)){
        $process=$members[$slot]
        if(!$process.WaitForExit(24000)) {throw "Still running: $($process.Id)"}
        $log=Get-Content -LiteralPath "$logDir/fleet-$count-$slot.log" -Raw
        Write-Output "PID $($process.Id) / $count players / port $port / $log"
        if($process.ExitCode -ne 0 -or $log -notmatch 'seat (\d) day 2 .+ PASS') {
            throw "Failed: $($process.ExitCode) at $slot"
        }
        $seats+=[int]$Matches[1]
        if($count -eq 3 -and ($log -notmatch 'D2 2/1/1 restored' -or
            $log -notmatch 'D3 seat=\d cash=22 parts=5 stock=0 wall=6 press=2 PASS')){
            throw "Missing three-player receipts at slot $slot"
        }
    }
    if(@($seats|Sort-Object -Unique).Count -ne $count) {throw 'Duplicate seat'}
}
