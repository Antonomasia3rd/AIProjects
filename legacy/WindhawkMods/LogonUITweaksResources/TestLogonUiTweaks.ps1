#requires -Version 7.0
[CmdletBinding()]
param(
    [string]$Compiler = "$env:ProgramFiles\Windhawk\Compiler\bin\clang++.exe",
    [string]$OutputDirectory,
    [switch]$SkipSyntaxCheck,
    [switch]$SkipResolverTests,
    [switch]$SkipBinaryScan,
    [string[]]$ReferenceIsos = @(),
    [string]$SevenZip = 'C:\Program Files\7-Zip\7z.exe',
    [switch]$UseWinbindexFallback
)
$ErrorActionPreference = 'Stop'
$candidate = Join-Path $PSScriptRoot '..\local@logonui-tweaks.wh.cpp'
$hostTests = Join-Path $PSScriptRoot 'LogonUiTweaksHostTests.cpp'
if (-not $OutputDirectory) {
    $OutputDirectory = Join-Path $env:TEMP 'logonui-tweaks-validation'
}
foreach ($inputPath in @($Compiler, $candidate, $hostTests)) {
    if (-not (Test-Path -LiteralPath $inputPath -PathType Leaf)) { throw "Missing input: $inputPath" }
}
$OutputDirectory = [System.IO.Path]::GetFullPath($OutputDirectory)
New-Item -ItemType Directory -Path $OutputDirectory -Force | Out-Null
$sourceHash = (Get-FileHash -LiteralPath $candidate -Algorithm SHA256).Hash
$text = [System.IO.File]::ReadAllText($candidate)
function Get-Excerpt([string]$first, [string]$next) {
    $begin = $text.IndexOf($first, [System.StringComparison]::Ordinal)
    if ($begin -lt 0) { throw "Source marker missing: $first" }
    $end = $text.IndexOf($next, $begin + $first.Length, [System.StringComparison]::Ordinal)
    if ($end -lt 0) { throw "Source end marker missing: $next" }
    return $text.Substring($begin, $end - $begin)
}
$encoding = New-Object System.Text.UTF8Encoding($false)
$resolver = (Get-Excerpt 'struct StobjectPeView {' 'std::vector<DWORD> FindWideLiteralRvas(') +
    (Get-Excerpt 'bool IsExpectedOnLoadedMemberOffset(' 'void* ResolveOnLoadedBySymbols(')
[System.IO.File]::WriteAllText((Join-Path $OutputDirectory 'logonui-resolver-excerpt.inc'), $resolver, $encoding)
$init = Get-Excerpt 'BOOL Wh_ModInit() {' 'BOOL Wh_ModSettingsChanged('
[System.IO.File]::WriteAllText((Join-Path $OutputDirectory 'logonui-init-excerpt.inc'), $init, $encoding)
$identity = (Get-Excerpt 'bool EqualsInsensitive(' 'void LogWtsSnapshot(') +
    (Get-Excerpt 'bool BindingPathNamesProperty(' 'bool CollectUserTextBlocksFromContainer(')
[System.IO.File]::WriteAllText((Join-Path $OutputDirectory 'logonui-userlist-identity-excerpt.inc'), $identity, $encoding)
$positioning = Get-Excerpt 'bool ComputeSystemStripScreenOffset(' 'const wchar_t* BatteryFlyoutPlacementModeName('
[System.IO.File]::WriteAllText((Join-Path $OutputDirectory 'logonui-strip-position-excerpt.inc'), $positioning, $encoding)
$statusLogic = Get-Excerpt '// [statusscreen-logic begin]' '// [statusscreen-logic end]'
[System.IO.File]::WriteAllText((Join-Path $OutputDirectory 'logonui-status-logic-excerpt.inc'), $statusLogic, $encoding)
$biometricsLogic = Get-Excerpt '// [biometrics-logic begin]' '// [biometrics-logic end]'
[System.IO.File]::WriteAllText((Join-Path $OutputDirectory 'logonui-biometrics-logic-excerpt.inc'), $biometricsLogic, $encoding)
$xamlStylerLogic = Get-Excerpt '// [xamlstyler-logic begin]' '// [xamlstyler-logic end]'
[System.IO.File]::WriteAllText((Join-Path $OutputDirectory 'logonui-xamlstyler-logic-excerpt.inc'), $xamlStylerLogic, $encoding)
$slideshowLogic = Get-Excerpt '// [secondaryslideshow-logic begin]' '// [secondaryslideshow-logic end]'
[System.IO.File]::WriteAllText((Join-Path $OutputDirectory 'logonui-slideshow-logic-excerpt.inc'), $slideshowLogic, $encoding)
$lockScreen1511Logic = Get-Excerpt '// [lockscreen1511-logic begin]' '// [lockscreen1511-logic end]'
[System.IO.File]::WriteAllText((Join-Path $OutputDirectory 'logonui-lockscreen1511-logic-excerpt.inc'), $lockScreen1511Logic, $encoding)
$lockAppLogic = Get-Excerpt '// [lockapp-logic begin]' '// [lockapp-logic end]'
[System.IO.File]::WriteAllText((Join-Path $OutputDirectory 'logonui-lockapp-logic-excerpt.inc'), $lockAppLogic, $encoding)
$lockAppElementsLogic = Get-Excerpt '// [lockappelements-logic begin]' '// [lockappelements-logic end]'
[System.IO.File]::WriteAllText((Join-Path $OutputDirectory 'logonui-lockappelements-logic-excerpt.inc'), $lockAppElementsLogic, $encoding)
$videoLogic = Get-Excerpt '// [lockscreen-video-logic begin]' '// [lockscreen-video-logic end]'
[System.IO.File]::WriteAllText((Join-Path $OutputDirectory 'logonui-video-logic-excerpt.inc'), $videoLogic, $encoding)
$logonResolve = Get-Excerpt '// [logonresolve-resolver begin]' '// [logonresolve-resolver end]'
[System.IO.File]::WriteAllText((Join-Path $OutputDirectory 'logonui-logonresolve-excerpt.inc'), $logonResolve, $encoding)

