# Platform 拓扑拉起栈（类 FreeSWITCH：manifest + htwos.modules.conf + CLI 覆盖）
param(
    [switch] $SkipBuild,
    [switch] $DryRun,
    [string] $ModulesConf,
    [ValidateSet("merge", "manifest", "conf")]
    [string] $LoadPolicy,
    [string[]] $Load = @(),
    [string[]] $NoLoad = @(),
    [string[]] $Only = @()
)
$ErrorActionPreference = "Stop"
. "$PSScriptRoot\_stack_lib.ps1"

if (-not $SkipBuild) {
    $buildArgs = @{}
    if ($Only -and $Only.Count -gt 0) { $buildArgs.Plugins = $Only }
    & "$PSScriptRoot\build_stack.ps1" @buildArgs
}

$repo = Get-RepoRoot $PSScriptRoot
$manifest = Get-PluginManifest $repo
$confPath = $ModulesConf
if (-not $confPath) {
    $confPath = Get-DefaultModulesConfPath $repo
}

$resolved = Resolve-PluginsForStartup -Manifest $manifest -ModulesConfPath $confPath `
    -LoadPolicyOverride $LoadPolicy -LoadCli $Load -NoLoadCli $NoLoad -OnlyCli $Only

$toStart = @($resolved | Where-Object { $_.effective_enabled })
$ordered = Sort-PluginsTopological $toStart
$waitSec = [int]$manifest.startup.health_wait_sec
$statePath = Get-RuntimeStatePath $repo
$running = @()

Write-Host "Load policy: $(if ($LoadPolicy) { $LoadPolicy } elseif (Test-Path $confPath) { (Read-HtwosModulesConf $confPath).load_policy } else { 'manifest' })" -ForegroundColor DarkGray
Write-Host "Modules conf: $confPath" -ForegroundColor DarkGray
Write-Host "Startup order: $($ordered.plugin_id -join ' -> ')" -ForegroundColor DarkGray

foreach ($plugin in $ordered) {
    $exe = Resolve-PluginExecutable $plugin $repo
    if (-not $exe) {
        if ($plugin.optional) {
            Write-Warning "[optional] $($plugin.plugin_id) executable not found"
            continue
        }
        throw "Executable not found for plugin $($plugin.plugin_id). Run build_stack.ps1 or set $($plugin.executable_env)"
    }

    $argList = New-Object System.Collections.Generic.List[string]
    foreach ($a in @($plugin.args)) { $argList.Add([string]$a) }
    if ($plugin.args_append_processes_dir) {
        $procDir = Join-Path $repo "processes"
        $argList.Add("--processes-dir")
        $argList.Add($procDir)
    }
    if ($plugin.plugin_id -eq "task" -and $argList.Count -eq 0) {
        $argList.Add([string]$plugin.port)
    }

    $envBlock = @{}
    foreach ($prop in $plugin.env.PSObject.Properties) {
        $envBlock[$prop.Name] = $prop.Value
    }

    if ($DryRun) {
        Write-Host "[dry-run] load $($plugin.plugin_id): $exe $($argList -join ' ')"
        continue
    }

    Write-Host "[load] $($plugin.plugin_id) ($exe)" -ForegroundColor Green
    $proc = Start-PluginProcess -Executable $exe -ArgumentList $argList.ToArray() `
        -WorkingDirectory $repo -ExtraEnv $envBlock

    $healthUrl = "http://127.0.0.1:$($plugin.port)$($plugin.health_path)"
    if (-not (Wait-HttpOk $healthUrl $waitSec)) {
        if ($plugin.optional) {
            Write-Warning "Health timeout (optional): $healthUrl"
            Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue
            continue
        }
        Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue
        throw "Health check failed: $healthUrl"
    }

    $running += @{
        plugin_id = $plugin.plugin_id
        process_id = $plugin.process_id
        pid = $proc.Id
        health_url = $healthUrl
        executable = $exe
        modules_conf = $confPath
        started_at = (Get-Date).ToString("o")
    }
    Write-Host "  OK $healthUrl (pid $($proc.Id))"
}

if (-not $DryRun) {
    @{
        schema_version = "1.0.0"
        repo_root = $repo
        modules_conf = $confPath
        plugins = $running
    } | ConvertTo-Json -Depth 6 | Set-Content -Path $statePath -Encoding UTF8
    Write-Host "Stack running. State: $statePath" -ForegroundColor Cyan
    Write-Host "Probe: Invoke-WebRequest http://127.0.0.1:8090/v1/processes/health/all"
}