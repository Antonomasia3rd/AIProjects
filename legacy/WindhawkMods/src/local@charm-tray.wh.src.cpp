// ==WindhawkMod==
// @id              charm-tray
// @name            Charm Tray
// @description     Adds a system tray launcher and global hotkeys for Windows Charms flyouts (Search, Share, Start, Devices, Settings)
// @version         0.3.0
// @author          Antonomasia
// @github          https://github.com/Antonomasia3rd
// @include         windhawk.exe
// @compilerOptions -lole32 -lshell32 -luser32
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# Charm Tray

Windhawk port of the standalone **CharmTray** utility. Runs as a dedicated
Windhawk tool mod (`windhawk.exe` / `windhawk-mod.exe`) without injecting into
`explorer.exe`, adding a lightweight notification-area icon for opening the
Windows Charms flyouts (**Search**, **Share**, **Start**, **Devices**, and
**Settings**) on Windows 8, 8.1, 10, and 11.

## Features

- **Native shell COM flyouts**: Invokes `CLSID_ImmersiveShell` /
  `twinui.dll` flyout services (`Search`, `Share`, `Devices`, `Settings`)
  verified from `CharmBar.exe` disassembly, plus `WM_SYSCOMMAND` / `SC_TASKLIST`
  for **Start** (the underlying shell COM infrastructure remains present on
  Windows 10 and 11).
- **Optional Settings fallback**: Enable **Non-native Settings fallback** to
  launch `ms-settings:` if `ISettingsPane::Show` is unavailable (for example
  on Windows 8.0).
- **Windows 8+ version check**: Checks `RtlGetVersion` (`major > 6` or `6.2+`)
  on init, matching standalone `CharmTray`.
- **Configurable global hotkeys**: Register hotkeys for the tray menu and every
  charm using `Win+Alt+Shift+...` defaults (`C` Menu, `Q` Search, `H` Share,
  `K` Devices, `I` Settings; `Start` disabled by default) so they avoid app
  and Windows shortcut conflicts.
- **Isolated tool-mod process & clean unload**: Runs in its own single-instance
  tool process (so crashes cannot affect `explorer.exe`), survives Explorer
  restarts via `TaskbarCreated`, and cleans up hotkeys and the tray icon on
  mod unload.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- nonNativeSettingsFallback: false
  $name: Non-native Settings fallback (ms-settings:)
  $description: >-
    Launch ms-settings: when the native Windows 8.1 Settings charm COM interface
    is unavailable (useful on Windows 8.0). Off by default.
- hotkeys:
  - openMenu:
    - win: true
      $name: Win
    - ctrl: false
      $name: Ctrl
    - alt: true
      $name: Alt
    - shift: true
      $name: Shift
    - key: C
      $name: Key
      $description: >-
        Key name (e.g. C, Q, H, K, I, F12, 0x43). Leave empty to disable.
    $name: Open Charm Menu
    $description: "Open the Charm Tray popup menu at the cursor (default: Win+Alt+Shift+C)."
  - search:
    - win: true
      $name: Win
    - ctrl: false
      $name: Ctrl
    - alt: true
      $name: Alt
    - shift: true
      $name: Shift
    - key: Q
      $name: Key
      $description: Key name (e.g. Q, F12, 0x51). Leave empty to disable.
    $name: Search Charm
    $description: "Open the Search charm flyout (default: Win+Alt+Shift+Q)."
  - share:
    - win: true
      $name: Win
    - ctrl: false
      $name: Ctrl
    - alt: true
      $name: Alt
    - shift: true
      $name: Shift
    - key: H
      $name: Key
      $description: Key name (e.g. H, F12, 0x48). Leave empty to disable.
    $name: Share Charm
    $description: "Open the Share charm flyout (default: Win+Alt+Shift+H)."
  - start:
    - win: true
      $name: Win
    - ctrl: false
      $name: Ctrl
    - alt: true
      $name: Alt
    - shift: true
      $name: Shift
    - key: ""
      $name: Key
      $description: Key name (e.g. S, F12). Leave empty to disable (disabled by default).
    $name: Start Charm
    $description: Invoke Start via WM_SYSCOMMAND / SC_TASKLIST.
  - devices:
    - win: true
      $name: Win
    - ctrl: false
      $name: Ctrl
    - alt: true
      $name: Alt
    - shift: true
      $name: Shift
    - key: K
      $name: Key
      $description: Key name (e.g. K, F12, 0x4B). Leave empty to disable.
    $name: Devices Charm
    $description: "Open the Devices charm flyout (default: Win+Alt+Shift+K)."
  - settings:
    - win: true
      $name: Win
    - ctrl: false
      $name: Ctrl
    - alt: true
      $name: Alt
    - shift: true
      $name: Shift
    - key: I
      $name: Key
      $description: Key name (e.g. I, F12, 0x49). Leave empty to disable.
    $name: Settings Charm
    $description: "Open the Settings charm flyout (default: Win+Alt+Shift+I)."
  $name: Hotkeys
  $description: >-
    Global hotkeys using RegisterHotKey (MOD_NOREPEAT). Leave any Key empty to
    disable that shortcut.
- strings:
  - tooltip: Charm Launcher
    $name: Tray icon tooltip
  - search: Search
    $name: Search menu item
  - share: Share
    $name: Share menu item
  - start: Start
    $name: Start menu item
  - devices: Devices
    $name: Devices menu item
  - settings: Settings
    $name: Settings menu item
  - failureTitle: Charm Launcher
    $name: Failure notification title
  - failureBody: The selected charm could not be opened. See the log for details.
    $name: Failure notification body
  $name: Labels
