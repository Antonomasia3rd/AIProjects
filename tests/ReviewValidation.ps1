#requires -Version 7.0
# Bounded local validation helper. It does not install/update Defender, change
# protection settings, or allow/restore detections. Scans precede fixture runs.
# This runner bounds ordinary fixture processes; integration smoke uses the
# repository's dedicated Job Object guard instead.
$ErrorActionPreference = 'Stop'
$ReviewRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$ReviewLogs = Join-Path $ReviewRoot 'build/review-validation'
$null = [IO.Directory]::CreateDirectory($ReviewLogs)
. (Join-Path $PSScriptRoot 'ReviewScanPolicy.ps1')
function Invoke-ReviewProcess {
    param([string]$File, [string[]]$Parameters, [string]$Label,
        [int]$Seconds = 120, [string]$Directory = $ReviewRoot)
    $p = [Diagnostics.Process]::new()
    $p.StartInfo.FileName = $File
    $p.StartInfo.WorkingDirectory = $Directory
    $p.StartInfo.UseShellExecute = $false
    $p.StartInfo.CreateNoWindow = $true
    $p.StartInfo.RedirectStandardOutput = $true
    $p.StartInfo.RedirectStandardError = $true
    foreach ($parameter in $Parameters) { $p.StartInfo.ArgumentList.Add($parameter) }
    $started = $false
    $processId = $null
    $killTree = {
        try {
            if ($started -and -not $p.HasExited) {
                try { $p.Kill($true) } catch {}
                if ($null -ne $processId -and -not $p.HasExited) {
                    try { & taskkill.exe /T /F /PID $processId 2>$null | Out-Null } catch {}
                }
            }
        } catch {}
    }
    try {
        if (-not $p.Start()) { throw "Cannot start stage: $Label" }
        $started = $true
        $processId = $p.Id
        $stdout = $p.StandardOutput.ReadToEndAsync()
        $stderr = $p.StandardError.ReadToEndAsync()
        if (-not $p.WaitForExit($Seconds * 1000)) {
            & $killTree
            $null = $p.WaitForExit(5000)
            $outDone = $stdout.Wait(3000)
            $errDone = $stderr.Wait(3000)
            $partialOut = if ($outDone) { $stdout.Result } else { "" }
            $partialErr = if ($errDone) { $stderr.Result } else { "" }
            [IO.File]::WriteAllText((Join-Path $ReviewLogs ($Label + '.log')),
                $partialOut + $partialErr + "`nStage timed out after $Seconds seconds: $Label`n")
            throw "Stage timed out after $Seconds seconds: $Label"
        }
        $outDone = $stdout.Wait(3000)
        $errDone = $stderr.Wait(3000)
        if (-not $outDone -or -not $errDone) {
            & $killTree
            if (-not $outDone) { $outDone = $stdout.Wait(2000) }
            if (-not $errDone) { $errDone = $stderr.Wait(2000) }
            $partialOut = if ($outDone) { $stdout.Result } else { "" }
            $partialErr = if ($errDone) { $stderr.Result } else { "" }
            [IO.File]::WriteAllText((Join-Path $ReviewLogs ($Label + '.log')),
                $partialOut + $partialErr + "`nOutput timeout: $Label`n")
            throw "Output timeout: $Label"
        }
        $output = $stdout.Result + $stderr.Result
        [IO.File]::WriteAllText((Join-Path $ReviewLogs ($Label + '.log')), $output)
        [pscustomobject]@{ Label=$Label; ExitCode=$p.ExitCode; Output=$output }
    } finally {
        if ($started -and -not $p.HasExited) { & $killTree }
        $p.Dispose()
    }
}
function Write-ReviewDefenderHealthDiagnostics {
    param([string]$Label)
    # Read status only after a terminal scan block. Diagnostic errors must not
    # replace the original gate failure or change Defender/service settings.
    try {
        $health=[ordered]@{ CollectedAt=(Get-Date).ToString('o'); ComputerStatus=[ordered]@{}; Services=@() }
        try {
            $status=Get-MpComputerStatus -ErrorAction Stop
            foreach($field in @('AMServiceEnabled','AntivirusEnabled','AntispywareEnabled',
                'BehaviorMonitorEnabled','IoavProtectionEnabled','NISEnabled',
                'OnAccessProtectionEnabled','RealTimeProtectionEnabled','IsTamperProtected')) {
                $property=if($null -ne $status){$status.PSObject.Properties[$field]}else{$null}
                $health.ComputerStatus[$field]=if($null -ne $property -and $property.Value -is [bool]){$property.Value}else{$null}
            }
        } catch { $health['ComputerStatusError']=$_.Exception.Message }
        foreach($name in @('WinDefend','WdNisSvc','MdCoreSvc')) {
            try {
                $service=Get-Service -Name $name -ErrorAction Stop
                $health.Services+=@{Name=$name;Status=$service.Status.ToString();StartType=$service.StartType.ToString()}
            } catch { $health.Services+=@{Name=$name;Error=$_.Exception.Message} }
        }
        $summary=$health | ConvertTo-Json -Depth 5
        [IO.File]::WriteAllText((Join-Path $ReviewLogs ($Label+'-defender-health.log')),$summary)
        Write-Output ('Read-only Defender health after scan block: '+$summary)
    } catch { Write-Output ('Read-only Defender health diagnostics unavailable: '+$_.Exception.Message) }
}
function Assert-ReviewScan {
    param([string]$Path, [string]$Label)
    $Path = [IO.Path]::GetFullPath($Path)
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) { throw "Missing scan input: $Path" }
    $before = (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash
    $receipt = Join-Path $ReviewLogs ($Label + '-scan.sha256')
    if (Test-Path -LiteralPath $receipt -PathType Leaf) { Remove-Item -LiteralPath $receipt }
    if ($env:AIPROJECTS_SKIP_DEFENDER_SCAN -eq '1') {
        $skipContext = if ($env:GITHUB_ACTIONS -eq 'true') { 'on GitHub-hosted runner' } else { 'locally' }
        $skipMessage = "WARNING: Skipping Windows Defender scan $skipContext (AIPROJECTS_SKIP_DEFENDER_SCAN=1): $Label"
        Write-Output $skipMessage
        $skipLog = Join-Path $ReviewLogs ($Label + '-scan-skipped.log')
        [IO.File]::WriteAllText($skipLog, "SKIPPED  $before  $Path`n$skipMessage`n")
        return
    }
    # Retain the earliest start across retries so an intervening detection can
    # never disappear from this operation's inspection window.
    $scanStart = Get-Date
    $programData = if ($env:ProgramData) { $env:ProgramData } else { 'C:\ProgramData' }
    $platformRoot = Join-Path $programData 'Microsoft\Windows Defender\Platform'
    $platform = if (Test-Path -LiteralPath $platformRoot -PathType Container) {
        Get-ChildItem -LiteralPath $platformRoot -Directory |
            Where-Object { Test-Path -LiteralPath (Join-Path $_.FullName 'MpCmdRun.exe') -PathType Leaf } |
            ForEach-Object {
                $parsedVersion = $null
                if ([version]::TryParse(($_.Name -split '-', 2)[0], [ref]$parsedVersion)) {
                    [pscustomobject]@{ Directory = $_; Version = $parsedVersion }
                }
            } |
            Sort-Object Version -Descending |
            Select-Object -First 1 -ExpandProperty Directory
    }
    $programFiles = if ($env:ProgramFiles) { $env:ProgramFiles } else { 'C:\Program Files' }
    $scanner = if ($null -ne $platform) {
        Join-Path $platform.FullName 'MpCmdRun.exe'
    } else {
        Join-Path $programFiles 'Windows Defender\MpCmdRun.exe'
    }
    if (-not (Test-Path -LiteralPath $scanner -PathType Leaf)) {
        throw "Windows Defender scanner (MpCmdRun.exe) not found; stage blocked: $Label"
    }
    $assertInput = {
        if (-not (Test-Path -LiteralPath $Path -PathType Leaf) -or
            (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash -ne $before) {
            throw "Changed/missing scan input; stage blocked: $Label"
        }
    }
    $audit = [Text.StringBuilder]::new()
    $null = $audit.AppendLine('Earliest scan start: ' + $scanStart.ToString('o'))
    $legacyLog = Join-Path $ReviewLogs ($Label + '-defender.log')
    [IO.File]::WriteAllText($legacyLog,$audit.ToString())
    for ($attempt=1; $attempt -le 3; ++$attempt) {
        & $assertInput
        $attemptLabel = $Label + '-defender-attempt-' + $attempt
        try {
            $scan = Invoke-ReviewProcess -File $scanner -Parameters @('-Scan','-ScanType','3','-File',$Path) -Label $attemptLabel -Seconds 180
        } catch { & $assertInput; throw }
        Write-Output $scan.Output.Trim()
        & $assertInput
        $inspectionSucceeded=$false; $inspectionError=''; $inspectionExitCode=0; $detections=@()
        try {
            $resourcePattern = '(?i)(?:^|[:_\s])' + [regex]::Escape($Path) + '(?:$|->)'
            $detections = @(Get-MpThreatDetection -ErrorAction Stop | Where-Object {
                $_.InitialDetectionTime -ge $scanStart.AddSeconds(-5) -and
                ($_.Resources | Where-Object { $_ -and $_ -match $resourcePattern })
            })
            $inspectionSucceeded=$true
        } catch {
            $inspectionError=$_.ToString(); $inspectionExitCode=$_.Exception.HResult
        }
        & $assertInput
        $pathExcluded = Test-ReviewScanPathExcluded -Path $Path
        $decision = Get-ReviewScanDecision -Attempt $attempt -ScanExitCode $scan.ExitCode -ScanOutput $scan.Output `
            -InspectionSucceeded $inspectionSucceeded -InspectionExitCode $inspectionExitCode -InspectionError $inspectionError `
            -InputUnchanged $true -DetectedThreat ($detections.Count -gt 0) -PathExcluded $pathExcluded
        $status = 'Attempt=' + $attempt + '; scanExit=' + $scan.ExitCode + '; freshInspection=' + $inspectionSucceeded +
            '; matchingDetections=' + $detections.Count + '; action=' + $decision.Action + '; ' + $decision.Reason
        if ($inspectionError) { $status += "`n" + $inspectionError }
        [IO.File]::WriteAllText((Join-Path $ReviewLogs ($attemptLabel + '-inspection.log')), $status)
        $null = $audit.AppendLine($status).AppendLine($scan.Output)
        [IO.File]::WriteAllText($legacyLog,$audit.ToString())
        if ($decision.Action -eq 'Pass' -or $decision.Action -eq 'Warn') {
            & $assertInput
            if ($decision.Action -eq 'Warn') {
                Write-Output ("WARNING: $($decision.Reason) Continuing without hard-failing local validation: $Label")
            }
            [IO.File]::WriteAllText($receipt, $before + '  ' + $Path)
            return
        }
        if ($decision.Action -ne 'Retry') {
            Write-ReviewDefenderHealthDiagnostics -Label $Label
            throw ($decision.Reason + " Stage blocked: $Label")
        }
        Write-Output ("Defender RPC unavailable; retrying scan in $($decision.DelaySeconds) second(s) (attempt $attempt of 3).")
        Start-Sleep -Seconds $decision.DelaySeconds
        & $assertInput
    }
    throw "Scan did not complete; stage blocked: $Label"
}
