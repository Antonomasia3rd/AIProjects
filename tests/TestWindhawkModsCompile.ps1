#requires -Version 7.0
<#
.SYNOPSIS
Compiles Windhawk mods under legacy/WindhawkMods using Windhawk's exact Clang/MinGW toolchain.

.DESCRIPTION
Parses each mod's // ==WindhawkMod== metadata (@id, @version, @architecture,
@compilerOptions), compiles and links every target architecture into a temporary
DLL using Windhawk's bundled clang++.exe, windhawk_api.h, and windhawk.lib, and
checks for MSVCRT-incompatible format specifiers (%zu/%ll*) that crash Windows 8.0.
#>
[CmdletBinding()]
param(
    [string]$WindhawkDir = '',
    [string]$ModsDir = '',
    [string[]]$ModPaths = @(),
    [string]$ModFilter = '',
    [switch]$SkipFormatCheck,
    [switch]$IncludeArm64,
    [string[]]$ArchFilter = @()
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if ([string]::IsNullOrWhiteSpace($ModsDir)) {
    $ModsDir = Join-Path $repoRoot 'legacy\WindhawkMods'
}

function Resolve-WindhawkToolchain {
    param([string]$HintDir)

    $candidates = @()
    if (-not [string]::IsNullOrWhiteSpace($HintDir)) {
        $candidates += $HintDir
    }
    if ([string]::IsNullOrWhiteSpace($HintDir)) {
        $windhawkEnv = [Environment]::GetEnvironmentVariable('WINDHAWK_DIR')
        if (-not [string]::IsNullOrWhiteSpace($windhawkEnv)) {
            $candidates += $windhawkEnv
        }
        $candidates += @(
            'C:\Program Files\Windhawk',
            'D:\Program Files\Windhawk'
        )
        $localAppData = [Environment]::GetEnvironmentVariable('LOCALAPPDATA')
        if (-not [string]::IsNullOrWhiteSpace($localAppData)) {
            $candidates += (Join-Path $localAppData 'Programs\Windhawk')
        }
    }

    foreach ($dir in $candidates) {
        if ([string]::IsNullOrWhiteSpace($dir) -or -not (Test-Path -LiteralPath $dir)) {
            continue
        }
        $clang = Join-Path $dir 'Compiler\bin\clang++.exe'
        $engineRoot = Join-Path $dir 'Engine'
        if (-not (Test-Path -LiteralPath $clang) -or -not (Test-Path -LiteralPath $engineRoot)) {
            continue
        }

        $engineDir = $null
        $iniPath = Join-Path $dir 'windhawk.ini'
        if (Test-Path -LiteralPath $iniPath) {
            $iniText = Get-Content -LiteralPath $iniPath -Raw -ErrorAction SilentlyContinue
            if ($iniText -match '(?m)^\s*EnginePath\s*=\s*(.+?)\s*$') {
                $candidateEngine = Join-Path $dir $Matches[1].Trim()
                if (Test-Path -LiteralPath $candidateEngine) {
                    $engineDir = $candidateEngine
                }
            }
        }
        $lib64 = if ($engineDir) { Join-Path $engineDir '64\windhawk.lib' } else { '' }
        $lib32 = if ($engineDir) { Join-Path $engineDir '32\windhawk.lib' } else { '' }
        $libArm64 = if ($engineDir) { Join-Path $engineDir 'arm64\windhawk.lib' } else { '' }
        if ([string]::IsNullOrWhiteSpace($lib64) -or -not (Test-Path -LiteralPath $lib64)) {
            $found64 = Get-ChildItem -LiteralPath $engineRoot -Filter 'windhawk.lib' -Recurse -File -ErrorAction SilentlyContinue |
                Where-Object { $_.Directory.Name -eq '64' } |
                Sort-Object FullName -Descending |
                Select-Object -First 1
            if ($found64) {
                $lib64 = $found64.FullName
                if (-not $engineDir) { $engineDir = $found64.Directory.Parent.FullName }
            }
        }
        if ([string]::IsNullOrWhiteSpace($lib32) -or -not (Test-Path -LiteralPath $lib32)) {
            $found32 = Get-ChildItem -LiteralPath $engineRoot -Filter 'windhawk.lib' -Recurse -File -ErrorAction SilentlyContinue |
                Where-Object { $_.Directory.Name -eq '32' } |
                Sort-Object FullName -Descending |
                Select-Object -First 1
            if ($found32) {
                $lib32 = $found32.FullName
                if (-not $engineDir) { $engineDir = $found32.Directory.Parent.FullName }
            }
        }
        if ([string]::IsNullOrWhiteSpace($libArm64) -or -not (Test-Path -LiteralPath $libArm64)) {
            $foundArm64 = Get-ChildItem -LiteralPath $engineRoot -Filter 'windhawk.lib' -Recurse -File -ErrorAction SilentlyContinue |
                Where-Object { $_.Directory.Name -eq 'arm64' } |
                Sort-Object FullName -Descending |
                Select-Object -First 1
            if ($foundArm64) {
                $libArm64 = $foundArm64.FullName
                if (-not $engineDir) { $engineDir = $foundArm64.Directory.Parent.FullName }
            }
        }
        $apiHeader = Get-ChildItem -LiteralPath $dir -Filter 'windhawk_api.h' -Recurse -File -ErrorAction SilentlyContinue |
            Sort-Object FullName -Descending |
            Select-Object -First 1
        $hasLib64 = -not [string]::IsNullOrWhiteSpace($lib64) -and (Test-Path -LiteralPath $lib64)
        $hasLib32 = -not [string]::IsNullOrWhiteSpace($lib32) -and (Test-Path -LiteralPath $lib32)
        $hasLibArm64 = -not [string]::IsNullOrWhiteSpace($libArm64) -and (Test-Path -LiteralPath $libArm64)
        if (-not $apiHeader -or (-not $hasLib64 -and -not $hasLib32 -and -not $hasLibArm64)) {
            continue
        }

        return [pscustomobject]@{
            Root      = $dir
            Clang     = $clang
            EngineDir = $engineDir
            ApiDir    = $apiHeader.DirectoryName
            Lib64     = $lib64
            Lib32     = $lib32
            LibArm64  = $libArm64
        }
    }

    throw "Windhawk toolchain not found. Pass -WindhawkDir <path> or set WINDHAWK_DIR."
}

function Split-CompilerArgs {
    param([string]$Raw)

    $result = New-Object System.Collections.Generic.List[string]
    if ([string]::IsNullOrWhiteSpace($Raw)) {
        return $result
    }
    $current = New-Object System.Text.StringBuilder
    $hasToken = $false
    $quote = [char]0
    for ($i = 0; $i -lt $Raw.Length; $i++) {
        $ch = $Raw[$i]
        if ($quote -eq [char]0) {
            if ([char]::IsWhiteSpace($ch)) {
                if ($hasToken) {
                    $result.Add($current.ToString())
                    $null = $current.Clear()
                    $hasToken = $false
                }
            } elseif ($ch -eq '"' -or $ch -eq '''') {
                $quote = $ch
                $hasToken = $true
            } else {
                $null = $current.Append($ch)
                $hasToken = $true
            }
        } elseif ($quote -eq '"') {
            if ($ch -eq '\' -and ($i + 1) -lt $Raw.Length -and $Raw[$i + 1] -eq '"') {
                $null = $current.Append('"')
                $i++
            } elseif ($ch -eq '"') {
                $quote = [char]0
            } else {
                $null = $current.Append($ch)
            }
        } else {
            if ($ch -eq '''') {
                $quote = [char]0
            } else {
                $null = $current.Append($ch)
            }
        }
    }
    if ($hasToken) {
        $result.Add($current.ToString())
    }
    return $result
}

function Parse-ModMetadata {
    param([string]$FilePath, [bool]$EnableArm64 = $false)

    $text = [IO.File]::ReadAllText($FilePath, [Text.UTF8Encoding]::new($false)).TrimStart([char]0xFEFF)
    if ($text -notmatch '(?m)^//\s*==WindhawkMod==') {
        return $null
    }
    $headerMatch = [regex]::Match($text, '(?ms)^//\s*==WindhawkMod==\s*(.*?)^//\s*==/WindhawkMod==')
    if (-not $headerMatch.Success) {
        throw "Malformed WindhawkMod header in $FilePath"
    }
    $header = $headerMatch.Groups[1].Value

    $id = [IO.Path]::GetFileNameWithoutExtension($FilePath) -replace '\.wh$', ''
    $version = '0.0.0'
    $archs = New-Object System.Collections.Generic.List[string]
    $compilerOpts = New-Object System.Collections.Generic.List[string]

    foreach ($line in ($header -split "\r?\n")) {
        if ($line -match '^//\s*@id\s+(.+?)\s*$') {
            $id = $Matches[1].Trim()
        } elseif ($line -match '^//\s*@version\s+(.+?)\s*$') {
            $version = $Matches[1].Trim()
        } elseif ($line -match '^//\s*@architecture\s+(.+?)\s*$') {
            $archs.Add($Matches[1].Trim().ToLowerInvariant())
        } elseif ($line -match '^//\s*@compilerOptions\s+(.+?)\s*$') {
            $compilerOpts.Add($Matches[1].Trim())
        }
    }

    $targets = New-Object System.Collections.Generic.List[string]
    if ($archs.Count -eq 0) {
        $targets.Add('x86-64')
        $targets.Add('x86')
        if ($EnableArm64) { $targets.Add('arm64') }
    } else {
        foreach ($a in $archs) {
            switch ($a) {
                'x86-64' {
                    if (-not $targets.Contains('x86-64')) { $targets.Add('x86-64') }
                    if ($EnableArm64 -and -not $targets.Contains('arm64')) { $targets.Add('arm64') }
                }
                'amd64' {
                    if (-not $targets.Contains('x86-64')) { $targets.Add('x86-64') }
                }
                'x86-64-avx2' { if (-not $targets.Contains('x86-64-avx2')) { $targets.Add('x86-64-avx2') } }
                'x86'         { if (-not $targets.Contains('x86'))    { $targets.Add('x86') } }
                'arm64'       { if ($EnableArm64 -and -not $targets.Contains('arm64')) { $targets.Add('arm64') } }
                default       { Write-Warning "Skipping unsupported @architecture '$a' in $FilePath" }
            }
        }
    }

    return [pscustomobject]@{
        FilePath        = $FilePath
        FileName        = [IO.Path]::GetFileName($FilePath)
        Id              = $id
        Version         = $version
        Targets         = $targets
        CompilerOptions = ($compilerOpts -join ' ')
        Text            = $text
    }
}

function Format-ClangStringMacro {
    param(
        [string]$Name,
        [string]$Value
    )

    $escapedValue = if ($null -eq $Value) { '' } else { $Value.Replace('\', '\\').Replace('"', '\"') }
    $definition = '-D' + $Name + '=L"' + $escapedValue + '"'
    $nativePassing = Get-Variable -Name 'PSNativeCommandArgumentPassing' -ValueOnly -ErrorAction SilentlyContinue
    $escapeQuotes = $PSVersionTable.PSVersion -lt [version]'7.3' -or $nativePassing -eq 'Legacy'
    if ($escapeQuotes) {
        return [regex]::Replace($definition, '(\\*)"', '$1$1\"')
    }
    return $definition
}

function Test-ForbiddenFormatSpecifiers {
    param([pscustomobject]$Mod)

    $violations = New-Object System.Collections.Generic.List[string]
    $strippedText = [regex]::Replace(
        $Mod.Text,
        '((?:u8|[LuU])?R"([^\s()\\]{0,16})\([\s\S]*?\)\2"|(?:u8|[LuU])?"(?:\\[\s\S]|[^"\\])*"|(?:u8|[LuU])?''(?:\\[\s\S]|[^''\\])*'')|//[^\r\n]*|/\*[\s\S]*?\*/',
        {
            param($m)
            if ($m.Groups[1].Success) { return $m.Groups[1].Value }
            return [regex]::Replace($m.Value, '[^\r\n]', ' ')
        }
    )
    $lines = $strippedText -split "\r?\n"
    $reportedLines = New-Object System.Collections.Generic.HashSet[int]
    $forbiddenSpec = '%(?:[-+ #0]*(?:\*|\d+)?(?:\.(?:\*|\d+))?)(?:z[duoxXi]|ll[duoxXi]|hh[duoxXi]|j[duoxXi]|t[duoxXi])'
    $stringPattern = '(?:u8|[LuU])?R"([^\s()\\]{0,16})\(([\s\S]*?)\)\1"|(?:u8|[LuU])?"((?:\\[\s\S]|[^"\\])*)"'
    foreach ($match in [regex]::Matches($strippedText, $stringPattern)) {
        $depth = 0
        $callee = ''
        $scanStart = [Math]::Max(0, $match.Index - 512)
        for ($i = $match.Index - 1; $i -ge $scanStart; $i--) {
            $ch = $strippedText[$i]
            if ($ch -eq ')') {
                $depth++
            } elseif ($ch -eq '(') {
                if ($depth -eq 0) {
                    $end = $i - 1
                    while ($end -ge 0 -and [char]::IsWhiteSpace($strippedText[$end])) { $end-- }
                    $start = $end
                    while ($start -ge 0 -and ($strippedText[$start] -match '[A-Za-z0-9_]')) { $start-- }
                    if ($end -gt $start) {
                        $callee = $strippedText.Substring($start + 1, $end - $start)
                    }
                    break
                }
                $depth--
            } elseif ($depth -eq 0 -and ($ch -eq ';' -or $ch -eq '{' -or $ch -eq '}')) {
                break
            }
        }
        if ($callee -notmatch '(?i)^(?:Wh_Log|ModLog|LogInfo|LogWarn|LogError|LogAlways|Logf|[A-Za-z0-9_]*(?:printf|scanf)[A-Za-z0-9_]*)$') {
            continue
        }
        $isRaw = $match.Groups[2].Success
        $bodyGroup = if ($isRaw) { $match.Groups[2] } else { $match.Groups[3] }
        $body = $bodyGroup.Value
        $scanPattern = if ($isRaw) { "%%|$forbiddenSpec" } else { "\\.|%%|$forbiddenSpec" }
        foreach ($specMatch in [regex]::Matches($body, $scanPattern)) {
            if ($specMatch.Value.StartsWith('%') -and $specMatch.Value -ne '%%') {
                $absIndex = $bodyGroup.Index + $specMatch.Index
                $lineNum = [regex]::Matches($strippedText.Substring(0, $absIndex), "\r?\n").Count + 1
                if ($reportedLines.Add($lineNum)) {
                    $violations.Add("$($Mod.FileName):${lineNum}: $($lines[$lineNum - 1].Trim())")
                }
            }
        }
    }
    return $violations
}

function Test-Arm64UnguardedX64Apis {
    param([pscustomobject]$Mod)

    $violations = New-Object System.Collections.Generic.List[string]
    if (-not $Mod.Targets.Contains('arm64')) {
        return $violations
    }
    $lines = $Mod.Text -split "\r?\n"
    $guardStack = New-Object System.Collections.Generic.List[string]
    $classifyGuard = {
        param([string]$Line)
        if ($Line -match '^#\s*(?:if|elif)\s+0\s*(?://.*)?$') { return 'disabled' }
        if ($Line -match '^#\s*ifndef\b') { return 'other' }
        if ($Line -match '_M_AMD64|_M_X64|__x86_64__' -and $Line -notmatch '!\s*defined\s*\(\s*(?:_M_AMD64|_M_X64|__x86_64__)' -and $Line -notmatch '_M_IX86|_M_ARM64|__aarch64__') { return 'x64' }
        return 'other'
    }
    for ($idx = 0; $idx -lt $lines.Count; $idx++) {
        $s = $lines[$idx].Trim()
        if ($s -match '^#\s*if(?:n?def)?\b') {
            $guardStack.Add((& $classifyGuard $s))
        } elseif ($s -match '^#\s*else\b') {
            if ($guardStack.Count -gt 0) { $guardStack[$guardStack.Count - 1] = 'other' }
        } elseif ($s -match '^#\s*elif\b') {
            if ($guardStack.Count -gt 0) { $guardStack[$guardStack.Count - 1] = (& $classifyGuard $s) }
        } elseif ($s -match '^#\s*endif\b') {
            if ($guardStack.Count -gt 0) { $guardStack.RemoveAt($guardStack.Count - 1) }
        }
        if ($s.StartsWith('//') -or $s.StartsWith('*')) { continue }
        if ($guardStack.Contains('disabled') -or $guardStack.Contains('x64')) { continue }
        if ($s -match '\b(?:RtlLookupFunctionEntry|EndAddress)\b') {
            $violations.Add("$($Mod.FileName):$($idx + 1): unguarded x64-only unwind API on arm64 target: $s")
        }
    }
    return $violations
}

$toolchain = Resolve-WindhawkToolchain -HintDir $WindhawkDir
Write-Host "Using Windhawk toolchain:"
Write-Host "  Clang:     $($toolchain.Clang)"
Write-Host "  EngineDir: $($toolchain.EngineDir)"

$failures = New-Object System.Collections.Generic.List[string]
$formatFailures = New-Object System.Collections.Generic.List[string]
$arm64GuardFailures = New-Object System.Collections.Generic.List[string]
$compiledCount = 0
$skippedByArchFilter = 0

$explicitModPaths = $ModPaths.Count -gt 0
$files = New-Object System.Collections.Generic.List[string]
if ($explicitModPaths) {
    foreach ($p in $ModPaths) {
        if ([string]::IsNullOrWhiteSpace($p)) { continue }
        $resolved = if ([IO.Path]::IsPathRooted($p)) { $p } else { Join-Path $repoRoot $p }
        if (Test-Path -LiteralPath $resolved -PathType Leaf) {
            $files.Add((Resolve-Path -LiteralPath $resolved).Path)
        } else {
            $failures.Add("$p : file not found")
        }
    }
} else {
    Get-ChildItem -LiteralPath $ModsDir -Filter '*.cpp' -File | Sort-Object Name | ForEach-Object {
        if ([string]::IsNullOrWhiteSpace($ModFilter) -or $_.Name -like $ModFilter) {
            $files.Add($_.FullName)
        }
    }
}

if ($files.Count -eq 0) {
    if ($explicitModPaths) {
        Write-Host "No valid Windhawk mod files found for supplied -ModPaths." -ForegroundColor Red
        foreach ($f in $failures) {
            Write-Host "  - $f" -ForegroundColor Red
        }
        exit 1
    }
    Write-Host "No Windhawk mod files selected."
    exit 0
}

$outRoot = Join-Path ([IO.Path]::GetTempPath()) ("windhawk-ci-" + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $outRoot -Force | Out-Null

try {
    foreach ($file in $files) {
        $mod = Parse-ModMetadata -FilePath $file -EnableArm64:$IncludeArm64
        if (-not $mod) {
            if ($explicitModPaths) {
                $failures.Add("$([IO.Path]::GetFileName($file)): missing // ==WindhawkMod== header")
            }
            continue
        }

        if (-not $SkipFormatCheck) {
            foreach ($v in (Test-ForbiddenFormatSpecifiers -Mod $mod)) {
                $formatFailures.Add($v)
            }
            foreach ($v in (Test-Arm64UnguardedX64Apis -Mod $mod)) {
                $arm64GuardFailures.Add($v)
            }
        }

        $extraArgs = Split-CompilerArgs -Raw $mod.CompilerOptions
        $hasStd = $false
        foreach ($a in $extraArgs) {
            if ($a -like '-std=*') { $hasStd = $true; break }
        }

        $activeTargets = $mod.Targets
        if ($ArchFilter.Count -gt 0) {
            $normalizedFilter = @($ArchFilter | ForEach-Object { $_.Trim().ToLowerInvariant() } | Where-Object { -not [string]::IsNullOrWhiteSpace($_) })
            $activeTargets = @($mod.Targets | Where-Object { $normalizedFilter -contains $_ })
            if ($activeTargets.Count -eq 0) {
                $skippedByArchFilter++
                continue
            }
        } elseif ($mod.Targets.Count -eq 0) {
            $failures.Add("$($mod.FileName): no supported @architecture targets remained to compile")
            continue
        }

        foreach ($target in $activeTargets) {
            $isArm64 = $target -eq 'arm64'
            $is64Bit = $target -eq 'x86-64' -or $target -eq 'x86-64-avx2'
            $triple = if ($isArm64) { 'aarch64-w64-mingw32' } elseif ($is64Bit) { 'x86_64-w64-mingw32' } else { 'i686-w64-mingw32' }
            $whLib = if ($isArm64) { $toolchain.LibArm64 } elseif ($is64Bit) { $toolchain.Lib64 } else { $toolchain.Lib32 }
            if ([string]::IsNullOrWhiteSpace($whLib) -or -not (Test-Path -LiteralPath $whLib)) {
                $failures.Add("$($mod.FileName) [$target]: missing windhawk.lib at $whLib")
                continue
            }

            $outDll = Join-Path $outRoot ("$($mod.Id)_$target.dll" -replace '[^A-Za-z0-9._-]', '_')
            $clangArgs = New-Object System.Collections.Generic.List[string]
            if (-not $hasStd) {
                $clangArgs.Add('-std=c++23')
            }
            $clangArgs.Add('-O2')
            if ($target -eq 'x86-64-avx2') {
                $clangArgs.Add('-mavx2')
            }
            $clangArgs.Add('-Wall')
            $clangArgs.Add('-Wextra')
            $clangArgs.Add('-Werror')
            $clangArgs.Add('-shared')
            $clangArgs.Add('-s')
            $clangArgs.Add('-DUNICODE')
            $clangArgs.Add('-D_UNICODE')
            $clangArgs.Add('-DWINVER=0x0A00')
            $clangArgs.Add('-D_WIN32_WINNT=0x0A00')
            $clangArgs.Add('-D_WIN32_IE=0x0A00')
            $clangArgs.Add('-DNTDDI_VERSION=0x0A000008')
            $clangArgs.Add('-D__USE_MINGW_ANSI_STDIO=0')
            $clangArgs.Add('-DWH_MOD')
            $clangArgs.Add((Format-ClangStringMacro -Name 'WH_MOD_ID' -Value $mod.Id))
            $clangArgs.Add((Format-ClangStringMacro -Name 'WH_MOD_VERSION' -Value $mod.Version))
            if (-not [string]::IsNullOrWhiteSpace($toolchain.ApiDir)) {
                $clangArgs.Add("-I$($toolchain.ApiDir)")
            }
            $clangArgs.Add('-include')
            $clangArgs.Add('windhawk_api.h')
            $clangArgs.Add('-target')
            $clangArgs.Add($triple)
            $clangArgs.Add('-Wl,--export-all-symbols')
            $clangArgs.Add($whLib)
            $clangArgs.Add('-x')
            $clangArgs.Add('c++')
            $clangArgs.Add($mod.FilePath)
            $clangArgs.Add('-o')
            $clangArgs.Add($outDll)
            foreach ($a in $extraArgs) {
                $clangArgs.Add($a)
            }

            $sw = [Diagnostics.Stopwatch]::StartNew()
            Write-Host "Compiling $($mod.FileName) [$target]..."
            & $toolchain.Clang @clangArgs 2>&1 | ForEach-Object {
                $line = "$_"
                Write-Host "  $line"
            }
            $code = $LASTEXITCODE
            $sw.Stop()

            if ($code -ne 0 -or -not (Test-Path -LiteralPath $outDll)) {
                $reason = if ($code -ne 0) { "exit $code" } else { "missing output DLL" }
                $failures.Add("$($mod.FileName) [$target] ($reason, $([math]::Round($sw.Elapsed.TotalSeconds, 1))s)")
            } else {
                $compiledCount++
                Write-Host "  OK ($([math]::Round($sw.Elapsed.TotalSeconds, 1))s)"
            }
        }
    }
} finally {
    if (Test-Path -LiteralPath $outRoot) {
        Remove-Item -LiteralPath $outRoot -Recurse -Force -ErrorAction SilentlyContinue
    }
}

if ($explicitModPaths -and $compiledCount -eq 0 -and $skippedByArchFilter -eq 0 -and $failures.Count -eq 0) {
    $failures.Add("No Windhawk mod targets were compiled for the supplied -ModPaths.")
}

Write-Host ""
Write-Host "Windhawk compile summary: $compiledCount target(s) succeeded, $($failures.Count) failed."

if ($formatFailures.Count -gt 0) {
    Write-Host ""
    Write-Host "Forbidden MSVCRT format specifiers (%zu/%zd/%ll*) found (crashes Windows 8.0 msvcrt.dll):" -ForegroundColor Red
    foreach ($v in $formatFailures) {
        Write-Host "  $v" -ForegroundColor Red
    }
}

if ($arm64GuardFailures.Count -gt 0) {
    Write-Host ""
    Write-Host "Unguarded x64-only unwind APIs found on ARM64 targets:" -ForegroundColor Red
    foreach ($v in $arm64GuardFailures) {
        Write-Host "  $v" -ForegroundColor Red
    }
}

if ($failures.Count -gt 0) {
    Write-Host ""
    Write-Host "Failed Windhawk mod builds:" -ForegroundColor Red
    foreach ($f in $failures) {
        Write-Host "  - $f" -ForegroundColor Red
    }
}

if ($failures.Count -gt 0 -or $formatFailures.Count -gt 0 -or $arm64GuardFailures.Count -gt 0) {
    exit 1
}
