# 回归测试：每个用例都在独立临时目录里跑，互不污染工程目录里的数据文件
# 用法：.\tests\run-tests.ps1
$ErrorActionPreference = 'Stop'

$testsDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$projDir  = Split-Path -Parent $testsDir
$exe      = Join-Path $projDir 'social_network.exe'
if (-not (Test-Path -LiteralPath $exe)) {
    throw '未找到 social_network.exe，请先运行 .\build.ps1'
}

$passed = 0
$failed = 0

function Invoke-InDir {
    param([string]$WorkDir, [string]$InputPath)
    $out = Join-Path $WorkDir 'out.txt'
    $exeLocal = Join-Path $WorkDir 'social_network.exe'
    # 必须以临时目录作为工作目录，程序才会把数据文件读写在自己目录里
    Push-Location -LiteralPath $WorkDir
    try {
        cmd /c ('"{0}" < "{1}" > "{2}" 2>&1' -f $exeLocal, $InputPath, $out) | Out-Null
    }
    finally {
        Pop-Location
    }
    return (Get-Content -LiteralPath $out -Encoding UTF8 -Raw)
}

function Test-Case {
    param(
        [string]   $Name,
        [string[]] $Inputs,
        [string[]] $Expect,
        [int]      $ExpectExit = 0
    )

    $work = Join-Path $env:TEMP ('sn-test-' + [guid]::NewGuid().ToString('N'))
    New-Item -ItemType Directory -Path $work | Out-Null
    try {
        Copy-Item -LiteralPath $exe -Destination (Join-Path $work 'social_network.exe')
        $script:sawText = ''

        foreach ($input in $Inputs) {
            $script:sawText += Invoke-InDir -WorkDir $work -InputPath (Join-Path $testsDir $input)
        }

        $missing = @()
        foreach ($item in $Expect) {
            if (-not $script:sawText.Contains($item)) { $missing += $item }
        }

        if ($missing.Count -gt 0) {
            Write-Host ("[失败] {0} 缺少输出：{1}" -f $Name, ($missing -join ' / ')) -ForegroundColor Red
            $script:failed++
        } else {
            Write-Host ("[通过] {0}" -f $Name) -ForegroundColor Green
            $script:passed++
        }
    }
    finally {
        Remove-Item -LiteralPath $work -Recurse -Force -ErrorAction SilentlyContinue
    }
}

# 1) 首次运行 + 全部菜单功能（演示数据为罗德岛 18 名干员 / 21 条协作链路）
Test-Case -Name '首次运行与核心功能' -Inputs @('case_basic.txt') -Expect @(
    '未找到数据文件，已装载演示网络',
    '用户 1（阿米娅）的好友（共 5 人）',
    '最短路径（1 度好友，经过 1 条边）',
    '用户 1 与用户 4 的共同好友（共 2 人）',
    '给用户 1（阿米娅）的推荐',
    '用户 1（阿米娅）所在的朋友圈（连通分量，共 13 人）',
    '好友关系总数  ：21',
    'head → 17 → 11 → 4 → 3 → 2 → NULL',
    '添加成功：用户 ID 为 19'
)

# 2) 非法输入与边界 ID：不能卡死、不能越界、不能谎报成功
Test-Case -Name '非法输入与边界防护' -Inputs @('case_invalid.txt') -Expect @(
    '无效输入：请输入 0-13 之间的数字',
    '无效的选择，请输入 0-13',
    '用户名称不能为空',
    '不能添加自己为好友',
    '这两个用户已经是好友了',
    '这两个用户本来就不是好友'
)

# 3) 退出自动保存 + 重新启动后数据完整恢复
Test-Case -Name '持久化与重载' -Inputs @('case_first_run.txt', 'case_reload.txt') -Expect @(
    '数据已保存到 social_network_data.txt',
    '已从 social_network_data.txt 载入 19 个用户，22 条好友关系',
    '用户 5（能天使）的好友（共 4 人）',
    '最短路径（1 度好友，经过 1 条边）'
)

Write-Host ("`n共 {0} 项，通过 {1} 项，失败 {2} 项" -f ($passed + $failed), $passed, $failed)
if ($failed -gt 0) { exit 1 }
