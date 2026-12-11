param(
  [string]$Config = "Release",
  [string]$Generator = ""
)

$ErrorActionPreference = "Stop"
$cxx = Split-Path $PSScriptRoot -Parent
$build = Join-Path $cxx "build"

if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) {
  Write-Error "未找到 cmake。请先安装 CMake 3.20+ 并加入 PATH。"
}

$genArgs = @()
if ($Generator) {
  $genArgs += @("-G", $Generator)
} elseif (Get-Command ninja -ErrorAction SilentlyContinue) {
  $genArgs += @("-G", "Ninja")
}

cmake -S $cxx -B $build @genArgs -DCMAKE_BUILD_TYPE=$Config
cmake --build $build --config $Config
ctest --test-dir $build -C $Config --output-on-failure

Write-Host "OK: provider_service + provider_service_tests ($Config)"