- diagnostics:
  - fileLogging: false
    $name: Enable persistent file logging
    $description: Write timestamped log lines to the configured log file path.
  - fileLogPath: ""
    $name: Log file path
    $description: Optional custom log file path. Leave empty to use Windhawk's default mod log path.
  $name: Diagnostics
*/
// ==/WindhawkModSettings==

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <objbase.h>
#include <shellapi.h>

#include <atomic>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cwchar>
#include <string>

// @include-dep "dependencies/WindhawkCommon/wh_hook_drain.h"
// @include-dep "dependencies/WindhawkCommon/wh_file_log.h"
// @include-dep "dependencies/WindhawkCommon/wh_hotkey_parse.h"

namespace {

constexpr wchar_t kModTag[] = L"[CharmTray]";
constexpr wchar_t kWindowClassName[] = L"WindhawkCharmTrayHostWindow";
constexpr int kHotkeyIdOpenMenu = 0x4301;
constexpr int kHotkeyIdSearch = 0x4302;
constexpr int kHotkeyIdShare = 0x4303;
constexpr int kHotkeyIdStart = 0x4304;
constexpr int kHotkeyIdDevices = 0x4305;
constexpr int kHotkeyIdSettings = 0x4306;
constexpr UINT kTrayIconId = 1;
constexpr UINT kMsgTrayIcon = WM_APP + 1;
constexpr UINT kMsgInvokeCharm = WM_APP + 2;
constexpr UINT kMsgReloadSettings = WM_APP + 3;
constexpr UINT_PTR kTimerRetryTray = 1;
constexpr int kMaxTrayRetries = 30;

enum CharmId : int {
    kCharmSearch = 1001,
    kCharmShare = 1002,
    kCharmStart = 1003,
    kCharmDevices = 1004,
    kCharmSettings = 1005,
};

struct HotkeyConfig {
    bool win = false;
    bool ctrl = false;
    bool alt = false;
    bool shift = false;
    std::wstring key;
};

struct CharmSettings {
    bool nonNativeSettingsFallback = false;
    HotkeyConfig hkOpenMenu;
    HotkeyConfig hkSearch;
    HotkeyConfig hkShare;
    HotkeyConfig hkStart;
    HotkeyConfig hkDevices;
    HotkeyConfig hkSettings;
    std::wstring tooltip = L"Charm Launcher";
    std::wstring searchLabel = L"Search";
    std::wstring shareLabel = L"Share";
    std::wstring startLabel = L"Start";
    std::wstring devicesLabel = L"Devices";
    std::wstring settingsLabel = L"Settings";
    std::wstring failureTitle = L"Charm Launcher";
    std::wstring failureBody = L"The selected charm could not be opened. See the log for details.";
};

// GUIDs verified by disassembly of Windows 8.1 CharmBar.exe
const CLSID kClsidImmersiveShell =
    {0xc2f03a33, 0x21f5, 0x47fa, {0xb4, 0xbb, 0x15, 0x63, 0x62, 0xa2, 0xf2, 0x39}};
const IID kIidServiceProvider =
    {0x6d5140c1, 0x7436, 0x11ce, {0x80, 0x34, 0x00, 0xaa, 0x00, 0x60, 0x09, 0xfa}};
const GUID kSidSearchIntermediate =
    {0x60ed3061, 0x4e71, 0x4282, {0x94, 0x94, 0x81, 0x1d, 0x88, 0x65, 0x64, 0x92}};
const GUID kSidISearchFlyout =
    {0x3b228825, 0x95e7, 0x4ad9, {0x86, 0x16, 0x5f, 0x94, 0xbf, 0x6e, 0xa1, 0xfd}};
const GUID kSidIShareFlyout =
    {0x705f0106, 0x9f11, 0x4960, {0xab, 0xd0, 0x13, 0x78, 0x4f, 0xc1, 0xf5, 0x05}};
const GUID kSidIDevicesFlyout =
    {0x768bdc50, 0xd256, 0x4ce5, {0x8d, 0x32, 0x69, 0x9e, 0xc0, 0xc9, 0xdc, 0x3f}};
const GUID kIidICharmFlyout =
    {0x00d0f427, 0xebb3, 0x4304, {0xb6, 0xf8, 0xae, 0x4f, 0xa0, 0xfa, 0x7c, 0x20}};
const GUID kSidSettingsPane =
    {0x62b07e68, 0x89e3, 0x4073, {0xac, 0xc4, 0x06, 0xf9, 0x6f, 0x0d, 0xda, 0x86}};
const GUID kIidISettingsPane =
    {0xce05d854, 0xa9d8, 0x481b, {0x98, 0x07, 0x4e, 0x67, 0x53, 0x4b, 0x33, 0xcd}};
const GUID kSidIImmersiveMonitorManager =
    {0x47094e3a, 0x0cf2, 0x430f, {0x80, 0x6f, 0xcf, 0x9e, 0x4f, 0x0f, 0x12, 0xdd}};
const GUID kIidIImmersiveMonitorManager =
    {0x4d4c1e64, 0xe410, 0x4faa, {0xba, 0xfa, 0x59, 0xca, 0x06, 0x9b, 0xfe, 0xc2}};
const GUID kGuidIShellHostObject =
    {0xbf63999f, 0x7411, 0x40da, {0x86, 0x1c, 0xdf, 0x72, 0xc0, 0xff, 0xee, 0x84}};
const GUID kIidIHwndProvider =
    {0xc6636ec2, 0xeba1, 0x4e6d, {0xa9, 0x95, 0x8f, 0xa1, 0x4b, 0x8b, 0x28, 0x91}};

struct IServiceProvider_ : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE QueryService(REFGUID guidService, REFIID riid, void** ppv) = 0;
};

