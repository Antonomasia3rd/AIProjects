# DNSAutoUpdate — Developer & Configuration Reference

Full configuration keys, CLI actions, and DNS safety invariants. For quick start, see [README.md](README.md).

## Architecture

- `DNSAutoUpdate.cs` is an assembly-metadata overlay; implementation lives in `dependencies\DNSAutoUpdate\dns_auto_update_app.cs`.
- Default INI and log follow the executable base name beside the EXE; `--ini FILE` selects another profile (relative paths resolve from CWD).

## `[Settings]` Keys

- `Enabled`: master switch (default `false`).
- `ZoneName`: target DNS zone.
- `ManagedRecordName`: comma-separated exact owner allowlist (`@` = zone root; supersedes `SubFolder`/`NoRootRecord`).
- `SubFolder`, `NoRootRecord`: legacy owner selection when `ManagedRecordName` is empty.
- `IncludeIPAddress`: explicit dotted-decimal IPv4 allowlist (bypasses interface discovery).
- `IncludeInterfaceAlias`, `ExcludeInterfaceAlias`, `IncludeUnpreferred`: interface discovery filters.
- `SleepSeconds`: poll interval (`1`–`86400`).
- `WhatIf`: preview without modifying DNS (default `true`).
- `Confirm`: prompt before each change.
- `LogFile`, `MaxLogMegabytes`, `LogRetentionCount`: serialized audit log & rotation.
- `RunAtStartup`: profile-scoped `shell:startup` shortcut (never UAC-bypassing; grant scoped DNS permissions for unattended use).
- `ShowTrayIcon`, `ShowMenuAsDropdown`: tray display options.

## CLI Actions

- `--show-config` / `--print-config`: print effective config without creating files or touching DNS.
- `--configure-only`: validate and save settings without running `dnscmd.exe` or starting the tray (rejects Startup edits; use `--startup`/`--no-startup` separately).
- `--once`: run one cycle and exit (`0` complete, `3` incomplete/failed).
- `--run-now`, `--reload`, `--exit`: signal the running profile instance.
- `--help`, `--version`: side-effect-free info.

## Safety Invariants
- Strict 4-octet IPv4 validation (rejects loopback, APIPA, unspecified, multicast, reserved).
- Missing records are added and re-read before stale deletion; auto-discovered IPs require 2 identical consecutive cycles.
- Writable audit log is mandatory before any mutation; `dnscmd` execution and waits are bounded/cancellable.
