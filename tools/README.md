# `tools/` Index & Navigation Guide

This directory currently holds **170 files** spanning repository maintenance utilities, shared validation helpers/fixtures, CMake portable test harnesses, CI-invoked test runners, standalone MSVC build scripts, and C++/C# test sources.

> **Why flat for now?** Existing CI workflows (`.github/workflows/build-windows.yml`, `.github/scripts/build-windows.cmd`), `DesktopStub/TestDesktopStubSource.cmd`, and `legacy/WindhawkMods/TestWindhawkMods.cmd` reference paths directly under `tools/`. This README makes `tools/` navigable immediately with zero path-breaking changes ahead of the planned Phase 2 `tools/` vs. `tests/` split.

---

## 1. Maintainer & Workflow Scripts (8)

| File | Purpose |
| --- | --- |
| `BuildWindhawkMods.ps1` | Bundles `legacy/WindhawkMods/src/*.wh.src.cpp` into `legacy/WindhawkMods/*.wh.cpp` (verified in CI with `-Check`). |
| `CollectWindhawkLogs.ps1` | Collects opt-in headless diagnostic logs from Windhawk mods. |
| `ExportSourceOnly.cmd` | Produces a source-only zip archive via `git archive --format=zip` honoring `.gitattributes` `export-ignore` rules. Checked by `DesktopStubSourceCheck.cpp`. |
| `InspectDesktopStubTileImages.ps1` | Inspects generated DesktopStub tile image assets (called by `PublishDesktopStubBeta.ps1`). |
| `PrepareDesktopStubTiles.ps1` | Prepares DesktopStub multi-tile setup/assets (uses `ReviewValidation.ps1`). |
| `PublishDesktopStubBeta.ps1` | Developer workflow script for packaging/publishing a DesktopStub beta release. |
| `RegisterDesktopStubTile.ps1` | Registers a DesktopStub secondary tile package on Windows. |
| `ResetDesktopStubDevelopmentBuild.ps1` | Archives the current development build and resets current-user DesktopStub state (dry-run by default). |

---

## 2. Shared Validation Helpers & Test Fixtures (7)

| File | Purpose |
| --- | --- |
| `ReviewScanPolicy.ps1` | Policy scanning helpers tested by `TestReviewScanPolicy.ps1`. |
| `ReviewValidation.ps1` | Shared PowerShell process/validation helper dot-sourced by `Test*.ps1` and `PrepareDesktopStubTiles.ps1`. |
| `source_check_common.h` | Shared C++ helper header included by `SharedBaselineSourceCheck.cpp`. |
| `fixtures/DesktopStubLegacyDefaults.h` | Legacy default constants fixture for DesktopStub tests. |
| `fixtures/GenshinTilePayload.h` | Sample tile payload fixture. |
| `fixtures/ini-dialect.expected` | Expected output fixture for INI dialect tests (`LegacyUtilitiesTests.cs`, `SharedBaselineTests.cpp`). |
| `fixtures/ini-dialect.txt` | Input fixture for INI dialect tests. |

---

## 3. CMake Harnesses (2)

- `CMakeLists.txt` — Portable CTest suite (`AIProjectsPortableTests`), invoked in CI via `cmake -S tools -B build/portable`. Covers cross-platform source checks, pure logic unit tests, and (when `WIN32`) native Win32/WinRT/GDI+ test executables plus PowerShell test scripts.
- `tile-tests/CMakeLists.txt` — Focused CMake project (`DesktopStubTileTests`) for `TileTextLayoutTests`, `TileTextTemplateTests`, and (on `WIN32`) `TileTextRenderTests` under `DesktopStub/tools/`.

---

## 4. CI-Invoked Test Runners (36)

Directly invoked by `.github/workflows/build-windows.yml`, `.github/scripts/build-windows.cmd`, `DesktopStub/TestDesktopStubSource.cmd`, or `legacy/WindhawkMods/TestWindhawkMods.cmd`:

