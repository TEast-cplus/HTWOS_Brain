# 按 rules/hantewin-cpp-layout.mdc 运行 clang-format
$ErrorActionPreference = "Stop"
$cxx = Split-Path $PSScriptRoot -Parent
$clangFormat = Get-Command clang-format -ErrorAction SilentlyContinue
if (-not $clangFormat) {
    Write-Warning "未找到 clang-format，请安装 LLVM 或 Visual Studio 组件后重试。"
    exit 1
}
$files = Get-ChildItem -Path $cxx -Recurse -Include *.cpp,*.hpp |
    Where-Object { $_.FullName -notmatch '\\build\\' }
foreach ($f in $files) {
    & clang-format -i $f.FullName
}
Write-Host "clang-format: $($files.Count) files"