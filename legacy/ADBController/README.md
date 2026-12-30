# 📺 ADB TV Controller

A lightweight Windows remote control with a foreground window and an optional tray icon for Android TV and Google TV devices over ADB-over-TCP.

## 🚀 Quick Start

1. Install **Android Platform Tools** (`adb.exe` is not bundled). Place `adb.exe` and its DLLs next to `ADBController.exe`, add it to `PATH`, or pick it via **... > Choose ADB executable...** in the app.
2. Enable **USB/Network Debugging** on your TV and accept the authorization prompt on first connect.
3. Run `ADBController.exe`, pick or add a TV (IP/hostname, default port `5555`), and click **Connect**.

## 🧩 Features

- Remote controls (power, home, back, volume, mute), device switching, screenshots (saved to `Screenshots/`), and an interactive ADB shell.
- Reuses the running ADB server when switching TVs without killing or restarting it.
- Supports dark/light/auto themes, optional tray icon, multiple `--ini` profiles, and optional sign-in startup (`shell:startup`).
- **Command line:** Scriptable via CLI (run `ADBController.exe --help` for `--target`, `--connect`, `--home`, `--reboot --yes`, and `--configure-only`).

## ⚠️ Safety

ADB can control your TV, run shell commands, and capture screenshots—only authorize devices you trust and avoid exposing ADB on untrusted networks.

## 🛠️ Build

Requires Windows 10+ and Visual Studio Build Tools (C++):

```cmd
legacy\ADBController\BuildADBController.cmd build-only
```

For architecture notes and test limitations, see [docs/audit-adb-controller.md](../../docs/archive/audit-adb-controller.md).
