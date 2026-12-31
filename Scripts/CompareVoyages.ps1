param(
    [Parameter(Mandatory)][ValidateCount(2,4)][string[]]$Journals,
    [Parameter(Mandatory)][ValidateRange(1,21)][int]$FirstDay,
    [Parameter(Mandatory)][ValidateRange(1,21)][int]$LastDay,
    [Parameter(Mandatory)][ValidateSet('direct','relay')][string]$Mode,
    [switch]$RequireRejoin
)
# Read one uninterrupted application session from each participant. No save
# files, invitation codes, relay addresses or player settings are needed.
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
if($FirstDay -gt $LastDay){throw '起始日必须早于或等于最后一日。'}
$root=[IO.Path]::GetFullPath((Split-Path -Parent $PSScriptRoot))
$count=$Journals.Count
$fields='buyer','paid','cash','parts','common','refined','wall','heat'
$required=$fields+@('event','day','seat','mode','present','helm','owner','boat_z','press_s','crane_s','active_s')
$days=@{}
$notes=[Collections.Generic.List[string]]::new()
$rejoins=0
foreach($path in $Journals){
    $item=Get-Item -LiteralPath $path
    if($item.PSIsContainer -or $item.Extension -ine '.csv' -or
       !$item.FullName.StartsWith($root+[IO.Path]::DirectorySeparatorChar,[StringComparison]::OrdinalIgnoreCase)){
        throw '请选择项目内的本地航程 CSV。'
    }
    $rows=@(Import-Csv -LiteralPath $item.FullName)
    if(!$rows.Count){throw "空记录：$($item.Name)"}
    foreach($field in $required){
        if($rows[0].PSObject.Properties.Name -cnotcontains $field){throw "缺少列 $field：$($item.Name)"}
    }
    $seen=@{}
    $gap=$null
    $sessionSeat=0
    foreach($row in $rows){
        if($row.day -notmatch '^([1-9]|1[0-9]|2[01])$'){throw "无效天数：$($item.Name)"}
        $day=[int]$row.day
        if($day -lt $FirstDay -or $day -gt $LastDay){continue}
        if($row.event -in 'start','join','resume','retry','leave'){$gap=$null}
        if($row.event -ceq 'disconnect'){$gap=$row;continue}
        if($row.event -ceq 'rejoin'){
            if(!$gap -or $gap.seat -cne $row.seat -or $gap.mode -ine $Mode -or $row.mode -ine $Mode -or
               $row.seat -notmatch '^[2-4]$' -or ($sessionSeat -and $sessionSeat -ne [int]$row.seat) -or
               $row.active_s -notmatch '^\d+(\.\d+)?$' -or $row.active_s -cne $gap.active_s){
                throw "第 $day 天重连的席位、计时或连接方式无法核对。请包括断线前的完整记录。"
            }
            if(!$seen.ContainsKey($day)){
                $sessionSeat=[int]$row.seat
                $rejoins++
                $notes.Add("P$($row.seat) 第 $($gap.day) → $day 天重连；核对收工前现场：驾驶 $($gap.helm) → $($row.helm)，携货 $($gap.owner) → $($row.owner)，船位 Z $($gap.boat_z) → $($row.boat_z)，生产 $($gap.press_s) → $($row.press_s) 秒，吊装 $($gap.crane_s) → $($row.crane_s) 秒。")
            }
            $gap=$null
            continue
        }
        if($row.event -cne 'close'){continue}
        if($seen.ContainsKey($day)){throw "第 $day 天在同一份日志中多次收工，请区分重试或新航程。"}
        if($row.mode -ine $Mode -or $row.seat -notmatch '^[1-4]$' -or $row.present -notmatch '^\d{1,2}$'){
            throw "第 $day 天的连接方式、席位或在场记录不符。"
        }
        $seat=[int]$row.seat
        $present=[int]$row.present
        if($sessionSeat -and $sessionSeat -ne $seat){throw "第 $day 天出现席位更换，请按稳定席位分段核对。"}
        $sessionSeat=$seat
        if($present -gt 15 -or !($present -band 1) -or !($present -band (1 -shl ($seat-1)))){
            throw "第 $day 天 P$seat 或房主不在收工名单。"
        }
        foreach($field in $fields){
            if($row.$field -cnotmatch '^-?\d+$'){throw "第 $day 天 P$seat 的 $field 未记录有效数字。"}
        }
        $seen.Add($day,$true)
        if(!$days.ContainsKey($day)){$days[$day]=@{}}
        if($days[$day].ContainsKey($seat)){throw "第 $day 天重复提供了 P$seat 的记录。"}
        $days[$day].Add($seat,$row)
    }
    foreach($day in $FirstDay..$LastDay){
        if(!$seen.ContainsKey($day)){throw "第 $day 天缺收工记录：$($item.Name)"}
    }
}
foreach($day in $FirstDay..$LastDay){
    $log=$days[$day]
    if(!$log.ContainsKey(1)){throw "第 $day 天缺房主账目。"}
    $mask=0
    foreach($seat in $log.Keys){$mask=$mask -bor (1 -shl ($seat-1))}
    $reference=$log[1]
    foreach($seat in $log.Keys){
        if([int]$log[$seat].present -ne $mask){throw "第 $day 天 P$seat 在场名单和提供的席位不符。"}
        foreach($field in $fields){
            if($log[$seat].$field -cne $reference.$field){
                throw "第 $day 天 $field 不一致：房主 $($reference.$field)，P$seat $($log[$seat].$field)。"
            }
        }
    }
    "第 $day 天：买家 $($reference.buyer)，实收 $($reference.paid)，余额 $($reference.cash)，废件 $($reference.parts)，一级/二级 $($reference.common)/$($reference.refined)，堤防 $($reference.wall)，风声 $($reference.heat)。"
}
if($RequireRejoin -and !$rejoins){throw '所选期间内未发现收工前的完整断线与重连事件对。'}
$notes
"共 $count 席，$($days.Count) 日，$($days.Count*$count) 条收工账相符。仅核对 CSV，不能证明真人参与、地理位置、网络环境或版本。"
