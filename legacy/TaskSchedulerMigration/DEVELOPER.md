# TaskSchedulerMigration — Developer & CLI Reference

Full parameters, persistent `--ini` profiles, configuration tray, and safety internals. For quick start, see [README.md](README.md).

## Architecture & Tests

- `TaskSchedulerMigration.cs` is an assembly-metadata overlay; implementation lives in `dependencies\TaskSchedulerMigration\task_scheduler_migration_app.cs` (sharing `managed_profile.cs` and `managed_configuration_tray.cs` with `PhotoCollage`).
- Run local unit guardrails: `TestTaskSchedulerMigration.cmd`.

## Persistent Profiles & Tray

```cmd
TaskSchedulerMigration.cmd --ini "D:\Profiles\account-move.ini" --set Settings.OldSID="S-1-5-21-..." --set Settings.NewUser="DOMAIN\User" --configure-only
TaskSchedulerMigration.cmd --ini "D:\Profiles\account-move.ini" --show-config
```

- New profiles default to `WhatIf=1` and `Confirm=1`. Pass `--apply` and optionally `--no-confirm` for a one-run execution.
- `--set` is rejected without `--configure-only` so config edits cannot start a migration.
- `TaskSchedulerMigration.exe --tray --ini "TaskSchedulerMigration.ini"` opens the configuration-only tray (`RunAtStartup` manages a `shell:startup` shortcut for `--tray --ini`).

## Parameters & Safety Details

- `-OldSID`, `-NewUser`, `-BackupDirectory` (default `TaskSchedulerMigrationBackup`), `-TaskPath`, `-IncludeCredentialSensitiveTasks`, `-WhatIf`, `-Confirm`, `--apply` / `--no-what-if`, `--no-confirm`, `--ini`, `--set`, `--configure-only`, `--show-config`, `--tray`, `--startup` / `--no-startup`, `--help`, `--version`.
- Preserves existing logon type (never falls back to `TASK_LOGON_NONE`), uses `TASK_IGNORE_REGISTRATION_TRIGGERS`, disables XML DTD/external entities, and returns exit code `3` on any partial enumeration or failed task.
