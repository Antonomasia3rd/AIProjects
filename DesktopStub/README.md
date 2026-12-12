# DesktopStub

**DesktopStub** is a lightweight Windows tray app that turns Start menu tiles into live, customizable widgets—showing your desktop wallpaper, photo galleries, RSS feeds, Now Playing music, clocks, calendars, Gmail, prayer times, battery stats, Discord activity, game notes, and custom app shortcuts from a single process.

> **Windows 11 note:** Native Live Tiles require **Windows 10's Start menu** or a Windows 11 Start replacement that supports Live Tiles. The default Windows 11 Start menu [does not display Live Tiles](https://learn.microsoft.com/en-us/windows/uwp/launch-resume/chaseable-tile-notifications).

## Quick Start

1. **Extract all files together** into a permanent, writable folder (keep `DesktopStub.exe`, `DesktopStubLiveTileBroker.exe`, and `DesktopStubTileLauncher.exe` in the same folder).
2. **Run `DesktopStub.exe`** normally as your Windows user. On first launch it creates `DesktopStub.ini` beside the executable and registers the default **Desktop** wallpaper tile.
3. **Pin to Start:** Open Start's **All apps** list, find **Desktop**, and pin it to Start (Medium, Wide, or Large). Keep DesktopStub running in the tray to update your tiles.
4. **Customize or add tiles:** Right-click the tray icon and choose **Settings...** (or **Tiles > Add tile...**) to add more tiles, adjust appearance, or open **All tile contents...** to preview everything in one window.

*If Windows refuses initial registration, check the error message and make sure **Developer Mode** or app sideloading is enabled in Windows Settings, then refresh Desktop from the tray.*

## What You Can Add

Each tile you create via **Tiles > Add tile...** has its own source, appearance, text layout, click action, and refresh schedule:

- **Desktop Wallpaper & Live Wallpaper:** Automatically tracks your static wallpaper, slideshow, DPI, and fit mode. Optionally captures still frames from live wallpaper apps (such as Lively or Wallpaper Engine) without overwriting your real Windows wallpaper.
- **Photo Galleries:** Use **Tiles > Photo galleries > Set up gallery...** to turn a folder of photos into 1–1,024 independent photo tiles. Each tile gets its own non-overlapping pool of images (keep `DesktopStub.ini` and its `.gallery-ledger` file together so image ownership persists). See the [gallery setup guide](../docs/gallery-setup-2026-10-15.md).
- **RSS / Atom Feeds:** Add as many independent RSS tiles as you like—each with its own feed URL, refresh interval, and headline/summary layout (**Source settings > RSS or Atom feed URL**).
- **Now Playing (Media):** Shows current playback info, album art, player icon, and optional repeat/shuffle indicators.
- **Clock & World Clocks:** Independent local or world-clock tiles.
- **Calendar & Gmail:** Calendar tiles support local `.ics` files or Google sign-in (using your own Google Cloud Desktop OAuth client). **Add tile > Mail** supports Gmail / Google Workspace (headers by default; snippets require read-only permission). See the [account & notification setup guide](../docs/calendar-accounts-prayer-notifications-2026-10-24.md).
- **Prayer Times:** Enter your city/country and local calculation method under **Source settings** (powered by [AlAdhan](https://aladhan.com/prayer-times-api), no API key needed). Shows the next prayer countdown and optional full daily timetable.
- **Battery:** Shows charge percentage, status, runtime, capacity, wear, and a configurable critical-battery view. See the [battery guide](../docs/battery-live-tiles-2026-10-25.md).
- **Discord & Game Notes (HoYoLAB / WuWa):** Connect saved accounts with guided in-app sign-in to show game resource/activity notes or Discord status.
- **App Launchers & Quick Actions:** Pin custom shortcuts to apps, folders, documents, or URLs with custom artwork, plus one-click media **Quick Actions**.
- **Indicator Plugins:** Independent **CapsBlink** and **ASUS** indicator utilities live under **Plugins** in the tray menu.

## Customizing Appearance, Profiles & Notifications

- **Tile appearance & text:** Open **Tiles > (your tile) > Appearance** to pick solid/transparent backgrounds, custom colors, or name/logo branding, and **Text size, wrapping and layout** to adjust headline/summary layouts and wrapping.
- **Live Tile vs. Registration mode:** Fresh installs use **Registration** for the primary Desktop tile. To switch the primary tile to native Live Tile notifications, choose **Set up main Live Tile host...** in the tray (or run `DesktopStub.exe --setup-desktop`).
- **Multiple profiles:** Use **Application > Profiles...** (or `--profile-manager`) to run separate isolated residents with their own INIs, accounts, and tray icons. Launching `DesktopStub.exe` a second time also offers to create a fresh profile by default.
- **Notifications:** Choose `Auto`, `Balloon`, or `Toast` under **Application > Notifications > Notification style**. Healthy background refreshes stay quiet; failures, gallery changes, and bulk pin progress can be toggled individually.
- **Run at sign-in:** Enable startup from the tray (or `--startup` for a `shell:startup` shortcut, or `--packaged-startup` for a Windows startup task when running packaged on Windows 10). Startup is off by default.

## Common Command-Line Options

Settings passed on the command line are saved to `DesktopStub.ini`, the same file used by the tray menu:

| Option | What it does |
| --- | --- |
| `--settings` | Open the native Properties/Settings window. |
| `--once` | Generate tile assets once and exit. |
| `--generate` | Force an immediate refresh and keep running. |
| `--wallpaper <path>` | Generate tiles from a specific image file. |
| `--ini <path>` | Use a separate INI configuration file. |
| `--set Section.Key=Value` | Set and save any INI setting (e.g. `--set "Tile.releases.RssFeed.FeedUrl=https://..."`). |
| `--configure-only` | Save requested settings to the INI without starting the app. |
| `--startup` / `--no-startup` | Add or remove the current user's Startup-folder shortcut. |
| `--profile-manager` | Open the Profile Manager (`--profile-list` lists profiles). |
| `--exit` | Ask the running instance to close gracefully. |
| `--help` / `--version` | Show command-line help or embedded version info. |

For the complete list of CLI flags, INI keys, RSS/Prayer/Notification keys, and Windows 8/8.1 compatibility switches, see **[DEVELOPER.md](DEVELOPER.md)** and the [independent tile guide](../docs/tile-instances-2026-10-20.md).

## Safety & Privacy

- **AppX registration:** DesktopStub registers loose development AppX packages for the current user (no administrator elevation is required, though Windows Developer Mode/sideloading policy may apply).
- **Local data & accounts:** Sign-in sessions, `.prayer-cache`, and `.gallery-ledger` stay local beside your profile. Fresh private browser sessions are used by default for game sign-ins unless you opt in to remembering a session.
- **Clean shutdown:** By default, closing DesktopStub gracefully clears active Live Tile notifications while preserving your pins, images, and settings.

## Building from Source & Developer Docs

Building from source requires Windows with Visual Studio Build Tools (C++ workload):

```cmd
DesktopStub\BuildDesktopStub.cmd
```

This builds `DesktopStub\build\DesktopStub.exe` and `DesktopStub\build\DesktopStubLiveTileBroker.exe`. Close any running instance before rebuilding so the compiler can overwrite the binaries.

For source layout, build flags, developer checks, manifest compatibility, Live Tile delivery internals, and the full CLI/INI reference, see **[DesktopStub/DEVELOPER.md](DEVELOPER.md)**.
