// ==WindhawkMod==
// @id              touchpad-touch-gestures
// @name            Touchpad Touchscreen-Style Gestures
// @description     Maps 3-finger and 4-finger Precision Touchpad swipes to Windows 11 touchscreen animations
// @version         0.4.0
// @author          Antonomasia
// @github          https://github.com/Antonomasia3rd
// @include         ctfmon.exe
// @include         explorer.exe
// @architecture    x86-64
// @compilerOptions -luser32 -lhid -ladvapi32 -lwtsapi32
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# Touchpad Touchscreen-Style Gestures

Reads multi-finger Precision Touchpad contacts via Windows Raw Input HID
(`HID_USAGE_PAGE_DIGITIZER` / `HID_USAGE_DIGITIZER_TOUCH_PAD`) and bridges
3-finger and 4-finger touches/swipes to synthetic touchscreen contacts
(`PT_TOUCH`), triggering Windows 11's native follow-the-finger touchscreen
animations for switching apps (3 fingers), switching virtual desktops
(4 fingers), Task View, and Show Desktop.

## How It Works

- **`ctfmon.exe` (UIAccess worker):** Runs the Raw HID reader and synthetic
  touch injector inside the interactive session's `ctfmon.exe` (`UIAccess=1`),
  so gestures work seamlessly even when an **elevated (Administrator)** window
  is in the foreground. If `ctfmon.exe` is not running or excluded, the shell's
  `explorer.exe` automatically acts as a fallback worker.
- **`explorer.exe` (native swipe suppressor):** Hooks
  `TouchpadSettingsManager::GetGestureTarget` in `twinui.dll` to suppress
  Windows' built-in 3-finger and 4-finger touchpad swipes automatically while
  a Raw HID listener is active (leaving 3- and 4-finger taps untouched), so you
  do not need to disable swipes manually in Windows Settings.
- **Drag vs. immediate activation:** In the default **On swipe/drag only** mode,
  synthetic touch contacts start once fingers move past the deadzone so quick
  3- and 4-finger taps remain untouched. Switch to **Immediate on touch
  (non-native)** if you want the preview as soon as 3 or 4 fingers land
  (overrides multi-finger taps).

## Requirement

Windows 11's 3- and 4-finger touchscreen gesture engine requires
`HKCU\Control Panel\Desktop\TouchGestureSetting` (`REG_DWORD`) to be `1`:
- Touchscreen devices: **Settings > Bluetooth & devices > Touch > Three- and
  four-finger touch gestures**.
- Non-touchscreen laptops: set the registry value to `1` manually, or turn on
  the opt-in **Auto-enable TouchGestureSetting** setting in this mod.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- enableThreeFinger: true
  $name: Enable 3-finger touchscreen animations
  $description: Bridge 3-finger Precision Touchpad touches/swipes to native 3-finger touchscreen animations (app switching, Task View, show desktop).
- enableFourFinger: true
  $name: Enable 4-finger touchscreen animations
  $description: Bridge 4-finger Precision Touchpad touches/swipes to native 4-finger touchscreen animations (virtual desktop switching, Task View, show desktop).
- suppressNativeSwipes: true
  $name: Suppress built-in Windows touchpad swipes
  $description: Hooks twinui.dll in explorer.exe to block Windows' default 3- and 4-finger touchpad swipe actions automatically (leaves taps untouched) so you don't need to set Swipes to Nothing in Settings.
- triggerMode: drag
  $name: Activation trigger
  $description: Drag waits for finger movement past the deadzone so quick 3- and 4-finger taps remain untouched. Immediate (non-native) triggers as soon as 3 or 4 fingers touch the touchpad and overrides multi-finger taps.
  $options:
  - drag: On swipe/drag only (preserve quick taps)
  - immediate: Immediate on touch (non-native; overrides multi-finger taps)
- sensitivity: 100
  $name: Swipe sensitivity (%)
  $description: Controls how far synthetic touch contacts travel across the screen relative to touchpad width (25 to 400).
- verticalSensitivity: 100
  $name: Vertical sensitivity multiplier (%, opt-in)
  $description: Multiplier for vertical swipe travel relative to horizontal sensitivity (50 to 400; default 100 = 1:1 native aspect ratio).
- swipeDeadzoneTenthsPct: 12
  $name: Swipe start deadzone (0.1% of touchpad width, Swipe mode)
  $description: Used in Swipe mode only. Minimum finger travel before injecting touch contacts (0 to 100; default 12 = 1.2%).
- fourFingerSettleMs: 24
  $name: 4-finger landing coalesce window (ms)
  $description: When both 3- and 4-finger gestures are enabled, briefly waits for a 4th finger before committing a 3-finger touch (0 to 80 ms).
- invertHorizontal: false
  $name: Invert horizontal swipe direction
  $description: Reverses left/right swipe direction.
- invertVertical: false
  $name: Invert vertical swipe direction
  $description: Reverses up/down swipe direction.
- palmRejection: false
  $name: Filter low-confidence HID contacts (non-native, opt-in)
  $description: Not Windows behaviour. Ignores touchpad contacts flagged as low-confidence/palm by the driver (HID Confidence usage 0x47) so a resting palm does not trigger 3- or 4-finger gestures.
- disableInFullscreen: false
  $name: Disable over fullscreen apps and games (non-native, opt-in)
  $description: Not Windows behaviour. Skips synthetic touch injection while a fullscreen D3D app, game, or presentation is active.
- injectionBackend: synthetic
  $name: Touch injection backend
  $description: Synthetic uses CreateSyntheticPointerDevice (cleanly destroyed on unload, with automatic fallback to legacy). Legacy uses InitializeTouchInjection + InjectTouchInput.
  $options:
  - synthetic: Synthetic pointer device (recommended)
  - legacy: Legacy touch injection (InjectTouchInput)
- autoEnableTouchGestures: false
  $name: Auto-enable TouchGestureSetting (non-native, opt-in)
  $description: Not Windows behaviour. If enabled, sets HKCU\Control Panel\Desktop\TouchGestureSetting = 1 on startup so Windows 11 enables 3- and 4-finger touch animations even on laptops without a physical touchscreen.
- diagnostics:
  - fileLogging: false
    $name: Enable file logging
    $description: Opt-in file logging for headless diagnostics (e.g. via tools/CollectWindhawkLogs.ps1).
  - fileLogPath: ""
    $name: File log path
    $description: Target .log file path (supports environment variables like %USERPROFILE%).
  $name: Diagnostics
*/
// ==/WindhawkModSettings==

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif

// @include-dep "dependencies/WindhawkCommon/wh_hook_drain.h"
// @include-dep "dependencies/WindhawkCommon/wh_file_log.h"

static wh_common::FileLogger g_fileLogger;

static void LoadFileLoggerSettings() {
    wh_common::LoadWindhawkFileLoggerSettings(g_fileLogger);
}

#define ModLog(...)                                                    \
    do {                                                               \
        Wh_Log(__VA_ARGS__);                                           \
        if (g_fileLogger.IsEnabled()) {                                \
            g_fileLogger.Logf(__LINE__, __func__, __VA_ARGS__);        \
        }                                                              \
    } while (0)

#include <hidusage.h>
#include <hidpi.h>
#include <wtsapi32.h>
#include <windhawk_utils.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <utility>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cwchar>
#include <cwctype>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

// ---------------------------------------------------------------------------
// Constants & Cross-Process Coordination
// ---------------------------------------------------------------------------

constexpr UINT WM_APP_SETTINGS = WM_APP + 1;
constexpr UINT WM_APP_AFTER_INIT = WM_APP + 2;

constexpr UINT_PTR kTimerKeepAlive = 1;
constexpr UINT_PTR kTimerSettle = 2;
constexpr UINT_PTR kTimerExplorerSync = 3;

constexpr UINT kKeepAliveMs = 16;
constexpr UINT kExplorerSyncMs = 1500;

constexpr PCWSTR kCtfmonActiveEventName =
    L"Local\\WindhawkTouchpadTouchGesturesCtfmonActive";

constexpr USAGE kPageGeneric = 0x01;
constexpr USAGE kUsageX = 0x30;
constexpr USAGE kUsageY = 0x31;
constexpr USAGE kPageDigitizer = 0x0D;
constexpr USAGE kUsageTouchPad = 0x05;
constexpr USAGE kUsageTipSwitch = 0x42;
constexpr USAGE kUsageConfidence = 0x47;
constexpr USAGE kUsageContactId = 0x51;
constexpr USAGE kUsageContactCount = 0x54;

constexpr UINT32 kMaxInjectedContacts = 4;
constexpr float kBaseScreenSpanFraction = 0.65f;
constexpr float kFallbackAspectRatioYOverX = 0.62f;
constexpr int kEdgeSafetyMarginPx = 32;

// ABI-compatible definition for CreateSyntheticPointerDevice / InjectSyntheticPointerInput
// (Windows 10 1809+ user32.dll) so compilation never depends on NTDDI_VERSION guards.
DECLARE_HANDLE(HSYNTHETICPOINTERDEVICE_LOCAL);

constexpr DWORD kPointerFeedbackNone = 3;

struct SyntheticPointerTypeInfo {
    POINTER_INPUT_TYPE type;
    union {
        POINTER_TOUCH_INFO touchInfo;
        POINTER_PEN_INFO penInfo;
    };
};

using PfnCreateSyntheticPointerDevice = HSYNTHETICPOINTERDEVICE_LOCAL(WINAPI*)(
    POINTER_INPUT_TYPE pointerType,
    ULONG maxCount,
    DWORD mode);
using PfnInjectSyntheticPointerInput = BOOL(WINAPI*)(
    HSYNTHETICPOINTERDEVICE_LOCAL device,
    const SyntheticPointerTypeInfo* pointerInfo,
    UINT32 count);
using PfnDestroySyntheticPointerDevice = VOID(WINAPI*)(
    HSYNTHETICPOINTERDEVICE_LOCAL device);

struct SyntheticPointerApi {
    PfnCreateSyntheticPointerDevice create = nullptr;
    PfnInjectSyntheticPointerInput inject = nullptr;
    PfnDestroySyntheticPointerDevice destroy = nullptr;
    bool loaded = false;