struct ISettingsPane : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Show(IUnknown* pPlacement, void* reserved1, void* reserved2) = 0;
};

struct ICharmFlyout : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Show(IUnknown* pPlacement, HWND hwnd) = 0;
};

struct IImmersiveMonitorManager : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE _pad3() = 0;
    virtual HRESULT STDMETHODCALLTYPE _pad4() = 0;
    virtual HRESULT STDMETHODCALLTYPE _pad5() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetFromHandle(HMONITOR hMonitor, IUnknown** ppPlacement) = 0;
};

struct IShellHostContainer : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetItem(UINT index, REFIID riid, void** ppv) = 0;
};

struct IShellHostObject : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE _pad3() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetHostContainer(IShellHostContainer** ppContainer) = 0;
};

struct IHwndProvider : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE _pad3() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetHwnd(HWND* pHwnd) = 0;
};

wh_common::HookDrainState g_hookDrain;
wh_common::FileLogger g_fileLogger;
SRWLOCK g_settingsLock = SRWLOCK_INIT;
CharmSettings g_settings;

std::atomic<bool> g_stopping{false};
std::atomic<HWND> g_hostHwnd{nullptr};
HANDLE g_workerThread = nullptr;
bool g_menuOpen = false;

NOTIFYICONDATAW g_nid{};
bool g_trayCreated = false;
int g_trayRetryCount = 0;
UINT g_msgTaskbarCreated = 0;
HWND g_lastForegroundWindow = nullptr;
POINT g_lastTrayAnchor{};
bool g_useLastTrayAnchor = false;

void ModLog(const wchar_t* fmt, ...) {
    wchar_t body[1024];
    va_list args;
    va_start(args, fmt);
    _vsnwprintf_s(body, _countof(body), _TRUNCATE, fmt, args);
    va_end(args);

    Wh_Log(L"%ls %ls", kModTag, body);
    if (g_fileLogger.IsEnabled()) {
        g_fileLogger.WriteMessage(__LINE__, __func__, body);
    }
}

void LogHResult(const wchar_t* context, HRESULT hr) {
    ModLog(L"%ls failed: 0x%08lX", context, static_cast<unsigned long>(hr));
}

std::wstring GetStringOrDefault(PCWSTR settingName, const wchar_t* fallback) {
    PCWSTR raw = Wh_GetStringSetting(settingName);
    if (!raw) {
        return fallback;
    }
    std::wstring value(raw);
    Wh_FreeStringSetting(raw);
    return value.empty() ? std::wstring(fallback) : value;
}

HotkeyConfig LoadHotkeyConfig(const wchar_t* prefix) {
    HotkeyConfig cfg{};
    cfg.win = Wh_GetIntSetting(L"%s.win", prefix) != 0;
    cfg.ctrl = Wh_GetIntSetting(L"%s.ctrl", prefix) != 0;
    cfg.alt = Wh_GetIntSetting(L"%s.alt", prefix) != 0;
    cfg.shift = Wh_GetIntSetting(L"%s.shift", prefix) != 0;
    PCWSTR rawKey = Wh_GetStringSetting(L"%s.key", prefix);
    if (rawKey) {
        cfg.key = rawKey;
        Wh_FreeStringSetting(rawKey);
    }
    return cfg;
}

void LoadSettings() {
    CharmSettings s;
    s.nonNativeSettingsFallback = Wh_GetIntSetting(L"nonNativeSettingsFallback") != 0;
    s.hkOpenMenu = LoadHotkeyConfig(L"hotkeys.openMenu");
    s.hkSearch = LoadHotkeyConfig(L"hotkeys.search");
    s.hkShare = LoadHotkeyConfig(L"hotkeys.share");
    s.hkStart = LoadHotkeyConfig(L"hotkeys.start");
    s.hkDevices = LoadHotkeyConfig(L"hotkeys.devices");
    s.hkSettings = LoadHotkeyConfig(L"hotkeys.settings");
    s.tooltip = GetStringOrDefault(L"strings.tooltip", L"Charm Launcher");
    s.searchLabel = GetStringOrDefault(L"strings.search", L"Search");
    s.shareLabel = GetStringOrDefault(L"strings.share", L"Share");
    s.startLabel = GetStringOrDefault(L"strings.start", L"Start");
    s.devicesLabel = GetStringOrDefault(L"strings.devices", L"Devices");
    s.settingsLabel = GetStringOrDefault(L"strings.settings", L"Settings");
    s.failureTitle = GetStringOrDefault(L"strings.failureTitle", L"Charm Launcher");
    s.failureBody = GetStringOrDefault(
        L"strings.failureBody",
        L"The selected charm could not be opened. See the log for details.");

    AcquireSRWLockExclusive(&g_settingsLock);
    g_settings = std::move(s);
    ReleaseSRWLockExclusive(&g_settingsLock);

    wh_common::LoadWindhawkFileLoggerSettings(g_fileLogger);
}

CharmSettings GetSettingsSnapshot() {
    AcquireSRWLockShared(&g_settingsLock);
    CharmSettings copy = g_settings;
    ReleaseSRWLockShared(&g_settingsLock);
    return copy;
}

bool GetWindowsVersion(DWORD& major, DWORD& minor) {
    major = 0;
    minor = 0;
    HMODULE hNtdll = GetModuleHandleW(L"ntdll.dll");
    if (!hNtdll) {
        return false;
    }
    using RtlGetVersionFn = LONG(WINAPI*)(OSVERSIONINFOW*);
    auto fn = reinterpret_cast<RtlGetVersionFn>(GetProcAddress(hNtdll, "RtlGetVersion"));
    if (!fn) {
        return false;
    }
    OSVERSIONINFOW osvi{};
    osvi.dwOSVersionInfoSize = sizeof(osvi);
    if (fn(&osvi) != 0) {
        return false;
    }
    major = osvi.dwMajorVersion;
    minor = osvi.dwMinorVersion;
    return true;
}

