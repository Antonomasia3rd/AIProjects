#requires -Version 7.0
param(
    [switch]$Run,
    [int]$ThrottleLimit = 0,
    [ValidateSet('All', 'Light', 'Heavy1', 'Heavy2')]
    [string]$Shard = 'All'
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
$heavy1Targets = @(
    'ContentRuntimeTests','ContentRevisionHostTests','ContentGalleryLifecycleHostTests',
    'ContentNewSourceHostTests'
)
$heavy2Targets = @(
    'ContentRuntimeNoHardwareTests','DiscordReaderHostTests',
    'TransparentBackgroundTests','AdaptiveTileTextRenderTests'
)
$allLightTargets = @(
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
switch ($Shard) {
    'Light'  { $heavyTargets = @();              $lightTargets = $allLightTargets }
    'Heavy1' { $heavyTargets = $heavy1Targets;   $lightTargets = @() }
    'Heavy2' { $heavyTargets = $heavy2Targets;   $lightTargets = @() }
    default  { $heavyTargets = @($heavy1Targets + $heavy2Targets); $lightTargets = $allLightTargets }
}
# Heavy DesktopStub host /O2 translation units consume several GB of RAM each in
# MSVC's optimizer; cap their concurrency at 2 so 16 GB CI runners never pagefile-thrash.
$heavyThrottle = [Math]::Min($effectiveThrottle, 2)
$compileTargets = @($heavyTargets + $lightTargets)
Write-Output ("Content integration shard={0}: {1} light + {2} heavy target(s), throttle={3}/{4}" -f $Shard, $lightTargets.Count, $heavyTargets.Count, $effectiveThrottle, $heavyThrottle)

# Phase 1: Compile shared dependency object files in parallel.
$depResults = @($sharedDeps | ForEach-Object -Parallel {
    $ErrorActionPreference = 'Stop'
    $target = $_
    . $using:reviewHelper
    try {
        $built = Invoke-ReviewProcess -File $env:ComSpec -Parameters @('/d','/c',$using:buildCmd,$target) `
            -Label ($target + '-content-build') -Seconds 180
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

# Phase 2a: Compile light test executables at full parallelism (low RAM per TU).
$lightBuildResults = @($lightTargets | ForEach-Object -Parallel {
    $ErrorActionPreference = 'Stop'
    $target = $_
    . $using:reviewHelper
    try {
        $built = Invoke-ReviewProcess -File $env:ComSpec -Parameters @('/d','/c',$using:buildCmd,$target) `
            -Label ($target + '-content-build') -Seconds 180
        $out = $built.Output.Trim()
        if ($built.ExitCode -ne 0) {
            return [pscustomobject]@{ Target=$target; Ok=$false; Output=$out; Error="Content fixture compilation failed: $target" }
        }
        return [pscustomobject]@{ Target=$target; Ok=$true; Output=$out; Error=$null }
    } catch {
        return [pscustomobject]@{ Target=$target; Ok=$false; Output=''; Error=$_.Exception.Message }
    }
} -ThrottleLimit $effectiveThrottle)

# Phase 2b: Compile heavy DesktopStub host executables with capped concurrency to avoid RAM thrashing.
$heavyBuildResults = @($heavyTargets | ForEach-Object -Parallel {
    $ErrorActionPreference = 'Stop'
    $target = $_
    . $using:reviewHelper
    try {
        # Optimizing the full host translation unit can exceed a minute on slower
        # laptops or hosted CI runners. This compile budget does not change fixture watchdogs.
        $built = Invoke-ReviewProcess -File $env:ComSpec -Parameters @('/d','/c',$using:buildCmd,$target) `
            -Label ($target + '-content-build') -Seconds 300
        $out = $built.Output.Trim()
        if ($built.ExitCode -ne 0) {
            return [pscustomobject]@{ Target=$target; Ok=$false; Output=$out; Error="Content fixture compilation failed: $target" }
        }
        return [pscustomobject]@{ Target=$target; Ok=$true; Output=$out; Error=$null }
    } catch {
        return [pscustomobject]@{ Target=$target; Ok=$false; Output=''; Error=$_.Exception.Message }
    }
} -ThrottleLimit $heavyThrottle)

$buildResults = @($lightBuildResults + $heavyBuildResults)

$buildFailures = @()
foreach ($r in $buildResults) {
    if (-not [string]::IsNullOrWhiteSpace($r.Output)) { Write-Output $r.Output }
    if (-not $r.Ok) { $buildFailures += $r }
}
if ($buildFailures.Count -gt 0) {
    $summary = ($buildFailures | ForEach-Object { "$($_.Target): $($_.Error)" }) -join '; '
    throw $summary
}

if (-not $Run) {
    Write-Output 'Compilation only. Pass -Run to scan and execute bounded inert fixtures.'
    return
}

# Phase 3: Scan and execute fixtures sequentially so shared product temp paths
# and tight 45-second fixture watchdogs never contend with parallel compiles or sibling runs.
foreach ($target in $compileTargets) {
    $fixture = Join-Path $contentBuild ($target + '.exe')
    Assert-ReviewScan -Path $fixture -Label ($target + '-content')
    $tested = Invoke-ReviewProcess -File $fixture -Parameters @() -Label ($target + '-content-tests') -Seconds 60
    $testOut = $tested.Output.Trim()
    if (-not [string]::IsNullOrWhiteSpace($testOut)) { Write-Output $testOut }
    if ($tested.ExitCode -ne 0) { throw "Content fixture checks failed: $target" }
}
