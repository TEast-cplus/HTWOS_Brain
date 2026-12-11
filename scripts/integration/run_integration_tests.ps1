# 全栈集成测试：可选先启栈，再跑 Python 套件
param(
    [switch] $StartStack,
    [switch] $StopAfter,
    [switch] $NoStack
)
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\_stack_lib.ps1"
$repo = Get-RepoRoot $PSScriptRoot

if ($StartStack -and -not $NoStack) {
    & "$PSScriptRoot\start_stack.ps1"
}

$py = Get-Command python -ErrorAction SilentlyContinue
if (-not $py) {
    $py = Get-Command py -ErrorAction SilentlyContinue
}
if (-not $py) {
    throw "python not found"
}

$testScript = Join-Path $repo "tests\integration\ros_v1_stack_test.py"
& $py.Source $testScript --repo-root $repo
$exitCode = $LASTEXITCODE

if ($StopAfter -and -not $NoStack) {
    & "$PSScriptRoot\stop_stack.ps1"
}

exit $exitCode