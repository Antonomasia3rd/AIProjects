# 📋 Changelog

Prebuilt Windows binaries are published under project-scoped GitHub Release tags (`<Project>-vN`, such as `DesktopStub-vN`, `TaskSchedulerMigration-vN`, or `ADBController-vN`).

- `DesktopStub-vN` bundles `DesktopStub.exe`, `DesktopStubLiveTileBroker.exe`, and `DesktopStubTileLauncher.exe`.
- Older releases with downloads are preserved so users can compare versions or roll back if needed.

## Unreleased

### 🪟 DesktopStub
- Consolidated `RSS`, `DiscordRPC`, `NowPlayingTile`, `RealTimeNotesDeskband`, `asusblink`, and `capsblink` into DesktopStub as independent tiles and plugins (retired their standalone releases; see [migration guide](docs/donor-retirement-2026-10-11.md)).
- Added independent multi-tile instances (unlimited RSS feeds, photo galleries, clocks, Google/ICS calendars, Gmail, prayer times, battery, Discord, game notes, and custom app launchers) with a native **Settings...** window and **Profile Manager**.
- Added optional Live Tile text overlays, Windows 8.1 preset-template XML mode, configurable branding, and optional 5 KB payload limiting for older Windows 10 builds.
- Added low-memory wallpaper decoding, generated asset caching, idle memory trimming, and built-in WorkerW live wallpaper capture.

### 🧩 WindhawkMods
- Expanded the local mod catalog to 29 source-only C++ mods (retiring the diagnostic `four-finger-touch-probe` mod in favor of `touchpad-touch-gestures`), including **LogonUI Tweaks**, **Windows 10 Tablet Mode restoration**, **LockScreenWin10**, **Always UIAccess**, **ExplorerPatcher camera notice fix**, **Snipping Tool Border Fix**, and **Metrolist DWM Backdrop**.

### 🧰 Repository & CI
- Consolidated shared native and managed helpers under `dependencies/` with consistent INI, CLI, tray, and per-user `shell:startup` behavior across utilities.
- Rewrote root, DesktopStub, and legacy READMEs into concise user guides and split technical/agent references into `docs/DEVELOPMENT.md` and per-project `DEVELOPER.md` files.
- Parallelized Windows CI test jobs (`test-windows-core` and `test-windows-content`) alongside `build-windows`, added build provenance attestation, and skipped unnecessary rebuilds on docs-only and `[ci-artifacts-only]` commits.
