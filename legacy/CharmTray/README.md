# 🪟 CharmTray

A lightweight Windows 8+ system tray launcher for the Charms flyouts: **Search**, **Share**, **Start**, **Devices**, and **Settings**. For an in-process `explorer.exe` Windhawk port, see **[Charm Tray](../WindhawkMods/local@charm-tray.wh.cpp)**.

> **Windows 8 or newer:** Runs on Windows 8, 8.1, 10, and 11 where the underlying `CLSID_ImmersiveShell` / `ICharmFlyout` / `ISettingsPane` COM interfaces remain available.

## 🚀 Quick Start

1. Download from [GitHub Releases](https://github.com/Antonomasia3rd/AIProjects/releases/tag/CharmTray-v1) or build from source.
2. Run `CharmTray.exe`.
3. Click or right-click the tray icon to open any charm, toggle logging, or enable **Run at sign-in** (`shell:startup`).

## 💡 Good to Know

- Creates `CharmTray.ini` and `CharmTray.log` next to the executable on first run.
- Supports CLI flags like `--help`, `--version`, `--ini <path>`, `--startup`, `--no-startup`, `--logging`, `--reload`, and `--exit`.
- **Safety / limitations:** Uses undocumented Windows 8.1 (`6.3.9600`) shell COM interfaces (`CharmBar.exe` / `twinui.dll`), which may break across shell updates. On Windows 8.0 (`6.2.9200`), `twinui.dll` does not expose the Windows 8.1+ flyout COM IIDs, so **Start** works natively and **Settings** requires enabling `NonNativeSettingsFallback=1`. Runs as your normal user without administrator rights.

## 🛠️ Build

Requires Visual Studio Build Tools (C++):

```cmd
legacy\CharmTray\BuildCharmTray.cmd
```

*(Syntax-only check: `legacy\CharmTray\BuildCharmTray.cmd check`.)*
