<#
.SYNOPSIS
  Task Service C++ HTTP 冒烟测试

.DESCRIPTION
  与当前工作目录无关：请用脚本绝对路径或仓库内任意目录执行均可。
  默认会自动查找并启动 build\task_service_cpp.exe（若 8089 尚未监听）。

.EXAMPLE
  # 推荐：仓库根目录
  cd E:\HTWOS_brain
  .\services\task_service_cpp\scripts\smoke_api.ps1

.EXAMPLE
  # 显式指定可执行文件（相对路径相对于「当前 PowerShell 目录」）
  .\services\task_service_cpp\scripts\smoke_api.ps1 -Exe .\services\task_service_cpp\build\task_service_cpp.exe

.EXAMPLE
  # 服务已手动启动时，不要自动起进程
  .\services\task_service_cpp\scripts\smoke_api.ps1 -NoAutoStart
#>
param(
    [string] $BaseUrl = "http://127.0.0.1:8089",
    [string] $Exe = "",
    [switch] $NoAutoStart
)

$ErrorActionPreference = "Stop"

function Get-ListenPortFromUrl {
    param([string] $Url)
    if ($Url -match ':(\d+)(/|$)') { return [int]$Matches[1] }
    if ($Url -match '^https?://[^/]+$') { return 80 }
    return 8089
}

function Resolve-TaskServiceExe {
    param([string] $UserPath)
    $candidates = @()
    if ($UserPath) {
        $candidates += $UserPath
    }
    $svcRoot = Split-Path $PSScriptRoot -Parent
    $candidates += @(
        (Join-Path $svcRoot "build\task_service_cpp.exe"),
        (Join-Path $svcRoot "build\Release\task_service_cpp.exe"),
        (Join-Path $svcRoot "build\Debug\task_service_cpp.exe")
    )
    foreach ($p in $candidates) {
        if ($p -and (Test-Path -LiteralPath $p)) {
            return (Resolve-Path -LiteralPath $p).Path
        }
    }
    return $null
}

function Test-TaskServiceUp {
    param([string] $Url)
    try {
        $r = Invoke-WebRequest -Uri "$Url/v1/health" -UseBasicParsing -TimeoutSec 3
        return ($r.StatusCode -eq 200)
    } catch {
        return $false
    }
}

function Assert-Status {
    param($Response, [int] $Expected, [string] $Name)
    if ($Response.StatusCode -ne $Expected) {
        throw "$Name expected HTTP $Expected got $($Response.StatusCode): $($Response.Content)"
    }
}

function Invoke-TaskApi {
    param(
        [string] $Method,
        [string] $Path,
        [string] $Body = $null,
        [hashtable] $Headers = @{}
    )
    $uri = "$BaseUrl$Path"
    $params = @{
        Uri             = $uri
        Method          = $Method
        UseBasicParsing = $true
        TimeoutSec      = 15
    }
    if ($Body) {
        $params.ContentType = "application/json; charset=utf-8"
        $params.Body = $Body
    }
    if ($Headers.Count -gt 0) {
        $params.Headers = $Headers
    }
    return Invoke-WebRequest @params
}

$listenPort = Get-ListenPortFromUrl -Url $BaseUrl
$resolvedExe = Resolve-TaskServiceExe -UserPath $Exe
$proc = $null
$startedByScript = $false

if (-not (Test-TaskServiceUp -Url $BaseUrl)) {
    if ($NoAutoStart) {
        throw @"
无法在 $BaseUrl 访问 /v1/health（服务未启动或端口不对）。
请先启动：  .\build\task_service_cpp.exe $listenPort
或去掉 -NoAutoStart，并确保已编译出 task_service_cpp.exe。
"@
    }
    if (-not $resolvedExe) {
        throw @"
未找到 task_service_cpp.exe。请先编译：
  cd E:\HTWOS_brain\services\task_service_cpp
  cmake -S . -B build -G MinGW Makefiles -DCMAKE_BUILD_TYPE=Release
  cmake --build build
再运行本脚本，或使用 -Exe 指向可执行文件完整路径。
"@
    }
    Write-Host "启动 $resolvedExe (端口 $listenPort) ..." -ForegroundColor Cyan
    $proc = Start-Process -FilePath $resolvedExe -ArgumentList "$listenPort" -PassThru -WindowStyle Hidden
    $startedByScript = $true
    $deadline = (Get-Date).AddSeconds(10)
    while ((Get-Date) -lt $deadline) {
        if (Test-TaskServiceUp -Url $BaseUrl) { break }
        Start-Sleep -Milliseconds 300
    }
    if (-not (Test-TaskServiceUp -Url $BaseUrl)) {
        if ($proc) { Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue }
        throw "服务启动超时：请检查端口 $listenPort 是否被占用，或手动运行 exe 看报错。"
    }
} elseif ($resolvedExe) {
    Write-Host "复用已在 $BaseUrl 运行的服务（未启动新进程）。" -ForegroundColor DarkGray
}

