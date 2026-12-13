// ==WindhawkMod==
// @id              soft-lockscreen-hotkey
// @name            Soft Lockscreen Hotkey
// @description     Triggers Windows' genuine Modern Standby soft lockscreen on demand with a hotkey directly from winlogon.exe—single-process, symbol-free offline resolution (Win 8.0–11), survives explorer.exe crashes, no display-off, no registry/power edits, and works with Windows Hello or "Require sign-in: Never/Every time".
// @version         0.4.2
// @author          Antonomasia3rd
// @include         winlogon.exe
// @architecture    x86-64
// @compilerOptions -luser32 -lwtsapi32 -std=c++17
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# Soft Lockscreen Hotkey

Directly triggers Windows' **genuine** Modern Standby soft lockscreen
(`winlogon.exe` -> `WlStateMachineSetSignal(<DisplayOff>)` ->
`WLGeneric_DelayLock_Execute` -> `WluiDelayLocked` -> `LogonUI.exe` /
`LockApp.exe` `*NoPassword`) on demand with a hotkey—**without turning the
display off**, **without injecting into `explorer.exe`**, and **without
requiring an internet connection for symbols**.

## How it works

Everything runs inside **`winlogon.exe`** alone:

1. **Symbol-free structural image resolution (instant & offline, Windows 8.0–11)**:
   - Reads the loaded `winlogon.exe` image directly (`.pdata` unwind tables,
     string/pointer xrefs, and invariant machine-code structure) to locate:
     - `WlStateMachineSetSignal`
     - `WlLockGetDelayLockInterval` (Windows 10 1809+ / Windows 11) or
       `WlLockGetDelayLockSettings` (Windows 8.0 / 8.1 / Windows 10 1507)
     - The exact `DisplayOff` signal ID by locating `L"Action_Succeeded"` ->
       `g_rpWLGeneric_Signals[0]` and `L"Wl_DisplayOff"` ->
       `&g_xWl_DisplayOff_Signal` (`0x1E` on Windows 8.0 / 8.1 / 10 1507,
       `0x22` on Windows 10 2004+ / Windows 11).
   - Verified offline against `winlogon.exe` from Windows 8.0 (`9200`),
     Windows 8.1 (`9600`), Windows 10 (`10240`, `19041`), and Windows 11
     (`22621`, `26100`).
   - Only falls back to Windhawk's `winlogon.pdb` symbols if a future build
     cannot be structurally confirmed.
2. **In-process hotkey thread on `WinSta0\Default`**:
   - A dedicated worker thread attaches to the interactive `Default` desktop
     (`OpenDesktopW(L"Default", ...)` + `SetThreadDesktop`), registers the
     global hotkey (default `Shift+Win+L`), waits for key release so key-up
     doesn't dismiss the soft lockscreen, arms the one-shot delay override, and
     calls `WlStateMachineSetSignal` directly in-process.
   - Because `explorer.exe` is not involved, the hotkey keeps working even if
     `explorer.exe` crashes or is restarted.

## Benefits over display-off or presentation-only workarounds

- **Genuine Windows soft lockscreen**: Uses Winlogon's real `DelayLock` state
  machine (automatically escalates to a real lock after the configured duration).
- **Works offline**: No PDB downloads required on supported builds.
- **Single injected process**: Only `winlogon.exe` is injected.
- **Zero monitor flicker / display-off**: `SC_MONITORPOWER` is never sent.
- **Zero registry or power-scheme edits**: `DelayLockInterval` and
  `CONSOLELOCK` are never modified.
- **Works under every condition**:
  - Non-Modern-Standby (S3 / desktop) PCs
  - Windows Hello enrolled
  - `"Require sign-in"` set to **Never** or **Every time**
  - Domain-joined PCs without `AllowDomainDelayLock`

## Windhawk prerequisite

Make sure Windhawk is allowed to inject into `winlogon.exe` (in Windhawk:
**Settings -> Advanced settings -> More advanced settings -> Process inclusion
list**, include `winlogon.exe` if it is excluded on your system).
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- hotkey: Shift+Win+L
  $name: Hotkey
  $description: >-
    Global hotkey to trigger the soft lockscreen (e.g. Shift+Win+L,
    Alt+Win+L, Ctrl+Alt+L, Ctrl+Shift+F12). Leave empty to disable.
- signInAfterSeconds: "300"
  $name: Soft-lock duration before real lock
  $description: >-
    How long Windows keeps the soft lockscreen dismissible without signing in
    before escalating to a real lock. Choose Indefinite to keep the soft
    lockscreen open without escalating (~24.8 days, max safe 32-bit timer).
  $options:
  - "60": 1 minute
  - "180": 3 minutes
  - "300": 5 minutes
  - "900": 15 minutes
  - "indefinite": Indefinite (never escalate to real lock)
- enableLogging: false
  $name: Verbose logging
  $description: Log state transitions and diagnostics to Windhawk's mod log.
*/
// ==/WindhawkModSettings==

#include <windows.h>
#include <wtsapi32.h>

#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cwctype>
#include <string>
#include <vector>

