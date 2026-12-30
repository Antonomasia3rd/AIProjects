# DesktopStub Developer & Technical Reference

This document contains build flags, source layout, developer test suites, AppX manifest compatibility, Live Tile delivery internals, and the full CLI/INI reference for contributors and agents. For the user-facing guide, see [README.md](README.md).

See also:
- [Current topology](../docs/DESKTOPSTUB_TOPOLOGY.md)
- [Independent tile schema & migration](../docs/tile-instances-2026-10-20.md)
- [Settings & UX follow-up](../docs/archive/desktopstub-settings-ux-2026-10-24.md)
- [Profile architecture & CLI](../docs/desktopstub-profile-architecture-2026-10-25.md)
- [Appearance settings](../docs/tile-appearance-2026-10-15.md)
- [October 26 beta guide](../docs/archive/desktopstub-beta-2026-10-26.md) & [legacy migration evidence](../docs/archive/desktopstub-legacy-upgrade-2026-10-26.md)
- [Smoke isolation and validation](../docs/archive/audit-smoke-safety.md)

## Build System & Flags

Run the build script once:

```cmd
DesktopStub\BuildDesktopStub.cmd
```

The script ignores legacy command-line arguments (`win8`, `win81`, `broker`, `helpers`, `background`, `experiments`, `all`, `check`) and always builds the same stable target set:

```text
DesktopStub\build\DesktopStub.exe
DesktopStub\build\DesktopStubLiveTileBroker.exe
DesktopStub\build\DesktopStubTileLauncher.exe
```

### Compiler & Optimization Options
- Normal builds optimize host, broker, and built-in provider objects with `/O2 /fp:precise`. Set `DESKTOPSTUB_OPTIMIZE=0` for an unoptimized diagnostic build.
- Named builds keep generated headers/resources and objects in `build/obj/<host-name>`. `/bigobj` accommodates template-heavy Windows headers without adding runtime files or DLLs.
- The experimental background-task DLL remains in the source tree for research and is intentionally excluded from the default one-command build.

### Versioning Policy
- One version is embedded into both EXEs, the generated AppX manifest, startup diagnostics, the tray menu, and `--version`.
- By default, `BuildDesktopStub.cmd` reads local `DesktopStub-vN` Git tags and builds the next major version as `N.0.0.0`. Only the major part ever changes (`BuildDesktopStub.cmd` rejects any custom version whose minor, build, or revision part is non-zero).
- Set `DESKTOPSTUB_REFRESH_TAGS=1` to fetch tags from `origin` before a local build (does not force-update or prune local tags).
- Set `DESKTOPSTUB_VERSION=18.0.0.0` and `DESKTOPSTUB_RELEASE_TAG=DesktopStub-v18` for an explicit custom version without fetching.
- CI artifacts-only beta builds follow the same rule with a `-beta` tag (starting at `DesktopStub-v28-beta (28.0.0.0)` because earlier betas/local candidates used `27.0.0.1`–`27.0.0.8`).

### Template Reuse & Hardware Provider Stripping
- Parameterize names for baseline reuse with `DESKTOPSTUB_PRODUCT_NAME`, `DESKTOPSTUB_HOST_EXE_NAME`, `DESKTOPSTUB_BROKER_EXE_NAME`, and `DESKTOPSTUB_RELEASE_TAG_PREFIX`. Ordinary spaces are allowed in product/output names (rejected in `DESKTOPSTUB_RELEASE_TAG_PREFIX`); shell metacharacters, `%`, `!`, and quotes are rejected. Host/broker executable names must be plain filenames, not paths.
- To compile a host without raw-hardware providers (`CapsBlink` and `AsusBlink`):
  ```cmd
  set DESKTOPSTUB_ENABLE_HARDWARE_SOURCES=0
  DesktopStub\BuildDesktopStub.cmd
  ```
  The host retains INI/CLI/tray compatibility and reports an unavailable-source status if selected. No INI value can re-enable omitted code; rebuild with `DESKTOPSTUB_ENABLE_HARDWARE_SOURCES=1` (default) to restore them.

