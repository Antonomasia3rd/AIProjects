# 📅 TaskSchedulerMigration

Migrates Windows Scheduled Tasks from an old user SID to a new user account while preserving logon types and backing up every task XML first.

## 🚀 Quick Start

Always run a preview (`-WhatIf`) from an **elevated Command Prompt** first:

```cmd
TaskSchedulerMigration.cmd -OldSID "S-1-5-21-..." -NewUser "DOMAIN\User" -WhatIf
```

Once the preview looks right, run without `-WhatIf` (use `".\User"` for local accounts, or add `-TaskPath "\Folder\"` to limit the scan):

```cmd
TaskSchedulerMigration.cmd -OldSID "S-1-5-21-..." -NewUser "DOMAIN\User"
```

## ⚠️ Safety & Privileges

- **Administrator rights** are usually needed to inspect and re-register scheduled tasks.
- **Automatic backups:** Every matching task is exported to `TaskSchedulerMigrationBackup\` before being updated (existing backups are never overwritten).
- **Credential protection:** `Password` and `InteractiveOrPassword` tasks are always skipped because Windows does not expose stored passwords; S4U tasks are skipped unless you pass `-IncludeCredentialSensitiveTasks`.
- Registration triggers are suppressed during migration so updated tasks don't fire immediately.

## 🛠️ Build & Developer Docs

Build with the built-in .NET Framework compiler:

```cmd
BuildTaskSchedulerMigration.cmd
```

For saved `--ini` profiles, the optional configuration tray, all parameters, and unit tests, see **[DEVELOPER.md](DEVELOPER.md)**.
