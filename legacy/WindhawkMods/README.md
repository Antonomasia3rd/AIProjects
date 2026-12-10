# WindhawkMods

Source-only local Windhawk mods and the LockScreenWin10 research project.
Windhawk manages their settings, loading and compilation; these sources remain
under `legacy/` rather than the shared AIProjects application runtime.

LogonUI Tweaks' historical alpha5g notes and inert tests live in
[LogonUITweaksResources](LogonUITweaksResources/LogonUiTweaksCandidate.md),
separate from `TestWindhawkMods.cmd`, with its
[version history](LogonUITweaksResources/Changelog.md) and the script that
moves settings to 0.7.0's names (`MigrateSettings-0.7.ps1`). 0.8.28
adds the `statusScreen` settings group (full-screen vs wallpaper+picture view
overrides, Windows 8.1/10/11/accent/custom full-screen status background
colours respecting High Contrast, `beside` horizontal spinner layout across
`DisplayMessageUserControl` and `CredentialDisplayMessageUserControl`, Windows 10
dotted spinner selector override on 26H2+, and optional sharp corners for
sign-in controls) along with symbol-free `LogonResolve` readers (`0` wrong across
`269` PDB-backed images `10240`..`28000`), alongside 0.8.27's split bottom-button
layouts (`buttons.position` `windows81` / `split`) and 0.8.26's module
retention and Live Wallpaper checks. The x64 build passes syntax compilation (0
warnings under Windhawk editor flags), `BuildLogonUiTweaks.ps1`, 125 inert
startup/rollback checks, 9 user-list identity checks, 54 screen position checks,
39 status screen logic checks, off-screen XAML island harnesses (`xt10` 163,
`xt16` 84, `xt23` 31, `xt24` 24, `xt25` 17), `wbx\tools\s1.ps1` (265 images, 0
wrong) + `s1_status_check.exe` (269 images, 0 wrong), and resolver checks
against the Windows 10 22H2 and Windows 11 26H2 ISOs plus the hash-verified
Winbindex Windows 10 1809 DLL. The user confirmed the Change a password and
Ctrl+Alt+Delete button paths on the prior 0.8.26 test build and dragging on
1809; the 0.8.26 alignment/return changes, 0.8.27 split bottom-button layouts,
0.8.28 status screens/sharp corners, and 1809 Live Wallpaper with playback
still await a real LogonUI check. Cross-architecture syntax checks fail in the
x86 and ARM64 PE unwind resolver paths; this remains x64-only. The native Back
path remains enabled and has been confirmed on 1809 and the current system
(review entry L6).

The catalog below lists the **23 top-level mod sources** (23 distinct IDs);
`LockScreenWin10` adds 5 variant sources and one more ID. Names, versions and
declared purposes come from the source headers. The 27 sources present on
November 22 built with Windhawk's compiler (`-Wall -Wextra`, no warnings), and
`ep-camera-osd-fix` does too (December 4). Review
findings and fixes are in
[docs/luna-windhawk-review-2026-11-13.md](../../docs/luna-windhawk-review-2026-11-13.md);
building does not establish runtime behavior or safe combinations of mods.

## Local mod catalog

