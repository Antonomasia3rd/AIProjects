# YourPhoneHideBanner — Developer & Service Reference

Technical details for CLI automation, architecture, and the optional legacy all-user Windows service. For normal user setup, see [README.md](README.md).

## Architecture

- `YourPhoneHideBanner.cs` is a declarative product overlay supplying service metadata (`YourPhoneHideBannerService`), subkey prefix `Microsoft.YourPhone_8wekyb3d8bbwe!YourPhoneNotifications_`, and target values (`ShowBanner` = DWORD `0`, `SoundFile` = empty `REG_SZ`).
- Shared logic lives in `dependencies/registry_notification_app.cs` and `dependencies/registry_notification_service.cs`.

## Tray CLI & INI

```ini
[Settings]
Enabled=1
LoggingEnabled=1
RunAtStartup=0
```

```powershell
.\build\YourPhoneHideBanner.exe --ini .\personal.ini --configure-only --set Enabled=0
.\build\YourPhoneHideBanner.exe --ini .\personal.ini --show-config
.\build\YourPhoneHideBanner.exe --ini .\personal.ini --startup
.\build\YourPhoneHideBanner.exe --ini .\personal.ini --no-startup
```

## Optional Legacy All-User Service (`LocalSystem`)

Requires Windows with .NET Framework 4.x, administrator rights, and a dedicated directory under Program Files keeping inherited protected ACLs.

### Protected Install (Elevated)

```cmd
set "INSTALL_DIR=%ProgramFiles%\AIProjects\YourPhoneHideBanner"
mkdir "%INSTALL_DIR%" 2>nul
copy /y "build\YourPhoneHideBanner.exe" "%INSTALL_DIR%\YourPhoneHideBanner.exe"
(
  echo [Settings]
  echo LoggingEnabled=1
) >"%INSTALL_DIR%\YourPhoneHideBanner.ini"
"%INSTALL_DIR%\YourPhoneHideBanner.exe" --install
sc.exe start YourPhoneHideBannerService
```

### Uninstall (Elevated)

```cmd
sc.exe stop YourPhoneHideBannerService
"%ProgramFiles%\AIProjects\YourPhoneHideBanner\YourPhoneHideBanner.exe" --uninstall
```

### Runtime Details
- Watches `HKU\<SID>\Software\Microsoft\Windows\CurrentVersion\Notifications\Settings` across `S-1-5-21-*` and `S-1-12-1-*` hives.
- Reapplies `ShowBanner=0` (DWORD) and `SoundFile=""` (`REG_SZ`) with independent per-value error containment.
- Logs to the Windows Application event log and debugger output (no privileged sidecar log).
- Service commands: `--help`, `--version`, `--install`, `--uninstall`. See [docs/audit-shared.md](../../docs/audit-shared.md).
