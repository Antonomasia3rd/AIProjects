// ==WindhawkMod==
// @id              startup-apps-scheduler
// @name            Startup Apps Scheduler
// @description     Schedule, reorder, delay, filter, or interactively pick Windows Startup Apps across Win7-Win11
// @version         1.3.0
// @author          Antonomasia
// @github          https://github.com/Antonomasia3rd
// @include         explorer.exe
// @architecture    x86-64
// @compilerOptions -lole32 -lshell32 -lshlwapi -luuid -lcomctl32 -luser32 -lgdi32 -ladvapi32 -liphlpapi
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# Startup Apps Scheduler (Order, Delays & Picker)

Windows Task Manager and Settings only provide binary enable/disable toggles for Startup Apps.
This mod hooks `explorer.exe`'s logon startup pipeline to give you full control across
**Windows 7 SP1 (7601), Windows 8 (9200), Windows 8.1 (9600), Windows 10 (19041+), and Windows 11 (22621, 26100, 26200+)**:

- **All startup pipelines unified**:
  - 64-bit Registry `Run` & `Policies\Explorer\Run` (`HKLM` / `HKCU`)
  - 32-bit WOW64 Registry `Run` (`HKLM\Software\WOW6432Node\...\Run`, respecting `StartupApproved\Run32`)
  - Common & User Startup Folders (`shell:common startup` / `shell:startup`, respecting `StartupApproved\StartupFolder`)
  - Packaged / MSIX Startup Tasks (`StartupTaskInternal`, Windows 10/11 — filters out disabled tasks via `IStartupTask::get_State`)
- **Custom launch order, delays & conditions**:
  - Ordered rule list (matching substring or `*`/`?` wildcards against name or command line)
  - Initial delay override (`StartupDelayInMSec`), global inter-app delay, and per-app `delayBeforeMs` / `delayAfterMs` / `skip`
  - **Power conditions**: launch only on AC power (`acOnly`) or only on battery (`batteryOnly`)
  - **Network conditions**: skip when offline (`onlineOnly`) or wait for network connectivity (`waitForOnline`)
  - **Launch overrides**: optional per-rule CPU priority (`belowNormal`, `idle`, `aboveNormal`) and window state (`minimized`, `hidden`)
  - Optional bypass of Windows' built-in CPU/disk idle throttling (`WaitForIdleState` / `WaitForSteadyState`)
- **Dark-Mode, Resizable Interactive Startup Picker Popup** (optional):
  - Shows all scheduled startup apps with checkboxes, source badges, rules/delays, and commands
  - Live **Up / Down** reorder buttons (`Alt+Up` / `Alt+Down`) to adjust launch order on the fly
  - Choose **Start Selected**, **Start Selected Now (No Delays)**, **Start All**, or **Skip All (None)**
  - **Live Progress & Cancel Mode** (`keepPopupOpenDuringLaunch`): keeps the dialog open while apps are launching so you can watch per-app status (`Waiting...`, `Launching...`, `Started`, `Skipped`, `Cancelled`), click **Skip Wait** / **Launch Rest Now**, or **Cancel** remaining launches midway!
- **Shift-key logon override & Explorer-restart testing**:
  - Hold **Shift** during logon to force-open the picker popup, skip all startup apps, or launch with zero delays
  - Toggle `allowRunOnExplorerRestart` to test your rules/popup immediately by restarting `explorer.exe`

## Default Behavior
Enable or disable the mod directly from Windhawk's main toggle (no redundant in-mod master switch).
While enabled, startup interception follows your configured rule groups and Shift-key override.

## Compatibility
- Uses **offline structural PE resolution** verified across Windows 10 (`19041`) and Windows 11 (`22621`, `26100`/`26200`)
  and designed for Windows 7–8.1 (`7601`, `9200`, `9600`) with zero symbol downloads required, plus automatic
  `Wh_FindFirstSymbol` fallback for unusual/future builds.
- Dynamically loads optional WinRT/DWM/UxTheme APIs so Windows 7 has zero missing-DLL errors.
- Safe Mode (`SM_CLEANBOOT`) and `RunOnce` installer entries are never intercepted.
- Note: When `captureWow64Run` is enabled, 32-bit WOW64 `Run` entries are replayed from 64-bit `explorer.exe`
  (disable `captureWow64Run` if a legacy 32-bit `Run` entry relies on `%SystemRoot%\System32` WOW64 redirection).
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- popupMode: never
  $name: Interactive startup picker popup
  $description: Show a dialog at startup letting you pick and reorder which apps to start (All / Selected / Selected Now / None).
  $options:
  - never: Never show popup
  - always: Always show popup
  - shift: Show popup only when holding Shift
- popupTimeoutSec: 15
  $name: Popup auto-start countdown (seconds)
  $description: Automatically clicks "Start Selected" after this many seconds (0 = wait forever). Countdown pauses automatically if you interact with the list.
- keepPopupOpenDuringLaunch: false
  $name: Keep popup open while launching (live status & cancel)
  $description: Keeps the startup picker window open during replay so you can monitor per-app launch status, skip active waits, or cancel remaining launches midway.
- autoCloseWhenDoneSec: 3
  $name: Auto-close delay after launch finishes (seconds)
  $description: Used when "Keep popup open while launching" is enabled. Automatically closes the dialog this many seconds after all apps finish (0 = stay open until you click Close).
- shiftKeyAction: none
  $name: Action when holding Shift at startup
  $description: Optional override if Shift is held while Explorer starts startup apps (used when popupMode is not "shift").
  $options:
  - none: No special action
  - popup: Open interactive picker popup
  - skipAll: Skip all startup apps
  - noDelay: Launch all scheduled apps immediately (no delays)
- initialDelayMs: -1
  $name: Initial delay before first app (ms)
  $description: "-1 = keep Windows native StartupDelayInMSec behavior; 0 = no initial delay; >0 = wait this many milliseconds before launching the first scheduled app."
- defaultInterAppDelayMs: 0
  $name: Delay between consecutive apps (ms)
  $description: Global delay inserted between launching one startup app and the next.
- skipNativeIdleWait: false
  $name: Skip Windows native CPU/disk idle wait
  $description: Bypasses Windows' WaitForIdleState and per-app WaitForSteadyState throttling during startup so your configured delays govern timing directly.
- captureWow64Run: true
  $name: Include 32-bit WOW64 Registry Run apps
  $description: Intercepts HKLM\Software\WOW6432Node\...\Run (normally launched separately via SysWOW64\runonce.exe) so 32-bit apps follow your order, delays, and popup.
- filterDisabledPackaged: true
  $name: Filter out disabled Packaged/MSIX tasks
  $description: Queries IStartupTask::get_State so disabled Store/MSIX startup tasks are hidden from the picker and don't consume inter-app delays.
- networkWaitTimeoutSec: 30
  $name: Network wait timeout (seconds)
  $description: Maximum time to wait for network connectivity for rules using "waitForOnline".
- allowRunOnExplorerRestart: false
  $name: Allow running on Explorer restart (great for testing)
  $description: Normally Windows skips startup apps when explorer.exe restarts. Enable this to test your rules/popup by restarting Explorer without signing out.
- unmatchedPosition: after
  $name: Unmatched apps placement
  $description: Where to launch startup apps that do not match any rule below (preserving their native relative order).
  $options:
  - after: After ordered rules
  - before: Before ordered rules
- rules:
  - - match: ""
      $name: Match pattern (name or command)
      $description: Case-insensitive substring or wildcard (* and ?) matched against the registry value name, Startup folder filename, packaged TaskId/exe, or command line.
    - source: any
      $name: Source filter
      $description: Restrict this rule to a specific startup pipeline.
      $options:
      - any: Any source
      - registry: Registry Run (64-bit HKLM/HKCU)
      - registry32: Registry Run (32-bit WOW64)
      - folder: Startup Folder (Common/User)
      - packaged: Packaged / MSIX StartupTask
    - delayBeforeMs: 0
      $name: Extra delay before launch (ms)
    - delayAfterMs: 0
      $name: Extra delay after launch (ms)
    - powerCondition: any
      $name: Power condition
      $description: Optionally launch only on AC power or only on battery.
      $options:
      - any: Any power state
      - acOnly: AC power only (skip on battery)
      - batteryOnly: Battery only (skip on AC)
    - networkCondition: any
      $name: Network condition
      $description: Optionally require network connectivity before launching.
      $options:
      - any: Any network state
      - onlineOnly: Online only (skip if offline)
      - waitForOnline: Wait until online (up to timeout)
    - priority: normal
      $name: Process CPU priority (Reg64/Reg32/Folder)
      $description: Optional CPU priority class applied after launching.
      $options:
      - normal: Normal (native)
      - belowNormal: Below Normal
      - idle: Idle / Low
      - aboveNormal: Above Normal
    - windowState: default
      $name: Initial window state (Reg64/Reg32/Folder)
      $description: Optional initial window show state.
      $options:
      - default: Default (native)
      - minimized: Minimized
      - hidden: Hidden
    - skip: false
      $name: Skip launching this app
  $name: Ordered launch rules
  $description: Apps matching earlier rules launch first. Reorder entries in this list to set launch priority.
- diagnostics:
  - fileLogging: false
    $name: Enable file logging
    $description: Opt-in file logging for headless diagnostics (e.g. via tools/CollectWindhawkLogs.ps1).
  - fileLogPath: ""
    $name: File log path
    $description: Target .log file path (supports environment variables like %USERPROFILE%).
  - logCapturedApps: false
    $name: Log captured startup apps & schedule
    $description: Prints captured startup items and the resolved launch plan to Windhawk's mod log.
  $name: Diagnostics
*/
// ==/WindhawkModSettings==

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

// @include-dep "dependencies/WindhawkCommon/wh_pe_resolve.h"
#include <commctrl.h>
#include <iphlpapi.h>
#include <shlobj.h>
#include <shlwapi.h>

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwctype>
#include <mutex>
#include <string>
#include <unordered_set>
#include <vector>

// ============================================================================
// Hook Lifecycle & Unload Safety Guards
// ============================================================================

static wh_common::HookDrainState g_hookDrain;
static std::atomic<HWND> g_activePickerHwnd{nullptr};
static std::atomic<bool> g_pickerClassRegistered{false};
static constexpr wchar_t kPickerClassName[] = L"WindhawkStartupAppsPickerWnd";

// ============================================================================
// Constants & Shell/WinRT Interfaces (verified on 19041, 22621, 26100)
// ============================================================================

static constexpr GUID kIID_IUnknown = {
    0x00000000, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46},
};

static constexpr GUID kIID_IServiceProvider = {
    0x6D5140C1, 0x7436, 0x11CE, {0x80, 0x34, 0x00, 0xAA, 0x00, 0x60, 0x09, 0xFA},
};

// IID_IStartupTracker = {087471a8-0058-4321-9dd3-8289cf523f81} (Win8+)
static constexpr GUID kIID_IStartupTracker = {
    0x087471a8, 0x0058, 0x4321, {0x9d, 0xd3, 0x82, 0x89, 0xcf, 0x52, 0x3f, 0x81},
};

#if defined(_M_AMD64) || defined(__x86_64__)
// IID_IShellLinkW = {000214f9-0000-0000-c000-000000000046}
static constexpr GUID kIID_IShellLinkW = {
    0x000214f9, 0x0000, 0x0000, {0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46},
};
#endif

// Public WinRT Windows.ApplicationModel.IStartupTask = {F75C23C8-B5F2-4F6C-88DD-36CB1D599D17}
static constexpr GUID kIID_IStartupTask = {
    0xF75C23C8, 0xB5F2, 0x4F6C, {0x88, 0xDD, 0x36, 0xCB, 0x1D, 0x59, 0x9D, 0x17},
};

enum StartupTaskState : int32_t {
    StartupTaskState_Disabled = 0,
    StartupTaskState_DisabledByUser = 1,
    StartupTaskState_Enabled = 2,
    StartupTaskState_DisabledByPolicy = 3,
    StartupTaskState_EnabledByPolicy = 4,
};

struct IStartupTrackerVtbl {
    HRESULT(STDMETHODCALLTYPE* QueryInterface)(void* This, REFIID riid, void** ppvObject);
    ULONG(STDMETHODCALLTYPE* AddRef)(void* This);
    ULONG(STDMETHODCALLTYPE* Release)(void* This);
    HRESULT(STDMETHODCALLTYPE* SetStartupDB)(void* This, HKEY hkeyRoot, LPCWSTR pszSubKey);
    HRESULT(STDMETHODCALLTYPE* IsStartupItemBlocked)(void* This, LPCWSTR pszItemName);
    HRESULT(STDMETHODCALLTYPE* WaitSlot5)(void* This, void* arg);
    HRESULT(STDMETHODCALLTYPE* WaitSlot6)(void* This, void* arg);
};

struct IStartupTracker {
    const IStartupTrackerVtbl* lpVtbl;
};

using HSTRING_RAW = void*;
using WindowsGetStringRawBuffer_t = PCWSTR(WINAPI*)(HSTRING_RAW string, UINT32* length);
using WindowsDeleteString_t = HRESULT(WINAPI*)(HSTRING_RAW string);
using DwmSetWindowAttribute_t = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
using SetWindowTheme_t = HRESULT(WINAPI*)(HWND, LPCWSTR, LPCWSTR);

static WindowsGetStringRawBuffer_t g_pfnWindowsGetStringRawBuffer = nullptr;
static WindowsDeleteString_t g_pfnWindowsDeleteString = nullptr;
static DwmSetWindowAttribute_t g_pfnDwmSetWindowAttribute = nullptr;
static SetWindowTheme_t g_pfnSetWindowTheme = nullptr;

static HMODULE g_ownedCombase = nullptr;
static HMODULE g_ownedDwmapi = nullptr;
static HMODULE g_ownedUxtheme = nullptr;

static HMODULE LoadSystemModuleSafe(const wchar_t* dllName, HMODULE& ownedOut) {
    if (HMODULE existing = GetModuleHandleW(dllName)) {
        return existing;
    }
    HMODULE loaded = LoadLibraryExW(dllName, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!loaded) {
        // Fallback for unpatched Windows 7 SP1 without KB2533623.
        loaded = LoadLibraryW(dllName);
    }
    ownedOut = loaded;
    return loaded;
}

static void InitOptionalSystemApis() {
    if (HMODULE hCombase = LoadSystemModuleSafe(L"combase.dll", g_ownedCombase)) {
        g_pfnWindowsGetStringRawBuffer = reinterpret_cast<WindowsGetStringRawBuffer_t>(
            reinterpret_cast<void*>(GetProcAddress(hCombase, "WindowsGetStringRawBuffer")));
        g_pfnWindowsDeleteString = reinterpret_cast<WindowsDeleteString_t>(
            reinterpret_cast<void*>(GetProcAddress(hCombase, "WindowsDeleteString")));
    }
    if (HMODULE hDwm = LoadSystemModuleSafe(L"dwmapi.dll", g_ownedDwmapi)) {
        g_pfnDwmSetWindowAttribute = reinterpret_cast<DwmSetWindowAttribute_t>(
            reinterpret_cast<void*>(GetProcAddress(hDwm, "DwmSetWindowAttribute")));
    }
    if (HMODULE hUx = LoadSystemModuleSafe(L"uxtheme.dll", g_ownedUxtheme)) {
        g_pfnSetWindowTheme = reinterpret_cast<SetWindowTheme_t>(
            reinterpret_cast<void*>(GetProcAddress(hUx, "SetWindowTheme")));
    }
}

static void ReleaseOptionalSystemApis() {
    g_pfnWindowsGetStringRawBuffer = nullptr;
    g_pfnWindowsDeleteString = nullptr;
    g_pfnDwmSetWindowAttribute = nullptr;
    g_pfnSetWindowTheme = nullptr;

    if (g_ownedCombase) { FreeLibrary(g_ownedCombase); g_ownedCombase = nullptr; }
    if (g_ownedDwmapi)  { FreeLibrary(g_ownedDwmapi);  g_ownedDwmapi = nullptr; }
    if (g_ownedUxtheme) { FreeLibrary(g_ownedUxtheme); g_ownedUxtheme = nullptr; }
}

// ============================================================================
// Settings
// ============================================================================

enum class SourceKind : int {
    Any = 0,
    Registry = 1,
    Registry32 = 2,
    Folder = 3,
    Packaged = 4,
};

enum class PopupMode : int {
    Never = 0,
    Always = 1,
    Shift = 2,
};

enum class ShiftAction : int {
    None = 0,
    Popup = 1,
    SkipAll = 2,
    NoDelay = 3,
};

enum class PowerCond : int {
    Any = 0,
    AcOnly = 1,
    BatteryOnly = 2,
};

enum class NetworkCond : int {
    Any = 0,
    OnlineOnly = 1,
    WaitForOnline = 2,
};

enum class PriorityOpt : int {
    Normal = 0,
    BelowNormal = 1,
    Idle = 2,
    AboveNormal = 3,
};

enum class WindowStateOpt : int {
    Default = 0,
    Minimized = 1,
    Hidden = 2,
};

