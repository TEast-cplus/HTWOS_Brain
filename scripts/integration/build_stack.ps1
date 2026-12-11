# 构建联调栈涉及的 C++ 插件（PLUG-006：cmake_project 来自 plugins.manifest.json）
param(
    [string] $Config = "Release",
    [string[]] $Plugins = @()
)
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\_stack_lib.ps1"
$repo = Get-RepoRoot $PSScriptRoot
$manifest = Get-PluginManifest $repo

$projects = Get-CmakeProjectsFromManifest -Manifest $manifest -PluginFilter $Plugins
if ($projects.Count -eq 0) {
    throw "No cmake_project entries in plugins.manifest.json (or -Plugins filter matched nothing)."
}

foreach ($rel in $projects) {
    $dir = Join-Path $repo $rel
    if (-not (Test-Path (Join-Path $dir "CMakeLists.txt"))) {
        Write-Warning "Skip missing CMake: $rel"
        continue
    }
    Write-Host "=== cmake build: $rel ===" -ForegroundColor Cyan
    Push-Location $dir
    cmake -S . -B build -DCMAKE_BUILD_TYPE=$Config
    cmake --build build --config $Config
    Pop-Location
}

Write-Host "Build stack finished ($($projects.Count) project(s))." -ForegroundColor Green