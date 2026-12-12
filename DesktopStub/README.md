# 🪟 DesktopStub

**DesktopStub** turns Windows Start menu tiles into live widgets—wallpapers, photo galleries, RSS feeds, Now Playing music, clocks, calendars, Gmail, prayer times, battery stats, Discord, game notes, and custom app shortcuts—all from one tray app.

> **Note:** Live Tiles require **Windows 10's Start menu** or a Windows 11 Start replacement that supports Live Tiles. The default Windows 11 Start menu [does not display Live Tiles](https://learn.microsoft.com/en-us/windows/uwp/launch-resume/chaseable-tile-notifications).

## 🚀 Quick Start

1. Extract `DesktopStub.exe`, `DesktopStubLiveTileBroker.exe`, and `DesktopStubTileLauncher.exe` together into a permanent folder.
2. Run `DesktopStub.exe`. It creates `DesktopStub.ini` next to the app and registers the default **Desktop** wallpaper tile. *(If Windows blocks registration, enable **Developer Mode** in Windows Settings and refresh from the tray.)*
3. Open Start's **All apps** list and pin **Desktop** to Start. Right-click the tray icon and choose **Settings...** or **Tiles > Add tile...** to customize or add more tiles.

## 🧩 Features

- 🖼️ **Wallpaper & Live Wallpaper** — Tracks your wallpaper, slideshow, DPI, and fit mode, or captures snapshots from live wallpaper apps (like Lively or Wallpaper Engine) without changing your real wallpaper.
- 📂 **Photo Galleries** — Turn any photo folder into multiple independent Start tiles (**Tiles > Photo galleries > Set up gallery...**).
- 📰 **RSS & Atom Feeds** — Add as many independent feeds as you want, each with its own schedule and layout (**Source settings**).
- 🎵 **Now Playing** — Shows current media info, album art, and playback indicators.
- 📅 **Clock, Calendar & Gmail** — World clocks, local `.ics` or Google Calendar, and Gmail previews.
- 🕌 **Prayer Times** — Calculated daily prayer times and countdowns via [AlAdhan](https://aladhan.com/prayer-times-api) (no API key required).
- 🔋 **Battery, Discord & Game Notes** — Battery health/runtime, Discord status, and HoYoLAB/WuWa game notes.
- ⚙️ **App Launchers, Quick Actions & Plugins** — Custom shortcut tiles, one-click media actions, plus **CapsBlink** and **ASUS** indicator plugins.

## 💡 Good to Know

- **Multiple profiles:** Use **Application > Profiles...** to run separate setups with their own settings and tray icons.
- **Run at sign-in:** Off by default; turn it on anytime from the tray menu.
- **Privacy & safety:** Runs as your normal user (no admin needed), registers loose AppX packages for your Start tiles, and keeps caches and settings local beside your INI file. Closing the app clears active Live Tile notifications while keeping your pins and settings.

## 🛠️ Building & Developer Docs

Build from source on Windows (Visual Studio Build Tools with C++):

```cmd
DesktopStub\BuildDesktopStub.cmd
```

For command-line flags, INI keys, source layout, manifest compatibility, and tests, see **[DEVELOPER.md](DEVELOPER.md)**.