struct Rule {
    std::wstring match;
    SourceKind source = SourceKind::Any;
    int delayBeforeMs = 0;
    int delayAfterMs = 0;
    PowerCond powerCondition = PowerCond::Any;
    NetworkCond networkCondition = NetworkCond::Any;
    PriorityOpt priority = PriorityOpt::Normal;
    WindowStateOpt windowState = WindowStateOpt::Default;
    bool skip = false;
};

struct Settings {
    PopupMode popupMode = PopupMode::Never;
    int popupTimeoutSec = 15;
    bool keepPopupOpenDuringLaunch = false;
    int autoCloseWhenDoneSec = 3;
    ShiftAction shiftKeyAction = ShiftAction::None;
    int initialDelayMs = -1;
    int defaultInterAppDelayMs = 0;
    bool skipNativeIdleWait = false;
    bool captureWow64Run = true;
    bool filterDisabledPackaged = true;
    int networkWaitTimeoutSec = 30;
    bool allowRunOnExplorerRestart = false;
    bool unmatchedBefore = false;
    bool logCapturedApps = true;
    std::vector<Rule> rules;
};

static std::mutex g_settingsMutex;
static Settings g_settings;

static SourceKind ParseSourceKind(PCWSTR s) {
    if (!s) return SourceKind::Any;
    if (_wcsicmp(s, L"registry") == 0) return SourceKind::Registry;
    if (_wcsicmp(s, L"registry32") == 0) return SourceKind::Registry32;
    if (_wcsicmp(s, L"folder") == 0) return SourceKind::Folder;
    if (_wcsicmp(s, L"packaged") == 0) return SourceKind::Packaged;
    return SourceKind::Any;
}

static const wchar_t* SourceKindToString(SourceKind k) {
    switch (k) {
        case SourceKind::Registry:   return L"Reg64";
        case SourceKind::Registry32: return L"Reg32";
        case SourceKind::Folder:     return L"Folder";
        case SourceKind::Packaged:   return L"Packaged";
        default:                     return L"Any";
    }
}

static PopupMode ParsePopupMode(PCWSTR s) {
    if (!s) return PopupMode::Never;
    if (_wcsicmp(s, L"always") == 0) return PopupMode::Always;
    if (_wcsicmp(s, L"shift") == 0) return PopupMode::Shift;
    return PopupMode::Never;
}

static ShiftAction ParseShiftAction(PCWSTR s) {
    if (!s) return ShiftAction::None;
    if (_wcsicmp(s, L"popup") == 0) return ShiftAction::Popup;
    if (_wcsicmp(s, L"skipAll") == 0) return ShiftAction::SkipAll;
    if (_wcsicmp(s, L"noDelay") == 0) return ShiftAction::NoDelay;
    return ShiftAction::None;
}

static PowerCond ParsePowerCond(PCWSTR s) {
    if (!s) return PowerCond::Any;
    if (_wcsicmp(s, L"acOnly") == 0) return PowerCond::AcOnly;
    if (_wcsicmp(s, L"batteryOnly") == 0) return PowerCond::BatteryOnly;
    return PowerCond::Any;
}

static NetworkCond ParseNetworkCond(PCWSTR s) {
    if (!s) return NetworkCond::Any;
    if (_wcsicmp(s, L"onlineOnly") == 0) return NetworkCond::OnlineOnly;
    if (_wcsicmp(s, L"waitForOnline") == 0) return NetworkCond::WaitForOnline;
    return NetworkCond::Any;
}

static PriorityOpt ParsePriority(PCWSTR s) {
    if (!s) return PriorityOpt::Normal;
    if (_wcsicmp(s, L"belowNormal") == 0) return PriorityOpt::BelowNormal;
    if (_wcsicmp(s, L"idle") == 0) return PriorityOpt::Idle;
    if (_wcsicmp(s, L"aboveNormal") == 0) return PriorityOpt::AboveNormal;
    return PriorityOpt::Normal;
}

static WindowStateOpt ParseWindowState(PCWSTR s) {
    if (!s) return WindowStateOpt::Default;
    if (_wcsicmp(s, L"minimized") == 0) return WindowStateOpt::Minimized;
    if (_wcsicmp(s, L"hidden") == 0) return WindowStateOpt::Hidden;
    return WindowStateOpt::Default;
}

static void LoadSettings() {
    Settings next;
    next.popupTimeoutSec = std::max(0, Wh_GetIntSetting(L"popupTimeoutSec"));
    next.keepPopupOpenDuringLaunch = Wh_GetIntSetting(L"keepPopupOpenDuringLaunch") != 0;
    next.autoCloseWhenDoneSec = std::max(0, Wh_GetIntSetting(L"autoCloseWhenDoneSec"));
    next.initialDelayMs = Wh_GetIntSetting(L"initialDelayMs");
    next.defaultInterAppDelayMs = std::max(0, Wh_GetIntSetting(L"defaultInterAppDelayMs"));
    next.skipNativeIdleWait = Wh_GetIntSetting(L"skipNativeIdleWait") != 0;
    next.captureWow64Run = Wh_GetIntSetting(L"captureWow64Run") != 0;
    next.filterDisabledPackaged = Wh_GetIntSetting(L"filterDisabledPackaged") != 0;
    next.networkWaitTimeoutSec = std::max(0, Wh_GetIntSetting(L"networkWaitTimeoutSec"));
    next.allowRunOnExplorerRestart = Wh_GetIntSetting(L"allowRunOnExplorerRestart") != 0;
    next.logCapturedApps = Wh_GetIntSetting(L"diagnostics.logCapturedApps") != 0;

    PCWSTR popupStr = Wh_GetStringSetting(L"popupMode");
    next.popupMode = ParsePopupMode(popupStr);
    Wh_FreeStringSetting(popupStr);

    PCWSTR shiftStr = Wh_GetStringSetting(L"shiftKeyAction");
    next.shiftKeyAction = ParseShiftAction(shiftStr);
    Wh_FreeStringSetting(shiftStr);

    PCWSTR posStr = Wh_GetStringSetting(L"unmatchedPosition");
    next.unmatchedBefore = (posStr && _wcsicmp(posStr, L"before") == 0);
    Wh_FreeStringSetting(posStr);

    int consecutiveEmptyRules = 0;
    for (int i = 0; i < 256; ++i) {
        PCWSTR matchStr = Wh_GetStringSetting(L"rules[%d].match", i);
        std::wstring match = matchStr ? std::wstring(matchStr) : std::wstring();
        if (matchStr) Wh_FreeStringSetting(matchStr);

        if (match.empty()) {
            if (++consecutiveEmptyRules >= 8) {
                break;
            }
            continue;
        }
        consecutiveEmptyRules = 0;

        Rule r;
        r.match = std::move(match);
        PCWSTR srcStr = Wh_GetStringSetting(L"rules[%d].source", i);
        r.source = ParseSourceKind(srcStr);
        Wh_FreeStringSetting(srcStr);

        r.delayBeforeMs = std::max(0, Wh_GetIntSetting(L"rules[%d].delayBeforeMs", i));
        r.delayAfterMs = std::max(0, Wh_GetIntSetting(L"rules[%d].delayAfterMs", i));

        PCWSTR pwrStr = Wh_GetStringSetting(L"rules[%d].powerCondition", i);
        r.powerCondition = ParsePowerCond(pwrStr);
        Wh_FreeStringSetting(pwrStr);

        PCWSTR netStr = Wh_GetStringSetting(L"rules[%d].networkCondition", i);
        r.networkCondition = ParseNetworkCond(netStr);
        Wh_FreeStringSetting(netStr);

        PCWSTR prioStr = Wh_GetStringSetting(L"rules[%d].priority", i);
        r.priority = ParsePriority(prioStr);
        Wh_FreeStringSetting(prioStr);

        PCWSTR winStr = Wh_GetStringSetting(L"rules[%d].windowState", i);
        r.windowState = ParseWindowState(winStr);
        Wh_FreeStringSetting(winStr);

        r.skip = Wh_GetIntSetting(L"rules[%d].skip", i) != 0;
        next.rules.push_back(std::move(r));
    }

    std::lock_guard<std::mutex> lock(g_settingsMutex);
    g_settings = std::move(next);
}

static Settings GetSettingsSnapshot() {
    std::lock_guard<std::mutex> lock(g_settingsMutex);
    return g_settings;
}

// ============================================================================
// Pattern Matching, Power/Network Checks & Interruptible STA-Friendly Sleep
// ============================================================================

static std::wstring ToLowerCopy(const std::wstring& s) {
    std::wstring out = s;
    for (wchar_t& c : out) {
        c = static_cast<wchar_t>(std::towlower(c));
    }
    return out;
}

static bool WildcardMatchLower(const wchar_t* pat, const wchar_t* str) {
    const wchar_t* star = nullptr;
    const wchar_t* starStr = nullptr;
    while (*str) {
        if (*pat == L'?' || *pat == *str) {
            ++pat;
            ++str;
        } else if (*pat == L'*') {
            star = pat++;
            starStr = str;
        } else if (star) {
            pat = star + 1;
            str = ++starStr;
        } else {
            return false;
        }
    }
    while (*pat == L'*') ++pat;
    return *pat == L'\0';
}

static bool MatchesPattern(const std::wstring& pattern, const std::wstring& haystack) {
    if (pattern.empty() || haystack.empty()) return false;
    std::wstring lp = ToLowerCopy(pattern);
    std::wstring lh = ToLowerCopy(haystack);
    if (lp.find(L'*') != std::wstring::npos || lp.find(L'?') != std::wstring::npos) {
        return WildcardMatchLower(lp.c_str(), lh.c_str());
    }
    return lh.find(lp) != std::wstring::npos;
}

static bool IsOnAcPower() {
    SYSTEM_POWER_STATUS sps{};
    if (GetSystemPowerStatus(&sps)) {
        if (sps.ACLineStatus == 0) return false;
        if (sps.ACLineStatus == 1) return true;
    }
    return true;
}

static bool HasNetworkRoute() {
    DWORD ifIndex = 0;
    return GetBestInterface(0x08080808u, &ifIndex) == NO_ERROR;
}

static bool IsSystemDarkModeEnabled() {
    DWORD val = 1;
    DWORD cb = sizeof(val);
    if (RegGetValueW(
            HKEY_CURRENT_USER,
            L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
            L"AppsUseLightTheme",
            RRF_RT_REG_DWORD,
            nullptr,
            &val,
            &cb) == ERROR_SUCCESS) {
        return val == 0;
    }
    return false;
}

static HANDLE g_unloadEvent = nullptr;

static bool IsUnloading() {
    return g_unloadEvent && WaitForSingleObject(g_unloadEvent, 0) == WAIT_OBJECT_0;
}

static void PumpPendingMessages() {
    MSG msg;
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) {
            PostQuitMessage(static_cast<int>(msg.wParam));
            return;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}

// STA-friendly sleep that keeps any live progress window responsive and can be
// interrupted immediately by cancel/skip flags or mod unload.
static void PumpSleepMs(int ms, const bool* pCancelFlag = nullptr, bool* pSkipWaitFlag = nullptr) {
    if (ms <= 0) {
        PumpPendingMessages();
        return;
    }
    const ULONGLONG deadline = GetTickCount64() + static_cast<ULONGLONG>(ms);
    for (;;) {
        if (IsUnloading()) break;
        if (pCancelFlag && *pCancelFlag) break;
        if (pSkipWaitFlag && *pSkipWaitFlag) {
            *pSkipWaitFlag = false;
            break;
        }
        const ULONGLONG now = GetTickCount64();
        if (now >= deadline) break;
        const DWORD remaining = static_cast<DWORD>(std::min<ULONGLONG>(deadline - now, 100ULL));
        DWORD waitRes = g_unloadEvent
                            ? MsgWaitForMultipleObjects(1, &g_unloadEvent, FALSE, remaining, QS_ALLINPUT)
                            : MsgWaitForMultipleObjects(0, nullptr, FALSE, remaining, QS_ALLINPUT);
        if (g_unloadEvent && waitRes == WAIT_OBJECT_0) {
            break;
        }
        if (waitRes == WAIT_FAILED) {
            break;
        }
        PumpPendingMessages();
    }
}

static bool WaitForNetworkOnline(int timeoutSec, const bool* pCancelFlag, bool* pSkipWaitFlag) {
    if (HasNetworkRoute()) return true;
    const ULONGLONG deadline = GetTickCount64() + static_cast<ULONGLONG>(timeoutSec) * 1000ULL;
    while (!IsUnloading() && GetTickCount64() < deadline) {
        if (pCancelFlag && *pCancelFlag) break;
        if (pSkipWaitFlag && *pSkipWaitFlag) {
            *pSkipWaitFlag = false;
            break;
        }
        PumpSleepMs(400, pCancelFlag, pSkipWaitFlag);
        if (HasNetworkRoute()) return true;
    }
    return HasNetworkRoute();
}

// ============================================================================
// No-Wait IServiceProvider / IStartupTracker Proxy (CFG-Safe Idle-Wait Bypass)
// ============================================================================

class CNoWaitSiteProxy final : public IServiceProvider {
public:
    explicit CNoWaitSiteProxy(IUnknown* pRealSite) : m_refCount(1), m_pRealSite(pRealSite) {
        if (m_pRealSite) {
            m_pRealSite->AddRef();
            IUnknown_QueryService(
                m_pRealSite,
                kIID_IStartupTracker,
                kIID_IStartupTracker,
                reinterpret_cast<void**>(&m_pRealTracker));
        }
        m_trackerProxy.vtbl = &kTrackerVtbl;
        m_trackerProxy.owner = this;
    }

    ~CNoWaitSiteProxy() {
        if (m_pRealTracker) {
            m_pRealTracker->lpVtbl->Release(m_pRealTracker);
            m_pRealTracker = nullptr;
        }
        if (m_pRealSite) {
            m_pRealSite->Release();
            m_pRealSite = nullptr;
        }
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        *ppv = nullptr;
        if (IsEqualIID(riid, kIID_IUnknown) || IsEqualIID(riid, kIID_IServiceProvider)) {
            *ppv = static_cast<IServiceProvider*>(this);
            AddRef();
            return S_OK;
        }
        if (IsEqualIID(riid, kIID_IStartupTracker)) {
            *ppv = &m_trackerProxy;
            AddRef();
            return S_OK;
        }
        if (m_pRealSite) {
            return m_pRealSite->QueryInterface(riid, ppv);
        }
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override {
        return static_cast<ULONG>(InterlockedIncrement(&m_refCount));
    }

    ULONG STDMETHODCALLTYPE Release() override {
        ULONG c = static_cast<ULONG>(InterlockedDecrement(&m_refCount));
        if (c == 0) {
            delete this;
        }
        return c;
    }

    HRESULT STDMETHODCALLTYPE QueryService(REFGUID guidService, REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        *ppv = nullptr;
        if (IsEqualGUID(guidService, kIID_IStartupTracker) || IsEqualIID(riid, kIID_IStartupTracker)) {
            *ppv = &m_trackerProxy;
            AddRef();
            return S_OK;
        }
        if (m_pRealSite) {
            return IUnknown_QueryService(m_pRealSite, guidService, riid, ppv);
        }
        return E_NOINTERFACE;
    }

private:
    struct TrackerProxy {
        const IStartupTrackerVtbl* vtbl;
        CNoWaitSiteProxy* owner;
    };

    static HRESULT STDMETHODCALLTYPE Tracker_QI(void* This, REFIID riid, void** ppv) {
        return static_cast<TrackerProxy*>(This)->owner->QueryInterface(riid, ppv);
    }

    static ULONG STDMETHODCALLTYPE Tracker_AddRef(void* This) {
        return static_cast<TrackerProxy*>(This)->owner->AddRef();
    }

    static ULONG STDMETHODCALLTYPE Tracker_Release(void* This) {
        return static_cast<TrackerProxy*>(This)->owner->Release();
    }

    static HRESULT STDMETHODCALLTYPE Tracker_SetStartupDB(void* This, HKEY hkeyRoot, LPCWSTR pszSubKey) {
        auto* real = static_cast<TrackerProxy*>(This)->owner->m_pRealTracker;
        return real ? real->lpVtbl->SetStartupDB(real, hkeyRoot, pszSubKey) : S_OK;
    }

    static HRESULT STDMETHODCALLTYPE Tracker_IsStartupItemBlocked(void* This, LPCWSTR pszItemName) {
        auto* real = static_cast<TrackerProxy*>(This)->owner->m_pRealTracker;
        return real ? real->lpVtbl->IsStartupItemBlocked(real, pszItemName) : S_FALSE;
    }

    static HRESULT STDMETHODCALLTYPE Tracker_NoOpWait(void*, void*) {
        return S_OK;
    }

    static constexpr IStartupTrackerVtbl kTrackerVtbl = {
        &CNoWaitSiteProxy::Tracker_QI,
        &CNoWaitSiteProxy::Tracker_AddRef,
        &CNoWaitSiteProxy::Tracker_Release,
        &CNoWaitSiteProxy::Tracker_SetStartupDB,
        &CNoWaitSiteProxy::Tracker_IsStartupItemBlocked,
        &CNoWaitSiteProxy::Tracker_NoOpWait,
        &CNoWaitSiteProxy::Tracker_NoOpWait,
    };

    LONG m_refCount;
    IUnknown* m_pRealSite;
    IStartupTracker* m_pRealTracker = nullptr;
    TrackerProxy m_trackerProxy{};
};

// ============================================================================
// Captured Startup Item Representation
// ============================================================================

struct CapturedItem {
    SourceKind kind = SourceKind::Registry;
    size_t nativeOrder = 0;
    std::wstring name;
    std::wstring target;

