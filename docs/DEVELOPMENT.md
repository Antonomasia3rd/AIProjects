# Developer & Maintainer Guide

This document holds the repository architecture, build options, validation checks, CI metadata, and maintenance notes for contributors and coding agents. For a user-facing overview of each app, see the [root README](../README.md).

## Repository Layout & Direction

- **Project folders** (`DesktopStub/` and `legacy/*/`): Hold entry points, resources, project-specific build scripts, and user-facing READMEs, preserving existing product and release names.
- **Shared implementation (`dependencies/`)**: Reusable native/managed modules and product implementation bodies live under `dependencies/`. Project-local source composes them through includes, metadata, or declarative policy. See [`dependencies/README.md`](../dependencies/README.md).
- **DesktopStub as reference baseline**: DesktopStub is the reference implementation; fixes land there before behavior is shared. Moving full app bodies into product-named `.inc` files is an intermediate migration step.
- **Configuration & Startup conventions**:
  - Apps expose consistent INI, CLI, and tray settings using DesktopStub-style quoted INI assignments (shared dialect fixtures across native and managed parsers).
  - Ordinary startup uses the current user's `shell:startup` folder. Packaged startup may use Windows `StartupTask` under its own clearly named control.
  - Windhawk mods (`legacy/WindhawkMods`) are an explicit exception and retain Windhawk's host-managed settings and loading model.
  - Ease of setup takes priority; additional DPAPI or path/hash enforcement should be opt-in after functional issues are resolved. Existing programs that still enforce protection automatically document that current behavior in their own READMEs.
  - Sidecar configuration/logs remain common defaults (not a blanket prohibition on explicitly configured storage). Preserve existing user data and document migration behavior.
- **Tracked files**: Only source, build scripts, templates/manifests, and documentation belong in Git. Generated build outputs (`**/build/`, `/artifacts/`, `**/analysis/`, `/state/`) stay ignored.

For detailed rework history, open gaps, and surface inventories, see:
- [Current rework status](CURRENT_STATUS.md)
- [Product surface inventory](PRODUCT_SURFACES.md)
- [Persistent rework audit](archive/REWORK_AUDIT.md)
- [DesktopStub content engine](content-engine.md)
- [Agent workspace coordination](../AGENTS.md)

## Build Prerequisites & Commands

Common prerequisites:
- Windows 10/11 for current desktop projects.
- .NET Framework compiler at `C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe` for C# projects.
- Visual Studio Build Tools with the C++ workload for MSVC projects.
- Android Platform Tools (`adb.exe`, not bundled) at runtime for `legacy/ADBController`.
- `dnscmd.exe` on Windows DNS Server systems for `legacy/DNSAutoUpdate`.

Build all Windows binary artifacts:

```cmd
.github\scripts\build-windows.cmd
```

Useful skip options:

```cmd
rem Skip one or more projects.
.github\scripts\build-windows.cmd /skip:ADBController,DNSAutoUpdate

rem Skip DesktopStub.
.github\scripts\build-windows.cmd /skip:DesktopStub

rem Skip ADBController.
.github\scripts\build-windows.cmd /skip:ADBController
```

Generated outputs belong in each project's `build/` folder and are ignored by Git. If a compiler cannot overwrite a running executable, close that program and rerun the build.

### Windhawk Mods

`legacy/WindhawkMods` contains source-only `.wh.cpp` files compiled and loaded by Windhawk. The `test-windhawk-mods` job in `.github/workflows/build-windows.yml` compile-tests changed mods against Windhawk's portable Clang/MinGW toolchain via `tools\TestWindhawkModsCompile.ps1` (and runs `LogonUITweaksResources\TestLogonUiTweaks.ps1` when LogonUI Tweaks changes). Locally, with Windhawk installed (or `-WindhawkDir` / `WINDHAWK_DIR`), validate both x64 and x86 sources using:

```powershell
pwsh -NoProfile -File tools\TestWindhawkModsCompile.ps1
```

## Validation & Smoke Checks

Run the repository validation suite:

