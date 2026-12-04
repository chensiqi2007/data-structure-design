param(
    [int]$Port = 8788
)

$root = Join-Path $PSScriptRoot "web"
$python = "D:\NebulaSparkEngine\.tools\emsdk\python\3.13.3_64bit\python.exe"
if (-not (Test-Path -LiteralPath $python)) {
    $python = (Get-Command python -ErrorAction Stop).Source
}

Write-Output "Serving $root at http://127.0.0.1:$Port/"
& $python -m http.server $Port --directory $root