    // Registry Run (64-bit & 32-bit WOW64) fields
    std::wstring regSubKey;
    std::wstring regValueName;
    std::wstring regCmdLine;
    DWORD regFlags = 0;
    IUnknown* regSite = nullptr;

    // Startup Folder fields
    IShellFolder* folderPsf = nullptr;
    PITEMID_CHILD folderPidl = nullptr;
    IServiceProvider* folderPsp = nullptr;
    UINT folderCsidl = 0;

    // Packaged StartupTask fields
    IUnknown* pkgSite = nullptr;
    IUnknown* pkgTask = nullptr;

    CapturedItem() = default;
    CapturedItem(const CapturedItem&) = delete;
    CapturedItem& operator=(const CapturedItem&) = delete;

    CapturedItem(CapturedItem&& o) noexcept {
        *this = std::move(o);
    }

    CapturedItem& operator=(CapturedItem&& o) noexcept {
        if (this != &o) {
            ReleaseResources();
            kind = o.kind;
            nativeOrder = o.nativeOrder;
            name = std::move(o.name);
            target = std::move(o.target);
            regSubKey = std::move(o.regSubKey);
            regValueName = std::move(o.regValueName);
            regCmdLine = std::move(o.regCmdLine);
            regFlags = o.regFlags;
            regSite = o.regSite;
            o.regSite = nullptr;
            folderPsf = o.folderPsf;
            o.folderPsf = nullptr;
            folderPidl = o.folderPidl;
            o.folderPidl = nullptr;
            folderPsp = o.folderPsp;
            o.folderPsp = nullptr;
            folderCsidl = o.folderCsidl;
            pkgSite = o.pkgSite;
            o.pkgSite = nullptr;
            pkgTask = o.pkgTask;
            o.pkgTask = nullptr;
        }
        return *this;
    }

    ~CapturedItem() {
        ReleaseResources();
    }

    void ReleaseResources() {
        if (regSite) { regSite->Release(); regSite = nullptr; }
        if (folderPsf) { folderPsf->Release(); folderPsf = nullptr; }
        if (folderPidl) { ILFree(folderPidl); folderPidl = nullptr; }
        if (folderPsp) { folderPsp->Release(); folderPsp = nullptr; }
        if (pkgSite) { pkgSite->Release(); pkgSite = nullptr; }
        if (pkgTask) { pkgTask->Release(); pkgTask = nullptr; }
    }
};

struct ScheduledEntry {
    size_t itemIndex = 0;
    int ruleIndex = -1;
    bool selected = true;
    std::wstring skipReason;
};

static std::atomic<DWORD> g_startupThreadId{0};
static bool g_isReplaying = false;
static Settings g_activeRunSettings;
static std::vector<CapturedItem> g_capturedItems;
static IUnknown* g_capturedSiteOwner = nullptr;
static IUnknown* g_capturedAppBoxSite = nullptr;

static void SaveAppBoxSiteIfNeeded(IUnknown* pSite) {
    if (!pSite || g_capturedAppBoxSite) return;
    IUnknown* pInnerSite = nullptr;
    if (SUCCEEDED(IUnknown_GetSite(pSite, kIID_IUnknown, reinterpret_cast<void**>(&pInnerSite))) && pInnerSite) {
        g_capturedSiteOwner = pSite;
        g_capturedSiteOwner->AddRef();
        g_capturedAppBoxSite = pInnerSite;
    }
}

// ============================================================================
// Offline Structural PE Resolver (Win7 7601 -> Win11 26100/26200+)
// ============================================================================

namespace pe_resolver {

struct ResolvedAddresses {
    void* runStartupAppsThreadProc = nullptr;
    void* executeRegAppEnumProc = nullptr;
    void* execStartupEnumProc = nullptr;
    void* processPackagedStartupTask = nullptr;
    void* processRun6432 = nullptr;
    void* hasRunStuffBeenDone = nullptr;
};

#if defined(_M_AMD64) || defined(__x86_64__)
struct PeView {
    const uint8_t* base = nullptr;
    size_t imageSize = 0;
    const IMAGE_SECTION_HEADER* sections = nullptr;
    WORD numSections = 0;
    const RUNTIME_FUNCTION* pdata = nullptr;
    size_t pdataCount = 0;
};

static bool IsValidRva(const PeView& v, DWORD rva, size_t len) {
    return rva < v.imageSize && len <= v.imageSize - rva;
}

static bool InitPeView(HMODULE hMod, PeView& view) {
    wh_common::pe::PeImageView pe;
    if (!pe.Init(hMod)) return false;
    view.base = pe.base;
    view.imageSize = static_cast<DWORD>(pe.imageSize);
    view.sections = pe.sections;
    view.numSections = pe.numSections;
    return pe.GetExceptionTable(view.pdata, view.pdataCount);
}

static DWORD ResolveRootFunctionRva(const PeView& v, DWORD rva) {
    wh_common::pe::PeImageView pe;
    if (!pe.Init(reinterpret_cast<HMODULE>(const_cast<uint8_t*>(v.base)))) {
        return 0;
    }
    return pe.ResolveChainedRootFunctionRva(rva);
}

static std::vector<DWORD> FindBytesRvas(const PeView& v, const void* needle, size_t needleLen) {
    std::vector<DWORD> out;
    if (!needle || needleLen == 0) return out;
    for (WORD s = 0; s < v.numSections; ++s) {
        const auto& sec = v.sections[s];
        if ((sec.Characteristics & IMAGE_SCN_MEM_READ) == 0) continue;
        if (sec.Characteristics & IMAGE_SCN_MEM_DISCARDABLE) continue;
        const DWORD secRva = sec.VirtualAddress;
        const DWORD secSize = sec.Misc.VirtualSize ? sec.Misc.VirtualSize : sec.SizeOfRawData;
        if (!IsValidRva(v, secRva, secSize) || secSize < needleLen) continue;
        const uint8_t* p = v.base + secRva;
        const uint8_t first = static_cast<const uint8_t*>(needle)[0];
        for (DWORD i = 0; i + needleLen <= secSize; ++i) {
            if (p[i] == first && std::memcmp(p + i, needle, needleLen) == 0) {
                out.push_back(secRva + i);
            }
        }
    }
    return out;
}

static std::vector<DWORD> FindUtf16StringRvas(const PeView& v, const wchar_t* str) {
    return FindBytesRvas(v, str, (std::wcslen(str) + 1) * sizeof(wchar_t));
}

static std::unordered_set<DWORD> FindFunctionsReferencingRvas(
    const PeView& v,
    const std::vector<DWORD>& targets) {
    std::unordered_set<DWORD> funcs;
    if (targets.empty()) return funcs;
    std::unordered_set<DWORD> targetSet(targets.begin(), targets.end());

    for (WORD s = 0; s < v.numSections; ++s) {
        const auto& sec = v.sections[s];
        if ((sec.Characteristics & IMAGE_SCN_MEM_EXECUTE) == 0) continue;
        const DWORD secRva = sec.VirtualAddress;
        const DWORD secSize = sec.Misc.VirtualSize ? sec.Misc.VirtualSize : sec.SizeOfRawData;
        if (!IsValidRva(v, secRva, secSize) || secSize < 7) continue;
        const uint8_t* code = v.base + secRva;
        for (DWORD i = 0; i + 7 <= secSize; ++i) {
            if ((code[i] == 0x48 || code[i] == 0x4C) &&
                code[i + 1] == 0x8D &&
                (code[i + 2] & 0xC7) == 0x05) {
                int32_t disp = 0;
                std::memcpy(&disp, code + i + 3, sizeof(disp));
                const DWORD tgt = static_cast<DWORD>(static_cast<int64_t>(secRva + i + 7) + disp);
                if (targetSet.count(tgt)) {
                    DWORD root = ResolveRootFunctionRva(v, secRva + i);
                    if (root) funcs.insert(root);
                }
            }
        }
    }
    return funcs;
}

static bool MatchBoundedAnsiName(const PeView& v, DWORD nameRva, const char* funcName) {
    if (!v.base || !funcName || nameRva >= v.imageSize) return false;
    const char* name = reinterpret_cast<const char*>(v.base + nameRva);
    const size_t maxBytes = v.imageSize - nameRva;
    size_t i = 0;
    while (i < maxBytes) {
        const char a = name[i];
        const char b = funcName[i];
        if (a != b) return false;
        if (a == '\0') return true;
        ++i;
    }
    return false;
}

static DWORD FindIatSlotRva(const PeView& v, const char* funcName) {
    if (!v.base || !funcName) return 0;
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(v.base);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(v.base + dos->e_lfanew);

    if (nt->OptionalHeader.NumberOfRvaAndSizes > IMAGE_DIRECTORY_ENTRY_IMPORT) {
        const auto& impDir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
        if (impDir.VirtualAddress &&
            impDir.Size >= sizeof(IMAGE_IMPORT_DESCRIPTOR) &&
            IsValidRva(v, impDir.VirtualAddress, impDir.Size)) {
            const auto* descs = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR*>(v.base + impDir.VirtualAddress);
            const size_t maxDescs = impDir.Size / sizeof(IMAGE_IMPORT_DESCRIPTOR);
            for (size_t d = 0; d < maxDescs && descs[d].Name != 0; ++d) {
                const auto& desc = descs[d];
                const DWORD oftRva = desc.OriginalFirstThunk ? desc.OriginalFirstThunk : desc.FirstThunk;
                if (!oftRva || !desc.FirstThunk) continue;
                if (!IsValidRva(v, oftRva, sizeof(IMAGE_THUNK_DATA64)) ||
                    !IsValidRva(v, desc.FirstThunk, sizeof(ULONGLONG))) {
                    continue;
                }
                const auto* origThunk = reinterpret_cast<const IMAGE_THUNK_DATA64*>(v.base + oftRva);
                for (size_t idx = 0;
                     IsValidRva(v, oftRva, (idx + 1) * sizeof(IMAGE_THUNK_DATA64)) &&
                     IsValidRva(v, desc.FirstThunk, (idx + 1) * sizeof(ULONGLONG));
                     ++idx) {
                    const ULONGLONG entry = origThunk[idx].u1.AddressOfData;
                    if (entry == 0) break;
                    if (IMAGE_SNAP_BY_ORDINAL64(origThunk[idx].u1.Ordinal)) continue;
                    if (entry > 0xFFFFFFFFULL) continue;
                    const DWORD ibnRva = static_cast<DWORD>(entry);
                    constexpr DWORD kNameOff = static_cast<DWORD>(offsetof(IMAGE_IMPORT_BY_NAME, Name));
                    if (!IsValidRva(v, ibnRva, kNameOff + 1)) continue;
                    if (MatchBoundedAnsiName(v, ibnRva + kNameOff, funcName)) {
                        return desc.FirstThunk + static_cast<DWORD>(idx * sizeof(ULONGLONG));
                    }
                }
            }
        }
    }

    if (nt->OptionalHeader.NumberOfRvaAndSizes > IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT) {
        const auto& delayDir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT];
        if (delayDir.VirtualAddress &&
            delayDir.Size >= sizeof(IMAGE_DELAYLOAD_DESCRIPTOR) &&
            IsValidRva(v, delayDir.VirtualAddress, delayDir.Size)) {
            const auto* descs = reinterpret_cast<const IMAGE_DELAYLOAD_DESCRIPTOR*>(v.base + delayDir.VirtualAddress);
            const size_t maxDescs = delayDir.Size / sizeof(IMAGE_DELAYLOAD_DESCRIPTOR);
            for (size_t d = 0; d < maxDescs && descs[d].DllNameRVA != 0; ++d) {
                const auto& desc = descs[d];
                if (!desc.ImportNameTableRVA || !desc.ImportAddressTableRVA) continue;
                if (!IsValidRva(v, desc.ImportNameTableRVA, sizeof(IMAGE_THUNK_DATA64)) ||
                    !IsValidRva(v, desc.ImportAddressTableRVA, sizeof(ULONGLONG))) {
                    continue;
                }
                const auto* intTable = reinterpret_cast<const IMAGE_THUNK_DATA64*>(v.base + desc.ImportNameTableRVA);
                for (size_t idx = 0;
                     IsValidRva(v, desc.ImportNameTableRVA, (idx + 1) * sizeof(IMAGE_THUNK_DATA64)) &&
                     IsValidRva(v, desc.ImportAddressTableRVA, (idx + 1) * sizeof(ULONGLONG));
                     ++idx) {
                    const ULONGLONG entry = intTable[idx].u1.AddressOfData;
                    if (entry == 0) break;
                    if (IMAGE_SNAP_BY_ORDINAL64(intTable[idx].u1.Ordinal)) continue;
                    if (entry > 0xFFFFFFFFULL) continue;
                    const DWORD ibnRva = static_cast<DWORD>(entry);
                    constexpr DWORD kNameOff = static_cast<DWORD>(offsetof(IMAGE_IMPORT_BY_NAME, Name));
                    if (!IsValidRva(v, ibnRva, kNameOff + 1)) continue;
                    if (MatchBoundedAnsiName(v, ibnRva + kNameOff, funcName)) {
                        return desc.ImportAddressTableRVA + static_cast<DWORD>(idx * sizeof(ULONGLONG));
                    }
                }
            }
        }
    }
    return 0;
}

static bool FunctionCallsIatSlot(const PeView& v, DWORD rootFuncRva, DWORD iatRva) {
    if (!rootFuncRva || !iatRva) return false;
    for (size_t idx = 0; idx < v.pdataCount; ++idx) {
        const auto& entry = v.pdata[idx];
        if (entry.BeginAddress != rootFuncRva && ResolveRootFunctionRva(v, entry.BeginAddress) != rootFuncRva) {
            continue;
        }
        if (!IsValidRva(v, entry.BeginAddress, entry.EndAddress - entry.BeginAddress)) continue;
        const uint8_t* code = v.base + entry.BeginAddress;
        const DWORD len = entry.EndAddress - entry.BeginAddress;
        for (DWORD i = 0; i + 6 <= len; ++i) {
            if (code[i] == 0xFF && (code[i + 1] == 0x15 || code[i + 1] == 0x25)) {
                int32_t disp = 0;
                std::memcpy(&disp, code + i + 2, sizeof(disp));
                const DWORD tgt = static_cast<DWORD>(static_cast<int64_t>(entry.BeginAddress + i + 6) + disp);
                if (tgt == iatRva) return true;
            }
        }
    }
    return false;
}

static std::unordered_set<DWORD> GetDirectCallees(const PeView& v, DWORD rootFuncRva) {
    std::unordered_set<DWORD> out;
    for (size_t idx = 0; idx < v.pdataCount; ++idx) {
        const auto& entry = v.pdata[idx];
        if (entry.BeginAddress != rootFuncRva && ResolveRootFunctionRva(v, entry.BeginAddress) != rootFuncRva) {
            continue;
        }
        if (!IsValidRva(v, entry.BeginAddress, entry.EndAddress - entry.BeginAddress)) continue;
        const uint8_t* code = v.base + entry.BeginAddress;
        const DWORD len = entry.EndAddress - entry.BeginAddress;
        for (DWORD i = 0; i + 5 <= len; ++i) {
            if (code[i] == 0xE8) {
                int32_t disp = 0;
                std::memcpy(&disp, code + i + 1, sizeof(disp));
                const DWORD tgt = static_cast<DWORD>(static_cast<int64_t>(entry.BeginAddress + i + 5) + disp);
                DWORD root = ResolveRootFunctionRva(v, tgt);
                if (root == tgt && root != 0) {
                    out.insert(root);
                }
            }
        }
    }
    return out;
}

static void* UniqueOrNull(const PeView& v, const std::unordered_set<DWORD>& set) {
    if (set.size() != 1) return nullptr;
    return const_cast<uint8_t*>(v.base + *set.begin());
}

static ResolvedAddresses ResolveOffline(HMODULE hExplorer) {
    ResolvedAddresses res;
    PeView v;
    if (!InitPeView(hExplorer, v)) return res;

    DWORD runStartupRva = 0;
    {
        auto rvas = FindUtf16StringRvas(v, L"StartupHasBeenRun");
        auto funcs = FindFunctionsReferencingRvas(v, rvas);
        if (funcs.size() != 1) {
            auto rvas2 = FindUtf16StringRvas(v, L"StartupDelayInMSec");
            funcs = FindFunctionsReferencingRvas(v, rvas2);
        }
        if (funcs.size() == 1) {
            runStartupRva = *funcs.begin();
            res.runStartupAppsThreadProc = const_cast<uint8_t*>(v.base + runStartupRva);
        }
    }

    {
        auto rvas = FindUtf16StringRvas(v, L"Software\\Microsoft\\Windows\\CurrentVersion\\RunOnce");
        auto funcs = FindFunctionsReferencingRvas(v, rvas);
        auto filterByIat = [&](const char* apiName) -> std::unordered_set<DWORD> {
            std::unordered_set<DWORD> filtered;
            DWORD iat = FindIatSlotRva(v, apiName);
            if (iat) {
                for (DWORD f : funcs) {
                    if (FunctionCallsIatSlot(v, f, iat)) filtered.insert(f);
                }
            }
            return filtered;
        };
        auto filtered = filterByIat("StrCmpICW");
        if (filtered.size() != 1) {
            filtered = filterByIat("SetTermsrvAppInstallMode");
        }
        res.executeRegAppEnumProc = UniqueOrNull(v, filtered);
    }

    {
        auto linkRvas = FindBytesRvas(v, &kIID_IShellLinkW, sizeof(GUID));
        auto fLink = FindFunctionsReferencingRvas(v, linkRvas);
        auto trackerRvas = FindBytesRvas(v, &kIID_IStartupTracker, sizeof(GUID));
        auto fTracker = FindFunctionsReferencingRvas(v, trackerRvas);

        std::unordered_set<DWORD> both;
        for (DWORD f : fLink) {
            if (fTracker.count(f)) both.insert(f);
        }
        if (both.size() == 1) {
            res.execStartupEnumProc = UniqueOrNull(v, both);
        } else if (runStartupRva != 0 && !fLink.empty()) {
            std::unordered_set<DWORD> visited{runStartupRva};
            std::unordered_set<DWORD> frontier{runStartupRva};
            for (int depth = 0; depth < 3; ++depth) {
                std::unordered_set<DWORD> next;
                for (DWORD f : frontier) {
                    for (DWORD c : GetDirectCallees(v, f)) {
                        if (visited.insert(c).second) next.insert(c);
                    }
                }
                frontier = std::move(next);
            }
            std::unordered_set<DWORD> hit;
            for (DWORD f : fLink) {
                if (visited.count(f)) hit.insert(f);
            }
            res.execStartupEnumProc = UniqueOrNull(v, hit);
        }
    }

    {
        auto rvas = FindUtf16StringRvas(v, L"Windows.ApplicationModel.Internal.StartupTaskActivator");
        auto funcs = FindFunctionsReferencingRvas(v, rvas);
        res.processPackagedStartupTask = UniqueOrNull(v, funcs);
    }

    {
        auto rvas = FindUtf16StringRvas(v, L"runonce.exe");
        auto funcs = FindFunctionsReferencingRvas(v, rvas);
        res.processRun6432 = UniqueOrNull(v, funcs);
    }

    {
        auto rvas = FindUtf16StringRvas(v, L"RunStuffHasBeenRun");
        auto funcs = FindFunctionsReferencingRvas(v, rvas);
        res.hasRunStuffBeenDone = UniqueOrNull(v, funcs);
    }

    return res;
}
#else
static ResolvedAddresses ResolveOffline(HMODULE) {
    return {};
}
#endif

} // namespace pe_resolver

