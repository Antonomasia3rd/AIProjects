# Review of the Windhawk mods

Sections 1-5 review the Luna-written changes (November 13 and 22). Section 6
covers every mod in `legacy/WindhawkMods` (November 22).

Scope: the uncommitted `legacy/WindhawkMods` work produced in the Codex "Luna"
threads of October 26-31. Method: reading each diff or new file in full,
checking claims against the binaries on this machine (Windows 11 25H2 build
26200.6584, ExplorerPatcher 26100.8457.70.4, Windhawk 1.7.3), and building each
source the way Windhawk does. Nothing was installed, injected or hot-reloaded,
and no mounted image of another Windows build was available, so per-build
offsets for other builds are **not** re-verified here.

Status legend: **fixed** = changed in the working tree by this review;
**open** = reported, not changed.

## Builds

Each source was compiled and linked against `windhawk.lib` with only the
options its own header declares, into a scratch directory:

| Source | Result |
| --- | --- |
| `local@logonui-tweaks.wh.cpp` (alpha5h + L1) | links, 141 s |
| `local@ep-colored-running-indicators.wh.cpp` (0.12) | links |
| `local@explorerpatcher-tablet-mode-toggle.wh.cpp` (0.4.0) | links, no warnings with `-Wall -Wextra` |
| `local@soft-lock-screen-native.wh.cpp` (0.1.0) | **failed to link as written**; links after S2 |
| `local@window-band-preference.wh.cpp` (0.2.0) | links for x64 and x86, no warnings with `-Wall -Wextra` |

A syntax-only pass with `-DWH_EDITING`, which the earlier sessions relied on,
does not catch link errors.

November 22, same method with `-Wall -Wextra`: `logonui-tweaks` with L3 links
with no warnings; the tablet toggle 0.4.1 and `window-band-preference` 0.2.1
link and were also compiled and installed by Windhawk itself. The four Luna
sources this review never covered link too: `audio-session-mute-observer`
0.6.0, `four-finger-touch-probe` 0.2.0, `rhythm-doctor-multiwindow-taskbar`
0.5.3 (identical to the installed copy) and `window-lock-band.cpp` 2.1.0, which
warns only that `IsHwndManagedByAnyRule` is unused. Their behaviour was not
reviewed.

## 1. `local@logonui-tweaks.wh.cpp` (alpha5h, +876/-63)

What is installed: Windhawk has an identical alpha5h copy enabled, with
`iconTheme.batteryResourceDllPath`, `iconTheme.volumeResourceFilePath` empty and
`layout.horizontalPosition = native`. With those values none of the new
features run. The only new code on the live path is the extra collapsed
`Image` beside the Battery icon and early-returning update calls.

Verified:

- Both user-supplied files are opened with
  `LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE` (lines 2672 and
  6841). Their code is never executed, as claimed.
- The Battery redirect fails closed: `ResetLegacyBatteryIconResourceCache`
  refuses any BatMeter image outside three timestamp/size pairs, and on
  failure the legacy module is released so the `LoadImageW` hook passes
  everything through.
- Strip position saves and restores `HorizontalAlignment`, `Width`,
  `MinWidth` and `MaxWidth`, and only restores when the alignment is still the
  one it applied.
- On this machine's `BatMeter.dll` (10.0.26100.1) the two private exports have
  the prototypes the code assumes. `GetBatteryImmersiveIcon` at RVA `0x3D60`
  takes `(state, cx, cy, flags, HICON* out)` and tests flag `0x80`;
  `BatMeterIconThemeReset` at RVA `0x5480` takes one DPI argument and passes it
  to two metric lookups (indices `0x31`/`0x32`).

Findings:

- **L1, fixed (latent, medium).** `LoadLegacyBatteryIconBitmap` passed
  `g_stobjectBatteryState` to the private `GetBatteryImmersiveIcon` without
  checking it. That pointer is resolved by a background thread from
  `stobject` symbols and can be null at injection time, or stay null without
  symbols. On 10.0.26100.1 a null state is replaced by BatMeter's own unprimed
  global, so the icon would describe a battery nobody queried; the Windows 10
  images on the allow-list were never checked for null. The function now
  returns early and the native icon stays.
- **L2, fixed in the source December 1 (feature gap); untested.** The Battery
  override was allow-listed for
  `0x769BF73F/0x19D000`, `0x5F17E325/0xF000` and `0xD4F9AE16/0x1E000`. This
  machine's BatMeter is `0x2CCB22F8/0x1F000`, so setting the Battery DLL path
  here does nothing. The earlier summary said unknown images keep native art
  but did not say the user's own Windows is one of them. Enabling it needs the
  image-list builder at RVA `0x5100` checked for resource ids 351-362 first.
  `c9f2826` replaces the three identities with a check of BatMeter's own
  bitmap table, which is there exactly once in 59 of 59 BatMeter images from
  1507 to 26H1.
- **L3, fixed in the source November 22 (low); not installed.**
  `LoadImageW_Hook` called `GetModuleHandleW("BatMeter.dll")` on every
  `LoadImageW` call in LogonUI. It now reads `g_batMeterModule`, which the
  redirect requires before it is armed. The installed copy is still the
  pre-review alpha5h: a LogonUI mod was not installed while nobody could sign
  in to check it.
- **L4, open (usage).** A path on a mounted-image drive letter does not exist
  at boot, and the load then falls back silently. Copy the legacy DLLs to a
  permanent local folder. Only point these settings at trusted files: LogonUI
  parses their resources as SYSTEM.
- **L5, fixed December 2 (high).** With alpha5i LogonUI crashed on every
  exit. `Windows.UI.Logon`'s `DllGetActivationFactory` (vccorlib) caches a new
  factory in its shared `__abi_no_factory_cache` slot and hands out that one
  reference; the mod released it, and `~Module` released the freed object at
  DLL detach. The mod now keeps that reference, and globals holding XAML or
  LogonUX objects are `[[clang::no_destroy]]` (`a6d16b4`).
- **L6, Back of 8.1 (`CLogonFrame::_GetOptionsFlags`).** Added in `f916e50`.
  `9b6efad` hides it at the unlock of a remote session, as 8.1 does (the user
  saw it there on 1809, doing nothing). Where the WNF return-to-lock state is
  missing (1507, 1511), Cancel runs LogonUX's `OnCancelChangePasswordCommand`,
  which ends any request with `ERROR_CANCELLED`. 1511 then shows its lock
  screen again (checked December 4 in its winlogon, public PDB):
  `WLGeneric_Request_Unlock_Credz_Execute` turns `ERROR_CANCELLED` into
  signal 0x21, which its transition table sends to `WLGeneric_Locked`, whose
  `Execute` calls `WluiDisplayLocked`. The Lock button (`d2188a9`) was removed
  again (`f40b67d`) because Back does the same. The user noted that 8.1's
  Back at a locked PC with other accounts led to the list of users (flag 2,
  which the mod skips because Windows 10 and 11 always show that list) and
  asked to keep Back's way to the lock screen as well. `0ce6e2a` (alpha5s,
  `backButton.showSwitchUser`, off, not Windows behaviour) shows Windows'
  own Switch user button on the unlock page with the list: LogonUX binds its
  visibility to `SwitchButtonVisibility`, false while the list is shown, and
  its click (`OnSwitchUserClick`) warns on low-memory PCs, otherwise calls
  `RequestCredentialEntryViewModel::SwitchUser`. Off-screen test xt7;
  untested in a real LogonUI.
