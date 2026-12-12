# AIProjects

A collection of lightweight Windows utilities, Start menu Live Tile tools, and Windhawk mods.

## Featured Project

### [DesktopStub](DesktopStub/README.md) (`DesktopStub`)
A Windows tray app that powers Start menu Live Tiles—live desktop wallpapers, multi-tile photo galleries, RSS feeds, Now Playing media info, world clocks, Google/ICS calendars, Gmail previews, prayer times, battery stats, Discord activity, game notes, and custom app launchers—all from one lightweight app.

> **Note:** Native Live Tiles require Windows 10's Start menu or a Windows 11 Start replacement that supports Live Tiles. See the [DesktopStub guide](DesktopStub/README.md) for quick-start steps.

## Utilities & Legacy Projects

| Project | Folder | What it does |
| --- | --- | --- |
| [ADBController](legacy/ADBController/README.md) | `legacy/ADBController` | Lightweight GUI remote for controlling Android TVs over ADB-over-TCP. |
| [AllowContentAboveLock](legacy/AllowContentAboveLock/README.md) | `legacy/AllowContentAboveLock` | Keeps Windows lock-screen notification content enabled for the current user. |
| [CharmTray](legacy/CharmTray/README.md) | `legacy/CharmTray` | Windows 8/8.1 system tray launcher for Search, Share, Start, Devices, and Settings charms. |
| [ChromeProfileCounter](legacy/ChromeProfileCounter/README.md) | `legacy/ChromeProfileCounter` | Repairs Chrome's local profile numbering counter when profiles get out of sync. |
| [DNSAutoUpdate](legacy/DNSAutoUpdate/README.md) | `legacy/DNSAutoUpdate` | Keeps selected Windows DNS Server A records in sync with the server's current IPv4 addresses. |
| [PhotoCollage](legacy/PhotoCollage/README.md) | `legacy/PhotoCollage` | Command-line tool that turns a folder of images into a JPEG photo grid. |
| [SecureDesktopLauncher](legacy/SecureDesktopLauncher/README.md) | `legacy/SecureDesktopLauncher` | Launches selected apps on the Windows secure desktop (with optional elevated service helpers). |
| [TaskSchedulerMigration](legacy/TaskSchedulerMigration/README.md) | `legacy/TaskSchedulerMigration` | Re-registers Windows Scheduled Tasks from an old user SID to a new account. |
| [YourPhoneHideBanner](legacy/YourPhoneHideBanner/README.md) | `legacy/YourPhoneHideBanner` | Hides Phone Link notification banners and sounds for the current user. |
| [YouTubeMusicMigrate](legacy/YouTubeMusicMigrate/README.md) | `legacy/YouTubeMusicMigrate` | Helper app for migrating YouTube Music library items. |
| [WindhawkMods](legacy/WindhawkMods/README.md) | `legacy/WindhawkMods` | Collection of 24 source-only C++ mods for [Windhawk](https://windhawk.net/), including Windows 10/11 lock-screen and Start/taskbar tweaks. |
| [LockScreenWin10](legacy/WindhawkMods/LockScreenWin10/README.md) | `legacy/WindhawkMods/LockScreenWin10` | Windhawk Windows 10 lock-screen styling and XAML research mod. |
| [discord-ha-bot-starter](legacy/discord-ha-bot-starter/README.md) | `legacy/discord-ha-bot-starter` | Standalone Node.js / TypeScript high-availability Discord bot. |
| [Minecraft-Bedrock-AFK](legacy/Minecraft-Bedrock-AFK/README-PATCHED.md) | `legacy/Minecraft-Bedrock-AFK` | Standalone Node.js Minecraft Bedrock AFK client and protocol utilities. |

## Downloading & Running

- **Prebuilt Windows apps:** Download the latest binaries from [GitHub Releases](../../releases). Each built project has its own `<Project>-vN` release family (for example `DesktopStub-v1`, `CharmTray-v1`, or `ADBController-v1`).
- **Windhawk mods:** Files in `legacy/WindhawkMods` are source-only `.wh.cpp` mods—import and compile them directly inside Windhawk.
- **Unsigned binaries:** Published executables are unsigned, so Windows SmartScreen or antivirus tools may prompt on first launch. Every release includes SHA256 checksums in its release notes so you can verify downloads, or you can build from source.
- **Former standalone tools:** `RSS`, `DiscordRPC`, `NowPlayingTile`, `RealTimeNotesDeskband`, `asusblink`, and `capsblink` are now built into `DesktopStub`. See the [migration guide](docs/donor-retirement-2026-10-11.md) if you are upgrading from an older standalone version.

## Safety

Several utilities intentionally modify Windows settings, DNS records, scheduled tasks, registry values, or loose AppX packages:

- Read each project's README before running it.
- Use an elevated shell only where a project explicitly requires it.
- Use preview mode (`-WhatIf` or `--what-if`) first when supported.

## Building & Developing

Most Windows binaries can be built in one command on Windows (requires Visual Studio Build Tools with C++ and the built-in .NET Framework `csc.exe`):

```cmd
.github\scripts\build-windows.cmd
```

For full build options, repository architecture, CI workflows, validation scripts, and contributor/agent documentation, see **[docs/DEVELOPMENT.md](docs/DEVELOPMENT.md)** (and [AGENTS.md](AGENTS.md) for agent workspace rules).

## License

Released under the [0BSD license](LICENSE). You can use, copy, modify, and distribute it for any purpose, with or without fee.