// ============================================================================
// Hook Function Typedefs & Originals
// ============================================================================

using RunStartupAppsThreadProc_t = DWORD(WINAPI*)(void* pv);
static RunStartupAppsThreadProc_t RunStartupAppsThreadProc_Original = nullptr;

using ExecuteRegAppEnumProc_t = HRESULT(WINAPI*)(
    LPCWSTR pszSubKey,
    LPCWSTR pszValueName,
    LPCWSTR pszCmdLine,
    DWORD dwFlags,
    IUnknown* punkSite,
    void* pStats);
static ExecuteRegAppEnumProc_t ExecuteRegAppEnumProc_Original = nullptr;

using ExecStartupEnumProc_t = BOOL(WINAPI*)(
    IShellFolder* psf,
    PCUITEMID_CHILD pidlChild,
    IServiceProvider* psp,
    UINT csidl,
    BOOL* pfContinue);
static ExecStartupEnumProc_t ExecStartupEnumProc_Original = nullptr;

using ProcessPackagedStartupTask_t = HRESULT(WINAPI*)(
    IUnknown* punkSite,
    IUnknown* pTask);
static ProcessPackagedStartupTask_t ProcessPackagedStartupTask_Original = nullptr;

using ProcessRun6432_t = void(WINAPI*)();
static ProcessRun6432_t ProcessRun6432_Original = nullptr;

using HasRunStuffBeenDone_t = BOOL(WINAPI*)();
static HasRunStuffBeenDone_t HasRunStuffBeenDone_Original = nullptr;

using RegGetValueW_t = LSTATUS(WINAPI*)(
    HKEY hkey,
    LPCWSTR lpSubKey,
    LPCWSTR lpValue,
    DWORD dwFlags,
    LPDWORD pdwType,
    PVOID pvData,
    LPDWORD pcbData);
static RegGetValueW_t RegGetValueW_Original = nullptr;

// ============================================================================
// Helpers: StartupApproved, Metadata Extraction, Custom Launch & Session Reset
// ============================================================================

static bool IsWow64RunItemApproved(const wchar_t* valueName) {
    if (!valueName || !*valueName) return false;
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(
            HKEY_LOCAL_MACHINE,
            L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run32",
            0,
            KEY_QUERY_VALUE,
            &hKey) != ERROR_SUCCESS) {
        return true;
    }
    BYTE data[16]{};
    DWORD cb = sizeof(data);
    DWORD type = 0;
    LSTATUS st = RegQueryValueExW(hKey, valueName, nullptr, &type, data, &cb);
    RegCloseKey(hKey);
    if (st == ERROR_SUCCESS && type == REG_BINARY && cb >= 1) {
        return (data[0] & 1u) == 0;
    }
    return true;
}

static void CaptureWow64RunItems() {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(
            HKEY_LOCAL_MACHINE,
            L"Software\\Microsoft\\Windows\\CurrentVersion\\Run",
            0,
            KEY_QUERY_VALUE | KEY_WOW64_32KEY,
            &hKey) != ERROR_SUCCESS) {
        return;
    }

    DWORD index = 0;
    wchar_t nameBuf[512];
    std::vector<wchar_t> valBuf(2048);

    for (;; ++index) {
        DWORD nameLen = ARRAYSIZE(nameBuf);
        DWORD type = 0;
        DWORD valBytes = static_cast<DWORD>(valBuf.size() * sizeof(wchar_t));
        LSTATUS st = RegEnumValueW(
            hKey, index, nameBuf, &nameLen, nullptr, &type,
            reinterpret_cast<LPBYTE>(valBuf.data()), &valBytes);
        if (st == ERROR_MORE_DATA) {
            valBuf.resize((valBytes / sizeof(wchar_t)) + 2);
            valBytes = static_cast<DWORD>(valBuf.size() * sizeof(wchar_t));
            nameLen = ARRAYSIZE(nameBuf);
            st = RegEnumValueW(
                hKey, index, nameBuf, &nameLen, nullptr, &type,
                reinterpret_cast<LPBYTE>(valBuf.data()), &valBytes);
        }
        if (st != ERROR_SUCCESS) break;
        if (type != REG_SZ && type != REG_EXPAND_SZ) continue;

        valBuf[std::min<size_t>(valBytes / sizeof(wchar_t), valBuf.size() - 1)] = L'\0';
        if (!valBuf[0]) continue;
        if (!IsWow64RunItemApproved(nameBuf)) continue;

        std::wstring cmd(valBuf.data());
        if (type == REG_EXPAND_SZ) {
            DWORD needed = ExpandEnvironmentStringsW(cmd.c_str(), nullptr, 0);
            if (needed > 0) {
                std::wstring expanded(needed, L'\0');
                if (ExpandEnvironmentStringsW(cmd.c_str(), expanded.data(), needed) > 0) {
                    if (!expanded.empty() && expanded.back() == L'\0') expanded.pop_back();
                    cmd = std::move(expanded);
                }
            }
        }

        CapturedItem item;
        item.kind = SourceKind::Registry32;
        item.nativeOrder = g_capturedItems.size();
        item.regSubKey = L"Software\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Run";
        item.regValueName = nameBuf;
        item.regCmdLine = cmd;
        item.regFlags = 0;
        item.regSite = g_capturedSiteOwner;
        if (item.regSite) item.regSite->AddRef();
        item.name = item.regValueName;
        item.target = item.regCmdLine;

        if (g_activeRunSettings.logCapturedApps) {
            ModLog(L"Captured [Reg32]: name=\"%s\" cmd=\"%s\"", item.name.c_str(), item.target.c_str());
        }
        g_capturedItems.push_back(std::move(item));
    }

    RegCloseKey(hKey);
}

static void ClearVolatileSessionStartupFlags() {
    DWORD sessionId = 0;
    if (!ProcessIdToSessionId(GetCurrentProcessId(), &sessionId)) {
        return;
    }

    wchar_t keyPath[160];
    swprintf_s(
        keyPath,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\SessionInfo\\%lu",
        sessionId);

    HKEY hSess = nullptr;
    if (RegOpenKeyExW(
            HKEY_CURRENT_USER,
            keyPath,
            0,
            DELETE | KEY_SET_VALUE,
            &hSess) != ERROR_SUCCESS) {
        return;
    }

    RegDeleteKeyW(hSess, L"RunStuffHasBeenRun");
    RegDeleteKeyW(hSess, L"StartupHasBeenRun");
    RegCloseKey(hSess);
}

static std::wstring GetShellFolderChildName(IShellFolder* psf, PCUITEMID_CHILD pidlChild) {
    if (!psf || !pidlChild) return L"";
    STRRET sr{};
    if (FAILED(psf->GetDisplayNameOf(pidlChild, SHGDN_INFOLDER | SHGDN_FORPARSING, &sr))) {
        return L"";
    }
    wchar_t buf[MAX_PATH]{};
    if (SUCCEEDED(StrRetToBufW(&sr, pidlChild, buf, ARRAYSIZE(buf)))) {
        return buf;
    }
    return L"";
}

static std::wstring HStringToWString(HSTRING_RAW hstr) {
    if (!hstr || !g_pfnWindowsGetStringRawBuffer || !g_pfnWindowsDeleteString) return L"";
    UINT32 len = 0;
    PCWSTR raw = g_pfnWindowsGetStringRawBuffer(hstr, &len);
    std::wstring result(raw ? raw : L"", raw ? len : 0);
    g_pfnWindowsDeleteString(hstr);
    return result;
}

static std::wstring ExtractBaseFileName(const std::wstring& path) {
    size_t pos = path.find_last_of(L"\\/");
    return (pos != std::wstring::npos && pos + 1 < path.size()) ? path.substr(pos + 1) : path;
}

struct PackagedTaskInfo {
    bool enabled = true;
    std::wstring displayName;
    std::wstring targetPath;
};

static PackagedTaskInfo InspectPackagedTask(IUnknown* pTask) {
    PackagedTaskInfo info;
    if (!pTask) return info;

    if (g_pfnWindowsGetStringRawBuffer && g_pfnWindowsDeleteString) {
        using GetExec_t = HRESULT(STDMETHODCALLTYPE*)(IUnknown* This, HSTRING_RAW* value);
        void** vtbl = *reinterpret_cast<void***>(pTask);
        if (vtbl && vtbl[12]) {
            HSTRING_RAW hstr = nullptr;
            if (SUCCEEDED(reinterpret_cast<GetExec_t>(vtbl[12])(pTask, &hstr)) && hstr) {
                info.targetPath = HStringToWString(hstr);
            }
        }
    }

    IUnknown* pPub = nullptr;
    if (SUCCEEDED(pTask->QueryInterface(kIID_IStartupTask, reinterpret_cast<void**>(&pPub))) && pPub) {
        void** pubVtbl = *reinterpret_cast<void***>(pPub);
        if (pubVtbl && pubVtbl[8]) {
            using GetState_t = HRESULT(STDMETHODCALLTYPE*)(IUnknown* This, int32_t* state);
            int32_t st = StartupTaskState_Enabled;
            if (SUCCEEDED(reinterpret_cast<GetState_t>(pubVtbl[8])(pPub, &st))) {
                info.enabled = (st == StartupTaskState_Enabled || st == StartupTaskState_EnabledByPolicy);
            }
        }
        if (pubVtbl && pubVtbl[9] && g_pfnWindowsGetStringRawBuffer && g_pfnWindowsDeleteString) {
            using GetTaskId_t = HRESULT(STDMETHODCALLTYPE*)(IUnknown* This, HSTRING_RAW* value);
            HSTRING_RAW hstr = nullptr;
            if (SUCCEEDED(reinterpret_cast<GetTaskId_t>(pubVtbl[9])(pPub, &hstr)) && hstr) {
                std::wstring tid = HStringToWString(hstr);
                if (!tid.empty()) {
                    info.displayName = tid;
                }
            }
        }
        pPub->Release();
    }

    if (info.displayName.empty()) {
        info.displayName = ExtractBaseFileName(info.targetPath);
    }
    if (info.targetPath.empty()) {
        info.targetPath = info.displayName;
    }
    return info;
}

static DWORD PriorityOptToClass(PriorityOpt p) {
    switch (p) {
        case PriorityOpt::BelowNormal: return BELOW_NORMAL_PRIORITY_CLASS;
        case PriorityOpt::Idle:        return IDLE_PRIORITY_CLASS;
        case PriorityOpt::AboveNormal: return ABOVE_NORMAL_PRIORITY_CLASS;
        default:                       return NORMAL_PRIORITY_CLASS;
    }
}

static int WindowStateToShowCmd(WindowStateOpt w) {
    switch (w) {
        case WindowStateOpt::Minimized: return SW_SHOWMINNOACTIVE;
        case WindowStateOpt::Hidden:    return SW_HIDE;
        default:                        return SW_SHOWNORMAL;
    }
}