| Source | Mod ID | Name / version | Declared purpose |
| --- | --- | --- | --- |
| [local@always-uiaccess.wh.cpp](local@always-uiaccess.wh.cpp) | `always-uiaccess` | Always UIAccess · 2.4.3 | Creates or patches allowlisted child processes as UIAccess from selected hook hosts. |
| [local@appsfolder-unhide-hidden-apps.wh.cpp](local@appsfolder-unhide-hidden-apps.wh.cpp) | `appsfolder-unhide-hidden-apps` | AppsFolder Unhide Hidden Apps · 1.1 | Adds selected hidden AppUserModelIDs to `shell:AppsFolder` enumeration. |
| [local@audio-session-mute-observer.wh.cpp](local@audio-session-mute-observer.wh.cpp) | `audio-session-mute-observer` | Audio Session Mute Observer / Multi-Session Probe · 0.6.0 | Research probe: observes (and optionally suppresses) Audiosrv's session-switch mute on one exact `AudioSrvPolicyManager.dll` build. Overlaps `keep-session-audio-playing`. |
| [local@center-window-geometry.wh.cpp](local@center-window-geometry.wh.cpp) | `center-window-geometry` | Center Windows + Geometry · 0.2 | Centers new windows and displays position and dimensions while moving or resizing. |
| [local@dwm-3d-experiment.wh.cpp](local@dwm-3d-experiment.wh.cpp) | `dwm-3d-experiment` | DWM 3D Transforms · 0.3 | Experiments with older Windows 3D animations through internal DWM visuals. |
| [local@ep-camera-osd-fix.wh.cpp](local@ep-camera-osd-fix.wh.cpp) | `ep-camera-osd-fix` | ExplorerPatcher camera notice fix · 1.0.0 | Stops ExplorerPatcher's taskbar (`ep_taskbar.*.dll`) from crashing Explorer when an app turns the camera on or off with `NoPhysicalCameraLED` set, and makes its camera notice hide on the lock screen as Windows 10's did. Changes only code it finds exactly; checked against ExplorerPatcher 26100.8457.70.4. |
| [local@ep-colored-running-indicators.wh.cpp](local@ep-colored-running-indicators.wh.cpp) | `ep-colored-running-indicators` | Classic taskbar colored running indicators · 0.12 | Customizes per-app running indicators on ExplorerPatcher and selected native classic taskbars. |
| [local@four-finger-touch-probe.wh.cpp](local@four-finger-touch-probe.wh.cpp) | `four-finger-touch-probe` | Four-Finger Touchscreen Hold Probe · 0.2.0 | Diagnostic: a hotkey injects four touchscreen contacts to test Windows 11's four-finger preview. |
| [local@keep-session-audio.playing.wh.cpp](local@keep-session-audio.playing.wh.cpp) | `keep-session-audio-playing` | Keep audio playing in switched-away sessions · 0.2.0 | Prevents the previous console session's audio from being muted during user switching. |
| [local@lockapp-xaml-dumper.wh.cpp](local@lockapp-xaml-dumper.wh.cpp) | `lockapp-xaml-dumper` | LockApp XAML Dumper · 0.5.0 | Records LockApp's XAML tree, properties, geometry and visual states for offline comparison. |
| [local@logonui-battery-volume-controls.wh.cpp](local@logonui-battery-volume-controls.wh.cpp) | `logonui-battery-volume-controls` | LogonUI Battery & Volume Controls · 1.0.0 | Adds configurable battery and volume controls to sign-in and security screens. |
| [local@logonui-scale.wh.cpp](local@logonui-scale.wh.cpp) | `logonui-scale` | LogonUI Custom Scale · 1.0.1 | Gives the sign-in screen independent XAML scaling and input-coordinate compensation. Merged into LogonUI Tweaks 0.1.0-alpha5v (Custom scale); don't run both. |
| [local@logonui-tweaks.wh.cpp](local@logonui-tweaks.wh.cpp) | `logonui-tweaks` | LogonUI Tweaks · 0.8.28 | Brings Windows 8.1's sign-in and lock screen features back to Windows 10 and 11 and adds extra controls; includes 0.8.28 status screen view/colour overrides, horizontal & dotted status spinner options, and sharp corners, plus split bottom-button layouts (`windows81` / `split`) and Cleanup-verified module retention. New 0.8.26–0.8.28 changes and 1809 Live Wallpaper still await real LogonUI verification. |
| [local@mouse-7.wh.cpp](local@mouse-7.wh.cpp) | `mouse-7` | MOUSE-7 — Tablet Mode mouse diagnostic suite · 1.0.16 | Collects Tablet Mode mouse and shell window-management diagnostics. |
| [local@rhythm-doctor-multiwindow-taskbar.wh.cpp](local@rhythm-doctor-multiwindow-taskbar.wh.cpp) | `rhythm-doctor-multiwindow-taskbar` | Rhythm Doctor multi-window taskbar entries · 0.5.3 | Exposes Rhythm Doctor's auxiliary windows on the taskbar, with an opt-in multi-monitor ownership experiment. |
| [local@snipping-tool-border-fix.wh.cpp](local@snipping-tool-border-fix.wh.cpp) | `snipping-tool-border-fix` | Snipping Tool Border Fix · 1.0 | Disables extended-frame-bound queries in Snipping Tool to avoid the Smart Crop border issue. |
| [local@soft-lock-screen-combined-lab.wh.cpp](local@soft-lock-screen-combined-lab.wh.cpp) | `soft-lock-screen-combined-lab` | Soft Lock Screen Combined Lab · 0.3.53f | Experiments with dismissible lock-screen presentation and passive LockApp validation for a specific Windows build. |
| [local@soft-lock-screen-native.wh.cpp](local@soft-lock-screen-native.wh.cpp) | `soft-lock-screen-native` | Native Soft Lock Screen Trigger · 0.1.0 | Research candidate: asks Windows' own lock-screen controller for the dismissible lock screen (Ctrl+Shift+L) on one exact build. Deferred; not installed. |
| [local@window-band-preference.wh.cpp](local@window-band-preference.wh.cpp) | `window-band-preference` | Window Band Preference · 0.2.1 | Replaces the requested ZBID for explicit banded window creation in explicitly listed processes without changing token privileges. |
| [local@window-lock-band.wh.cpp](local@window-lock-band.wh.cpp) | `window-lock-band` | Window Lock Band · 2.2.0 | Moves existing windows of listed processes into a chosen Z-order band on triggers (locked, display off, ...) through Explorer's IAM key. Overlaps `window-band-preference`. |
| [local@windows-10-tablet-mode-restoration.wh.cpp](local@windows-10-tablet-mode-restoration.wh.cpp) | `windows-10-tablet-mode-restoration` | Windows 10 Tablet Mode restoration · 0.5.22 | Restores surviving Tablet Mode shell, taskbar, Start and app-switch behavior on Windows 11, publishes the system-wide Tablet Mode signal, starts the shell in Tablet Mode the way Windows 10 did, and switches modes at run time. Includes the former `explorerpatcher-tablet-mode-toggle` (its tray icon and taskbar menu item are opt-in). Also loads into `dwm.exe`, where one hook (24H2 and later, address harvested per build) relays the kernel's title-bar drag hand-off to Explorer, and into `sihost.exe`, where one such hook passes on UWP apps' answers to the taskbar's Back. |
| [local@windows-11-lockapp-styler.wh.cpp](local@windows-11-lockapp-styler.wh.cpp) | `windows-11-lockapp-styler` | Windows 11 Lock Screen Styler - Windows 10 layout · 1.0.3 | Windows 10 layout variant of the Lock Screen Styler. |
| [local@word-hide-upgrade-your-plan.wh.cpp](local@word-hide-upgrade-your-plan.wh.cpp) | `word-hide-upgrade-your-plan` | Word - Remove Upgrade button · 1.1.0 | Removes Word's Upgrade button and reclaims its title-bar space. |

