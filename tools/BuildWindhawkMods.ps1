#requires -Version 7.0
<#
.SYNOPSIS
Bundles Windhawk mod templates (*.wh.src.cpp) and shared dependencies/WindhawkCommon/*.h
headers into self-contained single-file *.wh.cpp artifacts.

.DESCRIPTION
Expands explicit `// @include-dep "dependencies/..."` directives (as well as
`#include` directives targeting `dependencies/WindhawkCommon/...`) into standalone
single-file `.wh.cpp` mods under legacy/WindhawkMods so Windhawk users and
tools/TestWindhawkModsCompile.ps1 continue to consume single-file mods directly.

Use -Check (or -CheckSync) in CI to verify that every template's generated
`.wh.cpp` artifact is up to date without modifying files on disk.
#>
[CmdletBinding()]
param(
    [string]$SourceDir = '',
    [string]$OutputDir = '',
    [string[]]$TemplatePaths = @(),
    [string[]]$ModIds = @(),
    [string]$ModFilter = '',
    [Alias('CheckSync')]
    [switch]$Check
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$depsRoot = [IO.Path]::GetFullPath((Join-Path $repoRoot 'dependencies'))
$windhawkCommonRoot = [IO.Path]::GetFullPath((Join-Path $depsRoot 'WindhawkCommon'))

if ([string]::IsNullOrWhiteSpace($SourceDir)) {
    $SourceDir = Join-Path $repoRoot 'legacy\WindhawkMods\src'
}
if ([string]::IsNullOrWhiteSpace($OutputDir)) {
    $OutputDir = Join-Path $repoRoot 'legacy\WindhawkMods'
}

$utf8NoBom = [Text.UTF8Encoding]::new($false)

function Normalize-RepoRelativePath {
    param([string]$FullPath)

    $rel = [IO.Path]::GetRelativePath($repoRoot, $FullPath)
    return $rel.Replace('\', '/')
}

function Test-PathUnderDirectory {
    param(
        [string]$CandidatePath,
        [string]$BaseDir
    )

    $fullCandidate = [IO.Path]::GetFullPath($CandidatePath)
    $fullBase = [IO.Path]::GetFullPath($BaseDir).TrimEnd([IO.Path]::DirectorySeparatorChar, [IO.Path]::AltDirectorySeparatorChar) + [IO.Path]::DirectorySeparatorChar
    return $fullCandidate.StartsWith($fullBase, [StringComparison]::OrdinalIgnoreCase)
}

function Resolve-DependencyPath {
    param(
        [string]$RawInclude,
        [string]$CurrentFilePath,
        [bool]$AllowRelativeToCurrent
    )

    $trimmed = $RawInclude.Trim()
    if ([string]::IsNullOrWhiteSpace($trimmed)) {
        throw "Empty dependency include path in $CurrentFilePath"
    }

    $normalized = $trimmed.Replace('/', [IO.Path]::DirectorySeparatorChar)
    $candidate = $null

    if ($AllowRelativeToCurrent) {
        $currentDir = [IO.Path]::GetDirectoryName($CurrentFilePath)
        $fromCurrent = [IO.Path]::GetFullPath((Join-Path $currentDir $normalized))
        if (Test-Path -LiteralPath $fromCurrent -PathType Leaf) {
            $candidate = $fromCurrent
        }
    }

    if (-not $candidate) {
        $fromRepo = [IO.Path]::GetFullPath((Join-Path $repoRoot $normalized))
        if (Test-Path -LiteralPath $fromRepo -PathType Leaf) {
            $candidate = $fromRepo
        }
    }

    if (-not $candidate) {
        throw "Dependency '$RawInclude' referenced by '$CurrentFilePath' was not found."
    }

    if (-not (Test-PathUnderDirectory -CandidatePath $candidate -BaseDir $depsRoot)) {
        throw "Dependency '$RawInclude' resolved outside dependencies/: $candidate"
    }

    return $candidate
}

function Expand-SourceLines {
    param(
        [string]$FilePath,
        [bool]$IsDependency,
        [System.Collections.Generic.HashSet[string]]$InlinedSet,
        [System.Collections.Generic.HashSet[string]]$ActiveStack
    )

    $fullPath = [IO.Path]::GetFullPath($FilePath)
    if (-not $ActiveStack.Add($fullPath)) {
        throw "Circular dependency include detected involving: $fullPath"
    }

    $output = New-Object System.Collections.Generic.List[string]
    try {
        $rawText = [IO.File]::ReadAllText($fullPath, $utf8NoBom).TrimStart([char]0xFEFF)
        $lines = $rawText -split "\r?\n"

        foreach ($line in $lines) {
            if ($IsDependency -and $line -match '^\s*#\s*pragma\s+once\s*$') {
                continue
            }

            $depPath = $null
            if ($line -match '^\s*//\s*@include-dep\s+"([^"]+)"\s*$') {
                $depPath = Resolve-DependencyPath -RawInclude $Matches[1] -CurrentFilePath $fullPath -AllowRelativeToCurrent:$false
            } elseif ($line -match '^\s*#\s*include\s+"([^"]+)"\s*$') {
                $incTarget = $Matches[1]
                if ($incTarget -match '(?:^|[\\/])dependencies[\\/]WindhawkCommon[\\/]') {
                    $resolved = Resolve-DependencyPath -RawInclude $incTarget -CurrentFilePath $fullPath -AllowRelativeToCurrent:$true
                    if (Test-PathUnderDirectory -CandidatePath $resolved -BaseDir $windhawkCommonRoot) {
                        $depPath = $resolved
                    }
                }
            }

            if ($depPath) {
                $relDep = Normalize-RepoRelativePath -FullPath $depPath
                if ($InlinedSet.Add($depPath)) {
                    $output.Add("// === BEGIN INLINED DEPENDENCY: $relDep ===")
                    $expandedDep = Expand-SourceLines -FilePath $depPath -IsDependency:$true -InlinedSet $InlinedSet -ActiveStack $ActiveStack
                    foreach ($depLine in $expandedDep) {
                        $output.Add($depLine)
                    }
                    $output.Add("// === END INLINED DEPENDENCY: $relDep ===")
                }
                continue
            }

            $output.Add($line)
        }
    } finally {
        $null = $ActiveStack.Remove($fullPath)
    }

    return ,$output
}

