# 🧪 Testing Helpers

Small scripts for manual local testing. Nothing in this folder is built, shipped, or run by CI.

- **[Switch-TabletMode.ps1](Switch-TabletMode.ps1)** — Toggles Tablet Mode through the Windows 10 Tablet Mode restoration Windhawk mod (`legacy/WindhawkMods`) without closing an open Start menu. Requires the mod's tray icon option; `-DelaySeconds 4` gives you time to open Start first.

Run with `powershell -ExecutionPolicy Bypass -File <script>` if your local execution policy blocks unsigned scripts.