namespace {

// ---------------------------------------------------------------------------
// Constants & Shared State
// ---------------------------------------------------------------------------

constexpr wchar_t kHotkeyWindowClass[] = L"SoftLockscreenHotkey.WinlogonWindow";

constexpr int kHotkeyId = 0x534C;  // 'SL'
constexpr UINT kMsgReloadSettings = WM_APP + 1;
constexpr UINT_PTR kTimerWaitKeyRelease = 1;

constexpr DWORD kKeyReleasePollMs = 40;
constexpr DWORD kMaxKeyReleaseWaitMs = 1000;
constexpr DWORD kDesktopRetryMs = 500;
constexpr DWORD kFallbackDisplayOffSignal = 0x22;
constexpr DWORD kMaxSignalTableScan = 64;
constexpr DWORD kOverrideExpiryMs = 5000;
// Max seconds that fit in a signed 32-bit millisecond timer (2147483 * 1000
// = 0x7FFFFF38 ms ~= 24.85 days), avoiding overflow on all Windows 8.0-11 builds.
constexpr DWORD kIndefiniteDelaySeconds = 2147483;

using WlStateMachineSetSignal_t = DWORD(WINAPI*)(DWORD signal,
                                                 void* signalData);
using WlLockGetDelayLockInterval_t = void(WINAPI*)(void* globalContext,
                                                   DWORD* outInterval);

std::atomic<bool> g_verboseLogging{false};
std::atomic<DWORD> g_delaySeconds{300};

WlStateMachineSetSignal_t g_pWlStateMachineSetSignal = nullptr;
WlLockGetDelayLockInterval_t g_pWlLockGetDelayLockOriginal = nullptr;
DWORD g_displayOffSignalId = kFallbackDisplayOffSignal;

std::atomic<DWORD> g_pendingOverrideSeconds{0};
std::atomic<ULONGLONG> g_pendingOverrideExpiryTick{0};

HANDLE g_stopEvent = nullptr;
HANDLE g_hotkeyThread = nullptr;
std::atomic<HWND> g_hotkeyHwnd{nullptr};

// Hotkey worker-thread-only state
std::wstring g_hotkeySpec = L"Shift+Win+L";
bool g_hotkeyRegistered = false;
UINT g_registeredMods = 0;
UINT g_registeredVk = 0;
bool g_waitingKeyRelease = false;
ULONGLONG g_keyReleaseDeadline = 0;
bool g_wtsRegistered = false;
bool g_reattachDesktop = false;

// ---------------------------------------------------------------------------
// Logging & Settings
// ---------------------------------------------------------------------------

void LogInfo(const wchar_t* fmt, ...) {
    if (!g_verboseLogging.load(std::memory_order_relaxed)) {
        return;
    }
    wchar_t buf[1024];
    va_list args;
    va_start(args, fmt);
    _vsnwprintf(buf, ARRAYSIZE(buf) - 1, fmt, args);
    va_end(args);
    buf[ARRAYSIZE(buf) - 1] = L'\0';
    Wh_Log(L"%s", buf);
}

void LogAlways(const wchar_t* fmt, ...) {
    wchar_t buf[1024];
    va_list args;
    va_start(args, fmt);
    _vsnwprintf(buf, ARRAYSIZE(buf) - 1, fmt, args);
    va_end(args);
    buf[ARRAYSIZE(buf) - 1] = L'\0';
    Wh_Log(L"%s", buf);
}

void LoadCommonSettings() {
    g_verboseLogging.store(Wh_GetIntSetting(L"enableLogging") != 0,
                           std::memory_order_relaxed);

    DWORD delaySec = 300;
    PCWSTR delayStr = Wh_GetStringSetting(L"signInAfterSeconds");
    if (delayStr) {
        if (_wcsicmp(delayStr, L"indefinite") == 0) {
            delaySec = kIndefiniteDelaySeconds;
        } else if (*delayStr) {
            unsigned long parsed = wcstoul(delayStr, nullptr, 10);
            if (parsed >= 1 && parsed <= kIndefiniteDelaySeconds) {
                delaySec = static_cast<DWORD>(parsed);
            }
        }
        Wh_FreeStringSetting(delayStr);
    }
    g_delaySeconds.store(delaySec, std::memory_order_relaxed);
}

// ---------------------------------------------------------------------------
// Symbol-Free Structural PE Image Resolver (Offline, Win 8.0 - Win 11)
// ---------------------------------------------------------------------------

struct ImageSection {
    DWORD rva;
    DWORD size;
    DWORD characteristics;
};

struct RuntimeFuncEntry {
    DWORD beginRva;
    DWORD endRva;
};

struct LoadedImageInfo {
    const BYTE* base = nullptr;
    DWORD sizeOfImage = 0;
    std::vector<ImageSection> sections;
    std::vector<RuntimeFuncEntry> pdata;
};

bool ParseLoadedImage(HMODULE module, LoadedImageInfo& out) {
    if (!module) {
        return false;
    }
    const auto* base = reinterpret_cast<const BYTE*>(module);
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0 ||
        dos->e_lfanew > 0x100000) {
        return false;
    }
    const auto* nt =
        reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE ||
        nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC) {
        return false;
    }

    out.base = base;
    out.sizeOfImage = nt->OptionalHeader.SizeOfImage;
    out.sections.clear();
    out.pdata.clear();

    const IMAGE_SECTION_HEADER* sec = IMAGE_FIRST_SECTION(nt);
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i) {
        DWORD sz = sec[i].Misc.VirtualSize ? sec[i].Misc.VirtualSize
                                           : sec[i].SizeOfRawData;
        if (sz == 0 || sec[i].VirtualAddress >= out.sizeOfImage) {
            continue;
        }
        if (sz > out.sizeOfImage - sec[i].VirtualAddress) {
            sz = out.sizeOfImage - sec[i].VirtualAddress;
        }
        out.sections.push_back(
            {sec[i].VirtualAddress, sz, sec[i].Characteristics});
    }

    const IMAGE_DATA_DIRECTORY& excDir =
        nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION];
    if (excDir.VirtualAddress != 0 &&
        excDir.VirtualAddress < out.sizeOfImage &&
        excDir.Size >= sizeof(RUNTIME_FUNCTION) &&
        excDir.Size <= out.sizeOfImage - excDir.VirtualAddress) {
        const auto* rf = reinterpret_cast<const RUNTIME_FUNCTION*>(
            base + excDir.VirtualAddress);
        const size_t count = excDir.Size / sizeof(RUNTIME_FUNCTION);
        out.pdata.reserve(count);
        for (size_t i = 0; i < count; ++i) {
            if (rf[i].BeginAddress < rf[i].EndAddress &&
                rf[i].EndAddress <= out.sizeOfImage) {
                out.pdata.push_back({rf[i].BeginAddress, rf[i].EndAddress});
            }
        }
    }

    return !out.sections.empty() && !out.pdata.empty();
}

