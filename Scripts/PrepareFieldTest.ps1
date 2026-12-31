param([Parameter(Mandatory)][ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Version,
    [switch]$AutomatedOnly)
. "$PSScriptRoot/Environment.ps1"

# Only consume the previously verified archives. Never copy a developer's
# current Player directory, room details or preferences into a test station.
$release="Echo_Kill-$Version"
$checks=Get-Content -LiteralPath "$buildRoot/$release-SHA256.txt"
function CheckedArchive([string]$kind) {
    $name="$release-$kind.zip"
    $item=Get-Item -LiteralPath "$buildRoot/$name"
    $digest=(Get-FileHash -LiteralPath $item.FullName).Hash
    if($checks -cnotcontains "$digest  $name"){throw "Unverified archive $name"}
    return $item.FullName
}
$app=CheckedArchive 'win64'
$proof=if($AutomatedOnly){CheckedArchive 'automated-evidence'}else{CheckedArchive 'evidence'}
$zip=[IO.Compression.ZipFile]::OpenRead($proof)
try {
    $reader=[IO.StreamReader]::new($zip.GetEntry('SHA256.txt').Open())
    try {$manifest=$reader.ReadToEnd() -split '\r?\n'} finally {$reader.Dispose()}
    $appHash=(Get-FileHash -LiteralPath $app).Hash
    if($manifest -cnotcontains "Game ZIP: $appHash"){throw 'Evidence and game versions differ'}
    $partial=[bool]($manifest -cmatch '^Scope: AUTOMATED ONLY;')
    if($partial -ne $AutomatedOnly.IsPresent){throw 'Wrong evidence scope'}
    $kitName="现场验收-$Version"
    if(Test-Path -LiteralPath "$buildRoot/$kitName"){
        $kitName+="-$([guid]::NewGuid().ToString('N').Substring(0,8))"
    }
    $kit=Get-LocalFolder "Builds/$kitName"
    $stations=[ordered]@{'01 新航程'='';'02 双人试航'='';'03 案例 A'='4';'04 案例 B'='1';'05 案例 C'='3'}
    foreach($station in $stations.GetEnumerator()){
        $folder=Join-Path $kit $station.Key
        if(Test-Path -LiteralPath $folder){throw "Station already exists: $folder"}
        [IO.Compression.ZipFile]::ExtractToDirectory($app,$folder)
        if(Test-Path -LiteralPath "$folder/UserData"){throw 'Expected a clean game'}
        $exe=(Get-FileHash -LiteralPath "$folder/Echo_Kill.exe").Hash
        if($manifest -cnotcontains "EXE: $exe"){throw 'Mixed game builds'}
        if($station.Value){
            $name="Test/Inquiries/$($station.Value)/campaign.ek"
            $player=Get-LocalFolder "Builds/$kitName/$($station.Key)/UserData/Player"
            $save="$player/campaign.ek"
            [IO.Compression.ZipFileExtensions]::ExtractToFile($zip.GetEntry($name),$save)
            $digest=(Get-FileHash -LiteralPath $save).Hash
            if($manifest -cnotcontains "$digest  $name"){throw "Mismatched save $name"}
        }
        Write-Host "$($station.Key) verified"
    }
    Copy-Item -LiteralPath "$root/Docs/现场记录表.md","$root/Docs/双人试航.txt","$root/Docs/现场流程.txt" -Destination $kit
    @("Version: $Version","Game ZIP: $appHash","EXE: $exe","Evidence: $(Split-Path $proof -Leaf)"
        $manifest -cmatch '^Scope: ') |
        Set-Content -LiteralPath "$kit/版本核对.txt" -Encoding UTF8
    Write-Host "Prepared: $kit"
} finally {$zip.Dispose()}
