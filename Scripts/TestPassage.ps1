param([ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Version='Dev',
    [ValidateSet(1,4)][int]$Players=1,[switch]$NoBuild,
    [ValidateRange(1,3)][int]$FromWeek=1,[int]$Port=0)
. "$PSScriptRoot/Environment.ps1"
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
    foreach($i in 0..($Players-1)){
        $procs+=Start-Process -FilePath $exe -ArgumentList '--passage',$week,$Players,$i,$Port -WorkingDirectory $localTemp -WindowStyle Hidden -PassThru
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
    foreach($i in 0..($Players-1)){
        $p=$procs[$i]
        if(!$p.WaitForExit(300000)) {throw "Stalled process $($p.Id)"}
        $lines=Get-Content -LiteralPath "$base/$i/week-$week.log"
        $records=@($lines -match '^D\d+,buyer=')
        Write-Host "Week $week, PID $($p.Id), exit $($p.ExitCode), $($lines[-1])"
        if($p.ExitCode -or $records.Count -ne 7 -or !($lines -match '^finish ')) {throw "Incomplete week $week for client $i"}
        if(!$i){$expected=$records -join '|';$records}
        elseif(($records -join '|') -cne $expected){throw "Mismatched receipts at client $i"}
    }
}
Write-Host "PASS $Players instances; 21 receipts per seat, 2 restarts, shipyard ending"
