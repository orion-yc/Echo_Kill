param([ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Version='Dev',[switch]$NoBuild,
      [switch]$Campaigns,[switch]$Performance)
. "$PSScriptRoot/Environment.ps1"
if (!$NoBuild) { & "$PSScriptRoot/Build.ps1" -Version $Version }
$base=Get-LocalFolder "Builds/$Version/UserData/Test"
$exe=Join-Path $buildRoot "$Version/Echo_Kill.exe"
$runId=[datetime]::UtcNow.ToString('yyyyMMdd-HHmmss')
$record="$base/regression-$runId.txt"
$binary=(Get-FileHash -LiteralPath $exe).Hash
"SHA256 $binary" | Set-Content -LiteralPath $record
function Check-Run([string]$script,[hashtable]$flags=@{}) {
    if((Get-FileHash -LiteralPath $exe).Hash -cne $binary) {throw 'EXE changed during regression'}
    $label="$script " + (($flags.GetEnumerator() | ForEach-Object {"$($_.Key)=$($_.Value)"}) -join ' ')
    Write-Host "Checking $label"
    "BEGIN $label" | Add-Content -LiteralPath $record
    & "$PSScriptRoot/$script.ps1" -Version $Version -NoBuild @flags 6>&1 | Out-File -LiteralPath $record -Append -Encoding utf8
    "PASS $label" | Add-Content -LiteralPath $record
}
Check-Run Test
Check-Run TestAudio
Check-Run TestUI
Check-Run TestRoom
Check-Run TestRelayRecovery
Check-Run TestRoom @{Relay=$true}
Check-Run TestFleet
if($Campaigns) {
    foreach($count in 1..4){ Check-Run TestPassage @{Players=$count} }
    $runs=[IO.File]::ReadAllText($record)
    $baseline=''
    foreach($count in 1..4) {
        $group=[regex]::Match($runs,"Passage-$count-[0-9]+").Value
        if(!$group){throw "Missing $count player campaign"}
        foreach($member in 0..($count-1)) {
            $receipts=foreach($week in 1..3) {
                Get-Content -LiteralPath "$base/$group/$member/week-$week.log" | Where-Object {$_ -match '^D\d+,buyer='}
            }
            if(@($receipts).Count -ne 21){throw "Incomplete records: $group/$member"}
            foreach($day in 1..21){
                if(!$receipts[$day-1].StartsWith("D$day,")){throw "Missing day $day for $group/$member"}
            }
            $actual=$receipts -join '|'
            if(!$baseline){$baseline=$actual}
            elseif($actual -cne $baseline){ throw "Ledger differs across party sizes: $group/$member" }
        }
    }
    'PASS 210 daily records across 10 participants' | Add-Content -LiteralPath $record
    # Separate new voyages: their funding choices and D21 cash differ by design.
    foreach($branch in 'Harbor','TakeWitness','LeaveWitness'){
        Check-Run TestPassage @{Players=1;Ending=$branch}
    }
    $cases=[IO.File]::ReadAllText($record)
    $ends=@{}
    foreach($branch in 'Harbor','Shipyard','TakeWitness','LeaveWitness'){
        $proof=[regex]::Match($cases,"VerifiedEnding $branch (Passage-1-\d+)")
        if(!$proof.Success){throw "Incomplete solo campaign $branch"}
        $ends.Add($proof.Groups[1].Value,$branch)
    }
    'PASS four independent solo endings including both witness outcomes' | Add-Content -LiteralPath $record
}
if($Performance) { Check-Run TestPerformance }
if((Get-FileHash -LiteralPath $exe).Hash -cne $binary) {throw 'EXE changed during regression'}
Write-Host "Passed: $record"
