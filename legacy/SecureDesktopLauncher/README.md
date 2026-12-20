# 🔒 SecureDesktopLauncher

Launches selected programs on the Windows secure desktop (such as `WinSta0\Winlogon`), with an optional password-gated launcher and a configuration tray app. For Windhawk replacements without running a separate service, see `secureDesktopAutoLaunch` in **[Winlogon Tweaks](../WindhawkMods/local@winlogon-tweaks.wh.cpp)** (`0.6.0+`, automatic session-event launching) and `customLaunchers` in **[LogonUI Tweaks](../WindhawkMods/local@logonui-tweaks.wh.cpp)** (`0.8.40+`, interactive sign-in screen buttons).

## 🧩 Components

- **`SecureDesktopLauncherControl.exe`** — Tray/CLI configuration editor for managing profiles safely as your normal user.
- **`SecureDesktopLauncher.exe`** — Manual Windows service that launches configured programs as `LocalSystem` on matching desktops/sessions.
- **`SecureDesktopPasswordLauncher.exe`** — Optional password-gated launcher that starts a target only after password verification and cleans up child processes on close.

## 🚀 Quick Start

1. Download from [GitHub Releases](https://github.com/Antonomasia3rd/AIProjects/releases/tag/SecureDesktopLauncher-v1) or build from source.
2. Run `SecureDesktopLauncherControl.exe` to create or edit a configuration draft (`SecureDesktopLauncher.example.ini` is included as a template).
3. Copy the native helpers and your INI into an administrator-controlled folder under `C:\Program Files\SecureDesktopLauncher\`, then install and start the service from an elevated prompt:
   ```cmd
   "C:\Program Files\SecureDesktopLauncher\SecureDesktopLauncher.exe" install
   sc start SecureDesktopLauncher
   ```
4. If using the password gate, set its password from a normal desktop with `SecureDesktopPasswordLauncher.exe set-password`.

## ⚠️ Safety & Privileges

This tool intentionally runs configured programs as **`LocalSystem`** on interactive/secure desktops. It requires administrator rights to install and **refuses to run** unless the executables, INI files, launch targets, and working directories live in protected Program Files / Windows locations without user write access or reparse points.

## 🛠️ Build & Developer Docs

Build all three executables on Windows (Visual Studio Build Tools C++ + .NET Framework):

```cmd
build_control.cmd
build_launcher.cmd
build_password_launcher.cmd
```

For full `[General]` / `[Program:*]` / password-gate INI keys, user filters, path-validation rules, threat model notes, and source checks, see **[DEVELOPER.md](DEVELOPER.md)**.
