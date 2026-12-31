# `tools/` Index & Navigation Guide

This directory contains repository **maintainer and workflow scripts** (`8` scripts plus this index), separate from the test suite in [`../tests/`](../tests/README.md).

> **Note on 2 test files kept here for compatibility:** `TestContentRuntime.cmd` and `NotificationPolicyTests.cpp` remain in `tools/` alongside `ExportSourceOnly.cmd` because `DesktopStub/tools/DesktopStubSourceCheck.cpp` (kept strictly disjoint in this refactoring phase) reads them via `..\\tools\\...`.

---

## 1. Maintainer & Workflow Scripts (8)

| File | Purpose |
| --- | --- |
| `BuildWindhawkMods.ps1` | Bundles `legacy/WindhawkMods/src/*.wh.src.cpp` into `legacy/WindhawkMods/*.wh.cpp` (verified in CI with `-Check`). |
| `CollectWindhawkLogs.ps1` | Collects opt-in headless diagnostic logs from Windhawk mods. |
| `ExportSourceOnly.cmd` | Produces a source-only zip archive via `git archive --format=zip` honoring `.gitattributes` `export-ignore` rules. Checked by `DesktopStub/tools/DesktopStubSourceCheck.cpp:692`. |
| `InspectDesktopStubTileImages.ps1` | Inspects generated DesktopStub tile image assets (called by `PublishDesktopStubBeta.ps1`). |
| `PrepareDesktopStubTiles.ps1` | Prepares DesktopStub multi-tile setup/assets (dot-sources `..\tests\ReviewValidation.ps1`). |
| `PublishDesktopStubBeta.ps1` | Developer workflow script for packaging/publishing a DesktopStub beta release. |
| `RegisterDesktopStubTile.ps1` | Registers a DesktopStub secondary tile package on Windows. |
| `ResetDesktopStubDevelopmentBuild.ps1` | Archives the current development build and resets current-user DesktopStub state (dry-run by default). |

---

## 2. Retained for `DesktopStubSourceCheck.cpp` Compatibility (2)

| File | Purpose |
| --- | --- |
| `TestContentRuntime.cmd` | Host content runtime test runner read by `DesktopStub/tools/DesktopStubSourceCheck.cpp:649`. |
| `NotificationPolicyTests.cpp` | Notification policy/transport regression test read by `DesktopStub/tools/DesktopStubSourceCheck.cpp:1057,1088`. |

---

## 3. Moved to `tests/`

All CMake test harnesses, shared validation helpers (`ReviewScanPolicy.ps1`, `ReviewValidation.ps1`, `source_check_common.h`), fixtures (`fixtures/`), C++/C# test sources, standalone MSVC test build scripts (`Build*Tests.cmd`), and test runners (`Test*.cmd`, `Test*.ps1`) now live in [`../tests/`](../tests/README.md).