    bool EnsureLoaded() {
        if (!loaded) {
            loaded = true;
            HMODULE user32 = GetModuleHandleW(L"user32.dll");
            if (user32) {
                create = reinterpret_cast<PfnCreateSyntheticPointerDevice>(
                    reinterpret_cast<void*>(
                        GetProcAddress(user32, "CreateSyntheticPointerDevice")));
                inject = reinterpret_cast<PfnInjectSyntheticPointerInput>(
                    reinterpret_cast<void*>(
                        GetProcAddress(user32, "InjectSyntheticPointerInput")));
                destroy = reinterpret_cast<PfnDestroySyntheticPointerDevice>(
                    reinterpret_cast<void*>(
                        GetProcAddress(user32, "DestroySyntheticPointerDevice")));
            }
        }
        return create != nullptr && inject != nullptr && destroy != nullptr;
    }
};

// ---------------------------------------------------------------------------
// Settings & State
// ---------------------------------------------------------------------------

enum class ProcessRole {
    Unknown,
    Ctfmon,
    Explorer,
};

enum class InjectionBackend {
    Synthetic,
    Legacy,
};

enum class TriggerMode {
    Immediate,
    Swipe,
};

struct ModSettings {
    bool enableThreeFinger = true;
    bool enableFourFinger = true;
    bool suppressNativeSwipes = true;
    TriggerMode triggerMode = TriggerMode::Swipe;
    int sensitivity = 100;
    int verticalSensitivity = 100;
    int swipeDeadzoneTenthsPct = 12;
    int fourFingerSettleMs = 24;
    bool invertHorizontal = false;
    bool invertVertical = false;
    bool palmRejection = false;
    bool disableInFullscreen = false;
    InjectionBackend backend = InjectionBackend::Synthetic;
    bool autoEnableTouchGestures = false;
};

struct TouchpadDevice {
    HANDLE hDevice = nullptr;
    bool valid = false;
    ULONGLONG retryAfterTick = 0;
    bool hasContactCount = false;
    bool hasConfidence = false;
    USHORT contactCountCollection = 0;
    std::vector<BYTE> preparsed;
    std::vector<USHORT> fingerCollections;
    double rangeX = 0.0;
    double rangeY = 0.0;
    double physX = 0.0;
    double physY = 0.0;
    bool signedX = false;
    bool signedY = false;
    USHORT bitSizeX = 0;
    USHORT bitSizeY = 0;
};

struct RawContact {
    ULONG id = 0;
    LONG x = 0;
    LONG y = 0;
    bool tip = false;
    bool confidence = true;
};

struct PendingGesture {
    bool active = false;
    UINT32 fingerCount = 0;
    ULONGLONG startTickMs = 0;
    double downCentroidX = 0.0;
    double downCentroidY = 0.0;
    double lastCentroidX = 0.0;
    double lastCentroidY = 0.0;
    HANDLE hDevice = nullptr;
    const TouchpadDevice* device = nullptr;
};

struct ActiveTouchGesture {
    bool active = false;
    UINT32 contactCount = 0;  // 3 or 4
    double startCentroidX = 0.0;
    double startCentroidY = 0.0;
    double rangeX = 1.0;
    double rangeY = 1.0;
    float aspectYOverX = kFallbackAspectRatioYOverX;
    float dpiScale = 1.0f;
    RECT monitorRect = {};
    int anchorX = 0;
    int anchorY = 0;
    std::array<POINT, kMaxInjectedContacts> baseOffsets = {};
    std::array<POINTER_TOUCH_INFO, kMaxInjectedContacts> lastContacts = {};
};

ProcessRole g_role = ProcessRole::Unknown;

// Atomic mirrors for the twinui.dll hook (called on Explorer's input threads).
std::atomic<bool> g_hookEnableThreeFinger{true};
std::atomic<bool> g_hookEnableFourFinger{true};
std::atomic<bool> g_hookSuppressNativeSwipes{true};
std::atomic<bool> g_explorerHasRawListener{false};
std::atomic<bool> g_shuttingDown{false};
std::atomic<bool> g_afterInitDone{false};

// Dedicated worker thread state.
ModSettings g_settings;
SyntheticPointerApi g_synthApi;
HSYNTHETICPOINTERDEVICE_LOCAL g_synthDevice = nullptr;
bool g_legacyTouchInitialized = false;
bool g_usingLegacyFallback = false;

HANDLE g_readyEvent = nullptr;
std::atomic<bool> g_msgWindowReady{false};
HANDLE g_thread = nullptr;
std::atomic<DWORD> g_threadId{0};
wh_common::HookDrainState g_hookDrain;
std::atomic<bool> g_threadTimedOut{false};
HWND g_msgWindow = nullptr;
std::atomic<HWND> g_msgWindowAtomic{nullptr};
HANDLE g_ctfmonActiveEvent = nullptr;
bool g_wtsRegistered = false;
bool g_rawInputRegistered = false;

struct PendingHidFrame {
    std::vector<RawContact> contacts;
    ULONG expected = 0;
    ULONGLONG lastReportTickMs = 0;
};

std::map<HANDLE, TouchpadDevice> g_devices;
std::unordered_map<HANDLE, PendingHidFrame> g_pendingFrames;

PendingGesture g_pending;
ActiveTouchGesture g_gesture;
bool g_waitForAllReleased = false;

// twinui.dll suppression hook state (explorer.exe only).
using PfnGetGestureTarget = HRESULT(__cdecl*)(void* pThis, int type, int direction, void** target);
PfnGetGestureTarget g_getGestureTargetOriginal = nullptr;
SRWLOCK g_twinuiHookLock = SRWLOCK_INIT;
bool g_twinuiHookQueued = false;
bool g_twinuiHookInstalled = false;
bool g_twinuiHookGaveUp = false;
int g_twinuiHookAttempts = 0;
std::atomic<LONG> g_activeHookApplies{0};
SRWLOCK g_twinuiThreadLock = SRWLOCK_INIT;
HANDLE g_twinuiHookThread = nullptr;
HANDLE g_twinuiStopEvent = nullptr;
std::atomic<bool> g_twinuiThreadTimedOut{false};

using PfnQueryUserNotificationState = HRESULT(WINAPI*)(int* state);
using PfnGetDpiForMonitor = HRESULT(WINAPI*)(HMONITOR, int, UINT*, UINT*);
HMODULE g_shell32Mod = nullptr;
PfnQueryUserNotificationState g_pQueryUserNotificationState = nullptr;
bool g_shell32InitTried = false;
HMODULE g_shcoreMod = nullptr;
PfnGetDpiForMonitor g_pGetDpiForMonitor = nullptr;
bool g_shcoreInitTried = false;

// ---------------------------------------------------------------------------
// Process & Environment Helpers
// ---------------------------------------------------------------------------

int ClampInt(int value, int lo, int hi) {
    return (std::max)(lo, (std::min)(value, hi));
}

int SettingInt(PCWSTR name, int lo, int hi) {
    return ClampInt(Wh_GetIntSetting(name), lo, hi);
}

ProcessRole DetectProcessRole() {
    WCHAR path[MAX_PATH] = {};
    const DWORD len = GetModuleFileNameW(nullptr, path, ARRAYSIZE(path));
    if (len == 0 || len >= ARRAYSIZE(path)) {
        return ProcessRole::Unknown;
    }
    const WCHAR* name = wcsrchr(path, L'\\');
    name = name ? (name + 1) : path;
    if (_wcsicmp(name, L"ctfmon.exe") == 0) {
        return ProcessRole::Ctfmon;
    }
    if (_wcsicmp(name, L"explorer.exe") == 0) {
        return ProcessRole::Explorer;
    }
    return ProcessRole::Unknown;
}

bool CurrentProcessHasUIAccess() {
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) {
        return false;
    }
    DWORD uiAccess = 0;
    DWORD returned = 0;
    const BOOL ok = GetTokenInformation(
        token, TokenUIAccess, &uiAccess, sizeof(uiAccess), &returned);
    CloseHandle(token);
    return ok && uiAccess != 0;
}

bool IsCtfmonWorkerActive() {
    HANDLE ev = OpenEventW(SYNCHRONIZE, FALSE, kCtfmonActiveEventName);
    if (!ev) {
        return false;
    }
    const bool signaled = (WaitForSingleObject(ev, 0) == WAIT_OBJECT_0);
    CloseHandle(ev);
    return signaled;
}

bool IsFullscreenOrBusyActive() {
    if (!g_shell32InitTried) {
        g_shell32InitTried = true;
        g_shell32Mod = LoadLibraryExW(
            L"shell32.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (g_shell32Mod) {
            g_pQueryUserNotificationState =
                reinterpret_cast<PfnQueryUserNotificationState>(
                    reinterpret_cast<void*>(
                        GetProcAddress(g_shell32Mod, "SHQueryUserNotificationState")));
        }
    }

    if (!g_pQueryUserNotificationState) {
        return false;
    }
    int state = 0;
    if (FAILED(g_pQueryUserNotificationState(&state))) {
        return false;
    }
    // QUNS_BUSY (2), QUNS_RUNNING_D3D_FULL_SCREEN (3), QUNS_PRESENTATION_MODE (4)
    return state == 2 || state == 3 || state == 4;
}

int ShellWindowOwner() {
    HWND shell = GetShellWindow();
    if (!shell) {
        return 0;
    }
    DWORD pid = 0;
    GetWindowThreadProcessId(shell, &pid);
    return pid == GetCurrentProcessId() ? 1 : -1;
}

bool IsSecondaryExplorerCommandLine() {
    std::wstring cmd = GetCommandLineW();
    for (auto& ch : cmd) {
        ch = static_cast<wchar_t>(towlower(ch));
    }
    return cmd.find(L"/factory") != std::wstring::npos ||
           cmd.find(L"-embedding") != std::wstring::npos ||
           cmd.find(L"/separate") != std::wstring::npos;
}

UINT GetMonitorDpiSafe(HMONITOR mon) {
    if (!g_shcoreInitTried) {
        g_shcoreInitTried = true;
        g_shcoreMod = LoadLibraryExW(
            L"shcore.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (g_shcoreMod) {
            g_pGetDpiForMonitor = reinterpret_cast<PfnGetDpiForMonitor>(
                reinterpret_cast<void*>(
                    GetProcAddress(g_shcoreMod, "GetDpiForMonitor")));
        }
    }
    UINT dx = 96;
    UINT dy = 96;
    if (!g_pGetDpiForMonitor || !mon ||
        FAILED(g_pGetDpiForMonitor(mon, 0, &dx, &dy)) || dx < 96) {
        return 96;
    }
    return dx;
}