static bool PathExistsAsFile(const std::wstring& candidate) {
    DWORD attr = GetFileAttributesW(candidate.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

static void SplitCommandLine(const std::wstring& cmdLine, std::wstring& file, std::wstring& params) {
    size_t start = cmdLine.find_first_not_of(L" \t");
    if (start == std::wstring::npos) return;

    if (cmdLine[start] == L'"') {
        size_t endQuote = cmdLine.find(L'"', start + 1);
        if (endQuote != std::wstring::npos) {
            file = cmdLine.substr(start + 1, endQuote - start - 1);
            size_t pStart = cmdLine.find_first_not_of(L" \t", endQuote + 1);
            if (pStart != std::wstring::npos) params = cmdLine.substr(pStart);
            return;
        }
    }

    // For unquoted paths (e.g. C:\Program Files\App\app.exe /min), probe space
    // boundaries against the filesystem like CreateProcessW before falling back.
    size_t searchPos = start;
    while (searchPos < cmdLine.size()) {
        size_t sp = cmdLine.find_first_of(L" \t", searchPos);
        std::wstring candidate = (sp == std::wstring::npos)
                                     ? cmdLine.substr(start)
                                     : cmdLine.substr(start, sp - start);
        if (PathExistsAsFile(candidate) || PathExistsAsFile(candidate + L".exe")) {
            file = std::move(candidate);
            if (sp != std::wstring::npos) {
                size_t pStart = cmdLine.find_first_not_of(L" \t", sp + 1);
                if (pStart != std::wstring::npos) params = cmdLine.substr(pStart);
            }
            return;
        }
        if (sp == std::wstring::npos) break;
        searchPos = sp + 1;
    }

    size_t sp = cmdLine.find_first_of(L" \t", start);
    if (sp == std::wstring::npos) {
        file = cmdLine.substr(start);
    } else {
        file = cmdLine.substr(start, sp - start);
        size_t pStart = cmdLine.find_first_not_of(L" \t", sp + 1);
        if (pStart != std::wstring::npos) params = cmdLine.substr(pStart);
    }
}

static bool LaunchRegWithOverrides(const std::wstring& cmdLine, PriorityOpt prio, WindowStateOpt winState) {
    std::wstring file, params;
    SplitCommandLine(cmdLine, file, params);
    if (file.empty()) return false;

    SHELLEXECUTEINFOW sei{};
    sei.cbSize = sizeof(sei);
    sei.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_FLAG_NO_UI | SEE_MASK_DOENVSUBST;
    sei.lpFile = file.c_str();
    sei.lpParameters = params.empty() ? nullptr : params.c_str();
    sei.nShow = WindowStateToShowCmd(winState);

    if (!ShellExecuteExW(&sei)) {
        return false;
    }
    if (sei.hProcess) {
        if (prio != PriorityOpt::Normal) {
            SetPriorityClass(sei.hProcess, PriorityOptToClass(prio));
        }
        CloseHandle(sei.hProcess);
    }
    return true;
}

static bool LaunchFolderWithOverrides(
    IShellFolder* psf,
    PCUITEMID_CHILD pidlChild,
    PriorityOpt prio,
    WindowStateOpt winState) {
    if (!psf || !pidlChild) return false;
    PIDLIST_ABSOLUTE parentPidl = nullptr;
    if (FAILED(SHGetIDListFromObject(psf, &parentPidl)) || !parentPidl) return false;
    PIDLIST_ABSOLUTE fullPidl = ILCombine(parentPidl, pidlChild);
    ILFree(parentPidl);
    if (!fullPidl) return false;

    SHELLEXECUTEINFOW sei{};
    sei.cbSize = sizeof(sei);
    sei.fMask = SEE_MASK_IDLIST | SEE_MASK_NOCLOSEPROCESS | SEE_MASK_FLAG_NO_UI;
    sei.lpIDList = fullPidl;
    sei.nShow = WindowStateToShowCmd(winState);

    BOOL ok = ShellExecuteExW(&sei);
    ILFree(fullPidl);
    if (ok && sei.hProcess) {
        if (prio != PriorityOpt::Normal) {
            SetPriorityClass(sei.hProcess, PriorityOptToClass(prio));
        }
        CloseHandle(sei.hProcess);
    }
    return ok != FALSE;
}

// ============================================================================
// Interactive Startup Picker & Live Progress Window (Dark Mode + Resizable)
// ============================================================================

namespace picker_ui {

enum class PickerAction : int {
    StartSelected = 0,
    StartSelectedNow = 1,
    StartAll = 2,
    SkipAll = 3,
};

enum class DialogPhase : int {
    Picking = 0,
    Launching = 1,
    Finished = 2,
};

constexpr int kIdList = 1001;
constexpr int kIdBtnStartSelected = 1002;
constexpr int kIdBtnStartNow = 1003;
constexpr int kIdBtnStartAll = 1004;
constexpr int kIdBtnSkipAll = 1005;
constexpr int kIdBtnSelAll = 1006;
constexpr int kIdBtnSelNone = 1007;
constexpr int kIdBtnMoveUp = 1008;
constexpr int kIdBtnMoveDown = 1009;
constexpr int kIdStaticInfo = 1010;
constexpr UINT_PTR kTimerCountdown = 1;
constexpr UINT_PTR kTimerAutoClose = 2;

static constexpr COLORREF kDarkBg = RGB(32, 32, 32);
static constexpr COLORREF kDarkListBg = RGB(24, 24, 24);
static constexpr COLORREF kDarkText = RGB(240, 240, 240);

struct PickerWindow {
    const std::vector<CapturedItem>* items = nullptr;
    std::vector<ScheduledEntry>* schedule = nullptr;
    const Settings* cfg = nullptr;

    DialogPhase phase = DialogPhase::Picking;
    PickerAction action = PickerAction::StartSelected;
    int countdownSec = 0;
    int autoCloseSec = 0;
    bool countdownPaused = false;
    bool pickDone = false;
    bool closed = false;
    bool cancelRequested = false;
    bool skipCurrentWait = false;
    bool launchRestNow = false;
    bool populating = false;
    bool darkMode = false;
    int dpi = 96;

    HWND hwnd = nullptr;
    HWND hwndInfo = nullptr;
    HWND hwndList = nullptr;
    HWND hwndBtnSelAll = nullptr;
    HWND hwndBtnSelNone = nullptr;
    HWND hwndBtnUp = nullptr;
    HWND hwndBtnDown = nullptr;
    HWND hwndBtnStartSel = nullptr;
    HWND hwndBtnStartNow = nullptr;
    HWND hwndBtnStartAll = nullptr;
    HWND hwndBtnSkipAll = nullptr;
    HFONT hFont = nullptr;
    HBRUSH hDarkBrush = nullptr;

    void SetHeaderText(const std::wstring& text) {
        if (hwndInfo && IsWindow(hwndInfo)) {
            SetWindowTextW(hwndInfo, text.c_str());
            PumpPendingMessages();
        }
    }

    void SetRowStatus(size_t row, const std::wstring& status, bool ensureVisible = false) {
        if (hwndList && IsWindow(hwndList)) {
            ListView_SetItemText(hwndList, static_cast<int>(row), 3, const_cast<LPWSTR>(status.c_str()));
            if (ensureVisible) {
                ListView_EnsureVisible(hwndList, static_cast<int>(row), FALSE);
            }
            PumpPendingMessages();
        }
    }

    void EnterLaunchingPhase() {
        if (!hwnd || !IsWindow(hwnd)) return;
        phase = DialogPhase::Launching;
        KillTimer(hwnd, kTimerCountdown);

        EnableWindow(hwndBtnSelAll, FALSE);
        EnableWindow(hwndBtnSelNone, FALSE);
        EnableWindow(hwndBtnUp, FALSE);
        EnableWindow(hwndBtnDown, FALSE);

        // Repurpose right-hand buttons for live launch control
        EnableWindow(hwndBtnStartSel, FALSE);
        SetWindowTextW(hwndBtnStartSel, L"Running...");
        SetWindowTextW(hwndBtnStartNow, L"Skip Wait");
        SetWindowTextW(hwndBtnStartAll, L"Launch Rest Now");
        SetWindowTextW(hwndBtnSkipAll, L"Cancel");
        SetWindowTextW(hwnd, L"Startup Apps Scheduler - Launching");
        PumpPendingMessages();
    }

    void EnterFinishedPhase(int startedCount, int skippedCount, int cancelledCount, int autoCloseSecVal) {
        if (!hwnd || !IsWindow(hwnd)) return;
        phase = DialogPhase::Finished;
        KillTimer(hwnd, kTimerCountdown);

        wchar_t hdr[160];
        if (cancelledCount > 0) {
            swprintf_s(hdr, L"Cancelled: %d started, %d skipped, %d cancelled.", startedCount, skippedCount, cancelledCount);
        } else {
            swprintf_s(hdr, L"Finished: %d started, %d skipped.", startedCount, skippedCount);
        }
        SetWindowTextW(hwndInfo, hdr);
        SetWindowTextW(hwnd, L"Startup Apps Scheduler - Done");

        EnableWindow(hwndBtnStartSel, FALSE);
        EnableWindow(hwndBtnStartNow, FALSE);
        EnableWindow(hwndBtnStartAll, FALSE);
        EnableWindow(hwndBtnSkipAll, TRUE);

        autoCloseSec = autoCloseSecVal;
        if (autoCloseSec > 0) {
            wchar_t btnBuf[48];
            swprintf_s(btnBuf, L"Close (%ds)", autoCloseSec);
            SetWindowTextW(hwndBtnSkipAll, btnBuf);
            SetTimer(hwnd, kTimerAutoClose, 1000, nullptr);
        } else {
            SetWindowTextW(hwndBtnSkipAll, L"Close");
        }
        PumpPendingMessages();
    }

    void WaitUntilClosed() {
        if (!hwnd || !IsWindow(hwnd)) return;
        MSG msg;
        while (!closed && !IsUnloading() && IsWindow(hwnd)) {
            BOOL gm = GetMessageW(&msg, nullptr, 0, 0);
            if (gm == 0) {
                PostQuitMessage(static_cast<int>(msg.wParam));
                break;
            }
            if (gm < 0) {
                break;
            }
            if (msg.message == WM_KEYDOWN && (msg.wParam == VK_ESCAPE || msg.wParam == VK_RETURN)) {
                DestroyWindow(hwnd);
                break;
            }
            if (!IsDialogMessageW(hwnd, &msg)) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
        CloseNow();
    }

    void CloseNow() {
        HWND cur = hwnd;
        if (cur && IsWindow(cur)) {
            DestroyWindow(cur);
        }
        HWND expected = cur;
        g_activePickerHwnd.compare_exchange_strong(expected, nullptr, std::memory_order_acq_rel);
        hwnd = nullptr;
        closed = true;
    }
};

static int ScaleDpi(int px, int dpi) {
    return MulDiv(px, dpi, 96);
}

static std::wstring FormatRuleSummary(const ScheduledEntry& entry, const Settings& cfg) {
    const Rule* r = (entry.ruleIndex >= 0) ? &cfg.rules[static_cast<size_t>(entry.ruleIndex)] : nullptr;
    if (!entry.skipReason.empty()) {
        return entry.skipReason;
    }
    std::wstring parts;
    auto addPart = [&](const std::wstring& s) {
        if (!parts.empty()) parts += L", ";
        parts += s;
    };
    if (r) {
        if (r->delayBeforeMs > 0) addPart(L"pre +" + std::to_wstring(r->delayBeforeMs) + L"ms");
        if (r->delayAfterMs > 0) addPart(L"post +" + std::to_wstring(r->delayAfterMs) + L"ms");
        if (r->powerCondition == PowerCond::AcOnly) addPart(L"AC");
        else if (r->powerCondition == PowerCond::BatteryOnly) addPart(L"Batt");
        if (r->networkCondition == NetworkCond::OnlineOnly) addPart(L"Online");
        else if (r->networkCondition == NetworkCond::WaitForOnline) addPart(L"WaitNet");
        if (r->priority == PriorityOpt::BelowNormal) addPart(L"BelowNorm");
        else if (r->priority == PriorityOpt::Idle) addPart(L"Idle");
        else if (r->priority == PriorityOpt::AboveNormal) addPart(L"AboveNorm");
        if (r->windowState == WindowStateOpt::Minimized) addPart(L"Min");
        else if (r->windowState == WindowStateOpt::Hidden) addPart(L"Hidden");
    }
    if (parts.empty()) {
        if (cfg.defaultInterAppDelayMs > 0) {
            return L"gap " + std::to_wstring(cfg.defaultInterAppDelayMs) + L"ms";
        }
        return L"Native";
    }
    return parts;
}

static void UpdateStartButtonLabel(PickerWindow* st) {
    if (!st || !st->hwndBtnStartSel || st->phase != DialogPhase::Picking) return;
    if (st->countdownSec > 0 && !st->countdownPaused) {
        wchar_t buf[64];
        swprintf_s(buf, L"Start Selected (%ds)", st->countdownSec);
        SetWindowTextW(st->hwndBtnStartSel, buf);
    } else {
        SetWindowTextW(st->hwndBtnStartSel, L"Start Selected");
    }
}

static void PauseCountdown(PickerWindow* st, HWND hwnd) {
    if (st && st->phase == DialogPhase::Picking && !st->countdownPaused && st->countdownSec > 0) {
        st->countdownPaused = true;
        KillTimer(hwnd, kTimerCountdown);
        UpdateStartButtonLabel(st);
    }
}

static void SyncChecksFromList(PickerWindow* st) {
    if (!st || !st->hwndList || !st->schedule) return;
    const int count = static_cast<int>(st->schedule->size());
    for (int i = 0; i < count; ++i) {
        (*st->schedule)[static_cast<size_t>(i)].selected = (ListView_GetCheckState(st->hwndList, i) != 0);
    }
}

static void PopulateListRow(PickerWindow* st, int row) {
    const auto& entry = (*st->schedule)[static_cast<size_t>(row)];
    const auto& item = (*st->items)[entry.itemIndex];

    wchar_t numBuf[16];
    swprintf_s(numBuf, L"%u", static_cast<unsigned>(row + 1));

    ListView_SetItemText(st->hwndList, row, 0, numBuf);
    ListView_SetItemText(st->hwndList, row, 1, const_cast<LPWSTR>(item.name.c_str()));
    ListView_SetItemText(st->hwndList, row, 2, const_cast<LPWSTR>(SourceKindToString(item.kind)));
    std::wstring summary = FormatRuleSummary(entry, *st->cfg);
    ListView_SetItemText(st->hwndList, row, 3, const_cast<LPWSTR>(summary.c_str()));
    ListView_SetItemText(st->hwndList, row, 4, const_cast<LPWSTR>(item.target.c_str()));
    ListView_SetCheckState(st->hwndList, row, entry.selected ? TRUE : FALSE);
}

static void MoveSelectedRow(PickerWindow* st, HWND hwnd, int delta) {
    if (!st || st->phase != DialogPhase::Picking || !st->hwndList || !st->schedule) return;
    int sel = ListView_GetNextItem(st->hwndList, -1, LVNI_SELECTED);
    if (sel < 0) return;
    int target = sel + delta;
    if (target < 0 || target >= static_cast<int>(st->schedule->size())) return;

    PauseCountdown(st, hwnd);
    SyncChecksFromList(st);

    std::swap((*st->schedule)[static_cast<size_t>(sel)], (*st->schedule)[static_cast<size_t>(target)]);

    st->populating = true;
    PopulateListRow(st, sel);
    PopulateListRow(st, target);
    ListView_SetItemState(st->hwndList, sel, 0, LVIS_SELECTED | LVIS_FOCUSED);
    ListView_SetItemState(st->hwndList, target, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    ListView_EnsureVisible(st->hwndList, target, FALSE);
    st->populating = false;
}

static void SetAllChecks(PickerWindow* st, BOOL checked) {
    if (!st || st->phase != DialogPhase::Picking || !st->hwndList || !st->schedule) return;
    st->populating = true;
    const int count = static_cast<int>(st->schedule->size());
    for (int i = 0; i < count; ++i) {
        ListView_SetCheckState(st->hwndList, i, checked);
    }
    st->populating = false;
}

static void LayoutControls(PickerWindow* st, HWND hwnd) {
    if (!st || !st->hwndList) return;
    RECT rc{};
    GetClientRect(hwnd, &rc);
    const int W = rc.right - rc.left;
    const int H = rc.bottom - rc.top;
    const int dpi = st->dpi;
    const int pad = ScaleDpi(12, dpi);
    const int topH = ScaleDpi(20, dpi);
    const int btnH = ScaleDpi(28, dpi);
    const int gap = ScaleDpi(6, dpi);
    const int listY = pad + topH + ScaleDpi(6, dpi);
    const int listH = std::max(ScaleDpi(120, dpi), H - listY - pad - btnH - ScaleDpi(10, dpi));
    const int btnY = H - pad - btnH;

    MoveWindow(st->hwndInfo, pad, pad, W - pad * 2, topH, TRUE);
    MoveWindow(st->hwndList, pad, listY, W - pad * 2, listH, TRUE);

    int fixedCols = 0;
    for (int c = 0; c < 4; ++c) {
        fixedCols += ListView_GetColumnWidth(st->hwndList, c);
    }
    int listClientW = W - pad * 2 - GetSystemMetrics(SM_CXVSCROLL) - ScaleDpi(6, dpi);
    int lastColW = std::max(ScaleDpi(180, dpi), listClientW - fixedCols);
    ListView_SetColumnWidth(st->hwndList, 4, lastColW);

    int lx = pad;
    const int wSel = ScaleDpi(54, dpi);
    const int wMove = ScaleDpi(60, dpi);
    MoveWindow(st->hwndBtnSelAll, lx, btnY, wSel, btnH, TRUE); lx += wSel + gap;
    MoveWindow(st->hwndBtnSelNone, lx, btnY, wSel, btnH, TRUE); lx += wSel + gap + ScaleDpi(4, dpi);
    MoveWindow(st->hwndBtnUp, lx, btnY, wMove, btnH, TRUE); lx += wMove + gap;
    MoveWindow(st->hwndBtnDown, lx, btnY, wMove, btnH, TRUE);

    const int wSkip = ScaleDpi(80, dpi);
    const int wAll = ScaleDpi(112, dpi);
    const int wNow = ScaleDpi(126, dpi);
    const int wStart = ScaleDpi(136, dpi);

    int rx = W - pad;
    rx -= wSkip; MoveWindow(st->hwndBtnSkipAll, rx, btnY, wSkip, btnH, TRUE);
    rx -= gap + wAll; MoveWindow(st->hwndBtnStartAll, rx, btnY, wAll, btnH, TRUE);
    rx -= gap + wNow; MoveWindow(st->hwndBtnStartNow, rx, btnY, wNow, btnH, TRUE);
    rx -= gap + wStart; MoveWindow(st->hwndBtnStartSel, rx, btnY, wStart, btnH, TRUE);
}

static void ApplyDarkThemeToControl(HWND hCtrl, bool dark) {
    if (dark && g_pfnSetWindowTheme) {
        g_pfnSetWindowTheme(hCtrl, L"DarkMode_Explorer", nullptr);
    }
}

static LRESULT CALLBACK PickerWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    auto* st = reinterpret_cast<PickerWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
        case WM_CREATE: {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
            st = static_cast<PickerWindow*>(cs->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(st));

            HDC hdc = GetDC(hwnd);
            st->dpi = hdc ? GetDeviceCaps(hdc, LOGPIXELSX) : 96;
            if (hdc) ReleaseDC(hwnd, hdc);

            if (st->darkMode) {
                st->hDarkBrush = CreateSolidBrush(kDarkBg);
                if (g_pfnDwmSetWindowAttribute) {
                    BOOL useDark = TRUE;
                    if (FAILED(g_pfnDwmSetWindowAttribute(hwnd, 20, &useDark, sizeof(useDark)))) {
                        g_pfnDwmSetWindowAttribute(hwnd, 19, &useDark, sizeof(useDark));
                    }
                }
            }

            NONCLIENTMETRICSW ncm{};
            ncm.cbSize = sizeof(ncm);
            if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0)) {
                st->hFont = CreateFontIndirectW(&ncm.lfMessageFont);
            }
            if (!st->hFont) {
                st->hFont = static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
            }

            st->hwndInfo = CreateWindowExW(
                0, L"STATIC",
                L"Choose and reorder startup apps (Alt+Up / Alt+Down to move):",
                WS_CHILD | WS_VISIBLE,
                0, 0, 100, 20,
                hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kIdStaticInfo)), nullptr, nullptr);
            SendMessageW(st->hwndInfo, WM_SETFONT, reinterpret_cast<WPARAM>(st->hFont), TRUE);

            st->hwndList = CreateWindowExW(
                WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
                0, 0, 100, 100,
                hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kIdList)), nullptr, nullptr);
            SendMessageW(st->hwndList, WM_SETFONT, reinterpret_cast<WPARAM>(st->hFont), TRUE);
            ListView_SetExtendedListViewStyle(
                st->hwndList,
                LVS_EX_CHECKBOXES | LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);

            if (st->darkMode) {
                ApplyDarkThemeToControl(st->hwndList, true);
                ListView_SetBkColor(st->hwndList, kDarkListBg);
                ListView_SetTextBkColor(st->hwndList, kDarkListBg);
                ListView_SetTextColor(st->hwndList, kDarkText);
                HWND hHeader = ListView_GetHeader(st->hwndList);
                if (hHeader) ApplyDarkThemeToControl(hHeader, true);
            }

            auto addCol = [&](int idx, const wchar_t* title, int widthPx) {
                LVCOLUMNW col{};
                col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
                col.pszText = const_cast<LPWSTR>(title);
                col.cx = ScaleDpi(widthPx, st->dpi);
                col.iSubItem = idx;
                ListView_InsertColumn(st->hwndList, idx, &col);
            };
            addCol(0, L"#", 46);
            addCol(1, L"App Name", 185);
            addCol(2, L"Source", 74);
            addCol(3, L"Status / Rule", 145);
            addCol(4, L"Command / Target", 260);

            st->populating = true;
            for (size_t i = 0; i < st->schedule->size(); ++i) {
                LVITEMW lvi{};
                lvi.mask = LVIF_TEXT;
                lvi.iItem = static_cast<int>(i);
                lvi.pszText = const_cast<LPWSTR>(L"");
                ListView_InsertItem(st->hwndList, &lvi);
                PopulateListRow(st, static_cast<int>(i));
            }
            st->populating = false;

            auto makeBtn = [&](int id, const wchar_t* text, DWORD extraStyle = 0) {
                HWND hb = CreateWindowExW(
                    0, L"BUTTON", text,
                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON | extraStyle,
                    0, 0, 60, 28,
                    hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), nullptr, nullptr);
                SendMessageW(hb, WM_SETFONT, reinterpret_cast<WPARAM>(st->hFont), TRUE);
                ApplyDarkThemeToControl(hb, st->darkMode);
                return hb;
            };

            st->hwndBtnSelAll = makeBtn(kIdBtnSelAll, L"All");
            st->hwndBtnSelNone = makeBtn(kIdBtnSelNone, L"None");
            st->hwndBtnUp = makeBtn(kIdBtnMoveUp, L"\u25B2 Up");
            st->hwndBtnDown = makeBtn(kIdBtnMoveDown, L"\u25BC Down");
            st->hwndBtnStartSel = makeBtn(kIdBtnStartSelected, L"Start Selected", BS_DEFPUSHBUTTON);
            st->hwndBtnStartNow = makeBtn(kIdBtnStartNow, L"Start Selected Now");
            st->hwndBtnStartAll = makeBtn(kIdBtnStartAll, L"Start All");
            st->hwndBtnSkipAll = makeBtn(kIdBtnSkipAll, L"Skip All");

            LayoutControls(st, hwnd);
            UpdateStartButtonLabel(st);
            if (st->countdownSec > 0) {
                SetTimer(hwnd, kTimerCountdown, 1000, nullptr);
            }
            return 0;
        }
        case WM_GETMINMAXINFO: {
            if (st) {
                auto* mmi = reinterpret_cast<MINMAXINFO*>(lParam);
                mmi->ptMinTrackSize.x = ScaleDpi(780, st->dpi);
                mmi->ptMinTrackSize.y = ScaleDpi(320, st->dpi);
            }
            return 0;
        }
        case WM_SIZE: {
            if (st) LayoutControls(st, hwnd);
            return 0;
        }
        case WM_DPICHANGED: {
            if (st) {
                const int newDpi = HIWORD(wParam) ? static_cast<int>(HIWORD(wParam)) : 96;
                st->dpi = newDpi;
                HFONT newFont = nullptr;
                NONCLIENTMETRICSW ncm{};
                ncm.cbSize = sizeof(ncm);
                using SystemParametersInfoForDpi_t = BOOL(WINAPI*)(UINT, UINT, PVOID, UINT, UINT);
                HMODULE user32 = GetModuleHandleW(L"user32.dll");
                auto pSpiForDpi = user32 ? reinterpret_cast<SystemParametersInfoForDpi_t>(
                    GetProcAddress(user32, "SystemParametersInfoForDpi")) : nullptr;
                if ((pSpiForDpi && pSpiForDpi(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0, static_cast<UINT>(newDpi))) ||
                    SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0)) {
                    newFont = CreateFontIndirectW(&ncm.lfMessageFont);
                }
                if (newFont) {
                    HFONT oldFont = st->hFont;
                    st->hFont = newFont;
                    HWND controls[] = {
                        st->hwndInfo, st->hwndList, st->hwndBtnSelAll, st->hwndBtnSelNone,
                        st->hwndBtnUp, st->hwndBtnDown, st->hwndBtnStartSel,
                        st->hwndBtnStartNow, st->hwndBtnStartAll, st->hwndBtnSkipAll,
                    };
                    for (HWND ctrl : controls) {
                        if (ctrl) SendMessageW(ctrl, WM_SETFONT, reinterpret_cast<WPARAM>(newFont), TRUE);
                    }
                    if (oldFont && oldFont != GetStockObject(DEFAULT_GUI_FONT)) {
                        DeleteObject(oldFont);
                    }
                }
                const auto* suggested = reinterpret_cast<const RECT*>(lParam);
                if (suggested) {
                    SetWindowPos(hwnd, nullptr,
                                 suggested->left, suggested->top,
                                 suggested->right - suggested->left,
                                 suggested->bottom - suggested->top,
                                 SWP_NOZORDER | SWP_NOACTIVATE);
                }
                LayoutControls(st, hwnd);
            }
            return 0;
        }
        case WM_ERASEBKGND: {
            if (st && st->darkMode && st->hDarkBrush) {
                RECT rc{};
                GetClientRect(hwnd, &rc);
                FillRect(reinterpret_cast<HDC>(wParam), &rc, st->hDarkBrush);
                return 1;
            }
            break;
        }
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN: {
            if (st && st->darkMode && st->hDarkBrush) {
                HDC hdc = reinterpret_cast<HDC>(wParam);
                SetTextColor(hdc, kDarkText);
                SetBkColor(hdc, kDarkBg);
                return reinterpret_cast<LRESULT>(st->hDarkBrush);
            }
            break;
        }
        case WM_TIMER: {
            if (!st) return 0;
            if (wParam == kTimerCountdown && st->phase == DialogPhase::Picking) {
                if (IsUnloading()) {
                    st->action = PickerAction::SkipAll;
                    st->pickDone = true;
                    return 0;
                }
                if (!st->countdownPaused && st->countdownSec > 0) {
                    --st->countdownSec;
                    UpdateStartButtonLabel(st);
                    if (st->countdownSec <= 0) {
                        KillTimer(hwnd, kTimerCountdown);
                        SyncChecksFromList(st);
                        st->action = PickerAction::StartSelected;
                        st->pickDone = true;
                    }
                }
            } else if (wParam == kTimerAutoClose && st->phase == DialogPhase::Finished) {
                if (st->autoCloseSec > 0) {
                    --st->autoCloseSec;
                    if (st->autoCloseSec <= 0) {
                        KillTimer(hwnd, kTimerAutoClose);
                        DestroyWindow(hwnd);
                    } else {
                        wchar_t btnBuf[48];
                        swprintf_s(btnBuf, L"Close (%ds)", st->autoCloseSec);
                        SetWindowTextW(st->hwndBtnSkipAll, btnBuf);
                    }
                }
            }
            return 0;
        }
        case WM_NOTIFY: {
            auto* nm = reinterpret_cast<NMHDR*>(lParam);
            if (st && !st->populating && nm && nm->idFrom == kIdList) {
                if (st->phase == DialogPhase::Picking) {
                    if (nm->code == NM_CLICK || nm->code == LVN_ITEMCHANGED) {
                        PauseCountdown(st, hwnd);
                    }
                } else if (st->phase == DialogPhase::Finished && nm->code == NM_CLICK) {
                    // Clicking the list after finish pauses auto-close so user can inspect statuses
                    if (st->autoCloseSec > 0) {
                        st->autoCloseSec = 0;
                        KillTimer(hwnd, kTimerAutoClose);
                        SetWindowTextW(st->hwndBtnSkipAll, L"Close");
                    }
                }
            }
            return 0;
        }
        case WM_COMMAND: {
            if (!st) break;
            const int id = LOWORD(wParam);
            if (st->phase == DialogPhase::Picking) {
                switch (id) {
                    case kIdBtnSelAll:
                        PauseCountdown(st, hwnd);
                        SetAllChecks(st, TRUE);
                        return 0;
                    case kIdBtnSelNone:
                        PauseCountdown(st, hwnd);
                        SetAllChecks(st, FALSE);
                        return 0;
                    case kIdBtnMoveUp:
                        MoveSelectedRow(st, hwnd, -1);
                        return 0;
                    case kIdBtnMoveDown:
                        MoveSelectedRow(st, hwnd, +1);
                        return 0;
                    case kIdBtnStartSelected:
                        SyncChecksFromList(st);
                        st->action = PickerAction::StartSelected;
                        st->pickDone = true;
                        return 0;
                    case kIdBtnStartNow:
                        SyncChecksFromList(st);
                        st->action = PickerAction::StartSelectedNow;
                        st->pickDone = true;
                        return 0;
                    case kIdBtnStartAll:
                        SetAllChecks(st, TRUE);
                        SyncChecksFromList(st);
                        st->action = PickerAction::StartAll;
                        st->pickDone = true;
                        return 0;
                    case kIdBtnSkipAll:
                        st->action = PickerAction::SkipAll;
                        st->pickDone = true;
                        return 0;
                    default:
                        break;
                }
            } else if (st->phase == DialogPhase::Launching) {
                switch (id) {
                    case kIdBtnStartNow: // "Skip Wait"
                        st->skipCurrentWait = true;
                        return 0;
                    case kIdBtnStartAll: // "Launch Rest Now"
                        st->launchRestNow = true;
                        st->skipCurrentWait = true;
                        return 0;
                    case kIdBtnSkipAll:  // "Cancel"
                        st->cancelRequested = true;
                        return 0;
                    default:
                        break;
                }
            } else if (st->phase == DialogPhase::Finished) {
                if (id == kIdBtnSkipAll) {
                    DestroyWindow(hwnd);
                    return 0;
                }
            }
            break;
        }
        case WM_CLOSE: {
            if (IsUnloading()) {
                if (st) {
                    st->cancelRequested = true;
                    st->action = PickerAction::SkipAll;
                    st->pickDone = true;
                }
                DestroyWindow(hwnd);
                return 0;
            }
            if (st) {
                if (st->phase == DialogPhase::Picking) {
                    SyncChecksFromList(st);
                    st->action = PickerAction::StartSelected;
                    st->pickDone = true;
                    return 0;
                }
                if (st->phase == DialogPhase::Launching) {
                    st->cancelRequested = true;
                    return 0;
                }
            }
            DestroyWindow(hwnd);
            return 0;
        }
        case WM_DESTROY: {
            KillTimer(hwnd, kTimerCountdown);
            KillTimer(hwnd, kTimerAutoClose);
            HWND expected = hwnd;
            g_activePickerHwnd.compare_exchange_strong(expected, nullptr, std::memory_order_acq_rel);
            if (st) {
                st->closed = true;
                st->hwnd = nullptr;
                if (st->hFont && st->hFont != GetStockObject(DEFAULT_GUI_FONT)) {
                    DeleteObject(st->hFont);
                    st->hFont = nullptr;
                }
                if (st->hDarkBrush) {
                    DeleteObject(st->hDarkBrush);
                    st->hDarkBrush = nullptr;
                }
            }
            return 0;
        }
        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static bool OpenAndRunPickerPhase(
    PickerWindow& pw,
    const std::vector<CapturedItem>& items,
    std::vector<ScheduledEntry>& schedule,
    const Settings& cfg) {
    INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&icc);

    HMODULE mod = nullptr;
    GetModuleHandleExW(
        GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
            GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(&PickerWndProc), &mod);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = PickerWndProc;
    wc.hInstance = mod ? mod : GetModuleHandleW(nullptr);
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    wc.lpszClassName = kPickerClassName;
    if (RegisterClassExW(&wc) != 0 || GetLastError() == ERROR_CLASS_ALREADY_EXISTS) {
        g_pickerClassRegistered.store(true, std::memory_order_release);
    }

    HDC hdc = GetDC(nullptr);
    const int dpi = hdc ? GetDeviceCaps(hdc, LOGPIXELSX) : 96;
    if (hdc) ReleaseDC(nullptr, hdc);

    const int winW = ScaleDpi(840, dpi);
    const int winH = ScaleDpi(480, dpi);
    const int scrW = GetSystemMetrics(SM_CXSCREEN);
    const int scrH = GetSystemMetrics(SM_CYSCREEN);
    const int x = std::max(0, (scrW - winW) / 2);
    const int y = std::max(0, (scrH - winH) / 2);

    pw.items = &items;
    pw.schedule = &schedule;
    pw.cfg = &cfg;
    pw.countdownSec = cfg.popupTimeoutSec;
    pw.darkMode = IsSystemDarkModeEnabled();
    pw.phase = DialogPhase::Picking;

    pw.hwnd = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_APPWINDOW,
        kPickerClassName,
        L"Startup Apps Scheduler",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | WS_MAXIMIZEBOX,
        x, y, winW, winH,
        nullptr, nullptr, wc.hInstance, &pw);
    if (!pw.hwnd) {
        return false;
    }

    g_activePickerHwnd.store(pw.hwnd, std::memory_order_release);

    ShowWindow(pw.hwnd, SW_SHOWNORMAL);
    UpdateWindow(pw.hwnd);
    SetForegroundWindow(pw.hwnd);

    MSG msg;
    while (!pw.pickDone && !pw.closed && !IsUnloading()) {
        BOOL gm = GetMessageW(&msg, nullptr, 0, 0);
        if (gm == 0) {
            PostQuitMessage(static_cast<int>(msg.wParam));
            break;
        }
        if (gm < 0) {
            break;
        }
        if (msg.message == WM_SYSKEYDOWN && (GetKeyState(VK_MENU) & 0x8000)) {
            if (msg.wParam == VK_UP) {
                MoveSelectedRow(&pw, pw.hwnd, -1);
                continue;
            }
            if (msg.wParam == VK_DOWN) {
                MoveSelectedRow(&pw, pw.hwnd, +1);
                continue;
            }
        }
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE) {
            PostMessageW(pw.hwnd, WM_COMMAND, kIdBtnSkipAll, 0);
            continue;
        }
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN) {
            HWND focused = GetFocus();
            bool focusedIsButton = false;
            if (focused) {
                wchar_t cls[32] = {};
                if (GetClassNameW(focused, cls, ARRAYSIZE(cls)) > 0 &&
                    _wcsicmp(cls, L"Button") == 0) {
                    focusedIsButton = true;
                }
            }
            if (!focusedIsButton) {
                PostMessageW(pw.hwnd, WM_COMMAND, kIdBtnStartSelected, 0);
                continue;
            }
        }
        if (!IsDialogMessageW(pw.hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    if (IsUnloading()) {
        pw.action = PickerAction::SkipAll;
        pw.CloseNow();
    }

    return true;
}

} // namespace picker_ui

