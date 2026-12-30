# WindhawkMods — Developer & Validation Reference

Detailed build checks, LogonUI Tweaks test history, `LockScreenWin10` variants, and hook safety notes. For the mod catalog and usage, see [README.md](README.md).

## LogonUI Tweaks Notes

- Historical alpha5g notes and inert tests: [LogonUITweaksResources/LogonUiTweaksCandidate.md](LogonUITweaksResources/LogonUiTweaksCandidate.md)
- Version history: [LogonUITweaksResources/Changelog.md](LogonUITweaksResources/Changelog.md)
- Settings migration script for 0.7.0+: `LogonUITweaksResources/MigrateSettings-0.7.ps1`
- x64-only (x86/ARM64 PE unwind resolver paths are not supported). Verified via `BuildLogonUiTweaks.ps1`, inert startup/rollback/status checks, off-screen XAML island harnesses, and PDB-backed `LogonResolve` checks across Windows 10/11 builds (`10240`..`28000`). Real LogonUI visual checks for 0.8.26–0.8.28 features remain separate acceptance checks.

## LockScreenWin10 Variants

[LockScreenWin10/README.md](LockScreenWin10/README.md) retains alternative builds and upstream input sources that share mod IDs with top-level files (`lockapp-xaml-dumper`, `windows-11-lockapp-styler`, `windows-11-notification-center-styler`). Do not enable duplicate IDs together.

## Local Syntax Checks

- `TestWindhawkMods.cmd` runs source guard checks and invokes `tools/TestWindhawkModsCompile.ps1` (requires PowerShell 7 `pwsh`), which compiles and links all `*.wh.cpp` mods for their declared target architectures using Windhawk's bundled `clang++.exe` and checks for MSVCRT-incompatible format specifiers (override Windhawk install path with `WINDHAWK_DIR`).
- Review findings across all mods: [docs/luna-windhawk-review-2026-11-13.md](../../docs/archive/luna-windhawk-review-2026-11-13.md).

## Hook Safety Internals

- `always-uiaccess`: requires Windhawk running as a service (`SeTcbPrivilege` for `TokenUIAccess`); binds requests to requesting process/child image and publishes immutable settings snapshots atomically.
- `window-lock-band`: captures `explorer.exe`'s IAM key to move allowlisted windows between bands; its optional `CreateWindowInBand`/`Ex` override (merged from `window-band-preference`) only hooks processes listed in its exact `createInBandTargetProcesses` list (empty list installs no hooks; does not change tokens/permissions).
- `appsfolder-unhide-hidden-apps`: compares extra PIDLs via AppsFolder to avoid duplicates.
- `snipping-tool-border-fix`: scoped to `SnippingTool.exe`; returns `E_NOTIMPL` for `DWMWA_EXTENDED_FRAME_BOUNDS`.
- Keep filenames aligned with their `// @id` header (e.g. `local@keep-session-audio-playing.wh.cpp` for `keep-session-audio-playing`) so Windhawk compiles them directly from `ModsSource`.

## Marketplace & Reviewer Compliance Checklist

- **Tool mods over `explorer.exe` injection**: Mods without function hooks must target `@include windhawk.exe` using the 1.7.3-compatible `WhTool_*` launcher snippet (not 2.0-only `<windhawk_tool_mod.h>`) and handle `TaskbarCreated` for tray icons.
- **Lifecycle & unload safety**: Clean up all threads/windows/handles if `Wh_ModInit` returns `FALSE` (`Wh_ModUninit` is skipped); drain hooks on unload; track subclassed windows explicitly; destroy helper windows before `UnregisterClass` using the mod's own `HINSTANCE`.
- **Storage & registry**: Avoid persistent registry writes when in-memory hooks suffice; store mod data under `Wh_GetModStoragePath`, not `%APPDATA%`.
- **Input, performance & UI**: Default global hotkeys must include `Win` (`Win+Shift+...` or `Win+Alt+Shift+...` recommended) and document taken keys in the README; isolate `WH_KEYBOARD_LL` on a dedicated message-loop thread; prefer event hooks over tight `SetTimer` polling; keep custom UI per-monitor DPI-aware with keyboard navigation (`IDOK`/`IDCANCEL`, `WS_TABSTOP`); avoid raw vtable slot patching.
- **Submission gates**: Single `mods/<mod-id>.wh.cpp` (no `local@` prefix), accurate README with screenshots/GIFs on `i.imgur.com` or `raw.githubusercontent.com` for UI mods, `@github` matching PR author, unique bumped `@version`, and clean builds on Windhawk `1.6.1`, `1.7.3`, and `2.0.0-beta.1` (`--arch all --strict`).
