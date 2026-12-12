# AllowContentAboveLock — Developer & Service Reference

Technical details for CLI automation, architecture, and the optional legacy all-user Windows service. For normal user setup, see [README.md](README.md).

## Architecture

- `AllowContentAboveLock.cs` is a declarative product overlay supplying service metadata and the desired `AllowContentAboveLock=1` DWORD policy.
- `dependencies/registry_notification_app.cs` owns configuration and tray UI; `dependencies/registry_notification_service.cs` owns registry watching, typed updates, and protected service installation.

## Tray CLI & INI

```ini
[Settings]
Enabled=1
LoggingEnabled=1
RunAtStartup=0
```

```powershell
.\build\AllowContentAboveLock.exe --ini .\personal.ini --configure-only --set Enabled=0
.\build\AllowContentAboveLock.exe --ini .\personal.ini --show-config
.\build\AllowContentAboveLock.exe --ini .\personal.ini --startup
.\build\AllowContentAboveLock.exe --ini .\personal.ini --no-startup
```

- `--configure-only`, `--help`, `--version`, and `--show-config` do not start watchers, touch notification keys, or change Startup.
- Ordinary CLI changes (such as `--disable`) signal an already-running tray for that profile and wait up to 5 seconds for acknowledgment.

## Optional Legacy All-User Service (`LocalSystem`)

Requires Windows with .NET Framework 4.x, administrator rights, and a dedicated directory under Program Files keeping inherited protected ACLs. `--install` rejects checkout/build paths outside Program Files.

### Protected Install (Elevated)

```cmd
set "INSTALL_DIR=%ProgramFiles%\AIProjects\AllowContentAboveLock"
mkdir "%INSTALL_DIR%" 2>nul
copy /y "build\AllowContentAboveLock.exe" "%INSTALL_DIR%\AllowContentAboveLock.exe"
(
  echo [Settings]
  echo LoggingEnabled=1
) >"%INSTALL_DIR%\AllowContentAboveLock.ini"
"%INSTALL_DIR%\AllowContentAboveLock.exe" --install
sc.exe start AllowContentAboveLockService
```

### Uninstall (Elevated)

```cmd
sc.exe stop AllowContentAboveLockService
"%ProgramFiles%\AIProjects\AllowContentAboveLock\AllowContentAboveLock.exe" --uninstall
```

### Runtime Details
- Watches `HKEY_USERS` for `S-1-5-21-*` and Azure AD `S-1-12-1-*` hives under `Software\Microsoft\Windows\CurrentVersion\Notifications\Settings`.
- Sets `AllowContentAboveLock` to DWORD `1` on notification subkeys, repairing malformed or wrong-kind values.
- Logs to the Windows Application event log and debugger output (never creates a privileged sibling log or registers an event source).
- Service commands: `--help`, `--version`, `--install`, `--uninstall`. See [docs/audit-shared.md](../../docs/audit-shared.md).
