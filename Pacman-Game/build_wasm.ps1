param(
    [switch]$Reconfigure
)

$ErrorActionPreference = "Stop"
$root = (Resolve-Path $PSScriptRoot).Path
$engineRoot = "D:\NebulaSparkEngine"
$emsdk = Join-Path $engineRoot ".tools\emsdk"
$cmake = Join-Path $engineRoot ".tools\cmake\bin\cmake.exe"
$ninja = Join-Path $engineRoot ".tools\ninja\ninja.exe"
$emcmake = Join-Path $emsdk "upstream\emscripten\emcmake.exe"
$buildDir = Join-Path $root "build\wasm"
$webAssetsDir = Join-Path $root "web\assets"
$vaultFile = Join-Path $root "sdk\nebula\vault\wasm_core.nse"
$vaultTool = Join-Path $root "sdk\nebula\tools\sdk_vault.py"
$tmpSdkDir = Join-Path $root "build\sdk_wasm_tmp"
$sdkLib = Join-Path $tmpSdkDir "libnse_core.a"

foreach ($required in @($cmake, $ninja, $emcmake, (Join-Path $emsdk ".emscripten"))) {
    if (-not (Test-Path -LiteralPath $required)) {
        throw "Missing local toolchain file: $required"
    }
}

New-Item -ItemType Directory -Path $buildDir -Force | Out-Null
New-Item -ItemType Directory -Path $webAssetsDir -Force | Out-Null

$env:EM_CONFIG = Join-Path $emsdk ".emscripten"
$env:EM_CACHE = Join-Path $engineRoot ".tools\emscripten-cache"
$env:PIP_CACHE_DIR = Join-Path $engineRoot ".tools\pip-cache"
$env:EMSDK = $emsdk
$env:EMSDK_NODE = Join-Path $emsdk "node\24.19.0_64bit\node.exe"
$env:EMSDK_PYTHON = Join-Path $emsdk "python\3.13.3_64bit\python.exe"
$env:PATH = @(
    (Split-Path -Parent $cmake),
    (Split-Path -Parent $ninja),
    (Join-Path $emsdk "upstream\emscripten"),
    (Join-Path $emsdk "upstream\bin"),
    (Split-Path -Parent $env:EMSDK_NODE),
    (Split-Path -Parent $env:EMSDK_PYTHON),
    $env:PATH
) -join ";"

try {
    & $env:EMSDK_PYTHON $vaultTool unseal $vaultFile $sdkLib
    if ($LASTEXITCODE -ne 0) {
        throw "Failed to unseal WASM SDK."
    }

    $configure = $Reconfigure -or -not (Test-Path (Join-Path $buildDir "build.ninja"))
    if ($configure) {
        & $emcmake cmake -S $root -B $buildDir `
            -G Ninja `
            "-DCMAKE_MAKE_PROGRAM=$ninja" `
            "-DNSE_SDK_LIB=$sdkLib" `
            -DCMAKE_BUILD_TYPE=Release
        if ($LASTEXITCODE -ne 0) {
            throw "Emscripten CMake configure failed."
        }
    }

    & $ninja -C $buildDir pacman_wasm
    if ($LASTEXITCODE -ne 0) {
        throw "WASM build failed."
    }

    Copy-Item -LiteralPath (Join-Path $buildDir "pacman_core.wasm") -Destination (Join-Path $webAssetsDir "pacman_core.wasm") -Force
    Copy-Item -LiteralPath (Join-Path $buildDir "pacman_core.js") -Destination (Join-Path $webAssetsDir "pacman_core.js") -Force

    $wasm = Get-Item (Join-Path $webAssetsDir "pacman_core.wasm")
    $js = Get-Item (Join-Path $webAssetsDir "pacman_core.js")
    [pscustomobject]@{
        WasmBytes = $wasm.Length
        WasmKiB = [math]::Round($wasm.Length / 1KB, 2)
        JsBytes = $js.Length
        JsKiB = [math]::Round($js.Length / 1KB, 2)
        OutputDirectory = $webAssetsDir
    } | Format-List
}
finally {
    if (Test-Path -LiteralPath $tmpSdkDir) {
        Remove-Item -LiteralPath $tmpSdkDir -Recurse -Force
    }
}