// ============================================================================
// Replay Engine (Ordering + Conditions + Popup/Live Progress + Delays)
// ============================================================================

static int FindMatchingRuleIndex(const Settings& cfg, const CapturedItem& item) {
    for (size_t i = 0; i < cfg.rules.size(); ++i) {
        const Rule& r = cfg.rules[i];
        if (r.source != SourceKind::Any && r.source != item.kind) {
            continue;
        }
        if (MatchesPattern(r.match, item.name) || MatchesPattern(r.match, item.target)) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

static void CleanupCapturedState() {
    if (g_capturedSiteOwner) {
        IUnknown_SetSite(g_capturedSiteOwner, nullptr);
        g_capturedSiteOwner->Release();
        g_capturedSiteOwner = nullptr;
    }
    if (g_capturedAppBoxSite) {
        g_capturedAppBoxSite->Release();
        g_capturedAppBoxSite = nullptr;
    }
    g_capturedItems.clear();
}

static void ReplayCapturedItems() {
    if (g_capturedItems.empty() || IsUnloading()) {
        CleanupCapturedState();
        return;
    }

    const Settings& cfg = g_activeRunSettings;
    const bool shiftHeld = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
    const bool onAc = IsOnAcPower();
    const bool online = HasNetworkRoute();

    std::vector<ScheduledEntry> schedule;
    schedule.reserve(g_capturedItems.size());
    for (size_t i = 0; i < g_capturedItems.size(); ++i) {
        int rIdx = FindMatchingRuleIndex(cfg, g_capturedItems[i]);
        ScheduledEntry e;
        e.itemIndex = i;
        e.ruleIndex = rIdx;
        e.selected = true;
        if (rIdx >= 0) {
            const Rule& r = cfg.rules[static_cast<size_t>(rIdx)];
            if (r.skip) {
                e.selected = false;
                e.skipReason = L"Skip (rule)";
            } else if (r.powerCondition == PowerCond::AcOnly && !onAc) {
                e.selected = false;
                e.skipReason = L"Skip (battery)";
            } else if (r.powerCondition == PowerCond::BatteryOnly && onAc) {
                e.selected = false;
                e.skipReason = L"Skip (AC)";
            } else if (r.networkCondition == NetworkCond::OnlineOnly && !online) {
                e.selected = false;
                e.skipReason = L"Skip (offline)";
            }
        }
        schedule.push_back(std::move(e));
    }

    std::stable_sort(schedule.begin(), schedule.end(), [&](const ScheduledEntry& a, const ScheduledEntry& b) {
        const bool aMatched = (a.ruleIndex >= 0);
        const bool bMatched = (b.ruleIndex >= 0);
        if (aMatched && bMatched) {
            if (a.ruleIndex != b.ruleIndex) return a.ruleIndex < b.ruleIndex;
            return g_capturedItems[a.itemIndex].nativeOrder < g_capturedItems[b.itemIndex].nativeOrder;
        }
        if (aMatched != bMatched) {
            return cfg.unmatchedBefore ? !aMatched : aMatched;
        }
        return g_capturedItems[a.itemIndex].nativeOrder < g_capturedItems[b.itemIndex].nativeOrder;
    });

    bool noDelaysOverride = false;
    bool showPopup = (cfg.popupMode == PopupMode::Always) ||
                     (cfg.popupMode == PopupMode::Shift && shiftHeld);

    if (!showPopup && shiftHeld) {
        if (cfg.shiftKeyAction == ShiftAction::Popup) {
            showPopup = true;
        } else if (cfg.shiftKeyAction == ShiftAction::SkipAll) {
            if (cfg.logCapturedApps) {
                ModLog(L"Shift held at startup -> skipping all %u startup app(s)", static_cast<unsigned>(schedule.size()));
            }
            CleanupCapturedState();
            return;
        } else if (cfg.shiftKeyAction == ShiftAction::NoDelay) {
            noDelaysOverride = true;
        }
    }

    picker_ui::PickerWindow pw;
    bool liveUi = false;

    if (showPopup && picker_ui::OpenAndRunPickerPhase(pw, g_capturedItems, schedule, cfg)) {
        if (IsUnloading() || pw.action == picker_ui::PickerAction::SkipAll) {
            pw.CloseNow();
            if (cfg.logCapturedApps) {
                ModLog(L"User chose Skip All in startup picker");
            }
            CleanupCapturedState();
            return;
        }
        if (pw.action == picker_ui::PickerAction::StartAll) {
            for (auto& e : schedule) e.selected = true;
        } else if (pw.action == picker_ui::PickerAction::StartSelectedNow) {
            noDelaysOverride = true;
        }

        if (cfg.keepPopupOpenDuringLaunch && !pw.closed) {
            liveUi = true;
            pw.EnterLaunchingPhase();
            for (size_t i = 0; i < schedule.size(); ++i) {
                pw.SetRowStatus(i, schedule[i].selected ? L"Queued" : L"Skipped");
            }
        } else {
            pw.CloseNow();
        }
    }

    if (cfg.logCapturedApps) {
        ModLog(L"Replaying %u startup app(s) (initialDelayMs=%d, interAppDelayMs=%d, skipNativeIdleWait=%d, noDelays=%d)",
               static_cast<unsigned>(schedule.size()),
               cfg.initialDelayMs,
               cfg.defaultInterAppDelayMs,
               cfg.skipNativeIdleWait ? 1 : 0,
               noDelaysOverride ? 1 : 0);
    }

    if (g_capturedSiteOwner && g_capturedAppBoxSite) {
        IUnknown_SetSite(g_capturedSiteOwner, g_capturedAppBoxSite);
    }

    const bool* pCancel = liveUi ? &pw.cancelRequested : nullptr;
    bool* pSkipWait = liveUi ? &pw.skipCurrentWait : nullptr;

    if (!noDelaysOverride && cfg.initialDelayMs > 0) {
        if (cfg.logCapturedApps) {
            ModLog(L"Waiting initial delay: %d ms", cfg.initialDelayMs);
        }
        if (liveUi) {
            pw.SetHeaderText(L"Waiting initial delay (" + std::to_wstring(cfg.initialDelayMs) + L" ms)...");
        }
        PumpSleepMs(cfg.initialDelayMs, pCancel, pSkipWait);
    }

    g_isReplaying = true;
    bool launchedAny = false;
    int startedCount = 0;
    int skippedCount = 0;
    int cancelledCount = 0;

    for (size_t pos = 0; pos < schedule.size(); ++pos) {
        if (liveUi && pw.launchRestNow) {
            noDelaysOverride = true;
        }
        if (IsUnloading() || (liveUi && pw.cancelRequested)) {
            if (schedule[pos].selected) {
                ++cancelledCount;
                if (liveUi) pw.SetRowStatus(pos, L"Cancelled");
            } else {
                ++skippedCount;
            }
            continue;
        }

        const auto& entry = schedule[pos];
        CapturedItem& item = g_capturedItems[entry.itemIndex];
        const Rule* rule = (entry.ruleIndex >= 0) ? &cfg.rules[static_cast<size_t>(entry.ruleIndex)] : nullptr;

        if (!entry.selected) {
            ++skippedCount;
            if (cfg.logCapturedApps) {
                ModLog(L"[%u/%u] Skipping (%s): name=\"%s\" (%s)",
                       static_cast<unsigned>(pos + 1), static_cast<unsigned>(schedule.size()),
                       SourceKindToString(item.kind),
                       item.name.c_str(),
                       entry.skipReason.empty() ? L"unchecked" : entry.skipReason.c_str());
            }
            continue;
        }

        if (!noDelaysOverride && rule && rule->networkCondition == NetworkCond::WaitForOnline) {
            if (!HasNetworkRoute()) {
                if (cfg.logCapturedApps) {
                    ModLog(L"[%u/%u] Waiting up to %ds for network before \"%s\"",
                           static_cast<unsigned>(pos + 1), static_cast<unsigned>(schedule.size()), cfg.networkWaitTimeoutSec, item.name.c_str());
                }
                if (liveUi) {
                    pw.SetHeaderText(L"Waiting for network before " + item.name + L"...");
                    pw.SetRowStatus(pos, L"Waiting (network)...", true);
                }
                WaitForNetworkOnline(cfg.networkWaitTimeoutSec, pCancel, pSkipWait);
                if (liveUi && pw.launchRestNow) noDelaysOverride = true;
                if (IsUnloading() || (liveUi && pw.cancelRequested)) {
                    ++cancelledCount;
                    if (liveUi) pw.SetRowStatus(pos, L"Cancelled");
                    continue;
                }
            }
        }

        if (!noDelaysOverride && launchedAny && cfg.defaultInterAppDelayMs > 0) {
            if (liveUi) {
                pw.SetHeaderText(L"Waiting " + std::to_wstring(cfg.defaultInterAppDelayMs) + L" ms before " + item.name + L"...");
                pw.SetRowStatus(pos, L"Waiting (" + std::to_wstring(cfg.defaultInterAppDelayMs) + L"ms)...", true);
            }
            PumpSleepMs(cfg.defaultInterAppDelayMs, pCancel, pSkipWait);
            if (liveUi && pw.launchRestNow) noDelaysOverride = true;
            if (IsUnloading() || (liveUi && pw.cancelRequested)) {
                ++cancelledCount;
                if (liveUi) pw.SetRowStatus(pos, L"Cancelled");
                continue;
            }
        }

        if (!noDelaysOverride && rule && rule->delayBeforeMs > 0) {
            if (cfg.logCapturedApps) {
                ModLog(L"[%u/%u] Waiting %d ms before \"%s\"",
                       static_cast<unsigned>(pos + 1), static_cast<unsigned>(schedule.size()), rule->delayBeforeMs, item.name.c_str());
            }
            if (liveUi) {
                pw.SetHeaderText(L"Waiting " + std::to_wstring(rule->delayBeforeMs) + L" ms before " + item.name + L"...");
                pw.SetRowStatus(pos, L"Waiting (" + std::to_wstring(rule->delayBeforeMs) + L"ms)...", true);
            }
            PumpSleepMs(rule->delayBeforeMs, pCancel, pSkipWait);
            if (liveUi && pw.launchRestNow) noDelaysOverride = true;
            if (IsUnloading() || (liveUi && pw.cancelRequested)) {
                ++cancelledCount;
                if (liveUi) pw.SetRowStatus(pos, L"Cancelled");
                continue;
            }
        }

        if (cfg.logCapturedApps) {
            ModLog(L"[%u/%u] Launching (%s): name=\"%s\" target=\"%s\" (rule=%d)",
                   static_cast<unsigned>(pos + 1), static_cast<unsigned>(schedule.size()),
                   SourceKindToString(item.kind),
                   item.name.c_str(), item.target.c_str(),
                   entry.ruleIndex);
        }

        if (liveUi) {
            pw.SetHeaderText(
                L"Starting (" + std::to_wstring(pos + 1) + L"/" + std::to_wstring(schedule.size()) + L"): " + item.name);
            pw.SetRowStatus(pos, L"Launching...", true);
        }

        const bool bypassIdle = cfg.skipNativeIdleWait || noDelaysOverride;
        const bool hasCustomLaunch = rule && (rule->priority != PriorityOpt::Normal ||
                                              rule->windowState != WindowStateOpt::Default);

        switch (item.kind) {
            case SourceKind::Registry:
            case SourceKind::Registry32: {
                if (hasCustomLaunch && LaunchRegWithOverrides(item.regCmdLine, rule->priority, rule->windowState)) {
                    break;
                }
                IUnknown* siteToUse = item.regSite;
                CNoWaitSiteProxy* proxy = nullptr;
                if (bypassIdle && siteToUse) {
                    proxy = new CNoWaitSiteProxy(siteToUse);
                    siteToUse = proxy;
                }
                ExecuteRegAppEnumProc_Original(
                    item.regSubKey.c_str(),
                    item.regValueName.c_str(),
                    item.regCmdLine.c_str(),
                    item.regFlags,
                    siteToUse,
                    nullptr);
                if (proxy) proxy->Release();
                break;
            }
            case SourceKind::Folder: {
                if (hasCustomLaunch && LaunchFolderWithOverrides(item.folderPsf, item.folderPidl, rule->priority, rule->windowState)) {
                    break;
                }
                if (item.folderPsp) {
                    IStartupTracker* pTracker = nullptr;
                    if (SUCCEEDED(IUnknown_QueryService(
                            item.folderPsp,
                            kIID_IStartupTracker,
                            kIID_IStartupTracker,
                            reinterpret_cast<void**>(&pTracker))) &&
                        pTracker) {
                        HKEY hRoot = (item.folderCsidl == CSIDL_COMMON_STARTUP)
                                         ? HKEY_LOCAL_MACHINE
                                         : HKEY_CURRENT_USER;
                        pTracker->lpVtbl->SetStartupDB(pTracker, hRoot, L"StartupFolder");
                        pTracker->lpVtbl->Release(pTracker);
                    }
                }

                IServiceProvider* spToUse = item.folderPsp;
                CNoWaitSiteProxy* proxy = nullptr;
                if (bypassIdle && spToUse) {
                    proxy = new CNoWaitSiteProxy(spToUse);
                    spToUse = proxy;
                }
                BOOL fContinue = TRUE;
                ExecStartupEnumProc_Original(
                    item.folderPsf,
                    item.folderPidl,
                    spToUse,
                    item.folderCsidl,
                    &fContinue);
                if (proxy) proxy->Release();
                break;
            }
            case SourceKind::Packaged: {
                if (ProcessPackagedStartupTask_Original) {
                    IUnknown* siteToUse = item.pkgSite;
                    CNoWaitSiteProxy* proxy = nullptr;
                    if (bypassIdle && siteToUse) {
                        proxy = new CNoWaitSiteProxy(siteToUse);
                        siteToUse = proxy;
                    }
                    ProcessPackagedStartupTask_Original(siteToUse, item.pkgTask);
                    if (proxy) proxy->Release();
                }
                break;
            }
            default:
                break;
        }

        launchedAny = true;
        ++startedCount;
        if (liveUi) {
            pw.SetRowStatus(pos, L"Started \u2713");
        }

        if (!noDelaysOverride && rule && rule->delayAfterMs > 0) {
            if (cfg.logCapturedApps) {
                ModLog(L"[%u/%u] Waiting %d ms after \"%s\"",
                       static_cast<unsigned>(pos + 1), static_cast<unsigned>(schedule.size()), rule->delayAfterMs, item.name.c_str());
            }
            if (liveUi) {
                pw.SetHeaderText(L"Waiting " + std::to_wstring(rule->delayAfterMs) + L" ms after " + item.name + L"...");
            }
            PumpSleepMs(rule->delayAfterMs, pCancel, pSkipWait);
        }
    }

    g_isReplaying = false;
    CleanupCapturedState();

    if (liveUi && !pw.closed) {
        if (IsUnloading()) {
            pw.CloseNow();
        } else {
            pw.EnterFinishedPhase(startedCount, skippedCount, cancelledCount, cfg.autoCloseWhenDoneSec);
            pw.WaitUntilClosed();
        }
    }
}

// ============================================================================
// Hooks
// ============================================================================

static LSTATUS WINAPI RegGetValueW_Hook(
    HKEY hkey,
    LPCWSTR lpSubKey,
    LPCWSTR lpValue,
    DWORD dwFlags,
    LPDWORD pdwType,
    PVOID pvData,
    LPDWORD pcbData) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    if (g_startupThreadId.load(std::memory_order_acquire) == GetCurrentThreadId() &&
        !g_isReplaying &&
        hkey == HKEY_CURRENT_USER &&
        lpSubKey && lpValue &&
        _wcsicmp(lpSubKey, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Serialize") == 0) {
        const bool overrideIdle =
            g_activeRunSettings.skipNativeIdleWait &&
            _wcsicmp(lpValue, L"WaitforIdleState") == 0;
        const bool overrideInitial =
            g_activeRunSettings.initialDelayMs >= 0 &&
            _wcsicmp(lpValue, L"StartupDelayInMSec") == 0;

        if (overrideIdle || overrideInitial) {
            if (pdwType) *pdwType = REG_DWORD;
            if (pcbData) {
                if (pvData) {
                    if (*pcbData < sizeof(DWORD)) {
                        *pcbData = sizeof(DWORD);
                        return ERROR_MORE_DATA;
                    }
                    *static_cast<DWORD*>(pvData) = 0;
                }
                *pcbData = sizeof(DWORD);
            }
            return ERROR_SUCCESS;
        }
    }
    return RegGetValueW_Original(hkey, lpSubKey, lpValue, dwFlags, pdwType, pvData, pcbData);
}

static BOOL WINAPI HasRunStuffBeenDone_Hook() {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    if (g_startupThreadId.load(std::memory_order_acquire) == GetCurrentThreadId() &&
        g_activeRunSettings.allowRunOnExplorerRestart) {
        return FALSE;
    }
    return HasRunStuffBeenDone_Original();
}

static void WINAPI ProcessRun6432_Hook() {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    if (g_startupThreadId.load(std::memory_order_acquire) == GetCurrentThreadId() &&
        !g_isReplaying &&
        g_activeRunSettings.captureWow64Run) {
        CaptureWow64RunItems();
        return;
    }
    ProcessRun6432_Original();
}

static HRESULT WINAPI ExecuteRegAppEnumProc_Hook(
    LPCWSTR pszSubKey,
    LPCWSTR pszValueName,
    LPCWSTR pszCmdLine,
    DWORD dwFlags,
    IUnknown* punkSite,
    void* pStats) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    if (g_startupThreadId.load(std::memory_order_acquire) == GetCurrentThreadId() &&
        !g_isReplaying &&
        punkSite != nullptr &&
        pszSubKey != nullptr &&
        _wcsicmp(pszSubKey, L"Software\\Microsoft\\Windows\\CurrentVersion\\RunOnce") != 0) {
        SaveAppBoxSiteIfNeeded(punkSite);

        CapturedItem item;
        item.kind = SourceKind::Registry;
        item.nativeOrder = g_capturedItems.size();
        item.regSubKey = pszSubKey;
        item.regValueName = pszValueName ? pszValueName : L"";
        item.regCmdLine = pszCmdLine ? pszCmdLine : L"";
        item.regFlags = dwFlags;
        item.regSite = punkSite;
        item.regSite->AddRef();
        item.name = item.regValueName;
        item.target = item.regCmdLine;

        if (g_activeRunSettings.logCapturedApps) {
            ModLog(L"Captured [Reg64]: name=\"%s\" cmd=\"%s\"",
                   item.name.c_str(), item.target.c_str());
        }
        g_capturedItems.push_back(std::move(item));
        return S_OK;
    }

    return ExecuteRegAppEnumProc_Original(pszSubKey, pszValueName, pszCmdLine, dwFlags, punkSite, pStats);
}

static BOOL WINAPI ExecStartupEnumProc_Hook(
    IShellFolder* psf,
    PCUITEMID_CHILD pidlChild,
    IServiceProvider* psp,
    UINT csidl,
    BOOL* pfContinue) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    if (g_startupThreadId.load(std::memory_order_acquire) == GetCurrentThreadId() &&
        !g_isReplaying &&
        psf != nullptr &&
        pidlChild != nullptr) {
        std::wstring fileName = GetShellFolderChildName(psf, pidlChild);

        bool allowed = true;
        if (psp) {
            IStartupTracker* pTracker = nullptr;
            if (SUCCEEDED(IUnknown_QueryService(
                    psp,
                    kIID_IStartupTracker,
                    kIID_IStartupTracker,
                    reinterpret_cast<void**>(&pTracker))) &&
                pTracker) {
                allowed = (pTracker->lpVtbl->IsStartupItemBlocked(pTracker, fileName.c_str()) != S_OK);
                pTracker->lpVtbl->Release(pTracker);
            }
        }

        if (!allowed) {
            return TRUE;
        }

        PITEMID_CHILD cloned = ILCloneChild(pidlChild);
        if (cloned) {
            if (psp) SaveAppBoxSiteIfNeeded(psp);

            CapturedItem item;
            item.kind = SourceKind::Folder;
            item.nativeOrder = g_capturedItems.size();
            item.folderPsf = psf;
            item.folderPsf->AddRef();
            item.folderPidl = cloned;
            item.folderPsp = psp;
            if (item.folderPsp) item.folderPsp->AddRef();
            item.folderCsidl = csidl;
            item.name = fileName;
            item.target = (csidl == CSIDL_COMMON_STARTUP)
                              ? (L"CommonStartup\\" + fileName)
                              : (L"UserStartup\\" + fileName);

            if (g_activeRunSettings.logCapturedApps) {
                ModLog(L"Captured [Folder]: name=\"%s\" path=\"%s\"",
                       item.name.c_str(), item.target.c_str());
            }
            g_capturedItems.push_back(std::move(item));
            return TRUE;
        }
    }

    return ExecStartupEnumProc_Original(psf, pidlChild, psp, csidl, pfContinue);
}

