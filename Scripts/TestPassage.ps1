param([ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Version='Dev',
    [ValidateSet(1,2,3,4)][int]$Players=1,[switch]$NoBuild,
    [ValidateSet('Harbor','Shipyard','TakeWitness','LeaveWitness')][string]$Ending='Shipyard',
    [ValidateRange(1,3)][int]$FromWeek=1,[int]$Port=0)
. "$PSScriptRoot/Environment.ps1"
$plan=@{Harbor=1;Shipyard=2;TakeWitness=3;LeaveWitness=4}[$Ending]
$route=[Math]::Min(3,$plan)
$witness=[int]($plan -eq 3)
if (!$NoBuild) { & "$PSScriptRoot/Build.ps1" -Version $Version }
$exe=Join-Path $buildRoot "$Version/Echo_Kill.exe"
if(!$Port) { $Port=Get-Random -Minimum 32400 -Maximum 47000 }
if($Port -lt 32000 -or $Port -gt 48000){throw 'Invalid port'}
$base=Join-Path $buildRoot "$Version/UserData/Test/Passage-$Players-$Port"
if($FromWeek -eq 1 -and (Test-Path -LiteralPath $base)){throw 'New campaign requires an unused directory'}
if($FromWeek -gt 1 -and !(Test-Path -LiteralPath "$base/0/campaign.ek")){throw 'Missing previous week'}
Write-Host "Campaign: $base"
foreach($week in $FromWeek..3){
    $procs=@()
    $when=[datetime]::UtcNow
    if($Players -eq 2) {
        $brokerLog="$base/relay-week-$week.log"
        $broker=Start-Process -FilePath $exe -ArgumentList '--relay-passage',$Port,$week -WorkingDirectory $localTemp -WindowStyle Hidden -PassThru
        for($n=0;$n -lt 150;$n++) {
            if($broker.HasExited){throw "Campaign relay exited $($broker.ExitCode)"}
            $entry=Get-Item -LiteralPath $brokerLog -ErrorAction SilentlyContinue
            if($entry -and $entry.LastWriteTimeUtc -ge $when -and (Select-String -LiteralPath $brokerLog -SimpleMatch "ready $Port")){break}
            Start-Sleep -Milliseconds 50
        }
        if($n -eq 150){throw 'Campaign broker not ready'}
    }
    foreach($i in 0..($Players-1)){
        $procs+=Start-Process -FilePath $exe -ArgumentList '--passage',$week,$Players,$i,$Port,$plan -WorkingDirectory $localTemp -WindowStyle Hidden -PassThru
        if(!$i -and $Players -gt 1) {
            $hostLog="$base/0/week-$week.log"
            for($n=0;$n -lt 200;$n++) {
                if($procs[0].HasExited) {throw "Host failed before listening: $($procs[0].ExitCode)"}
                $log=Get-Item -LiteralPath $hostLog -ErrorAction SilentlyContinue
                if($log -and $log.LastWriteTimeUtc -ge $when -and (Select-String -LiteralPath $log.FullName -SimpleMatch "listening $Port")) {break}
                Start-Sleep -Milliseconds 60
            }
        }
    }
    $expected=''
    $seats=@()
    foreach($i in 0..($Players-1)){
        $p=$procs[$i]
        if(!$p.WaitForExit(300000)) {throw "Stalled process $($p.Id)"}
        $lines=Get-Content -LiteralPath "$base/$i/week-$week.log"
        $records=@($lines -match '^D\d+,buyer=')
        Write-Host "Week $week, PID $($p.Id), exit $($p.ExitCode), $($lines[-1])"
        if($p.ExitCode -or $records.Count -ne 7 -or !($lines -match '^finish ')) {throw "Incomplete week $week for client $i"}
        $seat=$lines -match '^ready seat='
        if(@($seat).Count -ne 1 -or $seat[0] -notmatch '^ready seat=(\d) '){ throw "Missing seat for client $i" }
        $seats+=[int]$Matches[1]
        if($Players -eq 3){
            if($i){
                $binding=if($i -eq 1){'book'}else{'chart'}
                if($lines -cnotcontains "loaded SPACE=$binding week=$week"){throw "Missing $binding setting on restart"}
                if($week -eq 1 -and ($lines -cnotcontains 'ready withdrawn, ledger still open PASS' -or
                   !(Test-Path -LiteralPath "$base/$i/binding.png"))){throw "Missing withdrawal for $binding"}
            }elseif($week -eq 1 -and $lines -cnotcontains 'host saw two ready withdrawals PASS'){
                throw 'Host missed withdrawal'
            }
        }
        $diary=Import-Csv -LiteralPath "$base/$i/Voyages/week-$week.csv"
        if($week -eq 2 -and $Players -gt 1){
            $end=@($diary | Where-Object event -eq 'rush_end')
            if($end.Count -ne 1 -or [int]$end[0].finish_votes -ne ((1 -shl $Players)-1) -or
               [double]$end[0].remaining_s -le 0 -or $end[0].recovered -ne '1'){
                throw "Missing unanimous early delivery: player $i"
            }
        }
        $nights=@($diary | Where-Object event -eq 'close')
        if($nights.Count -ne 7){throw "Missing in-game receipts at $i week $week"}
        for($night=0;$night -lt 7;$night++){
            $entry=$nights[$night]
            $line="D$($entry.day),buyer=$($entry.buyer),paid=$($entry.paid),cash=$($entry.cash),parts=$($entry.parts),stock=$($entry.common),refined=$($entry.refined),wall=$($entry.wall),heat=$($entry.heat)"
            if($line -cne $records[$night] -or [double]$entry.day_s -le 0 -or
               [int]$entry.seat -ne 1+$seats[-1]){throw "Journal disagrees: $i week $week $line"}
        }
        if($week -eq 3){
            $final=@($diary | Where-Object event -eq 'ending')
            if($final.Count -ne 1 -or $final[0].day -ne '21' -or $final[0].stage -ne '3' -or
               $final[0].ending -ne [string]$route -or
               !($lines -match "^finish route=$route stage=3 mask=\d+ witness=$witness ")){
                throw "Wrong final record: $Ending, client $i"
            }
            if(!$i){
                $actions=@($lines -match '^station ')
                $second=if($plan -eq 4){'F'}else{'E'}
                if($actions.Count -ne 3 -or $actions[0] -notmatch '^station 1 key=E ' -or
                   $actions[1] -notmatch "^station 2 key=$second " -or $actions[2] -notmatch '^station 3 key=E '){
                    throw "Missing station actions: $Ending"
                }
                $actions
            }
        }
        if($Players -eq 2 -and $week -eq 2) {
            if($i){
                # After the seventh receipt the host closes the room and exits.
                # Before that receipt exactly one interruption is expected.
                $lastClose=[Array]::IndexOf($diary,$nights[-1])
                $links=@($diary[0..$lastClose] | Where-Object {$_.event -in 'disconnect','rejoin'})
                if($links.Count -ne 2 -or $links[0].event -ne 'disconnect' -or $links[1].event -ne 'rejoin'){
                    throw 'Unexpected interruption before the final weekly receipt'
                }
                $gap,$back=$links
                if($gap.day -ne '8' -or $back.day -ne '8' -or $back.mode -ne 'relay' -or
                   $back.helm -ne '2' -or $gap.helm -ne '2' -or $back.seat -ne $gap.seat -or
                   $back.task_cash -ne $gap.task_cash -or $back.task_wall -ne $gap.task_wall -or
                   [double]$back.press_s -lt [double]$gap.press_s -or $back.active_s -ne $gap.active_s){
                    throw 'Journal did not preserve the at-sea relay reconnect'
                }
            }
            if(!($lines -match '^TCP gap ') -or !($lines -match '^restored by U ') -or
               !($lines -match '^D8 delay=1 press=48 crane=52 sea=1 recovered=1')){
                throw "Missing two-player relay evidence at client $i"
            }
            $lines -match '^restored by U '
        }
        if(!$i){$expected=$records -join '|';$records}
        elseif(($records -join '|') -cne $expected){throw "Mismatched receipts at client $i"}
    }
    if(($seats | Sort-Object) -join ',' -cne ((0..($Players-1)) -join ',')){throw 'Seat set differs'}
    if($Players -eq 2){
        if(!$broker.WaitForExit(8000) -or $broker.ExitCode){throw "Campaign broker failed: $($broker.ExitCode)"}
        $pairs=@(Select-String -LiteralPath $brokerLog -Pattern '^connected$').Count
        if($pairs -ne (1+[int]($week -eq 2))){throw "Unexpected number of relay connections: $pairs"}
    }
}
if($FromWeek -eq 1){
    if($Players -eq 3){Write-Host 'PASS three-player book/chart remap, ready withdrawals and restart'}
    Write-Host "VerifiedEnding $Ending Passage-$Players-$Port"
    Write-Host "PASS $Players instances; 21 receipts per seat, 2 restarts, $Ending ending; in-game journals verified"
}else{
    Write-Host "PASS $Players instances; weeks $FromWeek to 3 only, $Ending ending"
}