$passed = 0
$failed = 0
$results = @()

function Run-Case {
    param([string] $Id, [scriptblock] $Block)
    try {
        & $Block
        $script:passed++
        $script:results += [pscustomobject]@{ Id = $Id; Result = "PASS" }
    } catch {
        $script:failed++
        $script:results += [pscustomobject]@{ Id = $Id; Result = "FAIL"; Detail = $_.Exception.Message }
    }
}

try {
    Run-Case "TC-health" {
        $r = Invoke-TaskApi GET "/v1/health"
        Assert-Status $r 200 "health"
        if ($r.Content -notmatch "task_service_cpp") { throw "missing service name" }
    }

    Run-Case "TC-invalid-json" {
        try {
            Invoke-TaskApi POST "/v1/tasks" "not-json" | Out-Null
            throw "expected 400"
        } catch {
            if ($_.Exception.Response.StatusCode.value__ -ne 400) { throw $_ }
        }
    }

    $holdPayload = '{"goal":"hold","robot_id":"robot-001","metadata":{"hold_after_running":true},"steps":[{"step_id":"s1","skill_id":"scene.capture"}]}'
    $taskRunning = $null
    Run-Case "TC-submit-running" {
        $r = Invoke-TaskApi POST "/v1/tasks" $holdPayload
        Assert-Status $r 201 "submit hold"
        $j = $r.Content | ConvertFrom-Json
        if ($j.status -ne "RUNNING") { throw "status=$($j.status)" }
        $script:taskRunning = $j.task_id
    }

    Run-Case "TC-get-detail-legacy" {
        $r = Invoke-TaskApi GET "/v1/tasks/$taskRunning" -Headers @{"X-HTWOS-Legacy-Envelope" = "1"}
        Assert-Status $r 200 "get legacy"
    }

    Run-Case "TC-get-detail-contract" {
        $r = Invoke-TaskApi GET "/v1/tasks/$taskRunning"
        Assert-Status $r 200 "get contract"
        if ($r.Content -notmatch "RUNNING") { throw "no RUNNING in body" }
    }

    Run-Case "TC-status" {
        $r = Invoke-TaskApi GET "/v1/tasks/$taskRunning/status"
        Assert-Status $r 200 "status"
        $j = $r.Content | ConvertFrom-Json
        if ($j.state -ne "RUNNING") { throw "state=$($j.state)" }
    }

    Run-Case "TC-list" {
        $r = Invoke-TaskApi GET "/v1/tasks?robot_id=robot-001&limit=10"
        Assert-Status $r 200 "list"
        $j = $r.Content | ConvertFrom-Json
        if ($j.total -lt 1) { throw "total=0" }
    }

    Run-Case "TC-pause-resume" {
        $rp = Invoke-TaskApi POST "/v1/tasks/$taskRunning/pause"
        Assert-Status $rp 200 "pause"
        if (($rp.Content | ConvertFrom-Json).status -ne "PAUSED") { throw "not PAUSED" }
        $rr = Invoke-TaskApi POST "/v1/tasks/$taskRunning/resume"
        Assert-Status $rr 200 "resume"
        if (($rr.Content | ConvertFrom-Json).status -ne "RUNNING") { throw "not RUNNING" }
    }

    Run-Case "TC-safety-incident" {
        $body = '{"incident_ref":"inc-smoke-1","reason":"test estop"}'
        $r = Invoke-TaskApi POST "/v1/tasks/$taskRunning/safety_incident" $body
        Assert-Status $r 200 "safety"
        if ($r.Content -notmatch "INTERRUPTED") { throw "not INTERRUPTED" }
    }

    $completePayload = '{"goal":"scene_qa","robot_id":"robot-001","steps":[{"step_id":"s1","skill_id":"scene.capture"}]}'
    $taskDone = $null
    Run-Case "TC-submit-complete" {
        $r = Invoke-TaskApi POST "/v1/tasks" $completePayload
        Assert-Status $r 201 "submit complete"
        $j = $r.Content | ConvertFrom-Json
        if ($j.status -notin @("COMPLETED", "SUCCEEDED")) { throw "status=$($j.status)" }
        $script:taskDone = $j.task_id
    }

    Run-Case "TC-events" {
        $r = Invoke-TaskApi GET "/v1/tasks/$taskDone/events"
        Assert-Status $r 200 "events"
        if ($r.Content -notmatch "task.created") { throw "no task.created" }
    }

    Run-Case "TC-cancel-conflict" {
        try {
            Invoke-TaskApi POST "/v1/tasks/$taskDone/cancel" '{}' | Out-Null
            throw "expected 409"
        } catch {
            if ($_.Exception.Response.StatusCode.value__ -ne 409) { throw $_ }
        }
    }

    Run-Case "TC-idempotency" {
        $p = '{"goal":"idem","robot_id":"robot-001","idempotency_key":"smoke-idem-1","steps":[{"step_id":"s1","skill_id":"scene.capture"}]}'
        $r1 = Invoke-TaskApi POST "/v1/tasks" $p
        $r2 = Invoke-TaskApi POST "/v1/tasks" $p
        $t1 = ($r1.Content | ConvertFrom-Json).task_id
        $t2 = ($r2.Content | ConvertFrom-Json).task_id
        if ($t1 -ne $t2) { throw "idempotency broken $t1 vs $t2" }
    }

    Run-Case "TC-not-found" {
        try {
            Invoke-TaskApi GET "/v1/tasks/task-nonexist" | Out-Null
            throw "expected 404"
        } catch {
            if ($_.Exception.Response.StatusCode.value__ -ne 404) { throw $_ }
        }
    }

    Run-Case "TC-plan-attach" {
        $p = '{"goal":"plan_test","robot_id":"robot-001","steps":[]}'
        $r = Invoke-TaskApi POST "/v1/tasks" $p
        Assert-Status $r 201 "plan submit"
        $tid = ($r.Content | ConvertFrom-Json).task_id
        $planBody = '{"plan_id":"plan-smoke","steps":[{"step_id":"s1","skill_id":"voice.reply"}]}'
        $rp = Invoke-TaskApi POST "/v1/tasks/$tid/plan" $planBody
        Assert-Status $rp 200 "plan attach"
        if ($rp.Content -notmatch "COMPLETED|SUCCEEDED") { throw "plan did not complete" }
    }

    Run-Case "TC-reject-deps" {
        $p = '{"goal":"bad","robot_id":"robot-001","steps":[{"step_id":"s2","skill_id":"scene.detect","dependencies":["missing"]}]}'
        $r = Invoke-TaskApi POST "/v1/tasks" $p
        Assert-Status $r 201 "reject submit"
        if (($r.Content | ConvertFrom-Json).status -ne "REJECTED") { throw "not REJECTED" }
    }

    Run-Case "TC-cancel-running" {
        $r = Invoke-TaskApi POST "/v1/tasks" $holdPayload
        $tid = ($r.Content | ConvertFrom-Json).task_id
        $rc = Invoke-TaskApi POST "/v1/tasks/$tid/cancel" '{"reason":"user abort"}'
        Assert-Status $rc 200 "cancel"
        if (($rc.Content | ConvertFrom-Json).status -notmatch "CANCEL") { throw "not canceled" }
    }

    Run-Case "TC-contract-create" {
        $body = '{"robot_id":"robot-001","source":{"channel":"app","application":"AI_APP","user_id":"u1","auth_scope":[]},"input":{"type":"text","content":"契约创建","locale":"zh-CN"},"constraints":{"deadline_ms":60000,"max_retry":2,"safety_profile":"normal","allow_cloud":false},"priority":100}'
        $r = Invoke-TaskApi POST "/v1/tasks" $body
        Assert-Status $r 202 "contract create"
        if ($r.Content -notmatch "PLANNING|SUCCEEDED") { throw "unexpected state" }
    }
} finally {
    if ($startedByScript -and $proc) {
        Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue
    }
}

$results | Format-Table -AutoSize
if ($failed -gt 0) {
    $results | Where-Object { $_.Result -eq "FAIL" } | Format-List
}
Write-Host "PASS=$passed FAIL=$failed" -ForegroundColor $(if ($failed -eq 0) { "Green" } else { "Red" })
if ($failed -gt 0) { exit 1 }