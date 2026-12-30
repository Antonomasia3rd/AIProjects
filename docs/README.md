# 📚 Documentation Index

This folder contains the developer guide, DesktopStub feature guides, and historical audit/validation records.

## 🛠️ Start Here (Developers & Agents)
- **[DEVELOPMENT.md](DEVELOPMENT.md)** — Repository layout, build commands, validation suites, CI metadata, and release rules.
- **[CURRENT_STATUS.md](CURRENT_STATUS.md)** — Summary of completed rework items and remaining gaps.
- **[PRODUCT_SURFACES.md](PRODUCT_SURFACES.md)** — Inventory of CLI, INI, tray, and Startup surfaces across projects.
- **[DESKTOPSTUB_TOPOLOGY.md](DESKTOPSTUB_TOPOLOGY.md)** — Host, broker, launcher, and shared-source layout for DesktopStub.

## 🪟 DesktopStub Guides
- **[Tile instances & schema](tile-instances-2026-10-20.md)** — Independent tiles, INI schema, and CLI examples.
- **[Photo gallery setup](gallery-setup-2026-10-15.md)** — Creating and managing multi-tile photo galleries.
- **[Calendar, accounts & prayer notifications](calendar-accounts-prayer-notifications-2026-10-24.md)** — Google Calendar/Gmail OAuth, WuWa sign-in, and tile notifications.
- **[Battery live tiles](battery-live-tiles-2026-10-25.md)** — Battery metrics and critical-action views.
- **[Profiles & CLI](desktopstub-profile-architecture-2026-10-25.md)** — Running multiple isolated DesktopStub profiles.
- **[Tile appearance](tile-appearance-2026-10-15.md)** — Backgrounds, colors, and branding options.
- **[Content engine](content-engine.md)** & **[Settings reference](desktopstub-settings.md)** — Underlying content pipeline and settings overview.
- **[Migrating from retired standalone tools](donor-retirement-2026-10-11.md)** — Moving from standalone `RSS`, `DiscordRPC`, `NowPlayingTile`, `RealTimeNotesDeskband`, `asusblink`, and `capsblink`.

- **[Windows content rotation](windows-content-rotation.md)** — Content rotation overview for Windows Start tiles.
- **[Next pass](NEXT_PASS.md)** — Outstanding fixes and acceptance tracking.

## 🗂️ Historical Audits & Validation Logs
Dated audit, checkpoint, review, and validation records have been moved into **[`archive/`](archive/)** (`docs/archive/`), including `REWORK_AUDIT.md`, `REVIEW_2026-09-30.md`, `VALIDATION_2026-09-30.md`, `audit-*.md`, `defender-review-current-build.md`, `desktopstub-oct23-checkpoint.md`, `isolated-validation-plan.md`, `logonui-back-button-audit.md`, and dated `*-2026-*.md` logs.

Active guides indexed above remain in `docs/` (note: `tile-instances-2026-10-20.md` is also read directly by `DesktopStub/tools/DesktopStubSourceCheck.cpp`).
