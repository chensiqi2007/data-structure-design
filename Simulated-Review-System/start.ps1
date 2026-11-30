# 一键启动：编译引擎 → 检查依赖 → 无数据则写入种子 → 起服务
# 用法：.\start.ps1        （Ctrl+C 停止）
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
Push-Location $root

try {
    if (-not (Test-Path "core\comment_system.exe")) {
        Write-Host '未找到引擎，开始编译…' -ForegroundColor Yellow
        & "$root\build.ps1"
    }

    if (-not (Test-Path "server\node_modules")) {
        Write-Host '安装依赖…' -ForegroundColor Yellow
        Push-Location "server"; npm install --no-audit --no-fund; Pop-Location
    }

    if (-not (Test-Path "data\comments.json")) {
        Write-Host '写入演示数据…' -ForegroundColor Yellow
        Push-Location "server"; node seed.js; Pop-Location
    }

    Write-Host "`n启动中…浏览器访问 http://localhost:3000`n" -ForegroundColor Green
    Push-Location "server"
    node server.js
}
finally {
    Pop-Location
}