bool IsSupportedWindowsVersion(DWORD& major, DWORD& minor) {
    if (!GetWindowsVersion(major, minor)) {
        return false;
    }
    return major > 6 || (major == 6 && minor >= 2);
}

bool GetShellSP(IServiceProvider_** shell) {
    if (!shell) {
        return false;
    }
    *shell = nullptr;
    HRESULT hr = CoCreateInstance(
        kClsidImmersiveShell,
        nullptr,
        CLSCTX_LOCAL_SERVER,
        kIidServiceProvider,
        reinterpret_cast<void**>(shell));
    if (FAILED(hr) || !*shell) {
        LogHResult(L"CoCreateInstance(CLSID_ImmersiveShell)", hr);
        return false;
    }
    return true;
}

bool GetEdgePlacement(IServiceProvider_* pSP, IUnknown** placement) {
    if (!pSP || !placement) {
        return false;
    }
    *placement = nullptr;

    IImmersiveMonitorManager* pMonMgr = nullptr;
    HRESULT hr = pSP->QueryService(
        kSidIImmersiveMonitorManager,
        kIidIImmersiveMonitorManager,
        reinterpret_cast<void**>(&pMonMgr));
    if (FAILED(hr) || !pMonMgr) {
        LogHResult(L"QueryService(IImmersiveMonitorManager)", hr);
        return false;
    }

    POINT pt{};
    if (g_useLastTrayAnchor) {
        pt = g_lastTrayAnchor;
        g_useLastTrayAnchor = false;
    } else if (!GetCursorPos(&pt)) {
        pMonMgr->Release();
        return false;
    }

    HMONITOR hMon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    if (!hMon) {
        pMonMgr->Release();
        return false;
    }

    hr = pMonMgr->GetFromHandle(hMon, placement);
    pMonMgr->Release();
    if (FAILED(hr) || !*placement) {
        LogHResult(L"IImmersiveMonitorManager::GetFromHandle", hr);
        return false;
    }
    return true;
}

// Matches native Windows 8.1 CharmBar.exe (0x14000167d): default to GetDesktopWindow()
// rather than g_lastForegroundWindow (which is Shell_TrayWnd when invoked from the tray
// and causes the Share charm to show "The application" instead of "Desktop").
HWND GetImmersiveHWND(IServiceProvider_* pSP) {
    HWND hwnd = GetDesktopWindow();
    if (!pSP) {
        return hwnd;
    }

    IShellHostObject* pShellHost = nullptr;
    HRESULT hr = pSP->QueryService(
        kGuidIShellHostObject,
        kGuidIShellHostObject,
        reinterpret_cast<void**>(&pShellHost));
    if (FAILED(hr) || !pShellHost) {
        return hwnd;
    }

    IShellHostContainer* pContainer = nullptr;
    hr = pShellHost->GetHostContainer(&pContainer);
    pShellHost->Release();
    if (FAILED(hr) || !pContainer) {
        return hwnd;
    }

    IHwndProvider* pHwndProv = nullptr;
    hr = pContainer->GetItem(0, kIidIHwndProvider, reinterpret_cast<void**>(&pHwndProv));
    if (SUCCEEDED(hr) && pHwndProv) {
        HWND immersiveHwnd = nullptr;
        if (SUCCEEDED(pHwndProv->GetHwnd(&immersiveHwnd)) && immersiveHwnd && IsWindow(immersiveHwnd)) {
            hwnd = immersiveHwnd;
        }
        pHwndProv->Release();
    }
    pContainer->Release();
    return hwnd;
}