double LogicalRange(const HIDP_VALUE_CAPS& caps) {
    const LONGLONG range =
        static_cast<LONGLONG>(caps.LogicalMax) - static_cast<LONGLONG>(caps.LogicalMin);
    return range > 0 ? static_cast<double>(range) : 0.0;
}

double PhysicalRange(const HIDP_VALUE_CAPS& caps) {
    const LONGLONG range =
        static_cast<LONGLONG>(caps.PhysicalMax) - static_cast<LONGLONG>(caps.PhysicalMin);
    return range > 0 ? static_cast<double>(range) : 0.0;
}

void CheckTouchGestureSetting() {
    HKEY key = nullptr;
    const LSTATUS openRes = RegOpenKeyExW(
        HKEY_CURRENT_USER,
        L"Control Panel\\Desktop",
        0,
        KEY_QUERY_VALUE | (g_settings.autoEnableTouchGestures ? KEY_SET_VALUE : 0),
        &key);
    if (openRes != ERROR_SUCCESS) {
        return;
    }

    DWORD value = 0;
    DWORD type = 0;
    DWORD size = sizeof(value);
    const LSTATUS queryRes = RegQueryValueExW(
        key, L"TouchGestureSetting", nullptr, &type,
        reinterpret_cast<BYTE*>(&value), &size);
    const bool enabled =
        (queryRes == ERROR_SUCCESS && type == REG_DWORD && value != 0);

    if (!enabled) {
        if (g_settings.autoEnableTouchGestures) {
            const DWORD one = 1;
            const LSTATUS setRes = RegSetValueExW(
                key, L"TouchGestureSetting", 0, REG_DWORD,
                reinterpret_cast<const BYTE*>(&one), sizeof(one));
            if (setRes == ERROR_SUCCESS) {
                ModLog(L"Enabled HKCU\\Control Panel\\Desktop\\TouchGestureSetting = 1 (opt-in).");
                DWORD_PTR result = 0;
                SendMessageTimeoutW(
                    HWND_BROADCAST, WM_SETTINGCHANGE, 0,
                    reinterpret_cast<LPARAM>(L"Control Panel\\Desktop"),
                    SMTO_ABORTIFHUNG, 1000, &result);
            } else {
                ModLog(L"Failed to set TouchGestureSetting = 1 (error=%ld).", setRes);
            }
        } else {
            ModLog(
                L"Note: HKCU\\Control Panel\\Desktop\\TouchGestureSetting is not 1. "
                L"Windows 11 3-/4-finger touchscreen animations require it to be 1 "
                L"(enable in Settings > Touch, or turn on Auto-enable TouchGestureSetting).");
        }
    }
    RegCloseKey(key);
}

// ---------------------------------------------------------------------------
// Native Windows Precision Touchpad Swipe Suppression (explorer.exe / twinui.dll)
// ---------------------------------------------------------------------------

HRESULT __cdecl GetGestureTarget_Hook(
    void* pThis,
    int type,
    int direction,
    void** target) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    if (g_shuttingDown.load(std::memory_order_acquire)) {
        return g_getGestureTargetOriginal(pThis, type, direction, target);
    }
    if (!g_shuttingDown.load(std::memory_order_acquire) &&
        g_hookSuppressNativeSwipes.load(std::memory_order_acquire) &&
        target != nullptr &&
        direction >= 1 && direction <= 4) {
        const bool suppressThree =
            (type == 1 && g_hookEnableThreeFinger.load(std::memory_order_acquire));
        const bool suppressFour =
            (type == 2 && g_hookEnableFourFinger.load(std::memory_order_acquire));

        if (suppressThree || suppressFour) {
            // Fail-open gate: only suppress native swipes when a Raw HID
            // worker is actually active to handle them.
            const bool workerReady =
                g_explorerHasRawListener.load(std::memory_order_acquire) ||
                IsCtfmonWorkerActive();
            if (workerReady) {
                ModLog(L"Suppressed native touchpad swipe (type=%d, direction=%d).",
                       type, direction);
                *target = nullptr;
                return S_OK;
            }
        }
    } else {
        ModLog(L"Passing through native touchpad gesture (type=%d, direction=%d).",
               type, direction);
    }

    return g_getGestureTargetOriginal(pThis, type, direction, target);
}

void TryInstallTwinuiSuppressionHook() {
    if (g_shuttingDown.load(std::memory_order_acquire)) {
        return;
    }

    bool needLookup = false;
    AcquireSRWLockExclusive(&g_twinuiHookLock);
    if (g_twinuiHookInstalled || g_twinuiHookGaveUp ||
        g_shuttingDown.load(std::memory_order_acquire)) {
        ReleaseSRWLockExclusive(&g_twinuiHookLock);
        return;
    }
    needLookup = !g_twinuiHookQueued;
    ReleaseSRWLockExclusive(&g_twinuiHookLock);

    void* targetAddr = nullptr;
    bool lookupOk = false;
    if (needLookup) {
        HMODULE twinui = nullptr;
        if (!GetModuleHandleExW(
                GET_MODULE_HANDLE_EX_FLAG_PIN, L"twinui.dll", &twinui) ||
            !twinui) {
            return;
        }

        WindhawkUtils::SYMBOL_HOOK hooks[] = {
            {
                {LR"(public: virtual long __cdecl TouchpadSettingsManager::GetGestureTarget(enum TOUCHPAD_GESTURE_TYPE,enum TOUCHPAD_GESTURE_DIRECTION,struct ITouchpadGesture * *))"},
                &targetAddr,
                nullptr,
                true,
            },
        };

        lookupOk = WindhawkUtils::HookSymbols(twinui, hooks, ARRAYSIZE(hooks));
    }

    AcquireSRWLockExclusive(&g_twinuiHookLock);
    if (g_twinuiHookInstalled || g_twinuiHookGaveUp ||
        g_shuttingDown.load(std::memory_order_acquire)) {
        ReleaseSRWLockExclusive(&g_twinuiHookLock);
        return;
    }

    if (!g_twinuiHookQueued) {
        if (lookupOk && !targetAddr) {
            g_twinuiHookGaveUp = true;
            ReleaseSRWLockExclusive(&g_twinuiHookLock);
            ModLog(L"TouchpadSettingsManager::GetGestureTarget not found in twinui.dll; native swipe suppression unavailable.");
            return;
        }
        if (!targetAddr) {
            ++g_twinuiHookAttempts;
            const bool gaveUp = g_twinuiHookAttempts >= 20;
            if (gaveUp) {
                g_twinuiHookGaveUp = true;
            }
            ReleaseSRWLockExclusive(&g_twinuiHookLock);
            if (gaveUp) {
                ModLog(L"Failed to resolve twinui.dll symbols after retries; native swipe suppression unavailable.");
            }
            return;
        }

        if (!WindhawkUtils::SetFunctionHook(
                reinterpret_cast<PfnGetGestureTarget>(targetAddr),
                GetGestureTarget_Hook,
                &g_getGestureTargetOriginal)) {
            ++g_twinuiHookAttempts;
            const bool gaveUp = g_twinuiHookAttempts >= 20;
            if (gaveUp) {
                g_twinuiHookGaveUp = true;
            }
            ReleaseSRWLockExclusive(&g_twinuiHookLock);
            if (gaveUp) {
                ModLog(L"Failed to queue twinui.dll suppression hook.");
            }
            return;
        }
        g_twinuiHookQueued = true;
    }

    // Release g_twinuiHookLock before Wh_ApplyHookOperations to avoid
    // lock-order inversion deadlocks with Wh_ModBeforeUninit, but increment
    // g_activeHookApplies under the lock so Wh_ModBeforeUninit can fence
    // against any in-flight Wh_ApplyHookOperations call.
    if (g_shuttingDown.load(std::memory_order_acquire)) {
        ReleaseSRWLockExclusive(&g_twinuiHookLock);
        return;
    }
    g_activeHookApplies.fetch_add(1, std::memory_order_acq_rel);
    ReleaseSRWLockExclusive(&g_twinuiHookLock);

    struct HookApplyGuard {
        ~HookApplyGuard() {
            g_activeHookApplies.fetch_sub(1, std::memory_order_acq_rel);
        }
    } hookApplyGuard;

    const bool applied =
        !g_shuttingDown.load(std::memory_order_acquire) &&
        Wh_ApplyHookOperations();

    AcquireSRWLockExclusive(&g_twinuiHookLock);
    if (applied) {
        g_twinuiHookInstalled = true;
        ReleaseSRWLockExclusive(&g_twinuiHookLock);
        ModLog(L"Hooked twinui.dll!TouchpadSettingsManager::GetGestureTarget (native swipe suppression active).");
    } else {
        bool gaveUp = false;
        if (!g_shuttingDown.load(std::memory_order_acquire)) {
            ++g_twinuiHookAttempts;
            gaveUp = g_twinuiHookAttempts >= 20;
            if (gaveUp) {
                g_twinuiHookGaveUp = true;
            }
        }
        ReleaseSRWLockExclusive(&g_twinuiHookLock);
        if (gaveUp) {
            ModLog(L"Failed to apply twinui.dll suppression hook.");
        }
    }
}

DWORD WINAPI TwinuiHookThreadProc(LPVOID) {
    while (!g_shuttingDown.load(std::memory_order_acquire)) {
        if (g_hookSuppressNativeSwipes.load(std::memory_order_acquire)) {
            TryInstallTwinuiSuppressionHook();
        }
        bool done = false;
        AcquireSRWLockShared(&g_twinuiHookLock);
        done = g_twinuiHookInstalled || g_twinuiHookGaveUp;
        ReleaseSRWLockShared(&g_twinuiHookLock);
        if (done) {
            return 0;
        }
        HANDLE stopEv = g_twinuiStopEvent;
        if (stopEv) {
            if (WaitForSingleObject(stopEv, kExplorerSyncMs) != WAIT_TIMEOUT) {
                return 0;
            }
        } else {
            Sleep(250);
        }
    }
    return 0;
}