bool FindFunctionRange(const LoadedImageInfo& img,
                       DWORD rva,
                       RuntimeFuncEntry& out) {
    for (const auto& fn : img.pdata) {
        if (rva >= fn.beginRva && rva < fn.endRva) {
            out = fn;
            return true;
        }
    }
    return false;
}

bool FindUniqueWideStringRva(const LoadedImageInfo& img,
                             const wchar_t* str,
                             DWORD& outRva) {
    const size_t byteLen = (wcslen(str) + 1) * sizeof(wchar_t);
    const auto* needle = reinterpret_cast<const BYTE*>(str);
    DWORD found = 0;
    size_t hits = 0;

    for (const auto& sec : img.sections) {
        if ((sec.characteristics & IMAGE_SCN_MEM_READ) == 0 ||
            (sec.characteristics & IMAGE_SCN_MEM_DISCARDABLE) != 0) {
            continue;
        }
        if (sec.size < byteLen) {
            continue;
        }
        const BYTE* p = img.base + sec.rva;
        const size_t limit = sec.size - byteLen;
        for (size_t i = 0; i <= limit; i += 2) {
            if (memcmp(p + i, needle, byteLen) == 0) {
                found = sec.rva + static_cast<DWORD>(i);
                ++hits;
                if (hits > 1) {
                    return false;
                }
            }
        }
    }

    if (hits == 1) {
        outRva = found;
        return true;
    }
    return false;
}

std::vector<DWORD> FindLeaXrefs(const LoadedImageInfo& img, DWORD targetRva) {
    std::vector<DWORD> hits;
    for (const auto& sec : img.sections) {
        if ((sec.characteristics & IMAGE_SCN_MEM_EXECUTE) == 0 ||
            sec.size < 7) {
            continue;
        }
        const BYTE* code = img.base + sec.rva;
        const size_t limit = sec.size - 7;
        for (size_t i = 0; i <= limit; ++i) {
            if ((code[i] == 0x48 || code[i] == 0x4C) && code[i + 1] == 0x8D &&
                (code[i + 2] & 0xC7) == 0x05) {
                INT32 disp = 0;
                memcpy(&disp, code + i + 3, sizeof(disp));
                const INT64 rip = static_cast<INT64>(sec.rva + i + 7);
                if (rip + disp == static_cast<INT64>(targetRva)) {
                    hits.push_back(sec.rva + static_cast<DWORD>(i));
                }
            }
        }
    }
    return hits;
}

std::vector<DWORD> FindDirectCallXrefs(const LoadedImageInfo& img,
                                       DWORD targetRva) {
    std::vector<DWORD> hits;
    for (const auto& sec : img.sections) {
        if ((sec.characteristics & IMAGE_SCN_MEM_EXECUTE) == 0 ||
            sec.size < 5) {
            continue;
        }
        const BYTE* code = img.base + sec.rva;
        const size_t limit = sec.size - 5;
        for (size_t i = 0; i <= limit; ++i) {
            if (code[i] == 0xE8) {
                INT32 disp = 0;
                memcpy(&disp, code + i + 1, sizeof(disp));
                const INT64 rip = static_cast<INT64>(sec.rva + i + 5);
                if (rip + disp == static_cast<INT64>(targetRva)) {
                    hits.push_back(sec.rva + static_cast<DWORD>(i));
                }
            }
        }
    }
    return hits;
}

std::vector<DWORD> FindAlignedPtrSlots(const LoadedImageInfo& img,
                                       ULONG_PTR targetVa) {
    std::vector<DWORD> slots;
    for (const auto& sec : img.sections) {
        if ((sec.characteristics & IMAGE_SCN_MEM_READ) == 0 ||
            (sec.characteristics & IMAGE_SCN_MEM_EXECUTE) != 0 ||
            (sec.characteristics & IMAGE_SCN_MEM_DISCARDABLE) != 0 ||
            sec.size < sizeof(ULONG_PTR)) {
            continue;
        }
        const DWORD startOff = (sec.rva % 8 == 0) ? 0 : (8 - (sec.rva % 8));
        for (DWORD off = startOff; off + sizeof(ULONG_PTR) <= sec.size;
             off += 8) {
            ULONG_PTR val = 0;
            memcpy(&val, img.base + sec.rva + off, sizeof(val));
            if (val == targetVa) {
                slots.push_back(sec.rva + off);
            }
        }
    }
    return slots;
}

