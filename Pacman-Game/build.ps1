param(
    [switch]$Test
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$sdkInclude = Join-Path $root "sdk\nebula\include"
$vaultFile = Join-Path $root "sdk\nebula\vault\win64_core.nse"
$vaultTool = Join-Path $root "sdk\nebula\tools\sdk_vault.py"
$buildDir = Join-Path $root "build"
$tmpSdkDir = Join-Path $buildDir "sdk_tmp"
$sdkLib = Join-Path $tmpSdkDir "libnse_core.a"

New-Item -ItemType Directory -Path $buildDir -Force | Out-Null

$gxx = Get-Command g++ -ErrorAction SilentlyContinue
if (-not $gxx) {
    throw "g++ not found in PATH."
}

$python = "D:\NebulaSparkEngine\.tools\emsdk\python\3.13.3_64bit\python.exe"
if (-not (Test-Path -LiteralPath $python)) {
    $python = (Get-Command python -ErrorAction Stop).Source
}

$commonFlags = @(
    "-std=c++14",
    "-O2",
    "-Wall",
    "-Wextra",
    "-Wpedantic",
    "-fno-exceptions",
    "-fno-rtti",
    "-ffunction-sections",
    "-fdata-sections",
    "-I$root",
    "-I$sdkInclude"
)
$linkFlags = @("-s", "-Wl,--gc-sections")

try {
    & $python $vaultTool unseal $vaultFile $sdkLib
    if ($LASTEXITCODE -ne 0) {
        throw "Failed to unseal Win64 SDK."
    }

    if ($Test) {
        $sources = @(
            "tests/test_main.cpp",
            "ds/DotLinkedList.cpp",
            "ds/GridGraph.cpp",
            "ds/SkillTree.cpp",
            "game/Leaderboard.cpp",
            "game/PacmanGame.cpp"
        )
        $target = Join-Path $buildDir "pacman_tests.exe"
        $srcPaths = $sources | ForEach-Object { Join-Path $root $_ }
        & $gxx.Source @commonFlags @srcPaths $sdkLib @linkFlags "-o" $target
        if ($LASTEXITCODE -ne 0) {
            throw "Test build failed."
        }
        Write-Output "Built: $target"
        & $target
        exit $LASTEXITCODE
    }

    $appSources = @(
        "main.cpp",
        "ds/DotLinkedList.cpp",
        "ds/GridGraph.cpp",
        "ds/SkillTree.cpp",
        "game/Leaderboard.cpp",
        "game/PacmanGame.cpp",
        "ui/ConsoleUI.cpp"
    )
    $appTarget = Join-Path $buildDir "pacman.exe"
    $appPaths = $appSources | ForEach-Object { Join-Path $root $_ }
    & $gxx.Source @commonFlags @appPaths $sdkLib @linkFlags "-o" $appTarget
    if ($LASTEXITCODE -ne 0) {
        throw "App build failed."
    }
    Write-Output "Built: $appTarget"
}
finally {
    if (Test-Path -LiteralPath $tmpSdkDir) {
        Remove-Item -LiteralPath $tmpSdkDir -Recurse -Force
    }
}