function Render-BundledMod {
    param([string]$TemplatePath)

    $fullTemplate = [IO.Path]::GetFullPath($TemplatePath)
    $relTemplate = Normalize-RepoRelativePath -FullPath $fullTemplate

    $inlinedSet = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
    $activeStack = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
    $lines = Expand-SourceLines -FilePath $fullTemplate -IsDependency:$false -InlinedSet $inlinedSet -ActiveStack $activeStack

    $bannerLines = @(
        "// Auto-generated by tools/BuildWindhawkMods.ps1 from $relTemplate.",
        "// Do not edit this generated .wh.cpp directly; edit the template or dependencies/WindhawkCommon/*.h and re-run tools/BuildWindhawkMods.ps1."
    )

    $finalLines = New-Object System.Collections.Generic.List[string]
    $insertedBanner = $false
    foreach ($line in $lines) {
        $finalLines.Add($line)
        if (-not $insertedBanner -and $line -match '^\s*//\s*==/WindhawkMod==\s*$') {
            foreach ($b in $bannerLines) {
                $finalLines.Add($b)
            }
            $insertedBanner = $true
        }
    }

    if (-not $insertedBanner) {
        throw "Template '$TemplatePath' is missing a valid // ==/WindhawkMod== metadata block."
    }

    # Trim redundant trailing empty lines and guarantee a single trailing CRLF.
    while ($finalLines.Count -gt 0 -and $finalLines[$finalLines.Count - 1] -eq '') {
        $finalLines.RemoveAt($finalLines.Count - 1)
    }

    return (($finalLines -join "`r`n") + "`r`n")
}

function Get-OutputFileName {
    param([string]$TemplatePath)

    $name = [IO.Path]::GetFileName($TemplatePath)
    if ($name -notmatch '\.wh\.src\.cpp$') {
        throw "Template filename '$name' must end with '.wh.src.cpp'."
    }
    return ($name -replace '\.wh\.src\.cpp$', '.wh.cpp')
}

