# WindhawkCommon Shared Headers

Shared, zero-external-dependency C++20/23 headers for Windhawk mods under `legacy/WindhawkMods/`.
All headers in this directory are designed to be inlined into standalone single-file `.wh.cpp`
artifacts by `tools/BuildWindhawkMods.ps1`, while remaining directly `#include`-able for host
unit tests.

## Design Invariants

- **MSVCRT-safe formatting**: Zero `%zu`, `%zd`, `%ll*`, `%hh*`, `%j*`, or `%t*` format specifiers
  (compatible with `-D__USE_MINGW_ANSI_STDIO=0` and Windows 8.0 `msvcrt.dll`).
- **Warning-clean**: Compiles cleanly with `-Wall -Wextra -Werror` across `x86`, `x86-64`, and `arm64`.
- **Opt-in side effects**: Diagnostic file logging is disabled by default (`FileLogger::IsEnabled() == false`)
  and rejects symlinks/reparse points and directories (`FILE_FLAG_OPEN_REPARSE_POINT`).
- **No external dependencies**: Only standard C++ and Win32 SDK headers (`<windows.h>`).

## Headers

- `wh_hook_drain.h` (`wh_common::HookDrainState`, `wh_common::ActiveHookGuard`):
  Active hook-call reference counter, `unloading` flag, bounded unload drain loop, worker-thread
  wait helper, and idempotent `GET_MODULE_HANDLE_EX_FLAG_PIN` module pinning on timeout.
- `wh_file_log.h` (`wh_common::OpenSafeWritableFile`, `wh_common::FileLogger`):
  Opt-in, SRWLOCK-serialized, reparse-point-safe UTF-8 diagnostic file logger with optional
  maximum-size truncation.
- `wh_pe_resolve.h` (`wh_common::pe::PeImageView`):
  Bounds-checked PE header, section, data-directory, and x64 `.pdata` (`RUNTIME_FUNCTION` /
  `UNW_FLAG_CHAININFO`) offline structural resolution helpers.
- `wh_hotkey_parse.h` (`wh_common::ParseHotkeyKeyToken`, `wh_common::BuildHotkeySpec`):
  Shared hotkey token parser (`A`-`Z`, `0`-`9`, `F1`-`F24`, Numpad, media/nav keys, raw hex
  `0x..`), modifier builder, and display formatter aligned with `local@winlogon-tweaks`.

## Bundling Workflow

1. Author or migrate a mod template at `legacy/WindhawkMods/src/<mod-name>.wh.src.cpp`.
2. Reference shared headers with either:
   - `// @include-dep "dependencies/WindhawkCommon/wh_hook_drain.h"`
   - `#include "../../../dependencies/WindhawkCommon/wh_hook_drain.h"`
3. Generate the standalone single-file mod under `legacy/WindhawkMods/<mod-name>.wh.cpp`:
   ```powershell
   pwsh -NoProfile -File tools/BuildWindhawkMods.ps1
   ```
4. Verify checked-in `.wh.cpp` files match their templates and headers (CI mode):
   ```powershell
   pwsh -NoProfile -File tools/BuildWindhawkMods.ps1 -Check
   ```
5. Compile-test the generated `.wh.cpp` files:
   ```powershell
   pwsh -NoProfile -File tools/TestWindhawkModsCompile.ps1
   ```
