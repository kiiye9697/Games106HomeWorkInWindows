# 从 Vulkan-Assets 仓库批量下载所需资源到 data/
# 走本地 Clash 代理，带重试，跳过已存在文件
$env:HTTPS_PROXY = 'http://127.0.0.1:7890'
$env:HTTP_PROXY  = 'http://127.0.0.1:7890'
$ErrorActionPreference = 'Stop'

$root   = 'd:\Git\Games106HomeWorkInWindows'
$dataDir= Join-Path $root 'data'
$rawBase= 'https://raw.githubusercontent.com/SaschaWillems/Vulkan-Assets/main/'

# 读取清单
$list = Get-Content (Join-Path $root '.asset_list.txt') -Encoding utf8 |
        Where-Object { $_.Trim() } |
        ForEach-Object { ($_ -split "`t")[0] }

# Roboto 字体单独从 SaschaWillems/Vulkan 仓库拉
$extra = @(
    @{ src = 'https://raw.githubusercontent.com/SaschaWillems/Vulkan/master/data/Roboto-Medium.ttf'
       dst = 'Roboto-Medium.ttf' }
)

function Download-File {
    param([string]$Url, [string]$Dst, [int]$MaxRetry = 3)
    if (Test-Path $Dst) {
        $sz = (Get-Item $Dst).Length
        if ($sz -gt 0) { return $true }  # 已存在且非空，跳过
    }
    for ($attempt = 1; $attempt -le $MaxRetry; $attempt++) {
        try {
            Invoke-WebRequest -Uri $Url -OutFile $Dst -UseBasicParsing -TimeoutSec 300
            return $true
        } catch {
            Write-Host "  retry $attempt/$MaxRetry : $($_.Exception.Message)" -ForegroundColor Yellow
            Start-Sleep -Seconds 2
        }
    }
    return $false
}

$ok = 0; $fail = 0; $skipped = 0
$total = $list.Count + $extra.Count
$i = 0

# 清单文件
foreach ($path in $list) {
    $i++
    $dst = Join-Path $dataDir ($path -replace '/', '\')
    $url = $rawBase + $path
    $dstDir = Split-Path $dst -Parent
    if (-not (Test-Path $dstDir)) { New-Item -ItemType Directory -Force -Path $dstDir | Out-Null }
    if (Test-Path $dst) {
        Write-Host "[$i/$total] SKIP  $path"
        $skipped++; continue
    }
    Write-Host "[$i/$total] GET   $path"
    if (Download-File -Url $url -Dst $dst) { $ok++ } else { $fail++; Write-Host "  FAIL: $path" -ForegroundColor Red }
}

# 额外（字体）
foreach ($e in $extra) {
    $i++
    $dst = Join-Path $dataDir $e.dst
    if (Test-Path $dst) { Write-Host "[$i/$total] SKIP  $($e.dst)"; $skipped++; continue }
    Write-Host "[$i/$total] GET   $($e.dst)"
    if (Download-File -Url $e.src -Dst $dst) { $ok++ } else { $fail++; Write-Host "  FAIL: $($e.dst)" -ForegroundColor Red }
}

Write-Host ""
Write-Host "Done: ok=$ok skipped=$skipped failed=$fail" -ForegroundColor Cyan
