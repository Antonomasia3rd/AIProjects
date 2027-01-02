# 🧩 WindhawkMods

Source-only C++ mods for [Windhawk](https://windhawk.net/). Import any `.wh.cpp` file in Windhawk to compile and load it—these are not built as standalone `.exe` releases.

## 🚀 How to Use

1. Open **Windhawk** and create/import a new mod using any `.wh.cpp` file below, or on Windhawk 2.0+ run `windhawk-cli.exe mod install --file <path>` directly from an elevated shell so default settings initialize properly.
2. Compile and enable mods **one at a time**, checking each mod's target process list first.

## 📂 Mod Catalog

### Sign-in, Lock Screen & Shell
- **[LogonUI Tweaks](local@logonui-tweaks.wh.cpp)** (`0.8.47`) — Brings Windows 8.1 sign-in/lock-screen features to Windows 10/11, plus battery/volume controls, custom status screens, split buttons, opt-in custom secure-desktop launchers, and scaling.
- **[Winlogon Tweaks](local@winlogon-tweaks.wh.cpp)** (`0.6.0`) — Centralized `winlogon.exe` / `svchost.exe` / `dwm.exe` hotkeys, ACPI power-button multi-tap actions, native animated Screen Rotation hotkeys (DWM), & key remapping: Screen Off Without Sleep (umpo ALPC or native ScreenOff, with PowerToys Awake override & lid-close support), Genuine Soft Lockscreen, Native Slide to Shutdown, Winlogon-level Keyboard Manager media/custom remaps, and opt-in Secure Desktop auto-launch (replacing `SecureDesktopLauncher`)—symbol-free offline PE resolution on Win 8–11, Windhawk 1.7+ compatible.
- **[Windows 10 Tablet Mode restoration](local@windows-10-tablet-mode-restoration.wh.cpp)** (`0.5.22`) — Restores Windows 10 Tablet Mode shell, taskbar, Start, and switching behavior on Windows 11.
- **[Windows 8/8.1 Desktop Tile](local@desktop-live-tile.wh.cpp)** (`0.2.0`) — Injects a native fileless Windows 8/8.1 `Desktop` tile (pinned to a target or first Start group) and first-class **All Apps** entry with live desktop wallpaper in the Windows 10 Start menu (native Win10 or Win11 + ExplorerPatcher) without `.lnk` shortcuts, AppX packages, or WNS Live Tiles.
- **[Windows NT Alt+Tab restoration](local@windows-nt-alt-tab-restoration.wh.cpp)** (`0.1.1`) — Restores the classic Windows NT–Windows 11 23H2 Alt+Tab switcher removed from the kernel in Windows 11 24H2.
- **[Windows 11 Lock Screen Styler — Win10 layout](local@windows-11-lockapp-styler.wh.cpp)** (`1.0.3`) — Windows 10 lock-screen layout variant (see also [LockScreenWin10](LockScreenWin10/README.md)).
- **[ExplorerPatcher camera notice fix](local@ep-camera-osd-fix.wh.cpp)** (`1.0.1`) — Fixes ExplorerPatcher taskbar crashes on camera toggle and hides the notice on the lock screen.
- **[Classic taskbar colored running indicators](local@colored-running-indicators.wh.cpp)** (`0.17`) — Customizes per-app running indicators on Windows 10 (10240–19045 / Server 20348), Windows 11 classic (`22000`–`22631`), and ExplorerPatcher taskbars with symbol-free offline resolution, `finalOutput` post-transform, and opt-in Rhythm Doctor `DesktopColor` sync.
- **[Startup Apps Scheduler](local@startup-apps-scheduler.wh.cpp)** (`1.3.0`) — Schedule, reorder, delay, filter, or interactively pick Windows Startup Apps across Win7–Win11 with offline PE resolution.
- **[AppsFolder Unhide Hidden Apps](local@appsfolder-unhide-hidden-apps.wh.cpp)** (`2.1.0`) — Unhides normally hidden packaged (`AppListEntry="none"`) and Win32 apps in `shell:AppsFolder`, Start Menu, and Windows Search.
- **[Touchpad Touchscreen-Style Gestures](local@touchpad-touch-gestures.wh.cpp)** (`0.4.0`) — Turns multi-finger Precision Touchpad swipes into real synthetic touchscreen gestures for Chromium, Electron, and UWP apps.
- **[Touchpad Enhancements](local@touchpad-enhancements.wh.cpp)** (`0.5.2`) — Brings Windows 11 2026 Precision Touchpad enhancements (single-finger edge scroll, auto-scroll, scroll/zoom speed & acceleration, right-click zone sizing) plus 3-/4-finger touchscreen animations to older builds.
- **[Explorer Tweaks](local@explorer-tweaks.wh.cpp)** (`0.1.0`) — Pauses/blanks desktop wallpaper rendering on external or untrusted displays (e.g. public projectors) inside `explorer.exe` (`shell32.dll` `CWallpaperRenderer`) with zero flash, trusted-display allowlist, and a `Win+Alt+Shift+W` toggle hotkey.
- **[DWM Flyout & Popup Animation Fix](local@dwm-flyout-animation-fix.wh.cpp)** (`0.2.2`) — Fixes Windows 10/11 `uDWM.dll` and Settings charm regressions breaking enter and exit storyboards (`CShowPopup`, `CHidePopup`, `CSlideInCharm`, `CSlideOutCharm` `0x3080002A -> 0x3000002A`) and causing a Windows 11 1 px / outside-margin animation shift & edge clip on popup and flyout windows (Charm Tray Settings charm, Volume/Brightness sliders, Shutdown flyout, `OpenWith.exe`, `DisplaySwitch.exe` outer frame, and other `DwmpBeginTransitionRequest` popups) with zero hardcoded struct offsets.

### Windows, Apps & Audio
- **[Center Windows + Geometry](local@center-window-geometry.wh.cpp)** (`0.2.1`) — Centers new windows and displays coordinates/size while moving or resizing.
- **[Snipping Tool Border Fix](local@snipping-tool-border-fix.wh.cpp)** (`1.0.1`) — Avoids the Smart Crop border issue in Snipping Tool.
- **[Word — Remove Upgrade button](local@word-hide-upgrade-your-plan.wh.cpp)** (`1.2.0`) — Hides Microsoft Word's Upgrade button in the title bar.
- **[Rhythm Doctor Desktop Enhancements](local@rhythm-doctor-desktop-enhancements.wh.cpp)** (`0.9.4`) — Enhances Rhythm Doctor's real desktop window-dance mode with per-window taskbar entries, live GPU wallpaper hue/tint/overlay sync for simulated `DesktopColor` events, and IPC sync for colored taskbar running indicators.
- **[Metrolist DWM Backdrop](local@metrolist-dwm-backdrop.wh.cpp)** (`2.3.1`) — Enables Acrylic, Mica, Tabbed, or BlurBehind DWM backdrops in Metrolist Desktop with background-only Skia translucency, live setting updates, and clean unload.
- **[Keep audio playing in switched-away sessions](local@keep-session-audio-playing.wh.cpp)** (`0.2.1`) — Prevents audio from muting when switching Windows user sessions.
- **[Energy Saver Fixes](local@energy-saver-fixes.wh.cpp)** (`3.0.0`) — Fixes Windows 11 24H2+ Energy Saver regressions from a single Power service host (`umpo.dll`), symbol-free: restores legacy Battery Saver signals and caches `UmpoInternalGetPowerModeSchema` to eliminate 100–270 ms power-setting stalls and brightness slider jumping (rebranded from `restore-legacy-battery-saver-signal`).
- **[Always UIAccess](local@always-uiaccess.wh.cpp)** (`2.4.5`) — Launches/patches allowlisted child processes as UIAccess via Windhawk's service.
- **[Charm Tray](local@charm-tray.wh.cpp)** (`0.7.6`) — Dedicated Windhawk tool mod (`windhawk.exe`) with a system tray launcher, global hotkeys, and native in-host Windows 8.1 Charms flyout restoration (**Settings**, **Devices**, **Share**, **Search**, **Project**) on Windows 8+ (including Windows 10/11); Windhawk port of `CharmTray`.
- **[Notification Policy Tweaks](local@notification-policy-tweaks.wh.cpp)** (`0.2.0`) — Overrides Windows notification lock-screen (`AllowContentAboveLock`), banner (`ShowBanner`), and sound (`SoundFile`) policies in-memory inside `NotificationController.dll` (`WpnUserService`) without modifying the registry; consolidates `AllowContentAboveLock` and `YourPhoneHideBanner`.
- **[ASUS Tweaks](local@asus-tweaks.wh.cpp)** (`0.4.0`) — Native ASUS System Control Interface v3 (`AsusOptimization.exe`) bridge (Battery Care Mode 80%/100%, Instant Full-Charge 24h, Fan Mode, Backlight, Fn-Lock), universal `CheckNotification` Fn-key remapper (disable, remap to another ASUS code, send Windows shortcut, launch command, or toggle Battery Care / Instant Full-Charge), RDP-safe `winlogon.exe` hotkeys, and event-driven bidirectional Windows Power Mode ↔ ASUS Fan Mode sync.
- **[Window Lock Band](local@window-lock-band.wh.cpp)** (`2.4.0`) — Moves allowlisted windows into configurable Z-order bands via `explorer.exe` (IAM), with optional `CreateWindowInBand`/`Ex` override for targeted processes (merged from the retired `window-band-preference`).
- **[PowerShell ClickFix & Remote-Exec Guard](local@powershell-clickfix-guard.wh.cpp)** (`0.1.0`) — Symbol-free `powershell.exe` / `pwsh.exe` guard that inspects startup arguments (including decoded `-EncodedCommand`) and hooks `AmsiScanBuffer` / `AmsiScanString` to prompt before ClickFix-style remote download-and-execute payloads run.
- **[Old Error Reporting (Classic WER Crash Dialog)](local@old-error-reporting.wh.cpp)** (`0.2.0`) — Symbol-free `WerFault.exe` mod restoring Windows 7/8 detailed crash dialogs (`WerUICreate`), in-memory `DontShowUI = 0` override, suppressed `explorer.exe`/restart-app crash dialogs (`WerReportSubmit`), configurable Z-order band (`ZBID`, including `ZBID_UIACCESS` above Start Screen), and opt-in non-native asynchronous crashed-app closing (`closeCrashedAppAsync`).
- **[Classic Device Setup Window](local@classic-device-setup.wh.cpp)** (`0.1.0`) — Symbol-free `DsmUserTask.exe` mod restoring the minimized-by-default Windows 8 / early Windows 10 **Device Setup** progress window (`Dsui.dll` `CDSUITask` via `xwizards.dll`) and optionally suppressing the modern setup-started / device-ready toasts.

### Research & Diagnostics
- **[DWM 3D Transforms](local@dwm-3d-experiment.wh.cpp)** (`0.3.1`), **[LockApp XAML Dumper](local@lockapp-xaml-dumper.wh.cpp)** (`0.5.0`), and **[Audio Session Mute Observer](local@audio-session-mute-observer.wh.cpp)** (`0.6.1`).

## ⚠️ Safety

Windhawk mods hook live Windows and application processes. Test one mod at a time, avoid running overlapping mods together (such as duplicate `LockScreenWin10` variants), and note that `always-uiaccess` relies on Windhawk's elevated service.

## 📐 Template Structure Standard

All 32 mods are authored in `legacy/WindhawkMods/src/*.wh.src.cpp` and bundled into `legacy/WindhawkMods/*.wh.cpp` via `tools/BuildWindhawkMods.ps1` (verified in CI with `-Check`). Templates follow a consistent top-to-bottom layout with readable vertical formatting:

1. `// ==WindhawkMod==` metadata header (aligned to column 20)
2. `// ==WindhawkModReadme==` documentation block
3. `// ==WindhawkModSettings==` YAML block (boolean `true`/`false` switches, shared `diagnostics:` group last)
4. `// @include-dep "dependencies/WindhawkCommon/..."` shared headers (`wh_hook_drain.h`, `wh_file_log.h`, `wh_pe_resolve.h`) + `g_fileLogger` / `LoadFileLoggerSettings()` / `ModLog(...)`
5. Implementation helpers and hooks
6. `// Windhawk Lifecycle` banner + `Wh_ModInit`, `Wh_ModAfterInit`, `Wh_ModSettingsChanged`, `Wh_ModBeforeUninit`, and `Wh_ModUninit` exports

## 🛠️ Build & Developer Docs

With Windhawk installed, run local x64/x86 syntax checks on the core checked mods:

```cmd
TestWindhawkMods.cmd
```

For LogonUI Tweaks test history, `LockScreenWin10` variant files, and hook safety internals, see **[DEVELOPER.md](DEVELOPER.md)** and [docs/luna-windhawk-review-2026-11-13.md](../../docs/archive/luna-windhawk-review-2026-11-13.md).