$templates = New-Object System.Collections.Generic.List[string]
$explicitMode = $TemplatePaths.Count -gt 0
$hasModIds = $ModIds.Count -gt 0
$hasModFilter = -not [string]::IsNullOrWhiteSpace($ModFilter)

if ($explicitMode) {
    foreach ($tp in $TemplatePaths) {
        if ([string]::IsNullOrWhiteSpace($tp)) { continue }
        $resolved = if ([IO.Path]::IsPathRooted($tp)) { $tp } else { Join-Path $repoRoot $tp }
        if (-not (Test-Path -LiteralPath $resolved -PathType Leaf)) {
            throw "Template file not found: $tp"
        }
        $templates.Add((Resolve-Path -LiteralPath $resolved).Path)
    }
} elseif ($hasModIds) {
    foreach ($rawId in $ModIds) {
        if ([string]::IsNullOrWhiteSpace($rawId)) { continue }
        $norm = $rawId.Trim() -replace '\.wh(?:\.src)?\.cpp$', ''
        if ($norm -notlike 'local@*') { $norm = "local@$norm" }
        $candidate = Join-Path $SourceDir "$norm.wh.src.cpp"
        if (-not (Test-Path -LiteralPath $candidate -PathType Leaf)) {
            throw "Windhawk mod template not found for '$rawId': $candidate"
        }
        $templates.Add((Resolve-Path -LiteralPath $candidate).Path)
    }
} elseif (Test-Path -LiteralPath $SourceDir -PathType Container) {
    $effectiveFilter = if ($hasModFilter -and $ModFilter -notmatch '[*?]') { "*$ModFilter*" } else { $ModFilter }
    Get-ChildItem -LiteralPath $SourceDir -Filter '*.wh.src.cpp' -File | Sort-Object Name | ForEach-Object {
        if (-not $hasModFilter -or $_.Name -like $effectiveFilter) {
            $templates.Add($_.FullName)
        }
    }
}

if ($templates.Count -eq 0) {
    if ($explicitMode -or $hasModIds -or $hasModFilter) {
        Write-Host "No matching Windhawk mod templates found for supplied filter/parameters." -ForegroundColor Red
        exit 1
    }
    Write-Host "No Windhawk mod templates (*.wh.src.cpp) found in '$SourceDir'; nothing to bundle."
    exit 0
}

if (-not $Check -and -not (Test-Path -LiteralPath $OutputDir -PathType Container)) {
    New-Item -ItemType Directory -Path $OutputDir -Force | Out-Null
}

$outOfSync = New-Object System.Collections.Generic.List[string]
$updatedCount = 0
$unchangedCount = 0