## Developer Checks

```cmd
DesktopStub\TestDesktopStubSource.cmd
tools\TestContentRuntime.cmd
```

- `TestDesktopStubSource.cmd` runs source contracts, portable content scheduling/configuration tests, geometry tests, preset XML tests, and the GDI+ renderer harness (writing a PNG contact sheet under `DesktopStub/build/tile-render-smoke`).
- `tools/TestContentRuntime.cmd` exercises host content snapshots and Win32 menu dispatch with a temporary INI (including an inert `DESKTOPSTUB_ENABLE_HARDWARE_SOURCES=0` build) without calling the app entry point or registering packages.
- Portable C++ tests run with CMake on Windows/Linux/macOS without WSL.
- Default binary smoke tests copy inputs into a temp directory and run offline commands only. Real package/resident integration is excluded unless `--allow-package-integration` is passed in a disposable Windows test environment.

## Source Layout

`DesktopStub.cpp` is the main host translation-unit entry point. Shared baseline helpers come through `dependencies\desktop_app_baseline.h`, and DesktopStub-owned implementation fragments live under `dependencies\DesktopStub`:

- `ga_core.inc`: low-level file, text, INI, and process-output helpers.
- `ga_config_defaults.inc`: runtime globals and generated INI/string defaults.
- `ga_command_line.inc`: command-line parsing and saved INI setting changes.
- `ga_ui_logging.inc`, `ga_ui_state.inc`, `ga_logging_core.inc`: logging, console, INI wrappers, and UI state.
- `ga_manifest.inc`: built-in manifest defaults, XML helpers, and generated manifest output.
- `ga_ui_strings.inc`: localized string loading, defaults validation, and format-token checks.
- `ga_runtime_helpers.inc`: runtime option parsing, DPI scale helpers, cleanup policy, and rename dialog.
- `ga_wallpaper.inc`: wallpaper and fit/DPI detection.
- `ga_image.inc`: GDI+ image generation and PNG saving.
- `tile_text_layout.h`: pure region-selection math for `[TileText]` with zero Windows/GDI+ dependency (tested standalone by `DesktopStub/tools/TileTextLayoutTests.cpp`).
- `ga_registration.inc`: Appx registration and PowerShell fallback handling.
- `ga_generation.inc`: asset generation, polling, and shutdown coordination.
- `ga_live_tile.inc`, `ga_live_tile_templates.inc`: Live Tile notification updates and Windows 8.1 preset-catalog XML fragments.
- `ga_rss_feed.inc`: data-only RSS/Atom provider.
- `ga_tray.inc`, `ga_tray_helpers.inc`, `ga_tray_menu.inc`, `ga_tray_dispatch.inc`: tray helpers, menu construction, and command dispatch.
- `ga_app.inc`: window procedure and startup/shutdown lifecycle.
- `ga_livetile_broker_app.inc`: packaged WinRT Live Tile broker (`LiveTileBroker.cpp` wrapper).
- `ga_livetile_background_task_dll.inc`: disabled experimental background-task DLL (`LiveTileBackgroundTask.cpp` wrapper).

## Generated & Runtime Files

Generated files live under `DesktopStub\build` (ignored by Git). Sidecars derive from `{ProductRuntimeBaseName}` (`DesktopStub` by default):

