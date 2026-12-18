#requires -Version 7.0
[CmdletBinding()]
param(
    [string[]]$ModIds,
    [switch]$All,
    [string]$WindhawkCliPath = 'C:\Program Files\Windhawk\windhawk-cli.exe',
    [switch]$ListAfter
)

$ErrorActionPreference = 'Stop'

if (-not (Test-Path -LiteralPath $WindhawkCliPath -PathType Leaf)) {
    throw "windhawk-cli.exe not found at '$WindhawkCliPath'. Install Windhawk 2.0+ with Development tools or pass -WindhawkCliPath."
}

$repoRoot = Split-Path -Parent $PSScriptRoot
$modsDir = Join-Path $repoRoot 'legacy\WindhawkMods'

if ($All) {
    $modFiles = Get-ChildItem -LiteralPath $modsDir -Filter 'local@*.wh.cpp' -File | Sort-Object Name
} elseif ($ModIds -and $ModIds.Count -gt 0) {
    $modFiles = foreach ($id in $ModIds) {
        $normalized = $id.Trim()
        if ($normalized -notlike 'local@*') { $normalized = "local@$normalized" }
        if ($normalized -notlike '*.wh.cpp') { $normalized = "$normalized.wh.cpp" }
        $path = Join-Path $modsDir $normalized
        if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
            throw "Windhawk mod source not found: $path"
        }
        Get-Item -LiteralPath $path
    }
} else {
    throw 'Specify -ModIds @(...) or -All.'
}

$installed = 0
foreach ($file in $modFiles) {
    Write-Host ("=== Installing {0} ===" -f $file.Name)
    & $WindhawkCliPath mod install --file $file.FullName
    if ($LASTEXITCODE -ne 0) {
        throw ("windhawk-cli failed on {0} with exit code {1} (run from an elevated shell for standard Windhawk installs)." -f $file.Name, $LASTEXITCODE)
    }
    $installed++
}

Write-Host ("Installed {0} Windhawk mod(s) via windhawk-cli." -f $installed)
if ($ListAfter) {
    & $WindhawkCliPath mod list
}
