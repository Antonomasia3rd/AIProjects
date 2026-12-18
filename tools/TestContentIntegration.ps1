#requires -Version 7.0
param(
    [switch]$Run,
    [int]$ThrottleLimit = 0
)
$ErrorActionPreference = 'Stop'
$scriptRoot = $PSScriptRoot
. (Join-Path $scriptRoot 'ReviewValidation.ps1')

function Initialize-ContentMsvcEnvironment {
    if ($env:VSCMD_ARG_TGT_ARCH -ieq 'x64' -and (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
        return
    }
    $pf86 = ${env:ProgramFiles(x86)}
    if ([string]::IsNullOrWhiteSpace($pf86)) { return }
    $vswhere = Join-Path $pf86 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path -LiteralPath $vswhere -PathType Leaf)) { return }
    $vsPath = (& $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath | Select-Object -First 1)
    if ([string]::IsNullOrWhiteSpace($vsPath)) { return }
    $vcvars = Join-Path $vsPath 'VC\Auxiliary\Build\vcvars64.bat'
    if (-not (Test-Path -LiteralPath $vcvars -PathType Leaf)) { return }
    $psi = [Diagnostics.ProcessStartInfo]::new($env:ComSpec)
    $psi.Arguments = "/d /s /c `"call `"$vcvars`" >nul && set`""
    $psi.UseShellExecute = $false
    $psi.CreateNoWindow = $true
    $psi.RedirectStandardOutput = $true
    $psi.RedirectStandardError = $true
    $proc = [Diagnostics.Process]::Start($psi)
    try {
        $stdoutTask = $proc.StandardOutput.ReadToEndAsync()
        $stderrTask = $proc.StandardError.ReadToEndAsync()
        if (-not $proc.WaitForExit(30000)) {
            try { $proc.Kill($true) } catch {}
            return
        }
        $null = $stderrTask.Wait(3000)
        if ($proc.ExitCode -ne 0 -or -not $stdoutTask.Wait(3000)) { return }
        $envLines = $stdoutTask.Result -split "`r?`n"
    } finally {
        $proc.Dispose()
    }
    foreach ($line in $envLines) {
        $eq = $line.IndexOf('=')
        if ($eq -gt 0) {
            $name = $line.Substring(0, $eq)
            $value = $line.Substring($eq + 1)
            [Environment]::SetEnvironmentVariable($name, $value, 'Process')
        }
    }
}

Initialize-ContentMsvcEnvironment

$effectiveThrottle = $ThrottleLimit
if ($effectiveThrottle -le 0 -and -not [string]::IsNullOrWhiteSpace($env:AIPROJECTS_CONTENT_PARALLELISM)) {
    $parsedThrottle = 0
    if ([int]::TryParse($env:AIPROJECTS_CONTENT_PARALLELISM, [ref]$parsedThrottle) -and $parsedThrottle -gt 0) {
        $effectiveThrottle = $parsedThrottle
    }
}
if ($effectiveThrottle -le 0) {
    $effectiveThrottle = [Math]::Max(2, [Math]::Min(4, [Environment]::ProcessorCount))
}

$contentBuildDirectory = if ($env:CONTENT_OPTIMIZE -ceq '1') { 'build/content-integration-optimized' } else { 'build/content-integration' }
$contentBuild = Join-Path $ReviewRoot $contentBuildDirectory
$null = [IO.Directory]::CreateDirectory($contentBuild)
$buildCmd = Join-Path $scriptRoot 'BuildContentIntegrationTests.cmd'
$reviewHelper = Join-Path $scriptRoot 'ReviewValidation.ps1'

$sharedDeps = @('DiscordService','DiscordEditor','AsusService')
$heavyTargets = @(
    'ContentRuntimeTests','ContentRevisionHostTests','ContentGalleryLifecycleHostTests',
    'ContentNewSourceHostTests','ContentRuntimeNoHardwareTests','DiscordReaderHostTests',
    'TransparentBackgroundTests','AdaptiveTileTextRenderTests'
)
$lightTargets = @(
    'HardwareProfileImportTests','NowPlayingProfileImportTests',
    'NotesSourceTests','PrayerTimesModelTests','PrayerTimesSourceTests','SmtcSourceTests',
    'DiscordServiceTests','DiscordTileModelTests','DiscordReaderLayoutTests','DiscordAccountReaderTests',
    'WinrtFactoryLifetimeTests','AdaptiveTileTextLayoutTests',
    'PngCrc32Tests','CaptureAttemptTests','ContentPresetTests','ContentQueueTests','SecondaryTileTests',
    'TileVisualAssetsTests','TileVisualAssetsRenderTests','NotesTileRowsTests','MediaTileLayoutTests',
    'GalleryEngineTests','GalleryInventoryTests','GalleryInventoryNativeTests','GalleryRuntimeTests',
    'CapsBlinkEngineTests','TileNotificationPayloadTests','TilePayloadLimitTests',
    'BoundedCaptureProcessTests','DiscordProfileEditTests','GalleryTransactionTests'
)
# Schedule the heaviest translation units first (LPT) to avoid a long single-core tail.
$targets = @($heavyTargets + $lightTargets)

