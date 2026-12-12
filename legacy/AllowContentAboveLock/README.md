# 🔔 AllowContentAboveLock

Keeps Windows notification entries configured to allow content above the lock screen for your signed-in account.

## 🚀 Quick Start

1. Download from [GitHub Releases](https://github.com/Antonomasia3rd/AIProjects/releases/tag/AllowContentAboveLock-v1) or build from source.
2. Run `AllowContentAboveLock.exe` from any normal user folder (no administrator rights needed).
3. Right-click the tray icon and open **Settings** to toggle enforcement, logging, or **Run at sign-in** (`shell:startup`).

## 💡 Good to Know

- Turning `Enabled` off stops watching, without reverting registry values that were already updated.
- Closing the tray icon stops the watcher cleanly.
- Settings are stored in `AllowContentAboveLock.ini` beside the app (you can also manage them via CLI with `--help`, `--show-config`, `--enable`, `--disable`, and `--startup`).

## ⚠️ Safety

Modifies your current user's Windows notification registry settings. An optional legacy all-user `LocalSystem` Windows service mode also exists and requires administrator privileges and a protected Program Files install—stop/uninstall any old service before switching to tray mode.

## 🛠️ Build & Developer Docs

Build with the built-in .NET Framework compiler:

```cmd
BuildAllowContentAboveLock.cmd
```

For the legacy all-user Windows service install, CLI options, and runtime internals, see **[DEVELOPER.md](DEVELOPER.md)**.