## LockScreenWin10 sources and variants

[LockScreenWin10/README.md](LockScreenWin10/README.md) describes its layout,
preferences and validation history. Its retained input sources and generated
variants share mod IDs with some local files above; they are alternatives, not
additional independent mods to enable together.

| Source | Mod ID | Header version / role |
| --- | --- | --- |
| [builds/lockapp-xaml-dumper.wh.cpp](LockScreenWin10/builds/lockapp-xaml-dumper.wh.cpp) | `lockapp-xaml-dumper` | 0.5.0 · generated dumper variant |
| [builds/windows-11-lockapp-styler.wh.cpp](LockScreenWin10/builds/windows-11-lockapp-styler.wh.cpp) | `windows-11-lockapp-styler` | 1.0.3 · Windows 10 layout variant |
| [sources/lockapp-xaml-dumper.wh.cpp](LockScreenWin10/sources/lockapp-xaml-dumper.wh.cpp) | `lockapp-xaml-dumper` | 0.3.0 · retained input source |
| [sources/windows-11-lockapp-styler.wh.cpp](LockScreenWin10/sources/windows-11-lockapp-styler.wh.cpp) | `windows-11-lockapp-styler` | No header version · retained input source |
| [sources/windows-11-notification-center-styler.wh.cpp](LockScreenWin10/sources/windows-11-notification-center-styler.wh.cpp) | `windows-11-notification-center-styler` | 1.6 · retained Notification Center / Action Center styling source |

