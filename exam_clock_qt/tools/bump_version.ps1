# 版本号递增脚本
#
#   .\tools\bump_version.ps1          每次小改动：第三位 +1（1.0.001 -> 1.0.002）
#   .\tools\bump_version.ps1 -Minor   小改动积累够 10 次：第二位 +1，第三位归零
#   .\tools\bump_version.ps1 -Major   重大调整：第一位 +1，后两位归零
#
# 唯一改的是 version.txt；CMake 和 NSIS 都从它读取，不用改别的文件。

param(
    [switch]$Minor,
    [switch]$Major
)

$root = Split-Path -Parent $PSScriptRoot
$file = Join-Path $root "version.txt"

if (-not (Test-Path $file)) {
    throw "找不到 version.txt：$file"
}

$old = (Get-Content $file -Raw).Trim()
$parts = $old.Split('.')
if ($parts.Count -ne 3) {
    throw "version.txt 格式应为 x.y.zzz，当前是：$old"
}

# 注意：PowerShell 变量不区分大小写，这里不能叫 $major/$minor，
# 否则会和 -Major / -Minor 开关参数撞名。
$maj = [int]$parts[0]
$min = [int]$parts[1]
$pat = [int]$parts[2]

if ($Major) {
    $maj++
    $min = 0
    $pat = 0
} elseif ($Minor) {
    $min++
    $pat = 0
} else {
    $pat++
}

$new = "{0}.{1}.{2:D3}" -f $maj, $min, $pat
[System.IO.File]::WriteAllText($file, $new, (New-Object System.Text.UTF8Encoding($false)))

Write-Host "版本号：$old -> $new"

# 小改动的“积累够了”提醒：满 10 次就提示升第二位
if (-not $Major -and -not $Minor -and $pat -ge 10) {
    Write-Host ""
    Write-Host "提醒：$maj.$min 系列已积累 $pat 次小改动（≥10）。" -ForegroundColor Yellow
    Write-Host "      建议把第二位进一：$maj.$($min + 1).000" -ForegroundColor Yellow
    Write-Host "      确认后执行： .\tools\bump_version.ps1 -Minor" -ForegroundColor Yellow
}