- **L7, the volume display of 8.1.** `d73f384`, `9aa2249`: the measures,
  colors, timing and dragging of 8.1's `CHardwareButtonFlyout`; the number is
  drawn with DirectWrite, as DirectUI's RichText does; the slider is disabled
  while muted and 0 doesn't mute. 8.1 also showed it for the media keys with
  the playing app's controls; for those see L9. The user's test of alpha5i on
  a real LogonUI showed the volume display, without media controls (December
  2). On alpha5k
  the user saw the fade start too late and run too fast: the timing was not
  8.1's. `27133c6` uses authui's: `_ComputeNotificationDuration` (at least 5
  s of notification duration, less 3 s, at most 15 s; 2 s by default) and a
  765 ms fade (`TimerProc`, alpha less 1 per 1000 / 255 ms); Windows 10's
  twinui has the same constants. Also `27133c6`, at the user's request for
  choices by Windows version: `volume.keyDisplaySlider`, 8.1's slider
  (default) or Windows 10's, which 1511's authui and 1809's twinui share:
  enabled while muted (the markup's "Mute" rule) and `SetMute(level == 0)`
  after each move. `533d231` (alpha5m) adds `volume.keyDisplayText`, 8.1's
  text (default, also Windows 10's) or Windows 8's: 8.0's authui (9200, from
  the user's DVD) writes the panels in 20 pt Segoe UI Semilight and the
  volume in 9 pt. Otherwise 8.0's display matches what the mod shows of
  8.1's, timing, airplane callback, drag and the imageres icons (byte for
  byte, also on 25H2) included. 8.0 and 8.1 draw a 2 px border in high
  contrast (8.0's markup in `ControlHighContrastBTNTEXT`, transparent
  otherwise); `51f8efc` (0.6.5) draws 8.1's: `CHardwareButtonFlyout::
  SetBorder` gives the root and the media controls 2 px in type 278,
  `ImmersiveHardwareClockText`, while `SPI_GETHIGHCONTRAST` is on. Checked
  off-screen only.
- **L8, 1511 (checked offline December 4).** On the user's 1511, a VM, no
  volume display appeared. 1511's
  `CXamlHostWindow::_EnsureInitializeAudioHIDIfNecessary` passes the keys to
  SndVolSSO only when `EnableLogonHIDControls` reads non-zero, a missing
  value counting as off; that VM's `SOFTWARE` hive, read offline, has 1,
  Windows' stock value, so it wasn't the cause. Its LogonUX view processes
  audio (`GetProcessAudioMessage`, set in its view definition), and for
  `HSHELL_APPCOMMAND` volume commands its window calls SndVolSSO's ordinal
  4, which the mod hooks (the same ordinal on 1511), once ordinal 1,
  `AudioHIDInitialize`, has succeeded; that needs the MMDevice enumerator
  and a raw-input registration, no sound device. Raw HID reports go to
  ordinal 3 instead. So by the code the display appears on 1511 whenever the
  keys reach LogonUI as app commands; why it didn't in the VM isn't known.
- **L9, the rest of 8.1's hardware button display.** `55d8dff`, `c169628`,
  `3b14c54`, alpha5k. Brightness: win32k posts shell hook code `0x37` from
  `NtUserSetInformationThread` after moving the thread to the input desktop
  (1511 to 24H2), so LogonUI's shell hook window gets it; the level and the
  slider's writes go through `GUID_DEVICE_POWER_POLICY_VIDEO_BRIGHTNESS` as in
  authui's `CBacklightController`. Rotation lock: shell hook `0x32` from
  `RotationLockTogglePressed` (10 to 24H2); `GetAutoRotationState` 0 or 1
  only. Airplane mode: 8.1's authui (not 1511's) subscribed to
  `WNF_SRC_SYSTEM_RADIO_CHANGED`, which 10 and 11 still publish (12 bytes on
  25H2). The strings are not only in old authui: twinui.dll keeps 8805/8806
  and 8821/8822 from 1511 to 24H2; icons are imageres.dll 5402-5412.
  Off-screen test xt5: 35 checks with stand-ins for powrprof and the rotation
  state. Untested: nothing ran in a real LogonUI, and no real brightness key,
  rotation lock press or airplane mode change was seen. Not reproduced: the
  camera notice (`CPrivacyUIController`), whose trigger wasn't reproduced, and
  the media controls. 8.1's LogonUI got the playing app from a COM broker in
  the user's session (`LockScreenNotificationBroker`, an
  `mtcnotificationstatus` provider under `LogonUI\AccessPage\StatusProviders`);
  on 25H2 neither class is registered and that key is empty, and no LogonUI
  binary of Windows 10 or 11 24H2 refers to media transport controls. LogonUI
  can't read the user's SMTC sessions itself: on 25H2 a probe running as SYSTEM
  in the user's session (on the Winlogon desktop too, also impersonating the
  user, also with cloaking) gets 0x80070424 from
  `GlobalSystemMediaTransportControlsSessionManager::RequestAsync`, because the
  API looks for the caller's own per-user Now Playing Session Manager service
  (`NPSMSvc_*`); as the user it lists the sessions. So `f849f94` (alpha5n,
  `volume.keyDisplayMedia`, on) also runs the mod in the user's explorer.exe:
  it follows the current SMTC session (or the one 8.1's "Next application"
  arrow chose) and publishes title, artist, status, buttons and album art as
  pixels (at most 256 x 256) in a section owned by the user, open to SYSTEM and
  the user only; LogonUI copies and checks it and sends commands back. Layout
  from 8.1's UIFILE 8801 (`tcStyles`); Windows 8 had the controls too, with
  other markup (no switcher, other padding), offered since `062f65b`
  (alpha5u, `volume.keyDisplayMediaLayout`). The user's alpha5n
  showed no media controls: LogonUI checked the section's owner against
  `WTSQueryUserToken`, which needs SeTcbPrivilege, and winlogon's WinMain
  removes it, with 12 other privileges, from the token it starts LogonUI with.
  `eb88249` (alpha5o) looks the session's user up by name instead; a probe as
  SYSTEM with those privileges removed reads the installed broker's section.
  Off-screen test xt5: 77 checks, its broker against a media session of the
  test itself. The user saw alpha5o's media controls on the real lock screen
  (December 3). `8ecc28a`, `d593b70` (alpha5p, alpha5q): 8.1's "Next
  application" arrow only with two or more sessions (`_BindSwitcher_Lockscreen`
  reads `MTCSessionCount`), pointing right, with its hover colours; text as
  DirectUI's RichText draws it (whole-pixel font sizes, an inset of a sixth of
  the font size, typography `ss20=1,kern=1,dlig=1`); the slider thumb's
  rounding. Windows 11's own volume display (twinui's UIFILE 8801, same markup
  and fonts as 8.1, shown here through ExplorerPatcher) and the mod's render
  differ in no pixel; the user saw the same on the lock screen. Not Windows
  behaviour, off by default: the Volume button can open the display
  (`volume.clickAction`), and `4d5befc` (alpha5r, `screenshots.printScreen`)
  saves a screenshot on Print Screen; the user's test saved one. The media
  keys reach the display on the real lock screen (the user, December 4, with
  a phone as a Bluetooth keyboard). Untested: the rotation lock and airplane
  mode panels (the user has none of these keys). `0ce6e2a`
  (alpha5s): those two panels are 2 x ceil(px / 6) wider, as
  `RichText::GetContentSize` adds the overhang on both sides and their text
  elements keep it. `9ef32bf` (alpha5t): as 8.1's lock screen (1511's
  authui, same code), a session with neither title nor artist shows the
  app's name on the artist line (`_UseDefaultTitleIfNessesary`,
  `_BindAppDetails`), and one without a thumbnail its logo, the box filled
  with its tile colour (`_BindAlbumArt_LockScreen`, the broker's
  `GetAppLogoBitmapStream`); the mod's broker reads the app's
  `FOLDERID_AppsFolder` entry as authui's did (`System.Tile.LongDisplayName`,
  `System.Tile.Background`). The owner check now takes the session user's
  SID from the session's interactive logon (LSA), with the name lookup as
  fallback. A probe with 0.6.5's code, as SYSTEM in the user's session with
  winlogon's 13 privileges removed (December 4), gets the same SID from LSA
  as from the name, and it matches the installed broker's section.
  `062f65b` (alpha5u): Windows 8's layout as a choice, from 9200's authui
  (no switcher, no gap or inner padding, title 4 and art 10 pixels in, no
  logo: its `_BindAlbumArt` has none). A click on the song runs
  `SwitchToCurrentMediaApp`, which has nothing to switch to while locked.
  `c5f0c90` (0.6.0; versions now count 0.6.x, as the user asked): the
  logo was the app's Start icon, which for Claude filled the whole box
  (the user: too big). 8.1's broker takes a packaged app's small tile logo
  (`Mtc_GetAppLogoPath`: `System.Tile.Square70x70LogoPath`, else
  `Square150x150LogoPath`, through its package resources) and authui asks
  for it at the box's size; the mod's broker now does the same, so the logo
  keeps its own margin (Claude's: 66 of 100 px, as in the user's
  screenshot of Windows' own display). Desktop apps keep their Start icon.
  Checked off-screen only. `c7d97d0` (0.6.1): 8.1's tooltips, from its
  dui70 (`TouchTooltip`, `TouchSlider`): while the volume slider is dragged
  its level shows beside the thumb (left with a mouse, right with touch, 12
  or 32 px away), and a title or artist cut off by its ellipsis shows whole
  above the pointer after twice the hover time; colours
  `ImmersiveControlTooltip*`, fonts dui70 strings 1000 and 1001. Touch
  press-and-hold on a cut-off text isn't done, and the fade lengths are not
  read from dui70. `6a96686` (0.6.3): the camera notice, as 8.1's
  `CPrivacyUIController` showed it for a camera without a light of its own
  (`NoPhysicalCameraLED`): "Camera on"/"Camera off" (authui 8833/8834,
  glyphs U+E116/U+E2F4), from the stream states ks.sys still publishes
  (`WNF_KSV_STREAMSTATE`). Both checked off-screen only; the user's test of
  the camera notice waits, because with that value set ExplorerPatcher's
  taskbar crashes Explorer when a camera starts (a separate mod is under way).
- **L10, lock screen settings.** `26b2c92`, `8a2bacc`: password screen
  transition, idle seconds (winlogon's `IdleTimeout`), LogonUI's own lock
  screen (slot 2 `WluirDisplayLocked` fails) and "Keep on the lock screen"
  (user list, buttons at the bottom right). Whether the buttons stay visible
  while locked (`SysViewModel.IsVisible`) and look enabled there is not
  established. The user reports them visible and greyed out while locked,
  as 1507 and 1511 show their own (December 3). `9d2de42` (0.6.2,
  `lockScreen.secondaryMonitors`): 8.1's LogonUI covered every monitor but
  the main one with a window of its own (`CLogonFrame::
  _CreateSecondaryMonitorFrames`, `CLogonSecondaryMonitorFrame`), disabled
  and filled with the Start background of the user's colours; the mod does
  the same by default; Windows 10's way (no window there), the accent colour
  or a colour of the user's own are the other choices. On a virtual second monitor the user
  added (December 4) the window covered exactly that monitor, the screen
  read back the Start background, and the window went when the monitor was
  removed. Untested in LogonUI.
- **L11, merged December 3 (`d961a10`, alpha5v); the user confirmed it on
  the real lock screen the same day.**
  LogonUI Custom Scale (its input fix covers `ButtonBase` only) is the
  Custom scale group (`scale.*`, off by default, not Windows behaviour), its
  code copied unchanged into `namespace CustomScale`. Because this mod
  reloads on every settings change, its `QueryScalePercentage`,
  `ButtonBase::IsValidPointerPosition` and `LdrLoadDll` hooks count their
  calls and `Wh_ModUninit` waits for them; the `DispatchMessageW` hook hands
  over with a tail call instead of clearing its sample after the dispatch,
  so no frame of the mod waits out a dispatch. With the standalone mod
  loaded too (1.0.1 says it is merged), Custom scale stays off. Off-screen
  test xt8: this PC's `Windows.UI.Xaml.dll` resolves (exact build, family
  11). With the touch keyboard up the page moved too high under Custom scale
  (the PIN box above the screen in the user's screenshot): LogonUX
  subtracts the keyboard's height, made at the window's own scale by
  Windows.UI.XamlHost, from the page's height at the custom scale.
  `6a040da` (alpha5w) converts it in `_OnTouchKeyboardChanged`; the user
  confirmed it on the lock screen (December 3). Account pictures looked
  blurry under Custom scale: LogonUX's `UserTileImageProvider` sizes them by
  `GetScaleFactorForWindow` (shcore ordinal 244, delay-loaded through
  api-ms-win-shcore-scaling-l1-1-1), the window's real scale. `80e4840`
  (0.6.4) points that delay-load slot at a stand-in that reports the custom
  scale. Off-screen test xt8; untested in LogonUI.
- **L12, settings and readme (0.7.0, December 4).** At the user's request
  the settings are grouped by category: what Windows does or did first
  (Hardware button display of Windows 8.1, Sign-in and lock screens, User
  list), then categories of extras whose name says "not Windows behaviour",
  so their options no longer repeat it, then Diagnostics; AGENTS.md now
  allows that, and allows a mod whose purpose is extras to turn them on by
  default (`8d75baa`). The display and Back are on by default. 55 settings
  moved and got new keys (Windhawk keeps stored values per key);
  `LogonUITweaksResources/MigrateSettings-0.7.ps1` copies the old values,
  checked on a scratch registry key. The readme describes the mod; its
  version history and implementation notes moved, unchanged, to
  `LogonUITweaksResources/Changelog.md`. Built without warnings; xt3, xt4,
  xt5, xt7, xt8, xt9 and the resources' inert tests pass. Untested in
  Windhawk's settings page and in LogonUI.
- Also in alpha5i: the Clock is no longer cut off on Windows 10 (`47894f6`),
  and build-specific details are read from Windows' code instead of private
  addresses (`c9f2826`, `14121c4`).
- The source still carries the inherited XAML cleanup-timeout issue it
  documents; this review did not look at it.

## 2. `local@ep-colored-running-indicators.wh.cpp` (v0.12, +1131/-202)

An identical copy is enabled in Windhawk and runs in Explorer here through the
ExplorerPatcher backend. The whole diff was read; nothing was changed.

Verified:

- The embedded `ge` profile (PDB `ADADA389-D8C9-4DAB-B6BA-A0B2F52D922E` age 6,
  `0x6A4A8711/0x958000`) matches this machine's `ep_taskbar.ge.dll`. The
  transform call site is still discovered at run time and must equal the
  profile's offset and target, otherwise nothing is hooked.
- Hook registration is serialized and never retried after a partial attempt.
  Walking each ordering (module present at init, loaded between init and
  after-init, loaded later) ends with exactly one apply.
- The new early returns in `ExtractEpHotTrackColor` release everything: the
  screen DC is released before them and the bitmap and memory DC are deleted.
- Pending task items are now keyed by button group and render-info address,
  which removes a stale-association case.

Findings (all open):

- **E1 (low, theoretical; left unchanged November 22).** `HookExplorerPatcherTaskbar` holds
  `g_epHookInitLock` across `GetProcAddress`. If the taskbar DLL were ever
  loaded from inside another DLL's entry point while a second thread was in
  the same function, the two locks would be taken in opposite orders. No sign
  of this in ten days of use. The exports it resolves are `ep_taskbar`'s own,
  not forwarded, so the lookup does not need the loader lock on current
  Windows; changing a stable, running mod for it was not worth the risk.
- **E2 (behaviour change, low; does not apply to the installed settings).** A
  draw with no task-item mapping is now treated as the target call. With the
  Fixed fallback selected it gets the fixed colour, where 0.10 left it native.
  The installed copy uses `behavior.fallback = native`, so nothing changes
  there.
- **E3 (needs other builds).** The native Windows 10 families added here
  (10240-17763 through UxTheme ordinal 121, 18362-18363) are byte-pattern
  gates that fail closed; none could be checked without those Explorer
  images. `HasUxThemeOrdinalColorCallContext` now also requires
  `mov r13d,1` within 0xA0 bytes for builds after 16299, which could make the
  previously supported 17763 fail closed. They do not run on this machine.

## 3. `local@explorerpatcher-tablet-mode-toggle.wh.cpp` (new, now v0.4.0)

November 22: merged into `local@windows-10-tablet-mode-restoration.wh.cpp`
0.4.0 and removed. Its controller layouts and in-process check now guard the
restoration mod's availability write (the restoration mod used to write at
`+0x250` of whatever QueryService returned), its tray icon and taskbar menu
item are opt-in settings there because Windows never had them, and the merged
mod publishes the system-wide Tablet Mode signal that Windows 11 dropped. The
findings below describe the toggle as it was.

Verified on this machine: `twinui.dll` is `0x7827BEC5/0x4FD000`, PDB
`703B71F3-6094-508A-2C32-634A12CB2DBC` age 1, matching the `+0x250` record,
which is also the offset the older restoration mod used at run time.
`ep_taskbar.ge.dll` is `0x6A4A8711/0x958000`, PDB
`ADADA389-D8C9-4DAB-B6BA-A0B2F52D922E` age 6, and exports all four required
methods plus the optional `_ComputeSingleButtonWidth` from `.text`.

- **T1, fixed.** The tray icon was `IDI_APPLICATION`, a generic icon that is
  easy to miss, which fits the "no icons" report. It now renders the shell's
  Tablet Mode glyph (Segoe MDL2 Assets U+EBFC), dimmed when off, and follows
  the light/dark taskbar tone.
- **T2, fixed.** The callback opened the menu on both the raw button message
  and the `NIN_SELECT`/`WM_CONTEXTMENU` that follows it, and guessed the
  callback layout per message. It now records the accepted notify-icon version
  and guards against a nested menu.
- **T3, fixed.** `twinui.dll` was loaded in `Wh_ModInit` in every Explorer
  process, including folder-window processes that never own the taskbar. It
  is now resolved on the controller thread after the taskbar-owner check.
- **T4, fixed.** A window class left behind by an instance that did not
  unload cleanly made the tray thread give up; it is now replaced.
- **T5, fixed.** Dead `SetModeOverride` removed. The earlier
  `IID_IServiceProvider` link error is gone.
- **T6, settled November 22.** Run in Explorer here, `QueryService` hands the
  worker thread the in-process controller: the availability byte at `+0x250`
  was readable (`initial controller mode=0 availability=0`; the variable
  starts at -1), the bypass engaged (`enabled controller availability at
  interface +0x250`), and `SetMode(1)` then `SetMode(0)` from the tray toggle
  both succeeded without restarting Explorer. Unloading restored the byte to 0.
- **T7, hardened November 22 (0.4.1); the menu still needs a right-click.**
  `0x7E10` appears in none of the menu resources of this machine's
  `ep_taskbar.ge.dll` (the taskbar menu, resource 205, spans `0x193-0x272`;
  `explorer.exe` has none). The hooks now claim `0x7E10` only when they
  appended the item to the menu just built, so if ExplorerPatcher ever uses
  that id its own command is no longer swallowed. Whether ExplorerPatcher
  routes the command to `TrayUI::ContextMenuInvoke` was not exercised: the
  session's Explorer grant allowed left clicks only.
- **T8, open.** The four controller layouts for other Windows builds could not
  be re-checked without their images.
- The older mod's notes say this Windows reports Tablet Mode as unavailable
  without the in-process workaround. A standalone preview therefore cannot
  switch modes here.

## 4. `local@soft-lock-screen-native.wh.cpp` (new, 0.1.0)

Verified on this machine: `LockController.dll` is `0x823859CD/0xAA000`, PDB
`41CF54E0-9A56-5649-4A0C-7D21809BAD38` age 1, and `twinui.pcshell.dll` is
`0x6A6F7B81/0x91E000`, PDB `01E019DF-9560-0CDC-17CC-1B4E93279255` age 1. Both
match the constants in the source and the identities in the native path audit
below. The design is self-checking: every private vtable slot it calls is
compared with the address of the matching PDB symbol first, and a marshalled
proxy fails that comparison, so a mismatch does nothing.

- **S1, fixed (high, against a standing rule).** The candidate called
  `UpdateCredentialsRequired(0)` on the host before `Lock(1)`. The audit note
  beside it says not to do that, and the user's rule is never to use it as a
  visual toggle. The host returned by `GetController` can be the live
  controller Windows later promotes for Win+L, so forcing "credentials not
  required" changes authentication policy, not appearance. The call, its
  symbol lookup and its vtable check are removed. The candidate now only calls
  `Lock(1)` and the screen is dismissible only when Windows already treats the
  session that way.
- **S2, fixed (build).** The header declared no `@compilerOptions`, so a real
  Windhawk build failed with undefined `CoInitializeEx`, `CoUninitialize` and
  `CoCreateInstance`. `-lole32` added. The note's "it compiled" was true only
  with flags the header did not carry.
- **S3, open (needs a disposable system).** `CreateController` is given a
  handle to Explorer itself as the process-lifetime handle. The note says the
  static evidence does not show which process Windows passes. Whether a
  controller created this way brings up LogonUI and LockApp correctly, and
  what `Lock(1)` shows on a fresh controller without the removed call, is
  unknown until it is run somewhere expendable.
- **S4, open (low).** The once-per-process creation latch is reset when the
  mod reloads, so a reload after a failed attempt can try again and leave a
  second handle open until Explorer exits.
- **S5, open (usage).** Ctrl+Shift+L is registered system-wide and takes that
  shortcut from every application, for example Excel's filter toggle. Each
  press also enumerates all LockController symbols three times; the first
  press may wait on a symbol download.

### Native path audit (October 27)

This static audit was kept in its own note until November 22; it lives here
now. It called no private method, published no WNF state, activated no
runtime class and loaded no mod.

**Goal.** Show Windows' own dismissible lock screen on demand, first from
Ctrl+Shift+L and later from an S3-resume trigger, through the real LockApp and
its controller lifecycle, so Windows keeps gesture handling, input
suppression, LogonUI, credentials UI, biometrics and shell OSD routing.

**Sources.** The checked-in `local@soft-lock-screen-combined-lab.wh.cpp` is
v0.3.0. The installed ModsSource copy was then v0.3.53f, a 12,577-line
exact-build research lab. The two differ, and neither is a finished product.

**Binaries reviewed** (build 26200, x64):

| File | Identity |
| --- | --- |
| `LockController.dll` | 10.0.26100.5074, `0x823859CD/0xAA000`, PDB `41CF54E0-9A56-5649-4A0C-7D21809BAD38` age 1, SHA-256 `C04462D99B9A82AB987F25CA7B6E2734191BC619E1EDF64B30801C57CA3A46F2` (PDB SHA-256 `22BD88F2BA29098A65060A592261765371E81B9D56D4062809F7BA794F366DBE`) |
| `LockApp.exe` | `0xA92624DD/0xAC9000`, PDB `C736BF66-8E51-A140-C174-9E5C7392C38F` age 1, SHA-256 `044102F2EC2319FD72A276E7542BD3860D1C89E99B5CE2D568D7ABC080576215` |
| `twinui.pcshell.dll` | 10.0.26100.2033, `0x6A6F7B81/0x91E000`, PDB `01E019DF-9560-0CDC-17CC-1B4E93279255` age 1, SHA-256 `B8D9382E2C4B5E7425B4D814EB757BD99EE3C51F21CA7354AC3C7B4C38C4BEB9` |

These identities say which symbols and disassembly were read, not that any
other build or architecture matches.

**Method contracts** (PDB names plus `dumpbin /DISASM` of the matching image):

| Method | RVA | Finding |
| --- | ---: | --- |
| `LockScreenDirector::CreateController(__int64, ILockAppHost**)` | `0x10D80` | Creates and owns the controller and returns its native host; the first argument is a process-lifetime handle. |
| `LockScreenControllerProxy::CreateController()` | `0x11320` | Builds the proxy's native presentation and controller graph. |
| `LockScreenControllerProxy::Lock(int)` | `0x26300` | Uses the existing controller and calls `VisualsController::Show(bool, ILogonUIDataContext*, unsigned int)` at `0x26DF0`; `Lock(1)` passes false, `Lock(0)` passes true. |
| `LockScreenControllerProxy::UpdateCredentialsRequired(int)` | `0x27710` | Needs the attached controller and forwards the credentials state into it. |
| `LockScreenControllerProxy::SetLogonUIProcessHandle(__int64)` | `0x40980` | Stores LogonUI's process lifetime handle on the live proxy. |
| `LockScreenDirector::GetController(ILockAppHost**)` | `0x28260` | Returns the director's current host, if any. |
| `LockScreenControllerImpl::GetLockScreenDirector(ILockScreenDirectorPrivate**)` | `0x15D50` | Gets the ImmersiveShell `IServiceProvider` and queries the director service. |

This explains what the combined lab lacks: it builds its own
`VisualsController` and calls `Show(false, ...)` without the real director,
process waiter, LogonUI handle, native host or active controller, so it can
look right while missing the integrations above. The installed lab's comments
also record earlier same-build traces (Power/Sleep soft lock uses the live
controller that Win+L later promotes; credentials-required goes from 0 to 1;
the controller gets `Lock(1)` then `Lock(0)`). Those are claims in source
comments; their raw logs were not found.

**The native route.** Native LockController code reaches the director like
this, which avoids the debug-only `s_directorWeakRefForDebuggingOnly` pointer
and a second `VisualsController`:

1. `CoCreateInstance` of ImmersiveShell (`C2F03A33-21F5-47FA-B4BB-156362A2F239`,
   `CLSCTX_LOCAL_SERVER`) for `IServiceProvider`.
2. `QueryService` with service `6119BCC6-CAC2-4D37-9BBF-76A34697E7FB`
   (`IID_ILockScreenDirector`) for `ILockScreenDirectorPrivate`
   (`A2AA05AA-47AF-4B4A-8E77-6CD6EFE35CDA`). `twinui.pcshell.dll`'s
   `LockScreenDirectorServiceProviderImpl::v_QueryService` checks the same
   service GUID.
3. Private director slot 3 is `CreateController`, public director slot 3 is
   `GetController`; on the returned host, slot 8 is `Lock(int)`, slot 10
   `UpdateCredentialsRequired(int)` and slot 19 `SetLogonUIProcessHandle`.

**Still unknown.** Which process handle Windows itself passes to
`CreateController` (the process waiter stores it for
`RegisterWaitForSingleObject` and closes it on reset, so a caller needs its own
synchronizable handle and must not close it after the call); whether a
controller created from an unlocked Explorer session brings up LogonUI and
LockApp correctly; and a safe credentials policy for a screen that must always
dismiss. Microsoft documents that third-party apps cannot create a lock screen
([Windows.ApplicationModel.LockScreen](https://learn.microsoft.com/en-us/uwp/api/windows.applicationmodel.lockscreen?view=winrt-26100)),
so this route is private and build-specific.

**Rules that follow.** Get the current controller first and call
`CreateController` only when the director has none; keep unknown session
states fail-closed; never call `UpdateCredentialsRequired(0)` (it changes
authentication policy, see S1); do not substitute an overlay or a bare
`LockWorkStation()` (an earlier lab handoff through it flashed the desktop and
broke the native presentation, and was rolled back); leave the secure
Win+L/Ctrl+Alt+Delete path alone. During the audit one malformed DIA2Dump
`-sym` query crashed that sample helper; no Windows component crashed and no
setting changed.

## 5. `local@window-band-preference.wh.cpp` (new, now v0.2.0)

Verified on this machine: `user32.dll` exports `CreateWindowInBand` and
`CreateWindowInBandEx`. The earlier session's own assessment holds: an
ordinary process is refused protected bands and rarely calls these exports at
all, so the mod does not put a normal window above the lock screen.

- **W1, fixed (high, against a standing rule).** The mod declared
  `@include *` and applied the chosen band in every process it was loaded
  into, relying on the user to narrow Windhawk's inclusion list. The earlier
  review of the other band mod faulted exactly this ("an empty process list
  means all processes"). Shell hosts that hold window-band access are where an
  override actually succeeds, so one setting could move Start, Search or lock
  screen surfaces system-wide. The mod now has its own exact
  `targetProcesses` list; an empty list, a blank row or a wildcard matches
  nothing and no hooks are installed. A listed shell host logs a warning.
- **W2, fixed (medium).** After any failure with the preferred band the hook
  created the window again with the original band. A failure that came from
  the window itself, after `WM_NCCREATE`/`WM_CREATE` had run, would run those
  handlers twice with the same `lpParam`. Only `ERROR_ACCESS_DENIED` and
  `ERROR_INVALID_PARAMETER` are retried now; other errors are returned as is.
- **W3, fixed.** Settings changes now reload the mod in each process, so
  removing a process from the list removes its hooks.
- **W4, fixed November 22 (0.2.1, medium).** The target scan stopped at the
  first blank row. Windhawk returns an empty string for a blank row and for a
  missing one alike, and the default list is one blank row, so a name added
  below it was never read and the mod silently did nothing. Blank rows are now
  skipped; eight blank rows in a row end the list.
- `legacy/WindhawkMods/README.md` was updated to describe the new behaviour.

## 6. All mods, November 22

**Builds.** All 27 sources (22 top-level mods, the five `LockScreenWin10`
variants) compile and link with Windhawk 1.7.3's clang and each header's own
options under `-Wall -Wextra`, with no warnings after the `window-lock-band`
cleanup below. `@architecture amd64` (six mods) is accepted by Windhawk; the
installed LogonUI mods and the official `wobbly-windows` use it.

**Depth.** Read in full or at every hook: the Tablet Mode pair, the audio pair,
the window-band pair, `four-finger-touch-probe`, `snipping-tool-border-fix`.
Built only, not re-read in this pass: `always-uiaccess`, `appsfolder-unhide`,
`center-window-geometry`, `dwm-3d-experiment`, `lockapp-xaml-dumper`,
`windows-11-lockapp-styler`, `logonui-battery-volume-controls`,
`logonui-scale`, `mouse-7`, `rhythm-doctor-multiwindow-taskbar`,
`soft-lock-screen-combined-lab` (deferred), `word-hide-upgrade-your-plan`;
`ep-colored-running-indicators` and `logonui-tweaks` are sections 1-2.

### Tablet Mode: `windows-10-tablet-mode-restoration` 0.4.3

The toggle (section 3) is merged into it (0.4.0) and removed from Windhawk.

- **TM1, fixed (0.4.0).** Windows 11's controller enters Tablet Mode without
  publishing Windows 10's system-wide signal: `WNF_TMCN_ISTABLETMODE` stayed
  0 and UIViewSettings told an app window "Mouse" while Explorer's
  `ImmersiveShell\TabletMode` said 1. Publishing 1 (allowed from a normal
  process) made UIViewSettings answer "Touch" and ExplorerPatcher's taskbar
  show the Windows 10 Tablet Mode menu with no hook. The mod now publishes the
  state and the "UserInteractionMode" broadcast on every switch.
- **TM2, fixed (0.4.0).** The availability write used `+0x250` of whatever
  QueryService returned; it now needs one of the toggle's symbolized layouts
  and the in-process controller of that image.
- **TM3, fixed (0.4.0).** Start was always drawn in Tablet Mode while the mod
  ran; it now follows the mode Explorer publishes.
- **TM4, fixed (0.4.1).** "Open new window" appeared twice: with the signal
  published, Start adds its own entry besides the mod's mapping.
- **TM5, improved (0.4.2, experimental).** Every edge-layout pass hid all nine
  edge listeners even in Tablet Mode. Keeping edge 2 shown made the Windows 10
  top-edge drag work (confirmed by the user).
- **TM6, fixed (0.4.3).** With the signal published, `TabletModeHelpers::
  IsTabletMode` answers 1 for every caller, which revives Windows 10 Tablet
  Mode paths. Resizing a split view crashed Explorer at
  `XamlLauncher::ShowStartView+0xC2` (null helper at `this+0xA0` on the
  no-flag-8 branch). The call now takes the flag-8 branch when the helper is
  missing.
- **TM7, open.** A mouse press on the shown top-edge listener reaches none of
  `CEdgeUiInput`'s mouse, raw-input or pointer handlers (the 0.3.x bridge
  experiments hit the same wall). Needs twinui's input routing compared with a
  Windows 10 image.
- **TM8, open.** Other legacy paths the signal revives are untested; TM6 was
  found by use. The user reports the Windows 10 behaviour is not yet complete.
- **TM9, open.** The desktop-drag observer runs in every Explorer process, so
  each event is logged twice.
- **TM10, partly fixed (0.4.4-0.4.5).** Dragging or resizing a full-screen or
  snapped window ran the desktop move/resize and Windows went back to Start.
  win32k's `DelegateMoveSizeToShell` now checks per-window bits (tagWND+0x184:
  0x2 move, 0x4 size) that only the gaming posture sets; 0.4.4 sets them on
  resizable, unowned top-level windows in Tablet Mode, so the desktop move and
  resize no longer run. On 26200 the hand-off goes only to DWM and
  `TabletModeViewManagerProxy::MoveSizeAttempted` is an `E_NOTIMPL` stub. 0.4.5
  calls the real `TabletModeViewManager::MoveSizeAttempted` on its thread for
  mouse drags from the caption or edges (found by a heap scan for its
  vtables); it returns S_OK but shows nothing, because Windows 10's win32k
  also moved the mouse input to Explorer (`AdjustPwndPtiPqForDelegation`).
  Mouse title-bar drags therefore do nothing; the top-edge drag works.
  0.4.7 starts moves (caption, top edge, top corners) the way the working
  top-edge drag does: `TabletModeViewManager::StartDrag(POINT)`, slot 9 of the
  drag interface at object+0x68, which picks the app under the point and
  creates a `TabletModeInputHandler` (mouse source 1) that follows the
  pointer. That handler's `TakeForeground` is `SetForegroundWindow`, which
  win32k's `CanForceForeground` refuses when the app got the press
  (E_UNEXPECTED); Explorer now shares the foreground thread's input queue
  (`AttachThreadInput`) for the length of `StartDrag`, as Windows 10 moved the
  window's input to the shell. Measured 17:23: StartDrag S_OK and the
  `ImmersiveDragVisual` window was under the cursor; moving and dropping it
  is not yet tested (computer use cannot drag over Explorer windows).
  The user then found that the drag picture sometimes stops following the
  mouse while the drop still happens where the button goes up. The mouse
  handler follows `WM_MOUSEMOVE`/`WM_LBUTTONUP` sent to its capture window
  (`TabletModeInputHandler::v_WndProc`, folded with `DragInputHandler`); its
  `PointerUpdate` is the touch path and never runs for the mouse. 0.4.8 also
  posts each move (at most every 8 ms) to the drag window from the bridge's
  mouse hook, delivers the button-up if that window missed it, and logs each
  drag window's moves, longest gap and how it ended. Confirmed by the user:
  the picture follows; the log showed nearly every move came from the
  forwarding (capture never routed the real moves). A brief busy cursor
  remained, only in these drags, not from the top edge. The only IDC_WAIT in
  twinui and twinui.pcshell is SHProcessMessagesUntilEventsEx (the pump of
  COperationWaiter::Wait and WaitForCompletion); sharing the app's input for
  all of StartDrag also shared the cursor, so a wait cursor set inside it
  showed over the app. 0.4.9 shares input only around
  `TabletModeInputHandler::RuntimeClassInitialize` and logs waits of 30 ms or
  more with their callers. Retest: the busy cursor now showed during the whole
  drag, and no wait was logged. Cause, measured with a two-thread probe: when
  a thread detaches (AttachThreadInput FALSE) USER gives it a new input queue,
  and a new queue starts with the wait cursor; the drag window holds the
  capture, so no WM_SETCURSOR replaces it. 0.5.0 sets the arrow right after
  detaching (the top-edge drag shows the arrow too).
- **TM11, fixed in 0.4.6 (confirmed).** The split-view "choose a side"
  prompt for an app that needs attention hung Explorer. A full dump of the
  hung Explorer (16:33, 26200) shows a self-deadlock in Windows 11's snap
  groups on the shell components thread:
  `TaskGroupManager::OnTaskGroupUpdated` holds the manager's lock (+0x18)
  exclusively while the Alt+Tab/Task View data source resolves an agile
  delegate from another apartment. The COM wait dispatches sent messages, so
  the next shell window-management notification re-enters
  `TaskGroupsComponent::OnWindowArrangementEvent` ->
  `TaskGroupManager::OnWindowSnapEvent` -> `EvaluateWindowForGrouping`, which
  waits for the same lock shared. Wait Chain Traversal saw only "blocked",
  because SRW locks have no owner. 0.4.6 queues any
  snap-group event that arrives while another is being handled on the same
  thread and delivers it when that one returns, for all six
  `TaskGroupsComponent` raisers (arrangement, joint resize, Snap Assist
  completion, migration, view and virtual-desktop changes). Windows 10 had no
  snap groups. Retested by the user at 17:06-17:07 with no hang: the guard
  queued eight nested `OnWindowArrangementEvent` calls, each of which would
  have deadlocked, and delivered each 10-270 ms later. A second hang at 16:40,
  before the fix, left only an AppHang signature, so its cause is unknown.
- **TM12, side-border resize: fixed in 0.5.4 (confirmed by the user, November
  23); the edge cursor cannot be restored.** Dragging the side border of a
  window in split view did nothing on 26200: the kernel took the size
  (per-window bit 0x4), dwm.exe relayed types 3/4 (WMSZ_LEFT/RIGHT), and the
  mod dropped them. 22631 does it natively (TM20):
  `TabletModeViewManager::MoveSizeAttempted(view, 3/4)` ->
  `ShowAppResizeView(view, type, GetPhysicalCursorPos())` -> `AppResizeView`
  with a `TabletModeInputHandler` (source 1), released on
  `ImmersiveDropFeedback`. 26200's `MoveSizeAttempted` is the same (types 3/4
  call slot 9 of the +0x58 interface and return S_OK whatever it returns);
  `ShowAppResizeView` refuses a border with no app beside it (E_UNEXPECTED,
  from `ImmersiveApplicationLayout::ComputeAdjacentDisplayEdges`). 0.5.4 arms
  the catcher for a relayed side border and asks for the resize at the press;
  the view manager's thread calls `MoveSizeAttempted` with the drag's input
  sharing (normal apps) or the catcher's routing (elevated). User: "Seems
  like it works!"; log 10:42:18 on the elevated Claude window: type 3,
  resize window 0x131390, 154 routed moves, ended at the button-up. The
  cursor: 22621's `xxxDWP_SetCursor` checks the shell window (pdesk+0x148),
  the size bit (pdesk+0x150) and `IsSemiMaximized` /
  `IsLeftSemiMaximized` / `IsRightSemiMaximized` before showing a sizing
  cursor; 26200's checks none of them. Each app's DefWindowProc sets that
  cursor, so hiding it would take code in every app, which the mod does not
  load (the user rejected `@include *`).
- **TM20, older Windows 11 builds: surveyed (November 23); supported since
  0.5.15 (TM35), checked offline only.** The newest x64 builds per Winbindex
  (`winbindex.m417z.com/data/by_filename_compressed/<file>.json.gz`), fetched
  from Microsoft's symbol server (`<file>/<timestamp %08X><SizeOfImage %x>/`):
  twinui.pcshell 22000.3079 / 22621.6345, twinui 22000.3147 / 22621.6489,
  win32kfull 22000.3260 / 22621.7711, dwmredir 22000.2713 / 22621.6630
  (23H2 shares 22H2's 22621 files). The symbol server's copy of this
  machine's 26200 twinui.pcshell is byte-identical to the installed file; the
  22621 copies have the timestamp and size Winbindex lists but other hashes,
  so anything derived from them must be byte-checked at run time, as the mod
  already does.
  - Kernel: 22000's and 22621's `DelegateMoveSizeToShell` is still Windows
    10's (`ForceCapture` to the desktop's shell window, the shell thread's
    `TIF_ALLOWFOREGROUNDACTIVATE`, `AdjustPwndPtiPqForDelegation` and
    `PostInputMessage`, then `NotifyShell::TrackedWindowMoveSizeIntercept`).
    The DWM-only hand-off (TM19) arrived with 24H2. On 21H2-23H2 a title-bar
    drag, elevated apps included, needs no DWM relay or catcher.
  - Explorer: `TabletModeViewManagerProxy::MoveSizeAttempted` is the same
    `E_NOTIMPL` stub on 22000, 22621 and 26200, but 22621's notification
    does not go through it (corrected below: on 22631 it reaches the real
    `TabletModeViewManager::MoveSizeAttempted`). On 26200 the kernel no
    longer notifies the shell at all (TM19).
  - Names: of the 92 functions the mod hooks or looks up on 26200 (51 in
    twinui.pcshell, 41 in twinui), 83 have the same decorated name on 22621
    and 82 on 22000. Missing on both: `CEdgeUiInput::SetVisible` (22621 only;
    22000 has it), `CEdgeUiInput::Position`, `CEdgeUiInput::_WndProc`,
    `CEdgeUiManager::_LayoutEdgeUiInputs`, two `TaskGroupsComponent` raisers,
    pcshell's `SHProcessMessagesUntilEventsEx`,
    `ViewPresentationMediator::ComputeMaskAndFeaturesForScenarios`, and
    `CDesktopPositioner::GetChromeConfigurationForView` under its 26200
    adjustor name. 22000 also lacks `XamlLauncher::ShowStartView` and has
    other signatures for `VirtualDesktopController::CreateDesktopW` and
    `MoveDesktop`.
  - Beyond names, the exact-build constants (controller layouts and the
    availability offset, TabletModeViewManager vtable RVAs and interface
    offsets, the drag interface slots) have to be re-derived per build;
    without them the mod's build gates keep those parts off.
  - 0.5.2 (untested on those builds): controller layouts for twinui
    22621.6489 (0x54605963/0x5AB000, PDB 06517E1D-CF71-E47B-F888-FD9CD45B53F7
    age 1, GetMode 0x4AC90, SetMode 0x3DA7A0) and 22000.3147
    (0x3D4F3484/0x5AA000, PDB 6B64F818-38A9-3433-99DA-CBB8DB05666B age 1,
    GetMode 0x8BF70, SetMode 0x3DB470). Both `SetModeInternal(this - 0x68)`
    refuse mode 1 with 0x8007139F while object+0x2B0 is 0 (26200: +0x2B8),
    so the availability byte is interface+0x248. Regression check on 26200:
    0.5.2 loaded 05:20 and still recognised its own layout.
  - 0.5.3, checked November 23 in the user's 22631.6060 VM (clean install,
    Windhawk 1.7.3, no ExplorerPatcher): Explorer logged "controller layout
    recognized ... 10.0.22621.6060, availability +0x248", patched the byte
    0 -> 1, and `SetMode(1, 4)` returned S_OK with `GetMode` then 1. The
    drag bridge, move/size worker, ShowStartView and snap-group guards
    logged their build gates and stayed off; Start stays Windows 11's
    without ExplorerPatcher. That install has twinui 10.0.22621.6060
    (0x23866CAB/0x5A9000, PDB AD21CE02-9C21-488A-A7F7-88315AE9B544 age 1,
    GetMode 0x5CEF0, SetMode 0x3D8340), with the same +0x2B0 check, so
    interface+0x248. File properties and `FileVersionInfo` show
    10.0.22621.3085, which is the version of its `twinui.dll.mui`. The
    symbol server's copy is byte-identical to the installed file.
  - Drags on 22621 work natively (checked November 23 on 22631.6060; the
    earlier "still to do" analysis here was wrong). `xxxSysCommand` calls
    `DelegateMoveSizeToShell` only when
    `ShouldApplyShellWindowingBehaviorToSysCommand` holds: SC_MOVE or SC_SIZE,
    `ShellWindowManagement::WindowSubjectToBehavior(pwnd, 0xC)`, a responsive
    shell management window at pdesk+0x148, `CompositeAppHasForeground`, and
    `ShellWindowManagement::BehaviorEnabled(pdesk, 4 move / 8 size)`
    (pdesk+0x150, Windows 10's bits), which only
    `NtUserEnableShellWindowManagementBehavior` sets. The earlier search
    looked only for that win32u name. twinui.pcshell delay-loads user32's
    unnamed export #2567, `EnableShellWindowManagementBehavior`, which wraps
    it, and calls it from `ViewPresentationMediator::` and
    `CPrivilegedTabletModeOperations::EnableShellWindowManagementBehavior`.
    In the VM, title-bar drags (SC_MOVE 9; an elevated Task Manager
    included) and border drags (1 and 2) reached
    `ViewPresentationMediator::OnMoveSizeAttempted` ->
    `TabletModePositionerManager::OnMoveSizeAttempted` ->
    `ViewManager::MoveSizeAttempted` (moveSizeType 2, 3, 4), then
    `ImmersiveDragVisual`, `ShowSnapAssist` or `ShowAppResizeView`; the
    split `JointDivider` resized, and an app launched beside a split got the
    side prompt. So 22621/22631 need only the availability byte; 22000 is
    untested.
- **TM13, startup delay fixed in 0.5.5 (Explorer restarts confirmed by the
  user, November 23; sign-in untested); ExplorerPatcher's Show Desktop button
  still open.** Tablet Mode used to start about 11 s after Explorer: the
  controller started in desktop mode and the mod switched after the
  `minimumExplorerAgeMs` safety delay.
  - Windows 10 (19041) chose the mode in
    `TabletModeController::RuntimeClassInitialize`, before any shell
    component existed. `CreateShellSessionSubKey(L"TabletModeControllerInitialized",
    REG_OPTION_VOLATILE, &created)` on the volatile
    `HKCU\...\Explorer\SessionInfo\<session>` key tells a new session from an
    Explorer restart. A new session takes "When I sign in"
    (`GetShellModePreference`, SignInMode), gated by the availability byte
    (+0x2A8); a restart keeps `TabletModeHelpers::QueryTabletMode`
    (WNF_TMCN_ISTABLETMODE). Then `PublishWnfStateData(mode)`.
  - 22000-26200 keep the code but set mode 0 at every sign-in (22621/22631
    keep an `IsPPIEdition` exception, Surface Hub). 26200's
    `PerformDelayedInitialization` then forces desktop mode while the
    availability byte (obj+0x2B8, written only by the constructor) is 0 and
    the mode is 1 (`ShouldForceDesktopMode` -> `ForceDesktopMode` ->
    `SetModeInternal(0, 5)`), before `SetWindowManagement`, `SaveMode` and
    `UpdateHideWallpaperIconsForMode`.
  - 0.5.5 hooks `RuntimeClassInitialize` and `CreateShellSessionSubKey`
    (decorated on 26100+, plain on 22000-22631). After the original returns
    it checks the object (interface at +0x68 whose vtable slots 3/4 are the
    layout's GetMode/SetMode), sets the availability byte and the mode at
    +0xC0, and publishes WNF without the UserInteractionMode broadcast; the
    broadcast and the taskbar refresh follow once the shell is stable. A
    restart keeps the current mode, as on Windows 10; the setting (labels
    from 1511's Settings .pri) applies at sign-in. Windhawk injects into a
    new Explorer 35-156 ms in, before the controller exists; a late load
    keeps the delayed `SetMode` path. 26100.8328 stays on that path (its
    controller skips this code behind the RLTM feature gate). An Explorer
    with no shell window yet loads twinui.pcshell early, so the TM6/TM15
    `ShowStartView` guard is in place before
    `TabletModePositioner::InitializeAppLayoutForStartup` runs.
  - User's restarts, 11:22 and 11:23: mod init at Explorer age 70-523 and
    35-415 ms; `RuntimeClassInitialize` at 1571 and 1199 ms, "session key
    already there: an Explorer restart"; the controller started in Tablet
    Mode at 1574 and 1202 ms (availability 0 -> 1); taskbar refresh about
    4 s in. User: "seems like it works!"
  - Every `InstallExactHooks` pass walked a DLL's whole symbol table. 0.5.5
    reads each DLL once per init (explorer.exe 15,927 symbols, twinui
    57,734, twinui.pcshell 107,364) into sorted FNV-1a hashes: shell
    Explorer init 3.46 s -> 0.79 s on a hot load, 0.38-0.45 s at a restart.
  - Windhawk's log is not running at sign-in, so the mod writes one line
    about the last shell start to its LocalStorage (`lastShellStart`).
  - Still open: the Show Desktop button, the sign-in path, and 22000/22621
    (native start untested there).
  - Cold boot, November 23 12:56: Windhawk's own processes started about
    28 s after Explorer, so the mod initialized at Explorer age 29.3 s,
    after the controller, and that sign-in used the delayed switch (33 s;
    `lastShellStart` recorded it). The native start helps only when
    Windhawk is already running, as for an Explorer restart.
- **TM21, desktop-app drags pushed against the bottom edge: fixed in 0.5.6
  (confirmed by the user, November 23).** Pushing the mouse past the bottom
  of the screen during a title-bar drag of a non-elevated app sent the drag
  picture back up, while the release still closed the app. Nearly every move
  of a shared-input drag comes from the bridge's low-level mouse hook (TM10),
  which forwarded `MSLLHOOKSTRUCT.pt`, the position before USER clips the
  cursor (y=1080 on a 1080-pixel screen). Elevated apps' drags take the
  catcher's clipped positions and were unaffected. 0.5.6 clips forwarded
  moves and the fallback release to `GetClipCursor` and the nearest monitor.
- **TM22, UWP apps at the top edge: fixed in 0.5.6 (drags, resizes and hover
  confirmed by the user, November 23).** Since 0.5.0 (TM18) the top-edge
  listeners (edges 2 and 8) had Windows 10's empty rectangle. On 26200 that
  cut the shell's `CTitleBarInvoker` off from the mouse: the log shows no
  title-bar invoker input from then until the fix. Hovering at the top of a
  UWP app no longer slid its title bar down, a drag from the top did nothing,
  and a full-screen UWP app's own title bar moved the window as a desktop
  drag. How Windows 10 fed the invoker with an empty listener was not found
  (its `CEdgeUiInput::ForwardMessage` caller is unknown).
  - 0.5.6 gives the listeners back 26200's strip (`Position`'s
    (15,0)-(1920,4)) while the cursor is on it over an
    `ApplicationFrameWindow`. The bridge thread decides from the mouse
    hook's band transitions and a 50 ms poll.
  - Once `CTitleBarInvoker::v_Invoke(1)` slides the title bar down, the
    strip steps aside until the top edge's raw-input observation ends
    (`_RegisterRawInput(false)`, edge 2 or 8). A press on the strip then
    went to `v_ContinueDrag` with no drag started (E_FAIL) and was
    cancelled; a press on the title bar itself is ApplicationFrame's
    `CTitleBar::_TryToDragFrameWindow`, `WM_SYSCOMMAND` SC_MOVE, which the
    kernel hands to the shell (TM19).
  - That hand-off then failed: `AttachThreadInput` to the frame's
    ApplicationFrameHost thread returns ERROR_ACCESS_DENIED, so the input
    handler's `TakeForeground` failed and `StartDrag` /
    `ShowAppResizeView` returned E_UNEXPECTED. Split-view border resizes
    of UWP apps failed the same way. When the attach is refused, the drag
    or resize now starts without the foreground, as an elevated app's
    does, and the mouse hook supplies the moves and the release.
  - A full-screen UWP frame (Win+Shift+Enter) loses its
    `WS_OVERLAPPEDWINDOW` bits (`CApplicationFrame::_UpdateWindowStyles`)
    and was left unmarked, hence the desktop move; `ApplicationFrameWindow`
    now stays marked without `WS_THICKFRAME`. Without the strip, full
    screen showed no title bar on hover (only `v_Invoke` with rawType 4,
    which revealed nothing), so full-screen frames keep the strip. A quick
    press on it before the reveal is refused there
    (`CEdgeUiManager::MouseDragStart` E_INVALIDARG); after the reveal the
    title bar drags.
- **TM23, Start left in Tablet Mode after disabling the mod: fixed in 0.5.6
  (order checked in the log; not yet seen by the user).** Since at least
  0.4.4, `RestoreControllerState` called `SetMode(0)` before it published
  `tabletModeActive=0`, while StartMenuExperienceHost's forced
  `IsTabletMode` read that value during the transition: Start kept its
  full-screen layout and lost the hooks before any later change. The unload
  now pre-arms and publishes first, as `ApplyControllerMode` does (log
  17:53:13: published 0, then `SetMode` returned S_OK).
- **TM24, taskbar Back on UWP apps: fixed in 0.5.7 (checked on 26200 by
  Claude; not yet seen by the user).** Back did not leave a UWP app with
  nothing to go back to; desktop apps still went to the previous app or
  Start.
  - Cause: the app was never asked for an answer the shell waited for.
    26200's `UwpWindowWrapper::v_TryBack` calls windowmanagementapi's
    `UniversalAppModelInProcStatics::SystemKeyPressedAsync(view, Back)`,
    whose lambda (+0xb5938) makes a one-way BAMO call and then completes
    the `IAsyncOperation<bool>` with true. So `OnBackComplete(true)` ran
    about 1 ms after `InvokeBack`, before the app saw the key. Windows 10's
    windowmanagementapi has that function as an E_NOTIMPL stub; its
    `WindowWrapper::v_TryBack` got an operation that completed with the
    app's answer, through Explorer's own `ViewManagerBridge::
    OnSystemKeyPressedComplete`.
  - On 26200 that bridge is in sihost.exe (windowmanagement.dll). The app's
    `NavigationClient::SystemKeyPressed` runs its BackRequested handlers
    and replies (`ClientRemoteTask::SystemKeyHandled`, ETW
    Microsoft-WindowsPhone-CoreUIComponents). CoreUI then calls
    `ViewManagerBridge::OnSystemKeyPressedComplete(view, key, handled)`,
    and `AppView::SystemKeyPressedComplete` stores the answer. Nothing
    sends it to Explorer. The view is the app's CoreWindow handle, the same
    value as Explorer's `[wrapper+0x128]`. CoreUI numbers Back 1;
    `ViewManagerAdapter` passes only key 1 on, as windowmanagement's Back 0.
  - "Back closes dialogs" in UWP apps was the dialog's light dismiss when
    the app lost focus to the taskbar; the key did not reach Calculator
    then.
  - Fix: the mod also loads into sihost.exe. One hook there, on
    `OnSystemKeyPressedComplete` (windowmanagement.dll 10.0.26100.5074,
    timestamp 0x9689E30B, RVA 0x16D0E0, bytes checked), posts (view,
    handled) to a message-only window in the shell's Explorer. A named
    mutex (`Local\WindhawkTabletModeBackRelay`) tells Explorer that answers
    will come. Explorer notes each `v_TryBack` and holds the early
    `OnBackComplete` (the wrapper AddRef'd). When the answer arrives, or
    after 3 s with none, it makes that call on its relay thread (MTA, where
    the native call also runs) with the app's answer. pcshell's own
    pending flag (+0xB8) and agile handler (+0xC0) do the rest, as on
    Windows 10.
  - Checked 08:54-08:55. Calculator answered `handled=0` in under 1 ms:
    `InAppBackResult(response=2)`, `InvokeSystemBack`, and Start opened.
    Groove on an album page answered `handled=1` after about 30 ms
    (response 0): it went back a page and stayed open. Groove on its root
    page answered `handled=0` and Start opened. The first build skipped
    every answer: it took CoreUI's Back for 0; the 3 s fallback then
    completed as "handled", which also exercised that path.
  - The chain (from the 0.5.6 notes): twinui's `BackTracker::InvokeBack`
    asks a UWP view first. Its answer
    comes back through `CTaskWindow::TryInvokeBack`'s handler (the view's
    `Handled` flag: true -> S_OK, false -> E_FAIL), then
    `WinRTInAppBackHandler::AsyncCallResult::Invoke` (S_OK -> 0, E_NOTIMPL
    -> 1, other -> 2). `BackTracker::InAppBackResult` runs
    `InvokeSystemBack` only for a nonzero answer while its state
    (object+0x218) is 2, Tablet Mode.
  - Logged 17:54: state 2, `InAppBackResult(response=0)` about 1 ms after
    each `InvokeBack`, for Settings and Calculator, so no system back.
    `BackTracker` does receive `TabletModeChanged(1)` (state 3 -> 2).
  - Windows 10 (19041) has the same shell side: the `AsyncCallResult`
    mapping, `s_TryBack`, `CTaskWindow`'s handler lambda, the window
    wrapper's `v_TryBack` broker call and `OnBackComplete(bool)`, and
    Windows.UI's `CCoreWindowSite::InvokeBackNavigation` raising the
    handled flag as an event. (0.5.6 concluded from this that the app
    side reported "handled" even at a first page. The broker call's
    `IAsyncOperation<bool>` set it, without the app; see above.) 0.5.6 logs
    each Back (`[tablet-back]`).
- **TM25, elevated apps' title-bar drags work only once: fixed in 0.5.8 (not
  yet seen by the user).** Reported in the user's Discord post. Log of
  2026-11-23 10:58-11:01: hand-off #15 for an elevated window armed the drag
  catcher and its drag ran ("got the button-up"); #16-#19 for the same
  window did nothing; a normal app's drag (#20) worked, and after it the
  elevated window's #23 did again. `EndBridgedInput` sets
  `g_bridgeDragWindow` for every bridged drag, and only the low-level mouse
  hook's WM_LBUTTONUP cleared it. UIPI keeps an elevated foreground app's
  input from that hook, so the next hand-off met "a drag in progress" and
  returned. The drag window's own button-up or capture loss
  (`TabletModeInputHandler::v_WndProc` hook) now clears it, and
  `OnRelayedMoveSizeIntercept` drops a drag window that has finished or
  gone (and logs a refusal). Checked only that an elevated Notepad's
  hand-off arms the catcher (09:53); computer use cannot move the cursor
  over Explorer's catcher with the button held, so a full drag needs the
  user.
- **TM26, selecting text in Windows Terminal starts a Tablet Mode drag:
  fixed in 0.5.8.** Log 09:33-09:34: every press-and-drag in Terminal's text
  was started by the mod's mouse-hook fallback (`drag from hwnd=... type=2
  ... sent to thread`), not by the kernel. Explorer learns that dwm.exe
  relays the kernel's hand-off from dwm.exe's hello, which dwm.exe sends
  when its hook is set and again only with a hand-off after a failed
  window lookup. After a mod reload (the two 0.5.7 installs) or an Explorer
  restart, Explorer believed there was no relay until the next title-bar
  drag (Chrome, 09:41), and the fallback ran. The fallback asks
  `WindowFromPoint`'s window for `WM_NCHITTEST`; for Terminal that is the
  top-level `CASCADIA_HOSTING_WINDOW_CLASS`, whose
  `NonClientIslandWindow::_OnNcHitTest` answers HTCAPTION for any client
  point (it expects to be asked only where the XAML island does not
  cover). The island's `DesktopWindowContentBridge` answers HTCLIENT and
  gets the real input through its InputSite. Fixes: dwm.exe holds a named
  mutex (`Local\WindhawkTabletModeMoveSizeRelay`, Everyone SYNCHRONIZE)
  while it relays, and `DwmRelayAlive` checks it (09:51:47 after the
  reload: "dwm.exe relay running"). The fallback, used when the dwm.exe
  part is off or not on its checked build, treats a point that a child
  window (`ChildWindowFromPointEx`) claims as HTCLIENT as content.
  Read-only probe on the user's Terminal: (12,396) is the island, HTCLIENT;
  (1000,10) and (1500,16) are `DRAG_BAR_WINDOW_CLASS`, HTCAPTION.
- **TM27, Start does not switch layout with Tablet Mode: fixed in 0.5.9.**
  From the user's Discord post and their report that it happens only with
  "Use Start full screen" off. Entering Tablet Mode crashed
  StartMenuExperienceHost the next time Start opened (0xC000027B, 11/22,
  11/23 and 2026-11-29 09:59:28; the 09:59 dump's second stowed exception,
  nested type `XAML`, shows XAML's `MeasureOverrideFromCore+0x324`
  recording E_FAIL from the tile panel's own measure under
  `TileListView::MeasureOverride`). Leaving Tablet Mode, or turning the mod
  off, left Start full screen until StartMenuExperienceHost was killed.
  - StartUI_.dll 10.0.22621.3733 (the Windows 10 Start ExplorerPatcher
    runs): `SplitViewFrame::OnShellModeChanged` queues, through
    `RunOnUIThreadAsync`, a lambda that is the inlined
    `StartProperties::IsTabletMode` setter: if +0x51 differs, store it and
    call `FireModeChangeEvents`, whose ModeChanged event (subscribers:
    NavigationPaneView, StartSizingFrameViewModel, TileListView,
    ThemeManager, TileGroupViewModel and others) lays Start out again.
  - Hardware breakpoints (no code patched, so the mod's hooks stay intact)
    on OnShellModeChanged, the lambda, the setter and FireModeChangeEvents:
    none ran across a switch out of Tablet Mode. Windows 11's shell sends
    this Start no ShellModeChanged. The mod's getter hooks wrote +0x51
    directly, so the setter never saw a change, ModeChanged never fired,
    and the layout stayed; Start only looked tablet-like where code asked
    the overridden getters. After the mod was turned off, live memory
    showed `full=0 tablet=1` with Tablet Mode off. (A first try with
    software breakpoints on hooked functions made all of the mod's Start
    hooks fail to install; use `ba e1` there.)
  - Fix: the getters return StartUI's own values. The first getter call on
    a thread with a CoreWindow creates a message-only window there; on its
    250 ms timer it calls the original setter with the published mode, the
    call the ShellModeChanged lambda would make. At unload it sets desktop
    mode the same way before the hooks go, and a `~StartProperties` hook
    forgets a destroyed instance.
  - Checked 10:23-10:25 with a Start process started in desktop mode,
    turning the mod on and off as the user does: on, then Start opened,
    "IsTabletMode 0 -> 1, ModeChanged fires" and a full-screen tablet
    Start, with no crash; off, "1 -> 0 (mod unloading)" and the desktop
    menu with its app list; on again in the same process, 0 -> 1 again.
    Switching with the mod loaded (tray, taskbar menu, the one-display
    rule) uses the same timer and is not tested; neither is a second
    monitor. After the mod loads into a running Start, the sync window
    appears only at Start's next layout, so the first opening may begin in
    the old layout for a moment.
- **TM28, Snap Assist in Tablet Mode: fixed in 0.5.10, next to elevated
  apps in 0.5.11.** From the user's Discord post: Snap Assist should open on the empty
  side after an app is dropped on a side, after a side is left (Back, or
  closing an app), and again when the split divider is released. 26200's
  `TabletModePositioner` still has Windows 10's `ShouldShowSnapAssist` and
  `ShowLauncherOrSnapAssistInHole`; its `ShowSnapAssist` (RVA 0x4F9468) now
  calls `CSnapAssistControllerBase::TriggerSnapAssistFromAppLayout` ->
  `_SnapAssistTriggered` -> `GuidedSnapAssistControl::Show`, Windows 11's
  Snap Assist. Windows 10's controller (`CSnapAssistViewController`, the
  `{caeccf9d-...}` service) is gone, so it looks like Windows 11's.
  - Closed at once after a drop: the dropped app's activation
    (`GuidedSnapAssistViewController::HostWindowActivationChanged` ->
    `DismissViewAnimated`) and the snap's layout change
    (`CSnapAssistControllerBase::AppLayoutChanged`, which cancels unless
    `GetNewAppLayout()->GetItemCountOfType(4)`, the holes, is 1). The mod
    holds the call and makes it on the view manager's thread once the drop
    has settled (450 ms, 250 ms after the last layout change).
  - Nothing after Back: `GuidedSnapAssistData::Initialize` records
    `GetForegroundWindow()` (+0x28) and sets +0x30 when its rectangle
    overlaps the empty side ("the user put an app there"), and
    `_SnapAssistTriggered` then only calls `EndGuidedSnapAssist`. After Back
    the app taken away stays the foreground window, cloaked by the shell
    (`DWMWA_CLOAKED` 2) over the side it left, which is also why the taskbar
    kept showing it as active. During the mod's own request a cloaked,
    hidden or minimized foreground window no longer counts. Checked 15:30
    on 2026-11-29 with Calculator next to an elevated app: Back opened Snap
    Assist; picking Calculator and pressing Back again opened it again.
  - Explorer crashed (dump `explorer.exe.6220.dmp`, 10:51) in
    `XamlSnapAssistViewHost::v_DismissView+0x2d`, which reads the
    `SnapAssistState` (+0x2C0) without a null check.
    `GuidedSnapAssistControl::CancelIfActive` queues a task that asks the
    host `IsViewVisible` and then calls `DismissView`, each marshaled to the
    host's thread; the animated dismissal finished in between and freed it.
    A host already dismissed now ignores a second `DismissView` (the
    function is shared with another host type, so only
    `XamlSnapAssistViewHost`'s vtable is checked), and `v_DismissView` skips
    a host with nothing left. The user's later Back presses with Snap Assist
    open did not crash.
  - Elevated apps (0.5.11). `ShowSnapAssist` returned E_ACCESSDENIED from
    `CMultitaskingViewServiceProvider::_EnsureForegroundRight` ->
    `ForegroundStagingWindow::SetActive`, a `SetForegroundWindow` that
    Windows refuses while an elevated window is in front
    (`ForegroundStagingWindow.h(70)`, then
    `multitaskingviewserviceprovider.cpp(514, 230)`,
    `snapassistcontroller.cpp(902, 264)`, `tabletmodepositioner.cpp(2897)`).
    A debugger attached to Explorer hides this, as a debugged process may
    always set the foreground. Windows 10 avoided it by handing the dragged
    window's input to the shell during the drag. Letting that refusal
    through only produced a flash: `XamlSnapAssistViewHost::ViewLoaded`
    closes the view when `TryActivate` (the host window's `TryActivate`)
    fails. During the mod's own request with an elevated window in front,
    the refusal is let through and, within 3 s, the loaded view does not
    activate itself: Snap Assist stays on the empty side, unfocused, until
    an app is tapped in it, and the keyboard stays with the elevated app.
    Checked 15:41:55 on 2026-11-29: the user dropped the elevated Claude
    window on the left, Snap Assist opened on the right and stayed, and
    picking an app from it 9 s later worked.
  - Tracing: the log now reports each layout change's hole count, the Snap
    Assist window shown and dismissed (with the calling code), and the wil
    failures twinui.pcshell reports during the mod's own request.
- **TM29, Back on a UWP app hung Explorer and its taskbar: fixed in 0.5.10.**
  Hit while testing TM28 (dump `explorer-hang-backcloak-152407.dmp`).
  `CImmersiveApp::TryInvokeBack` holds the shell's window lock
  (`CIAMGlobals`) while `UwpWindowWrapperBase::TryBack` runs, and the Back
  operation can complete at once, running `OnBackComplete` inline. When the
  app's answer from sihost.exe (TM24) had already arrived, the mod's hook
  passed it on inline with handled=0: `WinRTInAppBackHandler` ran
  `InAppBackResult` on the view manager's thread
  (`CreationThreadDispatcher::RunSync`), whose system Back cloaks the app
  (`TabletModePositioner::ApplyLayoutOperation` ->
  `CClassicWindowManager::SetCloak`) and waited for that lock, while
  ExplorerPatcher's taskbar thread waited for it too
  (`CImmersiveApp::GetWindows`). Windows 11 itself always answers handled=1
  there, so no system Back follows. The hook now holds that call too and
  the relay thread makes it. Checked 15:29-15:30: Back from Calculator,
  the taskbar kept answering.
- **TM30, a quick title-bar flick left the app on the pointer: fixed in
  0.5.10.** From the user's report ("you need to click once more"). Log
  2026-11-29: hand-off #2 for a normal window, the catcher saw the button go
  up after 219 ms, and the relayed `StartDrag` then took the capture with
  the button already up, so its window saw no release until the next
  click (313 moves later). Every release the bridge thread sees (its mouse
  hook, and the catcher, which also sees elevated apps') is now counted; a
  request records the count, a release before `StartDrag` means no drag,
  and a release during it drops the app where the button went up (15:05:56,
  an elevated app flicked to the left edge). The setting "Keep an app on
  the pointer when it is let go while its drag starts" (off; not Windows
  behaviour) keeps the old click-to-drop.
- **TM31, full-screen Start sometimes left a gap above its tiles: fixed in
  0.5.12.** From the user's report: a tall empty band over the first group
  until StartMenuExperienceHost restarted. Full-screen Start centres the
  tile grid vertically (`FrameMetrics::GetTotalFullScreenTopMargin`, the
  larger of 5% of the window's height and 45% of it minus half the grid's
  height), and the groups' positions are computed when ModeChanged fires or
  the frame's metrics change (`TileGroupViewModel::UpdatePixelBounds`).
  After a switch the grid reaches its final height only over several layout
  passes (`SplitViewFrame::OnLayoutUpdated` -> `TileGridHeight::set`, which
  notifies nobody), so positions computed from the menu's grid height (780
  at 1040) left the first header about 105 px down instead of 79 at 1080p.
  After the mod switches Start's mode, the next change of the grid height
  starts a 200 ms timer, and once the height has stopped changing
  ModeChanged fires once more (`StartProperties::FireModeChangeEvents`, the
  switch's own call). Checked 19:55:02 on 2026-11-29 after a switch from
  the tray menu: the re-fire came 0.5 s later and the header sat at 79 px;
  the Photos tile filled its square. On a Start whose names differ (Windows
  10's `StartUI.dll`, unchecked) the two entries stay missing and nothing
  changes.
- **TM32, after the mod reloaded, Start could stay a menu in Tablet Mode:
  fixed in 0.5.13.** From the user's test of a switch with Start open
  (turning the mod off and on, 19:58:07 on 2026-11-29): the shell was back
  in Tablet Mode at 19:58:09.7, but the open Start stayed the desktop menu
  until it was closed at 20:16. A new copy of the mod attaches to Start only
  when a hooked StartProperties getter runs on Start's UI thread, that is
  when Start lays itself out; an open, idle Start never did, and the
  previous copy had put Start into desktop mode as it unloaded. Windhawk's
  Save Changes does not reload Start's part (its `Wh_ModSettingsChanged`
  keeps `bReload` FALSE); turning the mod off and on, updates and recompiles
  do. The copy that attaches now leaves a record on Start's CoreWindow
  (`SetPropW`): a weak reference to StartProperties (C++/CX, so
  `IWeakReferenceSource`), its COM identity, and the pointer StartUI's
  getters receive, which is its `__IStartPropertiesPublicNonVirtuals`
  interface (the ABI getter passes its own pointer to the internal one).
  The next copy resolves the reference on Start's UI thread through a
  one-shot `WH_GETMESSAGE` hook and attaches at once; a StartProperties
  that has gone resolves to nothing, and Start is found at its next layout
  as before. Start also learned of a switch only from its 250 ms
  `WM_TIMER` poll, which waits behind every other message, so it followed
  the taskbar 0.51 s late (19:57:35.59 -> 36.10); Explorer now posts
  Start's sync window once `SetMode` has returned. Checked 20:19, compiling
  the mod again with Start open: the new copy reattached 1.2 s after its
  hooks, Start switched 55 ms after the shell (20:19:47.249 -> .304) and
  stayed open full-screen with its header at 79 px. The user's "only
  full-screen after several seconds" at 19:57:33 was mostly the mod's own
  start-up gate, which waited 2.1 s (1.5 s of a stable shell) before
  entering Tablet Mode.
- **TM33, Save Changes left Tablet Mode and entered it again: fixed in
  0.5.14.** From the user's question whether it is Windhawk's limit.
  Windhawk applies settings by unloading the mod and loading it again
  because Explorer's half asks for it (`Wh_ModSettingsChanged`, `bReload`),
  and that half picks its hooks and threads from the settings at init. The
  unload restored desktop mode and the new copy entered Tablet Mode after
  its start-up gate, two switches about 3 s apart. A reload for settings
  now keeps the mode: the unloading copy writes its bookkeeping to the mod's
  storage and a reload marker (PID, tick count), keeps the compatibility
  layer until its threads have stopped, and skips the restore; the next copy
  in the same Explorer takes the bookkeeping over, skips the gate and only
  re-arms the layer. The first build failed in a way worth recording: every
  explorer.exe with the mod reloads, and the folder-window Explorer's new
  copy read the shell's marker, ignored it and deleted it, so the shell's
  copy started the usual way, found Tablet Mode on and took it for Windows'
  own mode, and later copies stopped leaving it on unload. The marker is now
  taken only by the process that wrote it, and while the mod has the mode
  changed its bookkeeping stays in storage (`modeBookkeeping`), deleted only
  once the mode is restored; a copy loading into a running shell adopts it
  instead of the mode it finds. The machine's wrong bookkeeping was repaired
  by writing the correct value there once. Checked 04:51 on 2026-11-30: a
  saved setting reloaded the mod with no `SetMode` call, the taskbar kept
  Tablet Mode, and the layer was transparent for 1.2 s (the new copy's
  init). For tests with Start open (a click on the tray icon closes Start
  first), the tray window now also takes the menu item's command as a
  posted `WM_COMMAND` 0x7E10 (`testing/Switch-TabletMode.ps1`, with
  `-DelaySeconds`). An earlier note here said `FindWindow` could not see
  that window or Progman; that was wrong: PowerShell passes `$null` to a
  native string parameter as an empty string, so the lookups searched for an
  empty title, and `[NullString]::Value` finds both. Switching
  that way with Start open, Start followed in 197 ms to desktop mode and
  456 ms to Tablet Mode (04:58:28 and 04:58:40), with no gap above the
  tiles.
- **TM34, Snap Assist did not open after a UWP app was dropped: fixed in
  0.5.14.** From the user's report (Calculator).
  Log 04:52:37 on 2026-11-30: `ForegroundStagingWindow.h(70)` returned
  `E_ACCESSDENIED` with Calculator's `ApplicationFrameWindow` in front, as
  with elevated apps (TM28): ApplicationFrameHost's frame threads refuse
  `AttachThreadInput`, so the drag ran without the foreground and Explorer
  had no right to it after the drop. The 0.5.11 bypass checked for an
  elevated window only; it now lets the refusal through for any other
  process's window in front during the mod's own request, and the loaded
  Snap Assist again skips activating itself while that window keeps the
  foreground. The other failure in that stretch (04:52:42,
  `tabletmodepositioner.cpp(2897)`, `TYPE_E_ELEMENTNOTFOUND`) came after the
  layout already had no empty side again, where Snap Assist rightly stays
  closed. Checked by the user on 2026-11-30 (DbgViewMini log): Calculator
  dropped on the left at 05:00:00 and on the right at 05:01:47; both times
  the refusal was let through and Snap Assist opened on the other side
  unfocused. The first was used to pick an app; the second closed when the
  user pressed the taskbar's Back, which took Calculator off its side (the
  layout had no empty side left), and that Back on a UWP app completed
  without a hang (TM29).
- **TM35, other Windows 11 builds: supported in 0.5.15 (offline checks only;
  0.5.15 itself has not been run yet, 0.5.14 ran on 26200.6584 and 0.5.3 on
  22631.6060).** November 30. What was tied
  to exact images is read from the code or looked up. The readers were
  compiled from the mod's own source into a small host and run on every x64
  Windows 11 image Winbindex lists that Microsoft's symbol server has, and the
  mod's symbol names were looked up in the PDBs.
  - Controller (153 twinui images, 22000 to 28000.3620): one match each.
    SetMode -> SetModeInternal(interface - 0x68), availability at object
    +0x2B0 (21H2-23H2), +0x2B8 (24H2, 28000 up to .1836) or +0x2C0
    (26200.8116 and 28000.1896 on). The table's 1511 offset was wrong (0x2A0;
    the code says interface+0x238).
  - twinui: all 54 names the mod uses are in all 152 PDBs. (TM20's list of
    missing names was wrong for the edge-input functions and the snap-group
    raisers; the latter are in all 144 pcshell PDBs.)
  - pcshell (144 images): view manager vtables at +0x58/+0x68 everywhere;
    lock band helper +0xA0 on 24H2 on, +0xB0/+0xB8 on 22H2/23H2 (inlined
    check, a type hash before the call, and a split function on 22621.2361 to
    .3447), none on 21H2 and the nine oldest 22H2 images, where there is no
    flag 8 and every caller reads the object; Snap Assist host state +0x2B8/+0x2C0/+0x2C8
    (none on 21H2); desktop controller +0x50/+0x60 with a monitor argument up
    to early 22H2, +0x58/+0x68 after. Two early 24H2 images have a stub for
    the marks' method, so dragging stays native there.
  - dwmredir has `NotifyMoveSizeIntercept` on 44 of 44 images from 24H2 on and
    on none before, which confirms TM19/TM20: below 26100 the relay, the
    bridge and the marks stay off. 44 and 34 harvested addresses for dwm.exe
    and sihost.exe, symbols as the fallback, the code checked either way.
  - Task View's DLL is not on the symbol server. The finder (by the licensing
    policy's name) matches the host's, 26200.9445's and 22631.6060's; 23H2
    asks every time and keeps nothing.
  - Not examined: UWP Back (TM24) below 26100, Task View's DLL on 21H2 and
    22H2, Start (`StartUI_.dll`) builds other than the checked one, arm64.
- **TM36, builds that remove Tablet Mode (feature RLTM): handled in 0.5.15,
  never run on such a machine.** 26100/26200.8524, 26300 and 28000.2340 on
  carry `Feature_RLTM` in twinui, twinui.pcshell and explorer.exe (about 40
  checks in twinui alone on 26200.9445). Enabled, `IsTabletModeControllerEnabled` is
  false, so no controller is created, and the controller's, positioners' and
  view manager's `RuntimeClassInitialize` fail fast. All checks call
  `FeatureImpl<RLTM>::__private_IsEnabled`, one function per DLL with the same
  name in all 19 images that have it. A shell that starts with the mod loaded
  is told it is off. A record kept until the shell is up turns this off again
  if the shell does not come up.
- **TM13 remainder, the Show Desktop button: an ExplorerPatcher bug, cause
  established (November 30); not worked around.** `ep_taskbar`'s notification
  area has Windows 10's handler: on message 0x5C7 it asks
  `TrayUI::IsTabletModeEnabled` (read from the live process: its host's slot
  0x260 is that function, which the mod hooks) and hides the button. But
  `ExplorerPatcher.amd64.dll` subclasses the button (class
  `TrayShowDesktopButtonWClass`), and on every WM_SETTINGCHANGE and
  WM_THEMECHANGED shows or hides it by `TaskbarSd` alone (default: show).
  `TrayUI::OnShellModeChanged` itself sends "TraySettings" right after, so the
  button comes back at once. The five taskbars in `ep_setup.exe` (rs2, fe, co,
  ni, ge) use the same message. What I told the user first, that the
  notification area ignores the flag, named the wrong place.
  **The mod itself probably brought it back after each switch, too (by the
  timing; 0.5.17 leaves that out).** Watched on November 30: Tablet Mode came
  on at 15:41:44.4, the taskbar hid the button by 15:41:45.46 and kept it
  hidden, and it was back by 15:41:46.14, while the mod's taskbar refresh (done
  at 46.22) was broadcasting "TraySettings". The refresh no longer sends that
  when Tablet Mode has come on and its signal is published; the taskbar had
  already taken its Tablet Mode widths by 45.64 without it. Other settings and
  theme changes still show the button until the next switch, which is
  ExplorerPatcher's part. It is not a full cure: on December 1 the mode was
  switched on at 18:38:31 without that broadcast (the log's `traySettings=-1`),
  and the button was visible at about 18:55. What showed it was not watched.
- **TM37, "Show all notification icons" did nothing: fixed in 0.5.16
  (confirmed by the user, November 30).** ExplorerPatcher's `ep_taskbar` has Windows
  10's code: `TrayUI::ToggleNotificationIcons` writes
  `Explorer\Advanced\UseTabletModeNotificationIcons` and sends 0x415 to the
  notification area, which reads it back and, in Tablet Mode with the value
  not 0, creates the Tablet Mode notification area. It runs when WM_COMMAND
  0x1B9 reaches the taskbar window (`TrayUI::_ModSubclassProc`). But
  `TrayUI::_ContextMenu` calls `TrayUI::ContextMenuInvoke`, which calls
  `ITrayUIHost` slot 27, `CTray::Command` (read from the live process, not
  hooked). 26200's `CTray::Command` has cases for 0x1B1-0x1B3, 0x1B8 and 0x1BB
  in that range and returns for the rest; 22631's `ITrayUI` still has a virtual
  `ToggleNotificationIcons`. The mod now sends the WM_COMMAND when the item
  changed nothing. Watched from outside on November 30: unticked at
  15:41:56.5, the setting became 1 and within 90 ms the Tablet Mode
  notification area existed with two buttons, and the ordinary icons, the
  overflow button and the pager were gone; ticked at 15:42:00.2, they came
  back. The same gap leaves 0x1B4-0x1B6 and 0x1BA (touch keyboard,
  pen, touchpad, language); those are not Tablet Mode items and are left
  alone. Reported by the user on November 24.
- **TM38, a live tile keeps its old size when the mode switches with Start
  open: the user can't reproduce it any more (December 1).** The user's
  November 29 screenshots (8:32 and 8:34 PM) show it: the Photos picture stays
  about 204 pixels wide in a 252-pixel tile. I misread them as fine and told
  the user several times that it was not reproduced. Nothing was changed for
  it, so whether a later fix cured it or Windows 10 had it too is not known.
- **TM39, Back, Search and Task View keep their desktop width in Tablet Mode
  with ExplorerPatcher's taskbar: ExplorerPatcher's, not pursued (the user,
  December 1)**; reported on November 30; another
  user reports the same on Windows 10 with `ep_taskbar.rs3.dll`. The
  task buttons' wider layout (a flag at +0x540 that adds 16 pixels) exists in
  co, ni and ge only; whether Windows 10 widened the three tray buttons has
  not been checked.
- **TM40, Explorer crashes when the split divider is dragged to the edge: a
  Windows bug, Windows 10's too; guarded in 0.5.18 (the guard has not had to
  act yet).** Two dumps of December 1 (09:11 and 10:15, 26200.6584, mod
  0.5.16), both a read of null `AppResizeView+0x40` at
  `UpdateAppResizeData+0x11A` with the pointer at x=1919 and x=1898; one came
  when the user swiped the divider to the right to minimize an app. Found in the
  dump and in the code:
  `UpdateDropFeedback` replaces the view's layout (+0x48) by the one a drop
  would give, at the edge one with a single app. `ShowAppResizeView` ends by
  asking both apps for their size limits. An answer that changes them
  (`SizeConstraintsQueried`, APPLICATION_VIEW_CHANGE 15) makes
  `OnApplicationViewChanged` -> `UpdateAppResizeData(7)` release the resize
  data and make it anew from that layout; `ComputeRightMinWidthMagnetRect`
  asks it for the second app and fails (the view's WIL record has the
  E_INVALIDARG at +0xE2, under `\TMAppResize\RaiseApplicationViewChange`), and
  the next pointer move reads the data that is not there. 22H2 has the same
  code in every step; 1809's `InitAppResizeData` is the same (both read, not
  run). The guard gives the view back the data it had when `InitAppResizeData`
  fails; it is on on Windows 10 too. Offline: its name and the +0x40 in 42 of
  42 images from 1803 to 28000.3614; 1607 to 1709 have no such function.
- **TM41, "couldn't add the notification-area icon: 2147500037" every two
  seconds: fixed in 0.5.18.** The taskbar still had the icon (its entry was
  found in Explorer's memory, read-only) and refuses to add one it has; the mod
  had taken its icon for gone. Only a TaskbarCreated broadcast makes it do so;
  what sent that is not known. The icon no longer followed the mode, and
  unloading would have left it behind. After a refusal the mod now changes the
  icon instead, which tells whether it is there, and tries less and less often.
  On December 1 the spam ended with 0.5.18's load; that case has not come up
  again since.
- **TM42, dragging Task Manager's "Always on top" window dragged the app behind
  it: fixed in 0.5.18 (not confirmed yet).** The mod marked every resizable
  window for Tablet Mode's drags. "Always on top" puts Task Manager into z-order
  band 16 (system tools). Windows 10's kernel hands a drag to the shell only
  for a taskbar window with a maximize box in band 1, 8-11 or 13
  (`win32kfull!EligibleWindow`, 19041), and the shell takes only windows with
  WS_THICKFRAME, WS_MAXIMIZEBOX and not in band 2 or 16
  (`TabletModePositionerHelpers::IsOperableWindow`, 22H2 and 26200). 26200's
  kernel skips the test for a window with the mod's marks, so the mod makes it.
  Left as is: Windows 10 hands over a fixed-size window that has a maximize box
  and then ignores the drag (read, not run); with the mod it moves.
- **TM43, choosing the icons Tablet Mode keeps while "Show all notification
  icons" is off, and their order: a non-native setting, off by default (more
  icons in 0.5.20, confirmed by the user on December 1; the order in 0.5.21,
  whose hooks went in on 26200, the order itself not confirmed yet).** Asked
  for on December 1, for EarTrumpet and for Windows 10 itself.
  `TabletModeNotificationArea` has six fixed places (Meet Now, location,
  battery, network, volume, microphone, from the left), each found by its
  icon's GUID. The taskbar tells it about every icon
  (`INotificationCB::Notify`). The mod hooks that method only: a listed
  program's icon is passed on with the GUID of a place not in use and gets that
  button, whose copy of the icon's identity (`CTrayItemIdentity`) gets the
  icon's own GUID back. When Windows' icon appears, the button moves to another
  place or goes. The copy also has the callback version of the moment it was
  made, and programs set theirs after adding the icon (NIM_SETVERSION does not
  reach the area), so the area is registered again a second after such an icon.
  - Found by name in explorer.exe (48 of 48 images from 10240 to 22621.7714;
    24H2 and later have no such code) and by pattern in ExplorerPatcher's five
    variants, which have no symbols. In all of them the registration is at
    +0x8 (cookie) and +0x10 (ITrayNotify, slots 3 and 4); the identity is at
    +0x88 up to 1607, +0x90 after, in a button of 0x4F0 to 0x508 bytes.
  - 0.5.19, a working copy the user installed at 18:38, replaced Windows' icons
    with the listed ones, which surprised the user: listing only EarTrumpet.exe
    left only EarTrumpet. It showed that the hook, the listing again and the
    reload work on 26200 with `ep_taskbar.ge`. 0.5.20 adds to Windows' icons.
    Its second setting, switches that left Windows' own icons out, went again
    in 0.5.21: the user pointed out that Windows has its own.
  - The order (0.5.21): the area lays its buttons out, sets their Tab order
    (`LayoutButtons`) and moves the focus (`CycleHotItem`) in the order of its
    six members. While one of these runs, the members hold the buttons in the
    list's order, and then their own again, so the GUIDs keep finding theirs
    (flyouts ask for their icon's rectangle). Windows' icons can be listed by
    name. Both functions are found by name in the 48 explorer.exe images and by
    pattern in the five ExplorerPatcher variants. The first pattern for
    `LayoutButtons` matched two functions in each; now its caller must look a
    member up, too. Windows 10 itself never had an order of one's own there.
    The user then wrote `battery,network,EarTrumpet.exe` into one entry, which
    0.5.21 took for one program, so EarTrumpet was gone; 0.5.22 splits entries
    at commas and semicolons and logs what it read.
  - Placement and order are tested by simulation with the mod's own code:
    scenarios, 4,000 random runs of 400 steps, and thirteen deliberate
    mistakes, all caught. Nothing of this has run on Windows 10.
  - Limits that come with Windows 10's buttons: they pass on clicks,
    right-clicks and tooltips but not the mouse's movements, so EarTrumpet's
    mouse wheel does not work there, and Shell_NotifyIconGetRect finds only
    Windows' own icons.
  - On Windows 10 the mod now installs only this and TM40's guard; its other
    parts belong to Windows 11.
- **TM14, explained.** Chrome on Windows 11 ignores UIViewSettings and checks
  slate mode (`ConvertibleSlateMode`, SM_CONVERTIBLESLATEMODE) instead, so the
  published signal cannot switch its touch layout.
- **TM15, checked.** WER keeps full crash dumps on this machine in
  `D:\Users\Public\AppData\Local\CrashDumps` (crashes only; a hung app that
  Windows closes leaves none). Explorer 11:10 (0.4.2): the TM6
  `ShowStartView+0xC2` null-helper crash, reached from
  `TabletModePositioner::InitializeAppLayoutForStartup` while
  `XamlLauncher::InitializeStartExperienceManager` waited on COM, so it also
  happens at startup, not only on split-view resize; the 0.4.3 guard covers
  both. StartMenuExperienceHost 10:58 (0.4.0): ExplorerPatcher's `StartUI_`
  `TileListView::MeasureOverride` raised E_FAIL and XAML failed fast, a
  minute after Start began following the real mode; not seen since.
- **TM17, crash fixed in 0.4.9 (confirmed: New desktop now does nothing); bar
  hidden in 0.5.1 (seen 05:03, November 23).** Windows 10's Task View showed
  no desktops in Tablet Mode: `XamlAllUpViewHost::CreateFrameForMonitor`
  passes null for `XamlAllUpViewController`'s `IVirtualDesktopDataSource` and
  `IVirtualDesktopController` when `TabletModeHelpers::IsTabletMode`. Windows
  11's Task View (`WindowsInternal.ComposableShell.Experiences.Switcher.dll`
  10.0.26100.5074, no public PDB) loads its desktop bar only while
  `ShouldLoadVirtualDesktopBar` (set at RVA 0x5D494), which needs a
  once-per-process answer (static at 0x2C5570, guard 0x2C5574) from RVA
  0x18EB40: a test-signing registry override, else the licensing policy
  `Shell-VirtualDesktop-Enabled` (editions without virtual desktops say no).
  0.5.1 hooks that check (byte-checked, exact build) to answer no while Tablet
  Mode is on and keeps the cached answer in step with the mode, restoring the
  real one when Tablet Mode ends or the mod unloads. Task View opened at 05:03
  showed only the window grid. Not yet seen: the bar coming back in desktop
  mode. Task View's New desktop ended
  Explorer in Tablet Mode (20:38, full dump in the CrashDumps folder: XAML
  fail-fast, stowed 0x8007139F from `CVirtualDesktopManager::
  CreateDesktopInternal` through `VirtualDesktopController::CreateDesktopW`).
  Windows 10 and 11 both suspend virtual desktop changes in Tablet Mode:
  `VirtualDesktopTabletModePolicy::TabletModeChanged` moves every window to
  the current desktop and raises the suspension count
  (`AdjustSuspensionCount`), which `CreateDesktopInternal` checks
  (+0xC4 > 0 -> ERROR_INVALID_STATE). Windows 10's Task View offered no desktop
  changes in Tablet Mode; Windows 11's still shows the desktop bar (with no
  desktop selected) and throws on the refusal. 0.4.9 turns refused
  CreateDesktopW/RemoveDesktop/MoveDesktop/MoveSwitchItemToDesktop into
  no-ops while Tablet Mode is on (New desktop hands back the current desktop
  through the controller's manager +0x58 slot 6 and adapter +0x68 slot 3).
  The desktop bar itself is still shown; hiding it needs Task View's own code.
- **TM18, fixed the Windows 10 way in 0.5.0 (top-row drags confirmed in the
  log).** Caption buttons did nothing on the top pixel rows: the clicks went
  to `EdgeUiInputTopWndClass` (15,0)-(1920,4), the top-edge listener 0.4.2
  keeps shown. 0.4.9's pass-through never fired (user: still broken). The
  real difference is the listener's size: Windows 10's
  `CEdgeUiInput::Position` gives edges 2 and 8 an empty rectangle
  (`SetRectEmpty`; edge 2 only records a third of the monitor height as its
  drag distance), so the shown listener covers nothing, the mouse side is
  observed through raw input (`CTitleBarInvoker::v_Observed*`), and a drag
  from y=0 is the app's own title-bar drag through the kernel's hand-off.
  26200's `Position` builds a 4-pixel strip for both edges instead. 0.5.0
  resets both listeners to the empty rectangle after `Position` and
  `SetVisible` in Tablet Mode; the strip is an off-by-default option
  (`topEdgeDragStrip`, not Windows 10 behaviour). Normal-app drags pressed at
  y=5-14 started through the relayed hand-off at 22:28-22:33 (TM19).
- **TM19, elevated apps: fixed in 0.5.0 (confirmed by the user).** Title-bar
  drags did nothing for elevated apps (user report; Windows 10 handled them).
  Windows 10's `DelegateMoveSizeToShell` (19041) did it in the kernel:
  `ForceCapture` to the shell's window, `pti->TIF_flags |= 0x20`
  (`TIF_ALLOWFOREGROUNDACTIVATE`) on the shell's thread, a button-up posted
  to the app through `AdjustPwndPtiPqForDelegation`/`PostInputMessage`, and
  `NotifyShellSimplePayload(4, type)`. 26200's (called from `xxxSysCommand`
  before `xxxMoveSize`) checks only the per-window bits the mod sets, then
  `DwmAsyncNotifyWindowMoveSizeIntercepted` (LPC 0x79 with hwnd, type,
  point), `PostButtonUpToWindowForIntercept` and `ForceCapture(3, NULL)`;
  nothing reaches the shell. Measured with an inert probe (scratchpad
  `uipi-probe`): a normal-integrity process gets no low-level-hook or raw
  input for an elevated window, `GetAsyncKeyState` reads "up" while it is in
  front, AttachThreadInput is out of reach, and mouse moves alone do not
  satisfy 26200's `CanForceForeground` (`TestLastWokenThread(ppi)`); out-of-
  context WinEvents and mouse-message key flags (`MK_LBUTTON`) do arrive.
  `NtUserDelegateInput` requires the window and thread in the caller's own
  process. In DWM, `dwmredir!CWindowManager::ProcessKernelOnlyAsyncLpc` calls
  `CWindowManager::NotifyMoveSizeIntercept(HWND, UINT, POINT)`, which only
  feeds an in-process client (RDP RemoteApp or a test client). 0.5.0 loads a
  small part of the mod into dwm.exe (the user approved one targeted process,
  not `@include *`): one hook on that function, only on dwmredir.dll
  0xF0FEE21D/0x3D000 after a byte check, posting each intercept to a
  message-only window in the shell's Explorer. Explorer shows an invisible
  catcher window (no redirection bitmap, like the edge listeners) over the
  monitor; normal apps then start through the shared-input path, elevated
  ones without the foreground (`TabletModeInputHandler::TakeForeground` may
  fail for them) while the catcher routes the drag's moves and release. While
  the relay is alive the mouse-hook path stands down. Verified 22:26-22:28 on
  the elevated Claude window: hand-off relayed, drag started every time, but
  some drags received no moves: the drag's picture (`ImmersiveDragVisual`,
  band 7) sits over the catcher (band 1) and is hit-tested. The next build
  creates the catcher in band 7 with `CreateWindowInBand` (accepted in the
  shell's Explorer), raises it once the drag starts, forwards the cursor
  every 10 ms when no move arrived, and puts it away as soon as the drag
  window finishes. Compiled by the user 04:50 on November 23; three elevated
  drags right after (Windhawk's editor twice, Claude once) got 17, 113 and 76
  moves, longest gap 16-141 ms, and ended at the release (log). Side borders
  (types 3/4, split-view resize) are acted on since 0.5.4 (TM12).
- **TM16, implemented in 0.4.8, test pending.** A second display. Windows 10 22H2 allowed Tablet Mode only
  with exactly one display attached to the desktop
  (`TabletModeController::ComputeTabletModeAvailability`:
  `GetConnectedMonitorCount() == 1`, counting `EnumDisplayDevices` entries
  attached to the desktop and not mirroring). `MonitorAdded` and
  `DisplaySettingsChange` recomputed it; `OnTabletModeAvailabiltyUpdated`
  switched to desktop mode (`ForceDesktopMode`, reason 5) with a toast when it
  became unavailable, and back to Tablet Mode (`SetModeInternal(1, 6)`) when
  it returned and the last change had reason 5. On 26200 `MonitorAdded` and
  `DisplaySettingsChange` are folded into a `return 0` stub and the
  availability functions are gone, so with the mod Tablet Mode stayed on when
  a monitor was connected, which Windows 10 never did. 0.4.8 applies the rule
  from the controller thread (the same count every 750 ms, acting on two
  equal readings), at startup too, keeps the "last mode" value, and refuses
  the optional toggles while it applies. Setting "Leave Tablet Mode while
  more than one display is connected", on by default. 0.4.9 adds Windows 10's
  toast (TabletModeToast::ShowTabletModeAvailabilityToast): ToastText02 from
  app `Windows.System.Continuum` (still registered on 26200), twinui strings
  12310/12311 (still in 26200's twinui.dll.mui), shown while
  `HKCU\...\Explorer\Continuum\AvailabilityToastCount` <= 5 and counted, and
  removed when Tablet Mode returns.

### Audio: `keep-session-audio-playing` 0.2.0 and `audio-session-mute-observer` 0.6.0

Both target the Audiosrv svchost to stop the session-switch mute.
`keep-session-audio-playing` hooks one export (`WinStationQueryEnforcementCore`)
so Audiosrv takes Windows' own multi-session path on Windows 8-11; the
observer hooks five private functions by RVA on one exact
`AudioSrvPolicyManager.dll`.

- **AU1, open (merge).** Two mods for one job in the same process; keep the
  export-based one and fold the observer's passive logging in as an option.
  Needs a fast-user-switching test, which needs the user's go-ahead.
- **AU2, open (observer).** It looks for `AudioSrvPolicyManager.dll` once in
  `Wh_ModInit`. Windhawk injects into a fresh Audiosrv before that DLL loads,
  so after a reboot or service restart the hooks never install.
- **AU3, open (doc).** `keep-session-audio-playing` keeps its effect until
  Audiosrv restarts after the mod is disabled, too; the readme only says so
  for enabling.

### Window bands: `window-band-preference` 0.2.1 and `window-lock-band` 2.2.0

`window-lock-band` (renamed from `.cpp` to `.wh.cpp`) captures Explorer's IAM
key and moves existing windows on triggers; `window-band-preference` only
rewrites the band at creation. Codex compared them on October 27; its
findings were still in the file.

- **WB1, fixed (high).** An empty process list matched every process, and
  the default rule is "Locked -> LOCK": with defaults, locking the PC would
  have put every window above the lock screen. Empty now matches nothing and
  is logged. (Not installed on this machine.)
- **WB2, fixed.** Settings changes rebuilt the rule vector on Windhawk's
  thread while the WinEvent thread iterated it; the rebuild now runs on that
  thread.
- **WB3, open (native rule).** The IAM key is captured by synthesizing
  Win, then Escape, which flashes Start (full screen in Tablet Mode) at every
  load.
- **WB4, open.** Queued band changes are keyed by HWND only (stale or reused
  handles), and a failed `GetWindowBand` baseline is restored as
  `ZBID_DESKTOP`.
- **WB5, open (merge).** One mod with a creation-time mode (default) and an
  opt-in IAM mode would replace both.

### Others

- `four-finger-touch-probe`: a diagnostic that injects touch only on its
  hotkey and releases contacts on unload; no findings.
- `snipping-tool-border-fix`: makes `DWMWA_EXTENDED_FRAME_BOUNDS` fail for the
  whole Snipping Tool process, as documented; no findings.
- `lockapp-xaml-dumper` and `windows-11-lockapp-styler` exist both at the top
  level and as `LockScreenWin10/builds` variants (the styler copies are the
  same size); the LockScreenWin10 tooling generates the latter, so both are
  kept.

## What still needs something this review did not have

- A disposable matching system for the soft-lock candidate (S3), and a
  fast-user-switching test for the audio pair (AU1).
- Images of other Windows builds for E3, T8 and the two Windows 10 BatMeter
  identities behind L1/L2 (the VHDX images were mounted on November 22 but
  not used for these).
- Installed in Windhawk on November 22: `windows-10-tablet-mode-restoration`
  0.4.3 (the toggle is removed) and `window-band-preference` 0.2.1 with its
  inert defaults. The LogonUI and colored-indicator copies Windhawk runs are
  still the pre-review sources; for LogonUI the differences are L1 and L3,
  neither reachable with the current settings.
- Installing works by computer use at click level: open the mod's Details,
  Edit, replace `C:\ProgramData\Windhawk\EditorWorkspace\mod.wh.cpp`, click
  Compile Mod, then Exit Editing Mode and put back whatever draft the
  workspace held. (November 14's note that Windhawk's UI cannot be clicked no
  longer holds.)