## Usage

Import the `.wh.cpp` source in Windhawk or copy the files back into Windhawk's
local mod source folder:

```text
C:\ProgramData\Windhawk\ModsSource
```

Top-level filenames generally use Windhawk's `local@<mod-id>.wh.cpp` convention.
Keep the existing spelling of `local@keep-session-audio.playing.wh.cpp`; its
header mod ID is `keep-session-audio-playing`.

## Build

These files are compiled and loaded by Windhawk. They are not part of
`.github\scripts\build-windows.cmd` and are intentionally absent from
`.github\project-map.json`.

When Windhawk is installed, the following script performs local x64 and x86
syntax checks for **Always UIAccess, AppsFolder Unhide Hidden Apps and Snipping
Tool Border Fix only**:

```cmd
TestWindhawkMods.cmd
```

Set `WINDHAWK_COMPILER` to the full path of Windhawk's `clang++.exe` when it is not installed under a standard location.
The script does not cover the other catalog entries or prove that hooks work
on the installed Windows build.

## Safety

These mods hook Windows or application process behavior. Enable them one at a
time and verify the target process list in Windhawk before broad use.

`always-uiaccess` expects Windhawk to be running as a service so the service
process can use `SeTcbPrivilege` to set `TokenUIAccess`. Requests are bound to
the requesting process and actual child image, and unsupported CreateProcess
semantics fall back to suspended in-process creation before token patching.
Settings reloads atomically publish immutable snapshots shared by hooks and
workers, so in-flight operations finish against one coherent generation while
later operations use the replacement settings.
Its service-broker path still cannot perfectly reproduce every caller-owned
console, affinity, or job relationship, so test each allowlisted application.

`window-band-preference` only rewrites the band argument supplied to the
undocumented `CreateWindowInBand` and `CreateWindowInBandEx` exports, and only
in processes named in its own exact "Target processes" list. An empty list
installs no hooks anywhere, despite the mod's broad `@include *`. Blank rows
are skipped, so a name added below the default blank row still counts. It does not
change tokens or permissions, and it retries the application's original band
only when Windows refuses the preferred one. ZBID values are Windows-defined;
a selected protected band does not grant access to it and cannot by itself put
a normal process above the lock screen. In a shell host that already holds
window-band access an override does succeed and changes real shell z-order, so
the mod logs a warning when one is listed.

`appsfolder-unhide-hidden-apps` hooks shell AppsFolder enumeration in Explorer
and shell hosts. It compares configured extra PIDLs through the AppsFolder
itself and suppresses an extra when Windows already returned the same item, so
future shell changes do not create duplicate entries. `snipping-tool-border-fix` limits itself to `SnippingTool.exe`
and deliberately makes `DWMWA_EXTENDED_FRAME_BOUNDS` queries return
`E_NOTIMPL`, forcing Snipping Tool away from the Smart Crop path that exhibits
the border issue.
