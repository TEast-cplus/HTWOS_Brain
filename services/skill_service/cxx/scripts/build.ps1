param(
  [string]$Config = "Release",
  [string]$Generator = ""
)

$ErrorActionPreference = "Stop"
$root = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$cxx = Join-Path $root "cxx"
$build = Join-Path $cxx "build"

if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) {
  Write-Error "未找到 cmake。请先安装 CMake 3.20+ 并加入 PATH。"
}

$genArgs = @()
if ($Generator) {
  $genArgs += @("-G", $Generator)
} elseif (Get-Command ninja -ErrorAction SilentlyContinue) {
  $genArgs += @("-G", "Ninja")
} elseif (Get-Command clang++ -ErrorAction SilentlyContinue) {
  $genArgs += @("-G", "Ninja", "-DCMAKE_CXX_COMPILER=clang++")
} elseif (Get-Command g++ -ErrorAction SilentlyContinue) {
  $genArgs += @("-G", "Ninja", "-DCMAKE_CXX_COMPILER=g++")
} else {
  Write-Warning "未检测到 Ninja/clang++/g++。将尝试默认生成器（需已安装 Visual Studio Build Tools）。"
}

cmake -S $cxx -B $build @genArgs -DCMAKE_BUILD_TYPE=$Config
cmake --build $build --config $Config
ctest --test-dir $build -C $Config --output-on-failure

if (Get-Command clang-format -ErrorAction SilentlyContinue) {
  & (Join-Path $PSScriptRoot "format.ps1")
}
Write-Host "OK: skill_service + skill_service_tests ($Config)"