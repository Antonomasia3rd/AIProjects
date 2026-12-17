# LogonUI Tweaks: version history and implementation notes

The mod's readme carried these until 0.6.5. From 0.7.0 the readme
describes what the mod does; its history and the notes on how it works
inside are kept here, as they were written, with the setting names of
their time (0.7.0 moved many settings; see the readme's "Upgrading to
0.7.0").

## Versions

### 0.8.39

- De-bundled `lockScreen.style` into independent granular settings and fixed
  swipe fade-out across both hosts:
  - Replaced `lockScreen.style` with `lockScreen.slidingCurtain` (`windows` /
    `dimmed` [0.2 dim, Windows 8.1 & 10 1507/1511] / `undimmed` [0.0 dim,
    Windows 8]), `lockScreen.signInBackground` (`windows` default / `accent` /
    `image` / `customColor`), and `lockScreen.transitions.swipeFade`
    (`windows` / `none`).
  - Decoupled `LockScreen::AttachToSignInPage` (`lockScreen.keep.*` no longer
    auto-forced) and `StatusScreen::LoadSettings` (`statusScreen.squareAvatar`,
    `spinnerLayout`, `sharpCorners`, etc. no longer overridden by lock screen
    style).
  - Fixed LogonUI swipe fade-out by clamping `UIElement::OpacityProperty` on
    `ListViewItem#LockContainerContentControl` (`connId 11` in
    `Windows.UI.Logon.dll`'s `SecureLockScreenUserControl::_OnViewChanged`),
    `StackPanel#LockContainer`, and `Grid#LockScreenContent` (plus `RequireCAD`
    root), and fixed LockApp across all 9 `MainPage::_OnViewChanged` targets
    (`TimeAndDatePanel`, `DetailTextPanel`, `LockCreativeOverlay`,
    `StatusProviderPanel`, `MediaControlsContainer`, `LockBingSearchExperience`,
    `LockScreenTextBadgeContent`, `LockScreenTextContent`, `LockScreenContent`)
    with independent `swipeDpCallbacks`/`savedSwipeProps` rollback.
- Fixed `statusScreen.keepOnLoading` end-to-end (`namespace StatusScreen`):
  - Attached `StatusScreen`, `XamlStyler`, `LockScreen1511`, and
    `LockAppElements` in `LateAttachExistingSystemProviderOnUiThread` before the
    early `PowerOptions` check.
  - Updated `ShouldForceCredentialPage` and `AbiDisplayStatus_Hook` so
    `statusScreen.view == windows` with any `keepOnLoading` toggle forces
    credential-page hosting for fresh desktop status messages (*Restarting*,
    *Shutting down*, *Preparing security options*), hiding non-kept elements
    while `g_forcedForKeepOnLoading` is active.
  - Forced `Visibility::Visible` unconditionally in
    `ForceElementVisibleWithBinding` to detach OneWay bindings even when already
    visible, installed a re-collapse `VisibilityProperty` guard revoked first
    in `RestoreStatusBindings`, monitored parent `LoadOnDemandContentControl`
    (`credHost`) + `Unloaded` on `CredentialDisplayMessageUserControl`,
    switched keyframe matching to `prop.find(L"Visibility")` with matching
    `Visibility` enum vs string boxing, detached wallpaper element bindings when
    `keepOnLoading.wallpaper` is enabled, and transitioned `reqCred` into
    `Portrait`/`Landscape` when `activeGrid` is collapsed.
- Overhauled `lockScreen.showLockAppElements` (`namespace LockAppElements` &
  `namespace MediaShare`):
  - Added `lockScreen.showLockAppElements.style` (`auto` / `windows10` /
    `windows11`) recreating genuine Windows 10 `22H2` (flush bottom-right
    `360px` card, `#000000` 0.85, `110x110` album art, `48x48` MDL2 buttons,
    `DetailTextPanel` stacked inside `TimeContainer` with `32/40/96` top margins)
    and Windows 11 `26H2` (`300x64` Acrylic centered bottom card, `CornerRadius 7`,
    `44x44` rounded art, `Segoe Fluent Icons` `\uE627`/`\uF8AE`/`\uF5B0`/`\uE628`,
    bottom-centered `DetailTextPanel`) layouts 1:1.
  - Bridged premultiplied BGRA album art through `MediaShare::Section` into
    `WriteableBitmap` via `IBufferByteAccess`, positioned the alarm indicator
    beside `TimeText` using `TransformToVisual`, and styled Spotlight
    `InfoHotspot` cards per Win10/11 XBF metrics.
- Replaced `Samples/windows-11-to-10-lockscreen-styler.yaml` with four
  binary-verified `LogonUI.exe` sample presets capturing real differences
  between LogonUI fallback and LockApp lock screens:
  `windows-10-1507-logonui-lockscreen.yaml`,
  `windows-10-22h2-logonui-lockscreen.yaml`, `windows-10-lockapp-lockscreen.yaml`,
  and `windows-11-lockapp-lockscreen.yaml`.

### 0.8.38

- Guarded `MediaBroker` single-instance ownership with a dedicated named mutex
  (`Local\Windhawk.LogonUITweaks.MediaBroker`) and reused an existing
  user-owned media section (recovering odd sequence counters) so restarting
  `explorer.exe` while `LogonUI.exe` holds the section no longer locks out
  lock-screen media controls.
- Freed `shlwapi.dll` and `shell32.dll` via RAII in `SecondarySlideshow`, and
  allowed `Screenshots::MakeFolder` to succeed on existing directories
  including drive roots.

### 0.8.37

- Cached `IMMDeviceEnumerator` in `VolumeOsd::State` and skipped default-endpoint
  re-queries on the 30 ms `kRefreshTimer` unless a read fails; applied the
  same default-endpoint rebind/retry logic to `VolumeOsd::RefreshMic`.
- Called `StopDecoder()` on partial thread creation failure in
  `LockScreen::StartDecoder`.

### 0.8.36

- Hardened `LockAppHost` (`GetMsgProc` in-flight call fence on unload and
  `PM_REMOVE` check to avoid duplicate `RunUiTick` work on `PM_NOREMOVE`).
- Re-checked the default render endpoint in `VolumeOsd::Refresh` so Bluetooth
  connect/disconnect switches do not stick to a stale endpoint or drop the
  first OSD press; checked `RtlUnsubscribeWnfStateChangeNotification` status and
  freed `SndVolSSO.dll` in `VolumeOsd`; added in-flight call guards to
  remaining LogonUI hook detours; and skipped `QueryProcessExeBase` in
  `SecondaryMonitors` when `wantsLockApp` is false.

### 0.8.35

- Subscribed `VolumeOsd` to `WNF_BLTH_BLUETOOTH_AVRCP_VOLUME_CHANGED` for live
  Bluetooth AVRCP volume display on LogonUI, and added
  `keyDisplay.startupVolume` (`off` / `bluetooth` / `always`) to optionally port
  `SndVolSSO.dll`'s startup volume OSD quirk or always show volume on startup.

### 0.8.34

- Made `lockScreen.wallpaperRenderer` apply globally across all lock screen
  wallpapers (`namespace LockAppBridge` and `namespace LockAppHost`), not
  only when live video is configured:
  - Removed the `if (!hasVideo) return d;` early exit in
    `ResolveWallpaperRenderer` so choosing `LogonUI` sets
    `lockAppClearsPasswordImage` on password locks for static pictures,
    Spotlight, slideshow, and custom/solid backgrounds while preserving
    Modern Standby soft locks (`*NoPassword`) and pauses only when video is
    configured.
  - Updated `ApplyLockAppWallpaperRenderer` to collapse the 5 password-lock
    image/scrim children (`ContinuumPortraitImagePasswordBackground`,
    `BackgroundImagePassword`, `SwapBackgroundImagePassword`,
    `DimmingOverlayPassword`, `SlideshowContentPassword`) and clear
    `LockScreenContent.Background` + `LockScreenContentPassword.Opacity`/`Background`
    without changing `LockScreenContentPassword.Visibility` (so
    `DetectPasswordLock` remains accurate across ticks).
- Extended `signIn.otherMonitors` (`namespace SecondarySlideshow` and
  `namespace SecondaryMonitors`) with live DWM thumbnail mirroring:
  - Added `duplicateLogonUi`, `duplicateLockApp`, and `duplicateBoth` modes
    using dynamically loaded `dwmapi.dll` (`DwmRegisterThumbnail`,
    `DwmUpdateThumbnailProperties`, `DwmQueryThumbnailSourceSize`, and
    `DwmGetWindowAttribute` `DWMWA_CLOAKED` filtering).
  - Mirrors the active primary-monitor source window with aspect-preserving
    letterbox/pillarbox destination bounds (`ComputeMirrorDestRect`) and
    Z-order precedence (`duplicateBoth` prefers visible uncloaked `LockApp`,
    falling back to `LogonUI`; `duplicateLockApp` hides mirrors when
    `LogonUI` covers `LockApp`).
- Refactored Windows 10 1507 / 1511 "curtain" lock screen style
  (`lockScreen.style == windows10_1511`) and exposed
  `lockScreen.keep.credentials`:
  - Removed hardcoded clock/date/status typography and alignment overrides from
    `namespace LockScreen1511` (`ApplyLockScreenCurtain`) and
    `LockAppHost::ApplyLockApp1511Layout` so Windows' stock lock screen
    elements are used as-is.
  - Suppressed swipe fade-out (verified absent in Windows 10 `1511`
    binaries/XBFs) via `UIElement::OpacityProperty` clamping callbacks on
    `LogonUI` `LockScreenContent` and `LockApp` `LockScreenTextContent`,
    `LockCreativeOverlay`, `MediaControlsContainer`, and `LockScreenContent`
    when `LockScrollViewer.VerticalOffset > 0.0`, plus a sliding curtain layer
    on `LockApp` password locks when `LockApp` renders the wallpaper.
  - Added `lockScreen.keep.credentials` ("Password box and elements above it",
    default `false`, preserving `SelectedUserOrV1OrPLAPContentGridLandscape` /
    `Portrait` and fallback `SelectedUserTileUserControl`) and automatically
    preloaded all three keep items (`userList`, `credentials`, `systemButtons`)
    behind the sliding curtain in `windows10_1511` mode.
- Added `statusScreen.keepOnLoading` (`wallpaper`, `userList`, `systemButtons`,
  not Windows behaviour, default `false` in `namespace StatusScreen`):
  - Keeps selected elements visible during full-screen `LogonUX.Frame`
    loading/status states (`DisplayFullScreenMessage`, `Shutdown`) by
    overriding `RequestCredentialUserControl` Visibility keyframes, raising
    `DisplayMessageUserControl` `Canvas.ZIndex`, and preserving/restoring
    `Data::Binding`s and local properties cleanly.
  - Keeps `UsersListUserControl` / `SystemProviderUserControl` visible during
    inline `CredentialDisplayMessageUserControl` loading transitions
    (*Welcome*, *Signing in*, etc.) and restores native bindings afterward.
- Scoped XAML styler to `LogonUI.exe` and rebuilt the Windows 11 -> 10 sample
  from scratch using genuine Windows 10 `22H2` (`10.0.19041`) XBF/resource
  metrics:
  - Removed duplicate LockApp styler settings (`styler.applyToLockApp`,
    `styler.lockAppControlStyles`, `styler.lockAppDumpVisualTree`) and
    corresponding `LockAppHost` styler paths (pair with *Windows 10 LockApp
    Styler* for `LockApp.exe`).
  - Added `@*` unnamed `VisualStateGroup` matching (`FindVisualStateGroupForRules`)
    and `FontIcon` / `IconElement` target matching to `namespace XamlStyler`.
  - Replaced `LogonUITweaksResources\Samples\windows-11-to-10-lockscreen-styler.yaml`
    with a `LogonUI.exe`-targeted preset covering `SecureLockScreenUserControl`
    (`Grid#LockRootGrid@*`) and `RequireCADSecureLockScreenUserControl` across
    all 5 responsive breakpoints (`LayoutSmall`..`LayoutXXLarge`),
    `TextLineBounds=Tight`, `BioFeedback` `Margin=0,160,0,0`, MDL2 network
    status glyphs, and `resourceVariables` with Textual-mode `1`/`0` booleans.

### 0.8.33

- Extended Windows 11 hardware button display (`D15` follow-ups inside
  `namespace VolumeOsd`):
  - Added `keyDisplay.position` (`auto`, `bottomCenter`, `topLeft`,
    `topCenter`) with `ConfirmatorPosition\PositionIndex` registry lookup
    (`2` TopLeft at `24` DIP, `3` TopCenter) and top-down/upward `333 ms` /
    `167 ms` cubic-bezier slide animations.
  - Added `keyDisplay.theme` (`dark`, `system` via `SystemUsesLightTheme`,
    `light`) using the `ConfirmatorHostControl` Light/Dark/HighContrast palette.
  - Added `Panel::MicMute` (`QuickMuteConfirmator`: `26x30` rounded badge with
    `0xEC71` accent muted / `0xE720` secondary unmuted glyphs and `SndVolSSO.dll`
    MUI strings `2000` / `2044`) triggered on `WM_APPCOMMAND`
    `APPCOMMAND_MICROPHONE_VOLUME_MUTE` (`24`).
  - Added DWM transient acrylic backdrop + rounded corners on Windows 11
    `22621+` (`DWMWA_SYSTEMBACKDROP_TYPE = 3`, `DWMWA_WINDOW_CORNER_PREFERENCE = 2`,
    `DwmExtendFrameIntoClientArea(-1)`, `PaintDwmBackdropClient`), falling
    back cleanly to layered Direct2D when transparency is disabled or across a
    monitor edge. Documented honest limitations for compiled Lottie animations
    (`QS_16_Volume` / `QS_17_Brightness` / `QS_18_KeyboardBrightness`) and
    Windows 11 `22000`.
- Improved Live Wallpaper (`namespace LockScreen`, `D12` follow-ups preserving
  the GPU `ID3D11Device` → `CompositionDrawingSurface` pipeline and
  `LockScreenStore` hook so native fade-in, zoom, dimming, and acrylic blur
  remain intact):
  - Added `DecodeGifLoop` via WIC (`IWICImagingFactory` / disposal modes /
    frame delays composited over opaque black) for animated and single-frame
    `.gif` backgrounds.
  - Added folder wallpaper selection (`ResolveLiveWallpaperFile`,
    `lockScreen.video.folderOrder`: `random` seeded by `QueryLockScreenChangeStamp`,
    `sequential`, `fixed`) supporting `.mp4`, `.m4v`, `.mov`, `.wmv`, `.avi`,
    `.mkv`, `.webm`, and `.gif`.
  - Added automatic hardware → software Media Foundation decode retry,
    `GetNativeMediaType` padded-height fallback (`ApplyNativePaddedHeightFallback`),
    and software `IMFMediaBuffer::Lock` + negative-stride copy fallback.
  - Added `lockScreen.video.playOnPassword` (default `true`),
    `lockScreen.video.pauseAfterIdleSeconds` (default `0`), and automatic
    pause when full-screen status/shutdown overlays hide the tree
    (`IsElementTreeVisible`).
- Extended `XamlStyler` (`namespace XamlStyler`) & added the Windows 11 → 10
  Lock Screen Transformation sample (`D8` follow-up):
  - Added `Grid.RowDefinitions` / `RowDefinitions` and
    `Grid.ColumnDefinitions` / `ColumnDefinitions` XAML application (unwrapping
    `<RowDefinitionCollection>` / `<ColumnDefinitionCollection>` and shorthand
    items) with full `SavedGridDefinitions` rollback.
  - Added typed `FontWeight` property/enum/numeric resolution (`Thin`..`ExtraBlack`,
    `1..999`) for `TextBlock`, `Control`, and `ContentPresenter` setters, plus
    `RepeatButton`, `ListView`, `ListViewBase`, and `ListViewItemPresenter` in
    `BuildCandidateTargetTypes`.
  - Added `LogonUITweaksResources\Samples\windows-11-to-10-lockscreen-styler.yaml`
    (30 `styler.lockAppControlStyles` targets + `mediaBackdropOpacity=0.6`,
    ported from the `LockScreenWin10` compatibility preset while keeping stock
    Windows Spotlight intact).
- UX tidy-up in `// ==WindhawkModSettings==` and `// ==WindhawkModReadme==`:
  - Reordered top-level categories cleanly (`statusScreen` beside `signIn`,
    `styler` above `diagnostics`, `diagnostics` last) with all existing 171
    engine defaults unchanged and all 103 `$description` entries tightened to
    `<= 138` characters (`1–2` rows in Windhawk Settings UI), moving verbose
    technical notes into `// ==WindhawkModReadme==`.

### 0.8.32

- Added LockApp elements back inside LogonUI's lock screen (`D2`,
  `namespace LockAppElements`, `namespace LockAppBridge`, under
  `lockScreen.showLockAppElements`):
  - Supports `detailedStatus` (app status lines `Detail1..3`, weather
    location/temperature/condition, and speed-bump prompt), `spotlightCaption`
    (with `HKU\<session-SID>\...\Lock Screen\Creative\CreativeJson` fallback when
    `LockApp.exe` has not run), `alarmIndicator` (alarm glyph and time), and
    interactive `mediaControls` (track/artist + Previous / Play-Pause / Next
    buttons wired directly via Explorer's `MediaShare` section even when
    `keyDisplay.media` is off, using thread-safe `VolumeOsd::SessionUserSid`).
  - Note: Windows 11 24H2+ `VelocityContainedAdaptiveCardHost` widgets in
    `LockApp` cannot run cross-process on `LogonUI`'s secure desktop; native
    text status, weather, and Spotlight `CreativeJson` fallbacks are used.
- Added `LockApp.exe` host injection (`D4`, `namespace LockAppHost`,
  `// @include LockApp.exe`):
  - Attaches to `LockApp.exe`'s `CoreWindow` UI thread via `WH_GETMESSAGE`
    without colliding with `InitializeXamlDiagnosticsEx`, handles PLM
    suspend/resume timestamp gaps and `Window::Current().Visible()`, brings
    live wallpaper (`LockScreen::StartVideoForElements` refactored over an
    aliasing `shared_ptr<Video>`) to Modern Standby soft lock screens
    (`LockScrollViewer` -> `LockScreenContent`), applies Windows 10 1507 /
    1511 clock/status layout on `LockApp.MainPage`, supports LockApp XAML styling
    (`styler.applyToLockApp`, `styler.lockAppControlStyles`,
    `styler.lockAppDumpVisualTree`), and atomically writes `lockapp-snapshot.bin`
    (`LAS1`, FNV-1a checksum) under `Wh_GetModStoragePath`.
- Added live wallpaper renderer selection (`D6`, `lockScreen.wallpaperRenderer`:
  `auto`, `logonui`, `lockapp`):
  - `auto` lets `LockApp` play while pausing `LogonUI`'s decoder on active
    lock screens, and falls back to clearing `LockApp`'s `*Password` layers on
    AppContainer video-open failure (`kSnapshotVideoDenied`).
  - `logonui` clears only `BackgroundImagePassword` /
    `SwapBackgroundImagePassword` / `SlideshowContentPassword` on password locks
    to show `LogonUI` through `LockHostingFramework`, while never clearing
    `*NoPassword` layers used by Modern Standby soft locks.
  - `lockapp` keeps lock-screen playback in `LockApp` while active.

### 0.8.31

- Added multi-monitor lock screen slideshow on secondary monitors (`D1`,
  `namespace SecondarySlideshow` integrated with `namespace SecondaryMonitors`):
  - Extended `signIn.otherMonitors` with `windows81Slideshow` (native 8.1
    lock-screen slideshow returning to the Start colour on sign-in) and
    `slideshow` (always active on lock and sign-in screens), plus
    `signIn.otherMonitorsSlideshowFolder` and
    `signIn.otherMonitorsSlideshowLayout` (`windows` 1–3 photo collages with
    `10 px` gutters, or `single` photo per monitor).
  - Decodes Windows' `HKU\<session-SID>\Software\Microsoft\Windows\CurrentVersion\Lock Screen`
    `SlideshowDirectoryPath1`..`10` PIDLs via `LockScreenContent!TextToBinary`
    (LSB-first 6-bit stream -> `SHCreateMemStream` -> `ILLoadFromStreamEx` ->
    `SHGetPathFromIDListW`) without requiring `SeTcbPrivilege`, honours
    `NoLockScreenSlideshow` policy, AC/battery power (`SlideshowEnabledOnBattery`),
    `SlideshowTransitionTimerInterval`, and display power state
    (`GUID_CONSOLE_DISPLAY_STATE`), and crossfades rendered WIC/DIB surfaces on
    secondary monitors while LogonUI or LockApp is up.
- Added the Windows 10 1507 / 1511 lock screen and sign-in style (`D3`,
  `namespace LockScreen1511`, under `lockScreen.style: windows10_1511`):
  - Turns LogonUI's `LockScreenContent` (and `RequireCADSecureLockScreenUserControl`)
    into an opaque sliding wallpaper curtain (`LogonUITweaks1511Curtain`) synced
    to `LockLogonImage.Source` with the 20% black dim scrim, restores bottom-left
    1511 `Segoe UI Light` `128`/`56` clock and `Margin="0,0,36,99"` / bottom-right
    `Margin="0,0,36,28"` status icon layout across responsive viewports, hides the
    Windows 11 CAD gesture icon, and places a separate un-blurred, un-zoomed
    `LogonUITweaks1511SignInBg` background (`accent`, custom `image` file via
    `CreateRandomAccessStreamOnFile`, or `customColor`) behind sign-in grids,
    leaving High Contrast untouched and restoring all modified properties and
    tokens cleanly on unload.

### 0.8.30

- Added a general-purpose LogonUI XAML styler (`namespace XamlStyler`, under
  the non-native `styler` settings group, off by default):
  - Supports `styler.enabled`, `styler.controlStyles` (`target` + `styles`
    lists), `styler.styleConstants` (`Name=Value` / `$Name` substitution),
    `styler.resourceVariables` (`Key=Value`, `Key:=<Xaml/>`, `Key:=` clear, and
    `@Dark`/`@Light`/`@Default`/`@HighContrast` theme-dictionary overrides),
    and `styler.dumpVisualTree` (one-time `ModLog` visual-tree +
    `VisualStateGroups` dump per root).
  - Supports Windhawk-style selectors: `Class`, `Class#Name`, full WinRT names
    (e.g. `LogonUX.UsersListView#UsersList`), child `[index]`,
    `[Property=Value]` predicates, `>` direct parent, `> * >` ancestor, `:root >`
    root-anchored combinator, `@VisualStateGroup`, comma-separated targets,
    and `//` comment lines.
  - Supports plain property setters, numeric Windhawk enum shorthands
    (`Visibility`, `HorizontalAlignment`, `VerticalAlignment`, `FlowDirection`,
    `Orientation`, `Stretch`, `TextAlignment`, `TextWrapping`), `{ThemeResource}`
    / `{StaticResource}` lookups, `:=` XAML object instantiation per matched
    element (so `Brush`/`Transform` instances are never shared across visual
    elements), `:=` local value clear, and `Property@VisualState=...` state
    rules driven by `VisualStateGroup::CurrentStateChanged` (`args.NewState()`).
  - Scans `SystemProviderUserControl`, `RequestCredentialUserControl`
    (`_OnLoaded`), `Frame::InitializeComponent`, `DisplayMessageUserControl`,
    `CredentialDisplayMessageUserControl`, open popups
    (`GetOpenPopupsForXamlRoot` / `GetOpenPopups`), `FrameworkElement.Loaded`,
    and throttled `LayoutUpdated`, with weak-ref-pruned per-entry tracking
    and `std::weak_ptr<ThreadState>` guards.
  - `RestoreThreadState` and `CleanupOnUiThread` (registered in
    `HotCleanupOnUiThread` / `CollectHotCleanupTargets`) revoke all `Loaded`,
    `LayoutUpdated`, and `CurrentStateChanged` event tokens and restore every
    modified dependency property and application/theme resource cleanly on mod
    unload or reload.
- Added `[xamlstyler-logic begin/end]` (`XamlStylerTest`: `54` checks) in
  `LogonUiTweaksHostTests.cpp` / `TestLogonUiTweaks.ps1`, plus off-screen XAML
  island harness `xt26` (`22/22` passed).
- Built as an x64 Windhawk DLL without installing (`BuildLogonUiTweaks.ps1`
  exit `0`); `clang++ -Wall -Wextra -fsyntax-only` passed (`0` errors, `0`
  warnings in `XamlStyler`, `2` pre-existing `MONITORINFO` warnings);
  `TestLogonUiTweaks.ps1` (under `pwsh.exe`) passed `125` initialization
  rollback checks, `9` user-list identity checks, `54` system strip position
  checks, `39` status screen logic checks, `32` biometrics logic checks, `54`
  `XamlStyler` logic checks, and all `3` ISO/Winbindex resolver checks
  (`1809` `0x494E0`, `22H2` `0x472A0`, `26H2` `0x39D70`); `lt-settings-check.js`
  passed (`156` engine defaults); off-screen XAML island harnesses passed
  (`xt10` `163/163`, `xt16` `84/84`, `xt23` `31/31`, `xt24` `24/24`, `xt25`
  `17/17`, and `xt26` `22/22`); and corpus verification passed with `0` wrong
  across `265` PDB-backed images on `wbx\tools\s1.ps1` (`5` resolvers), `269`
  builds on `s1_status_check.exe` (`8` status/control resolvers), and `269`
  builds on `s1_biometrics_check.exe` (`defaultSelectorUseLast`). Live
  `LogonUI.exe` verification of `0.8.30` features awaits real testing.

### 0.8.29

- Added parallel biometrics and biometric default-tile controls (`namespace Biometrics`):
  - `signIn.parallelBiometrics` (`windows`/`enabled`/`disabled`, default `windows`):
    controls Windows 11 26H2+ `Feature_HelloParallelAuth` (`61275938`) via an
    early-latched `ntdll!RtlQueryFeatureConfiguration` hook in `Biometrics::Init()`,
    applied consistently across all in-process LogonUI DLLs
    (`Windows.UI.Logon.dll`, `CredProvDataModel.dll`, `credprovhost.dll`,
    `BioCredProv.dll`, `ngccredprov.dll`, `FaceCredentialProvider.dll`).
    Deferred to the next `LogonUI.exe` launch if credential provider or LogonUX
    DLLs are already loaded on late attach / hot reload (preventing split-brain
    STA/MTA and `sessionGuid` state in `credprovhost.dll`). Has no effect on
    pre-26H2 builds (`25H2`/`26H1`/Windows 10), which lack `HelloOrchestrator`.
  - `signIn.tieredModalityUx` (`windows`/`enabled`/`disabled`, default `windows`):
    controls `Feature_TieredModalityUx` (`63646574`, requires
    `Feature_HelloParallelAuth` on 26H2+) so users can choose between the
    tiered "Use PIN" link with delayed reveal while Face scans (`enabled`) vs
    showing the PIN box immediately beside background biometrics (`disabled`).
  - `lockScreen.preferInputOverBiometrics` (`bool`, default `false`): hooks
    `LogonUX::DefaultSelector::[ICredProvDefaultSelector]::__abi_get_UseLastLoggedOnProvider`
    to return `false` (`*value = 0`), falling back to Windows'
    `PreferredProviders` order (`PIN`, then `Password`) while keeping
    `BioCredProv.dll` fingerprint background listening and feedback active on
    older Windows 10/11 builds (noted as non-native behaviour with documented
    limits: leaves Fingerprint in Sign-in options, does not run Face in the
    background on pre-26H2, and prefers PIN over Password when both exist).
- Extended `LogonResolve` (`FindDefaultSelectorUseLastLoggedOnProvider`) and
  `LogonSymbols` (`logonSymbols8`, retiring `logonSymbols7`) with a symbol-free
  ICredProvDefaultSelector vtable resolver verified across 269 PDB-backed
  `Windows.UI.Logon.dll` images (`10240`..`28000`, `0` wrong; avoids the
  ICF-folded `UseLastLoggedOnProvider::get`).
- Added `[biometrics-logic begin/end]` host unit tests (`BiometricsTest`: 32
  checks) and `1809`/`22H2`/`26H2` `DefaultSelector` resolver checks (`0x73BE8` /
  `0x70AFC` / `0xA0ED0`) in `LogonUiTweaksHostTests.cpp`.
- Built as an x64 Windhawk DLL without installing (`BuildLogonUiTweaks.ps1`
  exit `0`); `clang++ -fsyntax-only` with `C:\ProgramData\Windhawk\EditorWorkspace\compile_flags.txt`
  passed with `0` warnings; `TestLogonUiTweaks.ps1` (under `pwsh.exe`) passed
  `125` initialization rollback checks, `9` user-list identity checks, `54`
  system strip position checks, `39` status screen logic checks, `32` biometrics
  logic checks, and all `3` ISO/Winbindex resolver checks (`1809` `0x494E0`,
  `22H2` `0x472A0`, `26H2` `0x39D70`, including `defaultSelectorUseLast`);
  `lt-settings-check.js` passed (`150` engine defaults); off-screen XAML island
  harnesses passed (`xt10` 163/163, `xt16` 84/84, `xt23` 31/31, `xt24` 24/24,
  and `xt25` 17/17); and corpus verification passed with `0` wrong across
  `265` PDB-backed images on `wbx\tools\s1.ps1` (5 resolvers), `269` builds on
  `s1_status_check.exe` (8 status/control resolvers), and `269` PDB-backed
  builds on `s1_biometrics_check.exe` (`defaultSelectorUseLast`, `766 ms` total,
  `16 ms` slowest). Live `LogonUI.exe` verification of `0.8.29` features
  awaits real testing.

### 0.8.28

- Added the `statusScreen` settings group ("Status screens & sign-in style"):
  - `statusScreen.view`: `windows` (default), `fullScreen` (forces
    `_UpdateChildViewVisibility` from `9` to `8` inside
    `RootViewModel::_DisplayLogonStatus` so sign-in/out and shutdown status
    screens use Windows 8/8.1's full-screen colour view), and `credentialPage`
    (redirects desktop `ILogonUXViewModel::DisplayStatus` calls on Windows 10
    1903+ `18362+` through `DisplayStatusAndForceCredentialPage` so wallpaper
    and the user's account picture stay visible).
  - `statusScreen.background` and `statusScreen.customColor`: overrides
    `UserThemeViewModel::BackgroundColor` (plus `LogonUX.Frame` late-attach
    via binding `DataItem`) with Windows 8.1 (`ImmersiveStartBackground`),
    Windows 10 (`ImmersiveSystemAccentDark1` / type `5`), Windows 11 (`#000000`),
    system accent, or `#RRGGBB` custom colour, leaving Windows' own High Contrast
    colour intact whenever `HCF_HIGHCONTRASTON` is active.
  - `statusScreen.spinnerLayout`: `windows` (default) or `beside` (converts the
    vertical `StatusMessage` Grid in `DisplayMessageUserControl` and
    `CredentialDisplayMessageUserControl` into a centered 2-column row with a
    40x40 spinner on the left and left-aligned text `Margin.Left=16` on the
    right, restoring exact rows, columns, margins, sizes, and local properties
    or `UnsetValue` on unload).
  - `statusScreen.spinnerStyle`: `windows` (default) or `windows10` (swaps
    `SolidProgressRingTemplate` -> `ProgressRingTemplate` on
    `ProgressSpinnerSelector` / `ShutdownProgressSpinnerSelector` and active
    `ContentControl` instances for Windows 11 26H2+ while restoring both on
    unload).
  - `statusScreen.sharpCorners`: opts into zeroing non-circular Fluent rounded
    corners (`<= 12` DIP) across `Border`, `Control` (`IControl7`),
    `ContentPresenter`, `Grid`, and `StackPanel` while leaving circular account
    pictures (`> 12` DIP) and `UnsetValue` style inheritance intact on restore.
- Extended `LogonResolve` and `LogonSymbols` (`logonSymbols7`) with symbol-free
  structural readers for `_DisplayLogonStatus`, `_UpdateChildViewVisibility`,
  `ILogonUXViewModel::__abi_DisplayStatus` and
  `__abi_DisplayStatusAndForceCredentialPage` (including 1507/1511 1-hop/2-hop
  telemetry and pre-`forceCredPage` vtable fallbacks),
  `Frame::InitializeComponent`, `DisplayMessageUserControl::InitializeComponent`,
  `CredentialDisplayMessageUserControl::InitializeComponent`, and
  `UserThemeViewModel::BackgroundColor::set`, plus adjustor-thunk filtering in
  `FromSymbols`.
- Added `LogonTypes::Write` for writable XAML/WinRT properties (`IXamlMember::SetValue`).
- Built as an x64 Windhawk DLL without installing (`BuildLogonUiTweaks.ps1`
  exit `0`); `clang++ -fsyntax-only` with `C:\ProgramData\Windhawk\EditorWorkspace\compile_flags.txt`
  passed with `0` warnings; `TestLogonUiTweaks.ps1` (under `pwsh.exe`) passed
  `125` initialization rollback checks, `9` user-list identity checks, `54`
  system strip position checks, `39` status screen logic checks, and all `3`
  ISO/Winbindex resolver checks (`1809` `0x494E0`, `22H2` `0x472A0`, `26H2`
  `0x39D70`, including all 8 `LogonResolve` status/control targets);
  `lt-settings-check.js` passed (`147` engine defaults); off-screen XAML island
  harnesses passed (`xt10` 163/163, `xt16` 84/84, `xt23` 31/31, `xt24` 24/24,
  and `xt25` 17/17 covering `DisplayMessageUserControl` and
  `CredentialDisplayMessageUserControl` `beside` spinner layout + restore,
  `ProgressSpinnerSelector` swap + restore, and `ApplySharpCorners` /
  `RestoreSharpCorners`); and corpus verification passed with `0` wrong across
  `265` PDB-backed images on `wbx\tools\s1.ps1` (5 existing resolvers) and `269`
  PDB-backed images (`10240`..`28000`) on `s1_status_check.exe` (all 8 new
  status/control resolvers). Live `LogonUI.exe` verification of `0.8.28`
  features awaits real testing.

### 0.8.27

- Added split bottom-button layouts (`buttons.position` options `windows81` and
  `split`, plus `buttons.leftButtons` and `buttons.centerButtons`), modeled on
  Windows 8 and 8.1's `authui.dll` (UIFILE 12400): `windows81` places Ease of
  Access (`accessibility`), Network sign-in (`network-signin`), and Disconnect
  (`disconnect`) at the bottom left and the remaining controls at the bottom
  right; `split` places configured tokens into Left, Centre, and Right zones
  against the full XAML page while preserving Portrait (`1*, Auto`) user-list
  width.
- Extended `StripRows` with per-zone wrapping, visual-margin compensation (so
  native margins align against the page inset and centre), and shared
  bottom-row baseline alignment across Left, Centre, and Right zones even when
  one zone wraps onto multiple rows.
- Extended full-page user-list and row-0 `Switch user` upward overlap
  avoidance to test each non-empty zone independently (`PageRect` per zone), so
  buttons in non-overlapping zones do not push unrelated controls.
- Extended on-screen dragging (`Rearrange`) and persisted `ArrangedOrder`
  storage (`arrangedLeftOrder`, `arrangedCenterOrder`, `arrangedRightOrder`)
  to operate per zone while compacting raw baseline row indices and preserving
  hidden tokens inside each zone.
- Built as an x64 Windhawk DLL without installing; Windhawk editor syntax check
  passed with 0 warnings (and `-Wall -Wextra` emitted only the two older
  `MONITORINFO` warnings). `TestLogonUiTweaks.ps1` passed 125 initialization
  rollback checks, 9 user-list identity checks, 54 system strip position checks
  (including split budget, zone start X, and multi-zone overlap checks), and
  all three ISO/Winbindex resolver checks (Windows 10 22H2 `0x472A0`, Windows
  11 26H2 `0x39D70`, Windows 10 1809 `0x494E0`). `lt-settings-check.js` passed
  (`141` engine defaults), and off-screen XAML island/unit harnesses passed:
  `xt10` (163/163), `xt16` (84/84), `xt23` (31/31), and `xt24` (24/24 covering
  Landscape/Portrait split layouts, multi-row baseline alignment, live
  `VisualTreeHelper::FindElementsInHostCoordinates` hit-testing, user-list +
  `Switch user` separation, zone-aware `Rearrange`, and `Restore`); `xt22`
  passed 76 with 2 non-elevated `powercfg /requests` failures and 1 skipped live
  flag check. Real LogonUI verification of `0.8.27` split bottom buttons is
  still pending.

### 0.8.26

- Preserved the modern Back publisher. The user confirmed the existing
  ReturnToLock path completes the expected transition on Windows 10 1809 and
  the current Windows 11 system. The Back availability check now also requires
  `RtlPublishWnfStateData` to be present, so the button is not exposed when its
  publisher entry point is missing.
- When the Explorer worker starts while the lock screen is already visible,
  query the current WNF lock-screen value and WTSINFOEX session-lock state
  before deciding whether to hold the display. The Keep the screen on setting
  now says that Windows' own LockApp slideshow request remains in force.
- Validate the supplied Windows 8.1 Battery bitmap headers, dimensions,
  bit depth, and frame counts before installing LoadImageW redirection. The
  8.1 BatMeter.dll, authui.dll, and SndVolSSO.dll were extracted from the
  supplied ISO with 7-Zip and matched the mounted 8.1 image by SHA-256.
  Validate the current BatMeter target before the global hook is installed,
  and release the mod's own BatMeter loader reference after cleanup.
- Fix the Live Wallpaper crash captured in both Windows 10 1809 dumps. The
  failing module RVA 0x61776 mapped to `LockScreen::SizeLayer`, source line
  32225 (`element.ActualOffset()`), in a debug rebuild of the unchanged 0.8.25
  source. On 1809, the projected interface query can fail before C++/WinRT's
  exception path; the mod now checks `IUIElement10` and the older
  `IUIElement` interfaces with `try_as` before calling them, then falls back
  to `TransformToVisual`. The x64 build, 125 inert rollback checks, 9 user-list
  identity checks and three resolver checks pass; the fix still needs a real
  Windows 10 1809 test with Live Wallpaper enabled.
- On an unconfirmed callback removal or dispatcher fence, keep the old module
  and callback state resident, detach it from Windhawk logging/storage APIs,
  preserve any event state a late dispatcher fence can still use, and block
  another instance in the same process. The failed-init rollback now restores
  IdleTimeout and follows the same cleanup decision before returning. A
  scheduling sentinel prevents the first fast dispatcher fence from reporting
  completion before the other dispatcher has been queued.
- Built as an x64 Windhawk DLL without installing; full x64 syntax passed
  (0 warnings with the editor's flags, 2 older `MONITORINFO` warnings with
  `-Wall -Wextra`), and the inert startup/rollback harness passed 125 checks.
  The user-list identity harness passed 9 checks, and the full-page strip
  alignment, transform, overlap, and return-decision harness passed 23 checks.
  The resolver tests extracted the Windows 10 22H2 and Windows 11 26H2 DLLs
  directly from their ISOs and used the hash-verified Winbindex fallback for
  Windows 10 1809; all three matched their PDB-qualified RVAs. Windhawk's YAML
  parser read the settings (`139` engine defaults), and off-screen island/unit
  tests passed (`xt10` 163, `xt16` 84, `xt23` 31; `xt22` 19 passed / 1 failed
  with the thread checks skipped because `WNF_SHEL_LOCKSCREEN_ACTIVE` was `1`
  on the host). The user confirmed the Change a password and Ctrl+Alt+Delete
  button paths on the prior test build. The new return-path reinjection,
  full-screen alignment, `StripRows` row alignment under `Position`, and
  user-list + row-0 `Switch user` separation still need a real LogonUI check.
  Syntax attempts for x86 and ARM64 fail in architecture-specific PE unwind
  resolver paths; this remains x64-only. No real hardware-key,
  camera-trigger, power, audio, or 1809 Live Wallpaper test was run during
  this validation.
- Follow-up to the user's Change a password test: the log confirmed control
  injection, and the Windows XBF showed separate landscape and portrait
  SystemProvider instances, each under its own visibility-controlled layout.
  The candidate now finds the active visible branch, ignores only the
  SystemProvider's own collapsed state during selection, finds RootViewModel
  in the page XAML tree, and temporarily reveals PowerOptions so its 0x0
  hidden-state geometry can be measured before the strip is injected. It keeps
  that native button visible while the option is on and restores its visibility
  value with the provider when the password-change scenario ends. One-time log
  entries report the setting, scenario state, branch, PowerOptions measurement,
  and injection result. A later test found that applying the collapsed-branch
  guard to every scenario also suppressed Ctrl+Alt+Delete injection; it is now
  limited to the confirmed Change a password scenario, preserving the previous
  normal sign-in and Ctrl+Alt+Delete paths. The user confirmed those two
  button paths on the test build before the follow-up alignment and row-identity
  changes in this diff.
- Fix the Position option against the full XAML page, not LogonUX's
  off-center SystemProvider layout slot. On the tested password page the slot
  begins at x=320 and is 960 DIP wide within a 1280-DIP page, which placed its
  Center setting at 62.5% of the screen. The candidate now measures the full
  rendered native and injected button bounds and translates the host so Left,
  Center, and Right align that strip to the page bounds. Center uses the exact
  page midpoint; Left and Right retain the host's safe-area insets. It
  recomputes after layout changes and restores the original transform and
  alignment during cleanup. Full-screen bounds now exclude elements in a
  collapsed orientation branch, left/right use the Power button's measured
  native page-edge inset so Left retains the padding visible in Windows default,
  and `StripRows` now takes the configured `Position` alignment explicitly so
  multi-row `Center`/`Right` strips no longer left-align when `SystemProvider`
  is forced to `HorizontalAlignment::Left` for translation. Translation values
  are converted through the host's measured XAML transform basis, including
  Custom Scale.
- Keep the user list clear of the optional bottom strip when their measured
  page-space rectangles overlap. The mod moves visible
  `LogonUX.UsersListUserControl`, `LogonUX.SwitchUserWarningUserControl`, and
  any visible row-0 sibling `Switch user` `Button` in their shared parent
  `Grid` upward together by only the overlap plus a 16-DIP gap, clamps the
  move to the page's top inset, and restores the saved transforms when the
  overlap ends or the strip unloads.
- Repair the return from Change a password to Ctrl+Alt+Delete. When the native
  scenario flag clears, the page observer finds the active credential branch,
  restores the native provider and PowerOptions visibility, and retries
  injection only if a configured Battery, Volume, Clock, or Back visual is
  missing. It also resolves PowerOptions' direct Grid parent from the live
  visual tree when LogonUX briefly presents a wrapper during branch recycling.
  A transient SystemProvider unload restores any user-list separation; a
  retained load reapplies screen positioning.
- Guard the rearrange overlay's XamlRoot access for Windows 10 1809. The two
  December 9 dumps from build 17763.1 show an access violation reading null at
  mod RVA 0x9C961. Exact module metadata and the matching source/map place it
  inside `Rearrange::Start`; the faulting instruction dereferences the result
  of a QueryInterface for `IUIElement10`. The exception context has RCX=0 and
  RAX=0x80004002 (`E_NOINTERFACE`) at that dereference. The direct projected
  `Popup.XamlRoot(strip.XamlRoot())` call could therefore fault before its
  catch block on 1809, where that interface is absent. Both the page-size
  lookup and Popup hookup now probe `IUIElement10` with `try_as`; if absent,
  `AreaOf` uses `Window::Bounds` and the Popup keeps its window-owned XAML root.
  The two dumps have the same underlying fault (the second reports the
  unhandled exception); the user later reported that dragging now works on the
  1809 system. No additional runtime drag test was performed during this
  follow-up.
- Identify native user-list text slots by the `DisplayName` and `QualifiedName`
  Text bindings when XAML exposes them. This handles recycled rows before
  their displayed strings refresh and disambiguates local accounts whose two
  names are identical. Keep the value-based path only when the strings differ;
  otherwise the row remains untouched. When WTS returns multiple sessions for
  one qualified account, withhold session-specific status instead of choosing
  the first session in enumeration order.
- The resolver test script accepts ISO paths directly, extracts the Windows
  UI Logon DLL from install.wim/install.esd with 7-Zip, removes the large
  extracted install image after use, and runs on the DLL as data. The known
  Windows 10 22H2 and Windows 11 26H2 ISO DLLs have PDB-qualified expected
  RVAs. With no mounted references or ISOs, it can retrieve and hash-verify the
  Windows 10 1809 base DLL through Winbindex and Microsoft's symbol server.
- Remaining lifecycle boundary: the dispatcher fence signals from within its
  callback; source review alone cannot prove that Windows released every
  completed delegate before the callback returns. The candidate retains the
  module if cleanup or a fence is unconfirmed, but does not claim formal
  hot-unload safety after a successful fence.

### 0.8.25

- The user found the lock screen staying on after every lock with Turn off
  the screen after set to the slideshow's setting: SlideshowDuration is
  missing on their PC, which is Don't turn off. They asked to make Windows'
  "Play a slideshow when using battery power" choosable (never or always),
  so an inactive PC shows the lock screen without keeping the screen on,
  also plugged in. They also asked whether When the PC is inactive uses
  Windows' own API or workarounds.
- From Windows' code (26200): Settings' CSlideshowEnabledOnBattery is a
  CRegBoolSetting; LockAppBroker.dll reads it:
  CLockSlideshowProvider::IsSlideshowAllowedOnBattery is
  SHRegGetBOOLWithREGSAM(HKCU, "Software\Microsoft\Windows\CurrentVersion\
  Lock Screen", "SlideshowEnabledOnBattery"), missing false;
  get_IsSlideshowEnabled is CheckIfSlideshowOptionEnabled() and, unless
  allowed on battery, GetSystemPowerStatus's ACLineStatus == 1;
  StartOrTerminateSlideshowForPowerSourceChange starts or stops it as the
  power source changes. LockScreenContent.dll doesn't read it.
- The mod: lockScreen.inactive.keepOn (windows by default, always,
  pluggedIn, never). KeepsOn() decides with PluggedIn (ACLineStatus 1) and
  SlideshowOnBattery (that value); OnLockScreen holds only then, logging
  why not. SlideshowPlays now also needs plugged in or allowed on battery,
  as Windows decides. GUID_ACDC_POWER_SOURCE notifications: a hold that is
  no longer allowed lets go; a lock screen that is up (g_lockScreenUp, from
  locks and LogonUI's notice) is held once allowed. Never still turns
  Windows' inactivity lock on: the lock screen comes, then the screen turns
  off after the console lock timeout. Turn off the screen after says the
  slideshow's setting is Don't turn off unless chosen.
- Checked: xt22 78 passed: the setting's values, PluggedIn and
  SlideshowOnBattery against this PC (ACLineStatus 1, the value missing),
  and the thread: on battery without the setting not held, plugged in
  meanwhile held, unplugged let go, the battery setting held on battery,
  no lock screen nothing, always, only plugged in, never (also for a soft
  lock, with Windows' flag still on). Builds with -Wall -Wextra (the two
  older MONITORINFO warnings) and the editor's flags (none).
- Untested: on a real lock screen.

### 0.8.24

- The user asked what Status of signed-in accounts was for now that the rows
  can be changed. Since 0.8.21 it only emptied the Status source (and with
  it Windows' passing messages, which replace the status), while Locked and
  Signed in remotely from only, and Windows' own status text, ignored it. At
  their word it is gone (userList.showStatus, g_showLogonStatusForAllLoggedIn):
  the status is worked out whenever a line asks for it. Change the list of
  users and Status style now describe the status.
- They also asked to look for other obsolete features. Every setting group
  was read: diagnostics.rowIdentityProbe ("Compare LogonUI's two copies of the
  list") served only the rowReuse experiment removed in 0.8.23, so its
  setting is gone and the comparison stays off. Still needed:
  scale.discoverBuilds (Custom Scale keeps a list of known
  Windows.UI.Xaml builds and discovers others), the experiments
  repairCoalescing and refreshIntervalMs, compactRows (two lines fit in its
  48 DIP), liveUpdates (the Older Windows style's snapshot). Left:
  MigrateSettings-0.7.ps1 still maps 0.6 names to some 0.7 names that 0.8.21
  removed (harmless); the reuse and row identity code, now off, is left for
  a later cleanup.
- Checked: builds with -Wall -Wextra (the two older MONITORINFO warnings) and
  the editor's flags (none); xt23 31 passed; Windhawk's YAML parser reads the
  settings.
- Untested: on a real sign-in screen.

### 0.8.23

- The user asked to finish the audit of the user list code (and to remove
  the code that had died). Notes: user-list-audit.md in the session's notes
  folder.
- Read this time: the row takeover (EnsureStackedUserTextLayout,
  EnsureOwnedUserTileVisual, CopyUserTextTypography), the unload cleanup
  (CleanupPatchedRowsRecursive), the repair walk (RefreshRemoteStatusRows),
  the DataContext watchers, the transient bridge's publishing and sharing,
  the fast path and pending sign-ins.
- Fixed: Sign-ins without an account yet did nothing unless Windows' passing
  messages was on too: the bridge, its observers and publishing, and the
  footer's updates were all behind transientMessages. They now follow
  TransientBridgeWanted() (either option); the messages still reach the
  accounts' rows only with transientMessages.
- Fixed: EnsureStackedUserTextLayout called textGrid.UpdateLayout() and
  SynchronizeOwnedUserRowVisuals grid.UpdateLayout(), a forced layout pass up
  to three times per row at every repair, from inside LayoutUpdated. Nothing
  reads the sizes afterwards but the diagnostics log, so the pass now runs
  only with layout diagnostics on.
- Removed (473 lines out, 79 in): the non-layout row path that 0.8.21 left
  unreachable (session details modes and splitSessionSummary's state words,
  qualified-name forcing, ArrangeOwnedUserRowCore, ShowDetailLine,
  SessionDetailsMode and its globals); the alpha4b and older row-shape
  upgrades in EnsureStackedUserTextLayout and their cleanup branches; the
  experiments.rowReuse setting, which required no row layout and so could
  never run since 0.8.21 (its code stays, off).
- Seen, fine: the DataContext watchers (weak, detached on their thread,
  pruned); the bridge's mapping, mutex and events have the default DACL of
  LogonUI's SYSTEM token, and standard users can't create Global objects
  first, so only SYSTEM and administrators write to it; its strings are
  bounded and read under its mutex.
- Seen, left: the repair walk visits the whole tree (2500 elements) and asks
  each element's class name; the copied typography (Foreground and so on)
  doesn't follow later theme or state changes; the cleanup puts Windows'
  three text blocks back in name, status, account order, whatever their
  order was, and stops after 3000 elements.
- Checked: builds with -Wall -Wextra (the two older MONITORINFO warnings) and
  the editor's flags (none); xt23 31 passed; Windhawk's YAML parser reads
  the settings (139 engine defaults, no rowReuse).
- Untested: all of it on a real sign-in screen.

### 0.8.22

- The user found Status style still vague: Windows 11's LogonUI is Windows
  10's, styled anew. They asked for an audit of the rest of the user list
  code.
- From Windows' code (26200): credprovhost.dll has older Windows' words,
  "Signed in", "Signed in remotely from %s" and "Locked"
  (CLogonStatusHelper::GetLogonStatusString). s_CreatePropStoreFromAccount
  sets PKEY_Identity_LogonStatusString to "Signed in" or the remote text
  (s_GetLogonStatusString(false, PKEY_LOGON_ClientName)) for an account whose
  PKEY_LOGON_Status is 0 or 4; s_CreatePropStoreFromFullNameAndSid sets
  "Locked" under a flag. In Windows.UI.Logon, UserViewModel.LogonStatus is
  that string and IsLogonStatusVisible is "the string isn't empty". The mod's
  log on the user's PC: the locked account has IsLoggedIn 1, visible 1,
  "Locked". So both styles show the same words; Older Windows works them out
  from WTS, Windows 10 and 11 takes Windows' own. The option is now "Windows
  10 and 11" (value windows11 kept) and the description says so; the log
  names it "Windows 10 and 11 UserViewModel".
- The audit (notes in the session's user-list-audit.md): a refresh only
  makes sure the root has its LayoutUpdated registration; the rows are
  repaired inside LayoutUpdated, once for each repair generation that WTS
  events and others mark. Fixed:
  - A rendezvous request's completion wasn't tied to it: one that timed out
    could finish later and its signal be taken by the next request, which
    then stopped waiting and removed its hooks before running. Completion
    now carries the request's cookie (g_uiRendezvousDone).
  - A refresh that timed out was dropped; it is now tried again three
    times, 500 ms apart, and so is the first hot-attach.
  - After a session event the repair waited for the next layout pass, which
    a still sign-in screen may not have soon; the refresh now calls
    InvalidateArrange on the root.
  - Safety refresh's timer and a transient writer process ending ran the
    refresh without a new repair generation: they repaired nothing. Every
    regular refresh now marks one.
  - Seen, not changed: rows found by text, work done twice per row, the
    non-layout path unreachable since 0.8.21, the account's first session
    taken when it has two, the two styles differing in liveness with live
    updates off. The transient bridge, pending sessions, the reparenting and
    cleanup code weren't read closely.
- Checked: builds with -Wall -Wextra (the two older MONITORINFO warnings) and
  the editor's flags (none). The rendezvous and refresh changes have no
  off-screen test: they need LogonUI's XAML thread.
- Untested: all of it on a real sign-in screen.

### 0.8.21

- The user asked what Status style is and how Older Windows and Windows 11
  differ, and for these defaults in the user list: a signed-in account
  shows its display name over its status (Locked or another), one that
  isn't signed in its display name over PC\User; and for the lines to be
  reorderable, with dropdowns and Windhawk's list of items. They added that
  the user list code came from ChatGPT and might need a full rework.
- Status style, from the code: Older Windows (legacy-authui, the default)
  works the status out from the WTS sessions, at once with their events:
  Locked for the console session when it is locked, Signed in for any other
  account with a session. Windows 11 shows UserViewModel.LogonStatus where
  IsLogonStatusVisible is 1, for accounts whose IsLoggedIn is 1 (which can
  lag). Both show "Signed in remotely from <client>" for an RDP session
  (WTS). The setting's description now says so.
- The mod: userListExtras.lines, a list of {show, otherwise} items (a
  Windhawk object array: the form uses the first item as the template, and
  items can be added and removed but not moved), by default [name, none],
  [status, qualified]. LoadRowLayoutPlan reads up to 64 items, empty ones
  skipped, and BuildRowLayoutPlan makes the plan of the existing row engine:
  unknown values skipped, the display name never a second source and always
  a line (on top when missing), repeats skipped, 16 lines at most, a log line
  for each change. It lays out every row (g_customRowLayoutEnabled is always
  true). userListExtras.lineOrder, customText and customAccountTexts take
  the place of rowLayout.order, customText and customAccountTexts. Gone:
  rowLayout.enabled and the text rule (ParseRowLayoutPlan), qualifiedNames,
  sessionDetails and details.*; values of theirs left in Windhawk's storage
  are ignored. A line's text (its first source with one) is now chosen by
  RowLineText, which ApplyUnifiedUserRowLayout calls; the rest of the user
  list code is as it was.
- With the rows laid out by a plan, Windows' passing messages
  (transientMessages, off by default) skip their fast path and come with
  the full row refresh, as they did with Row layout on.
- Checked: xt23 (new) 31 passed: the defaults show Alex over Locked, Signed
  in or the remote PC, and over PC\Alex when not signed in; the list's edge
  cases, 16 lines, the order and the session details needed; and the
  settings' defaults match the test's list. Windhawk's own YAML parser (the
  js-yaml its UI bundles) reads the settings: engine defaults
  lines[0] name/none and lines[1] status/qualified, 16 choices in each
  dropdown. Builds: -Wall -Wextra gives only the two older MONITORINFO
  warnings; the editor's flags none (ParseSessionDetailsMode, unused now,
  removed).
- Untested: the rows on a real lock screen. Row layout was off by default
  until now, so this path of the user list code saw little use.

### 0.8.20

- The user had rewound the chat to just after 0.8.12; that put the working
  files back to 0.8.12's text at 21:17:53 (the findings tracker and the
  hand-over memory too), while git kept 0.8.13 to 0.8.19. They asked:
  "revert to 0.8.11, but for 'locked by hand', make it always apply so the
  mod doesn't discriminate at all", then that the soft lock work should move
  to a separate mod (the Winlogon Tweaks session, started before the
  rewind), and "Force revert". The three files were put back to HEAD
  (0.8.19, 0.8.11's code); nothing in them was new.
- The mod: When you lock the PC (lockScreen.inactive.byHand) is gone. With
  When the PC is inactive on, every lock screen that comes up on the PC's
  own screen while it is on gets the hold, soft or not, however it came:
  inactivity, a lock by hand, a screen saver's lock, Dynamic lock, a lock
  long after the last input. The lock app's slideshow, which the hold
  stands in for, doesn't ask either. Gone with the guesswork:
  CameOfInactivity (an idle time from the display's timeout less 7 s to
  plus 10 s), the 10 s by-hand window, WindowsSkipsLock (the screen saver
  and NoLockScreenSlideshow rules, used only to tell the kinds apart) and
  the read of the display's timeout. The log names a hold "locked" or "not
  locked yet". A byHand still in Windhawk's storage does nothing.
- The 0.8.11 comment and readme said winlogon locks where there is no
  sign-in delay; 0.8.13's reading of the code (no DelayLockInterval gives
  -1 and nothing happens; 0 locks) is carried over to both, without 0.8.13's
  feature.
- Checked: xt22 57 passed, rewritten for this code (0.8.12's soft lock test
  is kept as xt22-0.8.12-softlock.cpp for the new mod): every kind of lock
  held without an idle time asked, including a lock 400 s after the last
  input and a soft lock 30 s after use, which 0.8.11 left alone; the
  turn-off timing, display off, sleep, session switch and the WNF callback
  as before. The thread's part now runs only while the screen is on and no
  lock screen is up (its display request is real). Builds: -Wall -Wextra
  gives only two missing-field-initializers warnings of older MONITORINFO
  code, which the editor's flags turn off; the editor's flags give none.
- Untested: a real lock screen with 0.8.20 (the user confirmed 0.8.11's
  hold).

### 0.8.19

- The user decided to go back: "do 0.8.11 but don't discriminate the 'Turn
  off the screen after' between inactive and by-hand locks", and to move
  the whole soft lock to a separate mod (working name Winlogon Tweaks; an
  existing Windhawk mod, something like "Sleep & Logon Fade Restorer", is
  related). They had found that the lock app's slideshow already gives the
  dim lock screen they want.
- The mod file is 0.8.11's (29c468e) again, as 0.8.19: When the PC is
  inactive, When you lock the PC, Turn off the screen after (the same hold
  for both kinds of lock, as in 0.8.11), soft lock screens through
  LogonUI's notice, letting go on display off and sleep, explorer's log
  lines. Gone with 0.8.12 to 0.8.18: the soft lock hotkey, the inactive
  PC's Require sign-in after, the 3 s lead, the dimmed-screen rules and
  option. Their code and research stay in git (e22a6c5, 6f8e498, f8a6ed9,
  c99d6ce, 2d860cf, 3cc95ed, 02c8bf4) and in the entries below.
- Note: 0.8.10's slideshow check (SlideshowPlays) never depended on Turn
  off the screen after; 0.8.11 only made soft locks count as the lock
  app's. An earlier answer to the user said otherwise and was corrected.
- 0.8.18 (02c8bf4) came from a chat branch the user rewound; the working
  file had been put back to 0.8.17's text 29 s after that commit.
- Checked: builds with -Wall -Wextra and the editor's flags. xt22 isn't
  rerun: it was rewritten for 0.8.12 to 0.8.17's code; 0.8.11's own run
  passed 75 and the user confirmed 0.8.11 on their PC.

### 0.8.18

- The user tried 0.8.17's option: the screen turns up and doesn't dim
  again. They and their tester had mixed up the versions: the screen
  staying dim past the display timeout was 0.8.15/0.8.16 (no display
  request; it stays dim until the console lock timeout, 90 s on the user's
  PC, then goes off), not 0.8.13.
- The option keeps its key (lockScreen.inactive.keepDimmedOn) and now says
  what it does: Turn a dimmed screen up and keep it on (at once, until Turn
  off the screen after), for those who want the screen bright. No code
  change.
- Checked: xt22 182 passed; builds with -Wall -Wextra and the editor's
  flags.

### 0.8.17

- The user's tester found that the earlier versions (display request at
  once, 0.8.13) kept the dimmed lock screen on past the timeout, as games
  do: it turns up, Windows dims it again before its timeout, and the held
  request keeps it from going off. The user asked for that as an option.
- The mod: lockScreen.inactive.keepDimmedOn (off by default): the hold
  asks for the display even when it is dimmed, at once, as 0.8.13 did; off,
  0.8.16's behaviour (a dimmed screen keeps Windows' own time).
- Checked: xt22 182 passed: the setting, a dimmed inactivity lock asking
  for the display with the option. Builds with -Wall -Wextra and the
  editor's flags.
- Untested: the option on a real lock screen with 0.8.17 (the tester saw
  the behaviour with 0.8.13).

### 0.8.16

- The user tested 0.8.15: the dimming works as they wanted (dims at about
  75 s, the lock screen at about 85-90 s still dimmed, which stays dimmed
  for the 90 s of their console lock timeout), "literally the same" as
  Windows' slideshow when it may not play on battery.
- 0.8.15 had also stopped keeping the screen on after a lock by hand (When
  you lock the PC, Turn off the screen after). The hold now asks for the
  display only while it isn't dimmed (GUID_CONSOLE_DISPLAY_STATE 2): a lock
  by hand or the hotkey's soft lock stays on as in 0.8.11, and an inactive
  PC's dimmed lock screen keeps Windows' own time.
- Checked: xt22 179 passed (in use): a dimmed inactivity lock asks for no
  display, a lock by hand with the display on asks for it, both let go.
  Builds with -Wall -Wextra and the editor's flags.
- Untested: the lock by hand on a real lock screen with 0.8.16.

### 0.8.15

- The user tested 0.8.14: the lock screen turned up after 3 s. They only
  want the screen to stay dim and asked to remove the brightening outright
  and see what Windows does.
- From the code (ntoskrnl, 26200): SetThreadExecutionState with
  ES_CONTINUOUS only applies the thread's legacy power request
  (PopApplyLegacyPowerRequestFlags); without it, ES_DISPLAY_REQUIRED calls
  PopNotifyConsoleUserPresent. A display request that begins reaches
  PopPowerRequestCallbackDisplayRequired and TtmNotifySessionDisplayRequiredChange,
  which on the session's 0 to 1 publishes WNF_PO_DISPLAY_REQUEST_ACTIVE and
  PoSessionEngagementUpdate: what turned the dimmed screen up. win32k sends
  its inactivity message while a display request is held only with
  SystemParametersInfo 0x1027 (SPI_SETBLOCKSENDINPUTRESETS, session +0x4A80).
- The mod: the hold makes no display request any more: it keeps the PC
  awake (ES_CONTINUOUS | ES_SYSTEM_REQUIRED) and turns the display off after
  the chosen time as before; 0.8.14's 3 s lead is gone.
- Checked: xt22 177 passed (in use): system required while held, no display
  request, powercfg /requests lists the test under SYSTEM only. Builds with
  -Wall -Wextra and the editor's flags.
- Untested: what Windows does with the lock screen without the request (it
  may turn the screen off after its timeouts; the user tests it).

### 0.8.14

- The user corrected 0.8.13's note that a held display can't stay dimmed:
  with the slideshow and "show the lock screen when inactive" the lock
  screen comes up still dimmed, and the screen turns up only about 3 s later,
  as the first slide shows (with the slideshow disallowed on battery, a
  static lock screen just stays dimmed). Some apps (Honkai: Star Rail,
  Moonlight) keep the screen on but let it dim.
- From the code (LockScreenContent.dll, 26200): the slideshow asks for the
  display only as it starts: CSlideshowManager::InitializeAsync calls
  SetThreadExecutionState(ES_CONTINUOUS | ES_DISPLAY_REQUIRED |
  ES_SYSTEM_REQUIRED) as it begins loading (keeping the old state at +0x164),
  and StartSlideshow, once the first picture is up, calls
  _PreventDisplayFromPoweringOff, which asks again and starts the
  SlideshowDuration timer. Windows documents the request as resetting the
  display idle timer, which turns a dimmed display up; a request held from
  before (as those apps make it while the screen is bright) leaves the
  dimming alone and only keeps the screen from turning off.
- The mod: the hold (StartHold) now asks 3 s after the lock screen came
  (kHoldLead, a timer; win32k keeps the display on for 10 s after its
  inactivity message), and counts its time from then, so a dimmed screen
  stays dim at first, as before the slideshow's first picture. Stand-ins
  for SetThreadExecutionState and the WNF subscription, for the test.
- Test fix: an xt22 run while the user was away at a lock screen (about
  18:43) moved the mouse by nothing and held the display for some seconds,
  which lit their screen up; the thread also saw the real lock screen
  notice and refused its own checks (11 failures). xt22 now asks for the
  display and moves the mouse only while the PC is in use (no lock screen
  up, input within a minute), records the hold's requests otherwise, and
  gives the thread no real subscription.
- Checked: xt22 179 passed (in use; Shift+Win+L skipped: the user's copy
  holds it): no display request at once, the request after the lead (0.3 s
  in the test), the turn-off counted from it (3.14 s for 0.3 + 1.5 s used
  0.2 s before its end + 1.3 s), everything of 0.8.13. Builds with -Wall
  -Wextra and the editor's flags.
- Untested: a real dimmed lock screen staying dim for 3 s.

### 0.8.13

- The user tested 0.8.12's hotkey: "It works!" (with Windows Hello set up,
  so the mod's DelayLockInterval write held there too). They asked for the
  same with When the PC is inactive, whose lock screen follows Windows'
  delay (every time with Windows Hello), as an option defaulting to
  Windows' setting; for Never and Every time among the choices, as in
  Settings ("maximum possible" if Never can't be done); why the screen
  brightens from the dim when the inactivity lock screen comes; and for an
  explanation of how it all works. They also found that Windows' own
  "Require sign-in: Never" shows no soft lock at all.
- From the code (26200): winlogon registers GUID_LOCK_CONSOLE_ON_WAKE
  (CONSOLELOCK) in WinMain on every PC (PowerSettingRegisterNotification;
  PowerSettingLockConsoleOnWakeCallback sets g_fLockConsoleOnWake). With it
  on, WMsgDisplayOffHandler sends signal 0x22 whatever its argument, so
  win32k's inactivity message and a display off go the same way:
  WLGeneric_DelayLock_Execute, WlLockGetDelayLockInterval: -1 (no
  DelayLockInterval, as without Modern Standby) does nothing (signal 0, no
  lock), 0 locks, otherwise a soft lock; values under 60 become 0 and over
  900 become 900 (cmova 0x384), so there is no Never. A second 0x22 during a
  soft lock reads the value again but doesn't restart the timer
  (g_fIgnoreLockEvent+3). So Windows' slideshow option does nothing on a PC
  without Modern Standby while "Require sign-in" is on; with Never (signal
  0x24) the inactivity message shows the lock screen for 5 s, then locks
  (0.8.11). Settings' Never is CONSOLELOCK 0: a display off then does
  nothing at all, as the user saw. The 0.8.11 comment ("without one, it
  locks") was wrong for a missing value; the readme said the same and is
  corrected.
- The dimming: win32k's 10 s after its message only keep the display from
  turning off (DoPowerStateAndMonitor's +0xBE0 window, no display request);
  the hold's SetThreadExecutionState(ES_DISPLAY_REQUIRED) turns a dimmed
  display up, as LockScreenContent's slideshow does with the same call. Left
  as it is: a display can't be held on and stay dimmed.
- The mod: lockScreen.inactive.signInAfter (windows by default, everyTime,
  1m, 3m, 5m, 15m). A timer at the display's timeout less 8 s since the last
  input (win32k's 5 s plus 3 s) sets DelayLockInterval (SetDelay, the
  hotkey's storage and restore), then watches every second: input (an idle
  time below the one at the write) or no lock screen by the timeout plus
  10 s puts it back, and nothing more until the next input; LogonUI's notice
  keeps it until the lock screen goes, without turning the display on; seen
  less than 0.5 s before win32k's message, left alone. Not with "Require
  sign-in" Never, on a domain member without AllowDomainDelayLock (a delay)
  or with a screen saver set. The 10 s check, the display coming on, unlock
  and the lock screen going reschedule; the hotkey meanwhile ends it and
  starts its own. lockScreen.softLock.signInAfter everyTime is
  LockWorkStation. 15 minutes is labelled the longest Windows allows.
- Checked: xt22 177 passed (Shift+Win+L skipped: the user's running copy
  holds it as its hotkey; Windows' flag through the stand-in): the
  settings, Every time on the hotkey (a stand-in for LockWorkStation, never
  a real lock), and the inactive PC's delay with the timers sent by the
  test: written at 52.5 s of a 60 s timeout, kept while the lock screen
  shows, back when it's swiped away, when the PC is used first, when no lock
  screen comes and nothing again until input, too late, Every time with a
  real lock, Never, the domain rule, a screen saver, Windows' setting, a
  lock screen already up, the hotkey meanwhile, stopped meanwhile; Windows'
  own DelayLockInterval untouched. Builds with -Wall -Wextra and the
  editor's flags.
- Untested: a real inactivity lock with a delay of the mod's; a PC without
  Modern Standby.

### 0.8.12

- The user tested 0.8.11 on their laptop: "it still works". They asked
  for a hotkey that brings up the soft lock screen where Windows never shows
  one (Windows Hello, PCs without Modern Standby).
- How Windows starts a soft lock, from the code (26200): winlogon takes its
  messages from the kernel (WMsgK, WmsgkRpcSecurityCallback: RPC call
  attributes, KernelModeCaller only) and SYSTEM (WMsg,
  WmsgRpcSecurityCallback: IsRpcCallerLocalSystem), so explorer.exe can't
  ask for one. Two things start it: the inactivity message (0x400 with 3,
  win32k, see 0.8.10) and the console's display turning off:
  win32kbase!UpdateDisplayState sends winlogon 0x105 (0x104 when on) for
  every display off except reasons 0x11 (grace period) and 0x16 (near
  proximity), with no Modern Standby check; WMsgPSPHandler's case 0x105
  calls WMsgDisplayOffHandler(0) unless ShouldDisconnectOnSleep; with
  g_fLockConsoleOnWake that is signal 0x22, WLGeneric_DelayLock_Execute,
  WlLockGetDelayLockInterval. The interval: WlLockGetDelayLockSettings
  reads DelayLockInterval (REG_DWORD) under the user's Control Panel\Desktop
  (.DEFAULT without a user), missing = -1; AllowDomainDelayLock under
  HKLM\Software\Policies\Microsoft\Windows\System (default 1 off a domain,
  0 on one) 0 gives 0; -1 does nothing at all (no lock, no lock screen), 0
  locks (signal 0xC), otherwise clamped to 60..900 s, capped by a secure
  screen saver's or EAS's time, and the lock screen shows without a lock
  for that long (ToSetIRTimeout). No Windows Hello or Modern Standby check
  there. Settings offers the delay on Modern Standby PCs only; enrolling
  Windows Hello on one writes DelayLockInterval 0
  (WinBioDataModel!OOBEBioEnrollment::SuppressDelayLock, only when
  GetPwrCapabilities says AoAc). So a display turned off with a delay set
  gives the soft lock on any PC.
- The mod (InactiveLock block, lockScreen.softLock.hotkey, empty by
  default, and signInAfter 1m/3m/5m/15m): RegisterHotKey on the thread's
  window (MOD_NOREPEAT); the thread runs for the hotkey alone too. On the
  hotkey, unless a lock screen is up, the session is locked, the display is
  off, the session isn't the console's, "Require sign-in" is off
  (GUID_LOCK_CONSOLE_ON_WAKE through RegisterPowerSettingNotification, which
  sends the current source's value at once) or the domain rule forbids a
  delay (NetGetJoinInformation, as winlogon's rule): DelayLockInterval set to
  the chosen time (the mod's storage keeps the old value, 1 = none, 2 =
  one, under names with the user's SID since the storage is the machine's;
  put back only while the written value is still there), SC_MONITORPOWER 2,
  then wait up to 5 s for WNF_SHEL_LOCKSCREEN_ACTIVE; at 1 the display is
  turned on (SetThreadExecutionState(ES_DISPLAY_REQUIRED) and a zero mouse
  move, which counts as input) and, with When you lock the PC, held as
  after a lock by hand once it is on; the value stays until the lock screen
  goes (WNF 0, a real lock, unlock, logoff, disconnect), with a timer of the
  delay plus 60 s, and goes back at the thread's end and, if explorer.exe
  ended meanwhile, at the next start. No lock screen within 5 s, or a lock at
  once: display on, value back.
- Ctrl+Win+L, the first example, is taken on the user's PC (so is
  Ctrl+Shift+Win+L); Shift+Win+L is free there and is the example now.
- Checked: xt22 141 passed: the parser, the settings, the stored value in a
  key of the test's own (none, 900, unchanged, changed by someone else
  since, storage refusing), the user's SID, the domain rule here, Require
  sign-in arriving on registration as the plan has it, a zero mouse move
  restarting the idle time, the thread with Ctrl+Alt+Shift+F24 (held by it,
  let go at the end), a value left over put back at the start, the soft lock
  shown, swiped away, ending in a real lock, not shown, a lock at once,
  refused while not possible, stopped while waiting; Windows' own
  DelayLockInterval untouched. Builds with -Wall -Wextra and the editor's
  flags.
- Untested: a real soft lock from the hotkey (the display turning off and
  on, the lock app's lock screen); a PC without Modern Standby.

### 0.8.11

- The user tested 0.8.10 on their Modern Standby laptop with the
  fingerprint removed (Windows Hello forces "Require sign-in" to every
  time) and a sign-in delay: it works; the live wallpaper doesn't show on
  that lock screen, which is the lock app's (expected until LockApp
  injection, Discord D2/D4). The readme now lists 0.8.10's lock screen for
  an inactive PC as confirmed. They asked whether the "soft" lock screen is
  covered and for the hold after locking by hand as an option.
- The soft lock, from the code (26100): winlogon's WMsgDisplayOffHandler
  sends the inactivity message (0x400 with 3) to signal 0x22 when
  g_fLockConsoleOnWake ("Require sign-in" on), else 0x24.
  WLGeneric_DelayLock_Execute: for 0x22, WlLockGetDelayLockInterval (EAS,
  screen saver SPIs, the user's DelayLockInterval, 60..900 s, -1 never; 0
  unless allowed for domain members): 0 locks at once (signal 0xC); more
  sets an IR timeout and shows the lock screen without locking
  (WluiDelayLocked -> LogonUI, LockWindowStation, WluiWaitForLockScreenDismiss,
  UnlockWindowStation when swiped away). For 0x24 with 1 it shows it for 5 s
  (ToSetTimeout 5000), then locks. No WTS notification in that path.
  LogonController.dll (LogonUI): CLogonController::_Lock and _DelayLock call
  _SetLockScreenActive(1), whose scope exits set 0; it publishes
  WNF_SHEL_LOCKSCREEN_ACTIVE (0x0D83063EA3BC5835, a DWORD, session scope;
  twinui, LockController, NotificationController and others read it) and
  sets SPI 0xAB. LockController.dll runs in explorer.exe and publishes
  WNF_SHEL_LOCKAPPHOST_ACTIVE from LockScreenDirector::CreateController /
  DestroyController. LogonController has the WNF name in 1511, 1809, 22H2,
  23H2, 25H2 and 26100. ntdll's RtlUnsubscribeWnfStateChangeNotification
  waits for a callback running on another thread
  (RtlUnsubscribeWnfNotificationWaitForCompletion).
- The mod: subscribes to WNF_SHEL_LOCKSCREEN_ACTIVE (from the current
  change stamp, as wil does); the callback posts to the thread's window. A
  lock screen (WTS_SESSION_LOCK or the notice's 1) gets the hold when it came
  of inactivity (as before) or, with the new lockScreen.inactive.byHand
  ("When you lock the PC"), within 10 s of the last input (not a screen
  saver's or Dynamic lock's). A soft lock counts as the lock app's for the
  slideshow check. One hold per lock screen. It lets go on the notice's 0,
  unlock, logoff, console disconnect, remote connect, the display state
  (GUID_CONSOLE_DISPLAY_STATE via RegisterPowerSettingNotification) going
  to 0 and PBT_APMSUSPEND (RegisterSuspendResumeNotification), and starts
  nothing while the display is off, so an unattended wake goes back to
  sleep. Windows' lock flag is touched only with When the PC is inactive.
  The group is now "Lock screen instead of a dark screen" (keys unchanged).
- explorer.exe now reads the diagnostics settings, so its lines reach
  Windhawk's log; the default log file on the Public desktop isn't writable
  for the user (INTERACTIVE has RX), so the file gets them only elsewhere.
- Test fix: xt22 uses names of its own (window class, mutex), because a
  running copy of the mod in explorer.exe had the real ones: the first run
  sent its messages to the user's 0.8.10 window (harmless there: 0.8.10 used
  the real idle time, so nothing was held) and turned the user's flag off
  twice for a moment (their copy turned it on again within 10 s). It now
  leaves Windows' flag alone while a copy runs.
- Checked: xt22 75 passed (with a stand-in flag; the user's copy was
  running), including a message-only window getting the display state on
  registration and a real subscription. Builds with -Wall -Wextra and the
  editor's flags.
- Untested: a real lock with 0.8.11; a soft lock with 0.8.11.

### 0.8.10

- Discord's D14: Windows' "When my PC is inactive, show the lock screen
  instead of turning off the screen" with every lock screen, not only the
  slideshow (lockScreen.inactive.show, off by default, and
  lockScreen.inactive.turnOffAfter: windows = SlideshowDuration, never, 30m,
  1h, 3h). An extra: in "Sign-in and lock screen extras (not Windows
  behaviour)".
- How Windows does it (26100.5074, from the code; the same names are in
  8.1's SettingsHandlers.dll, win32k.sys and winlogon.exe, and in 1511's,
  1809's, 22H2's, 23H2's and 25H2's SettingsHandlers_nt.dll, win32kbase.sys
  and winlogon.exe, all with SystemParametersInfo 0xA9 calls in Settings):
  - Settings: CSlideshowAutoLock::SetValue stores SlideshowAutoLock under
    HKCU\...\Lock Screen (CRegBoolSetting) and calls SystemParametersInfo
    0xA9 (uiParam on/off, SPIF_UPDATEINIFILE), on only if
    CSlideshowSingleton::IsSlideshowEnabled.
    LockScreenChooseBackgroundType::EnableLockScreenSlideshow(true) turns it
    on when SlideshowAutoLock is on or missing; (false) and
    EnableLockScreenRotatingImages (Spotlight) turn it off, writing
    SlideshowEnabled before or after. No WM_SETTINGCHANGE.
  - win32kfull: the 0xA9 case of xxxSystemParametersInfoWorker sets the
    session's flag (+0x10230) and with SPIF_UPDATEINIFILE writes
    LockScreenAutoLockActive (resource string 0xCD of win32kbase) to
    HKCU\Control Panel\Desktop as text; 0xA8 reads it.
    DoPowerStateAndMonitor: with the flag, once the time since the last
    input reaches the display timeout (+0xA78) less 5000 ms, and no display
    request is held (PowerIsDisplayRequired, unless +0x4A80), it posts
    winlogon 0x400 with 3 (PostWinlogonMessage) and then keeps the display
    on for 10 s (the +0xBE0 window).
  - winlogon: WMsgKMessageHandler, 0x400 with 3 on the console's session:
    IsLockScreenSlideshowAutoLockDisabled (NoLockScreenSlideshow = 1 under
    HKLM\Software\Policies\Microsoft\Windows\Personalization; else the
    policy ScreenSaveActive "0" says no; else SCRNSAVE.EXE in HKCU's policy
    Control Panel\Desktop or Control Panel\Desktop says yes), then
    WMsgDisplayOffHandler(1): signal 0x24, WLGeneric_DelayLock_
    DisplayOffHandler_Enter, SetSessionLocked, lock now with DelayLockInterval
    0.
  - LockScreenContent.dll, CSlideshowManager: InitializeAsync and
    StartSlideshow -> _PreventDisplayFromPoweringOff: SetThreadExecutionState
    (ES_CONTINUOUS | ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED); Setup reads
    SlideshowDuration (ms) into the timer; at its WM_TIMER 1 it restores the
    execution state and posts WM_SYSCOMMAND SC_MONITORPOWER 2 to its
    message-only window. Settings' choices (_sc_rgridpDURATIONS): 1800000,
    3600000, 10800000 and 0, the default (Don't turn off).
  - win32kfull!xxxSysCommand: SC_MONITORPOWER 2 queues a monitor-off power
    request (QueuePowerRequest), with no check of the input desktop.
- The mod, in explorer.exe (one per session by the mutex
  Local\LogonUITweaks.InactiveLock): 0xA9 on without SPIF_UPDATEINIFILE
  (Windows' stored value untouched, put back on stop); reads 0xA8 every 10 s
  and turns it on again (Settings turns it off at every background choice;
  rewriting a registry value with the same data notifies no watch, checked
  on 26100 for both keys). WTS_SESSION_LOCK on a message-only window: a lock
  that came GetLastInputInfo idle >= the display timeout
  (CallNtPowerInformation SystemPowerPolicyCurrent, VideoTimeout) less 7 s
  and <= the timeout plus 10 s, without the lock app's slideshow
  (SlideshowEnabled and not lockScreen.useLogonUi) and without winlogon's
  screen saver exceptions, gets the slideshow's execution state and timer;
  input meanwhile restarts the time from that input; unlock, logoff,
  console disconnect or remote connect let go.
- Checked: xt22 (new, off screen): 57 passed with Windows' real flag (on
  for about 6 s while the last input was far from the 90 s display timeout;
  the stored value never changed), the lock and unlock from messages to the
  mod's window with stand-ins for the idle time, the timeout and the
  monitor turning off; powercfg /requests listed the test under DISPLAY and
  SYSTEM only while held; the turn-off came at 2.83 s for a 1.5 s hold used
  200 ms before its end. Builds with -Wall -Wextra and the editor's flags.
- Untested: a real inactivity lock (the PC wasn't locked).
- Also: the user confirmed 0.8.9's Windows 11 style on the real lock
  screen; the readme says so.

### 0.8.9

- Discord's D15: Windows 11's OSD in LogonUI, as a choice named by version
  (keyDisplay.style: windows81, "Windows 8.1 and 10", the default, or
  windows11). On 11 the OSD is the "HardwareConfirmator": twinui's
  CAudioFlyoutController (RegisterConfirmatorHost) shows
  Windows.Internal.HardwareConfirmator.dll's ConfirmatorHostControl on the
  desktop only; its markup is the 79th XBF in SystemResources\
  Windows.UI.PCShell\Windows.UI.PCShell.pri.
- Measures from that markup: ConfirmatorMainGrid MinWidth 129, MinHeight 48,
  MaxWidth 280, OverlayCornerRadius 8, a 1-pixel SurfaceStrokeColorFlyout
  border (2 in high contrast), AcrylicInAppFillColorDefault, ThemeShadow at
  Translation z 32, ConfirmatorShadowPadding 20,0,20,0. Volume: padding
  5,3,0,3, a 32 x 32 VolumeButtonStyle button (corner 4, subtle fills) with
  the 16-pixel AnimatedIcon (margin 0,0,0,1), a 110-pixel CustomThumbSlider
  (a 4-pixel track, radius 2, the thumb collapsed), the level in
  BodyTextBlockStyle at MinWidth 40. Brightness: padding 15,3,15,3, the icon
  with margin 0,0,14,0, the slider. Text panels: padding 15,13,15,13, a
  16-pixel glyph, up to 2 lines.
- Behaviour from the code: HardwareConfirmatorHost::GetPositionRect puts it
  in the middle, 13 pixels above the work area's bottom (60 when host+0xEC
  is set; feature 48103152 reads HKCU ...\SystemSettings\...\PositionIndex,
  2 TopLeft, 3 TopCenter). ConfirmatorHostControl::AnimateConfirmator drives
  the panel's Offset.Y: show from the canvas height to 0 in 333 ms with
  cubic-bezier(0,0,0,1), hide in 167 ms with (1,0,1,1), 1 ms without
  animations; no fade. CAudioFlyoutController::StartTimer hides it after
  _ComputeNotificationDuration (the message duration, at least 5 s, minus
  3 s; 2 s by default), the same formula as authui's.
  VolumeConfirmatorViewModel: UpdateLottieVolumeIconState steps at muted,
  0, below 33, below 66, the rest; VolumeIconButtonClicked toggles the mute;
  put_Volume mutes at 0 and unmutes above it. Glyphs found in the DLL: E709
  airplane, E722 camera, E678 camera off (rendered to check).
- The mod draws it in its own layered window with Direct2D (premultiplied):
  the acrylic as its fallback colour #2C2C2C, a soft shadow of 10 rounded
  layers, Segoe Fluent Icons (Segoe MDL2 Assets on 10) still glyphs for the
  Lottie icons, Segoe UI Variable Text (Segoe UI on 10), the accent's
  SystemAccentLight2 for the level, dark as LogonUI. No rotation lock panel
  and no media controls (Windows 11 has neither there); media keys still
  go to the app.
- Checked: xt21 (new, off screen, the real window procedure): sizes 194 and
  172 (+40 x 61) pixels, the place, the slide in (7.7 of 61 pixels left
  after 110 ms) and out (gone after 250 ms with 15 ms timers), the mute
  button, the slider muting at 0 and unmuting while the drag goes on, right
  to left, the text panels, nothing for rotation, 8.1's display unchanged;
  31 passed, frames looked at. xt5 131 passed; 1 failed only because
  another app's media session was current (the broker's stand-in refused to
  press its button). Builds with -Wall -Wextra and the editor's flags.
- Untested: a real LogonUI.

### 0.8.8

- The user (Dec 6, screenshot of the password screen mid-switch): choosing
  another user no longer goes black (0.8.6), but the static picture fades
  in for a few seconds; and Discord's D9d, the static picture for a moment
  as LogonUI starts, is still there. They asked for the static picture not
  to be loaded at all.
- Cause, reproduced on screen (xt19, solid red/green pictures, BitBlt): the
  video is a child visual of LogonUX's Image, and XAML applies the
  element's opacity to its own content and to the child visual each on its
  own, not as one layer. During LockLogonImageChange (top picture 0 -> 0 at
  0.5 s -> 1 at 2 s) the screen is a*video + (1-a)*(a*picture + (1-a)*under),
  so the new picture shows with weight a(1-a): 25 % at mid-fade (51 of 204
  in the test), none at either end. The same during
  LockLogonImageFadeInOnStart. The layers' sizes were right all along
  (xt3's new three-switch block with LogonUX's own storyboards: 170 passed
  before the change too).
- Under the video both pictures now hold an empty image of the mod's (a
  1x1 WriteableBitmap, transparent): set from the Source property-changed
  callbacks, synchronously, as Windows sets a picture (the callback's own
  set finds the empty image). Windows' last picture is kept and put back
  when the video stops; the swap gets null. Black modes empty from the
  start, "Windows' picture" once the video's frames come.
- LogonUX's picture comes from the "LogonUI Lock Screen Store"
  (CLSID {c3d48774-5f69-4580-b51b-5020c2b4aec2}, Windows.UI.Immersive.dll;
  IID {1a067db1-78b9-44fa-85d4-b591ea000431}), created by
  GetLockScreenImageStreamAsync's lambda on a pool thread: its first method
  (sid, width, height, flags 12, or 4 for a slideshow, riid IUnknown, out)
  returns the picture as a stream, which RequestCredentialEntryViewModel::
  UpdateLockLogonImage decodes into a BitmapImage at the screen's size. Every
  Windows.UI.Logon from 14393 to 28000 uses the same CLSID and IID (232
  images); 10240 and 10586 don't (34).
- With "Until it plays" black, the mod hooks that method (found in a store of
  its own, made on a thread from Wh_ModAfterInit; Windows.UI.Immersive.dll
  pinned) and answers with a 1x1 transparent PNG (SHCreateMemStream +
  CreateRandomAccessStreamOverStream, the stream interface itself for
  IUnknown, as the store's own answer is). The file (here 2.69 MB, 1920x1080)
  is neither read nor decoded. With "Black, then the picture", once the
  decoder failed or a page gave the video up, the store is passed through,
  and the page loads the picture itself (the store's original method with
  the last request's arguments, a BitmapImage at that decode size); also
  when the mod unloads.
- XAML draws no new frame when only a child visual is taken off (the screen
  kept the video's last frame; InvalidateArrange and
  Compositor.RequestCommitAsync didn't change that); the picture put back
  does, and LogonUX's pictures always get one back now.
- Checked: xt3 170 passed (new: three switches with LogonUX's own
  storyboards), xt19 (new, on screen) 21 passed, xt20 (new, block
  [picture-store], against this PC's store) 15 passed; builds with -Wall
  -Wextra and with the editor's flags without warnings.
- Untested: a real LogonUI.

### 0.8.7

- Found in the logs of 0.8.4's crash (not reported by the user): right
  after LogonUI loaded in an RDP session, its UI thread spent about 8 s in
  RebindDefaultPlaybackEndpoint on the session's "Remote Audio" endpoint
  (between the friendly name and the first reading: Activate,
  RegisterControlChangeNotify, the query; rdpendp in the dump), so LogonUI
  froze, and the user list's 1.2 s unload rendezvous timed out (0.8.4).
- The log's 229 binds: Speakers and headphones 0-55 ms; Remote Audio 27
  binds, 8038-8158 ms the first time in each LogonUI and 2-50 ms after it
  in the same process. A one-time cost per process.
- So the first activation (enumerator, default render endpoint,
  IAudioEndpointVolume, one read) runs once on a thread pool work item
  (MTA). Until it is done, RebindDefaultPlaybackEndpoint answers E_PENDING
  and the button is put on a waiting list; when it is done, each waiting
  button's binding is queued to its UI thread (QueueEndpointRebind), where
  the activation is now quick. Wh_ModBeforeUninit waits for the work item
  before the UI cleanup and its fence, so a binding it queued runs first;
  Wh_ModUninit too.
- xt18 (new, block [volume-warmup]): against this PC's endpoint (16 ms):
  the first button waits without holding the UI thread, waiting buttons
  are asked to bind from the pool, not one whose page went; afterwards
  buttons bind at once; the unload wait closes the work. 9 passed.
- Not yet run in a real LogonUI in an RDP session.
### 0.8.6

- The user's "Remaining" (Discord, Dec 5): choosing another user in the
  list, the live wallpaper went abruptly black and faded in again (with
  Picture fades = Instant a black flash stayed) (D9c); with Until it plays
  = Black, even with a wrong path, the static picture still showed for a
  split second as LogonUI started, then black (D9d).
- LogonUX (26100.5074, _LockLogonImageChanged, storyboard fields in markup
  order: +0x198 FadeInOnStart, +0x1A0 LockLogonImageChange, +0x1A8
  DisabledToImageEnabled, +0x1B0 EnabledToImageDisabled; +0x260
  LockLogonImage, +0x258 SwapLockLogonImage): a new picture, as when
  another user is chosen, begins LockLogonImageChange, which drops
  LockLogonImage to opacity 0 and fades it in from 0.5 s to 2 s while
  SwapLockLogonImage keeps the previous picture under it (its Source null
  at 2 s); the sources come from the view model's bindings. The video was
  only in LockLogonImage, and the swap picture was clipped away under the
  black choices (0.7.16), hence the black.
- Now the video has a layer in each picture, the same surface brush, so a
  new picture fades from the video into the video, as Windows does from a
  picture into the same picture; the swap picture is no longer clipped.
- Both layers cover the pictures' grid (the screen) while their picture
  has a Source, watched through a property-changed callback, so the black
  is there the moment LogonUX sets a picture, before it can open; and
  nothing without one (Windows' picture turned off, or the swap between
  fades). Before, the layer had the picture element's size: 0x0 until the
  centred, empty Image got its source, and a picture of another shape
  (UniformToFill, e.g. 4:3 on 16:9: 1280x960 at y=-120) zoomed the video.
  The layer sits at the element's layout offset (ActualOffset, 1903 on;
  TransformToVisual before), so the picture's own transforms still move it.
- xt3: 161 passed (new: LogonUX-like centred Images, empty at first;
  black over the screen as soon as a Source is set; the layer covers
  exactly the screen for a 4:3 picture; the swap layer only while it holds
  a picture; nothing after a Source is cleared or the video stopped).
- Not yet run in a real LogonUI. If the start-up flash remains, the
  picture is shown before the sign-in page's Loaded, where the mod
  attaches.
### 0.8.5

- The user's "Remaining" list (Discord, Dec 5 8:09 PM, edited 8:48 PM),
  with two of the mod's own Print Screen captures
  (LogonUI_2026-12-05_19-13-34/-54.png):
- D5c: the right-click menu opened near the middle of the screen, at about
  the click point divided by Custom scale's ratio. 0.8.2 had put the menu's
  position through FromPointer, the correction pointer events need; the
  position ContextRequested (and RightTapped, before 1607 and in the
  overlay) gives needs none: in 0.8.0, without it, the menu wasn't
  reported misplaced. Either way the position XAML gives is the right one
  to pass to ShowAt. The overlay's pointer events keep FromPointer (D5b).
- D5d: while dragging the battery, the drop line stood in the middle of
  the battery's own darkened place, over its icon: CaretOf put the line
  midway between the dragged button's neighbours. Right before or after
  its own place the button stays put (Drop does nothing), so there is no
  line now.
- xt16: 84 passed (new: a drag 16 DIP off its own place shows no line and
  dropping there applies nothing).
- Not yet run in a real LogonUI with Custom scale.
### 0.8.4

- The user: 0.8.3 crashed LogonUI when the mod was turned off while it ran
  (hot reload itself was fine). Two dumps (16:13 and 16:15) with the same
  stack: XAML raising LayoutUpdated on LogonUI's UI thread into a delegate
  whose vtable lies in the unloaded mod. The delegate's captures matched
  UserStatus's InitialLayoutRetryRegistration (the user list's retained
  LayoutUpdated bridge on the XAML root: weak root, rootIdentity at +0x18,
  active +0x20, callbacks +0x24, bootstrapComplete +0x28,
  observedRepairGeneration +0x2c).
- The log: both unloads came a few seconds after the mod loaded, while
  LogonUI's UI thread sat for about 8 s in RebindDefaultPlaybackEndpoint on
  the session's "Remote Audio" endpoint (an RDP session; rdpendp in the
  dump). UserStatus::BeforeUninit's own UI rendezvous gives up after 1.2 s
  ("cleanup rendezvous matched XAML windows=0"); the general hot-unload
  cleanup then waited for the thread (no limit for threads that own mod
  callbacks) but never detached UserStatus's callbacks, so the bridge, its
  other XAML callbacks and its TransientFastUiBridge window (UnregisterClass
  failed with 1412) outlived the DLL.
- Fix: HotCleanupOnUiThread also runs
  UserStatus::CleanupCurrentXamlWindowOnUiThread, and
  UserStatus::SnapshotCallbackThreads (the threads of its six callback
  registries and its bridge window) are required cleanup targets, waited
  for without a limit like the others.
- The readme's "still open" note about cleanup relying on a timeout is
  gone: no callback-owning thread is left to a timeout now.
- Not yet run in a real LogonUI. The 8 s UI freeze while the volume button
  binds a Remote Audio endpoint is a separate issue.
### 0.8.3

- The user (S1): some features only worked with symbols; read them from the
  code, by offsets or patterns, so they load faster and still fit every
  build. The six Windows.UI.Logon functions LogonSymbols looked up (the
  sign-in page's _OnTouchKeyboardChanged and _OnLoaded, the
  ShowKeyboardOnLogon feature check, IsGamingHandheldSku,
  CreateShellViewCoordinator, _IsAcrylicBackgroundOnLogonDisabled) came only
  from Windows' PDB, which Windhawk downloads on the first LogonUI after each
  Windows update, slowly, and not at all offline. Everything else already
  read code first (the buttons' hook, the classic clock and battery
  flyouts).
- Ground truth: the 266 x64 Windows.UI.Logon.dll images Winbindex lists
  (10240.16384 to 28000.3614), 265 with a PDB on Microsoft's symbol server;
  dbghelp gave each function's RVA (wbx\tools\truth.exe), and the readers
  ran against every image offline (s1harness, s1.ps1).
- Readers (LogonResolve), each exact on all 265, also where a version
  rightly lacks the function:
  - _OnLoaded looks up the touch keyboard provider by name
    (L"TouchKeyboardStatusProvider"; L"TouchKeyboardViewModel" in 1507 and
    1511) and leas exactly one function that saves xmm6-xmm9 in its
    prologue: _OnTouchKeyboardChanged, which comes from the same place. In
    the newest 26100 and 28000 builds a small function lies right before
    the handler, so the prologue check stops at the function's own end.
  - The feature check: WIL keeps the feature's ID, 58060627, as an
    immediate in GetCurrentFeatureEnabledState and ReportUsage; of the
    functions that call one of those, __private_IsEnabled is the one that
    also calls another (GetCachedFeatureEnabledState). 26100 builds keep no
    descriptor with the ID in their data, so a descriptor search found
    nothing there.
  - IsGamingHandheldSku calls RtlGetDeviceFamilyInfoEnum through its import
    and compares the device form with 46 (cmp dword [rip+x],2Eh; sete al).
  - The acrylic policy references L"DisableAcrylicBackgroundOnLogon", is
    under 0x200 bytes and calls only RegGetValueW; 26H1 wraps it in a
    telemetry activity named after it. Windows 11 21H2 reads the value
    inside LogonBackgroundBrush::get and has no such function.
- CreateShellViewCoordinator is no longer needed: all 33 images with the
  handheld keyboard (26100.5074 to 28000.3614) make the coordinator the same
  way (factory {bb8446e1-05d0-5510-80dd-96e9ebd9e006}, its first method,
  view 28), so the mod does the same (TouchKeyboard::KeyboardView), and only
  where Windows.UI.Logon has the handheld keyboard.
- Symbols only stand in: LogonSymbols::Expected says which functions a file
  version has (the page and its handler always; the acrylic policy from
  18362.207 on except 22000; the handheld checks from 26100.5074 on), which
  matches all 265; a reader that finds nothing in a version that should
  have the function sends just that one to the symbols. The version comes
  from the image's own version resource (right for all 266). Kept in the
  mod's storage as before: logonSymbols6 with five values (logonSymbols5 is
  deleted).
- Time, warm: 15-26 ms on average, under 100 ms for the largest images; 32
  ms for this PC's 26100.5074, once per Windows update.
- xt8 cuts from the last opening of CustomScale (0.8.2's forward
  declaration had broken its cut) and leaves the page's XAML code to xt12;
  it reads this PC's Windows.UI.Logon from its code with no symbol search,
  takes the result back from storage, asks the symbols only for what's
  missing, and makes the keyboard's coordinator through its factory without
  showing it: 0 failed.
- Not yet run in a real LogonUI: the hooks go to the same functions as
  before, only found differently; the touch keyboard's own coordinator on
  the lock screen.
### 0.8.2

- The user, on 0.7.16 and 0.8.0: the live wallpaper's loop still had a gap,
  and LogonUI lagged after prolonged use, on the password screen (with the
  acrylic layer), without much CPU or GPU use; a full dump of that LogonUI
  (37 minutes up) came with it.
- The dump: the busiest threads spent their time in the kernel (52.7 s and
  25.9 s of 37 min); one was in mfsvr's
  PresentedContentPresentationHandler::ProcessPresentationStatistics ->
  DCompositionGetStatistics, two more (CSimpleVRStreamSink::PresentFrame,
  PresentFrameInternal) waited on its lock. MediaPlayer.GetSurface's
  renderer times each frame through DirectComposition's presented content
  and reads its statistics back; a stall there is a lag without load.
  Committed memory ~774 MB, no sign of a leak (a 15 min soak of 0.7.16's
  path: memory, handles and threads flat) - but that soak showed the
  position gaining ~0.15 s per loop: the end of each loop skipped.
- MediaPlayer's frame server instead (the caller copies each frame,
  CopyFrameToVideoSurface, 4-11 ms a copy) didn't loop cleanly whatever was
  tried (tt\looptest2-6): copying in VideoFrameAvailable, 70-150 ms and 2-4
  frames lost at every wrap; on a worker thread, all 60 frames a second but
  still 65-100 ms at the wrap; two prefetched items, 50-100 ms; two players
  taking turns, one frame at 60 fps but ~0.1 s lost at 30 fps (the player
  drops frames for its own start latency). (The first soak's "30 frames a
  second" was the user's file: 30 fps, as they pointed out; their 60 fps
  test file, 2878x1644, is C:\Users\Public\Videos\dwraeklntryhtjndkrmlsge.mp4.)
- So the mod decodes the file itself: Media Foundation's Source Reader
  (MFCreateSourceReaderFromURL with MF_SOURCE_READER_D3D_MANAGER on the mod's
  device, hardware transforms, advanced video processing to ARGB32; the
  display aperture crops the decoder's padding), a ring of 4-8 textures
  (96 MB worth) decoded ahead on a thread of the mod's, and a second thread
  that shows each frame at its time (a high-resolution waitable timer) in
  every page's CompositionDrawingSurface (AlphaMode Ignore where allowed).
  At the end of the file the reader seeks to 0 while frames are queued, and
  the next loop's first frame is put right after the last one's end on the
  timeline, whatever time the file gives it (the 30 fps test starts at about
  67 ms, which made a 100 ms hold until that was done). Paused, a page with
  no frame yet still gets one (the old "primed" play). A quarter of a second
  behind, the clock starts again rather than racing. No MediaPlayer, no
  mfsvr, no presented content. Media Foundation is looked up at run time;
  its GUIDs are defined in the mod (initguid before mfapi.h), so the
  compiler options are unchanged. Remove: CreateVideoPlayer, the shcore
  stream and its thread, VideoMimeType.
- Measured (xt3, off screen): the 30 fps file 465 frames in 15.5 s through a
  loop, never more than 38 ms apart; the 60 fps file 481 frames in 8 s, at
  most 22 ms. xt17 soak with the 60 fps file under an acrylic layer: 60.1
  frames a second, gaps 21-45 ms, private memory flat at ~420 MB.
- D5 bug: clicking a button while dragging was on ended it. With Custom
  scale, XAML reports pointer positions as physicalPoint - logicalOrigin
  where physicalPoint / R - logicalOrigin is right (the ButtonBase fix's own
  model; R = requested/native); the overlay took them as they came, so a
  click on a button landed beyond it, "beside the buttons". The overlay and
  the menu positions now go through FromPointer (Host::pointerScale =
  CustomScale::PointerScale, 1 while the override is off).
- D5 request: dragging straight away. buttons.rearrangeBy (both, drag, menu,
  off; replaces the boolean rearrange, which falls back to both): the strip
  Grid's PointerPressed/Moved/Released with handledEventsToo; past 8 DIP (16
  for touch and pen) a press on a button becomes a drag in a transient
  overlay (no Done, no focus taken from the password box), the button lets
  go of the pointer so it doesn't click, and the overlay goes when the drag
  ends.
- xt16: 81 passed (FromPointer with a 1.25 ratio, a straight-away drag
  through BeginDirectDrag/FinishTransient). xt3: 151 passed.

### 0.8.1

- D12 of the user's todo, Custom scale not hot-reloadable: the scale hook
  (DXamlCore::QueryScalePercentage) only counts when XAML asks, which it
  does as it starts, so a LogonUI already showing kept its old scale after
  a settings change, and the custom one after the mod was turned off. XAML
  asks again when its own message window (class XAMLMessageWindowClass, a
  message-only window per XAML thread, made in DXamlCore::InitializeInstance)
  gets 0x8001: DXamlCore::MessageWindowProc -> UpdateScaleFactor(0) ->
  QueryScaleFactor -> QueryScalePercentage, then RootScale::SetSystemScale
  -> SetScale -> ApplyScale where the scale changed. The same check of
  0x8001 is in Windows.UI.Xaml 10586, 17763, 19041, 22621, 26100 and this
  PC's 25H2. The mod now posts 0x8001 to its process's windows of that class
  in Wh_ModAfterInit (new; after Windhawk applied the hooks, only when the
  hooks went in at init, i.e. XAML was loaded already) and in Wh_ModUninit
  after the hooks are gone. Checked: an island test under cdb with a
  breakpoint on QueryScalePercentage: one call at start, a second right
  after the post. An island's own scale doesn't follow (XamlIslandRootScale
  takes the host's); LogonUX runs on the CoreWindow root, whose system scale
  is this one, which is why Custom scale works at all. Untested in LogonUI.
- Item 22, portrait user list (an extra, userListExtras.portraitRoom: Windows
  default / a third / half): RequestCredentialUserControlGridPortrait's two
  rows 4* and 1* become 2*/1* or 1*/1* (as shares of the height), on the
  sign-in page's attach (the page hook is now wanted for it too); their own
  values come back on unload. xt3: 150 passed (6 new).

### 0.8.0

- D5 of the user's Discord todo: drag the bottom-right buttons into another
  order on screen instead of typing Order, with right-click to turn
  dragging on and off (buttons.rearrange, on by default, as the mod's
  extras may be; not Windows behaviour, under the category that says so).
- The menu: ContextRequested on Windows' strip Grid (RightTapped before
  Windows 10 1607), so right-click, press and hold and the menu key all
  open it; a MenuFlyout with Drag to rearrange (a toggle) and Reset order,
  using the Power menu's presenter style when LogonUX gives the Power button
  a MenuFlyout.
- Dragging on: a parentless Popup (XamlRoot from the strip on 1903 and
  later) over the whole page, not a child of the strip, whose children the
  rows and the IME spacing read. Dashed outlines over the shown buttons in
  Windows' theme brushes (SystemControlForegroundBaseHigh, BackgroundBaseLow;
  High Contrast gets its own), corners like the Power button's. A press
  that moves 4 DIP (8 for touch and pen) starts a drag: the button's
  outline darkens (AltMediumHigh), a RenderTargetBitmap of its template
  root follows the pointer (the button's own RenderTransform, the rows',
  would move it out of the picture), and a line shows where it goes:
  between two buttons of the row under it, or over the top row for a row
  of its own. Nothing of Windows' changes while dragging.
- A drop: the rows as they are, with the button moved, become an Order
  text with "/" between every two rows; a row left with hidden buttons only
  joins its neighbour; names this PC doesn't show (turned off, not there)
  go after the name they followed, so they keep their places elsewhere. The
  text goes to the mod's storage (arrangedOrder, with arrangedOrderFrom =
  the Order setting it was made from) and the strip is injected again
  (CleanupInjectionSession with the layout put back, then InjectVisual),
  so the rows, the column sizes, the IME spacing and the tab order come
  from the injection's own code. Every LogonUI reads the stored order when
  it sets up the buttons; a different Order setting drops it.
- The outlines follow the buttons on every frame (CompositionTarget
  .Rendering while dragging is on): the rows move buttons by
  RenderTransform, which no layout pass follows; xt16 caught outlines left
  behind after a drop into two rows when they followed LayoutUpdated.
- Done (focused, so Esc works), Esc (lets go of a drag first), a click
  beside the buttons, or the menu turns it off; so does the strip going
  away (a 500 ms check: the SystemProvider gone, the strip hidden or not
  loaded; 2 s of grace while the buttons are injected again). Hot unload
  closes the overlay and the menu and revokes every handler on each UI
  thread (Rearrange::SnapshotThreads joins the rendezvous).
- xt16 (xt\xt16.ps1, a XAML island with the mod's Order parser and
  StripRows standing in for the injection): 73 checks: the order maths,
  outlines where the buttons are, a click isn't a drag, a drop between two
  buttons, above the top row, into the top row, back to one row, right to
  left, the menu (Reset order, the toggle via automation peers), Done, the
  strip going away, the unload's clean-up. `-Mode screen` saves pictures
  of it on screen. xt10 (rows): 163 passed.
- Not tried in a real LogonUI yet.

### 0.7.16

- The user's test of 0.7.15 (screenshots): the video sat in a band with
  black bars above and below, looked low in resolution, flickered between
  bars and full screen under the password screen's blur, and the static
  picture showed for a moment first.
- The bars and the blur: MediaPlayer.GetSurface without SetSurfaceSize
  gives a surface of Media Foundation's own size and shape, small, with
  the video letterboxed inside (and a transparent strip through which the
  picture showed); UniformToFill then stretched that surface, bars and all.
  Seen on screen with xt15: Media Foundation's own size gave black bands
  (brightness 0) at the top and bottom and sharpness 1.55; the surface
  now made only once the video has opened, with SetSurfaceSize to its
  natural size (1920x1080 here), gave no band at any of four moments and
  sharpness 2.26.
- The static picture: LogonUX keeps the previous picture in
  SwapLockLogonImage under LockLogonImage while the picture fades in (as
  when LogonUI starts); it showed through while the video, now part of
  LockLogonImage, faded in. Under Until it plays' black choices it is
  clipped away while the video plays (given back when the video stops or,
  for black-then-picture, fails), so the fade-in starts from black.
- Checked: xt3 144 passed (the swap picture covered and given back, left
  alone under the picture choice); xt15 as above.

### 0.7.15

- The live wallpaper didn't play in 0.7.14 (the user's finding). The log:
  the list's item failed 24 ms after opening, "a format it doesn't play"
  (0xC00D36C4, MF_E_UNSUPPORTED_BYTESTREAM_TYPE), and in another LogonUI
  with 0x80070323 (ERROR_OPLOCK_HANDLE_CLOSED) and then MediaFailed
  0xC00D36D6 (MF_E_NOT_AVAILABLE). The handle under shcore's
  CreateRandomAccessStreamOnFile stream closes when the thread that opened
  it ends, and 0.7.14's thread ended right after making the player.
  Reproduced outside LogonUI (scratchpad tt\earlyopen.cpp, the user's file
  in Public Videos): a thread that ends fails 3 times of 3 with
  0x80070323; one that stays opens it (1920x1080), as the user and as
  SYSTEM (PsExec -s). 0.7.13 never met it: its page thread lived on.
- The thread now keeps the player and its file until the mod unloads
  (Wh_ModBeforeUninit sets its stop event, and it closes them itself).
- Checked: xt14 on screen with the player made on such a thread and the
  page on the XAML thread: frames and the acrylic over them change, and
  the video dims with the picture's opacity.

### 0.7.14

- Blur behind the password screen missed the first password screen (the
  user's finding; going back to the lock screen and up again applied it).
  The log showed why: HookBlur came 2.5 to 4.3 s after each LogonUI
  started, because HookThreadProc ran InstallHook, whose recovery of a page
  that loaded before the mod retries for seconds, before it hooked what
  LogonSymbols found. LogonUX had bound LogonBackgroundBrush by then and
  kept Windows' answer (the plain brush) for that page. Now addresses kept
  in the mod's storage (LogonSymbols::FromStorage) are hooked first, within
  50 ms of Windows.UI.Logon.dll loading: the page's load, the blur's
  policy check and the touch keyboard's. Without them (the first LogonUI
  after an update) the old order stays, and RefreshLayerBrush asks again
  when the page attaches: it applies a {Binding} anew, or sets the view
  model's brush for a compiled one.
- Live wallpaper, reworked after the user's test (it came late, with the
  static picture showing for seconds; it should take the picture's place
  so that it fades in and zooms like it; its loop hitched):
  - The loop: measured in frame server mode (scratchpad looptest),
    IsLoopingEnabled stalls 83 ms at the loop point and skips the first
    77 ms of the video; a MediaPlaybackList with AutoRepeatEnabled goes on
    after 17 ms, one frame at 60 fps. The test video's first and last
    frames match (MediaComposition thumbnails), so the hitch was the
    looping. The player now plays such a list.
  - Drawn into the picture: a ContainerVisual set as the child visual of
    LockLogonImage (ElementCompositionPreview::SetElementChildVisual), with
    a black sprite under a sprite whose brush is the player's
    MediaPlayerSurface (UniformToFill), sized with the picture. Windows'
    picture storyboards (the fade-in as LogonUI starts, the changes and
    turning it off and on), the picture's own transforms, the grid's zoom,
    ImageMask and the layer above now work on the video as on the picture;
    with Windows' sign-in picture turned off, the video is off too. A
    picture that already has a child visual is left alone.
  - Opened early: one MediaPlayer per LogonUI, made on a thread of its own
    at Wh_ModInit (shcore's file stream, MediaSource::CreateFromStream,
    muted, AutoPlay off, CommandManager off so it is no media session);
    the page asks for its surface. 0.7.13 opened the file 1.1 to 1.7 s
    after LogonUI started, when the buttons loaded, and it played 0.5 to
    3.3 s later.
  - lockScreen.video.loading (Until it plays): black (default, the picture
    if it can't play), picture, or blackAlways. While it may not play it
    still plays until its first frames show, then stays still on one.
  - Failures: a list item that can't play fails through the list's
    ItemFailed, not MediaPlayer.MediaFailed, so both are hooked (on Media
    Foundation's threads they only store the failure, counted in flight
    for the unload); one that doesn't open within 15 s counts as failed.
  - Needs Windows 10 1607 or later (MediaPlayer.GetSurface).
  - Tests: xt3 141 checks (the player as the mod makes it, all three
    choices, a player made after the page, a first frame while still,
    sizes, loop, failure, pages left alone); xt14 on screen, reading the
    screen's own pixels because PrintWindow never shows more than one
    frame of a video: the frames and the acrylic over them change, and the
    video dims with the picture's opacity.

### 0.7.13

- Live wallpaper (Discord todo D9: "live wallpaper on lockscreen,
  compatible with Windows' zoom in / out / blur animations"):
  lockScreen.video.file and lockScreen.video.onBattery.
  - A MediaElement named LogonUITweaksVideo goes into LockLogonImageGrid
    right under ImageMask, over SwapLockLogonImage and LockLogonImage. So
    the grid's ScaleTransform (the 2 percent zoom of the reveals and
    LockReveal), ImageMask (the lock screen's 0.2 dimming), the
    LogonBackgroundBackdrop layer (acrylic or the plain dark brush) and the
    mod's transition, darkening-off and blur options apply to it as to the
    picture. Darkening Off's own mask goes after ImageMask, so it covers
    the video too.
  - MediaElement rather than MediaPlayerElement: it exists from 1507 and
    raises MediaOpened and MediaFailed on the XAML thread, so nothing of
    the mod runs on Media Foundation's threads. Muted, looping, AutoPlay
    off, no input, the picture's Stretch (UniformToFill). The file is
    opened with shcore's CreateRandomAccessStreamOnFile and given to
    SetSource with a MIME type from its extension ("" otherwise, which
    lets MediaElement find out). Opacity 0 until MediaOpened, then a fade
    to 1 over 0.5 s; a file without a picture, or MediaFailed, takes the
    element away again, so the picture stays.
  - A DispatcherTimer on the page's thread asks every second whether it
    may play: not while the display is off (GUID_CONSOLE_DISPLAY_STATE 0),
    not on battery power (GUID_ACDC_POWER_SOURCE not 0) unless allowed.
    powrprof's PowerSettingRegisterNotification with a callback that only
    stores the two values (Windows reports them at once), unregistered in
    Wh_ModBeforeUninit after waiting for callbacks in flight. Nor while
    LogonUI's session isn't the console's (WTSGetActiveConsoleSessionId):
    Windows keeps the LogonUI of a session that Switch user disconnected
    (seen on the user's PC: the other account's session 12, its LogonUI
    alive since the evening before, with the mod loaded). Paused, the
    current frame stays. No video in a remote session.
  - The user confirmed on screen that Windows' acrylic blurs the playing
    video live (xt13, a LogonUX-shaped page with an in-app acrylic layer;
    PrintWindow captures only ever show one frame of the video, on screen
    or off).
  - With the lock app the video can only show from the password screen on
    (the lock app draws its own picture over LogonUI); with LogonUI's own
    lock screen it shows there too.

### 0.7.12

- Switch user on PCs with one account (the user's finding): no button
  there. The mod showed Windows' button only while the list of users was
  visible, which LogonUX hides with nobody else to list, and Windows 11
  25H2 never shows its own by default. From the PDBs:
  - LogonUX's SwitchButtonVisibility is UserSwitchEnabled (byte +0x130 of
    RequestCredentialEntryViewModel) and +0x134. RootViewModel::
    _UpdateChildViewVisibility turns UserSwitchEnabled on whenever the
    password view shows in its normal state (no password change, no
    status) and _OnCredentialReceived turns it off: it doesn't count
    accounts, so 0.7.11's note that Windows turns it off with nobody else
    to switch to was wrong. UserListVisibility is UserSwitchEnabled and the
    list's own +0x133.
  - +0x134 (_UpdateUserSwitchingFlags) needs +0x138, an unlock,
    LogonController's IsUserSwitchingAllowed and no Shared PC mode. +0x138
    is LogonUX's request flag 4, which LogonController's
    WluiFlagsToLogonFlags makes from winlogon's flag 8.
    WLGeneric_Request_Unlock_Credz_Execute sets that only with
    `DisableBackButton` non-zero under HKLM\SOFTWARE\Microsoft\Windows
    NT\CurrentVersion\Winlogon, on a workstation, in the console session,
    with the User Manager service, without the HideFastUserSwitching and
    DontDisplayLastUserName policies (or for an automatic Azure AD
    connect). The value is in every winlogon.exe from 1511 to 25H2; the
    user's PC has it set to 1.
  - IsUserSwitchingAllowed: not remote at an unlock, the licence value
    TerminalServices-RemoteConnectionManager-AllowMultipleSessions not 0,
    bit 0x10 of the embedded SKU policy at an unlock, no
    HideFastUserSwitching while somebody is signed in, no Edu primary or
    shared user.
  - Windows 8.1 (authui 6.3.9600.17031): CLogonFrame::_IsSwitchUserAllowed
    is not remote, AllowMultipleSessions not 0 (when it can be read) and no
    HideFastUserSwitching. It decides the locked screen's
    SwitchUserLockedScreen button and the Ctrl+Alt+Del screen's Switch
    user without counting accounts; only the Back button's switch at an
    unlock that needs Ctrl+Alt+Del counts them (see alpha5s). _OnSwitchUser
    ends in WTSDisconnectSession, as LogonUX's SwitchUser does.
  - The mod now shows Windows' button on every unlock where 8.1's test
    passes and UserSwitchEnabled is on, with or without the list. The log
    line says whether the password page is ready or busy and whether
    switching is allowed.

### 0.7.11

- The crash the user saw once (December 4, 20:24:43, with 0.7.7): LogonUI
  ended with 0xC000027B in CoreMessaging.dll, WER's bucket combase.dll
  8000FFFF (E_UNEXPECTED), a second after a session unlock and the
  buttons' unload: a stowed WinRT error from a DispatcherQueue callback.
  The volume monitor queues its readings and endpoint rebinds onto the
  XAML thread, and ApplyVolumeReading sets XAML properties without a
  catch; XAML answers E_UNEXPECTED once it shuts down. The queued
  callbacks (DispatcherQueue and CoreDispatcher) now catch everything.
  No dump: LocalDumps is set, but WER kept its minidump only in WER\Temp.
- The volume slider's level tooltip: its fade ran on WM_TIMER, which comes
  only when the queue is otherwise empty, never while dragging (mouse
  moves, volume notifications), so it stayed invisible and appeared at
  once on the first pause. Each paint now catches the fade up.
- Switch user logs why it shows or not (a session to unlock or nobody,
  list shown, switching on). LogonUX's SwitchButtonVisibility and
  UserListVisibility both need UserSwitchEnabled (one byte of
  RequestCredentialEntryViewModel), which Windows turns off with nobody
  else to switch to: then neither shows.

### 0.7.10

Blur behind the password screen (the user, December 4: their PC has the
DisableAcrylicBackgroundOnLogon policy, and they asked to turn the blur on
or off without it and to have it on the lock screen too). LogonUX's
RequestCredentialEntryViewModel::LogonBackgroundBrush getter returns its
AcrylicBrush (made in the constructor) only when a virtual check passes,
_IsAcrylicBackgroundOnLogonDisabled (RegGetValueW of the policy) says no,
transparency effects are on and the device can draw acrylic
(CredentialCommon::IsDeviceCapableOfAcrylic, DComposition frame
statistics, also on OnDWMCompositionCapabilitiesWnf); otherwise its plain
brush. lockScreen.blur.passwordScreen On or Off hooks
_IsAcrylicBackgroundOnLogonDisabled (found with the other Windows.UI.Logon
symbols, cache logonSymbols5) and answers in the policy's place.
lockScreen.blur.lockScreen (an extra, off) makes LockLayout's Visibility
key frame for LogonBackgroundBackdrop Visible and lets the reveals fade the
layer from where it is instead of from 0. Checked off-screen (xt3: 105
passed with the lock screen layer cases); the policy hook only by build.

### 0.7.9

With Picture darkening Off the picture still brightened sometimes, past the
lock screen's look (the user, December 4). The lock screen options
attached from SystemProviderUserControl's load, and the buttons are
collapsed with their grid on the lock screen: they load only once
LogonUX's _ChangeLayout has begun the reveal, whose ImageMask animation
(to 0) then ran unedited; in one log the edits came a second after the
buttons' first load. Two changes:
- Darkening off clips Windows' ImageMask away like the layer and lays a
  Rectangle of the mod's own over the picture (LogonUITweaksImageMask:
  ImageMask's brush, the lock screen's opacity from LockReveal), which
  nothing in LogonUI animates or sets, so a reveal that began earlier, or
  a value LogonUI sets outright, can't show. The property-changed callback
  that held ImageMask's value is gone; unloading removes the Rectangle and
  unclips both.
- The options attach when the page itself loads, on the lock screen:
  LogonUX::RequestCredentialUserControl::_OnLoaded (Object^, RoutedEventArgs^,
  the same shape as the buttons' handler) found with the other
  Windows.UI.Logon symbols (cache logonSymbols4) when a lock screen option
  is on; the buttons' load stays the fallback.
Checked off-screen (xt3: 97 passed, also an attach in the middle of the
reveal).

### 0.7.8

In portrait the bottom-right buttons never wrapped (the user's screenshots
of December 4: one row squeezing the user list to nothing, Power cut off
at the right edge). LogonUX's portrait layout puts SystemProviderUserControl
in an Auto column beside the user list (RequestCredentialUserControlGrid-
Portrait, rows 4*/1*; the bottom row a Grid of columns 1*, Auto; read with
xt11, which now prints each element's Grid cell). An Auto column measures
its content without a width limit, so the strip had none to wrap at. Where
that happens beside other columns, the rows now wrap at half of that
Grid's width (less the control's margin), leaving the list at least the
other half. In landscape the strip spans columns 2* and 1* of 1*, 2*, 1*,
which limit it, so small landscape screens already wrapped. Checked
off-screen (xt10 with a portrait-shaped stand-in: 163 passed).

### 0.7.7

The user confirmed 0.7.6's rows on the real lock screen and asked for space
between the rows on Windows 11, to match the space between buttons. Rows
are now as far apart as Windows' buttons are: the gap is the Power
button's left margin (8 DIP on Windows 11, 0 on Windows 10 1809), the same
measure the IME/input spacing follows, or buttons.rowSpacing (Space
between rows, -1 for Windows' own, 0 to 32). It is a Grid row of that
height between every two rows; with no gap there is none. Checked
off-screen (xt10: 157 passed, with gaps of 8, 16 and 0).

### 0.7.6

Rows of bottom-right buttons, after the first run on a real lock screen
(Picture Password, December 4). LogonUX's strip is a stretching Grid inside
SystemProviderUserControl, which sits at the bottom right (Right, Bottom,
margin 0,0,24,22) and so is only as wide as the strip asks to be. 0.7.3
took the width to wrap at from the strip's layout slot, which after the
first pass was the rows' own width: the log showed "the widest 267 of 280"
and then "267 of 267". A label that grew (Volume at 100%) then added a
third row, and the rows never went back to one when there was room. The
width is now what the parent measured the strip with
(LayoutInformation.GetAvailableSize, Windows 10 1607 and later; the slot
before). The rows followed the strip's own alignment, Stretch, so they
started at the left; while the strip stretches they now follow its
parent's, which is Right. And they fill from the end of the order: the
last buttons, Windows' own in the default order, keep the bottom row and
their corner, the ones before them move up, and the rows read from top to
bottom, so "/" puts the buttons before it above those after it (0.7.3 had
the first buttons at the bottom). Checked off-screen (xt10 with a stand-in
shaped like LogonUX's: 120 passed; the same test fails on 0.7.5 for the
width, the growing label, one row again and the alignment).

### 0.7.5

The touch keyboard (Touch keyboard with the password box) opens whenever a
text field of the sign-in page gets focus or is pressed while it has focus,
with any input. LogonUX opens it only from _PasswordBox_GotFocus, so a box
that kept focus after the keyboard was closed opened nothing again. The mod
handles GotFocus and PointerPressed (handled events too) on
RequestCredentialUserControl and makes the call _ShowTouchKeyboard makes:
CreateShellViewCoordinator (found with the other Windows.UI.Logon symbols;
cache key logonSymbols3) and IShellViewCoordinator::TryShowAsync through
the interface with its HRESULT checked, since LogonUX's LaunchTouchKeyboard
would throw a failure into its caller. Checked off-screen only (xt12).

### 0.7.4

The password screen transition is split by part, after what LogonUI 25H2
really has (its XAML read off screen, its code from the PDB): Picture zoom
(LockLogonImageGrid's ScaleTransform, 2 percent), Picture darkening (the
LogonBackgroundBackdrop layer and the lock screen's ImageMask), Password
screen fade-in (the grids' opacity) and Picture fades (LockLogonImageChange
and the other picture storyboards), each Windows default or Instant, zoom
and darkening also Off (lockScreen.transitions.*; the old
lockScreen.passwordTransition is no longer read). LogonUX's _ChangeLayout
plays the reveal only when it comes from LockLayout, and otherwise sets the
end state as local values (layer 1, mask 0); "Picture unchanged" had changed
only the reveal, so the picture turned dark once the reveal let go.
Darkening off now clips the layer to nothing and keeps ImageMask's own
value at the lock screen's (a property-changed callback puts it back);
unloading puts both back. Instant picture fades run those storyboards 1000
times faster. Checked off-screen only (xt3).

### 0.7.3

Bottom-right buttons that don't fit their place (Picture Password's narrow
pane, small screens) continue on a row above, the first ones in the order
staying at the bottom (Bottom-right buttons, Wrap buttons that don't fit;
on by default); a "/" in Order starts a row by hand. The buttons stay in
Windows' strip Grid: while there is more than one row, the strip's columns
but the last are 0 wide and the last is Auto, every button keeps its
column (so the IME/input spacing sees the same neighbours) and spans to
the last one, sits in the Grid row of its row over a star row, and a
TranslateTransform moves it to its place. A button that filled a fixed
column gets that width as its own. Each row is aligned like the strip.
One row again, or unloading the mod, puts back each property as it was,
clearing what had no value of its own, and Windows' own RowDefinitions.
Checked off-screen only (xt10).

### 0.7.2

Account pictures stay sharp under Custom scale also when LogonUI asks for
them early: LogonUX's GetScaleFactorForWindow import is hooked before the
buttons' hook and as soon as Windows.UI.Logon.dll loads, and the stand-in
answers from the window's own scale. Confirmed by the user on the lock
screen.

### 0.7.1

Setting descriptions are at most about two lines, with the details in the
readme's "Settings in detail"; Switch user with the list of users is on by
default; screenshots go to the Public desktop like the log.

### 0.7.0

The settings are grouped by category: first what Windows itself does or
did (Hardware button display of Windows 8.1, Sign-in and lock screens,
User list), then categories of extras whose name says "not Windows
behaviour" (Sign-in and lock screen extras; Battery, Volume and Clock
buttons; Bottom-right buttons; User list extras; Custom scale;
Screenshots), then Diagnostics. Options inside an extras category no
longer repeat the label. The hardware button display and the Back button
are on by default. Settings that moved got new keys
(MigrateSettings-0.7.ps1 copies the old values). The readme now describes
the mod; its earlier history and internals moved here.

### 0.6.5

In high contrast the hardware button display has 8.1's border: 2 pixels in
its text colour around the display and around the media controls. Checked
off-screen only.

### 0.6.4

Account pictures are sharp under Custom scale. LogonUI picks the picture by
the tile's size times the window's own scale, which Custom scale left alone,
so a picture made for the window's scale was stretched to the custom one;
LogonUI's own question for that scale now gets the custom one. Checked
off-screen only.

### 0.6.3

The hardware button display has 8.1's camera notice: on PCs whose camera has
no light of its own (NoPhysicalCameraLED), "Camera on" shows when a camera
starts while the display can be seen, and "Camera off" when it stops, with
8.1's glyphs and timing. Checked off-screen only.

### 0.6.2

The other monitors show 8.1's colour while the lock or sign-in screen is up
(Lock screen > Other monitors): 8.1's LogonUI covered every monitor but the
main one with a window of its Start background colour, which on Windows 10
and 11 is the Start menu's colour. The accent colour or a colour of your own
can be chosen instead (not Windows behaviour), or the monitors left as
Windows 10 and 11 leave them. Checked off-screen only.

### 0.6.1

The hardware button display has 8.1's tooltips. While the volume slider is
dragged, its level appears beside the thumb: on its left with a mouse, on its
right with touch, as 8.1 placed it (the brightness slider has none, as in
8.1). A title or artist cut off by its ellipsis shows all of itself above the
pointer when the mouse rests on it. Their look, distances, timing and
placement are those of 8.1's DirectUI tooltips. Checked off-screen only.

### 0.6.0

Versions now count 0.6.0, 0.6.1 and so on (they were 0.1.0-alpha5a to
0.1.0-alpha5y). A packaged app's logo in the media controls is its small
tile logo on its tile colour, as 8.1 shows it, so it keeps the margin the app
drew around it; it was the app's Start icon, which filled the whole box for
apps such as Claude. Desktop apps keep their Start icon. Checked off-screen
only.

### alpha5y

The touch keyboard option works: alpha5w and 5x never found the feature check
it needs, because Windhawk names that function's template argument with its
kind ("struct"); it is now matched either way. The first LogonUI after the
update searches the symbols again once. Checked off-screen only.

### alpha5x

The media controls' disabled and pressed buttons no longer get a grey square:
8.1 draws them with their glyph alone, a grey ring when disabled and a white
disc when pressed; the square came from the next-app arrow's own rules.
Custom scale's touch keyboard fix and the touch keyboard option now share one
search of Windows.UI.Logon's symbols, kept for that exact file, so later locks
hook at once instead of possibly after the password box already got focus.
Checked off-screen only.

### alpha5w

Custom scale no longer pushes the password screen too high when the touch
keyboard comes up: Windows gives LogonUI the keyboard's height at the display's
own scale, which Custom scale now converts to its own (this was in the LogonUI
Custom Scale mod from the start). New, not Windows behaviour on most PCs, off
by default: the touch keyboard can open with the password box
(lockScreen.showTouchKeyboard), as Windows does by itself on gaming handhelds,
through Windows' own code for it. Both need Windows.UI.Logon's symbols. Checked
off-screen only.

### alpha5v

The LogonUI Custom Scale mod is merged in as "Custom scale" (scale group, not
Windows behaviour, off by default): XAML's own scale for what LogonUI shows,
set to a percentage, with clicks on buttons corrected to match. Its code is
unchanged but for the settings, the logging and guards that let this mod
unload safely while a thread is in one of its hooks. Turn the standalone mod
off before turning this on; while that mod is loaded this stays off. Settings:
scale.enabled, scale.percent (its rootScalePercent), scale.inputCoordinateFix,
scale.strictCompatibility, scale.discoverBuilds; its diagnostic logging is
the Diagnostics group's verbose switch. Built and checked offline only.

### alpha5u

New choice, "Media controls layout of the hardware button display"
(volume.keyDisplayMediaLayout): Windows 8.1, the default, or Windows 8, from
Windows 8's own markup: the media controls join the volume without 8.1's gap
and inner room, there is no arrow to switch apps, the title starts 1 pixel and
the album art 5 pixels further right, and an app without album art shows none
(Windows 8 had no logo there). Checked off-screen only.

### alpha5t

The media controls do what 8.1's lock screen did when an app gives less: with
neither title nor artist the artist line shows the app's name, and without
album art the app's logo shows on its tile colour, both from the app's Start
menu entry. The check that the shared media is the signed-in user's now takes
the user from the session's own sign-in instead of looking the account up by
name, so domain and work or school accounts work too (the name lookup stays as
a fallback). Checked off-screen only.

### alpha5s

New, not Windows behaviour, off by default: Windows' own Switch user button
can be shown with the list of users on the unlock page
(backButton.showSwitchUser). Windows 10 and 11 show it only while that list is
hidden. With it, Back can return to the lock screen while this button switches
users (8.1's Back led to the list of users when there were others). The
rotation lock and airplane mode panels of the hardware button display are as
wide as Windows' (10 pixels wider at 100 %): DirectUI's text keeps room for
overhanging glyphs on both sides. The readme and settings no longer say that
the user list, the Battery icon or the Clock flyout work only on certain
builds: since alpha5i they read what they need from Windows' own code on every
build from 1507 to 26H1 (see Compatibility). Checked offline only.

### alpha5r

New, not Windows behaviour, off by default: Print Screen on the screens
LogonUI shows saves a screenshot of the whole screen as a PNG file
(Screenshots: screenshots.printScreen), in %PUBLIC%\Pictures\LogonUI unless
another folder is set (screenshots.folder). Windows takes none there. Checked
off-screen; not yet tried on a real lock screen.

### alpha5q

The hardware button display's text uses the typography DirectUI gives all
its text, "ss20=1,kern=1,dlig=1": Segoe UI's stylistic set 20, kerning and
discretionary ligatures, so "fi" joins as in Windows' own display. Checked
against Windows' own volume display on the desktop.

### alpha5p

The media controls' arrow to the next app appears only while more than one
app plays media, as in 8.1, points right (it pointed left) and turns near
white under the pointer. The display's text now matches Windows' own volume
display (ExplorerPatcher shows Windows 11's) to the pixel: font sizes round to
whole pixels and the title and artist keep DirectUI's overhang inset; the
volume slider's thumb rounds up as Windows' does. New, not Windows behaviour:
clicking the Volume button can open the hardware button display
(volume.clickAction "Open the hardware button display"), for PCs without
volume or media keys. Checked off-screen and against Windows' own display on
the desktop.

### alpha5o

The media controls now appear. alpha5n's LogonUI couldn't confirm that the
shared media was the signed-in user's: asking Windows for the user's token
needs a privilege that winlogon removes from LogonUI. It now looks the user up
by name. Checked off-screen only.

### alpha5n

The hardware button display has Windows 8.1's media controls: while an app of
the signed-in user plays media, the volume display also shows its title,
artist and album art with the previous, play or pause and next buttons and the
arrow that switches to the next app, and the media keys show the display and
control that app. New setting "Media controls of the hardware button display"
(volume.keyDisplayMedia, on). For this the mod also runs in explorer.exe,
where it only passes the user's media sessions to LogonUI. Checked off-screen
only; not yet seen on a real lock screen.

### alpha5m

New choice, "Text of the hardware button display" (volume.keyDisplayText):
Windows 8.1, the default and also Windows 10's, or Windows 8, whose display
wrote its texts in Segoe UI Semilight and the volume level in 9 pt. The rest
of Windows 8's display is the same as 8.1's. Checked offline only.

### alpha5l

The hardware button display keeps 8.1's timing: it starts to fade 3 seconds
before the time Windows shows notifications for ends, counted as at least 5
seconds (so after 2 seconds by default), and fades out over 765 ms; alpha5k
waited 5 seconds and faded in about 150 ms. New choice, "Volume slider of the
hardware button display" (volume.keyDisplaySlider): Windows 8.1, the default,
disables the slider while muted; Windows 10 keeps it usable, mutes at 0 and
unmutes above. Checked offline only.

### alpha5k

The volume display is now the whole hardware button display of Windows 8.1:
the brightness keys show the brightness slider, the rotation lock button
"Autorotate on" or "off", and a change of airplane mode "Airplane mode on" or
"off", with the texts and icons Windows still has. The setting is now called
"Hardware button display of Windows 8.1" (still volume.keyDisplay, off by
default). 8.1's media controls and camera notice are not included. Checked
offline only; the new panels are untested on a real LogonUI.

### alpha5j

LogonUI no longer crashes when it exits. Back is hidden at the unlock of a
remote session, as in 8.1, and now also works on Windows 10 1507 and 1511. The
Lock button is gone; Back does the same. The volume display draws its number as
Windows 8.1 did, and its slider is disabled while the sound is muted. "Keep on
the lock screen" replaces the user list setting: the user list and the buttons
at the bottom right can each be kept (lockScreen.keepUserList is not read any
more). Checked offline only, untested on a real LogonUI.

### alpha5i

Build-specific details are read from Windows' own code, so the user list works on
every build, and the Clock isn't cut off on Windows 10. New, all off by default:
the Back button of Windows 8.1, the volume display of Windows 8.1, and the
Lock screen settings (password screen transition, idle time,
LogonUI's own lock screen instead of the lock app, the user list on the lock
screen). Checked offline only, untested on a real LogonUI.

### alpha5h source candidate

This workspace candidate validates the actual SystemProvider image on every
startup and fixes battery-watcher rollback after partial initialization failure.
It adds optional legacy BatMeter and SndVol resource sources plus horizontal
system-strip alignment. The supplied DLLs are read as resource data, not
executed. The Battery override asks a matching, PDB-checked current BatMeter
image to select an icon from the redirected resources for the live battery
state. That path fails closed on other BatMeter images. The inherited XAML
cleanup-timeout issue remains open, so this candidate is not ready to install
or hot-reload. It does not yet add the historical Back action. The installed
alpha5f source remains a separate baseline.

Adds configurable native-style tweaks to Windows LogonUI while keeping the
underlying behavior as close to Windows itself as practical. The original
Battery/Volume/Clock system-control module is joined by a user-list status
module.

## Implementation notes (as of 0.6.5)

### Features

- Restores per-user signed-in status in the modern user list. The default
  `Legacy AuthUI-style` mode is now process-local snapshot-based: after the
  first account rows are realized, further WTS connect/disconnect/lock/login
  events do not automatically mutate those account status rows. This is an
  approximation of legacy AuthUI behavior, not a claim of exact Windows 7/8/8.1
  implementation parity. Enable `Non-native user-list customizations ->
  Continuously refresh existing account status rows` to restore alpha4u's
  live WTS behavior. Native transient messages and anonymous-session Footer
  are independent non-native options, disabled by default for new settings.
  `Legacy AuthUI-style` reconstructs `Signed in`, `Locked`, and
  `Signed in remotely from <client>` from native Windows session state. RDP
  lock/unlock notifications are retained as an event-backed lock-state override
  because WTSSessionInfoEx can lag the corresponding WTS event.
  In this mode, membership in the native WTS session table is authoritative
  for whether the status row exists, avoiding delayed `UserViewModel.IsLoggedIn`
  transitions during live logon/logoff while the user list stays visible.
- An optional `Windows 11 UserViewModel` mode keeps the current-OS local
  `UserViewModel.LogonStatus` behavior while still restoring the remote-client
  text that modern LogonUI no longer exposes.
- Active RDP users are matched by `UserViewModel.QualifiedName` against the
  native WTS session table.
- Patched user-list rows render DisplayName, status, qualified name, and the
  48-DIP profile picture from one UserViewModel snapshot. A per-presenter
  `DataContextChanged` watcher re-arms the bounded repair bridge when ListView
  virtualization retargets a realized container, preventing stale row ownership.
- Optional always-visible qualified account names (`DOMAIN\User` /
  `COMPUTER\User`) and optional compact unsigned-user rows. The qualified-name
  forcing option is off by default; when disabled the display respects
  UserViewModel.IsDomainNameVisible while still using the full account name
  internally for WTS session matching.
- Optional custom account-row ordering: display-name, qualified name, and
  steady-state status can be shown in any valid order, including conditional
  two-line presets for signed-in vs signed-out accounts. A custom token can
  replace the visible status line with a literal non-native message, optionally
  overridden by exact qualified account name. Windows-owned view-model values
  are never mutated. Off by default, including for upgrades that use defaults.
- Optional per-user session detail rows. `Summary` and `Full diagnostics`
  retain their existing WTS/UserViewModel semantics. `Custom` adds independent
  opt-in controls for nine WTS and UserViewModel diagnostic lines, with no
  change to the main status source. All extra details remain off by default.
- Optional read-only native UserViewModel.PropertyChanged observer for RE.
  On each realized account presenter it uses the documented WinRT
  Windows.UI.Xaml.Data.INotifyPropertyChanged interface, records native property
  names (with account association and per-subscription event caps), and does
  NOT change or refresh UI status. The probe is off by default; enable file
  logging to capture transitions on the secure desktop. Subscriptions are
  detached on presenter Unloaded, row DataContext replacement, and hot-unload
  on the XAML thread.
  The presence of this interface does not guarantee LogonStatus emits events.
  A failed hot-unload XAML rendezvous must be treated as an unsafe cleanup
  diagnostic rather than assuming event detachment succeeded.
- alpha5c adds opt-in adaptive coalescing for redundant XAML lifecycle
  user-row repairs. It never skips a new repair generation's first traversal,
  retains the initial realization/virtualized presenter observers and all
  legacy AuthUI-style snapshot semantics, preserves native transient priority,
  and settles only after two stable post-grace passes. The optimization is
  disabled by default pending real Windows measurements; a diagnostic log
  summarizes executed clean/dirty passes and callbacks suppressed by its
  bounded cooldown. It does not change native Windows credential state.
- alpha5d adds an opt-in, read-only identity comparison to distinguish
  duplicated XAML traversal scopes from genuinely separate user-row presenters.
  It piggybacks on existing repair walks, does not poll or change the repair
  schedule, and logs only when a bounded per-root identity set changes.
  Disabled by default. Identity overlap alone does not authorize skipping
  root-specific work or modifying Windows-owned elements.
- alpha5e adds an opt-in, fail-closed per-presenter reuse experiment.
  Both XAML roots still traverse their rows; only very recent, fully
  validated unchanged results may be reused when exact COM identity overlap
  has been proven within the current lifecycle generation. No timers, new
  hooks or native Windows control mutation are introduced; off by default.
- Exact transient LogonUX status text
  (such as `Welcome`, `Preparing Windows`, and `Please wait for ...`) is
  observed read-only from the native `StatusMessage` TextBlock and bridged
  across LogonUI processes by WTS session ID. While a live native transient is
  present it outranks reconstructed `Signed in` / `Locked` / `Disconnected`
  text; when Windows clears/unloads the native message, the normal WTS-backed
  steady-state semantics resume. The bridge retains the last proven session identity
  through native sign-out long enough to carry `Signing out`, and a new WTS session
  incarnation resets that remembered identity. No `RootViewModel::DisplayStatus`
  detour is used. alpha4k added a status-only UI fast path so bridge updates
  mirror the latest native StatusMessage without rebuilding every user row.
  alpha4u eliminates the separate lower pending-status overlay (which
  could overlap Windows' native Welcome and was invisible for multiple
  concurrent unassigned sessions). Pending sessions now show native text
  only in their existing mod-owned ListView Footer Status: field; the newest
  session is listed first. Once WTS assigns a user, that user's existing
  status row is the only mod-owned destination for native text. Footer
  visibility depends on the native ListView viewport; no scrolling or
  virtualized-row insertion is forced.
  alpha4t closes a disconnected-status filtering gap in the full user-row
  refresh path: the same generic native "Please wait"/"Locking" exclusion
  now applies during live identity lookup, and WTSDisconnected cannot be
  overridden by a temporarily stale writer snapshot. Exact native service
  messages and "Signing out" remain supported. No synthetic delays are used.
  alpha4s extends pre-identity diagnostics to live, nonterminal LogonUI
  sessions with no WTS-assigned username, including local console sign-in and
  the first sign-in after boot. Transport is labelled RDP, local console, or
  unknown from observed WTS evidence; it never calls protocol=0 remote. The
  existing Windhawk setting key is retained for backwards compatibility.
  alpha4l presents the optional pre-identity remote diagnostic through the
  supported UsersListView/ListViewBase Footer property instead of mutating the
  virtualizing ItemsStackPanel. alpha4n promotes the exact pending native
  StatusMessage into that Footer's headline so short-lived messages remain
  visible before an account row exists, and revalidates live transient text at
  row-apply time so an older full-refresh snapshot cannot overwrite a newer
  status/clear publication. alpha4o gives exact native transient bursts
  scheduling priority over structural/WTS repair passes, deferring the
  expensive six-row lifecycle walk until native StatusMessage text clears.
  It also mirrors a pre-identity pending status into an owned ListViewBase
  Header so the exact Windows text remains visible near the top of a long
  diagnostic user list while the account identity is still unavailable.
  alpha4p fixes the duplicated fallback Header/Footer label: the Header now
  exists only for a nonempty native message, while the Footer retains session
  diagnostics. The Header follows its exact originating RDP session across
  the WTS account-identity handoff until that process reports a native
  clear/unload, preventing an off-screen user row from prematurely replacing
  the only visible text. Optional bounded CompositionTarget.Rendering traces
  compare XAML render-pass timing against text-property/console-apply times;
  no arbitrary display dwell, fake Windows status, UpdateLayout, or synthetic
  LogonUX model is introduced. alpha4p1 fixes WinRT UInt32 boxing for MinGW
  (DWORD is unsigned long, whereas C++/WinRT UInt32 uses uint32_t).
- Live Battery icon using Windows-owned LogonUX battery state.
- `Automatic` Battery visibility follows Windows' native
  `IsBatteryStatusVisible` decision; Always show and Hide are also available.
- Genuine classic Windows battery flyout.
- Live master-volume icon using event-driven Core Audio notifications.
- Genuine `SndVol.exe -f` compact volume flyout and classic Volume Mixer.
- Mouse-wheel and precision-touchpad two-finger scrolling over the Volume
  button to adjust master volume, with configurable Windows 10-style or
  Windows 8-style mute/unmute behavior.
- EarTrumpet-style Volume middle-click toggles mute by default.
- Battery middle-click is independently configurable (Advanced Power Options,
  classic battery flyout, or no action).
- Optional Clock button with taskbar-style locale-formatted time + short date; seconds/date are configurable.
- Clock left-click uses the genuine legacy CTrayClock/ClockFlyoutWindow
  backend through timedate.cpl's own COM class factory. CTrayClock's
  ShowFlyout/HideFlyout are read from timedate.cpl's own code; a harvested
  table of known images and Windhawk symbols only stand in where that fails,
  and the live COM vtable must match.
- Mouse-wheel and precision-touchpad two-finger scrolling over the Battery
  button to adjust internal-display brightness. The WMI backend matches
  `WmiMonitorBrightness` and `WmiMonitorBrightnessMethods` by `InstanceName`
  and adjusts all active internal brightness-capable displays.
- Precision-touchpad / high-resolution wheel streams use a shared percentage
  step (1% by default) plus a separately configurable delta threshold
  (30 units by default) so fine 1% changes don't make scrolling feel sluggish.
- Per-control visibility for Windows-owned IME mode, Input/language,
  Network sign-in, Disconnect, Network, Accessibility, and Power controls.
- Optional resource-based icon sources for the Battery and Volume controls.
  Battery can use Windows 8.1 bitmap strips from `BatMeter.dll` (resources
  351-366). The currently loaded BatMeter image maps live battery state to
  those strips wherever it has its usual bitmap table, which every x64 build
  from Windows 10 1507 to 11 26H1 has; otherwise the native Battery icon stays.
  Volume can use icon groups 120-125 from a user-supplied `SndVolSSO.dll` or
  `.mun`. Supplied DLLs are read as resources and their code is not executed.
  Reverse engineering the mounted Windows 8.1 AuthUI resources shows that its
  Power, Network, Accessibility, and related bottom buttons use DirectUI glyphs
  with Segoe UI Symbol, not those bitmap groups. The DLL sources don't replace
  those Windows-owned glyphs.
- Optional system-strip horizontal alignment: Windows default, left, center,
  or right. The setting aligns the complete bottom strip as one group while
  preserving the configured order within it.
- Optional Battery and Volume percentage labels with configurable font, size,
  position, spacing, and formatting.
- Configurable button order.
- Independent placement controls for the Battery flyout, compact SndVol,
  Volume Mixer, and Advanced Power Options.
- Direct Advanced Power Options hosting for the classic battery flyout on the
  secure desktop.
- Hot-disable teardown detaches persistent XAML/Core Audio callbacks on the
  LogonUI UI thread and restores the native button strip before the mod DLL is
  unloaded. Process-local helper window classes are explicitly unregistered so
  a later hot-load cannot reuse a stale WNDPROC from an unloaded mod image.
- Optional shared file logging is useful for console/Secure Desktop sessions
  whose Windhawk output isn't visible to the interactive user. Its full path
  is configurable and defaults to
  `%PUBLIC%\Desktop\LogonUITweaks.log`, alongside the default
  diagnostic XAML-capture directory.
- Settings are grouped into Battery, Volume, shared scrolling/percentage
  appearance, Windows-owned buttons, layout, and diagnostics. Saving settings
  requests a controlled mod reload so visual and behavioral changes apply
  consistently to an already-running LogonUI.

### Native behavior

The default user-list status mode is modeled after the older AuthUI distinction
between `Signed in`, `Locked`, and remote-client status, while using current
Windows WTS session information as the backend. `Locked` is reserved for the
active console session when native WTS state reports that session locked;
other matched local signed-in sessions show `Signed in`. The optional Windows
11 mode instead uses `UserViewModel.LogonStatus` for local users.

Primary left-click behavior remains deliberately native-oriented:

- Battery left-click opens the genuine classic Windows battery flyout.
- Volume left-click launches `SndVol.exe` with the configured parameters.

Secondary input is configurable: Volume middle-click can toggle mute and
Battery middle-click can open Advanced Power Options or the classic battery
flyout.

This preserves Windows-version-specific SndVol behavior. For example, newer
Windows versions can open the compact `-f` flyout while the full Volume Mixer
is already open, while older versions may instead focus the existing Mixer.

### Live updates and input

Normal operation does not poll continuously:

- Volume state uses Core Audio callbacks.
- Battery percentage/state uses Windows power notifications.
- Optional Battery flyout live refresh uses a one-shot debounce after an
  actual power notification.
- Wheel/touchpad volume adjustment reacts only to routed pointer-wheel events.
- The optional Clock display uses a XAML DispatcherTimer (1-second tick, with
  text updated only when the formatted value changes).

Traditional mouse-wheel detents use the per-control defaults: 2% for Volume
and 10% for Battery brightness. Precision-touchpad / high-resolution wheel
streams use a shared 1% step every 30 accumulated wheel-delta units by
default, which is roughly four 1% changes per traditional 120-unit detent of
finger travel. Windows doesn't expose a reliable "this wheel event came from
a touchpad" flag here, so the mod classifies high-resolution streams from
their wheel-delta pattern.

Rapid WMI brightness gestures keep a short-lived desired-brightness cache
per active internal display so multiple fine scroll packets build on the last
requested value instead of a possibly stale WMI read. The monitor/method
instances are paired by `InstanceName`, and the cache automatically
resynchronizes after an idle pause.

The button-order parser is defensive: duplicate/unknown tokens are ignored and
an accidental leading `buttonOrder:` label is tolerated rather than silently
moving the first valid control to the end.

### Compatibility

Windows 10 1507 (10240) to Windows 11 26H1 (28000), x64. The mod has no list
of builds; the OS build and UBR are only logged. Where it needs details of
Windows' private code, it reads them from the loaded images themselves. These
readers were run offline on every x64 image that Winbindex lists and
Microsoft's symbol server has, and agree with the PDBs:

- SystemProvider hook (`Windows.UI.Logon.dll`): one match on 266 of 266.
- Classic Clock flyout (`timedate.cpl`): 71 of 71. A table of known images
  and Windhawk symbols only stand in where the reader fails, and the live COM
  object's vtable must match.
- Classic Battery flyout (`stobject.dll`): 132 of 132. Symbols only stand in
  where the reader fails.
- Battery resource DLL (`BatMeter.dll`): its bitmap table is there exactly
  once in 59 of 59.
- User list: every property it reads is in all 266 `Windows.UI.Logon.dll`
  images. The user row's layout was compared on Windows 10 1511, 1809 and
  22H2 and Windows 11 22H2, 24H2 and 25H2; a row of another shape is left as
  Windows draws it.

A feature whose reader finds nothing stays off and says so in the log; the
others keep working. The media controls of the hardware button display need
Windows 10 1809 or later, which brought the API for media sessions.

**Run on a real LogonUI** (earlier alphas): Windows 10 1511, 1809
(17763.2114) and 22H2 (19045.7725), Windows 11 25H2 (26200.6584 and
26200.9445). The hot-load/hot-unload lifecycle was stress-tested on Windows 10
22H2 with a persistent LogonUI process, including rapid repeated
enable/disable cycles and the language/IME selector's nested UI state.

### Notes

- The percentage text is an intentional non-native addition. It uses `Segoe UI`
  by default and can be changed in Settings.
- `Automatic` Volume renderer follows the native generation where possible and
  can fall back to Windows SndVol resources.
- The optional event-driven classic Battery flyout refresh rebuilds the genuine
  flyout after a power event. On some versions this can produce a brief visual
  refresh/flicker.
- Battery brightness scrolling prefers the Windows `ROOT\\WMI`
  `WmiMonitorBrightness` / `WmiMonitorBrightnessMethods` interface, pairs
  active value/method instances by `InstanceName`, and adjusts every matched
  internal brightness-capable display. It uses WMI's Automation-compatible
  integer types for method parameters, with the legacy `\\.\LCD` backlight
  IOCTL path as a fallback when WMI isn't usable.
- Windows 11 can keep the Input/language button visually empty until a
  credential text box is activated. The mod identifies the containing
  `LogonUX.InputSwitchUserControl` up front, so visibility/order settings do not
  depend on the inner button having been lazy-loaded yet. Dormant IME/Input
  slots collapse instead of leaving blank gaps when reordered. External spacing
  before a reordered Input/standalone-IME control is configurable and defaults
  to Automatic, derived from the native Power button's left margin so Windows
  10 and Windows 11 keep their own generation-specific spacing. An adjacent
  IME+Input pair is treated as one group, and the narrow IME-mode glyph has a
  separate visual-only X offset so it can be tightened without shrinking the
  native hit target.
- Windows 11 exposes the IME mode indicator as a separate Windows-owned
  `LogonUX.ImeModeIndicatorUserControl` with its own visibility/order token.
  The tested Windows 10 1809 and Windows 10 22H2 layouts have no separate
  IME-mode container; their language/IME state is represented by
  `LogonUX.InputSwitchUserControl` alone.
- On the tested Windows 10/11 layouts, the two auxiliary direct-button slots
  immediately before Network are exposed as `network-signin` and `disconnect`.
  Unknown extra native slots remain available as `native1`, `native2`, etc.
- Diagnostic logging is disabled by default. Normal logging keeps resolver,
  backend, layout, and error information concise. `Verbose diagnostics`
  enables the large native-button/XAML-tree traces used for reverse
  engineering and can write through either Windhawk logging or shared file
  logging. Shared-file logging defaults to
  `%PUBLIC%\Desktop\LogonUITweaks.log`; its path is
  configurable and the file isn't automatically rotated. Diagnostic XAML
  capture is independent, captures only the SystemProvider subtree, and
  defaults to `%PUBLIC%\Desktop`; its output directory is configurable.
- Transient `SystemProvider.Unloaded` events are treated as non-terminal:
  the injection session and its callbacks are retained and revalidated on the
  matching `Loaded` event. Callbacks are detached when a session is actually
  retired or during hot-unload. Duplicate PowerOptions lazy-load retries for
  the same SystemProvider instance are coalesced.
- Hot-load/reload recovery uses both queued and sent HWND messages plus
  GETMESSAGE/CALLWNDPROC rendezvous hooks, with a unique probe cookie for each
  attempt. It fans probes out to active/focused/fallback HWNDs and the thread
  queue, then performs bounded delayed rescans if a transient nested UI (such
  as the language/IME selector) still delays the first probe.
- Native Windows controls are never removed/reinserted merely to implement
  keyboard traversal. Visual order uses Grid.Column and keyboard order uses
  TabIndex, avoiding native Unloaded/Loaded side effects during hot-load and
  hot-unload.
- Saving settings requests a controlled Windhawk reload of the mod. This uses
  the same hot-unload-safe teardown path and ensures button visibility, order,
  renderer, placement, diagnostics, and interaction settings all take effect
  immediately on an already-running LogonUI.
