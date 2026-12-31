param([Parameter(Mandatory)][ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Version,
    [Parameter(Mandatory)][ValidatePattern('^[0-9]{8}-[0-9]{6}$')][string]$Run,
    [ValidatePattern('^[0-9]{8}-[0-9]{6}$')][string]$PerformanceRun,
    [ValidatePattern('^SourceCheck-[a-f0-9]{8}$')][string]$SourceCheck,
    [switch]$AutomatedOnly,
    [Parameter(Mandatory)][ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Extracted)
. "$PSScriptRoot/Environment.ps1"
$stage=Join-Path $buildRoot $Version
$external=Join-Path $buildRoot "解压 验证/$Extracted"
$reg=Join-Path $stage "UserData/Test/regression-$Run.txt"
$files=[ordered]@{}
function Evidence([string]$name,[string]$path){
    $item=Get-Item -LiteralPath $path
    if($item.PSIsContainer -or !$item.Length -or $item.Attributes -band [IO.FileAttributes]::ReparsePoint){
        throw "Invalid evidence: $path"
    }
    $files.Add($name,$item.FullName)
}
function Assert-RestoredReceipt($saved,$restored,[string]$session){
    if($saved.event -cne 'close' -or $restored.event -cne 'resume'){
        throw "Missing close or resume in $session"
    }
    foreach($field in 'day','seat','buyer','paid','cash','parts','common','refined','wall','heat'){
        if($saved.$field -notmatch '^-?\d+$' -or $saved.$field -cne $restored.$field){
            throw "Reopened receipt differs in ${session}: $field"
        }
    }
}
$exe=(Get-FileHash -LiteralPath "$stage/Echo_Kill.exe").Hash
$log=[IO.File]::ReadAllText($reg)
if(!$log.StartsWith("SHA256 $exe") -or (!$PerformanceRun -and !$log.Contains('PASS TestPerformance')) -or
    !$log.Contains('PASS 210 daily records across 10 participants')){throw 'Incomplete candidate regression'}
$appZip=Join-Path $buildRoot "Echo_Kill-$Version-win64.zip"
$appHash=(Get-FileHash -LiteralPath $appZip).Hash
$app=[IO.Compression.ZipFile]::OpenRead($appZip)
try {
    $names=@($app.Entries.FullName)
    if($names.Count -ne 19 -or $names -match '^UserData/' -or $names -notcontains 'Echo_Kill.exe'){
        throw 'Unexpected package contents'
    }
    foreach($entry in $app.Entries){
        if($entry.FullName -match '[:\\]|^/|\.\.'){throw 'Invalid member'}
        $stream=$entry.Open()
        try { $sum=(Get-FileHash -InputStream $stream).Hash } finally {$stream.Dispose()}
        foreach($location in $stage,$external){
            if((Get-FileHash -LiteralPath "$location/$($entry.FullName)").Hash -cne $sum) {
                throw "Different file in package: $($entry.FullName)"
            }
        }
    }
} finally { $app.Dispose() }
Evidence 'regression.txt' $reg
Evidence 'game-SHA256.txt' "$stage/SHA256.txt"
if($SourceCheck){
    $proof=Join-Path $buildRoot $SourceCheck
    $verified=Get-Content -LiteralPath "$proof/verify.log"
    if($verified -cnotcontains "rebuild=$exe" -or $verified -cnotcontains "original=$exe" -or
       (Get-FileHash -LiteralPath "$proof/Source/Builds/Verify/Echo_Kill.exe").Hash -cne $exe){
        throw 'Independent build does not match this release'
    }
    foreach($entry in 'verify.log','setup.log','build.log','test.log'){
        Evidence "Rebuild/$entry" "$proof/$entry"
    }
}
$test="$stage/UserData/Test"
if($log.Contains('D5 pause, C restored D4 cash=47 PASS')){
    foreach($file in 'boot.log','new.png','host.png','campaign.ek'){
        Evidence "Test/Title/$file" "$test/Title/$file"
    }
}
if($log.Contains('D14 reload -> D15 debt -3 -> D8 cash=81 PASS')){
    foreach($file in 'debt-loss.png','rush-loss.png','Cycle/Credit/campaign.ek','Cycle/Credit/Rush/campaign.ek'){
        Evidence "Test/$file" "$test/$file"
    }
}
if($log.Contains('D4 sale -> 70041, return -> 70013')){
    foreach($name in 'returned','sold','backlink','forward','counter','resume','review'){
        Evidence "Test/Interface/$name.png" "$test/Interface/$name.png"
    }
}
if(Test-Path -LiteralPath "$test/desk-player.png") {
    foreach($name in 'desk-open','desk-closed','desk-unknown','desk-player') {
        Evidence "Test/$name.png" "$test/$name.png"
    }
}
if($log.Contains('BEGIN TestRelayRecovery')){
    if(!$log.Contains('PASS TestRelayRecovery') -or !$log.Contains('resumed and sold to buyer 2')){
        throw 'Missing relay recovery or refusal evidence'
    }
    foreach($name in 'relay-before.log','relay-after.log','relay-recovery.log','RefusalUI/boot.log','RefusalUI/campaign.ek'){
        Evidence "Test/$name" "$test/$name"
    }
}
if($log.Contains('early delivery: withdrawal, rescue, unanimous 4/4')){
    foreach($name in 'rush-vote.png','rush-early.png'){
        Evidence "Test/$name" "$test/$name"
    }
}
if($log.Contains('D4 closed rescue lane')){
    foreach($name in 'lane-open.png','lane-closed.png'){
        Evidence "Test/$name" "$test/$name"
    }
}
$saveProbe=[regex]::Match($log,'(?m)^SaveUI-\d+(?=\r?$)').Value
if($saveProbe){
    if(!$log.Contains('continued route=3 stage=1 cash=') -or !$log.Contains('F8 pending=0 paused=1')){
        throw 'Missing final mission save recovery proof'
    }
    foreach($name in 'boot.log','storage.log','blocked.png','saved.png','campaign.ek'){
        Evidence "Test/$saveProbe/$name" "$test/$saveProbe/$name"
    }
}
foreach($file in 'boot.log','resume.log','recovery.log','audio.log','harbor.wav','invite.log',
        'host.log','peer.log','relay.log','relay-host.log','relay-peer.log','Preferences/check.log',
        'Interface/boot.log','Interface/keys.png','Interface/ui-16.png','Interface/ui-21.png','Interface/ui-23.png',
        'title.png','view.png','chart.png','history.png','chart-reopened.png','chart-closed.png',
        'Interface/ui-24.png','Interface/ui-29.png','orders.png','orders-return.png','orders-inspection.png','orders-short.png',
        'trip-01.png','trip-05.png','crew-front.png','crew-back.png','crew-stride.png','crew-step.png',
        'crew-tools.png','dock-before.png','dock-after.png','day-counter.png','storm-return.png',
        'blackout.png','inspection.png','rescue.png','battery-handoff.png','battery-parallel.png',
        'wreck.png','rig-attached.png','rig-paused.png','rig-arrived.png','rig-winch.png',
        'ending-1.png','ending-2.png','ending-3.png','ending-4.png'){
    Evidence "Test/$file" "$test/$file"
}
foreach($n in 2,3,4){
    foreach($i in 0..($n-1)){
        $name="fleet-$n-$i.log"
        Evidence "Test/$name" "$test/$name"
    }
}
foreach($origin in 0..2) {
    $parent="Branches/source-$origin"
    Evidence "Test/$parent/campaign.ek" "$test/$parent/campaign.ek"
    foreach($choice in 0..2){
        Evidence "Test/$parent/choice-$choice/campaign.ek" "$test/$parent/choice-$choice/campaign.ek"
    }
}
foreach($sample in 'Inquiries/1','Inquiries/2','Inquiries/3','Inquiries/4','Inquiries/Reopened',
        'Votes/0','Votes/1','Votes/2','Votes/ending-1','Votes/ending-2','Votes/ending-3','Votes/ending-4','Incident'){
    Evidence "Test/$sample/campaign.ek" "$test/$sample/campaign.ek"
}
Evidence 'Test/Votes/0/week-3/campaign.ek' "$test/Votes/0/week-3/campaign.ek"
foreach($n in 1..4) {
    $id=[regex]::Match($log,"Passage-$n-[0-9]+").Value
    if(!$id){throw "Missing $n player record"}
    if($n -eq 3 -and $log.Contains('PASS three-player book/chart remap')){
        foreach($slot in 1,2){
            foreach($file in 'settings.cfg','binding.png'){
                Evidence "$id/$slot/$file" "$test/$id/$slot/$file"
            }
        }
    }
    if($n -eq 2){
        foreach($week in 1..3){
            Evidence "$id/relay-week-$week.log" "$test/$id/relay-week-$week.log"
        }
    }
    foreach($i in 0..($n-1)){
        $lastClose=$null
        foreach($week in 1..3){
            $csv="$id/$i/Voyages/week-$week.csv"
            Evidence $csv "$test/$csv"
            # Only the host loads the save. A peer may join after the next dawn.
            if($i -eq 0){
                $rows=@(Import-Csv -LiteralPath "$test/$csv")
                $sales=@($rows | Where-Object event -eq 'close')
                if($sales.Count -ne 7 -or $sales[-1].day -ne [string]($week*7)){throw "Incomplete week: $csv"}
                if($week -gt 1){Assert-RestoredReceipt $lastClose $rows[0] $csv}
                $lastClose=$sales[-1]
            }
        }
        foreach($file in 'week-1.log','week-2.log','week-3.log','day-8.png','day-21.png'){
            Evidence "$id/$i/$file" "$test/$id/$i/$file"
        }
    }
}
if($log.Contains('VerifiedEnding ')){
    if(!$log.Contains('PASS four independent solo endings including both witness outcomes')){
        throw 'Missing complete ending matrix'
    }
    foreach($scenario in 1..4){
        Evidence "Test/departure-$scenario.png" "$test/departure-$scenario.png"
    }
    foreach($branch in 'Harbor','Shipyard','TakeWitness','LeaveWitness'){
        $id=[regex]::Match($log,"VerifiedEnding $branch (Passage-1-\d+)").Groups[1].Value
        if(!$id){throw "Missing $branch voyage"}
        foreach($file in 'week-1.log','week-2.log','week-3.log','day-8.png','day-21.png',
            'Voyages/week-1.csv','Voyages/week-2.csv','Voyages/week-3.csv','campaign.ek','collection.txt','boot.log'){
            $name="$id/0/$file"
            if(!$files.Contains($name)){Evidence $name "$test/$name"}
        }
    }
}
$summary=[regex]::Match($log,'report-[0-9]{8}-[0-9]{6}\.txt').Value
if($PerformanceRun){
    if($summary -and $summary -ne "report-$PerformanceRun.txt"){
        Evidence "Original/$summary" "$test/Performance/$summary"
    }
    $summary="report-$PerformanceRun.txt"
}
if(!$summary){throw 'Missing performance report'}
$report="$test/Performance/$summary"
Evidence "Performance/$summary" $report
$performance=[IO.File]::ReadAllText($report)
if(!$performance.StartsWith("SHA256 $exe") -or [regex]::Matches($performance,'budget=PASS').Count -ne 4 -or
   [regex]::Matches($performance,'port=([0-9]+)').Count -ne 4){
    throw 'Unverified measurements'
}
foreach($scene in 0..3){
    if([regex]::Matches($performance,"scene=$scene 1920x1080 medium 100% vsync=0 cap=0 warmup=15s measure=60s").Count -ne 1){
        throw "Unexpected performance settings or missing scene $scene"
    }
}
foreach($match in [regex]::Matches($performance,'port=([0-9]+)')){
    $id=$match.Groups[1].Value
    foreach($file in 'frames.csv','measurement.log','gpu-MiB.txt','scene.png'){
        Evidence "Performance/$id/$file" "$test/Performance/$id/$file"
    }
}
foreach($name in 'boot.log','Interface/boot.log','resume.log','invite.log','host.log','peer.log'){
    Evidence "Extracted/Test/$name" "$external/UserData/Test/$name"
}
if($AutomatedOnly){
    $scope='AUTOMATED ONLY; ordinary player restart PENDING; physical offline and human tests not assessed'
    $out=Join-Path $buildRoot "Echo_Kill-$Version-automated-evidence.zip"
    Write-Warning $scope
}else{
    $player="$external/UserData/Player"
    if(!(Test-Path -LiteralPath "$player/Voyages")){throw 'Missing ordinary player journals; desktop restart pending'}
    Evidence 'Extracted/Player/boot.log' "$player/boot.log"
    Evidence 'Extracted/Player/campaign.ek' "$player/campaign.ek"
    $playerRuns=@(Get-ChildItem -LiteralPath "$player/Voyages" -Filter 'run-*.csv' -File | Sort-Object Name)
    $saved=$null
    $reopened=$false
    foreach($runFile in $playerRuns) {
        $rows=@(Import-Csv -LiteralPath $runFile.FullName)
        if(!$rows.Count -or $rows[0].mode -cne 'solo'){continue}
        if($saved -and $rows[0].event -ceq 'resume'){
            Assert-RestoredReceipt $saved $rows[0] $runFile.Name
            Evidence 'Extracted/Player/resume.csv' $runFile.FullName
            $reopened=$true
            break
        }
        if($rows[0].event -ceq 'start' -and !$saved){
            $sales=@($rows | Where-Object event -eq 'close')
            if($sales.Count -eq 1 -and $sales[0].day -eq '1' -and $sales[0].mode -eq 'solo' -and
               $sales[0].buyer -match '^[012]$' -and [int]$sales[0].paid -gt 0){
                $saved=$sales[0]
                Evidence 'Extracted/Player/first-order.csv' $runFile.FullName
            }
        }
    }
    if(!$reopened){throw 'Missing first sale or matching resume in a separate player session'}
    $boot=Get-Content -LiteralPath "$player/boot.log"
    if($boot -notcontains "settled day=1 cash=$($saved.cash) wall=$($saved.wall) saved=1" -or
       $boot -notcontains "continue day=1 cash=$($saved.cash) wall=$($saved.wall)"){
        throw 'Saved or restored player journal does not match the game log'
    }
    Write-Host "Player restart verified: day=1 buyer=$($saved.buyer) cash=$($saved.cash) wall=$($saved.wall)"
    $scope='Automated and ordinary player journals; physical offline and human tests not assessed'
    $out=Join-Path $buildRoot "Echo_Kill-$Version-evidence.zip"
}
$tmp="$out.$([guid]::NewGuid().ToString('N')).tmp"
$zip=[IO.Compression.ZipFile]::Open($tmp,[IO.Compression.ZipArchiveMode]::Create)
try {
    foreach($name in $files.Keys){
        [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip,$files[$name],$name)
    }
    $index=[IO.StreamWriter]::new($zip.CreateEntry('SHA256.txt').Open())
    try {
        $index.WriteLine("Game ZIP: $appHash")
        $index.WriteLine("EXE: $exe")
        $index.WriteLine("Performance: $summary")
        $index.WriteLine("Scope: $scope")
        foreach($name in $files.Keys) {
            $index.WriteLine("$((Get-FileHash -LiteralPath $files[$name]).Hash)  $name")
        }
    } finally { $index.Dispose() }
} finally { $zip.Dispose() }
Move-Item -LiteralPath $tmp -Destination $out -Force
Write-Host "$($files.Count) evidence files. All 19 package files match the tested build and independent extraction."
Get-FileHash -LiteralPath $appZip,$out | Format-List Hash,Path