$engineDir = $null
$compilerFull = [System.IO.Path]::GetFullPath($Compiler)
$windhawkRoot = Split-Path (Split-Path (Split-Path $compilerFull -Parent) -Parent) -Parent
$engineRoot = Join-Path $windhawkRoot 'Engine'
if (Test-Path -LiteralPath $engineRoot -PathType Container) {
    $apiHeader = Get-ChildItem -LiteralPath $engineRoot -Filter 'windhawk_api.h' -Recurse -File -ErrorAction SilentlyContinue |
        Sort-Object FullName -Descending |
        Select-Object -First 1
    if ($apiHeader) {
        $engineDir = $apiHeader.DirectoryName
    }
}

if (-not $SkipSyntaxCheck) {
    $syntaxArgs = @('-x', 'c++', '-std=c++23', '-target', 'x86_64-w64-mingw32',
        '-DUNICODE', '-D_UNICODE', '-DWINVER=0x0A00', '-D_WIN32_WINNT=0x0A00',
        '-D_WIN32_IE=0x0A00', '-DNTDDI_VERSION=0x0A000008', '-D__USE_MINGW_ANSI_STDIO=0',
        '-DWH_MOD', '-DWH_EDITING')
    if ($engineDir) {
        $syntaxArgs += @('-I', $engineDir)
    }
    $syntaxArgs += @('-include', 'windhawk_api.h', '-fsyntax-only', $candidate)
    & $Compiler @syntaxArgs
    if ($LASTEXITCODE -ne 0) { throw "Candidate syntax check failed: $LASTEXITCODE" }
    Write-Output 'Complete candidate x64 syntax check passed.'
}
$exe = Join-Path $OutputDirectory 'LogonUiTweaksInertHostTests.exe'
& $Compiler -std=c++23 -target x86_64-w64-mingw32 -municode -static -O0 -I $OutputDirectory $hostTests -o $exe
if ($LASTEXITCODE -ne 0) { throw "Inert host-test compilation failed: $LASTEXITCODE" }

$centerGeomTests = Join-Path $PSScriptRoot 'CenterGeometryLifecycleTests.cpp'
if (Test-Path -LiteralPath $centerGeomTests -PathType Leaf) {
    $centerGeomExe = Join-Path $OutputDirectory 'CenterGeometryLifecycleTests.exe'
    $modsDir = Split-Path $PSScriptRoot -Parent
    & $Compiler -std=c++23 -target x86_64-w64-mingw32 -static -O0 -I $modsDir $centerGeomTests -luser32 -o $centerGeomExe
    if ($LASTEXITCODE -ne 0) { throw "CenterGeometry lifecycle test compilation failed: $LASTEXITCODE" }
    & $centerGeomExe
    if ($LASTEXITCODE -ne 0) { throw "CenterGeometry lifecycle tests failed: $LASTEXITCODE" }
    Write-Output 'CenterGeometry lifecycle tests passed.'
}

