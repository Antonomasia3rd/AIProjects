# 🔒 Windows 10 Lock Screen for Windows 11

Styles Windows 11's lock screen to match Windows 10's layout (**candidate 4 / 1.0.3**), alongside the **LockApp XAML Dumper (0.5.0)** capture tool.

## 🚀 Install (Candidate 4)

1. In Windhawk, paste [builds/windows-11-lockapp-styler.wh.cpp](builds/windows-11-lockapp-styler.wh.cpp) as your Lock Screen Styler source and compile.
2. Open **Advanced → Mod settings**, replace the entire field with [preferences/windows-10-lockscreen.advanced-settings.json](preferences/windows-10-lockscreen.advanced-settings.json), and click **Save** *(or paste [preferences/windows-10-lockscreen.wh.preferences.yaml](preferences/windows-10-lockscreen.wh.preferences.yaml) in the YAML editor—do not paste `.preset.json` into Advanced)*.
3. Lock your PC to test. Only run **one** XAML styler targeting `LockApp.exe` at a time.

*Want a quick partial theme without modifying the styler source? Use the [preferences-only file](preferences/compatibility/windows-10-lockscreen.preferences-only.advanced-settings.json).*

## 📂 Key Folders

- `builds/` — Ready-to-paste `.wh.cpp` files for Windhawk.
- `preferences/` — Advanced JSON, YAML, and preferences-only compatibility files.
- `sources/` & `releases/archive/` — Original upstream sources and earlier candidates for rollback.
- `markdowns/`, `tools/`, `reports/` — Validation scripts, capture guides ([DUMPER-0.5.0.md](markdowns/DUMPER-0.5.0.md), [CANDIDATE4.md](markdowns/CANDIDATE4.md), [VALIDATION.md](markdowns/VALIDATION.md)), and offline XAML comparison reports.

## 🛠️ Build & License

The `.wh.cpp` files compile directly in Windhawk. Local generator/validation scripts live under `tools/` (e.g., `tools/build.ps1`, `tools/validate-xaml.ps1`, `tools/package_candidate.py`). Modified sources remain **GPLv3** (see [LICENSE](LICENSE)).
