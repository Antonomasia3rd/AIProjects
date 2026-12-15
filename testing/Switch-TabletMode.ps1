<#
.SYNOPSIS
Switches Tablet Mode through the Windows 10 Tablet Mode restoration mod, from
a script.

.DESCRIPTION
Posts the mod's "Tablet mode" menu command (WM_COMMAND 0x7E10) to the window
behind its notification-area icon, which switches the mode exactly as the
icon's menu item does. Unlike a click on the icon, it does not close an open
Start, so a switch can be tested while Start is showing: run it with a delay,
then open Start.

Needs the mod's "Show a Tablet Mode icon in the notification area" option.
The window is found by its class. PowerShell passes $null to a native string
parameter as an empty string, which FindWindow would read as "a window with
no title"; [NullString]::Value passes a real NULL.

.PARAMETER DelaySeconds
Seconds to wait before switching.

.EXAMPLE
.\Switch-TabletMode.ps1 -DelaySeconds 4
Switches four seconds from now; open Start in the meantime.
#>
param(
    [ValidateRange(0, 3600)]
    [double]$DelaySeconds = 0
)

if (-not ('TabletModeTesting.Native' -as [type])) {
    Add-Type -Namespace TabletModeTesting -Name Native -MemberDefinition @'
[DllImport("user32.dll", CharSet = CharSet.Unicode, EntryPoint = "FindWindowW", ExactSpelling = true)]
public static extern System.IntPtr FindWindow(string className, string windowName);
[DllImport("user32.dll", CharSet = CharSet.Unicode, EntryPoint = "PostMessageW", ExactSpelling = true, SetLastError = true)]
public static extern bool PostMessage(System.IntPtr hwnd, uint message, System.IntPtr wParam, System.IntPtr lParam);
'@
}

$trayWindowClass = 'Windhawk.Win10TabletModeRestoration.TrayWindow'
$WM_COMMAND = 0x0111
$tabletModeMenuCommand = 0x7E10

if ($DelaySeconds -gt 0) {
    Start-Sleep -Milliseconds ([int]($DelaySeconds * 1000))
}

$trayWindow = [TabletModeTesting.Native]::FindWindow($trayWindowClass, [NullString]::Value)
if ($trayWindow -eq [IntPtr]::Zero) {
    Write-Error "The mod's tray window was not found. Is the mod running with its notification-area icon on?"
    exit 1
}
if (-not [TabletModeTesting.Native]::PostMessage(
        $trayWindow, $WM_COMMAND, [IntPtr]$tabletModeMenuCommand, [IntPtr]::Zero)) {
    Write-Error ("PostMessage failed: {0}" -f [Runtime.InteropServices.Marshal]::GetLastWin32Error())
    exit 2
}
"Asked the mod to switch Tablet Mode at {0}" -f (Get-Date -Format 'HH:mm:ss.fff')
