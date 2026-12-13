// ==WindhawkMod==
// @id              soft-lockscreen-hotkey
// @name            Soft Lockscreen Hotkey
// @description     Triggers Windows' genuine Modern Standby soft lockscreen on demand with a hotkey directly from winlogon.exe—single-process, survives explorer.exe crashes, no display-off, no registry/power edits, and works with Windows Hello or "Require sign-in: Never/Every time".
// @version         0.3.0
// @author          Antonomasia3rd
// @include         winlogon.exe
// @architecture    x86-64
// @compilerOptions -luser32 -std=c++17
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# Soft Lockscreen Hotkey

Directly triggers Windows' **genuine** Modern Standby soft lockscreen
(`winlogon.exe` -> `WlStateMachineSetSignal(<DisplayOff>)` ->
`WLGeneric_DelayLock_Execute` -> `WluiDelayLocked` -> `LogonUI.exe` /
`LockApp.exe` `*NoPassword`) on demand with a hotkey—**without turning the
display off** and **without injecting into `explorer.exe`**.

## How it works

Everything runs inside **`winlogon.exe`** alone:

1. **Dynamic symbol resolution (no hardcoded RVAs or signal IDs)**:
   - Resolves `WlStateMachineSetSignal` via Windhawk's public `winlogon.pdb`
     symbols.
   - Resolves the exact `DisplayOff` signal ID dynamically by locating
     `&g_xWl_DisplayOff_Signal` inside `g_rpWLGeneric_Signals` (for example,
     `0x1E` on Windows 10 1507 and `0x22` on Windows 10 2004+ / Windows 11).
   - Hooks `WlLockGetDelayLockInterval` (falling back to
     `WlLockGetDelayLockSettings` on older Windows 8.1/10 builds) with a
     one-shot override so the soft lockscreen triggers even when `"Require
     sign-in"` is set to **Never** or **Every time**, or when Windows Hello is
     enrolled.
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
list**, include `winlogon.exe` if it is excluded on your system). Windhawk
downloads Microsoft's public `winlogon.pdb` symbols automatically.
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
    before escalating to a real lock. Windows clamps this to 60–900 seconds.
  $options:
  - "60": 1 minute
  - "180": 3 minutes
  - "300": 5 minutes
  - "900": 15 minutes (maximum Windows allows)
- enableLogging: false
  $name: Verbose logging
  $description: Log state transitions and diagnostics to Windhawk's mod log.
*/
// ==/WindhawkModSettings==

#include <windows.h>

#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cwctype>
#include <string>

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
        if (*delayStr) {
            unsigned long parsed = wcstoul(delayStr, nullptr, 10);
            if (parsed >= 60 && parsed <= 900) {
                delaySec = static_cast<DWORD>(parsed);
            }
        }
        Wh_FreeStringSetting(delayStr);
    }
    g_delaySeconds.store(delaySec, std::memory_order_relaxed);
}

// ---------------------------------------------------------------------------
// Winlogon Symbol Resolution & Delay-Lock Hook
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

