param(
    [string]$Windhawk = 'C:\Program Files\Windhawk',
    [ValidateSet('all','windows-11-lockapp-styler','lockapp-xaml-dumper')][string]$Only = 'all'
)
$ErrorActionPreference = 'Stop'
$project = Split-Path $PSScriptRoot -Parent
$compiler = Join-Path $Windhawk 'Compiler\bin\clang++.exe'
$engine = Get-ChildItem -LiteralPath (Join-Path $Windhawk 'Engine') -Directory |
    Where-Object { $_.Name -match '^\d+\.\d+\.\d+$' } |
    Sort-Object { [version]$_.Name } -Descending | Select-Object -First 1
if (-not $engine) { throw 'No installed Windhawk engine was found.' }
$importLibrary = Join-Path $engine.FullName '64\windhawk.lib'
$apiHeader = Get-ChildItem -LiteralPath $Windhawk -Filter 'windhawk_api.h' -Recurse -File -ErrorAction SilentlyContinue |
    Sort-Object FullName -Descending |
    Select-Object -First 1
if (-not $apiHeader) { throw "Missing input: windhawk_api.h under $Windhawk" }
$apiDir = $apiHeader.DirectoryName
$buildPath = Join-Path $project 'build'
New-Item -ItemType Directory -Force -Path $buildPath | Out-Null
$records = @()
$recordFile = Join-Path $buildPath 'build-inputs.json'
if ($Only -ne 'all' -and (Test-Path -LiteralPath $recordFile)) {
    $records = @(Get-Content -LiteralPath $recordFile -Raw | ConvertFrom-Json |
        Where-Object source -ne ('builds/' + $Only + '.wh.cpp'))
}
$escapeQuotes = $PSVersionTable.PSVersion -lt [version]'7.3' -or
    $PSNativeCommandArgumentPassing -eq 'Legacy'
function Get-StringMacro([string]$name, [string]$value) {
    $definition = '-D' + $name + '=L"' + $value + '"'
    if ($escapeQuotes) { return $definition.Replace('"', '\"') }
    return $definition
}
$mods = @('windows-11-lockapp-styler', 'lockapp-xaml-dumper')
if ($Only -ne 'all') { $mods = @($mods | Where-Object { $_ -eq $Only }) }
foreach ($modId in $mods) {
    $sourceFile = Join-Path $project ('builds/' + $modId + '.wh.cpp')
    $sourceText = Get-Content -LiteralPath $sourceFile -Raw
    if ($sourceText -notmatch '(?m)^//\s*@version\s+(.+?)\s*$') {
        throw "${modId}: missing // @version header in $sourceFile"
    }
    $mod = @{ Id = $modId; Version = $Matches[1].Trim() }
    $sourceHash = (Get-FileHash -LiteralPath $sourceFile -Algorithm SHA256).Hash
    $libraries = @('-lole32','-loleaut32','-lruntimeobject')
    if ($mod.Id -eq 'windows-11-lockapp-styler') { $libraries += '-lcomctl32' }
    $arguments = @('-std=c++23','-O2','-Wall','-Wextra','-Werror','-shared','-target','x86_64-w64-mingw32',
        '-DUNICODE','-D_UNICODE','-DWINVER=0x0A00','-D_WIN32_WINNT=0x0A00',
        '-D_WIN32_IE=0x0A00','-DNTDDI_VERSION=0x0A000008','-D__USE_MINGW_ANSI_STDIO=0','-DWH_MOD',
        (Get-StringMacro 'WH_MOD_ID' $mod.Id), (Get-StringMacro 'WH_MOD_VERSION' $mod.Version),
        "-I$apiDir",'-include','windhawk_api.h',$sourceFile,
        $importLibrary) + $libraries + @('-Wl,--export-all-symbols',
        '-o',(Join-Path $buildPath ($mod.Id + '.dll')))
    $log = Join-Path $buildPath ($mod.Id + '.build.log')
    & $compiler @arguments 2>&1 | Tee-Object -FilePath $log
    if ($LASTEXITCODE -ne 0) { throw "$($mod.Id): compiler failed with exit code $LASTEXITCODE" }
    if ((Get-FileHash -LiteralPath $sourceFile -Algorithm SHA256).Hash -ne $sourceHash) {
        throw "$($mod.Id): source changed during compilation"
    }
    $records += @{source=('builds/' + $mod.Id + '.wh.cpp'); sha256=$sourceHash; windhawk=$engine.Name; target='x86_64-w64-mingw32'; compiledUtc=[DateTime]::UtcNow.ToString('o')}
    "$($mod.Id): build passed" | Tee-Object -FilePath $log -Append
}
$records | ConvertTo-Json -Depth 3 | Set-Content -LiteralPath (Join-Path $buildPath 'build-inputs.json') -Encoding utf8
