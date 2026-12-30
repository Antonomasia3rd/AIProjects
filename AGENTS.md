# Shared checkout coordination

The user prefers one active checkout on `main`. Use the primary repository
checkout for ongoing work; do not create or switch to another branch/worktree
unless the user explicitly requests isolation or a concrete blocker requires it.
Use the repository root checkout on `main` as the primary workspace.

Multiple chats may use this directory. Recheck the branch and staged paths
immediately before committing. Coordinate overlapping files and branch changes
with the other active task. Stage only the task's own paths. Do not stash,
discard, commit or move another task's unfinished changes without authorization.

Preserve private `analysis/`, ignored builds, credentials and runtime settings.
Do not publish local artifacts as a substitute for an Actions build. Confirm
the exact workflow/source revision, tests, checksums and provenance before
describing a hosted release as successfully built or published.

Repository consolidation does not authorize native package, account, Startup,
hardware or LogonUI installation tests. Keep ordinary validation bounded and
inert unless the user has explicitly authorized the relevant integration.

# Native Windows behaviour

Every program and mod here that recreates or extends a Windows feature must
behave the way Windows itself does, or did for features Windows has since
removed. Examples: Windows 10 Tablet Mode's original behaviour, the buttons
and controls LogonUI Tweaks adds, and DesktopStub tiles that mimic an inbox
app such as Calendar or World Clock. Check the original first (the mounted
VHDX images of older Windows builds, the binaries and their PDBs) instead of
guessing, and do not substitute a look-alike when the native behaviour cannot
be reproduced; say so instead.

Anything Windows never did, such as an extra tray icon or context-menu item,
is non-native. Offer it only as an option and say that it is not Windows
behaviour: in its setting, or in the name of the settings category that holds
it, in which case the options inside need no label of their own. Non-native
extras are off by default, except in a mod whose purpose is to add them, such
as LogonUI Tweaks, where they may be on by default. Do not delete a non-native
extra the user relies on; turn it into such an option.

# Opt-in security across the repository

All user-facing security and hardening features (such as DPAPI encryption,
restrictive dialog/launcher blocks on Secure Desktop, or extra opt-in
ACL/process restrictions) must be **opt-in** across the entire repository—not
just `DesktopStub`—and never forced on by default. Mandatory privilege-boundary
invariants required to prevent LocalSystem elevation (such as LocalSystem
identity and trusted-owner/reparse checks in `SecureDesktopLauncher` (retired standalone donor; ported to Windhawk) and
`registry_notification_service.cs`) remain enforced. For example, in `local@logonui-tweaks.wh.cpp`,
the classic dialog launcher switches (`powercfg.cpl`, `SndVol.exe`,
`timedate.cpl` on Secure Desktop) must be **enabled by default** so restricting
them is an opt-in security choice.

# Windhawk architecture & future roadmap

- **Windhawk Marketplace & reviewer compliance (for all mods, whether published or local-only)**:
  - **Tool mods (`@include windhawk.exe`)**: Any mod that installs no function hooks (only tray icons, hotkeys, COM, overlays, `SetWinEventHook`, or `WH_KEYBOARD_LL`) must use the dedicated tool-mod pattern (`@include windhawk.exe` + `WhTool_*` callbacks + 1.7.3-compatible launcher snippet) instead of injecting into `explorer.exe`, and must handle `TaskbarCreated` to restore tray icons after Explorer restarts. Avoid Windhawk 2.0-only `#include <windhawk_tool_mod.h>` / `WhTool_ModEntryPoint` so Windhawk `1.6.1`/`1.7.3` builds remain compatible.
  - **Clean unload & init failure safety**: Never leave worker threads, hooks, timers, or windows running if `Wh_ModInit` returns `FALSE` (Windhawk does not call `Wh_ModUninit` on failed init). Track all subclassed windows explicitly (do not rely on `EnumThreadWindows`), guard hooks/callbacks with an unloading flag + drain, destroy windows (`!IsWindow`) before `UnregisterClass`, and register classes with the mod's own module handle rather than `GetModuleHandleW(nullptr)`.
  - **No persistent registry writes when hooks work**: Prefer in-memory read hooks over modifying the registry (since `Wh_ModUninit` does not run on crash/reboot/sign-out); if persistent state is unavoidable, store files under `Wh_GetModStoragePath` rather than `%APPDATA%`.
  - **Hotkeys, polling & UI polish**: Default global hotkeys must include `Win` (`Win+Shift+...` or `Win+Alt+Shift+...` recommended) so they never hijack app shortcuts, must avoid colliding with Windows built-ins and existing mods (e.g. `asus-tweaks` `Win+Shift+F/K/Esc`), and must document taken keys in the README, handle `RegisterHotKey` failure cleanly, keep `WH_KEYBOARD_LL` on a dedicated message-loop thread, avoid tight polling timers when event hooks work, keep custom dialogs per-monitor DPI-aware with Enter/Esc/Tab support, and verify builds pass `--arch all --strict`.