bool ShowCharm(int charmId, const CharmSettings& settings) {
    if (charmId == kCharmStart) {
        HWND shell = GetShellWindow();
        if (shell && SendMessageTimeoutW(shell, WM_SYSCOMMAND, SC_TASKLIST, 0,
                                         SMTO_ABORTIFHUNG, 2000, nullptr) != 0) {
            return true;
        }
        ModLog(L"Start charm WM_SYSCOMMAND SC_TASKLIST failed");
        return false;
    }

    AllowSetForegroundWindow(ASFW_ANY);
    bool shown = false;
    IServiceProvider_* pSP = nullptr;
    if (GetShellSP(&pSP)) {
        if (charmId == kCharmSearch) {
            IServiceProvider_* pInterm = nullptr;
            HRESULT hr = pSP->QueryService(
                kSidSearchIntermediate,
                kIidServiceProvider,
                reinterpret_cast<void**>(&pInterm));
            if (SUCCEEDED(hr) && pInterm) {
                ICharmFlyout* pFlyout = nullptr;
                hr = pInterm->QueryService(
                    kSidISearchFlyout,
                    kIidICharmFlyout,
                    reinterpret_cast<void**>(&pFlyout));
                if (SUCCEEDED(hr) && pFlyout) {
                    IUnknown* pPlacement = nullptr;
                    if (GetEdgePlacement(pSP, &pPlacement)) {
                        hr = pFlyout->Show(pPlacement, GetImmersiveHWND(pSP));
                        shown = SUCCEEDED(hr);
                        if (!shown) {
                            LogHResult(L"ICharmFlyout::Show(Search)", hr);
                        }
                        pPlacement->Release();
                    }
                    pFlyout->Release();
                } else {
                    LogHResult(L"QueryService(ISearchFlyout)", hr);
                }
                pInterm->Release();
            } else {
                LogHResult(L"QueryService(SearchIntermediate)", hr);
            }
        } else if (charmId == kCharmShare || charmId == kCharmDevices) {
            const GUID& sid = (charmId == kCharmShare) ? kSidIShareFlyout : kSidIDevicesFlyout;
            ICharmFlyout* pFlyout = nullptr;
            HRESULT hr = pSP->QueryService(sid, kIidICharmFlyout, reinterpret_cast<void**>(&pFlyout));
            if (SUCCEEDED(hr) && pFlyout) {
                IUnknown* pPlacement = nullptr;
                if (GetEdgePlacement(pSP, &pPlacement)) {
                    hr = pFlyout->Show(pPlacement, GetImmersiveHWND(pSP));
                    shown = SUCCEEDED(hr);
                    if (!shown) {
                        LogHResult(L"ICharmFlyout::Show", hr);
                    }
                    pPlacement->Release();
                }
                pFlyout->Release();
            } else {
                LogHResult(L"QueryService(ICharmFlyout)", hr);
            }
        } else if (charmId == kCharmSettings) {
            ISettingsPane* pSettings = nullptr;
            HRESULT hr = pSP->QueryService(
                kSidSettingsPane,
                kIidISettingsPane,
                reinterpret_cast<void**>(&pSettings));
            if (SUCCEEDED(hr) && pSettings) {
                IUnknown* pPlacement = nullptr;
                if (GetEdgePlacement(pSP, &pPlacement)) {
                    hr = pSettings->Show(pPlacement, nullptr, nullptr);
                    shown = SUCCEEDED(hr);
                    if (!shown) {
                        LogHResult(L"ISettingsPane::Show", hr);
                    }
                    pPlacement->Release();
                }
                pSettings->Release();
            } else {
                LogHResult(L"QueryService(ISettingsPane)", hr);
            }
        }
        pSP->Release();
    }

    if (!shown && charmId == kCharmSettings && settings.nonNativeSettingsFallback) {
        if (g_lastForegroundWindow && IsWindow(g_lastForegroundWindow)) {
            SetForegroundWindow(g_lastForegroundWindow);
        }
        ModLog(L"Falling back to ms-settings: for Settings charm");
        HINSTANCE launch = ShellExecuteW(nullptr, L"open", L"ms-settings:", nullptr, nullptr, SW_SHOWNORMAL);
        shown = reinterpret_cast<INT_PTR>(launch) > 32;
    }

    return shown;
}

void CopyTruncated(wchar_t* dst, size_t dstCount, const std::wstring& src) {
    if (dstCount == 0) {
        return;
    }
    wcsncpy_s(dst, dstCount, src.c_str(), _TRUNCATE);
}

bool AddTrayIcon(HWND hwnd) {
    if (g_trayCreated) {
        return true;
    }
    const CharmSettings s = GetSettingsSnapshot();
    ZeroMemory(&g_nid, sizeof(g_nid));
    g_nid.cbSize = sizeof(g_nid);
    g_nid.hWnd = hwnd;
    g_nid.uID = kTrayIconId;
    g_nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
    g_nid.uCallbackMessage = kMsgTrayIcon;
    g_nid.hIcon = LoadIconW(nullptr, MAKEINTRESOURCEW(32512));
    CopyTruncated(g_nid.szTip, _countof(g_nid.szTip), s.tooltip);

    if (!Shell_NotifyIconW(NIM_ADD, &g_nid)) {
        return false;
    }
    g_nid.uVersion = NOTIFYICON_VERSION_4;
    Shell_NotifyIconW(NIM_SETVERSION, &g_nid);
    g_trayCreated = true;
    ModLog(L"Tray icon registered");
    return true;
}

void UpdateTrayTooltip() {
    if (!g_trayCreated) {
        return;
    }
    const CharmSettings s = GetSettingsSnapshot();
    g_nid.uFlags = NIF_TIP | NIF_SHOWTIP;
    CopyTruncated(g_nid.szTip, _countof(g_nid.szTip), s.tooltip);
    Shell_NotifyIconW(NIM_MODIFY, &g_nid);
}

void RemoveTrayIcon() {
    if (!g_trayCreated) {
        return;
    }
    Shell_NotifyIconW(NIM_DELETE, &g_nid);
    g_trayCreated = false;
}

void ShowTrayFailure(const CharmSettings& s) {
    if (!g_trayCreated) {
        return;
    }
    NOTIFYICONDATAW balloon = g_nid;
    balloon.uFlags = NIF_INFO | NIF_TIP | NIF_SHOWTIP;
    balloon.dwInfoFlags = NIIF_ERROR;
    CopyTruncated(balloon.szInfoTitle, _countof(balloon.szInfoTitle), s.failureTitle);
    CopyTruncated(balloon.szInfo, _countof(balloon.szInfo), s.failureBody);
    Shell_NotifyIconW(NIM_MODIFY, &balloon);
}