bool StructuralFindSetSignal(const LoadedImageInfo& img, void*& outAddr) {
    // Invariant core of WlStateMachineSetSignal across Win 8.0 - Win 11 25H2:
    //   mov r8, [rcx+0x20]   ; 4C 8B 41 20
    //   mov rcx, [rcx]       ; 48 8B 09
    //   mov r8, [r8+rdx*8]   ; 4D 8B 04 D0
    //   call/jmp StateMachineSetSignal ; E8 or E9
    static constexpr BYTE kCore[] = {0x4C, 0x8B, 0x41, 0x20, 0x48, 0x8B,
                                     0x09, 0x4D, 0x8B, 0x04, 0xD0};
    static constexpr BYTE kMovR9Rdx[] = {0x4C, 0x8B, 0xCA};

    DWORD matchedEntryRva = 0;
    size_t hits = 0;

    for (const auto& sec : img.sections) {
        if ((sec.characteristics & IMAGE_SCN_MEM_EXECUTE) == 0 ||
            sec.size < sizeof(kCore) + 1) {
            continue;
        }
        const BYTE* code = img.base + sec.rva;
        const size_t limit = sec.size - sizeof(kCore) - 1;
        for (size_t i = 0; i <= limit; ++i) {
            if (memcmp(code + i, kCore, sizeof(kCore)) != 0) {
                continue;
            }
            const BYTE nextOp = code[i + sizeof(kCore)];
            if (nextOp != 0xE8 && nextOp != 0xE9) {
                continue;
            }
            const DWORD hitRva = sec.rva + static_cast<DWORD>(i);
            DWORD entryRva = 0;
            RuntimeFuncEntry fn{};
            if (FindFunctionRange(img, hitRva, fn)) {
                entryRva = fn.beginRva;
            } else {
                // Leaf function (tail-call, e.g. Win 11 24H2/25H2): walk back
                // up to 32 bytes for `mov r9, rdx` (4C 8B CA).
                const size_t scanStart = (i > 32) ? (i - 32) : 0;
                for (size_t j = i; j >= scanStart + sizeof(kMovR9Rdx); --j) {
                    const size_t cand = j - sizeof(kMovR9Rdx);
                    if (memcmp(code + cand, kMovR9Rdx, sizeof(kMovR9Rdx)) ==
                        0) {
                        entryRva = sec.rva + static_cast<DWORD>(cand);
                        break;
                    }
                    if (cand == 0) {
                        break;
                    }
                }
            }
            if (entryRva != 0) {
                if (hits == 0 || matchedEntryRva != entryRva) {
                    matchedEntryRva = entryRva;
                    ++hits;
                }
            }
        }
    }

    if (hits == 1) {
        outAddr = const_cast<BYTE*>(img.base + matchedEntryRva);
        return true;
    }
    return false;
}

bool StructuralFindDelayLock(const LoadedImageInfo& img, void*& outAddr) {
    DWORD strRva = 0;
    if (!FindUniqueWideStringRva(img, L"DelayLockInterval", strRva)) {
        return false;
    }
    const auto xrefs = FindLeaXrefs(img, strRva);
    if (xrefs.size() != 1) {
        return false;
    }

    RuntimeFuncEntry settingsFn{};
    if (!FindFunctionRange(img, xrefs[0], settingsFn)) {
        return false;
    }

    // Find unique direct callers of WlLockGetDelayLockSettings.
    const auto callerXrefs = FindDirectCallXrefs(img, settingsFn.beginRva);
    std::vector<DWORD> uniqueCallers;
    for (DWORD cx : callerXrefs) {
        RuntimeFuncEntry cfn{};
        if (FindFunctionRange(img, cx, cfn)) {
            bool exists = false;
            for (DWORD existing : uniqueCallers) {
                if (existing == cfn.beginRva) {
                    exists = true;
                    break;
                }
            }
            if (!exists) {
                uniqueCallers.push_back(cfn.beginRva);
            }
        }
    }

    // On Win 10 1809+ / Win 11, WlLockGetDelayLockSettings is called solely by
    // WlLockGetDelayLockInterval (which itself is called directly by
    // WLGeneric_DelayLock_Execute). On Win 8.0 / 8.1 / 10 1507, the sole caller
    // is WLGeneric_DelayLock_Execute itself (dispatched via state table, so 0
    // direct CALL xrefs).
    DWORD targetRva = settingsFn.beginRva;
    if (uniqueCallers.size() == 1 &&
        !FindDirectCallXrefs(img, uniqueCallers[0]).empty()) {
        targetRva = uniqueCallers[0];
    }

    outAddr = const_cast<BYTE*>(img.base + targetRva);
    return true;
}

bool StructuralFindDisplayOffSignalId(const LoadedImageInfo& img,
                                      DWORD& outSignalId) {
    DWORD actionSucceededStrRva = 0;
    DWORD displayOffStrRva = 0;
    if (!FindUniqueWideStringRva(img, L"Action_Succeeded",
                                 actionSucceededStrRva) ||
        !FindUniqueWideStringRva(img, L"Wl_DisplayOff", displayOffStrRva)) {
        return false;
    }

    const auto baseVa = reinterpret_cast<ULONG_PTR>(img.base);
    const auto sig0Candidates =
        FindAlignedPtrSlots(img, baseVa + actionSucceededStrRva);
    const auto dispCandidates =
        FindAlignedPtrSlots(img, baseVa + displayOffStrRva);
    if (sig0Candidates.empty() || dispCandidates.empty()) {
        return false;
    }

    DWORD matchedId = 0;
    size_t matchCount = 0;

    for (DWORD sig0Rva : sig0Candidates) {
        const auto tableStartSlots = FindAlignedPtrSlots(img, baseVa + sig0Rva);
        for (DWORD tblRva : tableStartSlots) {
            for (DWORD dispRva : dispCandidates) {
                const ULONG_PTR dispVa = baseVa + dispRva;
                for (DWORD k = 1; k < kMaxSignalTableScan; ++k) {
                    const DWORD slotRva = tblRva + k * 8;
                    if (slotRva + sizeof(ULONG_PTR) > img.sizeOfImage) {
                        break;
                    }
                    ULONG_PTR entry = 0;
                    memcpy(&entry, img.base + slotRva, sizeof(entry));
                    if (entry == dispVa) {
                        if (matchCount == 0 || matchedId != k) {
                            matchedId = k;
                            ++matchCount;
                        }
                    }
                }
            }
        }
    }

    if (matchCount == 1) {
        outSignalId = matchedId;
        return true;
    }
    return false;
}

