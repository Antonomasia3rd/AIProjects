# Testing helpers

Small scripts for testing the projects by hand. Nothing here is built,
shipped or run by CI.

| Script | Use |
| --- | --- |
| [Switch-TabletMode.ps1](Switch-TabletMode.ps1) | Switches Tablet Mode through the Windows 10 Tablet Mode restoration Windhawk mod (`legacy/WindhawkMods`) without closing an open Start. Needs the mod's notification-area icon option. `-DelaySeconds 4` leaves time to open Start first. |

Run a script with `powershell -ExecutionPolicy Bypass -File <script>` when the
execution policy does not allow local scripts.
