# LogonUI cold-start `"Preparing security options"` system buttons findings

Reviewed on 2026-12-20 against `local@logonui-tweaks` (`0.8.43`–`0.8.46`) on Windows 11 build `26200.6584` (`Windows.UI.Logon.dll` timestamp `0xF49AD882`, size `0x00402000`).

## Summary

Keeping the bottom-right system buttons (`statusScreen.keepOnLoading.systemButtons=1`) visible during the initial cold-start `Ctrl+Alt+Delete` `"Preparing security options"` screen (`DisplayFullScreenMessage`) is blocked by a Windows `LogonUI.exe` cold-start initialization limit, not by XAML ancestor visibility or `VisualState` storyboard hiding.

Because experimental fallback code in `0.8.43`–`0.8.46` could not overcome this Windows initialization limit, those fallback paths were reverted in `0.8.47` to keep `StatusScreen` clean, while keeping the `"Close LogonUI"` rename and `U+E711` icon.

## Evidence from live `LogonUITweaks.log` traces

### 1. Cold `Ctrl+Alt+Delete` (`"Preparing security options"`, `06:03:01`–`06:03:04`, `0.8.46`)

- `06:03:01.095`: Fresh `LogonUI.exe` process starts (`pid=18588`).
- `06:03:02.245`: `EnsureFrameKeepOnLoadingAttached` attaches to `LogonUX.Frame` (`2 keyframe(s)` patched on `DisplayFullScreenMessage`).
- `06:03:02.720` & `06:03:02.783`: Forcing `RequestCredentialUserControl` (`reqHolder`) visible lazily instantiates `RequestCredentialUserControl` and both of its `SystemProviderUserControl` instances (Landscape + Portrait), firing `SystemProviderUserControl::_OnLoaded`.
- `06:03:02.723` / `06:03:02.771`: `Root.RequestCredentialsViewModel` is `<null>`.
- `06:03:03.269`: Diagnostic check in `ApplyFrameKeepOnLoadingState` confirms every container in the ancestor chain is already `Visibility::Visible` (`0`) with zero storyboard visibility overrides needed:
  ```text
  StatusScreen: keepOnLoading reqCred exposed (state=DisplayFullScreenMessage reqHolderVis=0 reqCredVis=0 activeGridVis=0 sysVis=0 sysSize=0.0x0.0 overrideSbs=0)
  ```
- `06:03:02.727`, `06:03:02.784`, and `06:03:03.493`: `PowerOptions` remains `size=0.0x0.0` for the entire ~2.5 s `"Preparing security options"` phase.
- `06:03:04.781`: Once Windows finishes preparing security options and transitions `Frame` to `SecurityOptions`, `SecurityOptionsUserControl`'s `SystemProviderUserControl` loads with `PowerOptions geometry: size=40.0x40.0`, and `InjectVisual` succeeds immediately (even on the first `SystemProviderUserControl` whose own `DataContext` is `<null/unknown>`).

### 2. Subsequent `DisplayFullScreenMessage` in the same `LogonUI.exe` process (`06:03:07`)

- `06:03:07.167`: `LogonUI.exe` re-enters `DisplayFullScreenMessage` after `SecurityOptions` has already initialized `SysViewModel`.
- `06:03:07.287` (118 ms later): `AttachLayoutRetry` fires (`Lazy-loaded PowerOptions is now realized; retrying injection`), `PowerOptions` measures `40.0x40.0`, and the full bottom-right strip injects and renders **during** `DisplayFullScreenMessage`.

## Root cause

During the initial ~2 s cold-start `"Preparing security options"` screen right after `LogonUI.exe` launches, Windows has not yet initialized `SysViewModel` or the native system providers. As a result:

1. Every native button inside `RequestCredentialUserControl`'s `SystemProviderUserControl` (`PowerOptions`, Accessibility, Network, Input) remains `Visibility::Collapsed` (`0.0x0.0`) under its native data bindings, collapsing the entire `SystemProviderUserControl` to `0.0x0.0` even when `reqHolder`, `reqCred`, `activeGrid`, and `sysCtrl` are all `Visibility::Visible`.
2. `InjectVisual` intentionally waits for `PowerOptions` to realize (`ActualWidth > 0 && ActualHeight > 0`) before injecting mod buttons (Battery, Volume, Clock, Screenshot, Close LogonUI, Back) because it clones `PowerOptions`'s native style, glyph typography, margin, and parent `Grid` layout.
3. Forcing `PowerOptions` visible before `SysViewModel` is initialized would expose unbound/non-functional native controls.

## What still works during cold `"Preparing security options"`

- Global mod hotkeys registered on startup (`Print Screen`, `Ctrl+Shift+Alt+R` to Close LogonUI, `Ctrl+Shift+Alt+B/V/T`, etc.) are already active during `"Preparing security options"` (confirmed by `06:03:04.233` `Print Screen` capture).
- `statusScreen.keepOnLoading.systemButtons=1` continues to work on subsequent loading/status screens in the same `LogonUI.exe` session once Windows has initialized the system providers.
