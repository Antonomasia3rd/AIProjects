#requires -Version 7.0
[CmdletBinding()]
param(
    [ValidateSet('Enable', 'Disable', 'Collect', 'Status')]
    [string]$Action = 'Status',
    [string[]]$ModIds = @(
        'local@asus-tweaks',
        'local@charm-tray',
        'local@colored-running-indicators',
        'local@dwm-3d-experiment',
        'local@energy-saver-fixes',
        'local@keep-session-audio-playing',
        'local@logonui-tweaks',
        'local@metrolist-dwm-backdrop',
        'local@notification-policy-tweaks',
        'local@rhythm-doctor-desktop-enhancements',
        'local@startup-apps-scheduler',
        'local@touchpad-touch-gestures',
        'local@windows-10-tablet-mode-restoration',
        'local@windows-11-lockapp-styler',
        'local@winlogon-tweaks'
    ),
    [string]$WindhawkCliPath = 'C:\Program Files\Windhawk\windhawk-cli.exe',
    [string]$StagingLogDir = '',
    [string]$DestinationDir = '',
    [switch]$EnableFileLogging,
    [switch]$DisableFileLogging,
    [switch]$DebugLogging,
    [switch]$ClearLogs
)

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
}

$repoRoot = Split-Path -Parent $PSScriptRoot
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

function Assert-WindhawkCli {
    if (-not (Test-Path -LiteralPath $WindhawkCliPath -PathType Leaf)) {
        throw "windhawk-cli.exe not found at '$WindhawkCliPath'. Install Windhawk 2.0+ with Development tools or pass -WindhawkCliPath."
    }
}

function Ensure-StagingDirectory {
    if (-not (Test-Path -LiteralPath $StagingLogDir -PathType Container)) {
        New-Item -ItemType Directory -Path $StagingLogDir -Force | Out-Null
    }
    # Grant write access to standard users and ALL APPLICATION PACKAGES (AppContainer)
    # so explorer.exe, LockApp.exe, and LogonUI.exe can all write diagnostic logs here.
    & icacls.exe $StagingLogDir /grant 'Users:(OI)(CI)M' '*S-1-15-2-1:(OI)(CI)M' | Out-Null
    if ($LASTEXITCODE -ne 0) {
        Write-Warning "icacls exited with $LASTEXITCODE on '$StagingLogDir' (run elevated to configure AppContainer ACLs)."
    }
}

$normalizedIds = @($ModIds | ForEach-Object { Resolve-NormalizedModId $_ })

switch ($Action) {
    'Enable' {
        Assert-WindhawkCli
        Ensure-StagingDirectory
        foreach ($id in $normalizedIds) {
            Write-Host ("Enabling Windhawk mod logging for {0}..." -f $id)
            & $WindhawkCliPath mod config set $id loggingEnabled true
            if ($LASTEXITCODE -ne 0) {
                throw ("windhawk-cli failed setting loggingEnabled=true for {0} (exit {1}; run from an elevated shell)." -f $id, $LASTEXITCODE)
            }
            if ($DebugLogging) {
                & $WindhawkCliPath mod config set $id debugLoggingEnabled true
                if ($LASTEXITCODE -ne 0) {
                    throw ("windhawk-cli failed setting debugLoggingEnabled=true for {0} (exit {1})." -f $id, $LASTEXITCODE)
                }
            }
            if ($EnableFileLogging) {
                $shortName = $id -replace '^local@', ''
                $modLogPath = Join-Path $StagingLogDir ("{0}.log" -f $shortName)
                if ($ClearLogs -and (Test-Path -LiteralPath $modLogPath -PathType Leaf)) {
                    Remove-Item -LiteralPath $modLogPath -Force -ErrorAction SilentlyContinue
                }
                Write-Host ("Configuring {0} file logging -> {1}" -f $id, $modLogPath)
                & $WindhawkCliPath mod settings set $id diagnostics.fileLogging=true
                if ($LASTEXITCODE -ne 0) {
                    throw ("Failed setting diagnostics.fileLogging=true for {0} (exit {1})." -f $id, $LASTEXITCODE)
                }
                & $WindhawkCliPath mod settings set $id ("diagnostics.fileLogPath={0}" -f $modLogPath)
                if ($LASTEXITCODE -ne 0) {
                    throw ("Failed setting diagnostics.fileLogPath for {0} (exit {1})." -f $id, $LASTEXITCODE)
                }
            }
        }
        Write-Host ("Enabled logging for {0} mod(s). Reproduce your scenario, then run -Action Collect." -f $normalizedIds.Count)
    }
    'Disable' {
        Assert-WindhawkCli
        foreach ($id in $normalizedIds) {
            Write-Host ("Disabling Windhawk mod logging for {0}..." -f $id)
            & $WindhawkCliPath mod config set $id loggingEnabled false
            if ($LASTEXITCODE -ne 0) {
                throw ("windhawk-cli failed setting loggingEnabled=false for {0} (exit {1}; run from an elevated shell)." -f $id, $LASTEXITCODE)
            }
            if ($DisableFileLogging) {
                Write-Host ("Disabling {0} file logging..." -f $id)
                & $WindhawkCliPath mod settings set $id diagnostics.fileLogging=false
                if ($LASTEXITCODE -ne 0) {
                    throw ("Failed setting diagnostics.fileLogging=false for {0} (exit {1})." -f $id, $LASTEXITCODE)
                }
            }
        }
        Write-Host ("Disabled logging for {0} mod(s)." -f $normalizedIds.Count)
    }
    'Status' {
        Assert-WindhawkCli
        foreach ($id in $normalizedIds) {
            Write-Host ("=== {0} ===" -f $id)
            & $WindhawkCliPath mod config get $id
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
        }
        Write-Host ("Collected {0} log file(s) into '{1}'." -f $copied, $DestinationDir)
    }
}
