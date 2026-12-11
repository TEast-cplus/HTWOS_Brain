# 停止联调栈（读取 deployment/runtime/stack.pids.json）
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\_stack_lib.ps1"
$repo = Get-RepoRoot $PSScriptRoot
$statePath = Get-RuntimeStatePath $repo

if (-not (Test-Path $statePath)) {
    Write-Host "No stack state file: $statePath"
    exit 0
}

$state = Get-Content $statePath -Raw | ConvertFrom-Json
foreach ($entry in @($state.plugins)) {
    $pid = [int]$entry.pid
    if (Get-Process -Id $pid -ErrorAction SilentlyContinue) {
        Write-Host "Stop $($entry.plugin_id) pid=$pid"
        Stop-Process -Id $pid -Force -ErrorAction SilentlyContinue
    }
}
Remove-Item $statePath -Force -ErrorAction SilentlyContinue
Write-Host "Stack stopped." -ForegroundColor Green