static HRESULT WINAPI ProcessPackagedStartupTask_Hook(
    IUnknown* punkSite,
    IUnknown* pTask) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    if (g_startupThreadId.load(std::memory_order_acquire) == GetCurrentThreadId() &&
        !g_isReplaying &&
        pTask != nullptr) {
        PackagedTaskInfo info = InspectPackagedTask(pTask);
        if (g_activeRunSettings.filterDisabledPackaged && !info.enabled) {
            if (g_activeRunSettings.logCapturedApps) {
                ModLog(L"Ignored disabled [Packaged]: name=\"%s\" target=\"%s\"",
                       info.displayName.c_str(), info.targetPath.c_str());
            }
            return S_OK;
        }

        SaveAppBoxSiteIfNeeded(punkSite);

        CapturedItem item;
        item.kind = SourceKind::Packaged;
        item.nativeOrder = g_capturedItems.size();
        item.pkgSite = punkSite;
        if (item.pkgSite) item.pkgSite->AddRef();
        item.pkgTask = pTask;
        item.pkgTask->AddRef();
        item.name = std::move(info.displayName);
        item.target = std::move(info.targetPath);

        if (g_activeRunSettings.logCapturedApps) {
            ModLog(L"Captured [Packaged]: name=\"%s\" target=\"%s\"",
                   item.name.c_str(), item.target.c_str());
        }
        g_capturedItems.push_back(std::move(item));
        return S_OK;
    }

    return ProcessPackagedStartupTask_Original(punkSite, pTask);
}