- **Shared Windhawk logic unification (implemented — 30/30 committed templates, including `touchpad-enhancements`)**: Common
  Windhawk mod infrastructure (`wh_hook_drain.h`, `wh_file_log.h`,
  `wh_pe_resolve.h`, `wh_hotkey_parse.h`) lives under `dependencies/WindhawkCommon/`, with
  single-file `.wh.cpp` monoliths generated from `legacy/WindhawkMods/src/` by
  `tools/BuildWindhawkMods.ps1` and enforced in CI via `-Check`.
- **Windhawk settings & logging consistency**:
  - Use YAML boolean switches (`true`/`false`) for on/off flags and `$options` dropdowns for multi-mode enums rather than raw `0`/`1` integers.
  - Do not add a redundant top-level "master enable" switch inside `// ==WindhawkModSettings==` (Windhawk itself enables/disables mods).
  - Do not add redundant per-mod DbgMini or generic "enable Windhawk logging" toggles; rely on Windhawk's built-in "enable mod logging" (`windhawk-cli.exe mod config set <id> loggingEnabled true` via `tools/CollectWindhawkLogs.ps1`) and keep only specialized opt-in diagnostics (such as Secure Desktop file logging or heavy dumps).
  - Local Windhawk install/manage operations MUST use `windhawk-cli.exe` directly (do not use or reference removed wrapper scripts).
- **Non-Windhawk configuration & translatable strings**: All non-Windhawk projects
  must keep both their configuration settings and user-facing strings (for easy
  translation) editable via `.ini` file, command-line arguments, and tray icon
  (plus project-appropriate IPC / named pipes where applicable).
- **Standalone-to-Windhawk conversions (roadmap)**: Consolidate standalone
  system-integration utilities into Windhawk mods so they interact directly
  with Windows system processes and avoid installing separate standalone
  apps/services. Planned candidates:
  - `AllowContentAboveLock` & `YourPhoneHideBanner` (**retired**; replaced by `local@notification-policy-tweaks.wh.cpp` via in-memory `NotificationController.dll` hooks).
  - `CharmTray` (**retired**; replaced by `local@charm-tray.wh.cpp` running as a dedicated `windhawk.exe` tool mod for Windows 8+ with global hotkeys).
  - `SecureDesktopLauncher` (**retired**; replaced by `secureDesktopAutoLaunch` in `local@winlogon-tweaks.wh.cpp` and `customLaunchers` in `local@logonui-tweaks.wh.cpp`).
  - `DesktopStub` (reimplement Windows 8/8.1 native Desktop live tile logic in `local@desktop-live-tile.wh.cpp` on newer Windows versions).