bool ResolveWinlogonStructural(void*& outSetSignal,
                               void*& outGetDelayInterval,
                               DWORD& outDisplayOffSignalId) {
    LoadedImageInfo img;
    if (!ParseLoadedImage(GetModuleHandleW(nullptr), img)) {
        return false;
    }

    void* setSig = nullptr;
    void* delayLock = nullptr;
    DWORD sigId = 0;

    const bool okSet = StructuralFindSetSignal(img, setSig);
    const bool okDelay = StructuralFindDelayLock(img, delayLock);
    const bool okId = StructuralFindDisplayOffSignalId(img, sigId);

    if (okSet) {
        outSetSignal = setSig;
        LogInfo(L"[winlogon] Structural resolve WlStateMachineSetSignal -> %p",
                setSig);
    }
    if (okDelay) {
        outGetDelayInterval = delayLock;
        LogInfo(L"[winlogon] Structural resolve DelayLock -> %p", delayLock);
    }
    if (okId) {
        outDisplayOffSignalId = sigId;
        LogInfo(
            L"[winlogon] Structural resolve DisplayOff signal ID -> 0x%lX",
            sigId);
    }

    return okSet && okDelay && okId;
}

// ---------------------------------------------------------------------------
// Symbol Fallback & Delay-Lock Hook
// ---------------------------------------------------------------------------

void WINAPI WlLockGetDelayLock_Hook(void* globalContext, DWORD* outInterval) {
    DWORD overrideSec = g_pendingOverrideSeconds.load(std::memory_order_acquire);
    if (overrideSec != 0) {
        overrideSec =
            g_pendingOverrideSeconds.exchange(0, std::memory_order_acq_rel);
        const ULONGLONG expiry =
            g_pendingOverrideExpiryTick.load(std::memory_order_acquire);
        if (overrideSec != 0 && GetTickCount64() <= expiry) {
            if (outInterval) {
                *outInterval = overrideSec;
            }
            LogInfo(L"[winlogon] DelayLock interval overridden -> %lu s",
                    overrideSec);
            return;
        }
    }

    g_pWlLockGetDelayLockOriginal(globalContext, outInterval);
}

bool MatchesSymbol(const wchar_t* dec,
                   const wchar_t* undec,
                   const wchar_t* decPrefix,
                   const wchar_t* undecPrefix,
                   const wchar_t* undecExact) {
    return wcsstr(dec, decPrefix) != nullptr ||
           wcsstr(undec, undecPrefix) != nullptr ||
           wcscmp(undec, undecExact) == 0;
}

bool ResolveWinlogonTargets(void*& outSetSignal,
                            void*& outGetDelayInterval,
                            DWORD& outDisplayOffSignalId) {
    outSetSignal = nullptr;
    outGetDelayInterval = nullptr;
    outDisplayOffSignalId = kFallbackDisplayOffSignal;

    // 1. Offline symbol-free structural resolution first (instant, no network).
    if (ResolveWinlogonStructural(outSetSignal, outGetDelayInterval,
                                  outDisplayOffSignalId)) {
        LogInfo(L"[winlogon] Resolved all targets offline (symbol-free)");
        return true;
    }

    // 2. Fallback to Windhawk PDB symbols only for any target not structurally
    //    confirmed.
    LogInfo(
        L"[winlogon] Structural resolution incomplete; falling back to symbols");

    HMODULE winlogonModule = GetModuleHandleW(nullptr);
    if (!winlogonModule) {
        return false;
    }

    WH_FIND_SYMBOL sym{};
    HANDLE search = Wh_FindFirstSymbol(winlogonModule, nullptr, &sym);
    if (!search) {
        LogAlways(
            L"[winlogon] Wh_FindFirstSymbol failed (symbols unavailable for winlogon.exe)");
        return outSetSignal && outGetDelayInterval;
    }

    void* delayIntervalAddr = nullptr;
    void* delaySettingsAddr = nullptr;
    const void* const* signalsTable = nullptr;
    const void* displayOffSignalPtr = nullptr;

    do {
        const wchar_t* undec = sym.symbol ? sym.symbol : L"";
        const wchar_t* dec = sym.symbolDecorated ? sym.symbolDecorated : L"";

        if (!outSetSignal &&
            MatchesSymbol(dec, undec, L"?WlStateMachineSetSignal@@",
                          L"WlStateMachineSetSignal(",
                          L"WlStateMachineSetSignal")) {
            outSetSignal = sym.address;
            LogInfo(L"[winlogon] Symbol WlStateMachineSetSignal -> %p (%s)",
                    sym.address, undec);
        } else if (!outGetDelayInterval && !delayIntervalAddr &&
                   MatchesSymbol(dec, undec, L"?WlLockGetDelayLockInterval@@",
                                 L"WlLockGetDelayLockInterval(",
                                 L"WlLockGetDelayLockInterval")) {
            delayIntervalAddr = sym.address;
            LogInfo(L"[winlogon] Symbol WlLockGetDelayLockInterval -> %p (%s)",
                    sym.address, undec);
        } else if (!outGetDelayInterval && !delaySettingsAddr &&
                   MatchesSymbol(dec, undec, L"?WlLockGetDelayLockSettings@@",
                                 L"WlLockGetDelayLockSettings(",
                                 L"WlLockGetDelayLockSettings")) {
            delaySettingsAddr = sym.address;
            LogInfo(L"[winlogon] Symbol WlLockGetDelayLockSettings -> %p (%s)",
                    sym.address, undec);
        } else if (!signalsTable &&
                   MatchesSymbol(dec, undec, L"?g_rpWLGeneric_Signals@@",
                                 L"g_rpWLGeneric_Signals",
                                 L"g_rpWLGeneric_Signals")) {
            signalsTable = reinterpret_cast<const void* const*>(sym.address);
        } else if (!displayOffSignalPtr &&
                   MatchesSymbol(dec, undec, L"?g_xWl_DisplayOff_Signal@@",
                                 L"g_xWl_DisplayOff_Signal",
                                 L"g_xWl_DisplayOff_Signal")) {
            displayOffSignalPtr = sym.address;
        }

        if (outSetSignal &&
            (outGetDelayInterval || (delayIntervalAddr && delaySettingsAddr)) &&
            signalsTable && displayOffSignalPtr) {
            break;
        }
    } while (Wh_FindNextSymbol(search, &sym));

    Wh_FindCloseSymbol(search);

    if (!outGetDelayInterval) {
        outGetDelayInterval =
            delayIntervalAddr ? delayIntervalAddr : delaySettingsAddr;
    }

    if (signalsTable && displayOffSignalPtr) {
        for (DWORD i = 0; i < kMaxSignalTableScan; ++i) {
            if (signalsTable[i] == displayOffSignalPtr) {
                outDisplayOffSignalId = i;
                LogInfo(
                    L"[winlogon] Symbol DisplayOff signal ID -> 0x%lX",
                    outDisplayOffSignalId);
                break;
            }
        }
    }

    if (!outSetSignal) {
        LogAlways(L"[winlogon] Failed to resolve WlStateMachineSetSignal");
    }
    if (!outGetDelayInterval) {
        LogAlways(
            L"[winlogon] Failed to resolve WlLockGetDelayLockInterval or WlLockGetDelayLockSettings");
    }
    return outSetSignal && outGetDelayInterval;
}

