# 编译 C 社交网络引擎
# 用法：.\build.ps1
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $MyInvocation.MyCommand.Path

Push-Location $root
try {
    if (-not (Get-Command gcc -ErrorAction SilentlyContinue)) {
        throw '未找到 gcc，请先安装 MinGW-w64 并加入 PATH'
    }

    # -finput-charset / -fexec-charset：源码里的中文按 UTF-8 读写，
    # 配合程序内的 SetConsoleOutputCP(65001)，Windows 控制台才不会乱码
    gcc -std=c11 -Wall -Wextra -O2 `
        -finput-charset=UTF-8 -fexec-charset=UTF-8 `
        "social-network\social_network.c" `
        -o "social-network\social_network.exe"

    if ($LASTEXITCODE -ne 0) { throw "编译失败（退出码 $LASTEXITCODE）" }

    $exe = Get-Item "social-network\social_network.exe"
    Write-Host "编译成功：$($exe.FullName)（$([math]::Round($exe.Length / 1kb)) KB）" -ForegroundColor Green
    Write-Host '提示：运行 .\tests\run-tests.ps1 可执行回归测试'
}
finally {
    Pop-Location
}