- **Multi-architecture Windhawk support (`x86` / `arm64`, ARM64 CI gate implemented)**:
  - Omitting `@architecture` targets `x86` + `x86-64` (and `arm64` on ARM64 Windows via Windhawk's `x86-64` compatibility rule). Pure Win32/COM or multi-arch-guarded mods (11 mods after `local@charm-tray` declares `x86-64`: `local@always-uiaccess`, `local@appsfolder-unhide-hidden-apps`, `local@center-window-geometry`, `local@explorer-tweaks`, `local@keep-session-audio-playing`, `local@notification-policy-tweaks`, `local@old-error-reporting`, `local@powershell-clickfix-guard`, `local@snipping-tool-border-fix`, `local@window-lock-band`, `local@windows-nt-alt-tab-restoration`) omit `@architecture` so `x86`, `x86-64`, and `arm64` build and test automatically.
  - Strictly x64-only binary patchers with no ARM64 symbol fallback (`local@ep-camera-osd-fix`) declare `@architecture amd64` so Windhawk skips ARM64. Mods with x64 PE/unwind fast paths and symbol/fallback paths (`local@asus-tweaks`, `local@audio-session-mute-observer`, `local@colored-running-indicators`, `local@energy-saver-fixes`, `local@logonui-tweaks`, `local@startup-apps-scheduler`, `local@windows-10-tablet-mode-restoration`, `local@winlogon-tweaks`) guard x64-only unwind/opcode code under `#if defined(_M_AMD64) || defined(__x86_64__)` so ARM64 builds cleanly and falls back to symbols/Win32 paths; adding native x86/AArch64 offline decoders verified against Winbindex x86/WoW64 + `m417z/winbindex-data-arm64` remains queued.
  - ARM64 CI verification: `tools/TestWindhawkModsCompile.ps1` supports `-IncludeArm64`, `-ArchFilter`, and static checks for unguarded x64 unwind APIs on ARM64 targets; `.github/workflows/build-windows.yml` runs `test-windhawk-mods-arm64` on GitHub's native `windows-11-arm` runner and gates `prepare-release-versions` and `auto-release` on it.
- **Automated UI testing (implemented — 6/6 hosted GUI apps, required CI gate)**:
  - GitHub-hosted Windows runner (`windows-2022` in `.github/workflows/build-windows.yml` `test-windows-ui-smoke`) runs inside an interactive desktop session and enforces required Win32/WinForms/UI Automation smoke tests + screenshot artifact captures (gating `auto-release` and `desktopstub-draft-beta`) for `DesktopStub` settings/profile dialogs, `ADBController`, `PhotoCollage`, `TaskSchedulerMigration`, `YouTubeMusicMigrate`, and `ChromeProfileCounter` (`DNSAutoUpdate` is a background tray daemon whose only WinForms prompt is a live DNS-change confirmation dialog).
  - Hardware GPU/DWM (`dwm-3d-experiment`, `metrolist-dwm-backdrop`), Secure Desktop/LogonUI/Winlogon (`logonui-tweaks`, `windows-11-lockapp-styler`, `winlogon-tweaks`), and physical input/LED hardware (`touchpad-touch-gestures`, `asusblink` (retired standalone donor; consolidated into `DesktopStub`)) require local or interactive self-hosted runner testing.

# DesktopStub versions

Only the major part of a DesktopStub version ever changes: every version is
`N.0.0.0`, and a build that needs a new version takes the next unused major.
Never raise the minor, build or revision part, for betas, local candidates or
anything else. 27.0.0.1-27.0.0.8 were used before this rule was written down;
subsequent versions use the next unused major (28.0.0.0, 29.0.0.0, ...).
`BuildDesktopStub.cmd` refuses any other custom version.

# File search, CI, and session continuity

Inside this repository, prefer indexed Git or fast text search tools (`git ls-files`,
`git grep`, `rg`) over recursive directory scans.

Check gitignored `AGENTS.local.md` in the repository root at session start if
present for machine-local tool paths, indexed search endpoints (for searching
outside the repository such as Desktop, `%TEMP%`, mounted Windows images, or
system files), and host-specific instructions. Keep durable session notes,
findings trackers, and off-screen test harnesses inside the repository's
gitignored `analysis/` directory (such as `analysis/session-notes/` and
`analysis/logonui-tweaks/`) rather than external tool or `%TEMP%` folders so
new sessions can pick up directly from the repository.

In the owner's solo checkout, after committing verified changes on `main`,
push directly to `origin/main` so GitHub Actions CI runs as part of testing,
then check the triggered workflow run (for example with `gh` CLI). Only skip
pushing if the user explicitly asks to keep a commit local.