static DWORD WINAPI RunStartupAppsThreadProc_Hook(void* pv) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    Settings cfg = GetSettingsSnapshot();
    if (GetSystemMetrics(SM_CLEANBOOT) != 0) {
        return RunStartupAppsThreadProc_Original(pv);
    }

    DWORD expected = 0;
    const DWORD tid = GetCurrentThreadId();
    if (!g_startupThreadId.compare_exchange_strong(expected, tid, std::memory_order_acq_rel)) {
        return RunStartupAppsThreadProc_Original(pv);
    }

    struct StartupRunScope {
        ~StartupRunScope() noexcept {
            g_isReplaying = false;
            CleanupCapturedState();
            g_startupThreadId.store(0, std::memory_order_release);
        }
    } runScope;

    g_activeRunSettings = std::move(cfg);
    g_capturedItems.clear();
    g_isReplaying = false;

    if (g_activeRunSettings.allowRunOnExplorerRestart) {
        ClearVolatileSessionStartupFlags();
    }

    const DWORD ret = RunStartupAppsThreadProc_Original(pv);

    ReplayCapturedItems();
    return ret;
}

// ============================================================================
// Symbol Fallback (Used Only If Offline Structural PE Resolution Fails)
// ============================================================================

static bool IsSymbolIdentChar(wchar_t ch) {
    return (ch >= L'a' && ch <= L'z') ||
           (ch >= L'A' && ch <= L'Z') ||
           (ch >= L'0' && ch <= L'9') ||
           ch == L'_';
}

static bool SymbolMatchesCandidate(const wchar_t* fullSymbol, const wchar_t* candidate) {
    if (!fullSymbol || !candidate || !*candidate) {
        return false;
    }
    const size_t candLen = std::wcslen(candidate);
    const wchar_t* pos = fullSymbol;
    while ((pos = std::wcsstr(pos, candidate)) != nullptr) {
        const bool leftOk = (pos == fullSymbol) || !IsSymbolIdentChar(pos[-1]);
        const bool rightOk = !IsSymbolIdentChar(pos[candLen]);
        if (leftOk && rightOk) {
            return true;
        }
        ++pos;
    }
    return false;
}

static bool ResolveMissingViaSymbols(HMODULE hExplorer, pe_resolver::ResolvedAddresses& addrs) {
    struct SymTarget {
        const wchar_t* names[2];
        void** dest;
    };

    SymTarget targets[] = {
        {
            {L"RunStartupAppsThreadProc", nullptr},
            &addrs.runStartupAppsThreadProc,
        },
        {
            {L"_Startup_ExecuteRegAppEnumProc", L"ExecuteRegAppEnumProc"},
            &addrs.executeRegAppEnumProc,
        },
        {
            {L"ExecStartupEnumProc", nullptr},
            &addrs.execStartupEnumProc,
        },
        {
            {L"ProcessPackagedStartupTask", nullptr},
            &addrs.processPackagedStartupTask,
        },
        {
            {L"_ProcessRun6432", L"ProcessRun6432"},
            &addrs.processRun6432,
        },
        {
            {L"HasRunStuffBeenDone", nullptr},
            &addrs.hasRunStuffBeenDone,
        },
    };

    if (addrs.runStartupAppsThreadProc && addrs.executeRegAppEnumProc &&
        addrs.execStartupEnumProc && addrs.processPackagedStartupTask &&
        addrs.processRun6432 && addrs.hasRunStuffBeenDone) {
        return true;
    }

    ModLog(L"Offline structural resolution incomplete; falling back to symbol lookup");
    WH_FIND_SYMBOL sym{};
    HANDLE hFind = Wh_FindFirstSymbol(hExplorer, nullptr, &sym);
    if (!hFind) {
        return addrs.runStartupAppsThreadProc && addrs.executeRegAppEnumProc && addrs.execStartupEnumProc;
    }

    auto isJunkSymbol = [](PCWSTR name) -> bool {
        if (!name || !*name) return true;
        return wcsstr(name, L"[thunk]") != nullptr ||
               wcsstr(name, L"adjustor") != nullptr ||
               wcsstr(name, L"<lambda") != nullptr ||
               wcsstr(name, L"`1'::") != nullptr ||
               wcsstr(name, L"dtor$") != nullptr ||
               wcsstr(name, L"catch$") != nullptr ||
               wcsstr(name, L"??_E") != nullptr ||
               wcsstr(name, L"??_G") != nullptr;
    };

    do {
        if (!sym.symbol || isJunkSymbol(sym.symbol)) continue;
        if (sym.symbolDecorated && isJunkSymbol(sym.symbolDecorated)) continue;
        for (auto& t : targets) {
            if (*t.dest) continue;
            for (const wchar_t* candidate : t.names) {
                if (candidate && SymbolMatchesCandidate(sym.symbol, candidate)) {
                    *t.dest = sym.address;
                    break;
                }
            }
        }
    } while (Wh_FindNextSymbol(hFind, &sym));
    Wh_FindCloseSymbol(hFind);

    return addrs.runStartupAppsThreadProc && addrs.executeRegAppEnumProc && addrs.execStartupEnumProc;
}

// ============================================================================
// Windhawk Mod Lifecycle
// ============================================================================

static bool DrainActiveHooksAndPicker() {
    if (g_unloadEvent) {
        SetEvent(g_unloadEvent);
    }
    HWND pickerHwnd = g_activePickerHwnd.load(std::memory_order_acquire);
    if (pickerHwnd && IsWindow(pickerHwnd)) {
        PostMessageW(pickerHwnd, WM_CLOSE, 0, 0);
    }

    for (int i = 0; i < 300; ++i) {
        if (g_hookDrain.ActiveCalls() == 0 &&
            g_startupThreadId.load(std::memory_order_acquire) == 0 &&
            g_activePickerHwnd.load(std::memory_order_acquire) == nullptr) {
            return true;
        }
        Sleep(10);
    }
    return false;
}

// ---------------------------------------------------------------------------
// Windhawk Lifecycle
// ---------------------------------------------------------------------------

BOOL Wh_ModInit() {
    LoadFileLoggerSettings();
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModInit: file logging active");
    ModLog(L"Initializing Startup Apps Scheduler v1.3.0");
    g_hookDrain.Reset();
    LoadSettings();
    InitOptionalSystemApis();

    g_unloadEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);

    auto cleanupInit = []() {
        if (g_unloadEvent) {
            CloseHandle(g_unloadEvent);
            g_unloadEvent = nullptr;
        }
        ReleaseOptionalSystemApis();
    };

    if (!g_unloadEvent) {
        ModLog(L"Failed to create unload event (%lu)", GetLastError());
        cleanupInit();
        return FALSE;
    }

    HMODULE hExplorer = GetModuleHandleW(nullptr);
    auto addrs = pe_resolver::ResolveOffline(hExplorer);

    ModLog(L"Offline PE resolution: RunStartupApps=%p, ExecuteRegApp=%p, ExecStartup=%p, Packaged=%p, Run6432=%p, HasRunStuff=%p",
           addrs.runStartupAppsThreadProc,
           addrs.executeRegAppEnumProc,
           addrs.execStartupEnumProc,
           addrs.processPackagedStartupTask,
           addrs.processRun6432,
           addrs.hasRunStuffBeenDone);

    bool needsPackagedStartupTask = true;
    if (HMODULE ntdll = GetModuleHandleW(L"ntdll.dll")) {
        using RtlGetVersion_t = LONG(WINAPI*)(OSVERSIONINFOW*);
        auto rtlGetVersion = reinterpret_cast<RtlGetVersion_t>(
            GetProcAddress(ntdll, "RtlGetVersion"));
        OSVERSIONINFOW osvi{};
        osvi.dwOSVersionInfoSize = sizeof(osvi);
        if (rtlGetVersion && rtlGetVersion(&osvi) == 0 && osvi.dwMajorVersion < 10) {
            needsPackagedStartupTask = false;
        }
    }

    if (!addrs.runStartupAppsThreadProc || !addrs.executeRegAppEnumProc ||
        !addrs.execStartupEnumProc ||
        (needsPackagedStartupTask && !addrs.processPackagedStartupTask) ||
        !addrs.processRun6432 || !addrs.hasRunStuffBeenDone) {
        if (!ResolveMissingViaSymbols(hExplorer, addrs)) {
            ModLog(L"Failed to resolve required explorer.exe startup functions");
            cleanupInit();
            return FALSE;
        }
    }

    if (!Wh_SetFunctionHook(
            addrs.runStartupAppsThreadProc,
            reinterpret_cast<void*>(RunStartupAppsThreadProc_Hook),
            reinterpret_cast<void**>(&RunStartupAppsThreadProc_Original))) {
        ModLog(L"Failed to hook RunStartupAppsThreadProc");
        cleanupInit();
        return FALSE;
    }

    if (!Wh_SetFunctionHook(
            addrs.executeRegAppEnumProc,
            reinterpret_cast<void*>(ExecuteRegAppEnumProc_Hook),
            reinterpret_cast<void**>(&ExecuteRegAppEnumProc_Original))) {
        ModLog(L"Failed to hook ExecuteRegAppEnumProc");
        cleanupInit();
        return FALSE;
    }

    if (!Wh_SetFunctionHook(
            addrs.execStartupEnumProc,
            reinterpret_cast<void*>(ExecStartupEnumProc_Hook),
            reinterpret_cast<void**>(&ExecStartupEnumProc_Original))) {
        ModLog(L"Failed to hook ExecStartupEnumProc");
        cleanupInit();
        return FALSE;
    }

    if (addrs.processPackagedStartupTask &&
        !Wh_SetFunctionHook(
            addrs.processPackagedStartupTask,
            reinterpret_cast<void*>(ProcessPackagedStartupTask_Hook),
            reinterpret_cast<void**>(&ProcessPackagedStartupTask_Original))) {
        ModLog(L"Warning: Failed to hook ProcessPackagedStartupTask");
    }

    if (addrs.processRun6432 &&
        !Wh_SetFunctionHook(
            addrs.processRun6432,
            reinterpret_cast<void*>(ProcessRun6432_Hook),
            reinterpret_cast<void**>(&ProcessRun6432_Original))) {
        ModLog(L"Warning: Failed to hook ProcessRun6432");
    }

    if (addrs.hasRunStuffBeenDone &&
        !Wh_SetFunctionHook(
            addrs.hasRunStuffBeenDone,
            reinterpret_cast<void*>(HasRunStuffBeenDone_Hook),
            reinterpret_cast<void**>(&HasRunStuffBeenDone_Original))) {
        ModLog(L"Warning: Failed to hook HasRunStuffBeenDone");
    }

    HMODULE hRegMod = GetModuleHandleW(L"kernelbase.dll");
    void* pRegGetValueW = hRegMod ? reinterpret_cast<void*>(GetProcAddress(hRegMod, "RegGetValueW")) : nullptr;
    if (!pRegGetValueW) {
        hRegMod = GetModuleHandleW(L"advapi32.dll");
        pRegGetValueW = hRegMod ? reinterpret_cast<void*>(GetProcAddress(hRegMod, "RegGetValueW")) : nullptr;
    }
    if (pRegGetValueW &&
        !Wh_SetFunctionHook(
            pRegGetValueW,
            reinterpret_cast<void*>(RegGetValueW_Hook),
            reinterpret_cast<void**>(&RegGetValueW_Original))) {
        ModLog(L"Warning: Failed to hook RegGetValueW");
    }

    return TRUE;
}

void Wh_ModSettingsChanged() {
    LoadFileLoggerSettings();
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModSettingsChanged: reloaded file logger settings");
    if (g_hookDrain.IsUnloading() || IsUnloading()) {
        return;
    }
    LoadSettings();
}

void Wh_ModBeforeUninit() {
    g_hookDrain.BeginUnloading();
    if (!DrainActiveHooksAndPicker()) {
        ModLog(L"Warning: active hooks or picker window did not drain in Wh_ModBeforeUninit; pinning module");
        g_hookDrain.PinCurrentModule();
    }
}

void Wh_ModUninit() {
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModUninit");
    g_hookDrain.BeginUnloading();
    if (!DrainActiveHooksAndPicker() || g_hookDrain.IsModulePinned()) {
        ModLog(L"Warning: active hooks or picker window did not drain before unload; pinning module");
        g_hookDrain.PinCurrentModule();
        return;
    }

    if (g_pickerClassRegistered.exchange(false, std::memory_order_acq_rel)) {
        HMODULE mod = nullptr;
        GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&picker_ui::PickerWndProc), &mod);
        UnregisterClassW(kPickerClassName, mod ? mod : GetModuleHandleW(nullptr));
    }

    if (g_unloadEvent) {
        CloseHandle(g_unloadEvent);
        g_unloadEvent = nullptr;
    }
    ReleaseOptionalSystemApis();
}