void EnsureTwinuiHookThreadStarted() {
    if (g_role != ProcessRole::Explorer ||
        g_shuttingDown.load(std::memory_order_acquire)) {
        return;
    }
    AcquireSRWLockExclusive(&g_twinuiThreadLock);
    if (!g_twinuiHookThread && !g_shuttingDown.load(std::memory_order_acquire)) {
        if (!g_twinuiStopEvent) {
            g_twinuiStopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        }
        if (g_twinuiStopEvent) {
            g_twinuiHookThread = CreateThread(
                nullptr, 0, TwinuiHookThreadProc, nullptr, 0, nullptr);
        }
    }
    ReleaseSRWLockExclusive(&g_twinuiThreadLock);
}

void SignalTwinuiHookThreadStop() {
    AcquireSRWLockShared(&g_twinuiThreadLock);
    if (g_twinuiStopEvent) {
        SetEvent(g_twinuiStopEvent);
    }
    ReleaseSRWLockShared(&g_twinuiThreadLock);
}

void StopTwinuiHookThreadBounded(DWORD timeoutMs) {
    HANDLE thread = nullptr;
    AcquireSRWLockExclusive(&g_twinuiThreadLock);
    if (g_twinuiStopEvent) {
        SetEvent(g_twinuiStopEvent);
    }
    thread = g_twinuiHookThread;
    g_twinuiHookThread = nullptr;
    ReleaseSRWLockExclusive(&g_twinuiThreadLock);

    if (thread) {
        if (!g_hookDrain.WaitWorkerOrPin(
                thread, timeoutMs, L"TwinuiHookThread",
                reinterpret_cast<const void*>(&StopTwinuiHookThreadBounded))) {
            g_twinuiThreadTimedOut.store(true, std::memory_order_release);
        }
        CloseHandle(thread);
    }
    if (!g_twinuiThreadTimedOut.load(std::memory_order_acquire)) {
        AcquireSRWLockExclusive(&g_twinuiThreadLock);
        if (g_twinuiStopEvent) {
            CloseHandle(g_twinuiStopEvent);
            g_twinuiStopEvent = nullptr;
        }
        ReleaseSRWLockExclusive(&g_twinuiThreadLock);
    }
}

// ---------------------------------------------------------------------------
// Synthetic Touch Injection Backend
// ---------------------------------------------------------------------------

void ShutdownTouchBackend() {
    if (g_synthDevice && g_synthApi.destroy) {
        g_synthApi.destroy(g_synthDevice);
        g_synthDevice = nullptr;
    }
    g_usingLegacyFallback = false;
}

bool EnsureTouchBackendReady() {
    if (g_settings.backend == InjectionBackend::Synthetic && !g_usingLegacyFallback) {
        if (g_synthDevice) {
            return true;
        }
        if (g_synthApi.EnsureLoaded()) {
            g_synthDevice = g_synthApi.create(
                PT_TOUCH, kMaxInjectedContacts, kPointerFeedbackNone);
            if (g_synthDevice) {
                ModLog(L"Created synthetic touch pointer device.");
                return true;
            }
            ModLog(
                L"CreateSyntheticPointerDevice failed (error=%lu); falling back to InjectTouchInput.",
                GetLastError());
        } else {
            ModLog(L"CreateSyntheticPointerDevice unavailable; falling back to InjectTouchInput.");
        }
        g_usingLegacyFallback = true;
    }

    if (!g_legacyTouchInitialized) {
        if (!InitializeTouchInjection(kMaxInjectedContacts, TOUCH_FEEDBACK_NONE)) {
            ModLog(L"InitializeTouchInjection failed (error=%lu).", GetLastError());
            return false;
        }
        g_legacyTouchInitialized = true;
        ModLog(L"Initialized legacy touch injection.");
    }
    return true;
}

