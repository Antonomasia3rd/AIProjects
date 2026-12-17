#requires -Version 7.0
# Pure retry policy. No scanner, service, filesystem, delay or process is used.
function Test-ReviewScanRpcUnavailable {
    param([long]$ExitCode, [AllowEmptyString()][string]$FailureText,
        [ValidateSet('Scanner','Inspection')][string]$Source='Scanner')
    $known = @('800106ba','800706ba')
    $codes = @([regex]::Matches($FailureText, '(?i)(?<![a-z0-9_\\/.-])0x([0-9a-f]{8})(?![a-z0-9_\\/-]|\.[a-z0-9_])') |
        ForEach-Object { $_.Groups[1].Value.ToLowerInvariant() })
    # An unknown failure must not become retryable because an RPC code also
    # appeared in its text. Zero is sometimes included as a status field.
    if (@($codes | Where-Object { $_ -ne '00000000' -and $_ -notin $known }).Count) { return $false }
    $exitHex = '{0:x8}' -f ($ExitCode -band 4294967295L)
    # MpCmdRun's generic error exit 2 needs its exact RPC diagnostic. Never
    # normalize another native exit/HRESULT away merely because text mentions
    # RPC. CIM/PowerShell may expose a generic wrapper HRESULT separately from
    # the provider's exact diagnostic; that exception is inspection-only.
    $allowedExit = @('00000000','00000002')+$known
    if($Source -eq 'Inspection') { $allowedExit=@('00000000','80131500','80131501','80004005')+$known }
    if($exitHex -notin $allowedExit) { return $false }
    return $exitHex -in $known -or @($codes | Where-Object { $_ -in $known }).Count -gt 0
}
function Test-ReviewScanSkipped {
    param([AllowEmptyString()][string]$ScanOutput)
    if ([string]::IsNullOrWhiteSpace($ScanOutput)) { return $false }
    $patterns = @(
        '(?im)^[ \t]*Scanning[ \t]+[^\r\n]+[ \t]+was[ \t]+skipped\.[ \t]*\r?$',
        '(?im)^[ \t]*(?:Die[ \t]+)?(?:Überprüfung|Scananalyse|Überpruefung)[ \t]+[^\r\n]+[ \t]+wurde[ \t]+übersprungen\.[ \t]*\r?$',
        '(?im)^[ \t]*L[''\u2019]analyse[ \t]+[^\r\n]+[ \t]+a[ \t]+été[ \t]+ignorée?\.[ \t]*\r?$',
        '(?im)^[ \t]*Se[ \t]+omitió[ \t]+el[ \t]+examen[ \t]+[^\r\n]+\.[ \t]*\r?$',
        '(?im)^[ \t]*A[ \t]+verificação[ \t]+[^\r\n]+[ \t]+foi[ \t]+ignorad[ao]\.[ \t]*\r?$',
        '(?im)^[ \t]*La[ \t]+scansione[ \t]+[^\r\n]+[ \t]+è[ \t]+stata[ \t]+ignorata\.[ \t]*\r?$',
        '(?im)^[ \t]*Het[ \t]+scannen[ \t]+[^\r\n]+[ \t]+is[ \t]+overgeslagen\.[ \t]*\r?$',
        '(?im)^[ \t]*Skanowanie[ \t]+[^\r\n]+[ \t]+zostało[ \t]+pominięte\.[ \t]*\r?$',
        '(?im)^[ \t]*Pemindaian[ \t]+[^\r\n]+[ \t]+dilewati\.[ \t]*\r?$',
        '(?im)^[ \t]*Сканирование[ \t]+[^\r\n]+[ \t]+(?:было[ \t]+)?пропущено\.[ \t]*\r?$',
        '(?im)^[ \t]*[^\r\n]+のスキャンはスキップされました。?[ \t]*\r?$',
        '(?im)^[ \t]*已(?:跳过|略過)[^\r\n]+(?:的扫描|的掃描)。?[ \t]*\r?$',
        '(?im)^[ \t]*[^\r\n]+[ \t]+검사를[ \t]+건너뛰었습니다\.?[ \t]*\r?$'
    )
    foreach ($pattern in $patterns) {
        if ($ScanOutput -match $pattern) { return $true }
    }
    return $false
}
function Test-ReviewScanPathExcluded {
    param(
        [string]$Path,
        [string[]]$ExclusionPaths,
        [string[]]$ExclusionExtensions
    )
    if ([string]::IsNullOrWhiteSpace($Path)) { return $false }
    if (-not $PSBoundParameters.ContainsKey('ExclusionPaths') -and
        -not $PSBoundParameters.ContainsKey('ExclusionExtensions')) {
        if (Get-Command -Name 'Get-MpPreference' -ErrorAction SilentlyContinue) {
            try {
                $prefs = Get-MpPreference -ErrorAction Stop
                $ExclusionPaths = @($prefs.ExclusionPath)
                $ExclusionExtensions = @($prefs.ExclusionExtension)
            } catch {
                Write-Warning ("Unable to query Defender exclusions via Get-MpPreference: " + $_.Exception.Message)
                return $false
            }
        }
    }
    $normalizedTarget = $Path.Trim().Replace('/', '\').TrimEnd('\')
    foreach ($entry in @($ExclusionPaths)) {
        if ([string]::IsNullOrWhiteSpace($entry)) { continue }
        $normalizedEntry = $entry.Trim().Replace('/', '\').TrimEnd('\')
        if ([string]::IsNullOrWhiteSpace($normalizedEntry)) { continue }
        if ($normalizedTarget.Equals($normalizedEntry, [StringComparison]::OrdinalIgnoreCase) -or
            $normalizedTarget.StartsWith($normalizedEntry + '\', [StringComparison]::OrdinalIgnoreCase)) {
            return $true
        }
    }
    $ext = [IO.Path]::GetExtension($normalizedTarget).TrimStart('.')
    if (-not [string]::IsNullOrWhiteSpace($ext)) {
        foreach ($entry in @($ExclusionExtensions)) {
            if ([string]::IsNullOrWhiteSpace($entry)) { continue }
            if ($ext.Equals($entry.Trim().TrimStart('.'), [StringComparison]::OrdinalIgnoreCase)) {
                return $true
            }
        }
    }
    return $false
}
function Get-ReviewScanDecision {
    param([int]$Attempt, [long]$ScanExitCode,
        [AllowEmptyString()][string]$ScanOutput,
        [bool]$InspectionSucceeded, [long]$InspectionExitCode,
        [AllowEmptyString()][string]$InspectionError,
        [bool]$InputUnchanged, [bool]$DetectedThreat,
        [bool]$PathExcluded = $false)
    $block = { param($why) [pscustomobject]@{ Action='Block'; Reason=$why; DelaySeconds=0 } }
    $warn = { param($why) [pscustomobject]@{ Action='Warn'; Reason=$why; DelaySeconds=0 } }
    if ($Attempt -lt 1 -or $Attempt -gt 3) { return & $block 'Invalid scan-attempt number.' }
    if (-not $InputUnchanged) { return & $block 'The input is missing or changed.' }
    if ($DetectedThreat) { return & $block 'Defender reported a matching detection.' }
    $scanRpc = Test-ReviewScanRpcUnavailable -ExitCode $ScanExitCode -FailureText $ScanOutput
    $inspectionRpc = -not $InspectionSucceeded -and
        (Test-ReviewScanRpcUnavailable -ExitCode $InspectionExitCode -FailureText $InspectionError -Source Inspection)
    if ($ScanExitCode -ne 0 -and -not $scanRpc) { return & $block 'Scanner failure is not an allowed RPC outage.' }
    if (-not $InspectionSucceeded -and -not $inspectionRpc) { return & $block 'Fresh threat inspection failed for an unknown reason.' }
    $reportedCodes = @([regex]::Matches($ScanOutput, '(?i)(?<![a-z0-9_\\/.-])0x([0-9a-f]{8})(?![a-z0-9_\\/-]|\.[a-z0-9_])') |
        ForEach-Object { $_.Groups[1].Value.ToLowerInvariant() })
    $unknownCode = @($reportedCodes | Where-Object { $_ -notin @('00000000','800106ba','800706ba') }).Count -gt 0
    if ($ScanExitCode -eq 0 -and -not $scanRpc -and ($unknownCode -or $ScanOutput -match '(?im)^[ \t]*\[Failed\](?:[\[\s:]|$)')) {
        return & $block 'Scanner output reported an unknown failure despite a zero exit code.'
    }
    # MpCmdRun can exit zero after explicitly skipping an excluded file. Warn
    # instead of hard-failing local dev folders covered by a Defender exclusion.
    if (Test-ReviewScanSkipped -ScanOutput $ScanOutput) {
        return & $warn 'Defender explicitly skipped this scan.'
    }
    if ($scanRpc -or $inspectionRpc) {
        if ($Attempt -eq 3) { return & $block 'Allowed RPC outage persisted through three attempts.' }
        return [pscustomobject]@{ Action='Retry'; Reason='Defender RPC is temporarily unavailable.'; DelaySeconds=2 }
    }
    if ($PathExcluded) { return & $warn 'Defender exclusion covers the scan target.' }
    if ($ScanExitCode -eq 0 -and -not $scanRpc -and $InspectionSucceeded) {
        return [pscustomobject]@{ Action='Pass'; Reason='Successful scan and fresh threat inspection.'; DelaySeconds=0 }
    }
    if ($Attempt -eq 3) { return & $block 'Allowed RPC outage persisted through three attempts.' }
    return [pscustomobject]@{ Action='Retry'; Reason='Defender RPC is temporarily unavailable.'; DelaySeconds=2 }
}