bool ResolveWinlogonSymbols(void*& outSetSignal,
                            void*& outGetDelayInterval,
                            DWORD& outDisplayOffSignalId) {
    outSetSignal = nullptr;
    outGetDelayInterval = nullptr;
    outDisplayOffSignalId = kFallbackDisplayOffSignal;

    HMODULE winlogonModule = GetModuleHandleW(nullptr);
    if (!winlogonModule) {
        return false;
    }

    WH_FIND_SYMBOL sym{};
    HANDLE search = Wh_FindFirstSymbol(winlogonModule, nullptr, &sym);
    if (!search) {
        LogAlways(
            L"[winlogon] Wh_FindFirstSymbol failed (symbols unavailable for winlogon.exe)");
        return false;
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
            LogInfo(L"[winlogon] Resolved WlStateMachineSetSignal -> %p (%s)",
                    sym.address, undec);
        } else if (!delayIntervalAddr &&
                   MatchesSymbol(dec, undec, L"?WlLockGetDelayLockInterval@@",
                                 L"WlLockGetDelayLockInterval(",
                                 L"WlLockGetDelayLockInterval")) {
            delayIntervalAddr = sym.address;
            LogInfo(
                L"[winlogon] Resolved WlLockGetDelayLockInterval -> %p (%s)",
                sym.address, undec);
        } else if (!delaySettingsAddr &&
                   MatchesSymbol(dec, undec, L"?WlLockGetDelayLockSettings@@",
                                 L"WlLockGetDelayLockSettings(",
                                 L"WlLockGetDelayLockSettings")) {
            delaySettingsAddr = sym.address;
            LogInfo(
                L"[winlogon] Resolved WlLockGetDelayLockSettings -> %p (%s)",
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

        if (outSetSignal && delayIntervalAddr && delaySettingsAddr &&
            signalsTable && displayOffSignalPtr) {
            break;
        }
    } while (Wh_FindNextSymbol(search, &sym));

    Wh_FindCloseSymbol(search);

    outGetDelayInterval =
        delayIntervalAddr ? delayIntervalAddr : delaySettingsAddr;

    if (signalsTable && displayOffSignalPtr) {
        bool foundSignal = false;
        for (DWORD i = 0; i < kMaxSignalTableScan; ++i) {
            if (signalsTable[i] == displayOffSignalPtr) {
                outDisplayOffSignalId = i;
                foundSignal = true;
                LogInfo(
                    L"[winlogon] Resolved DisplayOff signal ID dynamically -> 0x%lX",
                    outDisplayOffSignalId);
                break;
            }
        }
        if (!foundSignal) {
            LogAlways(
                L"[winlogon] g_xWl_DisplayOff_Signal not found in g_rpWLGeneric_Signals; falling back to 0x%lX",
                outDisplayOffSignalId);
        }
    } else {
        LogInfo(
            L"[winlogon] Signal table symbols unavailable; using default DisplayOff signal ID 0x%lX",
            outDisplayOffSignalId);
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
    LogInfo(L"[winlogon] Registered soft lockscreen hotkey '%s' on Default desktop",
            g_hotkeySpec.c_str());
}

LRESULT CALLBACK HotkeyWndProc(HWND hwnd,
                               UINT msg,
                               WPARAM wParam,
                               LPARAM lParam) {
    switch (msg) {
        case WM_CREATE:
            g_hotkeyHwnd.store(hwnd, std::memory_order_release);
            ApplyHotkeySetting(hwnd);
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

DWORD WINAPI HotkeyThreadProc(void*) {
    HDESK origDesktop = GetThreadDesktop(GetCurrentThreadId());
    HDESK defaultDesktop = nullptr;

    // Wait until WinSta0\Default exists (important when winlogon starts at boot
    // before the interactive desktop is created).
    for (;;) {
        defaultDesktop = OpenDesktopW(
            L"Default", 0, FALSE,
            DESKTOP_READOBJECTS | DESKTOP_WRITEOBJECTS | DESKTOP_CREATEWINDOW |
                DESKTOP_HOOKCONTROL);
        if (defaultDesktop) {
            if (SetThreadDesktop(defaultDesktop)) {
                break;
            }
            LogAlways(L"[winlogon] SetThreadDesktop(Default) failed: %lu",
                      GetLastError());
            CloseDesktop(defaultDesktop);
            defaultDesktop = nullptr;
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

    HWND hwnd = CreateWindowExW(0, kHotkeyWindowClass, L"", 0, 0, 0, 0, 0,
                                HWND_MESSAGE, nullptr, wc.hInstance, nullptr);
    if (!hwnd) {
        LogAlways(L"[winlogon] CreateWindowExW failed: %lu", GetLastError());
        if (atom) {
            UnregisterClassW(kHotkeyWindowClass, wc.hInstance);
        }
        if (origDesktop) {
            SetThreadDesktop(origDesktop);
        }
        CloseDesktop(defaultDesktop);
        return 1;
    }

    // Handle the case where Wh_ModUninit signaled stop before WM_CREATE stored
    // g_hotkeyHwnd.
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
    LogInfo(L"[winlogon] Hotkey thread stopped");
    return 0;
}

}  // namespace

BOOL Wh_ModInit() {
    LoadCommonSettings();

    void* setSignalAddr = nullptr;
    void* getDelayIntervalAddr = nullptr;
    if (!ResolveWinlogonSymbols(setSignalAddr, getDelayIntervalAddr,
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
    if (g_hotkeyThread) {
        WaitForSingleObject(g_hotkeyThread, 5000);
        CloseHandle(g_hotkeyThread);
        g_hotkeyThread = nullptr;
    }
    if (g_stopEvent) {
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