void TriggerSoftLockscreen() {
    const DWORD delaySec = g_delaySeconds.load(std::memory_order_relaxed);
    g_pendingOverrideExpiryTick.store(GetTickCount64() + kOverrideExpiryMs,
                                      std::memory_order_release);
    g_pendingOverrideSeconds.store(delaySec, std::memory_order_release);

    const DWORD rc = g_pWlStateMachineSetSignal(g_displayOffSignalId, nullptr);
    LogInfo(L"[winlogon] WlStateMachineSetSignal(0x%lX) -> %lu (delay=%lus)",
            g_displayOffSignalId, rc, delaySec);
    if (rc != 0) {
        g_pendingOverrideSeconds.store(0, std::memory_order_release);
    }
}

// ---------------------------------------------------------------------------
// Hotkey Parsing & WinSta0\Default Worker Thread
// ---------------------------------------------------------------------------

std::wstring TrimUpper(const std::wstring& input) {
    size_t start = 0;
    while (start < input.size() && iswspace(input[start])) {
        ++start;
    }
    size_t end = input.size();
    while (end > start && iswspace(input[end - 1])) {
        --end;
    }
    std::wstring out;
    out.reserve(end - start);
    for (size_t i = start; i < end; ++i) {
        out.push_back(static_cast<wchar_t>(towupper(input[i])));
    }
    return out;
}

bool ParseHotkey(const std::wstring& spec, UINT& outMods, UINT& outVk) {
    outMods = 0;
    outVk = 0;
    std::wstring trimmed = TrimUpper(spec);
    if (trimmed.empty()) {
        return false;
    }

    size_t pos = 0;
    while (pos <= trimmed.size()) {
        size_t plus = trimmed.find(L'+', pos);
        std::wstring token = TrimUpper(plus == std::wstring::npos
                                           ? trimmed.substr(pos)
                                           : trimmed.substr(pos, plus - pos));
        if (token.empty()) {
            return false;
        }

        if (token == L"CTRL" || token == L"CONTROL") {
            outMods |= MOD_CONTROL;
        } else if (token == L"ALT") {
            outMods |= MOD_ALT;
        } else if (token == L"SHIFT") {
            outMods |= MOD_SHIFT;
        } else if (token == L"WIN" || token == L"WINDOWS" ||
                   token == L"SUPER") {
            outMods |= MOD_WIN;
        } else {
            if (outVk != 0) {
                return false;
            }
            if (token.size() == 1 &&
                ((token[0] >= L'A' && token[0] <= L'Z') ||
                 (token[0] >= L'0' && token[0] <= L'9'))) {
                outVk = static_cast<UINT>(token[0]);
            } else if (token.size() >= 2 && token[0] == L'F') {
                unsigned long fNum = wcstoul(token.c_str() + 1, nullptr, 10);
                if (fNum >= 1 && fNum <= 24) {
                    outVk = static_cast<UINT>(VK_F1 + (fNum - 1));
                } else {
                    return false;
                }
            } else if (token == L"PAUSE") {
                outVk = VK_PAUSE;
            } else if (token == L"SCROLL" || token == L"SCROLLLOCK") {
                outVk = VK_SCROLL;
            } else if (token == L"PRINTSCREEN" || token == L"PRTSC") {
                outVk = VK_SNAPSHOT;
            } else if (token == L"INSERT" || token == L"INS") {
                outVk = VK_INSERT;
            } else if (token == L"DELETE" || token == L"DEL") {
                outVk = VK_DELETE;
            } else if (token == L"HOME") {
                outVk = VK_HOME;
            } else if (token == L"END") {
                outVk = VK_END;
            } else if (token == L"PAGEUP" || token == L"PGUP") {
                outVk = VK_PRIOR;
            } else if (token == L"PAGEDOWN" || token == L"PGDN") {
                outVk = VK_NEXT;
            } else if (token == L"SPACE") {
                outVk = VK_SPACE;
            } else if (token == L"ESC" || token == L"ESCAPE") {
                outVk = VK_ESCAPE;
            } else {
                return false;
            }
        }

        if (plus == std::wstring::npos) {
            break;
        }
        pos = plus + 1;
    }

    return outVk != 0;
}

