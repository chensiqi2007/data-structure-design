# 一键启动：编译引擎（如缺失）+ 起 HTTP 服务 + 打开浏览器
# 用法：.\start.ps1            （默认 http://127.0.0.1:3000）
#       .\start.ps1 -Port 4000
param(
    [int]$Port = 3000,
    [switch]$NoBrowser
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
Set-Location $root

$exe = Join-Path $root 'social-network\social_network.exe'
if (-not (Test-Path -LiteralPath $exe)) {
    Write-Host '未找到引擎，先执行编译…' -ForegroundColor Yellow
    & (Join-Path $root 'build.ps1')
}

if (-not (Get-Command node -ErrorAction SilentlyContinue)) {
    throw '未找到 node，请安装 Node.js 18+ 并加入 PATH'
}

$env:PORT = $Port
if (-not $NoBrowser) {
    Start-Job -ScriptBlock {
        param($url)
        Start-Sleep -Milliseconds 1600
        Start-Process $url
    } -ArgumentList "http://127.0.0.1:$Port" | Out-Null
}

Write-Host "启动服务：http://127.0.0.1:$Port  （Ctrl+C 停止）" -ForegroundColor Green
node server\server.js