**PowerShell / `.cmd` Runners (22)**
- `TestAppxSharing.cmd`
- `TestAsusEngine.cmd`
- `TestCapsBlinkEngine.cmd`
- `TestChromeProfileCounter.cmd`
- `TestConfigurationFixtures.ps1`
- `TestContentEngine.cmd`
- `TestContentIntegration.ps1` (sharded in CI)
- `TestContentRuntime.cmd`
- `TestContentSourceHost.cmd`
- `TestDiscordService.cmd`
- `TestHttpFetch.cmd`
- `TestLegacyUtilities.cmd`
- `TestManagedIniInteropTests.ps1`
- `TestNotesSource.cmd`
- `TestPackagedStartup.cmd`
- `TestReviewScanPolicy.ps1`
- `TestSharedBaseline.cmd`
- `TestSmtcSource.cmd`
- `TestTileTextLayout.cmd`
- `TestWindhawkModsCompile.ps1` (x64 & arm64 in CI)
- `TestWindowsUiSmoke.ps1`
- `TestYouTubeMusicMigrate.cmd`

**CI-Invoked MSVC Test Build Scripts (14)**
- `BuildAppLauncherTests.cmd`
- `BuildBatteryNativeTests.cmd`
- `BuildClockCalendarTests.cmd`
- `BuildDesktopStubProfileNativeTests.cmd`
- `BuildGalleryIniBatchTests.cmd`
- `BuildGmailTests.cmd`
- `BuildGoogleCalendarTests.cmd`
- `BuildKuroAuthTests.cmd`
- `BuildKuroNotesTests.cmd`
- `BuildLegacySettingsMigrationTests.cmd`
- `BuildNotificationPolicyTests.cmd`
- `BuildTileIconFontTests.cmd`
- `BuildTileNotificationPayloadTests.cmd`
- `BuildTileRegistrationBindingTests.cmd`

---

## 5. Standalone Test Runners (7)

Invoked manually, transitively by other `tools/` scripts, or documented in `docs/`:

- `TestHardwareHostIntegrationTests.ps1`
- `TestHardwareProfileImportTests.ps1`
- `TestManagedConfiguration.cmd` (called by `TestConfigurationFixtures.ps1`, `TestLegacyUtilities.cmd`)
- `TestManagedIniDocumentTests.ps1`
- `TestNowPlayingHostIntegrationTests.ps1`
- `TestNowPlayingProfileImportTests.ps1`
- `TestTileTextLayout.ps1` (invoked by `CMakeLists.txt` as `TileTextLayoutSpecification`)

---

## 6. Standalone MSVC Test Build Scripts (31)

Build individual C++/C# test targets directly via `vswhere` + `cl.exe`/`csc.exe` (many correspond to CTest targets already built in `CMakeLists.txt` or called by `BuildContentIntegrationTests.cmd`):

- `BuildAdaptiveTileTextTests.cmd`
- `BuildBatteryTests.cmd`
- `BuildCalendarReminderTests.cmd`
- `BuildChromeProfileCounterAppTests.cmd`
- `BuildChromeProfileCounterEngineTests.cmd`
- `BuildContentIntegrationTests.cmd`
- `BuildDesktopStubProfileTests.cmd`
- `BuildDiscordAccountReaderTests.cmd`
- `BuildDiscordFactoryTests.cmd`
- `BuildDiscordProfileEditTests.cmd`
- `BuildDiscordReaderUiTests.cmd`
- `BuildDiscordTileModelTests.cmd`
- `BuildGalleryImageActivationTests.cmd`
- `BuildGameTileTests.cmd`
- `BuildGoogleCalendarSelectionTests.cmd`
- `BuildHardwareHostIntegrationTests.cmd`
- `BuildHardwareProfileImportTests.cmd`
- `BuildManagedIniDocumentTests.cmd`
- `BuildManagedIniInteropTests.cmd`
- `BuildNamedObjectBaselineTests.cmd`
- `BuildNotificationConfirmationTests.cmd`
- `BuildNowPlayingHostIntegrationTests.cmd`
- `BuildNowPlayingProfileImportTests.cmd`
- `BuildProfilePropertiesUiTests.cmd`
- `BuildPropertiesUiTests.cmd`
- `BuildSourceHealthTests.cmd`
- `BuildTileInstanceTests.cmd`
- `BuildTileRegistrationTests.cmd`
- `BuildTileSourceAlertTests.cmd`
- `BuildTransparentBackgroundTests.cmd`
- `BuildYouTubeMusicFrontendTests.cmd`