void ShowCharmMenu(HWND hwnd) {
    HWND fg = GetForegroundWindow();
    if (fg && fg != hwnd) {
        g_lastForegroundWindow = fg;
    }

    POINT pt{};
    if (GetCursorPos(&pt)) {
        g_lastTrayAnchor = pt;
        g_useLastTrayAnchor = true;
    }

    if (g_menuOpen) {
        return;
    }
    g_menuOpen = true;
    const CharmSettings s = GetSettingsSnapshot();
    HMENU menu = CreatePopupMenu();
    if (!menu) {
        g_menuOpen = false;
        return;
    }
    AppendMenuW(menu, MF_STRING, kCharmSearch, s.searchLabel.c_str());
    AppendMenuW(menu, MF_STRING, kCharmShare, s.shareLabel.c_str());
    AppendMenuW(menu, MF_STRING, kCharmStart, s.startLabel.c_str());
    AppendMenuW(menu, MF_STRING, kCharmDevices, s.devicesLabel.c_str());
    AppendMenuW(menu, MF_STRING, kCharmSettings, s.settingsLabel.c_str());

    SetForegroundWindow(hwnd);
    UINT cmd = TrackPopupMenuEx(
        menu,
        TPM_RIGHTBUTTON | TPM_RETURNCMD | TPM_NONOTIFY,
        pt.x,
        pt.y,
        hwnd,
        nullptr);
    DestroyMenu(menu);
    g_menuOpen = false;
    PostMessageW(hwnd, WM_NULL, 0, 0);

    if (cmd != 0) {
        AllowSetForegroundWindow(ASFW_ANY);
        if (g_lastForegroundWindow && g_lastForegroundWindow != hwnd && IsWindow(g_lastForegroundWindow)) {
            SetForegroundWindow(g_lastForegroundWindow);
        }
        PostMessageW(hwnd, kMsgInvokeCharm, static_cast<WPARAM>(cmd), 0);
    }
}

void UnregisterAllHotkeys(HWND hwnd) {
    UnregisterHotKey(hwnd, kHotkeyIdOpenMenu);
    UnregisterHotKey(hwnd, kHotkeyIdSearch);
    UnregisterHotKey(hwnd, kHotkeyIdShare);
    UnregisterHotKey(hwnd, kHotkeyIdStart);
    UnregisterHotKey(hwnd, kHotkeyIdDevices);
    UnregisterHotKey(hwnd, kHotkeyIdSettings);
}

void RegisterOneHotkey(HWND hwnd, int id, const wchar_t* label, const HotkeyConfig& cfg) {
    const std::wstring trimmed = wh_common::TrimUpperHotkeyToken(cfg.key);
    if (trimmed.empty()) {
        return;
    }
    const wh_common::HotkeySpec spec =
        wh_common::BuildHotkeySpec(cfg.win, cfg.ctrl, cfg.alt, cfg.shift, trimmed);
    if (!spec.valid) {
        ModLog(L"Invalid %s hotkey key '%s'", label, trimmed.c_str());
        return;
    }
    if (!RegisterHotKey(hwnd, id, spec.mods | MOD_NOREPEAT, spec.vk)) {
        ModLog(L"RegisterHotKey(%s '%s') failed (err=%lu; likely already taken)",
               label, spec.displaySpec.c_str(), GetLastError());
        return;
    }
    ModLog(L"Registered %s hotkey: %s (vk=0x%02X mods=0x%X)",
           label, spec.displaySpec.c_str(), spec.vk, spec.mods);
}

void RegisterConfiguredHotkeys(HWND hwnd) {
    UnregisterAllHotkeys(hwnd);
    const CharmSettings s = GetSettingsSnapshot();
    RegisterOneHotkey(hwnd, kHotkeyIdOpenMenu, L"OpenMenu", s.hkOpenMenu);
    RegisterOneHotkey(hwnd, kHotkeyIdSearch, L"Search", s.hkSearch);
    RegisterOneHotkey(hwnd, kHotkeyIdShare, L"Share", s.hkShare);
    RegisterOneHotkey(hwnd, kHotkeyIdStart, L"Start", s.hkStart);
    RegisterOneHotkey(hwnd, kHotkeyIdDevices, L"Devices", s.hkDevices);
    RegisterOneHotkey(hwnd, kHotkeyIdSettings, L"Settings", s.hkSettings);
}

HINSTANCE GetModInstance() {
    HMODULE hMod = nullptr;
    GetModuleHandleExW(
        GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(&GetModInstance),
        &hMod);
    return hMod;
}

