# 🔕 YourPhoneHideBanner

Hides Phone Link notification banners and sounds for your signed-in Windows account.

## 🚀 Quick Start

1. Download from [GitHub Releases](https://github.com/Antonomasia3rd/AIProjects/releases/tag/YourPhoneHideBanner-v1) or build from source.
2. Run `YourPhoneHideBanner.exe` from any normal user folder (no administrator rights needed).
3. Right-click the tray icon and open **Settings** to toggle enforcement, logging, or **Run at sign-in** (`shell:startup`).

## 💡 Good to Know

- Turning `Enabled` off stops watching without reverting registry values that were already changed.
- Closing the tray icon stops the watcher cleanly.
- Settings are stored in `YourPhoneHideBanner.ini` beside the app (also editable via CLI: `--help`, `--show-config`, `--enable`, `--disable`, `--startup`).

## ⚠️ Safety

Modifies your current user's Windows notification registry entries for Phone Link. An optional legacy all-user `LocalSystem` Windows service mode also exists and requires administrator privileges and a protected Program Files install—stop/uninstall any old service before switching to tray mode.

## 🛠️ Build & Developer Docs

Build with the built-in .NET Framework compiler:

```cmd
BuildYourPhoneHideBanner.cmd
```

For the legacy all-user Windows service install, CLI options, and runtime internals, see **[DEVELOPER.md](DEVELOPER.md)**.
