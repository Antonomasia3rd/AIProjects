# PhotoCollage — Developer & CLI Reference

Full parameter list, persistent profile behavior, and tray details. For quick start, see [README.md](README.md).

## Architecture

- `PhotoCollage.cs` is an assembly-metadata overlay; implementation lives in `dependencies\PhotoCollage\photo_collage_app.cs` and shares `managed_profile.cs` and `managed_configuration_tray.cs` with `TaskSchedulerMigration`.

## Parameters

- `-InputFolder`: folder scanned recursively (case-insensitive deterministic order; skips inaccessible dirs/reparse points and excludes the output file).
- `-OutputFile`: `.jpg`, `.jpeg`, `.png`, or `.bmp` destination (atomic temp-file replace).
- `-Cols` (default `5`), `-MaxImages` (default `25`), `-JpegQuality` (`1`–`100`, default `80`), `-MaxCanvasMegapixels` (`1`–`1024`, default `100`).
- `-LogFile`: default `PhotoCollage.log` beside the executable.
- `--ini <path>`, `--set Settings.Key=Value` (requires `--configure-only`), `--configure-only`, `--show-config`, `--tray`, `--startup` / `--no-startup`, `--help`, `--version`.

## Persistent Profiles & Tray

```cmd
PhotoCollage.cmd --ini "D:\Profiles\weekend.ini" --set Settings.Cols=6 --set Settings.MaxImages=36 --configure-only
PhotoCollage.cmd --ini "D:\Profiles\weekend.ini" --show-config
```

- Relative paths stored inside an INI resolve from the INI's folder; `--set` without `--configure-only` is rejected so config edits cannot trigger an image job.
- `PhotoCollage.exe --tray --ini "PhotoCollage.ini"` opens the configuration-only tray; `RunAtStartup` manages a `shell:startup` shortcut for `--tray --ini`.
