# Colored Running Indicators: Winbindex cross-build audit & rebrand

Audited on 2026-12-20 against `local@colored-running-indicators` (`0.16`–`0.17`, formerly `local@ep-colored-running-indicators`) using 11 x64 `explorer.exe` binaries and public PDBs fetched from Winbindex and the Microsoft Symbol Server.

## Root cause of Windows 10 1809 (`17763`) failure in `0.15`

In `DiscoverUxThemeOrdinalColorCallsite`, the byte loop scanned `CTaskBtnGroup::_DrawBar` (`0x240` bytes) with `++i` matching both 7-byte REX-prefixed `48 FF 15 <disp32>` and 6-byte `FF 15 <disp32>` indirect calls.

- Across Windows 10 `10240`, `10586`, `14393`, `15063`, `16299`, and `17134`, `_DrawBar` emitted a 6-byte `FF 15` call to `uxtheme!#121`.
- On Windows 10 1809 (`17763`), `_DrawBar` emitted a 7-byte `48 FF 15` call at offset `K`. The loop matched it at `K` (`count = 1`), then incremented `i` to `K + 1` and matched the exact same instruction's inner `FF 15` (`K + 1 + 6 + disp == K + 7 + disp`), bumping `count` to `2` and failing closed (`Expected exactly one ordinary UxTheme ordinal-121 call; found 2`).

**Fix (`0.16`)**: Advance `i += callLength - 1;` after a validated call match so a 7-byte `48 FF 15` call is never double-counted.

**Additional hardening (`0.17`)**: `HasUxThemeOrdinalColorCallContext` now accepts any of the three equivalent `r9d = 1` register-setup patterns (`mov r9d, 1`, `mov r12d, 1; mov r9d, r12d`, or `mov r13d, 1; mov r9d, r13d`) across `10240–17763` rather than gating each register allocation to hardcoded build-number ranges, protecting against future LTSC servicing updates changing compiler register selection.

## Winbindex 11-build verification matrix (`explorer.exe`, x64)

| Build | Version | Timestamp / VirtualSize | Backend family | Color callsite | `TaskListOff` | `TaskBand` check |
|---|---|---|---|---|---|---|
| `10240` (1507) | `10.0.10240.21072` | `0x686382E5` / `0x44E000` | UxTheme `#121` | PASS (`FF 15`, 6B, `r9<-r12=1`) | `0x28` | PASS (`0x40`) |
| `10586` (1511) | `10.0.10586.839` | `0x58BA36BD` / `0x44B000` | UxTheme `#121` | PASS (`FF 15`, 6B, `r9<-r12=1`) | `0x28` | PASS (`0x40`) |
| `14393` (1607) | `10.0.14393.9685` | `0x6AEC36BD` / `0x473000` | UxTheme `#121` | PASS (`FF 15`, 6B, `r9d=1`) | `0x28` | PASS (`0x28`) |
| `15063` (1703) | `10.0.15063.2614` | `0xC46BBE04` / `0x49C000` | UxTheme `#121` | PASS (`FF 15`, 6B, `r9d=1`) | `0x28` | PASS (`0x30`) |
| `16299` (1709) | `10.0.16299.1992` | `0xE7C23E3E` / `0x3C6000` | UxTheme `#121` | PASS (`FF 15`, 6B, `r9d=1`) | `0x28` | PASS (`0x30`) |
| `17134` (1803) | `10.0.17134.2208` | `0x084AF960` / `0x3EC000` | UxTheme `#121` | PASS (`FF 15`, 6B, `r9<-r13=1`) | `0x28` | PASS (`0x30`) |
| `17763` (1809) | `10.0.17763.9623` | `0x812FFF89` / `0x42B000` | UxTheme `#121` | PASS (`48 FF 15`, 7B, `r9<-r13=1`) | `0x28` | PASS (`0x30`) |
| `18362` (1903/1909) | `10.0.18362.2274` | `0xD6C9BC7D` / `0x485000` | ImmersiveImpl | PASS (`E8`, `r9d=1, r8=0`) | `0x28` | PASS (`0x30`) |
| `19041` (2004–22H2) | `10.0.19041.7940` | `0x5F9B1374` / `0x5CA000` | ImmersiveImpl | PASS (`E8`, `r9d=1, r8=0`) | `0x28` | PASS (`0x30`) |
| `22000` (Win11 21H2) | `10.0.22000.3079` | `0xF17E3E0F` / `0x4D3000` | Win11 classic | PASS (`E8 + 44 8B C8` -> `0x186af8`) | `0x28` | PASS (`0x30`) |
| `22621` (Win11 22H2/23H2) | `10.0.22621.7714` | `0x126F6BE4` / `0x554000` | Win11 classic | PASS (`E8 + 44 8B C8` -> `0x20d518`) | `0x28` | PASS (`0x30`) |

Note: Server 2022 (`20348`) was not present in the public Winbindex `explorer.exe.json.gz` index and retains its previously validated `R10` path. On `17763`, `ResolveExplorerSymbolsOffline` falls back cleanly to public symbols because `CTaskListWnd::QueryInterface` adjustor thunks differ from `19041+`.
