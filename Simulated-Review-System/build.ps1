# 编译 C 多叉树引擎
# 用法：.\build.ps1
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $MyInvocation.MyCommand.Path

Push-Location $root
try {
    if (-not (Get-Command gcc -ErrorAction SilentlyContinue)) {
        throw '未找到 gcc，请先安装 MinGW-w64 并加入 PATH'
    }

    # -municode：用 wmain 取宽字符参数，避免中文参数被按 GBK 转码
    # 输出保持 UTF-8，Node.js 才能直接解析 stdout 里的 JSON
    gcc -Wall -Wextra -O2 -municode `
        -finput-charset=UTF-8 -fexec-charset=UTF-8 `
        "core\comment_system.c" "core\vendor\cJSON.c" `
        -o "core\comment_system.exe"

    if ($LASTEXITCODE -ne 0) { throw "编译失败（退出码 $LASTEXITCODE）" }

    $exe = Get-Item "core\comment_system.exe"
    Write-Host "编译成功：$($exe.FullName)（$([math]::Round($exe.Length / 1kb)) KB）" -ForegroundColor Green
}
finally {
    Pop-Location
}