- `{ProductRuntimeBaseName}.exe`, `{ProductRuntimeBaseName}LiveTileBroker.exe`, `DesktopStubTileLauncher.exe`
- `{ProductRuntimeBaseName}AppxStub.exe` (legacy fallback mode only)
- `{ProductRuntimeBaseName}LiveTileTask.dll` (only if manually built for the disabled background-task experiment)
- `{ProductRuntimeBaseName}.ini`, `{ProductRuntimeBaseName}.log`, `{ProductRuntimeBaseName}.appxactivation.log`
- `{ProductRuntimeBaseName}.livetile.pending.xml`, `{ProductRuntimeBaseName}.livetile.clear`
- `AppxManifest.xml`, `Assets\*`, `obj\`
- Optional profile-scoped `.lnk` in the current user's `shell:startup` folder

## Single-Instance Identity & Runtime Internals

- **Product-scoped single-instance policy:** `--ini <path>` gives alternate INI instances separate single-instance scope. DesktopStub also keeps the runtime product/exe base in the mutex/message/window identity, so copied or renamed baseline projects do not accidentally signal each other even if they are pointed at the same explicit INI.
- **Default log location:** DesktopStub keeps the default log beside the executable even when `--ini` points elsewhere (preserving portable behavior); an explicit `[Settings] LogPath` overrides it.
- **Poll baseline on failure:** The wallpaper poller updates its internal baseline after a failed poll-triggered generation attempt to avoid repeated regeneration loops when registration fails after asset generation.
- **Atomic INI & Startup commits:** CLI settings commit as one all-or-nothing batch under shared locks. Startup shortcut changes roll back if the matching INI commit fails.

## Live Wallpaper Capture & Memory Management

```ini
[Settings]
"LiveWallpaperCapture" = "0"
"LiveWallpaperCaptureDelayMs" = "2500"
"LiveWallpaperCaptureRefreshMs" = "10000"
"LiveWallpaperCaptureScreenFallback" = "0"
"LiveWallpaperCaptureStartupRefreshMs" = "1000"
"LiveWallpaperCaptureStartupRefreshDurationMs" = "0"
```

- Built-in capture scans non-icon `WorkerW` desktop-host trees without calling `SystemParametersInfo` or `IDesktopWallpaper::SetWallpaper`. Snapshots are written below `%TEMP%\<current-exe-base>\`.
- The live-wallpaper capture path does not look for a specific process name. It scans only non-icon `WorkerW` desktop-host windows and accepts visible monitor-sized child windows inside those `WorkerW` trees as candidates. If a WorkerW-hosted child renderer returns a black frame from `PrintWindow`, it falls back to the same non-icon `WorkerW` parent and rejects blank/black frames rather than generating a black tile. Enable `LiveWallpaperCaptureScreenFallback=1` only for debugging or as an explicit unsafe workaround.
- **Low-memory wallpaper decode:** Large static wallpapers are scaled via WIC before GDI+ (`WallpaperDecodeLowMemory=1`, `WallpaperDecodeMaxLongEdge=0` auto). Center/Tile modes keep full-size decode unless `WallpaperDecodeMaxLongEdge` is set explicitly.
- **Idle memory trimming:** Enabled by default (`TrimWorkingSetOnIdle`, `CompactCrtHeapOnIdle`, `KeepGdiPlusLoaded`, `IdleTrimIntervalMs`).
- **Generated asset cache:** Enabled by default with full PNG CRC/IDAT/IEND validation; slideshow sibling pre-cache is off by default (`--generated-asset-precache`).

## Manifest Target Compatibility & Live Tile Delivery

- `AppxManifestTarget=Windows10` is the default (Desktop Bridge manifest with `TargetDeviceFamily`, `Windows.FullTrustApplication`, `runFullTrust`).
- Legacy compatibility targets for Start Screen simulator experiments:
  - `Windows81`: `m2` 2013 extensions, `Square150x150Logo`, `Square30x30Logo`, `TileSquare150x150Image`, `TileWide310x150Image`, `TileSquare310x310Image`.
  - `Windows8`: unprefixed `VisualElements`, `TileSquareImage` / `TileWideImage` (no 310x310 large binding).
  - For Windows 8/8.1 targets, `DesktopStubLiveTileBroker.exe` is the default WinRT broker (`Win8LiveTileBrokerApp=1`). Set `Win8LiveTileBrokerApp=0` to fall back to `DesktopStubAppxStub.exe`. `Win8LiveTileBackgroundTask=0` and `Win8LiveTileOopHelper=0` remain disabled by default.
- **Delivery modes (`ExperimentalLiveTileUpdate`):** `Auto`, `LiveTile` (`1`), or `Registration` (`0`). Fresh defaults use **Registration/Main** (`Delivery.PrimaryRegistration=Separate` retains separate-package registration). Switching modes queues one asset regeneration and Appx re-registration; `LiveTileRelaunchOnSwitch` (`--live-tile-relaunch-on-mismatch`) guards cold starts from Start when static icon refresh has not yet completed.
- **Windows 10 XML styles (`LiveTileTemplateStyle`):** `Adaptive` (default) or `Windows81Preset` (version-4 Windows 10 XML with Windows 8 fallback names).
- **Branding (`LiveTileBranding`):** `Auto` (`NameAndLogo` for Adaptive, `Name` for Windows81Preset), `None`, `Logo`, `Name`, `NameAndLogo`.
- **Notification payload limit (`Compatibility.PayloadLimit` / `[Settings] LiveTilePayloadLimit`):** `Disabled` (default; Windows 11 build 26200 accepts up to 25,599 bytes) or `5KB` (keeps notification XML ≤ 5,000 UTF-8 bytes by trimming alt-text, blank lines, text length ≥ 24 chars, rows, then largest tile sizes; logs before/after sizes).

## Legacy Tile Text Overlay & Testing

Older global `[TileText]` profiles (independent tiles use `[Tile.<id>]` instead) bake text into PNGs in Registration/Win8 modes using native template geometry:
- Medium: `TileSquareText02` or `TileSquareBlock` (single caption line: `Text` if set, else `SecondaryText`).
- Wide: `TileWideImageAndText02` or `TileWideBlockAndText02`.
- Large: `ImageAndTextOverlay02`.
- Small tiles and logos do not support text.

**Wide badge mapping:** `TileWideBlockAndText02` has three text slots: a wrapped left text field, the numeric block value, and a short caption beneath it. DesktopStub maps `Text`, `BadgeText`, and `SecondaryText` to those slots respectively, both in native Windows 10 preset XML and in the baked static overlay.

Standalone portable layout test:

```sh
g++ -std=c++17 -Wall -Wextra -I dependencies/DesktopStub -o /tmp/TileTextLayoutTests DesktopStub/tools/TileTextLayoutTests.cpp
/tmp/TileTextLayoutTests
```

## Typed CLI / INI Reference

Independent tiles use `[Tiles] Instances=...` and `[Tile.<id>]` sections via the same typed CLI/INI contract:

```cmd
DesktopStub.exe --configure-only --set "Tile.releases.RssFeed.FeedUrl=https://mods.windhawk.net/releases.atom" --set "Tile.releases.RssFeed.UpdateIntervalSeconds=900"
```

### RSS Keys (`[Tile.<id>] RssFeed.*`)

| Key | Default | Meaning |
| --- | --- | --- |
| `FeedUrl` | empty | HTTP or HTTPS feed URL. |
| `UserAgent` | DesktopStub RSS user agent | Request User-Agent header. |
| `UpdateIntervalSeconds` | `900` | Fetch interval (60–86400s). |
| `MaxItems` | `5` | Max parsed entries (1–20). |
| `HttpTimeoutSeconds` | `20` | Total HTTP budget (5–120s). |
| `MaxFeedBytes` | `2097152` | Response limit (64 KiB–16 MiB). |

### Tile Text Keys (`[Tile.<id>]`)
`TextPreset` (`Default`, `RssHeadlines`, `Custom`), `TextStyle`, `TextSecondaryStyle`, `TextBadgeStyle`, `TextWrap`, `TextMaxLines`, `TextSecondaryMaxLines`, `TextBadgeMaxLines`, `TextAlign`, `TextStacking`, `TextGapLines`.

### Prayer Times Keys (`[Tile.<id>] PrayerTimes.*`)
`City`, `Country`, `Method` (`Auto`), `School` (`0`), `ShowSunrise` (`1`), `ShowTimetable` (`1`), `NextIncludesSunrise` (`0`), `TwentyFourHour` (`0`).

### Notification & Gallery Keys (`[Settings]`)
`NotificationApi=Auto|Balloon|Toast`, `NotifyOnOperations=1`, `NotifyOnPinProgress=1`, `NotifySourceErrors=1`, `NotifyGalleryChanges=1`, `NotificationProgressIntervalMs=750` (250–60000), `AutoUnpinRemovedGalleryTiles=1`, `ConfirmUnpinRemovedGalleryTiles=0`.

### Full CLI Flag List
- Core: `--help`/`-h`/`/?`, `--version`/`-v`, `--ini <path>`, `--set Section.Key=Value`, `--settings`, `--exit`/`--quit`, `--once`, `--generate`/`--generate-now`, `--render-only`, `--configure-only`, `--regenerate-manifest`, `--wallpaper <path>`, `--no-monitor`, `--profile <id>`, `--profile-manager`, `--profile-list`, `--setup-desktop`.
- Startup & UI: `--startup`/`--no-startup`, `--packaged-startup`/`--no-packaged-startup`, `--tray`/`--no-tray`, `--console`/`--no-console`, `--logging`/`--no-logging`, `--notifications`/`--no-notifications`.
- Memory & Cache: `--trim-working-set-on-idle`/`--no-...`, `--compact-crt-heap-on-idle`/`--no-...`, `--keep-gdiplus-loaded`/`--no-...`, `--low-idle-memory`/`--no-...`, `--idle-trim-interval <ms|off>`, `--wallpaper-decode-low-memory`/`--no-...`, `--wallpaper-decode-max-long-edge <px|auto>`, `--generated-asset-cache`/`--no-...`, `--generated-asset-precache`/`--no-...`, `--generated-asset-cache-max <n>`, `--generated-asset-precache-max <n>`.
- Registration & Live Tile: `--powershell`/`--com-registration`, `--live-tile`/`--no-live-tile`/`--live-tile-auto`, `--live-tile-mode Auto|Registration|LiveTile`, `--live-tile-template Adaptive|Windows81Preset`, `--live-tile-adaptive`/`--live-tile-windows81-preset`, `--live-tile-branding Auto|None|Logo|Name|NameAndLogo`, `--live-tile-relaunch-on-mismatch`/`--no-...`, `--manifest-target Windows10|Windows81|Windows8`, `--manifest-win10`/`--manifest-win81`/`--manifest-win8`, `--win8-broker`/`--no-win8-broker`, `--win8-background-task`/`--no-...`, `--win8-oop-helper`/`--no-...`.
- Wallpaper & Assets: `--detect <method>`, `--live-wallpaper-capture`/`--no-...`, `--live-wallpaper-screen-fallback`/`--no-...`, `--live-wallpaper-delay <ms>`, `--live-wallpaper-refresh <ms|once>`, `--live-wallpaper-startup-refresh <ms|off>`, `--live-wallpaper-startup-refresh-duration <ms|off>`, `--scales auto|all|100,125,150,200,400`, `--asset Name=0|1`.
- Legacy Content/Overlay: `--content-source Wallpaper|RssFeed`, `--rss-feed-url`, `--rss-user-agent`, `--rss-update-interval`, `--rss-max-items`, `--rss-http-timeout`, `--rss-max-feed-bytes`, `--tile-text`, `--tile-text-secondary`/`--tile-subtext`, `--tile-text-badge`/`--tile-badge`, `--tile-text-enable`/`--tile-text-disable`/`--tile-text-clear`/`--tile-text-secondary-clear`/`--tile-text-badge-clear`.

## Release Publishing Notes

`DesktopStub` file/product versions and default `AppxManifest.xml` versions derive from the `DesktopStub-vN` release tag family. If reusing this baseline under new output names, update `.github/project-map.json`, `.github/workflows/build-windows.yml`, and `.github/scripts/build-windows.cmd` together.