$depResults = @($sharedDeps | ForEach-Object -Parallel {
    $ErrorActionPreference = 'Stop'
    $target = $_
    . $using:reviewHelper
    try {
        $built = Invoke-ReviewProcess -File $env:ComSpec -Parameters @('/d','/c',$using:buildCmd,$target) `
            -Label ($target + '-content-build') -Seconds 60
        $out = $built.Output.Trim()
        if ($built.ExitCode -ne 0) {
            return [pscustomobject]@{ Target=$target; Ok=$false; Output=$out; Error="Content fixture compilation failed: $target" }
        }
        return [pscustomobject]@{ Target=$target; Ok=$true; Output=$out; Error=$null }
    } catch {
        return [pscustomobject]@{ Target=$target; Ok=$false; Output=''; Error=$_.Exception.Message }
    }
} -ThrottleLimit $effectiveThrottle)

$depFailures = @()
foreach ($r in $depResults) {
    if (-not [string]::IsNullOrWhiteSpace($r.Output)) { Write-Output $r.Output }
    if (-not $r.Ok) { $depFailures += $r }
}
if ($depFailures.Count -gt 0) {
    throw ($depFailures[0].Error)
}

$targetResults = @($targets | ForEach-Object -Parallel {
    $ErrorActionPreference = 'Stop'
    $target = $_
    . $using:reviewHelper
    $lines = [System.Collections.Generic.List[string]]::new()
    try {
        # Optimizing the full host translation unit can exceed a minute on slower
        # laptops. This compile budget does not change fixture watchdogs.
        $compileSeconds = if ($using:heavyTargets -contains $target) { 240 } else { 60 }
        $built = Invoke-ReviewProcess -File $env:ComSpec -Parameters @('/d','/c',$using:buildCmd,$target) `
            -Label ($target + '-content-build') -Seconds $compileSeconds
        $buildOut = $built.Output.Trim()
        if (-not [string]::IsNullOrWhiteSpace($buildOut)) { $lines.Add($buildOut) }
        if ($built.ExitCode -ne 0) {
            return [pscustomobject]@{ Target=$target; Ok=$false; Output=($lines -join "`n"); Error="Content fixture compilation failed: $target" }
        }
        if ($using:Run) {
            $fixture = Join-Path $using:contentBuild ($target + '.exe')
            $scanOut = @(Assert-ReviewScan -Path $fixture -Label ($target + '-content'))
            foreach ($s in $scanOut) {
                if (-not [string]::IsNullOrWhiteSpace($s)) { $lines.Add([string]$s) }
            }
            $tested = Invoke-ReviewProcess -File $fixture -Parameters @() -Label ($target + '-content-tests') -Seconds 60
            $testOut = $tested.Output.Trim()
            if (-not [string]::IsNullOrWhiteSpace($testOut)) { $lines.Add($testOut) }
            if ($tested.ExitCode -ne 0) {
                return [pscustomobject]@{ Target=$target; Ok=$false; Output=($lines -join "`n"); Error="Content fixture checks failed: $target" }
            }
        }
        return [pscustomobject]@{ Target=$target; Ok=$true; Output=($lines -join "`n"); Error=$null }
    } catch {
        return [pscustomobject]@{ Target=$target; Ok=$false; Output=($lines -join "`n"); Error=$_.Exception.Message }
    }
} -ThrottleLimit $effectiveThrottle)

$failures = @()
foreach ($r in $targetResults) {
    if (-not [string]::IsNullOrWhiteSpace($r.Output)) { Write-Output $r.Output }
    if (-not $r.Ok) { $failures += $r }
}
if ($failures.Count -gt 0) {
    $summary = ($failures | ForEach-Object { "$($_.Target): $($_.Error)" }) -join '; '
    throw $summary
}

if (-not $Run) { Write-Output 'Compilation only. Pass -Run to scan and execute bounded inert fixtures.' }
