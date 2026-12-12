# 🎵 YouTubeMusicMigrate

A Windows helper app for organizing and migrating YouTube Music library items, with a settings tray, saved profiles, and PowerShell worker scripts.

## 🚀 Quick Start

1. Download from GitHub Releases or build from source—keep `YouTubeMusicMigrate.exe` and its bundled PowerShell worker scripts together in the same folder.
2. Run `YouTubeMusicMigrate.exe` (or `--tray`) to configure your data folder and preferences without running any account actions yet.
3. Launch the interactive menu or a preview run when ready:
   ```cmd
   YouTubeMusicMigrate.exe --menu
   YouTubeMusicMigrate.exe --run --arg ReportOnly=1
   ```

## ⚠️ Privacy & Safety

- Browser authentication headers can grant access to your YouTube Music account and are stored locally in plaintext—keep the working folder private, avoid cloud-synced/shared folders, and revoke your browser session if exposed.
- Opening the tray, saving settings, or enabling optional sign-in startup (`shell:startup`) never runs account-modifying actions automatically.
- Keep separate data folders if managing multiple accounts (only one worker runs per data folder at a time).

## 🛠️ Build & Developer Docs

Build with the built-in .NET Framework compiler:

```cmd
BuildYouTubeMusicMigrate.cmd
```

For all 47 worker parameters, `--ini`/`--set` automation, legacy script compatibility (`youtube_music_tidy.ps1`), and test suites, see **[DEVELOPER.md](DEVELOPER.md)**.