# Targets below were independently named by matching-image public PDBs.
# Images are read into ordinary data buffers, never loaded or called. A build
# without those reference volumes can still run the production startup harness.
$samples = @()
$testArgs = @()
if ($SkipResolverTests -or $SkipBinaryScan) {
    $testArgs += '--rollback-only'
} else {
    $isoRoot = Join-Path $OutputDirectory 'iso-references'
    $mounted = @(
        @('F:\Windows\System32\Windows.UI.Logon.dll', '0x49760'),
        @('E:\Windows\System32\Windows.UI.Logon.dll', '0x472D0'),
        @('K:\Windows\System32\Windows.UI.Logon.dll', '0x1B630')
    )
    $allMounted = @($mounted | Where-Object {
        Test-Path -LiteralPath $_[0] -PathType Leaf
    }).Count -eq $mounted.Count

    if ($ReferenceIsos.Count -eq 0 -and $allMounted) {
        $samples += $mounted
    } else {
        if ($ReferenceIsos.Count -eq 0) {
            $isoDirectory = Join-Path ([Environment]::GetFolderPath('Desktop')) 'ISOs'
            if (Test-Path -LiteralPath $isoDirectory -PathType Container) {
                $ReferenceIsos = @(Get-ChildItem -LiteralPath $isoDirectory -Filter '*.iso' -File |
                    Where-Object { $_.Name -match 'windows_10.*22h2|windows_11.*26h2' } |
                    Sort-Object Name | ForEach-Object FullName)
            }
            if (-not $UseWinbindexFallback) {
                $UseWinbindexFallback = $true
            }
        }

        if ($ReferenceIsos.Count -gt 0) {
            if (-not (Test-Path -LiteralPath $SevenZip -PathType Leaf)) {
                throw "7-Zip not found: $SevenZip"
            }
            New-Item -ItemType Directory -Path $isoRoot -Force | Out-Null
            foreach ($iso in $ReferenceIsos) {
                if (-not (Test-Path -LiteralPath $iso -PathType Leaf)) {
                    throw "Reference ISO not found: $iso"
                }
                $isoName = [System.IO.Path]::GetFileNameWithoutExtension($iso)
                $work = Join-Path $isoRoot $isoName
                New-Item -ItemType Directory -Path $work -Force | Out-Null
                $wimPath = Join-Path $work 'sources\install.wim'
                $esdPath = Join-Path $work 'sources\install.esd'
                $imageDirectory = Join-Path $work 'image-1'
                $dll = Join-Path $imageDirectory 'Windows.UI.Logon.dll'
                $imageContainerToDelete = $null
                try {
                    if (-not (Test-Path -LiteralPath $dll -PathType Leaf)) {
                        & $SevenZip x $iso 'sources/install.wim' "-o$work" -y -bso0 -bsp0
                        if ($LASTEXITCODE -ne 0) {
                            & $SevenZip x $iso 'sources/install.esd' "-o$work" -y -bso0 -bsp0
                            if ($LASTEXITCODE -ne 0) {
                                throw "Could not extract sources/install.wim or install.esd from $iso"
                            }
                        }
                        $imageContainer = if (Test-Path -LiteralPath $wimPath -PathType Leaf) {
                            $wimPath
                        } elseif (Test-Path -LiteralPath $esdPath -PathType Leaf) {
                            $esdPath
                        } else {
                            throw "Installer image was not extracted from $iso"
                        }
                        New-Item -ItemType Directory -Path $imageDirectory -Force | Out-Null
                        & $SevenZip e $imageContainer '1\Windows\System32\Windows.UI.Logon.dll' `
                            "-o$imageDirectory" -y -bso0 -bsp0
                        if ($LASTEXITCODE -ne 0) {
                            throw "Could not extract Windows.UI.Logon.dll from install image in $iso"
                        }
                        $imageContainerToDelete = $imageContainer
                    }
                    if (-not (Test-Path -LiteralPath $dll -PathType Leaf)) {
                        throw "Windows.UI.Logon.dll missing after extraction from $iso"
                    }
                    $hash = (Get-FileHash -LiteralPath $dll -Algorithm SHA256).Hash.ToUpperInvariant()
                    # These expected entries were independently named from the
                    # public PDBs matching the ISO binaries' SHA-256 identities.
                    $expected = switch ($hash) {
                        '658C16A4E889825BE5225E952B7161FB80E9B66BE8C00CFE4D441A686B8979A4' { '0x472A0' }
                        'A513A6CB80CDFAF8C2E7A02B354164A0F9E7C121CD97D9C4C2DD14F40C6979F7' { '0x39D70' }
                        default { $null }
                    }
                    if (-not $expected) {
                        throw "Unqualified Windows.UI.Logon.dll SHA-256 in $iso ($hash); add an expected RVA only after matching that exact DLL's PDB"
                    }
                    $samples += ,@($dll, $expected)
                    Write-Output "ISO reference: $iso -> $((Get-Item $dll).VersionInfo.FileVersion), RVA $expected, SHA-256 $hash"
                } finally {
                    # The expanded install.wim/esd can be several gigabytes.
                    # Retain only the small DLL data buffer for the harness.
                    if ($imageContainerToDelete -and
                        (Test-Path -LiteralPath $imageContainerToDelete)) {
                        Remove-Item -LiteralPath $imageContainerToDelete -Force
                    }
                    $imageContainerToDelete = $null
                }
            }
        }

        if ($UseWinbindexFallback) {
            $winbindexJson = Join-Path $isoRoot 'windows.ui.logon.dll.json'
            if (-not (Test-Path -LiteralPath $winbindexJson -PathType Leaf)) {
                New-Item -ItemType Directory -Path $isoRoot -Force | Out-Null
                $compressed = "$winbindexJson.gz"
                Invoke-WebRequest -Uri 'https://winbindex.m417z.com/data/by_filename_compressed/windows.ui.logon.dll.json.gz' -OutFile $compressed
                $inputStream = [System.IO.File]::OpenRead($compressed)
                $outputStream = [System.IO.File]::Create($winbindexJson)
                try {
                    $gzip = [System.IO.Compression.GzipStream]::new($inputStream, [System.IO.Compression.CompressionMode]::Decompress)
                    try { $gzip.CopyTo($outputStream) } finally { $gzip.Dispose() }
                } finally {
                    $outputStream.Dispose()
                    $inputStream.Dispose()
                }
            }
            $index = Get-Content -LiteralPath $winbindexJson -Raw | ConvertFrom-Json -AsHashtable
            $entry = $index.GetEnumerator() | Where-Object {
                ($_.Value.fileInfo.version -eq '10.0.17763.1217' -or
                 $_.Value.fileInfo.version -like '10.0.17763.1217 (*') -and
                $_.Value.fileInfo.machineType -eq 34404
            } | Select-Object -First 1
            if (-not $entry) { throw 'Winbindex has no x64 Windows 10 1809 base Windows.UI.Logon.dll entry' }
            $info = $entry.Value.fileInfo
            $symbolId = ('{0:X8}{1:X}' -f [uint32]$info.timestamp, [uint32]$info.virtualSize)
            $winbindexDll = Join-Path $isoRoot 'win10-1809-Windows.UI.Logon.dll'
            $needDownload = $true
            if (Test-Path -LiteralPath $winbindexDll -PathType Leaf) {
                $cachedHash = (Get-FileHash -LiteralPath $winbindexDll -Algorithm SHA256).Hash.ToLowerInvariant()
                if ($cachedHash -eq $entry.Key) {
                    $needDownload = $false
                }
            }
            if ($needDownload) {
                New-Item -ItemType Directory -Path $isoRoot -Force | Out-Null
                $url = "https://msdl.microsoft.com/download/symbols/Windows.UI.Logon.dll/$symbolId/Windows.UI.Logon.dll"
                Invoke-WebRequest -Uri $url -OutFile $winbindexDll
            }
            $actualHash = (Get-FileHash -LiteralPath $winbindexDll -Algorithm SHA256).Hash.ToLowerInvariant()
            if ($actualHash -ne $entry.Key) {
                throw "Winbindex 1809 download hash mismatch: expected $($entry.Key), got $actualHash"
            }
            # This exact 17763.1217 DLL is named by its matching public PDB.
            $samples += ,@($winbindexDll, '0x494E0')
            Write-Output "Winbindex fallback: Windows 10 1809 DLL SHA-256 $actualHash, RVA 0x494E0"
        }
    }

    if ($samples.Count -eq 0) {
        throw 'No resolver samples selected. Supply -ReferenceIsos, keep F:/E:/K: mounted, or enable -UseWinbindexFallback.'
    }
    foreach ($sample in $samples) {
        $testArgs += $sample[0]
        $testArgs += $sample[1]
    }
}
& $exe @testArgs | Tee-Object -FilePath (Join-Path $OutputDirectory 'candidate-host-tests.log')
if ($LASTEXITCODE -ne 0) { throw "Inert host tests failed: $LASTEXITCODE" }
if ((Get-FileHash -LiteralPath $candidate -Algorithm SHA256).Hash -ne $sourceHash) {
    throw 'Candidate source changed during validation.'
}
$receipt = [ordered]@{
    source = [System.IO.Path]::GetFullPath($candidate)
    sourceSha256 = $sourceHash
    completeSyntaxCheck = -not $SkipSyntaxCheck
    resolverTestsRun = (-not $SkipResolverTests) -and (-not $SkipBinaryScan)
    hostTestsSha256 = (Get-FileHash -LiteralPath $hostTests -Algorithm SHA256).Hash
    compiler = $Compiler
    executableSha256 = (Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash
    verifiedUtc = [DateTime]::UtcNow.ToString('o')
    integrationsExercised = $false
    samples = @($samples | ForEach-Object {
        [ordered]@{path=$_[0]; expectedRva=$_[1]; sha256=(Get-FileHash -LiteralPath $_[0] -Algorithm SHA256).Hash}
    })
}
$receipt | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $OutputDirectory 'candidate-tests.json') -Encoding UTF8
Write-Output 'No LogonUI, power, audio, hardware, session, or Windhawk integrations were exercised.'
