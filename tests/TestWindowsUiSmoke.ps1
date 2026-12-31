#requires -Version 7.0
<#
.SYNOPSIS
    Hosted CI UI Automation smoke-test harness for Windows GUI executables.

.DESCRIPTION
    Launches supported Windows GUI applications against isolated temporary
    directories and INI files, waits up to a bounded timeout for a visible
    top-level window, verifies real child controls via Windows UI Automation,
    captures PNG screenshots for CI artifact upload, and guarantees clean
    process teardown without mutating host state.
#>
[CmdletBinding()]
param(
    [string]$RepoRoot = (Split-Path -Parent $PSScriptRoot),

    [string]$ExePath = '',

    [string[]]$Projects = @('All'),

    [string[]]$Targets = @(),

    [string]$ScreenshotDir = '',

    [ValidateRange(3, 120)]
    [int]$TimeoutSeconds = 15,

    [switch]$KeepTemp
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

if (-not $IsWindows) {
    throw 'TestWindowsUiSmoke.ps1 requires Windows.'
}

$RepoRoot = [System.IO.Path]::GetFullPath($RepoRoot)
if ([string]::IsNullOrWhiteSpace($ScreenshotDir)) {
    $ScreenshotDir = Join-Path $RepoRoot 'build\ui-smoke-screenshots'
} else {
    $ScreenshotDir = [System.IO.Path]::GetFullPath($ScreenshotDir)
}
New-Item -ItemType Directory -Path $ScreenshotDir -Force | Out-Null

function Resolve-WindowsDesktopFrameworkDir {
    $sharedRoot = Join-Path $env:ProgramFiles 'dotnet\shared\Microsoft.WindowsDesktop.App'
    if (-not (Test-Path -LiteralPath $sharedRoot -PathType Container)) {
        return $null
    }

    $candidates = @(
        Get-ChildItem -LiteralPath $sharedRoot -Directory -ErrorAction SilentlyContinue |
            ForEach-Object {
                $parsed = $null
                if ([System.Version]::TryParse(($_.Name -split '-')[0], [ref]$parsed)) {
                    [pscustomobject]@{
                        Directory = $_.FullName
                        Version   = $parsed
                    }
                }
            } |
            Sort-Object -Property Version -Descending
    )
    if ($candidates.Count -eq 0) {
        return $null
    }

    $runtimeMajor = [System.Environment]::Version.Major
    $sameMajor = @($candidates | Where-Object { $_.Version.Major -eq $runtimeMajor } | Select-Object -First 1)
    if ($sameMajor.Count -gt 0) {
        return $sameMajor[0].Directory
    }
    return $candidates[0].Directory
}

function Initialize-UiSmokeAssemblies {
    $desktopDir = Resolve-WindowsDesktopFrameworkDir
    if ($desktopDir) {
        Write-Host "Resolved Microsoft.WindowsDesktop.App directory: $desktopDir"
    } else {
        Write-Warning 'Microsoft.WindowsDesktop.App shared framework directory was not found.'
    }

    $loadDesktopDlls = {
        param([string[]]$DllNames)
        if (-not $desktopDir) {
            return
        }
        foreach ($dll in $DllNames) {
            $dllPath = Join-Path $desktopDir $dll
            if (Test-Path -LiteralPath $dllPath -PathType Leaf) {
                try {
                    [void][System.Reflection.Assembly]::LoadFrom($dllPath)
                } catch {
                    Write-Warning "Failed loading desktop assembly '$dllPath': $($_.Exception.Message)"
                }
            }
        }
    }

    # On PowerShell 7 (.NET 8+), Add-Type -AssemblyName System.Drawing only loads
    # the System.Drawing facade (Primitives) without System.Drawing.Common (Bitmap/Graphics).
    # Always verify the concrete Bitmap type and load System.Drawing.Common from WindowsDesktop.
    try { Add-Type -AssemblyName 'System.Drawing' -ErrorAction SilentlyContinue } catch { }
    try { Add-Type -AssemblyName 'System.Drawing.Common' -ErrorAction SilentlyContinue } catch { }
    if (-not ('System.Drawing.Bitmap' -as [type])) {
        & $loadDesktopDlls @('System.Drawing.Primitives.dll', 'System.Drawing.Common.dll', 'System.Drawing.dll')
    }
    if (-not ('System.Drawing.Bitmap' -as [type])) {
        throw "Unable to load System.Drawing.Bitmap (desktopDir='$desktopDir')."
    }

    try { Add-Type -AssemblyName 'UIAutomationTypes' -ErrorAction SilentlyContinue } catch { }
    try { Add-Type -AssemblyName 'UIAutomationClient' -ErrorAction SilentlyContinue } catch { }
    if (-not ('System.Windows.Automation.AutomationElement' -as [type])) {
        & $loadDesktopDlls @('WindowsBase.dll', 'UIAutomationTypes.dll', 'UIAutomationProvider.dll', 'UIAutomationClient.dll')
    }
    $script:UiaAvailable = [bool]('System.Windows.Automation.AutomationElement' -as [type])
    if (-not $script:UiaAvailable) {
        throw "Unable to load System.Windows.Automation.AutomationElement (desktopDir='$desktopDir')."
    }
}

function Initialize-NativeInterop {
    if ('AiProjectsUiSmokeNative' -as [type]) {
        return
    }

    Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;

public sealed class UiSmokeWindowInfo
{
    public IntPtr Handle { get; set; }
    public string Title { get; set; }
    public string ClassName { get; set; }
    public int Left { get; set; }
    public int Top { get; set; }
    public int Width { get; set; }
    public int Height { get; set; }
    public bool IsVisible { get; set; }
    public bool IsDialog { get; set; }
    public bool HasAppWindowStyle { get; set; }
}

public sealed class UiSmokeChildInfo
{
    public IntPtr Handle { get; set; }
    public string ClassName { get; set; }
    public string Text { get; set; }
    public bool IsVisible { get; set; }
}

public static class AiProjectsUiSmokeNative
{
    public const uint WM_CLOSE = 0x0010;
    public const int GWL_EXSTYLE = -20;
    public const int WS_EX_APPWINDOW = 0x00040000;
    public const uint PW_RENDERFULLCONTENT = 0x00000002;
    public const int SM_XVIRTUALSCREEN = 76;
    public const int SM_YVIRTUALSCREEN = 77;
    public const int SM_CXVIRTUALSCREEN = 78;
    public const int SM_CYVIRTUALSCREEN = 79;

    [StructLayout(LayoutKind.Sequential)]
    public struct RECT
    {
        public int Left;
        public int Top;
        public int Right;
        public int Bottom;
    }

    private delegate bool EnumWindowsProc(IntPtr hWnd, IntPtr lParam);

    [DllImport("user32.dll")]
    public static extern bool IsWindow(IntPtr hWnd);

    [DllImport("user32.dll")]
    public static extern bool IsWindowVisible(IntPtr hWnd);

    [DllImport("user32.dll")]
    public static extern bool GetWindowRect(IntPtr hWnd, out RECT lpRect);

    [DllImport("user32.dll")]
    public static extern uint GetWindowThreadProcessId(IntPtr hWnd, out uint lpdwProcessId);

    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    private static extern int GetWindowText(IntPtr hWnd, StringBuilder lpString, int nMaxCount);

    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    private static extern int GetClassName(IntPtr hWnd, StringBuilder lpClassName, int nMaxCount);

    [DllImport("user32.dll")]
    private static extern int GetWindowLong(IntPtr hWnd, int nIndex);

    [DllImport("user32.dll")]
    private static extern bool EnumWindows(EnumWindowsProc lpEnumFunc, IntPtr lParam);

    [DllImport("user32.dll")]
    private static extern bool EnumChildWindows(IntPtr hWndParent, EnumWindowsProc lpEnumFunc, IntPtr lParam);

    [DllImport("user32.dll")]
    public static extern bool PostMessage(IntPtr hWnd, uint msg, IntPtr wParam, IntPtr lParam);

    [DllImport("user32.dll")]
    public static extern bool SetForegroundWindow(IntPtr hWnd);

    [DllImport("user32.dll")]
    public static extern bool PrintWindow(IntPtr hWnd, IntPtr hdcBlt, uint nFlags);

    [DllImport("user32.dll")]
    public static extern int GetSystemMetrics(int nIndex);

    public static string ReadWindowTitle(IntPtr hWnd)
    {
        var sb = new StringBuilder(512);
        GetWindowText(hWnd, sb, sb.Capacity);
        return sb.ToString();
    }

    public static string ReadClassName(IntPtr hWnd)
    {
        var sb = new StringBuilder(256);
        GetClassName(hWnd, sb, sb.Capacity);
        return sb.ToString();
    }

    public static UiSmokeWindowInfo GetWindowInfo(IntPtr hWnd)
    {
        if (hWnd == IntPtr.Zero || !IsWindow(hWnd))
        {
            return null;
        }
        RECT rect;
        if (!GetWindowRect(hWnd, out rect))
        {
            return null;
        }
        string cls = ReadClassName(hWnd);
        int exStyle = GetWindowLong(hWnd, GWL_EXSTYLE);
        return new UiSmokeWindowInfo
        {
            Handle = hWnd,
            Title = ReadWindowTitle(hWnd),
            ClassName = cls,
            Left = rect.Left,
            Top = rect.Top,
            Width = Math.Max(0, rect.Right - rect.Left),
            Height = Math.Max(0, rect.Bottom - rect.Top),
            IsVisible = IsWindowVisible(hWnd),
            IsDialog = string.Equals(cls, "#32770", StringComparison.Ordinal),
            HasAppWindowStyle = (exStyle & WS_EX_APPWINDOW) != 0
        };
    }

    public static UiSmokeWindowInfo[] FindTopLevelWindowsForProcess(int processId)
    {
        var list = new List<UiSmokeWindowInfo>();
        EnumWindows((hWnd, lParam) =>
        {
            uint pid;
            GetWindowThreadProcessId(hWnd, out pid);
            if ((int)pid != processId)
            {
                return true;
            }
            var info = GetWindowInfo(hWnd);
            if (info != null && info.IsVisible)
            {
                list.Add(info);
            }
            return true;
        }, IntPtr.Zero);
        return list.ToArray();
    }

    public static UiSmokeWindowInfo[] FindAllTopLevelWindowsForProcess(int processId)
    {
        var list = new List<UiSmokeWindowInfo>();
        EnumWindows((hWnd, lParam) =>
        {
            uint pid;
            GetWindowThreadProcessId(hWnd, out pid);
            if ((int)pid != processId)
            {
                return true;
            }
            var info = GetWindowInfo(hWnd);
            if (info != null)
            {
                list.Add(info);
            }
            return true;
        }, IntPtr.Zero);
        return list.ToArray();
    }

    public static UiSmokeChildInfo[] GetChildControls(IntPtr parentHwnd)
    {
        var list = new List<UiSmokeChildInfo>();
        if (parentHwnd == IntPtr.Zero || !IsWindow(parentHwnd))
        {
            return list.ToArray();
        }
        EnumChildWindows(parentHwnd, (hWnd, lParam) =>
        {
            list.Add(new UiSmokeChildInfo
            {
                Handle = hWnd,
                ClassName = ReadClassName(hWnd),
                Text = ReadWindowTitle(hWnd),
                IsVisible = IsWindowVisible(hWnd)
            });
            return true;
        }, IntPtr.Zero);
        return list.ToArray();
    }
}
'@
}

function Set-FileOwnerToCurrentUser {
    param([string]$Path)
    try {
        $currentUser = [System.Security.Principal.WindowsIdentity]::GetCurrent().User
        if ($null -eq $currentUser) {
            return
        }
        $acl = Get-Acl -LiteralPath $Path -ErrorAction Stop
        $ownerSid = $acl.GetOwner([System.Security.Principal.SecurityIdentifier])
        if ($ownerSid -ne $currentUser) {
            $acl.SetOwner($currentUser)
            Set-Acl -LiteralPath $Path -AclObject $acl -ErrorAction Stop
        }
    } catch {
        Write-Warning "Could not normalize NTFS file owner for '$Path': $($_.Exception.Message)"
    }
}

function Write-Utf8BomFile {
    param(
        [string]$Path,
        [string]$Content
    )
    $encoding = [System.Text.UTF8Encoding]::new($true)
    [System.IO.File]::WriteAllText($Path, $Content, $encoding)
    # On elevated CI runners (e.g., GitHub Actions windows-2022), newly created files
    # default to owner BUILTIN\Administrators rather than the user's SID, which causes
    # DesktopStub's strict FileOwner() check to reject its own isolated smoke-test INI.
    Set-FileOwnerToCurrentUser -Path $Path
}

function Save-WindowScreenshot {
    param(
        [IntPtr]$Hwnd,
        [string]$OutputPath
    )

    $info = [AiProjectsUiSmokeNative]::GetWindowInfo($Hwnd)
    if ($null -eq $info -or $info.Width -le 0 -or $info.Height -le 0) {
        throw 'Cannot capture screenshot: window handle has zero dimensions.'
    }

    $bitmap = [System.Drawing.Bitmap]::new($info.Width, $info.Height, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    try {
        $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
        try {
            $captured = $false
            $hdc = $graphics.GetHdc()
            try {
                $captured = [AiProjectsUiSmokeNative]::PrintWindow($Hwnd, $hdc, [AiProjectsUiSmokeNative]::PW_RENDERFULLCONTENT)
                if (-not $captured) {
                    $captured = [AiProjectsUiSmokeNative]::PrintWindow($Hwnd, $hdc, 0)
                }
            } finally {
                $graphics.ReleaseHdc($hdc)
            }

            if (-not $captured) {
                $vx = [AiProjectsUiSmokeNative]::GetSystemMetrics([AiProjectsUiSmokeNative]::SM_XVIRTUALSCREEN)
                $vy = [AiProjectsUiSmokeNative]::GetSystemMetrics([AiProjectsUiSmokeNative]::SM_YVIRTUALSCREEN)
                $vw = [AiProjectsUiSmokeNative]::GetSystemMetrics([AiProjectsUiSmokeNative]::SM_CXVIRTUALSCREEN)
                $vh = [AiProjectsUiSmokeNative]::GetSystemMetrics([AiProjectsUiSmokeNative]::SM_CYVIRTUALSCREEN)

                $srcX = [Math]::Max($vx, $info.Left)
                $srcY = [Math]::Max($vy, $info.Top)
                $copyW = [Math]::Min($info.Width, ($vx + $vw) - $srcX)
                $copyH = [Math]::Min($info.Height, ($vy + $vh) - $srcY)
                if ($copyW -gt 0 -and $copyH -gt 0) {
                    $graphics.CopyFromScreen($srcX, $srcY, 0, 0, [System.Drawing.Size]::new($copyW, $copyH), [System.Drawing.CopyPixelOperation]::SourceCopy)
                }
            }
        } finally {
            $graphics.Dispose()
        }

        $bitmap.Save($OutputPath, [System.Drawing.Imaging.ImageFormat]::Png)
    } finally {
        $bitmap.Dispose()
    }

    $file = Get-Item -LiteralPath $OutputPath -ErrorAction Stop
    if ($file.Length -le 0) {
        throw "Captured screenshot is empty: $OutputPath"
    }
    return $file.Length
}

function Test-LooksLikeCrashOrErrorDialog {
    param(
        [UiSmokeWindowInfo]$WindowInfo,
        [string[]]$ChildTexts
    )

    if ($null -eq $WindowInfo) {
        return $false
    }
    $combined = ($WindowInfo.Title + ' ' + ($ChildTexts -join ' ')).Trim()
    if ($WindowInfo.IsDialog) {
        return $true
    }
    $crashPattern = '(?i)\b(unhandled exception|application error|fatal error|has stopped working|runtime error|assertion failed|access violation)\b'
    return ($combined -match $crashPattern)
}

function Get-UiAutomationSnapshot {
    param(
        [IntPtr]$Hwnd
    )

    $element = [System.Windows.Automation.AutomationElement]::FromHandle($Hwnd)
    if ($null -eq $element) {
        throw 'UI Automation could not bind to the target window handle.'
    }

    $descendants = $element.FindAll(
        [System.Windows.Automation.TreeScope]::Descendants,
        [System.Windows.Automation.Condition]::TrueCondition
    )

    $controlTypeCounts = @{}
    $sampleNames = [System.Collections.Generic.List[string]]::new()
    $totalCount = 0

    if ($null -ne $descendants) {
        $totalCount = $descendants.Count
        for ($i = 0; $i -lt $descendants.Count; $i++) {
            $child = $descendants.Item($i)
            $typeName = 'Unknown'
            try {
                $prog = $child.Current.ControlType.ProgrammaticName
                if (-not [string]::IsNullOrWhiteSpace($prog)) {
                    $typeName = $prog -replace '^ControlType\.', ''
                }
            } catch { }

            if (-not $controlTypeCounts.ContainsKey($typeName)) {
                $controlTypeCounts[$typeName] = 0
            }
            $controlTypeCounts[$typeName]++

            try {
                $name = $child.Current.Name
                if (-not [string]::IsNullOrWhiteSpace($name) -and $sampleNames.Count -lt 25) {
                    $trimmed = $name.Trim()
                    if (-not $sampleNames.Contains($trimmed)) {
                        $sampleNames.Add($trimmed)
                    }
                }
            } catch { }
        }
    }

    $rootName = ''
    try { $rootName = [string]$element.Current.Name } catch { }

    return [pscustomobject]@{
        RootName          = $rootName
        DescendantCount   = $totalCount
        ControlTypeCounts = $controlTypeCounts
        SampleNames       = @($sampleNames)
    }
}

function Get-SupportedUiTargets {
    return @(
        [pscustomobject]@{
            Name                 = 'ADBController'
            Project              = 'ADBController'
            ExeFileName          = 'ADBController.exe'
            RelativeExePath      = 'legacy\ADBController\build\ADBController.exe'
            ExpectedWindowClass  = 'AIProjects.ADBController.Window'
            ExpectedTitlePattern = 'ADB TV Controller'
            MinUiaControls       = 5
            MinWin32Children     = 5
            RequiredControlTypes = @('Button', 'Text', 'List', 'Edit', 'Pane')
            PrepareWorkspace     = {
                param([string]$TempDir)
                $iniPath = Join-Path $TempDir 'ADBController.ini'
                $iniContent = @(
                    '[Settings]'
                    '"AdbPath" = "adb.exe"'
                    '"Theme" = "Auto"'
                    '"RunAtStartup" = "0"'
                    '"ShowTrayIcon" = "0"'
                    '"ShowMenuAsDropdown" = "1"'
                    '"LoggingEnabled" = "0"'
                    ''
                    '[Devices]'
                    '"TV 1" = "192.0.2.10"'
                ) -join "`r`n"
                Write-Utf8BomFile -Path $iniPath -Content ($iniContent + "`r`n")
                return [pscustomobject]@{
                    LaunchArgs = @('--ini', $iniPath)
                    ExitArgs   = @()
                    IniPath    = $iniPath
                }
            }
        },
        [pscustomobject]@{
            Name                 = 'DesktopStub-Settings'
            Project              = 'DesktopStub'
            ExeFileName          = 'DesktopStub.exe'
            RelativeExePath      = 'DesktopStub\build\DesktopStub.exe'
            ExpectedWindowClass  = 'DesktopStubNativeSettings'
            ExpectedTitlePattern = 'DesktopStub Properties'
            MinUiaControls       = 0
            MinWin32Children     = 0
            CompanionFiles       = @('DesktopStubLiveTileBroker.exe', 'DesktopStubTileLauncher.exe')
            TrackDesktopStubProfiles = $true
            RequiredControlTypes = @()
            PrepareWorkspace     = {
                param([string]$TempDir)
                $iniPath = Join-Path $TempDir 'DesktopStub.ini'
                $logPath = Join-Path $TempDir 'DesktopStub-Settings.log'
                $escapedLog = $logPath.Replace('\', '\\')
                $iniContent = @(
                    '[Settings]'
                    '"TrayIcon" = "0"'
                    '"ShowConsole" = "0"'
                    '"Logging" = "1"'
                    "`"LogPath`" = `"$escapedLog`""
                    '"NotificationsEnabled" = "0"'
                    '"GenerateOnStartup" = "0"'
                    '"LiveTileEnabled" = "0"'
                    '"AlreadyRunningAction" = "Ignore"'
                ) -join "`r`n"
                Write-Utf8BomFile -Path $iniPath -Content ($iniContent + "`r`n")
                return [pscustomobject]@{
                    LaunchArgs = @('--ini', $iniPath, '--no-tray', '--no-monitor', '--no-startup-generate', '--no-live-tile', '--no-live-tile-relaunch-on-switch', '--settings')
                    ExitArgs   = @('--ini', $iniPath, '--exit')
                    IniPath    = $iniPath
                }
            }
        },
        [pscustomobject]@{
            Name                 = 'DesktopStub-Profiles'
            Project              = 'DesktopStub'
            ExeFileName          = 'DesktopStub.exe'
            RelativeExePath      = 'DesktopStub\build\DesktopStub.exe'
            ExpectedWindowClass  = 'DesktopStubNativeSettings'
            ExpectedTitlePattern = 'DesktopStub Properties'
            MinUiaControls       = 0
            MinWin32Children     = 0
            CompanionFiles       = @('DesktopStubLiveTileBroker.exe', 'DesktopStubTileLauncher.exe')
            TrackDesktopStubProfiles = $true
            RequiredControlTypes = @()
            PrepareWorkspace     = {
                param([string]$TempDir)
                $iniPath = Join-Path $TempDir 'DesktopStub.ini'
                $logPath = Join-Path $TempDir 'DesktopStub-Profiles.log'
                $escapedLog = $logPath.Replace('\', '\\')
                $iniContent = @(
                    '[Settings]'
                    '"TrayIcon" = "0"'
                    '"ShowConsole" = "0"'
                    '"Logging" = "1"'
                    "`"LogPath`" = `"$escapedLog`""
                    '"NotificationsEnabled" = "0"'
                    '"GenerateOnStartup" = "0"'
                    '"LiveTileEnabled" = "0"'
                    '"AlreadyRunningAction" = "Ignore"'
                ) -join "`r`n"
                Write-Utf8BomFile -Path $iniPath -Content ($iniContent + "`r`n")
                return [pscustomobject]@{
                    LaunchArgs = @('--ini', $iniPath, '--no-tray', '--no-monitor', '--no-startup-generate', '--no-live-tile', '--no-live-tile-relaunch-on-switch', '--profile-manager')
                    ExitArgs   = @('--ini', $iniPath, '--exit')
                    IniPath    = $iniPath
                }
            }
        },
        [pscustomobject]@{
            Name                 = 'PhotoCollage-Settings'
            Project              = 'PhotoCollage'
            ExeFileName          = 'PhotoCollage.exe'
            RelativeExePath      = 'legacy\PhotoCollage\build\PhotoCollage.exe'
            ExpectedWindowClass  = ''
            ExpectedTitlePattern = '^PhotoCollage settings$'
            MinUiaControls       = 4
            MinWin32Children     = 4
            RequiredControlTypes = @('Button', 'Text', 'Table', 'DataGrid', 'Pane')
            PrepareWorkspace     = {
                param([string]$TempDir)
                $iniPath = Join-Path $TempDir 'PhotoCollage.ini'
                Write-Utf8BomFile -Path $iniPath -Content "[Settings]`r`n"
                return [pscustomobject]@{
                    LaunchArgs = @('--ini', $iniPath, '--settings')
                    ExitArgs   = @()
                    IniPath    = $iniPath
                }
            }
        },
        [pscustomobject]@{
            Name                 = 'TaskSchedulerMigration-Settings'
            Project              = 'TaskSchedulerMigration'
            ExeFileName          = 'TaskSchedulerMigration.exe'
            RelativeExePath      = 'legacy\TaskSchedulerMigration\build\TaskSchedulerMigration.exe'
            ExpectedWindowClass  = ''
            ExpectedTitlePattern = '^TaskSchedulerMigration settings$'
            MinUiaControls       = 4
            MinWin32Children     = 4
            RequiredControlTypes = @('Button', 'Text', 'Table', 'DataGrid', 'Pane')
            PrepareWorkspace     = {
                param([string]$TempDir)
                $iniPath = Join-Path $TempDir 'TaskSchedulerMigration.ini'
                Write-Utf8BomFile -Path $iniPath -Content "[Settings]`r`n"
                return [pscustomobject]@{
                    LaunchArgs = @('--ini', $iniPath, '--settings')
                    ExitArgs   = @()
                    IniPath    = $iniPath
                }
            }
        },
        [pscustomobject]@{
            Name                 = 'YouTubeMusicMigrate-Settings'
            Project              = 'YouTubeMusicMigrate'
            ExeFileName          = 'YouTubeMusicMigrate.exe'
            RelativeExePath      = 'legacy\YouTubeMusicMigrate\build\YouTubeMusicMigrate.exe'
            ExpectedWindowClass  = ''
            ExpectedTitlePattern = '^YouTubeMusicMigrate settings$'
            MinUiaControls       = 4
            MinWin32Children     = 4
            RequiredControlTypes = @('Button', 'Text', 'Table', 'DataGrid', 'Pane')
            PrepareWorkspace     = {
                param([string]$TempDir)
                $iniPath = Join-Path $TempDir 'YouTubeMusicMigrate.ini'
                Write-Utf8BomFile -Path $iniPath -Content "[Settings]`r`n"
                return [pscustomobject]@{
                    LaunchArgs = @('--ini', $iniPath, '--settings')
                    ExitArgs   = @()
                    IniPath    = $iniPath
                }
            }
        },
        [pscustomobject]@{
            Name                 = 'ChromeProfileCounter-Settings'
            Project              = 'ChromeProfileCounter'
            ExeFileName          = 'ChromeProfileCounter.exe'
            RelativeExePath      = 'legacy\ChromeProfileCounter\build\ChromeProfileCounter.exe'
            ExpectedWindowClass  = ''
            ExpectedTitlePattern = '^ChromeProfileCounter settings$'
            MinUiaControls       = 4
            MinWin32Children     = 4
            RequiredControlTypes = @('Button', 'Text', 'Table', 'DataGrid', 'Pane')
            PrepareWorkspace     = {
                param([string]$TempDir)
                $iniPath = Join-Path $TempDir 'ChromeProfileCounter.ini'
                Write-Utf8BomFile -Path $iniPath -Content "[Settings]`r`n"
                return [pscustomobject]@{
                    LaunchArgs = @('--ini', $iniPath, '--settings')
                    ExitArgs   = @()
                    IniPath    = $iniPath
                }
            }
        }
    )
}

function Invoke-SingleUiSmokeTest {
    param(
        [pscustomobject]$Target,
        [string]$SourceExePath,
        [string]$ScreenshotOutputDir,
        [int]$WaitTimeoutSeconds,
        [bool]$PreserveTemp
    )

    $stopwatch = [System.Diagnostics.Stopwatch]::StartNew()
    $tempBase = if (-not [string]::IsNullOrWhiteSpace($env:RUNNER_TEMP)) { $env:RUNNER_TEMP } else { [System.IO.Path]::GetTempPath() }
    $tempDir = Join-Path $tempBase ("UiSmoke-$($Target.Name)-" + [Guid]::NewGuid().ToString('N'))
    New-Item -ItemType Directory -Path $tempDir -Force | Out-Null

    $proc = $null
    $result = [ordered]@{
        Target            = $Target.Name
        Project           = $Target.Project
        SourceExe         = $SourceExePath
        Status            = 'Failed'
        WindowTitle       = ''
        WindowClass       = ''
        WindowRect        = ''
        UiaControlCount   = 0
        UiaControlTypes   = @{}
        Win32ChildCount   = 0
        ScreenshotPath    = ''
        ScreenshotBytes   = 0
        ExitCode          = $null
        CleanShutdown     = $false
        DurationSeconds   = 0.0
        Error             = ''
    }

    $desktopStubProfilesRoot = Join-Path $env:USERPROFILE '.DesktopStub\Profiles'
    $priorProfileScopes = @{}
    $trackProfiles = [bool]($Target.PSObject.Properties['TrackDesktopStubProfiles'] -and $Target.TrackDesktopStubProfiles)
    if ($trackProfiles -and (Test-Path -LiteralPath $desktopStubProfilesRoot -PathType Container)) {
        Get-ChildItem -LiteralPath $desktopStubProfilesRoot -Directory -ErrorAction SilentlyContinue | ForEach-Object {
            $priorProfileScopes[$_.Name] = $true
        }
    }

    try {
        $copiedExe = Join-Path $tempDir (Split-Path -Leaf $SourceExePath)
        Copy-Item -LiteralPath $SourceExePath -Destination $copiedExe -Force
        if ($Target.PSObject.Properties['CompanionFiles'] -and $Target.CompanionFiles) {
            $sourceDir = Split-Path -Parent $SourceExePath
            foreach ($companion in $Target.CompanionFiles) {
                $companionSrc = Join-Path $sourceDir $companion
                if (Test-Path -LiteralPath $companionSrc -PathType Leaf) {
                    Copy-Item -LiteralPath $companionSrc -Destination (Join-Path $tempDir $companion) -Force
                }
            }
        }

        $workspace = & $Target.PrepareWorkspace $tempDir
        Write-Host "[$($Target.Name)] Launching $copiedExe $($workspace.LaunchArgs -join ' ')"

        $psi = [System.Diagnostics.ProcessStartInfo]::new($copiedExe)
        $psi.WorkingDirectory = $tempDir
        $psi.UseShellExecute = $false
        foreach ($arg in $workspace.LaunchArgs) {
            [void]$psi.ArgumentList.Add($arg)
        }

        $proc = [System.Diagnostics.Process]::Start($psi)
        if ($null -eq $proc) {
            throw "Failed to start process: $copiedExe"
        }

        $deadline = [DateTime]::UtcNow.AddSeconds($WaitTimeoutSeconds)
        $matchedWindow = $null

        while ([DateTime]::UtcNow -lt $deadline) {
            $proc.Refresh()
            if ($proc.HasExited) {
                throw "Process exited prematurely with exit code $($proc.ExitCode) before showing a visible window."
            }

            $visibleWindows = @([AiProjectsUiSmokeNative]::FindTopLevelWindowsForProcess($proc.Id))

            # Also check MainWindowHandle explicitly in case it is visible and not yet enumerated.
            if ($proc.MainWindowHandle -ne [IntPtr]::Zero) {
                $mainInfo = [AiProjectsUiSmokeNative]::GetWindowInfo($proc.MainWindowHandle)
                if ($null -ne $mainInfo -and $mainInfo.IsVisible) {
                    $alreadyPresent = @($visibleWindows | Where-Object { $_.Handle -eq $mainInfo.Handle }).Count -gt 0
                    if (-not $alreadyPresent) {
                        $visibleWindows += $mainInfo
                    }
                }
            }

            foreach ($win in $visibleWindows) {
                $children = @([AiProjectsUiSmokeNative]::GetChildControls($win.Handle))
                $childTexts = @($children | ForEach-Object { $_.Text } | Where-Object { -not [string]::IsNullOrWhiteSpace($_) })
                if (Test-LooksLikeCrashOrErrorDialog -WindowInfo $win -ChildTexts $childTexts) {
                    $crashShot = Join-Path $ScreenshotOutputDir "$($Target.Name)-crash-dialog.png"
                    try { [void](Save-WindowScreenshot -Hwnd $win.Handle -OutputPath $crashShot) } catch { }
                    throw "Unexpected error/crash dialog detected: title='$($win.Title)' class='$($win.ClassName)' text='$($childTexts -join ' | ')'"
                }

                if ($win.Width -lt 120 -or $win.Height -lt 80) {
                    continue
                }

                $classMatch = [string]::IsNullOrWhiteSpace($Target.ExpectedWindowClass) -or ($win.ClassName -eq $Target.ExpectedWindowClass)
                $titleMatch = [string]::IsNullOrWhiteSpace($Target.ExpectedTitlePattern) -or ($win.Title -match $Target.ExpectedTitlePattern)
                if ($classMatch -and $titleMatch) {
                    $matchedWindow = $win
                    break
                }
            }

            if ($null -ne $matchedWindow) {
                break
            }
            Start-Sleep -Milliseconds 200
        }

        if ($null -eq $matchedWindow) {
            $seen = @([AiProjectsUiSmokeNative]::FindTopLevelWindowsForProcess($proc.Id) | ForEach-Object {
                "class=$($_.ClassName) title='$($_.Title)' size=$($_.Width)x$($_.Height)"
            })
            $seenSummary = if ($seen.Count -gt 0) { $seen -join '; ' } else { '<none>' }
            throw "Timed out after ${WaitTimeoutSeconds}s waiting for visible window (expected class='$($Target.ExpectedWindowClass)' title~='$($Target.ExpectedTitlePattern)'). Seen: $seenSummary"
        }

        # Allow initial paint and layout to settle before UIA inspection and screenshot capture.
        Start-Sleep -Milliseconds 500
        [void][AiProjectsUiSmokeNative]::SetForegroundWindow($matchedWindow.Handle)
        Start-Sleep -Milliseconds 150

        $refreshedInfo = [AiProjectsUiSmokeNative]::GetWindowInfo($matchedWindow.Handle)
        if ($null -eq $refreshedInfo -or -not $refreshedInfo.IsVisible -or $refreshedInfo.Width -le 0 -or $refreshedInfo.Height -le 0) {
            throw 'Target window disappeared or collapsed before inspection.'
        }

        $result.WindowTitle = $refreshedInfo.Title
        $result.WindowClass = $refreshedInfo.ClassName
        $result.WindowRect = "$($refreshedInfo.Left),$($refreshedInfo.Top),$($refreshedInfo.Width)x$($refreshedInfo.Height)"

        $win32Children = @([AiProjectsUiSmokeNative]::GetChildControls($refreshedInfo.Handle))
        $result.Win32ChildCount = $win32Children.Count
        $minWin32 = if ($Target.PSObject.Properties['MinWin32Children']) { [int]$Target.MinWin32Children } else { 0 }
        if ($minWin32 -gt 0 -and $win32Children.Count -lt $minWin32) {
            throw "Win32 child enumeration found only $($win32Children.Count) child control(s); expected at least $minWin32."
        }

        $uia = Get-UiAutomationSnapshot -Hwnd $refreshedInfo.Handle
        $result.UiaControlCount = $uia.DescendantCount
        $result.UiaControlTypes = $uia.ControlTypeCounts

        if ([string]::IsNullOrWhiteSpace($uia.RootName) -and -not [string]::IsNullOrWhiteSpace($Target.ExpectedTitlePattern)) {
            throw 'UI Automation bound to target window but returned an empty root Name.'
        }

        if ($Target.MinUiaControls -gt 0 -and $uia.DescendantCount -lt $Target.MinUiaControls) {
            throw "UI Automation found only $($uia.DescendantCount) descendant control(s); expected at least $($Target.MinUiaControls)."
        }

        if ($Target.RequiredControlTypes.Count -gt 0) {
            $matchedTypes = @($Target.RequiredControlTypes | Where-Object { $uia.ControlTypeCounts.ContainsKey($_) -and $uia.ControlTypeCounts[$_] -gt 0 })
            if ($matchedTypes.Count -eq 0) {
                $foundKeys = ($uia.ControlTypeCounts.Keys | Sort-Object) -join ', '
                throw "UI Automation did not find any expected control types ($($Target.RequiredControlTypes -join ', ')); found: $foundKeys"
            }
        }

        $screenshotPath = Join-Path $ScreenshotOutputDir "$($Target.Name).png"
        $bytes = Save-WindowScreenshot -Hwnd $refreshedInfo.Handle -OutputPath $screenshotPath
        $result.ScreenshotPath = $screenshotPath
        $result.ScreenshotBytes = $bytes

        # Verify no error dialog popped up during inspection/capture.
        $postWindows = @([AiProjectsUiSmokeNative]::FindTopLevelWindowsForProcess($proc.Id))
        foreach ($win in $postWindows) {
            $children = @([AiProjectsUiSmokeNative]::GetChildControls($win.Handle))
            $childTexts = @($children | ForEach-Object { $_.Text } | Where-Object { -not [string]::IsNullOrWhiteSpace($_) })
            if (Test-LooksLikeCrashOrErrorDialog -WindowInfo $win -ChildTexts $childTexts) {
                throw "Error/crash dialog appeared during inspection: title='$($win.Title)' class='$($win.ClassName)'"
            }
        }

        # Clean close: request WM_CLOSE on the target window, plus CloseMainWindow if applicable.
        [void][AiProjectsUiSmokeNative]::PostMessage($refreshedInfo.Handle, [AiProjectsUiSmokeNative]::WM_CLOSE, [IntPtr]::Zero, [IntPtr]::Zero)
        try {
            $proc.Refresh()
            if (-not $proc.HasExited -and $proc.MainWindowHandle -ne [IntPtr]::Zero) {
                [void]$proc.CloseMainWindow()
            }
        } catch { }

        $closeDeadline = [DateTime]::UtcNow.AddSeconds(5)
        while ([DateTime]::UtcNow -lt $closeDeadline) {
            if (-not [AiProjectsUiSmokeNative]::IsWindow($refreshedInfo.Handle) -or -not [AiProjectsUiSmokeNative]::IsWindowVisible($refreshedInfo.Handle)) {
                break
            }
            Start-Sleep -Milliseconds 100
        }

        $exitHelperDiag = ''
        if ($workspace.ExitArgs.Count -gt 0 -and -not $proc.HasExited) {
            $exitPsi = [System.Diagnostics.ProcessStartInfo]::new($copiedExe)
            $exitPsi.WorkingDirectory = $tempDir
            $exitPsi.UseShellExecute = $false
            $exitPsi.RedirectStandardOutput = $true
            $exitPsi.RedirectStandardError = $true
            foreach ($arg in $workspace.ExitArgs) {
                [void]$exitPsi.ArgumentList.Add($arg)
            }
            $exitProc = [System.Diagnostics.Process]::Start($exitPsi)
            if ($null -ne $exitProc) {
                try {
                    $exitStdOut = $exitProc.StandardOutput.ReadToEndAsync()
                    $exitStdErr = $exitProc.StandardError.ReadToEndAsync()
                    if (-not $exitProc.WaitForExit(10000)) {
                        Stop-Process -Id $exitProc.Id -Force -ErrorAction SilentlyContinue
                        $exitHelperDiag = ' (exit helper timed out after 10s)'
                    } else {
                        $null = $exitStdOut.Wait(2000)
                        $null = $exitStdErr.Wait(2000)
                        $combinedOut = (($exitStdOut.Result + "`n" + $exitStdErr.Result).Trim()) -replace '\s+', ' '
                        if ($exitProc.ExitCode -ne 0 -or -not [string]::IsNullOrWhiteSpace($combinedOut)) {
                            $exitHelperDiag = " (exit helper code=$($exitProc.ExitCode): $combinedOut)"
                        }
                    }
                } finally {
                    $exitProc.Dispose()
                }
            }
        }

        $exitedCleanly = $proc.WaitForExit(3000)
        if (-not $exitedCleanly -and -not $proc.HasExited) {
            # Also post WM_CLOSE to any remaining hidden top-level windows (e.g., DesktopStub's
            # message-only/hidden resident window, which triggers RequestGracefulShutdown).
            foreach ($remainingWin in @([AiProjectsUiSmokeNative]::FindAllTopLevelWindowsForProcess($proc.Id))) {
                [void][AiProjectsUiSmokeNative]::PostMessage($remainingWin.Handle, [AiProjectsUiSmokeNative]::WM_CLOSE, [IntPtr]::Zero, [IntPtr]::Zero)
            }
            $exitedCleanly = $proc.WaitForExit(12000)
        }

        if ($exitedCleanly) {
            $result.ExitCode = $proc.ExitCode
            $result.CleanShutdown = $true
            if ($proc.ExitCode -ne 0) {
                throw "Process exited with unexpected exit code $($proc.ExitCode) during clean shutdown$exitHelperDiag."
            }
        } else {
            Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue
            [void]$proc.WaitForExit(3000)
            throw "Process did not exit cleanly within 15s after close request$exitHelperDiag; terminated via Stop-Process."
        }

        $result.Status = 'Passed'
        Write-Host "[$($Target.Name)] PASS - '$($result.WindowTitle)' ($($result.WindowRect)), UIA controls=$($result.UiaControlCount), screenshot=$bytes bytes"
    } catch {
        $result.Status = 'Failed'
        $result.Error = $_.Exception.Message
        Write-Warning "[$($Target.Name)] FAIL - $($result.Error)"
    } finally {
        if ($null -ne $proc) {
            try {
                if (-not $proc.HasExited) {
                    Stop-Process -Id $proc.Id -Force -ErrorAction SilentlyContinue
                    [void]$proc.WaitForExit(3000)
                }
            } catch { }
            $proc.Dispose()
        }

        if (-not $PreserveTemp -and (Test-Path -LiteralPath $tempDir)) {
            Remove-Item -LiteralPath $tempDir -Recurse -Force -ErrorAction SilentlyContinue
        }
        if ($trackProfiles -and -not $PreserveTemp -and (Test-Path -LiteralPath $desktopStubProfilesRoot -PathType Container)) {
            Get-ChildItem -LiteralPath $desktopStubProfilesRoot -Directory -ErrorAction SilentlyContinue | ForEach-Object {
                if (-not $priorProfileScopes.ContainsKey($_.Name)) {
                    Remove-Item -LiteralPath $_.FullName -Recurse -Force -ErrorAction SilentlyContinue
                }
            }
        }

        $stopwatch.Stop()
        $result.DurationSeconds = [Math]::Round($stopwatch.Elapsed.TotalSeconds, 2)
    }

    return [pscustomobject]$result
}

try {
    Initialize-UiSmokeAssemblies
    Initialize-NativeInterop
} catch {
    $initError = $_.Exception.Message
    $summaryPath = Join-Path $ScreenshotDir 'ui-smoke-summary.json'
    $failSummary = [ordered]@{
        GeneratedUtc   = [DateTime]::UtcNow.ToString('o')
        RepoRoot       = $RepoRoot
        ScreenshotDir  = $ScreenshotDir
        TimeoutSeconds = $TimeoutSeconds
        InitError      = $initError
        Total          = 0
        Passed         = 0
        Failed         = 1
        Results        = @()
    }
    $failSummary | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath $summaryPath -Encoding utf8
    Write-Error "UI smoke initialization failed: $initError"
    exit 1
}

$allTargets = Get-SupportedUiTargets
$selectedPairs = [System.Collections.Generic.List[pscustomobject]]::new()

if (-not [string]::IsNullOrWhiteSpace($ExePath)) {
    $resolvedExe = [System.IO.Path]::GetFullPath($ExePath)
    if (-not (Test-Path -LiteralPath $resolvedExe -PathType Leaf)) {
        throw "Specified -ExePath does not exist: $resolvedExe"
    }
    $exeLeaf = Split-Path -Leaf $resolvedExe
    $matchedTargets = @($allTargets | Where-Object { $_.ExeFileName -ieq $exeLeaf })
    if ($Targets.Count -gt 0) {
        $matchedTargets = @($matchedTargets | Where-Object { $Targets -contains $_.Name })
    }
    if ($matchedTargets.Count -eq 0) {
        $supported = ($allTargets | ForEach-Object { $_.ExeFileName } | Select-Object -Unique) -join ', '
        throw "Executable '$exeLeaf' does not match a supported UI smoke target ($supported)."
    }
    foreach ($t in $matchedTargets) {
        $selectedPairs.Add([pscustomobject]@{ Target = $t; Exe = $resolvedExe })
    }
} else {
    $normalizedProjects = @(
        $Projects |
            ForEach-Object { $_ -split ',' } |
            ForEach-Object { $_.Trim() } |
            Where-Object { -not [string]::IsNullOrWhiteSpace($_) }
    )
    $includeAll = ($normalizedProjects.Count -eq 0) -or ($normalizedProjects -contains 'All')

    $missingRequestedBinaries = [System.Collections.Generic.List[string]]::new()
    foreach ($t in $allTargets) {
        if ($Targets.Count -gt 0 -and -not ($Targets -contains $t.Name)) {
            continue
        }
        if (-not $includeAll -and -not ($normalizedProjects -contains $t.Project)) {
            continue
        }
        $candidateExe = Join-Path $RepoRoot $t.RelativeExePath
        if (-not (Test-Path -LiteralPath $candidateExe -PathType Leaf)) {
            if (-not $includeAll -or $Targets.Count -gt 0) {
                $missingRequestedBinaries.Add("$($t.Name) ($candidateExe)")
                Write-Error "[$($t.Name)] Required UI smoke-test binary not found at $candidateExe"
            } else {
                Write-Host "[$($t.Name)] Skipping: binary not found at $candidateExe"
            }
            continue
        }
        $selectedPairs.Add([pscustomobject]@{ Target = $t; Exe = $candidateExe })
    }
    if ($missingRequestedBinaries.Count -gt 0) {
        Write-Error ("Missing built binary for explicitly requested UI smoke target(s): " + ($missingRequestedBinaries -join ', '))
        exit 1
    }
}

$results = [System.Collections.Generic.List[pscustomobject]]::new()
if ($selectedPairs.Count -eq 0) {
    Write-Error 'No built UI smoke-test targets matched the current selection (missing built binaries?).'
    exit 1
} else {
    foreach ($pair in $selectedPairs) {
        $r = Invoke-SingleUiSmokeTest `
            -Target $pair.Target `
            -SourceExePath $pair.Exe `
            -ScreenshotOutputDir $ScreenshotDir `
            -WaitTimeoutSeconds $TimeoutSeconds `
            -PreserveTemp ([bool]$KeepTemp)
        $results.Add($r)
    }
}

$summaryPath = Join-Path $ScreenshotDir 'ui-smoke-summary.json'
$summaryObject = [ordered]@{
    GeneratedUtc   = [DateTime]::UtcNow.ToString('o')
    RepoRoot       = $RepoRoot
    ScreenshotDir  = $ScreenshotDir
    TimeoutSeconds = $TimeoutSeconds
    Total          = $results.Count
    Passed         = @($results | Where-Object { $_.Status -eq 'Passed' }).Count
    Failed         = @($results | Where-Object { $_.Status -eq 'Failed' }).Count
    Results        = @($results)
}
$summaryObject | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $summaryPath -Encoding utf8

Write-Host ''
Write-Host "UI smoke summary written to: $summaryPath"
Write-Host "Total: $($summaryObject.Total) | Passed: $($summaryObject.Passed) | Failed: $($summaryObject.Failed)"

if ($summaryObject.Failed -gt 0) {
    exit 1
}
exit 0