bool AreHotkeyKeysPressed() {
    auto isDown = [](int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; };
    if ((g_registeredMods & MOD_SHIFT) &&
        (isDown(VK_LSHIFT) || isDown(VK_RSHIFT) || isDown(VK_SHIFT))) {
        return true;
    }
    if ((g_registeredMods & MOD_CONTROL) &&
        (isDown(VK_LCONTROL) || isDown(VK_RCONTROL) || isDown(VK_CONTROL))) {
        return true;
    }
    if ((g_registeredMods & MOD_ALT) &&
        (isDown(VK_LMENU) || isDown(VK_RMENU) || isDown(VK_MENU))) {
        return true;
    }
    if ((g_registeredMods & MOD_WIN) &&
        (isDown(VK_LWIN) || isDown(VK_RWIN))) {
        return true;
    }
    if (g_registeredVk != 0 && isDown(static_cast<int>(g_registeredVk))) {
        return true;
    }
    return false;
}

void ApplyHotkeySetting(HWND hwnd) {
    LoadCommonSettings();
    PCWSTR hotkeyStr = Wh_GetStringSetting(L"hotkey");
    g_hotkeySpec = hotkeyStr ? hotkeyStr : L"";
    if (hotkeyStr) {
        Wh_FreeStringSetting(hotkeyStr);
    }

    if (g_hotkeyRegistered) {
        UnregisterHotKey(hwnd, kHotkeyId);
        g_hotkeyRegistered = false;
        g_registeredMods = 0;
        g_registeredVk = 0;
    }

    if (g_hotkeySpec.empty()) {
        LogInfo(L"[winlogon] Hotkey disabled (empty setting)");
        return;
    }

    UINT mods = 0;
    UINT vk = 0;
    if (!ParseHotkey(g_hotkeySpec, mods, vk)) {
        LogAlways(L"[winlogon] Invalid hotkey syntax: '%s'",
                  g_hotkeySpec.c_str());
        return;
    }

    if (!RegisterHotKey(hwnd, kHotkeyId, mods | MOD_NOREPEAT, vk)) {
        LogAlways(
            L"[winlogon] RegisterHotKey('%s') failed (error=%lu; likely already taken)",
            g_hotkeySpec.c_str(), GetLastError());
        return;
    }

    g_hotkeyRegistered = true;
    g_registeredMods = mods;
    g_registeredVk = vk;
    LogInfo(
        L"[winlogon] Registered soft lockscreen hotkey '%s' on Default desktop",
        g_hotkeySpec.c_str());
}

LRESULT CALLBACK HotkeyWndProc(HWND hwnd,
                               UINT msg,
                               WPARAM wParam,
                               LPARAM lParam) {
    switch (msg) {
        case WM_CREATE:
            g_hotkeyHwnd.store(hwnd, std::memory_order_release);
            g_wtsRegistered =
                WTSRegisterSessionNotification(hwnd, NOTIFY_FOR_THIS_SESSION) !=
                FALSE;
            ApplyHotkeySetting(hwnd);
            return 0;

        case WM_WTSSESSION_CHANGE:
            if (wParam == WTS_SESSION_LOGOFF) {
                LogInfo(
                    L"[winlogon] Session logoff detected; releasing Default desktop");
                g_reattachDesktop = true;
                DestroyWindow(hwnd);
            }
            return 0;

        case WM_HOTKEY:
            if (static_cast<int>(wParam) == kHotkeyId && !g_waitingKeyRelease) {
                g_waitingKeyRelease = true;
                g_keyReleaseDeadline = GetTickCount64() + kMaxKeyReleaseWaitMs;
                SetTimer(hwnd, kTimerWaitKeyRelease, kKeyReleasePollMs,
                         nullptr);
                LogInfo(L"[winlogon] Hotkey pressed; waiting for key release");
            }
            return 0;

        case WM_TIMER:
            if (wParam == kTimerWaitKeyRelease) {
                if (!g_waitingKeyRelease || !AreHotkeyKeysPressed() ||
                    GetTickCount64() >= g_keyReleaseDeadline) {
                    KillTimer(hwnd, kTimerWaitKeyRelease);
                    if (g_waitingKeyRelease) {
                        g_waitingKeyRelease = false;
                        TriggerSoftLockscreen();
                    }
                }
            }
            return 0;

        case kMsgReloadSettings:
            ApplyHotkeySetting(hwnd);
            return 0;

        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;

        case WM_DESTROY:
            KillTimer(hwnd, kTimerWaitKeyRelease);
            g_waitingKeyRelease = false;
            if (g_wtsRegistered) {
                WTSUnRegisterSessionNotification(hwnd);
                g_wtsRegistered = false;
            }
            if (g_hotkeyRegistered) {
                UnregisterHotKey(hwnd, kHotkeyId);
                g_hotkeyRegistered = false;
            }
            g_hotkeyHwnd.store(nullptr, std::memory_order_release);
            PostQuitMessage(0);
            return 0;

        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

bool IsSessionLoggedOn() {
    LPWSTR userName = nullptr;
    DWORD bytes = 0;
    if (!WTSQuerySessionInformationW(WTS_CURRENT_SERVER_HANDLE,
                                     WTS_CURRENT_SESSION, WTSUserName,
                                     &userName, &bytes)) {
        return true;
    }
    const bool loggedOn = (userName != nullptr && userName[0] != L'\0');
    if (userName) {
        WTSFreeMemory(userName);
    }
    return loggedOn;
}

DWORD WINAPI HotkeyThreadProc(void*) {
    HDESK origDesktop = GetThreadDesktop(GetCurrentThreadId());

    while (WaitForSingleObject(g_stopEvent, 0) != WAIT_OBJECT_0) {
        g_reattachDesktop = false;
        HDESK defaultDesktop = nullptr;

        // Wait until a user is logged on and WinSta0\Default exists (handles
        // boot startup and sign-out -> sign-in cycles cleanly).
        for (;;) {
            if (IsSessionLoggedOn()) {
                defaultDesktop = OpenDesktopW(
                    L"Default", 0, FALSE,
                    DESKTOP_READOBJECTS | DESKTOP_WRITEOBJECTS |
                        DESKTOP_CREATEWINDOW | DESKTOP_HOOKCONTROL);
                if (defaultDesktop) {
                    if (SetThreadDesktop(defaultDesktop)) {
                        break;
                    }
                    LogAlways(L"[winlogon] SetThreadDesktop(Default) failed: %lu",
                              GetLastError());
                    CloseDesktop(defaultDesktop);
                    defaultDesktop = nullptr;
                }
            }
            if (WaitForSingleObject(g_stopEvent, kDesktopRetryMs) ==
                WAIT_OBJECT_0) {
                return 0;
            }
        }

        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = HotkeyWndProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.lpszClassName = kHotkeyWindowClass;
        ATOM atom = RegisterClassExW(&wc);

        HWND hwnd =
            CreateWindowExW(0, kHotkeyWindowClass, L"", 0, 0, 0, 0, 0,
                            HWND_MESSAGE, nullptr, wc.hInstance, nullptr);
        if (!hwnd) {
            LogAlways(L"[winlogon] CreateWindowExW failed: %lu",
                      GetLastError());
            if (atom) {
                UnregisterClassW(kHotkeyWindowClass, wc.hInstance);
            }
            if (origDesktop) {
                SetThreadDesktop(origDesktop);
            }
            CloseDesktop(defaultDesktop);
            if (WaitForSingleObject(g_stopEvent, kDesktopRetryMs) ==
                WAIT_OBJECT_0) {
                return 0;
            }
            continue;
        }

        // Handle the case where Wh_ModUninit signaled stop before WM_CREATE
        // stored g_hotkeyHwnd.
        if (WaitForSingleObject(g_stopEvent, 0) == WAIT_OBJECT_0) {
            PostMessageW(hwnd, WM_CLOSE, 0, 0);
        }

        MSG msg;
        while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }

        if (atom) {
            UnregisterClassW(kHotkeyWindowClass, wc.hInstance);
        }
        if (origDesktop) {
            SetThreadDesktop(origDesktop);
        }
        CloseDesktop(defaultDesktop);

        if (!g_reattachDesktop ||
            WaitForSingleObject(g_stopEvent, 0) == WAIT_OBJECT_0) {
            break;
        }

        // Wait for the old session user to clear so we don't immediately
        // re-open the dying Default desktop during logoff teardown.
        const ULONGLONG logoffWaitDeadline = GetTickCount64() + 5000;
        while (IsSessionLoggedOn() && GetTickCount64() < logoffWaitDeadline) {
            if (WaitForSingleObject(g_stopEvent, kDesktopRetryMs) ==
                WAIT_OBJECT_0) {
                return 0;
            }
        }
    }

    LogInfo(L"[winlogon] Hotkey thread stopped");
    return 0;
}

}  // namespace

