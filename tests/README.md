# `tests/` Index & Navigation Guide

This directory contains the repository's **160 moved test harnesses, validation helpers, fixtures, runners, and C++/C# test sources**, split from [`../tools/`](../tools/README.md).

> **Note:** Two test files (`tools/TestContentRuntime.cmd` and `tools/NotificationPolicyTests.cpp`) remain in `tools/` alongside `tools/ExportSourceOnly.cmd` so `DesktopStub/tools/DesktopStubSourceCheck.cpp` remains untouched and passing. `tests/CMakeLists.txt` and `tests/BuildNotificationPolicyTests.cmd` reference `tools/NotificationPolicyTests.cpp` directly.

---

## 1. Shared Validation Helpers & Fixtures (7)

| File | Purpose |
| --- | --- |
| `ReviewScanPolicy.ps1` | Policy scanning helpers tested by `TestReviewScanPolicy.ps1`. |
| `ReviewValidation.ps1` | Shared PowerShell process/validation helper dot-sourced by `Test*.ps1` and `tools/PrepareDesktopStubTiles.ps1`. |
| `source_check_common.h` | Shared C++ helper header included by `SharedBaselineSourceCheck.cpp`. |
| `fixtures/DesktopStubLegacyDefaults.h` | Legacy default constants fixture for DesktopStub tests. |
| `fixtures/GenshinTilePayload.h` | Sample tile payload fixture. |
| `fixtures/ini-dialect.expected` | Expected output fixture for INI dialect tests (`LegacyUtilitiesTests.cs`, `SharedBaselineTests.cpp`). |
| `fixtures/ini-dialect.txt` | Input fixture for INI dialect tests. |

---

## 2. CMake Harnesses (2)

- `CMakeLists.txt` — Portable CTest suite (`AIProjectsPortableTests`), e.g. `cmake -S tests -B build/portable && cmake --build build/portable -j && ctest --test-dir build/portable --output-on-failure`.
- `tile-tests/CMakeLists.txt` — Focused CMake project (`DesktopStubTileTests`) for `TileTextLayoutTests`, `TileTextTemplateTests`, and (on `WIN32`) `TileTextRenderTests` under `DesktopStub/tools/`.

---

## 3. Test Runners (`Test*.cmd`, `Test*.ps1`) (28)

- **CI-invoked (21):** `TestAppxSharing.cmd`, `TestAsusEngine.cmd`, `TestCapsBlinkEngine.cmd`, `TestChromeProfileCounter.cmd`, `TestConfigurationFixtures.ps1`, `TestContentEngine.cmd`, `TestContentIntegration.ps1`, `TestContentSourceHost.cmd`, `TestDiscordService.cmd`, `TestHttpFetch.cmd`, `TestLegacyUtilities.cmd`, `TestManagedIniInteropTests.ps1`, `TestNotesSource.cmd`, `TestPackagedStartup.cmd`, `TestReviewScanPolicy.ps1`, `TestSharedBaseline.cmd`, `TestSmtcSource.cmd`, `TestTileTextLayout.cmd`, `TestWindhawkModsCompile.ps1`, `TestWindowsUiSmoke.ps1`, `TestYouTubeMusicMigrate.cmd`
- **Standalone / transitive (7):** `TestHardwareHostIntegrationTests.ps1`, `TestHardwareProfileImportTests.ps1`, `TestManagedConfiguration.cmd`, `TestManagedIniDocumentTests.ps1`, `TestNowPlayingHostIntegrationTests.ps1`, `TestNowPlayingProfileImportTests.ps1`, `TestTileTextLayout.ps1`

*(Plus `tools/TestContentRuntime.cmd`, retained in `tools/` for `DesktopStubSourceCheck.cpp`.)*

---

## 4. MSVC Test Build Scripts (`Build*Tests.cmd`) (45)

- **CI-invoked (14):** `BuildAppLauncherTests.cmd`, `BuildBatteryNativeTests.cmd`, `BuildClockCalendarTests.cmd`, `BuildDesktopStubProfileNativeTests.cmd`, `BuildGalleryIniBatchTests.cmd`, `BuildGmailTests.cmd`, `BuildGoogleCalendarTests.cmd`, `BuildKuroAuthTests.cmd`, `BuildKuroNotesTests.cmd`, `BuildLegacySettingsMigrationTests.cmd`, `BuildNotificationPolicyTests.cmd`, `BuildTileIconFontTests.cmd`, `BuildTileNotificationPayloadTests.cmd`, `BuildTileRegistrationBindingTests.cmd`
- **Standalone (31):** `BuildAdaptiveTileTextTests.cmd`, `BuildBatteryTests.cmd`, `BuildCalendarReminderTests.cmd`, `BuildChromeProfileCounterAppTests.cmd`, `BuildChromeProfileCounterEngineTests.cmd`, `BuildContentIntegrationTests.cmd`, `BuildDesktopStubProfileTests.cmd`, `BuildDiscordAccountReaderTests.cmd`, `BuildDiscordFactoryTests.cmd`, `BuildDiscordProfileEditTests.cmd`, `BuildDiscordReaderUiTests.cmd`, `BuildDiscordTileModelTests.cmd`, `BuildGalleryImageActivationTests.cmd`, `BuildGameTileTests.cmd`, `BuildGoogleCalendarSelectionTests.cmd`, `BuildHardwareHostIntegrationTests.cmd`, `BuildHardwareProfileImportTests.cmd`, `BuildManagedIniDocumentTests.cmd`, `BuildManagedIniInteropTests.cmd`, `BuildNamedObjectBaselineTests.cmd`, `BuildNotificationConfirmationTests.cmd`, `BuildNowPlayingHostIntegrationTests.cmd`, `BuildNowPlayingProfileImportTests.cmd`, `BuildProfilePropertiesUiTests.cmd`, `BuildPropertiesUiTests.cmd`, `BuildSourceHealthTests.cmd`, `BuildTileInstanceTests.cmd`, `BuildTileRegistrationTests.cmd`, `BuildTileSourceAlertTests.cmd`, `BuildTransparentBackgroundTests.cmd`, `BuildYouTubeMusicFrontendTests.cmd`

---

## 5. C++ & C# Test Sources (78)

- **C++ test sources & native harnesses (70):** All portable, source-check, Windows/WinRT/GDI+ native, and compile-only smoke `.cpp` files moved from `tools/` *(except `tools/NotificationPolicyTests.cpp`, retained in `tools/` for `DesktopStubSourceCheck.cpp`)*.
- **C# test sources (8):** `ChromeProfileCounterAppTests.cs`, `ChromeProfileCounterEngineTests.cs`, `ConfigurationTrayUiTests.cs`, `LegacyUtilitiesTests.cs`, `ManagedIniDocumentTests.cs`, `ManagedIniInteropTests.cs`, `ManagedIniTransactionTests.cs`, `YouTubeMusicFrontendTests.cs`.