LRESULT CALLBACK HostWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (g_msgTaskbarCreated != 0 && msg == g_msgTaskbarCreated) {
        g_trayCreated = false;
        if (!AddTrayIcon(hwnd)) {
            g_trayRetryCount = 0;
            SetTimer(hwnd, kTimerRetryTray, 1000, nullptr);
        }
        return 0;
    }

    switch (msg) {
        case WM_CREATE:
            g_hostHwnd.store(hwnd, std::memory_order_release);
            g_msgTaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
            if (!AddTrayIcon(hwnd)) {
                g_trayRetryCount = 0;
                SetTimer(hwnd, kTimerRetryTray, 1000, nullptr);
            }
            RegisterConfiguredHotkeys(hwnd);
            return 0;

        case WM_TIMER:
            if (wParam == kTimerRetryTray) {
                if (AddTrayIcon(hwnd) || ++g_trayRetryCount >= kMaxTrayRetries) {
                    KillTimer(hwnd, kTimerRetryTray);
                }
                return 0;
            }
            break;

        case kMsgTrayIcon: {
            const UINT event = LOWORD(lParam);
            if (event == WM_LBUTTONUP || event == WM_RBUTTONUP ||
                event == WM_CONTEXTMENU || event == NIN_SELECT || event == NIN_KEYSELECT) {
                ShowCharmMenu(hwnd);
            }
            return 0;
        }

        case kMsgInvokeCharm: {
            const CharmSettings s = GetSettingsSnapshot();
            if (!ShowCharm(static_cast<int>(wParam), s)) {
                ShowTrayFailure(s);
            }
            return 0;
        }

        case WM_HOTKEY: {
            g_useLastTrayAnchor = false;
            switch (static_cast<int>(wParam)) {
                case kHotkeyIdOpenMenu:
                    ShowCharmMenu(hwnd);
                    break;
                case kHotkeyIdSearch:
                    PostMessageW(hwnd, kMsgInvokeCharm, kCharmSearch, 0);
                    break;
                case kHotkeyIdShare:
                    PostMessageW(hwnd, kMsgInvokeCharm, kCharmShare, 0);
                    break;
                case kHotkeyIdStart:
                    PostMessageW(hwnd, kMsgInvokeCharm, kCharmStart, 0);
                    break;
                case kHotkeyIdDevices:
                    PostMessageW(hwnd, kMsgInvokeCharm, kCharmDevices, 0);
                    break;
                case kHotkeyIdSettings:
                    PostMessageW(hwnd, kMsgInvokeCharm, kCharmSettings, 0);
                    break;
                default:
                    break;
            }
            return 0;
        }

        case kMsgReloadSettings:
            UpdateTrayTooltip();
            RegisterConfiguredHotkeys(hwnd);
            return 0;

        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;

        case WM_DESTROY:
            KillTimer(hwnd, kTimerRetryTray);
            UnregisterAllHotkeys(hwnd);
            RemoveTrayIcon();
            g_hostHwnd.store(nullptr, std::memory_order_release);
            PostQuitMessage(0);
            return 0;

        default:
            break;
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

DWORD WINAPI TrayWorkerThreadProc(LPVOID) {
    const HRESULT comHr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const bool comInit = SUCCEEDED(comHr);

    HINSTANCE hInst = GetModInstance();
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = HostWndProc;
    wc.hInstance = hInst;
    wc.lpszClassName = kWindowClassName;
    const ATOM atom = RegisterClassExW(&wc);

    HWND hwnd = CreateWindowExW(
        0,
        kWindowClassName,
        L"WindhawkCharmTray",
        WS_OVERLAPPED,
        0, 0, 0, 0,
        nullptr, nullptr, hInst, nullptr);

    if (hwnd) {
        if (g_stopping.load(std::memory_order_acquire)) {
            PostMessageW(hwnd, WM_CLOSE, 0, 0);
        }
        MSG msg{};
        while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    } else {
        ModLog(L"CreateWindowExW failed: %lu", GetLastError());
    }

    if (atom) {
        UnregisterClassW(kWindowClassName, hInst);
    }
    if (comInit) {
        CoUninitialize();
    }
    return 0;
}

}  // namespace

BOOL WhTool_ModInit() {
    g_hookDrain.Reset();
    g_stopping.store(false, std::memory_order_release);
    LoadSettings();

    DWORD osMajor = 0;
    DWORD osMinor = 0;
    if (!IsSupportedWindowsVersion(osMajor, osMinor)) {
        ModLog(L"Charm Tray v0.3.0 skipped: Windows 8 or newer is required (detected %lu.%lu)", osMajor, osMinor);
        return FALSE;
    }

    g_workerThread = CreateThread(nullptr, 0, TrayWorkerThreadProc, nullptr, 0, nullptr);
    if (!g_workerThread) {
        ModLog(L"CreateThread failed: %lu", GetLastError());
        return FALSE;
    }

    ModLog(L"Charm Tray v0.3.0 initialized (os=%lu.%lu pid=%lu)", osMajor, osMinor, GetCurrentProcessId());
    return TRUE;
}

void WhTool_ModSettingsChanged() {
    LoadSettings();
    HWND hwnd = g_hostHwnd.load(std::memory_order_acquire);
    if (hwnd) {
        PostMessageW(hwnd, kMsgReloadSettings, 0, 0);
    }
    ModLog(L"Settings reloaded");
}

void WhTool_ModUninit() {
    g_stopping.store(true, std::memory_order_release);
    g_hookDrain.BeginUnloading();
    HWND hwnd = g_hostHwnd.load(std::memory_order_acquire);
    if (hwnd) {
        PostMessageW(hwnd, WM_CLOSE, 0, 0);
    }

    bool exited = true;
    if (g_workerThread) {
        exited = g_hookDrain.WaitWorkerOrPin(
            g_workerThread,
            3000,
            L"TrayWorkerThread",
            reinterpret_cast<const void*>(&WhTool_ModUninit));
        CloseHandle(g_workerThread);
        g_workerThread = nullptr;
    }

    ModLog(L"Charm Tray uninitialized (workerExited=%d)", exited ? 1 : 0);
    if (exited && !g_hookDrain.IsModulePinned()) {
        g_fileLogger.SetEnabled(false);
    }
}

bool g_isToolModProcessLauncher;
HANDLE g_toolModProcessMutex;


void WINAPI EntryPoint_Hook() {
    ModLog(L">");
    ExitThread(0);
}


// ---------------------------------------------------------------------------
// Windhawk Lifecycle
// ---------------------------------------------------------------------------

