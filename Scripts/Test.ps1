param([ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Version='Dev', [switch]$NoBuild)
. "$PSScriptRoot/Environment.ps1"
if (!$NoBuild) { & "$PSScriptRoot/Build.ps1" -Version $Version }
$exe = Join-Path $buildRoot "$Version/Echo_Kill.exe"
$base = Split-Path -Parent $exe
$when = [datetime]::UtcNow
$test = Start-Process -FilePath $exe -ArgumentList '--smoke' -WorkingDirectory $localTemp -WindowStyle Hidden -PassThru
if (!$test.WaitForExit(30000)) { throw "Game still running, process $($test.Id)" }
if ($test.ExitCode) {
    Get-Content -LiteralPath "$base/UserData/Test/boot.log" -Tail 4
    throw "Smoke test failed with exit code $($test.ExitCode)"
}
$shot = Get-Item -LiteralPath "$base/UserData/Test/view.png"
if ($shot.LastWriteTimeUtc -lt $when) { throw 'Screenshot missing or stale' }
Get-Content -LiteralPath "$base/UserData/Test/boot.log" -Tail 2
$v1 = [Convert]::FromBase64String([IO.File]::ReadAllText("$root/Tests/fixtures/m2-day2.b64"))
[IO.File]::WriteAllBytes("$base/UserData/Test/legacy.ek",$v1)
foreach($day in 14,21){
    $bytes=[Convert]::FromBase64String([IO.File]::ReadAllText("$root/Tests/fixtures/rc4-day$day.b64"))
    [IO.File]::WriteAllBytes("$base/UserData/Test/rc4-day$day.ek",$bytes)
}
foreach($mode in '--save-test','--restore-test','--recovery-test','--save-ui-test','--settings-write','--settings-read') {
    $worker=Start-Process -FilePath $exe -ArgumentList $mode -WorkingDirectory $localTemp -WindowStyle Hidden -PassThru
    if(!$worker.WaitForExit(12000)) { throw "Save check still running: $($worker.Id)" }
    Write-Host "$mode PID $($worker.Id) exit $($worker.ExitCode)"
    if($mode -eq '--save-ui-test'){
        $probe=Get-ChildItem -Path "$base/UserData/Test/SaveUI-*/boot.log" | Sort-Object LastWriteTimeUtc -Descending | Select-Object -First 1
        if(!$probe -or $probe.LastWriteTimeUtc -lt $when){throw 'Missing save failure UI report'}
        Write-Host $probe.Directory.Name
        Get-Content -LiteralPath $probe.FullName -Tail 7
    }
    if ($worker.ExitCode) { throw "Save check failed: $mode" }
}
Get-Content -LiteralPath "$base/UserData/Test/resume.log"
Get-Content -LiteralPath "$base/UserData/Test/recovery.log"
Get-Content -LiteralPath "$base/UserData/Test/Preferences/check.log"
Write-Host "PASS: $($shot.FullName)"
