# 🌐 DNSAutoUpdate

Keeps selected Windows DNS Server A records in sync with your server's current IPv4 addresses.

## 🚀 Quick Start

New profiles start safely in **preview mode** (`Enabled=false`, `WhatIf=true`) so launching the app won't touch DNS until you configure it:

1. Create a preview profile with the exact hostnames and network adapter you want to manage:
   ```cmd
   DNSAutoUpdate.exe --managed-record-name "@,app,files" --include-interface-alias "Ethernet*" --enabled --what-if --configure-only
   ```
2. Run `DNSAutoUpdate.exe` and check the tray status and log to confirm the planned changes look right.
3. When ready to apply live updates, switch out of preview mode from the tray menu or run:
   ```cmd
   DNSAutoUpdate.exe --apply --configure-only
   ```

## ⚠️ Requirements & Safety

- Requires Windows DNS Server (`dnscmd.exe`) and permission to update the target DNS zone.
- **Safety guardrails:** Adds and verifies new records before deleting stale ones, waits two consecutive cycles for auto-discovered IPs before removing old records, blocks mutations if the audit log isn't writable, and prevents multiple local profiles from fighting over the same zone.
- Only run one authoritative instance per managed record set across your network.

## 🛠️ Build & Developer Docs

Build with the built-in .NET Framework compiler:

```cmd
BuildDNSAutoUpdate.cmd
```

For all `[Settings]` keys, CLI actions (`--once`, `--run-now`, `--reload`, `--show-config`), and safety internals, see **[DEVELOPER.md](DEVELOPER.md)**.
