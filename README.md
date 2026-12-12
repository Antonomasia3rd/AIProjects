# AIProjects

Small Windows utility projects and experiments. Stable project/build folders live
at the repository root and under `legacy/`, preserving their existing product
and release names. Reusable modules and product implementation bodies live under
`dependencies/`; project-local source composes them through includes, metadata,
or declarative policy.

DesktopStub can manage a wallpaper tile and six source tiles through one resident
and tray icon, plus optional media actions and folder galleries. See
[gallery setup](docs/gallery-setup-2026-10-15.md) and
[multiple-tile setup](docs/multiple-tiles-2026-10-14.md) for
pinning, accounts, stacked RSS and the remaining Windows acceptance checks.
The [current rework status](docs/CURRENT_STATUS.md) distinguishes completed
repairs from remaining findings and legacy migrations.

## Projects

| Folder | Runtime | Purpose |
| --- | --- | --- |
| `legacy/AllowContentAboveLock` | C# tray app; optional manual service | Current-user notification policy with shared INI/CLI/tray/Startup controls. |
| `legacy/ADBController` | C++ Win32 GUI app | Direct ADB-over-TCP TV controller that keeps the ADB server running while switching selected TVs. |
| `legacy/CharmTray` | C++ Win32 tray app | Windows 8/8.1 tray launcher for Search, Share, Start, Devices, and Settings charms. |
| `legacy/ChromeProfileCounter` | C# desktop utility | Shared INI/CLI/configuration tray and per-user Startup; explicit, confirmed Chrome profile-counter repair. |
| `DesktopStub` | C++ Win32 tray app | Live Tile source engine: wallpaper/images/media artwork, folder galleries, RSS, custom text, SMTC, Notes, Discord and indicator sources. Also a loose Appx registrar. See `docs/content-engine.md`. |
| `legacy/discord-ha-bot-starter` | Node.js / TypeScript | Discord bot with independent gateway/voice leadership, watchdog and offline reliability fixtures. Standalone legacy application; not a native overlay or DesktopStub provider. |
| `legacy/Minecraft-Bedrock-AFK` | Node.js | Bedrock AFK/protocol experiments with bounded diagnostic capture and offline world/shutdown fixtures. Standalone legacy application. |
| `legacy/DNSAutoUpdate` | C# DNS updater | Keeps selected Windows DNS Server A records aligned with current server IPv4 addresses. |
| `legacy/PhotoCollage` | C# console app | Creates a simple JPEG grid/collage from images in a folder. |
| `legacy/SecureDesktopLauncher` | Shared configuration tray + manual native tools | INI/CLI/tray/Startup controls; explicit service/password actions preserve secure-desktop launching. |
| `legacy/TaskSchedulerMigration` | C# Task Scheduler utility | Re-registers scheduled tasks from an old SID to a new user/account. |
| `legacy/WindhawkMods` | Windhawk C++ mods | Source-only local mods; see the folder's catalog for all 24 local mods and alternative source variants. Windhawk retains its own settings/loading model. |
| `legacy/WindhawkMods/LockScreenWin10` | Windhawk research mod | Windows 10 lock-screen styling and XAML investigation sources. |
| `legacy/YourPhoneHideBanner` | C# tray app; optional manual service | Suppresses the current user's Phone Link banners/sounds with shared INI/CLI/tray/Startup controls. |
| `legacy/YouTubeMusicMigrate` | C# configuration app + PowerShell worker | Shared INI/CLI/tray/Startup; explicit library operations preserve the typed script parameters. |

## Prebuilt Releases

Prebuilt Windows binaries are published automatically through GitHub Releases for projects that produce binaries.

Release tag families:

| Change scope | Release tag family |
| --- | --- |
| Any built project | `<Project>-vN`, for example `DesktopStub-v1`, `CharmTray-v1`, or `ADBController-v1` |
| Shared workflow/repository files changed | one release per built project, each in that project's `<Project>-vN` family |
| Manual workflow run with `All` selected | one release per built project, each in that project's `<Project>-vN` family |

The `DesktopStub` release contains `DesktopStub.exe`, `DesktopStubLiveTileBroker.exe`, and `DesktopStubTileLauncher.exe`; the release family is still `DesktopStub-vN` so it matches the folder and repository project name.

GitHub Actions workflow artifacts are also available from each workflow run. GitHub downloads each workflow artifact as an archive, but the artifact payload and release assets are direct project files rather than project-created release ZIPs. SHA256 checksums are written to the workflow summary and to release notes instead of being uploaded as separate `.sha256` files.

Published binaries are unsigned. Windows SmartScreen or antivirus tools may warn on first run; verify the release-note SHA256 hash or build from source if preferred.

## Build

Common prerequisites:

- Windows 10/11 for most projects.
- Windows 8 or 8.1 for `legacy/CharmTray`.
- .NET Framework compiler at `C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe` for C# projects.
- Visual Studio Build Tools with the C++ workload for MSVC projects.
- Android Platform Tools for `legacy/ADBController` at runtime (`adb.exe` is not bundled).
- `dnscmd.exe` for `legacy/DNSAutoUpdate` on Windows DNS Server systems.

Build all Windows binary artifacts:

```cmd
.github\scripts\build-windows.cmd
```

`legacy/WindhawkMods` contains source-only `.wh.cpp` files that are imported, compiled,
and loaded by Windhawk. They are not built by the repository Windows workflow.
An installed Windhawk compiler can validate both x64 and x86 sources with
`legacy\WindhawkMods\TestWindhawkMods.cmd`.

