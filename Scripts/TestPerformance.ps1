param([ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Version='Dev',[switch]$NoBuild,
    [ValidateRange(0,3)][int[]]$Scenes=@(0,1,2,3))
. "$PSScriptRoot/Environment.ps1"
if (!$NoBuild) { & "$PSScriptRoot/Build.ps1" -Version $Version }
$exe=Join-Path $buildRoot "$Version/Echo_Kill.exe"
$hash=(Get-FileHash -LiteralPath $exe).Hash
$gpu=(Get-Command nvidia-smi.exe -CommandType Application).Source
$bucket=Get-LocalFolder "Builds/$Version/UserData/Test/Performance"
$runId=[datetime]::UtcNow.ToString('yyyyMMdd-HHmmss')
$results="$bucket/report-$runId.txt"
$battery=Get-CimInstance Win32_Battery
if($battery.BatteryStatus -eq 1){throw 'Connect AC power for the performance test'}
@("SHA256 $hash","battery status: $($battery.BatteryStatus)","1 renderer, scene 3 adds 3 TCP input peers",
    (& $gpu --query-gpu=name,driver_version,memory.total --format=csv,noheader)) | Set-Content -LiteralPath $results
$failures=@()
foreach($scene in $Scenes){
    $port=Get-Random -Minimum 32000 -Maximum 48000
    $folder=Get-LocalFolder "Builds/$Version/UserData/Test/Performance/$port"
    $log="$folder/measurement.log"
    if(Test-Path -LiteralPath $log){throw 'Port already used in this evidence folder'}
    $gpuArgs=@('--query-gpu=memory.used','--format=csv,noheader,nounits','-i','0')
    [int]$baseline=& $gpu @gpuArgs
    $sampler=Start-Process -FilePath $gpu -ArgumentList ($gpuArgs+@('-l','1')) -WorkingDirectory $localTemp -WindowStyle Hidden -PassThru -RedirectStandardOutput "$folder/gpu-MiB.txt"
    $peers=@()
    Write-Host "Scene $scene | $folder"
    try {
        $p=Start-Process -FilePath $exe -ArgumentList '--performance',$scene,$port -WorkingDirectory $localTemp -WindowStyle Hidden -PassThru
        if($scene -eq 3){
            for($i=0;$i -lt 150;$i++){
                if($p.HasExited){throw "Renderer startup failed $($p.ExitCode)"}
                if((Test-Path -LiteralPath $log) -and (Select-String -LiteralPath $log -SimpleMatch "listening $port")){break}
                Start-Sleep -Milliseconds 80
            }
            foreach($seat in 1..3){
                $peers+=Start-Process -FilePath $exe -ArgumentList '--performance-peer',$port -WorkingDirectory $localTemp -WindowStyle Hidden -PassThru
            }
        }
        $peak=0
        while(!$p.WaitForExit(500)) {
            $p.Refresh()
            $peak=[math]::Max([int64]$peak,[int64]$p.PeakWorkingSet64)
            if(([datetime]::Now-$p.StartTime).TotalSeconds -gt 125){throw "Renderer stalled: $($p.Id)"}
        }
        if($p.ExitCode){throw "Renderer exit code $($p.ExitCode)"}
        foreach($peer in $peers){
            if(!$peer.WaitForExit(6000) -or $peer.ExitCode){throw "Peer failed: $($peer.Id)"}
        }
    } finally {
        if(!$sampler.HasExited){$sampler.Kill();$sampler.WaitForExit()}
    }
    $samples=@(Get-Content -LiteralPath "$folder/gpu-MiB.txt" | Where-Object {$_ -match '^\d+$'} | ForEach-Object {[int]$_})
    if($samples.Count -lt 55){throw "Insufficient GPU samples: $($samples.Count)"}
    $delta=($samples|Measure-Object -Maximum).Maximum-$baseline
    $measure=Get-Content -LiteralPath $log
    $row="port=$port rss_peak_MiB=$([math]::Round($peak/1MB,1)) gpu_base_MiB=$baseline gpu_delta_MiB=$delta $($measure -join ' ')"
    $row | Add-Content -LiteralPath $results
    Write-Host $row
    if($row -notmatch 'budget=PASS'){$failures+=$scene}
}
Write-Host $results
if($failures.Count){throw "Budget missed: $failures"}