bool InjectTouchFrame(const POINTER_TOUCH_INFO* contacts, UINT32 count) {
    if (!EnsureTouchBackendReady()) {
        return false;
    }

    if (g_settings.backend == InjectionBackend::Synthetic &&
        !g_usingLegacyFallback && g_synthDevice) {
        std::array<SyntheticPointerTypeInfo, kMaxInjectedContacts> items = {};
        for (UINT32 i = 0; i < count; ++i) {
            items[i].type = PT_TOUCH;
            items[i].touchInfo = contacts[i];
        }
        if (!g_synthApi.inject(g_synthDevice, items.data(), count)) {
            ModLog(L"InjectSyntheticPointerInput failed (error=%lu).", GetLastError());
            return false;
        }
        return true;
    }

    if (!InjectTouchInput(count, contacts)) {
        ModLog(L"InjectTouchInput failed (error=%lu).", GetLastError());
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
// Synthetic Touch Gesture Lifecycle
// ---------------------------------------------------------------------------

void StopSettleTimer() {
    if (g_msgWindow) {
        KillTimer(g_msgWindow, kTimerSettle);
    }
}

void StopKeepAliveTimer() {
    if (g_msgWindow) {
        KillTimer(g_msgWindow, kTimerKeepAlive);
    }
}

void CancelPendingGesture() {
    StopSettleTimer();
    g_pending = {};
}

void ComputeScaledDelta(
    double deltaX,
    double deltaY,
    double rangeX,
    double rangeY,
    float aspectYOverX,
    int monitorWidth,
    int& outDxPx,
    int& outDyPx) {
    const float horizSpanPx =
        static_cast<float>(monitorWidth) * kBaseScreenSpanFraction *
        (static_cast<float>(g_settings.sensitivity) / 100.0f);
    const float vertScale =
        static_cast<float>(g_settings.verticalSensitivity) / 100.0f;

    float dx = static_cast<float>(deltaX / rangeX) * horizSpanPx;
    float dy = static_cast<float>(deltaY / rangeY) *
               horizSpanPx * aspectYOverX * vertScale;
    if (g_settings.invertHorizontal) {
        dx = -dx;
    }
    if (g_settings.invertVertical) {
        dy = -dy;
    }
    outDxPx = static_cast<int>(std::lround(dx));
    outDyPx = static_cast<int>(std::lround(dy));
}

void FillContactsAtOffset(
    int dxPx,
    int dyPx,
    POINTER_FLAGS flags,
    std::array<POINTER_TOUCH_INFO, kMaxInjectedContacts>& outContacts) {
    const UINT32 n = g_gesture.contactCount;

    int minBaseX = g_gesture.baseOffsets[0].x;
    int maxBaseX = g_gesture.baseOffsets[0].x;
    int minBaseY = g_gesture.baseOffsets[0].y;
    int maxBaseY = g_gesture.baseOffsets[0].y;
    for (UINT32 i = 1; i < n; ++i) {
        minBaseX = (std::min)(minBaseX, static_cast<int>(g_gesture.baseOffsets[i].x));
        maxBaseX = (std::max)(maxBaseX, static_cast<int>(g_gesture.baseOffsets[i].x));
        minBaseY = (std::min)(minBaseY, static_cast<int>(g_gesture.baseOffsets[i].y));
        maxBaseY = (std::max)(maxBaseY, static_cast<int>(g_gesture.baseOffsets[i].y));
    }

    const int margin = static_cast<int>(
        std::lround(static_cast<float>(kEdgeSafetyMarginPx) * g_gesture.dpiScale));
    const int minCenterX = g_gesture.monitorRect.left + margin - minBaseX;
    const int maxCenterX = g_gesture.monitorRect.right - margin - maxBaseX;
    const int minCenterY = g_gesture.monitorRect.top + margin - minBaseY;
    const int maxCenterY = g_gesture.monitorRect.bottom - margin - maxBaseY;

    int cx = g_gesture.anchorX + dxPx;
    int cy = g_gesture.anchorY + dyPx;
    if (minCenterX <= maxCenterX) {
        cx = ClampInt(cx, minCenterX, maxCenterX);
    }
    if (minCenterY <= maxCenterY) {
        cy = ClampInt(cy, minCenterY, maxCenterY);
    }

    for (UINT32 i = 0; i < n; ++i) {
        auto& c = outContacts[i];
        c = {};
        const int x = cx + g_gesture.baseOffsets[i].x;
        const int y = cy + g_gesture.baseOffsets[i].y;

        c.pointerInfo.pointerType = PT_TOUCH;
        c.pointerInfo.pointerId = i;
        c.pointerInfo.pointerFlags = flags;
        c.pointerInfo.ptPixelLocation.x = x;
        c.pointerInfo.ptPixelLocation.y = y;
        c.touchFlags = TOUCH_FLAG_NONE;
        c.touchMask =
            TOUCH_MASK_CONTACTAREA | TOUCH_MASK_ORIENTATION | TOUCH_MASK_PRESSURE;
        c.rcContact = {x - 3, y - 3, x + 3, y + 3};
        c.orientation = 90;
        c.pressure = 32000;
    }
}

void EndTouchGesture(bool latchUntilAllReleased) {
    CancelPendingGesture();
    StopKeepAliveTimer();

    if (!g_gesture.active) {
        return;
    }

    const UINT32 n = g_gesture.contactCount;
    for (UINT32 i = 0; i < n; ++i) {
        g_gesture.lastContacts[i].pointerInfo.pointerFlags = POINTER_FLAG_UP;
    }
    InjectTouchFrame(g_gesture.lastContacts.data(), n);

    ModLog(L"Touch gesture UP (%u fingers).", n);

    g_gesture.active = false;
    g_gesture.contactCount = 0;

    if (latchUntilAllReleased) {
        g_waitForAllReleased = true;
    }
}

void StartTouchGesture(
    const TouchpadDevice& dev,
    UINT32 fingerCount,
    double startCx,
    double startCy,
    double currentCx,
    double currentCy) {
    CancelPendingGesture();
    if (g_gesture.active) {
        return;
    }
    if (fingerCount == 3 && !g_settings.enableThreeFinger) {
        return;
    }
    if (fingerCount == 4 && !g_settings.enableFourFinger) {
        return;
    }
    if (g_settings.disableInFullscreen && IsFullscreenOrBusyActive()) {
        ModLog(L"Skipping touch gesture in fullscreen/busy state.");
        g_waitForAllReleased = true;
        return;
    }

    POINT cursorPos = {};
    GetCursorPos(&cursorPos);
    HMONITOR mon = MonitorFromPoint(cursorPos, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi = {};
    mi.cbSize = sizeof(mi);
    if (!mon || !GetMonitorInfoW(mon, &mi)) {
        mi.rcMonitor = {0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
    }

    const int width = mi.rcMonitor.right - mi.rcMonitor.left;
    const int height = mi.rcMonitor.bottom - mi.rcMonitor.top;
    if (width < 400 || height < 200) {
        return;
    }

    const UINT dpi = GetMonitorDpiSafe(mon);
    const float dpiScale = static_cast<float>(dpi) / 96.0f;
    const int spacing = (std::min)(
        width / 10, static_cast<int>(std::lround(64.0f * dpiScale)));
    const int staggerY = static_cast<int>(std::lround(12.0f * dpiScale));

    float aspectYOverX = kFallbackAspectRatioYOverX;
    if (dev.physX > 0.0 && dev.physY > 0.0) {
        const float ratio = static_cast<float>(dev.physY / dev.physX);
        if (ratio >= 0.25f && ratio <= 2.5f) {
            aspectYOverX = ratio;
        }
    }

    g_gesture = {};
    g_gesture.contactCount = fingerCount;
    g_gesture.startCentroidX = startCx;
    g_gesture.startCentroidY = startCy;
    g_gesture.rangeX = dev.rangeX;
    g_gesture.rangeY = dev.rangeY;
    g_gesture.aspectYOverX = aspectYOverX;
    g_gesture.dpiScale = dpiScale;
    g_gesture.monitorRect = mi.rcMonitor;
    g_gesture.anchorX = (mi.rcMonitor.left + mi.rcMonitor.right) / 2;
    g_gesture.anchorY = (mi.rcMonitor.top + mi.rcMonitor.bottom) / 2;

    const int halfSpanTimes2 = static_cast<int>(fingerCount) - 1;
    for (UINT32 i = 0; i < fingerCount; ++i) {
        const int idxOffset = static_cast<int>(i) * 2 - halfSpanTimes2;
        g_gesture.baseOffsets[i].x = (idxOffset * spacing) / 2;
        g_gesture.baseOffsets[i].y = (i % 2 == 0) ? -staggerY : staggerY;
    }

    FillContactsAtOffset(
        0, 0,
        POINTER_FLAG_DOWN | POINTER_FLAG_INRANGE | POINTER_FLAG_INCONTACT,
        g_gesture.lastContacts);

    if (!InjectTouchFrame(g_gesture.lastContacts.data(), fingerCount)) {
        return;
    }

    g_gesture.active = true;
    if (g_msgWindow) {
        SetTimer(g_msgWindow, kTimerKeepAlive, kKeepAliveMs, nullptr);
    }

    ModLog(L"Touch gesture DOWN (%u fingers) at (%d,%d), dpi=%u.",
           fingerCount, g_gesture.anchorX, g_gesture.anchorY, dpi);

    if (currentCx != startCx || currentCy != startCy) {
        int dxPx = 0;
        int dyPx = 0;
        ComputeScaledDelta(
            currentCx - startCx, currentCy - startCy,
            dev.rangeX, dev.rangeY, aspectYOverX, width,
            dxPx, dyPx);
        FillContactsAtOffset(
            dxPx, dyPx,
            POINTER_FLAG_UPDATE | POINTER_FLAG_INRANGE | POINTER_FLAG_INCONTACT,
            g_gesture.lastContacts);
        InjectTouchFrame(g_gesture.lastContacts.data(), fingerCount);
    }
}

void UpdateTouchGesturePosition(double currentCx, double currentCy) {
    if (!g_gesture.active) {
        return;
    }

    const int width = g_gesture.monitorRect.right - g_gesture.monitorRect.left;
    int dxPx = 0;
    int dyPx = 0;
    ComputeScaledDelta(
        currentCx - g_gesture.startCentroidX,
        currentCy - g_gesture.startCentroidY,
        g_gesture.rangeX,
        g_gesture.rangeY,
        g_gesture.aspectYOverX,
        width,
        dxPx,
        dyPx);

    FillContactsAtOffset(
        dxPx, dyPx,
        POINTER_FLAG_UPDATE | POINTER_FLAG_INRANGE | POINTER_FLAG_INCONTACT,
        g_gesture.lastContacts);

    if (!InjectTouchFrame(g_gesture.lastContacts.data(), g_gesture.contactCount)) {
        EndTouchGesture(true);
    }
}

void SendKeepAliveFrame() {
    if (!g_gesture.active) {
        StopKeepAliveTimer();
        return;
    }

    for (UINT32 i = 0; i < g_gesture.contactCount; ++i) {
        g_gesture.lastContacts[i].pointerInfo.pointerFlags =
            POINTER_FLAG_UPDATE | POINTER_FLAG_INRANGE | POINTER_FLAG_INCONTACT;
    }
    if (!InjectTouchFrame(g_gesture.lastContacts.data(), g_gesture.contactCount)) {
        EndTouchGesture(true);
    }
}

// ---------------------------------------------------------------------------
// Raw Input HID Precision Touchpad Processing
// ---------------------------------------------------------------------------

void TryCommitPendingGesture(const TouchpadDevice& dev, bool fromTimer) {
    if (!g_pending.active || g_gesture.active) {
        return;
    }

    const ULONGLONG elapsed = GetTickCount64() - g_pending.startTickMs;
    if (!fromTimer && g_pending.fingerCount == 3 && g_settings.enableFourFinger &&
        elapsed < static_cast<ULONGLONG>(g_settings.fourFingerSettleMs)) {
        return;
    }

    if (g_settings.triggerMode == TriggerMode::Immediate) {
        const UINT32 cnt = g_pending.fingerCount;
        const double sx = g_pending.downCentroidX;
        const double sy = g_pending.downCentroidY;
        const double lx = g_pending.lastCentroidX;
        const double ly = g_pending.lastCentroidY;
        StartTouchGesture(dev, cnt, sx, sy, lx, ly);
        return;
    }

    const double aspect = (dev.physX > 0.0 && dev.physY > 0.0)
                              ? (dev.physY / dev.physX)
                              : static_cast<double>(kFallbackAspectRatioYOverX);
    const double normDx =
        (g_pending.lastCentroidX - g_pending.downCentroidX) / dev.rangeX;
    const double normDy =
        ((g_pending.lastCentroidY - g_pending.downCentroidY) / dev.rangeY) * aspect;
    const double travel = std::hypot(normDx, normDy);
    const double threshold =
        static_cast<double>(g_settings.swipeDeadzoneTenthsPct) / 1000.0;

    if (travel >= threshold) {
        const UINT32 cnt = g_pending.fingerCount;
        const double sx = g_pending.downCentroidX;
        const double sy = g_pending.downCentroidY;
        const double lx = g_pending.lastCentroidX;
        const double ly = g_pending.lastCentroidY;
        StartTouchGesture(dev, cnt, sx, sy, lx, ly);
    }
}

void ProcessTouchpadFrame(
    const TouchpadDevice& dev,
    const std::vector<RawContact>& frame) {
    double sumX = 0.0;
    double sumY = 0.0;
    UINT32 tipCount = 0;
    UINT32 rawTipCount = 0;

    for (const auto& c : frame) {
        if (c.tip) {
            ++rawTipCount;
            if (g_settings.palmRejection && !c.confidence) {
                continue;
            }
            sumX += static_cast<double>(c.x);
            sumY += static_cast<double>(c.y);
            ++tipCount;
        }
    }

    if (rawTipCount == 0) {
        g_waitForAllReleased = false;
        CancelPendingGesture();
        if (g_gesture.active) {
            EndTouchGesture(false);
        }
        return;
    }

    if (tipCount == 0) {
        if (g_gesture.active) {
            EndTouchGesture(true);
        } else {
            CancelPendingGesture();
        }
        return;
    }

    if (g_waitForAllReleased) {
        return;
    }

    const double cx = sumX / static_cast<double>(tipCount);
    const double cy = sumY / static_cast<double>(tipCount);

    if (g_gesture.active) {
        if (tipCount < g_gesture.contactCount) {
            EndTouchGesture(true);
        } else {
            UpdateTouchGesturePosition(cx, cy);
        }
        return;
    }

    if (tipCount < 3) {
        CancelPendingGesture();
        return;
    }

    const UINT32 desiredCount = (tipCount >= 4) ? 4 : 3;
    const bool desiredEnabled =
        (desiredCount == 4) ? g_settings.enableFourFinger : g_settings.enableThreeFinger;

    if (!desiredEnabled) {
        CancelPendingGesture();
        return;
    }

    const ULONGLONG now = GetTickCount64();
    if (!g_pending.active || g_pending.device != &dev) {
        g_pending.active = true;
        g_pending.fingerCount = desiredCount;
        g_pending.startTickMs = now;
        g_pending.downCentroidX = cx;
        g_pending.downCentroidY = cy;
        g_pending.lastCentroidX = cx;
        g_pending.lastCentroidY = cy;
        g_pending.hDevice = dev.hDevice;
        g_pending.device = &dev;

        const bool needSettle =
            (desiredCount == 3 && g_settings.enableFourFinger &&
             g_settings.fourFingerSettleMs > 0);
        if (needSettle && g_msgWindow) {
            SetTimer(
                g_msgWindow,
                kTimerSettle,
                static_cast<UINT>(g_settings.fourFingerSettleMs),
                nullptr);
            return;
        }

        TryCommitPendingGesture(dev, false);
        return;
    }

    // Upgrade 3 -> 4 cleanly if a 4th finger lands before committing.
    if (desiredCount > g_pending.fingerCount) {
        StopSettleTimer();
        g_pending.fingerCount = desiredCount;
        g_pending.startTickMs = now;
        g_pending.downCentroidX = cx;
        g_pending.downCentroidY = cy;
    }

    g_pending.lastCentroidX = cx;
    g_pending.lastCentroidY = cy;

    TryCommitPendingGesture(dev, false);
}

const TouchpadDevice* GetOrInitDevice(HANDLE hDevice) {
    const ULONGLONG now = GetTickCount64();
    auto it = g_devices.find(hDevice);
    if (it != g_devices.end()) {
        if (it->second.valid) {
            return &it->second;
        }
        if (it->second.retryAfterTick == 0 || now < it->second.retryAfterTick) {
            return nullptr;
        }
    }

    TouchpadDevice candidate{};
    candidate.hDevice = hDevice;
    auto recordTransientFailure = [&]() -> const TouchpadDevice* {
        TouchpadDevice& slot = g_devices[hDevice];
        slot.hDevice = hDevice;
        slot.valid = false;
        slot.retryAfterTick = now + 2000;
        return nullptr;
    };

    UINT size = 0;
    if (GetRawInputDeviceInfoW(hDevice, RIDI_PREPARSEDDATA, nullptr, &size) != 0 || !size) {
        return recordTransientFailure();
    }

    candidate.preparsed.resize(size);
    if (GetRawInputDeviceInfoW(
            hDevice, RIDI_PREPARSEDDATA, candidate.preparsed.data(), &size) ==
        static_cast<UINT>(-1)) {
        return recordTransientFailure();
    }

    auto preparsed = reinterpret_cast<PHIDP_PREPARSED_DATA>(candidate.preparsed.data());
    HIDP_CAPS caps = {};
    if (HidP_GetCaps(preparsed, &caps) != HIDP_STATUS_SUCCESS) {
        return recordTransientFailure();
    }

    USHORT valueCapsCount = caps.NumberInputValueCaps;
    if (!valueCapsCount) {
        TouchpadDevice& slot = g_devices[hDevice];
        slot = std::move(candidate);
        slot.valid = false;
        slot.retryAfterTick = 0;
        return nullptr;
    }

    std::vector<HIDP_VALUE_CAPS> valueCaps(valueCapsCount);
    if (HidP_GetValueCaps(
            HidP_Input, valueCaps.data(), &valueCapsCount, preparsed) !=
        HIDP_STATUS_SUCCESS) {
        return recordTransientFailure();
    }

    TouchpadDevice& dev = g_devices[hDevice];
    dev = std::move(candidate);
    dev.retryAfterTick = 0;

    for (USHORT i = 0; i < valueCapsCount; ++i) {
        const HIDP_VALUE_CAPS& vc = valueCaps[i];
        const USAGE usageMin = vc.IsRange ? vc.Range.UsageMin : vc.NotRange.Usage;
        const USAGE usageMax = vc.IsRange ? vc.Range.UsageMax : vc.NotRange.Usage;
        if (usageMax < usageMin) {
            continue;
        }

        for (UINT32 u = usageMin; u <= usageMax; ++u) {
            const USAGE usage = static_cast<USAGE>(u);
            if (vc.UsagePage == kPageDigitizer && usage == kUsageContactCount) {
                dev.hasContactCount = true;
                dev.contactCountCollection = vc.LinkCollection;
            } else if (vc.UsagePage == kPageGeneric && usage == kUsageX) {
                if (std::find(dev.fingerCollections.begin(),
                              dev.fingerCollections.end(),
                              vc.LinkCollection) == dev.fingerCollections.end()) {
                    dev.fingerCollections.push_back(vc.LinkCollection);
                }
                if (vc.LogicalMin < 0) {
                    dev.signedX = true;
                }
                if (dev.rangeX == 0.0) {
                    dev.rangeX = LogicalRange(vc);
                    dev.physX = PhysicalRange(vc);
                    dev.bitSizeX = vc.BitSize;
                }
            } else if (vc.UsagePage == kPageGeneric && usage == kUsageY) {
                if (vc.LogicalMin < 0) {
                    dev.signedY = true;
                }
                if (dev.rangeY == 0.0) {
                    dev.rangeY = LogicalRange(vc);
                    dev.physY = PhysicalRange(vc);
                    dev.bitSizeY = vc.BitSize;
                }
            }
        }
    }

    USHORT buttonCapsCount = caps.NumberInputButtonCaps;
    if (buttonCapsCount > 0) {
        std::vector<HIDP_BUTTON_CAPS> buttonCaps(buttonCapsCount);
        if (HidP_GetButtonCaps(
                HidP_Input, buttonCaps.data(), &buttonCapsCount, preparsed) ==
            HIDP_STATUS_SUCCESS) {
            for (USHORT i = 0; i < buttonCapsCount; ++i) {
                const HIDP_BUTTON_CAPS& bc = buttonCaps[i];
                if (bc.UsagePage != kPageDigitizer) {
                    continue;
                }
                const bool hasConf = bc.IsRange
                                         ? (kUsageConfidence >= bc.Range.UsageMin &&
                                            kUsageConfidence <= bc.Range.UsageMax)
                                         : (bc.NotRange.Usage == kUsageConfidence);
                if (hasConf) {
                    dev.hasConfidence = true;
                    break;
                }
            }
        }
    }

    dev.valid = !dev.fingerCollections.empty() && dev.rangeX > 0.0 && dev.rangeY > 0.0;
    ModLog(L"Precision Touchpad %p: valid=%d, slots=%Iu, contactCount=%d, confidence=%d, range=%.0fx%.0f",
           hDevice, dev.valid ? 1 : 0, dev.fingerCollections.size(),
           dev.hasContactCount ? 1 : 0, dev.hasConfidence ? 1 : 0,
           dev.rangeX, dev.rangeY);
    return dev.valid ? &dev : nullptr;
}

LONG SignExtendHidLogical(ULONG raw, USHORT bitSize) {
    if (bitSize == 0 || bitSize >= 32) {
        return static_cast<LONG>(raw);
    }
    const ULONG signBit = 1UL << (bitSize - 1);
    const ULONG mask = (1UL << bitSize) - 1;
    raw &= mask;
    if (raw & signBit) {
        return static_cast<LONG>(raw | ~mask);
    }
    return static_cast<LONG>(raw);
}

void OnHidReport(const TouchpadDevice& dev, PCHAR report, ULONG length) {
    auto preparsed = reinterpret_cast<PHIDP_PREPARSED_DATA>(
        const_cast<BYTE*>(dev.preparsed.data()));
    PendingHidFrame& frame = g_pendingFrames[dev.hDevice];
    const ULONGLONG now = GetTickCount64();

    if (dev.hasContactCount) {
        if (frame.expected > 0 && frame.lastReportTickMs != 0 &&
            (now - frame.lastReportTickMs) >= 150) {
            frame.contacts.clear();
            frame.expected = 0;
        }
        ULONG count = 0;
        if (HidP_GetUsageValue(
                HidP_Input, kPageDigitizer, dev.contactCountCollection,
                kUsageContactCount, &count, preparsed, report, length) ==
                HIDP_STATUS_SUCCESS) {
            if (count > 0) {
                frame.contacts.clear();
                frame.expected = count;
                frame.lastReportTickMs = now;
            } else {
                frame.contacts.clear();
                frame.expected = 0;
                if (g_gesture.active || g_pending.active || g_waitForAllReleased) {
                    ProcessTouchpadFrame(dev, frame.contacts);
                }
                return;
            }
        }

        if (frame.expected == 0) {
            return;
        }
    }

    for (USHORT collection : dev.fingerCollections) {
        if (dev.hasContactCount && frame.contacts.size() >= frame.expected) {
            break;
        }
        ULONG ux = 0;
        ULONG uy = 0;
        const bool xOk = (HidP_GetUsageValue(
                              HidP_Input, kPageGeneric, collection, kUsageX, &ux,
                              preparsed, report, length) == HIDP_STATUS_SUCCESS);
        const bool yOk = (HidP_GetUsageValue(
                              HidP_Input, kPageGeneric, collection, kUsageY, &uy,
                              preparsed, report, length) == HIDP_STATUS_SUCCESS);
        if (!xOk || !yOk) {
            continue;
        }
        const LONG xVal = dev.signedX ? SignExtendHidLogical(ux, dev.bitSizeX)
                                      : static_cast<LONG>(ux);
        const LONG yVal = dev.signedY ? SignExtendHidLogical(uy, dev.bitSizeY)
                                      : static_cast<LONG>(uy);

        ULONG id = collection;
        HidP_GetUsageValue(
            HidP_Input, kPageDigitizer, collection, kUsageContactId, &id,
            preparsed, report, length);

        bool tip = false;
        bool confidence = true;
        USAGE usages[16] = {};
        ULONG usageCount = ARRAYSIZE(usages);
        if (HidP_GetUsages(
                HidP_Input, kPageDigitizer, collection, usages, &usageCount,
                preparsed, report, length) == HIDP_STATUS_SUCCESS) {
            tip = std::find(usages, usages + usageCount, kUsageTipSwitch) !=
                  usages + usageCount;
            if (dev.hasConfidence) {
                confidence = std::find(usages, usages + usageCount, kUsageConfidence) !=
                             usages + usageCount;
            }
        }

        frame.contacts.push_back({id, xVal, yVal, tip, confidence});
    }

    if (!dev.hasContactCount || frame.contacts.size() >= frame.expected) {
        ProcessTouchpadFrame(dev, frame.contacts);
        frame.contacts.clear();
        frame.expected = 0;
    }
}

void OnRawInput(HRAWINPUT hRawInput) {
    UINT size = 0;
    if (GetRawInputData(
            hRawInput, RID_INPUT, nullptr, &size, sizeof(RAWINPUTHEADER)) != 0 ||
        !size) {
        return;
    }

    static std::vector<BYTE> buffer;
    buffer.resize(size);
    if (GetRawInputData(
            hRawInput, RID_INPUT, buffer.data(), &size, sizeof(RAWINPUTHEADER)) ==
        static_cast<UINT>(-1)) {
        return;
    }

    if (size < sizeof(RAWINPUTHEADER)) {
        return;
    }

    const auto* raw = reinterpret_cast<const RAWINPUT*>(buffer.data());
    if (raw->header.dwType != RIM_TYPEHID) {
        return;
    }

    if (size < offsetof(RAWINPUT, data.hid.bRawData)) {
        return;
    }

    const TouchpadDevice* dev = GetOrInitDevice(raw->header.hDevice);
    if (!dev) {
        return;
    }

    const RAWHID& hid = raw->data.hid;
    const size_t rawDataBytes = size - offsetof(RAWINPUT, data.hid.bRawData);
    if (hid.dwSizeHid == 0 || hid.dwCount > rawDataBytes / hid.dwSizeHid) {
        return;
    }

    for (DWORD i = 0; i < hid.dwCount; ++i) {
        OnHidReport(
            *dev,
            const_cast<PCHAR>(reinterpret_cast<const CHAR*>(hid.bRawData) +
                              static_cast<size_t>(i) * hid.dwSizeHid),
            hid.dwSizeHid);
    }
}

void OnInputDeviceChange(WPARAM change, HANDLE hDevice) {
    if (g_pending.active && g_pending.hDevice == hDevice) {
        CancelPendingGesture();
    }
    g_devices.erase(hDevice);
    g_pendingFrames.erase(hDevice);
    if (change == GIDC_REMOVAL) {
        EndTouchGesture(false);
        g_waitForAllReleased = false;
    }
}

// ---------------------------------------------------------------------------
// Settings & Raw Input Registration
// ---------------------------------------------------------------------------

void LoadSettings() {
    const InjectionBackend prevBackend = g_settings.backend;

    g_settings.enableThreeFinger = Wh_GetIntSetting(L"enableThreeFinger") != 0;
    g_settings.enableFourFinger = Wh_GetIntSetting(L"enableFourFinger") != 0;
    g_settings.suppressNativeSwipes = Wh_GetIntSetting(L"suppressNativeSwipes") != 0;
    g_settings.sensitivity = SettingInt(L"sensitivity", 25, 400);
    g_settings.verticalSensitivity = SettingInt(L"verticalSensitivity", 50, 400);
    g_settings.swipeDeadzoneTenthsPct = SettingInt(L"swipeDeadzoneTenthsPct", 0, 100);
    g_settings.fourFingerSettleMs = SettingInt(L"fourFingerSettleMs", 0, 80);
    g_settings.invertHorizontal = Wh_GetIntSetting(L"invertHorizontal") != 0;
    g_settings.invertVertical = Wh_GetIntSetting(L"invertVertical") != 0;
    g_settings.palmRejection = Wh_GetIntSetting(L"palmRejection") != 0;
    g_settings.disableInFullscreen = Wh_GetIntSetting(L"disableInFullscreen") != 0;
    g_settings.autoEnableTouchGestures =
        Wh_GetIntSetting(L"autoEnableTouchGestures") != 0;

    auto triggerStr = WindhawkUtils::StringSetting::make(L"triggerMode");
    g_settings.triggerMode = (wcscmp(triggerStr.get(), L"immediate") == 0)
                                 ? TriggerMode::Immediate
                                 : TriggerMode::Swipe;

    auto backendStr = WindhawkUtils::StringSetting::make(L"injectionBackend");
    g_settings.backend = (wcscmp(backendStr.get(), L"legacy") == 0)
                             ? InjectionBackend::Legacy
                             : InjectionBackend::Synthetic;

    g_hookEnableThreeFinger.store(g_settings.enableThreeFinger, std::memory_order_release);
    g_hookEnableFourFinger.store(g_settings.enableFourFinger, std::memory_order_release);
    g_hookSuppressNativeSwipes.store(g_settings.suppressNativeSwipes, std::memory_order_release);

    if (prevBackend != g_settings.backend) {
        EndTouchGesture(false);
        ShutdownTouchBackend();
    }
}

bool SetTouchpadRawInputEnabled(HWND hwnd, bool enable) {
    if (enable == g_rawInputRegistered) {
        return true;
    }
    RAWINPUTDEVICE rid = {};
    rid.usUsagePage = kPageDigitizer;
    rid.usUsage = kUsageTouchPad;
    rid.dwFlags = enable ? (RIDEV_INPUTSINK | RIDEV_DEVNOTIFY) : RIDEV_REMOVE;
    rid.hwndTarget = enable ? hwnd : nullptr;
    if (!RegisterRawInputDevices(&rid, 1, sizeof(rid))) {
        ModLog(L"RegisterRawInputDevices(enable=%d) failed (error=%lu).",
               enable ? 1 : 0, GetLastError());
        return false;
    }
    g_rawInputRegistered = enable;
    if (g_role == ProcessRole::Explorer) {
        g_explorerHasRawListener.store(enable, std::memory_order_release);
    }
    if (!enable) {
        EndTouchGesture(false);
        g_pendingFrames.clear();
        g_waitForAllReleased = false;
    }
    return true;
}

void SyncExplorerRoleState() {
    if (g_role != ProcessRole::Explorer) {
        return;
    }

    if (g_settings.suppressNativeSwipes && !g_twinuiHookInstalled && !g_twinuiHookGaveUp) {
        EnsureTwinuiHookThreadStarted();
    }

    const bool ctfmonActive = IsCtfmonWorkerActive();
    if (ctfmonActive && g_rawInputRegistered) {
        ModLog(L"ctfmon.exe UIAccess worker detected; yielding Explorer fallback Raw HID listener.");
        SetTouchpadRawInputEnabled(g_msgWindow, false);
        ShutdownTouchBackend();
    } else if (!ctfmonActive && !g_rawInputRegistered && g_msgWindow) {
        if (SetTouchpadRawInputEnabled(g_msgWindow, true)) {
            ModLog(L"ctfmon.exe worker not active; Explorer fallback Raw HID listener enabled (non-elevated windows only).");
        }
    }
}

// ---------------------------------------------------------------------------
// Message Window & Dedicated Worker Thread
// ---------------------------------------------------------------------------

void ResetGestureState() {
    EndTouchGesture(false);
    g_pendingFrames.clear();
    g_waitForAllReleased = false;
}

LRESULT CALLBACK MsgWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_INPUT:
            OnRawInput(reinterpret_cast<HRAWINPUT>(lParam));
            return 0;

        case WM_INPUT_DEVICE_CHANGE:
            OnInputDeviceChange(wParam, reinterpret_cast<HANDLE>(lParam));
            return 0;

        case WM_TIMER:
            if (wParam == kTimerKeepAlive) {
                SendKeepAliveFrame();
                return 0;
            }
            if (wParam == kTimerSettle) {
                StopSettleTimer();
                if (g_pending.active && !g_gesture.active && g_pending.device) {
                    TryCommitPendingGesture(*g_pending.device, true);
                }
                return 0;
            }
            if (wParam == kTimerExplorerSync) {
                SyncExplorerRoleState();
                return 0;
            }
            break;

        case WM_WTSSESSION_CHANGE:
            if (wParam == WTS_SESSION_LOCK || wParam == WTS_CONSOLE_DISCONNECT) {
                ResetGestureState();
            }
            return 0;

        case WM_POWERBROADCAST:
            if (wParam == PBT_APMSUSPEND || wParam == PBT_APMRESUMEAUTOMATIC) {
                ResetGestureState();
            }
            return TRUE;

        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

DWORD WINAPI TouchpadThreadProc(LPVOID) {
    MSG msg{};
    PeekMessageW(&msg, nullptr, WM_USER, WM_USER, PM_NOREMOVE);

    using PfnSetThreadDpi = HANDLE(WINAPI*)(HANDLE);
    auto setDpi = reinterpret_cast<PfnSetThreadDpi>(reinterpret_cast<void*>(
        GetProcAddress(GetModuleHandleW(L"user32.dll"),
                       "SetThreadDpiAwarenessContext")));
    if (setDpi) {
        setDpi(reinterpret_cast<HANDLE>(-4));  // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
    }

    HINSTANCE modInst = nullptr;
    GetModuleHandleExW(
        GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
            GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(&MsgWndProc),
        &modInst);

    constexpr LPCWSTR kMsgWndClassName = L"WindhawkTouchpadTouchGesturesRawWnd";
    WNDCLASSW wc = {};
    wc.lpfnWndProc = MsgWndProc;
    wc.hInstance = modInst;
    wc.lpszClassName = kMsgWndClassName;
    const ATOM wndClassAtom = RegisterClassW(&wc);
    const bool classReady =
        (wndClassAtom != 0) || (GetLastError() == ERROR_CLASS_ALREADY_EXISTS);

    if (classReady) {
        g_msgWindow = CreateWindowExW(
            0,
            wndClassAtom
                ? reinterpret_cast<LPCWSTR>(static_cast<uintptr_t>(wndClassAtom))
                : kMsgWndClassName,
            L"",
            0,
            0, 0, 0, 0,
            HWND_MESSAGE,
            nullptr,
            modInst,
            nullptr);
    }

    if (!g_msgWindow) {
        ModLog(L"Failed to create message window (error=%lu).", GetLastError());
        if (wndClassAtom) {
            UnregisterClassW(
                reinterpret_cast<LPCWSTR>(static_cast<uintptr_t>(wndClassAtom)),
                modInst);
        }
        g_msgWindowReady.store(false, std::memory_order_release);
        SetEvent(g_readyEvent);
        return 0;
    }
    g_msgWindowAtomic.store(g_msgWindow, std::memory_order_release);
    g_msgWindowReady.store(true, std::memory_order_release);
    SetEvent(g_readyEvent);

    LoadSettings();
    g_wtsRegistered =
        WTSRegisterSessionNotification(g_msgWindow, NOTIFY_FOR_THIS_SESSION) != FALSE;

    if (g_role == ProcessRole::Ctfmon) {
        const bool hasUiAccess = CurrentProcessHasUIAccess();
        ModLog(L"Running in ctfmon.exe (UIAccess=%d).", hasUiAccess ? 1 : 0);
        if (SetTouchpadRawInputEnabled(g_msgWindow, true)) {
            g_ctfmonActiveEvent = CreateEventW(
                nullptr, TRUE, TRUE, kCtfmonActiveEventName);
            if (g_ctfmonActiveEvent) {
                SetEvent(g_ctfmonActiveEvent);
            }
            ModLog(L"Listening for Precision Touchpad Raw HID in ctfmon.exe (3-finger=%d, 4-finger=%d, mode=%s).",
                   g_settings.enableThreeFinger ? 1 : 0,
                   g_settings.enableFourFinger ? 1 : 0,
                   g_settings.triggerMode == TriggerMode::Immediate ? L"immediate" : L"drag");
        }
    }

    bool explorerSyncStarted = false;
    auto startExplorerSyncIfReady = [&]() {
        if (g_role != ProcessRole::Explorer || explorerSyncStarted ||
            !g_afterInitDone.load(std::memory_order_acquire) ||
            g_shuttingDown.load(std::memory_order_acquire)) {
            return;
        }
        explorerSyncStarted = true;
        CheckTouchGestureSetting();
        SyncExplorerRoleState();
        SetTimer(g_msgWindow, kTimerExplorerSync, kExplorerSyncMs, nullptr);
    };

    if (g_role == ProcessRole::Explorer) {
        startExplorerSyncIfReady();
    }

    while (!g_shuttingDown.load(std::memory_order_acquire) &&
           GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if ((msg.hwnd == nullptr || msg.hwnd == g_msgWindow) &&
            msg.message == WM_APP_AFTER_INIT) {
            startExplorerSyncIfReady();
            continue;
        }
        if ((msg.hwnd == nullptr || msg.hwnd == g_msgWindow) &&
            msg.message == WM_APP_SETTINGS) {
            LoadSettings();
            if (g_role == ProcessRole::Explorer && explorerSyncStarted) {
                CheckTouchGestureSetting();
                SyncExplorerRoleState();
            }
            continue;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (g_ctfmonActiveEvent) {
        ResetEvent(g_ctfmonActiveEvent);
        CloseHandle(g_ctfmonActiveEvent);
        g_ctfmonActiveEvent = nullptr;
    }

    KillTimer(g_msgWindow, kTimerExplorerSync);
    ResetGestureState();
    ShutdownTouchBackend();
    g_devices.clear();

    SetTouchpadRawInputEnabled(g_msgWindow, false);
    if (g_wtsRegistered) {
        WTSUnRegisterSessionNotification(g_msgWindow);
        g_wtsRegistered = false;
    }
    g_msgWindowAtomic.store(nullptr, std::memory_order_release);
    DestroyWindow(g_msgWindow);
    g_msgWindow = nullptr;

    if (wndClassAtom) {
        UnregisterClassW(
            reinterpret_cast<LPCWSTR>(static_cast<uintptr_t>(wndClassAtom)),
            modInst);
    }

    return 0;
}

}  // namespace

void StopWorkerThreadBounded(DWORD timeoutMs) {
    if (!g_thread) {
        return;
    }
    const DWORD threadId = g_threadId.load(std::memory_order_acquire);
    if (threadId) {
        for (int attempt = 0; attempt < 20; ++attempt) {
            if (PostThreadMessageW(threadId, WM_QUIT, 0, 0)) {
                break;
            }
            if (GetLastError() != ERROR_INVALID_THREAD_ID) {
                break;
            }
            if (WaitForSingleObject(g_thread, 10) == WAIT_OBJECT_0) {
                break;
            }
        }
    }
    if (!g_hookDrain.WaitWorkerOrPin(
            g_thread, timeoutMs, L"Worker thread",
            reinterpret_cast<const void*>(&StopWorkerThreadBounded))) {
        g_threadTimedOut.store(true, std::memory_order_release);
    }
    CloseHandle(g_thread);
    g_thread = nullptr;
    g_threadId.store(0, std::memory_order_release);
}

void DrainActiveGestureTargetCalls(const wchar_t* phase,
                                   bool waitForHookApplies) {
    const ULONGLONG drainDeadline = GetTickCount64() + 2000;
    while ((g_hookDrain.ActiveCalls() > 0 ||
            (waitForHookApplies &&
             g_activeHookApplies.load(std::memory_order_acquire) > 0)) &&
           GetTickCount64() < drainDeadline) {
        Sleep(1);
    }

    const LONG remainingHooks = g_hookDrain.ActiveCalls();
    const LONG remainingApplies =
        waitForHookApplies
            ? g_activeHookApplies.load(std::memory_order_acquire)
            : 0;
    if (remainingHooks > 0 || remainingApplies > 0) {
        g_hookDrain.PinCurrentModule(
            reinterpret_cast<const void*>(&DrainActiveGestureTargetCalls));
        ModLog(L"%ls timed out waiting for %ld GetGestureTarget hook call(s) and %ld hook apply operation(s); pinning module.",
               phase, remainingHooks, remainingApplies);
    }
}

// ---------------------------------------------------------------------------
// Windhawk Lifecycle
// ---------------------------------------------------------------------------

BOOL Wh_ModInit() {
    LoadFileLoggerSettings();
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModInit: file logging active");
    g_shuttingDown.store(false, std::memory_order_release);
    g_afterInitDone.store(false, std::memory_order_release);
    g_role = DetectProcessRole();

    if (g_role == ProcessRole::Unknown) {
        return FALSE;
    }

    ModLog(L"Touchpad Touchscreen-Style Gestures %s initializing in %s.",
           WH_MOD_VERSION,
           g_role == ProcessRole::Ctfmon ? L"ctfmon.exe" : L"explorer.exe");

    if (g_role == ProcessRole::Explorer) {
        const int shellOwner = ShellWindowOwner();
        if (shellOwner < 0 || (shellOwner == 0 && IsSecondaryExplorerCommandLine())) {
            ModLog(L"Skipping non-shell explorer.exe instance.");
            return FALSE;
        }
    }

    g_readyEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!g_readyEvent) {
        ModLog(L"CreateEventW failed (error=%lu).", GetLastError());
        return FALSE;
    }

    g_hookDrain.Reset();
    g_threadTimedOut.store(false, std::memory_order_release);
    g_twinuiThreadTimedOut.store(false, std::memory_order_release);
    g_activeHookApplies.store(0, std::memory_order_release);
    g_msgWindowReady.store(false, std::memory_order_release);
    g_msgWindowAtomic.store(nullptr, std::memory_order_release);
    DWORD threadId = 0;
    g_thread = CreateThread(nullptr, 0, TouchpadThreadProc, nullptr, 0, &threadId);
    if (!g_thread) {
        ModLog(L"CreateThread failed (error=%lu).", GetLastError());
        CloseHandle(g_readyEvent);
        g_readyEvent = nullptr;
        return FALSE;
    }
    g_threadId.store(threadId, std::memory_order_release);

    HANDLE waits[2] = {g_readyEvent, g_thread};
    const DWORD waitRes = WaitForMultipleObjects(2, waits, FALSE, 5000);
    if (waitRes != WAIT_OBJECT_0 ||
        !g_msgWindowReady.load(std::memory_order_acquire)) {
        ModLog(L"Worker thread failed to initialize message window (wait=%lu, ready=%d).",
               waitRes, g_msgWindowReady.load(std::memory_order_acquire) ? 1 : 0);
        g_shuttingDown.store(true, std::memory_order_release);
        DWORD joinRes = WAIT_TIMEOUT;
        const ULONGLONG deadline = GetTickCount64() + 5000;
        for (;;) {
            PostThreadMessageW(threadId, WM_QUIT, 0, 0);
            const ULONGLONG now = GetTickCount64();
            const DWORD remaining =
                (now < deadline) ? static_cast<DWORD>(deadline - now) : 0;
            const DWORD slice = remaining < 50 ? remaining : 50;
            joinRes = WaitForSingleObject(g_thread, slice);
            if (joinRes == WAIT_OBJECT_0 || remaining == 0) {
                break;
            }
        }
        const bool timedOut = (joinRes != WAIT_OBJECT_0);
        if (timedOut) {
            g_threadTimedOut.store(true, std::memory_order_release);
            g_hookDrain.PinCurrentModule(
                reinterpret_cast<const void*>(&Wh_ModInit));
            ModLog(L"Worker thread did not exit within 5000 ms during init failure (wait=%lu); pinning module.",
                   joinRes);
        }
        CloseHandle(g_thread);
        g_thread = nullptr;
        g_threadId.store(0, std::memory_order_release);
        if (!timedOut) {
            CloseHandle(g_readyEvent);
            g_readyEvent = nullptr;
        }
        return FALSE;
    }
    return TRUE;
}

void Wh_ModAfterInit() {
    g_afterInitDone.store(true, std::memory_order_release);
    if (g_shuttingDown.load(std::memory_order_acquire)) {
        return;
    }
    const HWND msgHwnd = g_msgWindowAtomic.load(std::memory_order_acquire);
    if (msgHwnd && PostMessageW(msgHwnd, WM_APP_AFTER_INIT, 0, 0)) {
        return;
    }
    const DWORD threadId = g_threadId.load(std::memory_order_acquire);
    if (threadId) {
        PostThreadMessageW(threadId, WM_APP_AFTER_INIT, 0, 0);
    }
}

void Wh_ModSettingsChanged() {
    LoadFileLoggerSettings();
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModSettingsChanged: reloaded file logger settings");
    if (g_shuttingDown.load(std::memory_order_acquire)) {
        return;
    }
    const HWND msgHwnd = g_msgWindowAtomic.load(std::memory_order_acquire);
    if (msgHwnd && PostMessageW(msgHwnd, WM_APP_SETTINGS, 0, 0)) {
        return;
    }
    const DWORD threadId = g_threadId.load(std::memory_order_acquire);
    if (!threadId || !PostThreadMessageW(threadId, WM_APP_SETTINGS, 0, 0)) {
        ModLog(L"Failed to post settings reload message to worker thread (hwnd=%p, tid=%lu, error=%lu).",
               msgHwnd, threadId, GetLastError());
    }
}

void Wh_ModBeforeUninit() {
    ModLog(L"Touchpad Touchscreen-Style Gestures stopping worker thread before unhook.");
    AcquireSRWLockExclusive(&g_twinuiHookLock);
    g_shuttingDown.store(true, std::memory_order_release);
    ReleaseSRWLockExclusive(&g_twinuiHookLock);
    SignalTwinuiHookThreadStop();
    StopWorkerThreadBounded(5000);
    // Do not wait on g_twinuiHookThread or g_activeHookApplies here (Windhawk
    // holds its internal hook lock during Wh_ModBeforeUninit).
    DrainActiveGestureTargetCalls(L"Wh_ModBeforeUninit", false);
}

void Wh_ModUninit() {
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModUninit");
    ModLog(L"Touchpad Touchscreen-Style Gestures shutting down.");
    g_shuttingDown.store(true, std::memory_order_release);
    StopWorkerThreadBounded(5000);
    StopTwinuiHookThreadBounded(5000);
    DrainActiveGestureTargetCalls(L"Wh_ModUninit", true);

    if (!g_threadTimedOut.load(std::memory_order_acquire) &&
        !g_twinuiThreadTimedOut.load(std::memory_order_acquire) &&
        !g_hookDrain.IsModulePinned()) {
        if (g_readyEvent) {
            CloseHandle(g_readyEvent);
            g_readyEvent = nullptr;
        }
        g_pQueryUserNotificationState = nullptr;
        g_shell32InitTried = false;
        if (g_shell32Mod) {
            FreeLibrary(g_shell32Mod);
            g_shell32Mod = nullptr;
        }
        g_pGetDpiForMonitor = nullptr;
        g_shcoreInitTried = false;
        if (g_shcoreMod) {
            FreeLibrary(g_shcoreMod);
            g_shcoreMod = nullptr;
        }
    }
}