RSS, DiscordRPC, NowPlayingTile, RealTimeNotesDeskband, asusblink and capsblink are integrated
DesktopStub sources. Their standalone build/release entries and duplicate app
hosts have been removed; shared native engines and explicit profile imports
remain under `dependencies`. Their history remains in git. See
[migration instructions](docs/donor-retirement-2026-10-11.md) and
[the content guide](docs/content-engine.md). Updating this source does not
uninstall an older binary, unregister a deskband/package, or remove an existing
Startup entry on your computer. Migrate your chosen configuration first and
disable the old app explicitly before enabling the same hardware source.

Useful build options:

```cmd
rem Skip one or more projects.
.github\scripts\build-windows.cmd /skip:ADBController,DNSAutoUpdate

rem Skip DesktopStub.
.github\scripts\build-windows.cmd /skip:DesktopStub

rem Skip CharmTray.
.github\scripts\build-windows.cmd /skip:CharmTray
```

Run repository validation and smoke checks:

```cmd
tools\TestSharedBaseline.cmd
tools\TestLegacyUtilities.cmd
tools\TestRegistryNotificationServices.cmd
.github\scripts\Validate-ProjectMap.cmd
.github\scripts\Test-WorkflowProjectSelection.cmd
.github\scripts\Invoke-PolicyWarnings.cmd
.github\scripts\Test-ReadmeConsistency.cmd
.github\scripts\Smoke-WindowsBuild.cmd
```

For interruption-safe source validation on a local Windows machine, PowerShell 7
`tools\TestContentIntegration.ps1` compiles only. Add `-Run` to custom-scan each
fixture before a bounded inert run. It uses synthetic profiles, accounts, media
and hardware backends; it does not register packages, change real Startup entries
or contact accounts/devices. Portable CMake tests also run on Linux in CI without
WSL. Actual Windows 8/8.1/10 shell appearance and real device/account behavior
remain separate acceptance checks.

DesktopStub's offline composition/save phase can also run independently:

```cmd
.github\scripts\Smoke-WindowsBuild.cmd --projects DesktopStub --desktopstub-phase content
```

This selected phase does not replace the default full smoke. The full exact glyph
suite currently reproduces a four-pixel medium-caption discrepancy; evidence and
the bounded diagnostic probe are in [the renderer audit](docs/audit-render-determinism.md).

The Windows workflow project metadata lives in `.github/project-map.json`. Keep that map, `.github/workflows/build-windows.yml`, `.github/scripts/build-windows.cmd`, and this README in sync when adding or removing projects that produce Windows artifacts. Validation checks selector options, upload conditions, artifact names, declared artifact payload paths, and build-script artifact recording before building.

`.github/source-project-map.json` separately records dependency ownership and
check paths for script products without Windows binary releases. They remain
subject to the repository's configuration and consolidation requirements.

Each project README also lists direct build commands for that project. Generated outputs belong in project `build` folders and are ignored by git. If a compiler cannot overwrite a running EXE, close that program and rerun the build.

## Safety

Several tools intentionally modify system state:

- registry-notification services write user-hive settings and report diagnostics through the Windows Event Log/debug output; privileged services do not create sidecar logs;
- `legacy/DNSAutoUpdate` adds and removes exact DNS A records in its managed allowlist;
- `legacy/SecureDesktopLauncher` can launch processes as `LocalSystem` on secure desktops;
- `legacy/TaskSchedulerMigration` re-registers matching scheduled tasks;
- Appx helpers register or unregister loose development packages.

Read the project README before running a tool, use an elevated shell where documented, and use `-WhatIf` or `--what-if` for tools that support preview mode.

## Repository direction and current gaps

Implementation belongs in `dependencies/`; project folders should supply entry points, resources and values. DesktopStub is the reference implementation, with defects fixed before its behavior is shared. Moving entire app bodies into product-named includes is only an intermediate migration step.

Every app should expose consistent INI, CLI and tray settings. Ordinary startup must use the current user's `shell:startup` folder. Packaged startup may use Windows StartupTask and needs its own clearly named control. Windhawk mods are an explicit exception and stay under legacy with their host-managed settings/startup. Remaining application gaps are recorded; [the product surface inventory](docs/PRODUCT_SURFACES.md) and [persistent audit](docs/REWORK_AUDIT.md) list concrete gaps and validation evidence.

Ease of setup takes priority. Additional DPAPI, path/hash checks and other security enforcement should be opt-in, after functional issues are resolved. Some existing programs still enforce protection automatically; their READMEs identify that current behavior instead of presenting it as the desired rule. Review privileged tools carefully: writable executable/configuration locations can let another process control code run with elevated rights, and portable plaintext credentials can be read by anyone with file access. Use existing protection where suitable, restrict access to sensitive files, and avoid running privileged features you do not need.

DesktopStub-style quoted INI assignments are the shared compatibility format, and native/managed parsers now share dialect fixtures. Sidecar configuration/logs remain common defaults; this is not a blanket prohibition on other explicitly configured storage. Preserve existing data and explain migration behavior. Earlier generated rules requiring a maintainer pause for every format/storage/OS integration change were retired by the maintainer on 2026-09-08.

Tracked files are source, build scripts, templates/manifests and documentation. Generated files remain ignored. GitHub Actions builds Windows binaries and portable C++ tests; local results and OS-specific test limitations are in the audit.

## License

This repository is released under the [0BSD license](LICENSE). You can use, copy, modify, and distribute it for any purpose, with or without fee.
