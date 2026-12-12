# 🔧 ChromeProfileCounter

Inspects and repairs Google Chrome's internal `profile.profiles_created` counter when profile numbering gets out of sync.

## 🚀 Quick Start

1. **Close Google Chrome completely** before running a repair.
2. Download from GitHub Releases or build from source.
3. Run `ChromeProfileCounter.exe` to open the interactive menu (status, auto-fix, manual counter, open folder), or run a quick command:

```cmd
ChromeProfileCounter.exe --status
ChromeProfileCounter.exe --auto-fix
```

## 💡 Good to Know

- **Safe by default:** Repairs display the current and proposed counter, refuse occupied profile numbers, back up your original `Local State` file, and ask you to type `YES` before writing.
- **Configuration tray:** Run `ChromeProfileCounter.exe --tray` to edit the Chrome `User Data` folder, backup folder, or optional sign-in startup (`shell:startup`). Opening the tray never modifies Chrome data.

## ⚠️ Safety

Always close Chrome before repairing and keep your own backup if your browser profile data matters. Backups contain local browser state—keep them private.

## 🛠️ Build & Developer Docs

Build with the built-in .NET Framework compiler:

```cmd
BuildChromeProfileCounter.cmd
```

For CLI flags, INI keys, PowerShell wrapper details, and tests, see **[DEVELOPER.md](DEVELOPER.md)**.
