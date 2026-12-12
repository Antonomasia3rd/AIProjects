# ChromeProfileCounter — Developer Reference

Technical details for CLI options, INI keys, repair internals, and tests. For user instructions, see [README.md](README.md).

## Architecture

- Implementation lives in `dependencies/ChromeProfileCounter`; this folder holds metadata, `ChromeProfileCounter.example.ini`, build scripts, and the compatibility `ChromeProfileCounter.ps1` wrapper.
- Direct `ChromeProfileCounter.exe` usage needs no PowerShell scripts or external DLLs.

## CLI & INI Settings

```powershell
.\build\ChromeProfileCounter.exe --ini .\personal.ini --configure-only --set 'UserDataDirectory=D:\Browsers\Chrome' --set 'BackupDirectory=Counter Backups'
.\build\ChromeProfileCounter.exe --ini .\personal.ini --show-config
.\build\ChromeProfileCounter.exe --set-counter 8 --yes
.\build\ChromeProfileCounter.exe --first-free
```

- `UserDataDirectory` (default: local Chrome `User Data` folder; relative values resolve from the INI folder).
- `BackupDirectory` (default: `Profile Counter Backups`; relative values resolve from `UserDataDirectory`).
- `RunAtStartup` (`0` default; launches `--tray --ini <profile>` from `shell:startup`, never a repair action).
- `--yes` confirms one-shot `--set-counter` or `--auto-fix` only; cannot be combined with Startup/tray/config flags.

## Repair Internals & Validation

- Patches only the counter's digit span with strict JSON validation, replacing `Local State` via temp file + `File.Replace` (UTF-8 without BOM) while preserving the exact replaced file as a backup.
- CI test entry: `tools\TestChromeProfileCounter.cmd` (local staged builds: `tools\BuildChromeProfileCounterEngineTests.cmd` and `tools\BuildChromeProfileCounterAppTests.cmd`).
