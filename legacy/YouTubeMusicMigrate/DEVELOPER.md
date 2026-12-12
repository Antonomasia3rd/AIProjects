# YouTubeMusicMigrate — Developer & CLI Reference

Full CLI options, legacy compatibility, identity import rules, and test suites. For user setup, see [README.md](README.md).

## Architecture

- Implementation lives in `dependencies/YouTubeMusicMigrate`. `BuildYouTubeMusicMigrate.cmd` builds `build\YouTubeMusicMigrate.exe` and copies required PowerShell 5.1 worker scripts into `build\`.
- `youtube_music_tidy.ps1` retains all 47 original parameters plus `-IniFile` and forwards typed explicit values to the compiled frontend.

## CLI & INI Settings

```powershell
.\build\YouTubeMusicMigrate.exe --help
.\build\YouTubeMusicMigrate.exe --ini .\personal.ini --configure-only --set 'DataRoot=D:\Music Tidy' --set BatchSize=20
.\build\YouTubeMusicMigrate.exe --ini .\personal.ini --show-config
.\build\YouTubeMusicMigrate.exe --ini .\personal.ini --tray
.\build\YouTubeMusicMigrate.exe --ini .\personal.ini --startup
.\build\YouTubeMusicMigrate.exe --ini .\personal.ini --menu
.\build\YouTubeMusicMigrate.exe --ini .\personal.ini --run --arg ReportOnly=1
```

- All 47 worker parameters are editable in `[Settings]`, `--set`, and the tray editor (arrays use JSON, e.g., `AdditionalNonMusicPlaylistIds=["playlist-a"]`).
- Additional settings: `DataRoot`, `RunAtStartup` (`0` default; `shell:startup` shortcut launches `--tray --ini`), `ImportLegacyIdentity` (`1` default; imports missing legacy JSON identity once on first explicit worker run, then flips to `0`).
- `QuietRequests=1` overrides `TraceRequests=1`; `--menu` refuses `NoInteractive=1`.
- `--configure-only` rejects Startup changes; use `--startup`/`--no-startup` or the tray checkbox.

## Tests & Cleanup

- CI test entry: `tools/TestYouTubeMusicMigrate.cmd` (local compile-only fixture: `tools/BuildYouTubeMusicFrontendTests.cmd`). PowerShell and CTest suites cover all 47 parameter types, explicitness, identity writeback, and single-worker locking offline.
- The cleanup script previews archiving legacy state/reports (`-Apply` moves them to timestamped subfolders without deleting auth headers or active caches).