---

## 7. C++ Test Sources & Native Harnesses (71)

- **Portable & Source Checks:** `SharedBaselineSourceCheck.cpp`, `SharedBaselineTests.cpp`, `BatteryTests.cpp`, `CalendarReminderTests.cpp`, `CaptureAttemptTests.cpp`, `AsusEngineTests.cpp`, `CapsBlinkEngineTests.cpp`, `ContentEngineTests.cpp`, `ContentPresetTests.cpp`, `ContentQueueTests.cpp`, `ContentSourceHostTests.cpp`, `DesktopStubProfileTests.cpp`, `DiscordReaderLayoutTests.cpp`, `DiscordTileModelTests.cpp`, `GalleryEngineTests.cpp`, `GalleryImageActivationTests.cpp`, `GalleryInventoryTests.cpp`, `GalleryRuntimeTests.cpp`, `GalleryTransactionTests.cpp`, `GameTileLayoutTests.cpp`, `GoogleCalendarSelectionTests.cpp`, `MediaTileLayoutTests.cpp`, `NotesTileRowsTests.cpp`, `NotificationConfirmationTests.cpp`, `PngCrc32Tests.cpp`, `PrayerTimesModelTests.cpp`, `ProfilePropertiesUiTests.cpp`, `PropertiesUiTests.cpp`, `SecondaryTileTests.cpp`, `SourceHealthTests.cpp`, `TileIconFontPolicyTests.cpp`, `TileInstanceTests.cpp`, `TileNotificationPayloadTests.cpp`, `TilePayloadLimitTests.cpp`, `TileRegistrationTests.cpp`, `TileSourceAlertTests.cpp`, `TileVisualAssetsTests.cpp`
- **Windows / WinRT / GDI+ Native Tests & Workers:** `AppLauncherTests.cpp`, `AppxSharingTests.cpp`, `BatteryNativeTests.cpp`, `BoundedCaptureProcessTests.cpp`, `ClockCalendarTests.cpp`, `DesktopStubProfileNativeTests.cpp`, `DiscordAccountReaderTests.cpp`, `DiscordProfileEditTests.cpp`, `DiscordServiceTests.cpp`, `GalleryIniBatchTests.cpp`, `GalleryInventoryNativeTests.cpp`, `GmailTests.cpp`, `GoogleCalendarTests.cpp`, `HardwareProfileImportTests.cpp`, `HttpFetchTests.cpp`, `IniInteropNativeWorker.cpp`, `KuroAuthTests.cpp`, `KuroNotesTests.cpp`, `LegacySettingsMigrationTests.cpp`, `NotesSourceTests.cpp`, `NotificationPolicyTests.cpp`, `NowPlayingProfileImportTests.cpp`, `PackagedStartupTests.cpp`, `PrayerTimesSourceTests.cpp`, `SmtcSourceTests.cpp`, `TileIconFontNativeTests.cpp`, `TileRegistrationBindingTests.cpp`, `TileVisualAssetsRenderTests.cpp`, `WinrtFactoryLifetimeTests.cpp`
- **Compile-Only Smoke Sources:** `AppLauncherNativeCompileTests.cpp`, `BatteryNativeCompileTests.cpp`, `CapsBlinkWindowsCompile.cpp`, `NotificationNativeCompileTests.cpp`, `TileNotificationNativeCompileTests.cpp`

---

## 8. C# Test Sources (8)

- `ChromeProfileCounterAppTests.cs`
- `ChromeProfileCounterEngineTests.cs`
- `ConfigurationTrayUiTests.cs`
- `LegacyUtilitiesTests.cs`
- `ManagedIniDocumentTests.cs`
- `ManagedIniInteropTests.cs`
- `ManagedIniTransactionTests.cs`
- `YouTubeMusicFrontendTests.cs`
