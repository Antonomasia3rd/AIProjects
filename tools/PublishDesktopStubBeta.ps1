#requires -Version 7.0
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Tag,
    [Parameter(Mandatory)][string]$Version,
    [Parameter(Mandatory)][string]$HostBinary,
    [string]$BrokerBinary='DesktopStubLiveTileBroker.exe',
    [string]$LauncherBinary='DesktopStubTileLauncher.exe',
    [string]$ReleaseNotesDoc=''
)
$ErrorActionPreference='Stop'
$taskRoot=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
if($Tag-notmatch '^[A-Za-z0-9][A-Za-z0-9.-]{0,63}$'){throw 'Use a plain release tag.'}
if($Version-notmatch '^[1-9][0-9]*\.0\.0\.0$'){throw 'DesktopStub version must be major-only (N.0.0.0).'}
$taskOutput=Join-Path $taskRoot ('DesktopStub\releases\'+$Tag)
$taskZip=Join-Path $taskRoot ('DesktopStub\releases\'+$Tag+'-x64.zip')
if(Test-Path -LiteralPath $taskOutput){throw 'Release directory already exists; preserve it or select a new tag.'}
if(Test-Path -LiteralPath $taskZip){throw 'Release ZIP already exists.'}
$taskFiles=@(@($HostBinary,'DesktopStub.exe'),@($BrokerBinary,'DesktopStubLiveTileBroker.exe'),@($LauncherBinary,'DesktopStubTileLauncher.exe'))
foreach($pair in $taskFiles){
 if([IO.Path]::GetFileName($pair[0])-ne $pair[0]){throw 'Build inputs must be plain filenames.'}
 $path=Join-Path $taskRoot ('DesktopStub\build\'+$pair[0]);$item=Get-Item -LiteralPath $path
 if($item.Attributes-band[IO.FileAttributes]::ReparsePoint){throw 'Linked build input.'}
 if($item.VersionInfo.FileVersion-ne $Version -or $item.VersionInfo.ProductVersion-ne $Version){throw ('Mismatched build version: '+$pair[0])}
}
try{
$null=[IO.Directory]::CreateDirectory($taskOutput)
foreach($pair in $taskFiles){Copy-Item -LiteralPath (Join-Path $taskRoot ('DesktopStub\build\'+$pair[0])) -Destination (Join-Path $taskOutput $pair[1])}
Copy-Item -LiteralPath (Join-Path $taskRoot 'LICENSE') -Destination (Join-Path $taskOutput 'LICENSE.txt')
Copy-Item -LiteralPath (Join-Path $taskRoot 'tools\InspectDesktopStubTileImages.ps1') -Destination (Join-Path $taskOutput 'InspectDesktopStubTileImages.ps1')
$majorVersion=($Version -split '\.')[0]
$notesLine=if(-not [string]::IsNullOrWhiteSpace($ReleaseNotesDoc)){"`nRelease notes: $ReleaseNotesDoc"}else{''}
$readme=@"
$Tag ($Version), x64 prerelease beta

FRESH INSTALL:
Extract all files to a permanent writable local folder and run DesktopStub.exe
normally as your Windows user. Keep DesktopStub.exe, DesktopStubLiveTileBroker.exe,
and DesktopStubTileLauncher.exe together in the same folder. Do not copy generated
INIs, manifests, profiles, or caches from another machine for a fresh install.

UPGRADE FROM A PREVIOUS RELEASE:
Close any running DesktopStub resident, back up the existing folder, retain your
DesktopStub.ini, and replace the matching EXEs with the binaries from $Tag.
Please report any migration or compatibility issues from earlier releases.

BETA BUILD DETAILS:
- Tag: $Tag
- Version: $Version (major v$majorVersion prerelease)
- Read-only diagnostic report (PowerShell 5.1+):
    .\InspectDesktopStubTileImages.ps1 -Directory . -OutputPath .\tile-report.json
  Choose a new report filename and review local paths/metadata before sharing.

Source repository:
https://github.com/Antonomasia3rd/AIProjects$notesLine
"@
[IO.File]::WriteAllText((Join-Path $taskOutput 'README-beta.txt'),$readme,[Text.UTF8Encoding]::new($false))
$taskManifest=@(Get-ChildItem -LiteralPath $taskOutput -File | ForEach-Object {[pscustomobject]@{Name=$_.Name;SHA256=(Get-FileHash -LiteralPath $_.FullName).Hash;Bytes=$_.Length}})
$taskCommitLines=@(& git -C $taskRoot rev-parse HEAD | ForEach-Object { "$_".Trim() } | Where-Object { $_ -ne '' })
if($LASTEXITCODE -ne 0 -or $taskCommitLines.Count -eq 0){throw 'Could not resolve source commit from git rev-parse HEAD.'}
$taskCommit=($taskCommitLines | Select-Object -Last 1)
if($taskCommit -notmatch '^[0-9a-fA-F]{40,64}$'){throw ('Unexpected commit SHA from git rev-parse HEAD: '+($taskCommitLines -join ' | '))}
[IO.File]::WriteAllText((Join-Path $taskOutput 'beta-manifest.json'),([pscustomobject]@{Tag=$Tag;Version=$Version;SourceCommit=$taskCommit;Files=$taskManifest}|ConvertTo-Json -Depth 4))
Compress-Archive -LiteralPath $taskOutput -DestinationPath $taskZip -CompressionLevel Optimal
[pscustomobject]@{Directory=$taskOutput;Zip=$taskZip;SHA256=(Get-FileHash -LiteralPath $taskZip).Hash;SourceCommit=$taskCommit;Files=$taskManifest.Count}|ConvertTo-Json -Compress
}catch{
 if(Test-Path -LiteralPath $taskOutput){Remove-Item -LiteralPath $taskOutput -Recurse -Force -ErrorAction SilentlyContinue}
 if(Test-Path -LiteralPath $taskZip){Remove-Item -LiteralPath $taskZip -Force -ErrorAction SilentlyContinue}
 throw
}