BOOL Wh_ModInit() {
    LoadCommonSettings();

    void* setSignalAddr = nullptr;
    void* getDelayIntervalAddr = nullptr;
    if (!ResolveWinlogonTargets(setSignalAddr, getDelayIntervalAddr,
                                g_displayOffSignalId)) {
        return FALSE;
    }

    g_pWlStateMachineSetSignal =
        reinterpret_cast<WlStateMachineSetSignal_t>(setSignalAddr);

    if (!Wh_SetFunctionHook(
            getDelayIntervalAddr,
            reinterpret_cast<void*>(WlLockGetDelayLock_Hook),
            reinterpret_cast<void**>(&g_pWlLockGetDelayLockOriginal))) {
        LogAlways(L"[winlogon] Wh_SetFunctionHook(DelayLock) failed");
        return FALSE;
    }

    g_stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!g_stopEvent) {
        LogAlways(L"[winlogon] CreateEventW failed: %lu", GetLastError());
        return FALSE;
    }

    g_hotkeyThread =
        CreateThread(nullptr, 0, HotkeyThreadProc, nullptr, 0, nullptr);
    if (!g_hotkeyThread) {
        LogAlways(L"[winlogon] CreateThread failed: %lu", GetLastError());
        CloseHandle(g_stopEvent);
        g_stopEvent = nullptr;
        return FALSE;
    }

    LogInfo(L"[winlogon] Soft Lockscreen Hotkey initialized (single-process)");
    return TRUE;
}

void Wh_ModUninit() {
    g_pendingOverrideSeconds.store(0, std::memory_order_release);
    if (g_stopEvent) {
        SetEvent(g_stopEvent);
    }
    HWND hwnd = g_hotkeyHwnd.load(std::memory_order_acquire);
    if (hwnd) {
        PostMessageW(hwnd, WM_CLOSE, 0, 0);
    }
    bool threadExited = true;
    if (g_hotkeyThread) {
        const DWORD waitResult = WaitForSingleObject(g_hotkeyThread, 5000);
        if (waitResult == WAIT_OBJECT_0) {
            CloseHandle(g_hotkeyThread);
            g_hotkeyThread = nullptr;
        } else {
            threadExited = false;
            HMODULE pinnedModule = nullptr;
            static int s_pinAnchor = 0;
            GetModuleHandleExW(
                GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                    GET_MODULE_HANDLE_EX_FLAG_PIN,
                reinterpret_cast<LPCWSTR>(&s_pinAnchor),
                &pinnedModule);
            LogAlways(
                L"[winlogon] Hotkey thread did not exit in time (wait=%lu); pinning module",
                waitResult);
        }
    }
    if (threadExited && g_stopEvent) {
        CloseHandle(g_stopEvent);
        g_stopEvent = nullptr;
    }
}

void Wh_ModSettingsChanged() {
    LoadCommonSettings();
    HWND hwnd = g_hotkeyHwnd.load(std::memory_order_acquire);
    if (hwnd) {
        PostMessageW(hwnd, kMsgReloadSettings, 0, 0);
    }
}