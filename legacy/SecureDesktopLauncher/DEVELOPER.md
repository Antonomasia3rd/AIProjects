# SecureDesktopLauncher — Developer & Security Reference

Full INI schema, path validation, password-gate internals, threat model, and build/test commands. For overview and quick start, see [README.md](README.md).

## Architecture & Build

- Native entry points wrap `dependencies\SecureDesktopLauncher\service_app.inc` and `password_app.inc`.
- `build_launcher.cmd check` / `build_password_launcher.cmd check`: syntax checks.
- `build_launcher.cmd new` / `build_password_launcher.cmd new`: side-by-side builds when installed binaries are locked.
- `TestSecureDesktopLauncherSource.cmd`: launch-invariant source checks.

## Control App CLI

```powershell
.\build\SecureDesktopLauncherControl.exe --ini .\draft.ini --configure-only --add-program "Example.With.Dots"
.\build\SecureDesktopLauncherControl.exe --ini .\draft.ini --configure-only --set "Program:Example.With.Dots.Path=C:\Program Files\Example\Example.exe"
.\build\SecureDesktopLauncherControl.exe --ini .\draft.ini --show-config
.\build\SecureDesktopLauncherControl.exe --ini .\draft.ini --startup
```

- `--password-profile` / `--password-ini FILE` edits UI and attempt/lockout settings (password hashes/salt/KDF/attempt counters stay read-only).
- Native actions (`--install-service`, `--start-service`, `--stop-service`, `--uninstall-service`, `--set-password`) elevate as needed and require an installed sibling INI.
- `[Control] RunAtStartup` manages only the control tray's `shell:startup` shortcut.

## Service Commands & Diagnostics

```cmd
SecureDesktopLauncher.exe --help
SecureDesktopLauncher.exe --version
SecureDesktopLauncher.exe validate
sc stop SecureDesktopLauncher
"C:\Program Files\SecureDesktopLauncher\SecureDesktopLauncher.exe" uninstall
```

- Installs as manual (demand) start. `validate` (alias `test`) dry-checks paths and INI without launching programs.
- Reads `<exe folder>\<exe name>.ini`. Logs to the Windows Application event log (`SecureDesktopLauncher`) and debugger output—never writes a privileged sidecar log.

## Service Configuration (`SecureDesktopLauncher.ini`)

```ini
[General]
Desktop=WinSta0\Winlogon
LaunchSpacingMs=3000
MaxProgramsPerSession=0
StopOnServiceStop=1
StartOnServiceStart=1
StartOnConsoleConnect=1
StartOnRemoteConnect=1
StartOnLogon=1
StartOnLock=1
StartOnUnlock=1
LaunchDisconnectedSessions=1
IncludeUsers=
ExcludeUsers=

[Program:ExampleOverlay]
Enabled=1
Path=C:\Program Files\ExampleOverlay\ExampleOverlay.exe
Arguments=--session {SessionId} --user "{Account}"
CommandLine=
WorkingDirectory=C:\Program Files\ExampleOverlay
Desktop=WinSta0\Winlogon
PreventDuplicate=1
StopOnServiceStop=1
LaunchSpacingMs=3000
ShowWindow=4
IncludeUsers=
ExcludeUsers=
```

- Argument tokens: `{ProgramName}`, `{SessionId}`, `{UserName}`, `{Domain}`, `{Account}`.
- User filters (`IncludeUsers`/`ExcludeUsers`): comma/semicolon lists supporting `DOMAIN\User`, plain `WTSUserName`, and `*`/`?` wildcards.

## Path Validation & Threat Model

Fail-closed validation applies to service EXE, INI, every `Path`, and every `WorkingDirectory`:
- Absolute local path, no alternate data streams, no reparse points, must exist under Windows, Program Files, or Program Files (x86).
- Owned by `LocalSystem`, `Administrators`, or `TrustedInstaller`, with no untrusted write/create-file ACEs.
- Opens and retains component handles denying write/delete sharing from volume root through target; never modifies ACLs or ownership itself.
- Keep `CommandLine` empty unless custom `argv[0]` is required; scripts/plugins passed in `Arguments` must also be admin-controlled. See [docs/audit-shared.md](../../docs/audit-shared.md).

## Password Gate (`SecureDesktopPasswordLauncher.ini`)

```ini
[Launch]
Path=C:\Windows\System32\cmd.exe
Arguments=
WorkingDirectory=C:\Windows\System32
Desktop=WinSta0\Winlogon
ShowWindow=1

[UI]
StartMinimized=1
TopMost=0
AutoLockMinutes=5

[Security]
Kdf=PBKDF2-SHA256
Iterations=210000
SaltHex=
PasswordPbkdf2HashHex=
KeepLegacySha256Hash=0
MaxAttempts=3
LockoutSeconds=30
```

- Uses PBKDF2-SHA256 (`set-password` upgrades older salted SHA-256 configs on next valid login).
- `MaxAttempts` (`1`–`100`) reserves slots cross-process before accepting guesses; `LockoutSeconds` (`1`–`3600`) persists `LockoutUntilUtcFileTime` across restarts.
- `Lock` hides launched windows; `Exit` and service-stop Job-object cleanup terminate spawned child processes.
