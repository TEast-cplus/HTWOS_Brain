# 可拔插联调栈公共函数（PLUG-001～003）
$ErrorActionPreference = "Stop"

function Get-RepoRoot {
    param([string] $ScriptRoot)
    if ($env:HTWOS_BRAIN_ROOT) {
        return (Resolve-Path $env:HTWOS_BRAIN_ROOT).Path
    }
    return (Resolve-Path (Join-Path $ScriptRoot "..\..")).Path
}

function Get-PluginManifest {
    param([string] $RepoRoot)
    $path = Join-Path $RepoRoot "deployment\plugins.manifest.json"
    if (-not (Test-Path $path)) {
        throw "Missing plugins manifest: $path"
    }
    return Get-Content $path -Raw | ConvertFrom-Json
}

function Resolve-PluginExecutable {
    param(
        [object] $Plugin,
        [string] $RepoRoot
    )
    $envName = $Plugin.executable_env
    $envOverride = $null
    if ($envName) {
        $envOverride = [Environment]::GetEnvironmentVariable($envName)
    }
    if ($envOverride) {
        $candidate = $envOverride
        if (Test-Path $candidate) { return (Resolve-Path $candidate).Path }
        throw "Env $envName points to missing file: $candidate"
    }
    foreach ($rel in $Plugin.executable_candidates) {
        $full = Join-Path $RepoRoot ($rel -replace "/", "\")
        if (Test-Path $full) {
            return (Resolve-Path $full).Path
        }
    }
    return $null
}

function Test-PluginStartupEnabled {
    param([object] $Plugin)
    if ($Plugin.PSObject.Properties.Name -contains "effective_enabled") {
        return [bool]$Plugin.effective_enabled
    }
    return [bool]$Plugin.enabled
}

function Sort-PluginsTopological {
    param([array] $Plugins)
    $enabled = @($Plugins | Where-Object { Test-PluginStartupEnabled $_ })
    $byId = @{}
    foreach ($p in $enabled) { $byId[$p.plugin_id] = $p }
    $visited = @{}
    $order = New-Object System.Collections.Generic.List[object]

    function Visit([string] $id) {
        if ($visited.ContainsKey($id)) { return }
        $visited[$id] = $true
        $node = $byId[$id]
        if (-not $node) { return }
        foreach ($dep in @($node.depends_on)) {
            if ($byId.ContainsKey($dep)) { Visit $dep }
        }
        $order.Add($node)
    }

    foreach ($p in $enabled) { Visit $p.plugin_id }
    return $order
}

function Wait-HttpOk {
    param(
        [string] $Url,
        [int] $TimeoutSec = 45,
        [int] $IntervalMs = 500
    )
    $deadline = (Get-Date).AddSeconds($TimeoutSec)
    while ((Get-Date) -lt $deadline) {
        try {
            $resp = Invoke-WebRequest -Uri $Url -UseBasicParsing -TimeoutSec 3
            if ($resp.StatusCode -eq 200) { return $true }
        } catch {
        }
        Start-Sleep -Milliseconds $IntervalMs
    }
    return $false
}

function Get-RuntimeStatePath {
    param([string] $RepoRoot)
    $dir = Join-Path $RepoRoot "deployment\runtime"
    if (-not (Test-Path $dir)) {
        New-Item -ItemType Directory -Path $dir | Out-Null
    }
    return (Join-Path $dir "stack.pids.json")
}

function Get-DefaultModulesConfPath {
    param([string] $RepoRoot)
    return (Join-Path $RepoRoot "deployment\htwos.modules.conf")
}

function Split-PluginIdList {
    param([string[]] $Values)
    $ids = New-Object System.Collections.Generic.List[string]
    foreach ($v in @($Values)) {
        if (-not $v) { continue }
        foreach ($part in ($v -split '[,\s]+')) {
            $t = $part.Trim()
            if ($t) { $ids.Add($t) }
        }
    }
    return @($ids)
}

function Read-HtwosModulesConf {
    param([string] $Path)
    if (-not (Test-Path $Path)) {
        return $null
    }
    $loadPolicy = "merge"
    $load = New-Object System.Collections.Generic.List[string]
    $noload = New-Object System.Collections.Generic.List[string]
    $section = ""
    foreach ($raw in Get-Content -Path $Path -Encoding UTF8) {
        $line = $raw.Trim()
        if (-not $line) { continue }
        if ($line.StartsWith("#") -or $line.StartsWith(";")) { continue }
        if ($line -match '^\[(.+)\]\s*$') {
            $section = $Matches[1].Trim().ToLowerInvariant()
            continue
        }
        if ($section -eq "general" -and $line -match '^load_policy\s*=\s*(\w+)\s*$') {
            $loadPolicy = $Matches[1].Trim().ToLowerInvariant()
            continue
        }
        if ($line -match '^(load|noload)\s+(\S+)\s*$') {
            $verb = $Matches[1].ToLowerInvariant()
            $id = $Matches[2].Trim()
            if ($verb -eq "load") { $load.Add($id) } else { $noload.Add($id) }
        }
    }
    return @{
        load_policy = $loadPolicy
        load        = @($load)
        noload      = @($noload)
        path        = $Path
    }
}

function Get-PluginByIdMap {
    param([array] $Plugins)
    $map = @{}
    foreach ($p in @($Plugins)) { $map[$p.plugin_id] = $p }
    return $map
}

function Get-PluginDependsClosure {
    param(
        [string[]] $RootIds,
        [hashtable] $ById
    )
    $ordered = New-Object System.Collections.Generic.List[string]
    $seen = @{}

    function Visit([string] $id) {
        if ($seen.ContainsKey($id)) { return }
        $seen[$id] = $true
        $node = $ById[$id]
        if (-not $node) { return }
        foreach ($dep in @($node.depends_on)) {
            if ($ById.ContainsKey($dep)) { Visit $dep }
        }
        $ordered.Add($id)
    }

    foreach ($root in @($RootIds)) { Visit $root }
    return @($ordered)
}

function Resolve-PluginsForStartup {
    param(
        [object] $Manifest,
        [string] $ModulesConfPath,
        [string] $LoadPolicyOverride,
        [string[]] $LoadCli,
        [string[]] $NoLoadCli,
        [string[]] $OnlyCli
    )

    $plugins = @($Manifest.plugins)
    $byId = Get-PluginByIdMap $plugins
    $enabled = @{}
    foreach ($p in $plugins) { $enabled[$p.plugin_id] = [bool]$p.enabled }

    $conf = $null
    if ($ModulesConfPath) {
        $conf = Read-HtwosModulesConf $ModulesConfPath
    }
    $policy = "merge"
    if ($LoadPolicyOverride) {
        $policy = $LoadPolicyOverride.Trim().ToLowerInvariant()
    } elseif ($conf) {
        $policy = $conf.load_policy
    }

    if ($policy -eq "manifest") {
        # manifest only
    } elseif ($policy -eq "conf") {
        foreach ($pid in $byId.Keys) { $enabled[$pid] = $false }
        if ($conf) {
            foreach ($id in @($conf.load)) {
                if ($byId.ContainsKey($id)) { $enabled[$id] = $true }
            }
        }
    } else {
        if ($conf) {
            foreach ($id in @($conf.load)) {
                if ($byId.ContainsKey($id)) { $enabled[$id] = $true }
            }
            foreach ($id in @($conf.noload)) {
                if ($byId.ContainsKey($id)) { $enabled[$id] = $false }
            }
        }
    }

    foreach ($id in (Split-PluginIdList $LoadCli)) {
        if (-not $byId.ContainsKey($id)) { throw "Unknown plugin_id in -Load: $id" }
        $enabled[$id] = $true
    }
    foreach ($id in (Split-PluginIdList $NoLoadCli)) {
        if (-not $byId.ContainsKey($id)) { throw "Unknown plugin_id in -NoLoad: $id" }
        $enabled[$id] = $false
    }

    $onlyIds = Split-PluginIdList $OnlyCli
    if ($onlyIds.Count -gt 0) {
        foreach ($id in $onlyIds) {
            if (-not $byId.ContainsKey($id)) { throw "Unknown plugin_id in -Only: $id" }
        }
        $allow = @{}
        foreach ($id in (Get-PluginDependsClosure $onlyIds $byId)) { $allow[$id] = $true }
        foreach ($pid in $byId.Keys) {
            $enabled[$pid] = $allow.ContainsKey($pid)
        }
    }

    $roots = @($enabled.Keys | Where-Object { $enabled[$_] })
    $closure = Get-PluginDependsClosure $roots $byId
    foreach ($id in (Split-PluginIdList $NoLoadCli)) {
        if ($closure -contains $id) {
            throw "Cannot -NoLoad '$id': still required by depends_on closure of: $($roots -join ', ')"
        }
    }
    foreach ($id in $closure) { $enabled[$id] = $true }

    $resolved = @()
    foreach ($p in $plugins) {
        $copy = $p | Select-Object *
        $copy | Add-Member -NotePropertyName effective_enabled -NotePropertyValue ($enabled[$p.plugin_id]) -Force
        $resolved += $copy
    }
    return $resolved
}

function Get-CmakeProjectsFromManifest {
    param(
        [object] $Manifest,
        [string[]] $PluginFilter
    )
    $filterSet = $null
    if ($PluginFilter -and $PluginFilter.Count -gt 0) {
        $byId = Get-PluginByIdMap @($Manifest.plugins)
        $filterSet = @{}
        foreach ($id in (Get-PluginDependsClosure (Split-PluginIdList $PluginFilter) $byId)) {
            $filterSet[$id] = $true
        }
    }
    $paths = New-Object System.Collections.Generic.List[string]
    $seen = @{}
    foreach ($p in @($Manifest.plugins)) {
        if ($filterSet -and -not $filterSet.ContainsKey($p.plugin_id)) { continue }
        $rel = $p.cmake_project
        if (-not $rel) { continue }
        $norm = ($rel -replace "/", "\").Trim()
        if ($seen.ContainsKey($norm)) { continue }
        $seen[$norm] = $true
        $paths.Add($norm)
    }
    return @($paths)
}

function Start-PluginProcess {
    param(
        [string] $Executable,
        [string[]] $ArgumentList,
        [string] $WorkingDirectory,
        [hashtable] $ExtraEnv
    )
    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = $Executable
    $psi.WorkingDirectory = $WorkingDirectory
    $psi.UseShellExecute = $false
    if ($ArgumentList -and $ArgumentList.Count -gt 0) {
        $quoted = foreach ($a in $ArgumentList) {
            if ($a -match '[\s"]') { '"' + ($a -replace '"', '\"') + '"' } else { $a }
        }
        $psi.Arguments = $quoted -join ' '
    }
    Get-ChildItem Env: | ForEach-Object {
        $psi.EnvironmentVariables[$_.Name] = $_.Value
    }
    foreach ($key in $ExtraEnv.Keys) {
        $psi.EnvironmentVariables[$key] = [string]$ExtraEnv[$key]
    }
    $proc = [System.Diagnostics.Process]::Start($psi)
    if (-not $proc) {
        throw "Failed to start $Executable"
    }
    return $proc
}