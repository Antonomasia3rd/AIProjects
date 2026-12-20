# Product surface inventory

This inventory records actual host and configuration surfaces. Every project
remains in scope for the requested INI/CLI/tray/Startup contract except Windhawk
mods, which the user explicitly excluded on 2026-10-08. Services and other hosts
may need an interactive companion. See [the requirements review](REVIEW_2026-09-30.md).

## Resident desktop apps

| Product | Shared implementation | INI / CLI / tray | Startup | Status |
| --- | --- | --- | --- | --- |
| DesktopStub | `dependencies/DesktopStub` and the native baseline | Yes | Startup-folder shortcut, plus separately named packaged StartupTask | Reference source host |
| ADBController | `dependencies/ADBController` and the native baseline | Yes | Startup-folder shortcut | Resident app |
| CharmTray | `dependencies/CharmTray` and the native baseline | Yes | Startup-folder shortcut | Resident app |
| DNSAutoUpdate | `dependencies/DNSAutoUpdate` and managed baseline helpers | Yes | Startup-folder shortcut | Resident app |
| AllowContentAboveLock | Shared registry policy engine and managed resident configuration host | Yes | Startup-folder shortcut | Current-user tray app; manual legacy service remains explicit |
| YourPhoneHideBanner | Shared registry policy engine and managed resident configuration host | Yes | Startup-folder shortcut | Current-user tray app; manual legacy service remains explicit |

All of these use the shared tooltip policy. Native apps call `RegisterTrayIcon` and `ModifyTrayIconTooltip`; managed apps call `ManagedTrayBaseline`. Version-4 native icons retain normal hover text through `NIF_SHOWTIP`.

DiscordRPC, NowPlayingTile, RealTimeNotesDeskband, asusblink and capsblink are retired
standalone products. DesktopStub supplies their tile/source outcomes, configuration
imports and necessary data/hardware actions through shared native implementations.
Its own INI/CLI/tray and two explicit Startup controls own those preferences.
The former widget and Explorer toolbar are not recreated. Existing installations
are not uninstalled by a source update; see [migration](donor-retirement-2026-10-11.md).

## Host-specific and one-shot products

| Product | Actual host | Current surface | Work still required for the common interactive contract |
| --- | --- | --- | --- |
| SecureDesktopLauncher | User configuration tray plus explicit native service/password helpers | Shared whole-document INI/CLI/editor/tray and per-user Startup | Default/sign-in opens configuration only. Manual native actions preserve secure-desktop capability and require matching sibling profiles; isolated controller tests pass. Actual elevation/service/password UI acceptance is not claimed. |
| PhotoCollage | Image utility with optional configuration tray | CLI, shared logging/INI profile/editor and per-user Startup preference | Startup wiring has injected tests; real-folder and visible tray acceptance remain open. Sign-in starts configuration only, never an image job. |
| TaskSchedulerMigration | Task Scheduler utility with optional configuration tray | CLI, shared INI profile/editor and per-user Startup preference | Startup wiring has injected tests; real-folder and visible tray acceptance remain open. Sign-in never invokes a migration. |
| ChromeProfileCounter | Compiled C# utility with optional PowerShell compatibility entry | Shared INI/CLI/editor/tray and per-user Startup | Startup opens configuration only. Confirmed repair and menu actions use the shared engine; isolated engine, adapter and wrapper tests pass. Visible tray/real Startup acceptance is not claimed. |
| YouTubeMusicMigrate | Shared C# configuration frontend with packaged PowerShell worker | INI/CLI/editor/tray and per-user Startup; typed bridge preserves all 47 worker parameters | Startup and default launch open configuration only. Inert adapter/bridge tests pass in PowerShell 5.1 and 7. The original API worker remains PowerShell; live-account behavior and visible shell acceptance are not claimed. |
| Minecraft-Bedrock-AFK | Node.js CLI bot (`legacy/Minecraft-Bedrock-AFK`) | Optional `--ini` + `--set Settings.*`/`Strings.*` CLI overrides | Headless Node.js daemon; no tray icon or Startup shortcut companion yet. Only partial `[Strings]` wiring. |
| discord-ha-bot-starter | TypeScript/Node.js HA Discord bot (`legacy/discord-ha-bot-starter`) | Optional `--ini` + `--set Settings.*`/`Strings.*` CLI overrides + watchdog IPC | Headless Node.js daemon; no tray icon or Startup shortcut companion yet. |
| WindhawkMods, including LockScreenWin10 | Windhawk host modules | Windhawk settings (`dependencies/WindhawkCommon` + `windhawk-cli.exe`) | Explicit user-approved exception for `.ini`/tray/Startup; unified via `dependencies/WindhawkCommon/` and `tools/BuildWindhawkMods.ps1`. |

Except for the Windhawk exception, unfinished rows above are open migration work. They do not authorize registry Run keys, scheduled tasks, per-machine startup, or hidden destructive login actions. Any new resident companion must use the existing per-user `shell:startup` helper, and packaged companions may expose the separately named StartupTask control.

Registry-notification and SecureDesktopLauncher installers now select manual
SCM startup. Existing installations are not changed by a source update.
The two notification products now have current-user tray hosts and per-user
Startup controls. SecureDesktopLauncher now has a configuration-only user tray;
its native service remains an explicit manual action. No general automatic-service
Startup exception has been approved.

## Consolidation order

1. Keep product algorithms and data access under `dependencies`, with thin product overlays for resources, identity, and host wiring.
2. Add or improve DesktopStub source adapters when a product’s useful outcome is tile content: NowPlaying metadata/artwork, deskband Notes data, Discord status, and hardware status/control.
3. Retire a standalone product only after its user-visible behavior, configuration, errors, and necessary actions have parity in the source host.
4. Introduce an interactive companion only where a service, one-shot tool, or host module must expose tray/startup controls. Its own lifecycle must stay separate from the noninteractive operation.

See [the persistent rework audit](REWORK_AUDIT.md) for validated work, open feature parity, and the Defender-related restriction on executable validation.
