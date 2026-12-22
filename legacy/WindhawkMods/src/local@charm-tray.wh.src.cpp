// ==WindhawkMod==
// @id              charm-tray
// @name            Charm Tray
// @description     Adds a system tray launcher, global hotkeys, and native in-host Charms flyout content restoration (Settings, Devices, Share, Search)
// @version         0.5.0
// @author          Antonomasia
// @github          https://github.com/Antonomasia3rd
// @include         windhawk.exe
// @include         explorer.exe
// @include         DisplaySwitch.exe
// @architecture    x86-64
// @compilerOptions -lole32 -lshell32 -luser32 -lgdi32 -ladvapi32 -loleaut32 -luuid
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
- nativeFlyouts:
  - restoreSettings: true
    $name: Restore Settings flyout (six-pack & PC settings)
    $description: >-
      Injects the missing Windows 8.1 system six-pack (Network, Volume, Screen,
      Notifications, Power, Keyboard) and Change PC settings button natively into
      twinui.dll's SettingsUI inside Windows's own IPopupWindow.
  - restoreDevices: true
    $name: Restore Devices flyout (Play, Print, Project)
    $description: >-
      Injects the missing Play, Print, and Project tiles (with live DisplaySwitch
      projection modes and installed printers) natively into twinui.dll's
      DeviceHierarchy inside Windows's own IPopupWindow.
  - restoreSearch: true
    $name: Restore Search flyout
    $description: >-
      Restores SID_ISearchFlyout in CSearchServicesProvider::v_QueryService using
      ExplorerPatcher's ep_search_charm.dll when installed, or a native
      CLSID_PopupWindowFactory IPopupWindow Search pane otherwise.
  - preferExplorerPatcherSearch: true
    $name: Prefer ExplorerPatcher ep_search_charm.dll for Search
    $description: >-
      When ExplorerPatcher's ep_search_charm.dll is installed, delegate
      SID_ISearchFlyout to its native XAML Search Charm first.
  $name: Native Charms Flyout Restoration (explorer.exe)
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
#include <shlobj.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <netlistmgr.h>
#include <winioctl.h>
#include <algorithm>
#include <vector>
#include <functional>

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
        ModLog(L"Charm Tray v0.5.0 skipped: Windows 8 or newer is required (detected %lu.%lu)", osMajor, osMinor);
        return FALSE;
    }

    g_workerThread = CreateThread(nullptr, 0, TrayWorkerThreadProc, nullptr, 0, nullptr);
    if (!g_workerThread) {
        ModLog(L"CreateThread failed: %lu", GetLastError());
        return FALSE;
    }

    ModLog(L"Charm Tray v0.5.0 initialized (os=%lu.%lu pid=%lu)", osMajor, osMinor, GetCurrentProcessId());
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


bool g_isExplorerHost = false;
bool g_isDisplaySwitchHost = false;

bool IsCurrentProcessName(const wchar_t* targetExe) {
    wchar_t path[MAX_PATH]{};
    DWORD len = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (len == 0 || len >= MAX_PATH) return false;
    const wchar_t* slash = wcsrchr(path, L'\\');
    const wchar_t* baseName = slash ? (slash + 1) : path;
    return _wcsicmp(baseName, targetExe) == 0;
}

bool IsCurrentProcessExplorer() {
    return IsCurrentProcessName(L"explorer.exe");
}

bool IsCurrentProcessDisplaySwitch() {
    return IsCurrentProcessName(L"DisplaySwitch.exe");
}

// Native in-host Windows 8/8.1 Charms Flyout restoration for explorer.exe (twinui.dll).
// Included inline into local@charm-tray.wh.src.cpp.

#if defined(_M_X64) || defined(__x86_64__)


namespace {
namespace native_charms {

// ---------------------------------------------------------------------------
// Settings for native flyouts (reloaded from Windhawk settings)
// ---------------------------------------------------------------------------
struct NativeFlyoutSettings {
    bool restoreSettings = true;
    bool restoreDevices = true;
    bool restoreSearch = true;
    bool preferExplorerPatcherSearch = true;
};

SRWLOCK g_nativeSettingsLock = SRWLOCK_INIT;
NativeFlyoutSettings g_nativeSettings;
wh_common::HookDrainState g_explorerDrain;
std::atomic<bool> g_twinUiHooked{false};
HMODULE g_hEpSearchCharm = nullptr;

NativeFlyoutSettings GetNativeSettingsSnapshot() {
    AcquireSRWLockShared(&g_nativeSettingsLock);
    NativeFlyoutSettings copy = g_nativeSettings;
    ReleaseSRWLockShared(&g_nativeSettingsLock);
    return copy;
}

void LoadNativeFlyoutSettings() {
    NativeFlyoutSettings s;
    s.restoreSettings = Wh_GetIntSetting(L"nativeFlyouts.restoreSettings") != 0;
    s.restoreDevices = Wh_GetIntSetting(L"nativeFlyouts.restoreDevices") != 0;
    s.restoreSearch = Wh_GetIntSetting(L"nativeFlyouts.restoreSearch") != 0;
    s.preferExplorerPatcherSearch = Wh_GetIntSetting(L"nativeFlyouts.preferExplorerPatcherSearch") != 0;
    AcquireSRWLockExclusive(&g_nativeSettingsLock);
    g_nativeSettings = s;
    ReleaseSRWLockExclusive(&g_nativeSettingsLock);
}

// ---------------------------------------------------------------------------
// GUIDs verified from twinui.dll (Win11 26100) & ServiceProvider.dll
// ---------------------------------------------------------------------------
const CLSID kClsidPopupWindowFactory =
    {0x0dec7d0c, 0xbd63, 0x4759, {0xaa, 0x64, 0xad, 0xef, 0xd7, 0x0d, 0xcf, 0x9a}};
const IID kIidPopupWindowFactory =
    {0x6a0017fe, 0xdf25, 0x46eb, {0x8a, 0x96, 0x38, 0xdf, 0x88, 0x9c, 0xb5, 0xb1}};
const CLSID kClsidSearchServices =
    {0xd3ca534d, 0x3342, 0x42b2, {0x90, 0x0b, 0x1a, 0xce, 0xaf, 0xf8, 0x5e, 0x8a}};

// ---------------------------------------------------------------------------
// Utility helpers
// ---------------------------------------------------------------------------
std::wstring XmlEscape(const std::wstring& s) {
    std::wstring out;
    out.reserve(s.size() + 8);
    for (wchar_t c : s) {
        switch (c) {
            case L'&': out += L"&amp;"; break;
            case L'<': out += L"&lt;"; break;
            case L'>': out += L"&gt;"; break;
            case L'"': out += L"&quot;"; break;
            case L'\'': out += L"&apos;"; break;
            default: out.push_back(c); break;
        }
    }
    return out;
}

std::wstring ArgbStr(DWORD abgr, BYTE alphaOverride = 0xFF) {
    BYTE r = static_cast<BYTE>(abgr & 0xFF);
    BYTE g = static_cast<BYTE>((abgr >> 8) & 0xFF);
    BYTE b = static_cast<BYTE>((abgr >> 16) & 0xFF);
    wchar_t buf[48];
    swprintf_s(buf, L"argb(%u,%u,%u,%u)", alphaOverride, r, g, b);
    return buf;
}

DWORD GetImmersiveColorByName(const wchar_t* name, DWORD fallbackAbgr) {
    HMODULE hUx = GetModuleHandleW(L"uxtheme.dll");
    if (!hUx) hUx = LoadLibraryW(L"uxtheme.dll");
    if (!hUx) return fallbackAbgr;

    using FnGetUserColorSet = DWORD(WINAPI*)(bool, bool);
    using FnGetColorType = DWORD(WINAPI*)(const wchar_t*);
    using FnGetColorFromSet = DWORD(WINAPI*)(DWORD, DWORD, bool, DWORD);

    auto pGetSet = reinterpret_cast<FnGetUserColorSet>(GetProcAddress(hUx, MAKEINTRESOURCEA(98)));
    auto pGetType = reinterpret_cast<FnGetColorType>(GetProcAddress(hUx, MAKEINTRESOURCEA(96)));
    auto pGetColor = reinterpret_cast<FnGetColorFromSet>(GetProcAddress(hUx, MAKEINTRESOURCEA(95)));
    if (!pGetSet || !pGetType || !pGetColor) return fallbackAbgr;

    DWORD setId = pGetSet(false, false);
    DWORD typeId = pGetType(name);
    if (typeId == 0xFFFFFFFFu) return fallbackAbgr;
    return pGetColor(setId, typeId, false, 0);
}

void DismissActiveNativePopup() {
    HWND hwnd = GetActiveWindow();
    if (!hwnd) hwnd = GetForegroundWindow();
    if (!hwnd) return;
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid == GetCurrentProcessId()) {
        PostMessageW(hwnd, WM_KEYDOWN, VK_ESCAPE, 0);
        PostMessageW(hwnd, WM_KEYUP, VK_ESCAPE, 0);
    }
}

struct AsyncLaunchArgs {
    std::wstring target;
    std::wstring params;
};

DWORD WINAPI AsyncLaunchThreadProc(LPVOID lpParam) {
    auto* args = reinterpret_cast<AsyncLaunchArgs*>(lpParam);
    if (args) {
        HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
        ShellExecuteW(nullptr, L"open", args->target.c_str(),
                      args->params.empty() ? nullptr : args->params.c_str(), nullptr, SW_SHOWNORMAL);
        if (SUCCEEDED(hr)) CoUninitialize();
        delete args;
    }
    return 0;
}

void LaunchShellTarget(const wchar_t* target, const wchar_t* params = nullptr) {
    auto* args = new AsyncLaunchArgs{target ? target : L"", params ? params : L""};
    if (!QueueUserWorkItem(AsyncLaunchThreadProc, args, WT_EXECUTEDEFAULT)) {
        delete args;
    }
}

// ---------------------------------------------------------------------------
// DirectUI (dui70.dll) runtime bindings (verified on Win11 26100/26200 x64)
// ---------------------------------------------------------------------------
struct DuiUid {
    const void* ptr;
};

struct DuiEvent {
    void* peTarget;
    DuiUid uidType;
    bool fHandled;
    unsigned int nStage;
};

struct IDuiElementListener {
    virtual void OnListenerAttach(void* peFrom) = 0;
    virtual void OnListenerDetach(void* peFrom) = 0;
    virtual bool OnListenedPropertyChanging(
        void* peFrom, const void* ppi, int iIndex, void* pvOld, void* pvNew) = 0;
    virtual void OnListenedPropertyChanged(
        void* peFrom, const void* ppi, int iIndex, void* pvOld, void* pvNew) = 0;
    virtual void OnListenedInput(void* peFrom, void* pInput) = 0;
    virtual void OnListenedEvent(void* peFrom, DuiEvent* pEvent) = 0;
    virtual ~IDuiElementListener() = default;
};

using FnStrToID = ATOM(WINAPI*)(const wchar_t*);
using FnDuiXmlParserCreate = HRESULT(*)(
    void** ppParser, void* pGetSheetCb, void* pSheetCtx,
    void (*pErrorCb)(const wchar_t*, const wchar_t*, int, void*), void* pErrorCtx);
using FnDuiXmlParserSetXML = HRESULT(*)(void* self, const wchar_t* pszXML, HINSTANCE hInst, HINSTANCE hTheme);
using FnDuiXmlParserCreateElement = HRESULT(*)(
    void* self, const wchar_t* pszResId, void* peSubstitute, void* peParent,
    unsigned long* pdwDeferCookie, void** ppElement);
using FnDuiXmlParserDestroy = void(*)(void* self);

using FnElementFindDescendent = void*(*)(void* self, ATOM id);
using FnElementGetID = ATOM(*)(void* self);
using FnElementGetParent = void*(*)(void* self);
using FnElementSetContentString = HRESULT(*)(void* self, const wchar_t* psz);
using FnElementGetContentAlign = int(*)(void* self);
using FnElementSetContentAlign = HRESULT(*)(void* self, int align);
using FnElementSetVisible = HRESULT(*)(void* self, bool fVisible);
using FnElementSetLayoutPos = HRESULT(*)(void* self, int iLayoutPos);
using FnElementSetAlpha = HRESULT(*)(void* self, int iAlpha);
using FnElementSetClass = HRESULT(*)(void* self, const wchar_t* pszClass);
using FnElementSetEnabled = HRESULT(*)(void* self, bool fEnabled);
using FnElementSetActive = HRESULT(*)(void* self, int iActive);
using FnElementEndDefer = void(*)(void* self, unsigned long dwCookie);
using FnElementAddListener = HRESULT(*)(void* self, IDuiElementListener* pel);
using FnElementRemoveListener = void(*)(void* self, IDuiElementListener* pel);
using FnElementDestroy = HRESULT(*)(void* self, bool fDelayed);
using FnElementAdd = HRESULT(*)(void* self, void* peChild);
using FnElementInsert = HRESULT(*)(void* self, void* peChild, unsigned int index);
using FnElementGetChildren = void*(*)(void* self, void** ppValue);
using FnElementGetLayoutPos = int(*)(void* self);
using FnElementGetVisible = bool(*)(void* self);
using FnElementGetWidth = int(*)(void* self);
using FnElementGetHeight = int(*)(void* self);
using FnElementSetHeight = HRESULT(*)(void* self, int height);
using FnElementSetInt = HRESULT(*)(void* self, int val);
using FnElementGetBounds = HRESULT(*)(void* self, RECT* prc);
using FnValueRelease = void(*)(void* pValue);
using FnElementGetLocation = const POINT*(*)(void* self, void** ppValue);
using FnElementGetExtent = const SIZE*(*)(void* self, void** ppValue);

using FnGetUid = DuiUid*(*)(DuiUid*);
using FnTouchSliderSetValue = void(*)(void* self, int val, bool fAnimate);
using FnTouchSliderGetValue = int(*)(void* self);
using FnTouchSliderSetContinuous = void(*)(void* self, bool fContinuous);
using FnTouchSliderSetIsContinuous = HRESULT(*)(void* self, bool fContinuous);
using FnTouchSliderSetRespondToScroll = void(*)(void* self, bool fRespond);
using FnTouchSliderThumbPosProp = const void*(*)();
using FnTouchSliderSetRange = void(*)(void* self, int minVal, int maxVal);
using FnTouchSliderGetRange = int(*)(void* self);
using FnTouchSliderSetStep = void(*)(void* self, int stepCount);
using FnTouchSliderVoid = void(*)(void* self);
using FnTouchSliderSetBool = void(*)(void* self, bool fVal);
using FnValueCreateGraphicBmp = void*(*)(HBITMAP hBmp, unsigned char dBlendMode, unsigned int dBlendValue, bool fFlip, bool fRTL, bool fScale);
using FnValueCreateGraphicIcon = void*(*)(HICON hIcon, bool fFlip, bool fRTL, bool fScale);
using FnElemContentProp = const void*(*)();
using FnElemSetValue = HRESULT(*)(void* self, const void* ppi, int iIndex, void* pv);
using FnRegisterControl = HRESULT(*)();
using FnTouchSwitchGetVal = int(*)(void* self);
using FnTouchSwitchSetVal = void(*)(void* self, int val);
using FnTouchSwitchSetOnOff = void(*)(void* self, const wchar_t* onText, const wchar_t* offText);
using FnCheckBoxGetState = int(*)(void* self);
using FnCheckBoxSetState = HRESULT(*)(void* self, int state);
using FnEditGetContent = const wchar_t*(*)(void* self, void** ppVal);
using FnEditSetPrompt = HRESULT(*)(void* self, const wchar_t* text);
using FnEditSetPassChar = HRESULT(*)(void* self, int ch);
using FnEditSetPassReveal = HRESULT(*)(void* self, int mode);
using FnDuiInitProcessPriv = HRESULT(WINAPI*)(unsigned long, HMODULE, unsigned long, bool, bool);
using FnDuiUnInitProcessPriv = HRESULT(WINAPI*)(HMODULE);
using FnDuiInitThread = HRESULT(WINAPI*)(unsigned long);
using FnDuiUnInitThread = void(WINAPI*)();
using FnRegisterPVL = HRESULT(WINAPI*)();
using FnElementGetDisplayNode = void*(*)(void* self);
using FnNativeHostCreate = HRESULT(*)(
    const wchar_t*, HWND, HICON, int, int, int, int, int, int, UINT, void**);
using FnNativeHostCreateWithClass = HRESULT(*)(
    const wchar_t*, const wchar_t*, HWND, HICON, int, int, int, int, int, int, HINSTANCE, UINT, void**);
using FnNativeHostHost = void(*)(void*, void*);
using FnNativeHostShowWindow = void(*)(void*, int);
using FnNativeHostDestroyWindow = void(*)(void*);
using FnHwndElementCreate = HRESULT(*)(HWND, bool, UINT, void*, DWORD*, void**);
using FnHwndElementGetHwnd = HWND(*)(void*);
using FnNativeHostGetHwnd = HWND(*)(void*);
using FnTouchHwndUsePerMonitorScaling = void(*)(void*, HMONITOR);
using FnElementSetKeyFocus = void(*)(void*);

struct DuiApi {
    HMODULE hDui = nullptr;
    bool loaded = false;

    FnStrToID StrToID = nullptr;
    FnDuiXmlParserCreate ParserCreate = nullptr;
    FnDuiXmlParserSetXML ParserSetXML = nullptr;
    FnDuiXmlParserCreateElement ParserCreateElement = nullptr;
    FnDuiXmlParserDestroy ParserDestroy = nullptr;

    FnElementFindDescendent ElemFindDescendent = nullptr;
    FnElementGetID ElemGetID = nullptr;
    FnElementGetParent ElemGetParent = nullptr;
    FnElementSetContentString ElemSetContentString = nullptr;
    FnElementGetContentAlign ElemGetContentAlign = nullptr;
    FnElementSetContentAlign ElemSetContentAlign = nullptr;
    FnElementSetVisible ElemSetVisible = nullptr;
    FnElementSetLayoutPos ElemSetLayoutPos = nullptr;
    FnElementSetAlpha ElemSetAlpha = nullptr;
    FnElementSetClass ElemSetClass = nullptr;
    FnElementSetEnabled ElemSetEnabled = nullptr;
    FnElementSetActive ElemSetActive = nullptr;
    FnElementEndDefer ElemEndDefer = nullptr;
    FnElementAddListener ElemAddListener = nullptr;
    FnElementRemoveListener ElemRemoveListener = nullptr;
    FnElementDestroy ElemDestroy = nullptr;
    FnElementAdd ElemAdd = nullptr;
    FnElementAdd ElemRemove = nullptr;
    FnElementInsert ElemInsert = nullptr;
    FnElementGetChildren ElemGetChildren = nullptr;
    FnElementGetLayoutPos ElemGetLayoutPos = nullptr;
    FnElementGetLayoutPos ElemGetAlpha = nullptr;
    FnElementGetVisible ElemGetVisible = nullptr;
    FnElementGetWidth ElemGetWidth = nullptr;
    FnElementGetHeight ElemGetHeight = nullptr;
    FnElementSetHeight ElemSetHeight = nullptr;
    FnElementSetInt ElemSetWidth = nullptr;
    FnElementSetInt ElemSetX = nullptr;
    FnElementSetInt ElemSetY = nullptr;
    FnElementGetBounds ElemGetRootRelativeBounds = nullptr;
    FnValueRelease ValueRelease = nullptr;
    FnElementGetLocation ElemGetLocation = nullptr;
    FnElementGetExtent ElemGetExtent = nullptr;

    FnGetUid TouchButtonClick = nullptr;
    FnGetUid ButtonClick = nullptr;
    FnGetUid TouchSliderUpdated = nullptr;
    FnTouchSliderSetValue SliderSetValue = nullptr;
    FnTouchSliderGetValue SliderGetValue = nullptr;
    FnTouchSliderSetContinuous SliderSetContinuous = nullptr;
    FnTouchSliderSetIsContinuous SliderSetIsContinuous = nullptr;
    FnTouchSliderSetRespondToScroll SliderSetRespondToScroll = nullptr;
    FnTouchSliderThumbPosProp SliderThumbPosProp = nullptr;
    FnTouchSliderSetRange SliderSetRange = nullptr;
    FnTouchSliderGetRange SliderGetRangeMin = nullptr;
    FnTouchSliderGetRange SliderGetRangeMax = nullptr;
    FnTouchSliderSetStep SliderSetStepCount = nullptr;
    FnTouchSliderVoid SliderFireOnRelease = nullptr;
    FnTouchSliderSetBool SliderSetRespectLangDir = nullptr;
    FnGetUid TouchSliderReleased = nullptr;
    FnValueCreateGraphicBmp ValueCreateGraphicBmp = nullptr;
    FnValueCreateGraphicIcon ValueCreateGraphicIcon = nullptr;
    FnElemContentProp ElemContentProp = nullptr;
    FnElemSetValue ElemSetValue = nullptr;
    FnRegisterControl RegisterTouchButton = nullptr;
    FnRegisterControl RegisterRichText = nullptr;
    FnRegisterControl RegisterTouchSlider = nullptr;
    FnRegisterControl RegisterTouchSwitch = nullptr;
    FnRegisterControl RegisterTouchCheckBox = nullptr;
    FnRegisterControl RegisterTouchEdit2 = nullptr;
    FnTouchSwitchGetVal SwitchGetValue = nullptr;
    FnTouchSwitchSetVal SwitchSetValue = nullptr;
    FnTouchSwitchSetOnOff SwitchSetOnOffText = nullptr;
    FnCheckBoxGetState CheckBoxGetState = nullptr;
    FnCheckBoxSetState CheckBoxSetState = nullptr;
    FnEditGetContent EditGetContent = nullptr;
    FnEditSetPrompt EditSetPromptText = nullptr;
    FnEditSetPassChar EditSetPasswordChar = nullptr;
    FnEditSetPassReveal EditSetPasswordReveal = nullptr;
    FnDuiInitProcessPriv InitProcessPriv = nullptr;
    FnDuiUnInitProcessPriv UnInitProcessPriv = nullptr;
    FnDuiInitThread InitThread = nullptr;
    FnDuiUnInitThread UnInitThread = nullptr;
    FnRegisterPVL RegisterPVL = nullptr;
    FnElementGetDisplayNode ElemGetDisplayNode = nullptr;
    FnNativeHostCreate NativeHostCreate = nullptr;
    FnNativeHostCreateWithClass NativeHostCreateWithClass = nullptr;
    FnNativeHostHost NativeHostHost = nullptr;
    FnNativeHostShowWindow NativeHostShowWindow = nullptr;
    FnNativeHostDestroyWindow NativeHostDestroyWindow = nullptr;
    FnHwndElementCreate HwndElementCreate = nullptr;
    FnHwndElementGetHwnd HwndElementGetHwnd = nullptr;
    FnNativeHostGetHwnd NativeHostGetHwnd = nullptr;
    FnHwndElementCreate TouchHwndElementCreate = nullptr;
    FnRegisterControl RegisterTouchHwndElement = nullptr;
    FnRegisterControl RegisterHwndElement = nullptr;
    FnTouchHwndUsePerMonitorScaling TouchHwndUsePerMonitorScaling = nullptr;
    FnElementSetKeyFocus ElemSetKeyFocus = nullptr;
    bool ownDuiProcess = false;
    bool ownDuiThread = false;
    HMODULE initProcessMod = nullptr;

    DuiUid uidTouchButtonClick{nullptr};
    DuiUid uidButtonClick{nullptr};
    DuiUid uidTouchSliderUpdated{nullptr};
    DuiUid uidTouchSliderReleased{nullptr};

    template <typename T>
    bool Resolve(T& out, const char* name, bool required = true) {
        out = reinterpret_cast<T>(GetProcAddress(hDui, name));
        if (!out && required) {
            ModLog(L"dui70.dll missing export: %S", name);
            return false;
        }
        return true;
    }

    bool Load(bool initProcessIfNeeded = false) {
        if (loaded) return true;
        hDui = GetModuleHandleW(L"dui70.dll");
        if (!hDui) hDui = LoadLibraryW(L"dui70.dll");
        if (!hDui) return false;

        bool ok = true;
        ok &= Resolve(StrToID, "StrToID");
        ok &= Resolve(ParserCreate, "?Create@DUIXmlParser@DirectUI@@SAJPEAPEAV12@P6APEAVValue@2@PEBGPEAX@Z2P6AX11H2@Z2@Z");
        ok &= Resolve(ParserSetXML, "?SetXML@DUIXmlParser@DirectUI@@QEAAJPEBGPEAUHINSTANCE__@@1@Z");
        ok &= Resolve(ParserCreateElement, "?CreateElement@DUIXmlParser@DirectUI@@QEAAJPEBGPEAVElement@2@1PEAKPEAPEAV32@@Z");
        ok &= Resolve(ParserDestroy, "?Destroy@DUIXmlParser@DirectUI@@QEAAXXZ");

        ok &= Resolve(ElemFindDescendent, "?FindDescendent@Element@DirectUI@@QEAAPEAV12@G@Z");
        ok &= Resolve(ElemGetID, "?GetID@Element@DirectUI@@QEAAGXZ");
        Resolve(ElemGetParent, "?GetParent@Element@DirectUI@@QEAAPEAV12@XZ", false);
        ok &= Resolve(ElemSetContentString, "?SetContentString@Element@DirectUI@@QEAAJPEBG@Z");
        Resolve(ElemGetContentAlign, "?GetContentAlign@Element@DirectUI@@QEAAHXZ", false);
        Resolve(ElemSetContentAlign, "?SetContentAlign@Element@DirectUI@@QEAAJH@Z", false);
        Resolve(ElemSetVisible, "?SetVisible@Element@DirectUI@@QEAAJ_N@Z", false);
        Resolve(ElemSetLayoutPos, "?SetLayoutPos@Element@DirectUI@@QEAAJH@Z", false);
        Resolve(ElemSetAlpha, "?SetAlpha@Element@DirectUI@@QEAAJH@Z", false);
        Resolve(ElemSetClass, "?SetClass@Element@DirectUI@@QEAAJPEBG@Z", false);
        Resolve(ElemSetEnabled, "?SetEnabled@Element@DirectUI@@QEAAJ_N@Z", false);
        Resolve(ElemSetActive, "?SetActive@Element@DirectUI@@QEAAJH@Z", false);
        ok &= Resolve(ElemEndDefer, "?EndDefer@Element@DirectUI@@QEAAXK@Z");
        ok &= Resolve(ElemAddListener, "?AddListener@Element@DirectUI@@QEAAJPEAUIElementListener@2@@Z");
        ok &= Resolve(ElemRemoveListener, "?RemoveListener@Element@DirectUI@@QEAAXPEAUIElementListener@2@@Z");
        ok &= Resolve(ElemDestroy, "?Destroy@Element@DirectUI@@QEAAJ_N@Z");
        ok &= Resolve(ElemAdd, "?Add@Element@DirectUI@@QEAAJPEAV12@@Z");
        Resolve(ElemRemove, "?Remove@Element@DirectUI@@QEAAJPEAV12@@Z", false);
        Resolve(ElemInsert, "?Insert@Element@DirectUI@@QEAAJPEAV12@I@Z", false);
        Resolve(ElemGetChildren, "?GetChildren@Element@DirectUI@@QEAAPEAV?$DynamicArray@PEAVElement@DirectUI@@$0A@@2@PEAPEAVValue@2@@Z", false);
        Resolve(ElemGetLayoutPos, "?GetLayoutPos@Element@DirectUI@@QEAAHXZ", false);
        Resolve(ElemGetAlpha, "?GetAlpha@Element@DirectUI@@QEAAHXZ", false);
        Resolve(ElemGetVisible, "?GetVisible@Element@DirectUI@@QEAA_NXZ", false);
        Resolve(ElemGetWidth, "?GetWidth@Element@DirectUI@@QEAAHXZ", false);
        Resolve(ElemGetHeight, "?GetHeight@Element@DirectUI@@QEAAHXZ", false);
        Resolve(ElemSetHeight, "?SetHeight@Element@DirectUI@@QEAAJH@Z", false);
        Resolve(ElemSetWidth, "?SetWidth@Element@DirectUI@@QEAAJH@Z", false);
        Resolve(ElemSetX, "?SetX@Element@DirectUI@@QEAAJH@Z", false);
        Resolve(ElemSetY, "?SetY@Element@DirectUI@@QEAAJH@Z", false);
        Resolve(ElemGetRootRelativeBounds, "?GetRootRelativeBounds@Element@DirectUI@@QEAAJPEAUtagRECT@@@Z", false);
        Resolve(ValueRelease, "?Release@Value@DirectUI@@QEAAXXZ", false);
        Resolve(ElemGetLocation, "?GetLocation@Element@DirectUI@@QEAAPEBUtagPOINT@@PEAPEAVValue@2@@Z", false);
        Resolve(ElemGetExtent, "?GetExtent@Element@DirectUI@@QEAAPEBUtagSIZE@@PEAPEAVValue@2@@Z", false);

        Resolve(TouchButtonClick, "?Click@TouchButton@DirectUI@@SA?AVUID@@XZ", false);
        Resolve(ButtonClick, "?Click@Button@DirectUI@@SA?AVUID@@XZ", false);
        Resolve(TouchSliderUpdated, "?SliderUpdated@TouchSlider@DirectUI@@SA?AVUID@@XZ", false);
        Resolve(SliderSetValue, "?SetThumbValue@TouchSlider@DirectUI@@QEAAXH_N@Z", false);
        Resolve(SliderGetValue, "?GetThumbValue@TouchSlider@DirectUI@@QEAAHXZ", false);
        Resolve(SliderSetContinuous, "?SetFireContinuousSliderEvent@TouchSlider@DirectUI@@QEAAX_N@Z", false);
        Resolve(SliderSetIsContinuous, "?SetIsContinuous@TouchSlider@DirectUI@@QEAAJ_N@Z", false);
        Resolve(SliderSetRespondToScroll, "?SetRespondToMouseScroll@TouchSlider@DirectUI@@QEAAX_N@Z", false);
        Resolve(SliderThumbPosProp, "?ThumbPositionProp@TouchSlider@DirectUI@@SAPEBUPropertyInfo@2@XZ", false);
        Resolve(SliderSetRange, "?SetRangeMinAndRangeMax@TouchSlider@DirectUI@@QEAAXHH@Z", false);
        Resolve(SliderGetRangeMin, "?GetRangeMin@TouchSlider@DirectUI@@QEAAHXZ", false);
        Resolve(SliderGetRangeMax, "?GetRangeMax@TouchSlider@DirectUI@@QEAAHXZ", false);
        Resolve(SliderSetStepCount, "?SetStepCount@TouchSlider@DirectUI@@QEAAXH@Z", false);
        Resolve(SliderFireOnRelease, "?FireEventOnMouseOrPointerRelease@TouchSlider@DirectUI@@QEAAXXZ", false);
        Resolve(SliderSetRespectLangDir, "?SetRespectLanguageDirection@TouchSlider@DirectUI@@QEAAX_N@Z", false);
        Resolve(TouchSliderReleased, "?MouseOrPointerReleased@TouchSlider@DirectUI@@SA?AVUID@@XZ", false);
        Resolve(ValueCreateGraphicBmp, "?CreateGraphic@Value@DirectUI@@SAPEAV12@PEAUHBITMAP__@@EI_N11@Z", false);
        Resolve(ValueCreateGraphicIcon, "?CreateGraphic@Value@DirectUI@@SAPEAV12@PEAUHICON__@@_N11@Z", false);
        Resolve(ElemContentProp, "?ContentProp@Element@DirectUI@@SAPEBUPropertyInfo@2@XZ", false);
        Resolve(ElemSetValue, "?SetValue@Element@DirectUI@@QEAAJPEBUPropertyInfo@2@HPEAVValue@2@@Z", false);
        Resolve(RegisterTouchButton, "?Register@TouchButton@DirectUI@@SAJXZ", false);
        Resolve(RegisterRichText, "?Register@RichText@DirectUI@@SAJXZ", false);
        Resolve(RegisterTouchSlider, "?Register@TouchSlider@DirectUI@@SAJXZ", false);
        Resolve(RegisterTouchSwitch, "?Register@TouchSwitch@DirectUI@@SAJXZ", false);
        Resolve(RegisterTouchCheckBox, "?Register@TouchCheckBox@DirectUI@@SAJXZ", false);
        Resolve(RegisterTouchEdit2, "?Register@TouchEdit2@DirectUI@@SAJXZ", false);
        Resolve(SwitchGetValue, "?GetToggleValue@TouchSwitch@DirectUI@@QEAAHXZ", false);
        Resolve(SwitchSetValue, "?SetToggleValue@TouchSwitch@DirectUI@@QEAAXH@Z", false);
        Resolve(SwitchSetOnOffText, "?SetOnOffText@TouchSwitch@DirectUI@@QEAAXPEBG0@Z", false);
        Resolve(CheckBoxGetState, "?GetCheckedState@TouchCheckBox@DirectUI@@QEAA?AW4CheckedStateFlags@2@XZ", false);
        Resolve(CheckBoxSetState, "?SetCheckedState@TouchCheckBox@DirectUI@@QEAAJW4CheckedStateFlags@2@@Z", false);
        Resolve(EditGetContent, "?GetContentStringAsDisplayed@TouchEditBase@DirectUI@@UEAAPEBGPEAPEAVValue@2@@Z", false);
        Resolve(EditSetPromptText, "?SetPromptText@TouchEdit2@DirectUI@@QEAAJPEBG@Z", false);
        Resolve(EditSetPasswordChar, "?SetPasswordCharacter@TouchEditBase@DirectUI@@QEAAJH@Z", false);
        Resolve(EditSetPasswordReveal, "?SetPasswordRevealMode@TouchEdit2@DirectUI@@QEAAJW4TouchEditPasswordRevealMode@2@@Z", false);
        Resolve(InitProcessPriv, "InitProcessPriv", false);
        Resolve(UnInitProcessPriv, "UnInitProcessPriv", false);
        Resolve(InitThread, "InitThread", false);
        Resolve(UnInitThread, "UnInitThread", false);
        Resolve(RegisterPVL, "RegisterPVLBehaviorFactory", false);
        Resolve(ElemGetDisplayNode, "?GetDisplayNode@Element@DirectUI@@QEAAPEAUHGADGET__@@XZ", false);
        Resolve(NativeHostCreate, "?Create@NativeHWNDHost@DirectUI@@SAJPEBGPEAUHWND__@@PEAUHICON__@@HHHHHHIPEAPEAV12@@Z", false);
        Resolve(NativeHostCreateWithClass, "?Create@NativeHWNDHost@DirectUI@@SAJPEBG0PEAUHWND__@@PEAUHICON__@@HHHHHHPEAUHINSTANCE__@@IPEAPEAV12@@Z", false);
        Resolve(NativeHostHost, "?Host@NativeHWNDHost@DirectUI@@QEAAXPEAVElement@2@@Z", false);
        Resolve(NativeHostShowWindow, "?ShowWindow@NativeHWNDHost@DirectUI@@QEAAXH@Z", false);
        Resolve(NativeHostDestroyWindow, "?DestroyWindow@NativeHWNDHost@DirectUI@@QEAAXXZ", false);
        Resolve(NativeHostGetHwnd, "?GetHWND@NativeHWNDHost@DirectUI@@QEAAPEAUHWND__@@XZ", false);
        Resolve(HwndElementCreate, "?Create@HWNDElement@DirectUI@@SAJPEAUHWND__@@_NIPEAVElement@2@PEAKPEAPEAV42@@Z", false);
        Resolve(TouchHwndElementCreate, "?Create@TouchHWNDElement@DirectUI@@SAJPEAUHWND__@@_NIPEAVElement@2@PEAKPEAPEAV42@@Z", false);
        Resolve(RegisterTouchHwndElement, "?Register@TouchHWNDElement@DirectUI@@SAJXZ", false);
        Resolve(RegisterHwndElement, "?Register@HWNDElement@DirectUI@@SAJXZ", false);
        Resolve(TouchHwndUsePerMonitorScaling, "?UsePerMonitorScaling@TouchHWNDElement@DirectUI@@QEAAXPEAUHMONITOR__@@@Z", false);
        Resolve(HwndElementGetHwnd, "?GetHWND@HWNDElement@DirectUI@@UEAAPEAUHWND__@@XZ", false);
        Resolve(ElemSetKeyFocus, "?SetKeyFocus@Element@DirectUI@@UEAAXXZ", false);

        if (!ok) return false;
        if (initProcessIfNeeded) {
            if (InitProcessPriv) {
                HMODULE hProc = GetModuleHandleW(nullptr);
                HRESULT hrInit = InitProcessPriv(14, hProc, 1, true, true);
                ownDuiProcess = SUCCEEDED(hrInit);
                if (ownDuiProcess) initProcessMod = hProc;
                else LogHResult(L"DuiApi::Load: InitProcessPriv", hrInit);
            }
            if (InitThread) {
                HRESULT hrThr = InitThread(2);
                ownDuiThread = SUCCEEDED(hrThr);
                if (!ownDuiThread) LogHResult(L"DuiApi::Load: InitThread", hrThr);
            }
            if (RegisterPVL) {
                HRESULT hrPvl = RegisterPVL();
                ModLog(L"DuiApi::Load: RegisterPVLBehaviorFactory -> hr=0x%08X", static_cast<unsigned>(hrPvl));
            }
            // Register all built-in DirectUI controls exported by dui70.dll (?Register@*@DirectUI@@SAJXZ)
            // so Windows.UI.Immersive.dll CCharmWindow and ressheet(ImmersiveStyles) resolve every class.
            if (hDui) {
                auto* base = reinterpret_cast<const unsigned char*>(hDui);
                auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
                if (dos->e_magic == IMAGE_DOS_SIGNATURE) {
                    auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
                    if (nt->Signature == IMAGE_NT_SIGNATURE) {
                        const auto& expDirRef = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
                        if (expDirRef.VirtualAddress && expDirRef.Size) {
                            auto* expDir = reinterpret_cast<const IMAGE_EXPORT_DIRECTORY*>(base + expDirRef.VirtualAddress);
                            auto* names = reinterpret_cast<const DWORD*>(base + expDir->AddressOfNames);
                            auto* ords = reinterpret_cast<const WORD*>(base + expDir->AddressOfNameOrdinals);
                            auto* funcs = reinterpret_cast<const DWORD*>(base + expDir->AddressOfFunctions);
                            int regCount = 0;
                            for (DWORD i = 0; i < expDir->NumberOfNames; ++i) {
                                const char* nm = reinterpret_cast<const char*>(base + names[i]);
                                size_t len = strlen(nm);
                                constexpr char kPrefix[] = "?Register@";
                                constexpr char kSuffix[] = "@DirectUI@@SAJXZ";
                                if (len > (sizeof(kPrefix) - 1) + (sizeof(kSuffix) - 1) &&
                                    memcmp(nm, kPrefix, sizeof(kPrefix) - 1) == 0 &&
                                    memcmp(nm + len - (sizeof(kSuffix) - 1), kSuffix, sizeof(kSuffix) - 1) == 0) {
                                    DWORD rva = funcs[ords[i]];
                                    if (rva < expDirRef.VirtualAddress || rva >= expDirRef.VirtualAddress + expDirRef.Size) {
                                        auto fn = reinterpret_cast<FnRegisterControl>(const_cast<unsigned char*>(base + rva));
                                        if (SUCCEEDED(fn())) ++regCount;
                                    }
                                }
                            }
                            ModLog(L"DuiApi::Load: registered %d DirectUI control classes from dui70.dll", regCount);
                        }
                    }
                }
            }
        }
        if (RegisterRichText) RegisterRichText();
        if (RegisterTouchButton) RegisterTouchButton();
        if (RegisterTouchSlider) RegisterTouchSlider();
        if (RegisterTouchSwitch) RegisterTouchSwitch();
        if (RegisterTouchCheckBox) RegisterTouchCheckBox();
        if (RegisterTouchEdit2) RegisterTouchEdit2();
        if (TouchButtonClick) TouchButtonClick(&uidTouchButtonClick);
        if (ButtonClick) ButtonClick(&uidButtonClick);
        if (TouchSliderUpdated) TouchSliderUpdated(&uidTouchSliderUpdated);
        if (TouchSliderReleased) TouchSliderReleased(&uidTouchSliderReleased);
        ModLog(L"TouchSlider exports: set=%p get=%p range=%p step=%p cont=%p isCont=%p prop=%p upd=%p rel=%p",
               reinterpret_cast<void*>(SliderSetValue), reinterpret_cast<void*>(SliderGetValue),
               reinterpret_cast<void*>(SliderSetRange), reinterpret_cast<void*>(SliderSetStepCount),
               reinterpret_cast<void*>(SliderSetContinuous), reinterpret_cast<void*>(SliderSetIsContinuous),
               reinterpret_cast<void*>(SliderThumbPosProp), uidTouchSliderUpdated.ptr, uidTouchSliderReleased.ptr);
        loaded = true;
        return true;
    }

    bool IsClickEvent(const DuiEvent* ev) const {
        if (!ev) return false;
        return (uidTouchButtonClick.ptr && ev->uidType.ptr == uidTouchButtonClick.ptr) ||
               (uidButtonClick.ptr && ev->uidType.ptr == uidButtonClick.ptr);
    }

    bool IsSliderEvent(const DuiEvent* ev) const {
        if (!ev) return false;
        return (uidTouchSliderUpdated.ptr && ev->uidType.ptr == uidTouchSliderUpdated.ptr) ||
               (uidTouchSliderReleased.ptr && ev->uidType.ptr == uidTouchSliderReleased.ptr);
    }
};

DuiApi g_dui;

void DuiXmlErrorCb(const wchar_t* err, const wchar_t* token, int line, void*) {
    ModLog(L"DUIXmlParser error (line %d): %s [token=%s]",
           line, err ? err : L"", token ? token : L"");
}

void LogDuiChildren(const wchar_t* tag, void* peParent) {
    if (!peParent || !g_dui.ElemGetChildren || !g_dui.ValueRelease) return;
    void* pVal = nullptr;
    void* arr = g_dui.ElemGetChildren(peParent, &pVal);
    std::wstring summary;
    unsigned int count = 0;
    if (arr) {
        unsigned int header = *reinterpret_cast<unsigned int*>(arr);
        count = header & 0x0FFFFFFFu;
        void** items = (header & 0x10000000u)
            ? *reinterpret_cast<void***>(reinterpret_cast<unsigned char*>(arr) + 8)
            : reinterpret_cast<void**>(reinterpret_cast<unsigned char*>(arr) + 8);
        unsigned int limit = count < 10 ? count : 10;
        for (unsigned int i = 0; i < limit; ++i) {
            void* ch = items[i];
            if (!ch) continue;
            ATOM id = g_dui.ElemGetID ? g_dui.ElemGetID(ch) : 0;
            wchar_t atomName[64]{};
            if (id) GetAtomNameW(id, atomName, 64);
            int lp = g_dui.ElemGetLayoutPos ? g_dui.ElemGetLayoutPos(ch) : -99;
            int vis = (g_dui.ElemGetVisible && g_dui.ElemGetVisible(ch)) ? 1 : 0;
            int w = g_dui.ElemGetWidth ? g_dui.ElemGetWidth(ch) : -1;
            int h = g_dui.ElemGetHeight ? g_dui.ElemGetHeight(ch) : -1;
            wchar_t buf[160]{};
            swprintf_s(buf, L"[%u:%s lp=%d v=%d %dx%d] ", i, atomName[0] ? atomName : L"?", lp, vis, w, h);
            summary += buf;
        }
    }
    if (pVal) g_dui.ValueRelease(pVal);
    int pw = g_dui.ElemGetWidth ? g_dui.ElemGetWidth(peParent) : -1;
    int ph = g_dui.ElemGetHeight ? g_dui.ElemGetHeight(peParent) : -1;
    int plp = g_dui.ElemGetLayoutPos ? g_dui.ElemGetLayoutPos(peParent) : -99;
    ModLog(L"%s: parent=%p(lp=%d %dx%d) children=%u %s", tag, peParent, plp, pw, ph, count, summary.c_str());
}

void* CreateDuiFragmentInto(void* peParent, const std::wstring& xml, const wchar_t* resId, bool /*insertFirst*/ = false) {
    if (!g_dui.Load()) return nullptr;
    void* parser = nullptr;
    HRESULT hr = g_dui.ParserCreate(&parser, nullptr, nullptr, DuiXmlErrorCb, nullptr);
    if (FAILED(hr) || !parser) {
        LogHResult(L"DUIXmlParser::Create", hr);
        return nullptr;
    }
    HINSTANCE hInst = GetModuleHandleW(L"twinui.dll");
    if (!hInst) hInst = GetModuleHandleW(nullptr);
    hr = g_dui.ParserSetXML(parser, xml.c_str(), hInst, hInst);
    if (FAILED(hr)) {
        LogHResult(L"DUIXmlParser::SetXML", hr);
        g_dui.ParserDestroy(parser);
        return nullptr;
    }
    unsigned long deferCookie = 0;
    void* created = nullptr;
    // Pass peParent directly so DUIXmlParser attaches inside peParent's deferral/sheet/host context.
    // Do NOT force ElemSetVisible(created, true) before SettingsUI::Show transitions eSettingsPane 0->1.
    hr = g_dui.ParserCreateElement(parser, resId, nullptr, peParent, &deferCookie, &created);
    if (SUCCEEDED(hr) && created) {
        if (peParent && g_dui.ElemAdd) {
            void* curParent = g_dui.ElemGetParent ? g_dui.ElemGetParent(created) : nullptr;
            if (curParent != peParent) {
                HRESULT addHr = g_dui.ElemAdd(peParent, created);
                if (FAILED(addHr)) LogHResult(L"Element::Add", addHr);
            }
        }
        if (deferCookie) g_dui.ElemEndDefer(created, deferCookie);
        if (peParent) LogDuiChildren(resId, peParent);
    } else if (FAILED(hr)) {
        LogHResult(L"DUIXmlParser::CreateElement", hr);
    }
    g_dui.ParserDestroy(parser);
    return created;
}
// ---------------------------------------------------------------------------
// Real Windows Backends (Volume, Brightness, Network, Notifications, Power,
// Keyboard, Display Projection, Printers, Screenshot)
// ---------------------------------------------------------------------------

// --- Volume (Core Audio) ---
bool GetMasterVolume(int& outPct, bool& outMuted) {
    outPct = 50;
    outMuted = false;
    IMMDeviceEnumerator* pEnum = nullptr;
    HRESULT hr = CoCreateInstance(
        __uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
        __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(&pEnum));
    if (FAILED(hr) || !pEnum) return false;
    IMMDevice* pDev = nullptr;
    hr = pEnum->GetDefaultAudioEndpoint(eRender, eConsole, &pDev);
    pEnum->Release();
    if (FAILED(hr) || !pDev) return false;
    IAudioEndpointVolume* pVol = nullptr;
    hr = pDev->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&pVol));
    pDev->Release();
    if (FAILED(hr) || !pVol) return false;
    float scalar = 0.0f;
    BOOL muted = FALSE;
    bool ok = SUCCEEDED(pVol->GetMasterVolumeLevelScalar(&scalar)) && SUCCEEDED(pVol->GetMute(&muted));
    pVol->Release();
    if (ok) {
        outPct = static_cast<int>(scalar * 100.0f + 0.5f);
        if (outPct < 0) outPct = 0;
        if (outPct > 100) outPct = 100;
        outMuted = (muted != FALSE);
    }
    return ok;
}

bool SetMasterVolume(int pct, int muteToggle /* -1 keep, 0 unmute, 1 mute, 2 toggle */) {
    IMMDeviceEnumerator* pEnum = nullptr;
    HRESULT hr = CoCreateInstance(
        __uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
        __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(&pEnum));
    if (FAILED(hr) || !pEnum) return false;
    IMMDevice* pDev = nullptr;
    hr = pEnum->GetDefaultAudioEndpoint(eRender, eConsole, &pDev);
    pEnum->Release();
    if (FAILED(hr) || !pDev) return false;
    IAudioEndpointVolume* pVol = nullptr;
    hr = pDev->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&pVol));
    pDev->Release();
    if (FAILED(hr) || !pVol) return false;
    if (pct >= 0) {
        if (pct > 100) pct = 100;
        pVol->SetMasterVolumeLevelScalar(static_cast<float>(pct) / 100.0f, nullptr);
    }
    if (muteToggle == 0) {
        pVol->SetMute(FALSE, nullptr);
    } else if (muteToggle == 1) {
        pVol->SetMute(TRUE, nullptr);
    } else if (muteToggle == 2) {
        BOOL cur = FALSE;
        if (SUCCEEDED(pVol->GetMute(&cur))) pVol->SetMute(!cur, nullptr);
    }
    pVol->Release();
    return true;
}

// --- Brightness (Laptop \\.\LCD IOCTL + DDC/CI dxva2.dll) ---
#ifndef IOCTL_VIDEO_QUERY_DISPLAY_BRIGHTNESS
#define IOCTL_VIDEO_QUERY_DISPLAY_BRIGHTNESS CTL_CODE(FILE_DEVICE_VIDEO, 0x126, METHOD_BUFFERED, FILE_ANY_ACCESS)
#define IOCTL_VIDEO_SET_DISPLAY_BRIGHTNESS   CTL_CODE(FILE_DEVICE_VIDEO, 0x127, METHOD_BUFFERED, FILE_ANY_ACCESS)
#endif
struct DisplayBrightnessBuf {
    UCHAR ucDisplayPolicy;
    UCHAR ucACBrightness;
    UCHAR ucDCBrightness;
};

struct PhysicalMonitorStub {
    HANDLE hPhysicalMonitor;
    WCHAR szPhysicalMonitorDescription[128];
};

bool GetBrightnessState(int& outPct, bool& outAvailable) {
    outPct = 50;
    outAvailable = false;
    HANDLE hLcd = CreateFileW(L"\\\\.\\LCD", GENERIC_READ | GENERIC_WRITE,
                              FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (hLcd != INVALID_HANDLE_VALUE) {
        DisplayBrightnessBuf db{};
        DWORD ret = 0;
        if (DeviceIoControl(hLcd, IOCTL_VIDEO_QUERY_DISPLAY_BRIGHTNESS, nullptr, 0, &db, sizeof(db), &ret, nullptr)) {
            SYSTEM_POWER_STATUS sps{};
            bool onAc = (GetSystemPowerStatus(&sps) && sps.ACLineStatus == 1);
            outPct = onAc ? db.ucACBrightness : db.ucDCBrightness;
            if (outPct > 100) outPct = 100;
            outAvailable = true;
            CloseHandle(hLcd);
            return true;
        }
        CloseHandle(hLcd);
    }
    HMODULE hDxva = LoadLibraryW(L"dxva2.dll");
    if (hDxva) {
        using FnGetNum = BOOL(WINAPI*)(HMONITOR, LPDWORD);
        using FnGetPhys = BOOL(WINAPI*)(HMONITOR, DWORD, PhysicalMonitorStub*);
        using FnGetBrt = BOOL(WINAPI*)(HANDLE, LPDWORD, LPDWORD, LPDWORD);
        using FnDestPhys = BOOL(WINAPI*)(DWORD, PhysicalMonitorStub*);
        auto pGetNum = reinterpret_cast<FnGetNum>(GetProcAddress(hDxva, "GetNumberOfPhysicalMonitorsFromHMONITOR"));
        auto pGetPhys = reinterpret_cast<FnGetPhys>(GetProcAddress(hDxva, "GetPhysicalMonitorsFromHMONITOR"));
        auto pGetBrt = reinterpret_cast<FnGetBrt>(GetProcAddress(hDxva, "GetMonitorBrightness"));
        auto pDest = reinterpret_cast<FnDestPhys>(GetProcAddress(hDxva, "DestroyPhysicalMonitors"));
        if (pGetNum && pGetPhys && pGetBrt && pDest) {
            HMONITOR hMon = MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
            DWORD count = 0;
            if (pGetNum(hMon, &count) && count > 0) {
                std::vector<PhysicalMonitorStub> mons(count);
                if (pGetPhys(hMon, count, mons.data())) {
                    DWORD mn = 0, cur = 0, mx = 0;
                    if (pGetBrt(mons[0].hPhysicalMonitor, &mn, &cur, &mx) && mx > mn) {
                        outPct = static_cast<int>(((cur - mn) * 100) / (mx - mn));
                        outAvailable = true;
                    }
                    pDest(count, mons.data());
                }
            }
        }
        FreeLibrary(hDxva);
    }
    return outAvailable;
}

bool SetBrightnessPct(int pct) {
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    HANDLE hLcd = CreateFileW(L"\\\\.\\LCD", GENERIC_READ | GENERIC_WRITE,
                              FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (hLcd != INVALID_HANDLE_VALUE) {
        DisplayBrightnessBuf db{};
        db.ucDisplayPolicy = 3; // both AC & DC
        db.ucACBrightness = static_cast<UCHAR>(pct);
        db.ucDCBrightness = static_cast<UCHAR>(pct);
        DWORD ret = 0;
        BOOL ok = DeviceIoControl(hLcd, IOCTL_VIDEO_SET_DISPLAY_BRIGHTNESS, &db, sizeof(db), nullptr, 0, &ret, nullptr);
        CloseHandle(hLcd);
        if (ok) return true;
    }
    HMODULE hDxva = LoadLibraryW(L"dxva2.dll");
    bool ok = false;
    if (hDxva) {
        using FnGetNum = BOOL(WINAPI*)(HMONITOR, LPDWORD);
        using FnGetPhys = BOOL(WINAPI*)(HMONITOR, DWORD, PhysicalMonitorStub*);
        using FnGetBrt = BOOL(WINAPI*)(HANDLE, LPDWORD, LPDWORD, LPDWORD);
        using FnSetBrt = BOOL(WINAPI*)(HANDLE, DWORD);
        using FnDestPhys = BOOL(WINAPI*)(DWORD, PhysicalMonitorStub*);
        auto pGetNum = reinterpret_cast<FnGetNum>(GetProcAddress(hDxva, "GetNumberOfPhysicalMonitorsFromHMONITOR"));
        auto pGetPhys = reinterpret_cast<FnGetPhys>(GetProcAddress(hDxva, "GetPhysicalMonitorsFromHMONITOR"));
        auto pGetBrt = reinterpret_cast<FnGetBrt>(GetProcAddress(hDxva, "GetMonitorBrightness"));
        auto pSetBrt = reinterpret_cast<FnSetBrt>(GetProcAddress(hDxva, "SetMonitorBrightness"));
        auto pDest = reinterpret_cast<FnDestPhys>(GetProcAddress(hDxva, "DestroyPhysicalMonitors"));
        if (pGetNum && pGetPhys && pGetBrt && pSetBrt && pDest) {
            HMONITOR hMon = MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
            DWORD count = 0;
            if (pGetNum(hMon, &count) && count > 0) {
                std::vector<PhysicalMonitorStub> mons(count);
                if (pGetPhys(hMon, count, mons.data())) {
                    DWORD mn = 0, cur = 0, mx = 0;
                    if (pGetBrt(mons[0].hPhysicalMonitor, &mn, &cur, &mx) && mx > mn) {
                        DWORD target = mn + ((mx - mn) * static_cast<DWORD>(pct)) / 100;
                        ok = (pSetBrt(mons[0].hPhysicalMonitor, target) != FALSE);
                    }
                    pDest(count, mons.data());
                }
            }
        }
        FreeLibrary(hDxva);
    }
    return ok;
}

// --- Network (INetworkListManager) ---
struct NetworkSummary {
    bool connected = false;
    std::wstring label = L"Network";
};

NetworkSummary GetNetworkSummary() {
    NetworkSummary ns;
    INetworkListManager* pNlm = nullptr;
    HRESULT hr = CoCreateInstance(
        CLSID_NetworkListManager, nullptr, CLSCTX_ALL,
        IID_INetworkListManager, reinterpret_cast<void**>(&pNlm));
    if (FAILED(hr) || !pNlm) return ns;

    VARIANT_BOOL isConn = VARIANT_FALSE;
    if (SUCCEEDED(pNlm->IsConnected(&isConn)) && isConn == VARIANT_TRUE) {
        ns.connected = true;
        ns.label = L"Connected";
        IEnumNetworks* pEnum = nullptr;
        if (SUCCEEDED(pNlm->GetNetworks(NLM_ENUM_NETWORK_CONNECTED, &pEnum)) && pEnum) {
            INetwork* pNet = nullptr;
            ULONG fetched = 0;
            if (SUCCEEDED(pEnum->Next(1, &pNet, &fetched)) && fetched == 1 && pNet) {
                BSTR bName = nullptr;
                if (SUCCEEDED(pNet->GetName(&bName)) && bName) {
                    if (bName[0]) ns.label = bName;
                    SysFreeString(bName);
                }
                pNet->Release();
            }
            pEnum->Release();
        }
    } else {
        ns.connected = false;
        ns.label = L"Not connected";
    }
    pNlm->Release();
    return ns;
}

// --- Notifications ---
bool GetNotificationsEnabled() {
    DWORD val = 1;
    DWORD cb = sizeof(val);
    if (RegGetValueW(
            HKEY_CURRENT_USER,
            L"Software\\Microsoft\\Windows\\CurrentVersion\\Notifications\\Settings",
            L"NOC_GLOBAL_SETTING_TOASTS_ENABLED",
            RRF_RT_REG_DWORD, nullptr, &val, &cb) == ERROR_SUCCESS) {
        return val != 0;
    }
    return true;
}

void SetNotificationsEnabled(bool enabled) {
    HKEY hKey = nullptr;
    if (RegCreateKeyExW(
            HKEY_CURRENT_USER,
            L"Software\\Microsoft\\Windows\\CurrentVersion\\Notifications\\Settings",
            0, nullptr, 0, KEY_SET_VALUE, nullptr, &hKey, nullptr) == ERROR_SUCCESS) {
        DWORD val = enabled ? 1u : 0u;
        RegSetValueExW(hKey, L"NOC_GLOBAL_SETTING_TOASTS_ENABLED", 0, REG_DWORD,
                       reinterpret_cast<const BYTE*>(&val), sizeof(val));
        RegCloseKey(hKey);
    }
}

// --- Power ---
bool EnableShutdownPrivilege() {
    HANDLE hToken = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &hToken)) {
        return false;
    }
    TOKEN_PRIVILEGES tp{};
    tp.PrivilegeCount = 1;
    tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
    bool ok = LookupPrivilegeValueW(nullptr, SE_SHUTDOWN_NAME, &tp.Privileges[0].Luid) != FALSE;
    if (ok) {
        AdjustTokenPrivileges(hToken, FALSE, &tp, 0, nullptr, nullptr);
        ok = (GetLastError() == ERROR_SUCCESS);
    }
    CloseHandle(hToken);
    return ok;
}

// --- Keyboard Layouts ---
struct KbLayoutEntry {
    HKL hkl = nullptr;
    std::wstring shortLang;
    std::wstring layoutName;
};

std::wstring GetKeyboardLayoutDisplayName(HKL hkl) {
    wchar_t klid[16]{};
    DWORD layoutId = HIWORD(reinterpret_cast<ULONG_PTR>(hkl));
    if ((layoutId & 0xF000) == 0xF000) {
        swprintf_s(klid, L"%08x", static_cast<unsigned>(LOWORD(reinterpret_cast<ULONG_PTR>(hkl))));
    } else {
        swprintf_s(klid, L"%08x", static_cast<unsigned>(layoutId));
    }
    std::wstring regPath = L"SYSTEM\\CurrentControlSet\\Control\\Keyboard Layouts\\";
    regPath += klid;
    wchar_t nameBuf[128]{};
    DWORD cb = sizeof(nameBuf);
    if (RegGetValueW(HKEY_LOCAL_MACHINE, regPath.c_str(), L"Layout Text",
                     RRF_RT_REG_SZ, nullptr, nameBuf, &cb) == ERROR_SUCCESS && nameBuf[0]) {
        return nameBuf;
    }
    LANGID lang = LOWORD(reinterpret_cast<ULONG_PTR>(hkl));
    wchar_t locName[128]{};
    if (GetLocaleInfoW(MAKELCID(lang, SORT_DEFAULT), LOCALE_SLOCALIZEDLANGUAGENAME, locName, 128) > 0) {
        return locName;
    }
    return L"Keyboard";
}

KbLayoutEntry GetCurrentKeyboardLayout() {
    KbLayoutEntry entry;
    HWND fg = GetForegroundWindow();
    DWORD tid = fg ? GetWindowThreadProcessId(fg, nullptr) : 0;
    entry.hkl = GetKeyboardLayout(tid);
    LANGID lang = LOWORD(reinterpret_cast<ULONG_PTR>(entry.hkl));
    wchar_t iso[16]{};
    if (GetLocaleInfoW(MAKELCID(lang, SORT_DEFAULT), LOCALE_SISO639LANGNAME2, iso, 16) > 0) {
        for (wchar_t* p = iso; *p; ++p) *p = static_cast<wchar_t>(towupper(*p));
        entry.shortLang = iso;
    } else {
        entry.shortLang = L"ENG";
    }
    entry.layoutName = GetKeyboardLayoutDisplayName(entry.hkl);
    return entry;
}

// --- Display Projection (QueryDisplayConfig / SetDisplayConfig) ---
enum class ProjectMode { Unknown, Internal, Clone, Extend, External };

ProjectMode GetCurrentProjectMode() {
    UINT32 paths = 0, modes = 0;
    if (GetDisplayConfigBufferSizes(QDC_DATABASE_CURRENT, &paths, &modes) != ERROR_SUCCESS || paths == 0) {
        return ProjectMode::Unknown;
    }
    std::vector<DISPLAYCONFIG_PATH_INFO> pathBuf(paths);
    std::vector<DISPLAYCONFIG_MODE_INFO> modeBuf(modes);
    DISPLAYCONFIG_TOPOLOGY_ID topo = DISPLAYCONFIG_TOPOLOGY_INTERNAL;
    if (QueryDisplayConfig(QDC_DATABASE_CURRENT, &paths, pathBuf.data(), &modes, modeBuf.data(), &topo) != ERROR_SUCCESS) {
        return ProjectMode::Unknown;
    }
    switch (topo) {
        case DISPLAYCONFIG_TOPOLOGY_INTERNAL: return ProjectMode::Internal;
        case DISPLAYCONFIG_TOPOLOGY_CLONE:    return ProjectMode::Clone;
        case DISPLAYCONFIG_TOPOLOGY_EXTEND:   return ProjectMode::Extend;
        case DISPLAYCONFIG_TOPOLOGY_EXTERNAL: return ProjectMode::External;
        default: return ProjectMode::Unknown;
    }
}

void ApplyProjectMode(ProjectMode mode) {
    UINT32 flag = SDC_TOPOLOGY_INTERNAL;
    switch (mode) {
        case ProjectMode::Internal: flag = SDC_TOPOLOGY_INTERNAL; break;
        case ProjectMode::Clone:    flag = SDC_TOPOLOGY_CLONE; break;
        case ProjectMode::Extend:   flag = SDC_TOPOLOGY_EXTEND; break;
        case ProjectMode::External: flag = SDC_TOPOLOGY_EXTERNAL; break;
        default: return;
    }
    LONG rc = SetDisplayConfig(0, nullptr, 0, nullptr, flag | SDC_APPLY);
    if (rc == ERROR_GEN_FAILURE) {
        ModLog(L"ApplyProjectMode(mode=%d, flag=0x%X) -> rc=%ld (topology unsupported on current display configuration)",
               static_cast<int>(mode), flag, rc);
    } else {
        ModLog(L"ApplyProjectMode(mode=%d, flag=0x%X) -> rc=%ld", static_cast<int>(mode), flag, rc);
    }
}

bool SetDisplaySwitchIconOnElement(void* el, UINT iconResId) {
    if (!el || !g_dui.ValueCreateGraphicIcon || !g_dui.ElemContentProp || !g_dui.ElemSetValue) {
        return false;
    }
    HMODULE hDs = LoadLibraryExW(
        L"DisplaySwitch.exe", nullptr, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!hDs) return false;
    UINT dpi = 96;
    if (HMODULE hUser = GetModuleHandleW(L"user32.dll")) {
        using FnGetDpiForSystem = UINT(WINAPI*)();
        if (auto pDpi = reinterpret_cast<FnGetDpiForSystem>(GetProcAddress(hUser, "GetDpiForSystem"))) {
            UINT d = pDpi();
            if (d >= 96) dpi = d;
        }
    }
    int iconPx = MulDiv(90, static_cast<int>(dpi), 96);
    HICON hIcon = static_cast<HICON>(LoadImageW(
        hDs, MAKEINTRESOURCEW(iconResId), IMAGE_ICON, iconPx, iconPx, LR_DEFAULTCOLOR));
    FreeLibrary(hDs);
    if (!hIcon) return false;
    ICONINFO ii{};
    if (GetIconInfo(hIcon, &ii)) {
        BITMAP bm{};
        if (ii.hbmColor && GetObjectW(ii.hbmColor, sizeof(bm), &bm)) {
            ModLog(L"DisplaySwitch(Icon): res=%u req=%dpx dpi=%u got=%ldx%ld", iconResId, iconPx, dpi, bm.bmWidth, bm.bmHeight);
        }
        if (ii.hbmColor) DeleteObject(ii.hbmColor);
        if (ii.hbmMask) DeleteObject(ii.hbmMask);
    }
    void* pv = g_dui.ValueCreateGraphicIcon(hIcon, false, false, true);
    if (!pv) {
        DestroyIcon(hIcon);
        return false;
    }
    HRESULT hr = g_dui.ElemSetValue(el, g_dui.ElemContentProp(), 1, pv);
    if (g_dui.ValueRelease) g_dui.ValueRelease(pv);
    return SUCCEEDED(hr);
}

// ---------------------------------------------------------------------------
// 1. SETTINGS CHARM: Native In-Host Six-Pack + Change PC Settings
// ---------------------------------------------------------------------------
static const unsigned char kWin8Icon_NetOn[256] = {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xa8,0x02,0x00,0x00,0x00,0x00,0x00,0x00,0xa8,0x02,0x00,0x00,0x00,0x00,0x00,0x00,0xa8,0x02,0x00,0x00,0x00,0x00,0x00,0x00,0xa8,0x02,0x00,0x00,0x00,0x00,0x00,0xaa,0xa8,0x02,0x00,0x00,0x00,0x00,0x00,0xaa,0xa8,0x02,0x00,0x00,0x00,0x00,0x00,0xaa,0xa8,0x02,0x00,0x00,0x00,0x00,0x00,0xaa,0xa8,0x02,0x00,0x00,0x00,0x80,0x2a,0xaa,0xa8,0x02,0x00,0x00,0x00,0x80,0x2a,0xaa,0xa8,0x02,0x00,0x00,0x00,0x80,0x2a,0xaa,0xa8,0x02,0x00,0x00,0x00,0x80,0x2a,0xaa,0xa8,0x02,0x00,0x00,0xa0,0x8a,0x2a,0xaa,0xa8,0x02,0x00,0x00,0xa0,0x8a,0x2a,0xaa,0xa8,0x02,0x00,0x00,0xa0,0x8a,0x2a,0xaa,0xa8,0x02,0x00,0x00,0xa0,0x8a,0x2a,0xaa,0xa8,0x02,0x00,0xa8,0xa2,0x8a,0x2a,0xaa,0xa8,0x02,0x00,0xa8,0xa2,0x8a,0x2a,0xaa,0xa8,0x02,0x00,0xa8,0xa2,0x8a,0x2a,0xaa,0xa8,0x02,0x00,0xa8,0xa2,0x8a,0x2a,0xaa,0xa8,0x02,0x00,0xa8,0xa2,0x8a,0x2a,0xaa,0xa8,0x02,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00};
static const unsigned char kWin8Icon_NetOff[256] = {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x54,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x54,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x54,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x54,0x01,0x00,0x00,0x00,0x00,0x00,0x55,0x54,0x01,0x00,0x00,0x00,0x00,0x00,0x55,0x54,0x01,0x00,0x00,0x00,0x00,0x00,0x55,0x54,0x01,0x00,0x00,0x00,0x00,0x00,0x55,0x54,0x01,0x00,0x00,0x00,0x40,0x15,0x55,0x54,0x01,0x00,0x00,0x00,0x40,0x15,0x55,0x54,0x01,0x00,0x00,0x00,0x40,0x15,0x55,0x54,0x01,0x00,0x00,0x00,0x40,0x15,0x55,0x54,0x01,0x00,0x00,0x50,0x45,0x15,0x55,0x54,0x01,0x00,0x00,0x50,0x45,0x15,0x05,0x00,0x01,0x00,0x00,0x50,0x45,0x15,0xfc,0xff,0x03,0x00,0x00,0x50,0x45,0x15,0xff,0xff,0x0f,0x00,0x54,0x51,0x45,0xc5,0xfb,0xff,0x3e,0x00,0x54,0x51,0x45,0xf5,0xea,0xbf,0xfa,0x00,0x54,0x51,0x45,0xf1,0xab,0xaf,0xfe,0x00,0x54,0x51,0x45,0xf1,0xaf,0xaa,0xff,0x00,0x54,0x51,0x45,0xf1,0xbf,0xea,0xff,0x00,0x00,0x00,0x00,0xf0,0xbf,0xea,0xff,0x00,0x00,0x00,0x00,0xf0,0xaf,0xaa,0xff,0x00,0x00,0x00,0x00,0xf0,0xab,0xaf,0xfe,0x00,0x00,0x00,0x00,0xf0,0xea,0xbf,0xfa,0x00,0x00,0x00,0x00,0xc0,0xfb,0xff,0x3e,0x00,0x00,0x00,0x00,0x00,0xff,0xff,0x0f,0x00,0x00,0x00,0x00,0x00,0xfc,0xff,0x03};
static const unsigned char kWin8Icon_VolOn[256] = {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x40,0x02,0x00,0x00,0x00,0x00,0x00,0x00,0x90,0x02,0x00,0x00,0x00,0x00,0x00,0x00,0xa4,0x02,0x00,0x00,0x00,0x00,0x00,0x00,0xa9,0x02,0x10,0x00,0x00,0x00,0x00,0x40,0xaa,0x02,0xa0,0x01,0x00,0x00,0x00,0x90,0xaa,0x02,0xa4,0x06,0x00,0x00,0x00,0xa4,0xaa,0x02,0x90,0x1a,0x00,0xa8,0x0a,0xa9,0xaa,0x02,0x40,0x1a,0x00,0xa8,0x0a,0xaa,0xaa,0x02,0x06,0x69,0x00,0xa8,0x0a,0xaa,0xaa,0x42,0x0a,0x68,0x00,0xa8,0x0a,0xaa,0xaa,0x02,0x1a,0xa4,0x00,0xa8,0x0a,0xaa,0xaa,0x02,0x29,0xa4,0x00,0xa8,0x0a,0xaa,0xaa,0x02,0x28,0xa4,0x00,0xa8,0x0a,0xaa,0xaa,0x02,0x28,0xa4,0x00,0xa8,0x0a,0xaa,0xaa,0x02,0x29,0xa4,0x00,0xa8,0x0a,0xaa,0xaa,0x02,0x1a,0xa4,0x00,0xa8,0x0a,0xaa,0xaa,0x42,0x1a,0x68,0x00,0xa8,0x0a,0xaa,0xaa,0x02,0x06,0x69,0x00,0xa8,0x0a,0xa9,0xaa,0x02,0x40,0x2a,0x00,0x00,0x00,0xa4,0xaa,0x02,0x90,0x1a,0x00,0x00,0x00,0x90,0xaa,0x02,0xa4,0x06,0x00,0x00,0x00,0x40,0xaa,0x02,0xa0,0x01,0x00,0x00,0x00,0x00,0xa9,0x02,0x50,0x00,0x00,0x00,0x00,0x00,0xa4,0x02,0x00,0x00,0x00,0x00,0x00,0x00,0x90,0x02,0x00,0x00,0x00,0x00,0x00,0x00,0x40,0x02,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00};
static const unsigned char kWin8Icon_VolMute[256] = {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x80,0x02,0x00,0x00,0x00,0x00,0x00,0x00,0xa0,0x02,0x00,0x00,0x00,0x00,0x00,0x00,0xa8,0x02,0x00,0x00,0x00,0x00,0x00,0x00,0xaa,0x02,0x00,0x00,0x00,0x00,0x00,0x80,0xaa,0x02,0x00,0x00,0x00,0x00,0x00,0xa0,0xaa,0x02,0x00,0x00,0x00,0x00,0x00,0xa8,0xaa,0x02,0x10,0x00,0x00,0xa4,0x06,0xa9,0xaa,0x02,0x64,0x00,0x64,0xa8,0x0a,0xaa,0xaa,0x02,0xa9,0x01,0xa9,0xa8,0x0a,0xaa,0xaa,0x02,0xa4,0x46,0x6a,0xa8,0x0a,0xaa,0xaa,0x02,0x90,0x9a,0x1a,0xa8,0x0a,0xaa,0xaa,0x02,0x40,0xaa,0x06,0xa8,0x0a,0xaa,0xaa,0x02,0x00,0xa9,0x01,0xa8,0x0a,0xaa,0xaa,0x02,0x40,0xaa,0x06,0xa8,0x0a,0xaa,0xaa,0x02,0x90,0x9a,0x1a,0xa8,0x0a,0xaa,0xaa,0x02,0xa4,0x46,0x6a,0xa8,0x0a,0xaa,0xaa,0x02,0xa8,0x01,0xa9,0xa8,0x0a,0xaa,0xaa,0x02,0x64,0x00,0x64,0xa4,0x06,0xa9,0xaa,0x02,0x00,0x00,0x00,0x00,0x00,0xa8,0xaa,0x02,0x00,0x00,0x00,0x00,0x00,0xa0,0xaa,0x02,0x00,0x00,0x00,0x00,0x00,0x80,0xaa,0x02,0x00,0x00,0x00,0x00,0x00,0x00,0xaa,0x02,0x00,0x00,0x00,0x00,0x00,0x00,0xa8,0x02,0x00,0x00,0x00,0x00,0x00,0x00,0xa0,0x02,0x00,0x00,0x00,0x00,0x00,0x00,0x80,0x02,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00};
static const unsigned char kWin8Icon_VolOff[256] = {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x04,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x05,0x00,0x00,0x00,0x00,0x00,0x00,0x40,0x05,0x00,0x00,0x00,0x00,0x00,0x00,0x50,0x05,0x00,0x00,0x00,0x00,0x00,0x00,0x54,0x05,0x00,0x00,0x00,0x00,0x00,0x00,0x55,0x05,0x00,0x00,0x00,0x00,0x00,0x40,0x55,0x05,0x00,0x00,0x00,0x00,0x00,0x50,0x55,0x05,0x00,0x00,0x00,0x50,0x15,0x54,0x55,0x05,0x00,0x00,0x00,0x50,0x15,0x54,0x55,0x05,0x00,0x00,0x00,0x50,0x15,0x54,0x55,0x05,0x00,0x00,0x00,0x50,0x15,0x54,0x55,0x05,0x00,0x00,0x00,0x50,0x15,0x54,0x55,0x05,0x00,0x00,0x00,0x50,0x15,0x54,0x55,0x05,0x00,0x00,0x00,0x50,0x15,0x54,0x55,0x05,0x00,0x00,0x00,0x50,0x15,0x54,0x55,0x05,0x00,0x00,0x00,0x50,0x15,0x54,0x55,0x05,0x00,0x00,0x00,0x50,0x15,0x54,0x55,0x05,0x00,0x00,0x00,0x50,0x15,0x54,0x55,0x05,0x00,0x00,0x00,0x50,0x15,0x54,0x55,0x05,0x00,0x00,0x00,0x00,0x00,0x50,0x55,0x05,0x00,0x00,0x00,0x00,0x00,0x40,0x55,0x05,0x00,0x00,0x00,0x00,0x00,0x00,0x55,0x05,0x00,0x00,0x00,0x00,0x00,0x00,0x54,0x05,0x00,0x00,0x00,0x00,0x00,0x00,0x50,0x05,0x00,0x00,0x00,0x00,0x00,0x00,0x40,0x05,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x05,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x04,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00};
static const unsigned char kWin8Icon_BrtOn[256] = {0x00,0x00,0x00,0x90,0x06,0x00,0x00,0x00,0x00,0x00,0x00,0x90,0x06,0x00,0x00,0x00,0x00,0x00,0x00,0x90,0x06,0x00,0x00,0x00,0x00,0x00,0x00,0xa0,0x0a,0x00,0x00,0x00,0x00,0x19,0x00,0x50,0x05,0x00,0x64,0x00,0x00,0xaa,0x01,0x00,0x00,0x40,0xaa,0x00,0x00,0xa9,0x02,0x00,0x00,0x80,0x6a,0x00,0x00,0xa8,0x00,0x00,0x00,0x00,0x2a,0x00,0x00,0x24,0x00,0xa9,0x6a,0x00,0x18,0x00,0x00,0x00,0x90,0xaa,0xaa,0x06,0x00,0x00,0x00,0x00,0xa4,0xaa,0xaa,0x1a,0x00,0x00,0x00,0x00,0xa8,0x5a,0xa5,0x2a,0x00,0x00,0x00,0x00,0xa9,0x01,0x40,0x6a,0x00,0x00,0x00,0x00,0xaa,0x00,0x00,0xaa,0x00,0x00,0x95,0x01,0x6a,0x00,0x00,0xa9,0x40,0x56,0xaa,0x01,0x6a,0x00,0x00,0xa9,0x40,0xaa,0xaa,0x01,0x6a,0x00,0x00,0xa9,0x40,0xaa,0x95,0x01,0x6a,0x00,0x00,0xa9,0x40,0x56,0x00,0x00,0xaa,0x00,0x00,0xaa,0x00,0x00,0x00,0x00,0xa9,0x01,0x40,0x6a,0x00,0x00,0x00,0x00,0xa8,0x5a,0xa5,0x2a,0x00,0x00,0x00,0x00,0xa4,0xaa,0xaa,0x1a,0x00,0x00,0x00,0x00,0x90,0xaa,0xaa,0x06,0x00,0x00,0x00,0x24,0x00,0xa9,0x6a,0x00,0x18,0x00,0x00,0xa8,0x00,0x00,0x00,0x00,0x2a,0x00,0x00,0xa9,0x02,0x00,0x00,0x80,0x6a,0x00,0x00,0xaa,0x01,0x00,0x00,0x40,0xaa,0x00,0x00,0x19,0x00,0x50,0x05,0x00,0x64,0x00,0x00,0x00,0x00,0xa0,0x0a,0x00,0x00,0x00,0x00,0x00,0x00,0x90,0x06,0x00,0x00,0x00,0x00,0x00,0x00,0x90,0x06,0x00,0x00,0x00,0x00,0x00,0x00,0x90,0x06,0x00,0x00,0x00};
static const unsigned char kWin8Icon_BrtOff[256] = {0x00,0x00,0x00,0x50,0x05,0x00,0x00,0x00,0x00,0x00,0x00,0x50,0x05,0x00,0x00,0x00,0x00,0x00,0x00,0x50,0x05,0x00,0x00,0x00,0x00,0x00,0x00,0x50,0x05,0x00,0x00,0x00,0x00,0x15,0x00,0x50,0x05,0x00,0x54,0x00,0x00,0x55,0x00,0x00,0x00,0x00,0x55,0x00,0x00,0x55,0x01,0x00,0x00,0x40,0x55,0x00,0x00,0x54,0x00,0x00,0x00,0x00,0x15,0x00,0x00,0x10,0x00,0x55,0x55,0x00,0x04,0x00,0x00,0x00,0x40,0x55,0x55,0x01,0x00,0x00,0x00,0x00,0x50,0x55,0x55,0x05,0x00,0x00,0x00,0x00,0x54,0x55,0x55,0x15,0x00,0x00,0x00,0x00,0x55,0x01,0x40,0x55,0x00,0x00,0x00,0x00,0x55,0x00,0x00,0x55,0x00,0x00,0x55,0x01,0x55,0x00,0x00,0x55,0x40,0x55,0x55,0x01,0x55,0x00,0x00,0x55,0x40,0x55,0x55,0x01,0x55,0x00,0x00,0x55,0x40,0x55,0x55,0x01,0x55,0x00,0x00,0x55,0x40,0x55,0x00,0x00,0x55,0x00,0x00,0x55,0x00,0x00,0x00,0x00,0x55,0x01,0x40,0x55,0x00,0x00,0x00,0x00,0x54,0x55,0x55,0x15,0x00,0x00,0x00,0x00,0x50,0x55,0x55,0x05,0x00,0x00,0x00,0x00,0x40,0x55,0x55,0x01,0x00,0x00,0x00,0x10,0x00,0x55,0x55,0x00,0x04,0x00,0x00,0x54,0x00,0x00,0x00,0x00,0x15,0x00,0x00,0x55,0x01,0x00,0x00,0x40,0x55,0x00,0x00,0x55,0x00,0x00,0x00,0x00,0x55,0x00,0x00,0x15,0x00,0x50,0x05,0x00,0x54,0x00,0x00,0x00,0x00,0x50,0x05,0x00,0x00,0x00,0x00,0x00,0x00,0x50,0x05,0x00,0x00,0x00,0x00,0x00,0x00,0x50,0x05,0x00,0x00,0x00,0x00,0x00,0x00,0x50,0x05,0x00,0x00,0x00};
static const unsigned char kWin8Icon_NotifOn[256] = {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xa9,0xaa,0xaa,0xaa,0xaa,0xaa,0xaa,0x00,0xaa,0xaa,0xaa,0xaa,0xaa,0xaa,0xaa,0x01,0xaa,0xaa,0xaa,0xaa,0xaa,0xaa,0xaa,0x01,0xaa,0xaa,0xaa,0xaa,0xaa,0xaa,0xaa,0x01,0xaa,0x00,0x00,0x00,0x00,0xa4,0xaa,0x01,0xaa,0x00,0x00,0x00,0x00,0xa4,0xaa,0x01,0xaa,0xaa,0xaa,0xaa,0xaa,0xaa,0xaa,0x01,0xaa,0xaa,0xaa,0xaa,0xaa,0xaa,0xaa,0x01,0xaa,0x00,0x00,0x00,0xa0,0xaa,0xaa,0x01,0xaa,0x00,0x00,0x00,0xa0,0xaa,0xaa,0x01,0xaa,0xaa,0xaa,0xaa,0xaa,0xaa,0xaa,0x01,0xaa,0xaa,0xaa,0xaa,0xaa,0xaa,0xaa,0x01,0xaa,0x00,0x00,0x00,0x00,0xa4,0xaa,0x01,0xaa,0x00,0x00,0x00,0x00,0xa4,0xaa,0x01,0xaa,0xaa,0xaa,0xaa,0xaa,0xaa,0xaa,0x01,0xaa,0xaa,0xaa,0xaa,0xaa,0xaa,0xaa,0x01,0xaa,0xaa,0xaa,0xaa,0xaa,0xaa,0xaa,0x01,0xa9,0xaa,0xaa,0xaa,0xaa,0xaa,0xaa,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00};
static const unsigned char kWin8Icon_NotifOff[256] = {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x55,0x55,0x55,0x55,0x55,0x55,0x55,0x00,0x55,0x55,0x55,0x55,0x55,0x55,0x55,0x00,0x55,0x55,0x55,0x55,0x55,0x55,0x55,0x00,0x55,0x55,0x55,0x55,0x55,0x55,0x55,0x00,0x55,0x00,0x00,0x00,0x00,0x54,0x55,0x00,0x55,0x00,0x00,0x00,0x00,0x54,0x55,0x00,0x55,0x55,0x55,0x55,0x55,0x55,0x55,0x00,0x55,0x55,0x55,0x55,0x55,0x55,0x55,0x00,0x55,0x00,0x00,0x00,0x50,0x55,0x55,0x00,0x55,0x00,0x00,0x00,0x50,0x55,0x55,0x00,0x55,0x55,0x55,0x55,0x55,0x55,0x55,0x00,0x55,0x55,0x55,0x55,0x55,0x01,0x55,0x00,0x55,0x00,0x00,0x00,0x00,0x64,0x54,0x14,0x55,0x00,0x00,0x00,0x00,0xa9,0x01,0x69,0x55,0x55,0x55,0x55,0x15,0xa9,0x46,0x6a,0x55,0x55,0x55,0x55,0x55,0xa4,0xaa,0x1a,0x55,0x55,0x55,0x55,0x55,0x91,0xaa,0x06,0x55,0x55,0x55,0x55,0x55,0x45,0xaa,0x02,0x00,0x00,0x00,0x00,0x00,0x40,0xaa,0x02,0x00,0x00,0x00,0x00,0x00,0x90,0xaa,0x06,0x00,0x00,0x00,0x00,0x00,0xa4,0xaa,0x1a,0x00,0x00,0x00,0x00,0x00,0xa9,0x46,0x6a,0x00,0x00,0x00,0x00,0x00,0xa9,0x01,0x69,0x00,0x00,0x00,0x00,0x00,0x64,0x00,0x14,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00};
static const unsigned char kWin8Icon_Power[256] = {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x90,0x06,0x00,0x00,0x00,0x00,0x00,0x00,0xa0,0x0a,0x00,0x00,0x00,0x00,0x00,0x00,0xa0,0x0a,0x00,0x00,0x00,0x00,0x00,0x00,0xa0,0x0a,0x00,0x00,0x00,0x00,0x00,0x00,0xa0,0x0a,0x00,0x00,0x00,0x00,0x00,0x04,0xa0,0x0a,0x10,0x00,0x00,0x00,0x40,0x1a,0xa0,0x0a,0xa4,0x01,0x00,0x00,0x90,0x2a,0xa0,0x0a,0xa8,0x06,0x00,0x00,0xa4,0x2a,0xa0,0x0a,0xa8,0x1a,0x00,0x00,0xa8,0x06,0xa0,0x0a,0x90,0x2a,0x00,0x00,0xa9,0x01,0xa0,0x0a,0x40,0x6a,0x00,0x00,0xaa,0x00,0xa0,0x0a,0x00,0xaa,0x00,0x40,0x6a,0x00,0xa0,0x0a,0x00,0xa9,0x01,0x40,0x2a,0x00,0xa0,0x0a,0x00,0xa8,0x01,0x80,0x1a,0x00,0xa0,0x0a,0x00,0xa4,0x02,0x80,0x1a,0x00,0xa0,0x0a,0x00,0xa4,0x02,0x80,0x1a,0x00,0xa0,0x0a,0x00,0xa4,0x02,0x80,0x1a,0x00,0xa0,0x0a,0x00,0xa4,0x02,0x80,0x1a,0x00,0x90,0x06,0x00,0xa4,0x02,0x80,0x1a,0x00,0x00,0x00,0x00,0xa4,0x02,0x40,0x2a,0x00,0x00,0x00,0x00,0xa8,0x01,0x40,0x6a,0x00,0x00,0x00,0x00,0xa9,0x01,0x00,0xaa,0x00,0x00,0x00,0x00,0xaa,0x00,0x00,0xa9,0x01,0x00,0x00,0x40,0x6a,0x00,0x00,0xa8,0x06,0x00,0x00,0x90,0x2a,0x00,0x00,0xa4,0x6a,0x00,0x00,0xa9,0x1a,0x00,0x00,0x90,0xaa,0x56,0x95,0xaa,0x06,0x00,0x00,0x40,0xaa,0xaa,0xaa,0xaa,0x01,0x00,0x00,0x00,0xa4,0xaa,0xaa,0x1a,0x00,0x00,0x00,0x00,0x40,0xa9,0x6a,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00};

using FnAnimatedTouchButtonRegister = HRESULT(*)();
FnAnimatedTouchButtonRegister g_pAnimatedTouchButtonRegister = nullptr;
using FnSettingsButtonCreate = HRESULT(*)(const wchar_t*, const wchar_t*, void*, void*, void*, unsigned long*, void**);
FnSettingsButtonCreate g_pSettingsButtonCreate = nullptr;

HBITMAP CreateWin8Bitmap32(const unsigned char data[256]) {
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = 32;
    bi.bmiHeader.biHeight = -32;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HDC hdc = GetDC(nullptr);
    HBITMAP hbm = CreateDIBSection(hdc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (hdc) ReleaseDC(nullptr, hdc);
    if (!hbm || !bits) {
        if (hbm) DeleteObject(hbm);
        return nullptr;
    }
    auto* px = static_cast<DWORD*>(bits);
    for (int idx = 0; idx < 1024; ++idx) {
        unsigned v = (data[idx >> 2] >> ((idx & 3) * 2)) & 3u;
        if (v == 0) px[idx] = 0x00000000u;
        else if (v == 1) px[idx] = 0x6C6C6C6Cu;
        else if (v == 2) px[idx] = 0xFFFFFFFFu;
        else px[idx] = 0xFFE81123u;
    }
    return hbm;
}

bool SetWin8IconOnElement(void* el, const unsigned char data[256]) {
    if (!el || !g_dui.ElemContentProp || !g_dui.ElemSetValue) return false;
    HBITMAP hbmColor = CreateWin8Bitmap32(data);
    if (!hbmColor) return false;
    void* pv = nullptr;
    if (g_dui.ValueCreateGraphicIcon) {
        unsigned char maskBits[128]{};
        HBITMAP hbmMask = CreateBitmap(32, 32, 1, 1, maskBits);
        if (hbmMask) {
            ICONINFO ii{};
            ii.fIcon = TRUE;
            ii.hbmMask = hbmMask;
            ii.hbmColor = hbmColor;
            HICON hIcon = CreateIconIndirect(&ii);
            DeleteObject(hbmMask);
            DeleteObject(hbmColor);
            if (hIcon) {
                pv = g_dui.ValueCreateGraphicIcon(hIcon, false, false, false);
                if (!pv) DestroyIcon(hIcon);
            }
        } else {
            DeleteObject(hbmColor);
        }
    } else if (g_dui.ValueCreateGraphicBmp) {
        pv = g_dui.ValueCreateGraphicBmp(hbmColor, 7, 0, false, false, false);
        if (!pv) DeleteObject(hbmColor);
    } else {
        DeleteObject(hbmColor);
    }
    if (!pv) return false;
    HRESULT hr = g_dui.ElemSetValue(el, g_dui.ElemContentProp(), 1, pv);
    if (g_dui.ValueRelease) g_dui.ValueRelease(pv);
    return SUCCEEDED(hr);
}
class DesktopAppSettingsListener : public IDuiElementListener {
public:
    void* btnControlPanel = nullptr;
    void* btnPersonalization = nullptr;
    void* btnPcInfo = nullptr;
    void* btnHelp = nullptr;

    void OnListenerAttach(void*) override {}
    void OnListenerDetach(void*) override { delete this; }
    bool OnListenedPropertyChanging(void*, const void*, int, void*, void*) override { return true; }
    void OnListenedPropertyChanged(void*, const void*, int, void*, void*) override {}
    void OnListenedInput(void*, void*) override {}

    void OnListenedEvent(void*, DuiEvent* ev) override {
        if (!ev || !ev->peTarget || !g_dui.IsClickEvent(ev)) return;
        void* t = ev->peTarget;
        void* p = g_dui.ElemGetParent ? g_dui.ElemGetParent(t) : nullptr;
        ATOM id = g_dui.ElemGetID(t);
        if (!id && p) id = g_dui.ElemGetID(p);
        auto matchBtn = [&](void* btn, const wchar_t* atomName) {
            return (btn && (t == btn || p == btn)) || (id && id == g_dui.StrToID(atomName));
        };
        if (matchBtn(btnControlPanel, L"ctAppControlPanel")) {
            DismissActiveNativePopup();
            LaunchShellTarget(L"control.exe");
            ev->fHandled = true;
        } else if (matchBtn(btnPersonalization, L"ctAppPersonalization")) {
            DismissActiveNativePopup();
            LaunchShellTarget(L"control.exe", L"/name Microsoft.Personalization");
            ev->fHandled = true;
        } else if (matchBtn(btnPcInfo, L"ctAppPcInfo")) {
            DismissActiveNativePopup();
            LaunchShellTarget(L"control.exe", L"/name Microsoft.System");
            ev->fHandled = true;
        } else if (matchBtn(btnHelp, L"ctAppHelp")) {
            DismissActiveNativePopup();
            LaunchShellTarget(L"HelpPane.exe");
            ev->fHandled = true;
        }
    }
};
class SettingsPopupHostListener;
class SliderValueListener;

static std::atomic<ULONGLONG> g_notifRestoreTick{0};

struct IShellExperienceManagerFactory_ : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetIids(ULONG*, IID**) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetRuntimeClassName(void**) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetTrustLevel(int*) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetExperienceManager(void* hstrName, IUnknown** ppOut) = 0;
};

struct INetworkFlyoutExperienceManager_ : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetIids(ULONG*, IID**) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetRuntimeClassName(void**) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetTrustLevel(int*) = 0;
    virtual HRESULT STDMETHODCALLTYPE ShowFlyout(const RECT* prcAnchor) = 0;
    virtual HRESULT STDMETHODCALLTYPE HideFlyout() = 0;
};

bool TryOpenNativeNetworkFlyout(const RECT* prcAnchorScreen = nullptr) {
    // Tier 1: Authentic Windows 8/8.1 VAN charm flyout (van.dll!ShowVAN), if restored on host.
    HMODULE hVan = GetModuleHandleW(L"van.dll");
    if (!hVan) hVan = LoadLibraryW(L"van.dll");
    if (hVan) {
        using FnShowVAN = HRESULT(__cdecl*)(bool, bool, void*);
        auto pShowVAN = reinterpret_cast<FnShowVAN>(GetProcAddress(hVan, "ShowVAN"));
        if (!pShowVAN) {
            pShowVAN = reinterpret_cast<FnShowVAN>(GetProcAddress(hVan, "?ShowVAN@@YAJ_N0PEAUIPopupBase@@@Z"));
        }
        if (pShowVAN) {
            HRESULT hr = pShowVAN(false, false, nullptr);
            ModLog(L"TryOpenNativeNetworkFlyout: ShowVAN -> hr=0x%08X", static_cast<unsigned>(hr));
            if (SUCCEEDED(hr)) return true;
        }
    }

    // Tier 2: Native ShellExperience NetworkFlyout via ImmersiveShell -> IShellExperienceManagerFactory.
    static const GUID kClsidShellExpFactory =
        {0x2E8FCB18, 0xA0EE, 0x41AD, {0x8E, 0xF8, 0x77, 0xFB, 0x3A, 0x37, 0x0C, 0xA5}};
    static const IID kIidNetworkFlyoutMgr =
        {0xC9DDC674, 0xB44B, 0x4C67, {0x9D, 0x79, 0x2B, 0x23, 0x7D, 0x9B, 0xE0, 0x5A}};

    HMODULE hCombase = GetModuleHandleW(L"combase.dll");
    if (!hCombase) hCombase = LoadLibraryW(L"combase.dll");
    if (!hCombase) return false;

    struct HSTRING_HEADER_LOCAL {
        union { void* Reserved1; char Reserved2[24]; } Reserved;
    };
    using FnCreateStrRef = HRESULT(WINAPI*)(PCWSTR, UINT32, HSTRING_HEADER_LOCAL*, void**);
    auto pCreateStrRef = reinterpret_cast<FnCreateStrRef>(
        GetProcAddress(hCombase, "WindowsCreateStringReference"));
    if (!pCreateStrRef) return false;

    IServiceProvider_* pSP = nullptr;
    if (!GetShellSP(&pSP) || !pSP) return false;

    IShellExperienceManagerFactory_* pFactory = nullptr;
    HRESULT hr = pSP->QueryService(
        kClsidShellExpFactory, kClsidShellExpFactory, reinterpret_cast<void**>(&pFactory));
    pSP->Release();
    if (FAILED(hr) || !pFactory) {
        ModLog(L"TryOpenNativeNetworkFlyout: QueryService(ShellExperienceManagerFactory) -> 0x%08X",
               static_cast<unsigned>(hr));
        return false;
    }

    const wchar_t* kName = L"Windows.Internal.ShellExperience.NetworkFlyout";
    HSTRING_HEADER_LOCAL hdr{};
    void* hsName = nullptr;
    hr = pCreateStrRef(kName, static_cast<UINT32>(wcslen(kName)), &hdr, &hsName);
    if (FAILED(hr) || !hsName) {
        pFactory->Release();
        return false;
    }

    IUnknown* pRawMgr = nullptr;
    hr = pFactory->GetExperienceManager(hsName, &pRawMgr);
    pFactory->Release();
    if (FAILED(hr) || !pRawMgr) {
        ModLog(L"TryOpenNativeNetworkFlyout: GetExperienceManager(NetworkFlyout) -> 0x%08X",
               static_cast<unsigned>(hr));
        return false;
    }

    INetworkFlyoutExperienceManager_* pNetMgr = nullptr;
    hr = pRawMgr->QueryInterface(kIidNetworkFlyoutMgr, reinterpret_cast<void**>(&pNetMgr));
    pRawMgr->Release();
    if (FAILED(hr) || !pNetMgr) {
        ModLog(L"TryOpenNativeNetworkFlyout: QI(NetworkFlyoutExperienceManager) -> 0x%08X",
               static_cast<unsigned>(hr));
        return false;
    }

    RECT rcFallback{};
    if (!prcAnchorScreen) {
        HMONITOR hMon = MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
        MONITORINFO mi{};
        mi.cbSize = sizeof(mi);
        if (GetMonitorInfoW(hMon, &mi)) {
            rcFallback = {mi.rcWork.right - 346, mi.rcWork.bottom - 180, mi.rcWork.right, mi.rcWork.bottom};
        }
        prcAnchorScreen = &rcFallback;
    }
    hr = pNetMgr->ShowFlyout(prcAnchorScreen);
    pNetMgr->Release();
    ModLog(L"TryOpenNativeNetworkFlyout: NetworkFlyout::ShowFlyout -> hr=0x%08X",
           static_cast<unsigned>(hr));
    return SUCCEEDED(hr);
}

void ExecuteNativeSleep() {
    EnableShutdownPrivilege();
    bool isAoAc = false;
    HMODULE hPowr = LoadLibraryW(L"powrprof.dll");
    if (hPowr) {
        using FnGetPwrCaps = BOOLEAN(WINAPI*)(PSYSTEM_POWER_CAPABILITIES);
        if (auto pGetCaps = reinterpret_cast<FnGetPwrCaps>(GetProcAddress(hPowr, "GetPwrCapabilities"))) {
            SYSTEM_POWER_CAPABILITIES caps{};
            if (pGetCaps(&caps)) {
                isAoAc = (reinterpret_cast<const BYTE*>(&caps.FastSystemS4)[3] != 0);
            }
        }
        FreeLibrary(hPowr);
    }
    HMODULE hNt = GetModuleHandleW(L"ntdll.dll");
    if (isAoAc) {
        // Modern Standby (S0ix): exact kernel call used by Windows Start/ShutdownUX (ScreenOff = 73)
        using FnNtPowerInfo = LONG(NTAPI*)(ULONG, PVOID, ULONG, PVOID, ULONG);
        auto pNtPowerInfo = hNt ? reinterpret_cast<FnNtPowerInfo>(GetProcAddress(hNt, "NtPowerInformation")) : nullptr;
        LONG st = pNtPowerInfo ? pNtPowerInfo(73 /* ScreenOff */, nullptr, 0, nullptr, 0) : -1;
        ModLog(L"ExecuteNativeSleep(AoAc): NtPowerInformation(ScreenOff) -> 0x%08X", static_cast<unsigned>(st));
        if (st < 0) {
            SendNotifyMessageW(HWND_BROADCAST, WM_SYSCOMMAND, SC_MONITORPOWER, 2);
        }
        return;
    }
    using FnNtInitPower = LONG(NTAPI*)(POWER_ACTION, SYSTEM_POWER_STATE, ULONG, BOOLEAN);
    auto pNtInit = hNt ? reinterpret_cast<FnNtInitPower>(GetProcAddress(hNt, "NtInitiatePowerAction")) : nullptr;
    if (pNtInit) {
        LONG st = pNtInit(PowerActionSleep, PowerSystemSleeping1, 0, FALSE);
        ModLog(L"ExecuteNativeSleep(S3): NtInitiatePowerAction(Sleep) -> 0x%08X", static_cast<unsigned>(st));
        if (st >= 0) return;
    }
    if (HMODULE hP = LoadLibraryW(L"powrprof.dll")) {
        using FnSetSuspend = BOOLEAN(WINAPI*)(BOOLEAN, BOOLEAN, BOOLEAN);
        if (auto pSet = reinterpret_cast<FnSetSuspend>(GetProcAddress(hP, "SetSuspendState"))) {
            pSet(FALSE, FALSE, FALSE);
        }
        FreeLibrary(hP);
    }
}

void ExecuteNativeHibernate() {
    EnableShutdownPrivilege();
    HMODULE hNt = GetModuleHandleW(L"ntdll.dll");
    using FnNtInitPower = LONG(NTAPI*)(POWER_ACTION, SYSTEM_POWER_STATE, ULONG, BOOLEAN);
    auto pNtInit = hNt ? reinterpret_cast<FnNtInitPower>(GetProcAddress(hNt, "NtInitiatePowerAction")) : nullptr;
    if (pNtInit) {
        LONG st = pNtInit(PowerActionHibernate, PowerSystemHibernate, 0, FALSE);
        ModLog(L"ExecuteNativeHibernate: NtInitiatePowerAction(Hibernate) -> 0x%08X", static_cast<unsigned>(st));
        if (st >= 0) return;
    }
    if (HMODULE hP = LoadLibraryW(L"powrprof.dll")) {
        using FnSetSuspend = BOOLEAN(WINAPI*)(BOOLEAN, BOOLEAN, BOOLEAN);
        if (auto pSet = reinterpret_cast<FnSetSuspend>(GetProcAddress(hP, "SetSuspendState"))) {
            pSet(TRUE, FALSE, FALSE);
        }
        FreeLibrary(hP);
    }
}

void ExecuteNativeShutdown() {
    EnableShutdownPrivilege();
    bool fastStartup = false;
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Power", 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        DWORD type = 0, cb = sizeof(DWORD), val = 0;
        if (RegQueryValueExW(hKey, L"HiberbootEnabled", nullptr, &type, reinterpret_cast<BYTE*>(&val), &cb) == ERROR_SUCCESS && type == REG_DWORD) {
            fastStartup = (val != 0);
        }
        RegCloseKey(hKey);
    }
    if (HMODULE hAdv = GetModuleHandleW(L"advapi32.dll")) {
        using FnInitShutdown = DWORD(WINAPI*)(LPWSTR, LPWSTR, DWORD, DWORD, DWORD);
        if (auto pInit = reinterpret_cast<FnInitShutdown>(GetProcAddress(hAdv, "InitiateShutdownW"))) {
            DWORD flags = 0x00000008 /* SHUTDOWN_POWEROFF */ | (fastStartup ? 0x00000200 /* SHUTDOWN_HYBRID */ : 0);
            if (pInit(nullptr, nullptr, 0, flags, SHTDN_REASON_MAJOR_OTHER) == ERROR_SUCCESS) return;
        }
    }
    ExitWindowsEx(EWX_SHUTDOWN | EWX_POWEROFF, SHTDN_REASON_MAJOR_OTHER);
}

void ExecuteNativeRestart() {
    EnableShutdownPrivilege();
    if (HMODULE hAdv = GetModuleHandleW(L"advapi32.dll")) {
        using FnInitShutdown = DWORD(WINAPI*)(LPWSTR, LPWSTR, DWORD, DWORD, DWORD);
        if (auto pInit = reinterpret_cast<FnInitShutdown>(GetProcAddress(hAdv, "InitiateShutdownW"))) {
            if (pInit(nullptr, nullptr, 0, 0x00000004 /* SHUTDOWN_RESTART */, SHTDN_REASON_MAJOR_OTHER) == ERROR_SUCCESS) return;
        }
    }
    ExitWindowsEx(EWX_REBOOT, SHTDN_REASON_MAJOR_OTHER);
}

// Native Windows.UI.Popups.PopupMenu helper (same WinRT API used by Win8.1 CShutdownWidgetController)
namespace winrt_popup {

struct WinRtPoint { float X; float Y; };
struct WinRtRect { float X; float Y; float Width; float Height; };

struct HSTRING_HEADER_COMPAT {
    union {
        void* Reserved1;
        char Reserved2[24];
    } Reserved;
};
using HSTRING_COMPAT = void*;

struct IWinRtInspectable : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetIids(ULONG* iidCount, IID** iids) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetRuntimeClassName(HSTRING_COMPAT* className) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetTrustLevel(int* trustLevel) = 0;
};

struct IWinRtInitWithWindow : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Initialize(HWND hwnd) = 0;
};

struct IWinRtUICommand;
struct IWinRtUICommandInvokedHandler : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Invoke(IWinRtUICommand* command) = 0;
};

struct IWinRtUICommand : IWinRtInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_Label(HSTRING_COMPAT* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Label(HSTRING_COMPAT value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Invoked(IWinRtUICommandInvokedHandler** value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Invoked(IWinRtUICommandInvokedHandler* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Id(IWinRtInspectable** value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Id(IWinRtInspectable* value) = 0;
};

struct IWinRtUICommandVector : IWinRtInspectable {
    virtual HRESULT STDMETHODCALLTYPE GetAt(UINT32 index, IWinRtUICommand** item) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Size(UINT32* size) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetView(void** view) = 0;
    virtual HRESULT STDMETHODCALLTYPE IndexOf(IWinRtUICommand* value, UINT32* index, unsigned char* found) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetAt(UINT32 index, IWinRtUICommand* item) = 0;
    virtual HRESULT STDMETHODCALLTYPE InsertAt(UINT32 index, IWinRtUICommand* item) = 0;
    virtual HRESULT STDMETHODCALLTYPE RemoveAt(UINT32 index) = 0;
    virtual HRESULT STDMETHODCALLTYPE Append(IWinRtUICommand* item) = 0;
    virtual HRESULT STDMETHODCALLTYPE RemoveAtEnd() = 0;
    virtual HRESULT STDMETHODCALLTYPE Clear() = 0;
};

struct IWinRtPopupMenu : IWinRtInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_Commands(IWinRtUICommandVector** value) = 0;
    virtual HRESULT STDMETHODCALLTYPE ShowAsync(WinRtPoint invocationPoint, IWinRtInspectable** asyncOperation) = 0;
    virtual HRESULT STDMETHODCALLTYPE ShowForSelectionAsync(WinRtRect selection, IWinRtInspectable** asyncOperation) = 0;
    virtual HRESULT STDMETHODCALLTYPE ShowForSelectionAsyncWithPlacement(WinRtRect selection, int preferredPlacement, IWinRtInspectable** asyncOperation) = 0;
};

static const IID kIID_IInitWithWindow = {0x3E68D4BD, 0x7135, 0x4D10, {0x80, 0x18, 0x9F, 0xB6, 0xD9, 0xF3, 0x3F, 0xA1}};
static const IID kIID_IPopupMenu = {0x4E9BC6DC, 0x880D, 0x47FC, {0xA0, 0xA1, 0x72, 0xB6, 0x39, 0xE6, 0x25, 0x59}};
static const IID kIID_IUICommand = {0x4FF93A75, 0x4145, 0x47FF, {0xAC, 0x7F, 0xDF, 0xF1, 0xC1, 0xFA, 0x5B, 0x0F}};
static const IID kIID_IUICommandInvokedHandler = {0xDAF77A4F, 0xC27A, 0x4298, {0x9A, 0xC6, 0x29, 0x22, 0xC4, 0x5E, 0x7D, 0xA6}};
static const IID kIID_IAgileObject = {0x94EA2B94, 0xE9CC, 0x49E0, {0xC0, 0xFF, 0xEE, 0x64, 0xCA, 0x8F, 0x5B, 0x90}};

struct CommandHandler final : IWinRtUICommandInvokedHandler {
    std::atomic<LONG> refs{1};
    std::function<void()> callback;

    explicit CommandHandler(std::function<void()> cb) : callback(std::move(cb)) {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        if (IsEqualIID(riid, IID_IUnknown) ||
            IsEqualIID(riid, kIID_IUICommandInvokedHandler) ||
            IsEqualIID(riid, kIID_IAgileObject)) {
            *ppv = static_cast<IWinRtUICommandInvokedHandler*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return static_cast<ULONG>(++refs); }
    ULONG STDMETHODCALLTYPE Release() override {
        LONG r = --refs;
        if (r == 0) delete this;
        return static_cast<ULONG>(r);
    }
    HRESULT STDMETHODCALLTYPE Invoke(IWinRtUICommand*) override {
        if (callback) callback();
        return S_OK;
    }
};

struct MenuItemSpec {
    std::wstring label;
    std::function<void()> action;
};

inline bool ShowMenu(HWND hwndOwner, const RECT& anchorClientPx, const std::vector<MenuItemSpec>& items) {
    if (!hwndOwner || !IsWindow(hwndOwner) || items.empty()) return false;
    HMODULE hCombase = GetModuleHandleW(L"combase.dll");
    if (!hCombase) hCombase = LoadLibraryW(L"combase.dll");
    if (!hCombase) return false;

    using FnWinCreateStrRef = HRESULT(WINAPI*)(PCWSTR, UINT32, HSTRING_HEADER_COMPAT*, HSTRING_COMPAT*);
    using FnRoActivate = HRESULT(WINAPI*)(HSTRING_COMPAT, IWinRtInspectable**);
    auto pCreateStrRef = reinterpret_cast<FnWinCreateStrRef>(GetProcAddress(hCombase, "WindowsCreateStringReference"));
    auto pRoActivate = reinterpret_cast<FnRoActivate>(GetProcAddress(hCombase, "RoActivateInstance"));
    if (!pCreateStrRef || !pRoActivate) return false;

    auto makeHStr = [&](const wchar_t* s, HSTRING_HEADER_COMPAT& hdr, HSTRING_COMPAT& hs) -> bool {
        return SUCCEEDED(pCreateStrRef(s, static_cast<UINT32>(wcslen(s)), &hdr, &hs));
    };

    HSTRING_HEADER_COMPAT hdrMenu{}, hdrCmd{};
    HSTRING_COMPAT hsMenu = nullptr, hsCmd = nullptr;
    if (!makeHStr(L"Windows.UI.Popups.PopupMenu", hdrMenu, hsMenu) ||
        !makeHStr(L"Windows.UI.Popups.UICommand", hdrCmd, hsCmd)) {
        return false;
    }

    IWinRtInspectable* rawMenu = nullptr;
    HRESULT hr = pRoActivate(hsMenu, &rawMenu);
    if (FAILED(hr) || !rawMenu) {
        ModLog(L"ShowWinRtPopupMenu: RoActivateInstance(PopupMenu) failed: 0x%08X", static_cast<unsigned>(hr));
        return false;
    }

    IWinRtPopupMenu* menu = nullptr;
    hr = rawMenu->QueryInterface(kIID_IPopupMenu, reinterpret_cast<void**>(&menu));
    rawMenu->Release();
    if (FAILED(hr) || !menu) return false;

    IWinRtInitWithWindow* initWin = nullptr;
    if (SUCCEEDED(menu->QueryInterface(kIID_IInitWithWindow, reinterpret_cast<void**>(&initWin))) && initWin) {
        hr = initWin->Initialize(hwndOwner);
        initWin->Release();
        if (FAILED(hr)) {
            ModLog(L"ShowWinRtPopupMenu: IInitializeWithWindow::Initialize failed: 0x%08X", static_cast<unsigned>(hr));
            menu->Release();
            return false;
        }
    }

    IWinRtUICommandVector* cmds = nullptr;
    hr = menu->get_Commands(&cmds);
    if (FAILED(hr) || !cmds) {
        menu->Release();
        return false;
    }

    for (const auto& item : items) {
        IWinRtInspectable* rawCmd = nullptr;
        if (FAILED(pRoActivate(hsCmd, &rawCmd)) || !rawCmd) continue;
        IWinRtUICommand* cmd = nullptr;
        if (SUCCEEDED(rawCmd->QueryInterface(kIID_IUICommand, reinterpret_cast<void**>(&cmd))) && cmd) {
            HSTRING_HEADER_COMPAT hdrLbl{};
            HSTRING_COMPAT hsLbl = nullptr;
            if (makeHStr(item.label.c_str(), hdrLbl, hsLbl)) {
                cmd->put_Label(hsLbl);
            }
            auto* handler = new CommandHandler(item.action);
            cmd->put_Invoked(handler);
            handler->Release();
            cmds->Append(cmd);
            cmd->Release();
        }
        rawCmd->Release();
    }
    cmds->Release();

    UINT dpi = 96;
    if (HMODULE hUser = GetModuleHandleW(L"user32.dll")) {
        using FnGetDpiForWin = UINT(WINAPI*)(HWND);
        if (auto pGetDpi = reinterpret_cast<FnGetDpiForWin>(GetProcAddress(hUser, "GetDpiForWindow"))) {
            UINT d = pGetDpi(hwndOwner);
            if (d >= 96) dpi = d;
        }
    }
    float scale = static_cast<float>(dpi) / 96.0f;
    WinRtRect sel{
        static_cast<float>(anchorClientPx.left) / scale,
        static_cast<float>(anchorClientPx.top) / scale,
        static_cast<float>(anchorClientPx.right - anchorClientPx.left) / scale,
        static_cast<float>(anchorClientPx.bottom - anchorClientPx.top) / scale
    };

    IWinRtInspectable* asyncOp = nullptr;
    hr = menu->ShowForSelectionAsyncWithPlacement(sel, 1 /* Placement_Above */, &asyncOp);
    if (asyncOp) asyncOp->Release();
    menu->Release();
    if (FAILED(hr)) {
        ModLog(L"ShowWinRtPopupMenu: ShowForSelectionAsyncWithPlacement failed: 0x%08X", static_cast<unsigned>(hr));
        return false;
    }
    return true;
}

}  // namespace winrt_popup

// Native Windows InputSwitch.dll COM interface (same interface used by Win8.1 InputIndicatorMoshTile)
struct IWinInputSwitchControl : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Init(int clientType) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetCallback(void* pCallback) = 0;
    virtual HRESULT STDMETHODCALLTYPE ShowInputSwitch(const RECT* prcAnchor) = 0;
};
static const CLSID kCLSID_InputSwitchControl = {0xB9BC2A50, 0x43C3, 0x41AA, {0xA0, 0x86, 0x5D, 0xB1, 0x4E, 0x18, 0x4B, 0xAE}};
static const IID kIID_IInputSwitchControl = {0xB9BC2A50, 0x43C3, 0x41AA, {0xA0, 0x82, 0x5D, 0xB1, 0x4E, 0x18, 0x4B, 0xAE}};


// ---------------------------------------------------------------------------
// 1B. NATIVE IN-HOST WINDOWS 8.1 NETWORKS (VAN) CHARM (wlanapi.dll + DirectUI)
// ---------------------------------------------------------------------------
namespace wlan_van {

struct DOT11_SSID_C {
    ULONG uSSIDLength;
    UCHAR ucSSID[32];
};

struct WLAN_INTERFACE_INFO_C {
    GUID InterfaceGuid;
    WCHAR strInterfaceDescription[256];
    DWORD isState;
};

struct WLAN_INTERFACE_INFO_LIST_C {
    DWORD dwNumberOfItems;
    DWORD dwIndex;
    WLAN_INTERFACE_INFO_C InterfaceInfo[1];
};

struct WLAN_AVAILABLE_NETWORK_C {
    WCHAR strProfileName[256];
    DOT11_SSID_C dot11Ssid;
    DWORD dot11BssType;
    ULONG uNumberOfBssids;
    BOOL bNetworkConnectable;
    DWORD wlanNotConnectableReason;
    ULONG uNumberOfPhyTypes;
    DWORD dot11PhyTypes[8];
    BOOL bMorePhyTypes;
    ULONG wlanSignalQuality;
    BOOL bSecurityEnabled;
    DWORD dot11DefaultAuthAlgorithm;
    DWORD dot11DefaultCipherAlgorithm;
    DWORD dwFlags;
    DWORD dwReserved;
};

struct WLAN_AVAILABLE_NETWORK_LIST_C {
    DWORD dwNumberOfItems;
    DWORD dwIndex;
    WLAN_AVAILABLE_NETWORK_C Network[1];
};

struct WLAN_CONNECTION_PARAMETERS_C {
    DWORD wlanConnectionMode;
    LPCWSTR strProfile;
    DOT11_SSID_C* pDot11Ssid;
    void* pDesiredBssidList;
    DWORD dot11BssType;
    DWORD dwFlags;
};

struct WLAN_PHY_RADIO_STATE_C {
    DWORD dwPhyIndex;
    DWORD dot11SoftwareRadioState;
    DWORD dot11HardwareRadioState;
};

struct WLAN_RADIO_STATE_C {
    DWORD dwNumberOfPhys;
    WLAN_PHY_RADIO_STATE_C PhyRadioState[64];
};

struct WlanApi {
    HMODULE hMod = nullptr;
    DWORD(WINAPI* OpenHandle)(DWORD, void*, DWORD*, HANDLE*) = nullptr;
    DWORD(WINAPI* CloseHandle)(HANDLE, void*) = nullptr;
    void(WINAPI* FreeMemory)(void*) = nullptr;
    DWORD(WINAPI* EnumInterfaces)(HANDLE, void*, WLAN_INTERFACE_INFO_LIST_C**) = nullptr;
    DWORD(WINAPI* Scan)(HANDLE, const GUID*, const DOT11_SSID_C*, void*, void*) = nullptr;
    DWORD(WINAPI* GetAvailableNetworkList)(HANDLE, const GUID*, DWORD, void*, WLAN_AVAILABLE_NETWORK_LIST_C**) = nullptr;
    DWORD(WINAPI* Connect)(HANDLE, const GUID*, const WLAN_CONNECTION_PARAMETERS_C*, void*) = nullptr;
    DWORD(WINAPI* Disconnect)(HANDLE, const GUID*, void*) = nullptr;
    DWORD(WINAPI* SetProfile)(HANDLE, const GUID*, DWORD, LPCWSTR, LPCWSTR, BOOL, void*, DWORD*) = nullptr;
    DWORD(WINAPI* QueryInterface)(HANDLE, const GUID*, DWORD, void*, DWORD*, void**, DWORD*) = nullptr;
    DWORD(WINAPI* SetInterface)(HANDLE, const GUID*, DWORD, DWORD, const void*, void*) = nullptr;

    bool Load() {
        if (hMod) return OpenHandle && CloseHandle && FreeMemory && EnumInterfaces && GetAvailableNetworkList;
        hMod = LoadLibraryW(L"wlanapi.dll");
        if (!hMod) return false;
        OpenHandle = reinterpret_cast<decltype(OpenHandle)>(GetProcAddress(hMod, "WlanOpenHandle"));
        CloseHandle = reinterpret_cast<decltype(CloseHandle)>(GetProcAddress(hMod, "WlanCloseHandle"));
        FreeMemory = reinterpret_cast<decltype(FreeMemory)>(GetProcAddress(hMod, "WlanFreeMemory"));
        EnumInterfaces = reinterpret_cast<decltype(EnumInterfaces)>(GetProcAddress(hMod, "WlanEnumInterfaces"));
        Scan = reinterpret_cast<decltype(Scan)>(GetProcAddress(hMod, "WlanScan"));
        GetAvailableNetworkList = reinterpret_cast<decltype(GetAvailableNetworkList)>(GetProcAddress(hMod, "WlanGetAvailableNetworkList"));
        Connect = reinterpret_cast<decltype(Connect)>(GetProcAddress(hMod, "WlanConnect"));
        Disconnect = reinterpret_cast<decltype(Disconnect)>(GetProcAddress(hMod, "WlanDisconnect"));
        SetProfile = reinterpret_cast<decltype(SetProfile)>(GetProcAddress(hMod, "WlanSetProfile"));
        QueryInterface = reinterpret_cast<decltype(QueryInterface)>(GetProcAddress(hMod, "WlanQueryInterface"));
        SetInterface = reinterpret_cast<decltype(SetInterface)>(GetProcAddress(hMod, "WlanSetInterface"));
        return OpenHandle && CloseHandle && FreeMemory && EnumInterfaces && GetAvailableNetworkList;
    }
};

static WlanApi g_wlan;

struct WifiEntry {
    std::string rawSsid;
    std::wstring ssid;
    std::wstring profileName;
    ULONG signal = 0;
    bool connected = false;
    bool hasProfile = false;
    bool secured = false;
    DWORD authAlgo = 1;
    DWORD cipherAlgo = 0;
};

struct Snapshot {
    bool hasWifi = false;
    GUID wifiGuid{};
    bool wifiRadioOn = false;
    bool airplaneMode = false;
    bool ethConnected = false;
    std::wstring ethName;
    std::vector<WifiEntry> networks;
};

inline std::wstring Utf8ToWide(const char* data, int len) {
    if (!data || len <= 0) return L"";
    int wlen = MultiByteToWideChar(CP_UTF8, 0, data, len, nullptr, 0);
    if (wlen <= 0) return L"";
    std::wstring out(static_cast<size_t>(wlen), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, data, len, out.data(), wlen);
    return out;
}

inline std::wstring XmlEscape(const std::wstring& in) {
    std::wstring out;
    out.reserve(in.size() + 8);
    for (wchar_t c : in) {
        switch (c) {
            case L'&': out += L"&amp;"; break;
            case L'<': out += L"&lt;"; break;
            case L'>': out += L"&gt;"; break;
            case L'"': out += L"&quot;"; break;
            case L'\'': out += L"&apos;"; break;
            default: out.push_back(c); break;
        }
    }
    return out;
}

inline std::wstring BytesToHex(const std::string& bytes) {
    static const wchar_t kHex[] = L"0123456789ABCDEF";
    std::wstring out;
    out.reserve(bytes.size() * 2);
    for (unsigned char b : bytes) {
        out.push_back(kHex[(b >> 4) & 0xF]);
        out.push_back(kHex[b & 0xF]);
    }
    return out;
}

inline bool ReadAirplaneMode() {
    DWORD val = 0;
    DWORD cb = sizeof(val);
    if (RegGetValueW(HKEY_LOCAL_MACHINE,
                     L"SYSTEM\\CurrentControlSet\\Control\\RadioManagement\\SystemRadioState",
                     L"", RRF_RT_REG_DWORD, nullptr, &val, &cb) == ERROR_SUCCESS) {
        return val != 0;
    }
    return false;
}

inline void QueryEthernetStatus(bool& outConnected, std::wstring& outName) {
    outConnected = false;
    outName.clear();
    HMODULE hIp = GetModuleHandleW(L"iphlpapi.dll");
    if (!hIp) hIp = LoadLibraryW(L"iphlpapi.dll");
    if (!hIp) return;
    using FnGetIfTable2 = DWORD(WINAPI*)(void**);
    using FnFreeMib = void(WINAPI*)(void*);
    // Use GetAdaptersAddresses dynamically with minimal prefix struct
    struct IpAdapterHdr {
        ULONG Length;
        DWORD IfIndex;
        IpAdapterHdr* Next;
        PCHAR AdapterName;
        void* FirstUnicastAddress;
        void* FirstAnycastAddress;
        void* FirstMulticastAddress;
        void* FirstDnsServerAddress;
        PWCHAR DnsSuffix;
        PWCHAR Description;
        PWCHAR FriendlyName;
        BYTE PhysicalAddress[8];
        ULONG PhysicalAddressLength;
        ULONG Flags;
        ULONG Mtu;
        DWORD IfType;
        DWORD OperStatus;
    };
    using FnGetAdaptersAddresses = ULONG(WINAPI*)(ULONG, ULONG, void*, void*, PULONG);
    auto pGetAddrs = reinterpret_cast<FnGetAdaptersAddresses>(GetProcAddress(hIp, "GetAdaptersAddresses"));
    if (!pGetAddrs) return;
    ULONG bufLen = 16384;
    std::vector<BYTE> buf(bufLen);
    ULONG ret = pGetAddrs(0 /* AF_UNSPEC */, 0x000E, nullptr, buf.data(), &bufLen);
    if (ret == ERROR_BUFFER_OVERFLOW) {
        buf.resize(bufLen);
        ret = pGetAddrs(0, 0x000E, nullptr, buf.data(), &bufLen);
    }
    if (ret == ERROR_SUCCESS) {
        for (auto* a = reinterpret_cast<IpAdapterHdr*>(buf.data()); a; a = a->Next) {
            if (a->IfType == 6 /* IF_TYPE_ETHERNET_CSMACD */ && a->OperStatus == 1 /* IfOperStatusUp */) {
                std::wstring fn = (a->FriendlyName && a->FriendlyName[0]) ? a->FriendlyName : L"";
                std::wstring desc = (a->Description && a->Description[0]) ? a->Description : L"";
                auto isVirt = [](const std::wstring& t) {
                    return t.find(L"vEthernet") != std::wstring::npos ||
                           t.find(L"Hyper-V") != std::wstring::npos ||
                           t.find(L"Virtual") != std::wstring::npos ||
                           t.find(L"WSL") != std::wstring::npos ||
                           t.find(L"Loopback") != std::wstring::npos;
                };
                if (isVirt(fn) || isVirt(desc)) continue;
                outConnected = true;
                outName = !fn.empty() ? fn : L"Ethernet";
                break;
            }
        }
    }
    (void)sizeof(FnGetIfTable2);
    (void)sizeof(FnFreeMib);
}

inline Snapshot QuerySnapshot() {
    Snapshot snap;
    snap.airplaneMode = ReadAirplaneMode();
    QueryEthernetStatus(snap.ethConnected, snap.ethName);

    if (!g_wlan.Load()) return snap;
    DWORD negVer = 0;
    HANDLE hClient = nullptr;
    if (g_wlan.OpenHandle(2, nullptr, &negVer, &hClient) != ERROR_SUCCESS || !hClient) return snap;

    WLAN_INTERFACE_INFO_LIST_C* ifList = nullptr;
    if (g_wlan.EnumInterfaces(hClient, nullptr, &ifList) == ERROR_SUCCESS && ifList) {
        if (ifList->dwNumberOfItems > 0) {
        DWORD pick = 0;
        for (DWORD idx = 0; idx < ifList->dwNumberOfItems; ++idx) {
            if (ifList->InterfaceInfo[idx].isState == 1 /* wlan_interface_state_connected */) {
                pick = idx;
                break;
            }
        }
        snap.hasWifi = true;
        snap.wifiGuid = ifList->InterfaceInfo[pick].InterfaceGuid;
        const bool ifConnected = (ifList->InterfaceInfo[pick].isState == 1 /* wlan_interface_state_connected */);
        snap.wifiRadioOn = true;

        if (g_wlan.QueryInterface) {
            DWORD dataSz = 0;
            void* pData = nullptr;
            // wlan_intf_opcode_radio_state == 4 (8 is wlan_intf_opcode_channel_number!)
            if (g_wlan.QueryInterface(hClient, &snap.wifiGuid, 4 /* wlan_intf_opcode_radio_state */,
                                      nullptr, &dataSz, &pData, nullptr) == ERROR_SUCCESS && pData) {
                if (dataSz >= sizeof(DWORD)) {
                    auto* rs = reinterpret_cast<WLAN_RADIO_STATE_C*>(pData);
                    const DWORD maxPhys = (dataSz - sizeof(DWORD)) / sizeof(WLAN_PHY_RADIO_STATE_C);
                    const DWORD physCount = (rs->dwNumberOfPhys < 64) ? rs->dwNumberOfPhys : 64;
                    const DWORD safeCount = (physCount < maxPhys) ? physCount : maxPhys;
                    if (safeCount > 0) {
                        bool anyOn = false;
                        for (DWORD i = 0; i < safeCount; ++i) {
                            const DWORD sw = rs->PhyRadioState[i].dot11SoftwareRadioState;
                            const DWORD hw = rs->PhyRadioState[i].dot11HardwareRadioState;
                            // DOT11_RADIO_STATE: 0=unknown, 1=on, 2=off
                            if (sw == 1 && hw != 2) {
                                anyOn = true;
                            }
                        }
                        snap.wifiRadioOn = anyOn || ifConnected;
                    }
                }
                g_wlan.FreeMemory(pData);
            }
        }

        if (snap.wifiRadioOn) {
            WLAN_AVAILABLE_NETWORK_LIST_C* netList = nullptr;
            if (g_wlan.GetAvailableNetworkList(hClient, &snap.wifiGuid, 0x00000003, nullptr, &netList) == ERROR_SUCCESS && netList) {
                for (DWORD i = 0; i < netList->dwNumberOfItems; ++i) {
                    const auto& n = netList->Network[i];
                    if (n.dot11Ssid.uSSIDLength == 0 || n.dot11Ssid.uSSIDLength > 32) continue;
                    std::string raw(reinterpret_cast<const char*>(n.dot11Ssid.ucSSID), n.dot11Ssid.uSSIDLength);
                    bool isConn = (n.dwFlags & 0x1) != 0;
                    bool hasProf = (n.dwFlags & 0x2) != 0 || (n.strProfileName[0] != L'\0');

                    bool merged = false;
                    for (auto& ex : snap.networks) {
                        if (ex.rawSsid == raw) {
                            if (isConn) ex.connected = true;
                            if (hasProf && !ex.hasProfile) {
                                ex.hasProfile = true;
                                ex.profileName = n.strProfileName;
                            }
                            if (n.wlanSignalQuality > ex.signal) ex.signal = n.wlanSignalQuality;
                            merged = true;
                            break;
                        }
                    }
                    if (!merged) {
                        WifiEntry e;
                        e.rawSsid = raw;
                        e.ssid = Utf8ToWide(raw.data(), static_cast<int>(raw.size()));
                        if (e.ssid.empty()) continue;
                        e.profileName = n.strProfileName;
                        e.signal = n.wlanSignalQuality;
                        e.connected = isConn;
                        e.hasProfile = hasProf;
                        e.secured = (n.bSecurityEnabled != FALSE);
                        e.authAlgo = n.dot11DefaultAuthAlgorithm;
                        e.cipherAlgo = n.dot11DefaultCipherAlgorithm;
                        snap.networks.push_back(std::move(e));
                    }
                }
                g_wlan.FreeMemory(netList);
            }
        }
        }
        g_wlan.FreeMemory(ifList);
    }
    g_wlan.CloseHandle(hClient, nullptr);

    std::sort(snap.networks.begin(), snap.networks.end(), [](const WifiEntry& a, const WifiEntry& b) {
        if (a.connected != b.connected) return a.connected > b.connected;
        if (a.hasProfile != b.hasProfile) return a.hasProfile > b.hasProfile;
        return a.signal > b.signal;
    });
    if (snap.networks.size() > 14) snap.networks.resize(14);
    return snap;
}

inline void TriggerScan(const GUID& ifGuid) {
    if (!g_wlan.Load() || !g_wlan.Scan) return;
    DWORD negVer = 0;
    HANDLE hClient = nullptr;
    if (g_wlan.OpenHandle(2, nullptr, &negVer, &hClient) != ERROR_SUCCESS || !hClient) return;
    g_wlan.Scan(hClient, &ifGuid, nullptr, nullptr, nullptr);
    g_wlan.CloseHandle(hClient, nullptr);
}

inline bool SetWifiRadio(const GUID& ifGuid, bool on) {
    if (!g_wlan.Load() || !g_wlan.SetInterface) return false;
    DWORD negVer = 0;
    HANDLE hClient = nullptr;
    if (g_wlan.OpenHandle(2, nullptr, &negVer, &hClient) != ERROR_SUCCESS || !hClient) return false;
    DWORD numPhys = 1;
    if (g_wlan.QueryInterface) {
        DWORD dataSz = 0;
        void* pData = nullptr;
        // wlan_intf_opcode_radio_state == 4 (8 is wlan_intf_opcode_channel_number!)
        if (g_wlan.QueryInterface(hClient, &ifGuid, 4 /* wlan_intf_opcode_radio_state */, nullptr, &dataSz, &pData, nullptr) == ERROR_SUCCESS && pData) {
            if (dataSz >= sizeof(DWORD)) {
                auto* rs = reinterpret_cast<WLAN_RADIO_STATE_C*>(pData);
                const DWORD maxPhys = (dataSz - sizeof(DWORD)) / sizeof(WLAN_PHY_RADIO_STATE_C);
                DWORD safePhys = (rs->dwNumberOfPhys <= 64) ? rs->dwNumberOfPhys : 64;
                if (safePhys > maxPhys) safePhys = maxPhys;
                if (safePhys > 0) numPhys = safePhys;
            }
            g_wlan.FreeMemory(pData);
        }
    }
    bool anyOk = false;
    for (DWORD i = 0; i < numPhys; ++i) {
        WLAN_PHY_RADIO_STATE_C st{};
        st.dwPhyIndex = i;
        st.dot11SoftwareRadioState = on ? 1 : 2;
        st.dot11HardwareRadioState = 0;
        if (g_wlan.SetInterface(hClient, &ifGuid, 4 /* wlan_intf_opcode_radio_state */, sizeof(st), &st, nullptr) == ERROR_SUCCESS) {
            anyOk = true;
        }
    }
    g_wlan.CloseHandle(hClient, nullptr);
    return anyOk;
}

inline DWORD ConnectSaved(const GUID& ifGuid, const std::wstring& profileName) {
    if (!g_wlan.Load() || !g_wlan.Connect) return ERROR_NOT_SUPPORTED;
    DWORD negVer = 0;
    HANDLE hClient = nullptr;
    DWORD err = g_wlan.OpenHandle(2, nullptr, &negVer, &hClient);
    if (err != ERROR_SUCCESS || !hClient) return err;
    WLAN_CONNECTION_PARAMETERS_C cp{};
    cp.wlanConnectionMode = 0;
    cp.strProfile = profileName.c_str();
    cp.dot11BssType = 1;
    err = g_wlan.Connect(hClient, &ifGuid, &cp, nullptr);
    g_wlan.CloseHandle(hClient, nullptr);
    return err;
}

inline DWORD Disconnect(const GUID& ifGuid) {
    if (!g_wlan.Load() || !g_wlan.Disconnect) return ERROR_NOT_SUPPORTED;
    DWORD negVer = 0;
    HANDLE hClient = nullptr;
    DWORD err = g_wlan.OpenHandle(2, nullptr, &negVer, &hClient);
    if (err != ERROR_SUCCESS || !hClient) return err;
    err = g_wlan.Disconnect(hClient, &ifGuid, nullptr);
    g_wlan.CloseHandle(hClient, nullptr);
    return err;
}

inline DWORD ConnectNew(const GUID& ifGuid, const WifiEntry& net, const std::wstring& passphrase,
                        bool autoConnect, DWORD& outReason) {
    outReason = 0;
    if (!g_wlan.Load() || !g_wlan.SetProfile || !g_wlan.Connect) return ERROR_NOT_SUPPORTED;

    const wchar_t* authStr = L"open";
    const wchar_t* encStr = L"none";
    bool needsKey = false;
    if (net.secured) {
        needsKey = true;
        if (net.authAlgo == 9) {
            authStr = L"WPA3SAE";
            encStr = L"AES";
        } else if (net.authAlgo == 4) {
            authStr = L"WPAPSK";
            encStr = (net.cipherAlgo == 4) ? L"AES" : L"TKIP";
        } else {
            authStr = L"WPA2PSK";
            encStr = (net.cipherAlgo == 2) ? L"TKIP" : L"AES";
        }
    }

    std::wstring escName = XmlEscape(net.ssid);
    std::wstring hexSsid = BytesToHex(net.rawSsid);
    std::wstring xml =
        L"<?xml version=\"1.0\"?>"
        L"<WLANProfile xmlns=\"http://www.microsoft.com/networking/WLAN/profile/v1\">"
        L"<name>" + escName + L"</name>"
        L"<SSIDConfig><SSID><hex>" + hexSsid + L"</hex><name>" + escName + L"</name></SSID></SSIDConfig>"
        L"<connectionType>ESS</connectionType>"
        L"<connectionMode>" + std::wstring(autoConnect ? L"auto" : L"manual") + L"</connectionMode>"
        L"<MSM><security><authEncryption>"
        L"<authentication>" + std::wstring(authStr) + L"</authentication>"
        L"<encryption>" + std::wstring(encStr) + L"</encryption>"
        L"<useOneX>false</useOneX></authEncryption>";
    if (needsKey) {
        xml += L"<sharedKey><keyType>passPhrase</keyType><protected>false</protected>"
               L"<keyMaterial>" + XmlEscape(passphrase) + L"</keyMaterial></sharedKey>";
    }
    xml += L"</security></MSM></WLANProfile>";

    DWORD negVer = 0;
    HANDLE hClient = nullptr;
    DWORD err = g_wlan.OpenHandle(2, nullptr, &negVer, &hClient);
    if (err != ERROR_SUCCESS || !hClient) return err;

    err = g_wlan.SetProfile(hClient, &ifGuid, 0, xml.c_str(), nullptr, TRUE, nullptr, &outReason);
    if (err == ERROR_ACCESS_DENIED) {
        err = g_wlan.SetProfile(hClient, &ifGuid, 0x00000002 /* WLAN_PROFILE_USER */, xml.c_str(), nullptr, TRUE, nullptr, &outReason);
    }
    if (err == ERROR_SUCCESS) {
        WLAN_CONNECTION_PARAMETERS_C cp{};
        cp.wlanConnectionMode = 0;
        cp.strProfile = net.ssid.c_str();
        cp.dot11BssType = 1;
        err = g_wlan.Connect(hClient, &ifGuid, &cp, nullptr);
    }
    g_wlan.CloseHandle(hClient, nullptr);
    return err;
}

inline const wchar_t* SignalGlyph(ULONG sig, bool secured) {
    if (sig >= 75) return secured ? L"\uE874" : L"\uE701";
    if (sig >= 50) return L"\uE873";
    if (sig >= 25) return L"\uE872";
    return L"\uE871";
}

inline std::wstring SecurityLabel(const WifiEntry& e) {
    if (e.connected) return L"Connected";
    if (e.hasProfile) return e.secured ? L"Saved, secured" : L"Saved, open";
    if (!e.secured) return L"Open";
    if (e.authAlgo == 9 || e.authAlgo == 8) return L"WPA3-Personal";
    return L"Secured";
}

}  // namespace wlan_van

class SettingsFlyoutListener;

class NativeNetworksPaneListener : public IDuiElementListener {
public:
    void* settingsUI = nullptr;
    void* vanPane = nullptr;
    std::vector<std::pair<void*, int>> hiddenOuterElems;
    SettingsFlyoutListener* settingsOwner = nullptr;
    wlan_van::Snapshot snap;
    int selectedIdx = -1;
    bool updatingSwitches = false;

    static void SetDescText(void* root, const wchar_t* id, const wchar_t* txt) {
        if (!root || !g_dui.loaded) return;
        if (void* el = g_dui.ElemFindDescendent(root, g_dui.StrToID(id))) {
            g_dui.ElemSetContentString(el, txt ? txt : L"");
        }
    }

    void Refresh(bool doScan = false) {
        if (!vanPane || !g_dui.loaded) return;
        if (doScan && snap.hasWifi) {
            wlan_van::TriggerScan(snap.wifiGuid);
        }
        snap = wlan_van::QuerySnapshot();
        ModLog(L"VAN Refresh: hasWifi=%d radioOn=%d nets=%lu eth=%d",
               snap.hasWifi ? 1 : 0, snap.wifiRadioOn ? 1 : 0, static_cast<unsigned long>(snap.networks.size()), snap.ethConnected ? 1 : 0);
        selectedIdx = -1;
        HideCfe();

        updatingSwitches = true;
        if (void* swAir = g_dui.ElemFindDescendent(vanPane, g_dui.StrToID(L"ctVanAirplaneSwitch"))) {
            if (g_dui.SwitchSetOnOffText) g_dui.SwitchSetOnOffText(swAir, L"On", L"Off");
            if (g_dui.SwitchSetValue) g_dui.SwitchSetValue(swAir, snap.airplaneMode ? 1 : 0);
        }
        if (void* swWifi = g_dui.ElemFindDescendent(vanPane, g_dui.StrToID(L"ctVanWifiSwitch"))) {
            if (g_dui.SwitchSetOnOffText) g_dui.SwitchSetOnOffText(swWifi, L"On", L"Off");
            if (g_dui.SwitchSetValue) g_dui.SwitchSetValue(swWifi, snap.wifiRadioOn ? 1 : 0);
        }
        updatingSwitches = false;

        if (void* ethSec = g_dui.ElemFindDescendent(vanPane, g_dui.StrToID(L"ctVanEthSection"))) {
            g_dui.ElemSetLayoutPos(ethSec, snap.ethConnected ? 1 : -3);
            if (snap.ethConnected) {
                SetDescText(vanPane, L"ctVanEthName", snap.ethName.c_str());
            }
        }
        if (void* wifiSec = g_dui.ElemFindDescendent(vanPane, g_dui.StrToID(L"ctVanWifiSection"))) {
            g_dui.ElemSetLayoutPos(wifiSec, snap.hasWifi ? 1 : -3);
        }
        if (void* offMsg = g_dui.ElemFindDescendent(vanPane, g_dui.StrToID(L"ctVanWifiOffText"))) {
            g_dui.ElemSetLayoutPos(offMsg, (snap.hasWifi && !snap.wifiRadioOn) ? 1 : -3);
        }

        for (int i = 0; i < 14; ++i) {
            wchar_t idSlot[32]{}, idIco[32]{}, idName[32]{}, idStat[32]{};
            swprintf_s(idSlot, L"ctVanNetBtn%d", i);
            swprintf_s(idIco, L"ctVanNetIco%d", i);
            swprintf_s(idName, L"ctVanNetName%d", i);
            swprintf_s(idStat, L"ctVanNetStat%d", i);
            void* btn = g_dui.ElemFindDescendent(vanPane, g_dui.StrToID(idSlot));
            if (!btn) continue;
            if (snap.wifiRadioOn && i < static_cast<int>(snap.networks.size())) {
                const auto& e = snap.networks[static_cast<size_t>(i)];
                SetDescText(vanPane, idIco, wlan_van::SignalGlyph(e.signal, e.secured));
                SetDescText(vanPane, idName, e.ssid.c_str());
                std::wstring st = wlan_van::SecurityLabel(e);
                SetDescText(vanPane, idStat, st.c_str());
                g_dui.ElemSetLayoutPos(btn, 1);
            } else {
                g_dui.ElemSetLayoutPos(btn, -3);
            }
        }
    }

    void SetStatus(const wchar_t* msg) {
        if (!vanPane) return;
        void* el = g_dui.ElemFindDescendent(vanPane, g_dui.StrToID(L"ctVanStatusText"));
        if (!el) return;
        if (msg && msg[0]) {
            g_dui.ElemSetContentString(el, msg);
            g_dui.ElemSetLayoutPos(el, 1);
        } else {
            g_dui.ElemSetLayoutPos(el, -3);
        }
    }

    void HideCfe() {
        if (!vanPane) return;
        if (void* p = g_dui.ElemFindDescendent(vanPane, g_dui.StrToID(L"ctVanCfePanel"))) {
            g_dui.ElemSetLayoutPos(p, -3);
        }
    }

    void OpenCfeFor(int idx) {
        if (!vanPane || idx < 0 || idx >= static_cast<int>(snap.networks.size())) return;
        selectedIdx = idx;
        const auto& e = snap.networks[static_cast<size_t>(idx)];
        SetStatus(L"");
        SetDescText(vanPane, L"ctVanCfeSsid", e.ssid.c_str());
        std::wstring sub = wlan_van::SecurityLabel(e);
        SetDescText(vanPane, L"ctVanCfeSub", sub.c_str());

        bool needsPass = (!e.connected && !e.hasProfile && e.secured);
        bool showAuto = (!e.connected && !e.hasProfile);

        if (void* passRow = g_dui.ElemFindDescendent(vanPane, g_dui.StrToID(L"ctVanPassRow"))) {
            g_dui.ElemSetLayoutPos(passRow, needsPass ? 1 : -3);
        }
        if (needsPass) {
            if (void* ed = g_dui.ElemFindDescendent(vanPane, g_dui.StrToID(L"ctVanPassEdit"))) {
                g_dui.ElemSetContentString(ed, L"");
                if (g_dui.EditSetPromptText) g_dui.EditSetPromptText(ed, L"Enter the network security key");
                if (g_dui.EditSetPasswordChar) g_dui.EditSetPasswordChar(ed, 0x25CF);
                if (g_dui.EditSetPasswordReveal) g_dui.EditSetPasswordReveal(ed, 1);
            }
        }
        if (void* chk = g_dui.ElemFindDescendent(vanPane, g_dui.StrToID(L"ctVanAutoCheck"))) {
            g_dui.ElemSetLayoutPos(chk, showAuto ? 1 : -3);
            if (showAuto && g_dui.CheckBoxSetState) g_dui.CheckBoxSetState(chk, 1);
        }
        if (void* btnConn = g_dui.ElemFindDescendent(vanPane, g_dui.StrToID(L"ctVanConnectBtn"))) {
            g_dui.ElemSetLayoutPos(btnConn, e.connected ? -3 : 0);
        }
        if (void* btnDisc = g_dui.ElemFindDescendent(vanPane, g_dui.StrToID(L"ctVanDisconnectBtn"))) {
            g_dui.ElemSetLayoutPos(btnDisc, e.connected ? 0 : -3);
        }
        if (void* cfe = g_dui.ElemFindDescendent(vanPane, g_dui.StrToID(L"ctVanCfePanel"))) {
            g_dui.ElemSetLayoutPos(cfe, 1);
        }
    }

    void ReturnToSettings();

    void OnListenerAttach(void*) override {}
    void OnListenerDetach(void*) override { delete this; }
    bool OnListenedPropertyChanging(void*, const void*, int, void*, void*) override { return true; }
    void OnListenedPropertyChanged(void*, const void*, int, void*, void*) override {}
    void OnListenedInput(void*, void*) override {}

    void OnListenedEvent(void*, DuiEvent* ev) override {
        if (!ev || !ev->peTarget || !vanPane) return;

        if (g_dui.IsSliderEvent(ev) && !updatingSwitches) {
            void* cur = ev->peTarget;
            for (int d = 0; cur && d < 6; ++d) {
                ATOM aid = g_dui.ElemGetID ? g_dui.ElemGetID(cur) : 0;
                if (aid == g_dui.StrToID(L"ctVanWifiSwitch")) {
                    bool wantOn = g_dui.SwitchGetValue ? (g_dui.SwitchGetValue(cur) != 0) : !snap.wifiRadioOn;
                    if (snap.hasWifi && wantOn != snap.wifiRadioOn) {
                        if (wlan_van::SetWifiRadio(snap.wifiGuid, wantOn)) {
                            SetStatus(wantOn ? L"Turning Wi-Fi on..." : L"Wi-Fi turned off");
                            Refresh(wantOn);
                        } else {
                            SetStatus(L"Unable to toggle Wi-Fi radio");
                        }
                    }
                    ev->fHandled = true;
                    return;
                }
                if (aid == g_dui.StrToID(L"ctVanAirplaneSwitch")) {
                    DismissActiveNativePopup();
                    LaunchShellTarget(L"ms-settings:network-airplanemode");
                    ev->fHandled = true;
                    return;
                }
                cur = g_dui.ElemGetParent ? g_dui.ElemGetParent(cur) : nullptr;
            }
            return;
        }

        if (!g_dui.IsClickEvent(ev)) return;
        if (!updatingSwitches) {
            void* cur = ev->peTarget;
            for (int d = 0; cur && d < 6; ++d) {
                ATOM aid = g_dui.ElemGetID ? g_dui.ElemGetID(cur) : 0;
                if (aid == g_dui.StrToID(L"ctVanWifiSwitch")) {
                    bool wantOn = g_dui.SwitchGetValue ? (g_dui.SwitchGetValue(cur) != 0) : !snap.wifiRadioOn;
                    if (snap.hasWifi && wantOn != snap.wifiRadioOn) {
                        if (wlan_van::SetWifiRadio(snap.wifiGuid, wantOn)) {
                            SetStatus(wantOn ? L"Turning Wi-Fi on..." : L"Wi-Fi turned off");
                            Refresh(wantOn);
                        } else {
                            SetStatus(L"Unable to toggle Wi-Fi radio");
                        }
                    }
                    ev->fHandled = true;
                    return;
                }
                if (aid == g_dui.StrToID(L"ctVanAirplaneSwitch")) {
                    DismissActiveNativePopup();
                    LaunchShellTarget(L"ms-settings:network-airplanemode");
                    ev->fHandled = true;
                    return;
                }
                cur = g_dui.ElemGetParent ? g_dui.ElemGetParent(cur) : nullptr;
            }
        }
        ATOM id = g_dui.ElemGetID(ev->peTarget);
        if (!id && g_dui.ElemGetParent) {
            void* p = g_dui.ElemGetParent(ev->peTarget);
            if (p) id = g_dui.ElemGetID(p);
        }

        if (id == g_dui.StrToID(L"ctVanBackBtn")) {
            ReturnToSettings();
            ev->fHandled = true;
            return;
        }
        if (id == g_dui.StrToID(L"ctVanRefreshBtn")) {
            SetStatus(L"Scanning for networks...");
            Refresh(true);
            SetStatus(L"");
            ev->fHandled = true;
            return;
        }
        if (id == g_dui.StrToID(L"ctVanConnSettings")) {
            DismissActiveNativePopup();
            LaunchShellTarget(L"ms-settings:network");
            ev->fHandled = true;
            return;
        }
        if (id == g_dui.StrToID(L"ctVanCancelBtn")) {
            selectedIdx = -1;
            HideCfe();
            SetStatus(L"");
            ev->fHandled = true;
            return;
        }
        if (id == g_dui.StrToID(L"ctVanDisconnectBtn")) {
            if (snap.hasWifi) {
                DWORD err = wlan_van::Disconnect(snap.wifiGuid);
                if (err == ERROR_SUCCESS) {
                    SetStatus(L"Disconnected");
                    Refresh(false);
                } else {
                    wchar_t buf[96]{};
                    swprintf_s(buf, L"Disconnect failed (0x%lX)", err);
                    SetStatus(buf);
                }
            }
            ev->fHandled = true;
            return;
        }
        if (id == g_dui.StrToID(L"ctVanConnectBtn")) {
            if (snap.hasWifi && selectedIdx >= 0 && selectedIdx < static_cast<int>(snap.networks.size())) {
                const auto& e = snap.networks[static_cast<size_t>(selectedIdx)];
                DWORD err = ERROR_SUCCESS;
                DWORD reason = 0;
                if (e.hasProfile && !e.profileName.empty()) {
                    err = wlan_van::ConnectSaved(snap.wifiGuid, e.profileName);
                } else {
                    std::wstring pass;
                    if (e.secured) {
                        void* ed = g_dui.ElemFindDescendent(vanPane, g_dui.StrToID(L"ctVanPassEdit"));
                        if (ed && g_dui.EditGetContent) {
                            void* pv = nullptr;
                            const wchar_t* txt = g_dui.EditGetContent(ed, &pv);
                            if (txt) pass = txt;
                            if (pv && g_dui.ValueRelease) g_dui.ValueRelease(pv);
                        }
                        if (pass.size() < 8) {
                            SetStatus(L"Security key must be at least 8 characters");
                            ev->fHandled = true;
                            return;
                        }
                    }
                    bool autoConn = true;
                    if (void* chk = g_dui.ElemFindDescendent(vanPane, g_dui.StrToID(L"ctVanAutoCheck"))) {
                        if (g_dui.CheckBoxGetState) autoConn = (g_dui.CheckBoxGetState(chk) != 0);
                    }
                    err = wlan_van::ConnectNew(snap.wifiGuid, e, pass, autoConn, reason);
                }
                if (err == ERROR_SUCCESS) {
                    std::wstring msg = L"Connecting to " + e.ssid + L"...";
                    HideCfe();
                    Refresh(false);
                    SetStatus(msg.c_str());
                } else {
                    wchar_t buf[128]{};
                    swprintf_s(buf, L"Connection failed (err=%lu, reason=0x%lX)", err, reason);
                    SetStatus(buf);
                }
            }
            ev->fHandled = true;
            return;
        }

        for (int i = 0; i < 14 && i < static_cast<int>(snap.networks.size()); ++i) {
            wchar_t idSlot[32]{};
            swprintf_s(idSlot, L"ctVanNetBtn%d", i);
            if (id == g_dui.StrToID(idSlot)) {
                if (selectedIdx == i) {
                    selectedIdx = -1;
                    HideCfe();
                } else {
                    OpenCfeFor(i);
                }
                ev->fHandled = true;
                return;
            }
        }
    }
};

void ResetSettingsViewFromNetworks(void* pSettingsUI, NativeNetworksPaneListener* listener = nullptr) {
    if (!pSettingsUI || !g_dui.loaded) return;
    void* vanPane = g_dui.ElemFindDescendent(pSettingsUI, g_dui.StrToID(L"ctRestoredNetworksPane"));
    if (!vanPane) return;
    if (g_dui.ElemGetLayoutPos && g_dui.ElemGetLayoutPos(vanPane) == -3) return;
    g_dui.ElemSetLayoutPos(vanPane, -3);
    if (listener && !listener->hiddenOuterElems.empty()) {
        for (const auto& kv : listener->hiddenOuterElems) {
            if (kv.first) g_dui.ElemSetLayoutPos(kv.first, kv.second);
        }
        listener->hiddenOuterElems.clear();
    } else if (g_dui.ElemGetParent) {
        const wchar_t* outerIds[] = {L"TitleBar", L"TitleBarBackground"};
        void* cur = pSettingsUI;
        for (int depth = 0; cur && depth < 6; ++depth) {
            cur = g_dui.ElemGetParent(cur);
            if (!cur) break;
            for (const wchar_t* oid : outerIds) {
                void* el = g_dui.ElemFindDescendent(cur, g_dui.StrToID(oid));
                if (el && g_dui.ElemGetLayoutPos && g_dui.ElemGetLayoutPos(el) == -3) {
                    g_dui.ElemSetLayoutPos(el, 1);
                }
            }
        }
    }
    if (void* sys = g_dui.ElemFindDescendent(pSettingsUI, g_dui.StrToID(L"ctRestoredSystemPane"))) {
        g_dui.ElemSetLayoutPos(sys, 3);
    }
    if (void* appData = g_dui.ElemFindDescendent(pSettingsUI, g_dui.StrToID(L"eApplicationPaneData"))) {
        g_dui.ElemSetLayoutPos(appData, 4);
    }
}

NativeNetworksPaneListener* OpenInHostNetworksPane(void* pSettingsUI, SettingsFlyoutListener* settingsOwner,
                                                   NativeNetworksPaneListener* existingListener) {
    if (!pSettingsUI || !g_dui.loaded) return existingListener;
    void* vanPane = g_dui.ElemFindDescendent(pSettingsUI, g_dui.StrToID(L"ctRestoredNetworksPane"));
    NativeNetworksPaneListener* listener = existingListener;
    if (!vanPane) {
        std::wstring xml;
        xml += L"<duixml>";
        xml += L"<Element resid=\"ctVanRoot\" id=\"atom(ctRestoredNetworksPane)\" sheet=\"ctVanStyle\" layoutpos=\"none\" layout=\"borderlayout()\" background=\"ImmersiveSaturatedBackground\" behaviors=\"PVL::AnimationTrap();PVL::EnsureLayered()\">";
        xml += L"  <Element layoutpos=\"top\" height=\"80rp\" layout=\"borderlayout()\" padding=\"rect(24rp,30rp,20rp,10rp)\">";
        xml += L"    <TouchButton id=\"atom(ctVanBackBtn)\" class=\"ctVanIconBtn\" layoutpos=\"left\" width=\"34rp\" height=\"34rp\" minsize=\"size(34rp,34rp)\" margin=\"rect(0rp,4rp,10rp,0rp)\" content=\"&#xE112;\"/>";
        xml += L"    <TouchButton id=\"atom(ctVanRefreshBtn)\" class=\"ctVanIconBtn\" layoutpos=\"right\" width=\"34rp\" height=\"34rp\" minsize=\"size(34rp,34rp)\" margin=\"rect(6rp,4rp,0rp,0rp)\" content=\"&#xE149;\"/>";
        xml += L"    <RichText layoutpos=\"client\" font=\"20pt;Semilight;None;Segoe UI\" foreground=\"ImmersiveSaturatedPrimaryText\" contentalign=\"middleleft|endellipsis\" content=\"Networks\"/>";
        xml += L"  </Element>";
        xml += L"  <TouchButton id=\"atom(ctVanConnSettings)\" class=\"ctVanRowBtn\" layoutpos=\"top\" height=\"50rp\" padding=\"rect(40rp,14rp,40rp,16rp)\" layout=\"borderlayout()\">";
        xml += L"    <RichText layoutpos=\"client\" class=\"ctVanNormal\" contentalign=\"middleleft|endellipsis\" content=\"View Connection Settings\"/>";
        xml += L"  </TouchButton>";
        xml += L"  <TouchScrollViewer class=\"ScrollViewer\" layoutpos=\"client\" xscrollable=\"false\" ybarvisibility=\"AsNeeded\" InteractionMode=\"TranslateY|Inertia\" active=\"pointer\">";
        xml += L"    <Element layoutpos=\"top\" layout=\"borderlayout()\" padding=\"rect(0rp,4rp,0rp,20rp)\">";
        xml += L"      <Element layoutpos=\"top\" layout=\"borderlayout()\" padding=\"rect(40rp,8rp,40rp,10rp)\">";
        xml += L"        <RichText layoutpos=\"top\" class=\"ctVanGroup\" padding=\"rect(0rp,0rp,0rp,6rp)\" content=\"Airplane mode\"/>";
        xml += L"        <TouchSwitch id=\"atom(ctVanAirplaneSwitch)\" layoutpos=\"left\" active=\"mouse|keyboard|pointer\"/>";
        xml += L"      </Element>";
        xml += L"      <Element id=\"atom(ctVanEthSection)\" layoutpos=\"none\" layout=\"borderlayout()\">";
        xml += L"        <RichText layoutpos=\"top\" class=\"ctVanGroup\" padding=\"rect(40rp,12rp,40rp,4rp)\" content=\"Connections\"/>";
        xml += L"        <Element layoutpos=\"top\" layout=\"borderlayout()\" padding=\"rect(40rp,10rp,40rp,10rp)\">";
        xml += L"          <RichText layoutpos=\"left\" width=\"37rp\" font=\"18pt;Normal;None;Segoe MDL2 Assets\" foreground=\"ImmersiveSaturatedPrimaryText\" contentalign=\"middleleft\" content=\"&#xE839;\"/>";
        xml += L"          <Element layoutpos=\"client\" layout=\"borderlayout()\">";
        xml += L"            <RichText id=\"atom(ctVanEthName)\" layoutpos=\"top\" class=\"ctVanNormal\" content=\"Ethernet\"/>";
        xml += L"            <RichText layoutpos=\"top\" class=\"ctVanSub\" content=\"Connected\"/>";
        xml += L"          </Element>";
        xml += L"        </Element>";
        xml += L"      </Element>";
        xml += L"      <Element id=\"atom(ctVanWifiSection)\" layoutpos=\"top\" layout=\"borderlayout()\" padding=\"rect(40rp,12rp,40rp,8rp)\">";
        xml += L"        <RichText layoutpos=\"top\" class=\"ctVanGroup\" padding=\"rect(0rp,0rp,0rp,6rp)\" content=\"Wi-Fi\"/>";
        xml += L"        <TouchSwitch id=\"atom(ctVanWifiSwitch)\" layoutpos=\"left\" active=\"mouse|keyboard|pointer\"/>";
        xml += L"      </Element>";
        xml += L"      <RichText id=\"atom(ctVanWifiOffText)\" layoutpos=\"none\" class=\"ctVanSub\" padding=\"rect(40rp,6rp,40rp,10rp)\" content=\"Wi-Fi is turned off\"/>";
        xml += L"      <RichText id=\"atom(ctVanStatusText)\" layoutpos=\"none\" class=\"ctVanSub\" padding=\"rect(40rp,4rp,40rp,8rp)\" content=\"\"/>";
        xml += L"      <Element id=\"atom(ctVanCfePanel)\" layoutpos=\"none\" layout=\"borderlayout()\" padding=\"rect(40rp,12rp,40rp,14rp)\" background=\"argb(40,0,0,0)\">";
        xml += L"        <RichText id=\"atom(ctVanCfeSsid)\" layoutpos=\"top\" class=\"ctVanSemi\" content=\"\"/>";
        xml += L"        <RichText id=\"atom(ctVanCfeSub)\" layoutpos=\"top\" class=\"ctVanSub\" padding=\"rect(0rp,2rp,0rp,8rp)\" content=\"\"/>";
        xml += L"        <Element id=\"atom(ctVanPassRow)\" layoutpos=\"none\" layout=\"borderlayout()\" padding=\"rect(0rp,0rp,0rp,8rp)\">";
        xml += L"          <RichText layoutpos=\"top\" class=\"ctVanSub\" padding=\"rect(0rp,0rp,0rp,4rp)\" content=\"Enter the network security key\"/>";
        xml += L"          <TouchEdit2 id=\"atom(ctVanPassEdit)\" layoutpos=\"top\" height=\"32rp\" active=\"mouse|keyboard|pointer\"/>";
        xml += L"        </Element>";
        xml += L"        <TouchCheckBox id=\"atom(ctVanAutoCheck)\" layoutpos=\"none\" padding=\"rect(0rp,2rp,0rp,10rp)\" content=\"Connect automatically\" active=\"mouse|keyboard|pointer\"/>";
        xml += L"        <Element layoutpos=\"top\" layout=\"borderlayout()\" padding=\"rect(0rp,4rp,0rp,0rp)\">";
        xml += L"          <TouchButton id=\"atom(ctVanConnectBtn)\" class=\"ctVanActionBtn\" layoutpos=\"left\" width=\"110rp\" height=\"32rp\" margin=\"rect(0rp,0rp,10rp,0rp)\" content=\"Connect\"/>";
        xml += L"          <TouchButton id=\"atom(ctVanDisconnectBtn)\" class=\"ctVanActionBtn\" layoutpos=\"none\" width=\"116rp\" height=\"32rp\" margin=\"rect(0rp,0rp,10rp,0rp)\" content=\"Disconnect\"/>";
        xml += L"          <TouchButton id=\"atom(ctVanCancelBtn)\" class=\"ctVanActionBtn\" layoutpos=\"left\" width=\"90rp\" height=\"32rp\" content=\"Cancel\"/>";
        xml += L"        </Element>";
        xml += L"      </Element>";
        for (int i = 0; i < 14; ++i) {
            wchar_t row[512]{};
            swprintf_s(row,
                L"      <TouchButton id=\"atom(ctVanNetBtn%d)\" class=\"ctVanNetTile\" layoutpos=\"none\" height=\"56rp\" minsize=\"size(0rp,56rp)\" layout=\"borderlayout()\" padding=\"rect(40rp,8rp,28rp,8rp)\">"
                L"        <RichText id=\"atom(ctVanNetIco%d)\" layoutpos=\"left\" width=\"36rp\" font=\"18pt;Normal;None;Segoe MDL2 Assets\" foreground=\"ImmersiveSaturatedPrimaryText\" contentalign=\"middleleft\" content=\"\"/>"
                L"        <Element layoutpos=\"client\" layout=\"borderlayout()\">"
                L"          <RichText id=\"atom(ctVanNetName%d)\" layoutpos=\"top\" height=\"22rp\" class=\"ctVanNormal\" contentalign=\"middleleft|endellipsis\" content=\"\"/>"
                L"          <RichText id=\"atom(ctVanNetStat%d)\" layoutpos=\"top\" height=\"18rp\" class=\"ctVanSub\" contentalign=\"middleleft|endellipsis\" content=\"\"/>"
                L"        </Element>"
                L"      </TouchButton>", i, i, i, i);
            xml += row;
        }
        xml += L"    </Element>";
        xml += L"  </TouchScrollViewer>";
        xml += L"</Element>";
        xml += L"<stylesheets><style resid=\"ctVanStyle\" base=\"ressheet(ImmersiveStyles, library(dui70.dll), Dark)\">";
        xml += L"  <Element background=\"argb(0,0,0,0)\" foreground=\"ImmersiveSaturatedPrimaryText\"/>";
        xml += L"  <RichText background=\"argb(0,0,0,0)\" foreground=\"ImmersiveSaturatedPrimaryText\"/>";
        xml += L"  <if class=\"ScrollViewer\"><Viewer layoutpos=\"ninefill\"/></if>";
        xml += L"  <if id=\"atom(TouchSwitch_ContentElement)\"><Element width=\"266rp\"/></if>";
        xml += L"  <if id=\"atom(TouchSwitch_TouchSlider)\"><TouchSlider height=\"40rp\" margin=\"rect(40rp,0rp,0rp,0rp)\"/></if>";
        xml += L"  <if id=\"atom(TouchSwitch_SignalText)\"><RichText padding=\"rect(0rp,5rp,0rp,0rp)\"/></if>";
        xml += L"  <if class=\"ctVanGroup\"><RichText font=\"11pt;Semibold;None;Segoe UI\" foreground=\"ImmersiveSaturatedPrimaryText\"/></if>";
        xml += L"  <if class=\"ctVanNormal\"><RichText font=\"11pt;Normal;None;Segoe UI\" foreground=\"ImmersiveSaturatedPrimaryText\"/></if>";
        xml += L"  <if class=\"ctVanSemi\"><RichText font=\"11pt;Semibold;None;Segoe UI\" foreground=\"ImmersiveSaturatedPrimaryText\"/></if>";
        xml += L"  <if class=\"ctVanSub\"><RichText font=\"9.5pt;Normal;None;Segoe UI\" foreground=\"ImmersiveSaturatedSecondaryText\"/></if>";
        xml += L"  <if class=\"ctVanIconBtn\">";
        xml += L"    <TouchButton font=\"14pt;Normal;None;Segoe MDL2 Assets\" foreground=\"ImmersiveSaturatedPrimaryText\" background=\"argb(0,0,0,0)\" borderthickness=\"rect(0rp,0rp,0rp,0rp)\" padding=\"rect(0rp,0rp,0rp,0rp)\" minsize=\"size(34rp,34rp)\" contentalign=\"middlecenter\" active=\"mouse|keyboard|pointer\"/>";
        xml += L"    <if mousefocused=\"true\"><TouchButton background=\"ImmersiveSaturatedHoverBackground\"/></if>";
        xml += L"    <if pressed=\"true\"><TouchButton background=\"ImmersiveSaturatedSettingCharmSystemPaneButtonPressed\"/></if>";
        xml += L"  </if>";
        xml += L"  <if class=\"ctVanRowBtn\">";
        xml += L"    <TouchButton background=\"argb(0,0,0,0)\" borderthickness=\"rect(0rp,0rp,0rp,0rp)\" active=\"mouse|keyboard|pointer\"/>";
        xml += L"    <if mousefocused=\"true\"><TouchButton background=\"ImmersiveSaturatedHoverBackground\"/></if>";
        xml += L"    <if pressed=\"true\"><TouchButton background=\"ImmersiveSaturatedSettingCharmSystemPaneButtonPressed\"/></if>";
        xml += L"  </if>";
        xml += L"  <if class=\"ctVanNetTile\">";
        xml += L"    <TouchButton background=\"argb(0,0,0,0)\" borderthickness=\"rect(0rp,0rp,0rp,0rp)\" active=\"mouse|keyboard|pointer\"/>";
        xml += L"    <if mousefocused=\"true\"><TouchButton background=\"ImmersiveSaturatedHoverBackground\"/></if>";
        xml += L"    <if pressed=\"true\"><TouchButton background=\"ImmersiveSaturatedSettingCharmSystemPaneButtonPressed\"/></if>";
        xml += L"  </if>";
        xml += L"  <if class=\"ctVanActionBtn\">";
        xml += L"    <TouchButton font=\"10.5pt;Semibold;None;Segoe UI\" foreground=\"ImmersiveSaturatedPrimaryText\" background=\"argb(0,0,0,0)\" borderthickness=\"rect(2rp,2rp,2rp,2rp)\" bordercolor=\"ImmersiveSaturatedPrimaryText\" contentalign=\"middlecenter\" active=\"mouse|keyboard|pointer\"/>";
        xml += L"    <if mousefocused=\"true\"><TouchButton background=\"ImmersiveSaturatedHoverBackground\"/></if>";
        xml += L"    <if pressed=\"true\"><TouchButton background=\"ImmersiveSaturatedPrimaryText\" foreground=\"ImmersiveSaturatedBackground\"/></if>";
        xml += L"  </if>";
        xml += L"</style></stylesheets></duixml>";

        vanPane = CreateDuiFragmentInto(pSettingsUI, xml, L"ctVanRoot", false);
        if (!vanPane) {
            ModLog(L"OpenInHostNetworksPane: failed to create ctVanRoot");
            return nullptr;
        }
        listener = new NativeNetworksPaneListener();
        listener->settingsUI = pSettingsUI;
        listener->vanPane = vanPane;
        listener->settingsOwner = settingsOwner;
        g_dui.ElemAddListener(vanPane, listener);
    }

    // Hide outer "Settings" TitleBar and TitleBarBackground (Windows.UI.Immersive.dll UIFILE/8710)
    if (listener && listener->hiddenOuterElems.empty() && g_dui.ElemGetParent) {
        const wchar_t* outerIds[] = {L"TitleBar", L"TitleBarBackground"};
        void* cur = pSettingsUI;
        for (int depth = 0; cur && depth < 6; ++depth) {
            cur = g_dui.ElemGetParent(cur);
            if (!cur) break;
            bool foundAny = false;
            for (const wchar_t* oid : outerIds) {
                void* el = g_dui.ElemFindDescendent(cur, g_dui.StrToID(oid));
                if (el && g_dui.ElemGetLayoutPos) {
                    int lp = g_dui.ElemGetLayoutPos(el);
                    if (lp != -3) {
                        listener->hiddenOuterElems.push_back({el, lp});
                        g_dui.ElemSetLayoutPos(el, -3);
                        foundAny = true;
                    }
                }
            }
            if (foundAny) break;
        }
    }
    if (void* appData = g_dui.ElemFindDescendent(pSettingsUI, g_dui.StrToID(L"eApplicationPaneData"))) {
        g_dui.ElemSetLayoutPos(appData, -3);
    }
    if (void* sys = g_dui.ElemFindDescendent(pSettingsUI, g_dui.StrToID(L"ctRestoredSystemPane"))) {
        g_dui.ElemSetLayoutPos(sys, -3);
    }
    if (void* pop = g_dui.ElemFindDescendent(pSettingsUI, g_dui.StrToID(L"ctPopupHost"))) {
        g_dui.ElemSetLayoutPos(pop, -3);
    }
    g_dui.ElemSetLayoutPos(vanPane, 4);
    if (listener) {
        listener->Refresh(false);
    }
    return listener;
}

class SettingsFlyoutListener : public IDuiElementListener {
public:
    void* settingsUI = nullptr;
    void* rootPanel = nullptr;
    NativeNetworksPaneListener* vanListener = nullptr;
    void* popupHost = nullptr;
    void* btnChangePcSettings = nullptr;
    IWinInputSwitchControl* inputSwitch = nullptr;
    SettingsPopupHostListener* popListener = nullptr;
    SliderValueListener* volSlListener = nullptr;
    SliderValueListener* brtSlListener = nullptr;
    int activePopup = 0;
    int absLayoutPos = -2;
    int dragTileTarget = 0;
    bool dragMoved = false;
    bool wasOpenOnDown = false;
    bool suppressNextTileClick = false;
    POINT dragStartScreenPt{};
    int dragTrackTopScreenY = 0;
    int dragTrackBotScreenY = 0;
    std::vector<HKL> kbList;

    void RefreshTiles() {
        if (!rootPanel || !g_dui.loaded) return;
        auto net = GetNetworkSummary();
        SetDescText(rootPanel, L"ctNetStatus", net.label);
        SetDescIcon(rootPanel, L"ctNetIcon", net.connected ? kWin8Icon_NetOn : kWin8Icon_NetOff);

        int vol = 50;
        bool muted = false;
        if (GetMasterVolume(vol, muted)) {
            SetDescIcon(rootPanel, L"ctVolIcon", muted ? kWin8Icon_VolMute : kWin8Icon_VolOn);
            SetDescText(rootPanel, L"ctVolText", muted ? L"Mute" : std::to_wstring(vol));
            if (popupHost) {
                SetDescText(popupHost, L"ctVolMuteBtn", muted ? L"\uE198" : L"\uE15D");
            }
        } else {
            SetDescIcon(rootPanel, L"ctVolIcon", kWin8Icon_VolOff);
            SetDescText(rootPanel, L"ctVolText", L"Unavailable");
        }

        int brt = 50;
        bool brtAvail = false;
        if (GetBrightnessState(brt, brtAvail) && brtAvail) {
            SetDescIcon(rootPanel, L"ctBrtIcon", kWin8Icon_BrtOn);
            SetDescText(rootPanel, L"ctBrtText", L"Screen");
        } else {
            SetDescIcon(rootPanel, L"ctBrtIcon", kWin8Icon_BrtOff);
            SetDescText(rootPanel, L"ctBrtText", L"Unavailable");
        }

        ULONGLONG restoreAt = g_notifRestoreTick.load(std::memory_order_relaxed);
        if (restoreAt != 0 && GetTickCount64() >= restoreAt) {
            g_notifRestoreTick.store(0, std::memory_order_relaxed);
            SetNotificationsEnabled(true);
        }
        bool notifOn = GetNotificationsEnabled();
        SetDescIcon(rootPanel, L"ctNotifIcon", notifOn ? kWin8Icon_NotifOn : kWin8Icon_NotifOff);
        SetDescText(rootPanel, L"ctNotifText", notifOn ? L"Notifications" : L"Hidden");

        SetDescIcon(rootPanel, L"ctPowIcon", kWin8Icon_Power);

        auto kb = GetCurrentKeyboardLayout();
        SetDescText(rootPanel, L"ctKbCode", kb.shortLang);
        SetDescText(rootPanel, L"ctKbName", kb.layoutName);
    }

    struct PowerMenuOptions {
        bool showSleep = true;
        bool showHibernate = false;
        bool showShutdown = true;
        bool showRestart = true;
    };

    static bool ReadRegDwordOpt(HKEY root, const wchar_t* subkey, const wchar_t* name, DWORD& out) {
        HKEY hKey = nullptr;
        if (RegOpenKeyExW(root, subkey, 0, KEY_READ, &hKey) != ERROR_SUCCESS) return false;
        DWORD type = 0, cb = sizeof(DWORD), val = 0;
        LONG rc = RegQueryValueExW(hKey, name, nullptr, &type, reinterpret_cast<BYTE*>(&val), &cb);
        RegCloseKey(hKey);
        if (rc == ERROR_SUCCESS && type == REG_DWORD) {
            out = val;
            return true;
        }
        return false;
    }

    static PowerMenuOptions QueryPowerMenuOptions() {
        PowerMenuOptions opt{};
        bool hwSleep = true;
        bool hwHibernate = false;
        HMODULE hPowr = LoadLibraryW(L"powrprof.dll");
        if (hPowr) {
            using FnGetPwrCaps = BOOLEAN(WINAPI*)(PSYSTEM_POWER_CAPABILITIES);
            auto pGetCaps = reinterpret_cast<FnGetPwrCaps>(GetProcAddress(hPowr, "GetPwrCapabilities"));
            if (pGetCaps) {
                SYSTEM_POWER_CAPABILITIES caps{};
                if (pGetCaps(&caps)) {
                    bool aoAc = (reinterpret_cast<const BYTE*>(&caps.FastSystemS4)[3] != 0); // AoAc in Win8+ SDK
                    hwSleep = (caps.SystemS1 || caps.SystemS2 || caps.SystemS3 || aoAc) != 0;
                    hwHibernate = (caps.SystemS4 && caps.HiberFilePresent) != 0;
                }
            }
            FreeLibrary(hPowr);
        }

        const wchar_t* flyoutKey = L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Explorer\\FlyoutMenuSettings";
        DWORD val = 0;
        bool regSleep = true;
        bool regHibernate = false;
        if (ReadRegDwordOpt(HKEY_LOCAL_MACHINE, flyoutKey, L"ShowSleepOption", val)) regSleep = (val != 0);
        if (ReadRegDwordOpt(HKEY_CURRENT_USER, flyoutKey, L"ShowSleepOption", val)) regSleep = (val != 0);
        if (ReadRegDwordOpt(HKEY_LOCAL_MACHINE, flyoutKey, L"ShowHibernateOption", val)) regHibernate = (val != 0);
        if (ReadRegDwordOpt(HKEY_CURRENT_USER, flyoutKey, L"ShowHibernateOption", val)) regHibernate = (val != 0);
        if (ReadRegDwordOpt(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Power", L"HibernateEnabled", val) && val == 0) {
            hwHibernate = false;
        }

        bool noClose = false;
        if (ReadRegDwordOpt(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Policies\\Explorer", L"NoClose", val) && val != 0) noClose = true;
        if (ReadRegDwordOpt(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Policies\\Explorer", L"NoClose", val) && val != 0) noClose = true;

        opt.showSleep = hwSleep && regSleep;
        opt.showHibernate = hwHibernate && regHibernate;
        opt.showShutdown = !noClose;
        opt.showRestart = !noClose;
        return opt;
    }

    UINT GetHostDpi() const {
        HWND hwnd = GetActiveWindow();
        if (!hwnd) hwnd = GetForegroundWindow();
        UINT dpi = 96;
        if (hwnd) {
            if (HMODULE hUser = GetModuleHandleW(L"user32.dll")) {
                using FnGetDpiForWin = UINT(WINAPI*)(HWND);
                if (auto pGetDpi = reinterpret_cast<FnGetDpiForWin>(GetProcAddress(hUser, "GetDpiForWindow"))) {
                    UINT d = pGetDpi(hwnd);
                    if (d >= 96) dpi = d;
                }
            }
        }
        return dpi;
    }

    bool PositionPopupRelative(const wchar_t* tileId, int popW, int popH, bool isSlider, float sliderRatio, int& outPopX, int& outPopY) {
        outPopX = 0; outPopY = 0;
        if (!rootPanel || !settingsUI || !g_dui.ElemGetRootRelativeBounds) return false;
        void* tile = g_dui.ElemFindDescendent(rootPanel, g_dui.StrToID(tileId));
        if (!tile) return false;
        RECT rcTile{}, rcHost{};
        if (FAILED(g_dui.ElemGetRootRelativeBounds(tile, &rcTile))) return false;
        if (FAILED(g_dui.ElemGetRootRelativeBounds(settingsUI, &rcHost))) return false;
        int dpi = static_cast<int>(GetHostDpi());
        int tileCx = (rcTile.left + rcTile.right) / 2 - rcHost.left;
        int tileCy = (rcTile.top + rcTile.bottom) / 2 - rcHost.top;
        int hostW = rcHost.right - rcHost.left;
        int hostH = rcHost.bottom - rcHost.top;
        if (isSlider) {
            // Exact Windows 8.1 twinui.dll 0x180557edc thumb-alignment math
            int xPadAdj = MulDiv(4, dpi, 96);
            int yOffAdj = MulDiv(7, dpi, 96);
            int padBot = MulDiv(10, dpi, 96);
            int slPadTop = MulDiv(5, dpi, 96);
            int slPadBot = MulDiv(5, dpi, 96);
            int slH = MulDiv(175, dpi, 96);
            int trackH = (slH > slPadTop + slPadBot + 11) ? (slH - slPadTop - slPadBot - 11) : 1;
            int thumbOff = static_cast<int>(static_cast<float>(trackH) * sliderRatio);
            outPopX = tileCx - (popW + xPadAdj) / 2;
            outPopY = tileCy - popH + padBot + slPadBot + thumbOff - yOffAdj;
        } else {
            // Menu popup anchored cleanly above the tile
            outPopX = tileCx - popW / 2;
            outPopY = (rcTile.top - rcHost.top) - popH - MulDiv(4, dpi, 96);
        }
        if (outPopX < 4) outPopX = 4;
        if (hostW > popW + 8 && outPopX + popW > hostW - 4) outPopX = hostW - popW - 4;
        if (outPopY < 4) outPopY = 4;
        if (hostH > popH + 8 && outPopY + popH > hostH - 4) outPopY = hostH - popH - 4;
        if (g_dui.ElemSetX) g_dui.ElemSetX(popupHost, outPopX);
        if (g_dui.ElemSetY) g_dui.ElemSetY(popupHost, outPopY);
        if (g_dui.ElemSetWidth) g_dui.ElemSetWidth(popupHost, popW);
        if (g_dui.ElemSetHeight) g_dui.ElemSetHeight(popupHost, popH);
        return true;
    }

    void ComputeDragTrackScreenBounds(int popY) {
        int dpi = static_cast<int>(GetHostDpi());
        HWND hwnd = GetActiveWindow();
        if (!hwnd) hwnd = GetForegroundWindow();
        RECT rcWin{}, rcHost{};
        if (hwnd && GetWindowRect(hwnd, &rcWin) && settingsUI && g_dui.ElemGetRootRelativeBounds && SUCCEEDED(g_dui.ElemGetRootRelativeBounds(settingsUI, &rcHost))) {
            int popupTopScreenY = rcWin.top + rcHost.top + popY;
            // Top of track inside vol_brt_flyout: padTop(10) + btn(34) + btnMargin(10) + div(1) + divMargin(10) + slPadTop(5) = 70rp
            int trackTopOff = MulDiv(70, dpi, 96);
            int slH = MulDiv(175, dpi, 96);
            int slPadTop = MulDiv(5, dpi, 96);
            int slPadBot = MulDiv(5, dpi, 96);
            int trackH = (slH > slPadTop + slPadBot + 11) ? (slH - slPadTop - slPadBot - 11) : 1;
            dragTrackTopScreenY = popupTopScreenY + trackTopOff;
            dragTrackBotScreenY = dragTrackTopScreenY + trackH;
        }
    }

    void HideAllPopups() {
        activePopup = 0;
        if (!popupHost || !g_dui.ElemSetLayoutPos) return;
        const wchar_t* rows[] = {L"ctVolFlyoutRow", L"ctBrtFlyoutRow", L"ctPowFlyoutRow", L"ctNotifFlyoutRow", L"ctKbFlyoutRow"};
        for (const wchar_t* r : rows) {
            void* el = g_dui.ElemFindDescendent(popupHost, g_dui.StrToID(r));
            if (el) g_dui.ElemSetLayoutPos(el, -3);
        }
        if (g_dui.ElemSetVisible) g_dui.ElemSetVisible(popupHost, false);
        g_dui.ElemSetLayoutPos(popupHost, -3);
    }

    void TogglePopup(int which) {
        if (!popupHost || !g_dui.ElemSetLayoutPos) return;
        if (activePopup == which) {
            HideAllPopups();
            return;
        }
        HideAllPopups();

        if (which == 1) {
            int vol = 50;
            bool muted = false;
            if (!GetMasterVolume(vol, muted)) return;
            void* row = g_dui.ElemFindDescendent(popupHost, g_dui.StrToID(L"ctVolFlyoutRow"));
            void* sl = g_dui.ElemFindDescendent(popupHost, g_dui.StrToID(L"ctVolSlider"));
            if (!row || !sl) return;
            SetDescText(popupHost, L"ctVolMuteBtn", muted ? L"\uE198" : L"\uE15D");
            if (g_dui.SliderSetRespectLangDir) g_dui.SliderSetRespectLangDir(sl, true);
            if (g_dui.SliderFireOnRelease) g_dui.SliderFireOnRelease(sl);
            if (g_dui.SliderSetContinuous) g_dui.SliderSetContinuous(sl, true);
            if (g_dui.SliderSetIsContinuous) g_dui.SliderSetIsContinuous(sl, true);
            if (g_dui.SliderSetRange) g_dui.SliderSetRange(sl, 0, 100);
            if (g_dui.SliderSetStepCount) g_dui.SliderSetStepCount(sl, 100);
            if (g_dui.SliderSetRespondToScroll) g_dui.SliderSetRespondToScroll(sl, true);
            void* slTrack = g_dui.ElemFindDescendent(sl, g_dui.StrToID(L"TouchSlider_Track"));
            void* slThumb = g_dui.ElemFindDescendent(sl, g_dui.StrToID(L"TouchSlider_Thumb"));
            if (g_dui.ElemSetActive) {
                g_dui.ElemSetActive(sl, 0x0F);
                if (slTrack) g_dui.ElemSetActive(slTrack, 0x0D);
                if (slThumb) g_dui.ElemSetActive(slThumb, 0x0D);
            }
            int dpi = static_cast<int>(GetHostDpi());
            int popW = MulDiv(66, dpi, 96);
            int popH = MulDiv(250, dpi, 96);
            int popX = 0, popY = 0;
            bool positioned = PositionPopupRelative(L"ctTileVolume", popW, popH, true, static_cast<float>(vol + 1) / 101.0f, popX, popY);
            g_dui.ElemSetLayoutPos(popupHost, positioned ? absLayoutPos : 3);
            if (g_dui.ElemSetVisible) g_dui.ElemSetVisible(popupHost, true);
            g_dui.ElemSetLayoutPos(row, 4);
            if (g_dui.SliderSetValue) g_dui.SliderSetValue(sl, vol, false);
            if (positioned) ComputeDragTrackScreenBounds(popY);
            ModLog(L"TogglePopup(vol): sl=%p track=%p thumb=%p pos=(%d,%d %dx%d) range=[%d..%d] val=%d",
                   sl, slTrack, slThumb, popX, popY, popW, popH,
                   g_dui.SliderGetRangeMin ? g_dui.SliderGetRangeMin(sl) : -1,
                   g_dui.SliderGetRangeMax ? g_dui.SliderGetRangeMax(sl) : -1,
                   g_dui.SliderGetValue ? g_dui.SliderGetValue(sl) : -1);
            activePopup = 1;
        } else if (which == 2) {
            int brt = 50;
            bool avail = false;
            if (!GetBrightnessState(brt, avail) || !avail) return;
            void* row = g_dui.ElemFindDescendent(popupHost, g_dui.StrToID(L"ctBrtFlyoutRow"));
            void* sl = g_dui.ElemFindDescendent(popupHost, g_dui.StrToID(L"ctBrtSlider"));
            if (!row || !sl) return;
            if (g_dui.SliderSetRespectLangDir) g_dui.SliderSetRespectLangDir(sl, true);
            if (g_dui.SliderFireOnRelease) g_dui.SliderFireOnRelease(sl);
            if (g_dui.SliderSetContinuous) g_dui.SliderSetContinuous(sl, true);
            if (g_dui.SliderSetIsContinuous) g_dui.SliderSetIsContinuous(sl, true);
            if (g_dui.SliderSetRange) g_dui.SliderSetRange(sl, 0, 100);
            if (g_dui.SliderSetStepCount) g_dui.SliderSetStepCount(sl, 100);
            if (g_dui.SliderSetRespondToScroll) g_dui.SliderSetRespondToScroll(sl, true);
            void* slTrack = g_dui.ElemFindDescendent(sl, g_dui.StrToID(L"TouchSlider_Track"));
            void* slThumb = g_dui.ElemFindDescendent(sl, g_dui.StrToID(L"TouchSlider_Thumb"));
            if (g_dui.ElemSetActive) {
                g_dui.ElemSetActive(sl, 0x0F);
                if (slTrack) g_dui.ElemSetActive(slTrack, 0x0D);
                if (slThumb) g_dui.ElemSetActive(slThumb, 0x0D);
            }
            int dpi = static_cast<int>(GetHostDpi());
            int popW = MulDiv(66, dpi, 96);
            int popH = MulDiv(250, dpi, 96);
            int popX = 0, popY = 0;
            bool positioned = PositionPopupRelative(L"ctTileScreen", popW, popH, true, static_cast<float>(brt) / 100.0f, popX, popY);
            g_dui.ElemSetLayoutPos(popupHost, positioned ? absLayoutPos : 3);
            if (g_dui.ElemSetVisible) g_dui.ElemSetVisible(popupHost, true);
            g_dui.ElemSetLayoutPos(row, 4);
            if (g_dui.SliderSetValue) g_dui.SliderSetValue(sl, brt, false);
            if (positioned) ComputeDragTrackScreenBounds(popY);
            ModLog(L"TogglePopup(brt): sl=%p track=%p thumb=%p pos=(%d,%d %dx%d) range=[%d..%d] val=%d",
                   sl, slTrack, slThumb, popX, popY, popW, popH,
                   g_dui.SliderGetRangeMin ? g_dui.SliderGetRangeMin(sl) : -1,
                   g_dui.SliderGetRangeMax ? g_dui.SliderGetRangeMax(sl) : -1,
                   g_dui.SliderGetValue ? g_dui.SliderGetValue(sl) : -1);
            activePopup = 2;
        } else if (which == 3) {
            PowerMenuOptions opt = QueryPowerMenuOptions();
            void* row = g_dui.ElemFindDescendent(popupHost, g_dui.StrToID(L"ctPowFlyoutRow"));
            if (!row) return;
            int visCount = 0;
            auto setItemVis = [&](const wchar_t* itemId, bool show) {
                void* el = g_dui.ElemFindDescendent(popupHost, g_dui.StrToID(itemId));
                if (el) g_dui.ElemSetLayoutPos(el, show ? 1 : -3);
                if (show) ++visCount;
            };
            setItemVis(L"ctPowSleep", opt.showSleep);
            setItemVis(L"ctPowHibernate", opt.showHibernate);
            setItemVis(L"ctPowShutdown", opt.showShutdown);
            setItemVis(L"ctPowRestart", opt.showRestart);
            if (visCount == 0) return;
            int dpi = static_cast<int>(GetHostDpi());
            int popW = MulDiv(148, dpi, 96);
            int popH = MulDiv(visCount * 38 + 12, dpi, 96);
            int popX = 0, popY = 0;
            bool positioned = PositionPopupRelative(L"ctTilePower", popW, popH, false, 0.0f, popX, popY);
            g_dui.ElemSetLayoutPos(popupHost, positioned ? absLayoutPos : 3);
            if (g_dui.ElemSetVisible) g_dui.ElemSetVisible(popupHost, true);
            g_dui.ElemSetLayoutPos(row, 4);
            activePopup = 3;
        } else if (which == 5) {
            void* row = g_dui.ElemFindDescendent(popupHost, g_dui.StrToID(L"ctNotifFlyoutRow"));
            if (!row) return;
            bool cur = GetNotificationsEnabled();
            int visCount = 0;
            auto setItemVis = [&](const wchar_t* itemId, bool show) {
                void* el = g_dui.ElemFindDescendent(popupHost, g_dui.StrToID(itemId));
                if (el) g_dui.ElemSetLayoutPos(el, show ? 1 : -3);
                if (show) ++visCount;
            };
            setItemVis(L"ctNotifHide1", cur);
            setItemVis(L"ctNotifHide3", cur);
            setItemVis(L"ctNotifHide8", cur);
            setItemVis(L"ctNotifShow", !cur);
            if (visCount == 0) return;
            int dpi = static_cast<int>(GetHostDpi());
            int popW = MulDiv(176, dpi, 96);
            int popH = MulDiv(visCount * 38 + 12, dpi, 96);
            int popX = 0, popY = 0;
            bool positioned = PositionPopupRelative(L"ctTileNotifications", popW, popH, false, 0.0f, popX, popY);
            g_dui.ElemSetLayoutPos(popupHost, positioned ? absLayoutPos : 3);
            if (g_dui.ElemSetVisible) g_dui.ElemSetVisible(popupHost, true);
            g_dui.ElemSetLayoutPos(row, 4);
            activePopup = 5;
        } else if (which == 4) {
            {
                HWND hwndOwner = GetActiveWindow();
                if (!hwndOwner) hwndOwner = GetForegroundWindow();
                RECT rcClient{};
                if (hwndOwner && GetClientRect(hwndOwner, &rcClient)) {
                    UINT dpi = 96;
                    if (HMODULE hUser = GetModuleHandleW(L"user32.dll")) {
                        using FnGetDpiForWin = UINT(WINAPI*)(HWND);
                        if (auto pGetDpi = reinterpret_cast<FnGetDpiForWin>(GetProcAddress(hUser, "GetDpiForWindow"))) {
                            UINT d = pGetDpi(hwndOwner);
                            if (d >= 96) dpi = d;
                        }
                    }
                    int leftMargin = MulDiv(40, static_cast<int>(dpi), 96);
                    int tileW = (rcClient.right - 2 * leftMargin) / 3;
                    int topY = rcClient.bottom - MulDiv(179, static_cast<int>(dpi), 96);
                    int tileH = MulDiv(90, static_cast<int>(dpi), 96);
                    RECT rcScreen{leftMargin + 2 * tileW, topY, leftMargin + 3 * tileW, topY + tileH};
                    MapWindowPoints(hwndOwner, nullptr, reinterpret_cast<POINT*>(&rcScreen), 2);

                    if (!inputSwitch) {
                        HRESULT hr = CoCreateInstance(kCLSID_InputSwitchControl, nullptr, CLSCTX_INPROC_SERVER,
                                                      kIID_IInputSwitchControl, reinterpret_cast<void**>(&inputSwitch));
                        if (SUCCEEDED(hr) && inputSwitch) {
                            hr = inputSwitch->Init(4 /* ISCT_SETTINGSPANE */);
                            ModLog(L"InputSwitchControl::Init(SETTINGSPANE) -> hr=0x%08X", static_cast<unsigned>(hr));
                            if (FAILED(hr)) {
                                inputSwitch->Release();
                                inputSwitch = nullptr;
                            }
                        } else {
                            ModLog(L"CoCreateInstance(InputSwitchControl) failed: 0x%08X", static_cast<unsigned>(hr));
                        }
                    }
                    if (inputSwitch) {
                        HRESULT hr = inputSwitch->ShowInputSwitch(&rcScreen);
                        ModLog(L"InputSwitchControl::ShowInputSwitch -> hr=0x%08X", static_cast<unsigned>(hr));
                        if (SUCCEEDED(hr)) return;
                    }
                }
            }

            kbList.clear();
            int count = GetKeyboardLayoutList(0, nullptr);
            if (count > 0) {
                kbList.resize(static_cast<size_t>(count));
                count = GetKeyboardLayoutList(count, kbList.data());
                kbList.resize(static_cast<size_t>(count > 0 ? count : 0));
            }
            if (kbList.empty()) return;

            std::vector<winrt_popup::MenuItemSpec> items;
            for (size_t i = 0; i < kbList.size() && i < 6; ++i) {
                HKL chosen = kbList[i];
                LANGID lang = LOWORD(reinterpret_cast<ULONG_PTR>(chosen));
                wchar_t iso[16]{};
                GetLocaleInfoW(MAKELCID(lang, SORT_DEFAULT), LOCALE_SISO639LANGNAME2, iso, 16);
                for (wchar_t* p = iso; *p; ++p) *p = static_cast<wchar_t>(towupper(*p));
                std::wstring txt = std::wstring(iso[0] ? iso : L"KB") + L"   " + GetKeyboardLayoutDisplayName(chosen);
                items.push_back({txt, [this, chosen]() {
                    ActivateKeyboardLayout(chosen, KLF_SETFORPROCESS);
                    HWND fg = GetForegroundWindow();
                    if (fg) PostMessageW(fg, WM_INPUTLANGCHANGEREQUEST, 0, reinterpret_cast<LPARAM>(chosen));
                    RefreshTiles();
                }});
            }
            items.push_back({L"Language preferences", []() {
                DismissActiveNativePopup();
                LaunchShellTarget(L"ms-settings:regionlanguage");
            }});

            HWND hwndOwner = GetActiveWindow();
            if (!hwndOwner) hwndOwner = GetForegroundWindow();
            RECT rcClient{};
            if (hwndOwner && GetClientRect(hwndOwner, &rcClient)) {
                UINT dpi = 96;
                if (HMODULE hUser = GetModuleHandleW(L"user32.dll")) {
                    using FnGetDpiForWin = UINT(WINAPI*)(HWND);
                    if (auto pGetDpi = reinterpret_cast<FnGetDpiForWin>(GetProcAddress(hUser, "GetDpiForWindow"))) {
                        UINT d = pGetDpi(hwndOwner);
                        if (d >= 96) dpi = d;
                    }
                }
                int leftMargin = MulDiv(40, static_cast<int>(dpi), 96);
                int tileW = (rcClient.right - 2 * leftMargin) / 3;
                int topY = rcClient.bottom - MulDiv(179, static_cast<int>(dpi), 96);
                int tileH = MulDiv(90, static_cast<int>(dpi), 96);
                RECT anchor{leftMargin + 2 * tileW, topY, leftMargin + 3 * tileW, topY + tileH};
                if (winrt_popup::ShowMenu(hwndOwner, anchor, items)) {
                    return;
                }
            }

            void* row = g_dui.ElemFindDescendent(popupHost, g_dui.StrToID(L"ctKbFlyoutRow"));
            if (!row) return;
            for (int i = 0; i < 6; ++i) {
                wchar_t btnId[32]{};
                swprintf_s(btnId, L"ctKbItem%d", i);
                void* btn = g_dui.ElemFindDescendent(popupHost, g_dui.StrToID(btnId));
                if (!btn) continue;
                if (i < static_cast<int>(kbList.size())) {
                    g_dui.ElemSetContentString(btn, items[static_cast<size_t>(i)].label.c_str());
                    g_dui.ElemSetLayoutPos(btn, 1);
                } else {
                    g_dui.ElemSetLayoutPos(btn, -3);
                }
            }
            g_dui.ElemSetLayoutPos(popupHost, 3);
            g_dui.ElemSetLayoutPos(row, 3);
            activePopup = 4;
        }
    }

    void HandlePopupEvent(DuiEvent* ev) {
        if (!ev || !ev->peTarget) return;
        void* resolvedTarget = ev->peTarget;
        ATOM id = g_dui.ElemGetID(ev->peTarget);
        if (!id && g_dui.ElemGetParent) {
            void* cur = ev->peTarget;
            for (int d = 0; cur && d < 6; ++d) {
                cur = g_dui.ElemGetParent(cur);
                if (!cur) break;
                ATOM pid = g_dui.ElemGetID(cur);
                if (pid) {
                    resolvedTarget = cur;
                    id = pid;
                    break;
                }
            }
        }

        if (g_dui.IsSliderEvent(ev)) {
            if (g_dui.SliderGetValue) {
                int val = g_dui.SliderGetValue(resolvedTarget);
                ModLog(L"HandlePopupEvent(slider): target=%p resolved=%p id=%u val=%d", ev->peTarget, resolvedTarget, static_cast<unsigned>(id), val);
                if (id == g_dui.StrToID(L"ctVolSlider")) {
                    SetMasterVolume(val, 0);
                    RefreshTiles();
                    ev->fHandled = true;
                } else if (id == g_dui.StrToID(L"ctBrtSlider")) {
                    SetBrightnessPct(val);
                    RefreshTiles();
                    ev->fHandled = true;
                }
            }
            return;
        }

        if (!g_dui.IsClickEvent(ev)) return;

        if (id == g_dui.StrToID(L"ctVolMuteBtn")) {
            ModLog(L"HandlePopupEvent(ctVolMuteBtn): click");
            SetMasterVolume(-1, 2);
            RefreshTiles();
            ev->fHandled = true;
        } else if (id == g_dui.StrToID(L"ctPowSleep")) {
            HideAllPopups();
            DismissActiveNativePopup();
            ExecuteNativeSleep();
            ev->fHandled = true;
        } else if (id == g_dui.StrToID(L"ctNotifHide1") || id == g_dui.StrToID(L"ctNotifHide3") || id == g_dui.StrToID(L"ctNotifHide8")) {
            ULONGLONG hrs = (id == g_dui.StrToID(L"ctNotifHide1")) ? 1ULL : ((id == g_dui.StrToID(L"ctNotifHide3")) ? 3ULL : 8ULL);
            g_notifRestoreTick.store(GetTickCount64() + hrs * 3600000ULL, std::memory_order_relaxed);
            SetNotificationsEnabled(false);
            HideAllPopups();
            RefreshTiles();
            ev->fHandled = true;
        } else if (id == g_dui.StrToID(L"ctNotifShow")) {
            g_notifRestoreTick.store(0, std::memory_order_relaxed);
            SetNotificationsEnabled(true);
            HideAllPopups();
            RefreshTiles();
            ev->fHandled = true;
        } else if (id == g_dui.StrToID(L"ctPowShutdown")) {
            HideAllPopups();
            DismissActiveNativePopup();
            ExecuteNativeShutdown();
            ev->fHandled = true;
        } else if (id == g_dui.StrToID(L"ctPowHibernate")) {
            HideAllPopups();
            DismissActiveNativePopup();
            ExecuteNativeHibernate();
            ev->fHandled = true;
        } else if (id == g_dui.StrToID(L"ctPowRestart")) {
            HideAllPopups();
            DismissActiveNativePopup();
            ExecuteNativeRestart();
            ev->fHandled = true;
        } else if (id == g_dui.StrToID(L"ctPowLock")) {
            HideAllPopups();
            DismissActiveNativePopup();
            LockWorkStation();
            ev->fHandled = true;
        } else {
            for (int i = 0; i < 6 && i < static_cast<int>(kbList.size()); ++i) {
                wchar_t btnId[32]{};
                swprintf_s(btnId, L"ctKbItem%d", i);
                if (id == g_dui.StrToID(btnId)) {
                    HKL chosen = kbList[static_cast<size_t>(i)];
                    ActivateKeyboardLayout(chosen, KLF_SETFORPROCESS);
                    HWND fg = GetForegroundWindow();
                    if (fg) PostMessageW(fg, WM_INPUTLANGCHANGEREQUEST, 0, reinterpret_cast<LPARAM>(chosen));
                    HideAllPopups();
                    RefreshTiles();
                    ev->fHandled = true;
                    return;
                }
            }
        }
    }

    void OnListenerAttach(void*) override {}
    void OnListenerDetach(void*) override;
    bool OnListenedPropertyChanging(void*, const void*, int, void*, void*) override { return true; }
    void OnListenedPropertyChanged(void*, const void*, int, void*, void*) override {}
    void OnListenedInput(void*, void* pRawInput) override {
        if (!pRawInput || !g_dui.ElemGetID) return;
        struct DuiInputHdr {
            void* peTarget;
            bool fHandled;
            unsigned char pad[3];
            unsigned int nStage;
            unsigned int nDevice;
            unsigned int nCode;
        };
        auto* inp = reinterpret_cast<DuiInputHdr*>(pRawInput);
        if (!inp->peTarget) return;
        if (inp->nDevice != 0 && inp->nDevice != 3) return;
        ATOM id = g_dui.ElemGetID(inp->peTarget);
        void* cur = inp->peTarget;
        for (int d = 0; cur && d < 4 && !id && g_dui.ElemGetParent; ++d) {
            cur = g_dui.ElemGetParent(cur);
            if (cur) id = g_dui.ElemGetID(cur);
        }
        int tileWhich = 0;
        if (id == g_dui.StrToID(L"ctTileVolume")) tileWhich = 1;
        else if (id == g_dui.StrToID(L"ctTileScreen")) tileWhich = 2;

        if (inp->nCode == 1 && tileWhich != 0 && dragTileTarget == 0) {
            wasOpenOnDown = (activePopup == tileWhich);
            dragTileTarget = tileWhich;
            dragMoved = false;
            GetCursorPos(&dragStartScreenPt);
            if (!wasOpenOnDown) {
                TogglePopup(tileWhich);
            }
        } else if (inp->nCode == 3 && dragTileTarget != 0) {
            POINT pt{};
            GetCursorPos(&pt);
            int dx = pt.x - dragStartScreenPt.x;
            int dy = pt.y - dragStartScreenPt.y;
            if (!dragMoved && (dx > 5 || dx < -5 || dy > 5 || dy < -5)) {
                dragMoved = true;
            }
            if (dragMoved && dragTrackBotScreenY > dragTrackTopScreenY && popupHost) {
                float t = static_cast<float>(dragTrackBotScreenY - pt.y) / static_cast<float>(dragTrackBotScreenY - dragTrackTopScreenY);
                if (t < 0.0f) t = 0.0f;
                if (t > 1.0f) t = 1.0f;
                int pct = static_cast<int>(t * 100.0f + 0.5f);
                const wchar_t* slId = (dragTileTarget == 1) ? L"ctVolSlider" : L"ctBrtSlider";
                void* sl = g_dui.ElemFindDescendent(popupHost, g_dui.StrToID(slId));
                if (sl && g_dui.SliderSetValue) g_dui.SliderSetValue(sl, pct, false);
                if (dragTileTarget == 1) SetMasterVolume(pct, 0);
                else SetBrightnessPct(pct);
                RefreshTiles();
                inp->fHandled = true;
            }
        } else if ((inp->nCode == 2 || inp->nCode == 5) && dragTileTarget != 0) {
            if (dragMoved || wasOpenOnDown) {
                HideAllPopups();
            }
            suppressNextTileClick = true;
            dragTileTarget = 0;
            dragMoved = false;
            wasOpenOnDown = false;
        }
    }

    void OnListenedEvent(void*, DuiEvent* ev) override {
        if (!ev || !ev->peTarget || !g_dui.IsClickEvent(ev)) return;
        ATOM id = g_dui.ElemGetID(ev->peTarget);
        if (!id && g_dui.ElemGetParent) {
            void* p = g_dui.ElemGetParent(ev->peTarget);
            if (p) id = g_dui.ElemGetID(p);
        }

        if (id == g_dui.StrToID(L"ctTileNetwork")) {
            HideAllPopups();
            if (settingsUI) {
                vanListener = OpenInHostNetworksPane(settingsUI, this, vanListener);
                if (vanListener) {
                    ev->fHandled = true;
                    return;
                }
            }
            DismissActiveNativePopup();
            if (!TryOpenNativeNetworkFlyout(nullptr)) {
                LaunchShellTarget(L"ms-availablenetworks:");
            }
            ev->fHandled = true;
        } else if (id == g_dui.StrToID(L"ctTileVolume")) {
            if (suppressNextTileClick) { suppressNextTileClick = false; }
            else { TogglePopup(1); }
            ev->fHandled = true;
        } else if (id == g_dui.StrToID(L"ctTileScreen")) {
            if (suppressNextTileClick) { suppressNextTileClick = false; }
            else { TogglePopup(2); }
            ev->fHandled = true;
        } else if (id == g_dui.StrToID(L"ctTileNotifications")) {
            TogglePopup(5);
            ev->fHandled = true;
        } else if (id == g_dui.StrToID(L"ctTilePower")) {
            TogglePopup(3);
            ev->fHandled = true;
        } else if (id == g_dui.StrToID(L"ctTileKeyboard")) {
            TogglePopup(4);
            ev->fHandled = true;
        } else if ((btnChangePcSettings && (ev->peTarget == btnChangePcSettings || (g_dui.ElemGetParent && g_dui.ElemGetParent(ev->peTarget) == btnChangePcSettings))) || id == g_dui.StrToID(L"ctChangePcSettings")) {
            HideAllPopups();
            DismissActiveNativePopup();
            LaunchShellTarget(L"ms-settings:");
            ev->fHandled = true;
        }
    }

private:
    void SetDescText(void* root, const wchar_t* elemId, const std::wstring& text) {
        if (!root) return;
        void* el = g_dui.ElemFindDescendent(root, g_dui.StrToID(elemId));
        if (el) g_dui.ElemSetContentString(el, text.c_str());
    }

    void SetDescIcon(void* root, const wchar_t* elemId, const unsigned char data[256]) {
        if (!root) return;
        void* el = g_dui.ElemFindDescendent(root, g_dui.StrToID(elemId));
        if (el) SetWin8IconOnElement(el, data);
    }
};

class SettingsPopupHostListener : public IDuiElementListener {
public:
    SettingsFlyoutListener* owner = nullptr;
    void OnListenerAttach(void*) override {}
    void OnListenerDetach(void*) override {
        if (owner) owner->popListener = nullptr;
        delete this;
    }
    bool OnListenedPropertyChanging(void*, const void*, int, void*, void*) override { return true; }
    void OnListenedPropertyChanged(void* peFrom, const void* ppi, int, void*, void*) override {
        if (!owner || !peFrom || !ppi || !g_dui.SliderThumbPosProp || !g_dui.SliderGetValue) return;
        if (ppi == g_dui.SliderThumbPosProp()) {
            ATOM id = g_dui.ElemGetID ? g_dui.ElemGetID(peFrom) : 0;
            int val = g_dui.SliderGetValue(peFrom);
            if (id == g_dui.StrToID(L"ctVolSlider")) {
                SetMasterVolume(val, 0);
                owner->RefreshTiles();
            } else if (id == g_dui.StrToID(L"ctBrtSlider")) {
                SetBrightnessPct(val);
                owner->RefreshTiles();
            }
        }
    }
    void OnListenedInput(void*, void*) override {}
    void OnListenedEvent(void*, DuiEvent* ev) override {
        if (owner) owner->HandlePopupEvent(ev);
    }
};

class SliderValueListener : public IDuiElementListener {
public:
    SettingsFlyoutListener* owner = nullptr;
    bool isVolume = true;
    void OnListenerAttach(void*) override {}
    void OnListenerDetach(void*) override;
    bool OnListenedPropertyChanging(void*, const void*, int, void*, void*) override { return true; }
    void OnListenedPropertyChanged(void* peFrom, const void* ppi, int, void*, void*) override {
        if (!owner || !peFrom || !ppi || !g_dui.SliderThumbPosProp || !g_dui.SliderGetValue) return;
        if (ppi == g_dui.SliderThumbPosProp()) {
            int val = g_dui.SliderGetValue(peFrom);
            if (isVolume) SetMasterVolume(val, 0);
            else SetBrightnessPct(val);
            owner->RefreshTiles();
        }
    }
    void OnListenedInput(void*, void*) override {}
    void OnListenedEvent(void*, DuiEvent* ev) override {
        if (owner) owner->HandlePopupEvent(ev);
    }
};

void NativeNetworksPaneListener::ReturnToSettings() {
    ResetSettingsViewFromNetworks(settingsUI, this);
    if (settingsOwner) {
        settingsOwner->RefreshTiles();
    }
}

void SliderValueListener::OnListenerDetach(void*) {
    if (owner) {
        if (isVolume && owner->volSlListener == this) owner->volSlListener = nullptr;
        else if (!isVolume && owner->brtSlListener == this) owner->brtSlListener = nullptr;
    }
    delete this;
}

void SettingsFlyoutListener::OnListenerDetach(void*) {
    if (popListener) popListener->owner = nullptr;
    if (volSlListener) volSlListener->owner = nullptr;
    if (brtSlListener) brtSlListener->owner = nullptr;
    if (inputSwitch) {
        inputSwitch->Release();
        inputSwitch = nullptr;
    }
    delete this;
}

void InjectSettingsSixPack(void* pSettingsUI, bool isDesktop) {
    if (!pSettingsUI || !g_dui.Load()) return;
    if (g_dui.ElemFindDescendent(pSettingsUI, g_dui.StrToID(L"ctRestoredSystemPane"))) return;

    bool hasNativeSettingsBtn = (g_pSettingsButtonCreate != nullptr);
    DWORD divCol = GetImmersiveColorByName(L"ImmersiveSaturatedDivider", 0x48FFFFFF);
    std::wstring divStr = ArgbStr(divCol, 0x48);

    void* oldSysPane = g_dui.ElemFindDescendent(pSettingsUI, g_dui.StrToID(L"eSystemPane"));
    if (oldSysPane && g_dui.ElemSetLayoutPos) g_dui.ElemSetLayoutPos(oldSysPane, -3);

    int nativeBtnsCreated = 0;

    if (isDesktop) {
        // Populate native eApplicationPaneData directly (identical to native UWP apps like Scan)
        void* appPaneData = g_dui.ElemFindDescendent(pSettingsUI, g_dui.StrToID(L"eApplicationPaneData"));
        void* appName = g_dui.ElemFindDescendent(pSettingsUI, g_dui.StrToID(L"eApplicationName"));
        void* appPub = g_dui.ElemFindDescendent(pSettingsUI, g_dui.StrToID(L"eApplicationPublisher"));
        void* appErr = g_dui.ElemFindDescendent(pSettingsUI, g_dui.StrToID(L"eApplicationErrorText"));
        void* btnSection = g_dui.ElemFindDescendent(pSettingsUI, g_dui.StrToID(L"eApplicationButtonsSection"));
        void* emptyPane = g_dui.ElemFindDescendent(pSettingsUI, g_dui.StrToID(L"eApplicationPaneEmpty"));
        void* progPane = g_dui.ElemFindDescendent(pSettingsUI, g_dui.StrToID(L"eApplicationPaneProgress"));
        if (appName && g_dui.ElemSetContentString) {
            g_dui.ElemSetContentString(appName, L"Desktop");
            if (g_dui.ElemSetLayoutPos) g_dui.ElemSetLayoutPos(appName, 1);
        }
        if (appPub && g_dui.ElemSetLayoutPos) g_dui.ElemSetLayoutPos(appPub, -3);
        if (appErr && g_dui.ElemSetLayoutPos) g_dui.ElemSetLayoutPos(appErr, -3);
        if (emptyPane && g_dui.ElemSetLayoutPos) g_dui.ElemSetLayoutPos(emptyPane, -3);
        if (progPane && g_dui.ElemSetLayoutPos) g_dui.ElemSetLayoutPos(progPane, -3);
        if (appPaneData && g_dui.ElemSetLayoutPos) g_dui.ElemSetLayoutPos(appPaneData, 4);
        if (btnSection && hasNativeSettingsBtn && g_dui.ElemAdd) {
            auto* deskListener = new DesktopAppSettingsListener();
            auto addNativeBtn = [&](const wchar_t* label, void*& outPtr) {
                void* btn = nullptr;
                HRESULT bhr = g_pSettingsButtonCreate(label, nullptr, nullptr, nullptr, nullptr, nullptr, &btn);
                if (SUCCEEDED(bhr) && btn) {
                    if (SUCCEEDED(g_dui.ElemAdd(btnSection, btn))) {
                        outPtr = btn;
                        ++nativeBtnsCreated;
                    }
                }
            };
            addNativeBtn(L"Control Panel", deskListener->btnControlPanel);
            addNativeBtn(L"Personalization", deskListener->btnPersonalization);
            addNativeBtn(L"PC info", deskListener->btnPcInfo);
            addNativeBtn(L"Help", deskListener->btnHelp);
            g_dui.ElemAddListener(btnSection, deskListener);
        }
    }
    std::wstring xml;
    xml += L"<duixml>";
    xml += L"<Element resid=\"ctSystemPane\" id=\"atom(ctRestoredSystemPane)\" layoutpos=\"bottom\" height=\"283rp\" layout=\"borderlayout()\" behaviors=\"PVL::AnimationTrap();PVL::EnsureLayered()\">";
    xml += L"  <Element layoutpos=\"top\" height=\"1rp\" padding=\"rect(40rp,0rp,40rp,0rp)\" layout=\"borderlayout()\"><Element layoutpos=\"client\" background=\"" + divStr + L"\"/></Element>";
    xml += L"  <Element layoutpos=\"top\" layout=\"gridlayout(-1,1)\" height=\"204rp\" padding=\"rect(0rp,14rp,0rp,10rp)\">";
    xml += L"    <Element layout=\"gridlayout(1,3)\" padding=\"rect(40rp,0rp,40rp,0rp)\">";
    xml += L"      <TouchButton id=\"atom(ctTileNetwork)\" sheet=\"ctWidgetStyle\" class=\"clSettingsWidget\" layout=\"verticalflowlayout(0,2,2,0)\" active=\"mouse|keyboard|pointer\">";
    xml += L"        <Element id=\"atom(ctNetIcon)\" class=\"clSettingsWidgetIcon\"/>";
    xml += L"        <RichText id=\"atom(ctNetStatus)\" class=\"clSettingsWidgetText\" content=\"Network\"/>";
    xml += L"      </TouchButton>";
    xml += L"      <TouchButton id=\"atom(ctTileVolume)\" sheet=\"ctWidgetStyle\" class=\"clSettingsWidget\" layout=\"verticalflowlayout(0,2,2,0)\" active=\"mouse|keyboard|pointer\">";
    xml += L"        <Element id=\"atom(ctVolIcon)\" class=\"clSettingsWidgetIcon\"/>";
    xml += L"        <RichText id=\"atom(ctVolText)\" class=\"clSettingsWidgetText\" content=\"Volume\"/>";
    xml += L"      </TouchButton>";
    xml += L"      <TouchButton id=\"atom(ctTileScreen)\" sheet=\"ctWidgetStyle\" class=\"clSettingsWidget\" layout=\"verticalflowlayout(0,2,2,0)\" active=\"mouse|keyboard|pointer\">";
    xml += L"        <Element id=\"atom(ctBrtIcon)\" class=\"clSettingsWidgetIcon\"/>";
    xml += L"        <RichText id=\"atom(ctBrtText)\" class=\"clSettingsWidgetText\" content=\"Brightness\"/>";
    xml += L"      </TouchButton>";
    xml += L"    </Element>";
    xml += L"    <Element layout=\"gridlayout(1,3)\" padding=\"rect(40rp,0rp,40rp,0rp)\">";
    xml += L"      <TouchButton id=\"atom(ctTileNotifications)\" sheet=\"ctWidgetStyle\" class=\"clSettingsWidget\" layout=\"verticalflowlayout(0,2,2,0)\" active=\"mouse|keyboard|pointer\">";
    xml += L"        <Element id=\"atom(ctNotifIcon)\" class=\"clSettingsWidgetIcon\"/>";
    xml += L"        <RichText id=\"atom(ctNotifText)\" class=\"clSettingsWidgetText\" content=\"Notifications\"/>";
    xml += L"      </TouchButton>";
    xml += L"      <TouchButton id=\"atom(ctTilePower)\" sheet=\"ctWidgetStyle\" class=\"clSettingsWidget\" layout=\"verticalflowlayout(0,2,2,0)\" active=\"mouse|keyboard|pointer\">";
    xml += L"        <Element id=\"atom(ctPowIcon)\" class=\"clSettingsWidgetIcon\"/>";
    xml += L"        <RichText id=\"atom(ctPowText)\" class=\"clSettingsWidgetText\" content=\"Power\"/>";
    xml += L"      </TouchButton>";
    xml += L"      <TouchButton id=\"atom(ctTileKeyboard)\" sheet=\"ctWidgetStyle\" class=\"clSettingsWidget\" layout=\"verticalflowlayout(0,2,2,0)\" active=\"mouse|keyboard|pointer\">";
    xml += L"        <RichText id=\"atom(ctKbCode)\" class=\"clSettingsWidgetIcon\" font=\"12pt;Bold;None;Segoe UI\" content=\"ENG\"/>";
    xml += L"        <RichText id=\"atom(ctKbName)\" class=\"clSettingsWidgetText\" content=\"Keyboard\"/>";
    xml += L"      </TouchButton>";
    xml += L"    </Element>";
    xml += L"  </Element>";
    xml += L"  <Element id=\"atom(ctChangePcSection)\" layoutpos=\"top\" layout=\"borderlayout()\">";
    if (!hasNativeSettingsBtn) {
        xml += L"    <TouchButton id=\"atom(ctChangePcSettings)\" class=\"clSettingsButton\" layoutpos=\"top\" layout=\"borderlayout()\" active=\"keyboard|mouse|pointer|nosyncfocus\">";
        xml += L"      <RichText layoutpos=\"client\" class=\"clSettingsButtonText\" contentalign=\"middleright|endellipsis\" content=\"Change PC settings\"/>";
        xml += L"    </TouchButton>";
    }
    xml += L"  </Element>";
    xml += L"</Element>";
    xml += L"<stylesheets><style resid=\"ctWidgetStyle\" base=\"ressheet(ImmersiveSettingsStyles, library(twinui.dll), Styles)\"/></stylesheets></duixml>";

    void* panel = CreateDuiFragmentInto(pSettingsUI, xml, L"ctSystemPane", false);
    if (!panel) {
        ModLog(L"SettingsUI::Initialize hook: failed to inject ctSystemPane");
        return;
    }

    void* chgBtnPtr = nullptr;
    if (hasNativeSettingsBtn && g_dui.ElemAdd) {
        void* chgSection = g_dui.ElemFindDescendent(panel, g_dui.StrToID(L"ctChangePcSection"));
        if (chgSection) {
            void* btn = nullptr;
            if (SUCCEEDED(g_pSettingsButtonCreate(L"Change PC settings", nullptr, nullptr, nullptr, nullptr, nullptr, &btn)) && btn) {
                if (SUCCEEDED(g_dui.ElemAdd(chgSection, btn))) {
                    chgBtnPtr = btn;
                    ++nativeBtnsCreated;
                    // Right-align Change PC settings text like native Windows 8.1 (middleright|endellipsis)
                    void* txtEl = g_dui.ElemFindDescendent(btn, g_dui.StrToID(L"eSettingsButtonText"));
                    if (txtEl && g_dui.ElemGetContentAlign && g_dui.ElemSetContentAlign) {
                        int curAlign = g_dui.ElemGetContentAlign(txtEl);
                        g_dui.ElemSetContentAlign(txtEl, (curAlign & ~0x3) | 0x2);
                    }
                }
            }
        }
    }

    std::wstring popXml;
    popXml += L"<duixml>";
    popXml += L"<Element resid=\"ctPopHost\" id=\"atom(ctPopupHost)\" layoutpos=\"absolute\" visible=\"false\" layout=\"borderlayout()\" sheet=\"ctLightFlyoutStyle\" behaviors=\"PVL::AnimationTrap();PVL::EnsureLayered()\">";
    popXml += L"  <Element id=\"atom(ctVolFlyoutRow)\" layoutpos=\"none\" class=\"ctLightBox\" width=\"66rp\" padding=\"rect(10rp,10rp,10rp,10rp)\" layout=\"borderlayout()\">";
    popXml += L"    <TouchButton id=\"atom(ctVolMuteBtn)\" class=\"VolScrButtonClass\" layoutpos=\"top\" width=\"46rp\" height=\"34rp\" margin=\"rect(0rp,0rp,0rp,10rp)\" content=\"&#xE15D;\"/>";
    popXml += L"    <Element layoutpos=\"top\" background=\"argb(255,217,217,217)\" height=\"1rp\" margin=\"rect(0rp,0rp,0rp,10rp)\"/>";
    popXml += L"    <TouchSlider id=\"atom(ctVolSlider)\" IsVertical=\"true\" layoutpos=\"top\" width=\"46rp\" height=\"175rp\" tooltip=\"true\" accrole=\"slider\" padding=\"rect(16rp,5rp,0rp,5rp)\" active=\"mouse|keyboard|pointer|nosyncfocus\"/>";
    popXml += L"  </Element>";
    popXml += L"  <Element id=\"atom(ctBrtFlyoutRow)\" layoutpos=\"none\" class=\"ctLightBox\" width=\"66rp\" padding=\"rect(10rp,10rp,10rp,10rp)\" layout=\"borderlayout()\">";
    popXml += L"    <RichText layoutpos=\"top\" font=\"20pt;Normal;None;Segoe MDL2 Assets\" foreground=\"argb(255,0,0,0)\" background=\"argb(0,0,0,0)\" contentalign=\"middlecenter\" width=\"46rp\" height=\"34rp\" margin=\"rect(0rp,0rp,0rp,10rp)\" content=\"&#xE706;\"/>";
    popXml += L"    <Element layoutpos=\"top\" background=\"argb(255,217,217,217)\" height=\"1rp\" margin=\"rect(0rp,0rp,0rp,10rp)\"/>";
    popXml += L"    <TouchSlider id=\"atom(ctBrtSlider)\" IsVertical=\"true\" layoutpos=\"top\" width=\"46rp\" height=\"175rp\" tooltip=\"true\" accrole=\"slider\" padding=\"rect(16rp,5rp,0rp,5rp)\" active=\"mouse|keyboard|pointer|nosyncfocus\"/>";
    popXml += L"  </Element>";
    popXml += L"  <Element id=\"atom(ctPowFlyoutRow)\" layoutpos=\"none\" class=\"ctLightBox\" padding=\"rect(0rp,5rp,0rp,5rp)\" layout=\"borderlayout()\">";
    popXml += L"    <TouchButton id=\"atom(ctPowSleep)\" class=\"ctLightMenuItem\" layoutpos=\"none\" content=\"Sleep\"/>";
    popXml += L"    <TouchButton id=\"atom(ctPowHibernate)\" class=\"ctLightMenuItem\" layoutpos=\"none\" content=\"Hibernate\"/>";
    popXml += L"    <TouchButton id=\"atom(ctPowShutdown)\" class=\"ctLightMenuItem\" layoutpos=\"none\" content=\"Shut down\"/>";
    popXml += L"    <TouchButton id=\"atom(ctPowRestart)\" class=\"ctLightMenuItem\" layoutpos=\"none\" content=\"Restart\"/>";
    popXml += L"  </Element>";
    popXml += L"  <Element id=\"atom(ctNotifFlyoutRow)\" layoutpos=\"none\" class=\"ctLightBox\" padding=\"rect(0rp,5rp,0rp,5rp)\" layout=\"borderlayout()\">";
    popXml += L"    <TouchButton id=\"atom(ctNotifHide1)\" class=\"ctLightMenuItem\" layoutpos=\"none\" content=\"Hide for 1 hour\"/>";
    popXml += L"    <TouchButton id=\"atom(ctNotifHide3)\" class=\"ctLightMenuItem\" layoutpos=\"none\" content=\"Hide for 3 hours\"/>";
    popXml += L"    <TouchButton id=\"atom(ctNotifHide8)\" class=\"ctLightMenuItem\" layoutpos=\"none\" content=\"Hide for 8 hours\"/>";
    popXml += L"    <TouchButton id=\"atom(ctNotifShow)\" class=\"ctLightMenuItem\" layoutpos=\"none\" content=\"Show notifications\"/>";
    popXml += L"  </Element>";
    popXml += L"  <Element id=\"atom(ctKbFlyoutRow)\" layoutpos=\"none\" class=\"ctLightBox\" padding=\"rect(0rp,5rp,0rp,5rp)\" layout=\"borderlayout()\">";
    popXml += L"    <TouchButton id=\"atom(ctKbItem0)\" class=\"ctLightMenuItem\" layoutpos=\"none\" content=\"\"/>";
    popXml += L"    <TouchButton id=\"atom(ctKbItem1)\" class=\"ctLightMenuItem\" layoutpos=\"none\" content=\"\"/>";
    popXml += L"    <TouchButton id=\"atom(ctKbItem2)\" class=\"ctLightMenuItem\" layoutpos=\"none\" content=\"\"/>";
    popXml += L"    <TouchButton id=\"atom(ctKbItem3)\" class=\"ctLightMenuItem\" layoutpos=\"none\" content=\"\"/>";
    popXml += L"    <TouchButton id=\"atom(ctKbItem4)\" class=\"ctLightMenuItem\" layoutpos=\"none\" content=\"\"/>";
    popXml += L"    <TouchButton id=\"atom(ctKbItem5)\" class=\"ctLightMenuItem\" layoutpos=\"none\" content=\"\"/>";
    popXml += L"  </Element>";
    popXml += L"</Element>";
    popXml += L"<stylesheets><style resid=\"ctLightFlyoutStyle\" base=\"ressheet(ImmersiveStyles, library(dui70.dll), Light)\">";
    popXml += L"  <Element background=\"argb(0,0,0,0)\"/>";
    popXml += L"  <if class=\"ctLightBox\"><Element background=\"argb(255,255,255,255)\" borderthickness=\"rect(1rp,1rp,1rp,1rp)\" bordercolor=\"argb(255,0,0,0)\"/></if>";
    popXml += L"  <if class=\"VolScrButtonClass\">";
    popXml += L"    <TouchButton font=\"20pt;Normal;None;Segoe UI Symbol\" background=\"argb(0,0,0,0)\" foreground=\"argb(255,0,0,0)\" borderthickness=\"rect(0rp,0rp,0rp,0rp)\" padding=\"rect(6rp,1rp,6rp,1rp)\" active=\"keyboard|mouse|pointer|nosyncfocus\"/>";
    popXml += L"    <if mousefocused=\"true\"><TouchButton background=\"argb(255,229,229,229)\" foreground=\"argb(255,0,0,0)\"/></if>";
    popXml += L"    <if pressed=\"true\"><TouchButton background=\"argb(255,204,204,204)\" foreground=\"argb(255,0,0,0)\"/></if>";
    popXml += L"  </if>";
    popXml += L"  <if class=\"ctLightMenuItem\">";
    popXml += L"    <TouchButton height=\"38rp\" padding=\"rect(20rp,9rp,20rp,11rp)\" font=\"11pt;Normal;None;Segoe UI\" contentalign=\"middleleft|endellipsis\" background=\"argb(0,0,0,0)\" foreground=\"argb(255,0,0,0)\" borderthickness=\"rect(0rp,0rp,0rp,0rp)\" active=\"keyboard|mouse|pointer|nosyncfocus\"/>";
    popXml += L"    <if mousefocused=\"true\"><TouchButton background=\"argb(255,229,229,229)\" foreground=\"argb(255,0,0,0)\"/></if>";
    popXml += L"    <if pressed=\"true\"><TouchButton background=\"argb(255,204,204,204)\" foreground=\"argb(255,0,0,0)\"/></if>";
    popXml += L"  </if>";
    popXml += L"</style></stylesheets></duixml>";
    void* popHost = CreateDuiFragmentInto(pSettingsUI, popXml, L"ctPopHost", false);

    auto* listener = new SettingsFlyoutListener();
    listener->settingsUI = pSettingsUI;
    listener->rootPanel = panel;
    listener->popupHost = popHost;
    if (popHost) {
        if (g_dui.ElemGetLayoutPos) {
            int lp = g_dui.ElemGetLayoutPos(popHost);
            if (lp != -3) listener->absLayoutPos = lp;
        }
        g_dui.ElemSetLayoutPos(popHost, -3);
    }
    listener->btnChangePcSettings = chgBtnPtr;
    listener->RefreshTiles();
    g_dui.ElemAddListener(panel, listener);

    if (popHost) {
        auto* popListener = new SettingsPopupHostListener();
        popListener->owner = listener;
        listener->popListener = popListener;
        g_dui.ElemAddListener(popHost, popListener);
        if (void* volSl = g_dui.ElemFindDescendent(popHost, g_dui.StrToID(L"ctVolSlider"))) {
            auto* sl = new SliderValueListener();
            sl->owner = listener;
            sl->isVolume = true;
            listener->volSlListener = sl;
            g_dui.ElemAddListener(volSl, sl);
        }
        if (void* brtSl = g_dui.ElemFindDescendent(popHost, g_dui.StrToID(L"ctBrtSlider"))) {
            auto* sl = new SliderValueListener();
            sl->owner = listener;
            sl->isVolume = false;
            listener->brtSlListener = sl;
            g_dui.ElemAddListener(brtSl, sl);
        }
    }

    ModLog(L"SettingsUI::Initialize hook: injected native Win8.1 Settings (isDesktop=%d, nativeBtns=%d, popHost=%p) into SettingsUI=%p",
           isDesktop ? 1 : 0, nativeBtnsCreated, popHost, pSettingsUI);
}
// ---------------------------------------------------------------------------
// 2. DEVICES CHARM: Native In-Host Play / Print / Project Tiles -> Native CDevicesFlow
// ---------------------------------------------------------------------------
class DevicesFlyoutListener : public IDuiElementListener {
public:
    void* rootPanel = nullptr;
    HWND hwndProxy = nullptr;

    void ShowSubView(const wchar_t* viewId) {
        if (!rootPanel || !g_dui.ElemSetLayoutPos) return;
        const wchar_t* views[] = {L"ctDevMainList", L"ctDevPlayView"};
        for (const wchar_t* v : views) {
            void* el = g_dui.ElemFindDescendent(rootPanel, g_dui.StrToID(v));
            if (el) g_dui.ElemSetLayoutPos(el, (_wcsicmp(v, viewId) == 0) ? 1 : -3);
        }
    }

    void OnListenerAttach(void*) override {}
    void OnListenerDetach(void*) override { delete this; }
    bool OnListenedPropertyChanging(void*, const void*, int, void*, void*) override { return true; }
    void OnListenedPropertyChanged(void*, const void*, int, void*, void*) override {}
    void OnListenedInput(void*, void*) override {}

    void OnListenedEvent(void*, DuiEvent* ev) override {
        if (!ev || !ev->peTarget || !g_dui.IsClickEvent(ev)) return;
        void* target = ev->peTarget;
        ATOM id = g_dui.ElemGetID(target);
        if (!id && g_dui.ElemGetParent) {
            void* p1 = g_dui.ElemGetParent(target);
            if (p1) id = g_dui.ElemGetID(p1);
        }
        wchar_t idName[64] = {};
        if (id) GetAtomNameW(id, idName, 64);
        ModLog(L"Devices click: target=%p id=%u (%s) hwndProxy=%p", target, static_cast<unsigned>(id), idName, hwndProxy);

        // Native twinui.dll DeviceHierarchy::s_ProxyWndProc handles WM_USER+2 (0x402):
        //   1 = PrintFlow (in-host native print pane)
        // Play & Project are rendered natively in-host here (never launching ShellHost.exe)
        constexpr UINT kWmShowDevicesFlow = WM_USER + 2;
        if (id == g_dui.StrToID(L"ctDevPlay")) {
            ShowSubView(L"ctDevPlayView");
            ev->fHandled = true;
        } else if (id == g_dui.StrToID(L"ctDevPrint")) {
            if (hwndProxy && IsWindow(hwndProxy)) {
                PostMessageW(hwndProxy, kWmShowDevicesFlow, 0, 1);
            }
            ev->fHandled = true;
        } else if (id == g_dui.StrToID(L"ctDevProject")) {
            if (hwndProxy && IsWindow(hwndProxy)) {
                PostMessageW(hwndProxy, kWmShowDevicesFlow, 0, 8);
            }
            ev->fHandled = true;
        } else if (id == g_dui.StrToID(L"ctDevBackPlay")) {
            ShowSubView(L"ctDevMainList");
            ev->fHandled = true;
        } else if (id == g_dui.StrToID(L"ctPlayWireless")) {
            DismissActiveNativePopup();
            LaunchShellTarget(L"ms-settings-connectabledevices:devicediscovery");
            ev->fHandled = true;
        }
    }
};

void InjectDevicesTiles(void* pDeviceHierarchy) {
    if (!pDeviceHierarchy || !g_dui.Load()) return;
    if (g_dui.ElemFindDescendent(pDeviceHierarchy, g_dui.StrToID(L"ctRestoredDevicesPane"))) return;

    void* container = pDeviceHierarchy;
    void* tapElem = g_dui.ElemFindDescendent(pDeviceHierarchy, g_dui.StrToID(L"eTapToSendView"));
    if (tapElem && g_dui.ElemGetParent) {
        void* p = g_dui.ElemGetParent(tapElem);
        if (p) container = p;
    }

    // Verified in twinui.dll (Win11 26100/26200 x64) DeviceHierarchy::InitializeUI:
    // m_hwndProxy is stored at offset +0x1C0 on DeviceHierarchy.
    HWND hwndProxy = *reinterpret_cast<HWND*>(reinterpret_cast<unsigned char*>(pDeviceHierarchy) + 0x1C0);
    if (!hwndProxy || !IsWindow(hwndProxy)) {
        ModLog(L"DeviceHierarchy::InitializeUI: m_hwndProxy=%p invalid", hwndProxy);
        hwndProxy = nullptr;
    }

    std::wstring xml;
    xml += L"<duixml>";
    xml += L"<Element resid=\"ctDevPane\" id=\"atom(ctRestoredDevicesPane)\" layoutpos=\"client\" layout=\"borderlayout()\" sheet=\"ctDevStyle\">";
    // Main Devices view (Play / Print / Project)
    xml += L"  <Element id=\"atom(ctDevMainList)\" layoutpos=\"top\" layout=\"borderlayout()\" padding=\"rect(0rp,8rp,0rp,8rp)\">";
    xml += L"    <TouchButton id=\"atom(ctDevPlay)\" class=\"ctDevRow\" layoutpos=\"top\" layout=\"borderlayout()\"><RichText layoutpos=\"left\" class=\"ctDevIco\" content=\"&#xE768;\"/><RichText layoutpos=\"client\" class=\"ctDevTxt\" content=\"Play\"/></TouchButton>";
    xml += L"    <TouchButton id=\"atom(ctDevPrint)\" class=\"ctDevRow\" layoutpos=\"top\" layout=\"borderlayout()\"><RichText layoutpos=\"left\" class=\"ctDevIco\" content=\"&#xE749;\"/><RichText layoutpos=\"client\" class=\"ctDevTxt\" content=\"Print\"/></TouchButton>";
    xml += L"    <TouchButton id=\"atom(ctDevProject)\" class=\"ctDevRow\" layoutpos=\"top\" layout=\"borderlayout()\"><RichText layoutpos=\"left\" class=\"ctDevIco\" content=\"&#xE7F4;\"/><RichText layoutpos=\"client\" class=\"ctDevTxt\" content=\"Project\"/></TouchButton>";
    xml += L"  </Element>";
    // In-host Play sub-view
    xml += L"  <Element id=\"atom(ctDevPlayView)\" layoutpos=\"none\" layout=\"borderlayout()\" padding=\"rect(0rp,4rp,0rp,8rp)\">";
    xml += L"    <TouchButton id=\"atom(ctDevBackPlay)\" class=\"ctDevBack\" layoutpos=\"top\" layout=\"borderlayout()\"><RichText layoutpos=\"left\" class=\"ctDevBackIco\" content=\"&#xE72B;\"/><RichText layoutpos=\"client\" class=\"ctDevBackTxt\" content=\"Play\"/></TouchButton>";
    xml += L"    <RichText layoutpos=\"top\" class=\"ctDevNote\" content=\"You can only play from apps.\"/>";
    xml += L"    <TouchButton id=\"atom(ctPlayWireless)\" class=\"ctDevRow\" layoutpos=\"top\" layout=\"borderlayout()\"><RichText layoutpos=\"left\" class=\"ctDevIco\" content=\"&#xEC15;\"/><RichText layoutpos=\"client\" class=\"ctDevSubTxt\" content=\"Add a wireless display\"/></TouchButton>";
    xml += L"  </Element>";
    xml += L"</Element>";
    xml += L"<stylesheets><style resid=\"ctDevStyle\" base=\"ressheet(ImmersiveStyles, library(dui70.dll), Dark)\">";
    xml += L"  <Element background=\"ImmersiveControlTransparent\"/>";
    xml += L"  <RichText background=\"ImmersiveControlTransparent\"/>";
    xml += L"  <TouchButton background=\"ImmersiveControlTransparent\" foreground=\"ImmersiveSaturatedPrimaryText\" borderthickness=\"rect(0rp,0rp,0rp,0rp)\" edgehighlightthickness=\"rect(0rp,0rp,0rp,0rp)\" active=\"keyboard|mouse|pointer\" accessible=\"true\" accrole=\"pushbutton\"/>";
    xml += L"  <if mousewithin=\"true\"><TouchButton background=\"ImmersiveSaturatedHoverBackground\" foreground=\"ImmersiveSaturatedHoverPrimaryText\"/><RichText background=\"ImmersiveControlTransparent\"/></if>";
    xml += L"  <if pressed=\"true\"><TouchButton background=\"ImmersiveSaturatedSettingCharmSystemPaneButtonPressed\" foreground=\"ImmersiveSaturatedSettingCharmSystemPaneButtonTextPressed\"/></if>";
    xml += L"  <if class=\"ctDevRow\"><TouchButton height=\"64rp\" padding=\"rect(40rp,0rp,40rp,0rp)\"/></if>";
    xml += L"  <if class=\"ctDevBack\"><TouchButton height=\"48rp\" padding=\"rect(40rp,0rp,40rp,0rp)\"/></if>";
    xml += L"  <if class=\"ctDevBackIco\"><RichText width=\"34rp\" font=\"14pt;Normal;None;Segoe MDL2 Assets\" background=\"ImmersiveControlTransparent\" contentalign=\"middleleft\"/></if>";
    xml += L"  <if class=\"ctDevBackTxt\"><RichText font=\"15pt;Semilight;None;Segoe UI\" background=\"ImmersiveControlTransparent\" contentalign=\"middleleft|endellipsis\"/></if>";
    xml += L"  <if class=\"ctDevIco\"><RichText width=\"48rp\" font=\"20pt;Normal;None;Segoe MDL2 Assets\" background=\"ImmersiveControlTransparent\" contentalign=\"middleleft\"/></if>";
    xml += L"  <if class=\"ctDevTxt\"><RichText font=\"15pt;Semilight;None;Segoe UI\" background=\"ImmersiveControlTransparent\" contentalign=\"middleleft|endellipsis\"/></if>";
    xml += L"  <if class=\"ctDevSubTxt\"><RichText font=\"12pt;Semilight;None;Segoe UI\" background=\"ImmersiveControlTransparent\" contentalign=\"middleleft|endellipsis\"/></if>";
    xml += L"  <if class=\"ctDevNote\"><RichText font=\"11pt;Normal;None;Segoe UI\" foreground=\"ImmersiveSaturatedPrimaryText\" background=\"ImmersiveControlTransparent\" padding=\"rect(40rp,12rp,40rp,16rp)\" contentalign=\"wrapleft\"/></if>";
    xml += L"</style></stylesheets></duixml>";

    void* panel = CreateDuiFragmentInto(container, xml, L"ctDevPane");
    if (!panel) {
        ModLog(L"DeviceHierarchy::InitializeUI hook: failed to inject ctDevPane");
        return;
    }
    auto* listener = new DevicesFlyoutListener();
    listener->rootPanel = panel;
    listener->hwndProxy = hwndProxy;
    g_dui.ElemAddListener(panel, listener);
    ModLog(L"DeviceHierarchy::InitializeUI hook: injected native Play/Print/Project tiles into DeviceHierarchy=%p (hwndProxy=%p)", pDeviceHierarchy, hwndProxy);
}


// ---------------------------------------------------------------------------
// 3. PROJECT CHARM: Native DisplaySwitch.exe Host (WinSta0\Default + WinSta0\Winlogon)
// ---------------------------------------------------------------------------
bool LaunchDisplaySwitchProcess() {
    wchar_t exePath[MAX_PATH]{};
    UINT n = GetSystemDirectoryW(exePath, MAX_PATH);
    if (n == 0 || n + 20 >= MAX_PATH) {
        wcscpy_s(exePath, L"C:\\Windows\\System32\\DisplaySwitch.exe");
    } else {
        wcscat_s(exePath, L"\\DisplaySwitch.exe");
    }

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_FORCEOFFFEEDBACK;
    PROCESS_INFORMATION pi{};
    wchar_t cmdBuf[MAX_PATH + 32]{};
    swprintf_s(cmdBuf, L"\"%ls\" /fromdevices", exePath);
    if (!CreateProcessW(exePath, cmdBuf, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
        ModLog(L"LaunchDisplaySwitchProcess: CreateProcessW(%ls) failed err=%lu", exePath, GetLastError());
        return false;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    ModLog(L"LaunchDisplaySwitchProcess: spawned %ls (pid=%lu)", exePath, pi.dwProcessId);
    return true;
}

bool IsCurrentDesktopDefault() {
    HDESK hDesk = GetThreadDesktop(GetCurrentThreadId());
    if (!hDesk) return true;
    wchar_t name[128]{};
    DWORD needed = 0;
    if (!GetUserObjectInformationW(hDesk, UOI_NAME, name, sizeof(name), &needed)) {
        return true;
    }
    return _wcsicmp(name, L"Default") == 0;
}

bool HasHeadlessDisplaySwitchArg(const wchar_t* cmdLine) {
    if (!cmdLine || !*cmdLine) return false;
    auto containsI = [&](const wchar_t* needle) {
        size_t nlen = wcslen(needle);
        for (const wchar_t* p = cmdLine; *p; ++p) {
            if (_wcsnicmp(p, needle, nlen) == 0) return true;
        }
        return false;
    };
    return containsI(L"/internal") || containsI(L"/clone") ||
           containsI(L"/extend")   || containsI(L"/external") ||
           containsI(L"/reverse");
}

static constexpr UINT kWmDisplaySwitchCycle = WM_APP + 0x51;
static constexpr wchar_t kDisplaySwitchIpcClass[] = L"CharmTray_DisplaySwitch_IPC";

class ProjectFlyoutListener : public IDuiElementListener {
public:
    void* rootElem = nullptr;
    HWND hwndPopupToHide = nullptr;
    bool isDefaultDesktop = true;
    ProjectMode currentMode = ProjectMode::Internal;

    void RefreshSelection(ProjectMode mode) {
        currentMode = mode;
        if (!rootElem || !g_dui.ElemSetClass) return;
        auto setTile = [&](const wchar_t* id, bool active) {
            void* el = g_dui.ElemFindDescendent(rootElem, g_dui.StrToID(id));
            if (el) g_dui.ElemSetClass(el, active ? L"active" : L"ctProjTile");
        };
        setTile(L"ctProjInternal", mode == ProjectMode::Internal);
        setTile(L"ctProjClone",    mode == ProjectMode::Clone);
        setTile(L"ctProjExtend",   mode == ProjectMode::Extend);
        setTile(L"ctProjExternal", mode == ProjectMode::External);
    }

    void RefreshFromSystem() {
        ProjectMode cur = GetCurrentProjectMode();
        if (cur == ProjectMode::Unknown) cur = ProjectMode::Internal;
        RefreshSelection(cur);
    }

    void CycleNextAndApply() {
        ProjectMode next = ProjectMode::Internal;
        switch (currentMode) {
            case ProjectMode::Internal: next = ProjectMode::Clone; break;
            case ProjectMode::Clone:    next = ProjectMode::Extend; break;
            case ProjectMode::Extend:   next = ProjectMode::External; break;
            case ProjectMode::External: next = ProjectMode::Internal; break;
            default:                    next = ProjectMode::Clone; break;
        }
        ApplyProjectMode(next);
        RefreshSelection(next);
        if (g_dui.ElemSetKeyFocus && rootElem) {
            const wchar_t* id = L"ctProjInternal";
            if (next == ProjectMode::Clone) id = L"ctProjClone";
            else if (next == ProjectMode::Extend) id = L"ctProjExtend";
            else if (next == ProjectMode::External) id = L"ctProjExternal";
            if (void* el = g_dui.ElemFindDescendent(rootElem, g_dui.StrToID(id))) {
                g_dui.ElemSetKeyFocus(el);
            }
        }
    }

    void OnListenerAttach(void*) override {}
    void OnListenerDetach(void*) override { delete this; }
    bool OnListenedPropertyChanging(void*, const void*, int, void*, void*) override { return true; }
    void OnListenedPropertyChanged(void*, const void*, int, void*, void*) override {}
    void OnListenedInput(void*, void*) override {}

    void OnListenedEvent(void*, DuiEvent* ev) override {
        if (!ev || !ev->peTarget || !g_dui.IsClickEvent(ev)) return;
        void* t = ev->peTarget;
        ATOM id = g_dui.ElemGetID(t);
        for (int depth = 0; !id && t && depth < 3 && g_dui.ElemGetParent; ++depth) {
            t = g_dui.ElemGetParent(t);
            if (t) id = g_dui.ElemGetID(t);
        }
        if (id == g_dui.StrToID(L"ctProjInternal")) {
            ApplyProjectMode(ProjectMode::Internal);
            RefreshSelection(ProjectMode::Internal);
            ev->fHandled = true;
        } else if (id == g_dui.StrToID(L"ctProjClone")) {
            ApplyProjectMode(ProjectMode::Clone);
            RefreshSelection(ProjectMode::Clone);
            ev->fHandled = true;
        } else if (id == g_dui.StrToID(L"ctProjExtend")) {
            ApplyProjectMode(ProjectMode::Extend);
            RefreshSelection(ProjectMode::Extend);
            ev->fHandled = true;
        } else if (id == g_dui.StrToID(L"ctProjExternal")) {
            ApplyProjectMode(ProjectMode::External);
            RefreshSelection(ProjectMode::External);
            ev->fHandled = true;
        } else if (id == g_dui.StrToID(L"ConnectToDifferentDisplayLink")) {
            if (hwndPopupToHide && IsWindow(hwndPopupToHide)) {
                ShowWindow(hwndPopupToHide, SW_HIDE);
            }
            if (isDefaultDesktop) {
                LaunchShellTarget(L"ms-settings-connectabledevices:devicediscovery");
            }
            PostQuitMessage(0);
            ev->fHandled = true;
        }
    }
};

struct LiveImmersivePalette {
    COLORREF bg = RGB(0x18, 0x00, 0x52);
    COLORREF selBg = RGB(0x46, 0x17, 0xB4);
    COLORREF hoverBg = RGB(0x2D, 0x0A, 0x7A);
    COLORREF text = RGB(0xFF, 0xFF, 0xFF);
};

COLORREF QueryLiveImmersiveColor(const wchar_t* name, COLORREF fallbackRgb) {
    HMODULE hUx = GetModuleHandleW(L"uxtheme.dll");
    if (!hUx) hUx = LoadLibraryW(L"uxtheme.dll");
    if (!hUx) return fallbackRgb;
    using FnGetUserColorSet = DWORD(WINAPI*)(bool, bool);
    using FnGetColorTypeFromName = DWORD(WINAPI*)(const wchar_t*);
    using FnGetColorFromSet = DWORD(WINAPI*)(DWORD, DWORD, bool, DWORD);
    auto pGetSet = reinterpret_cast<FnGetUserColorSet>(GetProcAddress(hUx, MAKEINTRESOURCEA(98)));
    auto pGetType = reinterpret_cast<FnGetColorTypeFromName>(GetProcAddress(hUx, MAKEINTRESOURCEA(96)));
    auto pGetColor = reinterpret_cast<FnGetColorFromSet>(GetProcAddress(hUx, MAKEINTRESOURCEA(95)));
    if (!pGetSet || !pGetType || !pGetColor) return fallbackRgb;
    DWORD set = pGetSet(false, false);
    DWORD type = pGetType(name);
    if (type == static_cast<DWORD>(-1)) return fallbackRgb;
    DWORD abgr = pGetColor(set, type, false, 0);
    return RGB(GetRValue(abgr), GetGValue(abgr), GetBValue(abgr));
}

std::wstring ColorToDuiArgb(COLORREF c) {
    wchar_t buf[48]{};
    swprintf_s(buf, L"argb(255,%u,%u,%u)",
               static_cast<unsigned>(GetRValue(c)),
               static_cast<unsigned>(GetGValue(c)),
               static_cast<unsigned>(GetBValue(c)));
    return buf;
}

LiveImmersivePalette GetLiveCharmPalette() {
    LiveImmersivePalette pal{};
    COLORREF bg = QueryLiveImmersiveColor(L"ImmersiveSaturatedBackground", pal.bg);
    COLORREF sel = QueryLiveImmersiveColor(L"ImmersiveSaturatedSelectionBackground", pal.selBg);
    COLORREF hov = QueryLiveImmersiveColor(L"ImmersiveSaturatedHoverBackground", pal.hoverBg);
    COLORREF txt = QueryLiveImmersiveColor(L"ImmersiveSaturatedPrimaryText", pal.text);
    // Guard against light/white background when text is light (prevents white-on-white)
    int bgLuma = (static_cast<int>(GetRValue(bg)) + static_cast<int>(GetGValue(bg)) + static_cast<int>(GetBValue(bg))) / 3;
    int txtLuma = (static_cast<int>(GetRValue(txt)) + static_cast<int>(GetGValue(txt)) + static_cast<int>(GetBValue(txt))) / 3;
    if (bgLuma <= 160 || txtLuma <= 128) pal.bg = bg;
    pal.selBg = sel;
    pal.hoverBg = hov;
    pal.text = txt;
    return pal;
}

std::wstring LoadDisplaySwitchResStr(UINT resId, const wchar_t* fallback) {
    wchar_t buf[256]{};
    int len = LoadStringW(GetModuleHandleW(nullptr), resId, buf, 256);
    if (len > 0 && buf[0] != L'\0') return std::wstring(buf, static_cast<size_t>(len));
    return fallback ? std::wstring(fallback) : std::wstring();
}

std::wstring BuildProjectFlyoutXml(bool standaloneHost, bool showConnectLink, const wchar_t* rootTag = L"Element", bool useImmersiveBase = true, bool usePressedState = true) {
    // 1:1 Windows 8/8.1 DisplaySwitch.exe UIFILE #9300 (SelectorMain + ProjectionUIStyles)
    const std::wstring sHeader   = XmlEscape(LoadDisplaySwitchResStr(9320, L"Project"));
    const std::wstring sConfirm  = XmlEscape(LoadDisplaySwitchResStr(9322, L""));
    const std::wstring sInternal = XmlEscape(LoadDisplaySwitchResStr(9323, L"PC screen only"));
    const std::wstring sClone    = XmlEscape(LoadDisplaySwitchResStr(9324, L"Duplicate"));
    const std::wstring sExtend   = XmlEscape(LoadDisplaySwitchResStr(9325, L"Extend"));
    const std::wstring sExternal = XmlEscape(LoadDisplaySwitchResStr(9326, L"Second screen only"));
    const std::wstring sConnect  = showConnectLink ? XmlEscape(LoadDisplaySwitchResStr(9329, L"")) : L"";

    std::wstring xml;
    xml += L"<duixml>";
    const LiveImmersivePalette pal = GetLiveCharmPalette();
    ModLog(L"DisplaySwitch(Palette): bg=0x%06X sel=0x%06X hov=0x%06X txt=0x%06X useImmersiveBase=%d",
           static_cast<unsigned>(pal.bg), static_cast<unsigned>(pal.selBg),
           static_cast<unsigned>(pal.hoverBg), static_cast<unsigned>(pal.text),
           useImmersiveBase ? 1 : 0);
    const std::wstring sBg = ColorToDuiArgb(pal.bg);
    const std::wstring sSelBg = ColorToDuiArgb(pal.selBg);
    const std::wstring sHoverBg = ColorToDuiArgb(pal.hoverBg);
    const std::wstring sPressBg = ColorToDuiArgb(RGB(
        static_cast<BYTE>((GetRValue(pal.selBg) * 3) / 4),
        static_cast<BYTE>((GetGValue(pal.selBg) * 3) / 4),
        static_cast<BYTE>((GetBValue(pal.selBg) * 3) / 4)));
    const std::wstring sText = ColorToDuiArgb(pal.text);
    std::wstring rootBgAttr = standaloneHost ? (L" background=\"" + sBg + L"\"") : L"";
    const wchar_t* pvlBehaviors = standaloneHost ? L"" : L" behaviors=\"PVL::EnsureLayered();PVL::ImplicitAnimation()\"";
    const wchar_t* rootWidthAttr = standaloneHost ? L" width=\"346rp\"" : L"";
    xml += std::wstring(L"<") + rootTag + L" resid=\"SelectorMain\" id=\"atom(ProjectionUISelector)\" layoutpos=\"client\" visible=\"true\" layout=\"borderlayout()\"" + rootWidthAttr + rootBgAttr + pvlBehaviors + L" class=\"clMain\" sheet=\"ProjectionUIStyles\">";
    if (standaloneHost) {
        xml += L"  <RichText id=\"atom(HeaderTitle)\" class=\"clHeaderText\" layoutpos=\"top\" content=\"" + sHeader + L"\"/>";
    }
    if (!sConfirm.empty()) {
        xml += L"  <RichText id=\"atom(ConfirmationText)\" class=\"clBodyText\" layoutpos=\"top\" content=\"" + sConfirm + L"\"/>";
    }
    // Match UIFILE #9300: dedicated sheet="ProjTileStyle" on the 4 tiles prevents ImmersiveStyles(Dark)
    // push-button <TouchButton> borders/invert from bleeding onto TopologyTile while keeping native TouchButton PVL tap.
    const wchar_t* listBehaviors = standaloneHost ? L"" : L" behaviors=\"PVL::EnsureLayered()\"";
    xml += L"  <Element id=\"atom(TopologyList)\" layoutpos=\"top\" layout=\"borderlayout()\"" + rootBgAttr + listBehaviors + L" accessible=\"true\" accrole=\"list\">";
    xml += L"    <TouchButton id=\"atom(ctProjInternal)\" sheet=\"ProjTileStyle\" class=\"ctProjTile\" layoutpos=\"top\" layout=\"borderlayout()\" active=\"mouse|pointer|keyboard|nosyncfocus\">";
    xml += L"      <RichText id=\"atom(ctProjInternalIco)\" active=\"inactive\" layoutpos=\"left\" width=\"90rp\" height=\"90rp\"/>";
    xml += L"      <RichText id=\"atom(Title)\" active=\"inactive\" layoutpos=\"client\" content=\"" + sInternal + L"\"/>";
    xml += L"    </TouchButton>";
    xml += L"    <TouchButton id=\"atom(ctProjClone)\" sheet=\"ProjTileStyle\" class=\"ctProjTile\" layoutpos=\"top\" layout=\"borderlayout()\" active=\"mouse|pointer|keyboard|nosyncfocus\">";
    xml += L"      <RichText id=\"atom(ctProjCloneIco)\" active=\"inactive\" layoutpos=\"left\" width=\"90rp\" height=\"90rp\"/>";
    xml += L"      <RichText id=\"atom(Title)\" active=\"inactive\" layoutpos=\"client\" content=\"" + sClone + L"\"/>";
    xml += L"    </TouchButton>";
    xml += L"    <TouchButton id=\"atom(ctProjExtend)\" sheet=\"ProjTileStyle\" class=\"ctProjTile\" layoutpos=\"top\" layout=\"borderlayout()\" active=\"mouse|pointer|keyboard|nosyncfocus\">";
    xml += L"      <RichText id=\"atom(ctProjExtendIco)\" active=\"inactive\" layoutpos=\"left\" width=\"90rp\" height=\"90rp\"/>";
    xml += L"      <RichText id=\"atom(Title)\" active=\"inactive\" layoutpos=\"client\" content=\"" + sExtend + L"\"/>";
    xml += L"    </TouchButton>";
    xml += L"    <TouchButton id=\"atom(ctProjExternal)\" sheet=\"ProjTileStyle\" class=\"ctProjTile\" layoutpos=\"top\" layout=\"borderlayout()\" active=\"mouse|pointer|keyboard|nosyncfocus\">";
    xml += L"      <RichText id=\"atom(ctProjExternalIco)\" active=\"inactive\" layoutpos=\"left\" width=\"90rp\" height=\"90rp\"/>";
    xml += L"      <RichText id=\"atom(Title)\" active=\"inactive\" layoutpos=\"client\" content=\"" + sExternal + L"\"/>";
    xml += L"    </TouchButton>";
    if (!sConnect.empty()) {
        xml += L"    <Element id=\"atom(ConnectToDifferentDisplayArea)\" layoutpos=\"top\" layout=\"borderlayout()\" behaviors=\"PVL::ImplicitAnimation()\">";
        xml += L"      <TouchHyperLink id=\"atom(ConnectToDifferentDisplayLink)\" layoutpos=\"left\" handleenter=\"true\" content=\"" + sConnect + L"\"/>";
        xml += L"    </Element>";
    }
    xml += L"  </Element>";
    xml += std::wstring(L"</") + rootTag + L">";
    const bool useNativeTokens = (!standaloneHost && useImmersiveBase);
    const std::wstring tokTransparent = useNativeTokens ? L"ImmersiveControlTransparent" : L"argb(0,0,0,0)";
    const std::wstring tokText        = useNativeTokens ? L"ImmersiveSaturatedPrimaryText" : sText;
    const std::wstring tokSelBg       = useNativeTokens ? L"ImmersiveSaturatedSelectionBackground" : sSelBg;
    const std::wstring tokSelText     = useNativeTokens ? L"ImmersiveSaturatedSelectionPrimaryText" : sText;
    const std::wstring tokHoverBg     = useNativeTokens ? L"ImmersiveSaturatedHoverBackground" : sHoverBg;
    const std::wstring tokHoverText   = useNativeTokens ? L"ImmersiveSaturatedHoverPrimaryText" : sText;
    const std::wstring tokFocusRect   = useNativeTokens ? L"ImmersiveSaturatedFocusRect" : L"argb(255,255,255,255)";
    const std::wstring tokFontBody    = L"resstr(9351, library(DisplaySwitch.exe))";
    const std::wstring tokFontLink    = L"resstr(9352, library(DisplaySwitch.exe))";

    xml += useImmersiveBase ? L"<stylesheets><style resid=\"ProjectionUIStyles\" base=\"ressheet(ImmersiveStyles, library(dui70.dll), Dark)\">" : L"<stylesheets><style resid=\"ProjectionUIStyles\">";
    if (standaloneHost) {
        xml += L"  <TouchHWNDElement background=\"" + sBg + L"\" foreground=\"" + tokText + L"\"/>";
        xml += L"  <HWNDElement background=\"" + sBg + L"\" foreground=\"" + tokText + L"\"/>";
        xml += L"  <if class=\"clMain\"><Element padding=\"rect(0rp,0rp,0rp,0rp)\" background=\"" + sBg + L"\"/></if>";
        xml += L"  <if class=\"clHeaderText\"><RichText font=\"20pt;Light;None;Segoe UI\" padding=\"rect(40rp,36rp,40rp,20rp)\" foreground=\"" + tokText + L"\" contentalign=\"middleleft\"/></if>";
    } else {
        xml += L"  <if class=\"clMain\"><Element padding=\"rect(0rp,4rp,0rp,0rp)\" background=\"argb(0,0,0,0)\"/></if>";
    }
    xml += L"  <RichText font=\"" + tokFontBody + L"\"/>";
    xml += L"  <if class=\"clBodyText\"><RichText padding=\"rect(40rp,0rp,40rp,20rp)\" foreground=\"" + tokText + L"\" contentalign=\"wrapleft\" constrainlayout=\"narrow\" accessible=\"true\" accrole=\"statictext\"/></if>";
    xml += L"  <if id=\"atom(ConnectToDifferentDisplayArea)\"><Element padding=\"rect(40rp,20rp,0rp,24rp)\"/></if>";
    xml += L"  <if id=\"atom(ConnectToDifferentDisplayLink)\"><TouchHyperLink font=\"" + tokFontLink + L"\" foreground=\"" + tokText + L"\" background=\"argb(0,0,0,0)\" constrainlayout=\"narrow\"/></if>";
    xml += L"</style>";
    // Standalone stylesheet for the 4 projection tiles matching UIFILE #9300 <TopologyTile> 1:1
    // (no ImmersiveStyles Dark push-button border/invert bleed-through!).
    xml += L"<style resid=\"ProjTileStyle\">";
    xml += L"  <RichText font=\"" + tokFontBody + L"\" background=\"argb(0,0,0,0)\"/>";
    xml += L"  <TouchButton height=\"120rp\" padding=\"rect(40rp,15rp,40rp,15rp)\" background=\"argb(0,0,0,0)\" foreground=\"" + tokText + L"\" handleenter=\"true\" accessible=\"true\" accrole=\"listitem\"/>";
    const std::wstring tokPressBg   = useNativeTokens ? L"ImmersiveSaturatedSettingCharmSystemPaneButtonPressed" : sPressBg;
    const std::wstring tokPressText = useNativeTokens ? L"ImmersiveSaturatedSettingCharmSystemPaneButtonTextPressed" : sText;
    xml += L"  <if class=\"active\"><TouchButton background=\"" + tokSelBg + L"\" foreground=\"" + tokSelText + L"\"/></if>";
    if (usePressedState) {
        xml += L"  <if mousefocused=\"true\" pressed=\"false\"><unless class=\"active\"><TouchButton background=\"" + tokHoverBg + L"\" foreground=\"" + tokHoverText + L"\"/></unless></if>";
        xml += L"  <if mousewithin=\"true\" pressed=\"false\"><unless class=\"active\"><TouchButton background=\"" + tokHoverBg + L"\" foreground=\"" + tokHoverText + L"\"/></unless></if>";
        xml += L"  <if pressed=\"true\"><TouchButton background=\"" + tokPressBg + L"\" foreground=\"" + tokPressText + L"\"/></if>";
    } else {
        xml += L"  <if mousefocused=\"true\"><unless class=\"active\"><TouchButton background=\"" + tokHoverBg + L"\" foreground=\"" + tokHoverText + L"\"/></unless></if>";
        xml += L"  <if mousewithin=\"true\"><unless class=\"active\"><TouchButton background=\"" + tokHoverBg + L"\" foreground=\"" + tokHoverText + L"\"/></unless></if>";
    }
    xml += L"  <if showkeyfocus=\"true\"><TouchButton edgehighlightthickness=\"rect(2rp,2rp,2rp,2rp)\" edgehighlightcolor=\"" + tokFocusRect + L"\"/></if>";
    xml += L"  <if id=\"atom(Title)\"><RichText padding=\"rect(10rp,25rp,0rp,0rp)\" foreground=\"" + tokText + L"\" contentalign=\"wrapleft\" constrainlayout=\"narrow\"/></if>";
    xml += L"</style></stylesheets></duixml>";
    return xml;
}

void PopulateProjectIcons(void* root) {
    const struct { const wchar_t* id; UINT resId; } kIcons[] = {
        {L"ctProjInternalIco", 9310},
        {L"ctProjCloneIco",    9311},
        {L"ctProjExtendIco",   9312},
        {L"ctProjExternalIco", 9313},
    };
    for (const auto& ic : kIcons) {
        if (void* icoEl = g_dui.ElemFindDescendent(root, g_dui.StrToID(ic.id))) {
            SetDisplaySwitchIconOnElement(icoEl, ic.resId);
        }
    }
}

struct DisplaySwitchRunState {
    ProjectFlyoutListener* listener = nullptr;
    HWND hwndTrackedPopup = nullptr;
    bool seenVisible = false;
    ULONGLONG startTick = 0;
};

static DisplaySwitchRunState* g_dsRunState = nullptr;
static COLORREF g_standaloneBgColor = RGB(0x18, 0x00, 0x52);
static HWND g_standaloneDuiHwnd = nullptr;
static bool g_standaloneAnimatingIn = false;
static bool g_standaloneClosing = false;
static int g_standaloneTargetX = 0;
static int g_standaloneTargetY = 0;
static int g_standaloneWidth = 346;
static int g_standaloneHeight = 768;
static constexpr UINT kWmDisplaySwitchFocus = WM_APP + 0x52;
static constexpr DWORD kZbidDesktop = 1;
static constexpr DWORD kZbidImmersiveEdgy = 7;

using FnCreateWindowInBand = HWND(WINAPI*)(
    DWORD dwExStyle, LPCWSTR lpClassName, LPCWSTR lpWindowName, DWORD dwStyle,
    int x, int y, int nWidth, int nHeight, HWND hWndParent, HMENU hMenu,
    HINSTANCE hInstance, LPVOID lpParam, DWORD dwBand);
using FnGetWindowBand = BOOL(WINAPI*)(HWND hWnd, PDWORD pdwBand);
using FnDwmFlush = HRESULT(WINAPI*)();

void AnimateCharmSlide(HWND hwnd, int targetX, int y, int width, int height, bool slideIn) {
    if (!hwnd || !IsWindow(hwnd) || width <= 0 || height <= 0) return;
    HMODULE hDwm = GetModuleHandleW(L"dwmapi.dll");
    if (!hDwm) hDwm = LoadLibraryW(L"dwmapi.dll");
    auto pDwmFlush = hDwm ? reinterpret_cast<FnDwmFlush>(GetProcAddress(hDwm, "DwmFlush")) : nullptr;

    const double durationMs = slideIn ? 180.0 : 120.0;
    LARGE_INTEGER freq{}, tStart{};
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&tStart);

    for (;;) {
        LARGE_INTEGER tNow{};
        QueryPerformanceCounter(&tNow);
        double elapsedMs = (freq.QuadPart > 0)
            ? (static_cast<double>(tNow.QuadPart - tStart.QuadPart) * 1000.0 / static_cast<double>(freq.QuadPart))
            : durationMs;
        double t = elapsedMs / durationMs;
        if (t > 1.0) t = 1.0;

        double offsetFrac = 0.0;
        if (slideIn) {
            // Windows 8.1 EdgeUI Enter: steep quartic ease-out
            double inv = 1.0 - t;
            offsetFrac = inv * inv * inv * inv;
        } else {
            // Windows 8.1 EdgeUI Exit: cubic ease-in
            offsetFrac = t * t * t;
        }

        int offset = static_cast<int>(offsetFrac * static_cast<double>(width) + 0.5);
        int curX = targetX + offset;
        int visW = width - offset;
        if (visW < 0) visW = 0;

        if (t >= 1.0 && slideIn) {
            SetWindowRgn(hwnd, nullptr, TRUE);
            SetWindowPos(hwnd, HWND_TOPMOST, targetX, y, width, height, SWP_SHOWWINDOW | SWP_NOACTIVATE);
            break;
        } else if (t >= 1.0 && !slideIn) {
            ShowWindow(hwnd, SW_HIDE);
            SetWindowRgn(hwnd, nullptr, FALSE);
            break;
        } else {
            HRGN rgn = CreateRectRgn(0, 0, visW, height);
            if (rgn && SetWindowRgn(hwnd, rgn, TRUE) == 0) {
                DeleteObject(rgn);
            }
            SetWindowPos(hwnd, HWND_TOPMOST, curX, y, width, height, SWP_SHOWWINDOW | SWP_NOACTIVATE);
        }

        MSG pmsg{};
        while (PeekMessageW(&pmsg, hwnd, WM_PAINT, WM_PAINT, PM_REMOVE)) {
            DispatchMessageW(&pmsg);
        }
        if (g_standaloneDuiHwnd && IsWindow(g_standaloneDuiHwnd)) {
            while (PeekMessageW(&pmsg, g_standaloneDuiHwnd, WM_PAINT, WM_PAINT, PM_REMOVE)) {
                DispatchMessageW(&pmsg);
            }
        }

        if (pDwmFlush) {
            if (FAILED(pDwmFlush())) Sleep(12);
        } else {
            Sleep(12);
        }
    }
}

void DismissStandaloneCharmHost(HWND hwnd) {
    if (g_standaloneClosing) return;
    g_standaloneClosing = true;
    if (hwnd && IsWindow(hwnd) && IsWindowVisible(hwnd)) {
        AnimateCharmSlide(hwnd, g_standaloneTargetX, g_standaloneTargetY, g_standaloneWidth, g_standaloneHeight, false);
    }
    PostQuitMessage(0);
}

void LogPopupWindowDiagnostics(const wchar_t* tag, HWND hwnd);
void LogAndEnsureDuiVisibility(const wchar_t* tag, void* root, bool repair);

LRESULT CALLBACK DisplaySwitchIpcWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == kWmDisplaySwitchCycle) {
        if (g_dsRunState && g_dsRunState->listener) {
            g_dsRunState->listener->CycleNextAndApply();
        }
        return 0;
    }
    if (msg == kWmDisplaySwitchFocus) {
        if (g_dsRunState && g_dsRunState->hwndTrackedPopup && IsWindow(g_dsRunState->hwndTrackedPopup)) {
            SetForegroundWindow(g_dsRunState->hwndTrackedPopup);
        }
        return 0;
    }
    if (msg == WM_TIMER && wp == 2 && g_dsRunState) {
        KillTimer(hwnd, 2);
        if (g_dsRunState->hwndTrackedPopup) {
            LogPopupWindowDiagnostics(L"post-350ms", g_dsRunState->hwndTrackedPopup);
        }
        if (g_dsRunState->listener && g_dsRunState->listener->rootElem) {
            void* r = g_dsRunState->listener->rootElem;
            void* par = g_dui.ElemGetParent ? g_dui.ElemGetParent(r) : nullptr;
            int lp = g_dui.ElemGetLayoutPos ? g_dui.ElemGetLayoutPos(r) : -99;
            int vis = (g_dui.ElemGetVisible && g_dui.ElemGetVisible(r)) ? 1 : 0;
            int al = g_dui.ElemGetAlpha ? g_dui.ElemGetAlpha(r) : -1;
            POINT loc{}; SIZE ext{};
            if (g_dui.ElemGetLocation && g_dui.ValueRelease) {
                void* pv = nullptr;
                if (const POINT* p = g_dui.ElemGetLocation(r, &pv)) loc = *p;
                if (pv) g_dui.ValueRelease(pv);
            }
            if (g_dui.ElemGetExtent && g_dui.ValueRelease) {
                void* pv = nullptr;
                if (const SIZE* s = g_dui.ElemGetExtent(r, &pv)) ext = *s;
                if (pv) g_dui.ValueRelease(pv);
            }
            (void)par; (void)lp; (void)vis; (void)al; (void)loc; (void)ext;
            LogAndEnsureDuiVisibility(L"post-350ms", r, /*repair=*/true);
        }
        return 0;
    }
    if (msg == WM_TIMER && wp == 1 && g_dsRunState) {
        HWND hPop = g_dsRunState->hwndTrackedPopup;
        bool vis = (hPop && IsWindow(hPop) && IsWindowVisible(hPop));
        if (vis) {
            g_dsRunState->seenVisible = true;
        } else if (g_dsRunState->seenVisible || (GetTickCount64() - g_dsRunState->startTick > 3000)) {
            PostQuitMessage(0);
        }
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT CALLBACK StandaloneHostWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_ERASEBKGND) {
        HDC hdc = reinterpret_cast<HDC>(wp);
        RECT rc{};
        GetClientRect(hwnd, &rc);
        HBRUSH br = CreateSolidBrush(g_standaloneBgColor);
        FillRect(hdc, &rc, br);
        DeleteObject(br);
        return 1;
    }
    if (msg == WM_SIZE) {
        if (g_standaloneDuiHwnd && IsWindow(g_standaloneDuiHwnd)) {
            SetWindowPos(g_standaloneDuiHwnd, nullptr, 0, 0, LOWORD(lp), HIWORD(lp),
                         SWP_NOZORDER | SWP_NOACTIVATE);
        }
        return 0;
    }
    if (msg == WM_SETFOCUS) {
        if (g_standaloneDuiHwnd && IsWindow(g_standaloneDuiHwnd)) {
            SetFocus(g_standaloneDuiHwnd);
        }
        return 0;
    }
    if (msg == WM_ACTIVATE && LOWORD(wp) == WA_INACTIVE) {
        if (!g_standaloneAnimatingIn) {
            DismissStandaloneCharmHost(hwnd);
        }
        return 0;
    }
    if (msg == WM_KEYDOWN && wp == VK_ESCAPE) {
        DismissStandaloneCharmHost(hwnd);
        return 0;
    }
    if (msg == WM_CLOSE || msg == WM_DESTROY) {
        if (!g_standaloneClosing) {
            g_standaloneClosing = true;
            PostQuitMessage(0);
        }
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

bool RunDisplaySwitchViaNativeHwndHost(DisplaySwitchRunState& state, bool isDefaultDesktop) {
    if (!g_dui.TouchHwndElementCreate && !g_dui.HwndElementCreate) {
        ModLog(L"DisplaySwitch: missing TouchHWNDElement/HWNDElement::Create exports");
        return false;
    }

    if (g_dui.RegisterHwndElement) g_dui.RegisterHwndElement();
    if (g_dui.RegisterTouchHwndElement) g_dui.RegisterTouchHwndElement();

    POINT pt{};
    GetCursorPos(&pt);
    HMONITOR hMon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(hMon, &mi)) {
        mi.rcMonitor = {0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
    }

    int dpi = 96;
    if (HDC hdc = GetDC(nullptr)) {
        int px = GetDeviceCaps(hdc, LOGPIXELSX);
        if (px > 0) dpi = px;
        ReleaseDC(nullptr, hdc);
    }
    int width = MulDiv(346, dpi, 96);
    int height = mi.rcMonitor.bottom - mi.rcMonitor.top;
    int x = mi.rcMonitor.right - width;
    int y = mi.rcMonitor.top;

    const LiveImmersivePalette pal = GetLiveCharmPalette();
    g_standaloneBgColor = pal.bg;
    g_standaloneDuiHwnd = nullptr;
    g_standaloneAnimatingIn = true;
    g_standaloneClosing = false;
    g_standaloneTargetX = x;
    g_standaloneTargetY = y;
    g_standaloneWidth = width;
    g_standaloneHeight = height;

    ModLog(L"DisplaySwitch palette: bg=#%02X%02X%02X sel=#%02X%02X%02X hover=#%02X%02X%02X text=#%02X%02X%02X",
           GetRValue(pal.bg), GetGValue(pal.bg), GetBValue(pal.bg),
           GetRValue(pal.selBg), GetGValue(pal.selBg), GetBValue(pal.selBg),
           GetRValue(pal.hoverBg), GetGValue(pal.hoverBg), GetBValue(pal.hoverBg),
           GetRValue(pal.text), GetGValue(pal.text), GetBValue(pal.text));

    HINSTANCE hSelf = GetModInstance();
    static constexpr wchar_t kHostClass[] = L"CharmTrayDisplaySwitchHost";
    WNDCLASSEXW wcx{};
    wcx.cbSize = sizeof(wcx);
    wcx.style = CS_DBLCLKS;
    wcx.lpfnWndProc = StandaloneHostWndProc;
    wcx.hInstance = hSelf;
    wcx.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wcx.hbrBackground = nullptr;
    wcx.lpszClassName = kHostClass;
    if (!RegisterClassExW(&wcx) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        ModLog(L"DisplaySwitch(ZBID): RegisterClassExW failed err=%lu", GetLastError());
        return false;
    }

    HMODULE hUser32 = GetModuleHandleW(L"user32.dll");
    auto pCreateWindowInBand = hUser32
        ? reinterpret_cast<FnCreateWindowInBand>(GetProcAddress(hUser32, "CreateWindowInBand"))
        : nullptr;
    auto pGetWindowBand = hUser32
        ? reinterpret_cast<FnGetWindowBand>(GetProcAddress(hUser32, "GetWindowBand"))
        : nullptr;

    DWORD exStyle = WS_EX_TOPMOST | WS_EX_TOOLWINDOW;
    DWORD style = WS_POPUP | WS_CLIPCHILDREN | WS_CLIPSIBLINGS;
    HWND hwndHost = nullptr;
    if (pCreateWindowInBand) {
        hwndHost = pCreateWindowInBand(
            exStyle, kHostClass, L"Project", style,
            x + width, y, width, height,
            nullptr, nullptr, hSelf, nullptr, kZbidImmersiveEdgy);
        if (!hwndHost) {
            ModLog(L"DisplaySwitch: CreateWindowInBand(ZBID_IMMERSIVE_EDGY) failed err=%lu, falling back", GetLastError());
            hwndHost = pCreateWindowInBand(
                exStyle, kHostClass, L"Project", style,
                x + width, y, width, height,
                nullptr, nullptr, hSelf, nullptr, kZbidDesktop);
        }
    }
    if (!hwndHost) {
        hwndHost = CreateWindowExW(
            exStyle, kHostClass, L"Project", style,
            x + width, y, width, height,
            nullptr, nullptr, hSelf, nullptr);
    }
    if (!hwndHost || !IsWindow(hwndHost)) {
        ModLog(L"DisplaySwitch: failed to create host HWND err=%lu", GetLastError());
        UnregisterClassW(kHostClass, hSelf);
        return false;
    }

    DWORD actualBand = 0;
    if (pGetWindowBand) pGetWindowBand(hwndHost, &actualBand);

    DWORD deferCookie = 0;
    void* pHwndElem = nullptr;
    bool useTouchHwnd = (g_dui.TouchHwndElementCreate != nullptr);
    HRESULT hr = E_FAIL;
    if (useTouchHwnd) {
        hr = g_dui.TouchHwndElementCreate(hwndHost, true, 0, nullptr, &deferCookie, &pHwndElem);
    } else {
        hr = g_dui.HwndElementCreate(hwndHost, true, 0, nullptr, &deferCookie, &pHwndElem);
    }
    if (FAILED(hr) || !pHwndElem) {
        LogHResult(L"DisplaySwitch: HWNDElement::Create", hr);
        DestroyWindow(hwndHost);
        UnregisterClassW(kHostClass, hSelf);
        return false;
    }

    if (useTouchHwnd && g_dui.TouchHwndUsePerMonitorScaling && hMon) {
        g_dui.TouchHwndUsePerMonitorScaling(pHwndElem, hMon);
    }

    void* parser = nullptr;
    hr = g_dui.ParserCreate(&parser, nullptr, nullptr, DuiXmlErrorCb, nullptr);
    if (FAILED(hr) || !parser) {
        g_dui.ElemEndDefer(pHwndElem, deferCookie);
        LogHResult(L"DisplaySwitch: ParserCreate", hr);
        DestroyWindow(hwndHost);
        UnregisterClassW(kHostClass, hSelf);
        return false;
    }

    const wchar_t* rootTag = useTouchHwnd ? L"TouchHWNDElement" : L"HWNDElement";
    void* root = nullptr;
    HINSTANCE hXmlRes = GetModuleHandleW(nullptr);
    for (int attempt = 0; attempt < 3 && !root; ++attempt) {
        std::wstring xml = BuildProjectFlyoutXml(
            /*standaloneHost=*/true, /*showConnectLink=*/isDefaultDesktop, rootTag,
            /*useImmersiveBase=*/attempt == 0, /*usePressedState=*/attempt < 2);
        hr = g_dui.ParserSetXML(parser, xml.c_str(), hXmlRes, hXmlRes);
        if (SUCCEEDED(hr)) {
            unsigned long xmlCookie = 0;
            hr = g_dui.ParserCreateElement(parser, L"SelectorMain", pHwndElem, nullptr, &xmlCookie, &root);
            if (SUCCEEDED(hr) && root && xmlCookie) {
                g_dui.ElemEndDefer(root, xmlCookie);
            }
        }
    }
    g_dui.ParserDestroy(parser);
    g_dui.ElemEndDefer(pHwndElem, deferCookie);

    if (FAILED(hr) || !root) {
        LogHResult(L"DisplaySwitch: ParserCreateElement(SelectorMain)", hr);
        DestroyWindow(hwndHost);
        UnregisterClassW(kHostClass, hSelf);
        return false;
    }

    PopulateProjectIcons(root);
    auto* listener = new ProjectFlyoutListener();
    listener->rootElem = root;
    listener->hwndPopupToHide = hwndHost;
    listener->isDefaultDesktop = isDefaultDesktop;
    listener->RefreshFromSystem();
    g_dui.ElemAddListener(root, listener);

    if (g_dui.ElemSetVisible) g_dui.ElemSetVisible(root, true);
    if (g_dui.HwndElementGetHwnd) {
        g_standaloneDuiHwnd = g_dui.HwndElementGetHwnd(root);
    }
    if (g_standaloneDuiHwnd && IsWindow(g_standaloneDuiHwnd)) {
        SetWindowPos(g_standaloneDuiHwnd, nullptr, 0, 0, width, height, SWP_NOZORDER | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    }

    // Clip to 0px off the right edge, lay out & paint, then slide in smoothly at monitor refresh rate
    HRGN initRgn = CreateRectRgn(0, 0, 0, height);
    if (initRgn && SetWindowRgn(hwndHost, initRgn, FALSE) == 0) {
        DeleteObject(initRgn);
    }
    ShowWindow(hwndHost, SW_SHOWNA);
    SendMessageW(hwndHost, WM_SIZE, SIZE_RESTORED, MAKELPARAM(width, height));
    InvalidateRect(hwndHost, nullptr, TRUE);
    UpdateWindow(hwndHost);

    AnimateCharmSlide(hwndHost, x, y, width, height, /*slideIn=*/true);
    SetForegroundWindow(hwndHost);
    if (g_standaloneDuiHwnd && IsWindow(g_standaloneDuiHwnd)) {
        SetFocus(g_standaloneDuiHwnd);
    }
    g_standaloneAnimatingIn = false;

    ModLog(L"DisplaySwitch(ZBID): shown hwnd=%p duiHwnd=%p band=%lu touch=%d desktopDefault=%d rect=(%d,%d,%d,%d)",
           hwndHost, g_standaloneDuiHwnd, actualBand, useTouchHwnd ? 1 : 0, isDefaultDesktop ? 1 : 0,
           x, y, x + width, y + height);

    state.listener = listener;
    state.hwndTrackedPopup = hwndHost;
    state.seenVisible = true;
    state.startTick = GetTickCount64();

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    state.listener = nullptr;
    state.hwndTrackedPopup = nullptr;
    g_standaloneDuiHwnd = nullptr;
    if (IsWindow(hwndHost)) {
        DestroyWindow(hwndHost);
    }
    delete listener;
    UnregisterClassW(kHostClass, hSelf);
    return true;
}

void LogSingleHwndDiag(const wchar_t* tag, HWND h) {
    if (!h) return;
    wchar_t cls[96]{};
    GetClassNameW(h, cls, 96);
    RECT rc{};
    GetWindowRect(h, &rc);
    DWORD st = static_cast<DWORD>(GetWindowLongW(h, GWL_STYLE));
    DWORD ex = static_cast<DWORD>(GetWindowLongW(h, GWL_EXSTYLE));
    int vis = IsWindowVisible(h) ? 1 : 0;
    DWORD band = 0;
    if (HMODULE hU32 = GetModuleHandleW(L"user32.dll")) {
        auto pGetBand = reinterpret_cast<FnGetWindowBand>(GetProcAddress(hU32, "GetWindowBand"));
        if (pGetBand) pGetBand(h, &band);
    }
    COLORREF ck = 0;
    BYTE alpha = 0;
    DWORD lflags = 0;
    int hasLwa = GetLayeredWindowAttributes(h, &ck, &alpha, &lflags) ? 1 : 0;
    int cloaked = -1;
    if (HMODULE hDwm = GetModuleHandleW(L"dwmapi.dll") ? GetModuleHandleW(L"dwmapi.dll") : LoadLibraryW(L"dwmapi.dll")) {
        using FnDwmGetAttr = HRESULT(WINAPI*)(HWND, DWORD, PVOID, DWORD);
        if (auto pDwmGet = reinterpret_cast<FnDwmGetAttr>(GetProcAddress(hDwm, "DwmGetWindowAttribute"))) {
            pDwmGet(h, 14 /*DWMWA_CLOAKED*/, &cloaked, sizeof(cloaked));
        }
    }
    RECT rrc{};
    int rgn = GetWindowRgnBox(h, &rrc);
    ModLog(L"DisplaySwitch(Diag:%ls): hwnd=%p cls='%ls' vis=%d rect=(%ld,%ld,%ld,%ld) style=0x%08lX ex=0x%08lX band=%lu lwa=%d(a=%u,f=0x%lX) cloaked=%d rgn=%d fg=%p",
           tag, h, cls, vis, rc.left, rc.top, rc.right, rc.bottom,
           st, ex, band, hasLwa, static_cast<unsigned>(alpha), lflags, cloaked, rgn, GetForegroundWindow());
}

BOOL CALLBACK LogChildHwndDiagProc(HWND child, LPARAM lp) {
    const wchar_t* tag = reinterpret_cast<const wchar_t*>(lp);
    LogSingleHwndDiag(tag, child);
    return TRUE;
}

int GetWindowCloakedState(HWND h) {
    int cloaked = -1;
    if (!h || !IsWindow(h)) return cloaked;
    HMODULE hDwm = GetModuleHandleW(L"dwmapi.dll");
    if (!hDwm) hDwm = LoadLibraryW(L"dwmapi.dll");
    if (hDwm) {
        using FnDwmGetAttr = HRESULT(WINAPI*)(HWND, DWORD, PVOID, DWORD);
        if (auto pDwmGet = reinterpret_cast<FnDwmGetAttr>(GetProcAddress(hDwm, "DwmGetWindowAttribute"))) {
            pDwmGet(h, 14 /*DWMWA_CLOAKED*/, &cloaked, sizeof(cloaked));
        }
    }
    return cloaked;
}

void ForceUncloakHwnd(HWND h) {
    if (!h || !IsWindow(h)) return;
    DWORD zero = 0;
    if (HMODULE hDwm = GetModuleHandleW(L"dwmapi.dll") ? GetModuleHandleW(L"dwmapi.dll") : LoadLibraryW(L"dwmapi.dll")) {
        using FnDwmSetAttr = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
        if (auto pDwmSet = reinterpret_cast<FnDwmSetAttr>(GetProcAddress(hDwm, "DwmSetWindowAttribute"))) {
            pDwmSet(h, 13 /*DWMWA_CLOAK*/, &zero, sizeof(zero));
        }
    }
    if (HMODULE hU32 = GetModuleHandleW(L"user32.dll")) {
        struct WindowCompAttribData {
            DWORD attrib;
            PVOID pvData;
            SIZE_T cbData;
        };
        using FnSetWca = BOOL(WINAPI*)(HWND, WindowCompAttribData*);
        if (auto pSetWca = reinterpret_cast<FnSetWca>(GetProcAddress(hU32, "SetWindowCompositionAttribute"))) {
            WindowCompAttribData d{17 /*WCA_CLOAK*/, &zero, sizeof(zero)};
            pSetWca(h, &d);
        }
    }
}

BOOL CALLBACK ForceUncloakChildProc(HWND child, LPARAM) {
    ForceUncloakHwnd(child);
    return TRUE;
}

void ForceUncloakTree(HWND hwnd) {
    if (!hwnd || !IsWindow(hwnd)) return;
    ForceUncloakHwnd(hwnd);
    EnumChildWindows(hwnd, ForceUncloakChildProc, 0);
}

void LogDuiElemGeom(const wchar_t* tag, void* el) {
    if (!el) return;
    ATOM id = g_dui.ElemGetID ? g_dui.ElemGetID(el) : 0;
    wchar_t idName[64]{};
    if (id) GetAtomNameW(id, idName, 64);
    int lp = g_dui.ElemGetLayoutPos ? g_dui.ElemGetLayoutPos(el) : -99;
    int vis = (g_dui.ElemGetVisible && g_dui.ElemGetVisible(el)) ? 1 : 0;
    int al = g_dui.ElemGetAlpha ? g_dui.ElemGetAlpha(el) : -1;
    POINT loc{}; SIZE ext{};
    if (g_dui.ElemGetLocation && g_dui.ValueRelease) {
        void* pv = nullptr;
        if (const POINT* p = g_dui.ElemGetLocation(el, &pv)) loc = *p;
        if (pv) g_dui.ValueRelease(pv);
    }
    if (g_dui.ElemGetExtent && g_dui.ValueRelease) {
        void* pv = nullptr;
        if (const SIZE* s = g_dui.ElemGetExtent(el, &pv)) ext = *s;
        if (pv) g_dui.ValueRelease(pv);
    }
    void* hgad = g_dui.ElemGetDisplayNode ? g_dui.ElemGetDisplayNode(el) : nullptr;
    UINT gstyle = 0;
    if (hgad) {
        if (HMODULE hDu = GetModuleHandleW(L"duser.dll")) {
            using FnGetGadgetStyle = UINT(WINAPI*)(void*);
            if (auto pGetStyle = reinterpret_cast<FnGetGadgetStyle>(GetProcAddress(hDu, "GetGadgetStyle"))) {
                gstyle = pGetStyle(hgad);
            }
        }
    }
    ModLog(L"DisplaySwitch(%ls): el=%p id='%ls' lp=%d vis=%d alpha=%d loc=(%ld,%ld) ext=(%ldx%ld) gad=%p gstyle=0x%X",
           tag, el, idName, lp, vis, al, loc.x, loc.y, ext.cx, ext.cy, hgad, gstyle);
}

void LogAndEnsureDuiVisibility(const wchar_t* tag, void* root, bool repair) {
    if (!root) return;
    HMODULE hDu = GetModuleHandleW(L"duser.dll");
    using FnGetGadgetStyle = UINT(WINAPI*)(void*);
    using FnSetGadgetStyle = BOOL(WINAPI*)(void*, UINT, UINT);
    auto pGetStyle = hDu ? reinterpret_cast<FnGetGadgetStyle>(GetProcAddress(hDu, "GetGadgetStyle")) : nullptr;
    auto pSetStyle = hDu ? reinterpret_cast<FnSetGadgetStyle>(GetProcAddress(hDu, "SetGadgetStyle")) : nullptr;

    void* cur = root;
    void* containerEl = nullptr;
    for (int depth = 0; cur && depth < 12; ++depth) {
        wchar_t label[64]{};
        swprintf_s(label, L"%ls/anc[%d]", tag, depth);
        LogDuiElemGeom(label, cur);
        if (depth == 2) containerEl = cur;
        if (repair) {
            if (g_dui.ElemGetVisible && g_dui.ElemSetVisible && !g_dui.ElemGetVisible(cur)) {
                g_dui.ElemSetVisible(cur, true);
                ModLog(L"DisplaySwitch(%ls): repaired vis 0->1 on el=%p", label, cur);
            }
            if (g_dui.ElemGetAlpha && g_dui.ElemSetAlpha && g_dui.ElemGetAlpha(cur) < 255) {
                g_dui.ElemSetAlpha(cur, 255);
                ModLog(L"DisplaySwitch(%ls): repaired alpha->255 on el=%p", label, cur);
            }
            if (g_dui.ElemGetDisplayNode && pGetStyle && pSetStyle) {
                if (void* hgad = g_dui.ElemGetDisplayNode(cur)) {
                    UINT st = pGetStyle(hgad);
                    if ((st & 0x0002u) == 0) {
                        pSetStyle(hgad, 0x0002u, 0x0002u);
                        ModLog(L"DisplaySwitch(%ls): repaired GS_VISIBLE on gad=%p (0x%X->0x%X)", label, hgad, st, pGetStyle(hgad));
                    }
                }
            }
        }
        cur = g_dui.ElemGetParent ? g_dui.ElemGetParent(cur) : nullptr;
    }
    if (containerEl) {
        LogDuiChildren(L"DisplaySwitch(ContainerChildren)", containerEl);

    }
    if (void* list = g_dui.ElemFindDescendent(root, g_dui.StrToID(L"TopologyList"))) {
        LogDuiElemGeom(L"DuiChild/TopologyList", list);
        if (void* t1 = g_dui.ElemFindDescendent(list, g_dui.StrToID(L"ctProjInternal"))) {
            LogDuiElemGeom(L"DuiChild/ctProjInternal", t1);
            if (void* ico = g_dui.ElemFindDescendent(t1, g_dui.StrToID(L"ctProjInternalIco"))) {
                LogDuiElemGeom(L"DuiChild/ctProjInternalIco", ico);
            }
            if (void* ttl = g_dui.ElemFindDescendent(t1, g_dui.StrToID(L"Title"))) {
                LogDuiElemGeom(L"DuiChild/ctProjInternalTitle", ttl);
            }
        }
    }
}

void LogPopupWindowDiagnostics(const wchar_t* tag, HWND hwnd) {
    if (!hwnd || !IsWindow(hwnd)) return;
    LogSingleHwndDiag(tag, hwnd);
    std::wstring ctag = std::wstring(tag) + L"/child";
    EnumChildWindows(hwnd, LogChildHwndDiagProc, reinterpret_cast<LPARAM>(ctag.c_str()));
    RECT rc{};
    if (GetWindowRect(hwnd, &rc) && rc.right > rc.left && rc.bottom > rc.top) {
        POINT pt{rc.left + 100, rc.top + 200};
        LRESULT ht = SendMessageW(hwnd, WM_NCHITTEST, 0, MAKELPARAM(pt.x, pt.y));
        HWND wfp = WindowFromPoint(pt);
        wchar_t wfpCls[64]{};
        if (wfp) GetClassNameW(wfp, wfpCls, 64);
        ModLog(L"DisplaySwitch(HitTest:%ls): pt=(%ld,%ld) WM_NCHITTEST=%Id WindowFromPoint=%p cls='%ls'",
               tag, pt.x, pt.y, static_cast<INT_PTR>(ht), wfp, wfpCls);
    }
}

static std::atomic<bool> g_redirectCharmBand{false};
static FnCreateWindowInBand g_origCreateWindowInBand = nullptr;
using FnCreateWindowInBandEx = HWND(WINAPI*)(
    DWORD dwExStyle, LPCWSTR lpClassName, LPCWSTR lpWindowName, DWORD dwStyle,
    int x, int y, int nWidth, int nHeight, HWND hWndParent, HMENU hMenu,
    HINSTANCE hInstance, LPVOID lpParam, DWORD dwBand, DWORD dwTypeFlags);
static FnCreateWindowInBandEx g_origCreateWindowInBandEx = nullptr;

HWND WINAPI DisplaySwitch_CreateWindowInBand_Hook(
    DWORD dwExStyle, LPCWSTR lpClassName, LPCWSTR lpWindowName, DWORD dwStyle,
    int x, int y, int nWidth, int nHeight, HWND hWndParent, HMENU hMenu,
    HINSTANCE hInstance, LPVOID lpParam, DWORD dwBand) {
    DWORD useBand = dwBand;
    if (g_redirectCharmBand.load(std::memory_order_acquire) && dwBand != kZbidImmersiveEdgy) {
        useBand = kZbidImmersiveEdgy;
        const wchar_t* clsName = (reinterpret_cast<uintptr_t>(lpClassName) > 0xFFFF) ? lpClassName : L"<atom>";
        ModLog(L"DisplaySwitch(CreateWindowInBand): redirecting cls='%ls' band %lu -> %lu (ex=0x%08lX)",
               clsName, dwBand, useBand, dwExStyle);
    }
    return g_origCreateWindowInBand(
        dwExStyle, lpClassName, lpWindowName, dwStyle,
        x, y, nWidth, nHeight, hWndParent, hMenu, hInstance, lpParam, useBand);
}

struct WcaData {
    DWORD attrib;
    PVOID pvData;
    SIZE_T cbData;
};
using FnSetWcaHook = BOOL(WINAPI*)(HWND, WcaData*);
static FnSetWcaHook g_origSetWca = nullptr;
extern wh_common::HookDrainState g_dsDrain;

BOOL WINAPI DisplaySwitch_SetWca_Hook(HWND hwnd, WcaData* pData) {
    wh_common::ActiveHookGuard guard(g_dsDrain);
    if (!g_dsDrain.IsUnloading() && pData && pData->attrib == 17 /*WCA_CLOAK*/ && pData->pvData && pData->cbData >= 4) {
        DWORD val = *reinterpret_cast<DWORD*>(pData->pvData);
        ModLog(L"DisplaySwitch(SetWCA): hwnd=%p WCA_CLOAK val=0x%lX (cb=%lu)",
               hwnd, val, static_cast<unsigned long>(pData->cbData));
    }
    return g_origSetWca ? g_origSetWca(hwnd, pData) : FALSE;
}

HWND WINAPI DisplaySwitch_CreateWindowInBandEx_Hook(
    DWORD dwExStyle, LPCWSTR lpClassName, LPCWSTR lpWindowName, DWORD dwStyle,
    int x, int y, int nWidth, int nHeight, HWND hWndParent, HMENU hMenu,
    HINSTANCE hInstance, LPVOID lpParam, DWORD dwBand, DWORD dwTypeFlags) {
    DWORD useExStyle = dwExStyle;
    DWORD useBand = dwBand;
    DWORD useTypeFlags = dwTypeFlags;
    if (g_redirectCharmBand.load(std::memory_order_acquire)) {
        const wchar_t* clsName = (reinterpret_cast<uintptr_t>(lpClassName) > 0xFFFF) ? lpClassName : L"<atom>";
        if (dwBand != kZbidImmersiveEdgy) useBand = kZbidImmersiveEdgy;
        // Clear dwTypeFlags (0x1 = kernel shell-cloak at creation) while preserving WS_EX_NOREDIRECTIONBITMAP
        // so Shell_CharmWindow renders and animates natively via DirectComposition/PVL with PVL::EnsureLayered().
        useTypeFlags = 0;
        ModLog(L"DisplaySwitch(CreateWindowInBandEx): cls='%ls' band %lu -> %lu ex 0x%08lX -> 0x%08lX typeFlags 0x%08lX -> 0x%08lX",
               clsName, dwBand, useBand, dwExStyle, useExStyle, dwTypeFlags, useTypeFlags);
    }
    return g_origCreateWindowInBandEx(
        useExStyle, lpClassName, lpWindowName, dwStyle,
        x, y, nWidth, nHeight, hWndParent, hMenu, hInstance, lpParam, useBand, useTypeFlags);
}

bool RunDisplaySwitchViaPopupWindow(DisplaySwitchRunState& state, bool isDefaultDesktop) {
    IUnknown* pFactory = nullptr;
    HRESULT hr = CoCreateInstance(
        kClsidPopupWindowFactory, nullptr, CLSCTX_INPROC_SERVER,
        kIidPopupWindowFactory, reinterpret_cast<void**>(&pFactory));
    if (FAILED(hr) || !pFactory) {
        LogHResult(L"DisplaySwitch(CCharmWindow): CoCreateInstance(CLSID_PopupWindowFactory)", hr);
        return false;
    }

    auto** fvt = *reinterpret_cast<void***>(pFactory);
    using FnCreateCharmWindow = HRESULT(STDMETHODCALLTYPE*)(void*, DWORD, IUnknown**);
    using FnCreatePopupWindow = HRESULT(STDMETHODCALLTYPE*)(void*, IUnknown*, DWORD, IUnknown**);
    using FnSetOptions = HRESULT(STDMETHODCALLTYPE*)(void*, DWORD);

    // Match SettingsUI::_CreatePopupWindow & CRestoredSearchFlyout: set charm options flag 0x400 first.
    HRESULT hrOpt = reinterpret_cast<FnSetOptions>(fvt[3])(pFactory, 0x400);
    if (FAILED(hrOpt)) {
        LogHResult(L"DisplaySwitch(Popup): SetOptions(0x400)", hrOpt);
    }

    IUnknown* pPopup = nullptr;
    g_redirectCharmBand.store(true, std::memory_order_release);
    hr = reinterpret_cast<FnCreatePopupWindow>(fvt[13])(pFactory, nullptr, 0, &pPopup);
    if (SUCCEEDED(hr) && pPopup) {
        ModLog(L"DisplaySwitch(Popup): CreatePopupWindow(nullptr, 0) succeeded pPopup=%p", pPopup);
    } else {
        LogHResult(L"DisplaySwitch(Popup): CreatePopupWindow(nullptr, 0)", hr);
        hr = reinterpret_cast<FnCreateCharmWindow>(fvt[11])(pFactory, 0, &pPopup);
    }
    g_redirectCharmBand.store(false, std::memory_order_release);
    if (FAILED(hr) || !pPopup) {
        LogHResult(L"DisplaySwitch(Popup): CreateCharmWindow fallback", hr);
        pFactory->Release();
        return false;
    }
    pFactory->Release();

    auto** pvt = *reinterpret_cast<void***>(pPopup);
    using FnSetTitle = HRESULT(STDMETHODCALLTYPE*)(void*, const wchar_t*);
    using FnSetBool = HRESULT(STDMETHODCALLTYPE*)(void*, DWORD);
    using FnSetDui = HRESULT(STDMETHODCALLTYPE*)(void*, void*);
    using FnShowPopup = HRESULT(STDMETHODCALLTYPE*)(void*);

    reinterpret_cast<FnSetTitle>(pvt[4])(pPopup, L"Project");
    const wchar_t* cmdLine = GetCommandLineW();
    bool fromDevices = cmdLine && (wcsstr(cmdLine, L"/fromdevices") != nullptr || wcsstr(cmdLine, L"-fromdevices") != nullptr);
    reinterpret_cast<FnSetBool>(pvt[18])(pPopup, fromDevices ? 1 : 0);

    // CCharmWindow draws its own ImmersiveSaturatedBackground and "Project" header (via SetTitle).
    void* root = nullptr;
    for (int attempt = 0; attempt < 3 && !root; ++attempt) {
        std::wstring xml = BuildProjectFlyoutXml(
            /*standaloneHost=*/false, /*showConnectLink=*/isDefaultDesktop, L"Element",
            /*useImmersiveBase=*/attempt == 0, /*usePressedState=*/attempt < 2);
        root = CreateDuiFragmentInto(nullptr, xml, L"SelectorMain");
    }
    if (!root) {
        pPopup->Release();
        ModLog(L"DisplaySwitch(CCharmWindow): CreateDuiFragmentInto(SelectorMain) failed");
        return false;
    }

    PopulateProjectIcons(root);
    auto* listener = new ProjectFlyoutListener();
    listener->rootElem = root;
    listener->isDefaultDesktop = isDefaultDesktop;
    listener->RefreshFromSystem();
    g_dui.ElemAddListener(root, listener);

    if (g_dui.ElemSetLayoutPos) g_dui.ElemSetLayoutPos(root, 4 /*LP_Client*/);
    if (g_dui.ElemSetVisible) g_dui.ElemSetVisible(root, true);
    hr = reinterpret_cast<FnSetDui>(pvt[44])(pPopup, root);
    ModLog(L"DisplaySwitch(CCharmWindow): SetDUIContent(root=%p) -> hr=0x%08X", root, static_cast<unsigned>(hr));
    if (FAILED(hr)) {
        LogHResult(L"DisplaySwitch(CCharmWindow): SetDUIContent", hr);
        pPopup->Release();
        delete listener;
        return false;
    }

    HRESULT hrShow = reinterpret_cast<FnShowPopup>(pvt[34])(pPopup);
    HWND hwndPopup = nullptr;
    IOleWindow* pOle = nullptr;
    if (SUCCEEDED(pPopup->QueryInterface(IID_IOleWindow, reinterpret_cast<void**>(&pOle))) && pOle) {
        pOle->GetWindow(&hwndPopup);
        pOle->Release();
    }
    if (hwndPopup && IsWindow(hwndPopup)) {
        int beforeCloak = GetWindowCloakedState(hwndPopup);
        if (beforeCloak != 0) {
            ForceUncloakTree(hwndPopup);
            int afterCloak = GetWindowCloakedState(hwndPopup);
            ModLog(L"DisplaySwitch(CCharmWindow): uncloak hwnd=%p cloaked %d -> %d", hwndPopup, beforeCloak, afterCloak);
        }
        SetForegroundWindow(hwndPopup);
        InvalidateRect(hwndPopup, nullptr, TRUE);
        UpdateWindow(hwndPopup);
    }
    RECT rc{};
    if (hwndPopup) GetWindowRect(hwndPopup, &rc);
    ModLog(L"DisplaySwitch(CCharmWindow): Show hr=0x%08X hwnd=%p vis=%d desktopDefault=%d rect=(%ld,%ld,%ld,%ld)",
           static_cast<unsigned>(hrShow), hwndPopup,
           (hwndPopup && IsWindowVisible(hwndPopup)) ? 1 : 0,
           isDefaultDesktop ? 1 : 0,
           rc.left, rc.top, rc.right, rc.bottom);
    LogAndEnsureDuiVisibility(L"after-Show", root, /*repair=*/true);
    if (hwndPopup && IsWindow(hwndPopup)) {
        RedrawWindow(hwndPopup, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
    }
    LogPopupWindowDiagnostics(L"after-Show", hwndPopup);

    if (FAILED(hrShow) || !hwndPopup) {
        pPopup->Release();
        delete listener;
        return false;
    }

    listener->hwndPopupToHide = hwndPopup;
    state.listener = listener;
    state.hwndTrackedPopup = hwndPopup;
    state.seenVisible = IsWindowVisible(hwndPopup) != FALSE;
    state.startTick = GetTickCount64();

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE) {
            ShowWindow(hwndPopup, SW_HIDE);
            break;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    state.listener = nullptr;
    state.hwndTrackedPopup = nullptr;
    pPopup->Release();
    delete listener;
    return true;
}

int RunDisplaySwitchNativeUI(bool fromDevicesCharm) {
    // Single-instance per desktop (WinSta0\Default and WinSta0\Winlogon are isolated by FindWindowW):
    // pressing Win+P again cycles the active topology just like Windows 8.1 DisplaySwitch.exe.
    if (HWND existing = FindWindowW(kDisplaySwitchIpcClass, nullptr)) {
        if (fromDevicesCharm) {
            PostMessageW(existing, kWmDisplaySwitchFocus, 0, 0);
            ModLog(L"DisplaySwitch: focused existing instance hwnd=%p", existing);
        } else {
            PostMessageW(existing, kWmDisplaySwitchCycle, 0, 0);
            ModLog(L"DisplaySwitch: forwarded Win+P cycle to existing instance hwnd=%p", existing);
        }
        return 0;
    }

    bool isDefaultDesktop = IsCurrentDesktopDefault();

    // Initialize WinRT (STA) first so Windows.UI.Immersive.dll WRL CCharmWindow works natively.
    using FnRoInit = HRESULT(WINAPI*)(int);
    using FnRoUninit = void(WINAPI*)();
    HMODULE hCombase = GetModuleHandleW(L"combase.dll");
    if (!hCombase) hCombase = LoadLibraryW(L"combase.dll");
    auto pRoInit = hCombase ? reinterpret_cast<FnRoInit>(GetProcAddress(hCombase, "RoInitialize")) : nullptr;
    auto pRoUninit = hCombase ? reinterpret_cast<FnRoUninit>(GetProcAddress(hCombase, "RoUninitialize")) : nullptr;
    bool roOwned = false;
    bool comOwned = false;
    if (pRoInit) {
        HRESULT hrRo = pRoInit(0 /*RO_INIT_SINGLETHREADED*/);
        roOwned = SUCCEEDED(hrRo);
    }
    if (!roOwned) {
        HRESULT hrCom = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        comOwned = SUCCEEDED(hrCom);
    }

    if (!g_dui.Load(/*initProcessIfNeeded=*/true)) {
        ModLog(L"DisplaySwitch: g_dui.Load(true) failed");
        if (roOwned && pRoUninit) pRoUninit();
        else if (comOwned) CoUninitialize();
        return 1;
    }

    HINSTANCE hSelf = GetModInstance();
    WNDCLASSW wc{};
    wc.lpfnWndProc = DisplaySwitchIpcWndProc;
    wc.hInstance = hSelf;
    wc.lpszClassName = kDisplaySwitchIpcClass;
    if (!RegisterClassW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        ModLog(L"DisplaySwitch: RegisterClassW(IPC) failed err=%lu", GetLastError());
    }

    DisplaySwitchRunState state{};
    g_dsRunState = &state;
    HWND hwndIpc = CreateWindowExW(
        0, kDisplaySwitchIpcClass, L"", 0, 0, 0, 0, 0,
        nullptr, nullptr, hSelf, nullptr);
    if (hwndIpc) {
        SetTimer(hwndIpc, 1, 100, nullptr);
        SetTimer(hwndIpc, 2, 350, nullptr);
    }

    bool ok = RunDisplaySwitchViaPopupWindow(state, isDefaultDesktop);
    if (!ok) {
        ModLog(L"DisplaySwitch: CCharmWindow unavailable, falling back to ZBID_IMMERSIVE_EDGY DirectUI host");
        ok = RunDisplaySwitchViaNativeHwndHost(state, isDefaultDesktop);
    }

    if (hwndIpc) {
        KillTimer(hwndIpc, 1);
        KillTimer(hwndIpc, 2);
        DestroyWindow(hwndIpc);
    }
    g_dsRunState = nullptr;
    UnregisterClassW(kDisplaySwitchIpcClass, hSelf);
    if (g_dui.ownDuiThread && g_dui.UnInitThread) {
        g_dui.UnInitThread();
        g_dui.ownDuiThread = false;
    }
    if (g_dui.ownDuiProcess && g_dui.UnInitProcessPriv) {
        g_dui.UnInitProcessPriv(g_dui.initProcessMod ? g_dui.initProcessMod : GetModuleHandleW(nullptr));
        g_dui.initProcessMod = nullptr;
        g_dui.ownDuiProcess = false;
    }
    if (roOwned && pRoUninit) pRoUninit();
    else if (comOwned) CoUninitialize();
    return ok ? 0 : 1;
}

using FnDisplaySwitchWinMain = int(WINAPI*)(HINSTANCE, HINSTANCE, PWSTR, int);
FnDisplaySwitchWinMain g_origDisplaySwitchWinMain = nullptr;
wh_common::HookDrainState g_dsDrain;

int WINAPI DisplaySwitch_wWinMain_Hook(
    HINSTANCE hInstance, HINSTANCE hPrevInstance, PWSTR lpCmdLine, int nCmdShow) {
    wh_common::ActiveHookGuard guard(g_dsDrain);
    if (!g_dsDrain.IsUnloading() && !HasHeadlessDisplaySwitchArg(lpCmdLine)) {
        auto s = GetNativeSettingsSnapshot();
        if (s.restoreDevices) {
            ModLog(L"DisplaySwitch::wWinMain hook: launching native Win8.1 Project UI (defaultDesktop=%d, cmd='%ls')",
                   IsCurrentDesktopDefault() ? 1 : 0, lpCmdLine ? lpCmdLine : L"");
            bool fromDev = (lpCmdLine && wcsstr(lpCmdLine, L"/fromdevices") != nullptr);
            return RunDisplaySwitchNativeUI(fromDev);
        }
    }
    return g_origDisplaySwitchWinMain
        ? g_origDisplaySwitchWinMain(hInstance, hPrevInstance, lpCmdLine, nCmdShow)
        : 0;
}

bool InitDisplaySwitchHooks() {
    g_dsDrain.Reset();
    LoadNativeFlyoutSettings();

    HMODULE hSelf = GetModuleHandleW(nullptr);
    if (!hSelf) return false;

    void* addrWinMain = nullptr;
    WH_FIND_SYMBOL sym{};
    HANDLE hFind = Wh_FindFirstSymbol(hSelf, nullptr, &sym);
    if (hFind) {
        do {
            if (sym.symbol && sym.address &&
                (wcscmp(sym.symbol, L"wWinMain") == 0 || wcsstr(sym.symbol, L"wWinMain"))) {
                addrWinMain = sym.address;
                ModLog(L"Matched DisplaySwitch symbol: %ls @ %p", sym.symbol, sym.address);
                break;
            }
        } while (Wh_FindNextSymbol(hFind, &sym));
        Wh_FindCloseSymbol(hFind);
    }

    if (!addrWinMain) {
        ModLog(L"InitDisplaySwitchHooks: wWinMain symbol not found in DisplaySwitch.exe");
        return false;
    }

    if (!Wh_SetFunctionHook(addrWinMain, reinterpret_cast<void*>(DisplaySwitch_wWinMain_Hook),
                            reinterpret_cast<void**>(&g_origDisplaySwitchWinMain))) {
        ModLog(L"InitDisplaySwitchHooks: Wh_SetFunctionHook(wWinMain) failed");
        return false;
    }
    if (HMODULE hUser32 = GetModuleHandleW(L"user32.dll")) {
        if (void* pCwib = reinterpret_cast<void*>(GetProcAddress(hUser32, "CreateWindowInBand"))) {
            Wh_SetFunctionHook(pCwib, reinterpret_cast<void*>(DisplaySwitch_CreateWindowInBand_Hook),
                               reinterpret_cast<void**>(&g_origCreateWindowInBand));
        }
        if (void* pCwibEx = reinterpret_cast<void*>(GetProcAddress(hUser32, "CreateWindowInBandEx"))) {
            Wh_SetFunctionHook(pCwibEx, reinterpret_cast<void*>(DisplaySwitch_CreateWindowInBandEx_Hook),
                               reinterpret_cast<void**>(&g_origCreateWindowInBandEx));
        }
        if (void* pSetWca = reinterpret_cast<void*>(GetProcAddress(hUser32, "SetWindowCompositionAttribute"))) {
            Wh_SetFunctionHook(pSetWca, reinterpret_cast<void*>(DisplaySwitch_SetWca_Hook),
                               reinterpret_cast<void**>(&g_origSetWca));
        }
    }
    return true;
}

void UninitDisplaySwitchHooks() {
    g_dsDrain.BeginUnloading();
    g_dsDrain.DrainAndPin(L"DisplaySwitchModUninit");
    ModLog(L"DisplaySwitch native Project hooks drained cleanly");
}

// ---------------------------------------------------------------------------
// 4. SEARCH CHARM: ExplorerPatcher ep_search_charm.dll OR Native IPopupWindow
// ---------------------------------------------------------------------------
struct StartShortcut {
    std::wstring name;
    std::wstring path;
};

std::vector<StartShortcut> CollectQuickStartApps() {
    std::vector<StartShortcut> out;
    const KNOWNFOLDERID* folders[] = {&FOLDERID_CommonPrograms, &FOLDERID_Programs};
    for (const KNOWNFOLDERID* fid : folders) {
        PWSTR dir = nullptr;
        if (FAILED(SHGetKnownFolderPath(*fid, 0, nullptr, &dir)) || !dir) continue;
        std::wstring pattern = std::wstring(dir) + L"\\*.lnk";
        WIN32_FIND_DATAW fd{};
        HANDLE hFind = FindFirstFileW(pattern.c_str(), &fd);
        if (hFind != INVALID_HANDLE_VALUE) {
            do {
                if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                    std::wstring fn = fd.cFileName;
                    if (fn.size() > 4) fn.resize(fn.size() - 4);
                    out.push_back({fn, std::wstring(dir) + L"\\" + fd.cFileName});
                }
            } while (FindNextFileW(hFind, &fd) && out.size() < 10);
            FindClose(hFind);
        }
        CoTaskMemFree(dir);
    }
    return out;
}

class SearchFlyoutListener : public IDuiElementListener {
public:
    std::vector<StartShortcut> apps;

    void OnListenerAttach(void*) override {}
    void OnListenerDetach(void*) override { delete this; }
    bool OnListenedPropertyChanging(void*, const void*, int, void*, void*) override { return true; }
    void OnListenedPropertyChanged(void*, const void*, int, void*, void*) override {}
    void OnListenedInput(void*, void*) override {}

    void OnListenedEvent(void*, DuiEvent* ev) override {
        if (!ev || !ev->peTarget || !g_dui.IsClickEvent(ev)) return;
        ATOM id = g_dui.ElemGetID(ev->peTarget);
        if (id == g_dui.StrToID(L"ctSearchEverywhere")) {
            DismissActiveNativePopup();
            LaunchShellTarget(L"search-ms:");
            ev->fHandled = true;
        } else if (id == g_dui.StrToID(L"ctSearchSettings")) {
            DismissActiveNativePopup();
            LaunchShellTarget(L"ms-settings:");
            ev->fHandled = true;
        } else if (id == g_dui.StrToID(L"ctSearchFiles")) {
            DismissActiveNativePopup();
            LaunchShellTarget(L"search-ms:crumb=location:");
            ev->fHandled = true;
        } else if (id == g_dui.StrToID(L"ctSearchAppsFolder")) {
            DismissActiveNativePopup();
            LaunchShellTarget(L"shell:AppsFolder");
            ev->fHandled = true;
        } else {
            for (size_t i = 0; i < apps.size(); ++i) {
                std::wstring aid = L"ctSearchApp" + std::to_wstring(i);
                if (id == g_dui.StrToID(aid.c_str())) {
                    DismissActiveNativePopup();
                    LaunchShellTarget(apps[i].path.c_str());
                    ev->fHandled = true;
                    break;
                }
            }
        }
    }
};

// Native IPopupWindow host for Search when ep_search_charm.dll is unavailable
class CRestoredSearchFlyout final : public ICharmFlyout {
public:
    CRestoredSearchFlyout() : refCount_(1) {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        *ppv = nullptr;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, kIidICharmFlyout)) {
            *ppv = static_cast<ICharmFlyout*>(this);
            AddRef();
            return S_OK;
        }
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override {
        return static_cast<ULONG>(refCount_.fetch_add(1) + 1);
    }

    ULONG STDMETHODCALLTYPE Release() override {
        ULONG r = static_cast<ULONG>(refCount_.fetch_sub(1) - 1);
        if (r == 0) delete this;
        return r;
    }

    HRESULT STDMETHODCALLTYPE Show(IUnknown* pPlacement, HWND) override {
        if (!g_dui.Load()) return E_FAIL;

        // Create native IPopupWindow via CLSID_PopupWindowFactory (same factory as SettingsUI::Create)
        IUnknown* pFactory = nullptr;
        HRESULT hr = CoCreateInstance(
            kClsidPopupWindowFactory, nullptr, CLSCTX_INPROC_SERVER,
            kIidPopupWindowFactory, reinterpret_cast<void**>(&pFactory));
        if (FAILED(hr) || !pFactory) {
            LogHResult(L"SearchFlyout: CoCreateInstance(CLSID_PopupWindowFactory)", hr);
            LaunchShellTarget(L"search-ms:");
            return S_OK;
        }

        // vtable verified from twinui_26100.dll SettingsUI::_CreatePopupWindow (0x2e19e8):
        // factory vtable[3] (+0x18): SetFlags(0x400)
        // factory vtable[13] (+0x68): CreatePopupWindow(pMonitor, 0, &pPopupWindow)
        // popup vtable[4] (+0x20): SetTitle(L"Search")
        // popup vtable[18] (+0x90): SetProp(0)
        // popup vtable[44] (+0x160): SetDUIContent(pElement)
        auto** fvt = *reinterpret_cast<void***>(pFactory);
        using FnSetFlags = HRESULT(STDMETHODCALLTYPE*)(void*, DWORD);
        using FnCreatePopup = HRESULT(STDMETHODCALLTYPE*)(void*, IUnknown*, DWORD, IUnknown**);
        reinterpret_cast<FnSetFlags>(fvt[3])(pFactory, 0x400);

        IUnknown* pPopup = nullptr;
        hr = reinterpret_cast<FnCreatePopup>(fvt[13])(pFactory, pPlacement, 0, &pPopup);
        pFactory->Release();
        if (FAILED(hr) || !pPopup) {
            LogHResult(L"SearchFlyout: CreatePopupWindow", hr);
            LaunchShellTarget(L"search-ms:");
            return S_OK;
        }

        auto** pvt = *reinterpret_cast<void***>(pPopup);
        using FnSetTitle = HRESULT(STDMETHODCALLTYPE*)(void*, const wchar_t*);
        using FnSetBool = HRESULT(STDMETHODCALLTYPE*)(void*, DWORD);
        using FnSetDui = HRESULT(STDMETHODCALLTYPE*)(void*, void*);
        using FnShowPopup = HRESULT(STDMETHODCALLTYPE*)(void*);

        reinterpret_cast<FnSetTitle>(pvt[4])(pPopup, L"Search");
        reinterpret_cast<FnSetBool>(pvt[18])(pPopup, 0);

        DWORD bgCol = GetImmersiveColorByName(L"ImmersiveSaturatedBackground", 0xFF1F1F1F);
        DWORD hovCol = GetImmersiveColorByName(L"ImmersiveSaturatedSettingCharmSystemPaneButtonHover", 0x33FFFFFF);
        DWORD prsCol = GetImmersiveColorByName(L"ImmersiveSaturatedSettingCharmSystemPaneButtonPressed", 0x55FFFFFF);
        std::wstring bg = ArgbStr(bgCol, 0xFF);
        std::wstring hov = ArgbStr(hovCol, 0x33);
        std::wstring prs = ArgbStr(prsCol, 0x55);

        auto apps = CollectQuickStartApps();
        std::wstring xml;
        xml += L"<duixml>";
        xml += L"<Element resid=\"ctSearchRoot\" layout=\"borderlayout()\" width=\"346rp\" background=\"" + bg + L"\" sheet=\"ctSearchStyle\">";
        xml += L"  <RichText layoutpos=\"top\" font=\"20pt;Light;None;Segoe UI\" foreground=\"argb(255,255,255,255)\" padding=\"rect(40rp,32rp,40rp,20rp)\" content=\"Search\"/>";
        xml += L"  <Element layoutpos=\"top\" layout=\"borderlayout()\" padding=\"rect(0rp,0rp,0rp,12rp)\">";
        xml += L"    <TouchButton id=\"atom(ctSearchEverywhere)\" class=\"ctSrRow\" layoutpos=\"top\" layout=\"borderlayout()\"><RichText layoutpos=\"left\" class=\"ctSrIco\" content=\"&#xE721;\"/><RichText layoutpos=\"client\" class=\"ctSrTxt\" content=\"Search Everywhere\"/></TouchButton>";
        xml += L"    <TouchButton id=\"atom(ctSearchSettings)\" class=\"ctSrRow\" layoutpos=\"top\" layout=\"borderlayout()\"><RichText layoutpos=\"left\" class=\"ctSrIco\" content=\"&#xE713;\"/><RichText layoutpos=\"client\" class=\"ctSrTxt\" content=\"Settings\"/></TouchButton>";
        xml += L"    <TouchButton id=\"atom(ctSearchFiles)\" class=\"ctSrRow\" layoutpos=\"top\" layout=\"borderlayout()\"><RichText layoutpos=\"left\" class=\"ctSrIco\" content=\"&#xE8B7;\"/><RichText layoutpos=\"client\" class=\"ctSrTxt\" content=\"Files\"/></TouchButton>";
        xml += L"    <TouchButton id=\"atom(ctSearchAppsFolder)\" class=\"ctSrRow\" layoutpos=\"top\" layout=\"borderlayout()\"><RichText layoutpos=\"left\" class=\"ctSrIco\" content=\"&#xE71D;\"/><RichText layoutpos=\"client\" class=\"ctSrTxt\" content=\"All Apps\"/></TouchButton>";
        xml += L"  </Element>";
        if (!apps.empty()) {
            xml += L"  <RichText layoutpos=\"top\" font=\"11pt;Semibold;None;Segoe UI\" foreground=\"argb(200,255,255,255)\" padding=\"rect(40rp,8rp,40rp,8rp)\" content=\"Quick launch\"/>";
            xml += L"  <Element layoutpos=\"client\" layout=\"borderlayout()\">";
            for (size_t i = 0; i < apps.size(); ++i) {
                xml += L"    <TouchButton id=\"atom(ctSearchApp" + std::to_wstring(i) + L")\" class=\"ctSrApp\" layoutpos=\"top\" content=\"" + XmlEscape(apps[i].name) + L"\"/>";
            }
            xml += L"  </Element>";
        }
        xml += L"</Element>";
        xml += L"<stylesheets><style resid=\"ctSearchStyle\">";
        xml += L"  <TouchButton background=\"argb(0,0,0,0)\" foreground=\"argb(255,255,255,255)\" active=\"keyboard|mouse|pointer\" accessible=\"true\" accrole=\"pushbutton\"/>";
        xml += L"  <if mousefocused=\"true\"><TouchButton background=\"" + hov + L"\"/></if>";
        xml += L"  <if pressed=\"true\"><TouchButton background=\"" + prs + L"\"/></if>";
        xml += L"  <if class=\"ctSrRow\"><TouchButton height=\"48rp\" padding=\"rect(40rp,6rp,40rp,6rp)\"/></if>";
        xml += L"  <if class=\"ctSrApp\"><TouchButton height=\"38rp\" padding=\"rect(40rp,4rp,40rp,4rp)\" font=\"10pt;Normal;None;Segoe UI\" contentalign=\"middleleft|endellipsis\"/></if>";
        xml += L"  <if class=\"ctSrIco\"><RichText width=\"36rp\" font=\"16pt;Normal;None;Segoe MDL2 Assets\" foreground=\"argb(255,255,255,255)\" contentalign=\"middleleft\"/></if>";
        xml += L"  <if class=\"ctSrTxt\"><RichText font=\"12pt;Semilight;None;Segoe UI\" foreground=\"argb(255,255,255,255)\" contentalign=\"middleleft|endellipsis\"/></if>";
        xml += L"</style></stylesheets></duixml>";

        void* root = CreateDuiFragmentInto(nullptr, xml, L"ctSearchRoot");
        if (root) {
            auto* listener = new SearchFlyoutListener();
            listener->apps = std::move(apps);
            g_dui.ElemAddListener(root, listener);
            hr = reinterpret_cast<FnSetDui>(pvt[44])(pPopup, root);
            if (SUCCEEDED(hr)) {
                // vtable[36] (+0x120) is Show() on IPopupWindow
                reinterpret_cast<FnShowPopup>(pvt[34])(pPopup);
                ModLog(L"CRestoredSearchFlyout::Show: displayed native IPopupWindow Search pane");
            }
        }
        pPopup->Release();
        return S_OK;
    }

private:
    std::atomic<long> refCount_;
};

HRESULT TryLoadExplorerPatcherSearchFlyout(REFIID riid, void** ppv) {
    if (!g_hEpSearchCharm) {
        g_hEpSearchCharm = GetModuleHandleW(L"ep_search_charm.dll");
    }
    if (!g_hEpSearchCharm) {
        wchar_t pf[MAX_PATH]{};
        if (GetEnvironmentVariableW(L"ProgramFiles", pf, MAX_PATH) > 0) {
            std::wstring dllPath = std::wstring(pf) + L"\\ExplorerPatcher\\ep_search_charm.dll";
            if (GetFileAttributesW(dllPath.c_str()) != INVALID_FILE_ATTRIBUTES) {
                g_hEpSearchCharm = LoadLibraryW(dllPath.c_str());
            }
        }
    }
    if (!g_hEpSearchCharm) return REGDB_E_CLASSNOTREG;

    using FnDllGetClassObject = HRESULT(STDAPICALLTYPE*)(REFCLSID, REFIID, LPVOID*);
    auto pGetClassObj = reinterpret_cast<FnDllGetClassObject>(
        GetProcAddress(g_hEpSearchCharm, "DllGetClassObject"));
    if (!pGetClassObj) return E_NOINTERFACE;

    IClassFactory* pFactory = nullptr;
    HRESULT hr = pGetClassObj(kClsidSearchServices, IID_IClassFactory, reinterpret_cast<void**>(&pFactory));
    if (FAILED(hr) || !pFactory) return hr;

    IServiceProvider* pSp = nullptr;
    hr = pFactory->CreateInstance(nullptr, IID_IServiceProvider, reinterpret_cast<void**>(&pSp));
    pFactory->Release();
    if (FAILED(hr) || !pSp) return hr;

    hr = pSp->QueryService(kSidISearchFlyout, riid, ppv);
    pSp->Release();
    return hr;
}

// ---------------------------------------------------------------------------
// twinui.dll Hooks
// ---------------------------------------------------------------------------
using FnSettingsUI_Initialize = HRESULT(*)(void* pThis, void* pAppInfo, void* pPopupWindow);
using FnSettingsUI_Show = HRESULT(*)(void* pThis, void* pMonitor);
using FnDeviceHierarchy_InitializeUI = HRESULT(*)(
    void* pThis, HWND hwnd, LONG flags, void* pPopupWindow, void* pBroker, IUnknown* pUnk);
using FnSearchServicesProvider_QueryService = HRESULT(*)(
    void* pThis, REFGUID guidService, REFIID riid, void** ppv);
using FnDeviceDisplayItem_Release = ULONG(*)(void* pThis);
using FnLaunchDisplaySwitchUI = HRESULT(*)(void* pPopupBase, const wchar_t* pszArg, bool bFlag);
using FnLoadLibraryExW = HMODULE(WINAPI*)(LPCWSTR lpLibFileName, HANDLE hFile, DWORD dwFlags);

FnSettingsUI_Initialize g_origSettingsUI_Initialize = nullptr;
FnSettingsUI_Show g_origSettingsUI_Show = nullptr;
FnDeviceHierarchy_InitializeUI g_origDeviceHierarchy_InitializeUI = nullptr;
FnSearchServicesProvider_QueryService g_origSearchServicesProvider_QueryService = nullptr;
FnDeviceDisplayItem_Release g_origDeviceDisplayItem_Release = nullptr;
FnLaunchDisplaySwitchUI g_origLaunchDisplaySwitchUI = nullptr;
FnLoadLibraryExW g_origLoadLibraryExW = nullptr;

// Fix Win11 twinui.dll heap corruption (0xc0000374) in DeviceDisplayItem::Release
// when ProjectFlow tears down enumerated Miracast devices on close.
ULONG DeviceDisplayItem_Release_Hook(void* pThis) {
    wh_common::ActiveHookGuard guard(g_explorerDrain);
    if (!pThis) return 0;
    auto* pRef = reinterpret_cast<volatile LONG*>(reinterpret_cast<unsigned char*>(pThis) + 0x14B0);
    LONG rem = InterlockedDecrement(pRef);
    if (rem == 0) {
        auto* pMod = reinterpret_cast<HMODULE*>(reinterpret_cast<unsigned char*>(pThis) + 0x14C0);
        if (*pMod) {
            FreeLibrary(*pMod);
            *pMod = nullptr;
        }
    }
    return static_cast<ULONG>(rem > 0 ? rem : 0);
}

static std::atomic<void*> g_lastDesktopSettingsUI{nullptr};

HRESULT SettingsUI_Initialize_Hook(void* pThis, void* pAppInfo, void* pPopupWindow) {
    wh_common::ActiveHookGuard guard(g_explorerDrain);
    HRESULT hr = g_origSettingsUI_Initialize(pThis, pAppInfo, pPopupWindow);
    if (SUCCEEDED(hr) && !g_explorerDrain.IsUnloading() && pThis) {
        auto s = GetNativeSettingsSnapshot();
        if (s.restoreSettings) {
            bool isDesktop = true;
            if (pAppInfo) {
                DWORD appKind = *reinterpret_cast<const DWORD*>(reinterpret_cast<const unsigned char*>(pAppInfo) + 0x10);
                isDesktop = (appKind != 1);
            }
            g_lastDesktopSettingsUI.store(isDesktop ? pThis : nullptr, std::memory_order_release);
            InjectSettingsSixPack(pThis, isDesktop);
        }
    }
    return hr;
}

HRESULT SettingsUI_Show_Hook(void* pThis, void* pMonitor) {
    wh_common::ActiveHookGuard guard(g_explorerDrain);
    if (!g_explorerDrain.IsUnloading() && pThis && g_dui.loaded) {
        ResetSettingsViewFromNetworks(pThis);
    }
    if (!g_explorerDrain.IsUnloading() && pThis && g_dui.loaded && g_lastDesktopSettingsUI.load(std::memory_order_acquire) == pThis) {
        void* emp = g_dui.ElemFindDescendent(pThis, g_dui.StrToID(L"eApplicationPaneEmpty"));
        void* prg = g_dui.ElemFindDescendent(pThis, g_dui.StrToID(L"eApplicationPaneProgress"));
        void* dat = g_dui.ElemFindDescendent(pThis, g_dui.StrToID(L"eApplicationPaneData"));
        if (emp && g_dui.ElemSetLayoutPos) g_dui.ElemSetLayoutPos(emp, -3);
        if (prg && g_dui.ElemSetLayoutPos) g_dui.ElemSetLayoutPos(prg, -3);
        if (dat && g_dui.ElemSetLayoutPos) g_dui.ElemSetLayoutPos(dat, 4);
    }
    HRESULT hr = g_origSettingsUI_Show(pThis, pMonitor);
    if (!g_explorerDrain.IsUnloading() && pThis && g_dui.loaded) {
        void* pPopup = *reinterpret_cast<void**>(reinterpret_cast<unsigned char*>(pThis) + 0xE0);
        HWND hwndPopup = nullptr;
        if (pPopup) {
            IOleWindow* pOle = nullptr;
            if (SUCCEEDED(reinterpret_cast<IUnknown*>(pPopup)->QueryInterface(IID_IOleWindow, reinterpret_cast<void**>(&pOle))) && pOle) {
                pOle->GetWindow(&hwndPopup);
                pOle->Release();
            }
        }
        if (hwndPopup && IsWindow(hwndPopup)) {
            InvalidateRect(hwndPopup, nullptr, FALSE);
        }
    }
    return hr;
}

HRESULT LaunchDisplaySwitchUI_Hook(void* pPopupBase, const wchar_t* pszArg, bool bFlag) {
    wh_common::ActiveHookGuard guard(g_explorerDrain);
    if (!g_explorerDrain.IsUnloading()) {
        auto s = GetNativeSettingsSnapshot();
        if (s.restoreDevices) {
            DismissActiveNativePopup();
            if (LaunchDisplaySwitchProcess()) {
                return S_OK;
            }
        }
    }
    return g_origLaunchDisplaySwitchUI ? g_origLaunchDisplaySwitchUI(pPopupBase, pszArg, bFlag) : E_FAIL;
}

HRESULT DeviceHierarchy_InitializeUI_Hook(
    void* pThis, HWND hwnd, LONG flags, void* pPopupWindow, void* pBroker, IUnknown* pUnk) {
    wh_common::ActiveHookGuard guard(g_explorerDrain);
    HRESULT hr = g_origDeviceHierarchy_InitializeUI(pThis, hwnd, flags, pPopupWindow, pBroker, pUnk);
    if (SUCCEEDED(hr) && !g_explorerDrain.IsUnloading()) {
        auto s = GetNativeSettingsSnapshot();
        if (s.restoreDevices) {
            InjectDevicesTiles(pThis);
        }
    }
    return hr;
}

HRESULT SearchServicesProvider_QueryService_Hook(
    void* pThis, REFGUID guidService, REFIID riid, void** ppv) {
    wh_common::ActiveHookGuard guard(g_explorerDrain);
    HRESULT hr = g_origSearchServicesProvider_QueryService(pThis, guidService, riid, ppv);
    if (SUCCEEDED(hr) || g_explorerDrain.IsUnloading()) return hr;

    auto s = GetNativeSettingsSnapshot();
    if (!s.restoreSearch || !IsEqualGUID(guidService, kSidISearchFlyout) || !ppv) return hr;

    if (s.preferExplorerPatcherSearch) {
        HRESULT epHr = TryLoadExplorerPatcherSearchFlyout(riid, ppv);
        if (SUCCEEDED(epHr) && *ppv) {
            ModLog(L"SearchServicesProvider::v_QueryService: resolved SID_ISearchFlyout via ep_search_charm.dll");
            return epHr;
        }
    }

    auto* flyout = new CRestoredSearchFlyout();
    HRESULT qhr = flyout->QueryInterface(riid, ppv);
    flyout->Release();
    if (SUCCEEDED(qhr)) {
        ModLog(L"SearchServicesProvider::v_QueryService: providing native IPopupWindow CRestoredSearchFlyout");
    }
    return qhr;
}

bool InstallTwinUiHooks(HMODULE hTwinUi, bool applyImmediately) {
    if (!hTwinUi) return false;
    bool expected = false;
    if (!g_twinUiHooked.compare_exchange_strong(expected, true)) return true;

    void* addrSettingsInit = nullptr;
    void* addrSettingsShow = nullptr;
    void* addrDevInit = nullptr;
    void* addrSearchQs = nullptr;
    void* addrDevItemRel = nullptr;
    void* addrAnimTouchBtnReg = nullptr;
    void* addrSettingsBtnCreate = nullptr;
    void* addrLaunchDisplaySwitch = nullptr;

    WH_FIND_SYMBOL sym{};
    HANDLE hFind = Wh_FindFirstSymbol(hTwinUi, nullptr, &sym);
    if (hFind) {
        do {
            if (!sym.symbol || !sym.address) continue;
            if (!addrSettingsInit &&
                wcsstr(sym.symbol, L"SettingsUI::Initialize(") &&
                wcsstr(sym.symbol, L"IPopupWindow")) {
                addrSettingsInit = sym.address;
                ModLog(L"Matched twinui symbol: %s @ %p", sym.symbol, sym.address);
            } else if (!addrSettingsShow &&
                       wcsstr(sym.symbol, L" SettingsUI::Show(")) {
                addrSettingsShow = sym.address;
                ModLog(L"Matched twinui symbol: %s @ %p", sym.symbol, sym.address);
            } else if (!addrDevInit &&
                       wcsstr(sym.symbol, L"DeviceHierarchy::InitializeUI(")) {
                addrDevInit = sym.address;
                ModLog(L"Matched twinui symbol: %s @ %p", sym.symbol, sym.address);
            } else if (!addrSearchQs &&
                       wcsstr(sym.symbol, L"CSearchServicesProvider::v_QueryService(")) {
                addrSearchQs = sym.address;
                ModLog(L"Matched twinui symbol: %s @ %p", sym.symbol, sym.address);
            } else if (!addrDevItemRel &&
                       wcsstr(sym.symbol, L"DeviceDisplayItem::Release(")) {
                addrDevItemRel = sym.address;
                ModLog(L"Matched twinui symbol: %s @ %p", sym.symbol, sym.address);
            } else if (!addrAnimTouchBtnReg &&
                       wcsstr(sym.symbol, L" AnimatedTouchButton::Register(")) {
                addrAnimTouchBtnReg = sym.address;
                ModLog(L"Matched twinui symbol: %s @ %p", sym.symbol, sym.address);
            } else if (!addrSettingsBtnCreate && wcsstr(sym.symbol, L" SettingsButton::Create(") && wcsstr(sym.symbol, L"ICommandInvoker")) {
                addrSettingsBtnCreate = sym.address;
                ModLog(L"Matched twinui symbol: %s @ %p", sym.symbol, sym.address);
            } else if (!addrLaunchDisplaySwitch && wcsstr(sym.symbol, L"LaunchDisplaySwitchUI")) {
                addrLaunchDisplaySwitch = sym.address;
                ModLog(L"Matched twinui symbol: %s @ %p", sym.symbol, sym.address);
            }
            if (addrSettingsInit && addrSettingsShow && addrDevInit && addrSearchQs && addrDevItemRel && addrAnimTouchBtnReg && addrSettingsBtnCreate && addrLaunchDisplaySwitch) break;
        } while (Wh_FindNextSymbol(hFind, &sym));
        Wh_FindCloseSymbol(hFind);
    }

    if (addrAnimTouchBtnReg) g_pAnimatedTouchButtonRegister = reinterpret_cast<FnAnimatedTouchButtonRegister>(addrAnimTouchBtnReg);
    if (addrSettingsBtnCreate) g_pSettingsButtonCreate = reinterpret_cast<FnSettingsButtonCreate>(addrSettingsBtnCreate);
    int hooked = 0;
    if (addrSettingsInit &&
        Wh_SetFunctionHook(addrSettingsInit, reinterpret_cast<void*>(SettingsUI_Initialize_Hook),
                           reinterpret_cast<void**>(&g_origSettingsUI_Initialize))) {
        ++hooked;
    }
    if (addrSettingsShow) {
        Wh_SetFunctionHook(addrSettingsShow, reinterpret_cast<void*>(SettingsUI_Show_Hook),
                           reinterpret_cast<void**>(&g_origSettingsUI_Show));
    }
    if (addrDevInit &&
        Wh_SetFunctionHook(addrDevInit, reinterpret_cast<void*>(DeviceHierarchy_InitializeUI_Hook),
                           reinterpret_cast<void**>(&g_origDeviceHierarchy_InitializeUI))) {
        ++hooked;
    }
    if (addrSearchQs &&
        Wh_SetFunctionHook(addrSearchQs, reinterpret_cast<void*>(SearchServicesProvider_QueryService_Hook),
                           reinterpret_cast<void**>(&g_origSearchServicesProvider_QueryService))) {
        ++hooked;
    }
    if (addrDevItemRel) {
        Wh_SetFunctionHook(addrDevItemRel, reinterpret_cast<void*>(DeviceDisplayItem_Release_Hook),
                           reinterpret_cast<void**>(&g_origDeviceDisplayItem_Release));
    }
    if (addrLaunchDisplaySwitch) {
        Wh_SetFunctionHook(addrLaunchDisplaySwitch, reinterpret_cast<void*>(LaunchDisplaySwitchUI_Hook),
                           reinterpret_cast<void**>(&g_origLaunchDisplaySwitchUI));
    }

    if (applyImmediately && hooked > 0) {
        Wh_ApplyHookOperations();
    }
    ModLog(L"InstallTwinUiHooks: hooked %d/3 native Charms flyout entry points in twinui.dll", hooked);
    return hooked > 0;
}

HMODULE WINAPI LoadLibraryExW_Hook(LPCWSTR lpLibFileName, HANDLE hFile, DWORD dwFlags) {
    wh_common::ActiveHookGuard guard(g_explorerDrain);
    HMODULE hMod = g_origLoadLibraryExW(lpLibFileName, hFile, dwFlags);
    if (hMod && lpLibFileName && !g_twinUiHooked.load() && !g_explorerDrain.IsUnloading()) {
        const wchar_t* slash = wcsrchr(lpLibFileName, L'\\');
        const wchar_t* base = slash ? (slash + 1) : lpLibFileName;
        if (_wcsicmp(base, L"twinui.dll") == 0) {
            InstallTwinUiHooks(hMod, true);
        }
    }
    return hMod;
}

bool InitExplorerNativeFlyoutHooks() {
    g_explorerDrain.Reset();
    LoadNativeFlyoutSettings();

    HMODULE hTwinUi = GetModuleHandleW(L"twinui.dll");
    if (hTwinUi) {
        InstallTwinUiHooks(hTwinUi, false);
    } else {
        HMODULE hKb = GetModuleHandleW(L"kernelbase.dll");
        if (!hKb) hKb = GetModuleHandleW(L"kernel32.dll");
        void* pLoadLib = hKb ? reinterpret_cast<void*>(GetProcAddress(hKb, "LoadLibraryExW")) : nullptr;
        if (pLoadLib) {
            Wh_SetFunctionHook(pLoadLib, reinterpret_cast<void*>(LoadLibraryExW_Hook),
                               reinterpret_cast<void**>(&g_origLoadLibraryExW));
            ModLog(L"InitExplorerNativeFlyoutHooks: deferred twinui.dll hook via LoadLibraryExW");
        }
    }
    return true;
}

void UninitExplorerNativeFlyoutHooks() {
    g_explorerDrain.BeginUnloading();
    g_explorerDrain.DrainAndPin(L"ExplorerModUninit");
    ModLog(L"Explorer native Charms flyout hooks drained cleanly");
}

} // namespace native_charms
}

#else

namespace {
namespace native_charms {
inline void LoadNativeFlyoutSettings() {}
inline bool InitExplorerNativeFlyoutHooks() { return true; }
inline void UninitExplorerNativeFlyoutHooks() {}
inline bool InitDisplaySwitchHooks() { return true; }
inline void UninitDisplaySwitchHooks() {}
} // namespace native_charms
}

#endif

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
    if (IsCurrentProcessExplorer()) {
        g_isExplorerHost = true;
        ModLog(L"Charm Tray v0.5.0 initializing native in-host flyout restoration in explorer.exe (pid=%lu)",
               GetCurrentProcessId());
        return native_charms::InitExplorerNativeFlyoutHooks() ? TRUE : FALSE;
    }
    if (IsCurrentProcessDisplaySwitch()) {
        g_isDisplaySwitchHost = true;
        ModLog(L"Charm Tray v0.5.0 initializing native Project flyout in DisplaySwitch.exe (pid=%lu)",
               GetCurrentProcessId());
        return native_charms::InitDisplaySwitchHooks() ? TRUE : FALSE;
    }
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
    if (g_isExplorerHost || g_isDisplaySwitchHost) {
        native_charms::LoadNativeFlyoutSettings();
        return;
    }
    if (g_isToolModProcessLauncher) {
        return;
    }

    WhTool_ModSettingsChanged();
}


void Wh_ModUninit() {
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModUninit");
    if (g_isExplorerHost) {
        native_charms::UninitExplorerNativeFlyoutHooks();
        return;
    }
    if (g_isDisplaySwitchHost) {
        native_charms::UninitDisplaySwitchHooks();
        return;
    }
    if (g_isToolModProcessLauncher) {
        return;
    }

    WhTool_ModUninit();

    ExitProcess(0);
}
