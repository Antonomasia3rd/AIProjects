#requires -Version 7.0
[CmdletBinding()]
param(
    [ValidateSet('Enable', 'Disable', 'Collect', 'Status')]
    [string]$Action = 'Status',
    [string[]]$ModIds = @(),
    [string]$WindhawkCliPath = '',
    [string]$StagingLogDir = '',
    [string]$DestinationDir = '',
    [switch]$EnableFileLogging,
    [switch]$DisableFileLogging,
    [switch]$DisableVerbosePerModSettings,
    [switch]$DebugLogging,
    [switch]$ClearLogs
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

if (-not $PSBoundParameters.ContainsKey('Action')) {
    if ($EnableFileLogging -and $DisableFileLogging) {
        throw 'Specify either -EnableFileLogging or -DisableFileLogging, or pass -Action explicitly.'
    }
    if ($EnableFileLogging) {
        $Action = 'Enable'
    } elseif ($DisableFileLogging) {
        $Action = 'Disable'
    }
} elseif ($Action -eq 'Collect' -and ($EnableFileLogging -or $DisableFileLogging)) {
    throw 'Do not combine -Action Collect with -EnableFileLogging or -DisableFileLogging; use -Action Enable/Disable first.'
}

$repoRoot = Split-Path -Parent $PSScriptRoot
if (-not $PSBoundParameters.ContainsKey('ModIds') -or $ModIds.Count -eq 0) {
    $modsDir = Join-Path $repoRoot 'legacy\WindhawkMods'
    $ModIds = @(
        Get-ChildItem -LiteralPath $modsDir -Filter 'local@*.wh.cpp' -File |
            Sort-Object Name |
            ForEach-Object { $_.Name -replace '\.wh\.cpp$', '' }
    )
}
if ([string]::IsNullOrWhiteSpace($DestinationDir)) {
    $DestinationDir = Join-Path $repoRoot 'analysis\windhawk-logs'
}
if ([string]::IsNullOrWhiteSpace($StagingLogDir)) {
    $StagingLogDir = $DestinationDir
}

function Resolve-NormalizedModId {
    param([string]$Id)
    $trimmed = $Id.Trim()
    if ($trimmed -notlike 'local@*') {
        return "local@$trimmed"
    }
    return $trimmed
}

function Resolve-WindhawkCliPath {
    param([string]$ExplicitPath)
    if (-not [string]::IsNullOrWhiteSpace($ExplicitPath)) {
        return $ExplicitPath
    }
    $candidates = New-Object System.Collections.Generic.List[string]
    if (-not [string]::IsNullOrWhiteSpace($env:WINDHAWK_DIR)) {
        $candidates.Add((Join-Path $env:WINDHAWK_DIR 'windhawk-cli.exe'))
    }
    $cmd = Get-Command 'windhawk-cli.exe' -ErrorAction SilentlyContinue
    if ($null -ne $cmd -and -not [string]::IsNullOrWhiteSpace($cmd.Source)) {
        $candidates.Add($cmd.Source)
    }
    $candidates.Add('C:\Program Files\Windhawk\windhawk-cli.exe')
    $candidates.Add('D:\Program Files\Windhawk\windhawk-cli.exe')

    foreach ($candidate in $candidates) {
        if (Test-Path -LiteralPath $candidate -PathType Leaf) {
            return $candidate
        }
    }
    return 'C:\Program Files\Windhawk\windhawk-cli.exe'
}

$WindhawkCliPath = Resolve-WindhawkCliPath -ExplicitPath $WindhawkCliPath

function Assert-WindhawkCli {
    if (-not (Test-Path -LiteralPath $WindhawkCliPath -PathType Leaf)) {
        throw "windhawk-cli.exe not found at '$WindhawkCliPath' (checked -WindhawkCliPath, `$env:WINDHAWK_DIR, PATH, C:\Program Files\Windhawk, and D:\Program Files\Windhawk). Install Windhawk 2.0+ with Development tools or pass -WindhawkCliPath."
    }
}

function Ensure-StagingDirectory {
    param([switch]$ConfigureAcl)
    if (-not (Test-Path -LiteralPath $StagingLogDir -PathType Container)) {
        New-Item -ItemType Directory -Path $StagingLogDir -Force | Out-Null
    }
    if ($ConfigureAcl) {
        # Grant write access to Builtin Users (*S-1-5-32-545, locale-independent) and
        # ALL APPLICATION PACKAGES (AppContainer) so explorer.exe, LockApp.exe, and LogonUI.exe can write logs here.
        & icacls.exe $StagingLogDir /grant '*S-1-5-32-545:(OI)(CI)M' '*S-1-15-2-1:(OI)(CI)M' | Out-Null
        if ($LASTEXITCODE -ne 0) {
            Write-Warning "icacls exited with $LASTEXITCODE on '$StagingLogDir' (run elevated to configure AppContainer ACLs)."
        }
    }
}

$knownVerbosePerModSettings = @{
    'local@colored-running-indicators' = @('usability.logEverySubstitution')
    'local@logonui-tweaks' = @('diagnostics.verbose')
    'local@windows-10-tablet-mode-restoration' = @(
        'diagnostics.verbose',
        'diagnostics.traceLegacyTabletWindowGestures',
        'diagnostics.traceDesktopDragIdentity',
        'diagnostics.traceVerbPipeline',
        'diagnostics.traceTileActivation'
    )
    'local@windows-11-lockapp-styler' = @('diagnostics.verboseTreeLogging')
}

$normalizedIds = @($ModIds | ForEach-Object { Resolve-NormalizedModId $_ })

switch ($Action) {
    'Enable' {
        Assert-WindhawkCli
        Ensure-StagingDirectory -ConfigureAcl:$EnableFileLogging
        $enableFailed = New-Object System.Collections.Generic.List[string]
        foreach ($id in $normalizedIds) {
            Write-Host ("Enabling Windhawk mod logging for {0}..." -f $id)
            & $WindhawkCliPath mod config set $id loggingEnabled true
            if ($LASTEXITCODE -ne 0) {
                $enableFailed.Add($id)
                Write-Warning ("Skipping {0}: windhawk-cli failed setting loggingEnabled=true (exit {1}; mod may not be installed or shell not elevated)." -f $id, $LASTEXITCODE)
                continue
            }
            if ($DebugLogging) {
                & $WindhawkCliPath mod config set $id debugLoggingEnabled true
                if ($LASTEXITCODE -ne 0) {
                    Write-Warning ("Failed setting debugLoggingEnabled=true for {0} (exit {1})." -f $id, $LASTEXITCODE)
                }
            }
            $shortName = $id -replace '^local@', ''
            $modLogPath = Join-Path $StagingLogDir ("{0}.log" -f $shortName)
            if ($ClearLogs -and (Test-Path -LiteralPath $modLogPath -PathType Leaf)) {
                Remove-Item -LiteralPath $modLogPath -Force -ErrorAction SilentlyContinue
            }
            if ($EnableFileLogging) {
                Write-Host ("Configuring {0} file logging -> {1}" -f $id, $modLogPath)
                & $WindhawkCliPath mod settings set $id diagnostics.fileLogging=true
                if ($LASTEXITCODE -ne 0) {
                    Write-Warning ("Skipping file logging for {0}: diagnostics.fileLogging=true failed (exit {1}; mod may not expose diagnostics.fileLogging)." -f $id, $LASTEXITCODE)
                    continue
                }
                & $WindhawkCliPath mod settings set $id ("diagnostics.fileLogPath={0}" -f $modLogPath)
                if ($LASTEXITCODE -ne 0) {
                    Write-Warning ("Failed setting diagnostics.fileLogPath for {0} (exit {1})." -f $id, $LASTEXITCODE)
                    continue
                }
            }
        }
        $succeededCount = $normalizedIds.Count - $enableFailed.Count
        Write-Host ("Enabled logging for {0}/{1} mod(s). Reproduce your scenario, then run -Action Collect." -f $succeededCount, $normalizedIds.Count)
        if ($succeededCount -eq 0 -and $normalizedIds.Count -gt 0) {
            throw ("Failed enabling logging for all {0} requested mod(s). Run from an elevated shell and verify mod IDs." -f $normalizedIds.Count)
        }
    }
    'Disable' {
        Assert-WindhawkCli
        $disableFailed = New-Object System.Collections.Generic.List[string]
        foreach ($id in $normalizedIds) {
            Write-Host ("Disabling Windhawk mod logging for {0}..." -f $id)
            & $WindhawkCliPath mod config set $id loggingEnabled false
            if ($LASTEXITCODE -ne 0) {
                $disableFailed.Add($id)
                Write-Warning ("Skipping {0}: windhawk-cli failed setting loggingEnabled=false (exit {1}; mod may not be installed or shell not elevated)." -f $id, $LASTEXITCODE)
                continue
            }
            & $WindhawkCliPath mod config set $id debugLoggingEnabled false
            if ($LASTEXITCODE -ne 0) {
                Write-Warning ("windhawk-cli failed setting debugLoggingEnabled=false for {0} (exit {1})." -f $id, $LASTEXITCODE)
            }
            if ($DisableFileLogging) {
                Write-Host ("Disabling {0} file logging..." -f $id)
                & $WindhawkCliPath mod settings set $id diagnostics.fileLogging=false
                if ($LASTEXITCODE -ne 0) {
                    Write-Warning ("Skipping file logging disable for {0}: diagnostics.fileLogging=false failed (exit {1}; mod may not expose diagnostics.fileLogging)." -f $id, $LASTEXITCODE)
                }
            }
            if ($DisableVerbosePerModSettings -and $knownVerbosePerModSettings.ContainsKey($id)) {
                foreach ($settingKey in $knownVerbosePerModSettings[$id]) {
                    Write-Host ("Resetting {0} setting {1}=false..." -f $id, $settingKey)
                    & $WindhawkCliPath mod settings set $id ("{0}=false" -f $settingKey)
                    if ($LASTEXITCODE -ne 0) {
                        Write-Warning ("Failed resetting {0} for {1} (exit {2})." -f $settingKey, $id, $LASTEXITCODE)
                    }
                }
            }
        }
        $succeededCount = $normalizedIds.Count - $disableFailed.Count
        Write-Host ("Disabled logging for {0}/{1} mod(s)." -f $succeededCount, $normalizedIds.Count)
        if ($succeededCount -eq 0 -and $normalizedIds.Count -gt 0) {
            throw ("Failed disabling logging for all {0} requested mod(s). Run from an elevated shell and verify mod IDs." -f $normalizedIds.Count)
        }
    }
    'Status' {
        Assert-WindhawkCli
        foreach ($id in $normalizedIds) {
            Write-Host ("=== {0} ===" -f $id)
            & $WindhawkCliPath mod config get $id
            if ($LASTEXITCODE -ne 0) {
                Write-Warning ("windhawk-cli failed reading config for {0} (exit {1})." -f $id, $LASTEXITCODE)
            }
            & $WindhawkCliPath mod settings get $id diagnostics.fileLogging
            if ($LASTEXITCODE -ne 0) {
                Write-Warning ("windhawk-cli failed reading diagnostics.fileLogging for {0} (exit {1})." -f $id, $LASTEXITCODE)
            }
            & $WindhawkCliPath mod settings get $id diagnostics.fileLogPath
            if ($LASTEXITCODE -ne 0) {
                Write-Warning ("windhawk-cli failed reading diagnostics.fileLogPath for {0} (exit {1})." -f $id, $LASTEXITCODE)
            }
        }
    }
    'Collect' {
        if (-not (Test-Path -LiteralPath $DestinationDir -PathType Container)) {
            New-Item -ItemType Directory -Path $DestinationDir -Force | Out-Null
        }
        $copied = 0
        if (Test-Path -LiteralPath $StagingLogDir -PathType Container) {
            $sameDir = [string]::Equals(
                [System.IO.Path]::GetFullPath($StagingLogDir).TrimEnd('\'),
                [System.IO.Path]::GetFullPath($DestinationDir).TrimEnd('\'),
                [System.StringComparison]::OrdinalIgnoreCase)
            foreach ($logFile in (Get-ChildItem -LiteralPath $StagingLogDir -Filter '*.log' -File)) {
                if (-not $sameDir) {
                    Copy-Item -LiteralPath $logFile.FullName -Destination (Join-Path $DestinationDir $logFile.Name) -Force
                }
                $copied++
            }
        }
        $publicLogonLog = Join-Path $env:PUBLIC 'Desktop\LogonUITweaks.log'
        if (Test-Path -LiteralPath $publicLogonLog -PathType Leaf) {
            Copy-Item -LiteralPath $publicLogonLog -Destination (Join-Path $DestinationDir 'LogonUITweaks.public-desktop.log') -Force
            $copied++
        }
        if (Test-Path -LiteralPath $WindhawkCliPath -PathType Leaf) {
            $listPath = Join-Path $DestinationDir 'windhawk-mod-list.txt'
            & $WindhawkCliPath mod list | Out-File -LiteralPath $listPath -Encoding utf8
            if ($LASTEXITCODE -ne 0) {
                Write-Warning ("windhawk-cli mod list exited with {0}." -f $LASTEXITCODE)
            }
        }
        Write-Host ("Collected {0} log file(s) into '{1}'." -f $copied, $DestinationDir)
    }
}