foreach ($templatePath in $templates) {
    $outName = Get-OutputFileName -TemplatePath $templatePath
    $outPath = Join-Path $OutputDir $outName
    $rendered = Render-BundledMod -TemplatePath $templatePath

    $existing = $null
    if (Test-Path -LiteralPath $outPath -PathType Leaf) {
        $existing = [IO.File]::ReadAllText($outPath, $utf8NoBom)
    }

    $renderedNorm = $rendered.Replace("`r`n", "`n")
    $existingNorm = if ($null -ne $existing) { $existing.Replace("`r`n", "`n") } else { $null }

    if ($Check) {
        $expectedId = $outName -replace '^local@', '' -replace '\.wh\.cpp$', ''
        $idMatch = [regex]::Match($renderedNorm, '(?m)^//\s*@id\s+(\S+)')
        $headerId = if ($idMatch.Success) { $idMatch.Groups[1].Value } else { '' }
        $settingsMatch = [regex]::Match($renderedNorm, '(?s)//\s*==WindhawkModSettings==\s*\n/\*(.*?)\*/\s*\n//\s*==/WindhawkModSettings==')
        $templateRaw = [IO.File]::ReadAllText($templatePath, $utf8NoBom)
        $usesFileLog = [regex]::IsMatch($templateRaw, '(?i)wh_file_log\.h')
        $yamlViolation = $null
        if ($settingsMatch.Success) {
            $yamlBody = $settingsMatch.Groups[1].Value
            if ([regex]::IsMatch($yamlBody, '(?mi)^-\s*enabled\s*:')) {
                $yamlViolation = "forbidden top-level 'enabled' master switch in WindhawkModSettings"
            } elseif ([regex]::IsMatch($yamlBody, '(?mi)dbgmini')) {
                $yamlViolation = "forbidden DbgMini logging toggle in WindhawkModSettings"
            } elseif ($usesFileLog -and -not [regex]::IsMatch($yamlBody, '(?ms)^-\s*diagnostics\s*:\s*\n(?:(?:[ \t]+.*|)\n)*?[ \t]+-\s*fileLogging\s*:')) {
                $yamlViolation = "uses wh_file_log.h but missing diagnostics.fileLogging in WindhawkModSettings"
            }
        } elseif ($usesFileLog) {
            $yamlViolation = "uses wh_file_log.h but missing WindhawkModSettings block declaring diagnostics.fileLogging"
        }
        if ($null -eq $existingNorm) {
            $outOfSync.Add("$outName (missing generated output at $outPath)")
        } elseif (-not [String]::Equals($existingNorm, $renderedNorm, [StringComparison]::Ordinal)) {
            $outOfSync.Add("$outName (out of sync with $(Normalize-RepoRelativePath -FullPath $templatePath))")
        } elseif (-not [String]::Equals($headerId, $expectedId, [StringComparison]::Ordinal)) {
            $outOfSync.Add("$outName (header @id '$headerId' does not match filename id '$expectedId')")
        } elseif ($null -ne $yamlViolation) {
            $outOfSync.Add("$outName ($yamlViolation)")
        } else {
            $unchangedCount++
            Write-Host "OK: $outName is in sync."
        }
    } else {
        if ($null -ne $existing -and [String]::Equals($existing, $rendered, [StringComparison]::Ordinal)) {
            $unchangedCount++
            Write-Host "Unchanged: $outName"
        } else {
            [IO.File]::WriteAllText($outPath, $rendered, $utf8NoBom)
            $updatedCount++
            Write-Host "Generated: $outName"
        }
    }
}

$missingTemplates = New-Object System.Collections.Generic.List[string]
if ($Check -and -not $explicitMode -and -not $hasModIds -and -not $hasModFilter -and (Test-Path -LiteralPath $OutputDir -PathType Container)) {
    $expectedOutputs = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
    foreach ($templatePath in $templates) {
        $null = $expectedOutputs.Add((Get-OutputFileName -TemplatePath $templatePath))
    }
    Get-ChildItem -LiteralPath $OutputDir -Filter '*.wh.cpp' -File | Sort-Object Name | ForEach-Object {
        if (-not $expectedOutputs.Contains($_.Name)) {
            $missingTemplates.Add("$($_.Name) (no matching template in $(Normalize-RepoRelativePath -FullPath $SourceDir))")
        }
    }
}

if ($Check) {
    Write-Host ""
    Write-Host "Windhawk bundle sync check: $unchangedCount in sync, $($outOfSync.Count) out of sync, $($missingTemplates.Count) missing template(s)."
    if ($outOfSync.Count -gt 0) {
        Write-Host "Out-of-sync Windhawk mod(s):" -ForegroundColor Red
        foreach ($item in $outOfSync) {
            Write-Host "  - $item" -ForegroundColor Red
        }
        Write-Host "Run tools/BuildWindhawkMods.ps1 to regenerate." -ForegroundColor Yellow
    }
    if ($missingTemplates.Count -gt 0) {
        Write-Host "Windhawk mod(s) missing a source template:" -ForegroundColor Red
        foreach ($item in $missingTemplates) {
            Write-Host "  - $item" -ForegroundColor Red
        }
        Write-Host "Create a matching *.wh.src.cpp template under legacy/WindhawkMods/src/ and re-run tools/BuildWindhawkMods.ps1." -ForegroundColor Yellow
    }
    if ($outOfSync.Count -gt 0 -or $missingTemplates.Count -gt 0) {
        exit 1
    }
} else {
    Write-Host ""
    Write-Host "Windhawk bundle summary: $updatedCount generated/updated, $unchangedCount unchanged."
}