```cmd
tools\TestSharedBaseline.cmd
tools\TestLegacyUtilities.cmd
.github\scripts\Validate-ProjectMap.cmd
.github\scripts\Test-WorkflowProjectSelection.cmd
.github\scripts\Invoke-PolicyWarnings.cmd
.github\scripts\Test-ReadmeConsistency.cmd
.github\scripts\Smoke-WindowsBuild.cmd
```

Additional targeted checks:
- **Windhawk mod templates, compile-check & logging**: Regenerate `.wh.cpp` monoliths with `pwsh -NoProfile -File tools\BuildWindhawkMods.ps1` (verify sync with `-Check`), compile-check with `pwsh -NoProfile -File tools\TestWindhawkModsCompile.ps1 -IncludeArm64`, install locally via elevated `windhawk-cli.exe mod install --file <path>`, and capture run logs with `pwsh -NoProfile -File tools\CollectWindhawkLogs.ps1`.
- **Content integration (`tools\TestContentIntegration.ps1`)**: PowerShell 7 script that compiles by default; add `-Run` for a bounded inert run using synthetic profiles, accounts, media, and hardware backends (does not register packages, alter Startup, or contact real accounts/devices).
- **Portable CMake tests**: Run on Linux in GitHub Actions without WSL. Actual Windows 8/8.1/10 shell appearance and real device/account behavior remain separate Windows acceptance checks.
- **DesktopStub content phase**:
  ```cmd
  .github\scripts\Smoke-WindowsBuild.cmd --projects DesktopStub --desktopstub-phase content
  ```
  This selected phase does not replace the default full smoke. See [the renderer audit](archive/audit-render-determinism.md) for the known four-pixel medium-caption discrepancy and diagnostic probe.
- **Policy warning details**: `Invoke-PolicyWarnings.cmd` writes third-party, `analysis/`, and suppressed matches to `.github\build\policy-warnings-details.log` so stdout stays focused on actionable first-party items while keeping full details inspectable.

## CI Workflows, Project Maps & Releases

- **Windows binary workflow metadata**: `.github/project-map.json` is the source of truth for built projects. Keep `.github/project-map.json`, `.github/workflows/build-windows.yml`, `.github/scripts/build-windows.cmd`, and the root `README.md` project list in sync when adding or removing projects. `Validate-ProjectMap.cmd` and `Test-WorkflowProjectSelection.cmd` verify selector options, upload conditions, artifact names, declared payload paths, and build-script recording before building.
- **Release tag families**:
  - Any built project publishes under `<Project>-vN` (e.g. `DesktopStub-v1`, `ADBController-v1`).
  - On `main` pushes, shared workflow/repository changes trigger a full build, while `RepoTools.cs` (`ProjectsNeedingRelease`) publishes only projects whose build-triggering files or referenced `dependencies/` changed since their latest `<Project>-vN` tag. Manual `workflow_dispatch` runs with `publish_release: true` and `project: All` publish one release per project in each project's `<Project>-vN` family.
  - `DesktopStub-vN` bundles `DesktopStub.exe`, `DesktopStubLiveTileBroker.exe`, and `DesktopStubTileLauncher.exe`.
  - Release assets and workflow artifacts are direct project files (not project-created ZIPs); SHA256 checksums are written to the workflow summary and release notes rather than uploaded as separate `.sha256` files.
  - Include `[ci-artifacts-only]` in a commit subject when you want CI builds and artifacts without publishing GitHub Releases.

## Retired Standalone Donor Apps

`RSS`, `DiscordRPC`, `NowPlayingTile`, `RealTimeNotesDeskband`, `asusblink`, and `capsblink` have been integrated into `DesktopStub`. Their standalone build/release entries and duplicate hosts were removed while shared native engines and explicit profile imports remain under `dependencies/` (and Git history is intact).

Updating this repository does not uninstall older binaries, unregister deskbands/packages, or remove existing Startup entries on a user's machine. Migrate configurations first and disable the old standalone app before enabling the same hardware source in DesktopStub. See [donor retirement & migration](donor-retirement-2026-10-11.md).