BOOL Wh_ModInit() {
    wh_common::LoadWindhawkFileLoggerSettings(g_fileLogger);
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModInit: file logging active");
    DWORD sessionId;

    if (ProcessIdToSessionId(
            GetCurrentProcessId(),
            &sessionId) &&
        sessionId == 0) {
        return FALSE;
    }

    bool isExcluded = false;
    bool isToolModProcess = false;
    bool isCurrentToolModProcess = false;

    int argc;

    LPWSTR* argv =
        CommandLineToArgvW(
            GetCommandLineW(),
            &argc);

    if (!argv) {
        ModLog(L"CommandLineToArgvW failed");
        return FALSE;
    }

    for (int i = 1;
         i < argc;
         i++) {

        if (wcscmp(argv[i], L"-service") == 0 ||
            wcscmp(argv[i], L"-service-start") == 0 ||
            wcscmp(argv[i], L"-service-stop") == 0) {

            isExcluded = true;
            break;
        }
    }

    for (int i = 1;
         i < argc - 1;
         i++) {

        if (wcscmp(
                argv[i],
                L"-tool-mod") == 0) {

            isToolModProcess = true;

            if (wcscmp(
                    argv[i + 1],
                    WH_MOD_ID) == 0) {
                isCurrentToolModProcess = true;
            }

            break;
        }
    }

    LocalFree(argv);

    if (isExcluded) {
        return FALSE;
    }

    if (isCurrentToolModProcess) {
        g_toolModProcessMutex =
            CreateMutexW(
                nullptr,
                TRUE,
                L"windhawk-tool-mod_" WH_MOD_ID);

        if (!g_toolModProcessMutex) {
            ModLog(L"CreateMutex failed");
            ExitProcess(1);
        }

        if (GetLastError() ==
            ERROR_ALREADY_EXISTS) {

            ModLog(
                L"Tool mod already running (%s)",
                WH_MOD_ID);

            ExitProcess(1);
        }

        if (!WhTool_ModInit()) {
            ExitProcess(1);
        }

        IMAGE_DOS_HEADER* dosHeader =
            reinterpret_cast<IMAGE_DOS_HEADER*>(
                GetModuleHandleW(nullptr));

        if (!dosHeader ||
            dosHeader->e_magic != IMAGE_DOS_SIGNATURE ||
            dosHeader->e_lfanew < static_cast<LONG>(sizeof(IMAGE_DOS_HEADER))) {
            ModLog(L"Invalid PE DOS header");
            ExitProcess(1);
        }

        IMAGE_NT_HEADERS* ntHeaders =
            reinterpret_cast<IMAGE_NT_HEADERS*>(
                reinterpret_cast<BYTE*>(dosHeader) +
                dosHeader->e_lfanew);

        if (ntHeaders->Signature != IMAGE_NT_SIGNATURE ||
            ntHeaders->OptionalHeader.AddressOfEntryPoint == 0) {
            ModLog(L"Invalid PE NT header or entry point");
            ExitProcess(1);
        }

        DWORD entryPointRVA =
            ntHeaders->OptionalHeader.AddressOfEntryPoint;

        void* entryPoint =
            reinterpret_cast<BYTE*>(dosHeader) +
            entryPointRVA;

        if (!Wh_SetFunctionHook(
                entryPoint,
                reinterpret_cast<void*>(EntryPoint_Hook),
                nullptr)) {
            ModLog(L"Wh_SetFunctionHook(EntryPoint_Hook) failed");
            ExitProcess(1);
        }

        return TRUE;
    }

    if (isToolModProcess) {
        return FALSE;
    }

    g_isToolModProcessLauncher = true;
    return TRUE;
}


void Wh_ModAfterInit() {
    if (!g_isToolModProcessLauncher) {
        return;
    }

    WCHAR currentProcessPath[MAX_PATH];

    switch (GetModuleFileNameW(
        nullptr,
        currentProcessPath,
        ARRAYSIZE(currentProcessPath))) {

        case 0:
        case ARRAYSIZE(currentProcessPath):
            ModLog(L"GetModuleFileName failed");
            return;
    }

    WCHAR commandLine[
        MAX_PATH + 2 +
        (sizeof(
            L" -tool-mod \"" WH_MOD_ID "\"") /
             sizeof(WCHAR)) -
        1];

    swprintf_s(
        commandLine,
        L"\"%s\" -tool-mod \"%s\"",
        currentProcessPath,
        WH_MOD_ID);

    HMODULE kernelModule =
        GetModuleHandleW(
            L"kernelbase.dll");

    if (!kernelModule) {
        kernelModule =
            GetModuleHandleW(
                L"kernel32.dll");

        if (!kernelModule) {
            ModLog(
                L"No kernelbase.dll/kernel32.dll");
            return;
        }
    }

    using CreateProcessInternalW_t =
        BOOL(WINAPI*)(
            HANDLE,
            LPCWSTR,
            LPWSTR,
            LPSECURITY_ATTRIBUTES,
            LPSECURITY_ATTRIBUTES,
            WINBOOL,
            DWORD,
            LPVOID,
            LPCWSTR,
            LPSTARTUPINFOW,
            LPPROCESS_INFORMATION,
            PHANDLE);

    auto pCreateProcessInternalW =
        reinterpret_cast<CreateProcessInternalW_t>(
            GetProcAddress(
                kernelModule,
                "CreateProcessInternalW"));

    if (!pCreateProcessInternalW) {
        ModLog(
            L"No CreateProcessInternalW");
        return;
    }

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_FORCEOFFFEEDBACK;

    PROCESS_INFORMATION pi{};

    if (!pCreateProcessInternalW(
            nullptr,
            currentProcessPath,
            commandLine,
            nullptr,
            nullptr,
            FALSE,
            NORMAL_PRIORITY_CLASS,
            nullptr,
            nullptr,
            &si,
            &pi,
            nullptr)) {

        ModLog(
            L"CreateProcess failed");
        return;
    }

    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
}


void Wh_ModSettingsChanged() {
    wh_common::LoadWindhawkFileLoggerSettings(g_fileLogger);
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModSettingsChanged: reloaded file logger settings");
    if (g_isToolModProcessLauncher) {
        return;
    }

    WhTool_ModSettingsChanged();
}


void Wh_ModUninit() {
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModUninit");
    if (g_isToolModProcessLauncher) {
        return;
    }

    WhTool_ModUninit();

    ExitProcess(0);
}
