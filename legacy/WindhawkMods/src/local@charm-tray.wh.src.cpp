// ==WindhawkMod==
// @id              charm-tray
// @name            Charm Tray
// @description     Adds a system tray launcher, global hotkeys, and native in-host Charms flyout content restoration (Settings, Devices, Share, Search, Project)
// @version         0.7.7
// @author          Antonomasia
// @github          https://github.com/Antonomasia3rd
// @include         windhawk.exe
// @include         explorer.exe
// @include         DisplaySwitch.exe
// @architecture    x86-64
// @compilerOptions -lole32 -lshell32 -luser32 -lgdi32 -ladvapi32 -loleaut32 -luuid -lwinmm
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# Charm Tray

Windhawk port of the standalone **CharmTray** utility combined with native
Windows 8.1 Charms flyout restoration for Windows 10 and 11. Runs its tray
launcher and global hotkeys in a dedicated Windhawk tool-mod process
(`windhawk.exe`) and restores the stripped DirectUI/COM flyout endpoints
in-process inside `explorer.exe` (`twinui.dll`) and `DisplaySwitch.exe`.

## Features

- **Native shell COM flyouts**: Invokes `CLSID_ImmersiveShell` / `twinui.dll`
  flyout services (`Search`, `Share`, `Devices`, `Settings`) verified from
  `CharmBar.exe` disassembly, plus `WM_SYSCOMMAND` / `SC_TASKLIST` for **Start**.
- **Genuine Windows 8.1 Settings flyout**: Restores the six-pack (**Network**,
  **Volume**, **Screen / Brightness**, **Notifications**, **Power**,
  **Keyboard**), Desktop app commands (**Control Panel**, **Personalization**,
  **PC info / Server info**, **Help** via `CLSID_HxHelpPane`), Start/Apps
  context commands (**Personalize**, **Tiles**, **Help**) wired to Windows 8.1
  `SID_ImmersiveLauncher` (`IImmersiveLauncher` / ExplorerPatcher's Start
  screen `CLauncherPersonalizeUI` and `CLauncherSettingsUI` with chained Back
  arrows), and **Change PC
  settings** inside `twinui!SettingsUI` using authentic Windows 8.1 multi-DPI
  32bpp icons, chained `IPopupWindow` (`CreateExplicitlyPositionedFlyout`)
  `vol_brt_flyout` sliders with Win8.1 volume chime, auto-rotation lock, and
  dismiss timers, `CLSID_AuthUIShutdownFlyout` (`authui.dll`),
  `IWpnSettingsEndpoint` toast state/quiet-hours (zero registry writes), and
  `IInputSwitchControl`.
- **Genuine Windows 8.1 Devices & Project flyouts**: Restores native
  `<AnimatedTouchButton>` tiles (**Play**, **Print**, **Project**) inside
  `twinui!DeviceHierarchy` wired to `CDevicesFlow` (`Print` / `Project`),
  `DeviceHierarchy::_ShowDevicesUIError` (`Play`), and `CLSID_ProjectionUI` in
  `DisplaySwitch.exe` loading its embedded Windows 8.1 `UIFILE #9300` DirectUI
  topology selector, Miracast **Disconnect** tile, `ErrorMain` feedback,
  `Devices -> Project` Back-button chaining, and 15-second revert confirmation.
- **Native Search flyout forwarding**: Forwards `CLSID_SearchServices` inside
  `twinui!CSearchServicesProvider::v_QueryService` to ExplorerPatcher's
  `ep_search_charm.dll` when installed so `IObjectWithSite` and
  `SubscribeToServices` initialize natively.
- **Opt-in non-native extras (off by default)**: Optional `ms-settings:`
  fallback, `search-ms:` fallback, and in-pane DirectUI Wi-Fi list are disabled
  by default and clearly labeled as non-native.
- **Configurable global hotkeys**: Register hotkeys for the tray menu and every
  charm using `Win+Alt+Shift+...` defaults (`C` Menu, `Q` Search, `H` Share,
  `K` Devices, `I` Settings; `Start` disabled by default) so they avoid app
  and Windows shortcut conflicts.
- **Isolated tool-mod process & clean unload**: Survives Explorer restarts via
  `TaskbarCreated`, drains active hooks cleanly, and cleans up hotkeys and the
  tray icon on mod unload.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- nonNativeSettingsFallback: false
  $name: Non-native Settings fallback (ms-settings:)
  $description: >-
    Launch ms-settings: when the native Windows 8.1 Settings charm COM interface
    is unavailable (useful on Windows 8.0). Not Windows behaviour; off by default.
- nonNativeSearchFallback: false
  $name: Non-native Search fallback (search-ms:)
  $description: >-
    Launch search-ms: when the native Windows 8.1 Search charm COM interface is
    unavailable (for example when Windows.UI.Search.dll is stripped and
    ep_search_charm.dll is not installed). Not Windows behaviour; off by default.
- nativeFlyouts:
  - restoreSettings: true
    $name: Restore Settings flyout (six-pack & PC settings)
    $description: >-
      Restores the Windows 8.1 system six-pack (Network, Volume, Brightness,
      Notifications, Power, Keyboard), Desktop and Start/Apps commands
      (Personalize, Tiles, Help), and Change PC settings natively inside
      twinui.dll's SettingsUI using Windows's own COM endpoints and chained
      IPopupWindow flyouts.
  - restoreDevices: true
    $name: Restore Devices flyout (Play, Print, Project)
    $description: >-
      Restores the Windows 8.1 AnimatedTouchButton Play, Print, and Project
      tiles natively inside twinui.dll's DeviceHierarchy wired to CDevicesFlow,
      DeviceHierarchy::_ShowDevicesUIError, and DisplaySwitch.exe.
  - restoreSearch: true
    $name: Restore Search flyout
    $description: >-
      Restores SID_ISearchFlyout in CSearchServicesProvider::v_QueryService by
      forwarding CLSID_SearchServices to ExplorerPatcher's ep_search_charm.dll
      when installed.
  - preferExplorerPatcherSearch: true
    $name: Use ExplorerPatcher ep_search_charm.dll for Search
    $description: >-
      When ExplorerPatcher's ep_search_charm.dll is installed, instantiate its
      native Windows 8.1 XAML Search Charm inside CSearchServicesProvider.
  - nonNativeInPaneNetworks: false
    $name: Non-native in-pane Wi-Fi list (Settings -> Network)
    $description: >-
      Open an in-pane DirectUI Wi-Fi list inside the Settings charm instead of
      invoking Windows's native Network flyout (van.dll / ShellExperience
      NetworkFlyout). Not Windows behaviour; off by default.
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
#include <mmsystem.h>
#include <cstddef>
#include <algorithm>
#include <vector>
#include <functional>
#include <memory>

#include <atomic>
#include <cmath>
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
    bool nonNativeSearchFallback = false;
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
    s.nonNativeSearchFallback = Wh_GetIntSetting(L"nonNativeSearchFallback") != 0;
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

    if (!shown && charmId == kCharmSearch && settings.nonNativeSearchFallback) {
        if (g_lastForegroundWindow && IsWindow(g_lastForegroundWindow)) {
            SetForegroundWindow(g_lastForegroundWindow);
        }
        ModLog(L"Falling back to search-ms: for Search charm");
        HINSTANCE launch = ShellExecuteW(nullptr, L"open", L"search-ms:", nullptr, nullptr, SW_SHOWNORMAL);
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
            HWND fg = GetForegroundWindow();
            if (fg && fg != hwnd) {
                g_lastForegroundWindow = fg;
            }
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
        ModLog(L"Charm Tray v0.7.5 skipped: Windows 8 or newer is required (detected %lu.%lu)", osMajor, osMinor);
        return FALSE;
    }

    g_workerThread = CreateThread(nullptr, 0, TrayWorkerThreadProc, nullptr, 0, nullptr);
    if (!g_workerThread) {
        ModLog(L"CreateThread failed: %lu", GetLastError());
        return FALSE;
    }

    ModLog(L"Charm Tray v0.7.5 initialized (os=%lu.%lu pid=%lu)", osMajor, osMinor, GetCurrentProcessId());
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
    if (!IsCurrentProcessName(L"explorer.exe")) {
        return false;
    }
    HWND tray = FindWindowW(L"Shell_TrayWnd", nullptr);
    if (tray) {
        DWORD trayPid = 0;
        GetWindowThreadProcessId(tray, &trayPid);
        if (trayPid != 0 && trayPid != GetCurrentProcessId()) {
            return false;
        }
        return true;
    }
    LPCWSTR cmd = GetCommandLineW();
    if (cmd) {
        std::wstring lowerCmd(cmd);
        for (wchar_t& c : lowerCmd) c = static_cast<wchar_t>(towlower(c));
        if (lowerCmd.find(L"/factory") != std::wstring::npos ||
            lowerCmd.find(L"/separate") != std::wstring::npos) {
            return false;
        }
    }
    return true;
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
    bool nonNativeInPaneNetworks = false;
};

SRWLOCK g_nativeSettingsLock = SRWLOCK_INIT;
NativeFlyoutSettings g_nativeSettings;
wh_common::HookDrainState g_explorerDrain;
wh_common::HookDrainState g_dsDrain;
std::atomic<bool> g_twinUiHooked{false};
std::atomic<bool> g_twinUiHookInProgress{false};
std::atomic<LONG> g_activeAsyncLaunches{0};
std::atomic<LONG> g_activeCommandHandlers{0};
std::atomic<LONG> g_activeDuiListeners{0};
SRWLOCK g_deferredTwinUiLock = SRWLOCK_INIT;
HANDLE g_deferredTwinUiThread = nullptr;
HMODULE g_hEpSearchCharm = nullptr;
DWORD g_devItemRefOffset = 0;
DWORD g_devItemModOffset = 0;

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
    s.nonNativeInPaneNetworks = Wh_GetIntSetting(L"nativeFlyouts.nonNativeInPaneNetworks") != 0;
    AcquireSRWLockExclusive(&g_nativeSettingsLock);
    g_nativeSettings = s;
    ReleaseSRWLockExclusive(&g_nativeSettingsLock);
}

// ---------------------------------------------------------------------------
// GUIDs verified from Windows.UI.Immersive.dll, twinui.dll & authui.dll
// ---------------------------------------------------------------------------
const CLSID kClsidPopupWindowFactory =
    {0x0dec7d0c, 0xbd63, 0x4759, {0xaa, 0x64, 0xad, 0xef, 0xd7, 0x0d, 0xcf, 0x9a}};
const IID kIidPopupWindowFactory =
    {0x6a0017fe, 0xdf25, 0x46eb, {0x8a, 0x96, 0x38, 0xdf, 0x88, 0x9c, 0xb5, 0xb1}};
const IID kIidPopupWindowFactoryWin81 =
    {0x64e8728a, 0x6170, 0x42f3, {0xbf, 0xe6, 0xa3, 0x59, 0x5c, 0x8b, 0xbb, 0x4f}};
// Windows 11-only CPopupWindow interfaces (absent on Windows 8.1 and all Windows 10 builds 1507-22H2).
const IID kIidPopupConfigurationOptions =
    {0xfa68b64c, 0x8b7b, 0x4e79, {0x93, 0x8b, 0x44, 0xfa, 0xce, 0x29, 0xd2, 0xfc}};
const IID kIidPopupBaseContent =
    {0xb65f05ab, 0x35c1, 0x4c9a, {0xa7, 0x01, 0x6a, 0xed, 0xdf, 0x84, 0xe7, 0xaf}};
const IID kIidPopupWindowLightDismiss =
    {0xf5da7311, 0x4361, 0x44d5, {0xa3, 0x1f, 0x17, 0xcc, 0x4a, 0x97, 0xf6, 0x6a}};
const CLSID kClsidSearchServices =
    {0xd3ca534d, 0x3342, 0x42b2, {0x90, 0x0b, 0x1a, 0xce, 0xaf, 0xf8, 0x5e, 0x8a}};
const CLSID kClsidAuthUIShutdownFlyout =
    {0x5affd66e, 0x3c01, 0x4217, {0xbe, 0x18, 0x41, 0x4c, 0x15, 0x5f, 0x67, 0xb1}};
const IID kIidShutdownFlyout =
    {0x36b1143f, 0xd1db, 0x4590, {0xa8, 0x55, 0xb6, 0x37, 0xd0, 0x7e, 0x5d, 0x6b}};
const IID kIidShutdownFlyoutUIEntryPoint =
    {0xa8e1f9a8, 0xd7f2, 0x452d, {0xa1, 0x07, 0x75, 0x3f, 0xa8, 0xa4, 0xea, 0xb8}};
const CLSID kClsidWpnPlatform =
    {0x0c9281f9, 0x6da1, 0x4006, {0x87, 0x29, 0xde, 0x6e, 0x6b, 0x61, 0x58, 0x1c}};
const IID kIidWpnPlatform =
    {0xdf8e9480, 0xca73, 0x448e, {0xb8, 0xf0, 0xda, 0x00, 0x0f, 0x58, 0x14, 0x28}};
const CLSID kClsidHxHelpPane =
    {0x8cec58e7, 0x07a1, 0x11d9, {0xb1, 0x5e, 0x00, 0x0d, 0x56, 0xbf, 0xe6, 0xee}};
const IID kIidHxHelpPane =
    {0x8cec5884, 0x07a1, 0x11d9, {0xb1, 0x5e, 0x00, 0x0d, 0x56, 0xbf, 0xe6, 0xee}};
// Windows 8.1 Start Screen launcher & popup/monitor marshaling GUIDs
// (verified from Windows 8.1 twinui.dll and ExplorerPatcher ep_taskbar.ge.dll).
const GUID kSidImmersiveLauncher =
    {0x6f86e01c, 0xc649, 0x4d61, {0xbe, 0x23, 0xf1, 0x32, 0x2d, 0xde, 0xca, 0x9d}};
const IID kIidImmersiveLauncher81 =
    {0x93f91f5a, 0xa4ca, 0x4205, {0x9b, 0xeb, 0xce, 0x4d, 0x17, 0xc7, 0x08, 0xf9}};
const IID kIidPopupBase =
    {0x4c747ac4, 0x149c, 0x46f6, {0xb3, 0x13, 0x3f, 0x25, 0xe2, 0x2e, 0xf6, 0x7e}};
const IID kIidImmersiveMonitor =
    {0x880b26f8, 0x9197, 0x43d0, {0x80, 0x45, 0x87, 0x02, 0xd0, 0xd7, 0x20, 0x00}};
const GUID kSidImmersiveMonitor =
    {0x2ec3ce80, 0x679e, 0x4cf6, {0xa8, 0xe8, 0x9d, 0xc9, 0xa8, 0x86, 0xe3, 0x53}};
const CLSID kClsidLauncher81PS =
    {0x9b2f5a13, 0x4d7e, 0x4e9b, {0x8a, 0x3c, 0x71, 0x6f, 0x09, 0x2c, 0x81, 0xe5}};
const IID kIidLauncherAgileObject =
    {0x94ea2b94, 0xe9cc, 0x49e0, {0xc0, 0xff, 0xee, 0x64, 0xca, 0x8f, 0x5b, 0x90}};

bool CreatePopupWindowFactory(IUnknown** ppFactory, bool& outHasWin10Factory) {
    if (!ppFactory) return false;
    *ppFactory = nullptr;
    HRESULT hr = CoCreateInstance(
        kClsidPopupWindowFactory, nullptr, CLSCTX_INPROC_SERVER,
        kIidPopupWindowFactory, reinterpret_cast<void**>(ppFactory));
    if (SUCCEEDED(hr) && *ppFactory) {
        outHasWin10Factory = true;
        return true;
    }
    hr = CoCreateInstance(
        kClsidPopupWindowFactory, nullptr, CLSCTX_INPROC_SERVER,
        kIidPopupWindowFactoryWin81, reinterpret_cast<void**>(ppFactory));
    if (SUCCEEDED(hr) && *ppFactory) {
        outHasWin10Factory = false;
        return true;
    }
    LogHResult(L"CoCreateInstance(CLSID_PopupWindowFactory)", hr);
    return false;
}

int GetPopupSetDuiContentSlot(IUnknown* pPopup) {
    if (!pPopup) return 43;

    // On Windows 8.1 and all Windows 10 builds (1507-22H2, including 1809), IPopupBase ends
    // at slot 42 (Cancel) and IPopupWindow::SetDUIContent is slot 43 (+0x158), followed by
    // StartDefer at slot 44 (+0x160). Windows 11 inserted IPopupBase::get_WasHyperlinkInvoked
    // at slot 43, shifting IPopupWindow::SetDUIContent to slot 44 (+0x160).
    // kIidPopupWindowFactory ({6a0017fe-...}) is shared by both Windows 10 and Windows 11,
    // so factory IID alone cannot distinguish slot 43 from slot 44.
#if defined(_M_AMD64) || defined(__x86_64__)
    // Primary x64 probe: on IPopupWindow's vtable, every IPopupBase method (including Cancel
    // at slot 42 and Win11's get_WasHyperlinkInvoked at slot 43) is a WRL adjustor{16} thunk
    // (`48 83 E9 10 E9/EB ...` = `sub rcx, 0x10; jmp`), whereas IPopupWindow::SetDUIContent
    // is declared directly on IPopupWindow and has no adjustor thunk.
    auto isAdjustor16 = [](const void* fn) -> bool {
        if (!fn) return false;
        const auto* b = reinterpret_cast<const BYTE*>(fn);
        return b[0] == 0x48 && b[1] == 0x83 && b[2] == 0xE9 && b[3] == 0x10 &&
               (b[4] == 0xE9 || b[4] == 0xEB);
    };
    auto** pvt = *reinterpret_cast<void***>(pPopup);
    if (pvt && isAdjustor16(pvt[42])) {
        return isAdjustor16(pvt[43]) ? 44 : 43;
    }
#endif

    // Arch-independent fallback (ARM64, COM proxies, or future thunk changes):
    // Windows 11 CPopupWindow added IPopupBaseContent, IPopupWindowLightDismiss, and
    // IPopupConfigurationOptions (absent on Win8.1 and all Win10 builds 1507-22H2).
    const IID kWin11PopupIids[] = {
        kIidPopupBaseContent,
        kIidPopupWindowLightDismiss,
        kIidPopupConfigurationOptions,
    };
    for (const IID& iid : kWin11PopupIids) {
        IUnknown* pProbe = nullptr;
        if (SUCCEEDED(pPopup->QueryInterface(iid, reinterpret_cast<void**>(&pProbe))) && pProbe) {
            pProbe->Release();
            return 44;
        }
    }
    return 43;
}

HRESULT SetPopupDuiContent(IUnknown* pPopup, void* pRoot, int* outSlot = nullptr) {
    if (!pPopup) return E_INVALIDARG;
    const int slot = GetPopupSetDuiContentSlot(pPopup);
    if (outSlot) *outSlot = slot;
    auto** pvt = *reinterpret_cast<void***>(pPopup);
    using FnSetDuiContent = HRESULT(STDMETHODCALLTYPE*)(void*, void*);
    return reinterpret_cast<FnSetDuiContent>(pvt[slot])(pPopup, pRoot);
}

HWND QueryPopupExactHwnd(IUnknown* pPopup) {
    HWND hwnd = nullptr;
    if (pPopup) {
        IOleWindow* pOle = nullptr;
        if (SUCCEEDED(pPopup->QueryInterface(IID_IOleWindow, reinterpret_cast<void**>(&pOle))) && pOle) {
            pOle->GetWindow(&hwnd);
            pOle->Release();
        }
    }
    return hwnd;
}

HWND GetPopupHwnd(IUnknown* pPopup) {
    HWND hwnd = QueryPopupExactHwnd(pPopup);
    if (!hwnd || !IsWindow(hwnd)) {
        hwnd = GetActiveWindow();
        if (!hwnd) hwnd = GetForegroundWindow();
    }
    return hwnd;
}

HWND FindDirectUiChildHwnd(HWND hwndOuter) {
    if (!hwndOuter || !IsWindow(hwndOuter)) return nullptr;
    if (HWND child = FindWindowExW(hwndOuter, nullptr, L"DirectUIHWND", nullptr)) {
        return child;
    }
    HWND cur = GetWindow(hwndOuter, GW_CHILD);
    while (cur) {
        if (HWND child = FindWindowExW(cur, nullptr, L"DirectUIHWND", nullptr)) {
            return child;
        }
        cur = GetWindow(cur, GW_HWNDNEXT);
    }
    return hwndOuter;
}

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

std::wstring ImmersiveArgbStr(DWORD abgr) {
    BYTE a = static_cast<BYTE>((abgr >> 24) & 0xFF);
    BYTE r = static_cast<BYTE>(abgr & 0xFF);
    BYTE g = static_cast<BYTE>((abgr >> 8) & 0xFF);
    BYTE b = static_cast<BYTE>((abgr >> 16) & 0xFF);
    wchar_t buf[48];
    swprintf_s(buf, L"argb(%u,%u,%u,%u)", a, r, g, b);
    return buf;
}

bool IsHighContrastActive() {
    HIGHCONTRASTW hc{};
    hc.cbSize = sizeof(hc);
    return SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0) != FALSE &&
           (hc.dwFlags & HCF_HIGHCONTRASTON) != 0;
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

void DismissPopupWindow(IUnknown* pPopup) {
    if (pPopup) {
        // IPopupBase::Dismiss() is vtable[41] (+0x148) across Windows 8.1, Windows 10, and
        // Windows 11 on both IPopupBase and IPopupWindow vtables (vtable[37] is Destroy()).
        auto** pvt = *reinterpret_cast<void***>(pPopup);
        using FnDismiss = HRESULT(STDMETHODCALLTYPE*)(void*);
        HRESULT hr = reinterpret_cast<FnDismiss>(pvt[41])(pPopup);
        if (SUCCEEDED(hr)) return;
    }
    DismissActiveNativePopup();
}

bool DestroyPopupWindow(IUnknown* pPopup) {
    if (!pPopup) return false;
    // IPopupBase::Destroy() is vtable[37] (+0x128) across Windows 8.1, Windows 10, and
    // Windows 11 on both IPopupBase and IPopupWindow vtables. Calls CPopupWindowImpl::DestroyWindow
    // -> _HideWindow -> TryToReturnActivation(10000) (triggering CSlideOutCharm 0x53) and defers
    // HWND destruction until the 750ms hide-animation delay timer fires put_DestroyEvent.
    auto** pvt = *reinterpret_cast<void***>(pPopup);
    using FnDestroy = HRESULT(STDMETHODCALLTYPE*)(void*);
    return SUCCEEDED(reinterpret_cast<FnDestroy>(pvt[37])(pPopup));
}

struct AsyncLaunchArgs {
    std::wstring target;
    std::wstring params;
    std::wstring fallbackTarget;
    bool invokeHxHelp = false;
};

DWORD WINAPI AsyncLaunchThreadProc(LPVOID lpParam) {
    struct AsyncLaunchScope {
        ~AsyncLaunchScope() {
            g_activeAsyncLaunches.fetch_sub(1, std::memory_order_acq_rel);
        }
    } launchScope;
    auto* args = reinterpret_cast<AsyncLaunchArgs*>(lpParam);
    if (args) {
        HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
        if (args->invokeHxHelp) {
            // Native Windows 8.1 CDesktopActionWidget::s_PerformHelpAction:
            // CoCreateInstance(CLSID_HxHelpPane) -> IHxHelpPane::DisplayTask(L"mshelp://help/?id=home")
            struct IHxHelpPane_ : IUnknown {
                virtual HRESULT STDMETHODCALLTYPE DisplayTask(BSTR bstrUrl) = 0;
            };
            IHxHelpPane_* pHelp = nullptr;
            HRESULT hhr = CoCreateInstance(
                kClsidHxHelpPane, nullptr, CLSCTX_ALL,
                kIidHxHelpPane, reinterpret_cast<void**>(&pHelp));
            if (SUCCEEDED(hhr) && pHelp) {
                BSTR bstrUrl = SysAllocString(L"mshelp://help/?id=home");
                if (bstrUrl) {
                    pHelp->DisplayTask(bstrUrl);
                    SysFreeString(bstrUrl);
                }
                pHelp->Release();
            } else {
                ShellExecuteW(nullptr, L"open", L"HelpPane.exe", nullptr, nullptr, SW_SHOWNORMAL);
            }
        } else if (!args->fallbackTarget.empty()) {
            SHELLEXECUTEINFOW sei{};
            sei.cbSize = sizeof(sei);
            sei.fMask = SEE_MASK_FLAG_NO_UI;
            sei.lpVerb = L"open";
            sei.lpFile = args->target.c_str();
            sei.lpParameters = args->params.empty() ? nullptr : args->params.c_str();
            sei.nShow = SW_SHOWNORMAL;
            if (!ShellExecuteExW(&sei)) {
                ShellExecuteW(nullptr, L"open", args->fallbackTarget.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            }
        } else {
            ShellExecuteW(nullptr, L"open", args->target.c_str(),
                          args->params.empty() ? nullptr : args->params.c_str(), nullptr, SW_SHOWNORMAL);
        }
        if (SUCCEEDED(hr)) CoUninitialize();
        delete args;
    }
    return 0;
}

bool QueueTrackedAsyncLaunch(AsyncLaunchArgs* args) {
    if (!args || g_explorerDrain.IsUnloading()) {
        delete args;
        return false;
    }
    g_activeAsyncLaunches.fetch_add(1, std::memory_order_acq_rel);
    if (!QueueUserWorkItem(AsyncLaunchThreadProc, args, WT_EXECUTEDEFAULT)) {
        g_activeAsyncLaunches.fetch_sub(1, std::memory_order_acq_rel);
        delete args;
        return false;
    }
    return true;
}

void LaunchShellTarget(const wchar_t* target, const wchar_t* params = nullptr) {
    QueueTrackedAsyncLaunch(
        new AsyncLaunchArgs{target ? target : L"", params ? params : L"", L"", false});
}

void LaunchImmersiveControlPanel() {
    // Native Windows 8.1 SettingsController::_LaunchMoSet AppsFolder AUMID, with ms-settings: fallback
    QueueTrackedAsyncLaunch(new AsyncLaunchArgs{
        L"shell:AppsFolder\\windows.immersivecontrolpanel_cw5n1h2txyewy!microsoft.windows.immersivecontrolpanel",
        L"",
        L"ms-settings:",
        false});
}

void LaunchNativeDesktopHelp() {
    QueueTrackedAsyncLaunch(new AsyncLaunchArgs{L"", L"", L"", true});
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

// DirectUI::KeyboardEvent ABI layout (verified from Win8.1 CVolumeWidget::OnListenedInput & CProjectionUIController::OnListenedInput)
struct DuiInputEvent {
    void* peTarget;          // +0x00
    bool fHandled;           // +0x08
    unsigned int nStage;     // +0x0C
    unsigned int nDevice;    // +0x10 (1 = GINPUT_KEYBOARD)
    unsigned int nCode;      // +0x14 (0 = GKEY_DOWN, 1 = GKEY_UP)
    unsigned int nModifiers; // +0x18
    unsigned int reserved1C; // +0x1C
    unsigned short ch;       // +0x20 (VK code for key down/up)
};
static_assert(offsetof(DuiInputEvent, nDevice) == 0x10, "DuiInputEvent::nDevice offset mismatch");
static_assert(offsetof(DuiInputEvent, nCode) == 0x14, "DuiInputEvent::nCode offset mismatch");
static_assert(offsetof(DuiInputEvent, ch) == 0x20, "DuiInputEvent::ch offset mismatch");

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
using FnDuiXmlParserSetXMLFromResource = HRESULT(*)(void* self, UINT uRCID, HINSTANCE hInst, HINSTANCE hTheme);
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
using FnDuiCreateObject = HRESULT(WINAPI*)(REFCLSID, REFIID, void**);
using FnElementSetRect4 = HRESULT(*)(void* self, int l, int t, int r, int b);
using FnValueGetFill = const void*(*)(void* pValue);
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
using FnElementGetSheet = void*(*)(void* self);
using FnElementSetSheet = HRESULT(*)(void* self, void* pSheet);
using FnElementPropGetter = const void*(*)();
using FnElementRemoveLocalValue = HRESULT(*)(void* self, const void* ppi);
using FnElementGetValue = void*(*)(void* self, const void* ppi, int iIndex, void* pCache);
using FnElementStartDefer = void(*)(void* self, unsigned long* pdwCookie);
using FnElementSetBgColor = HRESULT(*)(void* self, unsigned long argb);
using FnTouchSliderGetFillpart = void*(*)(void* self);
using FnSelectorSetSelection = HRESULT(*)(void* self, void* peItem);
using FnItemListCreate = HRESULT(*)(void* pParent, unsigned long* pdwCookie, void** ppElem);
using FnTouchButtonCreateActive = HRESULT(*)(unsigned int nActive, void* pParent, unsigned long* pdwCookie, void** ppElem);
using FnGetClassInfoPtr = void*(*)();
using FnGetClassInfoW = void*(*)(void* self);
using FnGetFactoryLock = CRITICAL_SECTION*(*)();
using FnClassInfoBaseCtor = void*(*)(void* self);
using FnClassInfoBaseDtor = void(*)(void* self);
using FnClassInfoBaseInit = HRESULT(*)(
    void* self, HINSTANCE hMod, const wchar_t* pszName, bool fGlobal,
    const void* const* ppPI, unsigned int cPI);
using FnClassInfoBaseRegister = HRESULT(*)(void* self);
using FnClassInfoBaseClassExist = bool(*)(
    void** ppOut, const void* const* ppPI, unsigned int cPI,
    void* pBase, HINSTANCE hMod, const wchar_t* pszName, bool fGlobal);

struct DuiApi {
    HMODULE hDui = nullptr;
    bool loaded = false;

    FnStrToID StrToID = nullptr;
    FnDuiXmlParserCreate ParserCreate = nullptr;
    FnDuiXmlParserSetXML ParserSetXML = nullptr;
    FnDuiXmlParserSetXMLFromResource ParserSetXMLFromResource = nullptr;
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
    FnElementSetContentString ElemSetAccName = nullptr;
    FnElementSetInt ElemSetAccRole = nullptr;
    FnElementSetContentString ElemSetAccValue = nullptr;
    FnElementSetContentString ElemSetAccDesc = nullptr;
    FnElementGetVisible ElemIsRTL = nullptr;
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
    FnTouchSliderVoid SliderUseFixedTooltipOffset = nullptr;
    FnTouchSliderVoid SliderRemoveRichDuiTooltip = nullptr;
    FnTouchSliderVoid SliderEraseFeedback = nullptr;
    void (*SliderSetTooltipText)(void* self, const wchar_t* text) = nullptr;
    FnGetUid TouchSliderReleased = nullptr;
    FnValueCreateGraphicBmp ValueCreateGraphicBmp = nullptr;
    FnValueCreateGraphicIcon ValueCreateGraphicIcon = nullptr;
    void* (*ValueCreateInt)(int val, int scale) = nullptr;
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
    FnDuiCreateObject DuiCreateObject = nullptr;
    FnElementPropGetter TouchButtonPressedProp = nullptr;
    FnElementPropGetter ElemBackgroundProp = nullptr;
    FnElementPropGetter ElemSizeInLayoutProp = nullptr;
    FnElementSetRect4 ElemSetBorderThickness = nullptr;
    FnElementSetRect4 ElemSetPadding = nullptr;
    FnValueGetFill ValueGetFill = nullptr;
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
    FnElementGetSheet ElemGetSheet = nullptr;
    FnElementSetSheet ElemSetSheet = nullptr;
    FnElementPropGetter ElemSheetProp = nullptr;
    FnElementPropGetter ElemCustomProp = nullptr;
    FnElementPropGetter ElemClassProp = nullptr;
    FnElementPropGetter ElemWidthProp = nullptr;
    FnElementPropGetter ElemHeightProp = nullptr;
    FnElementRemoveLocalValue ElemRemoveLocalValue = nullptr;
    FnElementGetValue ElemGetValue = nullptr;
    FnElementStartDefer ElemStartDefer = nullptr;
    FnElementSetBgColor ElemSetBackgroundColor = nullptr;
    FnTouchSliderGetFillpart SliderGetFillpartElement = nullptr;
    FnSelectorSetSelection SelectorSetSelection = nullptr;
    FnRegisterControl ItemListRegister = nullptr;
    FnItemListCreate ItemListCreate = nullptr;
    FnGetClassInfoPtr ItemListGetClassInfoPtr = nullptr;
    FnGetClassInfoW ItemListGetClassInfoW = nullptr;
    FnTouchButtonCreateActive TouchButtonCreateActive = nullptr;
    FnGetClassInfoPtr TouchButtonGetClassInfoPtr = nullptr;
    FnGetClassInfoW TouchButtonGetClassInfoW = nullptr;
    FnGetFactoryLock ElemGetFactoryLock = nullptr;
    FnClassInfoBaseCtor ClassInfoBaseCtor = nullptr;
    FnClassInfoBaseDtor ClassInfoBaseDtor = nullptr;
    FnClassInfoBaseInit ClassInfoBaseInitialize = nullptr;
    FnClassInfoBaseRegister ClassInfoBaseRegister = nullptr;
    FnClassInfoBaseClassExist ClassInfoBaseClassExist = nullptr;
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
        Resolve(ParserSetXMLFromResource, "?SetXMLFromResource@DUIXmlParser@DirectUI@@QEAAJIPEAUHINSTANCE__@@0@Z", false);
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
        Resolve(ElemSetAccName, "?SetAccName@Element@DirectUI@@QEAAJPEBG@Z", false);
        Resolve(ElemSetAccRole, "?SetAccRole@Element@DirectUI@@QEAAJH@Z", false);
        Resolve(ElemSetAccValue, "?SetAccValue@Element@DirectUI@@QEAAJPEBG@Z", false);
        Resolve(ElemSetAccDesc, "?SetAccDesc@Element@DirectUI@@QEAAJPEBG@Z", false);
        Resolve(ElemIsRTL, "?IsRTL@Element@DirectUI@@QEAA_NXZ", false);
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
        Resolve(SliderUseFixedTooltipOffset, "?UseFixedTooltipOffset@TouchSlider@DirectUI@@QEAAXXZ", false);
        Resolve(SliderRemoveRichDuiTooltip, "?RemoveRichDuiTooltip@TouchSlider@DirectUI@@QEAAXXZ", false);
        Resolve(SliderEraseFeedback, "?EraseFeedback@TouchSlider@DirectUI@@QEAAXXZ", false);
        Resolve(SliderSetTooltipText, "?SetTooltipText@TouchSlider@DirectUI@@QEAAXPEBG@Z", false);
        Resolve(TouchSliderReleased, "?MouseOrPointerReleased@TouchSlider@DirectUI@@SA?AVUID@@XZ", false);
        Resolve(ValueCreateGraphicBmp, "?CreateGraphic@Value@DirectUI@@SAPEAV12@PEAUHBITMAP__@@EI_N11@Z", false);
        Resolve(ValueCreateGraphicIcon, "?CreateGraphic@Value@DirectUI@@SAPEAV12@PEAUHICON__@@_N11@Z", false);
        Resolve(ValueCreateInt, "?CreateInt@Value@DirectUI@@SAPEAV12@HW4DynamicScaleValue@@@Z", false);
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
        Resolve(DuiCreateObject, "DuiCreateObject", false);
        Resolve(TouchButtonPressedProp, "?PressedProp@TouchButton@DirectUI@@SAPEBUPropertyInfo@2@XZ", false);
        Resolve(ElemBackgroundProp, "?BackgroundProp@Element@DirectUI@@SAPEBUPropertyInfo@2@XZ", false);
        Resolve(ElemSizeInLayoutProp, "?SizeInLayoutProp@Element@DirectUI@@SAPEBUPropertyInfo@2@XZ", false);
        Resolve(ElemSetBorderThickness, "?SetBorderThickness@Element@DirectUI@@QEAAJHHHH@Z", false);
        Resolve(ElemSetPadding, "?SetPadding@Element@DirectUI@@QEAAJHHHH@Z", false);
        Resolve(ValueGetFill, "?GetFill@Value@DirectUI@@QEAAPEBUFill@2@XZ", false);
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
        Resolve(ElemGetSheet, "?GetSheet@Element@DirectUI@@QEAAPEAVStyleSheet@2@XZ", false);
        Resolve(ElemSetSheet, "?SetSheet@Element@DirectUI@@QEAAJPEAVStyleSheet@2@@Z", false);
        Resolve(ElemSheetProp, "?SheetProp@Element@DirectUI@@SAPEBUPropertyInfo@2@XZ", false);
        Resolve(ElemCustomProp, "?CustomProp@Element@DirectUI@@SAPEBUPropertyInfo@2@XZ", false);
        Resolve(ElemClassProp, "?ClassProp@Element@DirectUI@@SAPEBUPropertyInfo@2@XZ", false);
        Resolve(ElemWidthProp, "?WidthProp@Element@DirectUI@@SAPEBUPropertyInfo@2@XZ", false);
        Resolve(ElemHeightProp, "?HeightProp@Element@DirectUI@@SAPEBUPropertyInfo@2@XZ", false);
        Resolve(ElemRemoveLocalValue, "?RemoveLocalValue@Element@DirectUI@@QEAAJPEBUPropertyInfo@2@@Z", false);
        Resolve(ElemGetValue, "?GetValue@Element@DirectUI@@QEAAPEAVValue@2@PEBUPropertyInfo@2@HPEAUUpdateCache@2@@Z", false);
        Resolve(ElemStartDefer, "?StartDefer@Element@DirectUI@@QEAAXPEAK@Z", false);
        Resolve(ElemSetBackgroundColor, "?SetBackgroundColor@Element@DirectUI@@QEAAJK@Z", false);
        Resolve(SliderGetFillpartElement, "?GetFillpartElement@TouchSlider@DirectUI@@QEAAPEAVElement@2@XZ", false);
        Resolve(SelectorSetSelection, "?SetSelection@Selector@DirectUI@@UEAAJPEAVElement@2@@Z", false);
        Resolve(ItemListRegister, "?Register@ItemList@DirectUI@@SAJXZ", false);
        Resolve(ItemListCreate, "?Create@ItemList@DirectUI@@SAJPEAVElement@2@PEAKPEAPEAV32@@Z", false);
        Resolve(ItemListGetClassInfoPtr, "?GetClassInfoPtr@ItemList@DirectUI@@SAPEAUIClassInfo@2@XZ", false);
        Resolve(ItemListGetClassInfoW, "?GetClassInfoW@ItemList@DirectUI@@UEAAPEAUIClassInfo@2@XZ", false);
        Resolve(TouchButtonCreateActive, "?Create@TouchButton@DirectUI@@SAJIPEAVElement@2@PEAKPEAPEAV32@@Z", false);
        Resolve(TouchButtonGetClassInfoPtr, "?GetClassInfoPtr@TouchButton@DirectUI@@SAPEAUIClassInfo@2@XZ", false);
        Resolve(TouchButtonGetClassInfoW, "?GetClassInfoW@TouchButton@DirectUI@@UEAAPEAUIClassInfo@2@XZ", false);
        Resolve(ElemGetFactoryLock, "?GetFactoryLock@Element@DirectUI@@SAPEAU_RTL_CRITICAL_SECTION@@XZ", false);
        Resolve(ClassInfoBaseCtor, "??0ClassInfoBase@DirectUI@@QEAA@XZ", false);
        Resolve(ClassInfoBaseDtor, "??1ClassInfoBase@DirectUI@@UEAA@XZ", false);
        Resolve(ClassInfoBaseInitialize, "?Initialize@ClassInfoBase@DirectUI@@QEAAJPEAUHINSTANCE__@@PEBG_NPEBQEBUPropertyInfo@2@I@Z", false);
        Resolve(ClassInfoBaseRegister, "?Register@ClassInfoBase@DirectUI@@QEAAJXZ", false);
        Resolve(ClassInfoBaseClassExist, "?ClassExist@ClassInfoBase@DirectUI@@SA_NPEAPEAUIClassInfo@2@PEBQEBUPropertyInfo@2@IPEAU32@PEAUHINSTANCE__@@PEBG_N@Z", false);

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

// Matches Windows 8.1 twinui!CVolumeWidget::_PlayVolumeSound
void PlayWin81VolumeChime() {
    PlaySoundW(nullptr, nullptr, SND_ASYNC);
    // 0x00290003 = SND_ASYNC | SND_NODEFAULT | SND_ALIAS | SND_SENTRY | SND_SYSTEM
    PlaySoundW(L".Default", nullptr, 0x00290003u);
}

// Matches Windows 8.1 twinui!CARStateManager (user32!GetAutoRotationState & ordinal #2507 SetAutoRotation)
bool GetAutoRotationLockState(bool& outSupported, bool& outLocked, bool& outCanToggle, DWORD& outRawState) {
    outSupported = false;
    outLocked = false;
    outCanToggle = false;
    outRawState = 0x20u; // AR_NOT_SUPPORTED
    HMODULE hU32 = GetModuleHandleW(L"user32.dll");
    if (!hU32) return false;
    using FnGetAutoRotationState = BOOL(WINAPI*)(DWORD*);
    auto pGetAr = reinterpret_cast<FnGetAutoRotationState>(GetProcAddress(hU32, "GetAutoRotationState"));
    if (!pGetAr) return false;
    DWORD arState = 0;
    if (!pGetAr(&arState)) return false;
    outRawState = arState;
    // AR_NOSENSOR (0x10) | AR_NOT_SUPPORTED (0x20)
    outSupported = (arState & 0x30u) == 0;
    outLocked = (arState & 0x01u) != 0; // AR_DISABLED
    outCanToggle = outSupported && (arState <= 1u);
    return true;
}

bool ToggleAutoRotationLock() {
    bool supported = false, locked = false, canToggle = false;
    DWORD arState = 0;
    if (!GetAutoRotationLockState(supported, locked, canToggle, arState) || !canToggle) {
        return false;
    }
    HMODULE hU32 = GetModuleHandleW(L"user32.dll");
    if (!hU32) return false;
    using FnSetAutoRotation = BOOL(WINAPI*)(BOOL);
    auto pSetAr = reinterpret_cast<FnSetAutoRotation>(GetProcAddress(hU32, MAKEINTRESOURCEA(2507)));
    if (!pSetAr) return false;
    return pSetAr(locked ? TRUE : FALSE) != FALSE;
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
    HMODULE hDxva = LoadLibraryExW(L"dxva2.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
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

    SYSTEM_POWER_STATUS sps{};
    const bool hasPowerStatus = GetSystemPowerStatus(&sps) != FALSE &&
                                (sps.ACLineStatus == 0 || sps.ACLineStatus == 1);
    const bool onAc = hasPowerStatus && (sps.ACLineStatus == 1);

    // Match Windows 8.1 twinui!CBacklightController::SetBrightness: update only
    // the active power source (AC when plugged in, DC on battery) in the active
    // power scheme so changing battery brightness does not clobber AC brightness.
    bool appliedPowerScheme = false;
    if (hasPowerStatus) {
        HMODULE hPowr = LoadLibraryExW(L"powrprof.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (hPowr) {
            using FnPowerGetActiveScheme = DWORD(WINAPI*)(HKEY, GUID**);
            using FnPowerWriteValueIndex = DWORD(WINAPI*)(HKEY, const GUID*, const GUID*, const GUID*, DWORD);
            using FnPowerApplySettingChanges = DWORD(WINAPI*)(const GUID*, const GUID*);
            auto pGetScheme = reinterpret_cast<FnPowerGetActiveScheme>(GetProcAddress(hPowr, "PowerGetActiveScheme"));
            auto pWriteVal = reinterpret_cast<FnPowerWriteValueIndex>(
                GetProcAddress(hPowr, onAc ? "PowerWriteACValueIndex" : "PowerWriteDCValueIndex"));
            auto pApply = reinterpret_cast<FnPowerApplySettingChanges>(GetProcAddress(hPowr, "PowerApplySettingChanges"));
            if (pGetScheme && pWriteVal && pApply) {
                static constexpr GUID kGuidVideoSubgroup = {
                    0x7516b95f, 0xf776, 0x4464, {0x8c, 0x53, 0x06, 0x16, 0x7f, 0x40, 0xcc, 0x99}};
                static constexpr GUID kGuidVideoBrightness = {
                    0xaded5e82, 0xb909, 0x4619, {0x99, 0x49, 0xf5, 0xd7, 0x1d, 0xac, 0x0b, 0xcb}};
                GUID* pScheme = nullptr;
                if (pGetScheme(nullptr, &pScheme) == ERROR_SUCCESS && pScheme) {
                    if (pWriteVal(nullptr, pScheme, &kGuidVideoSubgroup, &kGuidVideoBrightness,
                                  static_cast<DWORD>(pct)) == ERROR_SUCCESS &&
                        pApply(&kGuidVideoSubgroup, &kGuidVideoBrightness) == ERROR_SUCCESS) {
                        appliedPowerScheme = true;
                    }
                    LocalFree(pScheme);
                }
            }
            FreeLibrary(hPowr);
        }
    }

    HANDLE hLcd = CreateFileW(L"\\\\.\\LCD", GENERIC_READ | GENERIC_WRITE,
                              FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (hLcd != INVALID_HANDLE_VALUE) {
        DisplayBrightnessBuf db{};
        DWORD ret = 0;
        const bool queried = DeviceIoControl(
            hLcd, IOCTL_VIDEO_QUERY_DISPLAY_BRIGHTNESS, nullptr, 0, &db, sizeof(db), &ret, nullptr) != FALSE;
        if (hasPowerStatus && queried) {
            db.ucDisplayPolicy = onAc ? 1 /*AC*/ : 2 /*DC*/;
            if (onAc) {
                db.ucACBrightness = static_cast<UCHAR>(pct);
            } else {
                db.ucDCBrightness = static_cast<UCHAR>(pct);
            }
        } else {
            db.ucDisplayPolicy = 3; // both AC & DC fallback
            db.ucACBrightness = static_cast<UCHAR>(pct);
            db.ucDCBrightness = static_cast<UCHAR>(pct);
        }
        BOOL ok = DeviceIoControl(hLcd, IOCTL_VIDEO_SET_DISPLAY_BRIGHTNESS, &db, sizeof(db), nullptr, 0, &ret, nullptr);
        CloseHandle(hLcd);
        if (ok || appliedPowerScheme) return true;
    } else if (appliedPowerScheme) {
        return true;
    }
    HMODULE hDxva = LoadLibraryExW(L"dxva2.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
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
// --- Notifications (Native Windows Push Notification Platform: IWpnSettingsEndpoint, zero registry writes) ---
bool GetWpnSettingsEndpoint(IUnknown** ppEndpoint) {
    if (!ppEndpoint) return false;
    *ppEndpoint = nullptr;
    IUnknown* pPlatform = nullptr;
    HRESULT hr = CoCreateInstance(
        kClsidWpnPlatform, nullptr, 0x15 /* CLSCTX_INPROC_SERVER | CLSCTX_LOCAL_SERVER | CLSCTX_NO_CODE_DOWNLOAD */,
        kIidWpnPlatform, reinterpret_cast<void**>(&pPlatform));
    if (FAILED(hr) || !pPlatform) {
        hr = CoCreateInstance(
            kClsidWpnPlatform, nullptr, CLSCTX_ALL,
            kIidWpnPlatform, reinterpret_cast<void**>(&pPlatform));
    }
    if (FAILED(hr) || !pPlatform) return false;
    auto** vt = *reinterpret_cast<void***>(pPlatform);
    using FnGetSettingsEndpoint = HRESULT(STDMETHODCALLTYPE*)(void*, IUnknown**);
    hr = reinterpret_cast<FnGetSettingsEndpoint>(vt[6])(pPlatform, ppEndpoint);
    pPlatform->Release();
    return SUCCEEDED(hr) && *ppEndpoint != nullptr;
}

// Matches Windows 8.1 twinui!CNotificationsWidgetController::_CheckToastSetting:
//   1 = Enabled (#5764, "Notifications")
//   0 = Disabled (#5766, "Off")
//  -1 = Disabled by Group Policy (#5768, "Off")
//   2 = Temporarily suspended / Quiet hours (#5770, "Off")
int WpnQueryToastState() {
    IUnknown* ep = nullptr;
    if (!GetWpnSettingsEndpoint(&ep)) return 1;
    auto** vt = *reinterpret_cast<void***>(ep);
    using FnQueryGlobalSetting = HRESULT(STDMETHODCALLTYPE*)(void*, DWORD, BOOL*, BOOL*);
    using FnIsTempSuspended = HRESULT(STDMETHODCALLTYPE*)(void*, BOOL*);
    BOOL enabled = TRUE;
    BOOL policy = FALSE;
    int state = 1;
    if (SUCCEEDED(reinterpret_cast<FnQueryGlobalSetting>(vt[4])(ep, 4 /* WPN_GLOBAL_TOASTS_ENABLED */, &enabled, &policy))) {
        // Matches Win8.1 twinui!CNotificationsWidgetController::_CheckToastSetting:
        // policy == 1 always reports Group Policy disabled (-1), regardless of enabled value.
        if (policy == 1) {
            state = -1;
        } else if (enabled != 0) {
            BOOL susp = FALSE;
            if (SUCCEEDED(reinterpret_cast<FnIsTempSuspended>(vt[16])(ep, &susp)) && susp) {
                state = 2;
            } else {
                state = 1;
            }
        } else {
            BOOL susp = FALSE;
            state = (SUCCEEDED(reinterpret_cast<FnIsTempSuspended>(vt[16])(ep, &susp)) && susp) ? 2 : 0;
        }
    }
    ep->Release();
    return state;
}

bool WpnSetToastEnabled(bool enable) {
    IUnknown* ep = nullptr;
    if (!GetWpnSettingsEndpoint(&ep)) return false;
    auto** vt = *reinterpret_cast<void***>(ep);
    using FnSetGlobalSetting = HRESULT(STDMETHODCALLTYPE*)(void*, DWORD, BOOL);
    using FnIsTempSuspended = HRESULT(STDMETHODCALLTYPE*)(void*, BOOL*);
    struct WpnTempSuspendArg { DWORD bSuspend; DWORD ftLow; DWORD ftHigh; };
    using FnSetTempSuspend = HRESULT(STDMETHODCALLTYPE*)(void*, const WpnTempSuspendArg*);

    HRESULT hr = reinterpret_cast<FnSetGlobalSetting>(vt[6])(ep, 4 /* WPN_GLOBAL_TOASTS_ENABLED */, enable ? TRUE : FALSE);
    if (enable) {
        BOOL susp = FALSE;
        if (SUCCEEDED(reinterpret_cast<FnIsTempSuspended>(vt[16])(ep, &susp)) && susp) {
            WpnTempSuspendArg clearArg{0, 0, 0};
            reinterpret_cast<FnSetTempSuspend>(vt[17])(ep, &clearArg);
        }
    }
    ep->Release();
    return SUCCEEDED(hr);
}

bool WpnTemporarySuspendHours(ULONGLONG hours) {
    IUnknown* ep = nullptr;
    if (!GetWpnSettingsEndpoint(&ep)) return false;
    auto** vt = *reinterpret_cast<void***>(ep);
    FILETIME ft{};
    GetSystemTimeAsFileTime(&ft);
    ULARGE_INTEGER uli{};
    uli.LowPart = ft.dwLowDateTime;
    uli.HighPart = ft.dwHighDateTime;
    uli.QuadPart += hours * 36000000000ULL;
    struct WpnTempSuspendArg { DWORD bSuspend; DWORD ftLow; DWORD ftHigh; } arg{1, uli.LowPart, uli.HighPart};
    using FnSetTempSuspend = HRESULT(STDMETHODCALLTYPE*)(void*, const WpnTempSuspendArg*);
    HRESULT hr = reinterpret_cast<FnSetTempSuspend>(vt[17])(ep, &arg);
    ep->Release();
    ModLog(L"WpnTemporarySuspendHours(%lu) -> hr=0x%08X",
           static_cast<unsigned long>(hours), static_cast<unsigned>(hr));
    return SUCCEEDED(hr);
}

// --- Keyboard Layouts ---
struct KbLayoutEntry {
    HKL hkl = nullptr;
    std::wstring shortLang;
    std::wstring layoutName;
};

std::wstring GetKeyboardLayoutDisplayName(HKL hkl) {
    static constexpr wchar_t kLayoutsRoot[] = L"SYSTEM\\CurrentControlSet\\Control\\Keyboard Layouts";
    auto readLayoutText = [](const wchar_t* subKeyName) -> std::wstring {
        std::wstring regPath = kLayoutsRoot;
        regPath += L"\\";
        regPath += subKeyName;
        wchar_t nameBuf[128]{};
        DWORD cb = sizeof(nameBuf);
        if (RegGetValueW(HKEY_LOCAL_MACHINE, regPath.c_str(), L"Layout Text",
                         RRF_RT_REG_SZ, nullptr, nameBuf, &cb) == ERROR_SUCCESS && nameBuf[0]) {
            return nameBuf;
        }
        return {};
    };

    const DWORD layoutId = HIWORD(reinterpret_cast<ULONG_PTR>(hkl));
    if ((layoutId & 0xF000u) == 0xF000u) {
        // Windows encodes non-default/substitute keyboard layouts (e.g. Dvorak,
        // US-International, Colemak, MSKLC) as 0xFxxx where xxx is the Layout Id
        // value under HKLM\...\Keyboard Layouts\<KLID>\Layout Id.
        const unsigned targetId = static_cast<unsigned>(layoutId & 0x0FFFu);
        HKEY hRoot = nullptr;
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, kLayoutsRoot, 0, KEY_READ, &hRoot) == ERROR_SUCCESS) {
            wchar_t subName[32]{};
            for (DWORD idx = 0; ; ++idx) {
                DWORD subLen = static_cast<DWORD>(_countof(subName));
                LSTATUS st = RegEnumKeyExW(hRoot, idx, subName, &subLen, nullptr, nullptr, nullptr, nullptr);
                if (st != ERROR_SUCCESS) break;
                wchar_t idBuf[32]{};
                DWORD idCb = sizeof(idBuf);
                if (RegGetValueW(hRoot, subName, L"Layout Id", RRF_RT_REG_SZ, nullptr, idBuf, &idCb) == ERROR_SUCCESS && idBuf[0]) {
                    wchar_t* endPtr = nullptr;
                    unsigned parsed = static_cast<unsigned>(wcstoul(idBuf, &endPtr, 16));
                    if (endPtr != idBuf && parsed == targetId) {
                        std::wstring found = readLayoutText(subName);
                        if (!found.empty()) {
                            RegCloseKey(hRoot);
                            return found;
                        }
                    }
                }
            }
            RegCloseKey(hRoot);
        }
    }

    wchar_t klid[16]{};
    if ((layoutId & 0xF000u) == 0xF000u || layoutId == 0) {
        swprintf_s(klid, L"%08x", static_cast<unsigned>(LOWORD(reinterpret_cast<ULONG_PTR>(hkl))));
    } else {
        swprintf_s(klid, L"%08x", static_cast<unsigned>(layoutId));
    }
    std::wstring text = readLayoutText(klid);
    if (!text.empty()) {
        return text;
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

bool IsWindowsServerHost() {
    HMODULE hNtdll = GetModuleHandleW(L"ntdll.dll");
    if (!hNtdll) return false;
    using FnRtlGetVersion = LONG(WINAPI*)(OSVERSIONINFOEXW*);
    auto pRtlGetVersion = reinterpret_cast<FnRtlGetVersion>(GetProcAddress(hNtdll, "RtlGetVersion"));
    if (!pRtlGetVersion) return false;
    OSVERSIONINFOEXW osvi{};
    osvi.dwOSVersionInfoSize = sizeof(osvi);
    if (pRtlGetVersion(&osvi) != 0) return false;
    return osvi.wProductType != VER_NT_WORKSTATION;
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

LONG ApplyProjectMode(ProjectMode mode) {
    UINT32 flag = SDC_TOPOLOGY_INTERNAL;
    switch (mode) {
        case ProjectMode::Internal: flag = SDC_TOPOLOGY_INTERNAL; break;
        case ProjectMode::Clone:    flag = SDC_TOPOLOGY_CLONE; break;
        case ProjectMode::Extend:   flag = SDC_TOPOLOGY_EXTEND; break;
        case ProjectMode::External: flag = SDC_TOPOLOGY_EXTERNAL; break;
        default: return ERROR_INVALID_PARAMETER;
    }
    LONG rc = SetDisplayConfig(0, nullptr, 0, nullptr, flag | SDC_APPLY);
    if (rc == ERROR_GEN_FAILURE) {
        ModLog(L"ApplyProjectMode(mode=%d, flag=0x%X) -> rc=%ld (topology unsupported on current display configuration)",
               static_cast<int>(mode), flag, rc);
    } else {
        ModLog(L"ApplyProjectMode(mode=%d, flag=0x%X) -> rc=%ld", static_cast<int>(mode), flag, rc);
    }
    return rc;
}

[[maybe_unused]] bool SetDisplaySwitchIconOnElement(void* el, UINT iconResId) {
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
// Genuine Windows 8.1 (6.3.9600.17415 twinui.dll) multi-DPI 32bpp Settings widget icons (lossless PNG frames)
struct Win81IconFrame { uint8_t w; uint8_t h; uint16_t cb; const uint8_t* png; };
struct Win81IconGroup { uint16_t resId; uint16_t count; const Win81IconFrame* frames; };
static const uint8_t kWin81Png_5721_57x57[491] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x39,0x00,0x00,0x00,0x39,0x08,0x06,0x00,0x00,0x00,0x8C,0x18,0x83,0x85,0x00,0x00,0x01,0xB2,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0x9A,0x61,0xD1,0xC3,0x20,0x0C,0x86,0x91,0x50,0x09,0x93,0x80,0x84,0x4A,0x98,0x84,0x4A,0xA8,0x04,0x1C,0x4C,0x02,0x12,0x3E,0x09,0x48,0xA8,0x04,0x24,0x20,0x81,0xB5,0x77,0xFD,0xC1,0xC7,0x05,0x08,0xDD,0x58,0x49,0x8E,0xF7,0x8E,0x7F,0x10,0xFA,0x34,0x34,0x90,0x50,0x21,0x86,0x86,0x3E,0x96,0xF7,0x5E,0x72,0x07,0xD4,0x7B,0xF3,0xEC,0x01,0xD9,0x42,0x86,0x80,0x2C,0x21,0x63,0x40,0x76,0x90,0x10,0x20,0x2B,0xC8,0x14,0x20,0x1B,0xC8,0x1C,0x20,0x0B,0xC8,0x12,0x20,0x79,0x48,0x0C,0x60,0x0D,0xE4,0xDE,0xD5,0x9C,0xED,0x41,0x0A,0x10,0x0B,0x79,0x80,0x05,0x43,0xDC,0xDE,0x9E,0x64,0x00,0x2B,0x20,0x21,0x9B,0x0B,0x09,0xC0,0x0A,0x48,0x97,0x18,0xBE,0x74,0x0F,0x58,0xB9,0x5C,0xB7,0x5B,0x41,0xAF,0x02,0xD6,0x46,0xD7,0xCC,0x3C,0xF2,0x5B,0x0F,0xAA,0xBF,0x0D,0x78,0x65,0x0B,0x49,0xCC,0x67,0xF7,0x36,0x61,0x06,0x57,0x3F,0xD0,0xB1,0x54,0xFC,0x87,0xBA,0xB8,0x72,0xFE,0x00,0x53,0xAA,0x15,0xA4,0xBD,0x09,0x72,0x02,0xE6,0x76,0x45,0x6F,0x5E,0x84,0xF4,0x2D,0x20,0x4F,0x08,0x97,0x0B,0x2A,0xC7,0x5E,0x59,0xED,0xCD,0xCE,0x20,0x17,0x4C,0xF4,0x3C,0x4F,0x40,0xFF,0xBC,0x49,0x09,0xD2,0x46,0xCB,0x50,0x26,0xFA,0xCD,0x80,0xC9,0x27,0x15,0xC8,0x78,0x4F,0x34,0x99,0xE7,0x8E,0xBF,0xCD,0x17,0xB5,0x6F,0x32,0xD4,0x9C,0xE8,0xFB,0xC2,0xBE,0x90,0xAE,0x20,0x13,0x81,0x45,0x23,0xFB,0x39,0x32,0x90,0xC0,0xB2,0xB5,0x88,0x0C,0x25,0x6F,0xB3,0x53,0x48,0x85,0xF4,0x3A,0x69,0xC8,0x79,0x40,0x32,0x81,0x5C,0x11,0x91,0x58,0x52,0x87,0x34,0x88,0xC0,0x43,0x37,0xBA,0x02,0x1E,0xD2,0x1C,0xF7,0xC9,0x0D,0x93,0x18,0x03,0x27,0x1E,0x45,0xE5,0xC4,0xA3,0x31,0xDE,0x49,0x9C,0x5D,0x25,0x15,0x48,0x17,0x1D,0xD0,0x1F,0xC8,0xE4,0xD9,0x52,0xCA,0x42,0x54,0x29,0xD5,0x4A,0x78,0x71,0x25,0x53,0x19,0x40,0x26,0xCD,0xDB,0xAF,0x2A,0x03,0xEA,0xA6,0xF2,0x87,0xBE,0x5A,0xE3,0xA1,0x52,0xAD,0x83,0x8A,0x67,0x1B,0xA7,0xBA,0xEB,0x0A,0x98,0x70,0x3F,0xFB,0x8B,0xA4,0x71,0x05,0x7D,0xCA,0xD8,0xEF,0xFF,0xAA,0x00,0x69,0xD7,0x76,0x01,0xD8,0xF8,0x56,0xCB,0x74,0x03,0xD8,0xF0,0x7E,0x72,0xEE,0xEA,0x7E,0xB2,0x50,0xCA,0xE7,0x73,0xD3,0x1C,0x04,0x8B,0x8D,0xF5,0x3F,0x03,0x58,0x50,0xC1,0x41,0x25,0x50,0xC1,0x45,0x39,0x50,0xC1,0x49,0x29,0x50,0xC1,0x4D,0x10,0xA8,0xE0,0xA8,0x18,0x54,0x70,0xD5,0x09,0x6A,0x58,0x43,0x86,0x15,0x39,0x31,0x34,0x84,0xD6,0x1B,0xCF,0xEE,0x22,0x78,0x86,0xC0,0x99,0x14,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5721_44x44[386] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x2C,0x00,0x00,0x00,0x2C,0x08,0x06,0x00,0x00,0x00,0x1E,0x84,0x5A,0x01,0x00,0x00,0x01,0x49,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0x99,0xD1,0x0D,0x84,0x20,0x0C,0x86,0x1D,0xC1,0x11,0x1C,0x81,0x11,0x6E,0x84,0x1B,0x81,0x11,0x6E,0x04,0x37,0x70,0x04,0x47,0x70,0x04,0x46,0x60,0x84,0x1B,0xC1,0x11,0xB8,0x9A,0x90,0x9C,0x69,0x0A,0x14,0x4F,0x43,0x9B,0xB3,0x09,0x0F,0x1A,0xD1,0x4F,0xF8,0x69,0x69,0xE9,0xBA,0xDB,0xBE,0x16,0x42,0xE8,0xA1,0x59,0x4D,0xB0,0x1E,0x5A,0x50,0x05,0x2B,0x1E,0x18,0xC3,0x8A,0x06,0xA6,0x60,0xC5,0x02,0xA7,0x60,0x45,0x02,0x03,0xD3,0x90,0x82,0x15,0x07,0x0C,0x3C,0x06,0xDA,0x1A,0x32,0xC6,0x78,0xC7,0x18,0x7F,0xD8,0x34,0x87,0x2D,0x01,0x47,0x29,0xED,0xDF,0x61,0x9B,0xC2,0x32,0x80,0x5F,0x44,0x17,0xDB,0x0C,0x96,0x39,0xC2,0xCB,0x65,0xD0,0xB5,0xB0,0xDC,0x45,0x07,0x8F,0x4D,0xA8,0xDB,0x9A,0xD4,0x74,0x66,0x85,0xFB,0x5F,0x61,0x6B,0xBC,0x04,0x01,0xED,0x53,0x0F,0xB2,0x3E,0x06,0x97,0x2E,0x1C,0xB0,0xCA,0x19,0x5C,0x8A,0xD2,0xE0,0x7C,0x2C,0x6A,0x2D,0x9C,0x01,0x0C,0xB7,0x1E,0xA9,0x29,0x27,0xBC,0xC6,0x5B,0x02,0xB0,0xCB,0xE9,0x34,0xFA,0xE5,0xBD,0x99,0xA3,0x92,0x38,0x0B,0x38,0x3B,0x82,0xC4,0xE0,0x4C,0xAD,0x81,0x4D,0x49,0xA7,0x48,0xCB,0xAE,0x29,0x30,0x31,0xED,0xBE,0x14,0x50,0x24,0x00,0xF7,0x8C,0x85,0x29,0x07,0x18,0xBB,0xC9,0x1B,0xF8,0x22,0x60,0x3D,0x92,0xD8,0x3C,0x43,0xD2,0x0B,0x48,0x5B,0x74,0x31,0x43,0x59,0x0B,0x6E,0x6D,0x16,0xE3,0xD6,0xB6,0x60,0x51,0x70,0x69,0x38,0x3C,0x8F,0xAD,0x81,0x4B,0xA1,0xD9,0x4A,0x0B,0xCD,0x35,0x9B,0x1F,0x27,0x7D,0x7B,0x39,0xA3,0xEE,0x4F,0xC9,0x1B,0x78,0x2C,0x05,0x27,0x39,0x45,0xB2,0x44,0x8A,0x34,0x88,0x4B,0x42,0x13,0xA9,0x11,0x2D,0x85,0xBF,0x49,0xF3,0x55,0x16,0x52,0x54,0x96,0xAA,0x10,0xB4,0x8E,0x62,0xA0,0xCA,0x72,0xAB,0xCA,0x82,0xB6,0xCA,0x23,0x03,0x95,0x87,0x32,0x2A,0x8F,0xBD,0x54,0x1E,0x2C,0x5E,0x65,0x1F,0x2C,0xC3,0x5B,0xE5,0xC9,0xDD,0x3A,0xDB,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5721_32x32[305] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x20,0x00,0x00,0x00,0x20,0x08,0x06,0x00,0x00,0x00,0x73,0x7A,0x7A,0xF4,0x00,0x00,0x00,0xF8,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0x57,0x01,0x0D,0x03,0x21,0x0C,0x44,0xC2,0x4B,0x40,0x02,0x12,0x26,0x01,0x09,0x93,0x30,0x09,0xEF,0xE0,0x25,0xBC,0x84,0x49,0x98,0x84,0x97,0xF0,0x12,0x90,0xC0,0x4A,0x02,0x49,0xD3,0x40,0xC3,0xF2,0x29,0x25,0xDB,0x9A,0x34,0xF9,0x50,0xBE,0x77,0x29,0xA5,0x2D,0xC6,0xFC,0xE5,0xA2,0xC4,0x18,0x37,0x4D,0xF0,0x1D,0x34,0xAA,0x82,0xAB,0x10,0xC0,0xE0,0xC3,0x09,0x50,0xF0,0x16,0x01,0x58,0xBE,0x81,0x2E,0xE2,0xE0,0x0C,0x81,0x13,0x34,0x80,0x3A,0x51,0xF0,0x1A,0x81,0x04,0x8A,0xCC,0xD7,0x49,0x70,0xE0,0x4C,0x04,0xEE,0x19,0xBC,0x90,0xB0,0x1C,0x40,0x20,0x3E,0x43,0x2F,0x38,0x97,0x84,0x60,0xF2,0x68,0xDB,0x93,0x23,0x50,0x75,0x9A,0x92,0x28,0x76,0x08,0xF1,0x75,0xE0,0x90,0xC3,0xF7,0x8A,0xB6,0x3A,0x51,0x02,0x39,0xEC,0x25,0xE4,0x0B,0xF2,0x51,0x22,0xBC,0x7F,0x44,0xA0,0x65,0x63,0xF6,0x56,0xC1,0x52,0xB9,0xCE,0x6B,0xA7,0x28,0x01,0x72,0xEE,0xA1,0x96,0x0B,0xE2,0x04,0xF0,0x3F,0xA4,0x28,0xFD,0x08,0x01,0x04,0x16,0x86,0x13,0xC8,0x49,0x78,0xA8,0x25,0x21,0xB9,0x86,0x96,0xF4,0x05,0xF9,0x6B,0xD8,0x28,0x44,0x8F,0x9E,0x42,0x24,0x55,0x8A,0x1D,0xF2,0xFD,0x1A,0xDD,0x8C,0x5C,0x77,0x33,0x12,0x6A,0xC7,0x38,0xAA,0x5E,0x73,0x20,0xF1,0xE2,0x53,0x11,0x33,0x92,0x59,0x23,0x21,0xAA,0x43,0xE9,0x14,0x63,0xF9,0x14,0x0F,0x93,0x29,0x9E,0x66,0x5F,0x21,0x6F,0x44,0xE8,0x2D,0xD5,0x58,0x7F,0xDC,0xA0,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const Win81IconFrame kWin81Frames_5721[3] = {{57, 57, 491, kWin81Png_5721_57x57}, {44, 44, 386, kWin81Png_5721_44x44}, {32, 32, 305, kWin81Png_5721_32x32}};
static const uint8_t kWin81Png_5723_57x57[395] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x39,0x00,0x00,0x00,0x39,0x08,0x06,0x00,0x00,0x00,0x8C,0x18,0x83,0x85,0x00,0x00,0x01,0x52,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xDA,0xE1,0x0D,0x83,0x20,0x10,0x05,0x60,0x46,0xE8,0x08,0x1D,0xC1,0x51,0x3A,0x82,0x23,0x74,0x04,0x47,0xE8,0x08,0x8C,0xE2,0x08,0x8C,0xE0,0x08,0x6E,0x40,0x31,0xA1,0x89,0x51,0x44,0x0E,0xA5,0xE1,0x1E,0xF7,0x12,0xFF,0xA8,0x34,0x7C,0x56,0xED,0x01,0x55,0x4A,0x22,0x91,0xC4,0x62,0xAD,0x7D,0xB8,0x6D,0x74,0x9B,0x46,0x06,0x1A,0xEB,0x03,0x0F,0x84,0x43,0x86,0x80,0x50,0xC8,0x23,0x20,0x0C,0xD2,0x39,0xBA,0x23,0x20,0x04,0xD2,0x03,0x67,0x1B,0x09,0x3C,0x90,0x35,0x32,0x15,0xC8,0x16,0x49,0x01,0xB2,0x44,0x52,0x81,0xEC,0x90,0x39,0x40,0x56,0x48,0xD7,0xD7,0xDE,0x66,0x06,0x1E,0xF8,0x77,0xE4,0xC9,0xED,0xB6,0xEC,0xEF,0x0E,0x2A,0x19,0xCB,0x09,0x79,0xF6,0x3C,0xCD,0x81,0x36,0x43,0x29,0xA4,0xBF,0x80,0xEF,0x4C,0xCB,0x7B,0x69,0x1F,0x3A,0x40,0xEE,0x90,0xDB,0x35,0x95,0x40,0x6E,0x6A,0x5D,0x4D,0x04,0x6A,0xDF,0xCE,0xEC,0xA0,0x99,0x48,0x5B,0x08,0xB9,0xAD,0x75,0x35,0x11,0xF8,0x8B,0xA9,0x19,0xA9,0x03,0xA7,0x6A,0x22,0x70,0xDF,0xA6,0x26,0x24,0x15,0x9A,0x7C,0x6E,0x6D,0xC8,0xD4,0xCE,0x93,0xBE,0xF5,0x1A,0x91,0x67,0x08,0xF2,0x6D,0x5D,0x2B,0x32,0x82,0x99,0xA8,0xCF,0x6D,0xD5,0xC8,0x08,0x94,0xF6,0x06,0xAE,0x1D,0x79,0x02,0xD5,0xA9,0x1F,0x20,0x48,0xB9,0x5D,0xE5,0xC5,0x23,0x3F,0x21,0x6D,0x17,0x03,0xF0,0x65,0x5D,0x13,0x05,0x7A,0x2B,0x43,0xAD,0x3B,0x06,0xCD,0xE3,0x5D,0x83,0xE6,0xB9,0xE0,0x33,0x79,0x65,0xFA,0xA3,0xBF,0x73,0x8E,0xE7,0xC3,0x6D,0x22,0x2B,0x67,0xB6,0xEE,0xC9,0x0A,0x79,0xE1,0xE2,0x0C,0xF0,0xC8,0x26,0x66,0xD0,0xAF,0x42,0x39,0xAE,0x6A,0xF5,0xF0,0xC8,0x1C,0x28,0xE7,0x95,0xE6,0x17,0xF4,0x4A,0x33,0x75,0xBD,0x52,0x71,0x0F,0xFC,0xBF,0x3F,0x52,0xA1,0x0A,0x25,0x31,0xA8,0x42,0x8A,0x2F,0x01,0x0D,0x34,0x32,0x30,0x84,0xC2,0x44,0x86,0xA0,0x0A,0x35,0x2B,0xA8,0x56,0x12,0x89,0x64,0x9D,0x2F,0xFA,0x51,0x36,0x7B,0x20,0x91,0x02,0x8C,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5723_44x44[319] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x2C,0x00,0x00,0x00,0x2C,0x08,0x06,0x00,0x00,0x00,0x1E,0x84,0x5A,0x01,0x00,0x00,0x01,0x06,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xD9,0xDB,0x0D,0xC2,0x30,0x0C,0x05,0xD0,0x8C,0xC0,0x28,0x8C,0x94,0x51,0x18,0xC5,0x23,0x30,0x42,0x47,0xC8,0x08,0x19,0x81,0x0D,0x8C,0x8B,0x10,0x44,0x15,0x79,0x99,0x94,0xF8,0x8A,0x5A,0xEA,0x47,0xD5,0x8F,0x1E,0x25,0xAE,0xEB,0xBA,0xCE,0x1D,0xF1,0x0E,0x66,0x3E,0x41,0x61,0xE5,0x08,0x72,0xDC,0x90,0xB0,0x8F,0xB0,0x8E,0x3D,0xAF,0xAB,0xCA,0x49,0x40,0x61,0xCD,0x82,0x73,0x58,0x93,0x60,0x31,0xF9,0x1C,0xD6,0x1C,0xF8,0x89,0x2D,0x06,0x14,0xD6,0x0C,0x58,0x1C,0x17,0x6E,0x0C,0x0B,0x58,0xE2,0x8E,0x80,0xC2,0xEE,0x02,0x2E,0xE4,0xA2,0xD7,0xE4,0xEC,0x2F,0xC0,0x4D,0x37,0x93,0xD3,0x65,0x04,0x38,0x79,0x75,0x53,0xC7,0xAE,0x86,0x57,0x33,0xD5,0x01,0xE6,0x41,0xE0,0x90,0x5C,0xA6,0x8E,0x14,0x0C,0xB3,0xC0,0xDB,0xE7,0x80,0x1A,0x9F,0x17,0x9A,0x02,0x6E,0x41,0x17,0xAF,0xCF,0x00,0x97,0x50,0xD5,0x1D,0x98,0x05,0xCE,0xE0,0x62,0x35,0x5D,0x66,0x82,0x2B,0xB5,0x9D,0xBE,0x2D,0x6B,0xBC,0x57,0x1D,0xFE,0xB0,0xB2,0x71,0x44,0x1D,0x3E,0x56,0x18,0x2A,0x87,0xA1,0xAA,0x04,0x54,0x1D,0x86,0x7B,0xD3,0x21,0xF6,0x12,0x9A,0x6E,0x6D,0xD1,0x74,0x6B,0xD1,0x4A,0x3F,0x8C,0xD5,0xC0,0x6B,0x67,0x66,0x28,0xDF,0x74,0x2B,0xFA,0x0A,0x03,0xD6,0x7C,0x8C,0x5A,0x1A,0xA4,0x10,0x14,0x18,0x6E,0x54,0xD5,0x8A,0xB6,0x3A,0x6E,0xF5,0x30,0xE3,0x56,0xC8,0x81,0x36,0xE4,0x2F,0x83,0x0D,0x3A,0xC0,0x80,0xE1,0x7E,0x7B,0xA5,0x68,0xF7,0xEF,0x71,0x07,0xC5,0x4B,0x76,0x62,0x47,0xDC,0xE3,0x2D,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5723_32x32[259] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x20,0x00,0x00,0x00,0x20,0x08,0x06,0x00,0x00,0x00,0x73,0x7A,0x7A,0xF4,0x00,0x00,0x00,0xCA,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0x97,0xDB,0x0D,0x80,0x20,0x0C,0x45,0x19,0xC1,0x11,0x1C,0x81,0x91,0x3A,0x92,0x23,0x30,0x92,0xA3,0xB8,0x41,0x05,0x83,0x09,0xC1,0x56,0x14,0x79,0x34,0xC4,0x26,0x7C,0xC8,0xA3,0xF7,0x50,0xB5,0x14,0xA5,0x7E,0xFB,0x60,0x88,0x38,0xD9,0x06,0x3D,0xC5,0x57,0xDB,0xB0,0xAB,0x78,0x73,0x80,0x58,0xBC,0x29,0x00,0x25,0xDE,0x0C,0x80,0x13,0x6F,0x02,0x70,0x27,0x5E,0x1D,0x20,0x25,0xCE,0x01,0xD8,0xEE,0x39,0xE5,0x37,0x7C,0x30,0x91,0x4F,0x13,0x8C,0x2D,0x98,0x30,0xC2,0xB9,0xF3,0xB7,0xD9,0xA6,0x19,0x71,0xED,0xC7,0xE1,0xEC,0x60,0x9D,0xFA,0x89,0x8F,0x01,0xDC,0xCE,0x83,0x35,0x17,0x88,0x40,0xFC,0x18,0x7F,0x02,0x80,0x19,0x11,0xD0,0x14,0x04,0xD7,0x5F,0x1C,0x80,0x11,0x03,0x36,0x32,0x35,0x00,0x08,0x08,0xE4,0x5E,0x4B,0x35,0x00,0xBF,0x1E,0xA2,0xE9,0x40,0x4D,0x1A,0x2F,0x02,0x5D,0xBF,0x81,0xAE,0x7F,0x81,0xCF,0x9C,0x45,0xF3,0xC0,0x96,0x11,0x01,0x78,0x9B,0x09,0x8B,0xA6,0x62,0x11,0x87,0xD1,0x38,0xC7,0xB1,0x88,0x82,0x44,0x44,0x49,0x26,0xA2,0x28,0x15,0x51,0x96,0x8B,0xB8,0x98,0x88,0xB8,0x9A,0x0D,0x63,0x3B,0x55,0xE5,0x2C,0x14,0x23,0xDB,0xDC,0x99,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const Win81IconFrame kWin81Frames_5723[3] = {{57, 57, 395, kWin81Png_5723_57x57}, {44, 44, 319, kWin81Png_5723_44x44}, {32, 32, 259, kWin81Png_5723_32x32}};
static const uint8_t kWin81Png_5725_57x57[253] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x39,0x00,0x00,0x00,0x39,0x08,0x06,0x00,0x00,0x00,0x8C,0x18,0x83,0x85,0x00,0x00,0x00,0xC4,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xDA,0xC1,0x0D,0x83,0x30,0x0C,0x40,0x51,0x8F,0xC1,0x3A,0x1D,0x81,0x55,0x3A,0x02,0x8B,0xA7,0xA8,0x27,0x54,0x51,0x9A,0x04,0x44,0xE5,0x9F,0xFF,0x25,0x2E,0x9C,0xF2,0xAE,0xB6,0x23,0xCC,0x6E,0xA9,0x94,0x32,0xD1,0x81,0xF3,0xFA,0x2D,0x78,0x20,0x16,0xB9,0x05,0x22,0x91,0x9F,0x40,0x1C,0x72,0x0F,0x88,0x42,0x7E,0x03,0x62,0x90,0x47,0x40,0x04,0xF2,0x17,0x30,0x3D,0xB2,0x06,0x98,0x1A,0x59,0x0B,0x4C,0x8B,0x6C,0x01,0xA6,0x44,0xB6,0x02,0xD3,0x21,0x7B,0x80,0xA9,0x90,0xBD,0xC0,0xDB,0x91,0x15,0x0F,0x9D,0xAF,0x06,0xFE,0x03,0xD9,0xFC,0xA0,0xF5,0xDF,0xE3,0x0C,0x30,0x0B,0xF2,0x39,0x02,0x72,0x11,0x29,0x52,0xA4,0x48,0x91,0x22,0x45,0x8A,0x14,0x29,0x52,0xA4,0x48,0x91,0x22,0x45,0x0E,0x3C,0x19,0x48,0x37,0xE3,0xE1,0x4F,0xEB,0x86,0x98,0xBB,0x3A,0x41,0x77,0x17,0x32,0xD8,0x56,0xAB,0x07,0x1A,0x99,0xC3,0x6F,0x9A,0x5B,0xA0,0x41,0x08,0x7F,0xFD,0x51,0x03,0x0D,0x52,0xF8,0x8B,0xAC,0x23,0x68,0x10,0xC3,0x5F,0x49,0xEE,0x41,0x83,0x1C,0xFE,0x72,0x79,0x03,0x9D,0xC2,0xEC,0xDD,0x0B,0x63,0xF7,0x63,0x6A,0xF6,0xED,0xD0,0xD5,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5725_44x44[226] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x2C,0x00,0x00,0x00,0x2C,0x08,0x06,0x00,0x00,0x00,0x1E,0x84,0x5A,0x01,0x00,0x00,0x00,0xA9,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xD9,0x21,0x0E,0xC0,0x20,0x0C,0x05,0xD0,0xCA,0x1D,0x61,0x57,0xE1,0x3A,0x93,0xC8,0xC9,0x49,0x2E,0xCE,0x2A,0xA6,0x96,0x01,0x25,0x0B,0xA1,0x9F,0xFC,0x26,0x15,0x28,0x9E,0x40,0xD0,0x5F,0x11,0x96,0xAD,0x72,0xCE,0x9B,0x76,0x40,0xC2,0x46,0xED,0x04,0x85,0x75,0x0F,0x7E,0x63,0x5D,0x83,0xBF,0xB0,0x6E,0xC1,0x25,0xAC,0x4B,0x70,0x0D,0xEB,0x0E,0xDC,0xC2,0xBA,0x02,0x5B,0xB0,0x6E,0xC0,0x0A,0xD9,0xB5,0xCF,0x16,0xD6,0x05,0xF8,0xC1,0x5E,0x16,0xEC,0x74,0x70,0x2F,0x76,0x08,0xB8,0xF2,0x0E,0xE3,0x5F,0xEC,0x28,0xB0,0xE9,0x32,0x3D,0x1F,0xBD,0xD8,0xD9,0xE0,0x44,0x30,0xC1,0x04,0x13,0x4C,0x30,0xC1,0x04,0x13,0x4C,0x30,0xBF,0x97,0xAB,0x7D,0xE0,0xE1,0x46,0xA4,0xA5,0x87,0x50,0xC8,0x31,0x1F,0x32,0x48,0x81,0x8C,0xAA,0x20,0xC3,0x40,0xC8,0xB8,0x15,0x32,0xD0,0x86,0x5C,0x19,0x94,0xD0,0x82,0x50,0x50,0x6B,0xAF,0x17,0x3A,0xC8,0xEA,0x75,0x03,0xAD,0xC5,0x90,0x56,0xAB,0xCE,0x20,0x57,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5725_32x32[179] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x20,0x00,0x00,0x00,0x20,0x08,0x06,0x00,0x00,0x00,0x73,0x7A,0x7A,0xF4,0x00,0x00,0x00,0x7A,0x49,0x44,0x41,0x54,0x78,0xDA,0x63,0x60,0x18,0x05,0x34,0x00,0xFF,0xFF,0xFF,0xF7,0x1C,0x48,0xCB,0x03,0x81,0xB8,0x69,0x40,0x2D,0x1F,0x10,0x07,0x20,0x5B,0x4E,0x77,0x07,0xA0,0x5B,0x4E,0x57,0x07,0x60,0xB3,0x9C,0x6E,0x0E,0xC0,0x65,0x39,0x5D,0x1C,0x80,0xCF,0x72,0xAA,0x38,0x00,0x68,0x48,0x15,0x9A,0xA1,0x55,0xC4,0x5A,0x4E,0x2D,0x07,0x60,0x35,0x14,0x48,0x73,0x10,0xB2,0x7C,0x78,0x3B,0x00,0x97,0xDC,0xA8,0x03,0x46,0x1D,0x30,0xEA,0x80,0x61,0xE9,0x80,0x81,0x2D,0x8A,0x07,0xBC,0x32,0x1A,0xF4,0xD5,0xF1,0xA0,0x68,0x90,0x0C,0x8A,0x26,0xD9,0xA0,0x68,0x94,0x0E,0x8A,0x66,0xF9,0xA0,0xE8,0x98,0x0C,0x8A,0xAE,0xD9,0x90,0x03,0x00,0x88,0x5E,0x49,0xA6,0x22,0x7A,0x6A,0x4C,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const Win81IconFrame kWin81Frames_5725[3] = {{57, 57, 253, kWin81Png_5725_57x57}, {44, 44, 226, kWin81Png_5725_44x44}, {32, 32, 179, kWin81Png_5725_32x32}};
static const uint8_t kWin81Png_5743_57x57[570] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x39,0x00,0x00,0x00,0x39,0x08,0x06,0x00,0x00,0x00,0x8C,0x18,0x83,0x85,0x00,0x00,0x02,0x01,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0x5B,0xE1,0xB1,0x83,0x20,0x0C,0x76,0x84,0x8E,0xE0,0x08,0x8E,0xE0,0x08,0x8E,0xC0,0x08,0x8E,0xC0,0x06,0x6F,0x04,0x46,0x70,0x04,0x47,0x60,0x04,0x47,0x60,0x04,0x2A,0xBD,0xF4,0x8E,0xE7,0x13,0x28,0x02,0x92,0x86,0x97,0x3B,0x7F,0xF4,0x0E,0x69,0xBE,0x84,0x7C,0x09,0x10,0xBB,0xEE,0x26,0xD1,0x5A,0x73,0xFD,0x5B,0x78,0x47,0x4D,0x76,0x50,0xEB,0x01,0xE4,0x4A,0x11,0xA4,0x3A,0x80,0x54,0xD4,0x00,0xF6,0xFA,0x5C,0x7A,0x4A,0x20,0x27,0x07,0xC8,0x89,0x12,0x48,0xEE,0x00,0xC9,0x29,0x93,0x0E,0x2E,0xF2,0xD9,0x15,0x79,0xEC,0x8F,0x4C,0xB1,0xFA,0xFE,0xEE,0x0C,0xDE,0x1C,0xAD,0xC7,0xFC,0x9E,0x13,0x74,0xFA,0x01,0x32,0x1B,0x72,0x01,0x7C,0x8B,0x4C,0x9E,0x34,0xDD,0xE8,0xC6,0x40,0x9B,0xCD,0xD2,0x49,0x3A,0x1D,0x00,0x56,0x8D,0x25,0xCB,0x7B,0x67,0xA2,0x4A,0x10,0xC6,0xAD,0x5E,0x3D,0xF1,0x5E,0x5E,0xA3,0x7B,0xBC,0xF9,0x02,0x7A,0x13,0xC8,0xB2,0x3A,0x18,0x6F,0x39,0x26,0x17,0x66,0x09,0xDD,0xB8,0x5C,0x85,0x43,0x8F,0x21,0xD7,0x1F,0x1C,0x97,0xAD,0xA8,0x44,0x3A,0xA2,0x28,0x37,0x58,0x4B,0x46,0x44,0xBC,0x33,0x81,0x62,0xD2,0x13,0xD7,0x22,0xA6,0xF2,0xB1,0x80,0xCA,0x12,0x56,0x1C,0x40,0xA9,0xC7,0x07,0x63,0x59,0x80,0x28,0xCE,0xC4,0x8C,0x67,0x11,0x06,0xAF,0x93,0xCA,0xA0,0x10,0x97,0x3A,0x4D,0x24,0xDA,0xC2,0x1D,0x68,0x5E,0xE9,0x3C,0xA2,0x6A,0x17,0x1D,0x31,0x0C,0x9C,0x2A,0x23,0xA6,0xBD,0x62,0xC8,0x83,0x02,0xE2,0xD4,0xAE,0x5D,0x99,0x27,0x2D,0xD8,0x1E,0xED,0x31,0x80,0xF4,0xC5,0xE0,0x12,0x52,0x12,0x8C,0xB4,0xD4,0x2E,0x38,0x42,0x2C,0xEA,0x12,0x56,0x6B,0xAE,0xDC,0x20,0xB7,0x9C,0x4A,0x79,0x80,0x6E,0xD8,0x8E,0x34,0x96,0xC4,0x79,0x17,0x34,0x47,0x25,0x1E,0xD2,0xE8,0x33,0x10,0xD9,0x29,0x79,0xE5,0x64,0xCA,0x09,0x6A,0xD5,0xD5,0xB7,0x73,0x77,0x10,0x8E,0x28,0x68,0x40,0x19,0xA8,0xAD,0x57,0xD8,0x6F,0xB2,0x3F,0x39,0xD6,0x1A,0xA0,0x62,0xF6,0x69,0x25,0x09,0xC2,0x15,0x9B,0x17,0x62,0xF9,0x05,0xBC,0xBB,0x9A,0x8C,0x4B,0x26,0x6F,0xC8,0xA3,0x31,0x20,0x47,0x1F,0x88,0x4B,0x20,0x3D,0x71,0x43,0x07,0xE4,0x37,0x7A,0x92,0x6A,0x4C,0x2A,0xC0,0xC5,0x43,0xEC,0xCA,0xBE,0x84,0x5D,0xD9,0x1B,0x10,0xE8,0xDF,0xB7,0x9D,0x27,0xFF,0x2B,0x9E,0x16,0x6B,0xD7,0x66,0x76,0x21,0x4D,0xEC,0x27,0x9B,0x39,0x19,0xF8,0x24,0x19,0x27,0x08,0xCA,0xC3,0x2C,0xBA,0xA7,0x75,0x64,0xCE,0x5D,0x9B,0x38,0x41,0x27,0x7F,0x17,0x42,0xFE,0x56,0xAB,0x89,0xFB,0x49,0x24,0x37,0xCD,0x6B,0x31,0x1D,0x10,0xF5,0x0C,0x0C,0x01,0x63,0xF3,0x12,0x5E,0xE4,0x95,0x62,0x92,0x97,0xE8,0xFE,0xC0,0xD8,0xC7,0x73,0xF4,0x6A,0xD6,0x86,0x25,0x9E,0x30,0xC7,0xEC,0xA8,0x5D,0xE7,0x44,0xAF,0xE2,0xA9,0x8C,0xD0,0xF7,0xD6,0x15,0x8E,0x25,0x4E,0x09,0x64,0x13,0xFD,0xAE,0xF4,0x3B,0x97,0x01,0x28,0xED,0x1E,0x74,0x07,0xF9,0x90,0xFC,0x9A,0xA0,0xDA,0x77,0x21,0x4F,0x20,0x1F,0xF9,0x84,0xA0,0x26,0x9F,0xE2,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5743_44x44[455] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x2C,0x00,0x00,0x00,0x2C,0x08,0x06,0x00,0x00,0x00,0x1E,0x84,0x5A,0x01,0x00,0x00,0x01,0x8E,0x49,0x44,0x41,0x54,0x78,0xDA,0xD5,0x59,0x6D,0x91,0xC4,0x20,0x0C,0xAD,0x84,0x4A,0xA8,0x04,0x24,0x20,0xA1,0x12,0x2A,0x01,0x09,0xEB,0xA0,0x12,0x90,0xB0,0x12,0x2A,0x01,0x09,0x95,0x80,0x04,0x96,0xDE,0xB1,0x73,0x3D,0x36,0xB0,0xE1,0x73,0x48,0x66,0x98,0xFE,0xA0,0xE5,0xBD,0x86,0x24,0x3C,0x60,0x9A,0x2A,0x9B,0x31,0x46,0x9A,0x3F,0x93,0xD3,0xE8,0x66,0x49,0xAA,0x1B,0x61,0x45,0x81,0xF0,0x3F,0x1B,0x9D,0x2C,0x37,0x9F,0xC6,0x47,0x26,0x2C,0x00,0xC2,0xA2,0x17,0xF8,0x6C,0xDB,0x7E,0x3D,0x13,0x09,0x1F,0x5E,0xDB,0x5B,0x62,0xDE,0x3F,0x7C,0x27,0x8F,0xB6,0x6D,0xED,0xE0,0xA0,0xD5,0x61,0x19,0x87,0x3D,0xA7,0x7C,0xBC,0x03,0x53,0xFB,0x4C,0xFE,0x73,0xBC,0x73,0x9E,0x00,0xDE,0x9E,0x3A,0x88,0x06,0x06,0xD1,0x35,0x93,0xC8,0x8E,0xC5,0x22,0x38,0x73,0xCE,0x14,0xF9,0x26,0x1B,0x78,0xF8,0x01,0xE0,0xAC,0xB9,0x83,0xDD,0xA7,0x6A,0x6B,0x18,0xBF,0xDB,0x3D,0xF4,0x4A,0xE3,0x4B,0x7F,0xF3,0xAC,0xAB,0xBF,0xD7,0x92,0x7C,0x02,0xDE,0x3A,0x5D,0x1F,0x43,0x78,0x5A,0x17,0xE7,0x49,0x0C,0xC8,0xF6,0x2D,0xAE,0x74,0x61,0xED,0x7A,0x77,0x89,0x8D,0xD7,0xAB,0x0C,0xA5,0x58,0x97,0x32,0x89,0x49,0xC8,0x54,0x5B,0x7B,0x91,0x5D,0x22,0x9E,0x3D,0xDC,0x6A,0xC7,0x5D,0x13,0x9E,0x7A,0xF3,0x3D,0xBD,0xF4,0x20,0x7C,0xA4,0xD6,0x67,0x47,0x1E,0xFA,0xC9,0xA3,0x35,0x59,0x16,0x20,0xCB,0x0A,0x16,0x09,0xD6,0x92,0xB0,0x2C,0x91,0x8F,0x01,0xF9,0x29,0x4B,0x08,0xBD,0xE3,0xEE,0x11,0xE8,0xF7,0xEB,0xAC,0xCA,0xC0,0xF0,0x63,0xFA,0x8C,0x28,0x3F,0xF1,0xE1,0x10,0xE7,0x35,0x85,0x89,0xAD,0x1A,0x5A,0x17,0xD2,0xCC,0xC8,0x5C,0x51,0x3F,0xB3,0x11,0xCA,0x76,0x24,0x61,0x9E,0x39,0x8B,0x39,0x84,0x7F,0xDF,0xA5,0x48,0x98,0x56,0x48,0x04,0x92,0x6E,0x1B,0x20,0xE9,0x36,0x30,0xE9,0x48,0x97,0xB5,0x4C,0xC0,0x71,0x17,0x0E,0x72,0x4B,0x33,0x42,0xFC,0xA8,0xE1,0xC4,0x0F,0x39,0x79,0x39,0xBC,0x80,0xFF,0x12,0x9B,0xB5,0xB7,0x48,0xAC,0x94,0x2C,0x76,0x13,0xCA,0x86,0xD8,0x84,0x92,0xDA,0xE6,0x93,0x3A,0x48,0x21,0x77,0x54,0x45,0xF5,0x30,0x90,0xCE,0x71,0x6B,0xE5,0x03,0x6D,0xD1,0x12,0x93,0xEE,0x95,0x41,0x45,0x35,0xC7,0xA7,0x91,0x8D,0xD4,0xB5,0x17,0xB0,0xA3,0x20,0x71,0xB1,0xD8,0xF4,0xEA,0xF6,0x05,0x15,0x17,0x51,0x64,0x6B,0xCA,0x05,0x0C,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5743_32x32[351] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x20,0x00,0x00,0x00,0x20,0x08,0x06,0x00,0x00,0x00,0x73,0x7A,0x7A,0xF4,0x00,0x00,0x01,0x26,0x49,0x44,0x41,0x54,0x78,0xDA,0xCD,0x57,0x51,0x15,0x85,0x20,0x0C,0x35,0x02,0x11,0x8C,0x60,0x04,0xA2,0x18,0xC1,0x08,0x36,0x31,0x82,0x11,0x88,0x40,0x04,0x23,0x18,0x61,0x3E,0xDE,0x99,0x3E,0xE4,0x81,0x0C,0x05,0xC7,0xCE,0xF1,0x47,0x91,0xDD,0xDD,0xDD,0x8D,0xD1,0x34,0x37,0x0D,0x00,0x24,0xFC,0x4C,0x36,0x6F,0xDB,0xC7,0xE9,0x60,0x01,0x18,0x38,0x00,0x4C,0x16,0x80,0x29,0xF7,0xE6,0x82,0xB0,0x46,0x5B,0x00,0x74,0x8E,0x3D,0xF7,0x85,0x3D,0x6E,0x3A,0x12,0x34,0x70,0x3C,0x91,0xB5,0x23,0xEE,0xD9,0x47,0x51,0xC2,0xD9,0x4C,0x94,0xDD,0x03,0x26,0x3B,0x87,0x29,0x88,0x32,0x61,0xA1,0x25,0xD3,0x4B,0x4C,0x53,0x94,0x55,0xDF,0x8F,0x9A,0x9C,0xBB,0x30,0xA3,0x3A,0x39,0x10,0x8B,0x3A,0x11,0xD0,0x88,0x82,0x7F,0x53,0xBE,0x1C,0x5B,0x20,0xBA,0xA7,0x95,0xD1,0x7A,0x28,0xF5,0x99,0x59,0xD3,0xE6,0x2E,0x4B,0xE3,0x7C,0x05,0xBA,0xAD,0x59,0x41,0x78,0x22,0x5F,0x30,0x15,0x7B,0x19,0xF6,0xF8,0x2E,0x8B,0x78,0x43,0x7D,0xE1,0xE8,0x7A,0x01,0x6D,0x08,0xA7,0x3B,0xC6,0xEB,0x9E,0x08,0x40,0x39,0x91,0x8B,0x88,0xEA,0x6D,0x26,0x14,0xF5,0x54,0x33,0xB5,0x3F,0xE3,0xCF,0xD2,0xF9,0x9E,0x14,0x91,0xCB,0x98,0xC7,0xD7,0x82,0xBE,0xC6,0xAF,0x2F,0x8F,0x80,0xE4,0x45,0x67,0x94,0xC4,0x80,0xAE,0x00,0x9C,0xAC,0x0A,0x00,0x12,0xCF,0xF6,0x09,0xD5,0x5E,0x3A,0x05,0x1A,0x7D,0x0D,0xA4,0x41,0xA6,0xB8,0x08,0xAB,0x2F,0x43,0xF6,0x46,0x54,0x45,0x2B,0x7E,0xFD,0x30,0x62,0x3F,0x8E,0x59,0x07,0x12,0xD6,0x91,0xAC,0x96,0xA1,0x94,0x6F,0x2C,0x4F,0x8C,0x6E,0x29,0x72,0x31,0x49,0x00,0x30,0x17,0xBB,0x9A,0xDD,0x10,0x2B,0xCB,0xE5,0x34,0xCB,0xF5,0x7C,0x03,0x3A,0xBB,0xEF,0x76,0xE8,0xDC,0x73,0xFC,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const Win81IconFrame kWin81Frames_5743[3] = {{57, 57, 570, kWin81Png_5743_57x57}, {44, 44, 455, kWin81Png_5743_44x44}, {32, 32, 351, kWin81Png_5743_32x32}};
static const uint8_t kWin81Png_5749_57x57[554] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x39,0x00,0x00,0x00,0x39,0x08,0x06,0x00,0x00,0x00,0x8C,0x18,0x83,0x85,0x00,0x00,0x01,0xF1,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0x9B,0x2D,0xD3,0x84,0x20,0x10,0x80,0x8D,0x46,0xA3,0xD5,0x48,0x24,0x5E,0x34,0x1A,0x8D,0x56,0x23,0x91,0x68,0xF4,0x8F,0x7B,0xF0,0xDE,0x3A,0xC3,0x78,0x80,0x28,0x20,0xBC,0xCB,0x39,0xB3,0xE1,0xE6,0x14,0xF7,0x59,0xDC,0x0F,0x70,0xAD,0xAA,0x87,0x8E,0x6D,0xDB,0x06,0x21,0xAB,0x22,0x7D,0x85,0xED,0x10,0x50,0xF3,0x01,0x72,0xC2,0x08,0xB9,0x1E,0x84,0x63,0x03,0x6C,0x35,0x90,0x52,0x6A,0x4C,0x90,0xD4,0x00,0xD9,0x61,0x82,0x1C,0x0C,0x90,0x3D,0xE6,0xA0,0x93,0x57,0xF0,0x01,0x7F,0x5A,0x7C,0xAC,0x2E,0xAF,0x15,0xF2,0x92,0x8F,0xA7,0x22,0xF2,0x37,0xBD,0x39,0x5E,0x0D,0x4F,0x87,0xD4,0xAB,0x0D,0x05,0xB8,0x5B,0x9E,0x79,0x0F,0xEA,0x6F,0x74,0x69,0x20,0xAE,0xE8,0xE4,0x07,0x7A,0x00,0x4C,0xEA,0x4B,0xCA,0xEC,0xE9,0xF4,0x59,0x62,0x04,0x8C,0x47,0x67,0x55,0x33,0x7B,0xE1,0x8C,0x0E,0xD6,0xB3,0x0D,0xCE,0x1E,0x82,0x64,0x51,0x75,0x00,0x2B,0xEA,0x06,0x1F,0x1F,0x7E,0x5C,0x47,0x83,0x1E,0x6D,0xA8,0x1B,0x0C,0x29,0x01,0x2D,0xA0,0x7D,0x68,0xA7,0xE7,0x57,0x01,0xC5,0xB9,0x04,0x14,0x63,0x16,0xBF,0x96,0xFF,0x93,0x1B,0xA0,0x2C,0x96,0xF3,0x33,0xC7,0x73,0xE9,0x89,0x2F,0xEB,0x84,0xBB,0xE6,0xCD,0xA4,0xA9,0x4C,0xDC,0xB8,0x39,0x09,0x12,0x2E,0x22,0xAF,0x6F,0x72,0x2D,0xDD,0x3A,0x4B,0x5E,0xBD,0x2A,0x4B,0xEA,0xA2,0xE3,0xCA,0x52,0xCA,0x57,0xBA,0x5C,0x00,0x1B,0x87,0x19,0x1C,0xC1,0x4F,0xD5,0xDA,0x95,0x5A,0xD2,0x82,0x3A,0xA3,0x4D,0x0E,0x90,0x36,0x1F,0x9C,0xCE,0x94,0x04,0x23,0x4D,0xA9,0x0B,0x8E,0x3B,0x8B,0xE1,0xF5,0xEA,0x0A,0x23,0xE4,0x58,0xA1,0x21,0x79,0x48,0xA5,0x2C,0xA0,0x3C,0x15,0x20,0x89,0xB1,0x10,0xB6,0x3C,0xBA,0x24,0x05,0xA4,0x29,0x68,0x34,0x01,0x02,0x59,0xBC,0x5A,0x19,0x52,0x01,0x85,0x5A,0x75,0xB6,0xD5,0x86,0x86,0x80,0x33,0x46,0x34,0x20,0x3B,0xD9,0x79,0x98,0x41,0x6F,0xFA,0x95,0x63,0x15,0xA0,0x4B,0xBE,0x15,0x33,0x40,0x98,0x7C,0xD3,0x72,0xFE,0xCB,0xA0,0xCF,0x1F,0x78,0x75,0x37,0x19,0xC7,0x4C,0xDE,0xA6,0xE5,0xDD,0x8D,0xE5,0xE0,0xE7,0xBA,0x1F,0x24,0x22,0xC8,0xDD,0x69,0x17,0x64,0x3E,0xC9,0x21,0x1D,0xF5,0xBA,0xF0,0x4D,0x14,0x70,0xFA,0x4F,0xA2,0x2B,0xDD,0x81,0x60,0x56,0xEB,0xB2,0xF3,0xE4,0xAF,0xE2,0x29,0xB1,0x76,0x2D,0x66,0x15,0x52,0xC4,0x7A,0xB2,0x98,0x9D,0x01,0x97,0x64,0xEC,0x21,0x59,0x6E,0x66,0xE1,0xDD,0xAD,0x43,0xB3,0xEF,0x8A,0x7E,0x07,0xBD,0x88,0x77,0x21,0xE8,0xDF,0x6A,0xA1,0x7F,0x3F,0x59,0xC4,0x9B,0xE6,0x52,0x7A,0x06,0x8A,0xE8,0xFE,0xC0,0xDF,0xC7,0x73,0x00,0xF5,0xED,0xC8,0xD2,0xD5,0xAE,0xE9,0x3B,0xB2,0x02,0x5A,0x3F,0xEF,0xDE,0xBA,0x48,0x79,0x16,0x65,0x97,0x64,0x11,0xFD,0xAE,0xF8,0x3B,0x97,0x0D,0xFB,0xB4,0xB8,0x7A,0xD0,0x0D,0xC1,0x07,0xE5,0xD7,0x04,0xC9,0xBE,0x0B,0x79,0x03,0x62,0x0B,0x9D,0xAF,0x92,0xD0,0x4C,0x13,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5749_44x44[505] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x2C,0x00,0x00,0x00,0x2C,0x08,0x06,0x00,0x00,0x00,0x1E,0x84,0x5A,0x01,0x00,0x00,0x01,0xC0,0x49,0x44,0x41,0x54,0x78,0xDA,0xDD,0x59,0xBB,0x92,0x85,0x20,0x0C,0xB5,0xA4,0xB4,0xA4,0xA5,0xA4,0xA4,0xB4,0xB4,0xA4,0xA4,0xB4,0xB5,0xB4,0xA4,0xB4,0xF4,0xC7,0x5D,0xDD,0x4D,0xC1,0xB0,0x81,0x4B,0xE4,0xB1,0xB8,0xCE,0x64,0xEE,0x8C,0x57,0xCD,0x21,0x24,0x27,0x0F,0x86,0xA1,0xF0,0x75,0x9E,0xE7,0x72,0xC9,0x01,0xA2,0x87,0xDE,0xAF,0x0B,0xA4,0x75,0x00,0xAF,0xBD,0x83,0x65,0x0E,0xD8,0x6F,0xE9,0x1D,0xB0,0xF0,0x01,0x5F,0xC2,0x7B,0x06,0x3C,0x23,0x80,0x55,0xCB,0xED,0xD5,0xF7,0x2F,0x11,0xF0,0xEA,0x89,0x22,0xBC,0x3F,0x5E,0x62,0x28,0x3A,0x5D,0xB0,0x1B,0x58,0x68,0xBF,0x44,0x36,0x30,0xD0,0x04,0xBA,0x0E,0xD0,0xCD,0x28,0x2F,0x6B,0x64,0x6B,0x17,0xF2,0xCA,0xD3,0xAD,0xBA,0x22,0xFA,0x26,0xAA,0x85,0x77,0xE4,0x23,0x7B,0xC9,0x20,0x82,0x20,0xC5,0xF4,0xD8,0x27,0x6E,0x21,0x91,0x0F,0xCD,0x8D,0x02,0x55,0x94,0xC8,0x5A,0xAA,0xA2,0xFF,0xAA,0x22,0xD9,0xD1,0x71,0x8D,0x39,0x61,0x6B,0x8D,0x97,0xE5,0xDC,0xED,0x35,0x9F,0x5C,0x09,0x2C,0x6D,0xB3,0xE3,0x24,0xA6,0x28,0x12,0x30,0x21,0xB9,0x9F,0x1D,0x63,0xDF,0xAB,0x49,0x43,0x32,0x10,0x30,0x9F,0xA4,0x09,0x4D,0xA6,0x04,0x24,0x55,0x64,0x2B,0xB0,0x63,0xC4,0xB2,0x06,0x16,0x23,0x40,0x24,0xDC,0x0B,0x59,0x7A,0x6C,0x01,0x18,0xF3,0xD9,0xED,0x83,0xAF,0x73,0x27,0x73,0x1E,0xCD,0xCA,0x4F,0x50,0x8C,0x81,0x65,0x89,0x8C,0xB3,0x35,0xAD,0xE6,0x02,0xDB,0xCB,0x33,0x17,0x6C,0x72,0x38,0x57,0x00,0x1F,0xCE,0x09,0xDD,0xC4,0x23,0x65,0xC8,0xA2,0x6D,0x84,0x97,0x67,0xC0,0xC4,0xFC,0x6C,0x66,0x53,0x7C,0xAB,0x44,0xA4,0x63,0x0C,0x93,0x18,0x2B,0x37,0xC6,0x65,0x08,0x11,0x7C,0x22,0x60,0xF1,0x00,0xB0,0x78,0x08,0xF8,0xE7,0xD9,0x4C,0xC0,0xFC,0x2F,0x00,0x6B,0xE4,0xCF,0x1E,0x5D,0x62,0xFD,0x55,0x18,0x41,0x14,0xAB,0x50,0x65,0xD6,0x38,0xE8,0x14,0x08,0xFF,0x1F,0xB4,0x96,0xD1,0xC6,0xF7,0x9B,0x38,0x5E,0x97,0x9A,0x89,0xC5,0x0F,0xEF,0xA2,0xF8,0x79,0x5D,0x79,0xD9,0x7D,0x01,0x1F,0xCB,0x66,0x15,0x5A,0x24,0x51,0xCA,0x5F,0x75,0x02,0x5D,0xE5,0x36,0xA1,0x06,0x74,0xB1,0x52,0x8C,0xD0,0xAA,0xCD,0x5F,0x72,0x66,0x5D,0xD5,0x49,0x3E,0xC0,0x22,0xB2,0x14,0x75,0xD9,0x92,0x54,0x14,0x19,0x55,0xED,0xD4,0x61,0x20,0xB6,0x6A,0x5D,0x69,0x18,0xC8,0xBC,0x09,0x13,0x7D,0x2C,0xE6,0xA5,0x51,0x9B,0x1D,0xBD,0x74,0x9A,0xDC,0x9E,0xCE,0x88,0xA7,0xC6,0x03,0x6D,0x56,0x6B,0x27,0xFB,0x3B,0x32,0x28,0x58,0xCD,0x75,0x7D,0x28,0xF3,0xAE,0x63,0x2F,0xA4,0x2B,0x59,0xDF,0x00,0xB8,0xEA,0xD1,0xED,0x17,0xA8,0xCA,0x81,0x78,0x37,0x40,0x56,0xEA,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5749_32x32[350] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x20,0x00,0x00,0x00,0x20,0x08,0x06,0x00,0x00,0x00,0x73,0x7A,0x7A,0xF4,0x00,0x00,0x01,0x25,0x49,0x44,0x41,0x54,0x78,0xDA,0xCD,0x57,0x31,0x12,0x84,0x20,0x0C,0xB4,0xA4,0xB4,0xB4,0xE5,0x09,0x94,0x96,0x3E,0xC1,0xD2,0xD6,0x92,0xD2,0xD2,0x92,0x8F,0xA3,0xDE,0x44,0x27,0xC7,0x80,0x04,0x05,0x03,0x33,0x69,0x14,0xC8,0xEE,0x92,0x84,0xD0,0x34,0x0F,0x87,0xB5,0x56,0xEE,0x66,0xC0,0x64,0xF3,0xF5,0xD8,0x9D,0xF6,0x08,0x40,0xCF,0x01,0x60,0x44,0x00,0xC6,0xDC,0x9B,0x0B,0xC2,0x1C,0x8D,0x00,0xE8,0x1C,0x7B,0x9E,0x13,0x15,0x6C,0x3A,0x10,0x62,0xE0,0xB2,0xC8,0xDC,0x01,0xF6,0x54,0x51,0x94,0x88,0x95,0x01,0x96,0xDD,0x0B,0x25,0x3B,0x47,0x29,0x13,0x55,0x02,0xA1,0x25,0xCB,0x4B,0x3C,0xA6,0xA8,0xAA,0xBE,0x85,0x9A,0x7C,0x76,0x61,0x45,0x75,0x32,0x11,0x24,0x9D,0x08,0xC4,0xC8,0xEC,0x30,0x33,0xF0,0x4D,0xDD,0x80,0xE8,0xDE,0x66,0x46,0xEB,0x91,0xD4,0x67,0xC7,0x9C,0x36,0x77,0x5A,0x1E,0xCE,0x57,0x82,0xF3,0xD3,0xD6,0xAC,0x20,0x3C,0xCC,0x17,0x38,0x8A,0x33,0x0D,0x15,0x7C,0xCB,0x12,0xBC,0xA1,0xBA,0x70,0x55,0xBD,0x40,0x6C,0x08,0xA7,0x3A,0xC6,0xF3,0x9E,0x08,0x60,0x76,0x98,0x8B,0x48,0xD4,0x63,0x25,0x66,0xEA,0xAD,0x76,0xE4,0xFE,0x04,0x8B,0xA5,0xF3,0x3F,0x89,0x91,0xAB,0x98,0xC7,0xD7,0x02,0xBE,0x86,0x9F,0x2F,0x4F,0x00,0xDD,0x01,0x90,0x44,0x42,0x77,0x00,0xFE,0xFC,0x55,0x01,0x40,0xC2,0xDD,0x3E,0x42,0xB4,0x97,0x3E,0x02,0x0D,0xBE,0x7A,0x52,0x23,0x53,0x3C,0x08,0xAB,0x4F,0x43,0xF6,0x42,0x54,0x45,0x29,0xFE,0xFC,0x32,0x62,0xBF,0x8E,0x59,0x1B,0x12,0xD6,0x96,0xAC,0x96,0xA6,0x94,0xAF,0x2D,0x4F,0x64,0xB7,0x14,0x79,0x98,0x24,0x00,0x98,0x8A,0x3D,0xCD,0x1E,0x04,0x2B,0xCB,0xE3,0x34,0xCB,0xF3,0x7C,0x03,0x03,0x2F,0x71,0xCC,0xF9,0x23,0xB7,0x42,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const Win81IconFrame kWin81Frames_5749[3] = {{57, 57, 554, kWin81Png_5749_57x57}, {44, 44, 505, kWin81Png_5749_44x44}, {32, 32, 350, kWin81Png_5749_32x32}};
static const uint8_t kWin81Png_5764_61x57[165] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x3D,0x00,0x00,0x00,0x39,0x08,0x06,0x00,0x00,0x00,0x85,0xF3,0x23,0xFF,0x00,0x00,0x00,0x6C,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xD9,0xB1,0x0D,0xC0,0x20,0x0C,0x00,0x41,0x46,0x60,0xFF,0xA9,0xB2,0x91,0x49,0x1A,0x6A,0x37,0x20,0x62,0xEE,0x24,0x4A,0x8A,0x2F,0x30,0x48,0xB4,0x06,0x00,0x00,0xB0,0x4A,0x44,0xF4,0x77,0x3D,0x51,0xC3,0xD7,0xD1,0x33,0xD1,0x55,0x82,0x67,0x78,0x26,0xBA,0x1C,0xD1,0xA2,0x45,0x8B,0xCE,0x6F,0xDE,0x77,0xAD,0x8A,0x16,0x2D,0xDA,0x20,0x13,0x2D,0xFA,0x94,0x33,0x2D,0x5A,0xB4,0x68,0x83,0x4C,0xB4,0x68,0xCF,0x50,0xD1,0xA2,0x45,0x9B,0xDE,0xA2,0x45,0x8B,0xFE,0x59,0xF4,0x95,0x1F,0x78,0xF7,0x7D,0xD5,0x02,0x00,0x00,0x5B,0x0C,0x75,0xD6,0x77,0x69,0xC6,0x25,0x31,0xF0,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5764_46x44[134] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x2E,0x00,0x00,0x00,0x2C,0x08,0x06,0x00,0x00,0x00,0x1A,0x71,0x8A,0x3C,0x00,0x00,0x00,0x4D,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xD8,0xC1,0x0D,0x00,0x20,0x08,0x00,0x31,0x47,0x65,0xFF,0x25,0x70,0x03,0x7F,0x22,0x98,0x76,0x82,0x7B,0x00,0x26,0xAE,0x05,0x00,0xD0,0x58,0x66,0x46,0xF6,0x15,0xA7,0xF0,0xD6,0x84,0x0B,0xBF,0x11,0x5E,0x78,0x18,0x84,0xCF,0x0E,0xB7,0x9C,0xC2,0x1F,0xCD,0xB8,0xF0,0x6F,0xC3,0x2D,0xA7,0x70,0x4F,0xBE,0x70,0x33,0x2E,0xBC,0x22,0x7C,0xE6,0xF7,0x04,0x00,0xA3,0x6D,0x50,0x98,0x92,0x8A,0x07,0x53,0x05,0xE0,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5764_34x32[125] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x22,0x00,0x00,0x00,0x20,0x08,0x06,0x00,0x00,0x00,0x77,0x8F,0xAA,0xC9,0x00,0x00,0x00,0x44,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xD6,0xD1,0x09,0x00,0x30,0x08,0x03,0x51,0xF7,0x9F,0xC2,0x4D,0xE3,0x02,0xFD,0x29,0x48,0x6B,0xE4,0xDE,0x04,0x07,0x0D,0xD2,0x08,0x00,0xAE,0x24,0xA5,0xDE,0xCB,0x53,0xC8,0x17,0x84,0x5C,0x87,0x34,0xEF,0x6F,0x41,0x08,0x1B,0xE9,0x7C,0x9A,0x9D,0x21,0x6C,0x84,0x3B,0xC2,0x46,0x9C,0x42,0x66,0x7C,0x8C,0x00,0xB8,0x2A,0x8E,0x05,0xC0,0x17,0x15,0x32,0xC7,0xD6,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5764_26x24[115] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x1A,0x00,0x00,0x00,0x18,0x08,0x06,0x00,0x00,0x00,0xE4,0x82,0xED,0xC5,0x00,0x00,0x00,0x3A,0x49,0x44,0x41,0x54,0x78,0xDA,0x63,0x60,0x18,0x05,0xA3,0x00,0x06,0xFE,0xFF,0xFF,0x7F,0xE1,0x3F,0xED,0xC0,0x05,0x64,0x8B,0x68,0x0A,0x06,0xD6,0x22,0x0A,0xA3,0x60,0x10,0x5A,0x34,0x68,0x83,0x6E,0xF0,0x5B,0x34,0x9A,0xEA,0x06,0x7F,0xAA,0xA3,0xB5,0x45,0xF4,0x29,0x54,0x47,0xC1,0x28,0x80,0x01,0x00,0x05,0x91,0xEB,0x82,0x41,0xC4,0x0B,0x08,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const Win81IconFrame kWin81Frames_5764[4] = {{61, 57, 165, kWin81Png_5764_61x57}, {46, 44, 134, kWin81Png_5764_46x44}, {34, 32, 125, kWin81Png_5764_34x32}, {26, 24, 115, kWin81Png_5764_26x24}};
static const uint8_t kWin81Png_5766_61x57[349] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x3D,0x00,0x00,0x00,0x39,0x08,0x06,0x00,0x00,0x00,0x85,0xF3,0x23,0xFF,0x00,0x00,0x01,0x24,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xD9,0x31,0x0E,0x83,0x30,0x0C,0x05,0x50,0x46,0xC6,0x1E,0x85,0xA3,0x70,0x04,0x8F,0x1D,0x3B,0x32,0x72,0x44,0x8E,0xC2,0x0D,0x68,0x50,0x1B,0x0A,0x14,0x14,0x3B,0x85,0xCA,0x36,0xFF,0x4B,0xDE,0x88,0xD4,0x27,0x11,0x27,0x35,0x45,0x81,0x20,0x08,0x82,0x20,0x08,0x82,0x20,0x08,0x72,0x56,0x86,0x61,0x28,0x43,0xDD,0x43,0xB5,0x0E,0x6A,0x74,0x94,0x1C,0xB4,0x17,0xF0,0x04,0xE7,0xA0,0x5B,0x6F,0x05,0x34,0xD0,0x40,0x03,0xCD,0x5F,0xFC,0xBF,0x63,0x15,0x68,0xA0,0x81,0x46,0x23,0x03,0x1A,0x68,0x2D,0x7B,0x1A,0x68,0xA0,0x81,0xBE,0x5C,0x23,0x1B,0x87,0x1D,0xCD,0x55,0xD0,0x23,0xF6,0x36,0x1B,0x6D,0xD5,0xDE,0xD1,0x9B,0x33,0xAF,0x14,0xDC,0xCB,0x35,0xB4,0x0A,0xD5,0x87,0x22,0x0E,0x7C,0xB5,0x96,0xDE,0x6B,0x2B,0x33,0xE8,0x19,0x38,0x26,0x05,0xAF,0x57,0xE0,0x98,0x0F,0x5C,0x33,0x7A,0x03,0x9C,0x82,0xEF,0x81,0x97,0x70,0xE5,0xE8,0x2D,0xF0,0x1E,0x3C,0x05,0x9E,0xE0,0x1A,0x1B,0x59,0x13,0x9B,0x57,0xE2,0xC7,0x2F,0xE0,0x4C,0xF0,0x6B,0x8D,0xD2,0xAE,0x5D,0x8B,0x10,0xD2,0x67,0x15,0x1F,0x57,0x22,0xB8,0xE8,0xAD,0x50,0x7E,0x4E,0x4B,0xE0,0xFC,0x6D,0x60,0xE0,0x46,0xF6,0x2B,0x9C,0xAC,0x7E,0xC0,0xCB,0x85,0x93,0xF5,0x4F,0xB5,0x52,0x38,0x79,0xFB,0xA6,0x7E,0x2D,0xF4,0x21,0xAF,0xB7,0x63,0xB0,0x7D,0xF8,0xA1,0x47,0x96,0x13,0x30,0xE5,0x5C,0x59,0x4D,0x83,0x73,0x9E,0x75,0x01,0x76,0x03,0xE7,0xFE,0xB5,0x14,0xC2,0x7B,0xED,0xE8,0xE4,0x10,0x41,0x08,0xEF,0x16,0x63,0x23,0x43,0x70,0xCA,0xDC,0x1E,0x5D,0x9C,0xAA,0x5A,0x69,0x66,0x5F,0x83,0x41,0xC1,0xDA,0x87,0x39,0xF0,0x19,0x79,0x02,0x08,0x4F,0xC5,0x81,0x5F,0x20,0x58,0x46,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5766_46x44[306] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x2E,0x00,0x00,0x00,0x2C,0x08,0x06,0x00,0x00,0x00,0x1A,0x71,0x8A,0x3C,0x00,0x00,0x00,0xF9,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xD8,0xB1,0x0D,0x83,0x30,0x10,0x05,0x50,0xCA,0x94,0x29,0x19,0x21,0x65,0xCA,0x8C,0x40,0xC9,0x08,0x2E,0x3D,0x42,0x4A,0x46,0x60,0x04,0x8F,0xC2,0x08,0x8C,0x92,0x0D,0x9C,0x4B,0x94,0x28,0x96,0xE3,0xB3,0x4D,0xA4,0x70,0x67,0xE9,0x7F,0xE9,0xBA,0x93,0x78,0x82,0xF3,0x81,0xE8,0x3A,0x04,0x41,0x10,0x04,0x41,0x10,0xC5,0xF1,0xDE,0x0F,0x54,0x93,0xD2,0xB2,0x39,0xF8,0xA4,0xB9,0x00,0x07,0xFC,0x1F,0xF0,0x9D,0x96,0x02,0xE0,0xED,0xC3,0x71,0x38,0x01,0x17,0x9A,0x71,0xC0,0x95,0xC0,0x0D,0xD5,0x89,0xEA,0x42,0x75,0x6D,0x65,0xC6,0xC7,0xC8,0xD0,0x73,0x78,0x4D,0xF0,0xF1,0x75,0xDD,0x23,0xD5,0x4A,0xE5,0x32,0x78,0x9B,0xEA,0x95,0x80,0x9B,0x08,0xF2,0x4E,0x0A,0x6F,0xA9,0x0E,0x5C,0xAF,0xC8,0x9B,0x33,0x82,0xA4,0xF0,0x86,0x41,0x7F,0x7A,0x85,0xE0,0xCE,0xA7,0xE3,0x82,0x1E,0x0E,0xED,0x9F,0x4F,0x4E,0xF0,0x5B,0x85,0xC5,0x17,0xD1,0x42,0x87,0xF3,0x31,0xC3,0x7D,0x01,0x7F,0xCB,0xA2,0x05,0xD7,0x61,0x0D,0x9E,0x47,0x0B,0x7F,0xAB,0x6C,0xC1,0x9B,0xD4,0xAC,0x9D,0x05,0xF1,0xE1,0x7A,0xE4,0xC6,0x63,0xD1,0xFA,0x5F,0x27,0x77,0x10,0xBF,0xB6,0x4D,0x4B,0x68,0x5D,0xF8,0x02,0x7A,0x51,0x89,0xAF,0xD9,0xD3,0x35,0x2F,0x29,0x09,0xF8,0x5A,0xB3,0x3D,0xD4,0xE1,0x19,0x90,0xD9,0xD0,0x3B,0x4B,0xDE,0x75,0x57,0x42,0xFF,0xD2,0xBB,0x27,0xDE,0x54,0xF6,0xCE,0x61,0xEF,0x1D,0xCB,0x04,0xF7,0x33,0x2E,0xCF,0x30,0x1C,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5766_34x32[236] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x22,0x00,0x00,0x00,0x20,0x08,0x06,0x00,0x00,0x00,0x77,0x8F,0xAA,0xC9,0x00,0x00,0x00,0xB3,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xD6,0xCD,0x0D,0x80,0x20,0x0C,0x06,0x50,0x8E,0x1C,0x19,0xC5,0x51,0x18,0xC3,0x23,0x23,0x30,0x4A,0x47,0x72,0x23,0xEC,0xA1,0x98,0x46,0x40,0x43,0x42,0xF1,0x27,0x6D,0xF2,0x25,0x46,0x0E,0x3C,0xA1,0x18,0x8C,0xD1,0xD2,0xD2,0xFA,0x6A,0xA5,0x94,0x3C,0x26,0x4E,0x8E,0xAF,0x41,0xE2,0x13,0x51,0x48,0x37,0x64,0x70,0xFF,0xFD,0x00,0xA2,0x3D,0x32,0x72,0x6B,0xFE,0x09,0x19,0x98,0x80,0x59,0x28,0xE1,0x29,0xC8,0x8A,0xB1,0x6C,0x0E,0x4B,0xEF,0x8E,0xF1,0xD9,0xC7,0x17,0x30,0x1B,0xC6,0x31,0xCC,0x4A,0xCF,0x8E,0xC6,0x40,0x14,0x42,0x88,0x5C,0x1C,0xC3,0x11,0xB9,0x40,0x62,0x6B,0x16,0x82,0xF0,0x89,0x38,0xC6,0x55,0xC6,0x44,0x20,0xA1,0xF1,0xD5,0x19,0x53,0x22,0xA4,0x9B,0xB5,0x81,0x29,0x11,0xC2,0x17,0xA3,0x3B,0xCC,0x36,0xFB,0x06,0xD8,0x82,0xC0,0x1B,0x10,0xF3,0x30,0xDD,0xCD,0x2A,0x08,0xE9,0x3B,0xBE,0x82,0x90,0xE2,0x87,0x76,0xB1,0x5A,0xE2,0xAB,0x02,0x67,0x44,0x05,0x03,0xE6,0x4D,0xB5,0x03,0x7C,0x81,0xF3,0x7F,0xA4,0xAE,0xA0,0xF2,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5766_26x24[206] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x1A,0x00,0x00,0x00,0x18,0x08,0x06,0x00,0x00,0x00,0xE4,0x82,0xED,0xC5,0x00,0x00,0x00,0x95,0x49,0x44,0x41,0x54,0x78,0xDA,0x63,0x60,0x18,0x05,0xA3,0x00,0x06,0xFE,0xFF,0xFF,0x9F,0x01,0xC4,0x0D,0x34,0xC2,0x19,0xC8,0x16,0x35,0xD0,0x12,0x0F,0xAC,0x45,0x14,0x46,0xC1,0x20,0xB4,0x68,0xD0,0x06,0xDD,0xE0,0xB7,0x88,0x02,0x1C,0x01,0xC4,0x0A,0x50,0x1A,0x59,0x3C,0x80,0x16,0x89,0xA1,0x00,0x88,0x05,0x40,0x86,0xC3,0x2C,0x81,0xF2,0x0B,0xA8,0x66,0x11,0x50,0xEF,0x82,0xFF,0x10,0x70,0x01,0x6A,0xB8,0x01,0x94,0xBE,0x00,0x15,0x5F,0x40,0x69,0xD0,0x15,0x40,0x2D,0x82,0x19,0x08,0xB3,0x4C,0x01,0x4D,0x6C,0x01,0x35,0xE2,0x28,0x00,0xCD,0xF5,0xE8,0x60,0x01,0x35,0x0B,0x55,0x5C,0x96,0x5D,0xA0,0x45,0x2D,0x80,0xCD,0xA2,0x05,0xF4,0xB0,0x84,0xFA,0x96,0x11,0x95,0x18,0xA8,0x64,0x11,0x4A,0xF2,0xC6,0xE2,0x4B,0xAA,0xFA,0xAA,0x00,0x66,0x09,0x5A,0x90,0x82,0xB3,0x00,0x00,0x7F,0x38,0x09,0x7A,0x2D,0x99,0x84,0x01,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const Win81IconFrame kWin81Frames_5766[4] = {{61, 57, 349, kWin81Png_5766_61x57}, {46, 44, 306, kWin81Png_5766_46x44}, {34, 32, 236, kWin81Png_5766_34x32}, {26, 24, 206, kWin81Png_5766_26x24}};
static const uint8_t kWin81Png_5768_61x57[168] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x3D,0x00,0x00,0x00,0x39,0x08,0x06,0x00,0x00,0x00,0x85,0xF3,0x23,0xFF,0x00,0x00,0x00,0x6F,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xD9,0x31,0x0E,0x80,0x20,0x0C,0x40,0x51,0x46,0x8E,0xEA,0x31,0xB8,0x79,0x85,0xC5,0xB9,0x8B,0x44,0xCB,0xFB,0x49,0x47,0x86,0x37,0x58,0x4C,0x68,0x4D,0x92,0x24,0x49,0x92,0xDE,0x2A,0x22,0xFA,0x9C,0x6B,0xCE,0x28,0x30,0xCB,0xD1,0x33,0xE8,0x2A,0xE0,0x07,0x9E,0x41,0x8F,0x6A,0x03,0x0D,0x0D,0x0D,0x9D,0x3F,0xBC,0xEF,0x5A,0x85,0x86,0x86,0xB6,0xC8,0xA0,0xA1,0xBF,0xF2,0x4D,0x43,0x43,0x43,0x5B,0x64,0xD0,0xD0,0x7E,0x43,0xA1,0xA1,0xA1,0x6D,0x6F,0x68,0x68,0xE8,0x9F,0xA1,0x8F,0x7C,0xC0,0x3B,0xEF,0xA9,0x56,0x92,0x24,0x49,0xD2,0x96,0x6E,0x6B,0xD2,0xEC,0xF4,0x07,0xA8,0xB6,0xBF,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5768_46x44[138] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x2E,0x00,0x00,0x00,0x2C,0x08,0x06,0x00,0x00,0x00,0x1A,0x71,0x8A,0x3C,0x00,0x00,0x00,0x51,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xD8,0xC1,0x0D,0x00,0x10,0x0C,0x40,0x51,0x23,0x19,0xD1,0xE6,0x65,0x02,0x37,0xB4,0xF2,0x5E,0xD2,0xFB,0x3F,0x14,0x89,0xD6,0x00,0x00,0x12,0x8B,0x88,0xBE,0x66,0x24,0x9D,0xBE,0x0B,0x1F,0x99,0x47,0xB8,0xF0,0x13,0xE1,0x17,0x2F,0x06,0xE1,0xB5,0xC3,0x1D,0x4E,0xE1,0x8F,0x76,0x5C,0xF8,0xB7,0xE1,0x0E,0xA7,0x70,0x4F,0xBE,0x70,0x3B,0x2E,0xFC,0x46,0x78,0xCD,0xEF,0x09,0x00,0x4A,0x9B,0x4E,0x65,0x22,0x9F,0x67,0x3B,0x4A,0x28,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5768_34x32[128] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x22,0x00,0x00,0x00,0x20,0x08,0x06,0x00,0x00,0x00,0x77,0x8F,0xAA,0xC9,0x00,0x00,0x00,0x47,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0x96,0xC1,0x09,0x00,0x30,0x08,0xC4,0x1C,0xD1,0x91,0xDC,0xFC,0xDA,0x01,0xFA,0x11,0xA4,0xAD,0x92,0xC0,0xFD,0x03,0x86,0x52,0x33,0x00,0xE8,0x8A,0x24,0xDF,0x8B,0xCB,0xF3,0x93,0x48,0xBC,0x18,0x22,0x69,0x91,0xE2,0xFE,0x06,0x88,0xD0,0x48,0xE5,0x69,0x66,0x8A,0xD0,0x08,0xEF,0x08,0x8D,0x74,0x12,0xF9,0xE3,0x63,0x04,0x00,0x5D,0x59,0x1F,0xE5,0xE9,0x76,0xA9,0x9A,0x3D,0xAC,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5768_26x24[117] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x1A,0x00,0x00,0x00,0x18,0x08,0x06,0x00,0x00,0x00,0xE4,0x82,0xED,0xC5,0x00,0x00,0x00,0x3C,0x49,0x44,0x41,0x54,0x78,0xDA,0x63,0x60,0x18,0x05,0xA3,0x00,0x06,0xFE,0xFF,0xFF,0x9F,0x01,0xC4,0x0D,0x34,0xC2,0x19,0xC8,0x16,0x35,0xD0,0x12,0x0F,0xAC,0x45,0x14,0x46,0xC1,0x20,0xB4,0x68,0xD0,0x06,0xDD,0xE0,0xB7,0x68,0x34,0xD5,0x0D,0xFE,0x54,0x47,0x6B,0x8B,0xE8,0x53,0xA8,0x8E,0x82,0x51,0x00,0x03,0x00,0x60,0x8B,0x6E,0xDA,0x45,0x9C,0xA7,0x76,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const Win81IconFrame kWin81Frames_5768[4] = {{61, 57, 168, kWin81Png_5768_61x57}, {46, 44, 138, kWin81Png_5768_46x44}, {34, 32, 128, kWin81Png_5768_34x32}, {26, 24, 117, kWin81Png_5768_26x24}};
static const uint8_t kWin81Png_5770_61x57[451] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x3D,0x00,0x00,0x00,0x39,0x08,0x06,0x00,0x00,0x00,0x85,0xF3,0x23,0xFF,0x00,0x00,0x01,0x8A,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0x9A,0xBD,0x91,0x83,0x30,0x10,0x46,0x09,0x09,0x2F,0x74,0xA8,0x12,0x08,0x09,0x29,0x81,0x90,0x90,0xF0,0x42,0xC2,0x0B,0x29,0x81,0x12,0x28,0xC1,0x25,0xB8,0x04,0x4A,0x70,0x09,0xEE,0x60,0x4F,0x9A,0xD3,0xDD,0xC8,0x0C,0xE0,0x95,0x8C,0x98,0x15,0xF7,0xBD,0x99,0x2F,0xB1,0xD1,0x0C,0x0F,0xFD,0x20,0x16,0xB2,0x0C,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x62,0x41,0x44,0xB9,0xCE,0xA7,0x4E,0x7F,0x82,0x18,0x8F,0x9C,0x23,0x7D,0x16,0xE1,0x3F,0x71,0x8E,0x74,0x7F,0xB6,0x40,0x1A,0xD2,0x90,0x86,0x34,0xBF,0xF1,0x71,0xB7,0x55,0x48,0x43,0x1A,0xD2,0x58,0xC8,0x20,0x0D,0x69,0x29,0x73,0x1A,0xD2,0x90,0x7E,0xCA,0x97,0x4E,0xA3,0x53,0xEA,0xA8,0x85,0x98,0xDF,0x9B,0xB3,0x48,0x77,0x3A,0x05,0xAB,0x40,0x70,0xF4,0xB0,0x8A,0x10,0xD3,0xB3,0xA5,0xE8,0xB9,0x14,0xA1,0xF4,0x73,0x99,0x9D,0xAB,0x19,0xC2,0x83,0xCE,0x44,0xCB,0x4C,0xF6,0x7F,0x95,0xA2,0xF4,0x53,0xAD,0xCB,0xCA,0x8E,0xE4,0xC7,0xB8,0x2A,0x2F,0x7D,0x1B,0xAA,0xCF,0xA3,0xD5,0x79,0x50,0x18,0xA6,0x5D,0x9D,0x94,0xB4,0x15,0xDE,0xE2,0xCA,0x94,0x6F,0x93,0x90,0x66,0x08,0x77,0xF6,0xB8,0x8E,0x29,0x5E,0x8B,0x96,0xB6,0x73,0xF8,0xD5,0x90,0x56,0xF6,0xD8,0xC2,0x63,0xA8,0x2B,0x69,0x0B,0x59,0xE1,0x48,0xBF,0x5C,0xB4,0x66,0x17,0x89,0xBD,0xB8,0x49,0x93,0xCE,0x9D,0x5E,0xA6,0x48,0xD2,0x3F,0x23,0x44,0x88,0x70,0xE3,0x08,0x0C,0x91,0xA5,0x07,0x29,0xD2,0xA5,0x23,0x30,0x45,0x96,0xBE,0x49,0x91,0x56,0xBE,0x02,0x6F,0x48,0x93,0x94,0x17,0x78,0x87,0x4B,0x4B,0x78,0x55,0xAB,0x02,0x04,0x3E,0x82,0xA5,0x05,0xBE,0x2F,0xE7,0x52,0x39,0x6D,0x2A,0x33,0x57,0xFF,0x83,0x74,0xBF,0xD0,0xB6,0xE2,0x6C,0x4D,0x25,0x4A,0x4F,0x3E,0x2B,0xB1,0xDB,0xE3,0xB3,0x1D,0xDD,0x75,0x75,0xF5,0x16,0x28,0x3D,0x90,0x3F,0x6B,0xF2,0xF7,0xC5,0xFB,0xB4,0x40,0x69,0x45,0xE1,0xDC,0x7F,0x9F,0xA8,0x36,0x7A,0x5B,0x49,0xFD,0xF8,0x67,0xA4,0xF7,0x78,0x6C,0xEE,0xBD,0x85,0x4A,0x73,0x9E,0xB2,0x42,0x2E,0x84,0xCA,0x24,0xC3,0x78,0x9E,0xF6,0xA5,0x4E,0xE5,0x1B,0xB7,0xBD,0xC4,0xDB,0xD4,0x3E,0xEE,0xDB,0xBF,0x46,0x96,0x88,0xF8,0xBE,0xD5,0xD0,0x04,0xE5,0xB7,0xEA,0xDE,0x37,0x4E,0xDD,0xFB,0x1B,0xA3,0x5E,0x5C,0x2C,0x85,0x19,0x18,0x76,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5770_46x44[358] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x2E,0x00,0x00,0x00,0x2C,0x08,0x06,0x00,0x00,0x00,0x1A,0x71,0x8A,0x3C,0x00,0x00,0x01,0x2D,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0x98,0xB1,0x0D,0x83,0x30,0x10,0x45,0x29,0x19,0xC3,0x65,0x4A,0x97,0x29,0x5D,0x52,0x32,0x42,0xCA,0x94,0x19,0x81,0x51,0x32,0x02,0x23,0x30,0x42,0x46,0x60,0x84,0xDB,0xE0,0x62,0x27,0xA7,0xC8,0x28,0x60,0x0C,0x38,0x67,0x47,0xBA,0x2F,0xFD,0x02,0xB0,0xE0,0xF9,0xF8,0xD8,0xC6,0x55,0x25,0x12,0x89,0x44,0x22,0x91,0x48,0x54,0xB0,0x10,0xB1,0xB1,0xEE,0x0A,0xF5,0x35,0x04,0xDE,0x95,0x6C,0x01,0x17,0xF0,0x5F,0x80,0x33,0x0D,0x0A,0x02,0xFE,0xFF,0xE0,0xF2,0x71,0x0A,0x78,0xA6,0x8C,0xAF,0xC0,0xDD,0x68,0xD9,0x71,0xB2,0x56,0x9E,0xDD,0x71,0x53,0x22,0xB8,0x03,0xD6,0x49,0x6F,0xCA,0x00,0xDE,0x5A,0xD7,0x74,0xCD,0x58,0xF7,0xD6,0x80,0x53,0x01,0x9D,0x37,0xA5,0x64,0xFC,0x4C,0xCF,0x75,0x71,0x18,0x30,0x4E,0xAE,0x9D,0xCA,0x09,0xDE,0xD2,0x33,0xF5,0x4C,0x85,0x9D,0x46,0xF2,0x9C,0x60,0x12,0x2D,0x46,0x68,0x97,0xE9,0x9A,0x2A,0x0D,0x0B,0x70,0x86,0x8C,0x01,0x78,0x95,0x65,0xE6,0x0C,0xC5,0xC3,0x6B,0x13,0x8C,0x0D,0x3B,0xF8,0x4A,0x35,0x63,0xC1,0x5F,0x6F,0x86,0x1B,0xBC,0x4F,0x04,0xDE,0x73,0x65,0x5C,0x13,0x10,0x24,0x02,0x07,0x2E,0x70,0x15,0x03,0xB4,0x01,0x1C,0xD9,0xC0,0xC9,0xAB,0xD9,0xA5,0xA1,0x72,0x8C,0x01,0xD7,0xA5,0x54,0xFC,0x33,0x62,0xBC,0xDB,0x5E,0x42,0x1D,0xE0,0xDE,0xC3,0x81,0x08,0xF8,0xBB,0x3F,0x4B,0x2E,0x74,0x00,0xB8,0xC1,0x7B,0x8C,0xD7,0xDD,0xFB,0xA8,0xCD,0xD7,0xA8,0xC2,0x0C,0x6E,0x70,0xBB,0x1E,0x33,0x6F,0xCA,0xE4,0xD8,0xF2,0x1B,0xF0,0x98,0x86,0x5C,0x7B,0x95,0x2A,0x32,0xEB,0xE1,0xB5,0x4A,0x26,0x78,0xBD,0x03,0x1E,0x0E,0xFD,0x78,0x24,0xAE,0xFC,0xFE,0xF5,0x78,0x01,0x1D,0xD8,0xF5,0x07,0xF4,0x04,0xB6,0x61,0xD9,0x7D,0xF2,0x04,0x98,0xBE,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5770_34x32[271] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x22,0x00,0x00,0x00,0x20,0x08,0x06,0x00,0x00,0x00,0x77,0x8F,0xAA,0xC9,0x00,0x00,0x00,0xD6,0x49,0x44,0x41,0x54,0x78,0xDA,0x63,0x60,0x18,0x05,0xA3,0x60,0x14,0x0C,0x55,0xF0,0xFF,0xFF,0xFF,0x00,0x20,0x6E,0xA0,0x33,0x0E,0xC0,0xE6,0x90,0x86,0x81,0xC0,0xA3,0x0E,0x21,0xD9,0x21,0x54,0x4E,0x7F,0xC3,0xC0,0x21,0xA3,0x69,0x84,0x9A,0x51,0x33,0x98,0x1D,0x52,0x00,0xC4,0x1E,0x40,0xAC,0x80,0x86,0x3D,0xE8,0x15,0x35,0x15,0x40,0x6C,0x41,0xB3,0xE0,0x24,0xC1,0x11,0x12,0x50,0xB3,0x1D,0x80,0x78,0xC3,0x7F,0x4C,0x00,0x12,0x73,0xA0,0x4B,0xF6,0x05,0x9A,0xB5,0x00,0xCD,0xF2,0x0F,0x58,0x1C,0x34,0x81,0xA6,0x0E,0x01,0x59,0x80,0xC5,0x52,0x03,0x68,0x9A,0xC1,0xEE,0x18,0x2A,0x46,0x49,0x01,0x52,0x74,0x60,0x00,0x7C,0x72,0xE0,0x68,0xA2,0xA2,0x43,0x3C,0xA0,0x96,0x6D,0x20,0xC3,0x21,0x1B,0xA8,0xE9,0x10,0x05,0xA8,0x65,0xFF,0xC9,0x70,0xC8,0x7F,0x6A,0x36,0x8C,0x28,0x73,0x08,0x0D,0x5A,0x7C,0x78,0x2D,0x82,0x7A,0xFC,0xC0,0x80,0x39,0x04,0x9A,0x7D,0x91,0x43,0x0E,0x14,0x3A,0x0F,0x68,0xE9,0x90,0x0D,0xFF,0x09,0x83,0x05,0xD0,0x90,0x79,0x00,0x4F,0xAC,0x34,0x70,0x88,0xC3,0x7F,0xD2,0x81,0x03,0xAD,0x7A,0x06,0x0B,0x48,0x70,0xC4,0x04,0x5A,0x77,0x53,0x26,0x0C,0xB8,0x23,0xD0,0xA2,0x89,0xA8,0x4A,0x0F,0x00,0xFE,0x0B,0x64,0x2C,0x3C,0x85,0x7D,0x10,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5770_27x24[248] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x1B,0x00,0x00,0x00,0x18,0x08,0x06,0x00,0x00,0x00,0x0B,0x40,0x86,0xFB,0x00,0x00,0x00,0xBF,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0x95,0xCD,0x0D,0x83,0x30,0x0C,0x85,0x19,0x81,0x11,0x3C,0x02,0x23,0xF4,0xD8,0x31,0x38,0x66,0x0C,0x46,0xC9,0x28,0x1D,0xA1,0x23,0x74,0x04,0x6F,0x60,0x62,0xE9,0x49,0x08,0x13,0x94,0x26,0x0E,0x12,0x07,0x2C,0xBD,0x4B,0x2C,0xEB,0xC3,0xBF,0x0C,0xC3,0x63,0x8F,0x95,0x4C,0x44,0x42,0xD2,0x72,0x91,0x82,0x85,0x2D,0x57,0xEA,0x1E,0x30,0x67,0x3B,0x6E,0x0C,0xF3,0x0E,0x43,0xD2,0x0C,0x85,0xEE,0x99,0x21,0xEE,0x9D,0x34,0x66,0x7C,0xA3,0xFA,0x7A,0xC2,0x08,0x8A,0x49,0x2C,0x9B,0x31,0xDE,0xA8,0x57,0x19,0x15,0x32,0x19,0x88,0x35,0xF5,0x4D,0xEE,0xCC,0x00,0xB3,0x20,0xCD,0xE6,0x93,0x01,0x92,0x17,0x16,0x6D,0x1A,0x78,0x7F,0x65,0x32,0x8C,0xAD,0x65,0x0C,0x88,0xE3,0x0A,0x18,0xB7,0xC2,0x66,0xC4,0x49,0x05,0x4C,0x5A,0x0F,0x71,0x09,0x46,0x99,0xBE,0x89,0xF7,0x6F,0xC1,0xA7,0xBD,0xD9,0x32,0xE4,0x5D,0x19,0x1D,0xB0,0x78,0x32,0xEE,0x3F,0x5C,0x11,0x5D,0x8B,0xAF,0xFD,0x88,0x56,0x18,0x15,0x76,0xEC,0x38,0xFA,0x4E,0x60,0xDD,0x52,0x77,0x00,0xFE,0x75,0xAE,0x56,0xB1,0x26,0x66,0xF9,0x3F,0xBA,0x08,0xC7,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const Win81IconFrame kWin81Frames_5770[4] = {{61, 57, 451, kWin81Png_5770_61x57}, {46, 44, 358, kWin81Png_5770_46x44}, {34, 32, 271, kWin81Png_5770_34x32}, {27, 24, 248, kWin81Png_5770_27x24}};
static const uint8_t kWin81Png_5811_57x57[603] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x39,0x00,0x00,0x00,0x39,0x08,0x06,0x00,0x00,0x00,0x8C,0x18,0x83,0x85,0x00,0x00,0x02,0x22,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xDA,0x3F,0x4B,0xC4,0x30,0x14,0x00,0xF0,0xFB,0x08,0xF7,0x11,0xEA,0xE6,0xE6,0x2D,0x8E,0x82,0xE0,0xE8,0x72,0xAB,0x8B,0x74,0x73,0x70,0xB9,0xC5,0xC1,0x4D,0x10,0x9C,0x3B,0x38,0x4B,0xDC,0x05,0xEF,0x23,0xDC,0x47,0xE8,0xA4,0x22,0x88,0x22,0x82,0x08,0x22,0xE5,0x26,0x17,0x89,0x7D,0x25,0x3D,0x62,0xC8,0x9F,0x97,0xFE,0xB9,0x24,0x35,0x0F,0xDE,0x72,0x4D,0xA0,0xBF,0x4B,0xDA,0x97,0xE4,0x6E,0x34,0x8A,0x31,0xC0,0xA0,0x86,0x88,0xC8,0x50,0x60,0x5D,0xB6,0x1D,0x24,0x92,0xBA,0x8F,0xBC,0xCC,0x31,0xFA,0xC6,0x55,0xD3,0xD4,0x73,0x64,0x05,0xFD,0x0F,0x48,0x1A,0x91,0x6D,0x91,0xBE,0x54,0x84,0x88,0x8C,0xC8,0x88,0x8C,0x48,0x7F,0x91,0x21,0x2D,0xEB,0x22,0xB2,0x6D,0x11,0x0F,0x0D,0x59,0x34,0x30,0x16,0xA1,0x21,0xD3,0x06,0xC8,0x34,0x28,0xA4,0xD0,0x81,0x68,0x60,0x24,0x84,0x8D,0x3E,0xB6,0x13,0x09,0x05,0xD8,0x18,0xD9,0xAA,0x63,0x44,0x46,0x64,0x44,0x46,0x64,0x44,0x46,0x64,0x50,0xC8,0xF9,0xE0,0x91,0xEC,0x7E,0xC7,0x6C,0x79,0xFA,0x32,0x58,0xE4,0x7A,0xE7,0x79,0xC7,0xF1,0xB0,0xB1,0x99,0x94,0x99,0x95,0x99,0x97,0x49,0x25,0x99,0xB3,0xEB,0x49,0xE7,0xC8,0xBE,0x7F,0xC7,0x60,0x38,0xA2,0x80,0xA9,0x92,0x58,0x61,0xD7,0x8C,0x14,0x81,0x69,0x99,0x85,0x25,0xB0,0x4E,0xE8,0x37,0xF5,0x0D,0x09,0x1B,0xF6,0x89,0x00,0xA4,0x1D,0x64,0xEA,0x13,0x72,0xA6,0x02,0xBE,0x1D,0x1D,0xD3,0xC7,0xAD,0x6D,0x14,0x0A,0xDA,0x41,0x7B,0xE1,0xF3,0xE9,0x5A,0x5F,0x3C,0xA6,0x33,0x22,0xF6,0x0C,0xAE,0xA6,0xE8,0xFB,0xC9,0x69,0xD5,0xE6,0xFB,0xEE,0xDE,0x08,0x85,0xEB,0xD0,0x0E,0x02,0xFA,0x09,0x53,0x37,0xF1,0x09,0x49,0x44,0x60,0x1D,0x3A,0x28,0x0F,0xAC,0x43,0x18,0x51,0xE2,0x05,0x92,0x8D,0xE2,0xEA,0xC6,0x9E,0xF7,0xA7,0xF4,0x67,0xB9,0x34,0x42,0x65,0x40,0xE8,0x07,0xFD,0x85,0x2F,0x23,0x71,0x85,0x9C,0x73,0xC8,0x4C,0x1C,0x21,0x13,0xD4,0x02,0x08,0x99,0xB9,0x42,0x9E,0x71,0x48,0x69,0xA1,0x57,0x41,0x9F,0x76,0xF6,0x6C,0x80,0xD5,0x82,0xC1,0x15,0x72,0x97,0x43,0x2A,0x5F,0x2A,0x32,0xA8,0x18,0x06,0x60,0x95,0x5E,0x23,0x4D,0x50,0x0C,0xD0,0x25,0x72,0x82,0x45,0x42,0xBE,0x1E,0x1C,0x4A,0x91,0xF0,0x39,0xA6,0x7F,0x2B,0x24,0x3C,0x5B,0x0D,0x17,0x01,0xE8,0x91,0x94,0xBD,0x64,0x30,0xE5,0xA5,0x13,0x24,0xDB,0xC3,0xD1,0x3E,0x91,0x3A,0xA0,0x0D,0x54,0x85,0xCC,0x4D,0x7F,0x00,0x6A,0x89,0x9C,0x99,0xDE,0xAE,0xAA,0x32,0x01,0x8B,0x05,0x4C,0x1D,0xE5,0x72,0xA1,0xDB,0x69,0xE7,0xDA,0xBF,0x72,0xB5,0x9B,0xAE,0xDA,0x3A,0x69,0xAA,0x83,0xD8,0x05,0x83,0xB6,0x4E,0x3A,0xD8,0x18,0x5B,0xAF,0x64,0x2C,0xA0,0xC9,0xC8,0x87,0xE0,0xD7,0xAE,0x9F,0xD9,0x25,0xBA,0x4C,0xC8,0xA0,0x1F,0xE7,0x17,0xB8,0xB5,0xAB,0xA3,0xD1,0x5C,0xED,0x42,0x8A,0x9B,0x5B,0x74,0x1D,0xE4,0xA1,0xD0,0x0F,0xBD,0x0B,0x71,0x04,0xFD,0xB3,0x9F,0xFC,0xBA,0xBA,0x46,0x15,0xFA,0x1A,0x0A,0xED,0xAD,0xF6,0x93,0xBE,0x40,0x7B,0x3D,0x19,0xF0,0x00,0xDA,0xFF,0x19,0x8F,0x27,0xCF,0x68,0xBF,0xA7,0x75,0x9E,0x61,0xA1,0x8E,0x2E,0x54,0x85,0x1E,0x73,0xEE,0xFA,0x0B,0x75,0xC7,0x10,0xBD,0x79,0xF6,0xDF,0xD5,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5811_44x44[457] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x2C,0x00,0x00,0x00,0x2C,0x08,0x06,0x00,0x00,0x00,0x1E,0x84,0x5A,0x01,0x00,0x00,0x01,0x90,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xD7,0x31,0x6A,0xC3,0x30,0x14,0x00,0x50,0x1F,0xC1,0x47,0x70,0xB7,0x6E,0xF5,0x92,0x31,0x50,0xE8,0xD8,0xC5,0x6B,0x96,0xE2,0x23,0x78,0xC9,0x90,0xCD,0x47,0xD0,0x41,0x0A,0xED,0x51,0x3C,0x96,0x42,0x29,0x64,0xE9,0x1A,0xB2,0x07,0x45,0x32,0x32,0xD8,0xBF,0x5F,0xD2,0xB7,0x2D,0xC9,0x4E,0x90,0xE0,0x13,0x8C,0x14,0xFC,0x2C,0xBE,0xA4,0xAF,0x24,0xB9,0xD5,0xC6,0x0D,0x2D,0x82,0x5D,0x40,0xC7,0x8E,0xE1,0xE1,0x5A,0x79,0x6B,0x60,0x6E,0xC4,0x60,0x03,0xEF,0x02,0x1C,0x72,0x4D,0x45,0x70,0x04,0x47,0xF0,0x9A,0xC0,0x53,0x0F,0x97,0x08,0xB6,0x81,0x47,0x6F,0xE0,0x0B,0x82,0x4B,0xA2,0xB7,0x5A,0x05,0xB8,0x37,0x20,0x17,0x71,0x02,0x48,0xF9,0x9C,0x2F,0x5D,0x3D,0x9A,0x06,0xE5,0x00,0xBC,0x08,0x96,0x0C,0x1E,0x35,0x30,0x82,0x23,0x38,0x82,0xEF,0x0E,0x9C,0x8A,0xA8,0x57,0x01,0xFE,0x7A,0x78,0xCC,0x44,0x30,0x11,0x8D,0x08,0x0E,0xA2,0x51,0x7D,0x59,0xB7,0xD5,0x8E,0x06,0x3B,0xB8,0x96,0x35,0x72,0xC6,0x14,0x96,0x21,0x48,0x5D,0xB0,0x49,0xB9,0xE3,0x02,0x2B,0x5E,0x9E,0x6A,0x66,0xD4,0x16,0xF2,0x3F,0x69,0x48,0x70,0x0E,0xB1,0x3F,0xDB,0x17,0x2B,0xF4,0xFB,0x69,0x33,0x40,0x7B,0xCB,0x61,0x80,0xAD,0x61,0x1A,0xFC,0xED,0x0F,0x6D,0x87,0xFC,0xD5,0x61,0x65,0xDF,0xE5,0x7C,0xE6,0xBF,0xAF,0x85,0x3D,0x3D,0x1C,0x83,0x53,0xB5,0xC0,0xDA,0x97,0x1E,0x77,0x6F,0x83,0x4E,0x0C,0xDD,0x7D,0x90,0x6C,0x12,0x0D,0x66,0x3A,0xF3,0x09,0xFE,0xC4,0x16,0xD9,0xE9,0xFD,0x43,0x8B,0xEE,0x63,0x35,0x1F,0xC4,0x7C,0x82,0x2B,0x05,0xFE,0xB7,0xD0,0x30,0x34,0x01,0x8B,0xE7,0xB2,0x43,0xF0,0xB3,0x02,0xA3,0x79,0x0A,0xD1,0x04,0x6C,0x1B,0x8B,0x81,0x75,0x68,0x13,0x76,0x32,0x98,0x78,0xAD,0xB2,0x82,0x61,0x1A,0xF8,0x04,0xF3,0xB9,0x60,0x0C,0x3B,0x35,0x25,0x0A,0x75,0x97,0x2B,0x67,0xCE,0xB0,0x76,0xD1,0x61,0x0B,0xCC,0xB4,0x7B,0x90,0x0E,0x10,0x87,0x85,0x0E,0xB3,0x61,0x29,0x5B,0x1E,0xB9,0xB6,0x70,0x54,0x99,0x91,0x0F,0x0E,0x88,0x06,0xC7,0x78,0x16,0xA4,0xB6,0xED,0xCF,0x72,0x07,0x32,0xE5,0xA9,0x66,0x0C,0x4B,0x42,0x35,0x58,0xFC,0xC8,0x99,0xB6,0x15,0x3F,0x60,0x4C,0x93,0x84,0x6E,0xDE,0xCA,0xCB,0xD0,0x8B,0x70,0x76,0x01,0x1F,0x08,0x4D,0xBE,0x22,0xC1,0x76,0x05,0xE9,0xB1,0x9B,0x1E,0xBC,0x44,0x10,0x44,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5811_32x32[308] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x20,0x00,0x00,0x00,0x20,0x08,0x06,0x00,0x00,0x00,0x73,0x7A,0x7A,0xF4,0x00,0x00,0x00,0xFB,0x49,0x44,0x41,0x54,0x78,0xDA,0x63,0x60,0x18,0x05,0x50,0xF0,0x1F,0x0D,0xD0,0xDD,0x62,0x62,0xC5,0x69,0xEA,0x00,0x5C,0x6C,0x6C,0x21,0x44,0x01,0x58,0x30,0xD0,0x0E,0xF8,0x4F,0x96,0x03,0x68,0x16,0xDD,0xA3,0x0E,0xA0,0x67,0x2E,0xC0,0xEB,0x00,0xA2,0x12,0x0C,0x8D,0x1C,0xB0,0x80,0xE8,0x2C,0x43,0xA3,0x32,0x07,0x9B,0x43,0x16,0xD0,0xB3,0xD0,0xA3,0x5B,0xE9,0x37,0xEA,0x80,0x51,0x07,0x00,0x8D,0x56,0x00,0xE2,0x06,0x9A,0x3B,0xE0,0x86,0xA2,0x86,0x03,0x10,0x6F,0x00,0xE2,0xFF,0x68,0x18,0x24,0xE6,0x40,0x53,0x07,0x00,0x2D,0x98,0x80,0xC5,0x62,0x74,0xBC,0x80,0x28,0x07,0x90,0x50,0xC3,0x7E,0x00,0x05,0x2F,0xC8,0x60,0x90,0x05,0x4F,0xD2,0xB3,0xFF,0xDF,0xD2,0x37,0xC5,0xB0,0x18,0x24,0x06,0x92,0x83,0xF2,0x27,0x50,0xD3,0x01,0x0D,0xD0,0x60,0x07,0x5B,0x00,0x02,0x3F,0xAE,0x5D,0x47,0x71,0x04,0x88,0x0D,0x12,0x03,0x01,0x24,0x47,0x38,0x90,0x1D,0x05,0xE8,0xF5,0x05,0x2C,0xCE,0x91,0x2D,0x82,0x39,0x02,0x9B,0x18,0x2C,0x4D,0x50,0xC3,0x01,0x1F,0xA0,0x0E,0xC0,0xEA,0x5B,0x10,0x8D,0xC3,0x72,0x30,0xA6,0x86,0x03,0x0E,0xA0,0x3B,0x00,0xDD,0x11,0xB8,0x2C,0x1F,0x3A,0x0E,0x20,0x50,0x65,0x1F,0xA0,0x66,0x14,0x2C,0xC0,0x56,0x15,0x13,0x70,0x00,0x08,0x08,0x50,0x25,0x11,0x52,0xA1,0xF4,0xA3,0x2C,0x1B,0x52,0xC1,0x11,0x13,0x28,0x2A,0x88,0xA8,0xE9,0x08,0x02,0x78,0x02,0x03,0x2D,0x01,0x29,0x95,0x11,0x00,0x8C,0xDD,0xD8,0x60,0x21,0x98,0x52,0x77,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const Win81IconFrame kWin81Frames_5811[3] = {{57, 57, 603, kWin81Png_5811_57x57}, {44, 44, 457, kWin81Png_5811_44x44}, {32, 32, 308, kWin81Png_5811_32x32}};
static const uint8_t kWin81Png_5812_57x57[251] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x39,0x00,0x00,0x00,0x39,0x08,0x06,0x00,0x00,0x00,0x8C,0x18,0x83,0x85,0x00,0x00,0x00,0xC2,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xD9,0xDB,0x09,0x85,0x30,0x10,0x45,0x51,0x4B,0xB0,0x44,0x4B,0xB1,0x94,0x94,0x94,0x52,0xEC,0x20,0x6A,0xF0,0x4B,0xF0,0x41,0xA2,0x66,0xCE,0xB8,0x37,0xF8,0xA5,0x81,0xBB,0x40,0xCC,0x78,0xED,0x3A,0x72,0x58,0xBA,0x08,0xA4,0x0A,0xEC,0xC9,0x6B,0x5D,0x22,0x53,0xFB,0xE2,0x72,0xF4,0xB7,0x7F,0xF8,0xD1,0x6D,0x6A,0x1C,0x99,0xA1,0x7F,0x40,0x26,0x90,0xB5,0x48,0x2B,0x3B,0x02,0x48,0x90,0x20,0x41,0xDA,0x45,0x2A,0x8D,0x75,0x20,0x6B,0x37,0x71,0x35,0xE4,0x54,0x60,0x9C,0xD4,0x90,0x43,0x01,0x72,0x90,0x42,0xEE,0x16,0x84,0x13,0x58,0x50,0x78,0xD1,0xBF,0xBB,0x28,0xA8,0x00,0x8B,0x91,0x55,0x0B,0x41,0x82,0x04,0x09,0x12,0x24,0x48,0x90,0x20,0x41,0x2A,0x21,0x93,0xE1,0x40,0x3A,0x41,0x46,0xEF,0xC8,0xE3,0x4F,0x77,0x5F,0x3C,0x78,0x4C,0xFE,0x47,0x04,0x12,0x24,0x48,0x90,0x20,0x41,0xBE,0x8C,0x5C,0x4E,0x8D,0x2F,0x6F,0xF0,0x63,0x53,0xE4,0x3A,0x5D,0x98,0x9A,0x45,0x0B,0x90,0xF1,0x6A,0x1E,0xF4,0x80,0xEC,0x37,0xE8,0xE9,0x3C,0x28,0x7D,0xBB,0x12,0x11,0x11,0x51,0x6E,0x06,0x70,0x27,0xC7,0xEF,0x56,0x5E,0x74,0xEF,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5812_44x44[213] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x2C,0x00,0x00,0x00,0x2C,0x08,0x06,0x00,0x00,0x00,0x1E,0x84,0x5A,0x01,0x00,0x00,0x00,0x9C,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xD8,0xD1,0x0D,0x40,0x30,0x10,0x80,0xE1,0x8E,0xD4,0x51,0x8C,0xD0,0x11,0x8C,0x60,0x64,0x1B,0x14,0x89,0x07,0x44,0x4E,0x4F,0xEA,0xAE,0x95,0xFF,0x4F,0x3C,0x48,0xEE,0xE1,0x8B,0xA0,0x25,0x04,0x32,0x2A,0x0B,0x01,0xAE,0x01,0xD5,0xCE,0x64,0xBB,0x52,0x6F,0xE0,0x2C,0x62,0xEE,0x06,0x7F,0x01,0xB6,0x7C,0xA6,0x00,0x03,0x06,0xDC,0x12,0xF8,0xED,0xE2,0x02,0xF8,0x09,0xAC,0x7E,0x81,0x3B,0x82,0x53,0xA1,0x77,0x6C,0x02,0x7C,0x18,0x88,0xEB,0x31,0x5F,0x90,0xDB,0x79,0xF4,0xDE,0x3D,0x4A,0x43,0xF1,0x02,0x76,0xC1,0x16,0x83,0x55,0x83,0x80,0x01,0x03,0x06,0xDC,0x2F,0x38,0x3B,0x07,0xD8,0xF4,0xBF,0x44,0xED,0x7B,0xD8,0x7C,0x87,0x07,0x18,0x30,0xE0,0x06,0xC1,0x8A,0xCF,0x2A,0xA9,0xC9,0x12,0xFC,0xFD,0x82,0xA0,0x00,0x0F,0xFB,0xB7,0x5C,0xEA,0xE2,0x0A,0x13,0x11,0x9D,0x5A,0x00,0xF9,0xDF,0x77,0x83,0x97,0xEF,0x25,0xFA,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5812_32x32[168] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x20,0x00,0x00,0x00,0x20,0x08,0x06,0x00,0x00,0x00,0x73,0x7A,0x7A,0xF4,0x00,0x00,0x00,0x6F,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xD5,0x3B,0x0E,0xC0,0x20,0x0C,0x03,0x50,0xEE,0x7F,0x0A,0xDF,0x34,0x5D,0x98,0x10,0x9F,0xB4,0xE0,0x04,0xA9,0xF6,0x84,0x58,0xF2,0xC4,0x27,0x29,0x45,0xA9,0xB1,0x26,0xE1,0x85,0xBD,0xFB,0x54,0xC0,0x68,0xDD,0x3B,0xA1,0x8D,0x20,0x1B,0x60,0x9F,0x00,0xB4,0xEB,0x16,0x20,0xF2,0x17,0x4C,0x01,0xAE,0x07,0x43,0x02,0xC0,0xFD,0x65,0x48,0x3D,0xA7,0x07,0x41,0x64,0xD3,0x0B,0xEB,0x7E,0x02,0x08,0x20,0xC0,0x6B,0x80,0x91,0x92,0x0D,0xC0,0x91,0x2B,0xA0,0xCC,0x0B,0x01,0xAE,0x05,0x2C,0x46,0xF6,0xB9,0x31,0x5E,0x0B,0x21,0x0D,0xA0,0xFC,0x32,0x0F,0x55,0xE0,0xB7,0xFA,0x7C,0x0B,0x07,0xBB,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const Win81IconFrame kWin81Frames_5812[3] = {{57, 57, 251, kWin81Png_5812_57x57}, {44, 44, 213, kWin81Png_5812_44x44}, {32, 32, 168, kWin81Png_5812_32x32}};
static const uint8_t kWin81Png_5813_57x57[549] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x39,0x00,0x00,0x00,0x39,0x08,0x06,0x00,0x00,0x00,0x8C,0x18,0x83,0x85,0x00,0x00,0x01,0xEC,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xDA,0xBF,0x4B,0xC3,0x40,0x14,0x07,0xF0,0xCC,0x22,0x12,0xC4,0x49,0x1C,0x8A,0x88,0x48,0x26,0xC1,0xC1,0xC5,0xA1,0x83,0x38,0xC7,0xD1,0xC9,0xFB,0x03,0x3A,0x3B,0x67,0x73,0x2F,0x8E,0x0E,0x59,0x9C,0x5D,0x1D,0x1C,0x82,0xA3,0x53,0x36,0xD7,0x1B,0xFC,0x03,0x82,0xFF,0x40,0xCC,0x0B,0xC9,0x71,0x4D,0x7B,0x3F,0x92,0x9C,0xED,0xBD,0xFA,0x0E,0x1E,0x1C,0xA5,0xA1,0xF7,0xE1,0x9B,0xBB,0x5C,0xD2,0x04,0x01,0xB5,0x2D,0x6C,0xA5,0xA1,0x11,0x12,0x0B,0xCC,0xE5,0x77,0xB7,0x12,0x59,0x6E,0xBE,0xE5,0x55,0x85,0xD6,0x03,0x57,0x9D,0xA6,0x9E,0x23,0x6B,0xE8,0x7F,0x40,0x96,0x84,0x1C,0x8B,0xF4,0xE5,0x8A,0x40,0x48,0x42,0x12,0x92,0x90,0xFE,0x22,0x31,0x6D,0xEB,0x08,0x39,0xF6,0x22,0x8E,0x0D,0x59,0x0C,0x30,0x16,0xD8,0x90,0x6C,0x00,0x92,0xA1,0x42,0x76,0x0E,0x48,0x35,0xB0,0x14,0xC3,0x8D,0xBE,0xED,0x41,0x29,0x16,0xE0,0x60,0xE4,0xA8,0x03,0x09,0x49,0x48,0x42,0x12,0x92,0x90,0x84,0x24,0x24,0x21,0x09,0x39,0x06,0xF3,0xB1,0x13,0x56,0x95,0x35,0x15,0xAA,0xEE,0xA2,0x9C,0x21,0xD7,0xF8,0xAC,0x38,0x91,0x90,0x49,0x55,0x65,0x53,0x89,0x34,0x96,0x04,0x33,0xB2,0x68,0xFF,0xC0,0x69,0x52,0x2C,0x24,0x64,0xD1,0xA6,0x09,0xDF,0x91,0xD3,0xC4,0x86,0x54,0xA5,0xA8,0x4B,0x33,0xC7,0x84,0xD4,0xA5,0xA8,0x4A,0x93,0x57,0x75,0xBE,0xB1,0x85,0x67,0xCC,0x33,0x22,0x45,0x8A,0x4B,0x69,0xAE,0x6F,0x59,0x76,0x8C,0x6C,0x53,0x7C,0x9F,0x1F,0x94,0x51,0x14,0x2D,0xD4,0xE7,0xF3,0xFE,0x42,0x9A,0x98,0x91,0x75,0x8A,0x00,0x52,0x20,0x87,0xA7,0xE9,0x03,0x52,0x9E,0x8B,0x06,0xE4,0xB0,0x34,0x3D,0x41,0xB2,0x76,0xEE,0xFD,0xBC,0xED,0x2E,0x21,0xE1,0x33,0x69,0x6E,0x32,0xAC,0x48,0x2E,0x2F,0x32,0x5D,0x64,0x67,0x01,0xE2,0xE8,0x90,0x72,0x8A,0x96,0xC8,0xFE,0x69,0x7A,0x80,0xE4,0x5D,0xC4,0xED,0xCD,0x89,0x00,0x42,0x7F,0x05,0x92,0xFF,0x09,0xB2,0xBB,0x6F,0x1C,0xD1,0x52,0x5D,0x8A,0x50,0xF7,0xF1,0xB1,0x40,0x42,0x5F,0x71,0xDD,0x64,0x4E,0x91,0xCD,0x2E,0xC3,0x55,0x9B,0xE8,0x52,0xEC,0x81,0xE4,0x7D,0x90,0xB9,0xE9,0x05,0x20,0x87,0x48,0x63,0x8A,0x50,0x8F,0xB3,0x23,0x81,0x84,0xBE,0x66,0x17,0xC4,0x6C,0x91,0x61,0x03,0x55,0xBF,0xCA,0xE5,0xEE,0x74,0x35,0xA6,0x08,0xF5,0xF4,0x70,0x28,0x90,0xD0,0xD7,0x20,0x79,0xE0,0x6B,0xD3,0xA5,0x38,0xA0,0x98,0xAF,0x48,0xEE,0x10,0xC9,0x51,0xA6,0xF8,0xF5,0x12,0x96,0xB3,0xBB,0x49,0x5D,0xD0,0x47,0x97,0xA6,0x4D,0x8A,0x97,0x17,0x67,0x62,0x4E,0x42,0x1F,0x55,0x9A,0xD5,0x60,0x62,0xD3,0x80,0x57,0x6D,0xD0,0x2D,0xD3,0x8C,0x7D,0x41,0x66,0x36,0xF3,0xEC,0xFA,0xEA,0x54,0x00,0xA1,0x6F,0x39,0x37,0x33,0x54,0xC8,0xEF,0xD7,0xBD,0xFA,0xD2,0x01,0x05,0x7D,0x6C,0xC8,0xA9,0xC3,0x55,0xB5,0x5B,0x53,0xF8,0x8D,0x5F,0x13,0xB1,0x66,0x52,0x74,0x07,0xD3,0x5E,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5813_44x44[411] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x2C,0x00,0x00,0x00,0x2C,0x08,0x06,0x00,0x00,0x00,0x1E,0x84,0x5A,0x01,0x00,0x00,0x01,0x62,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xD7,0x31,0x6E,0xC3,0x20,0x14,0x06,0x60,0xCF,0x99,0xAC,0x0E,0x19,0x3A,0x59,0x9D,0x2A,0x4F,0x96,0x3A,0xF4,0x1A,0xBE,0x41,0x39,0x42,0xA7,0xCC,0x5E,0xBB,0x77,0xCC,0xF0,0x96,0xCC,0xB9,0x43,0xC7,0x5E,0xA0,0xD7,0xF0,0x0D,0x28,0x0F,0x41,0x64,0x21,0x1B,0x70,0x8C,0xE1,0xB5,0x7A,0x48,0x4F,0x22,0x11,0x8A,0x3F,0xFD,0x7A,0x06,0x52,0x55,0x3C,0x32,0x0D,0xE9,0x19,0x0C,0x4E,0x01,0x5D,0xBB,0x46,0xE6,0x1B,0xE2,0xAF,0x81,0xA5,0x17,0x33,0xB7,0xF0,0x5F,0x80,0x73,0xBE,0x53,0x0C,0x66,0x30,0x83,0x29,0x81,0xEF,0x3D,0x5C,0x18,0x1C,0x02,0xAF,0xDE,0xC0,0x0B,0x82,0x45,0xA4,0xF7,0x9D,0x04,0x78,0xB2,0xA0,0x53,0x35,0x3A,0x48,0xFC,0xDC,0x95,0xBE,0x3D,0xFA,0x16,0x75,0x0E,0xB8,0x08,0x36,0x1A,0xBC,0x6A,0x21,0x83,0x19,0xCC,0x60,0x06,0x67,0x03,0xCB,0xAF,0x83,0xC0,0x4A,0x06,0xDE,0xE9,0xAF,0x1A,0x1E,0x4A,0xB5,0x82,0x36,0xAA,0xA4,0xA9,0x46,0x7F,0xE7,0x1C,0x60,0x54,0xC0,0x83,0x49,0x17,0x26,0x60,0x30,0xCF,0x1B,0xA8,0x81,0xE7,0xD2,0x5D,0x4A,0x59,0xEC,0xDA,0xC3,0x6B,0x6E,0x78,0x98,0xE8,0xF5,0xE3,0x28,0x3F,0x4F,0x8F,0xBA,0x70,0x6E,0x53,0x4E,0xFF,0x76,0x6E,0x04,0xDB,0x74,0xDF,0xFA,0x27,0xD9,0xB6,0xAD,0x2E,0x9C,0xDB,0x94,0x29,0x82,0xC1,0x03,0x06,0x52,0xE0,0x69,0xEF,0x62,0x2B,0x58,0x30,0xCE,0xA7,0xBD,0x4C,0x09,0x0C,0x11,0x60,0x20,0x01,0x76,0x77,0x06,0x0F,0x38,0x2E,0xE5,0xA8,0xFE,0x8B,0xFF,0x5B,0x15,0xDA,0x77,0xE5,0xF7,0xF9,0xE1,0x06,0xC6,0xB9,0x03,0x86,0x54,0xE0,0x64,0xFB,0x6E,0x00,0x1C,0x4E,0x59,0xFD,0x70,0x6F,0x1E,0x20,0x12,0x26,0x3C,0x9B,0x6E,0x24,0x18,0xAA,0x12,0x63,0xE1,0x54,0x8B,0xAD,0xA6,0x04,0x18,0x96,0x40,0x3F,0x97,0x5A,0x97,0x07,0x0C,0x64,0xD2,0x45,0xE8,0xEB,0xCB,0xB3,0xAE,0x00,0xBA,0x21,0x91,0x2E,0xDE,0x1F,0x6C,0x0F,0x9B,0xBB,0x44,0xF9,0x94,0xD5,0xC3,0x46,0x5F,0x8F,0x22,0x34,0x80,0xC5,0x1A,0x73,0x82,0x87,0x0D,0x2F,0x9C,0x2D,0xBD,0xD3,0xFC,0x02,0x89,0x4D,0x13,0xEB,0xCC,0x99,0xB0,0x19,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5813_32x32[330] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x20,0x00,0x00,0x00,0x20,0x08,0x06,0x00,0x00,0x00,0x73,0x7A,0x7A,0xF4,0x00,0x00,0x01,0x11,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0x96,0xBB,0x0D,0xC2,0x30,0x10,0x86,0xA9,0x29,0x10,0x15,0x05,0x55,0x44,0x99,0x29,0x18,0x81,0x0D,0xD8,0x82,0x9A,0x96,0x8E,0x82,0x01,0x6E,0x83,0x30,0x42,0xC4,0x2C,0x0C,0x90,0x0D,0x8E,0xFB,0x23,0x07,0x45,0x96,0x63,0x3B,0x8E,0xED,0x34,0xB6,0x74,0xBA,0xE4,0xA4,0xF8,0xBE,0x7B,0xD9,0xD9,0x6C,0xCA,0x52,0x8B,0xB5,0x95,0xDD,0xB1,0xAF,0x3D,0x29,0xC0,0xD4,0xB3,0x29,0x43,0x0B,0x16,0xAD,0x0D,0xC0,0x41,0x00,0xC9,0xCA,0x5D,0x00,0x72,0x4E,0x81,0x15,0xC0,0xAB,0x61,0x12,0x01,0x90,0xF7,0xC8,0x24,0x3A,0x73,0x4C,0x20,0x94,0xF3,0xD0,0xCB,0x76,0xFA,0x15,0x80,0x02,0x90,0x1D,0x80,0x3F,0xDB,0xB3,0x48,0x0B,0xBD,0x16,0xC0,0x5B,0x84,0xA1,0xD5,0xFE,0xDD,0x2C,0x80,0x05,0x37,0xEE,0x53,0x9C,0x56,0xCA,0xF9,0x20,0x95,0xD8,0xEF,0xB9,0x00,0xE0,0x9C,0x9A,0xC7,0x81,0x5F,0xB7,0x23,0x43,0xE3,0x5D,0xEC,0x7B,0x91,0x36,0x4A,0x09,0x6C,0xF7,0xC5,0x10,0xFD,0xF5,0x72,0xE2,0xBA,0xAE,0x7B,0x3D,0x64,0x61,0x59,0x97,0xFA,0x03,0x10,0x1C,0x22,0x7A,0x00,0x40,0x2B,0x00,0x4A,0x0E,0x30,0xAE,0xBD,0x01,0xC0,0x9E,0x85,0x48,0x00,0xE4,0x00,0xA0,0x90,0x5F,0x74,0xF2,0xF9,0xDB,0xD5,0x3B,0x1F,0xCD,0x07,0x00,0xD5,0x84,0xEE,0x2C,0x28,0x47,0x14,0x08,0x50,0x8D,0xA3,0x87,0x7C,0x9B,0x5D,0x1F,0x3D,0xB4,0x06,0x10,0xFF,0xBA,0x37,0xCC,0xFD,0x1F,0xC2,0x64,0x77,0x4E,0x44,0x00,0x00,0xE9,0x4E,0x2C,0x25,0x88,0x9B,0x85,0xA9,0xE8,0x1D,0x00,0x71,0xB3,0x20,0x9B,0x75,0x33,0x4B,0xD0,0xE1,0xBB,0x1F,0x29,0xFD,0xA9,0x7C,0xD2,0x2D,0x3D,0xE5,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const Win81IconFrame kWin81Frames_5813[3] = {{57, 57, 549, kWin81Png_5813_57x57}, {44, 44, 411, kWin81Png_5813_44x44}, {32, 32, 330, kWin81Png_5813_32x32}};
static const uint8_t kWin81Png_5814_57x57[571] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x39,0x00,0x00,0x00,0x39,0x08,0x06,0x00,0x00,0x00,0x8C,0x18,0x83,0x85,0x00,0x00,0x02,0x02,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xD8,0x31,0x4B,0xC3,0x40,0x14,0x07,0xF0,0x4E,0xF9,0x02,0x6E,0x99,0xE2,0x52,0x5C,0x8A,0x43,0x71,0x14,0x0A,0x42,0x17,0x97,0x42,0x27,0x33,0x48,0xA7,0x3A,0x38,0x3B,0x38,0x0B,0xCE,0x19,0x3A,0x4B,0xDC,0x05,0xBF,0x82,0x1F,0x21,0x93,0x8A,0x20,0x82,0x08,0x22,0x88,0x94,0x4E,0x0E,0x95,0x78,0xAF,0x24,0xE5,0x3C,0x2E,0xBD,0x77,0x49,0x2F,0x77,0xA9,0xEF,0xC1,0x7F,0x69,0xEE,0x68,0x7E,0xBD,0x26,0xEF,0x92,0x56,0x8B,0x8A,0x8A,0x8A,0x8A,0x8A,0x6A,0x51,0xF3,0xF9,0xBC,0xC7,0x32,0x96,0xA4,0xB7,0x49,0xC8,0x71,0x51,0x08,0x49,0x48,0x42,0x12,0x92,0x90,0x65,0xDB,0xC3,0x26,0x20,0x95,0x00,0x42,0x12,0x92,0x90,0x84,0x24,0xA4,0x89,0xF6,0xE0,0x3A,0x72,0x2D,0x00,0x42,0x12,0x92,0x90,0x84,0x24,0xE4,0x46,0x21,0xEB,0xEC,0x81,0x36,0x91,0x26,0x00,0x23,0x96,0x3E,0x4B,0x87,0xC5,0xE7,0xC6,0xF8,0x59,0xBA,0xD9,0xF1,0x46,0x22,0x43,0x96,0x36,0x8B,0x87,0xFC,0x6E,0x2F,0x1B,0x1F,0x36,0x05,0xD9,0xF9,0x57,0x1B,0xEB,0xC7,0xED,0x9D,0x80,0x25,0x62,0x49,0x58,0x52,0x49,0x92,0xEC,0x78,0xD0,0x04,0xE4,0x50,0x82,0x8B,0x0B,0x60,0x45,0x89,0x8D,0x63,0x2B,0x20,0x87,0xFC,0xB5,0xC7,0x4E,0x74,0xC4,0x32,0xD5,0x04,0xE6,0x81,0x79,0x03,0xD7,0xDA,0x03,0xDC,0x3D,0xB7,0x04,0x60,0xBA,0x86,0x8C,0x5C,0x6A,0xE2,0x9D,0x22,0xE0,0xDB,0xC9,0x69,0xFA,0xB4,0xBB,0x87,0x42,0xC1,0x38,0x18,0x2F,0x7C,0x3E,0x70,0x01,0x19,0x0A,0xD7,0xE0,0xF2,0x2F,0xFA,0x7E,0x76,0x9E,0x42,0x7D,0xDF,0x3F,0x28,0xA1,0x70,0x1C,0xC6,0x41,0xC1,0x3C,0xE1,0xAF,0x1B,0xD8,0x46,0xB6,0x39,0x64,0x2C,0x02,0xF3,0x5A,0x05,0xE5,0x81,0x79,0x09,0x2B,0x1A,0xDB,0x46,0x7A,0xDC,0x2A,0x2E,0x4F,0xEC,0xE5,0x70,0x90,0xFE,0xCC,0x66,0x4A,0xA8,0x0C,0x08,0xF3,0x60,0xBE,0xF0,0x63,0x04,0xB6,0x90,0x7D,0x6E,0x15,0x23,0x71,0x85,0x54,0x50,0x0D,0x20,0x24,0xB2,0x85,0xEC,0x72,0x48,0x69,0xA3,0x2F,0x82,0x3E,0xEF,0x1F,0xE8,0x00,0x17,0x1B,0x06,0x5B,0x48,0x9F,0x43,0x16,0xDE,0x54,0x64,0x50,0xB1,0x14,0xC0,0x45,0xD6,0xD9,0x27,0x75,0xC6,0xA0,0x90,0x2A,0x28,0x06,0x88,0x46,0x9A,0x2C,0x4C,0x1F,0x7C,0x3D,0x3A,0x96,0x22,0xE1,0x73,0xCC,0x7C,0xE7,0x91,0xB2,0x9B,0x0C,0xA6,0xBD,0x34,0x06,0xB9,0x0A,0xA8,0x03,0x75,0x01,0x99,0x60,0x81,0x70,0x0D,0xC2,0x66,0x01,0xD3,0x47,0xB9,0xDC,0xB9,0x80,0x8C,0xB0,0xC0,0xFC,0x26,0x83,0xDD,0x30,0x68,0xF5,0x49,0xC3,0xC8,0xA0,0xCC,0x4E,0x46,0x03,0x1A,0xB4,0x5C,0x28,0x7E,0xEF,0xFA,0x19,0x4D,0xD0,0x6D,0x42,0x06,0xFD,0xB8,0xB8,0x2C,0xB7,0x77,0xAD,0x69,0x35,0x97,0x4F,0x21,0xD3,0x9B,0x5B,0x74,0x1F,0xE4,0xA1,0x30,0xAF,0xF4,0x53,0x48,0x4D,0xD0,0x3F,0xCF,0x93,0x5F,0x57,0xD7,0xA8,0x46,0x9F,0x43,0x61,0x7C,0xA5,0xE7,0x49,0x5B,0xD0,0x5A,0xDF,0x0C,0x58,0x80,0xD6,0xFF,0x8E,0xC7,0xD2,0x35,0xEA,0xDE,0xDB,0x3A,0x83,0xD8,0xCA,0xEF,0x5D,0x7F,0x01,0x95,0x7A,0x30,0xBF,0x93,0xAB,0xF3,0x61,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5814_44x44[446] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x2C,0x00,0x00,0x00,0x2C,0x08,0x06,0x00,0x00,0x00,0x1E,0x84,0x5A,0x01,0x00,0x00,0x01,0x85,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0x97,0xBD,0x6A,0xC3,0x30,0x10,0xC7,0x35,0x79,0x0E,0x74,0xF3,0xE4,0x6E,0x59,0x42,0x07,0xD3,0xB1,0x10,0x28,0x78,0xC9,0x52,0xF0,0x94,0x25,0x63,0xDE,0xA0,0x43,0xDF,0x42,0x0F,0x52,0xE8,0xAB,0x78,0x2C,0x85,0x52,0xE8,0x92,0x35,0x64,0x76,0x71,0x75,0x41,0x01,0xF5,0xAA,0x0F,0x7F,0xC8,0x92,0x5A,0xEE,0x0F,0x7F,0x02,0x96,0x8D,0x7E,0x3A,0xEE,0x4E,0x17,0xC6,0x48,0x24,0x12,0x89,0x44,0x92,0x6A,0xDB,0x76,0x2D,0xBC,0x57,0xBC,0x4E,0x1D,0x78,0x8F,0x4D,0xC0,0x04,0x9C,0x1A,0xB0,0xAD,0xB0,0x52,0x05,0x36,0x42,0x11,0xF0,0xBF,0x05,0x16,0x1B,0x65,0xC2,0xB9,0xE2,0x2C,0x75,0xE0,0x1A,0x6D,0x5C,0xA7,0x0E,0x3C,0x0A,0x8A,0x80,0xFF,0x34,0xB0,0x87,0xC2,0xAA,0x84,0x57,0xF0,0xAD,0xB2,0x96,0xCB,0x67,0xD5,0x1C,0xC0,0x63,0x0B,0xAB,0x54,0x0F,0xE7,0x08,0x48,0x99,0x44,0x3F,0x7D,0xBD,0x5E,0x16,0xC2,0x5C,0xB8,0x11,0xEE,0x90,0x1B,0xB9,0x56,0xC4,0xCC,0xD3,0x5A,0x81,0xE5,0x1A,0x48,0x93,0x79,0x0C,0x60,0x48,0x9D,0x4C,0x6C,0xBE,0x30,0x44,0xD4,0x65,0xF8,0x66,0x11,0x12,0xF8,0x0A,0xC3,0xBE,0xDF,0xDD,0x3B,0x41,0xDF,0x6E,0x6E,0x7F,0x40,0xCF,0x3A,0x0A,0x2A,0xCF,0x4A,0x9C,0x06,0x87,0xC7,0xA7,0x0E,0x04,0xBF,0x26,0x58,0x58,0xFB,0x3A,0x9D,0xBA,0x8F,0xCD,0xC3,0xB0,0xF4,0xF0,0xD0,0x4F,0x33,0x59,0x60,0xE7,0x4D,0x3F,0xB7,0xBB,0x4E,0x95,0x0E,0xFA,0x72,0x20,0x10,0x40,0xA3,0x48,0x17,0x73,0x02,0x57,0xBA,0x22,0x3B,0x3E,0xBF,0x18,0xA1,0x55,0x58,0xC3,0x81,0xF8,0x9C,0xC0,0x2B,0x09,0xFC,0xAB,0xD0,0x74,0xD0,0x3D,0x60,0xDD,0xB9,0x3C,0x11,0x38,0x97,0xC0,0xDA,0x3C,0xC5,0xD0,0x3D,0x60,0xCF,0x8E,0x06,0x6C,0x82,0xB6,0xC1,0x46,0x07,0xC6,0x69,0xE0,0x03,0xD8,0xD6,0xD6,0x5C,0x6B,0x56,0x60,0x1D,0xEC,0xE4,0x94,0xF0,0x21,0x5D,0xD1,0xE9,0x0A,0xCC,0xD6,0x3D,0x06,0x5F,0x20,0x13,0x81,0xB9,0x0B,0xB6,0x4F,0xCB,0xF3,0x3E,0x5B,0x58,0x80,0x07,0x5D,0x1C,0x18,0x1A,0x5D,0xE3,0x05,0x0B,0x21,0x35,0xCA,0x17,0x20,0x5B,0x9E,0x1A,0xDE,0xE1,0x2C,0x94,0xF0,0xF0,0x03,0x91,0x76,0x0D,0x3F,0xE8,0x9D,0x86,0x85,0x56,0xF4,0xF1,0xD2,0x57,0x11,0x06,0x1B,0xE0,0x3D,0x14,0xE2,0xA8,0xBF,0x48,0xDF,0x07,0x0B,0x5F,0xF8,0xCA,0x80,0x25,0x29,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5814_32x32[302] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x20,0x00,0x00,0x00,0x20,0x08,0x06,0x00,0x00,0x00,0x73,0x7A,0x7A,0xF4,0x00,0x00,0x00,0xF5,0x49,0x44,0x41,0x54,0x78,0xDA,0x63,0x60,0x18,0x05,0xA3,0x80,0x0E,0xE0,0xCF,0x9F,0x3F,0xC1,0x40,0x9C,0x06,0xC5,0xC1,0x03,0xE1,0x80,0x34,0x64,0x3C,0xEA,0x00,0xBA,0xC7,0x37,0xBD,0x1D,0x80,0x61,0xD9,0xA8,0x03,0x68,0xE6,0x00,0x62,0xE3,0x9B,0x96,0x0E,0x20,0xCA,0xB2,0x51,0x07,0x50,0xC5,0x01,0x64,0xC6,0xB7,0x2F,0x54,0xCC,0x17,0x8A,0x29,0x72,0x00,0xB1,0xBE,0x4D,0x00,0x62,0x63,0x20,0x66,0xC3,0x62,0x06,0x1B,0x48,0x8E,0xD6,0x0E,0x60,0xBB,0xA1,0xA8,0xE1,0x00,0xC4,0x1B,0x80,0xF8,0x3F,0x1A,0x06,0x89,0x39,0xD0,0xCA,0x01,0xE0,0xE0,0x06,0x5A,0x30,0x01,0x8B,0xC5,0xE8,0x78,0x01,0xB5,0xE3,0x3B,0x01,0xEA,0xF3,0x05,0x20,0x0B,0x9E,0xA4,0x67,0xFF,0xBF,0xA5,0x6F,0x8A,0x61,0x31,0x48,0x0C,0x24,0x07,0xE5,0x4F,0xA0,0x66,0xEA,0x36,0x86,0x06,0x3B,0xD8,0x02,0x10,0xF8,0x71,0xED,0x3A,0x8A,0x23,0x40,0x6C,0x90,0x18,0x08,0x20,0x39,0xC2,0x81,0x5A,0x0E,0x60,0x83,0xC5,0x39,0xB2,0x45,0x30,0x47,0x60,0x13,0x83,0xA5,0x09,0x6A,0x38,0x00,0x16,0xF7,0x58,0x7D,0x0B,0xA2,0x71,0x58,0x0E,0xC6,0xA4,0xA4,0x01,0x5C,0x62,0x18,0x0E,0x40,0x77,0x04,0x2E,0xCB,0x71,0x3A,0x80,0x1C,0x30,0xA8,0x1C,0x40,0x71,0x14,0x90,0xE9,0x00,0xEA,0x25,0x42,0x32,0x1D,0x40,0xBD,0x6C,0x48,0x81,0x23,0x26,0x50,0xA5,0x20,0xA2,0x86,0x23,0x08,0x60,0xDA,0x58,0x8E,0x16,0x1D,0x44,0x55,0x46,0x00,0x29,0x24,0x38,0x25,0x05,0x34,0xE6,0x69,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const Win81IconFrame kWin81Frames_5814[3] = {{57, 57, 571, kWin81Png_5814_57x57}, {44, 44, 446, kWin81Png_5814_44x44}, {32, 32, 302, kWin81Png_5814_32x32}};
static const uint8_t kWin81Png_5815_57x57[365] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x39,0x00,0x00,0x00,0x39,0x08,0x06,0x00,0x00,0x00,0x8C,0x18,0x83,0x85,0x00,0x00,0x01,0x34,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xD8,0xD1,0x0D,0x83,0x20,0x10,0x06,0x60,0x47,0x70,0x04,0x47,0xE9,0x08,0x8C,0xD0,0x11,0x3A,0x82,0x23,0x74,0x14,0x46,0x70,0x14,0x9E,0x7C,0xEE,0x00,0x26,0x16,0x12,0x35,0x84,0x82,0xA1,0x86,0x3B,0x0F,0xF2,0xFF,0xC9,0x3D,0x34,0x12,0xC2,0x17,0x52,0x0E,0xED,0xBA,0xCC,0xCC,0xF3,0xBC,0xEE,0xD5,0xB5,0x9A,0xE6,0x91,0x16,0xF6,0xF0,0x91,0xEE,0x37,0x90,0x95,0x22,0xC7,0x00,0x39,0xD6,0x06,0x18,0x6C,0x19,0x5B,0xCF,0x12,0x48,0x37,0xCF,0x36,0xDF,0x20,0x09,0xA9,0xBD,0xC5,0x47,0xB1,0xC1,0x18,0x57,0xFA,0x04,0xB7,0x8F,0x99,0xA8,0xD6,0xBC,0x2C,0x8B,0xB2,0x35,0x46,0x4A,0xA5,0x90,0x26,0x00,0xFC,0x60,0xDD,0x82,0x83,0xE7,0xD3,0x09,0xEE,0x98,0x83,0x10,0x39,0xA6,0x2A,0x85,0xEC,0x6D,0xBD,0x23,0x8B,0x3C,0xB0,0x11,0x84,0x39,0xC1,0xAD,0xDB,0x7C,0xBD,0x18,0x64,0x70,0x82,0x7E,0x12,0x8B,0xCE,0x2D,0xC3,0x71,0xF2,0x5E,0x46,0x7A,0xBB,0xAA,0x2F,0x02,0x35,0xE5,0xEE,0x15,0x43,0x7A,0x58,0xF5,0xC7,0xAE,0xBA,0x71,0x8A,0xF3,0xB0,0x2C,0x82,0xF4,0x5A,0x4B,0x0E,0x92,0xBD,0x55,0x54,0xBF,0x93,0x39,0xED,0xA1,0xFA,0xFF,0x64,0x0E,0xA0,0xFA,0xD3,0x95,0x04,0x99,0xD1,0x27,0x5F,0x89,0x3E,0xF9,0xA2,0xE8,0x93,0x54,0x48,0x51,0x37,0x1E,0x2A,0xA4,0xA8,0xBB,0x2B,0x15,0x52,0xD4,0x5B,0x08,0xE9,0xC1,0xC3,0xF1,0x3E,0x59,0xAA,0x3D,0x50,0x21,0x8B,0x7C,0x19,0x28,0x05,0x00,0xF2,0xEE,0xAF,0x75,0x40,0x4A,0x40,0x72,0x5D,0xAC,0x81,0x04,0x92,0x01,0xC9,0xD9,0x03,0xEF,0x44,0xB2,0x01,0x80,0x04,0x12,0x48,0x20,0xDB,0x40,0x4A,0x6B,0x0F,0x54,0x48,0x51,0x00,0x20,0x81,0x04,0x12,0x48,0x20,0x5B,0xEB,0x93,0xA2,0xC6,0x20,0x08,0x82,0x20,0x08,0x82,0x20,0x08,0x22,0x34,0x5F,0x81,0xA7,0x14,0xE3,0x53,0x49,0xF2,0x88,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5815_44x44[322] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x2C,0x00,0x00,0x00,0x2C,0x08,0x06,0x00,0x00,0x00,0x1E,0x84,0x5A,0x01,0x00,0x00,0x01,0x09,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xD6,0xC1,0x0D,0x84,0x20,0x10,0x05,0x50,0x8F,0x96,0xB1,0x25,0x58,0x82,0x25,0x58,0x82,0x47,0x8F,0x96,0x40,0x09,0x96,0x60,0x29,0x5B,0x82,0x25,0x78,0xE2,0x4C,0x01,0x26,0xBB,0xE3,0xC6,0xDD,0x8C,0xC6,0x25,0x23,0xC2,0x00,0xC9,0x4C,0xF2,0x0F,0x42,0x0C,0x2F,0x71,0x40,0x8A,0xC2,0x52,0x5A,0xEB,0x1A,0xF2,0xDA,0x52,0x17,0xA9,0x57,0x8E,0xE0,0x1E,0x81,0xFB,0x1C,0xC0,0x0A,0x81,0x55,0x2A,0xA8,0x16,0xF2,0x3C,0xFB,0xE4,0x30,0x36,0x22,0xF0,0xF8,0xA7,0x65,0xD6,0x77,0x5B,0x4E,0xB0,0x41,0xA8,0x1D,0x7C,0x7B,0xFE,0xCD,0x9D,0x40,0xBF,0x73,0x26,0x56,0x9F,0xEE,0xE0,0x90,0x09,0x8D,0x4D,0x27,0xD0,0x38,0xFD,0x0D,0x0B,0x56,0x07,0x1C,0x35,0xEB,0x3B,0x55,0xCC,0x7E,0x1E,0x2E,0x60,0x07,0xDF,0xEB,0x2F,0xCB,0xD2,0x40,0x14,0x4A,0x43,0x3D,0x7B,0x67,0x0B,0x74,0x0E,0x75,0x26,0x1F,0xB0,0x9F,0x50,0xC1,0x26,0x0B,0x70,0x02,0x2D,0x41,0x03,0xA7,0xB2,0xE9,0x48,0x60,0xEE,0x63,0xCD,0xB6,0xB1,0xA8,0x60,0xD6,0x1F,0x87,0x0D,0x45,0x05,0xB3,0xFE,0x9A,0x6F,0x83,0xB9,0x2F,0x3F,0xA1,0xC1,0xBD,0x63,0x9F,0x96,0x90,0x07,0x4A,0xC9,0x05,0x76,0xBA,0xC0,0xC3,0x42,0xDD,0x61,0xE1,0x2E,0x75,0xB0,0x13,0xEA,0x36,0x98,0xBB,0x4F,0x05,0x1C,0x7A,0x63,0x85,0x06,0x7B,0xDF,0x58,0xA1,0xC1,0xDE,0x51,0x02,0x16,0xB0,0x6F,0xB0,0xEB,0x55,0x30,0x26,0x98,0x15,0x25,0x60,0x01,0x0B,0x38,0x43,0xB0,0xED,0x58,0x63,0x9D,0x93,0x92,0x92,0x92,0x92,0x4A,0xA3,0xDE,0xFF,0x04,0xCA,0xCD,0xDB,0xA6,0x2F,0xF4,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5815_32x32[269] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x20,0x00,0x00,0x00,0x20,0x08,0x06,0x00,0x00,0x00,0x73,0x7A,0x7A,0xF4,0x00,0x00,0x00,0xD4,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0x95,0xC1,0x0D,0x83,0x30,0x0C,0x45,0x33,0x42,0x47,0x62,0x14,0x8E,0x1C,0x3B,0x42,0x46,0x60,0x04,0x46,0x60,0x84,0x8C,0xC0,0x08,0x3D,0xE5,0xCC,0x00,0x91,0x8A,0x53,0xF9,0x10,0x21,0xD3,0x26,0xB6,0x45,0x11,0xB2,0xA5,0x2F,0x14,0x63,0xE9,0x3F,0xB0,0x93,0x38,0x47,0x44,0x8C,0xF1,0x09,0x7A,0xE7,0xA7,0xFB,0x47,0x80,0xB1,0x47,0x00,0x7F,0x86,0xD9,0x83,0xC8,0x4D,0x08,0x30,0xD5,0xD4,0x4B,0x01,0x02,0xE8,0x05,0xEA,0x77,0xB9,0x0C,0x10,0x8A,0x5C,0x8F,0x75,0x41,0x1B,0x60,0x44,0xB3,0xAC,0x15,0x7F,0xFF,0x82,0xEB,0x05,0xD7,0x6B,0x51,0x33,0xB6,0x7A,0xA4,0x94,0x06,0x90,0x47,0x0D,0x14,0x44,0xB7,0x33,0xA1,0x94,0xDF,0x77,0x9C,0x8F,0x2C,0xCC,0x3F,0x3A,0x9C,0x05,0xD0,0x7C,0x60,0x3E,0x4B,0x7A,0x7F,0x7D,0x00,0xCD,0x16,0x50,0xFD,0xFE,0x0A,0xA0,0x3D,0x84,0x94,0xD9,0x2F,0x00,0xD5,0x6D,0xC8,0x01,0x50,0x3D,0x88,0x9A,0x01,0x24,0x47,0x71,0x6D,0xBF,0x39,0x00,0x55,0x97,0x51,0xAD,0x59,0x33,0x80,0x64,0x7B,0xDD,0x17,0x40,0xD2,0x6F,0x2D,0x00,0xB6,0x99,0x01,0x34,0x03,0x68,0xF7,0x9B,0x03,0xA0,0x6A,0x66,0x00,0x5A,0x33,0xA0,0x9A,0xB3,0xB0,0xB0,0xB8,0x4C,0x6C,0x09,0x89,0xEC,0x37,0x80,0xA1,0x20,0x40,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const Win81IconFrame kWin81Frames_5815[3] = {{57, 57, 365, kWin81Png_5815_57x57}, {44, 44, 322, kWin81Png_5815_44x44}, {32, 32, 269, kWin81Png_5815_32x32}};
static const uint8_t kWin81Png_5816_57x57[352] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x39,0x00,0x00,0x00,0x39,0x08,0x06,0x00,0x00,0x00,0x8C,0x18,0x83,0x85,0x00,0x00,0x01,0x27,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0x9A,0x61,0x11,0x83,0x30,0x0C,0x85,0x91,0x80,0x84,0x4A,0x40,0x02,0x52,0x2A,0x01,0x09,0x48,0x98,0x04,0x24,0x4C,0x02,0x12,0x90,0x10,0x09,0x38,0xC8,0xC6,0xDD,0xFE,0x6C,0x6B,0x7B,0x65,0x77,0xBD,0x8C,0xF7,0xF2,0xEE,0x10,0xF0,0xF8,0x78,0x4D,0x48,0xD3,0x75,0x2E,0x17,0xA7,0x54,0x75,0xD1,0x77,0xCD,0x88,0x26,0xE3,0x87,0xC9,0xFD,0xF9,0xF4,0x68,0x26,0x83,0x7E,0x0B,0x92,0xA6,0x30,0xD0,0x5C,0xE0,0x69,0x26,0x72,0x89,0x47,0x33,0x93,0x4B,0x48,0x9A,0xC2,0x40,0x73,0x81,0xA7,0x99,0xC9,0x25,0x16,0xCD,0x42,0x2E,0x0F,0x4D,0x48,0x34,0xF7,0x8C,0x49,0x41,0x32,0x79,0x2F,0xD0,0x8C,0x28,0x26,0xA7,0x82,0x49,0x41,0x31,0x39,0x68,0x59,0x11,0x3D,0x97,0x76,0x34,0x13,0x45,0x3C,0x36,0xCC,0xA5,0x0D,0xCD,0x4C,0x7D,0x1B,0x1B,0xE5,0xD2,0x94,0xE6,0x9A,0x28,0xE0,0x43,0xA3,0x5C,0x9A,0xD1,0x1C,0x33,0x9D,0xCA,0xD0,0x20,0x97,0xA6,0x34,0x53,0x59,0x92,0x5F,0x5A,0xB2,0x8A,0x5C,0x9A,0xD1,0xCC,0xB5,0x65,0xDB,0x59,0xA3,0x15,0xB9,0x34,0xA5,0x79,0xD3,0x6B,0x48,0x5E,0x5F,0xCB,0xF1,0x32,0xC3,0x59,0x93,0x7D,0x45,0x9E,0xFE,0x51,0xEB,0x29,0xB3,0x89,0x93,0xF6,0x2A,0x12,0x06,0x93,0x5A,0x7D,0x76,0x5C,0xD8,0xE4,0xC6,0x90,0xC9,0xDE,0x4F,0x57,0x9A,0x3A,0x09,0xDF,0xF1,0x50,0xF4,0xAE,0xF0,0x7F,0x21,0x14,0xFF,0x93,0x14,0x93,0x01,0x8A,0x19,0x8F,0x4F,0xEB,0x7C,0xEE,0xCA,0x3B,0x41,0xDF,0xD1,0x29,0x96,0x6E,0xB5,0x66,0x14,0x93,0x14,0xF7,0x93,0x14,0x37,0xCD,0x82,0x4E,0x31,0x30,0x50,0xA4,0xD8,0xE3,0xA1,0xD8,0xC8,0x12,0x74,0x8A,0x81,0x81,0x22,0xC5,0xBE,0x2B,0xFE,0xE6,0xB2,0xCB,0xD5,0x56,0x0F,0x8D,0x34,0x5D,0xB0,0xBD,0x0A,0x55,0x68,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5816_44x44[315] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x2C,0x00,0x00,0x00,0x2C,0x08,0x06,0x00,0x00,0x00,0x1E,0x84,0x5A,0x01,0x00,0x00,0x01,0x02,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0x99,0x7D,0x0D,0xC3,0x20,0x10,0xC5,0x2B,0xA1,0x12,0x26,0x01,0x09,0x93,0x30,0x09,0x95,0x30,0x49,0x27,0x01,0x09,0x93,0x30,0x09,0x93,0x70,0x0E,0x28,0x4D,0x9A,0x85,0x35,0xF4,0x03,0x02,0xC7,0xBD,0xB5,0x2F,0xE9,0x9F,0x85,0xD7,0x5F,0x1F,0x70,0x40,0xD7,0x5D,0x52,0x2A,0xE7,0x9C,0x71,0xBF,0xBA,0x21,0x98,0xE6,0xC0,0x30,0x21,0x18,0xB6,0x50,0x94,0xBD,0xC1,0xE7,0xC2,0x30,0xA1,0xE5,0x18,0x82,0x32,0xA3,0x51,0xB6,0x50,0x94,0x23,0x39,0xD6,0x4D,0x79,0x25,0xC7,0xEA,0x29,0x33,0x1A,0x65,0x0B,0x45,0x79,0x25,0xC7,0x75,0x29,0xFB,0xC6,0xEF,0xC1,0xD3,0x17,0xCA,0x71,0x3D,0xCA,0xBE,0xE1,0x4F,0xD0,0xC9,0x3B,0xC3,0x34,0x8B,0x52,0xF6,0x0D,0x0F,0x8B,0x8E,0x92,0x4C,0x6F,0xE4,0x58,0x8C,0x72,0x92,0xE9,0x8D,0x1C,0x8B,0x52,0x3E,0x6C,0x7A,0x27,0xC7,0xA2,0x94,0xA5,0x35,0x8D,0x85,0xD7,0xF4,0x57,0x66,0x80,0x7D,0x0E,0xE5,0xD6,0x1F,0x30,0xEC,0x4D,0x6F,0xEA,0xF4,0x57,0x86,0x35,0x46,0xE2,0x01,0x33,0xE8,0x72,0x06,0x1C,0x15,0x58,0x9E,0xEB,0x4C,0x6B,0x11,0xBA,0x54,0xA0,0x00,0xAA,0xB3,0x70,0x44,0xE8,0x52,0xE2,0xFB,0xB6,0x25,0x5D,0xCA,0x78,0x5F,0xBC,0xF8,0xF9,0x96,0x97,0x05,0xB7,0x49,0x3A,0x8B,0xF8,0x26,0x05,0xFC,0xD9,0xB6,0x48,0x8C,0x44,0xD7,0xA0,0xD1,0x85,0x3B,0x48,0x81,0x3B,0xAA,0x62,0x24,0xBA,0x06,0x8D,0x2E,0xDC,0x81,0x36,0xDC,0x95,0x01,0x23,0xD1,0xC5,0xBB,0xF6,0xBA,0x74,0x40,0x23,0x55,0xDB,0x75,0x54,0xAA,0xE6,0xB6,0xA1,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5816_32x32[213] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x20,0x00,0x00,0x00,0x20,0x08,0x06,0x00,0x00,0x00,0x73,0x7A,0x7A,0xF4,0x00,0x00,0x00,0x9C,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0x97,0xE1,0x09,0x80,0x20,0x10,0x85,0x1D,0xA5,0x51,0x1A,0xA5,0x51,0x1A,0xC5,0x51,0x6E,0x14,0x47,0x68,0x03,0x53,0x10,0x12,0x91,0xE0,0xE0,0xEC,0xB3,0xE8,0x81,0x7F,0xED,0xDD,0xE7,0xCB,0x3B,0x9D,0xFB,0xA5,0x50,0xBC,0xB4,0x51,0x06,0xA4,0x18,0x08,0x94,0x81,0x1D,0xA5,0x90,0x3E,0xBA,0x56,0x06,0x02,0x9D,0x03,0x8C,0x82,0xA0,0x14,0x9A,0x1C,0x3C,0x4F,0xA1,0xC9,0x01,0x46,0x21,0x9A,0x53,0xC8,0x95,0x94,0xCD,0xBC,0x32,0x07,0x36,0x14,0x72,0x15,0xD5,0x86,0x5E,0x99,0x03,0x73,0x0A,0xB7,0x26,0x3A,0x39,0x18,0x42,0x61,0x84,0x72,0x81,0x3E,0xAD,0x45,0x13,0xB0,0x11,0x3A,0xE6,0x34,0x80,0x1F,0x01,0x1A,0x42,0xFC,0x37,0xC4,0x2F,0x22,0xFC,0x2A,0x7E,0x4D,0x33,0x9A,0xA1,0x1D,0xCB,0x4C,0xAD,0x18,0x1D,0x46,0xF0,0x71,0x0C,0x1D,0x48,0xF1,0x91,0x9C,0x79,0x9A,0x7D,0x52,0x27,0xF9,0x8E,0x92,0x9E,0xB0,0x62,0x27,0xD4,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const Win81IconFrame kWin81Frames_5816[3] = {{57, 57, 352, kWin81Png_5816_57x57}, {44, 44, 315, kWin81Png_5816_44x44}, {32, 32, 213, kWin81Png_5816_32x32}};
static const uint8_t kWin81Png_5817_57x57[502] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x39,0x00,0x00,0x00,0x39,0x08,0x06,0x00,0x00,0x00,0x8C,0x18,0x83,0x85,0x00,0x00,0x01,0xBD,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0x98,0xB1,0x4A,0xC4,0x40,0x10,0x86,0xAF,0x3C,0x44,0x64,0x11,0x8B,0x43,0x2C,0x82,0x88,0x48,0x5A,0x0B,0x1B,0x8B,0x14,0x62,0xBD,0x96,0x56,0xEE,0x03,0x5C,0x2D,0x96,0xE9,0xAE,0x17,0x4B,0x5B,0x6B,0x5B,0x0B,0x8B,0x60,0xE9,0x0B,0xD8,0x6E,0xE1,0x03,0x1C,0xD6,0x81,0xB8,0x13,0xE2,0x92,0x1B,0x77,0x93,0x35,0xE4,0xE2,0x4D,0x98,0x81,0x1F,0x86,0x25,0x90,0xFD,0xF8,0xD8,0x4C,0x92,0xC9,0x84,0x8B,0x8B,0x8B,0x8B,0x8B,0xAB,0xAC,0x3C,0xCF,0xA5,0x49,0xEA,0x88,0x1C,0x13,0x64,0xEA,0x0B,0x43,0x32,0x24,0x43,0x32,0x24,0x43,0x76,0x1D,0x0F,0x63,0x80,0x6C,0x05,0x60,0x48,0x86,0x64,0x48,0x86,0x64,0xC8,0x75,0x8C,0x87,0x4D,0x87,0xEC,0x05,0x80,0x21,0x19,0x92,0x21,0x19,0x92,0x21,0x47,0x05,0x39,0xE4,0x0C,0xFC,0x4F,0xC8,0x75,0x02,0xDC,0x99,0x44,0xB5,0x6B,0xA2,0x6A,0x6D,0x34,0x90,0x00,0x33,0x73,0xDC,0x6F,0xE6,0x02,0xA5,0x0A,0x99,0x34,0xDC,0x33,0x19,0x03,0x24,0x98,0x9A,0xC2,0x7A,0xF1,0xB6,0x25,0x4C,0xB2,0x2A,0xA2,0xBA,0x76,0x8A,0x6D,0x52,0x84,0xB4,0x16,0x0D,0x58,0x6A,0x52,0x54,0x49,0x7D,0x36,0xA9,0x41,0x62,0x8B,0xCB,0x1A,0xE4,0xD2,0x67,0x93,0xDA,0x78,0xF0,0x59,0x6C,0xB4,0x49,0x62,0x88,0x07,0x58,0x6C,0xB4,0x49,0x09,0xB2,0xCD,0xA2,0xD7,0x26,0x25,0x48,0x51,0xB7,0xF8,0x7A,0xBF,0x57,0xC4,0x71,0xBC,0x92,0xF7,0xC7,0x5D,0x6C,0x53,0x50,0x82,0x94,0xD8,0x22,0x00,0x79,0x20,0xB1,0x4D,0x49,0x05,0x52,0xE0,0xB3,0xD8,0x02,0xB9,0x62,0x93,0xD4,0xD7,0x83,0xD9,0xB8,0xFA,0x39,0x7B,0x5F,0x2F,0xDB,0xBF,0x20,0x61,0xAD,0x76,0x36,0x15,0xC9,0x4F,0x24,0xB3,0x71,0x5D,0x7F,0xC8,0x60,0x48,0xF4,0x00,0xD2,0x43,0x7D,0x46,0xF5,0x72,0x0D,0xB6,0x18,0x08,0xD9,0x8F,0xCD,0x21,0x0B,0x5B,0x84,0x5C,0x5D,0x1E,0x59,0x40,0xE8,0x1D,0x90,0x9A,0x12,0xA0,0x72,0xCD,0xC4,0x1B,0x79,0x68,0x21,0xA1,0xF7,0xCC,0x4D,0x45,0xD6,0xE2,0x1F,0x20,0x35,0x59,0x8B,0x90,0xC5,0xFC,0xC0,0x42,0x42,0xDF,0xF0,0x16,0xA4,0x48,0x5A,0x84,0x3C,0xDC,0xEE,0x5B,0x48,0xE8,0x1B,0x20,0x35,0x49,0x8B,0x1D,0xA2,0xC8,0x59,0xEC,0x10,0x4D,0xD2,0xE2,0xC7,0x93,0x28,0xE6,0xD7,0x51,0x19,0xE8,0xC9,0xD9,0x0C,0xB1,0x78,0x76,0x7A,0x62,0xCF,0x24,0xF4,0xA4,0x6C,0x9A,0xCD,0xC8,0xB6,0x0D,0xBB,0x5E,0xD0,0x03,0x6D,0xCA,0x4D,0x81,0xCC,0x42,0xCE,0xD9,0xC5,0xF9,0xB1,0x05,0x84,0x3E,0xF0,0x6C,0x66,0xA4,0x20,0x3F,0x9F,0x77,0xCA,0xD1,0x01,0x81,0x9E,0x1A,0x64,0xD2,0xE3,0x53,0x15,0xA7,0xFC,0x8D,0xF2,0x0D,0xA3,0x5C,0x09,0x8C,0xBA,0xB1,0x30,0xAC,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5817_44x44[381] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x2C,0x00,0x00,0x00,0x2C,0x08,0x06,0x00,0x00,0x00,0x1E,0x84,0x5A,0x01,0x00,0x00,0x01,0x44,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0x96,0x31,0x0E,0xC2,0x30,0x0C,0x45,0x3B,0x22,0x26,0xC4,0xC0,0xC0,0x54,0x31,0xA1,0x4E,0x48,0x0C,0x5C,0xA3,0x37,0x80,0x91,0xB1,0x13,0x73,0x57,0x76,0x46,0x06,0x2F,0xCC,0xDC,0x81,0x91,0x0B,0x70,0x0D,0x0E,0x50,0x29,0xD4,0x51,0x82,0x82,0xD5,0xA6,0x10,0x0A,0xF1,0x60,0x4B,0x5F,0xB2,0xE2,0x48,0x7D,0xFA,0xB2,0x9D,0x26,0x89,0x84,0x84,0x84,0x84,0x84,0x84,0x89,0xAA,0xAA,0xF2,0x5A,0xA5,0xA3,0x9C,0x3B,0x70,0x49,0x25,0xC0,0x02,0xCC,0x0D,0xD8,0x37,0x58,0x5C,0x81,0x5B,0xA1,0x04,0x58,0x80,0xB9,0x00,0x87,0x0E,0x56,0x4C,0xE0,0x20,0x28,0x01,0x16,0xE0,0x7F,0x02,0xF7,0x38,0x58,0x5B,0xA7,0xB6,0xFD,0x25,0x70,0x1F,0x2E,0x16,0xB5,0x06,0x4E,0x6D,0x60,0xCE,0xD8,0x02,0x2F,0xF0,0x4C,0x5D,0x86,0x1B,0x94,0xA9,0x2F,0xB8,0x02,0x17,0x06,0x36,0xAD,0xA5,0x8C,0x52,0x73,0xA7,0xE0,0x08,0x6C,0xDD,0x05,0x07,0x18,0xA8,0xCB,0xD1,0x5F,0x2C,0x8F,0xBB,0x8D,0x2E,0x47,0x5F,0x4F,0xD4,0xDD,0xF3,0x7E,0xA2,0x0E,0xBB,0xA9,0x16,0xE6,0xD4,0x65,0x0E,0xC0,0x2F,0xEE,0xAE,0xF3,0x99,0xCA,0xB2,0x4C,0x0B,0x73,0xEA,0x32,0x07,0xE0,0x97,0xDE,0x6D,0x01,0x06,0xF7,0x6E,0xF4,0x17,0xCB,0xED,0x5D,0x6C,0x05,0x0B,0x8C,0x39,0xED,0x65,0x2E,0xC0,0xF0,0x06,0x30,0xB0,0x00,0xA6,0x9B,0xC1,0x03,0xFC,0xB9,0xCB,0x1D,0x6B,0x2D,0xA8,0x46,0xF6,0xAE,0xBA,0x1E,0xC7,0x4F,0x60,0xCC,0x09,0x30,0x24,0x31,0xA3,0x69,0xEF,0x76,0x00,0x87,0xF5,0x72,0x8F,0xC0,0x10,0x00,0x0C,0x6C,0xDC,0xFD,0x40,0x29,0x0B,0x77,0xAD,0x6E,0xA7,0x91,0x96,0x07,0x18,0xD8,0xB8,0x8B,0xA0,0xAB,0xE5,0x5C,0xAB,0x03,0x3A,0x65,0xE1,0x2E,0xFE,0x3F,0xD8,0x1E,0x36,0xFF,0x12,0xF1,0x5D,0xAE,0x3F,0x76,0xF7,0xF5,0x28,0x82,0x76,0xC0,0xA2,0xEE,0xFF,0x04,0x2E,0xBF,0x18,0x38,0x2B,0xFD,0xF8,0x3C,0x00,0x12,0x87,0x13,0xA4,0xA8,0xF3,0x1D,0xA2,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5817_32x32[321] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x20,0x00,0x00,0x00,0x20,0x08,0x06,0x00,0x00,0x00,0x73,0x7A,0x7A,0xF4,0x00,0x00,0x01,0x08,0x49,0x44,0x41,0x54,0x78,0xDA,0x63,0x60,0x18,0x05,0xA3,0x80,0x0E,0xE0,0xCF,0x9F,0x3F,0x19,0x40,0xDC,0x00,0xC5,0x19,0x03,0xE1,0x80,0x06,0x64,0x3C,0xEA,0x00,0xBA,0xC7,0x37,0xBD,0x1D,0x80,0x61,0xD9,0xA8,0x03,0x68,0xE6,0x00,0x62,0xE3,0x9B,0x96,0x0E,0x20,0xCA,0xB2,0x51,0x07,0x50,0xC5,0x01,0x94,0xC4,0x37,0xB5,0x1C,0x40,0xAA,0x65,0x15,0x40,0x6C,0x00,0x15,0x53,0x80,0xF2,0xE9,0xEA,0x00,0x87,0xFF,0x87,0xB8,0x40,0xF8,0x00,0x88,0x06,0xF1,0xE9,0xE9,0x00,0x90,0x6F,0x39,0x80,0x16,0x6F,0x00,0xE2,0xFF,0x20,0x1A,0xC4,0x87,0x85,0x02,0x3D,0xE2,0xDB,0x03,0x68,0xA9,0x02,0xD4,0x72,0x18,0x56,0x80,0x85,0x02,0x4D,0x53,0x37,0x94,0x2D,0x00,0xB4,0x70,0xC1,0xFA,0x4E,0xB1,0xFF,0x53,0xCA,0xA4,0xFE,0x83,0x68,0x10,0x1F,0x16,0x0A,0xB4,0x76,0x40,0x00,0xCC,0xF7,0xF1,0x01,0x4A,0xFF,0xB5,0xB4,0xB4,0xC0,0x34,0x72,0x28,0xD0,0xDA,0x01,0x60,0xDF,0x83,0x2C,0x04,0xF9,0x1E,0xE4,0x00,0x10,0x0D,0x75,0x00,0x38,0x14,0xC8,0x4D,0x03,0x44,0x89,0x21,0xC7,0x3D,0x16,0x07,0x80,0x43,0x81,0xA6,0xB5,0x21,0xCC,0xF7,0x78,0x1C,0xB0,0x80,0x96,0x96,0xA3,0xA4,0x7C,0x50,0xE2,0x03,0x39,0x00,0x9A,0x08,0x69,0x1F,0x0A,0xC8,0xBE,0x07,0xE1,0x27,0xEB,0xF9,0xC0,0xBE,0x07,0xD1,0x68,0x0E,0x58,0x40,0x73,0xDF,0x23,0x3B,0x02,0x9B,0x38,0xD5,0x43,0x01,0xDD,0xF7,0x04,0xA2,0x80,0xBA,0xA1,0x80,0xCB,0xF7,0x04,0x1C,0x40,0xDD,0x50,0x00,0x1A,0xF6,0x81,0xC4,0x28,0xF8,0x00,0xD2,0x07,0x00,0xFC,0xC1,0x41,0x6B,0xE6,0x26,0x2F,0x2C,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const Win81IconFrame kWin81Frames_5817[3] = {{57, 57, 502, kWin81Png_5817_57x57}, {44, 44, 381, kWin81Png_5817_44x44}, {32, 32, 321, kWin81Png_5817_32x32}};
static const uint8_t kWin81Png_5818_57x57[520] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x39,0x00,0x00,0x00,0x39,0x08,0x06,0x00,0x00,0x00,0x8C,0x18,0x83,0x85,0x00,0x00,0x01,0xCF,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xDA,0x31,0x4B,0xC3,0x40,0x14,0x07,0xF0,0x8E,0x45,0x44,0x82,0x38,0x14,0x71,0x08,0x22,0x22,0x59,0x1D,0x5C,0x1C,0x32,0x88,0xF3,0x39,0x3A,0x79,0x1F,0xA0,0xB3,0x38,0x66,0x73,0x17,0x47,0x87,0x2E,0xCE,0xAE,0x0E,0x0E,0xC1,0xD1,0x2F,0xE0,0x7A,0x83,0x1F,0xA0,0x38,0x07,0xCE,0x7B,0x21,0x1E,0xD7,0xF3,0x2E,0x39,0xD3,0xA4,0xED,0x0B,0xEF,0xE0,0x0F,0x47,0x08,0xB4,0x3F,0xFE,0x5C,0x5E,0x5B,0x3A,0x1A,0xD1,0xA2,0x45,0x8B,0x16,0x2D,0x5A,0xE5,0x2A,0x8A,0x82,0xA9,0x64,0x8E,0xB0,0x21,0x21,0x33,0x5F,0x08,0x49,0x48,0x42,0x12,0x92,0x90,0x6D,0xC7,0xC3,0x10,0x90,0x8D,0x00,0x42,0x12,0x92,0x90,0x84,0x24,0x64,0x1F,0xE3,0x61,0xD3,0x91,0x9D,0x00,0x08,0x49,0x48,0x42,0x12,0x92,0x90,0x83,0x42,0xAE,0x72,0x06,0xAE,0x13,0xD9,0x27,0xE0,0x4E,0x25,0x36,0xEE,0x89,0xAB,0x6B,0x83,0x41,0x02,0x66,0xE2,0x78,0xBD,0x89,0x0B,0x8A,0x15,0x99,0xD6,0xBC,0x66,0x3A,0x04,0x24,0x34,0x35,0x86,0xEB,0xF2,0x7D,0x2B,0x52,0xC9,0xAB,0x44,0xD5,0xBD,0x63,0xBB,0x4D,0x8C,0x48,0xDD,0xA2,0x82,0x65,0x2A,0xB2,0x4A,0xE6,0x6B,0x13,0x1B,0xD2,0x6E,0x71,0x6E,0x20,0xE7,0xBE,0x36,0x97,0x01,0xCC,0x54,0xA4,0x23,0xB3,0x1E,0x91,0xBE,0x16,0x6B,0xDB,0x5C,0x06,0x29,0x7D,0xE9,0x09,0x59,0xD7,0x62,0x6D,0x9B,0x98,0x90,0x4D,0x2D,0x7A,0xDB,0xC4,0x84,0x8C,0xCC,0x16,0xDF,0x1E,0xF6,0x64,0x92,0x24,0x0B,0xF9,0x78,0xDA,0xB5,0xDB,0x8C,0x30,0x21,0x99,0xDD,0x22,0x80,0x3C,0x48,0xBB,0x4D,0x86,0x05,0x19,0xD9,0x67,0xB1,0x01,0xB9,0xD0,0x26,0x0A,0xA4,0xD1,0x22,0xFF,0x3D,0x7B,0xDF,0xAF,0xDB,0x7F,0x90,0x70,0xCD,0x38,0x9B,0xBC,0x8B,0x19,0xB8,0x0E,0xA4,0x30,0x1F,0x32,0x36,0xD2,0x7A,0x00,0x89,0x2E,0x90,0x21,0x73,0x32,0xE4,0xAB,0x56,0xD0,0x1F,0x1A,0xCC,0x16,0x03,0x91,0xDD,0xB4,0xB9,0xCA,0x65,0xB7,0x08,0xB9,0xBA,0x3C,0xD2,0x40,0xD8,0x3B,0x90,0x02,0x13,0x90,0xBB,0x66,0xE2,0x0D,0x3B,0xD4,0x48,0xD8,0x7B,0xE6,0x26,0x47,0xDB,0xE2,0x3F,0x90,0x02,0x6D,0x8B,0x90,0xFB,0xE9,0x81,0x46,0xC2,0xBE,0xE6,0x53,0x10,0x47,0xD9,0x22,0xE4,0xF1,0x76,0x5F,0x23,0x61,0x5F,0x83,0x14,0x28,0x5B,0x6C,0x11,0x8E,0xAE,0xC5,0x16,0x11,0x28,0x5B,0xFC,0x7C,0x8E,0xE4,0xF4,0x3A,0x2E,0x03,0x7B,0x74,0x6D,0x86,0xB4,0x78,0x76,0x7A,0xA2,0xCF,0x24,0xEC,0x51,0xB5,0xA9,0xDE,0x0C,0x6B,0x7A,0xC3,0xAE,0x0F,0xE8,0x81,0x6D,0xB2,0x4D,0x41,0xE6,0x21,0xE7,0xEC,0xE2,0xFC,0x58,0x03,0x61,0x1F,0x78,0x36,0x73,0x54,0xC8,0xAF,0x97,0x9D,0x72,0x74,0x40,0x60,0x8F,0x0D,0x99,0x76,0xF8,0x54,0xB5,0x53,0xFE,0x8C,0xF2,0x03,0xF6,0x45,0x28,0x11,0xC2,0x41,0x96,0x72,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5818_44x44[394] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x2C,0x00,0x00,0x00,0x2C,0x08,0x06,0x00,0x00,0x00,0x1E,0x84,0x5A,0x01,0x00,0x00,0x01,0x51,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xD6,0xB1,0x6E,0x83,0x30,0x10,0x06,0x60,0x46,0xD4,0x29,0xCA,0x90,0xA1,0x13,0xEA,0x54,0x31,0x21,0x65,0xE8,0x6B,0xF0,0x06,0xED,0x98,0x91,0x29,0x33,0x6B,0xF7,0x8C,0x19,0x6E,0xE9,0xDC,0x77,0xC8,0x98,0x17,0xE8,0x6B,0xF0,0x00,0x48,0xAE,0xCF,0xB2,0x91,0x39,0x81,0x09,0xD4,0x85,0x1B,0xEE,0xA4,0x5F,0xB2,0x30,0x52,0x3E,0x9D,0xCE,0x0E,0x49,0x22,0x25,0x25,0x25,0x25,0x25,0x65,0xAB,0x6D,0xDB,0x52,0xA7,0xF6,0x52,0x72,0x07,0xD7,0x34,0x02,0x16,0x30,0x37,0x70,0xE8,0x60,0x71,0x05,0x8F,0xA2,0x04,0x2C,0x60,0x2E,0xE0,0xA5,0x07,0x6B,0x4B,0xF0,0x22,0x94,0x80,0x05,0xBC,0x26,0x38,0xE2,0xC1,0x3A,0x79,0x7B,0xA7,0xFF,0x04,0xC7,0xE8,0x62,0xA5,0x93,0x7A,0x7B,0xA9,0x7D,0xC6,0x16,0x5C,0xE0,0x33,0x75,0x7B,0xFA,0xC0,0xD8,0xFD,0x82,0x2B,0xB8,0xB2,0xD8,0x4C,0x47,0xD9,0x64,0xF6,0x9D,0x8A,0x23,0xD8,0x75,0x17,0x3C,0x30,0xD0,0x2E,0xCF,0x45,0x81,0x8E,0xF2,0x02,0x91,0xC0,0x43,0xDD,0x1D,0xEC,0xF2,0x5C,0xB0,0xA2,0x89,0x04,0xEE,0xBA,0xFB,0xFD,0x79,0x50,0x97,0xF3,0xB3,0x09,0xAE,0x69,0x97,0x39,0x80,0x7B,0xDD,0x7D,0x2F,0x5F,0x54,0x9E,0xE7,0x26,0xB8,0xA6,0x5D,0xE6,0x00,0xEE,0xCD,0xEE,0x08,0x18,0xFC,0x77,0x37,0x05,0xD3,0xD9,0xC5,0x51,0x70,0x60,0x5C,0xD3,0x59,0xE6,0x02,0x86,0x07,0xC0,0xC0,0x02,0x4C,0x6F,0x86,0x00,0x78,0x7E,0x97,0x27,0xAE,0xB5,0xD0,0xB7,0xC4,0xE8,0x1E,0xB9,0x77,0xD5,0xFD,0xBA,0xEF,0xC0,0xB8,0x26,0x60,0x48,0xB6,0xAC,0xA1,0x7B,0x77,0x02,0xBC,0x6C,0x96,0x23,0x82,0x61,0x01,0x18,0xD8,0x74,0x77,0x46,0x32,0x16,0xDD,0x75,0xF9,0xF9,0xDA,0x99,0x04,0xC0,0xC0,0xA6,0xBB,0x08,0x7D,0x3B,0xBE,0x9A,0x4C,0xA0,0x33,0x16,0xDD,0xC5,0xEF,0x07,0x37,0xC3,0xF6,0x5B,0x62,0xFB,0x2E,0xEB,0x1F,0x6B,0x42,0x33,0x8A,0xD0,0x09,0x2C,0xA6,0x59,0x13,0x5C,0xFF,0xE1,0xC0,0xB9,0x98,0x3F,0x9F,0x5F,0x47,0x23,0x26,0xC0,0x1E,0x51,0x7E,0xC9,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5818_32x32[335] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x20,0x00,0x00,0x00,0x20,0x08,0x06,0x00,0x00,0x00,0x73,0x7A,0x7A,0xF4,0x00,0x00,0x01,0x16,0x49,0x44,0x41,0x54,0x78,0xDA,0x63,0x60,0x18,0x05,0xA3,0x80,0x0E,0xE0,0xCF,0x9F,0x3F,0x19,0x40,0xDC,0x00,0xC5,0x19,0x03,0xE1,0x80,0x06,0x64,0x3C,0xEA,0x00,0xBA,0xC7,0x37,0xBD,0x1D,0x80,0x61,0xD9,0xA8,0x03,0x68,0xE6,0x00,0x62,0xE3,0x9B,0x96,0x0E,0x20,0xCA,0xB2,0x51,0x07,0x50,0xC5,0x01,0x94,0xC4,0x37,0xB5,0x1C,0x40,0xAA,0x65,0x15,0x40,0x6C,0x00,0x15,0x53,0x80,0xF2,0xE9,0xEA,0x00,0x87,0xFF,0x87,0xB8,0x40,0xF8,0x00,0x88,0x06,0xF1,0xE9,0xE9,0x00,0x90,0x6F,0x39,0x80,0x16,0x6F,0x00,0xE2,0xFF,0x20,0x1A,0xC4,0x87,0x85,0x02,0x31,0x96,0x5D,0x00,0xE2,0xFF,0x50,0x7C,0x81,0x0C,0x07,0x78,0x00,0x2D,0x55,0x80,0x5A,0x0E,0xC3,0x0A,0xB0,0x50,0x20,0xC6,0x01,0xFF,0x91,0x31,0x19,0x0E,0x10,0x00,0x5A,0xB8,0x60,0x7D,0xA7,0xD8,0xFF,0x29,0x65,0x52,0xFF,0x41,0x34,0x88,0x0F,0x0B,0x05,0x5A,0x3B,0x20,0x00,0xE6,0xFB,0xF8,0x00,0xA5,0xFF,0x5A,0x5A,0x5A,0x60,0x1A,0x39,0x14,0x68,0xED,0x00,0xB0,0xEF,0x41,0x16,0x82,0x7C,0x0F,0x72,0x00,0x88,0x86,0x3A,0x00,0x1C,0x0A,0xE4,0xA6,0x01,0x6C,0xE5,0x00,0x86,0x18,0x72,0xDC,0x63,0x71,0x00,0x38,0x14,0x68,0x5A,0x1B,0xC2,0x7C,0x8F,0xC7,0x01,0x0B,0x68,0x69,0x39,0x4A,0xCA,0x07,0x25,0x3E,0x90,0x03,0xA0,0x89,0x90,0xF6,0xA1,0x80,0xEC,0x7B,0x10,0x7E,0xB2,0x9E,0x0F,0xEC,0x7B,0x10,0x8D,0xE6,0x80,0x05,0x34,0xF7,0x3D,0xB2,0x23,0xB0,0x89,0x53,0x3D,0x14,0xD0,0x7D,0x4F,0x20,0x0A,0xA8,0x1B,0x0A,0xB8,0x7C,0x4F,0xC0,0x01,0xD4,0x0D,0x05,0xA0,0x61,0x1F,0x48,0x8C,0x82,0x0F,0x20,0x7D,0x00,0x10,0x51,0x4A,0xFB,0x6E,0x19,0x08,0x47,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const Win81IconFrame kWin81Frames_5818[3] = {{57, 57, 520, kWin81Png_5818_57x57}, {44, 44, 394, kWin81Png_5818_44x44}, {32, 32, 335, kWin81Png_5818_32x32}};
static const uint8_t kWin81Png_5819_57x57[516] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x39,0x00,0x00,0x00,0x39,0x08,0x06,0x00,0x00,0x00,0x8C,0x18,0x83,0x85,0x00,0x00,0x01,0xCB,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0x9A,0x31,0x4B,0xC4,0x30,0x14,0xC7,0x6F,0x3C,0x44,0x24,0x88,0xC3,0x21,0x0E,0x45,0x44,0xA4,0xAB,0x83,0x8B,0x43,0x07,0x71,0x8E,0xA3,0x93,0xF9,0x00,0x37,0x8B,0x63,0x37,0x77,0x71,0x74,0xB8,0xC5,0xD9,0xD5,0xC1,0xA1,0x38,0xFA,0x05,0x5C,0x3B,0xF8,0x01,0x0E,0xE7,0x42,0xCD,0x2B,0x35,0xE4,0x62,0x92,0xC6,0x92,0x1E,0xF7,0xCA,0x7B,0xF0,0x87,0x47,0x09,0xA4,0x3F,0x7E,0xA4,0xAF,0x77,0x74,0x32,0xA1,0xA2,0xA2,0xA2,0xA2,0xA2,0x6A,0xAA,0xAA,0x2A,0x2E,0x93,0x5B,0xC2,0xC7,0x04,0x99,0xBB,0x42,0x90,0x04,0x49,0x90,0x04,0x49,0x90,0x7D,0xC7,0xC3,0x18,0x20,0x3B,0x01,0x08,0x92,0x20,0x09,0x92,0x20,0x09,0x72,0x88,0xF1,0xB0,0xE9,0x90,0x51,0x00,0x08,0x92,0x20,0x09,0x92,0x20,0x09,0x72,0x54,0x90,0x72,0x83,0x85,0x4C,0x6D,0xC9,0x62,0x4C,0x90,0xB5,0x2B,0x11,0x00,0xEE,0x64,0x12,0x6D,0x4D,0xD2,0x5E,0x1B,0x0D,0x24,0xC0,0xCC,0x2C,0xFB,0xCD,0x6C,0xA0,0x58,0x21,0x33,0xCF,0x9E,0xD9,0x18,0x20,0xC1,0xD4,0x14,0xAE,0xD7,0xEF,0x5B,0x4C,0xA6,0x68,0xC3,0xDA,0xB5,0x53,0xD3,0x26,0x46,0x48,0x65,0x51,0x82,0xE5,0x32,0x75,0x9B,0xDC,0x65,0x13,0x1B,0xA4,0x69,0x71,0xA9,0x41,0x2E,0x5D,0x36,0x87,0x1E,0x0F,0xB1,0x21,0x5D,0x16,0xBD,0x36,0x87,0xB6,0x14,0x13,0xD2,0x67,0xD1,0x6B,0x13,0x13,0x64,0x97,0x45,0xA7,0x4D,0x4C,0x90,0x4C,0xB7,0xF8,0xF6,0xB0,0x57,0xA7,0x69,0xBA,0x92,0x8F,0xA7,0x5D,0xD3,0x26,0xC3,0x04,0xC9,0x4D,0x8B,0x00,0xE4,0x80,0x34,0x6D,0x72,0x2C,0x90,0xCC,0x3C,0x8B,0x1D,0x90,0x2B,0x36,0x51,0x40,0x6A,0x16,0xC5,0xEF,0xD9,0xFB,0x7E,0xDD,0xFE,0x03,0x09,0xD7,0xB4,0xB3,0x29,0xD6,0x35,0x03,0x63,0x43,0x96,0xFA,0x43,0xC6,0x84,0x34,0x1E,0x40,0xE5,0xBA,0x7E,0x46,0x85,0xAC,0x09,0xFA,0xA0,0x41,0xB7,0x18,0x08,0x19,0xC7,0xE6,0x3A,0xCB,0xB4,0x08,0xB9,0xBA,0x3C,0x52,0x80,0xD0,0x5B,0x20,0x4B,0x4C,0x80,0xC2,0x36,0x13,0x6F,0xF8,0xA1,0x82,0x84,0xDE,0x31,0x37,0x05,0x5A,0x8B,0xFF,0x80,0x2C,0xD1,0x5A,0x84,0xDC,0xCF,0x0F,0x14,0x24,0xF4,0x9E,0xB7,0x20,0x81,0xD2,0x22,0xE4,0xF1,0x76,0x5F,0x41,0x42,0xEF,0x81,0x2C,0x51,0x5A,0xEC,0x11,0x81,0xCE,0x62,0x8F,0x94,0x28,0x2D,0x7E,0x3E,0xB3,0x7A,0x7E,0x9D,0x34,0x81,0x1E,0x9D,0xCD,0x10,0x8B,0x67,0xA7,0x27,0xEA,0x4C,0x42,0x8F,0xCA,0xA6,0xBC,0x19,0xDE,0x75,0xC3,0xB6,0x17,0xF4,0x40,0x9B,0x7C,0x53,0x20,0x8B,0x90,0x73,0x76,0x71,0x7E,0xAC,0x00,0xA1,0x0F,0x3C,0x9B,0x05,0x2A,0xC8,0xAF,0x97,0x9D,0x66,0x74,0x40,0xA0,0xC7,0x06,0x99,0x45,0x7C,0xAA,0x9A,0x69,0xFE,0x46,0xF9,0x01,0xD4,0x5F,0x5E,0xE5,0x26,0xEB,0x33,0x5A,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5819_44x44[397] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x2C,0x00,0x00,0x00,0x2C,0x08,0x06,0x00,0x00,0x00,0x1E,0x84,0x5A,0x01,0x00,0x00,0x01,0x54,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xD6,0xB1,0x6E,0x83,0x30,0x10,0x06,0x60,0x46,0xD4,0xA9,0xEA,0xD0,0xA1,0x13,0xEA,0x14,0x31,0x21,0x75,0xE8,0x6B,0xF0,0x06,0xC9,0x98,0x91,0x29,0x33,0x6B,0xF6,0x8C,0x1D,0x6E,0xC9,0x9C,0x77,0xE8,0xD8,0x17,0xE8,0x6B,0xE4,0x01,0x90,0x1C,0x9F,0x65,0x23,0x73,0x02,0x53,0x0C,0x85,0x1B,0xEE,0xA4,0x5F,0xB2,0x70,0x94,0x7C,0x3A,0x9D,0x1D,0x92,0x44,0x4A,0x4A,0x4A,0x4A,0x4A,0xCA,0x56,0xD3,0x34,0xA5,0x4E,0xED,0xA5,0xE4,0x0E,0xAE,0x69,0x04,0x2C,0x60,0x6E,0xE0,0xD0,0xC1,0xE2,0x0A,0x1E,0x44,0x09,0x58,0xC0,0x5C,0xC0,0xB1,0x07,0x6B,0x4B,0x70,0x14,0x4A,0xC0,0x02,0x5E,0x13,0xAC,0xBF,0x0C,0x74,0x94,0x17,0x88,0x44,0x1D,0xBD,0xBD,0xE3,0x7F,0x82,0x15,0x4D,0x04,0xB8,0xD2,0x49,0xBD,0xBD,0xD4,0x3E,0x63,0x0B,0x2E,0xF0,0x99,0xFA,0x7E,0x3A,0x60,0xEC,0x7E,0xC1,0x15,0x5C,0x59,0x6C,0xA6,0xA3,0x6C,0x32,0xFB,0x99,0x8A,0x23,0xD8,0x75,0x17,0x3C,0x30,0xD0,0x2E,0x2F,0x79,0xB0,0xE6,0x80,0xFB,0xBA,0xDB,0xDB,0xE5,0x25,0xBB,0x38,0x07,0xDC,0x76,0xF7,0x76,0x7E,0x55,0x97,0xD3,0x9B,0x09,0xAE,0x69,0x97,0x39,0x80,0x3B,0xDD,0xDD,0x97,0xEF,0x2A,0xCF,0x73,0x13,0x5C,0xD3,0x2E,0x73,0x00,0x77,0x66,0x77,0x00,0x0C,0xFE,0x67,0x37,0x05,0xD3,0xD9,0xC5,0x51,0x70,0x60,0x5C,0xD3,0x59,0xE6,0x02,0x86,0x3F,0x80,0x81,0x05,0x98,0xDE,0x0C,0x01,0xF0,0xF4,0x2E,0x8F,0x5C,0x6B,0xA1,0xBD,0xC1,0x17,0x78,0x72,0xEF,0xAA,0x9F,0xAF,0x97,0x16,0x8C,0x6B,0x02,0x86,0x64,0xCB,0xEA,0xBB,0x77,0x47,0xC0,0x71,0xB3,0xBC,0x20,0x18,0x22,0xC0,0xC0,0xA6,0xBB,0x13,0x92,0xB1,0xE8,0xAE,0xCB,0xEF,0xF5,0xD9,0x24,0x00,0x06,0x36,0xDD,0x45,0xE8,0xE7,0xC7,0xCE,0x64,0x04,0x9D,0xB1,0xE8,0x2E,0xBE,0x3F,0xB8,0x19,0xB6,0xEF,0x12,0xDB,0x77,0x59,0xFF,0xD8,0x3D,0x34,0xA3,0x08,0x1D,0xC1,0x62,0xEE,0x6B,0x82,0xEB,0x19,0x07,0xCE,0xC5,0xFC,0xF9,0x3C,0x00,0xCA,0x96,0x46,0x43,0x07,0x6B,0x15,0x06,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5819_32x32[335] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x20,0x00,0x00,0x00,0x20,0x08,0x06,0x00,0x00,0x00,0x73,0x7A,0x7A,0xF4,0x00,0x00,0x01,0x16,0x49,0x44,0x41,0x54,0x78,0xDA,0x63,0x60,0x18,0x05,0xA3,0x80,0x0E,0xE0,0xCF,0x9F,0x3F,0x19,0x40,0xDC,0x00,0xC5,0x19,0x03,0xE1,0x80,0x06,0x64,0x3C,0xEA,0x00,0xBA,0xC7,0x37,0xBD,0x1D,0x80,0x61,0xD9,0xA8,0x03,0x68,0xE6,0x00,0x62,0xE3,0x9B,0x96,0x0E,0x20,0xCA,0xB2,0x51,0x07,0x50,0xC5,0x01,0x40,0x8D,0x17,0x80,0xF8,0x3F,0x14,0x5F,0x18,0x08,0x07,0xFC,0x47,0xC6,0x44,0x58,0x56,0x01,0xC4,0x06,0x50,0x31,0x05,0x28,0x9F,0xAE,0x0E,0x70,0xF8,0x7F,0x88,0x0B,0x84,0x0F,0x80,0x68,0x10,0x9F,0x9E,0x0E,0x00,0xF9,0x96,0x03,0x68,0xF1,0x06,0x20,0xFE,0x0F,0xA2,0x41,0x7C,0x58,0x28,0x90,0x1B,0xDF,0xA4,0x38,0xC0,0x03,0x68,0xA9,0x02,0xD4,0x72,0x18,0x56,0x80,0x85,0x02,0xB9,0xBE,0x25,0xC5,0x01,0x02,0x40,0x0B,0x17,0xAC,0xEF,0x14,0xFB,0x3F,0xA5,0x4C,0xEA,0x3F,0x88,0x06,0xF1,0x61,0xA1,0x40,0x6B,0x07,0x04,0xC0,0x7C,0x1F,0x1F,0xA0,0xF4,0x5F,0x4B,0x4B,0x0B,0x4C,0x23,0x87,0x02,0xAD,0x1D,0x00,0xF6,0x3D,0xC8,0x42,0x90,0xEF,0x41,0x0E,0x00,0xD1,0x50,0x07,0x80,0x43,0x81,0xDC,0x34,0x80,0x4D,0x0C,0xA3,0x2E,0x40,0x8E,0x7B,0x2C,0x0E,0x00,0x87,0x02,0x4D,0x6B,0x43,0x98,0xEF,0xF1,0x38,0x60,0x01,0x2D,0x2D,0x47,0x49,0xF9,0xA0,0xC4,0x07,0x72,0x00,0x34,0x11,0xD2,0x3E,0x14,0x90,0x7D,0x0F,0xC2,0x4F,0xD6,0xF3,0x81,0x7D,0x0F,0xA2,0xD1,0x1C,0xB0,0x80,0xE6,0xBE,0x47,0x76,0x04,0x36,0x71,0xAA,0x87,0x02,0xBA,0xEF,0x09,0x44,0x01,0x75,0x43,0x01,0x97,0xEF,0x09,0x38,0x80,0xBA,0xA1,0x00,0x34,0xEC,0x03,0x89,0x51,0xF0,0x01,0xA4,0x0F,0x00,0x7D,0x4B,0x5C,0x7B,0xFC,0x93,0x8E,0xB1,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const Win81IconFrame kWin81Frames_5819[3] = {{57, 57, 516, kWin81Png_5819_57x57}, {44, 44, 397, kWin81Png_5819_44x44}, {32, 32, 335, kWin81Png_5819_32x32}};
static const uint8_t kWin81Png_5820_57x57[511] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x39,0x00,0x00,0x00,0x39,0x08,0x06,0x00,0x00,0x00,0x8C,0x18,0x83,0x85,0x00,0x00,0x01,0xC6,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0x98,0x31,0x4B,0xC4,0x30,0x14,0xC7,0x6F,0x3C,0x44,0x24,0x88,0xC3,0x21,0x0E,0x87,0x88,0x48,0x57,0x07,0x17,0x87,0x0E,0xE2,0x1C,0x47,0x27,0xF3,0x01,0x6E,0x16,0xC7,0x6E,0xEE,0xE2,0xE8,0x70,0x8B,0xB3,0xAB,0x83,0x43,0x71,0xF4,0x0B,0xB8,0x66,0xF0,0x03,0x1C,0xCE,0x85,0x98,0x57,0x6A,0xE8,0xC5,0x24,0x4D,0x4B,0x39,0xFA,0xEA,0x7B,0xF0,0x87,0x47,0x08,0xB4,0x3F,0x7E,0x24,0xAF,0x77,0x93,0x09,0x15,0x15,0x15,0x15,0x15,0x55,0x59,0x45,0x51,0x70,0x9D,0xCC,0x11,0x3E,0x26,0xC8,0xCC,0x17,0x82,0x24,0x48,0x82,0x24,0x48,0x82,0xEC,0x3A,0x1E,0xC6,0x00,0xD9,0x08,0x40,0x90,0x04,0x49,0x90,0x04,0x49,0x90,0x16,0xC0,0x52,0x47,0x39,0xB2,0x1C,0x13,0xA4,0xF2,0x85,0x20,0x09,0x92,0x20,0x09,0x92,0x20,0xFF,0x2D,0x64,0xE4,0x0C,0x44,0x0F,0x19,0x03,0xD0,0x15,0xF2,0x4E,0x67,0x5E,0xDB,0x33,0xAF,0xD6,0x46,0x03,0x09,0x30,0x33,0xC7,0xF3,0x66,0x2E,0x50,0xAC,0x90,0x69,0xE0,0x99,0xE9,0x18,0x20,0xC1,0xD4,0x14,0xD6,0xD5,0xFB,0x16,0xD3,0xC9,0xAB,0xB0,0x6A,0xEF,0xD4,0xB6,0x89,0x11,0xD2,0x58,0xD4,0x60,0x99,0x8E,0xAA,0x92,0xF9,0x6C,0x62,0x83,0xB4,0x2D,0xAE,0x6A,0x90,0x2B,0x9F,0xCD,0x21,0x8C,0x87,0x36,0x90,0x3E,0x8B,0x41,0x9B,0x43,0xB0,0x14,0x0B,0x19,0xB2,0x18,0xB4,0x89,0x09,0xB2,0xC9,0xA2,0xD7,0x26,0x26,0x48,0x56,0xB7,0xF8,0xF6,0xB0,0xA7,0x92,0x24,0x59,0xCB,0xC7,0xD3,0xAE,0x6D,0x93,0x61,0x82,0xE4,0xB6,0x45,0x00,0xF2,0x40,0xDA,0x36,0x39,0x16,0x48,0x66,0x9F,0xC5,0x06,0xC8,0x35,0x9B,0x28,0x20,0x6B,0x16,0xC5,0xEF,0xD9,0xFB,0x7E,0xDD,0xFE,0x03,0x09,0x6B,0xB5,0xB3,0x29,0x86,0x34,0x03,0xDB,0x40,0xCA,0xFA,0x25,0x63,0x43,0x5A,0x17,0x90,0xDC,0xD4,0xCF,0xA8,0x5E,0xF6,0xD8,0x16,0x23,0x21,0xFB,0xB1,0xB9,0xC9,0xB2,0x2D,0x42,0xAE,0x2E,0x8F,0x0C,0x20,0xF4,0x0E,0x48,0x89,0x09,0x50,0xB8,0x66,0xE2,0x0D,0x3F,0x34,0x90,0xD0,0x7B,0xE6,0xA6,0x40,0x6B,0xB1,0x05,0xA4,0x44,0x6B,0x11,0x72,0xBF,0x38,0x30,0x90,0xD0,0x07,0xBE,0x82,0x04,0x4A,0x8B,0x90,0xC7,0xDB,0x7D,0x03,0x09,0x7D,0x00,0x52,0xA2,0xB4,0xD8,0x21,0x02,0x9D,0xC5,0x0E,0x91,0x28,0x2D,0x7E,0x3E,0x33,0xB5,0xB8,0x9E,0x97,0x81,0x1E,0x9D,0xCD,0x18,0x8B,0x67,0xA7,0x27,0xE6,0x4C,0x42,0x8F,0xCA,0xA6,0x7E,0x19,0xDE,0xF4,0xC2,0xAE,0x0F,0xF4,0x48,0x9B,0x7C,0x28,0x90,0x79,0xCC,0x39,0xBB,0x38,0x3F,0x36,0x80,0xD0,0x47,0x9E,0xCD,0x1C,0x15,0xE4,0xD7,0xCB,0x4E,0x39,0x3A,0x20,0xD0,0x63,0x83,0x4C,0x7B,0xBC,0x55,0xED,0x94,0x7F,0xA3,0xFC,0x00,0x9A,0x5C,0xB1,0x81,0xDD,0xEC,0xF8,0xF3,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5820_44x44[392] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x2C,0x00,0x00,0x00,0x2C,0x08,0x06,0x00,0x00,0x00,0x1E,0x84,0x5A,0x01,0x00,0x00,0x01,0x4F,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xD6,0xB1,0x6A,0xC3,0x30,0x10,0x06,0x60,0x8F,0xA1,0x53,0xE8,0x90,0xA1,0x93,0xE9,0x54,0x3C,0x05,0x32,0xF4,0x35,0xFC,0x06,0xED,0x98,0xD1,0x53,0x66,0xAF,0xDD,0x3B,0x76,0xB8,0x25,0x73,0xDE,0x21,0x63,0x5E,0xA0,0xAF,0x91,0x07,0x30,0xA8,0x3A,0x21,0x05,0xE5,0x70,0xA4,0xD8,0x6D,0xED,0x7F,0xB8,0x83,0x1F,0x84,0x65,0xF0,0xC7,0x71,0x12,0x2E,0x0A,0x2D,0x2D,0x2D,0x2D,0x2D,0x2D,0x5F,0x5D,0xD7,0xD5,0x36,0x6D,0x94,0x1A,0x1D,0xDC,0xCA,0x28,0x58,0xC1,0x68,0xE0,0xD4,0xC1,0x42,0x05,0xDF,0x44,0x29,0x58,0xC1,0x28,0x60,0xFB,0x21,0xB2,0x31,0x51,0x08,0x1D,0x6C,0x64,0x14,0xAC,0x60,0x34,0x70,0xE6,0x60,0x0D,0x01,0x6F,0xA3,0xBD,0xED,0x7F,0x82,0x53,0xA8,0x7B,0xC1,0x8D,0xCD,0x22,0xDA,0x5B,0xF8,0x67,0xB0,0xE0,0x35,0x3F,0x33,0xC7,0x87,0x77,0x8E,0xDF,0x5F,0xA3,0x82,0x1B,0x8F,0x2D,0x6D,0x8C,0x4F,0xE9,0xDF,0x69,0x10,0xC1,0xA1,0xBB,0x14,0x81,0x49,0x76,0x79,0xAA,0x83,0x95,0x03,0xF7,0x75,0xB7,0xB7,0xCB,0x53,0x75,0x31,0x07,0xBE,0x74,0xF7,0xF0,0xB1,0x32,0x9F,0xBB,0x27,0x17,0x5E,0xCB,0x2E,0x23,0x80,0xAF,0xBA,0xFB,0x56,0x3F,0x9B,0xAA,0xAA,0x5C,0x78,0x2D,0xBB,0x8C,0x00,0xBE,0x9A,0xDD,0x1B,0x60,0x8A,0xDF,0x9D,0x15,0x2C,0x67,0x97,0x47,0x21,0x80,0x79,0x2D,0x67,0x19,0x05,0x4C,0x77,0x80,0x09,0x02,0x2C,0x6F,0x86,0x04,0x78,0x78,0x97,0x33,0xD7,0xDA,0xA8,0x3D,0x71,0xEF,0x9A,0xD3,0xD7,0xE3,0x05,0xCC,0x6B,0x01,0xA6,0x62,0xCE,0xEA,0xBB,0x77,0x33,0xE0,0x71,0xB3,0xFC,0x87,0x60,0x1A,0x01,0x26,0x98,0xEE,0x0E,0x48,0x09,0xD1,0xDD,0x90,0xEF,0xFD,0xD2,0x25,0x01,0x26,0x98,0xEE,0x32,0xF4,0x75,0xF3,0xE2,0x92,0x41,0x97,0x10,0xDD,0xE5,0xFF,0x87,0x30,0xC3,0xFE,0x5F,0x62,0xFE,0x2E,0xDB,0x8F,0x9D,0x53,0x33,0xCA,0xD0,0x0C,0x96,0x73,0x9E,0x12,0xDC,0xFE,0xE2,0xC0,0x85,0xB8,0x3F,0xB7,0x1F,0xC8,0xD2,0x72,0x2D,0xD5,0x49,0x4D,0x65,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5820_32x32[331] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x20,0x00,0x00,0x00,0x20,0x08,0x06,0x00,0x00,0x00,0x73,0x7A,0x7A,0xF4,0x00,0x00,0x01,0x12,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0x95,0xB1,0x0D,0xC2,0x30,0x10,0x45,0x29,0x11,0x05,0xA2,0xA2,0xA0,0x8A,0x28,0x53,0x31,0x02,0x25,0x65,0x36,0xA0,0xCD,0x04,0x88,0x32,0x2D,0x3D,0x03,0x64,0x83,0x30,0x02,0x62,0x82,0x0C,0xC1,0x00,0x19,0x20,0xD2,0x71,0xDF,0xB2,0x25,0x13,0xE2,0x04,0x90,0xCF,0x69,0x6C,0xE9,0xEB,0x64,0x4B,0xF1,0xBD,0xFF,0xCF,0x52,0x66,0xB3,0xB8,0xE2,0x0A,0xB0,0xDA,0xB6,0xCD,0x59,0x85,0x56,0x3E,0x05,0x40,0x61,0x2B,0x02,0x04,0x9F,0x77,0x68,0x80,0x8F,0x66,0x11,0x40,0x0C,0x80,0x2F,0xAB,0x59,0xA4,0x55,0x4F,0x01,0x40,0xB6,0x22,0x80,0x28,0x80,0x63,0xDE,0x41,0x01,0xFA,0x9A,0x0D,0x01,0x9C,0x59,0x3B,0x7D,0x96,0xE8,0x7D,0x50,0x80,0x3D,0x3D,0x16,0xD0,0x1D,0x15,0xFB,0x90,0x00,0x70,0x3B,0xE7,0xC6,0x37,0x16,0xA1,0x62,0x6F,0x52,0xF0,0x39,0x6F,0x17,0xC0,0x81,0x9B,0x26,0xBA,0xB9,0x51,0x62,0x52,0xF0,0xE9,0xD6,0x05,0xB0,0xE2,0x86,0x65,0x75,0x59,0xD3,0xF5,0xB4,0x21,0x54,0xEC,0x4D,0x0A,0xD2,0x00,0x99,0x71,0x7F,0xCC,0xB6,0x94,0xA6,0xA9,0xAA,0x76,0x0A,0xD2,0x00,0xCA,0x3D,0x1A,0xC2,0x3D,0x00,0x50,0x35,0x80,0x4A,0xE1,0xDF,0x37,0xF0,0xD5,0x99,0x3D,0xFB,0x1E,0x00,0x95,0x82,0xE8,0xDF,0xD0,0xB8,0x1F,0x00,0x28,0x25,0x9B,0xBF,0xBD,0x7C,0x3C,0x3E,0x00,0xE8,0x47,0x28,0x9F,0x82,0xED,0x1E,0x7A,0x56,0x4B,0xE5,0x1E,0xB5,0x03,0x50,0x8A,0xBB,0xB7,0x21,0xFA,0xCE,0xBD,0xA7,0xD0,0x75,0x3F,0x32,0x02,0xBF,0x29,0xB8,0xDC,0x8F,0x00,0xF8,0x4D,0x81,0x2F,0x6B,0x7E,0x1C,0x41,0x83,0xEF,0x5E,0x06,0xEE,0x75,0xEB,0x0B,0x2F,0x8E,0x57,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const Win81IconFrame kWin81Frames_5820[3] = {{57, 57, 511, kWin81Png_5820_57x57}, {44, 44, 392, kWin81Png_5820_44x44}, {32, 32, 331, kWin81Png_5820_32x32}};
static const uint8_t kWin81Png_5821_57x57[511] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x39,0x00,0x00,0x00,0x39,0x08,0x06,0x00,0x00,0x00,0x8C,0x18,0x83,0x85,0x00,0x00,0x01,0xC6,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0x99,0x31,0x4B,0xC4,0x30,0x14,0xC7,0x6F,0x14,0x11,0x29,0xE2,0x20,0xE2,0x50,0x44,0x44,0x3A,0x09,0x0E,0x2E,0x0E,0x1D,0xC4,0x39,0x8E,0x4E,0xE6,0x03,0xDC,0x2C,0x37,0x76,0x73,0x17,0x47,0x87,0x5B,0x9C,0x5D,0x1D,0x1C,0x8A,0xA3,0x5F,0xC0,0x35,0x83,0x1F,0xA0,0x38,0x17,0x62,0x5E,0xA9,0x21,0x17,0x93,0x34,0x9E,0xE5,0xE8,0xAB,0xEF,0xC1,0x1F,0x1E,0xBD,0x40,0xF3,0xE3,0x47,0xFA,0x7A,0x74,0x32,0xA1,0xA2,0xA2,0xA2,0xA2,0xA2,0x6A,0xAA,0xAE,0x6B,0xA6,0x52,0x38,0xC2,0xC6,0x04,0x59,0xF8,0x42,0x90,0x04,0x49,0x90,0x04,0x49,0x90,0x1E,0x80,0xB9,0x8A,0x74,0x64,0x3E,0x26,0x48,0xE9,0x0B,0x41,0x12,0x24,0x41,0x12,0x24,0x41,0xFE,0x61,0x3C,0xA0,0x87,0x8C,0x01,0x20,0x48,0x82,0x24,0x48,0x82,0x24,0xC8,0xFF,0x05,0xD9,0xE3,0x0C,0x1C,0x34,0x64,0x5F,0x00,0xAE,0xDF,0x2B,0x95,0xDC,0x58,0x93,0xAA,0xCC,0xC6,0x04,0x09,0x80,0xC7,0x8E,0xFB,0xED,0xB8,0x40,0xB1,0x42,0x16,0x81,0x7B,0xE6,0x63,0x80,0x04,0x8B,0x09,0x5C,0x97,0xAF,0xEB,0x89,0x4A,0xD9,0x26,0x69,0xD7,0xAE,0xD9,0x36,0x31,0x42,0xEA,0x4D,0x2B,0xB0,0x42,0x45,0xB6,0x29,0x7C,0x36,0xB1,0x41,0xDA,0x16,0x2B,0x03,0xB2,0xF2,0xD9,0xC4,0x32,0x1E,0xBA,0x2C,0x06,0x6D,0x0E,0x75,0x3C,0xB8,0xD6,0x84,0x2C,0x06,0x6D,0x62,0x82,0xEC,0xB2,0xE8,0xB5,0x89,0x09,0x32,0x35,0x2D,0xBE,0xDC,0x6D,0xCB,0x2C,0xCB,0x16,0xF2,0xF6,0xB0,0x65,0xDB,0x4C,0x30,0x41,0xCE,0x6D,0x8B,0x00,0xE4,0x81,0xB4,0x6D,0x32,0x2C,0x90,0xA9,0x7D,0x16,0x3B,0x20,0x17,0x6C,0xA2,0x80,0x34,0x2C,0xF2,0xEF,0xB3,0xF7,0xF9,0xBC,0xF1,0x03,0x12,0xAE,0x19,0x67,0x93,0x0F,0xFD,0xE5,0xDB,0x07,0x29,0xCC,0x87,0x8C,0x0D,0x69,0x3D,0x80,0xC4,0xAA,0xFE,0x46,0xF5,0xB2,0xC6,0xB6,0x18,0x09,0xD9,0x8F,0xCD,0x55,0x96,0x6D,0x11,0x72,0x79,0x71,0xA0,0x01,0xA1,0x77,0x40,0x0A,0x4C,0x80,0xDC,0x35,0x13,0xAF,0xD9,0xBE,0x86,0x84,0xDE,0x33,0x37,0x39,0x5A,0x8B,0xBF,0x80,0x14,0x68,0x2D,0x42,0x6E,0xA7,0x7B,0x1A,0x12,0xFA,0xC0,0x5B,0x10,0x47,0x69,0x11,0x72,0x7F,0xB3,0xAB,0x21,0xA1,0x0F,0x40,0x0A,0x94,0x16,0x97,0x08,0x47,0x67,0x71,0x89,0x08,0x94,0x16,0xDF,0x1F,0x13,0x39,0xBD,0x4A,0x9B,0x40,0x8F,0xCE,0x66,0x8C,0xC5,0xD3,0x93,0x23,0x7D,0x26,0xA1,0x47,0x65,0x53,0x6D,0x86,0x75,0x6D,0xD8,0xF5,0x82,0x1E,0x69,0x93,0x0D,0x05,0xB2,0x8C,0x39,0x67,0xE7,0x67,0x87,0x1A,0x10,0xFA,0xC8,0xB3,0x59,0xA2,0x82,0xFC,0x78,0xDA,0x6C,0x46,0x07,0x04,0x7A,0x6C,0x90,0x79,0x8F,0x4F,0x55,0x3B,0xCD,0xA7,0x85,0x2F,0xFE,0x6D,0xF9,0xB1,0x71,0xEF,0x80,0xC2,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5821_44x44[392] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x2C,0x00,0x00,0x00,0x2C,0x08,0x06,0x00,0x00,0x00,0x1E,0x84,0x5A,0x01,0x00,0x00,0x01,0x4F,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0x96,0xA1,0x6E,0xC3,0x30,0x10,0x86,0x03,0xAB,0xA1,0xAA,0xA0,0x60,0x28,0x2A,0xAA,0x82,0x26,0x15,0xEC,0x35,0xF2,0x06,0x2B,0x2C,0x2C,0x2A,0x0E,0x1D,0x2F,0x2C,0x38,0x32,0xBC,0x77,0x28,0x1C,0x1A,0x1B,0xED,0x23,0xF4,0x01,0x22,0x79,0x3E,0xCB,0x8E,0xDC,0x53,0x16,0xAF,0xE9,0x56,0xFF,0xE0,0x4E,0xFA,0x24,0xCB,0x17,0x29,0x9F,0x7E,0x9D,0x2D,0x17,0x85,0x96,0x96,0x96,0x96,0x96,0x96,0xAF,0xB6,0x6D,0x6B,0x4B,0x13,0x51,0xA3,0x0B,0x37,0x12,0x15,0x56,0x61,0x34,0x61,0x2B,0x41,0x16,0x13,0x41,0xE8,0xC2,0x46,0xA2,0xC2,0x2A,0x8C,0x26,0x9C,0x38,0x58,0x90,0xC2,0x43,0x52,0x2A,0xAC,0xC2,0x10,0xC2,0x37,0x1C,0x2C,0xD9,0xFB,0x8C,0x7A,0x9B,0xFF,0x14,0x1E,0x9B,0x62,0xBC,0x7F,0xB2,0x4C,0xA3,0xDE,0xC4,0xB2,0x45,0x16,0x5E,0xF3,0x9E,0x39,0x3E,0xAC,0x19,0xDF,0x7F,0x42,0x15,0x3E,0x79,0xD9,0xD2,0x62,0x3C,0xA5,0xFF,0x66,0x8B,0x28,0x1C,0xD2,0xA5,0x48,0x98,0x64,0xCA,0xB9,0x0E,0x96,0xEC,0xF5,0xA5,0xDB,0x9B,0x72,0x8E,0x39,0xED,0xEB,0x75,0xE9,0xBE,0xBF,0xCE,0xCD,0x7E,0xF7,0xE8,0xE0,0xB5,0x4C,0x19,0x41,0xF8,0x22,0xDD,0x97,0x7A,0x61,0xAA,0xAA,0x72,0xF0,0x5A,0xA6,0x8C,0x20,0x7C,0x31,0xBB,0x3F,0x08,0x77,0x29,0x67,0x17,0x96,0xB3,0xCB,0xA3,0x10,0x84,0x79,0x2D,0x67,0x19,0x45,0x98,0x7E,0x21,0x4C,0x10,0xC2,0xF2,0x66,0x18,0x10,0xBE,0x3E,0xE5,0xC4,0xB5,0x36,0xAA,0x27,0xEE,0x5D,0xF3,0x71,0x98,0x75,0xC2,0xBC,0x16,0xC2,0x54,0xE4,0xAC,0xBE,0x7B,0x37,0x21,0x3C,0x6E,0x96,0xFF,0x50,0x98,0x46,0x08,0x13,0x4C,0xBA,0x57,0x50,0x42,0xA4,0x1B,0xF8,0x7A,0x9B,0x3A,0x06,0x84,0x09,0x26,0x5D,0x16,0x7D,0x5E,0x2D,0x1D,0x09,0xE9,0x12,0x22,0x5D,0x7E,0x3F,0x84,0x19,0xF6,0x6F,0x89,0xFC,0x29,0xDB,0x9F,0x9D,0x87,0x66,0x94,0x45,0x13,0xB2,0xCC,0xF9,0x9E,0xC2,0xCD,0x0D,0x07,0x2E,0xE0,0x5E,0x6E,0xDF,0x58,0xDC,0x95,0x7D,0x4A,0x68,0xFC,0xAB,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5821_32x32[332] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x20,0x00,0x00,0x00,0x20,0x08,0x06,0x00,0x00,0x00,0x73,0x7A,0x7A,0xF4,0x00,0x00,0x01,0x13,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0x95,0xB1,0x0D,0x83,0x30,0x10,0x45,0x29,0xA3,0x14,0x51,0xAA,0x14,0xA9,0x50,0x4A,0xA6,0x60,0x84,0x6C,0x90,0x94,0x4C,0x10,0xA5,0xA4,0x4D,0x97,0x22,0x03,0x78,0x03,0x32,0x42,0x94,0x09,0x18,0x22,0x03,0x30,0x00,0xD2,0x71,0xDF,0xB2,0x25,0x07,0x41,0x80,0x88,0x33,0x8D,0x2D,0x7D,0x1D,0xB6,0x04,0xF7,0xFE,0x3F,0x4B,0x44,0x51,0x58,0x61,0x79,0x58,0x75,0x5D,0x67,0xAC,0xDC,0x28,0x5B,0x02,0x20,0x77,0x15,0x00,0xA4,0x9B,0x95,0x2C,0x32,0x2A,0x97,0x00,0x20,0x57,0x01,0x40,0x14,0xA0,0x67,0xDE,0x5E,0x01,0xBA,0x9A,0x05,0x00,0x19,0x80,0x09,0xF3,0x16,0x03,0x18,0xDB,0xCC,0xEE,0x2B,0xD6,0xD9,0x9C,0xC5,0xAC,0xAB,0x6F,0x80,0x9C,0xDE,0xEB,0x94,0xF5,0x42,0xE5,0x7D,0xEA,0x13,0x00,0xEE,0xB7,0xDC,0xF8,0xC9,0x22,0x54,0xDE,0xAF,0x6C,0x0A,0xD2,0xF3,0xC6,0xF3,0x9D,0x9B,0xC6,0xA6,0xB9,0x55,0x6C,0x53,0x90,0x88,0xBB,0x7D,0x86,0xE6,0xAA,0xB8,0xED,0xE8,0x71,0xD9,0x13,0x2A,0xF6,0x36,0x05,0x69,0x00,0x65,0xDD,0x9F,0x8E,0x07,0x4A,0x92,0x44,0x57,0x37,0x05,0x69,0x00,0xED,0x1E,0x0D,0xE1,0x1E,0x00,0xA8,0x06,0x40,0xA7,0xF0,0xEF,0x1D,0x18,0x75,0xE6,0xCE,0xBE,0x03,0x40,0xA7,0x20,0xFA,0x37,0xB4,0xEE,0x7F,0x00,0x28,0xC9,0xE6,0x5F,0x37,0x1F,0x97,0x0F,0x00,0xE6,0x12,0xCA,0xA7,0xE0,0xBA,0x87,0x3E,0xC5,0x46,0xBB,0x47,0x6D,0x01,0x28,0x71,0xF7,0x2E,0x44,0xD7,0xF9,0xEC,0x29,0xB4,0xDD,0x0F,0x8C,0x60,0xDE,0x14,0xFA,0xDC,0x0F,0x00,0xCC,0x9B,0x02,0x7F,0xAC,0x9A,0x38,0x82,0x0A,0xEF,0x35,0x2E,0x51,0x8D,0x32,0x81,0xD0,0xC3,0x30,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const Win81IconFrame kWin81Frames_5821[3] = {{57, 57, 511, kWin81Png_5821_57x57}, {44, 44, 392, kWin81Png_5821_44x44}, {32, 32, 332, kWin81Png_5821_32x32}};
static const uint8_t kWin81Png_5822_57x57[502] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x39,0x00,0x00,0x00,0x39,0x08,0x06,0x00,0x00,0x00,0x8C,0x18,0x83,0x85,0x00,0x00,0x01,0xBD,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0x99,0xB1,0x4A,0xC4,0x40,0x10,0x86,0xAF,0x16,0x91,0x20,0x56,0x87,0x45,0x10,0x11,0x49,0x75,0x60,0x61,0x63,0x91,0x42,0xAC,0x63,0x69,0xE5,0x3E,0xC0,0xD5,0xD6,0xE9,0xEC,0xC5,0xD2,0x22,0xCD,0xD5,0xB6,0x16,0x16,0xC1,0xD2,0x17,0xB0,0xDD,0xC2,0x07,0x08,0xD6,0x81,0x75,0x27,0xC4,0x25,0x37,0xEE,0x26,0x6B,0xC8,0xC5,0x9B,0x30,0x03,0x3F,0x0C,0x4B,0x20,0xFB,0xF1,0xB1,0x99,0x84,0xCC,0x66,0x5C,0x5C,0x5C,0x5C,0x5C,0x5C,0x55,0x95,0x65,0x99,0xE9,0x28,0x4B,0xB2,0x29,0x41,0x2A,0x57,0x18,0x92,0x21,0x19,0x92,0x21,0x19,0xB2,0xEF,0x78,0x98,0x02,0x64,0x27,0x00,0x43,0x32,0x24,0x43,0x32,0x24,0x43,0x6E,0x62,0x3C,0x6C,0x3B,0xE4,0x20,0x00,0x0C,0xC9,0x90,0x0C,0xC9,0x90,0x0C,0x39,0x29,0xC8,0x31,0x67,0xE0,0x7F,0x42,0x6E,0x12,0xA0,0xD0,0x89,0x1B,0xD7,0xC4,0xF5,0xDA,0x64,0x20,0x01,0x66,0x61,0xB9,0xDF,0xC2,0x06,0x4A,0x15,0x32,0x6D,0xB9,0x67,0x3A,0x05,0x48,0x30,0x15,0xC0,0xBA,0x7A,0xDB,0x09,0x74,0xF2,0x3A,0x41,0x7D,0x6D,0x80,0x6D,0x52,0x84,0x34,0x16,0x35,0x58,0xAA,0xA3,0xEA,0xA4,0x2E,0x9B,0xD4,0x20,0xB1,0xC5,0xA2,0x01,0x59,0xB8,0x6C,0x52,0x1B,0x0F,0x2E,0x8B,0xAD,0x36,0x49,0x0C,0x71,0x0F,0x8B,0xAD,0x36,0x29,0x41,0x76,0x59,0x74,0xDA,0xA4,0x04,0x19,0x36,0x2D,0xBE,0x3E,0x1C,0xA8,0x28,0x8A,0xD6,0xF2,0xFE,0xB4,0x8F,0x6D,0x86,0x94,0x20,0x33,0x6C,0x11,0x80,0x1C,0x90,0xD8,0x66,0x46,0x05,0x32,0xC4,0x67,0xB1,0x03,0x72,0xCD,0x26,0xA9,0xAF,0x07,0xBD,0x71,0xF1,0x73,0xF6,0xBE,0x5E,0x76,0x7F,0x41,0xC2,0x5A,0xE3,0x6C,0x0A,0x92,0x9F,0x48,0x7A,0xE3,0xB2,0xF9,0x90,0xC1,0x90,0xE8,0x01,0x24,0xC7,0xFA,0x8C,0x1A,0xE4,0x1A,0x6C,0xD1,0x13,0x72,0x18,0x9B,0x63,0x16,0xB6,0x08,0xB9,0xBE,0x3A,0x36,0x80,0xD0,0x5B,0x20,0x25,0x25,0x40,0x61,0x9B,0x89,0xB7,0xC9,0x91,0x81,0x84,0xDE,0x31,0x37,0x05,0x59,0x8B,0x7F,0x80,0x94,0x64,0x2D,0x42,0xEE,0x97,0x87,0x06,0x12,0xFA,0x96,0xB7,0x20,0x41,0xD2,0x22,0xE4,0xF1,0x6E,0x6E,0x20,0xA1,0x6F,0x81,0x94,0x24,0x2D,0xF6,0x88,0x20,0x67,0xB1,0x47,0x24,0x49,0x8B,0x1F,0xAB,0x40,0x2D,0x6F,0xC2,0x2A,0xD0,0x93,0xB3,0xE9,0x63,0xF1,0xFC,0xEC,0xD4,0x9C,0x49,0xE8,0x49,0xD9,0xD4,0x9B,0x49,0xBA,0x36,0x6C,0x7B,0x41,0xF7,0xB4,0x99,0x6C,0x0B,0x64,0xEE,0x73,0xCE,0x2E,0x2F,0x4E,0x0C,0x20,0xF4,0x9E,0x67,0x33,0x27,0x05,0xF9,0xF9,0xBC,0x57,0x8D,0x0E,0x08,0xF4,0xD4,0x20,0xE3,0x01,0x9F,0xAA,0x38,0xD5,0xAF,0x85,0x6F,0x86,0x13,0x5A,0x3F,0x75,0x23,0x6C,0xE6,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5822_44x44[379] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x2C,0x00,0x00,0x00,0x2C,0x08,0x06,0x00,0x00,0x00,0x1E,0x84,0x5A,0x01,0x00,0x00,0x01,0x42,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0x98,0xB1,0x0E,0x82,0x30,0x10,0x86,0x99,0x9D,0x88,0x83,0x83,0x13,0x71,0x32,0xAC,0x0E,0xBE,0x86,0x6F,0x20,0x4F,0xE1,0xCC,0xEA,0xEE,0xE8,0x70,0x8B,0xB3,0xEF,0xE0,0xE8,0xC4,0xE6,0xCA,0x23,0xF8,0x00,0x24,0x95,0x23,0xAD,0x29,0x17,0x28,0x52,0xD1,0xDE,0x70,0x97,0xFC,0x49,0xD3,0x6B,0xE0,0xCB,0x9F,0xBB,0x2B,0x21,0x8A,0x24,0x24,0x24,0x24,0x24,0x24,0x74,0x54,0x55,0x05,0xB5,0x94,0x25,0xE0,0x0E,0xAC,0xA8,0x04,0x58,0x80,0xB9,0x01,0xBB,0x1A,0x8B,0x2B,0x70,0x2F,0x94,0x00,0x0B,0x30,0x17,0x60,0xDF,0xC6,0x0A,0x09,0xEC,0x05,0x25,0xC0,0x02,0xFC,0x4F,0xE0,0x09,0x1B,0xAB,0xB0,0x72,0xC5,0x2F,0x81,0xA7,0x70,0xB1,0xAC,0x15,0x5B,0xB9,0x58,0xEF,0xB1,0x05,0xCE,0x70,0x4F,0xDD,0x66,0x19,0x4A,0xE7,0x33,0xAE,0xC0,0xA5,0x86,0x4D,0x6A,0x29,0xAD,0x44,0x9F,0x29,0x39,0x02,0x1B,0x77,0xC1,0x02,0x06,0xEA,0x72,0xF0,0x1B,0xCB,0xE1,0x6E,0xA7,0xCB,0xC1,0xC7,0x13,0x75,0xF7,0x7A,0x5C,0xA8,0xD3,0x61,0xD9,0x08,0xD7,0xD4,0x65,0x0E,0xC0,0x2D,0x77,0xF7,0xBB,0x95,0x4A,0xD3,0xB4,0x11,0xAE,0xA9,0xCB,0x1C,0x80,0x5B,0xB5,0xDB,0x03,0x0C,0xF6,0xD9,0xE0,0x37,0x96,0x5D,0xBB,0x58,0x0A,0x06,0x18,0xD7,0xB4,0x96,0xB9,0x00,0xC3,0x07,0xC0,0xC0,0x02,0x98,0x4E,0x06,0x07,0xF0,0x78,0x97,0x07,0xC6,0x9A,0x57,0x8E,0xCC,0x5D,0x75,0x3F,0xCF,0xDF,0xC0,0xB8,0x26,0xC0,0x61,0x7F,0x55,0x75,0xCD,0xDD,0x01,0x60,0xBF,0x5A,0x9E,0x10,0x18,0x3C,0x80,0x81,0x8D,0xBB,0x23,0x94,0xB0,0x70,0xD7,0xE8,0x71,0x89,0x1B,0x39,0x80,0x81,0x8D,0xBB,0x08,0xBA,0xDD,0xAC,0x1B,0x0D,0x40,0x27,0x2C,0xDC,0xC5,0xEF,0x07,0x53,0xC3,0xFA,0x5B,0x22,0xBC,0xCB,0xF5,0xCB,0x9E,0xAE,0x1A,0x45,0xD0,0x01,0x58,0xD4,0xF3,0x9F,0xC0,0xF9,0x17,0x0D,0x67,0x94,0xE3,0xB3,0x5E,0xBD,0x30,0xC5,0x34,0x6A,0x33,0xE6,0xAD,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5822_32x32[320] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x20,0x00,0x00,0x00,0x20,0x08,0x06,0x00,0x00,0x00,0x73,0x7A,0x7A,0xF4,0x00,0x00,0x01,0x07,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0x95,0xB1,0x0D,0xC2,0x30,0x10,0x45,0x53,0x53,0x20,0x2A,0x0A,0xAA,0x88,0x32,0x53,0x64,0x04,0x36,0x80,0x29,0xA8,0x69,0xE9,0x28,0x18,0xC0,0x1B,0x84,0x11,0x10,0x13,0x64,0x08,0x06,0xC8,0x00,0x91,0x8E,0xFB,0xD6,0x59,0x32,0x21,0x90,0x04,0x7C,0xA6,0xB1,0xA5,0xD3,0x61,0x17,0xFC,0xF7,0xFF,0x9D,0x20,0xCB,0xD2,0x49,0x27,0xC2,0x69,0xDB,0xB6,0xE6,0x22,0xA9,0xFA,0x1F,0x00,0xE4,0x57,0x02,0x88,0x3E,0xEF,0xD8,0x00,0x2F,0x62,0x09,0x40,0x0D,0x60,0xEC,0xBC,0x35,0x01,0x46,0x89,0x25,0x80,0x20,0x00,0xBF,0xCC,0x3B,0x14,0xC0,0x54,0xB1,0x86,0x6B,0x27,0x6F,0xA5,0xDC,0xA3,0x02,0x1C,0xE8,0x36,0x2B,0xB9,0xAE,0xE8,0xB8,0xC7,0x04,0x80,0xDB,0x05,0x0B,0x5F,0xB8,0x08,0x1D,0x77,0x97,0x42,0x8C,0x79,0x9F,0x58,0x34,0x17,0x71,0x57,0xB9,0x4B,0x41,0x75,0xBB,0xE5,0x33,0xC4,0x4D,0x75,0x5C,0xD2,0x79,0xBF,0x22,0x74,0xDC,0x5D,0x0A,0xDA,0x00,0xC6,0xB9,0xDF,0x6E,0xD6,0x54,0x14,0x85,0xED,0x7E,0x0A,0xDA,0x00,0xD6,0x3D,0x04,0xE1,0x1E,0x00,0xE8,0x02,0x60,0x53,0xF8,0x76,0x07,0x46,0xBD,0xF9,0xB3,0xEF,0x01,0xB0,0x29,0xA8,0xFE,0x1B,0x3A,0xF7,0x1F,0x00,0x8C,0xA6,0xF8,0xD3,0xE6,0x63,0xF9,0x00,0x20,0x4B,0xA8,0x9F,0x82,0xEF,0x1E,0x75,0xAF,0xE6,0xD6,0x3D,0x7A,0x07,0xC0,0xA8,0xBB,0xF7,0x21,0xFA,0xDE,0x83,0xA7,0xD0,0x75,0x3F,0x30,0x82,0xB0,0x29,0xBC,0x73,0x3F,0x00,0x10,0x36,0x05,0xFE,0xB2,0x66,0xE2,0x08,0xEC,0x2F,0xE2,0x03,0x48,0x68,0xAC,0x2A,0xD6,0x6C,0x33,0xA4,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const Win81IconFrame kWin81Frames_5822[3] = {{57, 57, 502, kWin81Png_5822_57x57}, {44, 44, 379, kWin81Png_5822_44x44}, {32, 32, 320, kWin81Png_5822_32x32}};
static const uint8_t kWin81Png_5823_57x57[173] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x39,0x00,0x00,0x00,0x39,0x08,0x06,0x00,0x00,0x00,0x8C,0x18,0x83,0x85,0x00,0x00,0x00,0x74,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xD5,0xB1,0x09,0xC0,0x30,0x0C,0x45,0x41,0x8F,0xE6,0x69,0xBC,0xFF,0x00,0x2A,0x12,0x52,0x3B,0x04,0x42,0xEC,0x08,0x71,0x0F,0xD4,0xA9,0xB9,0xEA,0xB7,0x26,0x49,0xD2,0x55,0x44,0xF4,0xF3,0xC6,0xE4,0x7A,0x25,0xE4,0xB8,0x3B,0x48,0x48,0x48,0x48,0xC8,0xB7,0xF3,0x50,0x01,0xF9,0x08,0x80,0x84,0x84,0x84,0x84,0x5C,0x31,0x0F,0xD9,0x91,0x9F,0x00,0x20,0x21,0x21,0x21,0x21,0x4B,0x21,0x77,0x6E,0xE0,0x9F,0xC8,0x6D,0x00,0x48,0x48,0x48,0xC8,0x1A,0xC8,0x6C,0xF3,0xB0,0x0A,0x99,0x0A,0x00,0x09,0x09,0x09,0x09,0x59,0x6D,0x27,0x53,0xFD,0x48,0x92,0x24,0x49,0x4A,0xDA,0x01,0x36,0x16,0xCE,0x03,0x8F,0x84,0xB4,0x2B,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5823_44x44[183] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x2C,0x00,0x00,0x00,0x2C,0x08,0x06,0x00,0x00,0x00,0x1E,0x84,0x5A,0x01,0x00,0x00,0x00,0x7E,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xD6,0xB1,0x0D,0xC0,0x20,0x0C,0x00,0x41,0x2A,0x86,0xC8,0x34,0xEC,0xC0,0x0E,0xEC,0x3F,0x80,0x8B,0xB8,0x48,0x81,0x90,0x42,0x81,0x6C,0x62,0xA2,0x7F,0xC9,0x15,0x05,0xD7,0x18,0x91,0x12,0x11,0x11,0xD1,0x93,0x88,0x14,0x9D,0xD6,0x4D,0x89,0x0E,0x6E,0xE3,0x00,0x06,0x1C,0x0D,0x3C,0x5B,0xAC,0xA8,0xE0,0x57,0x14,0xE0,0xDF,0x82,0xF5,0xA2,0xAC,0x73,0x75,0x93,0xA3,0x83,0xEB,0x70,0x71,0x8D,0x0E,0x5E,0x42,0x01,0x3E,0x1A,0xEC,0xB1,0x58,0xDE,0x60,0xF3,0xC5,0xF2,0x06,0x9B,0xA3,0x00,0x03,0xB6,0x06,0xAF,0x7E,0x05,0xBF,0x04,0x6F,0x45,0x01,0x06,0x0C,0xF8,0x40,0xF0,0xEC,0x59,0xDB,0x7A,0x46,0x44,0x44,0x31,0xBA,0x01,0x58,0xC1,0x00,0x1F,0x88,0xFB,0xE5,0xA8,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5823_32x32[149] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x20,0x00,0x00,0x00,0x20,0x08,0x06,0x00,0x00,0x00,0x73,0x7A,0x7A,0xF4,0x00,0x00,0x00,0x5C,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xD2,0x31,0x0E,0x00,0x10,0x10,0x44,0x51,0x77,0x74,0x07,0xF7,0x3F,0xC0,0x16,0x14,0x0A,0x89,0x66,0x31,0x96,0xE2,0x4F,0xB2,0x8D,0x66,0x5E,0x32,0x52,0x22,0x24,0x20,0x66,0x96,0xDB,0x95,0x7E,0xF9,0x05,0xA0,0x8C,0x07,0x20,0x7C,0xEF,0x68,0xC0,0x54,0x06,0xE0,0x1A,0xC0,0xBB,0xF7,0x4D,0x80,0xAB,0x0C,0x80,0x04,0x70,0xB2,0xB7,0x0A,0xB0,0x5D,0x06,0x60,0x19,0xA0,0xDE,0x7B,0x07,0x20,0x2D,0x03,0xA0,0xFA,0x03,0xD2,0x37,0x42,0xC8,0x37,0xA9,0x3A,0xEB,0x66,0x1A,0xF5,0xD4,0x17,0xF4,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const Win81IconFrame kWin81Frames_5823[3] = {{57, 57, 173, kWin81Png_5823_57x57}, {44, 44, 183, kWin81Png_5823_44x44}, {32, 32, 149, kWin81Png_5823_32x32}};
static const uint8_t kWin81Png_5824_57x57[180] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x39,0x00,0x00,0x00,0x39,0x08,0x06,0x00,0x00,0x00,0x8C,0x18,0x83,0x85,0x00,0x00,0x00,0x7B,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xD7,0x3B,0x0A,0x80,0x30,0x10,0x45,0x51,0x97,0xE6,0x6A,0xB2,0xAE,0x2C,0x34,0x30,0x8A,0xB5,0xA2,0xF8,0x89,0x61,0x38,0x17,0xA6,0x4B,0x73,0xAA,0x47,0xA6,0x49,0x92,0xA4,0xAD,0xD6,0xDA,0xBC,0x5E,0xD9,0xB9,0x39,0x13,0xB2,0x1C,0x1D,0x24,0x24,0x24,0x24,0xE4,0xDD,0x79,0xC8,0x80,0x3C,0x05,0x40,0x42,0x42,0x42,0x42,0x7E,0x31,0x0F,0xA3,0x23,0x5F,0x01,0x40,0x42,0x42,0x42,0x42,0xA6,0x42,0xF6,0xDC,0xC0,0x3F,0x91,0xDD,0x00,0x90,0x90,0x90,0x90,0x39,0x90,0x11,0x51,0x63,0xBF,0x9A,0x09,0x79,0x18,0x24,0x24,0x24,0x24,0x24,0xE4,0xF3,0x9D,0xBC,0xF2,0xD5,0xEA,0xF6,0x46,0x92,0x24,0x49,0xD2,0xA0,0x2D,0x09,0x74,0xF4,0xFD,0x4D,0x21,0x95,0x95,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5824_44x44[188] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x2C,0x00,0x00,0x00,0x2C,0x08,0x06,0x00,0x00,0x00,0x1E,0x84,0x5A,0x01,0x00,0x00,0x00,0x83,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xD7,0x41,0x0A,0x80,0x20,0x14,0x45,0x51,0x47,0x2E,0xA2,0xD5,0xB8,0x07,0xF7,0xE0,0xBA,0x5C,0xA8,0x60,0x7F,0xD0,0x40,0x84,0x24,0xE2,0x0B,0xAF,0xB8,0x17,0xDE,0x28,0xC2,0x33,0x31,0x28,0x04,0x22,0x22,0xA2,0xAB,0xD6,0x5A,0xB2,0x95,0x61,0x49,0x1D,0x5C,0xE6,0x01,0x06,0xAC,0x06,0x5E,0x5D,0x2C,0x55,0xF0,0x2D,0x0A,0xF0,0x6F,0xC1,0x76,0x50,0xB4,0x1D,0xC3,0xA2,0x3A,0x38,0x4F,0x07,0x67,0x75,0xF0,0x2B,0x14,0xE0,0x4F,0x83,0x77,0x5C,0xAC,0xDD,0x60,0xF7,0x8B,0xB5,0x1B,0xEC,0x8E,0x02,0x0C,0xD8,0x1B,0x6C,0x2F,0x54,0x5B,0x1F,0x56,0xD5,0xC1,0x7D,0x1E,0x60,0xC0,0x80,0x01,0x3F,0xFE,0xAC,0xAD,0xFE,0x7E,0xDD,0x9F,0x11,0x11,0x91,0x46,0x27,0xB5,0xA0,0x17,0x23,0xA2,0x8F,0xD6,0xBA,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5824_32x32[161] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x20,0x00,0x00,0x00,0x20,0x08,0x06,0x00,0x00,0x00,0x73,0x7A,0x7A,0xF4,0x00,0x00,0x00,0x68,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0x94,0x51,0x0A,0x80,0x20,0x14,0x04,0xBD,0xA3,0x77,0xF0,0xD4,0x1E,0xE5,0xC1,0x66,0x11,0x14,0xD4,0x87,0x99,0x3E,0xFD,0x98,0x81,0xFD,0x11,0x61,0x07,0x56,0x0C,0x01,0xC0,0x01,0x33,0x8B,0x25,0xE9,0x4C,0x9C,0x21,0x90,0xEE,0x41,0xC0,0x7D,0x6F,0x6F,0x81,0x47,0x19,0x02,0xC3,0x04,0x6A,0xF7,0x1E,0x29,0x50,0x55,0x86,0x40,0x17,0x81,0x3F,0x7B,0xF7,0x12,0x68,0x2E,0x43,0xE0,0xB3,0x80,0xA4,0xAC,0x8B,0x3C,0x43,0x40,0xE5,0xE2,0x91,0x1D,0x04,0x56,0x79,0x03,0x6F,0xFF,0x40,0xF3,0x19,0x00,0x2C,0xC3,0x06,0x45,0x83,0x72,0x4C,0x4D,0x53,0x52,0x5C,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const Win81IconFrame kWin81Frames_5824[3] = {{57, 57, 180, kWin81Png_5824_57x57}, {44, 44, 188, kWin81Png_5824_44x44}, {32, 32, 161, kWin81Png_5824_32x32}};
static const uint8_t kWin81Png_5825_57x57[182] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x39,0x00,0x00,0x00,0x39,0x08,0x06,0x00,0x00,0x00,0x8C,0x18,0x83,0x85,0x00,0x00,0x00,0x7D,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xD8,0x41,0x0A,0x80,0x20,0x10,0x86,0xD1,0x8E,0xD6,0x69,0x3A,0x97,0x07,0x15,0xA6,0x68,0xAD,0x28,0x52,0x20,0xC3,0xFB,0x60,0x76,0x6D,0xDE,0xEA,0xC7,0x8E,0x43,0x92,0xA4,0xB7,0x5A,0xEB,0xF9,0xDC,0xD5,0xB8,0x33,0x13,0xF2,0xEA,0x1D,0x24,0x24,0x24,0x24,0xE4,0xEA,0x3C,0x64,0x40,0x0E,0x01,0x90,0x90,0x90,0x90,0x90,0x7F,0xCC,0xC3,0xEE,0xC8,0x4F,0x00,0x90,0x90,0x90,0x90,0x90,0xA9,0x90,0x11,0x51,0xA2,0x5D,0xC9,0x84,0xEC,0x06,0x09,0x09,0x09,0x09,0xB9,0x3A,0x0F,0x19,0x90,0x43,0x00,0x24,0x24,0x24,0x24,0x24,0xE4,0xFA,0x4E,0xCE,0x3C,0xB5,0x66,0x7E,0x49,0x7E,0xF2,0x8D,0x24,0x49,0x92,0xA4,0x4D,0xBB,0x01,0x48,0x3C,0x3B,0x08,0xCD,0x52,0xAF,0xCA,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5825_44x44[195] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x2C,0x00,0x00,0x00,0x2C,0x08,0x06,0x00,0x00,0x00,0x1E,0x84,0x5A,0x01,0x00,0x00,0x00,0x8A,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xD7,0xB1,0x09,0x80,0x30,0x14,0x45,0x51,0xAB,0xD4,0xA9,0x9D,0x26,0x3B,0x64,0x87,0xCC,0x95,0x91,0x32,0x50,0x20,0xFE,0x42,0x21,0x04,0xFC,0x45,0xAA,0xA7,0xDC,0x0B,0xAF,0x12,0xF5,0x34,0x2A,0x1E,0x07,0x11,0x11,0xD1,0x5D,0xEF,0x3D,0xD9,0xCA,0xB4,0xA4,0x0E,0x2E,0xEB,0x00,0x03,0x56,0x03,0x7B,0x0F,0x96,0x2A,0xF8,0x15,0x05,0xF8,0xB7,0x60,0xBB,0x51,0xB0,0x9D,0xD3,0x82,0x3A,0x38,0x2F,0x37,0xCE,0xEA,0xE0,0x2D,0x14,0xE0,0x4F,0x83,0xED,0x62,0xF1,0xFE,0x08,0x3C,0x8B,0xEA,0xE0,0x66,0x1B,0xD3,0x9A,0x3A,0x78,0xAC,0x03,0x0C,0x58,0x0D,0x6C,0x27,0xD4,0x05,0x55,0xD5,0xC1,0x1E,0x0A,0x30,0x60,0xC0,0x80,0xFD,0xD7,0x9A,0x77,0xCC,0xFB,0x33,0xDE,0x3A,0x46,0x44,0x44,0x1A,0x5D,0x6D,0x02,0x3D,0xD8,0xF5,0x72,0x58,0x8E,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5825_32x32[163] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x20,0x00,0x00,0x00,0x20,0x08,0x06,0x00,0x00,0x00,0x73,0x7A,0x7A,0xF4,0x00,0x00,0x00,0x6A,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0x95,0x41,0x0A,0xC0,0x20,0x0C,0x04,0xFD,0xA3,0x7F,0xF0,0xD5,0x3E,0x25,0x90,0xDA,0x52,0x68,0xC1,0x1C,0x72,0x30,0xD1,0xC3,0x0C,0xEC,0x45,0x90,0x1D,0x48,0xD0,0x52,0x00,0x12,0x10,0x91,0x3A,0xD2,0xDE,0xD4,0x1D,0x02,0xED,0x1F,0x04,0xD2,0xE7,0x9D,0x2D,0x30,0x95,0x21,0x10,0x26,0xE0,0x9D,0x77,0xA4,0x80,0xAB,0x0C,0x81,0x25,0x02,0xAA,0xDA,0xF5,0xA3,0xEF,0x10,0xD0,0x71,0xF9,0xC9,0x0D,0x02,0xA1,0x02,0xD6,0xBC,0xB3,0x05,0xA6,0x32,0x04,0x4E,0xD8,0x01,0xEB,0x1D,0xB0,0xFE,0x02,0xD7,0x19,0x00,0x1C,0xC3,0x05,0x45,0x22,0x88,0x56,0xBD,0xCC,0xE9,0xAD,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const Win81IconFrame kWin81Frames_5825[3] = {{57, 57, 182, kWin81Png_5825_57x57}, {44, 44, 195, kWin81Png_5825_44x44}, {32, 32, 163, kWin81Png_5825_32x32}};
static const uint8_t kWin81Png_5826_57x57[186] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x39,0x00,0x00,0x00,0x39,0x08,0x06,0x00,0x00,0x00,0x8C,0x18,0x83,0x85,0x00,0x00,0x00,0x81,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xDA,0x31,0x0A,0x80,0x30,0x10,0x45,0x41,0x8F,0xE6,0x69,0x72,0xAE,0x1C,0x34,0x10,0xC5,0xCA,0x22,0x92,0x20,0x11,0x64,0x33,0x0F,0xB6,0xB3,0x99,0xEA,0x17,0x71,0xDB,0x24,0x49,0xBA,0x2A,0xA5,0xEC,0xE7,0xA5,0xC6,0xED,0x91,0x90,0xE9,0xE9,0x20,0x21,0x21,0x21,0x21,0xDF,0xCE,0x43,0x04,0x64,0x17,0x00,0x09,0x09,0x09,0x09,0x79,0xAF,0xD6,0x9A,0x6B,0xBB,0x1C,0x09,0xF9,0x18,0x24,0x24,0x24,0x24,0xE4,0xB2,0xC8,0x91,0x0D,0x8C,0x80,0xEC,0x02,0x20,0x21,0x21,0x21,0x21,0xBF,0x98,0x87,0xBF,0x23,0xA7,0x00,0x20,0x21,0x21,0x21,0x21,0x57,0x44,0x8E,0xEC,0xE4,0x94,0x6F,0x06,0x5F,0xB5,0xE2,0xFF,0x18,0x21,0x49,0x92,0x24,0x45,0xED,0x00,0x88,0xB4,0xA4,0x74,0xF2,0xE2,0x5E,0xB8,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5826_44x44[191] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x2C,0x00,0x00,0x00,0x2C,0x08,0x06,0x00,0x00,0x00,0x1E,0x84,0x5A,0x01,0x00,0x00,0x00,0x86,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xD8,0x41,0x0A,0x80,0x20,0x10,0x46,0x61,0x8F,0xE0,0x91,0x3C,0x8D,0xE7,0xF2,0x48,0x1E,0x48,0xB0,0x59,0x18,0x88,0xD0,0x04,0xAE,0xFE,0xF2,0x3D,0x98,0x55,0x84,0xDF,0xA2,0x09,0x2A,0x04,0x22,0x22,0xA2,0x51,0x6B,0x2D,0xD9,0xE4,0x69,0x92,0x3A,0x38,0xAF,0x03,0x18,0xB0,0x1A,0xD8,0x5B,0x2C,0x55,0xF0,0x23,0x0A,0xF0,0x6F,0xC1,0x76,0x50,0x1C,0xCF,0xEA,0x3D,0x51,0x1D,0x5C,0x6D,0xFA,0x34,0x55,0x1D,0xDC,0xD7,0x01,0xFC,0x7B,0xF0,0xCB,0x62,0x49,0x82,0xBD,0xC5,0x92,0x04,0x7B,0x28,0xC0,0x80,0x25,0xC0,0x76,0x43,0x59,0x0E,0x2E,0xEA,0xE0,0x5D,0x14,0x60,0xC0,0x80,0x4F,0x01,0x7B,0xAF,0xB5,0xDD,0x6B,0xDE,0x57,0xF3,0xB7,0x7E,0x55,0x11,0x11,0x1D,0xD8,0x05,0x58,0xF7,0x73,0x7E,0xCA,0xE9,0xFC,0xB1,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5826_32x32[163] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x20,0x00,0x00,0x00,0x20,0x08,0x06,0x00,0x00,0x00,0x73,0x7A,0x7A,0xF4,0x00,0x00,0x00,0x6A,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0x96,0x41,0x0A,0xC0,0x20,0x0C,0x04,0xFD,0xA3,0x7F,0xF0,0xD5,0x3E,0x25,0xB0,0xB5,0xA5,0xA0,0x60,0x2D,0xB9,0x64,0x73,0xD9,0x81,0xBD,0x78,0x70,0x07,0x92,0x43,0x4A,0x11,0x82,0x80,0x99,0xD5,0x91,0xF6,0xA6,0x66,0x08,0xB4,0x35,0x12,0xA0,0xCF,0x9B,0x2D,0xB0,0x95,0x49,0x20,0x4C,0x00,0x40,0xC7,0xA4,0x67,0x08,0x60,0x7C,0xF8,0xE4,0x46,0x02,0xA1,0x02,0x5F,0xF3,0x66,0x0B,0x6C,0x65,0x12,0x08,0x13,0xF0,0xCE,0x3B,0x52,0xC0,0x55,0x26,0x01,0xF6,0x0E,0xB8,0xDE,0x0E,0xF7,0x40,0xEE,0x4D,0x28,0x84,0xF8,0xE3,0x02,0x88,0x76,0xA8,0x38,0xCD,0x9B,0xA3,0x76,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const Win81IconFrame kWin81Frames_5826[3] = {{57, 57, 186, kWin81Png_5826_57x57}, {44, 44, 191, kWin81Png_5826_44x44}, {32, 32, 163, kWin81Png_5826_32x32}};
static const uint8_t kWin81Png_5827_57x57[183] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x39,0x00,0x00,0x00,0x39,0x08,0x06,0x00,0x00,0x00,0x8C,0x18,0x83,0x85,0x00,0x00,0x00,0x7E,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xDA,0x31,0x0A,0x80,0x30,0x10,0x45,0xC1,0x1C,0xCD,0xD3,0x78,0x2E,0x0F,0x1A,0x58,0xC5,0x3A,0xA2,0x48,0x88,0xB2,0x99,0x07,0xDB,0xA5,0x99,0xEA,0x37,0x29,0x45,0x92,0xA4,0xB3,0x5A,0xEB,0x72,0xDC,0xDA,0xB8,0x25,0x13,0x72,0xBD,0x3A,0x48,0x48,0x48,0x48,0xC8,0x56,0x11,0xB1,0x45,0xBB,0x2D,0x13,0xF2,0x32,0x48,0x48,0x48,0x48,0xC8,0xB7,0xF3,0x90,0x01,0x79,0x0B,0x80,0x84,0x84,0x84,0x84,0x9C,0x0E,0xD9,0x6B,0x03,0xFF,0x8E,0xEC,0x02,0x80,0x84,0x84,0x84,0x9C,0x07,0x39,0x72,0x1E,0xBE,0x44,0x0E,0x03,0x40,0x42,0x42,0x42,0x42,0x66,0x43,0x3E,0xD9,0xC9,0x61,0x6F,0xA6,0xF8,0x18,0x21,0x49,0x92,0x24,0x65,0x6D,0x07,0x4B,0x35,0x2C,0xF1,0xE2,0x35,0xB3,0x06,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5827_44x44[190] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x2C,0x00,0x00,0x00,0x2C,0x08,0x06,0x00,0x00,0x00,0x1E,0x84,0x5A,0x01,0x00,0x00,0x00,0x85,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xD8,0xB1,0x0D,0x80,0x20,0x14,0x45,0x51,0x46,0x60,0x24,0xA6,0x61,0x2E,0x46,0x62,0x20,0x12,0xFC,0x05,0x26,0x84,0x02,0x12,0x0C,0xF2,0xC5,0x7B,0x93,0x57,0x59,0x78,0x1A,0xD4,0x68,0x0C,0x11,0x11,0x51,0x29,0xA5,0xE4,0x64,0xBE,0x9A,0xD3,0x0E,0xF6,0xED,0x00,0x03,0xD6,0x06,0x16,0x44,0x90,0xE5,0x6A,0x41,0x3B,0x38,0xB7,0x03,0x7C,0x3C,0x58,0x6E,0x64,0xCB,0x4B,0xE0,0x9E,0xD5,0x0E,0x8E,0x0D,0x2A,0x6A,0x07,0xF7,0x50,0x80,0xCF,0x04,0x3F,0x38,0x58,0xDB,0xC0,0xB3,0x07,0x6B,0x1B,0x78,0x16,0x05,0x18,0xF0,0x6B,0xE0,0xC1,0xA7,0xA0,0x4A,0xF0,0x0A,0x14,0x60,0xC0,0x80,0x4F,0x02,0xF7,0x1E,0x6B,0x2B,0xAE,0x7D,0xEB,0x57,0x15,0x11,0xD1,0x0F,0xBB,0x00,0xCA,0xE6,0xB7,0x55,0xB2,0x4F,0x9F,0x10,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5827_32x32[163] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x20,0x00,0x00,0x00,0x20,0x08,0x06,0x00,0x00,0x00,0x73,0x7A,0x7A,0xF4,0x00,0x00,0x00,0x6A,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0x96,0xC1,0x09,0xC0,0x20,0x10,0x04,0xED,0xD1,0x1E,0xAC,0xDA,0x52,0x0E,0x2E,0x26,0x04,0x12,0x48,0x08,0x62,0x5C,0xEF,0x33,0x03,0xFB,0xF1,0xB3,0x03,0xEB,0xE3,0x52,0x02,0x58,0x80,0x99,0xE5,0x96,0x72,0x26,0x47,0x08,0x94,0x7B,0x10,0x90,0x96,0xB9,0x7B,0xF5,0x8B,0x1A,0x21,0xE0,0xAD,0xE4,0xC8,0x0E,0x02,0x52,0x81,0xB7,0xBD,0x57,0x0B,0x3C,0xCA,0x10,0x90,0x09,0xF4,0xEE,0xAD,0x14,0xE8,0x2A,0x43,0x60,0x8A,0xC0,0x9F,0xBD,0x67,0x09,0x0C,0x97,0x21,0xA0,0xFC,0x03,0xC3,0x6F,0xE1,0x37,0x21,0x00,0x7C,0xB1,0x01,0x5E,0x3C,0xD1,0xF2,0x86,0x2E,0xB7,0x7E,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const Win81IconFrame kWin81Frames_5827[3] = {{57, 57, 183, kWin81Png_5827_57x57}, {44, 44, 190, kWin81Png_5827_44x44}, {32, 32, 163, kWin81Png_5827_32x32}};
static const uint8_t kWin81Png_5828_57x57[166] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x39,0x00,0x00,0x00,0x39,0x08,0x06,0x00,0x00,0x00,0x8C,0x18,0x83,0x85,0x00,0x00,0x00,0x6D,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xD5,0x31,0x0A,0x80,0x30,0x10,0x44,0xD1,0xDC,0xFF,0x14,0xB9,0xE9,0x0A,0xD6,0x8A,0x20,0x26,0x2E,0xC3,0xFB,0xF5,0x34,0xAF,0x9A,0x31,0x24,0x49,0x3A,0xAB,0xAA,0x59,0xD7,0xCD,0x24,0xE4,0x6D,0x90,0x90,0x90,0x90,0x90,0x6F,0xEF,0x21,0x01,0xF9,0x08,0x80,0x84,0x84,0x84,0x84,0x5C,0x71,0x0F,0xDD,0x91,0x9F,0x00,0x20,0x21,0x21,0x21,0x21,0xA3,0x90,0x3B,0x3F,0xF0,0x4F,0xE4,0x36,0x00,0x24,0x24,0x24,0x64,0x06,0xB2,0xDB,0x3D,0xAC,0x42,0xB6,0x02,0x40,0x42,0x42,0x42,0x42,0xA6,0xFD,0x64,0xAB,0x8D,0x24,0x49,0x92,0xA4,0xA6,0x1D,0x0B,0x8C,0xD4,0x61,0x70,0x8C,0x4A,0xA7,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5828_44x44[186] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x2C,0x00,0x00,0x00,0x2C,0x08,0x06,0x00,0x00,0x00,0x1E,0x84,0x5A,0x01,0x00,0x00,0x00,0x81,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xD8,0xB1,0x09,0xC0,0x20,0x10,0x46,0x61,0x47,0x70,0xA4,0x8C,0x7A,0x23,0x39,0x90,0x70,0xB1,0x48,0x61,0x0C,0x2A,0x58,0xFD,0xD1,0xF7,0xE0,0x2A,0x0B,0xBF,0xE6,0x84,0x24,0x04,0x22,0x22,0xA2,0x27,0x77,0x37,0x7F,0x67,0xEA,0xE0,0x4F,0x80,0x01,0xAB,0x81,0x47,0x8B,0xA5,0x0A,0xEE,0xA2,0x00,0x6F,0x0B,0xCE,0x39,0xC7,0x32,0x57,0x35,0x51,0x1D,0x9C,0xCA,0x78,0x35,0x49,0x1D,0xEC,0xED,0x00,0xDE,0x1E,0x3C,0x5A,0x2C,0x55,0x70,0x77,0xB1,0x54,0xC1,0x5D,0x14,0x60,0xC0,0x2A,0xE0,0x72,0x91,0x35,0x17,0x9B,0x3A,0x78,0x09,0x05,0x18,0x30,0xE0,0x83,0xC0,0xA3,0x67,0x6D,0xE9,0x6C,0xF2,0xD5,0xFC,0xAF,0x5F,0x55,0x44,0x44,0x07,0x76,0x03,0x6A,0x87,0x13,0x23,0xE8,0x49,0x26,0x2F,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5828_32x32[150] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x20,0x00,0x00,0x00,0x20,0x08,0x06,0x00,0x00,0x00,0x73,0x7A,0x7A,0xF4,0x00,0x00,0x00,0x5D,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xD2,0x31,0x0A,0xC0,0x20,0x10,0x44,0x51,0xEF,0x7F,0x46,0x8F,0xB2,0x30,0x41,0x1B,0x0B,0x1B,0x63,0xC6,0x8D,0xC5,0xFF,0x60,0x93,0x66,0x1E,0x6C,0x4A,0x21,0x4A,0x48,0x52,0xD5,0xA8,0xFE,0x01,0x50,0x44,0xF4,0xD7,0x02,0x90,0x7E,0xEF,0x6C,0xC0,0x34,0x06,0xE0,0x18,0x60,0xF5,0xDE,0x27,0x01,0x4B,0x63,0x00,0x2C,0x80,0x2F,0xF7,0x76,0x01,0xB6,0xC7,0x00,0xBC,0x06,0xB8,0xEF,0xBD,0x03,0xB0,0x8E,0x01,0x70,0xFD,0x03,0xD6,0x6F,0x44,0x74,0x4D,0x0F,0x15,0x22,0x05,0x93,0x43,0xC7,0x24,0x20,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const Win81IconFrame kWin81Frames_5828[3] = {{57, 57, 166, kWin81Png_5828_57x57}, {44, 44, 186, kWin81Png_5828_44x44}, {32, 32, 150, kWin81Png_5828_32x32}};
static const uint8_t kWin81Png_5952_57x57[618] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x39,0x00,0x00,0x00,0x39,0x08,0x06,0x00,0x00,0x00,0x8C,0x18,0x83,0x85,0x00,0x00,0x02,0x31,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0x9A,0xED,0x8D,0x84,0x20,0x10,0x86,0xB7,0x04,0x4A,0xA0,0x04,0x4B,0xB0,0x04,0x4B,0xB0,0x04,0x4B,0xA0,0x03,0x4B,0xA0,0x04,0x4B,0xB0,0x04,0x4B,0xA0,0x04,0x4B,0xF0,0x34,0x19,0xEF,0xCC,0x46,0x10,0xE1,0x1D,0xE4,0x0C,0x93,0x90,0xEC,0x0F,0x33,0xEC,0x03,0xCC,0x3B,0xC3,0xC7,0xE7,0x53,0xAC,0x98,0xB7,0x2D,0xCB,0x22,0xD6,0x36,0x2E,0x7F,0xB6,0xFD,0x16,0x6F,0x83,0x3C,0x02,0xFE,0x82,0xBE,0x6D,0x16,0x6D,0x26,0xDF,0x02,0x59,0x3B,0x20,0xEB,0x02,0x59,0x20,0x0B,0x64,0x81,0x2C,0x90,0x8E,0x14,0x21,0xD0,0x90,0xE4,0x57,0xE6,0x00,0xD8,0xAD,0x6D,0x5E,0x9B,0x66,0x80,0x54,0xE4,0x5B,0xE5,0x52,0xA6,0x59,0x13,0x7B,0x08,0x24,0xF9,0x9F,0x0F,0xDF,0x4D,0x49,0x67,0x75,0xED,0xAC,0xFA,0xFA,0x03,0xBB,0x69,0x20,0xA4,0x3A,0xF9,0x76,0xEB,0xB3,0x7A,0x12,0xD0,0x3A,0x9B,0x77,0x21,0x4F,0x66,0x31,0x1D,0xA8,0x07,0xA0,0xED,0x4F,0xD7,0xC0,0xEF,0xF9,0x40,0x2F,0x46,0x77,0xEF,0xB8,0x03,0x2E,0xD7,0xC6,0xA3,0x3F,0x89,0x86,0x1C,0x1D,0x1D,0x4E,0xAE,0x91,0x8D,0x50,0x57,0x49,0xBE,0xAD,0xFD,0xA2,0xD3,0x84,0x0B,0x50,0x70,0x15,0x03,0xB4,0x82,0x5C,0xA0,0x8A,0x7B,0x99,0x4E,0x3E,0xBB,0xFB,0xD8,0x8A,0xC7,0x03,0x54,0xC6,0x42,0xF6,0xB1,0x31,0x81,0x28,0xEB,0x2E,0x06,0x5B,0x73,0xED,0xE8,0xBB,0xD4,0xB5,0x2B,0x89,0x11,0x76,0x36,0x1D,0xB1,0x38,0xDE,0xF4,0x03,0x2B,0xD0,0x1D,0x02,0xD8,0x87,0x42,0x1A,0xD0,0x1F,0x43,0x42,0x4A,0x8B,0x1F,0x13,0x9A,0xF8,0x21,0xB2,0x8D,0xDE,0x6A,0x39,0x66,0xB3,0x42,0x2D,0xD5,0x2E,0x03,0xC8,0x16,0x92,0x4E,0x36,0xC5,0x42,0x05,0x38,0x03,0xA4,0x40,0x68,0x85,0x6D,0x49,0x98,0xC0,0xD8,0x86,0x9F,0x0C,0x58,0xF2,0xA6,0xB9,0xEB,0x24,0x7E,0xA4,0x78,0x21,0x4F,0x57,0x1A,0x02,0x52,0x65,0x04,0xA9,0x0A,0xE4,0x03,0x90,0xD5,0xEB,0x21,0xC9,0xDF,0x6C,0xA9,0x7F,0x45,0x6E,0x90,0x63,0x04,0x64,0x8B,0xC8,0xB9,0x68,0xE1,0x81,0xA5,0x90,0xAF,0x02,0x7B,0xA0,0xD6,0x30,0x6C,0xE2,0x6F,0xA7,0x90,0x21,0xD7,0xFB,0x44,0x64,0x31,0x60,0x2B,0xEB,0xDA,0x0C,0x20,0x1B,0x54,0x59,0x57,0xA1,0xE3,0x12,0x08,0x39,0xC0,0x94,0x1A,0xB5,0xD5,0x02,0x03,0xDA,0xB6,0x5A,0x73,0xA8,0x43,0x95,0xDB,0x6C,0x3A,0x36,0x0E,0x3D,0x7A,0xD4,0x96,0x58,0x75,0x64,0xA8,0x9C,0x24,0xC7,0xC8,0x05,0x27,0xF2,0x08,0x45,0x35,0xF0,0x83,0xAC,0xC3,0x6C,0x46,0x1D,0x49,0x26,0x38,0xDC,0x96,0x88,0x0E,0x54,0xCC,0xE1,0x32,0x63,0x1C,0x62,0x0E,0x97,0x2F,0x36,0xA9,0xAC,0xA0,0x96,0x3B,0x50,0x9E,0x6B,0x02,0x8F,0x65,0xBB,0xC7,0x68,0x03,0x16,0x19,0xF3,0xC4,0xCD,0x96,0xCF,0xD5,0xDD,0x10,0x13,0x23,0x34,0x98,0x7A,0xB9,0xB6,0x9A,0x33,0x3E,0x7C,0x40,0xF7,0x57,0x90,0xAD,0xE7,0x5D,0x89,0x38,0x14,0xEF,0x3E,0xD6,0xA6,0x50,0x3A,0x5F,0xD0,0x63,0xCC,0x6A,0x12,0xB0,0x63,0xD3,0x17,0x31,0x77,0xB6,0x44,0xD3,0x55,0x5B,0x1E,0x77,0x87,0x68,0x9B,0x92,0xBC,0x17,0x08,0x48,0x2F,0x28,0x53,0x9F,0xA7,0xED,0x86,0x58,0xDC,0x35,0x9D,0xDD,0x7B,0x58,0x82,0xED,0x2F,0xA4,0xDF,0x27,0xEE,0xFA,0x7F,0xF1,0xD8,0x97,0xC4,0x49,0x91,0xB0,0xB8,0xA0,0x0D,0x7D,0xA3,0x5E,0xF3,0x98,0xB0,0x18,0xA3,0xFD,0x00,0xB6,0x61,0x8E,0x1E,0x10,0x3E,0x35,0x3C,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5952_44x44[519] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x2C,0x00,0x00,0x00,0x2C,0x08,0x06,0x00,0x00,0x00,0x1E,0x84,0x5A,0x01,0x00,0x00,0x01,0xCE,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0x99,0x61,0x8D,0xC4,0x20,0x10,0x85,0x57,0x02,0x12,0x2A,0x01,0x09,0x95,0x50,0x09,0x48,0x40,0x02,0x0E,0x2A,0xA1,0x12,0x2A,0x01,0x09,0x48,0x40,0x42,0x25,0x70,0x74,0x43,0x93,0x1E,0xC7,0x74,0x61,0x06,0xD8,0x26,0xD7,0x49,0xF8,0xB5,0xE9,0xF0,0x75,0x78,0xBC,0x81,0xEE,0xEB,0xF5,0xDF,0xC3,0x39,0xA7,0xFC,0xB0,0x7E,0x18,0x3F,0xF8,0xDD,0x61,0x85,0xFB,0x1D,0x9B,0x1F,0xEC,0xCE,0xC0,0xDA,0xFD,0x8D,0xF1,0x01,0x7E,0x80,0x1F,0x60,0x3A,0x18,0xA3,0x02,0x77,0x71,0x8F,0xDD,0x57,0x83,0xBF,0x2E,0x14,0xE0,0x1D,0x36,0x58,0xDE,0xDC,0x0C,0xDC,0x27,0x96,0x11,0xC8,0x40,0x00,0x56,0xA7,0xDF,0x6D,0xF5,0x06,0xB3,0x57,0x34,0x01,0xB2,0x60,0x80,0x4F,0xD5,0x8D,0x1B,0x0C,0x6F,0x09,0xFB,0x0E,0x24,0xB0,0x04,0xD2,0xD1,0xA1,0x2F,0x92,0x5B,0x60,0xA9,0x31,0x92,0x88,0xA1,0x07,0xCA,0x06,0x4B,0x85,0xA9,0xE4,0x12,0x63,0x42,0x1A,0xEF,0xFC,0x58,0x60,0x53,0x02,0x8B,0xF1,0xE1,0x50,0x94,0x14,0xB4,0xA4,0x9E,0xBA,0x0E,0x19,0xB0,0xDA,0x8D,0xC3,0xFF,0x3E,0x01,0xD2,0x60,0x25,0xC0,0x16,0xD3,0xB1,0xB0,0x9D,0x0E,0xD8,0xD8,0x32,0x17,0x76,0xCC,0xB1,0xB0,0xCA,0xC0,0x29,0xAB,0xB3,0xB9,0xC0,0x73,0x62,0xD2,0xA1,0x25,0xF0,0x45,0x95,0x39,0x46,0x0E,0xA6,0x40,0x4A,0x14,0x60,0x8E,0x92,0x45,0xE2,0x21,0xD5,0xEB,0xB4,0x96,0x28,0xD6,0x8A,0xD1,0xEF,0xD8,0x11,0x38,0x7E,0x5E,0x63,0x80,0x79,0x47,0xE0,0xB8,0x03,0x6E,0xC5,0xC0,0x3D,0x0F,0xF0,0xA9,0x96,0x8D,0xA9,0x30,0x2B,0x98,0x70,0xBD,0x03,0x70,0xC9,0x84,0x23,0xE5,0x5C,0x90,0xB0,0x54,0xF3,0xE9,0x81,0x21,0x01,0x2C,0x0A,0x27,0x9D,0x42,0xA5,0x8B,0x6F,0x13,0xC5,0x9B,0x0E,0xB0,0xB5,0xE5,0xD5,0x21,0x42,0xB7,0x8B,0x63,0xC6,0xBC,0xE5,0xF6,0xA5,0xCF,0x5C,0x7B,0x4C,0xD8,0x43,0xBB,0xE8,0x00,0xAC,0x51,0x1B,0x1E,0x58,0x1A,0xDB,0x18,0x76,0x24,0x49,0x11,0x38,0x88,0xA8,0x86,0xDA,0xB5,0x14,0x77,0x82,0xDC,0x22,0x4F,0x53,0xE5,0xC0,0x29,0xEF,0xD6,0x98,0x44,0x73,0x93,0x9B,0x6D,0xDE,0x8D,0x9C,0x63,0x97,0xCA,0x00,0x09,0x45,0x05,0x19,0xAC,0x40,0x6E,0x45,0x49,0x0C,0x5D,0x12,0x5D,0x98,0x70,0x40,0xE4,0x9C,0x00,0xCD,0xD6,0xF1,0xFC,0x0F,0xD0,0x2E,0x2C,0x2B,0xCF,0xA8,0xA8,0x00,0xAC,0x2B,0xEB,0x46,0x5E,0x1B,0xFA,0xD0,0xB7,0x0E,0xDA,0x57,0x61,0x2C,0x17,0xB2,0x8A,0x5F,0x9A,0xB5,0xB0,0x1F,0xED,0xEA,0x87,0x6C,0xDD,0x91,0xC4,0x85,0x06,0x4B,0x42,0xA3,0x3F,0x4B,0x11,0xC0,0x0D,0x02,0x74,0xF9,0xEA,0x57,0xF9,0xD0,0x64,0x64,0x00,0xD1,0xA7,0x97,0x38,0x34,0xAD,0x83,0x9E,0xA7,0x5B,0xFF,0x67,0xD7,0x2A,0x7E,0x00,0xEA,0x84,0x39,0xEA,0x02,0x12,0xF2,0xC3,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5952_32x32[354] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x20,0x00,0x00,0x00,0x20,0x08,0x06,0x00,0x00,0x00,0x73,0x7A,0x7A,0xF4,0x00,0x00,0x01,0x29,0x49,0x44,0x41,0x54,0x78,0xDA,0xE5,0x56,0x5B,0x0D,0xC3,0x30,0x0C,0x2C,0x84,0x40,0x28,0x84,0x42,0x18,0x94,0x40,0x18,0x84,0x30,0x19,0x84,0x40,0x28,0x84,0x42,0x28,0x04,0x43,0xC8,0x9A,0x29,0xD2,0x3C,0x2F,0xC9,0x7C,0x6E,0xA5,0xA9,0xAA,0xA5,0x7C,0x35,0xF1,0x9D,0x1F,0x3D,0x7B,0x18,0xCE,0x6A,0x29,0x25,0x9F,0xDE,0xE6,0xFF,0x41,0x60,0x61,0x04,0xE6,0x4B,0x12,0x98,0xAF,0x43,0x60,0x03,0xB8,0xA3,0x04,0x6A,0x6F,0x2C,0xC0,0x23,0xAB,0xB5,0xD7,0x12,0x60,0x7F,0x48,0x7E,0x3B,0x5A,0xC1,0xA7,0xED,0x10,0x03,0x59,0x01,0x02,0x2B,0xFB,0x96,0x7D,0x4C,0x96,0xC8,0x39,0xF8,0x2B,0x1A,0x80,0xC0,0x22,0xDE,0x12,0x94,0x89,0x8A,0x83,0xC7,0x76,0x1C,0x40,0xC0,0x95,0x37,0xCD,0x00,0x7A,0xE0,0x41,0x82,0x5B,0xFF,0x82,0x0A,0x89,0xF0,0x0B,0xDC,0x89,0xD4,0x2F,0x32,0x72,0x90,0x80,0x13,0xD9,0xA4,0x96,0xBF,0x9A,0xBE,0x67,0xBB,0xED,0xD5,0x81,0xEC,0x43,0xF8,0xF4,0x3D,0x02,0x51,0x5B,0x33,0x44,0x88,0x44,0x16,0x62,0xEF,0x22,0x69,0xEB,0x05,0x12,0xE0,0x7D,0x45,0xBD,0x8B,0xAA,0xF4,0x1B,0x08,0x7C,0x94,0xA1,0xD7,0x80,0x17,0x26,0x60,0x28,0x81,0x7A,0x23,0x42,0x08,0xA8,0x9B,0x10,0x94,0x76,0x75,0x13,0x46,0x58,0x3A,0x71,0x69,0x8F,0x87,0x08,0x11,0x00,0x0E,0x09,0xD1,0x97,0x14,0x1F,0x1C,0x7D,0x5F,0x8A,0x91,0x61,0xA4,0x04,0xC7,0x86,0x11,0x32,0x8E,0x15,0x43,0xCD,0x36,0x8E,0x7B,0x0B,0x89,0xA6,0x27,0x4A,0xCD,0xF7,0x2D,0x24,0x8D,0x95,0x8C,0x13,0x09,0x05,0x88,0x9F,0x50,0x01,0xB6,0xAD,0x64,0x8D,0xA5,0xD4,0x62,0xF6,0xA5,0xB4,0xD2,0x98,0x04,0x00,0xD3,0x91,0x42,0xC6,0x1B,0xCB,0x17,0xB1,0xA2,0x06,0x68,0x2C,0x77,0xDC,0x70,0x16,0x7B,0x02,0x9A,0xC1,0xFC,0xDB,0x7F,0xE7,0x40,0x9E,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const Win81IconFrame kWin81Frames_5952[3] = {{57, 57, 618, kWin81Png_5952_57x57}, {44, 44, 519, kWin81Png_5952_44x44}, {32, 32, 354, kWin81Png_5952_32x32}};
static const uint8_t kWin81Png_5741_61x57[170] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x3D,0x00,0x00,0x00,0x39,0x08,0x06,0x00,0x00,0x00,0x85,0xF3,0x23,0xFF,0x00,0x00,0x00,0x71,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xDA,0xB1,0x0D,0xC0,0x20,0x0C,0x00,0x41,0x46,0x60,0xE4,0x8C,0x98,0x8D,0x0C,0x69,0x52,0x5B,0x69,0x20,0xE6,0x5E,0x42,0xA2,0xA1,0xB8,0x86,0x02,0xD3,0x9A,0x24,0x49,0x92,0xB4,0xAE,0x88,0xE8,0x73,0xDD,0x51,0xA3,0xC7,0xD1,0x33,0xE8,0x2A,0xE0,0x17,0x9E,0x41,0x97,0x0B,0x3A,0x83,0xFE,0xE9,0xBD,0x04,0xFD,0xF9,0xC0,0xDC,0x5E,0xBB,0x2F,0x68,0x68,0x68,0x68,0x68,0x68,0x68,0x68,0x68,0x68,0x68,0x68,0x68,0x68,0x68,0x68,0x68,0x68,0x68,0x68,0x68,0x68,0x8F,0xFD,0xD0,0xA6,0x96,0xE5,0xD1,0x47,0x0E,0xE5,0xCF,0xFB,0x7E,0x21,0x49,0x92,0xA4,0x45,0x0D,0xFC,0xD2,0x7A,0x7E,0x1A,0x4B,0xAB,0x2A,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5741_46x44[139] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x2E,0x00,0x00,0x00,0x2C,0x08,0x06,0x00,0x00,0x00,0x1A,0x71,0x8A,0x3C,0x00,0x00,0x00,0x52,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xD8,0xB1,0x0D,0x00,0x20,0x08,0x00,0x41,0x47,0x75,0x14,0x37,0x47,0x07,0xB0,0x46,0xD1,0xFB,0xC4,0x84,0xF2,0x0A,0x1B,0x68,0x4D,0x92,0x54,0xBE,0x88,0xE8,0x71,0x7F,0x7D,0x07,0x2F,0xD1,0x9B,0xF0,0x0B,0xBF,0xF1,0x27,0xF0,0x35,0x8E,0x93,0x0F,0x1C,0x1C,0x1C,0x1C,0x1C,0x1C,0x1C,0x1C,0x1C,0x1C,0x1C,0x3C,0x0F,0x6E,0xE7,0xCC,0x82,0xBB,0xAB,0x24,0xC1,0x6B,0x9E,0xE0,0x24,0x49,0x65,0x9B,0x02,0x13,0xD1,0x88,0xAA,0xEA,0x67,0x07,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5741_34x32[129] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x22,0x00,0x00,0x00,0x20,0x08,0x06,0x00,0x00,0x00,0x77,0x8F,0xAA,0xC9,0x00,0x00,0x00,0x48,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xD6,0xC1,0x09,0x00,0x20,0x0C,0x04,0xC1,0x94,0x6E,0x29,0xE9,0xF4,0xB4,0x00,0x45,0x11,0x8C,0xF7,0xD8,0x01,0xF1,0xBB,0x90,0xCF,0x45,0x00,0xB8,0x24,0x29,0x55,0x2F,0x67,0x21,0x5F,0x2C,0x43,0x0A,0x2F,0xB0,0x0F,0x19,0x5F,0x7B,0xF9,0x08,0x21,0x84,0x10,0x42,0x08,0x21,0x84,0x10,0xCB,0x19,0xE0,0x30,0x8C,0x3C,0xA6,0x22,0x80,0x43,0x1D,0x3E,0x01,0x70,0x1E,0xF1,0x83,0x4D,0x87,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5741_26x24[119] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x1A,0x00,0x00,0x00,0x18,0x08,0x06,0x00,0x00,0x00,0xE4,0x82,0xED,0xC5,0x00,0x00,0x00,0x3E,0x49,0x44,0x41,0x54,0x78,0xDA,0x63,0x60,0x18,0x05,0x43,0x02,0xFC,0xFF,0xFF,0xFF,0xC2,0x7F,0xDA,0x81,0x0B,0xC8,0x16,0xD1,0x14,0x60,0x58,0x44,0x83,0x90,0xC2,0x6D,0x11,0x90,0x6A,0xA0,0x06,0x1E,0xB5,0x68,0xD4,0xA2,0x51,0x8B,0x86,0x93,0x45,0x74,0x29,0x82,0xE8,0x51,0xA8,0xD2,0xA7,0x9A,0x18,0x05,0x83,0x1A,0x00,0x00,0xA1,0x2C,0xB1,0x25,0xFD,0xF2,0x2B,0x7D,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const Win81IconFrame kWin81Frames_5741[4] = {{61, 57, 170, kWin81Png_5741_61x57}, {46, 44, 139, kWin81Png_5741_46x44}, {34, 32, 129, kWin81Png_5741_34x32}, {26, 24, 119, kWin81Png_5741_26x24}};
static const uint8_t kWin81Png_5745_61x57[322] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x3D,0x00,0x00,0x00,0x39,0x08,0x06,0x00,0x00,0x00,0x85,0xF3,0x23,0xFF,0x00,0x00,0x01,0x09,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xDA,0xC1,0x09,0xC2,0x30,0x14,0xC6,0xF1,0x8E,0x90,0xA3,0xC7,0x8C,0xD0,0x63,0x8F,0x3D,0x3A,0x46,0x46,0xE8,0xD1,0xA3,0x23,0x38,0x42,0x46,0x72,0x84,0x8E,0xD0,0x0D,0xE2,0x2B,0x24,0x12,0x0A,0xD6,0x50,0x0C,0x26,0xE9,0xFF,0x83,0x07,0xA5,0x55,0x78,0x3F,0x9E,0x84,0x92,0xD8,0x75,0x84,0x10,0x42,0x08,0x21,0x84,0xFC,0x2F,0xCE,0x39,0x25,0xF5,0x74,0x6D,0x64,0x75,0xA8,0x14,0x74,0x2B,0xE0,0x37,0x3C,0x05,0xDD,0x5C,0x40,0xA7,0xA0,0x2B,0x5D,0x97,0x40,0x1F,0xFE,0x82,0x5C,0xDE,0x4B,0x2F,0xD0,0xA0,0x41,0x83,0x06,0x0D,0x1A,0x34,0x68,0xD0,0xA0,0x41,0x83,0x06,0x0D,0xFA,0x78,0x4D,0x52,0xD7,0xA8,0xD7,0xD1,0xD7,0x43,0x6A,0x6E,0x0D,0x7D,0x93,0x1A,0xB2,0xED,0x3A,0x14,0x0A,0xBE,0x64,0xDD,0x6A,0x29,0x19,0x2C,0xD7,0x5A,0xCA,0x4A,0x2D,0x51,0xEB,0x8B,0xBF,0xA7,0x5B,0x41,0x0F,0x51,0x5F,0xFD,0x06,0xBB,0xCD,0xFA,0xAC,0xAF,0x1D,0x3D,0x6D,0x26,0x1C,0xC0,0xB3,0x94,0x89,0x16,0x31,0xE3,0xEF,0x05,0xB8,0xAE,0x19,0x1D,0xAF,0xD2,0x36,0x02,0xAB,0x0F,0x47,0x54,0x01,0x6E,0x6B,0x46,0xEB,0xA8,0xA7,0x30,0x65,0xB3,0xE3,0x31,0x61,0xDA,0xAD,0xA0,0x43,0xC6,0x1D,0xCF,0xF8,0xF5,0x25,0xA5,0xA6,0xCD,0xFE,0x94,0x1E,0xFD,0x4F,0xFC,0x5C,0xE8,0xA4,0xCF,0x15,0x7E,0x16,0x67,0xCF,0x86,0xB6,0x39,0x27,0x5D,0xE4,0xA1,0xFC,0x2F,0x07,0x53,0xCD,0xDF,0x2F,0xB2,0xA2,0x6B,0x3C,0x8A,0x05,0x0D,0x1A,0x34,0x68,0xD0,0xA0,0x41,0x83,0x6E,0x02,0xFD,0x02,0x2D,0xA2,0x67,0x72,0xD7,0x5E,0x41,0x39,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5745_46x44[267] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x2E,0x00,0x00,0x00,0x2C,0x08,0x06,0x00,0x00,0x00,0x1A,0x71,0x8A,0x3C,0x00,0x00,0x00,0xD2,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xD8,0xC1,0x09,0x84,0x30,0x10,0x05,0x50,0x8F,0x7B,0xDC,0xA3,0xC7,0x2D,0x25,0x25,0xA4,0x04,0x8F,0x1E,0xB7,0x84,0x94,0x92,0x52,0x2C,0x25,0x25,0xA4,0x83,0x6C,0x84,0x08,0xC3,0x20,0xB2,0xEA,0x61,0x7E,0x76,0xFF,0x87,0x01,0x45,0x21,0xCF,0x38,0x88,0xC9,0x30,0x30,0x0C,0xC3,0x30,0xDD,0xA7,0x94,0x32,0x15,0xFC,0x4C,0x7B,0xF0,0x2E,0xF2,0x9B,0x70,0xC0,0x36,0xFE,0x13,0x78,0x3D,0x0C,0x96,0x45,0x38,0xE1,0x84,0x13,0x4E,0x38,0xE1,0x84,0x9F,0x28,0x2F,0x1C,0x6E,0x3D,0xAF,0x15,0x91,0xE1,0xEF,0x5A,0xE3,0xAD,0x1F,0x19,0x03,0xF4,0x5C,0xEB,0x71,0xFB,0x0F,0xCC,0x00,0x3E,0xAA,0xB1,0xB3,0x60,0x65,0xD9,0xF7,0x48,0x70,0xD9,0xD3,0xF1,0x60,0x2D,0x11,0xD1,0xE0,0x4F,0x31,0xE6,0x36,0xC3,0x5E,0xAD,0x89,0xB7,0x37,0x10,0x50,0xE0,0xB3,0x18,0x33,0x35,0x86,0xDF,0xE9,0x0A,0xDF,0xAE,0x25,0x14,0xB8,0x53,0x8E,0xA4,0xC0,0x2F,0xFD,0x60,0x50,0x4B,0xB7,0x15,0xD8,0x08,0xCB,0xC1,0x3D,0x0B,0x1C,0x5C,0x38,0xAE,0xC1,0x0D,0xE2,0x7A,0x84,0x67,0xF1,0x45,0x39,0xBF,0xC7,0x62,0xB8,0x05,0x17,0xAE,0x4E,0x1E,0xE4,0xFE,0x09,0xE1,0x84,0x13,0x4E,0x38,0xF3,0x75,0x3E,0x4D,0x80,0xBD,0x37,0x48,0xC4,0x0E,0x92,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5745_34x32[211] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x22,0x00,0x00,0x00,0x20,0x08,0x06,0x00,0x00,0x00,0x77,0x8F,0xAA,0xC9,0x00,0x00,0x00,0x9A,0x49,0x44,0x41,0x54,0x78,0xDA,0x63,0x60,0x18,0x05,0xA3,0x60,0x14,0x90,0x09,0xFE,0xFF,0xFF,0xBF,0xE0,0x3F,0xFD,0xC1,0x02,0x6C,0x0E,0x19,0x10,0x80,0xD3,0x21,0x74,0x8C,0x01,0xC2,0x0E,0x01,0x52,0x0D,0xB4,0xC4,0xA3,0x0E,0x19,0x75,0xC8,0xA8,0x43,0x46,0x1D,0x32,0x1C,0x1C,0x52,0x00,0xC4,0x06,0x50,0x3B,0x1C,0x60,0x8E,0xA2,0xB7,0x43,0x32,0x80,0x98,0x83,0xA4,0xB2,0x9F,0x46,0x0E,0x11,0x80,0xE2,0x03,0x48,0x75,0x1E,0x88,0x2D,0x40,0x4F,0x87,0x04,0x40,0xCD,0x05,0x59,0x7C,0x01,0x1A,0x2D,0x0E,0x50,0xF6,0x01,0x7A,0x3A,0xC4,0x00,0xC9,0x0E,0x07,0x24,0x3B,0x1D,0x30,0x12,0x2C,0x3D,0x9A,0x01,0xE8,0xE6,0x43,0xA3,0xEA,0x3F,0xBD,0x1A,0x46,0x1F,0x80,0x58,0x01,0x9B,0x43,0xB0,0x8A,0xD1,0xB0,0xA9,0x98,0x40,0x8C,0x47,0x19,0xE8,0xDD,0x22,0x1B,0x75,0xC8,0xA8,0x43,0x06,0xBD,0x43,0x08,0x01,0x00,0x25,0xB6,0xFC,0x92,0x62,0x63,0xF5,0xD3,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5745_26x24[185] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x1A,0x00,0x00,0x00,0x18,0x08,0x06,0x00,0x00,0x00,0xE4,0x82,0xED,0xC5,0x00,0x00,0x00,0x80,0x49,0x44,0x41,0x54,0x78,0xDA,0x63,0x60,0x18,0x05,0x43,0x02,0xFC,0xFF,0xFF,0xFF,0xC2,0x7F,0xDA,0x81,0x0B,0xC8,0x16,0xD1,0x14,0x60,0x58,0x44,0x83,0x90,0xC2,0x6D,0x11,0x90,0x6A,0xA0,0x06,0x1E,0xB5,0x68,0xD4,0x22,0xBA,0x5A,0x54,0x01,0xC4,0x1E,0x50,0xB3,0x16,0xD0,0xCA,0xA2,0x0C,0x20,0xE6,0x40,0xCB,0x4B,0x02,0xD4,0xB6,0x08,0xE4,0x13,0x0E,0x20,0x76,0x00,0xE2,0x0F,0x50,0x23,0x41,0x74,0x00,0xB5,0x2D,0x82,0x05,0xD7,0x07,0x68,0x90,0x39,0x40,0xE9,0x0F,0x54,0x2F,0x82,0x80,0x46,0x28,0x40,0x8D,0x32,0x80,0xF2,0x1D,0xB0,0xC6,0x11,0x05,0xE0,0x03,0xB2,0x59,0xE8,0xE5,0x1D,0x35,0xAB,0x89,0x05,0x84,0x1C,0x4C,0x93,0xD2,0x7A,0xD4,0x22,0xAA,0x5A,0x04,0x00,0x11,0x25,0x0F,0x21,0x81,0x67,0xC4,0x33,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const Win81IconFrame kWin81Frames_5745[4] = {{61, 57, 322, kWin81Png_5745_61x57}, {46, 44, 267, kWin81Png_5745_46x44}, {34, 32, 211, kWin81Png_5745_34x32}, {26, 24, 185, kWin81Png_5745_26x24}};
static const uint8_t kWin81Png_5789_57x57[182] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x39,0x00,0x00,0x00,0x39,0x08,0x06,0x00,0x00,0x00,0x8C,0x18,0x83,0x85,0x00,0x00,0x00,0x7D,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xD9,0x41,0x0A,0x80,0x20,0x10,0x40,0x51,0x8F,0xE4,0xFD,0x2F,0xD3,0x51,0xA6,0xDA,0xB4,0x1C,0x24,0x88,0x1C,0x7D,0x0F,0x5A,0xE5,0xA2,0x0F,0xA5,0x98,0xAD,0x01,0x00,0x00,0xFC,0x26,0x22,0xFA,0x75,0x1D,0x51,0xDB,0xFD,0xFC,0x3D,0x8B,0xAC,0x1E,0xF8,0x84,0x66,0x91,0xCB,0x10,0x39,0x34,0x70,0xDE,0x39,0x45,0x64,0x1A,0x99,0xBD,0x0E,0xB3,0xDE,0x13,0x29,0x52,0x64,0xF1,0x48,0x4B,0x88,0x25,0xC4,0x37,0x29,0x52,0xA4,0x48,0xB3,0xAB,0x25,0x64,0x78,0x93,0xFA,0xC5,0xC6,0xF7,0xCD,0x38,0x91,0x22,0x45,0x16,0x8F,0xB4,0x84,0x54,0x8F,0xF4,0x73,0xB9,0x70,0xE4,0x16,0x67,0x21,0xEB,0x9F,0x6A,0x01,0x00,0xC0,0xC4,0x4E,0xE0,0x5B,0x50,0x51,0x7A,0x6C,0x48,0x07,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5789_44x44[149] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x2C,0x00,0x00,0x00,0x2C,0x08,0x06,0x00,0x00,0x00,0x1E,0x84,0x5A,0x01,0x00,0x00,0x00,0x5C,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0xD7,0x31,0x0A,0xC0,0x20,0x10,0x45,0x41,0x8F,0xEE,0xCD,0x37,0x6D,0x8A,0x40,0x56,0x42,0xE0,0x2B,0x33,0xA5,0x36,0x2F,0xE2,0x42,0x1C,0x03,0x00,0x48,0x53,0x55,0xB3,0xF2,0xCD,0x7B,0xF0,0x16,0xCE,0x08,0x0E,0xBC,0xAE,0xEF,0xC1,0x4F,0x5F,0x96,0xB0,0x26,0x58,0x70,0x37,0xD8,0xD0,0xB9,0x12,0x82,0x0D,0xDD,0xDA,0x09,0x77,0xF6,0xBE,0xFC,0x1F,0x74,0xF7,0x04,0x0B,0x3E,0x72,0xE8,0xBC,0x38,0x7E,0x0A,0xDE,0xEB,0x11,0x0A,0x00,0xA4,0xB8,0x00,0x78,0x87,0xE3,0xAB,0x8C,0x06,0xCC,0xEF,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const uint8_t kWin81Png_5789_32x32[143] = {0x89,0x50,0x4E,0x47,0x0D,0x0A,0x1A,0x0A,0x00,0x00,0x00,0x0D,0x49,0x48,0x44,0x52,0x00,0x00,0x00,0x20,0x00,0x00,0x00,0x20,0x08,0x06,0x00,0x00,0x00,0x73,0x7A,0x7A,0xF4,0x00,0x00,0x00,0x56,0x49,0x44,0x41,0x54,0x78,0xDA,0xED,0x96,0xB1,0x0A,0x00,0x20,0x08,0x05,0xFB,0xB4,0xFE,0x7F,0xE9,0x93,0x5E,0x0D,0xB5,0x44,0x56,0x4B,0xDA,0x70,0x07,0x81,0x3A,0x1D,0x22,0x5A,0x4A,0x00,0x00,0x0D,0x49,0x45,0xBE,0x94,0x59,0xC0,0x9D,0xA5,0x40,0x8F,0xF3,0x78,0x8F,0xF2,0xA3,0x80,0x3C,0x72,0x04,0x98,0x01,0x04,0x4C,0x01,0x87,0xAD,0x7B,0xDF,0x01,0xAB,0x76,0xBB,0xE9,0x76,0x35,0x04,0xFE,0x9C,0x81,0xC8,0x6B,0x18,0xFB,0x1F,0x00,0x80,0x48,0x2A,0x74,0x37,0xBA,0xD4,0x99,0x74,0xBD,0xA5,0x00,0x00,0x00,0x00,0x49,0x45,0x4E,0x44,0xAE,0x42,0x60,0x82};
static const Win81IconFrame kWin81Frames_5789[3] = {{57, 57, 182, kWin81Png_5789_57x57}, {44, 44, 149, kWin81Png_5789_44x44}, {32, 32, 143, kWin81Png_5789_32x32}};
static const Win81IconGroup kWin81IconGroups[31] = {{5721, 3, kWin81Frames_5721}, {5723, 3, kWin81Frames_5723}, {5725, 3, kWin81Frames_5725}, {5741, 4, kWin81Frames_5741}, {5743, 3, kWin81Frames_5743}, {5745, 4, kWin81Frames_5745}, {5749, 3, kWin81Frames_5749}, {5764, 4, kWin81Frames_5764}, {5766, 4, kWin81Frames_5766}, {5768, 4, kWin81Frames_5768}, {5770, 4, kWin81Frames_5770}, {5789, 3, kWin81Frames_5789}, {5811, 3, kWin81Frames_5811}, {5812, 3, kWin81Frames_5812}, {5813, 3, kWin81Frames_5813}, {5814, 3, kWin81Frames_5814}, {5815, 3, kWin81Frames_5815}, {5816, 3, kWin81Frames_5816}, {5817, 3, kWin81Frames_5817}, {5818, 3, kWin81Frames_5818}, {5819, 3, kWin81Frames_5819}, {5820, 3, kWin81Frames_5820}, {5821, 3, kWin81Frames_5821}, {5822, 3, kWin81Frames_5822}, {5823, 3, kWin81Frames_5823}, {5824, 3, kWin81Frames_5824}, {5825, 3, kWin81Frames_5825}, {5826, 3, kWin81Frames_5826}, {5827, 3, kWin81Frames_5827}, {5828, 3, kWin81Frames_5828}, {5952, 3, kWin81Frames_5952}};

using FnAnimatedTouchButtonRegister = HRESULT(*)();
FnAnimatedTouchButtonRegister g_pAnimatedTouchButtonRegister = nullptr;
using FnAnimatedTouchButtonSetThemedIcon = HRESULT(*)(void* pBtn);
FnAnimatedTouchButtonSetThemedIcon g_pAnimatedTouchButtonSetThemedIcon = nullptr;
DWORD g_animTouchBtnIconOffset = 0;
void* g_addrAnimTouchBtnClickDone = nullptr;
DuiUid g_uidAnimTouchBtnClickDone{nullptr};
using FnDeviceHierarchyShowError = HRESULT(*)(void* pDeviceHierarchy, uintptr_t rdxArg, const wchar_t* r8Arg);
FnDeviceHierarchyShowError g_pDeviceHierarchyShowError = nullptr;
bool g_devShowErrorTwoParams = false;
thread_local const wchar_t* t_overrideDevicesChainedTitle = nullptr;
using FnSettingsButtonCreate = HRESULT(*)(const wchar_t*, const wchar_t*, void*, void*, void*, unsigned long*, void**);
FnSettingsButtonCreate g_pSettingsButtonCreate = nullptr;

bool SetWin81IconGroupOnElement(void* el, uint16_t groupId, UINT dpi) {
    if (!el || !g_dui.ValueCreateGraphicIcon || !g_dui.ElemContentProp || !g_dui.ElemSetValue) return false;
    const Win81IconGroup* grp = nullptr;
    for (const auto& g : kWin81IconGroups) {
        if (g.resId == groupId) {
            grp = &g;
            break;
        }
    }
    if (!grp || grp->count == 0 || !grp->frames) return false;

    int targetH = (dpi >= 156) ? 57 : ((dpi >= 116) ? 44 : 32);
    const Win81IconFrame* best = &grp->frames[0];
    int bestDiff = std::abs(static_cast<int>(best->h) - targetH);
    for (uint16_t i = 1; i < grp->count; ++i) {
        int diff = std::abs(static_cast<int>(grp->frames[i].h) - targetH);
        if (diff < bestDiff) {
            best = &grp->frames[i];
            bestDiff = diff;
        }
    }

    int outW = best->w;
    int outH = best->h;
    if (dpi > 192) {
        outW = MulDiv(best->w, static_cast<int>(dpi), 173);
        outH = MulDiv(best->h, static_cast<int>(dpi), 173);
    }

    HICON hIcon = CreateIconFromResourceEx(
        const_cast<PBYTE>(best->png), best->cb, TRUE, 0x00030000,
        outW, outH, LR_DEFAULTCOLOR);
    if (!hIcon) return false;

    void* pv = g_dui.ValueCreateGraphicIcon(hIcon, false, false, false);
    if (!pv) {
        DestroyIcon(hIcon);
        return false;
    }
    HRESULT hr = g_dui.ElemSetValue(el, g_dui.ElemContentProp(), 1, pv);
    if (g_dui.ValueRelease) g_dui.ValueRelease(pv);
    return SUCCEEDED(hr);
}

class DesktopAppSettingsListener : public IDuiElementListener {
public:
    DesktopAppSettingsListener() {
        g_activeDuiListeners.fetch_add(1, std::memory_order_acq_rel);
    }
    ~DesktopAppSettingsListener() override {
        g_activeDuiListeners.fetch_sub(1, std::memory_order_acq_rel);
    }
    IUnknown* popupWindow = nullptr;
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
            DismissPopupWindow(popupWindow);
            LaunchShellTarget(L"control.exe");
            ev->fHandled = true;
        } else if (matchBtn(btnPersonalization, L"ctAppPersonalization")) {
            DismissPopupWindow(popupWindow);
            LaunchShellTarget(L"control.exe", L"/name Microsoft.Personalization");
            ev->fHandled = true;
        } else if (matchBtn(btnPcInfo, L"ctAppPcInfo")) {
            DismissPopupWindow(popupWindow);
            LaunchShellTarget(L"control.exe", L"/name Microsoft.System");
            ev->fHandled = true;
        } else if (matchBtn(btnHelp, L"ctAppHelp")) {
            DismissPopupWindow(popupWindow);
            LaunchNativeDesktopHelp();
            ev->fHandled = true;
        }
    }
};

// ---------------------------------------------------------------------------
// Windows 8.1 Start / Apps Settings Charm Context & Cross-STA Launcher Marshaler
// ---------------------------------------------------------------------------
// ExplorerPatcher's Windows 8.1 Start Screen (ep_taskbar.ge.dll) registers its
// CImmersiveLauncherWrapper under CLSID_ImmersiveShell -> SID_ImmersiveLauncher
// implementing Windows 8.1's IImmersiveLauncher ({93f91f5a-...}):
//   slot 10: IsVisible(BOOL*)
//   slot 11: IsVisibleInStartView(BOOL*)   (TRUE = Start, FALSE = Apps)
//   slot 13: ShowSettingsUI(IUnknown*)     (Tiles flyout, chained Back <-)
//   slot 15: ShowPersonalizeUI(IUnknown*)  (Personalize flyout, chained Back <-)
//   slot 19: GetMonitor(IUnknown**)
// Windows 11 removed HKCR\Interface\{93f91f5a-...}, so cross-STA calls from
// CSettingsFlow / SettingsUI to CImmersiveLauncher fail with REGDB_E_IIDNOTREG
// unless an in-process IPSFactoryBuffer is registered via CoRegisterClassObject
// (REGCLS_AGILE) + CoRegisterPSClsid (zero registry writes).
enum class SettingsAppContext : int {
    UwpApp = 0,
    Desktop = 1,
    StartScreen = 2,
    AppsView = 3,
};

struct IImmersiveLauncher81_ : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE ReservedSlot3() = 0;
    virtual HRESULT STDMETHODCALLTYPE ReservedSlot4() = 0;
    virtual HRESULT STDMETHODCALLTYPE ReservedSlot5() = 0;
    virtual HRESULT STDMETHODCALLTYPE ReservedSlot6() = 0;
    virtual HRESULT STDMETHODCALLTYPE ReservedSlot7() = 0;
    virtual HRESULT STDMETHODCALLTYPE ReservedSlot8() = 0;
    virtual HRESULT STDMETHODCALLTYPE ReservedSlot9() = 0;
    virtual HRESULT STDMETHODCALLTYPE IsVisible(BOOL* pbVisible) = 0;            // slot 10 (+0x50)
    virtual HRESULT STDMETHODCALLTYPE IsVisibleInStartView(BOOL* pbInStart) = 0; // slot 11 (+0x58)
    virtual HRESULT STDMETHODCALLTYPE ReservedSlot12() = 0;
    virtual HRESULT STDMETHODCALLTYPE ShowSettingsUI(IUnknown* pPrevPopup) = 0;  // slot 13 (+0x68)
    virtual HRESULT STDMETHODCALLTYPE ReservedSlot14() = 0;
    virtual HRESULT STDMETHODCALLTYPE ShowPersonalizeUI(IUnknown* pPrevPopup) = 0; // slot 15 (+0x78)
    virtual HRESULT STDMETHODCALLTYPE ReservedSlot16() = 0;
    virtual HRESULT STDMETHODCALLTYPE ReservedSlot17() = 0;
    virtual HRESULT STDMETHODCALLTYPE ReservedSlot18() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetMonitor(IUnknown** ppMonitor) = 0;      // slot 19 (+0x98)
};

std::atomic<LONG> g_activeLauncherPsObjects{0};
SRWLOCK g_launcherPsLock = SRWLOCK_INIT;
std::atomic<bool> g_launcherPsReady{false};
std::atomic<DWORD> g_launcherPsRegCookie{0};
void* g_launcherPsMtaCookie = nullptr;
std::atomic<HMODULE> g_launcherModuleHint{nullptr};

// Pure stateless in-process COM Proxy/Stub for kIidImmersiveLauncher81.
// Never accesses mod settings or logging so if COM's CRIFTable/stub manager
// retains a reference at unload (module pinned), it remains valid forever.
class Launcher81RpcProxy final : public IRpcProxyBuffer {
    struct Face final : public IImmersiveLauncher81_ {
        Launcher81RpcProxy* owner = nullptr;
        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
            return owner->m_outer ? owner->m_outer->QueryInterface(riid, ppv)
                                  : owner->QueryInterface(riid, ppv);
        }
        ULONG STDMETHODCALLTYPE AddRef() override {
            return owner->m_outer ? owner->m_outer->AddRef() : owner->AddRef();
        }
        ULONG STDMETHODCALLTYPE Release() override {
            return owner->m_outer ? owner->m_outer->Release() : owner->Release();
        }
        HRESULT STDMETHODCALLTYPE ReservedSlot3() override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE ReservedSlot4() override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE ReservedSlot5() override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE ReservedSlot6() override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE ReservedSlot7() override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE ReservedSlot8() override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE ReservedSlot9() override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE IsVisible(BOOL* pbVisible) override {
            return owner->InvokeBoolOut(10, pbVisible);
        }
        HRESULT STDMETHODCALLTYPE IsVisibleInStartView(BOOL* pbInStart) override {
            return owner->InvokeBoolOut(11, pbInStart);
        }
        HRESULT STDMETHODCALLTYPE ReservedSlot12() override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE ShowSettingsUI(IUnknown* pPrevPopup) override {
            return owner->InvokeUnkIn(13, pPrevPopup);
        }
        HRESULT STDMETHODCALLTYPE ReservedSlot14() override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE ShowPersonalizeUI(IUnknown* pPrevPopup) override {
            return owner->InvokeUnkIn(15, pPrevPopup);
        }
        HRESULT STDMETHODCALLTYPE ReservedSlot16() override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE ReservedSlot17() override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE ReservedSlot18() override { return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE GetMonitor(IUnknown** ppMonitor) override {
            return owner->InvokeUnkOut(19, ppMonitor);
        }
    };

    std::atomic<LONG> m_ref{1};
    IUnknown* m_outer = nullptr;
    IRpcChannelBuffer* m_channel = nullptr;
    Face m_face;

    HRESULT InvokeBoolOut(ULONG procNum, BOOL* pbOut) {
        if (!pbOut) return E_POINTER;
        *pbOut = FALSE;
        if (!m_channel) return RPC_E_DISCONNECTED;
        RPCOLEMESSAGE msg{};
        msg.iMethod = procNum;
        msg.cbBuffer = 0;
        ULONG status = 0;
        HRESULT hr = m_channel->GetBuffer(&msg, kIidImmersiveLauncher81);
        if (FAILED(hr)) return hr;
        hr = m_channel->SendReceive(&msg, &status);
        if (SUCCEEDED(hr)) {
            if (msg.cbBuffer >= sizeof(HRESULT) + sizeof(BOOL) && msg.Buffer) {
                const auto* p = reinterpret_cast<const BYTE*>(msg.Buffer);
                HRESULT retHr = E_FAIL;
                BOOL val = FALSE;
                memcpy(&retHr, p, sizeof(HRESULT));
                memcpy(&val, p + sizeof(HRESULT), sizeof(BOOL));
                *pbOut = val;
                hr = retHr;
            } else {
                hr = RPC_E_INVALID_DATA;
            }
        }
        m_channel->FreeBuffer(&msg);
        return hr;
    }

    HRESULT InvokeUnkIn(ULONG procNum, IUnknown* pArg) {
        if (!m_channel) return RPC_E_DISCONNECTED;
        IStream* pStm = nullptr;
        HGLOBAL hMem = nullptr;
        IID marshalIid = IID_IUnknown;
        ULONG cbMarshaled = 0;
        if (pArg) {
            HRESULT hr = CreateStreamOnHGlobal(nullptr, TRUE, &pStm);
            if (FAILED(hr) || !pStm) return FAILED(hr) ? hr : E_OUTOFMEMORY;
            hr = CoMarshalInterface(pStm, kIidPopupBase, pArg, MSHCTX_INPROC, nullptr, MSHLFLAGS_NORMAL);
            if (SUCCEEDED(hr)) {
                marshalIid = kIidPopupBase;
            } else {
                LARGE_INTEGER zero{};
                ULARGE_INTEGER zeroSz{};
                pStm->Seek(zero, STREAM_SEEK_SET, nullptr);
                pStm->SetSize(zeroSz);
                hr = CoMarshalInterface(pStm, IID_IUnknown, pArg, MSHCTX_INPROC, nullptr, MSHLFLAGS_NORMAL);
                if (FAILED(hr)) {
                    pStm->Release();
                    return hr;
                }
                marshalIid = IID_IUnknown;
            }
            STATSTG st{};
            if (SUCCEEDED(pStm->Stat(&st, STATFLAG_NONAME))) {
                cbMarshaled = static_cast<ULONG>(st.cbSize.LowPart);
            }
            GetHGlobalFromStream(pStm, &hMem);
        }
        RPCOLEMESSAGE msg{};
        msg.iMethod = procNum;
        msg.cbBuffer = static_cast<ULONG>(sizeof(IID) + sizeof(ULONG) + cbMarshaled);
        ULONG status = 0;
        HRESULT hr = m_channel->GetBuffer(&msg, kIidImmersiveLauncher81);
        if (FAILED(hr)) {
            if (pStm) {
                LARGE_INTEGER zero{};
                pStm->Seek(zero, STREAM_SEEK_SET, nullptr);
                CoReleaseMarshalData(pStm);
                pStm->Release();
            }
            return hr;
        }
        auto* dst = reinterpret_cast<BYTE*>(msg.Buffer);
        memcpy(dst, &marshalIid, sizeof(IID));
        memcpy(dst + sizeof(IID), &cbMarshaled, sizeof(ULONG));
        if (cbMarshaled > 0 && hMem) {
            if (void* src = GlobalLock(hMem)) {
                memcpy(dst + sizeof(IID) + sizeof(ULONG), src, cbMarshaled);
                GlobalUnlock(hMem);
            }
        }
        if (pStm) {
            pStm->Release();
            pStm = nullptr;
        }
        hr = m_channel->SendReceive(&msg, &status);
        if (SUCCEEDED(hr)) {
            if (msg.cbBuffer >= sizeof(HRESULT) && msg.Buffer) {
                HRESULT retHr = E_FAIL;
                memcpy(&retHr, msg.Buffer, sizeof(HRESULT));
                hr = retHr;
            } else {
                hr = RPC_E_INVALID_DATA;
            }
        }
        m_channel->FreeBuffer(&msg);
        return hr;
    }

    HRESULT InvokeUnkOut(ULONG procNum, IUnknown** ppOut) {
        if (!ppOut) return E_POINTER;
        *ppOut = nullptr;
        if (!m_channel) return RPC_E_DISCONNECTED;
        RPCOLEMESSAGE msg{};
        msg.iMethod = procNum;
        msg.cbBuffer = 0;
        ULONG status = 0;
        HRESULT hr = m_channel->GetBuffer(&msg, kIidImmersiveLauncher81);
        if (FAILED(hr)) return hr;
        hr = m_channel->SendReceive(&msg, &status);
        if (SUCCEEDED(hr)) {
            constexpr ULONG kHeader = static_cast<ULONG>(sizeof(HRESULT) + sizeof(IID) + sizeof(ULONG));
            if (msg.cbBuffer >= kHeader && msg.Buffer) {
                const auto* p = reinterpret_cast<const BYTE*>(msg.Buffer);
                HRESULT retHr = E_FAIL;
                IID marshalIid = IID_IUnknown;
                ULONG cb = 0;
                memcpy(&retHr, p, sizeof(HRESULT));
                memcpy(&marshalIid, p + sizeof(HRESULT), sizeof(IID));
                memcpy(&cb, p + sizeof(HRESULT) + sizeof(IID), sizeof(ULONG));
                hr = retHr;
                if (SUCCEEDED(retHr) && cb > 0 && msg.cbBuffer >= kHeader + cb) {
                    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, cb);
                    if (hMem) {
                        if (void* dst = GlobalLock(hMem)) {
                            memcpy(dst, p + kHeader, cb);
                            GlobalUnlock(hMem);
                        }
                        IStream* pStm = nullptr;
                        if (SUCCEEDED(CreateStreamOnHGlobal(hMem, TRUE, &pStm)) && pStm) {
                            hr = CoUnmarshalInterface(pStm, marshalIid, reinterpret_cast<void**>(ppOut));
                            pStm->Release();
                        } else {
                            GlobalFree(hMem);
                            hr = E_OUTOFMEMORY;
                        }
                    } else {
                        hr = E_OUTOFMEMORY;
                    }
                }
            } else {
                hr = RPC_E_INVALID_DATA;
            }
        }
        m_channel->FreeBuffer(&msg);
        return hr;
    }

public:
    explicit Launcher81RpcProxy(IUnknown* outer) : m_outer(outer) {
        m_face.owner = this;
        g_activeLauncherPsObjects.fetch_add(1, std::memory_order_acq_rel);
    }
    ~Launcher81RpcProxy() {
        if (m_channel) {
            m_channel->Release();
            m_channel = nullptr;
        }
        g_activeLauncherPsObjects.fetch_sub(1, std::memory_order_acq_rel);
    }
    IImmersiveLauncher81_* GetFace() { return &m_face; }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        *ppv = nullptr;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_IRpcProxyBuffer)) {
            *ppv = static_cast<IRpcProxyBuffer*>(this);
            AddRef();
            return S_OK;
        }
        if (IsEqualIID(riid, kIidImmersiveLauncher81)) {
            *ppv = &m_face;
            m_face.AddRef();
            return S_OK;
        }
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override {
        return static_cast<ULONG>(m_ref.fetch_add(1, std::memory_order_acq_rel) + 1);
    }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG r = static_cast<ULONG>(m_ref.fetch_sub(1, std::memory_order_acq_rel) - 1);
        if (r == 0) delete this;
        return r;
    }
    HRESULT STDMETHODCALLTYPE Connect(IRpcChannelBuffer* pChan) override {
        if (m_channel) m_channel->Release();
        m_channel = pChan;
        if (m_channel) m_channel->AddRef();
        return S_OK;
    }
    void STDMETHODCALLTYPE Disconnect() override {
        if (m_channel) {
            m_channel->Release();
            m_channel = nullptr;
        }
    }
};

class Launcher81RpcStub final : public IRpcStubBuffer {
    std::atomic<LONG> m_ref{1};
    IImmersiveLauncher81_* m_server = nullptr;

public:
    Launcher81RpcStub() {
        g_activeLauncherPsObjects.fetch_add(1, std::memory_order_acq_rel);
    }
    ~Launcher81RpcStub() {
        if (m_server) {
            m_server->Release();
            m_server = nullptr;
        }
        g_activeLauncherPsObjects.fetch_sub(1, std::memory_order_acq_rel);
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        *ppv = nullptr;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_IRpcStubBuffer)) {
            *ppv = static_cast<IRpcStubBuffer*>(this);
            AddRef();
            return S_OK;
        }
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override {
        return static_cast<ULONG>(m_ref.fetch_add(1, std::memory_order_acq_rel) + 1);
    }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG r = static_cast<ULONG>(m_ref.fetch_sub(1, std::memory_order_acq_rel) - 1);
        if (r == 0) delete this;
        return r;
    }
    HRESULT STDMETHODCALLTYPE Connect(IUnknown* pUnkServer) override {
        if (!pUnkServer) return E_INVALIDARG;
        IImmersiveLauncher81_* pSrv = nullptr;
        HRESULT hr = pUnkServer->QueryInterface(
            kIidImmersiveLauncher81, reinterpret_cast<void**>(&pSrv));
        if (FAILED(hr) || !pSrv) return FAILED(hr) ? hr : E_NOINTERFACE;
        if (m_server) m_server->Release();
        m_server = pSrv;
        return S_OK;
    }
    void STDMETHODCALLTYPE Disconnect() override {
        if (m_server) {
            m_server->Release();
            m_server = nullptr;
        }
    }
    HRESULT STDMETHODCALLTYPE Invoke(RPCOLEMESSAGE* pMsg, IRpcChannelBuffer* pChan) override {
        if (!pMsg || !pChan || !m_server) return E_UNEXPECTED;
        if (pMsg->iMethod == 10 || pMsg->iMethod == 11) {
            BOOL val = FALSE;
            HRESULT retHr = (pMsg->iMethod == 10)
                ? m_server->IsVisible(&val)
                : m_server->IsVisibleInStartView(&val);
            pMsg->cbBuffer = static_cast<ULONG>(sizeof(HRESULT) + sizeof(BOOL));
            HRESULT hr = pChan->GetBuffer(pMsg, kIidImmersiveLauncher81);
            if (FAILED(hr)) return hr;
            auto* dst = reinterpret_cast<BYTE*>(pMsg->Buffer);
            memcpy(dst, &retHr, sizeof(HRESULT));
            memcpy(dst + sizeof(HRESULT), &val, sizeof(BOOL));
            return S_OK;
        }
        if (pMsg->iMethod == 13 || pMsg->iMethod == 15) {
            IUnknown* pArg = nullptr;
            constexpr ULONG kHeader = static_cast<ULONG>(sizeof(IID) + sizeof(ULONG));
            if (pMsg->cbBuffer >= kHeader && pMsg->Buffer) {
                const auto* src = reinterpret_cast<const BYTE*>(pMsg->Buffer);
                IID marshalIid = IID_IUnknown;
                ULONG cb = 0;
                memcpy(&marshalIid, src, sizeof(IID));
                memcpy(&cb, src + sizeof(IID), sizeof(ULONG));
                if (cb > 0 && pMsg->cbBuffer >= kHeader + cb) {
                    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, cb);
                    if (hMem) {
                        if (void* dst = GlobalLock(hMem)) {
                            memcpy(dst, src + kHeader, cb);
                            GlobalUnlock(hMem);
                        }
                        IStream* pStm = nullptr;
                        if (SUCCEEDED(CreateStreamOnHGlobal(hMem, TRUE, &pStm)) && pStm) {
                            CoUnmarshalInterface(pStm, marshalIid, reinterpret_cast<void**>(&pArg));
                            pStm->Release();
                        } else {
                            GlobalFree(hMem);
                        }
                    }
                }
            }
            HRESULT retHr = (pMsg->iMethod == 13)
                ? m_server->ShowSettingsUI(pArg)
                : m_server->ShowPersonalizeUI(pArg);
            if (pArg) pArg->Release();
            pMsg->cbBuffer = sizeof(HRESULT);
            HRESULT hr = pChan->GetBuffer(pMsg, kIidImmersiveLauncher81);
            if (FAILED(hr)) return hr;
            memcpy(pMsg->Buffer, &retHr, sizeof(HRESULT));
            return S_OK;
        }
        if (pMsg->iMethod == 19) {
            IUnknown* pMon = nullptr;
            HRESULT retHr = m_server->GetMonitor(&pMon);
            IStream* pStm = nullptr;
            HGLOBAL hMem = nullptr;
            IID marshalIid = IID_IUnknown;
            ULONG cb = 0;
            if (SUCCEEDED(retHr) && pMon) {
                if (SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &pStm)) && pStm) {
                    HRESULT mhr = CoMarshalInterface(
                        pStm, kIidImmersiveMonitor, pMon, MSHCTX_INPROC, nullptr, MSHLFLAGS_NORMAL);
                    if (SUCCEEDED(mhr)) {
                        marshalIid = kIidImmersiveMonitor;
                    } else {
                        LARGE_INTEGER zero{};
                        ULARGE_INTEGER zeroSz{};
                        pStm->Seek(zero, STREAM_SEEK_SET, nullptr);
                        pStm->SetSize(zeroSz);
                        mhr = CoMarshalInterface(
                            pStm, IID_IUnknown, pMon, MSHCTX_INPROC, nullptr, MSHLFLAGS_NORMAL);
                        marshalIid = IID_IUnknown;
                    }
                    if (SUCCEEDED(mhr)) {
                        STATSTG st{};
                        if (SUCCEEDED(pStm->Stat(&st, STATFLAG_NONAME))) {
                            cb = static_cast<ULONG>(st.cbSize.LowPart);
                        }
                        GetHGlobalFromStream(pStm, &hMem);
                    }
                }
                pMon->Release();
            }
            constexpr ULONG kHeader = static_cast<ULONG>(sizeof(HRESULT) + sizeof(IID) + sizeof(ULONG));
            pMsg->cbBuffer = kHeader + cb;
            HRESULT hr = pChan->GetBuffer(pMsg, kIidImmersiveLauncher81);
            if (FAILED(hr)) {
                if (pStm) {
                    LARGE_INTEGER zero{};
                    pStm->Seek(zero, STREAM_SEEK_SET, nullptr);
                    CoReleaseMarshalData(pStm);
                    pStm->Release();
                }
                return hr;
            }
            auto* dst = reinterpret_cast<BYTE*>(pMsg->Buffer);
            memcpy(dst, &retHr, sizeof(HRESULT));
            memcpy(dst + sizeof(HRESULT), &marshalIid, sizeof(IID));
            memcpy(dst + sizeof(HRESULT) + sizeof(IID), &cb, sizeof(ULONG));
            if (cb > 0 && hMem) {
                if (void* src = GlobalLock(hMem)) {
                    memcpy(dst + kHeader, src, cb);
                    GlobalUnlock(hMem);
                }
            }
            if (pStm) pStm->Release();
            return S_OK;
        }
        return E_NOTIMPL;
    }
    IRpcStubBuffer* STDMETHODCALLTYPE IsIIDSupported(REFIID riid) override {
        if (IsEqualIID(riid, kIidImmersiveLauncher81)) {
            AddRef();
            return this;
        }
        return nullptr;
    }
    ULONG STDMETHODCALLTYPE CountRefs() override { return m_server ? 1 : 0; }
    HRESULT STDMETHODCALLTYPE DebugServerQueryInterface(void** ppv) override {
        if (!ppv) return E_POINTER;
        *ppv = m_server;
        return m_server ? S_OK : E_UNEXPECTED;
    }
    void STDMETHODCALLTYPE DebugServerRelease(void*) override {}
};

class Launcher81PSFactory final : public IPSFactoryBuffer {
    std::atomic<LONG> m_ref{1};
    IUnknown* m_ftm = nullptr;

public:
    Launcher81PSFactory() {
        g_activeLauncherPsObjects.fetch_add(1, std::memory_order_acq_rel);
        CoCreateFreeThreadedMarshaler(static_cast<IPSFactoryBuffer*>(this), &m_ftm);
    }
    ~Launcher81PSFactory() {
        if (m_ftm) {
            m_ftm->Release();
            m_ftm = nullptr;
        }
        g_activeLauncherPsObjects.fetch_sub(1, std::memory_order_acq_rel);
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        *ppv = nullptr;
        if (IsEqualIID(riid, IID_IUnknown) ||
            IsEqualIID(riid, IID_IPSFactoryBuffer) ||
            IsEqualIID(riid, kIidLauncherAgileObject)) {
            *ppv = static_cast<IPSFactoryBuffer*>(this);
            AddRef();
            return S_OK;
        }
        if (IsEqualIID(riid, IID_IMarshal) && m_ftm) {
            return m_ftm->QueryInterface(riid, ppv);
        }
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override {
        return static_cast<ULONG>(m_ref.fetch_add(1, std::memory_order_acq_rel) + 1);
    }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG r = static_cast<ULONG>(m_ref.fetch_sub(1, std::memory_order_acq_rel) - 1);
        if (r == 0) delete this;
        return r;
    }
    HRESULT STDMETHODCALLTYPE CreateProxy(
        IUnknown* pUnkOuter, REFIID riid, IRpcProxyBuffer** ppProxy, void** ppv) override {
        if (!ppProxy || !ppv) return E_POINTER;
        *ppProxy = nullptr;
        *ppv = nullptr;
        if (!IsEqualIID(riid, kIidImmersiveLauncher81)) return E_NOINTERFACE;
        auto* p = new Launcher81RpcProxy(pUnkOuter);
        *ppProxy = p;
        *ppv = p->GetFace();
        p->GetFace()->AddRef();
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE CreateStub(
        REFIID riid, IUnknown* pUnkServer, IRpcStubBuffer** ppStub) override {
        if (!ppStub) return E_POINTER;
        *ppStub = nullptr;
        if (!IsEqualIID(riid, kIidImmersiveLauncher81)) return E_NOINTERFACE;
        auto* s = new Launcher81RpcStub();
        if (pUnkServer) {
            HRESULT hr = s->Connect(pUnkServer);
            if (FAILED(hr)) {
                s->Release();
                return hr;
            }
        }
        *ppStub = s;
        return S_OK;
    }
};

struct LauncherPsRegResult {
    DWORD cookie = 0;
    HRESULT hrReg = E_FAIL;
    HRESULT hrPs = E_FAIL;
};

DWORD WINAPI Launcher81RegisterPsMtaThread(LPVOID param) {
    auto* res = reinterpret_cast<LauncherPsRegResult*>(param);
    HRESULT hrInit = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (SUCCEEDED(hrInit) || hrInit == RPC_E_CHANGED_MODE) {
        auto* fac = new Launcher81PSFactory();
        constexpr DWORD kRegClsAgile = 0x10;
        res->hrReg = CoRegisterClassObject(
            kClsidLauncher81PS, fac, CLSCTX_INPROC_SERVER,
            REGCLS_MULTIPLEUSE | kRegClsAgile, &res->cookie);
        fac->Release();
        if (SUCCEEDED(res->hrReg)) {
            res->hrPs = CoRegisterPSClsid(kIidImmersiveLauncher81, kClsidLauncher81PS);
            if (FAILED(res->hrPs) && res->cookie != 0) {
                CoRevokeClassObject(res->cookie);
                res->cookie = 0;
            }
        }
        if (SUCCEEDED(hrInit)) CoUninitialize();
    }
    return 0;
}

DWORD WINAPI Launcher81RevokePsMtaThread(LPVOID param) {
    DWORD cookie = static_cast<DWORD>(reinterpret_cast<uintptr_t>(param));
    HRESULT hrInit = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (SUCCEEDED(hrInit) || hrInit == RPC_E_CHANGED_MODE) {
        CoRevokeClassObject(cookie);
        if (SUCCEEDED(hrInit)) CoUninitialize();
    }
    return 0;
}

bool IsCurrentThreadComMta() {
    HMODULE hCombase = GetModuleHandleW(L"combase.dll");
    if (!hCombase) return false;
    using FnCoGetApt = HRESULT(WINAPI*)(int*, int*);
    auto pFn = reinterpret_cast<FnCoGetApt>(GetProcAddress(hCombase, "CoGetApartmentType"));
    if (!pFn) return false;
    int aptType = -1;
    int aptQual = 0;
    return SUCCEEDED(pFn(&aptType, &aptQual)) && aptType == 1 /* APTTYPE_MTA */;
}

bool EnsureLauncher81ProxyStubRegistered() {
    if (g_launcherPsReady.load(std::memory_order_acquire)) return true;

    // Fast probe: if Windows 8.1's native ProxyStub or a pinned previous instance is already
    // live and activatable, reuse it directly.
    CLSID existingPs{};
    if (SUCCEEDED(CoGetPSClsid(kIidImmersiveLauncher81, &existingPs)) &&
        !IsEqualCLSID(existingPs, GUID_NULL)) {
        IPSFactoryBuffer* pProbe = nullptr;
        if (SUCCEEDED(CoGetClassObject(
                existingPs, CLSCTX_INPROC_SERVER, nullptr,
                IID_IPSFactoryBuffer, reinterpret_cast<void**>(&pProbe))) && pProbe) {
            pProbe->Release();
            g_launcherPsReady.store(true, std::memory_order_release);
            return true;
        }
    }

    AcquireSRWLockExclusive(&g_launcherPsLock);
    if (g_launcherPsReady.load(std::memory_order_acquire)) {
        ReleaseSRWLockExclusive(&g_launcherPsLock);
        return true;
    }

    HMODULE hCombase = GetModuleHandleW(L"combase.dll");
    if (!hCombase) hCombase = LoadLibraryExW(L"combase.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (hCombase && !g_launcherPsMtaCookie) {
        using FnCoIncMta = HRESULT(WINAPI*)(void**);
        auto pIncMta = reinterpret_cast<FnCoIncMta>(GetProcAddress(hCombase, "CoIncrementMTAUsage"));
        if (pIncMta) {
            pIncMta(&g_launcherPsMtaCookie);
        }
    }

    LauncherPsRegResult res{};
    if (IsCurrentThreadComMta()) {
        Launcher81RegisterPsMtaThread(&res);
    } else {
        HANDLE hThread = CreateThread(nullptr, 0, Launcher81RegisterPsMtaThread, &res, 0, nullptr);
        if (hThread) {
            WaitForSingleObject(hThread, 3000);
            CloseHandle(hThread);
        }
    }

    bool ok = SUCCEEDED(res.hrReg) && SUCCEEDED(res.hrPs) && res.cookie != 0;
    if (ok) {
        g_launcherPsRegCookie.store(res.cookie, std::memory_order_release);
        g_launcherPsReady.store(true, std::memory_order_release);
        ModLog(L"Registered in-process agile ProxyStub for Win8.1 IImmersiveLauncher (cookie=%lu)",
               static_cast<unsigned long>(res.cookie));
    } else {
        ModLog(L"EnsureLauncher81ProxyStubRegistered failed (reg=0x%08X, ps=0x%08X)",
               static_cast<unsigned>(res.hrReg), static_cast<unsigned>(res.hrPs));
    }
    ReleaseSRWLockExclusive(&g_launcherPsLock);
    return ok;
}

void RevokeLauncher81ProxyStub() {
    DWORD cookie = g_launcherPsRegCookie.exchange(0, std::memory_order_acq_rel);
    if (cookie != 0) {
        if (IsCurrentThreadComMta()) {
            CoRevokeClassObject(cookie);
        } else {
            HANDLE hThread = CreateThread(
                nullptr, 0, Launcher81RevokePsMtaThread,
                reinterpret_cast<LPVOID>(static_cast<uintptr_t>(cookie)), 0, nullptr);
            if (hThread) {
                g_explorerDrain.WaitWorkerOrPin(
                    hThread, 2000, L"Launcher81RevokePsMtaThread",
                    reinterpret_cast<const void*>(&RevokeLauncher81ProxyStub));
                CloseHandle(hThread);
            }
        }
    }
    g_launcherPsReady.store(false, std::memory_order_release);

    if (g_activeLauncherPsObjects.load(std::memory_order_acquire) == 0 && g_launcherPsMtaCookie) {
        HMODULE hCombase = GetModuleHandleW(L"combase.dll");
        if (hCombase) {
            using FnCoDecMta = HRESULT(WINAPI*)(void*);
            auto pDecMta = reinterpret_cast<FnCoDecMta>(GetProcAddress(hCombase, "CoDecrementMTAUsage"));
            if (pDecMta) {
                pDecMta(g_launcherPsMtaCookie);
                g_launcherPsMtaCookie = nullptr;
            }
        }
    }
}

std::wstring LoadStartSettingsResStr(UINT resId, const wchar_t* fallback) {
    auto tryMod = [resId](HMODULE hMod) -> std::wstring {
        if (!hMod) return {};
        wchar_t buf[256]{};
        int len = LoadStringW(hMod, resId, buf, 256);
        if (len > 0) return std::wstring(buf, len);
        return {};
    };
    if (HMODULE hHint = g_launcherModuleHint.load(std::memory_order_acquire)) {
        std::wstring s = tryMod(hHint);
        if (!s.empty()) return s;
    }
    static const wchar_t* const kEpMods[] = {
        L"ep_taskbar.ge.dll", L"ep_taskbar.5.dll", L"ep_taskbar.4.dll",
        L"ep_taskbar.3.dll", L"ep_taskbar.2.dll", L"ep_taskbar.1.dll", L"ep_taskbar.0.dll",
    };
    for (const wchar_t* modName : kEpMods) {
        std::wstring s = tryMod(GetModuleHandleW(modName));
        if (!s.empty()) return s;
    }
    std::wstring s = tryMod(GetModuleHandleW(L"twinui.dll"));
    if (!s.empty()) return s;
    return fallback ? std::wstring(fallback) : std::wstring();
}

void CaptureLauncherModuleHint(IUnknown* pLauncher) {
    if (!pLauncher || g_launcherModuleHint.load(std::memory_order_acquire)) return;
    auto** pvt = *reinterpret_cast<void***>(pLauncher);
    if (!pvt || !pvt[0]) return;
    HMODULE hOwner = nullptr;
    if (GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(pvt[0]), &hOwner) && hOwner) {
        g_launcherModuleHint.store(hOwner, std::memory_order_release);
    }
}

bool ResolveImmersiveMonitorObject(IUnknown* pObj, IUnknown** ppMon) {
    if (!ppMon) return false;
    *ppMon = nullptr;
    if (!pObj) return false;
    if (SUCCEEDED(pObj->QueryInterface(kIidImmersiveMonitor, reinterpret_cast<void**>(ppMon))) && *ppMon) {
        return true;
    }
    IServiceProvider_* pSp = nullptr;
    if (SUCCEEDED(pObj->QueryInterface(kIidServiceProvider, reinterpret_cast<void**>(&pSp))) && pSp) {
        HRESULT hr = pSp->QueryService(kSidImmersiveMonitor, kIidImmersiveMonitor, reinterpret_cast<void**>(ppMon));
        pSp->Release();
        if (SUCCEEDED(hr) && *ppMon) return true;
    }
    return false;
}

bool AreSameImmersiveMonitor(IUnknown* pMonA, IUnknown* pMonB) {
    if (!pMonA || !pMonB) return true;
    IUnknown* unkA = nullptr;
    IUnknown* unkB = nullptr;
    bool same = false;
    if (SUCCEEDED(pMonA->QueryInterface(IID_IUnknown, reinterpret_cast<void**>(&unkA))) &&
        SUCCEEDED(pMonB->QueryInterface(IID_IUnknown, reinterpret_cast<void**>(&unkB)))) {
        same = (unkA == unkB);
    }
    if (unkA) unkA->Release();
    if (unkB) unkB->Release();
    if (same) return true;

    // Fallback: compare HMONITOR via IImmersiveMonitor::GetHandle (slot 5, +0x28).
    IUnknown* imA = nullptr;
    IUnknown* imB = nullptr;
    HMONITOR hmA = nullptr;
    HMONITOR hmB = nullptr;
    if (ResolveImmersiveMonitorObject(pMonA, &imA) && ResolveImmersiveMonitorObject(pMonB, &imB)) {
        using FnGetHandle = HRESULT(STDMETHODCALLTYPE*)(void*, HMONITOR*);
        auto** vtA = *reinterpret_cast<void***>(imA);
        auto** vtB = *reinterpret_cast<void***>(imB);
        if (vtA && vtB && vtA[5] && vtB[5]) {
            HRESULT hrA = reinterpret_cast<FnGetHandle>(vtA[5])(imA, &hmA);
            HRESULT hrB = reinterpret_cast<FnGetHandle>(vtB[5])(imB, &hmB);
            if (SUCCEEDED(hrA) && SUCCEEDED(hrB) && hmA && hmB) {
                same = (hmA == hmB);
            }
        }
    }
    if (imA) imA->Release();
    if (imB) imB->Release();
    return same;
}

bool QueryImmersiveLauncher81(IUnknown* pShellUnk, IImmersiveLauncher81_** ppOut) {
    if (!ppOut) return false;
    *ppOut = nullptr;
    IServiceProvider_* pSp = nullptr;
    if (pShellUnk) {
        pShellUnk->QueryInterface(kIidServiceProvider, reinterpret_cast<void**>(&pSp));
    }
    if (!pSp) {
        GetShellSP(&pSp);
    }
    if (!pSp) return false;
    HRESULT hr = pSp->QueryService(
        kSidImmersiveLauncher, kIidImmersiveLauncher81, reinterpret_cast<void**>(ppOut));
    pSp->Release();
    if (SUCCEEDED(hr) && *ppOut) {
        CaptureLauncherModuleHint(*ppOut);
        return true;
    }
    return false;
}

bool QueryVisibleStartLauncherContext(
    IUnknown* pShellUnk, IUnknown* pTargetMonitor, SettingsAppContext& outCtx) {
    IImmersiveLauncher81_* pLauncher = nullptr;
    if (!QueryImmersiveLauncher81(pShellUnk, &pLauncher) || !pLauncher) {
        return false;
    }

    BOOL bVisible = FALSE;
    HRESULT hrVis = pLauncher->IsVisible(&bVisible);
    if ((hrVis == REGDB_E_IIDNOTREG || hrVis == E_NOINTERFACE) &&
        EnsureLauncher81ProxyStubRegistered()) {
        hrVis = pLauncher->IsVisible(&bVisible);
    }
    if (FAILED(hrVis) || !bVisible) {
        pLauncher->Release();
        return false;
    }

    // Match Windows 8.1 AppInfo::_InitContext -> IsLauncherVisibleOnMonitor:
    // only report Start/Apps if the launcher is visible on the target monitor.
    if (pTargetMonitor) {
        IUnknown* pTargetMon = nullptr;
        IUnknown* pLauncherMon = nullptr;
        bool hasTarget = ResolveImmersiveMonitorObject(pTargetMonitor, &pTargetMon);
        HRESULT hrMon = pLauncher->GetMonitor(&pLauncherMon);
        if ((hrMon == REGDB_E_IIDNOTREG || hrMon == E_NOINTERFACE) &&
            EnsureLauncher81ProxyStubRegistered()) {
            hrMon = pLauncher->GetMonitor(&pLauncherMon);
        }
        bool monMatches = true;
        if (hasTarget && SUCCEEDED(hrMon) && pLauncherMon) {
            monMatches = AreSameImmersiveMonitor(pLauncherMon, pTargetMon);
        }
        if (pLauncherMon) pLauncherMon->Release();
        if (pTargetMon) pTargetMon->Release();
        if (!monMatches) {
            pLauncher->Release();
            return false;
        }
    }

    // Distinguish Start vs Apps view via IImmersiveLauncher::IsVisibleInStartView (slot 11).
    EnsureLauncher81ProxyStubRegistered();
    BOOL bInStart = TRUE;
    HRESULT hrView = pLauncher->IsVisibleInStartView(&bInStart);
    pLauncher->Release();

    outCtx = (SUCCEEDED(hrView) && !bInStart)
        ? SettingsAppContext::AppsView
        : SettingsAppContext::StartScreen;
    return true;
}

struct AppInfoStartContextEntry {
    void* appInfo = nullptr;
    SettingsAppContext ctx = SettingsAppContext::Desktop;
};

SRWLOCK g_appInfoContextLock = SRWLOCK_INIT;
std::vector<AppInfoStartContextEntry> g_appInfoStartContexts;

void ClearAppInfoStartContext(void* pAppInfo) {
    if (!pAppInfo) return;
    AcquireSRWLockExclusive(&g_appInfoContextLock);
    g_appInfoStartContexts.erase(
        std::remove_if(g_appInfoStartContexts.begin(), g_appInfoStartContexts.end(),
                       [pAppInfo](const AppInfoStartContextEntry& e) { return e.appInfo == pAppInfo; }),
        g_appInfoStartContexts.end());
    ReleaseSRWLockExclusive(&g_appInfoContextLock);
}

void RecordAppInfoStartContext(void* pAppInfo, SettingsAppContext ctx) {
    if (!pAppInfo) return;
    AcquireSRWLockExclusive(&g_appInfoContextLock);
    for (auto& e : g_appInfoStartContexts) {
        if (e.appInfo == pAppInfo) {
            e.ctx = ctx;
            ReleaseSRWLockExclusive(&g_appInfoContextLock);
            return;
        }
    }
    if (g_appInfoStartContexts.size() >= 16) {
        g_appInfoStartContexts.erase(g_appInfoStartContexts.begin());
    }
    g_appInfoStartContexts.push_back({pAppInfo, ctx});
    ReleaseSRWLockExclusive(&g_appInfoContextLock);
}

bool TakeAppInfoStartContext(void* pAppInfo, SettingsAppContext& outCtx) {
    if (!pAppInfo) return false;
    bool found = false;
    AcquireSRWLockExclusive(&g_appInfoContextLock);
    for (auto it = g_appInfoStartContexts.begin(); it != g_appInfoStartContexts.end(); ++it) {
        if (it->appInfo == pAppInfo) {
            outCtx = it->ctx;
            g_appInfoStartContexts.erase(it);
            found = true;
            break;
        }
    }
    ReleaseSRWLockExclusive(&g_appInfoContextLock);
    return found;
}

class StartAppSettingsListener : public IDuiElementListener {
public:
    StartAppSettingsListener() {
        g_activeDuiListeners.fetch_add(1, std::memory_order_acq_rel);
    }
    ~StartAppSettingsListener() override {
        g_activeDuiListeners.fetch_sub(1, std::memory_order_acq_rel);
    }
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>>(true);
    IUnknown* popupWindow = nullptr;
    void* appNameEl = nullptr;
    bool isAppsView = false;
    void* btnPersonalize = nullptr;
    void* btnTiles = nullptr;
    void* btnHelp = nullptr;

    void OnListenerAttach(void*) override {}
    void OnListenerDetach(void*) override {
        alive->store(false, std::memory_order_release);
        delete this;
    }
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

        auto invokeLauncherUi = [&](bool isPersonalize) {
            // Capture state before cross-STA COM call in case STA message pumping detaches this listener.
            auto aliveRef = alive;
            IUnknown* pPopup = popupWindow;
            void* pAppName = appNameEl;
            bool wasApps = isAppsView;
            if (pPopup) pPopup->AddRef();

            EnsureLauncher81ProxyStubRegistered();
            IImmersiveLauncher81_* pLauncher = nullptr;
            HRESULT hr = E_FAIL;
            if (QueryImmersiveLauncher81(nullptr, &pLauncher) && pLauncher) {
                IUnknown* pPrevPopup = nullptr;
                if (pPopup) {
                    if (FAILED(pPopup->QueryInterface(kIidPopupBase, reinterpret_cast<void**>(&pPrevPopup)))) {
                        pPrevPopup = pPopup;
                        pPrevPopup->AddRef();
                    }
                }
                hr = isPersonalize
                    ? pLauncher->ShowPersonalizeUI(pPrevPopup)
                    : pLauncher->ShowSettingsUI(pPrevPopup);
                if (pPrevPopup) pPrevPopup->Release();
                pLauncher->Release();
            }

            ModLog(L"StartAppSettingsListener: %s -> hr=0x%08X",
                   isPersonalize ? L"ShowPersonalizeUI" : L"ShowSettingsUI",
                   static_cast<unsigned>(hr));

            // Match Windows 8.1 CLauncherSettingsActionWidget + SettingsController::UpdateHeader:
            // Personalize switches Apps view -> Start view, so update the Settings charm header
            // from "Apps" to "Start" so returning via Back (<-) shows the right context name.
            if (SUCCEEDED(hr) && isPersonalize && wasApps &&
                aliveRef->load(std::memory_order_acquire) &&
                pAppName && g_dui.ElemSetContentString) {
                std::wstring startLabel = LoadStartSettingsResStr(5611, L"Start");
                g_dui.ElemSetContentString(pAppName, startLabel.c_str());
                isAppsView = false;
            }
            if (pPopup) pPopup->Release();
        };

        if (matchBtn(btnPersonalize, L"ctStartPersonalize")) {
            invokeLauncherUi(/*isPersonalize=*/true);
            ev->fHandled = true;
        } else if (matchBtn(btnTiles, L"ctStartTiles")) {
            invokeLauncherUi(/*isPersonalize=*/false);
            ev->fHandled = true;
        } else if (matchBtn(btnHelp, L"ctStartHelp")) {
            DismissPopupWindow(popupWindow);
            // Exact stock Windows 8.1 twinui!CLauncherSettingsActionWidget::s_OpenLink URL (0x6055D0).
            LaunchShellTarget(L"http://go.microsoft.com/fwlink/p/?LinkId=286412");
            ev->fHandled = true;
        }
    }
};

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

bool TryOpenNativeNetworkFlyout(const RECT* prcAnchorScreen = nullptr, IUnknown* pOwnerPopup = nullptr) {
    // Tier 1: Authentic Windows 8/8.1 VAN charm flyout (van.dll!ShowVAN), if restored on host.
    static bool s_loggedVanFallback = false;
    HMODULE hVan = GetModuleHandleW(L"van.dll");
    if (!hVan) hVan = LoadLibraryW(L"van.dll");
    if (hVan) {
        using FnShowVAN = HRESULT(__cdecl*)(bool, bool, void*);
        auto pShowVAN = reinterpret_cast<FnShowVAN>(GetProcAddress(hVan, "ShowVAN"));
        if (!pShowVAN) {
            pShowVAN = reinterpret_cast<FnShowVAN>(GetProcAddress(hVan, "?ShowVAN@@YAJ_N0PEAUIPopupBase@@@Z"));
        }
        if (pShowVAN) {
            HRESULT hr = pShowVAN(false, false, pOwnerPopup);
            ModLog(L"TryOpenNativeNetworkFlyout: ShowVAN -> hr=0x%08X", static_cast<unsigned>(hr));
            if (SUCCEEDED(hr)) return true;
        } else if (!s_loggedVanFallback) {
            s_loggedVanFallback = true;
            ModLog(L"TryOpenNativeNetworkFlyout: van.dll loaded without ShowVAN export; falling back to ShellExperience");
        }
    } else if (!s_loggedVanFallback) {
        s_loggedVanFallback = true;
        ModLog(L"TryOpenNativeNetworkFlyout: van.dll unavailable (err=%lu); falling back to ShellExperience",
               static_cast<unsigned long>(GetLastError()));
    }

    DismissPopupWindow(pOwnerPopup);

    // Tier 2: Native ShellExperience NetworkFlyout via ImmersiveShell -> IShellExperienceManagerFactory.
    static const GUID kClsidShellExpFactory =
        {0x2E8FCB18, 0xA0EE, 0x41AD, {0x8E, 0xF8, 0x77, 0xFB, 0x3A, 0x37, 0x0C, 0xA5}};
    static const IID kIidNetworkFlyoutMgr =
        {0xC9DDC674, 0xB44B, 0x4C67, {0x9D, 0x79, 0x2B, 0x23, 0x7D, 0x9B, 0xE0, 0x5A}};

    HMODULE hCombase = GetModuleHandleW(L"combase.dll");
    if (!hCombase) hCombase = LoadLibraryExW(L"combase.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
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
static const IID kIID_IAsyncOpCompletedHandler_UICommand = {0xDD33FD5B, 0xA24D, 0x5A44, {0x91, 0xFE, 0xDD, 0x64, 0x41, 0x77, 0x01, 0x03}};
static const IID kIID_IAgileObject = {0x94EA2B94, 0xE9CC, 0x49E0, {0xC0, 0xFF, 0xEE, 0x64, 0xCA, 0x8F, 0x5B, 0x90}};

// Intentionally does NOT advertise IAgileObject so WinRT marshals Invoke back to
// the caller's STA UI thread, safe for DirectUI property updates on menu close.
struct IWinRtAsyncOpCompletedHandler : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Invoke(IWinRtInspectable* asyncInfo, int asyncStatus) = 0;
};

struct AsyncOpCompletedHandler final : IWinRtAsyncOpCompletedHandler {
    std::atomic<LONG> refs{1};
    std::function<void()> onClosed;

    explicit AsyncOpCompletedHandler(std::function<void()> cb) : onClosed(std::move(cb)) {
        g_activeCommandHandlers.fetch_add(1, std::memory_order_acq_rel);
    }
    ~AsyncOpCompletedHandler() {
        g_activeCommandHandlers.fetch_sub(1, std::memory_order_acq_rel);
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, kIID_IAsyncOpCompletedHandler_UICommand)) {
            *ppv = static_cast<IWinRtAsyncOpCompletedHandler*>(this);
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
    HRESULT STDMETHODCALLTYPE Invoke(IWinRtInspectable*, int) override {
        if (!g_explorerDrain.IsUnloading() && onClosed) onClosed();
        return S_OK;
    }
};

struct CommandHandler final : IWinRtUICommandInvokedHandler {
    std::atomic<LONG> refs{1};
    std::function<void()> callback;

    explicit CommandHandler(std::function<void()> cb) : callback(std::move(cb)) {
        g_activeCommandHandlers.fetch_add(1, std::memory_order_acq_rel);
    }
    ~CommandHandler() {
        g_activeCommandHandlers.fetch_sub(1, std::memory_order_acq_rel);
    }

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
        if (!g_explorerDrain.IsUnloading() && callback) callback();
        return S_OK;
    }
};

struct MenuItemSpec {
    std::wstring label;
    std::function<void()> action;
};

inline bool ShowMenu(HWND hwndOwner, const RECT& anchorClientPx, const std::vector<MenuItemSpec>& items,
                     std::function<void()> onClosed = nullptr) {
    if (!hwndOwner || !IsWindow(hwndOwner) || items.empty()) return false;
    HMODULE hCombase = GetModuleHandleW(L"combase.dll");
    if (!hCombase) hCombase = LoadLibraryExW(L"combase.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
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
    if (SUCCEEDED(hr) && asyncOp && onClosed) {
        // IAsyncOperation<IUICommand*>::put_Completed is vtable[6] (+0x30)
        auto* compHandler = new AsyncOpCompletedHandler(std::move(onClosed));
        auto** avt = *reinterpret_cast<void***>(asyncOp);
        using FnPutCompleted = HRESULT(STDMETHODCALLTYPE*)(void*, IWinRtAsyncOpCompletedHandler*);
        HRESULT hrComp = reinterpret_cast<FnPutCompleted>(avt[6])(asyncOp, compHandler);
        if (FAILED(hrComp)) {
            if (!g_explorerDrain.IsUnloading() && compHandler->onClosed) {
                compHandler->onClosed();
            }
        }
        compHandler->Release();
    }
    if (asyncOp) asyncOp->Release();
    menu->Release();
    if (FAILED(hr)) {
        ModLog(L"ShowWinRtPopupMenu: ShowForSelectionAsyncWithPlacement failed: 0x%08X", static_cast<unsigned>(hr));
        return false;
    }
    return true;
}

}  // namespace winrt_popup

// Native Windows InputSwitch.dll COM interface (verified against live Win11 InputSwitch!CInputSwitchControl::vftable)
struct IWinInputSwitchControl : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Init(int clientType) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetCallback(void* pCallback) = 0;
    virtual HRESULT STDMETHODCALLTYPE ShowInputSwitch(const RECT* prcAnchor) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetProfileCount(unsigned int* pCount, int* pUnused) = 0;
    virtual HRESULT STDMETHODCALLTYPE _pad7() = 0;
    virtual HRESULT STDMETHODCALLTYPE _pad8() = 0;
    virtual HRESULT STDMETHODCALLTYPE _pad9() = 0;
    virtual HRESULT STDMETHODCALLTYPE _pad10() = 0;
    virtual HRESULT STDMETHODCALLTYPE ForceHide() = 0;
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
    NativeNetworksPaneListener() {
        g_activeDuiListeners.fetch_add(1, std::memory_order_acq_rel);
    }
    ~NativeNetworksPaneListener() override {
        g_activeDuiListeners.fetch_sub(1, std::memory_order_acq_rel);
    }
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
        xml += L"  </if>";
        xml += L"  <if class=\"ctVanRowBtn\">";
        xml += L"    <TouchButton background=\"argb(0,0,0,0)\" borderthickness=\"rect(0rp,0rp,0rp,0rp)\" active=\"mouse|keyboard|pointer\"/>";
        xml += L"    <if mousefocused=\"true\"><TouchButton background=\"ImmersiveSaturatedHoverBackground\"/></if>";
        xml += L"  </if>";
        xml += L"  <if class=\"ctVanNetTile\">";
        xml += L"    <TouchButton background=\"argb(0,0,0,0)\" borderthickness=\"rect(0rp,0rp,0rp,0rp)\" active=\"mouse|keyboard|pointer\"/>";
        xml += L"    <if mousefocused=\"true\"><TouchButton background=\"ImmersiveSaturatedHoverBackground\"/></if>";
        xml += L"  </if>";
        xml += L"  <if class=\"ctVanActionBtn\">";
        xml += L"    <TouchButton font=\"10.5pt;Semibold;None;Segoe UI\" foreground=\"ImmersiveSaturatedPrimaryText\" background=\"argb(0,0,0,0)\" borderthickness=\"rect(2rp,2rp,2rp,2rp)\" bordercolor=\"ImmersiveSaturatedPrimaryText\" contentalign=\"middlecenter\" active=\"mouse|keyboard|pointer\"/>";
        xml += L"    <if mousefocused=\"true\"><TouchButton background=\"ImmersiveSaturatedHoverBackground\"/></if>";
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
    g_dui.ElemSetLayoutPos(vanPane, 4);
    if (listener) {
        listener->Refresh(false);
    }
    return listener;
}

struct Win81NetworkTileState {
    uint16_t iconGroupId = 5811;
    std::wstring label = L"Unavailable";
};

Win81NetworkTileState QueryWin81NetworkTileState() {
    // Matches Windows 8.1 twinui!NetworkWidgetController::_UpdateWidget (#5811..#5828)
    Win81NetworkTileState st;
    NLM_CONNECTIVITY conn = NLM_CONNECTIVITY_DISCONNECTED;
    std::wstring nlmName;
    INetworkListManager* pNlm = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_NetworkListManager, nullptr, CLSCTX_ALL,
                                   IID_INetworkListManager, reinterpret_cast<void**>(&pNlm))) && pNlm) {
        pNlm->GetConnectivity(&conn);
        IEnumNetworks* pEnum = nullptr;
        if (SUCCEEDED(pNlm->GetNetworks(NLM_ENUM_NETWORK_CONNECTED, &pEnum)) && pEnum) {
            INetwork* pNet = nullptr;
            ULONG fetched = 0;
            if (SUCCEEDED(pEnum->Next(1, &pNet, &fetched)) && fetched == 1 && pNet) {
                BSTR bName = nullptr;
                if (SUCCEEDED(pNet->GetName(&bName)) && bName) {
                    if (bName[0]) nlmName = bName;
                    SysFreeString(bName);
                }
                pNet->Release();
            }
            pEnum->Release();
        }
        pNlm->Release();
    }

    const bool hasInternet =
        (conn & (NLM_CONNECTIVITY_IPV4_INTERNET | NLM_CONNECTIVITY_IPV6_INTERNET)) != 0;
    const bool anyNlmConn = (conn != NLM_CONNECTIVITY_DISCONNECTED);

    const wlan_van::Snapshot ws = wlan_van::QuerySnapshot();
    const wlan_van::WifiEntry* connWifi = nullptr;
    for (const auto& net : ws.networks) {
        if (net.connected) {
            connWifi = &net;
            break;
        }
    }

    if (ws.airplaneMode && !ws.ethConnected && !connWifi && !anyNlmConn) {
        st.iconGroupId = 5816;
        st.label = L"Airplane mode";
    } else if (ws.ethConnected || (anyNlmConn && !connWifi)) {
        st.iconGroupId = hasInternet ? 5812 : 5813;
        if (!hasInternet) {
            st.label = L"Limited";
        } else if (!nlmName.empty()) {
            st.label = nlmName;
        } else if (!ws.ethName.empty()) {
            st.label = ws.ethName;
        } else {
            st.label = L"Networks";
        }
    } else if (connWifi) {
        int bars = (connWifi->signal == 0)
            ? 0
            : std::min(5, static_cast<int>((connWifi->signal + 19) / 20));
        st.iconGroupId = static_cast<uint16_t>((hasInternet ? 5823 : 5817) + bars);
        st.label = hasInternet ? connWifi->ssid : L"Limited";
    } else if (ws.hasWifi) {
        if (!ws.wifiRadioOn) {
            st.iconGroupId = 5814;
            st.label = L"Off";
        } else if (!ws.networks.empty()) {
            st.iconGroupId = 5815;
            st.label = L"Available";
        } else {
            st.iconGroupId = 5811;
            st.label = L"Disconnected";
        }
    } else {
        st.iconGroupId = 5811;
        st.label = L"Unavailable";
    }
    return st;
}

static constexpr UINT kWmSettingsLiveVolumeChanged = WM_APP + 0x41;

class SettingsAudioVolumeCallback final : public IAudioEndpointVolumeCallback {
    std::atomic<LONG> m_refs{1};
    std::atomic<HWND> m_targetHwnd{nullptr};
public:
    explicit SettingsAudioVolumeCallback(HWND hwnd) : m_targetHwnd(hwnd) {}
    void DetachTarget() { m_targetHwnd.store(nullptr, std::memory_order_release); }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, __uuidof(IAudioEndpointVolumeCallback))) {
            *ppv = static_cast<IAudioEndpointVolumeCallback*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return static_cast<ULONG>(++m_refs); }
    ULONG STDMETHODCALLTYPE Release() override {
        LONG r = --m_refs;
        if (r == 0) delete this;
        return static_cast<ULONG>(r);
    }
    HRESULT STDMETHODCALLTYPE OnNotify(PAUDIO_VOLUME_NOTIFICATION_DATA) override {
        HWND hwnd = m_targetHwnd.load(std::memory_order_acquire);
        if (hwnd && !g_explorerDrain.IsUnloading() && IsWindow(hwnd)) {
            PostMessageW(hwnd, kWmSettingsLiveVolumeChanged, 0, 0);
        }
        return S_OK;
    }
};

class VolBrtFlyoutListener;

class SettingsFlyoutListener : public IDuiElementListener {
public:
    SettingsFlyoutListener() {
        g_activeDuiListeners.fetch_add(1, std::memory_order_acq_rel);
    }
    ~SettingsFlyoutListener() override {
        g_activeDuiListeners.fetch_sub(1, std::memory_order_acq_rel);
    }
    static constexpr UINT_PTR kTimerDeferredFlyoutRelease = 0x43544652u;

    void* settingsUI = nullptr;
    IUnknown* popupWindow = nullptr;
    void* rootPanel = nullptr;
    NativeNetworksPaneListener* vanListener = nullptr;
    void* btnChangePcSettings = nullptr;
    IWinInputSwitchControl* inputSwitch = nullptr;
    IUnknown* shutdownFlyout = nullptr;
    IUnknown* activeChainedFlyout = nullptr;
    VolBrtFlyoutListener* chainedListener = nullptr;
    int activeChainedKind = 0; // 1 = Volume, 2 = Screen/Brightness
    SRWLOCK deferredFlyoutLock = SRWLOCK_INIT;
    std::vector<std::pair<IUnknown*, ULONGLONG>> deferredFlyoutReleases;
    HWND settingsDuiHwnd = nullptr;
    WNDPROC origSettingsDuiWndProc = nullptr;
    IAudioEndpointVolume* audioEndpointVol = nullptr;
    SettingsAudioVolumeCallback* audioVolCb = nullptr;
    std::shared_ptr<std::atomic<SettingsFlyoutListener*>> selfAlive{
        std::make_shared<std::atomic<SettingsFlyoutListener*>>(this)};

    UINT cachedDpi = 0;
    uint16_t cachedNetIcon = 0;
    uint16_t cachedVolIcon = 0;
    uint16_t cachedBrtIcon = 0;
    uint16_t cachedNotifIcon = 0;
    uint16_t cachedPowIcon = 0;
    uint16_t cachedKbIcon = 0;

    UINT GetHostDpi() const {
        HWND hwnd = GetPopupHwnd(popupWindow);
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

    bool GetTileClientAndScreenRect(const wchar_t* tileId, HWND& outHwnd, RECT& outClient, RECT& outScreen) const {
        outHwnd = GetPopupHwnd(popupWindow);
        if (!outHwnd || !IsWindow(outHwnd) || !rootPanel || !g_dui.ElemGetRootRelativeBounds) return false;
        void* tile = g_dui.ElemFindDescendent(rootPanel, g_dui.StrToID(tileId));
        if (!tile) return false;
        if (FAILED(g_dui.ElemGetRootRelativeBounds(tile, &outClient))) return false;
        outScreen = outClient;
        MapWindowPoints(outHwnd, nullptr, reinterpret_cast<POINT*>(&outScreen), 2);
        return true;
    }

    void FlushDeferredFlyoutReleases(bool forceAll);
    void CloseChainedFlyout(bool immediate = false);

    void AttachTileDragSubclass();
    void DetachTileDragSubclass();
    void RegisterAudioVolumeCallback();
    void UnregisterAudioVolumeCallback();

    void RefreshTiles() {
        if (!rootPanel || !g_dui.loaded) return;
        AttachTileDragSubclass();
        const UINT dpi = GetHostDpi();
        if (dpi != cachedDpi) {
            cachedDpi = dpi;
            cachedNetIcon = cachedVolIcon = cachedBrtIcon = cachedNotifIcon = cachedPowIcon = cachedKbIcon = 0;
        }

        const Win81NetworkTileState net = QueryWin81NetworkTileState();
        SetDescText(rootPanel, L"ctNetStatus", net.label);
        UpdateCachedIcon(L"ctNetIcon", net.iconGroupId, dpi, cachedNetIcon);
        SetTileAcc(L"ctTileNetwork", net.label.c_str());

        int vol = 50;
        bool muted = false;
        const bool volOk = GetMasterVolume(vol, muted);
        if (volOk) {
            const uint16_t volIcon = muted ? 5723 : 5721;
            const std::wstring volLabel = muted ? L"Muted" : std::to_wstring(vol);
            UpdateCachedIcon(L"ctVolIcon", volIcon, dpi, cachedVolIcon);
            SetDescText(rootPanel, L"ctVolText", volLabel);
            SetTileEnabled(L"ctTileVolume", true);
            std::wstring acc = L"Volume, " + volLabel;
            SetTileAcc(L"ctTileVolume", acc.c_str());
        } else {
            UpdateCachedIcon(L"ctVolIcon", 5725, dpi, cachedVolIcon);
            SetDescText(rootPanel, L"ctVolText", L"Unavailable");
            SetTileEnabled(L"ctTileVolume", false);
            SetTileAcc(L"ctTileVolume", L"Volume, Unavailable");
        }

        // Matches Windows 8.1 twinui!CScreenWidget::_GetResourcesForWidget:
        //   - Rotation sensor present -> "Screen" + 5745 (locked) / 5741 (unlocked)
        //   - Brightness only         -> "Brightness" + 5743
        //   - Neither                 -> "Unavailable" + 5749 (disabled)
        bool rotSupported = false, rotLocked = false, rotCanToggle = false;
        DWORD arRaw = 0;
        GetAutoRotationLockState(rotSupported, rotLocked, rotCanToggle, arRaw);
        int brt = 50;
        bool brtAvail = false;
        const bool brtOk = GetBrightnessState(brt, brtAvail) && brtAvail;
        if (rotSupported) {
            UpdateCachedIcon(L"ctBrtIcon", rotLocked ? 5745 : 5741, dpi, cachedBrtIcon);
            SetDescText(rootPanel, L"ctBrtText", L"Screen");
            SetTileEnabled(L"ctTileScreen", true);
            SetTileAcc(L"ctTileScreen", rotLocked ? L"Screen, Auto-rotation locked" : L"Screen");
        } else if (brtOk) {
            UpdateCachedIcon(L"ctBrtIcon", 5743, dpi, cachedBrtIcon);
            SetDescText(rootPanel, L"ctBrtText", L"Brightness");
            SetTileEnabled(L"ctTileScreen", true);
            SetTileAcc(L"ctTileScreen", L"Brightness");
        } else {
            UpdateCachedIcon(L"ctBrtIcon", 5749, dpi, cachedBrtIcon);
            SetDescText(rootPanel, L"ctBrtText", L"Unavailable");
            SetTileEnabled(L"ctTileScreen", false);
            SetTileAcc(L"ctTileScreen", L"Screen, Unavailable");
        }

        // Matches Windows 8.1 twinui!CNotificationsWidgetController::_SetNotificationsUI
        const int notifState = WpnQueryToastState();
        uint16_t notifIcon = 5764;
        const wchar_t* notifLabel = L"Notifications";
        if (notifState == -1) {
            notifIcon = 5768;
            notifLabel = L"Off";
        } else if (notifState == 0) {
            notifIcon = 5766;
            notifLabel = L"Off";
        } else if (notifState == 2) {
            notifIcon = 5770;
            notifLabel = L"Off";
        }
        UpdateCachedIcon(L"ctNotifIcon", notifIcon, dpi, cachedNotifIcon);
        SetDescText(rootPanel, L"ctNotifText", notifLabel);
        if (void* notifTile = g_dui.ElemFindDescendent(rootPanel, g_dui.StrToID(L"ctTileNotifications"))) {
            if (g_dui.ElemSetActive) {
                g_dui.ElemSetActive(notifTile, (notifState == -1) ? 0x09 /* keyboard-only when GP locked */ : 0x0F);
            }
        }
        SetTileAcc(L"ctTileNotifications", notifLabel);

        UpdateCachedIcon(L"ctPowIcon", 5952, dpi, cachedPowIcon);
        SetTileAcc(L"ctTilePower", L"Power");

        // Matches Windows 8.1 UIFILE #5705 & InputIndicatorMoshTile:
        // single layout shows genuine Win8.1 keyboard icon (#5789) + "Keyboard";
        // multiple layouts show 3-letter ISO language code + layout name.
        unsigned int profileCount = 0;
        int profileUnused = 0;
        if (inputSwitch && SUCCEEDED(inputSwitch->GetProfileCount(&profileCount, &profileUnused)) && profileCount > 0) {
            // use TSF/InputSwitch profile count
        } else {
            int hkls = GetKeyboardLayoutList(0, nullptr);
            profileCount = (hkls > 0) ? static_cast<unsigned int>(hkls) : 1u;
        }
        const bool multiLayout = (profileCount > 1u);
        void* kbIconCont = g_dui.ElemFindDescendent(rootPanel, g_dui.StrToID(L"ctKbIconContainer"));
        void* kbTextCont = g_dui.ElemFindDescendent(rootPanel, g_dui.StrToID(L"ctKbTextContainer"));
        if (multiLayout) {
            if (kbIconCont && g_dui.ElemSetLayoutPos) g_dui.ElemSetLayoutPos(kbIconCont, -3 /* LP_None */);
            if (kbTextCont && g_dui.ElemSetLayoutPos) g_dui.ElemSetLayoutPos(kbTextCont, -1 /* LP_Auto */);
            const auto kb = GetCurrentKeyboardLayout();
            SetDescText(rootPanel, L"ctKbCode", kb.shortLang);
            SetDescText(rootPanel, L"ctKbName", kb.layoutName);
            SetTileAcc(L"ctTileKeyboard", kb.layoutName.c_str());
        } else {
            if (kbTextCont && g_dui.ElemSetLayoutPos) g_dui.ElemSetLayoutPos(kbTextCont, -3 /* LP_None */);
            if (kbIconCont && g_dui.ElemSetLayoutPos) g_dui.ElemSetLayoutPos(kbIconCont, -1 /* LP_Auto */);
            UpdateCachedIcon(L"ctKbIcon", 5789, dpi, cachedKbIcon);
            SetTileAcc(L"ctTileKeyboard", L"Keyboard");
        }
    }

    void OpenChainedVolBrtFlyout(bool isVolume, bool startDrag = false, int dragStartScreenY = 0);

    void SetTileCustomState(const wchar_t* tileId, int customVal) {
        if (!rootPanel || !g_dui.ValueCreateInt || !g_dui.ElemCustomProp || !g_dui.ElemSetValue) return;
        void* tile = g_dui.ElemFindDescendent(rootPanel, g_dui.StrToID(tileId));
        if (!tile) return;
        if (void* pv = g_dui.ValueCreateInt(customVal, 0)) {
            g_dui.ElemSetValue(tile, g_dui.ElemCustomProp(), 1 /* PI_Local */, pv);
            if (g_dui.ValueRelease) g_dui.ValueRelease(pv);
        }
    }

    void CloseShutdownFlyout() {
        if (shutdownFlyout) {
            // IShutdownFlyout::Close() is vtable[6] (+0x30), verified from Win8.1 twinui & Win11 authui.dll.
            auto** vt = *reinterpret_cast<void***>(shutdownFlyout);
            using FnCloseShutdown = HRESULT(STDMETHODCALLTYPE*)(void*);
            reinterpret_cast<FnCloseShutdown>(vt[6])(shutdownFlyout);
            shutdownFlyout->Release();
            shutdownFlyout = nullptr;
        }
    }

    void HandleNotificationsClick() {
        CloseChainedFlyout();
        const int state = WpnQueryToastState();
        if (state == -1) {
            return; // Locked by Group Policy
        }
        if (state != 1) {
            WpnSetToastEnabled(true);
            RefreshTiles();
            return;
        }
        HWND hwndOwner = nullptr;
        RECT rcClient{}, rcScreen{};
        if (!GetTileClientAndScreenRect(L"ctTileNotifications", hwndOwner, rcClient, rcScreen)) return;

        auto alive = selfAlive;
        // Exact Windows 8.1 CNotificationsWidgetController::s_uStringResIds order [5774, 5773, 5772]:
        // 8 hours at top, 3 hours in middle, 1 hour at bottom closest to the tile.
        std::vector<winrt_popup::MenuItemSpec> items = {
            {L"Hide for 8 hours", [alive]() {
                WpnTemporarySuspendHours(8);
                if (auto* self = alive->load(std::memory_order_acquire)) self->RefreshTiles();
            }},
            {L"Hide for 3 hours", [alive]() {
                WpnTemporarySuspendHours(3);
                if (auto* self = alive->load(std::memory_order_acquire)) self->RefreshTiles();
            }},
            {L"Hide for 1 hour", [alive]() {
                WpnTemporarySuspendHours(1);
                if (auto* self = alive->load(std::memory_order_acquire)) self->RefreshTiles();
            }},
        };
        // Matches Win8.1 CNotificationsWidgetController::_ShowMenu: CustomProp = 3 while menu open, restored to 1 on close.
        SetTileCustomState(L"ctTileNotifications", 3);
        const bool shown = winrt_popup::ShowMenu(hwndOwner, rcClient, items, [alive]() {
            if (auto* self = alive->load(std::memory_order_acquire)) {
                self->SetTileCustomState(L"ctTileNotifications", 1);
            }
        });
        if (!shown) {
            SetTileCustomState(L"ctTileNotifications", 1);
        }
    }

    void HandlePowerClick() {
        CloseChainedFlyout();
        HWND hwndOwner = nullptr;
        RECT rcClient{}, rcScreen{};
        if (!GetTileClientAndScreenRect(L"ctTilePower", hwndOwner, rcClient, rcScreen)) return;

        CloseShutdownFlyout();
        HRESULT hr = CoCreateInstance(
            kClsidAuthUIShutdownFlyout, nullptr, CLSCTX_INPROC_SERVER,
            kIidShutdownFlyout, reinterpret_cast<void**>(&shutdownFlyout));
        if (SUCCEEDED(hr) && shutdownFlyout) {
            // Matches Win8.1 CShutdownWidgetController::_ShowFlyout: set UI entry point ID = 3 (Settings Charm).
            IUnknown* pEntryPt = nullptr;
            if (SUCCEEDED(shutdownFlyout->QueryInterface(kIidShutdownFlyoutUIEntryPoint,
                                                         reinterpret_cast<void**>(&pEntryPt))) && pEntryPt) {
                auto** evt = *reinterpret_cast<void***>(pEntryPt);
                using FnSetEntryPoint = HRESULT(STDMETHODCALLTYPE*)(void*, DWORD);
                reinterpret_cast<FnSetEntryPoint>(evt[3])(pEntryPt, 3u);
                pEntryPt->Release();
            }
            auto** vt = *reinterpret_cast<void***>(shutdownFlyout);
            using FnShowShutdown = HRESULT(STDMETHODCALLTYPE*)(void*, IUnknown*, const RECT*);
            hr = reinterpret_cast<FnShowShutdown>(vt[3])(shutdownFlyout, popupWindow, &rcScreen);
            ModLog(L"AuthUIShutdownFlyout::Show(popup=%p) -> hr=0x%08X", popupWindow, static_cast<unsigned>(hr));
        } else {
            LogHResult(L"CoCreateInstance(CLSID_AuthUIShutdownFlyout)", hr);
        }
    }

    void HandleKeyboardClick() {
        CloseChainedFlyout();
        HWND hwndOwner = nullptr;
        RECT rcClient{}, rcScreen{};
        if (!GetTileClientAndScreenRect(L"ctTileKeyboard", hwndOwner, rcClient, rcScreen)) return;

        if (!inputSwitch) {
            HRESULT hr = CoCreateInstance(
                kCLSID_InputSwitchControl, nullptr, CLSCTX_INPROC_SERVER,
                kIID_IInputSwitchControl, reinterpret_cast<void**>(&inputSwitch));
            if (SUCCEEDED(hr) && inputSwitch) {
                hr = inputSwitch->Init(4 /* ISCT_SETTINGSPANE */);
                ModLog(L"InputSwitchControl::Init(SETTINGSPANE) -> hr=0x%08X", static_cast<unsigned>(hr));
                if (FAILED(hr)) {
                    inputSwitch->Release();
                    inputSwitch = nullptr;
                }
            } else {
                LogHResult(L"CoCreateInstance(InputSwitchControl)", hr);
            }
        }
        if (inputSwitch) {
            HRESULT hr = inputSwitch->ShowInputSwitch(&rcScreen);
            ModLog(L"InputSwitchControl::ShowInputSwitch -> hr=0x%08X", static_cast<unsigned>(hr));
        }
    }

    void OnListenerAttach(void*) override {}
    void OnListenerDetach(void*) override;
    bool OnListenedPropertyChanging(void*, const void*, int, void*, void*) override { return true; }
    void OnListenedPropertyChanged(void*, const void*, int, void*, void*) override {}
    void OnListenedInput(void*, void* pInput) override {
        auto* inp = reinterpret_cast<DuiInputEvent*>(pInput);
        if (!inp || !rootPanel || !g_dui.ElemSetKeyFocus ||
            inp->nDevice != 1 /* GINPUT_KEYBOARD */ || inp->nCode != 0 /* GKEY_DOWN */) {
            return;
        }
        const bool isArrow = (inp->ch == VK_LEFT || inp->ch == VK_RIGHT ||
                              inp->ch == VK_UP || inp->ch == VK_DOWN);
        if (!isArrow) return;

        static const wchar_t* const kGridIds[6] = {
            L"ctTileNetwork", L"ctTileVolume", L"ctTileScreen",
            L"ctTileNotifications", L"ctTilePower", L"ctTileKeyboard"
        };
        void* gridElems[7]{};
        for (int i = 0; i < 6; ++i) {
            gridElems[i] = g_dui.ElemFindDescendent(rootPanel, g_dui.StrToID(kGridIds[i]));
        }
        gridElems[6] = btnChangePcSettings
            ? btnChangePcSettings
            : g_dui.ElemFindDescendent(rootPanel, g_dui.StrToID(L"ctChangePcSettings"));

        int curIdx = -1;
        void* walk = inp->peTarget;
        for (int d = 0; walk && d < 6 && curIdx < 0; ++d) {
            for (int i = 0; i < 7; ++i) {
                if (gridElems[i] && walk == gridElems[i]) {
                    curIdx = i;
                    break;
                }
            }
            walk = g_dui.ElemGetParent ? g_dui.ElemGetParent(walk) : nullptr;
        }
        if (curIdx < 0) return;

        const bool isRtl = g_dui.ElemIsRTL ? g_dui.ElemIsRTL(rootPanel) : false;
        unsigned short key = inp->ch;
        if (isRtl) {
            if (key == VK_LEFT) key = VK_RIGHT;
            else if (key == VK_RIGHT) key = VK_LEFT;
        }

        int nextIdx = -1;
        if (curIdx < 6) {
            const int row = curIdx / 3;
            const int col = curIdx % 3;
            if (key == VK_LEFT && col > 0) {
                nextIdx = row * 3 + (col - 1);
            } else if (key == VK_RIGHT && col < 2) {
                nextIdx = row * 3 + (col + 1);
            } else if (key == VK_UP && row == 1) {
                nextIdx = col;
            } else if (key == VK_DOWN) {
                nextIdx = (row == 0) ? (3 + col) : 6;
            }
        } else if (curIdx == 6 && key == VK_UP) {
            nextIdx = 4; // Center tile of bottom row (Power)
        }

        if (nextIdx >= 0 && gridElems[nextIdx]) {
            g_dui.ElemSetKeyFocus(gridElems[nextIdx]);
            inp->fHandled = true;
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
            CloseChainedFlyout();
            if (GetNativeSettingsSnapshot().nonNativeInPaneNetworks && settingsUI) {
                vanListener = OpenInHostNetworksPane(settingsUI, this, vanListener);
                if (vanListener) {
                    ev->fHandled = true;
                    return;
                }
            }
            HWND hwndOwner = nullptr;
            RECT rcClient{}, rcScreen{};
            const RECT* pAnchor = GetTileClientAndScreenRect(L"ctTileNetwork", hwndOwner, rcClient, rcScreen)
                ? &rcScreen
                : nullptr;
            if (!TryOpenNativeNetworkFlyout(pAnchor, popupWindow)) {
                LaunchShellTarget(L"ms-availablenetworks:");
            }
            ev->fHandled = true;
        } else if (id == g_dui.StrToID(L"ctTileVolume")) {
            OpenChainedVolBrtFlyout(true);
            ev->fHandled = true;
        } else if (id == g_dui.StrToID(L"ctTileScreen")) {
            OpenChainedVolBrtFlyout(false);
            ev->fHandled = true;
        } else if (id == g_dui.StrToID(L"ctTileNotifications")) {
            HandleNotificationsClick();
            ev->fHandled = true;
        } else if (id == g_dui.StrToID(L"ctTilePower")) {
            HandlePowerClick();
            ev->fHandled = true;
        } else if (id == g_dui.StrToID(L"ctTileKeyboard")) {
            HandleKeyboardClick();
            ev->fHandled = true;
        } else if ((btnChangePcSettings && (ev->peTarget == btnChangePcSettings ||
                    (g_dui.ElemGetParent && g_dui.ElemGetParent(ev->peTarget) == btnChangePcSettings))) ||
                   id == g_dui.StrToID(L"ctChangePcSettings")) {
            CloseChainedFlyout();
            DismissPopupWindow(popupWindow);
            LaunchImmersiveControlPanel();
            ev->fHandled = true;
        }
    }

private:
    void SetDescText(void* root, const wchar_t* elemId, const std::wstring& text) {
        if (!root) return;
        void* el = g_dui.ElemFindDescendent(root, g_dui.StrToID(elemId));
        if (el) g_dui.ElemSetContentString(el, text.c_str());
    }

    void UpdateCachedIcon(const wchar_t* elemId, uint16_t groupId, UINT dpi, uint16_t& cachedSlot) {
        if (!rootPanel || cachedSlot == groupId) return;
        void* el = g_dui.ElemFindDescendent(rootPanel, g_dui.StrToID(elemId));
        if (el && SetWin81IconGroupOnElement(el, groupId, dpi)) {
            cachedSlot = groupId;
        }
    }

    void SetTileEnabled(const wchar_t* tileId, bool enabled) {
        if (!rootPanel) return;
        if (void* el = g_dui.ElemFindDescendent(rootPanel, g_dui.StrToID(tileId))) {
            if (g_dui.ElemSetEnabled) g_dui.ElemSetEnabled(el, enabled);
        }
    }

    void SetTileAcc(const wchar_t* tileId, const wchar_t* accName) {
        if (!rootPanel || !accName || !g_dui.ElemSetAccName) return;
        if (void* el = g_dui.ElemFindDescendent(rootPanel, g_dui.StrToID(tileId))) {
            g_dui.ElemSetAccName(el, accName);
        }
    }
};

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

inline unsigned long AbgrToDuiArgb(DWORD abgr) {
    return 0xFF000000ul |
           (static_cast<unsigned long>(GetRValue(abgr)) << 16) |
           (static_cast<unsigned long>(GetGValue(abgr)) << 8) |
           static_cast<unsigned long>(GetBValue(abgr));
}

class VolBrtFlyoutListener;

class SliderPropForwarder final : public IDuiElementListener {
public:
    VolBrtFlyoutListener* target = nullptr;
    explicit SliderPropForwarder(VolBrtFlyoutListener* t) : target(t) {}
    void OnListenerAttach(void*) override {}
    void OnListenerDetach(void*) override;
    bool OnListenedPropertyChanging(void*, const void*, int, void*, void*) override { return true; }
    void OnListenedPropertyChanged(void* peFrom, const void* ppi, int, void*, void*) override;
    void OnListenedInput(void*, void*) override {}
    void OnListenedEvent(void*, DuiEvent*) override {}
};

class VolBrtFlyoutListener : public IDuiElementListener {
public:
    static constexpr UINT_PTR kTimerVolBrtDismiss = 0x4371;

    VolBrtFlyoutListener() {
        g_activeDuiListeners.fetch_add(1, std::memory_order_acq_rel);
    }
    ~VolBrtFlyoutListener() override {
        g_activeDuiListeners.fetch_sub(1, std::memory_order_acq_rel);
    }
    SettingsFlyoutListener* owner = nullptr;
    std::shared_ptr<std::atomic<SettingsFlyoutListener*>> ownerAlive;
    SliderPropForwarder* propForwarder = nullptr;
    HWND chainedHwnd = nullptr;
    WNDPROC origWndProc = nullptr;
    int hostDpi = 96;
    bool dragging = false;
    bool dragMoved = false;
    bool dragForwardedDown = false;
    bool forwardingToOrig = false;
    int dragStartY = 0;
    ULONGLONG lastChimeTick = 0;
    void* flyoutRoot = nullptr;
    void* muteBtn = nullptr;
    void* sliderEl = nullptr;
    bool isVolume = true;
    bool hasTopButton = false;
    bool hasSlider = true;
    bool suppressSliderCallback = false;

    void CancelPendingDismiss() {
        if (chainedHwnd && IsWindow(chainedHwnd)) {
            KillTimer(chainedHwnd, kTimerVolBrtDismiss);
        }
    }

    void MaybePlayVolumeChime() {
        if (!isVolume) return;
        const ULONGLONG now = GetTickCount64();
        if (now - lastChimeTick < 80) return;
        int vol = 0;
        bool muted = false;
        if (GetMasterVolume(vol, muted) && !muted && vol > 0) {
            lastChimeTick = now;
            PlayWin81VolumeChime();
        }
    }

    void ScheduleDismiss(UINT delayMs, bool playVolumeChime, bool eraseFeedback) {
        if (playVolumeChime) {
            MaybePlayVolumeChime();
        }
        if (eraseFeedback && sliderEl && g_dui.SliderEraseFeedback) {
            g_dui.SliderEraseFeedback(sliderEl);
        }
        if (chainedHwnd && IsWindow(chainedHwnd) && delayMs > 0) {
            SetTimer(chainedHwnd, kTimerVolBrtDismiss, delayMs, nullptr);
            return;
        }
        auto alive = ownerAlive;
        if (auto* ownerToClose = alive ? alive->load(std::memory_order_acquire) : nullptr) {
            ownerToClose->CloseChainedFlyout();
        }
    }

    void SyncSliderFillColor(bool muted) {
        if (!sliderEl || !g_dui.SliderGetFillpartElement || !g_dui.ElemSetBackgroundColor) return;
        if (void* fillEl = g_dui.SliderGetFillpartElement(sliderEl)) {
            // DirectUI::Element::SetBackgroundColor(ULONG) takes COLORREF/ABGR (0xFFBBGGRR).
            DWORD abgr = 0;
            if (IsHighContrastActive()) {
                abgr = muted ? GetSysColor(COLOR_GRAYTEXT) : GetSysColor(COLOR_HIGHLIGHT);
            } else {
                abgr = muted
                    ? GetImmersiveColorByName(L"ImmersiveControlLightSliderTrackFillDisabled", RGB(0xA6, 0xA6, 0xA6))
                    : GetImmersiveColorByName(L"ImmersiveControlLightSliderTrackFillRest",
                          GetImmersiveColorByName(L"ImmersiveSystemAccent", RGB(0x46, 0x17, 0xB4)));
            }
            g_dui.ElemSetBackgroundColor(fillEl, 0xFF000000ul | (abgr & 0x00FFFFFFul));
        }
    }

    void SyncScreenRotationUi() {
        if (isVolume || !muteBtn) return;
        bool supported = false, locked = false, canToggle = false;
        DWORD arRaw = 0;
        GetAutoRotationLockState(supported, locked, canToggle, arRaw);
        // Segoe MDL2 Assets: U+E755 (RotationLock / locked) / U+E7AD (Rotate / unlocked)
        g_dui.ElemSetContentString(muteBtn, locked ? L"\uE755" : L"\uE7AD");
        const wchar_t* acc = L"Auto-rotation lock";
        if (arRaw == 1u) {
            acc = L"Unlock auto-rotation";
        } else if (arRaw == 0u) {
            acc = L"Auto-rotation lock";
        } else if (arRaw & 0x40u) {
            acc = L"Auto-rotation unavailable while docked";
        } else if (arRaw & 0x80u) {
            acc = L"Auto-rotation unavailable in laptop mode";
        } else if (arRaw & 0x08u) {
            acc = L"Auto-rotation unavailable with multiple displays";
        }
        if (g_dui.ElemSetAccName) g_dui.ElemSetAccName(muteBtn, acc);
        if (g_dui.ElemSetAccDesc) g_dui.ElemSetAccDesc(muteBtn, acc);
        if (g_dui.ElemSetEnabled) g_dui.ElemSetEnabled(muteBtn, canToggle);
    }

    void SyncVolumeUi(int vol, bool muted) {
        if (!isVolume) {
            SyncScreenRotationUi();
            SyncSliderFillColor(false);
            return;
        }
        if (muteBtn) {
            // Segoe MDL2 Assets: U+E74F (Mute) / U+E767 (Volume) — Win8.1 U+E246/E247 were removed from Segoe UI Symbol on Win11.
            g_dui.ElemSetContentString(muteBtn, muted ? L"\uE74F" : L"\uE767");
            const wchar_t* acc = muted ? L"Unmute" : L"Mute";
            if (g_dui.ElemSetAccName) g_dui.ElemSetAccName(muteBtn, acc);
            if (g_dui.ElemSetAccDesc) g_dui.ElemSetAccDesc(muteBtn, acc);
        }
        if (sliderEl) {
            std::wstring valStr = muted ? L"Muted" : std::to_wstring(vol);
            if (g_dui.SliderSetTooltipText) g_dui.SliderSetTooltipText(sliderEl, valStr.c_str());
            if (g_dui.ElemSetAccValue) g_dui.ElemSetAccValue(sliderEl, valStr.c_str());
            SyncSliderFillColor(muted);
        }
    }

    void SyncFromExternalVolume() {
        if (!isVolume || dragging) return;
        int vol = 50;
        bool muted = false;
        if (!GetMasterVolume(vol, muted)) return;
        // Win8.1 CVolumeWidget::_UpdateFlyoutContent keeps thumb at vol+1 even when muted
        // (gray fill + "Muted" tooltip) and only places it at 0 when muted at 0%.
        const int thumbVal = (muted && vol == 0) ? 0 : (vol + 1);
        if (sliderEl && g_dui.SliderSetValue) {
            suppressSliderCallback = true;
            g_dui.SliderSetValue(sliderEl, thumbVal, false);
            suppressSliderCallback = false;
        }
        SyncVolumeUi(vol, muted);
        if (chainedHwnd && IsWindow(chainedHwnd)) {
            InvalidateRect(chainedHwnd, nullptr, FALSE);
        }
    }

    void ApplySliderValue(int val) {
        if (isVolume) {
            // Native Windows 8/8.1 CVolumeWidget scale: 0 = Muted (bottom), 1..101 = 0%..100% unmuted.
            if (val < 0) val = 0;
            if (val > 101) val = 101;
            if (val == 0) {
                SetMasterVolume(0, 1);
                SyncVolumeUi(0, true);
            } else {
                const int vol = val - 1;
                SetMasterVolume(vol, 0);
                SyncVolumeUi(vol, false);
            }
        } else {
            if (val < 0) val = 0;
            if (val > 100) val = 100;
            SetBrightnessPct(val);
            SyncSliderFillColor(false);
            if (sliderEl && g_dui.ElemSetAccValue) {
                // Matches Windows 8.1 CScreenWidget::_UpdateFlyoutContent rounding to nearest 10
                const int accPct = ((val + 5) / 10) * 10;
                std::wstring valStr = std::to_wstring(accPct);
                g_dui.ElemSetAccValue(sliderEl, valStr.c_str());
            }
        }
        if (owner) owner->RefreshTiles();
    }

    void ApplySliderChange(void* sl) {
        if (suppressSliderCallback || !sl || !g_dui.SliderGetValue) return;
        ApplySliderValue(g_dui.SliderGetValue(sl));
    }

    int SliderHitTop(HWND hwnd) const {
        if (sliderEl && g_dui.ElemGetRootRelativeBounds) {
            RECT rcSl{};
            if (SUCCEEDED(g_dui.ElemGetRootRelativeBounds(sliderEl, &rcSl)) && rcSl.bottom > rcSl.top) {
                return rcSl.top;
            }
        }
        const int dpi = hostDpi > 0 ? hostDpi : 96;
        // Top padding (10rp) + when top button present: button (34rp) + margin (10rp) + divider (1rp) + margin (10rp)
        (void)hwnd;
        return MulDiv(hasTopButton ? 65 : 10, dpi, 96);
    }

    void BeginExternalDrag(int screenY) {
        if (!hasSlider || !chainedHwnd || !IsWindow(chainedHwnd)) return;
        POINT pt{0, screenY};
        ScreenToClient(chainedHwnd, &pt);
        dragging = true;
        dragMoved = false;
        dragForwardedDown = false;
        dragStartY = pt.y;
        SetCapture(chainedHwnd);
    }

    void SyncSliderFromClientY(HWND hwnd, int clientY) {
        if (!hasSlider) return;
        RECT rc{};
        if (!GetClientRect(hwnd, &rc)) return;
        const int dpi = hostDpi > 0 ? hostDpi : 96;
        const int slPadY = MulDiv(5, dpi, 96);
        int trackTop = SliderHitTop(hwnd) + slPadY + 5;
        int trackBot = rc.bottom - MulDiv(10, dpi, 96) - slPadY - 6;
        if (sliderEl && g_dui.ElemGetRootRelativeBounds) {
            RECT rcSl{};
            if (SUCCEEDED(g_dui.ElemGetRootRelativeBounds(sliderEl, &rcSl)) && rcSl.bottom > rcSl.top) {
                const int inset = slPadY + 5;
                if (rcSl.bottom - rcSl.top > inset * 2) {
                    trackTop = rcSl.top + inset;
                    trackBot = rcSl.bottom - inset;
                }
            }
        }
        const int maxSteps = isVolume ? 101 : 100;
        int val = 0;
        if (trackBot > trackTop) {
            float ratio = 1.0f - static_cast<float>(clientY - trackTop) / static_cast<float>(trackBot - trackTop);
            if (ratio < 0.0f) ratio = 0.0f;
            if (ratio > 1.0f) ratio = 1.0f;
            val = static_cast<int>(ratio * static_cast<float>(maxSteps) + 0.5f);
        }
        if (sliderEl && g_dui.SliderSetValue) {
            suppressSliderCallback = true;
            g_dui.SliderSetValue(sliderEl, val, false);
            suppressSliderCallback = false;
        }
        ApplySliderValue(val);
        InvalidateRect(hwnd, nullptr, FALSE);
    }

    void DetachWindowSubclass() {
        if (chainedHwnd && IsWindow(chainedHwnd) && origWndProc) {
            KillTimer(chainedHwnd, kTimerVolBrtDismiss);
            if (GetCapture() == chainedHwnd) ReleaseCapture();
            RemovePropW(chainedHwnd, L"CharmTrayVolBrtListener");
            if (reinterpret_cast<WNDPROC>(GetWindowLongPtrW(chainedHwnd, GWLP_WNDPROC)) == &VolBrtFlyoutWndProc) {
                SetWindowLongPtrW(chainedHwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(origWndProc));
            }
        }
        chainedHwnd = nullptr;
        origWndProc = nullptr;
        dragging = false;
        dragMoved = false;
        dragForwardedDown = false;
    }

    static LRESULT CALLBACK VolBrtFlyoutWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
        auto* fl = reinterpret_cast<VolBrtFlyoutListener*>(GetPropW(hwnd, L"CharmTrayVolBrtListener"));
        if (!fl || !fl->origWndProc) {
            return DefWindowProcW(hwnd, msg, wParam, lParam);
        }
        WNDPROC orig = fl->origWndProc;
        switch (msg) {
            case WM_TIMER: {
                if (wParam == kTimerVolBrtDismiss) {
                    KillTimer(hwnd, kTimerVolBrtDismiss);
                    auto ownerAlive = fl->ownerAlive;
                    if (auto* ownerToClose = ownerAlive ? ownerAlive->load(std::memory_order_acquire) : nullptr) {
                        if (fl->owner == ownerToClose) {
                            ownerToClose->CloseChainedFlyout();
                        }
                    }
                    return 0;
                }
                break;
            }
            case WM_KEYDOWN:
                fl->CancelPendingDismiss();
                break;
            case WM_LBUTTONDOWN: {
                fl->CancelPendingDismiss();
                const int y = static_cast<int>(static_cast<short>(HIWORD(lParam)));
                if (fl->hasSlider && y >= fl->SliderHitTop(hwnd)) {
                    fl->dragging = true;
                    fl->dragMoved = true;
                    fl->dragForwardedDown = true;
                    fl->dragStartY = y;
                    fl->forwardingToOrig = true;
                    CallWindowProcW(orig, hwnd, msg, wParam, lParam);
                    if (IsWindow(hwnd) && GetPropW(hwnd, L"CharmTrayVolBrtListener") == fl) {
                        fl->forwardingToOrig = false;
                        SetCapture(hwnd);
                        fl->SyncSliderFromClientY(hwnd, y);
                    }
                    return 0;
                }
                break;
            }
            case WM_MOUSEMOVE: {
                if (fl->dragging) {
                    if ((wParam & MK_LBUTTON) == 0) {
                        const bool moved = fl->dragMoved;
                        const bool forwarded = fl->dragForwardedDown;
                        fl->dragging = false;
                        fl->dragMoved = false;
                        fl->dragForwardedDown = false;
                        if (GetCapture() == hwnd) ReleaseCapture();
                        if (forwarded) {
                            fl->forwardingToOrig = true;
                            CallWindowProcW(orig, hwnd, WM_LBUTTONUP, 0, lParam);
                            if (IsWindow(hwnd) && GetPropW(hwnd, L"CharmTrayVolBrtListener") == fl) {
                                fl->forwardingToOrig = false;
                            }
                        }
                        if (moved && IsWindow(hwnd) && GetPropW(hwnd, L"CharmTrayVolBrtListener") == fl) {
                            // Matches Win8.1 CVolumeWidget / CScreenWidget 100ms dismiss delay on slider release
                            fl->ScheduleDismiss(100, /*playVolumeChime=*/fl->isVolume, /*eraseFeedback=*/true);
                        }
                        return 0;
                    }
                    const int y = static_cast<int>(static_cast<short>(HIWORD(lParam)));
                    if (!fl->dragMoved) {
                        int dy = y - fl->dragStartY;
                        if (dy < 0) dy = -dy;
                        if (dy >= 4) fl->dragMoved = true;
                    }
                    if (fl->dragMoved) {
                        if (!fl->dragForwardedDown) {
                            RECT rc{};
                            GetClientRect(hwnd, &rc);
                            const int cx = (rc.left + rc.right) / 2;
                            fl->forwardingToOrig = true;
                            CallWindowProcW(orig, hwnd, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(cx, y));
                            if (IsWindow(hwnd) && GetPropW(hwnd, L"CharmTrayVolBrtListener") == fl) {
                                fl->forwardingToOrig = false;
                                fl->dragForwardedDown = true;
                                SetCapture(hwnd);
                            }
                        }
                        if (IsWindow(hwnd) && GetPropW(hwnd, L"CharmTrayVolBrtListener") == fl) {
                            fl->forwardingToOrig = true;
                            CallWindowProcW(orig, hwnd, msg, wParam, lParam);
                            if (IsWindow(hwnd) && GetPropW(hwnd, L"CharmTrayVolBrtListener") == fl) {
                                fl->forwardingToOrig = false;
                                fl->SyncSliderFromClientY(hwnd, y);
                            }
                        }
                    }
                    return 0;
                }
                break;
            }
            case WM_LBUTTONUP: {
                const int y = static_cast<int>(static_cast<short>(HIWORD(lParam)));
                if (fl->dragging) {
                    const bool moved = fl->dragMoved;
                    const bool forwarded = fl->dragForwardedDown;
                    fl->dragging = false;
                    fl->dragMoved = false;
                    fl->dragForwardedDown = false;
                    if (GetCapture() == hwnd) ReleaseCapture();
                    if (forwarded) {
                        fl->forwardingToOrig = true;
                        CallWindowProcW(orig, hwnd, msg, wParam, lParam);
                        if (IsWindow(hwnd) && GetPropW(hwnd, L"CharmTrayVolBrtListener") == fl) {
                            fl->forwardingToOrig = false;
                        }
                    }
                    if (moved && IsWindow(hwnd) && GetPropW(hwnd, L"CharmTrayVolBrtListener") == fl) {
                        fl->SyncSliderFromClientY(hwnd, y);
                        fl->ScheduleDismiss(100, /*playVolumeChime=*/fl->isVolume, /*eraseFeedback=*/true);
                    }
                    return 0;
                }
                if (fl->hasSlider && y >= fl->SliderHitTop(hwnd)) {
                    CallWindowProcW(orig, hwnd, msg, wParam, lParam);
                    if (IsWindow(hwnd) && GetPropW(hwnd, L"CharmTrayVolBrtListener") == fl) {
                        fl->ScheduleDismiss(100, /*playVolumeChime=*/fl->isVolume, /*eraseFeedback=*/true);
                    }
                    return 0;
                }
                break;
            }
            case WM_CAPTURECHANGED:
                if (!fl->forwardingToOrig && reinterpret_cast<HWND>(lParam) != hwnd) {
                    fl->dragging = false;
                    fl->dragMoved = false;
                    fl->dragForwardedDown = false;
                }
                break;
            case WM_NCDESTROY:
                KillTimer(hwnd, kTimerVolBrtDismiss);
                RemovePropW(hwnd, L"CharmTrayVolBrtListener");
                SetWindowLongPtrW(hwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(orig));
                fl->chainedHwnd = nullptr;
                fl->origWndProc = nullptr;
                fl->dragging = false;
                fl->dragMoved = false;
                fl->dragForwardedDown = false;
                break;
        }
        return CallWindowProcW(orig, hwnd, msg, wParam, lParam);
    }

    void AttachWindowSubclass(HWND hwnd) {
        if (!hwnd || !IsWindow(hwnd)) return;
        DetachWindowSubclass();
        if (SetPropW(hwnd, L"CharmTrayVolBrtListener", this)) {
            origWndProc = reinterpret_cast<WNDPROC>(
                SetWindowLongPtrW(hwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&VolBrtFlyoutWndProc)));
            if (origWndProc) {
                chainedHwnd = hwnd;
            } else {
                RemovePropW(hwnd, L"CharmTrayVolBrtListener");
            }
        }
    }

    void OnListenerAttach(void*) override {}
    void OnListenerDetach(void*) override {
        DetachWindowSubclass();
        if (propForwarder) {
            propForwarder->target = nullptr;
            propForwarder = nullptr;
        }
        if (owner && owner->chainedListener == this) {
            owner->chainedListener = nullptr;
            owner->activeChainedKind = 0;
        }
        delete this;
    }
    bool OnListenedPropertyChanging(void*, const void*, int, void*, void*) override { return true; }
    void OnListenedPropertyChanged(void* peFrom, const void* ppi, int, void*, void*) override {
        if (!peFrom || !ppi || !g_dui.SliderThumbPosProp) return;
        if (ppi == g_dui.SliderThumbPosProp()) {
            ApplySliderChange(peFrom);
        }
    }
    void OnListenedInput(void*, void* pInput) override {
        auto* inp = reinterpret_cast<DuiInputEvent*>(pInput);
        if (!inp || inp->nDevice != 1 /* GINPUT_KEYBOARD */) return;
        if (inp->nCode == 0 /* GKEY_DOWN */) {
            CancelPendingDismiss();
            return;
        }
        if (inp->nCode != 1 /* GKEY_UP */) return;

        bool onSlider = false;
        void* cur = inp->peTarget;
        for (int d = 0; cur && d < 5; ++d) {
            if (cur == sliderEl || g_dui.ElemGetID(cur) == g_dui.StrToID(L"idFlyoutSlider")) {
                onSlider = true;
                break;
            }
            cur = g_dui.ElemGetParent ? g_dui.ElemGetParent(cur) : nullptr;
        }
        if (!onSlider) return;

        // Matches Win8.1 CVolumeWidget::OnListenedInput & CScreenWidget::OnListenedInput:
        // Enter/Space on slider dismisses after 200ms; arrow/page/home/end on Volume plays chime.
        if (inp->ch == VK_RETURN || inp->ch == VK_SPACE) {
            inp->fHandled = true;
            ScheduleDismiss(200, /*playVolumeChime=*/false, /*eraseFeedback=*/true);
        } else if (isVolume && (inp->ch == VK_UP || inp->ch == VK_DOWN ||
                                inp->ch == VK_PRIOR || inp->ch == VK_NEXT ||
                                inp->ch == VK_HOME || inp->ch == VK_END)) {
            MaybePlayVolumeChime();
        }
    }
    void OnListenedEvent(void*, DuiEvent* ev) override {
        if (!ev || !ev->peTarget) return;
        if (g_dui.IsSliderEvent(ev)) {
            const bool isRelease = g_dui.uidTouchSliderReleased.ptr &&
                                   ev->uidType.ptr == g_dui.uidTouchSliderReleased.ptr;
            void* cur = ev->peTarget;
            for (int d = 0; cur && d < 5; ++d) {
                if (cur == sliderEl || g_dui.ElemGetID(cur) == g_dui.StrToID(L"idFlyoutSlider")) {
                    ApplySliderChange(cur);
                    ev->fHandled = true;
                    if (isRelease) {
                        // Matches Win8.1 100ms release dismiss + TouchSlider::EraseFeedback + Volume chime
                        ScheduleDismiss(100, /*playVolumeChime=*/isVolume, /*eraseFeedback=*/true);
                    }
                    return;
                }
                cur = g_dui.ElemGetParent ? g_dui.ElemGetParent(cur) : nullptr;
            }
            return;
        }
        if (!g_dui.IsClickEvent(ev)) return;
        void* cur = ev->peTarget;
        for (int d = 0; cur && d < 4; ++d) {
            if (cur == muteBtn || g_dui.ElemGetID(cur) == g_dui.StrToID(L"idFlyoutButton")) {
                if (isVolume) {
                    // Win8.1 CVolumeWidget toggles mute WITHOUT zeroing the thumb position;
                    // the track turns gray (disabled fill) and tooltip switches to "Muted".
                    SetMasterVolume(-1, 2);
                    int vol = 50;
                    bool muted = false;
                    GetMasterVolume(vol, muted);
                    if (sliderEl && g_dui.SliderSetValue) {
                        suppressSliderCallback = true;
                        g_dui.SliderSetValue(sliderEl, (muted && vol == 0) ? 0 : (vol + 1), false);
                        suppressSliderCallback = false;
                    }
                    SyncVolumeUi(vol, muted);
                } else {
                    // Win8.1 CScreenWidget toggles auto-rotation lock via CARStateManager
                    ToggleAutoRotationLock();
                    SyncScreenRotationUi();
                }
                auto alive = ownerAlive;
                if (auto* ownerToRefresh = alive ? alive->load(std::memory_order_acquire) : nullptr) {
                    ownerToRefresh->RefreshTiles();
                }
                ev->fHandled = true;
                // Matches Win8.1 200ms button-click dismiss delay (0xC8)
                ScheduleDismiss(200, /*playVolumeChime=*/false, /*eraseFeedback=*/false);
                return;
            }
            cur = g_dui.ElemGetParent ? g_dui.ElemGetParent(cur) : nullptr;
        }
    }
};

void SliderPropForwarder::OnListenerDetach(void*) {
    if (target && target->propForwarder == this) {
        target->propForwarder = nullptr;
    }
    target = nullptr;
    delete this;
}

void SliderPropForwarder::OnListenedPropertyChanged(void* peFrom, const void* ppi, int, void*, void*) {
    if (target && ppi && g_dui.SliderThumbPosProp && ppi == g_dui.SliderThumbPosProp()) {
        target->ApplySliderChange(peFrom);
    }
}

void SettingsFlyoutListener::FlushDeferredFlyoutReleases(bool forceAll) {
    std::vector<IUnknown*> toRelease;
    ULONGLONG nextDueMs = 0;
    const ULONGLONG now = GetTickCount64();

    AcquireSRWLockExclusive(&deferredFlyoutLock);
    auto it = deferredFlyoutReleases.begin();
    while (it != deferredFlyoutReleases.end()) {
        if (forceAll || now >= it->second) {
            toRelease.push_back(it->first);
            it = deferredFlyoutReleases.erase(it);
        } else {
            const ULONGLONG rem = it->second - now;
            if (nextDueMs == 0 || rem < nextDueMs) {
                nextDueMs = rem;
            }
            ++it;
        }
    }
    ReleaseSRWLockExclusive(&deferredFlyoutLock);

    if (!forceAll && settingsDuiHwnd && IsWindow(settingsDuiHwnd)) {
        if (nextDueMs > 0) {
            const UINT nextTimerMs = static_cast<UINT>(
                std::min<ULONGLONG>(nextDueMs + 20ULL, 1000ULL));
            SetTimer(settingsDuiHwnd, kTimerDeferredFlyoutRelease, nextTimerMs, nullptr);
        } else {
            KillTimer(settingsDuiHwnd, kTimerDeferredFlyoutRelease);
        }
    }

    for (IUnknown* fly : toRelease) {
        if (fly) {
            fly->Release();
        }
    }
}

void SettingsFlyoutListener::CloseChainedFlyout(bool immediate) {
    if (chainedListener) {
        chainedListener->CancelPendingDismiss();
        chainedListener->owner = nullptr;
        chainedListener = nullptr;
    }
    activeChainedKind = 0;
    if (activeChainedFlyout) {
        IUnknown* fly = activeChainedFlyout;
        activeChainedFlyout = nullptr;
        bool dismissed = false;
        HWND h = QueryPopupExactHwnd(fly);
        if (h && IsWindow(h) && IsWindowVisible(h)) {
            DismissPopupWindow(fly);
            dismissed = true;
        }
        if (dismissed && !immediate &&
            settingsDuiHwnd && IsWindow(settingsDuiHwnd) &&
            !g_explorerDrain.IsUnloading()) {
            // Keep the CExplicitFlyout alive past CHidePopup (SB 19, 83ms) and
            // FlyoutAnimationTrait::GetHideAnimationDelay (332ms) so ~CPopupWindow
            // does not call DestroyWindow mid-fade.
            AcquireSRWLockExclusive(&deferredFlyoutLock);
            deferredFlyoutReleases.emplace_back(fly, GetTickCount64() + 360ULL);
            ReleaseSRWLockExclusive(&deferredFlyoutLock);
            if (SetTimer(settingsDuiHwnd, kTimerDeferredFlyoutRelease, 380u, nullptr) != 0) {
                return;
            }
            FlushDeferredFlyoutReleases(/*forceAll=*/true);
            return;
        }
        fly->Release();
    }
}

static LRESULT CALLBACK SettingsTileDragWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* self = reinterpret_cast<SettingsFlyoutListener*>(GetPropW(hwnd, L"CharmTraySettingsDrag"));
    if (!self || !self->origSettingsDuiWndProc) {
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
    WNDPROC orig = self->origSettingsDuiWndProc;
    if (msg == WM_TIMER && wParam == SettingsFlyoutListener::kTimerDeferredFlyoutRelease) {
        self->FlushDeferredFlyoutReleases(/*forceAll=*/false);
        return 0;
    }
    if (msg == kWmSettingsLiveVolumeChanged) {
        if (!g_explorerDrain.IsUnloading()) {
            self->RefreshTiles();
            if (self->activeChainedKind == 1 && self->chainedListener) {
                self->chainedListener->SyncFromExternalVolume();
            }
        }
        return 0;
    }
    if (msg == WM_LBUTTONDOWN) {
        POINT ptScreen{
            static_cast<int>(static_cast<short>(LOWORD(lParam))),
            static_cast<int>(static_cast<short>(HIWORD(lParam)))
        };
        ClientToScreen(hwnd, &ptScreen);
        HWND hwndOwner = nullptr;
        RECT rcClient{}, rcScreen{};
        if (self->GetTileClientAndScreenRect(L"ctTileVolume", hwndOwner, rcClient, rcScreen) &&
            PtInRect(&rcScreen, ptScreen)) {
            self->OpenChainedVolBrtFlyout(true, true, ptScreen.y);
            return 0;
        }
        if (self->GetTileClientAndScreenRect(L"ctTileScreen", hwndOwner, rcClient, rcScreen) &&
            PtInRect(&rcScreen, ptScreen)) {
            int brt = 50;
            bool brtAvail = false;
            const bool canDragSlider = GetBrightnessState(brt, brtAvail) && brtAvail;
            self->OpenChainedVolBrtFlyout(false, canDragSlider, ptScreen.y);
            return 0;
        }
    } else if (msg == WM_NCDESTROY) {
        KillTimer(hwnd, SettingsFlyoutListener::kTimerDeferredFlyoutRelease);
        self->UnregisterAudioVolumeCallback();
        RemovePropW(hwnd, L"CharmTraySettingsDrag");
        SetWindowLongPtrW(hwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(orig));
        self->settingsDuiHwnd = nullptr;
        self->origSettingsDuiWndProc = nullptr;
        self->FlushDeferredFlyoutReleases(/*forceAll=*/true);
    }
    return CallWindowProcW(orig, hwnd, msg, wParam, lParam);
}

void SettingsFlyoutListener::RegisterAudioVolumeCallback() {
    if (audioEndpointVol || !settingsDuiHwnd || !IsWindow(settingsDuiHwnd)) return;
    IMMDeviceEnumerator* pEnum = nullptr;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(&pEnum))) || !pEnum) {
        return;
    }
    IMMDevice* pDev = nullptr;
    HRESULT hr = pEnum->GetDefaultAudioEndpoint(eRender, eConsole, &pDev);
    pEnum->Release();
    if (FAILED(hr) || !pDev) return;
    IAudioEndpointVolume* pVol = nullptr;
    hr = pDev->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&pVol));
    pDev->Release();
    if (FAILED(hr) || !pVol) return;
    auto* cb = new SettingsAudioVolumeCallback(settingsDuiHwnd);
    if (SUCCEEDED(pVol->RegisterControlChangeNotify(cb))) {
        audioEndpointVol = pVol;
        audioVolCb = cb;
    } else {
        cb->DetachTarget();
        cb->Release();
        pVol->Release();
    }
}

void SettingsFlyoutListener::UnregisterAudioVolumeCallback() {
    if (audioVolCb) {
        audioVolCb->DetachTarget();
    }
    if (audioEndpointVol && audioVolCb) {
        audioEndpointVol->UnregisterControlChangeNotify(audioVolCb);
    }
    if (audioVolCb) {
        audioVolCb->Release();
        audioVolCb = nullptr;
    }
    if (audioEndpointVol) {
        audioEndpointVol->Release();
        audioEndpointVol = nullptr;
    }
}

void SettingsFlyoutListener::AttachTileDragSubclass() {
    HWND hwndOuter = QueryPopupExactHwnd(popupWindow);
    HWND hwndDui = FindDirectUiChildHwnd(hwndOuter);
    if (!hwndDui || !IsWindow(hwndDui)) return;
    if (settingsDuiHwnd == hwndDui && origSettingsDuiWndProc) {
        RegisterAudioVolumeCallback();
        return;
    }
    DetachTileDragSubclass();
    if (SetPropW(hwndDui, L"CharmTraySettingsDrag", this)) {
        origSettingsDuiWndProc = reinterpret_cast<WNDPROC>(
            SetWindowLongPtrW(hwndDui, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&SettingsTileDragWndProc)));
        if (origSettingsDuiWndProc) {
            settingsDuiHwnd = hwndDui;
            RegisterAudioVolumeCallback();
        } else {
            RemovePropW(hwndDui, L"CharmTraySettingsDrag");
        }
    }
}

void SettingsFlyoutListener::DetachTileDragSubclass() {
    UnregisterAudioVolumeCallback();
    if (settingsDuiHwnd && IsWindow(settingsDuiHwnd) && origSettingsDuiWndProc) {
        KillTimer(settingsDuiHwnd, kTimerDeferredFlyoutRelease);
        RemovePropW(settingsDuiHwnd, L"CharmTraySettingsDrag");
        if (reinterpret_cast<WNDPROC>(GetWindowLongPtrW(settingsDuiHwnd, GWLP_WNDPROC)) == &SettingsTileDragWndProc) {
            SetWindowLongPtrW(settingsDuiHwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(origSettingsDuiWndProc));
        }
    }
    settingsDuiHwnd = nullptr;
    origSettingsDuiWndProc = nullptr;
    FlushDeferredFlyoutReleases(/*forceAll=*/true);
}

void SettingsFlyoutListener::OpenChainedVolBrtFlyout(bool isVolume, bool startDrag, int dragStartScreenY) {
    const int wantKind = isVolume ? 1 : 2;
    if (activeChainedKind == wantKind && activeChainedFlyout) {
        HWND h = QueryPopupExactHwnd(activeChainedFlyout);
        if (h && IsWindow(h) && IsWindowVisible(h)) {
            CloseChainedFlyout();
            return;
        }
    }
    CloseChainedFlyout();

    int curVal = 50;
    bool muted = false;
    bool rotSupported = false, rotLocked = false, rotCanToggle = false;
    DWORD arRaw = 0;
    bool brtAvail = false;
    if (isVolume) {
        if (!GetMasterVolume(curVal, muted)) return;
    } else {
        GetAutoRotationLockState(rotSupported, rotLocked, rotCanToggle, arRaw);
        GetBrightnessState(curVal, brtAvail);
        if (!rotSupported && !brtAvail) return;
    }

    const bool hasTopButton = isVolume || rotSupported;
    const bool hasSlider = isVolume || brtAvail;

    HWND hwndSettings = nullptr;
    RECT rcTileClient{}, rcTileScreen{};
    if (!GetTileClientAndScreenRect(isVolume ? L"ctTileVolume" : L"ctTileScreen",
                                    hwndSettings, rcTileClient, rcTileScreen)) {
        return;
    }

    // Resolve authentic Immersive Light color tokens (or High Contrast system colors),
    // matching Windows 8.1 UIFILE #5704 vol_brt_flyout / vol_brt_flyout_styles 1:1.
    const bool hc = IsHighContrastActive();
    const std::wstring cBg = hc
        ? ArgbStr(GetSysColor(COLOR_WINDOW), 0xFF)
        : ImmersiveArgbStr(GetImmersiveColorByName(L"ImmersiveLightBackground", 0xFFFFFFFFu));
    const std::wstring cDiv = hc
        ? ArgbStr(GetSysColor(COLOR_GRAYTEXT), 0xFF)
        : ImmersiveArgbStr(GetImmersiveColorByName(L"ImmersiveLightDivider", 0xFFD1D1D1u));
    const std::wstring cBtnBgRest = hc
        ? L"argb(0,0,0,0)"
        : ImmersiveArgbStr(GetImmersiveColorByName(L"ImmersiveControlLightAppButtonBackgroundRest", 0x00000000u));
    const std::wstring cBtnBgHover = hc
        ? ArgbStr(GetSysColor(COLOR_HIGHLIGHT), 0xFF)
        : ImmersiveArgbStr(GetImmersiveColorByName(L"ImmersiveControlLightAppButtonBackgroundHover", 0x1A000000u));
    const std::wstring cBtnFgRest = hc
        ? ArgbStr(GetSysColor(COLOR_WINDOWTEXT), 0xFF)
        : ImmersiveArgbStr(GetImmersiveColorByName(L"ImmersiveControlLightAppButtonTextRest", 0xFF000000u));
    const std::wstring cBtnFgHover = hc
        ? ArgbStr(GetSysColor(COLOR_HIGHLIGHTTEXT), 0xFF)
        : ImmersiveArgbStr(GetImmersiveColorByName(L"ImmersiveControlLightAppButtonTextHover", 0xFF000000u));
    const std::wstring cBtnFgDis = hc
        ? ArgbStr(GetSysColor(COLOR_GRAYTEXT), 0xFF)
        : ImmersiveArgbStr(GetImmersiveColorByName(L"ImmersiveControlLightAppButtonTextDisabled", 0x66000000u));

    // Exact Windows 8.1 UIFILE #5704 heights:
    //   button + divider + slider: 10 + 34 + 10 + 1 + 10 + 175 + 10 = 250rp
    //   slider only:               10 + 175 + 10 = 195rp
    //   button only:               10 + 34 + 10 = 54rp
    // Note: CExplicitFlyout draws the outer 2rp border natively (do not duplicate borderthickness).
    const int flyHeightRp = (hasTopButton && hasSlider) ? 250 : (hasSlider ? 195 : 54);

    std::wstring xml;
    xml += L"<duixml>";
    xml += L"<Element resid=\"vol_brt_root\" sheet=\"vol_brt_flyout_styles\" layout=\"borderlayout()\" width=\"66rp\" height=\"" +
           std::to_wstring(flyHeightRp) +
           L"rp\" padding=\"rect(10rp,10rp,10rp,10rp)\" background=\"" + cBg + L"\">";
    if (hasTopButton) {
        xml += L"  <TouchButton id=\"atom(idFlyoutButton)\" class=\"VolScrButtonClass\" layoutpos=\"top\" width=\"46rp\" height=\"34rp\" margin=\"rect(0rp,0rp,0rp," +
               std::wstring(hasSlider ? L"10rp" : L"0rp") +
               L")\" background=\"" + cBtnBgRest + L"\" foreground=\"" + cBtnFgRest +
               L"\" font=\"20pt;Normal;None;Segoe MDL2 Assets\" contentalign=\"middlecenter\" padding=\"rect(6rp,1rp,6rp,1rp)\" borderthickness=\"rect(0rp,0rp,0rp,0rp)\" accessible=\"true\" accrole=\"pushbutton\" active=\"mouse|keyboard|pointer\"/>";
    }
    if (hasTopButton && hasSlider) {
        xml += L"  <Element id=\"atom(idFlyoutDivider)\" layoutpos=\"top\" height=\"1rp\" margin=\"rect(0rp,0rp,0rp,10rp)\" background=\"" + cDiv + L"\"/>";
    }
    if (hasSlider) {
        // Exact Windows 8.1 UIFILE #5704 TouchSlider padding="rect(16rp,5rp,0rp,5rp)" overrides
        // dui70 ImmersiveStyles Light default padding so the vertical track sits dead-center.
        xml += L"  <TouchSlider id=\"atom(idFlyoutSlider)\" IsVertical=\"true\" layoutpos=\"top\" width=\"46rp\" height=\"175rp\" padding=\"rect(16rp,5rp,0rp,5rp)\"" +
               std::wstring(isVolume ? L" tooltip=\"true\"" : L"") +
               L" accessible=\"true\" accrole=\"slider\" active=\"mouse|keyboard|pointer\"/>";
    }
    xml += L"</Element>";
    xml += L"<stylesheets>";
    xml += L"  <style resid=\"vol_brt_flyout_styles\" base=\"ressheet(ImmersiveStyles, library(dui70.dll), Light)\">";
    xml += L"    <if class=\"VolScrButtonClass\">";
    xml += L"      <TouchButton background=\"" + cBtnBgRest + L"\" foreground=\"" + cBtnFgRest +
           L"\" font=\"20pt;Normal;None;Segoe MDL2 Assets\" contentalign=\"middlecenter\" padding=\"rect(6rp,1rp,6rp,1rp)\" borderthickness=\"rect(0rp,0rp,0rp,0rp)\"/>";
    xml += L"      <if mousefocused=\"true\"><TouchButton background=\"" + cBtnBgHover + L"\" foreground=\"" + cBtnFgHover + L"\"/></if>";
    xml += L"      <if enabled=\"false\"><TouchButton foreground=\"" + cBtnFgDis + L"\"/></if>";
    xml += L"    </if>";
    xml += L"  </style>";
    xml += L"</stylesheets>";
    xml += L"</duixml>";

    void* flyRoot = CreateDuiFragmentInto(nullptr, xml, L"vol_brt_root");
    if (!flyRoot) {
        ModLog(L"OpenChainedVolBrtFlyout(%d): failed to create DUIXML element", isVolume ? 1 : 0);
        return;
    }

    void* topBtn = hasTopButton ? g_dui.ElemFindDescendent(flyRoot, g_dui.StrToID(L"idFlyoutButton")) : nullptr;
    void* sl = hasSlider ? g_dui.ElemFindDescendent(flyRoot, g_dui.StrToID(L"idFlyoutSlider")) : nullptr;
    if (sl) {
        if (g_dui.SliderSetRespectLangDir) g_dui.SliderSetRespectLangDir(sl, true);
        if (g_dui.SliderFireOnRelease) g_dui.SliderFireOnRelease(sl);
        if (g_dui.SliderSetContinuous) g_dui.SliderSetContinuous(sl, true);
        if (g_dui.SliderSetIsContinuous) g_dui.SliderSetIsContinuous(sl, true);
        const int sliderMax = isVolume ? 101 : 100;
        if (g_dui.SliderSetRange) g_dui.SliderSetRange(sl, 0, sliderMax);
        if (g_dui.SliderSetStepCount) g_dui.SliderSetStepCount(sl, sliderMax);
        if (g_dui.SliderSetRespondToScroll) g_dui.SliderSetRespondToScroll(sl, true);
        if (isVolume) {
            if (g_dui.SliderUseFixedTooltipOffset) g_dui.SliderUseFixedTooltipOffset(sl);
            if (g_dui.ElemSetAccName) g_dui.ElemSetAccName(sl, L"Volume");
        } else {
            if (g_dui.SliderRemoveRichDuiTooltip) g_dui.SliderRemoveRichDuiTooltip(sl);
            if (g_dui.ElemSetAccName) g_dui.ElemSetAccName(sl, L"Brightness");
        }
    }

    auto* fl = new VolBrtFlyoutListener();
    fl->owner = this;
    fl->ownerAlive = selfAlive;
    fl->flyoutRoot = flyRoot;
    fl->muteBtn = topBtn;
    fl->sliderEl = sl;
    fl->isVolume = isVolume;
    fl->hasTopButton = hasTopButton;
    fl->hasSlider = hasSlider;
    fl->hostDpi = static_cast<int>(GetHostDpi());
    fl->suppressSliderCallback = true;
    const int initSliderVal = isVolume ? ((muted && curVal == 0) ? 0 : (curVal + 1)) : curVal;
    if (sl && g_dui.SliderSetValue) g_dui.SliderSetValue(sl, initSliderVal, false);
    if (isVolume) {
        fl->SyncVolumeUi(curVal, muted);
    } else {
        fl->SyncScreenRotationUi();
        fl->SyncSliderFillColor(false);
        if (sl && g_dui.ElemSetAccValue) {
            const int accPct = ((curVal + 5) / 10) * 10;
            std::wstring valStr = std::to_wstring(accPct);
            g_dui.ElemSetAccValue(sl, valStr.c_str());
        }
    }
    fl->suppressSliderCallback = false;
    g_dui.ElemAddListener(flyRoot, fl);

    // Exact Windows 8.1 twinui!CalcFlyoutPopupPosition (0x180557edc) screen positioning
    const int dpi = static_cast<int>(GetHostDpi());
    const int flyW = MulDiv(66, dpi, 96);
    const int flyH = MulDiv(flyHeightRp, dpi, 96);
    const int xAdj = MulDiv(4, dpi, 96);
    const int yAdj = MulDiv(7, dpi, 96);
    const int tileCx = (rcTileScreen.left + rcTileScreen.right) / 2;
    const int tileCy = (rcTileScreen.top + rcTileScreen.bottom) / 2;

    const bool isRtl = (rootPanel && g_dui.ElemIsRTL) ? g_dui.ElemIsRTL(rootPanel) : false;
    POINT ptScreen{};
    ptScreen.x = isRtl ? (tileCx + (flyW + xAdj) / 2 - flyW) : (tileCx - (flyW + xAdj) / 2);
    if (hasSlider) {
        const int padBot = MulDiv(10, dpi, 96);
        const int slPadTop = MulDiv(5, dpi, 96);
        const int slPadBot = MulDiv(5, dpi, 96);
        const int slH = MulDiv(175, dpi, 96);
        const int trackH = std::max(1, slH - slPadTop - slPadBot - 11);
        const float ratio = isVolume ? (static_cast<float>(initSliderVal) / 101.0f) : (static_cast<float>(curVal) / 100.0f);
        const int thumbOff = static_cast<int>(static_cast<float>(trackH) * ratio);
        ptScreen.y = tileCy - (flyH - padBot - slPadBot - thumbOff + yAdj);
    } else {
        ptScreen.y = rcTileScreen.top - flyH - MulDiv(8, dpi, 96);
    }

    HMONITOR hMon = MonitorFromPoint(POINT{tileCx, tileCy}, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (GetMonitorInfoW(hMon, &mi)) {
        if (ptScreen.x < mi.rcWork.left + 4) ptScreen.x = mi.rcWork.left + 4;
        if (ptScreen.x + flyW > mi.rcWork.right - 4) ptScreen.x = mi.rcWork.right - flyW - 4;
        if (ptScreen.y < mi.rcWork.top + 4) ptScreen.y = mi.rcWork.top + 4;
        if (ptScreen.y + flyH > mi.rcWork.bottom - 4) ptScreen.y = mi.rcWork.bottom - flyH - 4;
    }

    IUnknown* pFactory = nullptr;
    bool hasWin10Factory = true;
    if (!CreatePopupWindowFactory(&pFactory, hasWin10Factory) || !pFactory) {
        g_dui.ElemDestroy(flyRoot, false);
        return;
    }

    // CPopupWindowFactory::CreateExplicitlyPositionedFlyout(HWND hwndOwner, const POINT& ptLocation, IPopupWindow** ppPopupWindow)
    // is vtable[8] (+0x40), verified from Windows.UI.Immersive.dll & twinui_9600!CWidgetController::CreateFlyout.
    auto** fvt = *reinterpret_cast<void***>(pFactory);
    using FnCreateExplicitFlyout = HRESULT(STDMETHODCALLTYPE*)(void*, HWND, const POINT*, IUnknown**);
    IUnknown* pChained = nullptr;
    HRESULT hr = reinterpret_cast<FnCreateExplicitFlyout>(fvt[8])(pFactory, hwndSettings, &ptScreen, &pChained);
    pFactory->Release();
    if (FAILED(hr) || !pChained) {
        LogHResult(L"CPopupWindowFactory::CreateExplicitlyPositionedFlyout", hr);
        g_dui.ElemDestroy(flyRoot, false);
        return;
    }

    auto** pvt = *reinterpret_cast<void***>(pChained);
    using FnShowPopup = HRESULT(STDMETHODCALLTYPE*)(void*);
    int setDuiSlot = 43;
    hr = SetPopupDuiContent(pChained, flyRoot, &setDuiSlot);
    if (FAILED(hr)) {
        LogHResult(L"CExplicitFlyout::SetDUIContent", hr);
        pChained->Release();
        g_dui.ElemDestroy(flyRoot, false);
        return;
    }

    // Windows 10 and Windows 11 shrunk UIFILE #8701 (FlyoutStyle) borderthickness from Win8.1's
    // 2rp to 1rp while keeping ExplicitPositionTrait::MinSize at 70rp (0x46), widening the inner
    // content from 66rp to 68rp and shifting the left-padded TouchSlider 1.5px left of center.
    // Restore Atom(Popup)'s Win8.1 2rp border before Show() when already parented.
    bool restoredPopupBorder = false;
    if (hasWin10Factory && g_dui.ElemGetParent && g_dui.ElemGetID && g_dui.ElemSetBorderThickness) {
        const ATOM idPopup = g_dui.StrToID(L"Popup");
        void* anc = g_dui.ElemGetParent(flyRoot);
        for (int depth = 0; anc && depth < 8; ++depth) {
            if (g_dui.ElemGetID(anc) == idPopup) {
                const int b2 = MulDiv(2, dpi, 96);
                if (SUCCEEDED(g_dui.ElemSetBorderThickness(anc, b2, b2, b2, b2))) {
                    restoredPopupBorder = true;
                }
                break;
            }
            anc = g_dui.ElemGetParent(anc);
        }
    }

    // Listen for ThumbPositionProp directly on TouchSlider via a lifetime-linked forwarder
    if (sl) {
        auto* fwd = new SliderPropForwarder(fl);
        fl->propForwarder = fwd;
        g_dui.ElemAddListener(sl, fwd);
    }

    hr = reinterpret_cast<FnShowPopup>(pvt[34])(pChained);
    if (FAILED(hr)) {
        LogHResult(L"CExplicitFlyout::Show", hr);
        pChained->Release();
        return;
    }

    // Fallback when CExplicitFlyout deferred parenting until Show(): if Win11 stretched
    // vol_brt_root beyond 66rp (e.g. 68rp inside 1rp border), offset TouchSlider left padding
    // by half the extra width so the 11px track stays centered under the top button & tile icon.
    int actualFlyW = g_dui.ElemGetWidth ? g_dui.ElemGetWidth(flyRoot) : -1;
    if (!restoredPopupBorder && sl && g_dui.ElemSetPadding && actualFlyW > 0) {
        const int targetW = MulDiv(66, dpi, 96);
        if (actualFlyW > targetW) {
            const int extraLeft = (actualFlyW - targetW) / 2;
            const int slPadL = MulDiv(16, dpi, 96) + extraLeft;
            const int slPadY = MulDiv(5, dpi, 96);
            g_dui.ElemSetPadding(sl, slPadL, slPadY, 0, slPadY);
        }
    }

    HWND hwndChained = QueryPopupExactHwnd(pChained);
    HWND hwndDragTarget = nullptr;
    if (hwndChained && IsWindow(hwndChained)) {
        hwndDragTarget = FindDirectUiChildHwnd(hwndChained);
        fl->AttachWindowSubclass(hwndDragTarget);
        if (GetWindowCloakedState(hwndChained) > 0) {
            ForceUncloakTree(hwndChained);
        }
        InvalidateRect(hwndChained, nullptr, TRUE);
    }

    if (g_dui.ElemSetKeyFocus) {
        if (sl) g_dui.ElemSetKeyFocus(sl);
        else if (topBtn) g_dui.ElemSetKeyFocus(topBtn);
    }

    activeChainedFlyout = pChained;
    chainedListener = fl;
    activeChainedKind = wantKind;
    if (startDrag && hasSlider && fl->chainedHwnd) {
        fl->BeginExternalDrag(dragStartScreenY);
    }
    wchar_t targetCls[64]{};
    if (hwndDragTarget) GetClassNameW(hwndDragTarget, targetCls, ARRAYSIZE(targetCls));
    ModLog(L"OpenChainedVolBrtFlyout(%ls): shown CExplicitFlyout=%p outer=%p dragTarget=%p(%ls) hasBtn=%d hasSl=%d startDrag=%d setDuiSlot=%d border2rp=%d flyW=%d at (%ld,%ld) val=%d",
           isVolume ? L"Volume" : L"Screen", pChained, hwndChained, hwndDragTarget, targetCls,
           hasTopButton ? 1 : 0, hasSlider ? 1 : 0, startDrag ? 1 : 0,
           setDuiSlot, restoredPopupBorder ? 1 : 0, actualFlyW, ptScreen.x, ptScreen.y, curVal);
}

static SRWLOCK g_settingsListenersLock = SRWLOCK_INIT;
static std::vector<std::pair<void*, SettingsFlyoutListener*>> g_settingsListeners;

void RegisterSettingsListener(void* pSettingsUI, SettingsFlyoutListener* listener) {
    AcquireSRWLockExclusive(&g_settingsListenersLock);
    g_settingsListeners.push_back({pSettingsUI, listener});
    ReleaseSRWLockExclusive(&g_settingsListenersLock);
}

void UnregisterSettingsListener(SettingsFlyoutListener* listener) {
    AcquireSRWLockExclusive(&g_settingsListenersLock);
    g_settingsListeners.erase(
        std::remove_if(g_settingsListeners.begin(), g_settingsListeners.end(),
                       [listener](const auto& kv) { return kv.second == listener; }),
        g_settingsListeners.end());
    ReleaseSRWLockExclusive(&g_settingsListenersLock);
}

IUnknown* FindTrackedSettingsPopupWindow(void* pSettingsUI) {
    IUnknown* popup = nullptr;
    AcquireSRWLockShared(&g_settingsListenersLock);
    for (const auto& kv : g_settingsListeners) {
        if (kv.first == pSettingsUI && kv.second) {
            popup = kv.second->popupWindow;
            break;
        }
    }
    ReleaseSRWLockShared(&g_settingsListenersLock);
    return popup;
}

void RefreshSettingsSixPackOnShow(void* pSettingsUI) {
    SettingsFlyoutListener* found = nullptr;
    AcquireSRWLockShared(&g_settingsListenersLock);
    for (const auto& kv : g_settingsListeners) {
        if (kv.first == pSettingsUI) {
            found = kv.second;
            break;
        }
    }
    ReleaseSRWLockShared(&g_settingsListenersLock);
    if (found) {
        found->CloseChainedFlyout();
        found->RefreshTiles();
    }
}

void NativeNetworksPaneListener::ReturnToSettings() {
    ResetSettingsViewFromNetworks(settingsUI, this);
    if (settingsOwner) {
        settingsOwner->RefreshTiles();
    }
}

void SettingsFlyoutListener::OnListenerDetach(void*) {
    selfAlive->store(nullptr, std::memory_order_release);
    DetachTileDragSubclass();
    UnregisterSettingsListener(this);
    CloseChainedFlyout(/*immediate=*/true);
    FlushDeferredFlyoutReleases(/*forceAll=*/true);
    CloseShutdownFlyout();
    if (inputSwitch) {
        inputSwitch->ForceHide();
        inputSwitch->Release();
        inputSwitch = nullptr;
    }
    delete this;
}

void InjectSettingsSixPack(void* pSettingsUI, void* pRawPopupWindow, SettingsAppContext appCtx) {
    if (!pSettingsUI || !g_dui.Load()) return;
    if (g_dui.ElemFindDescendent(pSettingsUI, g_dui.StrToID(L"ctRestoredSystemPane"))) return;

    auto* pPopupWindow = reinterpret_cast<IUnknown*>(pRawPopupWindow);
    bool hasNativeSettingsBtn = (g_pSettingsButtonCreate != nullptr);
    DWORD divCol = GetImmersiveColorByName(L"ImmersiveSaturatedDivider", 0x48FFFFFF);
    std::wstring divStr = ArgbStr(divCol, 0x48);

    void* oldSysPane = g_dui.ElemFindDescendent(pSettingsUI, g_dui.StrToID(L"eSystemPane"));
    if (oldSysPane && g_dui.ElemSetLayoutPos) g_dui.ElemSetLayoutPos(oldSysPane, -3);

    int nativeBtnsCreated = 0;

    if (appCtx != SettingsAppContext::UwpApp) {
        // Populate native eApplicationPaneData directly (identical to Windows 8.1 SettingsController
        // for Desktop, Start, and Apps contexts).
        void* appPaneData = g_dui.ElemFindDescendent(pSettingsUI, g_dui.StrToID(L"eApplicationPaneData"));
        void* appName = g_dui.ElemFindDescendent(pSettingsUI, g_dui.StrToID(L"eApplicationName"));
        void* appPub = g_dui.ElemFindDescendent(pSettingsUI, g_dui.StrToID(L"eApplicationPublisher"));
        void* appErr = g_dui.ElemFindDescendent(pSettingsUI, g_dui.StrToID(L"eApplicationErrorText"));
        void* btnSection = g_dui.ElemFindDescendent(pSettingsUI, g_dui.StrToID(L"eApplicationButtonsSection"));
        void* emptyPane = g_dui.ElemFindDescendent(pSettingsUI, g_dui.StrToID(L"eApplicationPaneEmpty"));
        void* progPane = g_dui.ElemFindDescendent(pSettingsUI, g_dui.StrToID(L"eApplicationPaneProgress"));

        std::wstring headerText;
        if (appCtx == SettingsAppContext::StartScreen) {
            headerText = LoadStartSettingsResStr(5611, L"Start");
        } else if (appCtx == SettingsAppContext::AppsView) {
            headerText = LoadStartSettingsResStr(5612, L"Apps");
        } else {
            headerText = L"Desktop";
        }
        if (appName && g_dui.ElemSetContentString) {
            g_dui.ElemSetContentString(appName, headerText.c_str());
            if (g_dui.ElemSetLayoutPos) g_dui.ElemSetLayoutPos(appName, 1);
        }
        if (appPub && g_dui.ElemSetLayoutPos) g_dui.ElemSetLayoutPos(appPub, -3);
        if (appErr && g_dui.ElemSetLayoutPos) g_dui.ElemSetLayoutPos(appErr, -3);
        if (emptyPane && g_dui.ElemSetLayoutPos) g_dui.ElemSetLayoutPos(emptyPane, -3);
        if (progPane && g_dui.ElemSetLayoutPos) g_dui.ElemSetLayoutPos(progPane, -3);
        if (appPaneData && g_dui.ElemSetLayoutPos) g_dui.ElemSetLayoutPos(appPaneData, 4);

        if (btnSection && hasNativeSettingsBtn && g_dui.ElemAdd) {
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
            if (appCtx == SettingsAppContext::StartScreen || appCtx == SettingsAppContext::AppsView) {
                // Exact Windows 8.1 CSettingsWidgetFactory::GetApplicationCommands order for Start/Apps:
                //   1. Personalize (resId 5714)
                //   2. Tiles       (resId 5713)
                //   3. Help        (resId 5712)
                auto* startListener = new StartAppSettingsListener();
                startListener->popupWindow = pPopupWindow;
                startListener->appNameEl = appName;
                startListener->isAppsView = (appCtx == SettingsAppContext::AppsView);
                std::wstring lblPersonalize = LoadStartSettingsResStr(5714, L"Personalize");
                std::wstring lblTiles = LoadStartSettingsResStr(5713, L"Tiles");
                std::wstring lblHelp = LoadStartSettingsResStr(5712, L"Help");
                addNativeBtn(lblPersonalize.c_str(), startListener->btnPersonalize);
                addNativeBtn(lblTiles.c_str(), startListener->btnTiles);
                addNativeBtn(lblHelp.c_str(), startListener->btnHelp);
                g_dui.ElemAddListener(btnSection, startListener);
            } else {
                auto* deskListener = new DesktopAppSettingsListener();
                deskListener->popupWindow = pPopupWindow;
                addNativeBtn(L"Control Panel", deskListener->btnControlPanel);
                addNativeBtn(L"Personalization", deskListener->btnPersonalization);
                addNativeBtn(IsWindowsServerHost() ? L"Server info" : L"PC info", deskListener->btnPcInfo);
                addNativeBtn(L"Help", deskListener->btnHelp);
                g_dui.ElemAddListener(btnSection, deskListener);
            }
        }
    }

    std::wstring xml;
    xml += L"<duixml>";
    xml += L"<Element resid=\"ctSystemPane\" id=\"atom(ctRestoredSystemPane)\" layoutpos=\"bottom\" height=\"283rp\" layout=\"borderlayout()\" behaviors=\"PVL::AnimationTrap();PVL::EnsureLayered()\">";
    xml += L"  <Element layoutpos=\"top\" height=\"1rp\" padding=\"rect(40rp,0rp,40rp,0rp)\" layout=\"borderlayout()\"><Element layoutpos=\"client\" background=\"" + divStr + L"\"/></Element>";
    xml += L"  <Element layoutpos=\"top\" layout=\"gridlayout(-1,1)\" height=\"204rp\" padding=\"rect(0rp,14rp,0rp,10rp)\">";
    xml += L"    <Element layout=\"gridlayout(1,3)\" padding=\"rect(40rp,0rp,40rp,0rp)\">";
    xml += L"      <TouchButton id=\"atom(ctTileNetwork)\" sheet=\"ctWidgetStyle\" class=\"clSettingsWidget\" layout=\"verticalflowlayout(0,2,2,0)\" accessible=\"true\" accrole=\"pushbutton\" active=\"mouse|keyboard|pointer\">";
    xml += L"        <Element id=\"atom(ctNetIcon)\" class=\"clSettingsWidgetIcon\"/>";
    xml += L"        <RichText id=\"atom(ctNetStatus)\" class=\"clSettingsWidgetText\" content=\"Network\"/>";
    xml += L"      </TouchButton>";
    xml += L"      <TouchButton id=\"atom(ctTileVolume)\" sheet=\"ctWidgetStyle\" class=\"clSettingsWidget\" layout=\"verticalflowlayout(0,2,2,0)\" accessible=\"true\" accrole=\"pushbutton\" active=\"mouse|keyboard|pointer\">";
    xml += L"        <Element id=\"atom(ctVolIcon)\" class=\"clSettingsWidgetIcon\"/>";
    xml += L"        <RichText id=\"atom(ctVolText)\" class=\"clSettingsWidgetText\" content=\"Volume\"/>";
    xml += L"      </TouchButton>";
    xml += L"      <TouchButton id=\"atom(ctTileScreen)\" sheet=\"ctWidgetStyle\" class=\"clSettingsWidget\" layout=\"verticalflowlayout(0,2,2,0)\" accessible=\"true\" accrole=\"pushbutton\" active=\"mouse|keyboard|pointer\">";
    xml += L"        <Element id=\"atom(ctBrtIcon)\" class=\"clSettingsWidgetIcon\"/>";
    xml += L"        <RichText id=\"atom(ctBrtText)\" class=\"clSettingsWidgetText\" content=\"Brightness\"/>";
    xml += L"      </TouchButton>";
    xml += L"    </Element>";
    xml += L"    <Element layout=\"gridlayout(1,3)\" padding=\"rect(40rp,0rp,40rp,0rp)\">";
    xml += L"      <TouchButton id=\"atom(ctTileNotifications)\" sheet=\"ctWidgetStyle\" class=\"clSettingsWidget\" layout=\"verticalflowlayout(0,2,2,0)\" accessible=\"true\" accrole=\"pushbutton\" active=\"mouse|keyboard|pointer\">";
    xml += L"        <Element id=\"atom(ctNotifIcon)\" class=\"clSettingsWidgetIcon\"/>";
    xml += L"        <RichText id=\"atom(ctNotifText)\" class=\"clSettingsWidgetText\" content=\"Notifications\"/>";
    xml += L"      </TouchButton>";
    xml += L"      <TouchButton id=\"atom(ctTilePower)\" sheet=\"ctWidgetStyle\" class=\"clSettingsWidget\" layout=\"verticalflowlayout(0,2,2,0)\" accessible=\"true\" accrole=\"pushbutton\" active=\"mouse|keyboard|pointer\">";
    xml += L"        <Element id=\"atom(ctPowIcon)\" class=\"clSettingsWidgetIcon\"/>";
    xml += L"        <RichText id=\"atom(ctPowText)\" class=\"clSettingsWidgetText\" content=\"Power\"/>";
    xml += L"      </TouchButton>";
    xml += L"      <TouchButton id=\"atom(ctTileKeyboard)\" sheet=\"ctWidgetStyle\" class=\"clSettingsWidget\" layout=\"verticalflowlayout(0,2,2,0)\" accessible=\"true\" accrole=\"pushbutton\" active=\"mouse|keyboard|pointer\">";
    xml += L"        <Element id=\"atom(ctKbIconContainer)\" layout=\"verticalflowlayout(0,2,2,0)\">";
    xml += L"          <Element id=\"atom(ctKbIcon)\" class=\"clSettingsWidgetIcon\"/>";
    xml += L"          <RichText id=\"atom(ctKbIconLabel)\" class=\"clSettingsWidgetText\" content=\"Keyboard\"/>";
    xml += L"        </Element>";
    xml += L"        <Element id=\"atom(ctKbTextContainer)\" layoutpos=\"none\" layout=\"verticalflowlayout(0,2,2,0)\">";
    xml += L"          <RichText id=\"atom(ctKbCode)\" class=\"clSettingsWidgetIcon\" font=\"12pt;Bold;None;Segoe UI\" content=\"ENG\"/>";
    xml += L"          <RichText id=\"atom(ctKbName)\" class=\"clSettingsWidgetText\" content=\"Keyboard\"/>";
    xml += L"        </Element>";
    xml += L"      </TouchButton>";
    xml += L"    </Element>";
    xml += L"  </Element>";
    xml += L"  <Element id=\"atom(ctChangePcSection)\" layoutpos=\"top\" layout=\"borderlayout()\">";
    if (!hasNativeSettingsBtn) {
        xml += L"    <TouchButton id=\"atom(ctChangePcSettings)\" class=\"clSettingsButton\" layoutpos=\"top\" layout=\"borderlayout()\" accessible=\"true\" accrole=\"pushbutton\" active=\"keyboard|mouse|pointer|nosyncfocus\">";
        xml += L"      <RichText layoutpos=\"client\" class=\"clSettingsButtonText\" contentalign=\"middleright|endellipsis\" content=\"Change PC settings\"/>";
        xml += L"    </TouchButton>";
    }
    xml += L"  </Element>";
    xml += L"</Element>";
    xml += L"<stylesheets><style resid=\"ctWidgetStyle\" base=\"ressheet(ImmersiveSettingsStyles, library(twinui.dll), Styles)\">";
    xml += L"  <if custom=\"3\"><TouchButton background=\"ImmersiveSaturatedSettingCharmSystemPaneButtonSelected\"/></if>";
    xml += L"</style></stylesheets></duixml>";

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
                    // Exact Windows 8.1 SettingsUI::AddSystemSettingsButton (0x180138240):
                    // SetContentAlign(0x16 = middleright | endellipsis) + SetAccRole(0x2B = pushbutton)
                    if (g_dui.ElemSetAccRole) g_dui.ElemSetAccRole(btn, 0x2B);
                    void* txtEl = g_dui.ElemFindDescendent(btn, g_dui.StrToID(L"eSettingsButtonText"));
                    if (txtEl && g_dui.ElemSetContentAlign) {
                        g_dui.ElemSetContentAlign(txtEl, 0x16);
                    }
                }
            }
        }
    }

    auto* listener = new SettingsFlyoutListener();
    listener->settingsUI = pSettingsUI;
    listener->popupWindow = pPopupWindow;
    listener->rootPanel = panel;
    listener->btnChangePcSettings = chgBtnPtr;
    RegisterSettingsListener(pSettingsUI, listener);
    listener->RefreshTiles();
    g_dui.ElemAddListener(panel, listener);

    ModLog(L"SettingsUI::Initialize hook: injected genuine Win8.1 Settings six-pack (ctx=%d, nativeBtns=%d, popup=%p) into SettingsUI=%p",
           static_cast<int>(appCtx), nativeBtnsCreated, pPopupWindow, pSettingsUI);
}

// ---------------------------------------------------------------------------
// 2. DEVICES CHARM: Genuine <AnimatedTouchButton> Tiles -> CDevicesFlow & _ShowDevicesUIError
// ---------------------------------------------------------------------------
std::wstring LoadTwinUiResStr(HMODULE hTwinUi, UINT resId, const wchar_t* fallback) {
    if (hTwinUi) {
        wchar_t buf[256]{};
        int len = LoadStringW(hTwinUi, resId, buf, 256);
        if (len > 0 && buf[0] != L'\0') {
            return std::wstring(buf, static_cast<size_t>(len));
        }
    }
    return fallback ? std::wstring(fallback) : std::wstring();
}

bool ApplyAnimatedTouchButtonThemedIcon(HMODULE hTwinUi, void* btn, UINT primaryIconId, UINT hcIconId) {
    if (!btn || !hTwinUi) return false;
    if (g_pAnimatedTouchButtonSetThemedIcon && g_animTouchBtnIconOffset >= 0x140 && g_animTouchBtnIconOffset <= 0x200) {
        auto* base = reinterpret_cast<unsigned char*>(btn);
        *reinterpret_cast<DWORD*>(base + g_animTouchBtnIconOffset) = primaryIconId;
        *reinterpret_cast<DWORD*>(base + g_animTouchBtnIconOffset + 4) = hcIconId;
        if (SUCCEEDED(g_pAnimatedTouchButtonSetThemedIcon(btn))) {
            return true;
        }
    }

    // Direct comctl32!LoadIconWithScaleDown fallback matching AnimatedTouchButton::_SetThemedIcon 1:1
    void* iconEl = g_dui.ElemFindDescendent(btn, g_dui.StrToID(L"eIcon"));
    if (!iconEl || !g_dui.ValueCreateGraphicIcon || !g_dui.ElemContentProp || !g_dui.ElemSetValue) {
        return false;
    }
    bool useHc = false;
    HIGHCONTRASTW hc{};
    hc.cbSize = sizeof(hc);
    if (SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0) && (hc.dwFlags & HCF_HIGHCONTRASTON)) {
        useHc = true;
    }
    UINT dpi = 96;
    if (HMODULE hUser = GetModuleHandleW(L"user32.dll")) {
        using FnGetDpiForSystem = UINT(WINAPI*)();
        if (auto pDpi = reinterpret_cast<FnGetDpiForSystem>(GetProcAddress(hUser, "GetDpiForSystem"))) {
            UINT d = pDpi();
            if (d >= 96) dpi = d;
        }
    }
    int px = MulDiv(40, static_cast<int>(dpi), 96);
    HICON hIcon = nullptr;
    HMODULE hComctl = GetModuleHandleW(L"comctl32.dll");
    if (!hComctl) hComctl = LoadLibraryExW(L"comctl32.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (hComctl) {
        using FnLoadIconWithScaleDown = HRESULT(WINAPI*)(HINSTANCE, PCWSTR, int, int, HICON*);
        if (auto pLoad = reinterpret_cast<FnLoadIconWithScaleDown>(GetProcAddress(hComctl, "LoadIconWithScaleDown"))) {
            pLoad(hTwinUi, MAKEINTRESOURCEW(useHc ? hcIconId : primaryIconId), px, px, &hIcon);
        }
    }
    if (!hIcon) {
        hIcon = static_cast<HICON>(LoadImageW(
            hTwinUi, MAKEINTRESOURCEW(useHc ? hcIconId : primaryIconId),
            IMAGE_ICON, px, px, LR_DEFAULTCOLOR));
    }
    if (!hIcon) return false;

    void* pv = g_dui.ValueCreateGraphicIcon(hIcon, false, false, false);
    if (!pv) {
        DestroyIcon(hIcon);
        return false;
    }
    HRESULT hr = g_dui.ElemSetValue(iconEl, g_dui.ElemContentProp(), 1, pv);
    if (g_dui.ValueRelease) g_dui.ValueRelease(pv);
    return SUCCEEDED(hr);
}

class DevicesFlyoutListener : public IDuiElementListener {
public:
    DevicesFlyoutListener() {
        g_activeDuiListeners.fetch_add(1, std::memory_order_acq_rel);
    }
    ~DevicesFlyoutListener() override {
        g_activeDuiListeners.fetch_sub(1, std::memory_order_acq_rel);
    }
    void* deviceHierarchy = nullptr;
    HWND hwndProxy = nullptr;

    void OnListenerAttach(void*) override {}
    void OnListenerDetach(void*) override { delete this; }
    bool OnListenedPropertyChanging(void*, const void*, int, void*, void*) override { return true; }
    void OnListenedPropertyChanged(void*, const void*, int, void*, void*) override {}
    void OnListenedInput(void*, void*) override {}

    void OnListenedEvent(void*, DuiEvent* ev) override {
        if (!ev || !ev->peTarget) return;
        bool isClickDone = false;
        if (g_addrAnimTouchBtnClickDone || g_uidAnimTouchBtnClickDone.ptr) {
            isClickDone =
                (g_addrAnimTouchBtnClickDone && ev->uidType.ptr == g_addrAnimTouchBtnClickDone) ||
                (g_uidAnimTouchBtnClickDone.ptr && ev->uidType.ptr == g_uidAnimTouchBtnClickDone.ptr);
        } else {
            isClickDone = g_dui.IsClickEvent(ev);
        }
        if (!isClickDone) return;

        void* cur = ev->peTarget;
        ATOM id = 0;
        for (int d = 0; cur && d < 4 && !id; ++d) {
            id = g_dui.ElemGetID(cur);
            cur = g_dui.ElemGetParent ? g_dui.ElemGetParent(cur) : nullptr;
        }
        if (!id) return;

        // Native twinui.dll DeviceHierarchy::s_ProxyWndProc handles WM_USER + 2 (0x402):
        //   lParam = 1 -> CDevicesFlow PrintFlow
        //   lParam = 8 -> CDevicesFlow ProjectFlow -> LaunchDisplaySwitchUI
        constexpr UINT kWmShowDevicesFlow = WM_USER + 2;
        if (id == g_dui.StrToID(L"ePlayToView")) {
            if (g_pDeviceHierarchyShowError && deviceHierarchy) {
                HMODULE hTwinUi = GetModuleHandleW(L"twinui.dll");
                // DeviceHierarchy + 0x148 holds the source type passed to GenerateStringWithSourceTitle:
                //   0 = UWP / Immersive app (9534: "This app can't play to a device.")
                //   1 = Desktop, 2 = Win32 HWND, 3 = Start (9537: "You can only play from apps.")
                const DWORD srcType = *reinterpret_cast<const DWORD*>(
                    reinterpret_cast<const unsigned char*>(deviceHierarchy) + 0x148);
                const UINT errResId = (srcType == 0) ? 9534u : 9537u;
                const wchar_t* errFallback = (srcType == 0)
                    ? L"This app can\u2019t play to a device."
                    : L"You can only play from apps.";
                const std::wstring playTitle = LoadTwinUiResStr(hTwinUi, 9523, L"Play");
                const std::wstring errStr = LoadTwinUiResStr(hTwinUi, errResId, errFallback);

                // Win11 DeviceHierarchy::_CreateChainedPopupWindow hardcodes title resId 9525 ("Tap and send");
                // override it via DeviceHierarchy::_CreateChainedPopupWindow hook for this Play error call.
                const wchar_t* prevOverride = t_overrideDevicesChainedTitle;
                t_overrideDevicesChainedTitle = playTitle.c_str();
                HRESULT hr = g_pDeviceHierarchyShowError(
                    deviceHierarchy,
                    g_devShowErrorTwoParams
                        ? static_cast<uintptr_t>(9523u)
                        : reinterpret_cast<uintptr_t>(errStr.c_str()),
                    errStr.c_str());
                t_overrideDevicesChainedTitle = prevOverride;
                ModLog(L"DeviceHierarchy::_ShowDevicesUIError(Play, srcType=%lu, res=%u) -> hr=0x%08X",
                       srcType, errResId, static_cast<unsigned>(hr));
            }
            ev->fHandled = true;
        } else if (id == g_dui.StrToID(L"ePrintView")) {
            if (hwndProxy && IsWindow(hwndProxy)) {
                PostMessageW(hwndProxy, kWmShowDevicesFlow, 0, 1);
            }
            ev->fHandled = true;
        } else if (id == g_dui.StrToID(L"eProjectionView")) {
            if (hwndProxy && IsWindow(hwndProxy)) {
                PostMessageW(hwndProxy, kWmShowDevicesFlow, 0, 8);
            }
            ev->fHandled = true;
        }
    }
};

HWND FindDeviceHierarchyProxyHwnd(void* pDeviceHierarchy) {
    if (!pDeviceHierarchy) return nullptr;
    auto* base = reinterpret_cast<unsigned char*>(pDeviceHierarchy);
    // SHCreateWorkerWindowW stores pDeviceHierarchy in GetWindowLongPtrW(hwnd, 0).
    // Offset is +0x1C0 on Win10/11 x64 and +0x1B8 on Win8.1 x64.
    const size_t kCandidateOffsets[] = {0x1C0, 0x1B8, 0x1C8};
    for (size_t off : kCandidateOffsets) {
        HWND cand = *reinterpret_cast<HWND*>(base + off);
        if (cand && IsWindow(cand) &&
            reinterpret_cast<void*>(GetWindowLongPtrW(cand, 0)) == pDeviceHierarchy) {
            return cand;
        }
    }
    HWND fallback = *reinterpret_cast<HWND*>(base + 0x1C0);
    return (fallback && IsWindow(fallback)) ? fallback : nullptr;
}

// Share the existing refcounted DirectUI::Value* holding CStyleSheet* instead of calling
// Element::SetSheet(rawPtr). Element::SetSheet creates a brand-new owning Value* around
// the raw CStyleSheet* every time, causing multi-free heap corruption (0xc0000374) on close!
void ApplySharedSheetValueRecursive(void* elem, void* pvSheet) {
    if (!elem || !pvSheet || !g_dui.ElemSetValue || !g_dui.ElemSheetProp) return;
    g_dui.ElemSetValue(elem, g_dui.ElemSheetProp(), 1 /* PI_Local */, pvSheet);
    if (!g_dui.ElemGetChildren || !g_dui.ValueRelease) return;
    void* pVal = nullptr;
    void* arr = g_dui.ElemGetChildren(elem, &pVal);
    if (arr) {
        unsigned int header = *reinterpret_cast<unsigned int*>(arr);
        unsigned int count = header & 0x0FFFFFFFu;
        void** items = (header & 0x10000000u)
            ? *reinterpret_cast<void***>(reinterpret_cast<unsigned char*>(arr) + 8)
            : reinterpret_cast<void**>(reinterpret_cast<unsigned char*>(arr) + 8);
        for (unsigned int i = 0; i < count; ++i) {
            if (items[i]) ApplySharedSheetValueRecursive(items[i], pvSheet);
        }
    }
    if (pVal) g_dui.ValueRelease(pVal);
}

void InjectDevicesTiles(void* pDeviceHierarchy) {
    if (!pDeviceHierarchy || !g_dui.Load()) return;
    if (g_dui.ElemFindDescendent(pDeviceHierarchy, g_dui.StrToID(L"ePlayToView"))) return;

    if (g_pAnimatedTouchButtonRegister) {
        g_pAnimatedTouchButtonRegister();
    }

    void* tapElem = g_dui.ElemFindDescendent(pDeviceHierarchy, g_dui.StrToID(L"eTapToSendView"));
    void* container = (tapElem && g_dui.ElemGetParent)
        ? g_dui.ElemGetParent(tapElem)
        : g_dui.ElemFindDescendent(pDeviceHierarchy, g_dui.StrToID(L"eHierarchyMainView"));
    if (!container) container = pDeviceHierarchy;

    // Obtain an AddRef'd handle to the existing refcounted Value* wrapping the UIFILE #2501
    // DevicesUI StyleSheet (PI_Specified = 2 resolves inherited sheets and bumps refcount).
    void* pvDevicesSheet = nullptr;
    if (g_dui.ElemGetSheet && g_dui.ElemGetValue && g_dui.ElemSheetProp && g_dui.ValueRelease) {
        const void* ppiSheet = g_dui.ElemSheetProp();
        void* candidates[] = {tapElem, container, pDeviceHierarchy};
        for (void* src : candidates) {
            if (!src) continue;
            void* rawSheet = g_dui.ElemGetSheet(src);
            if (!rawSheet) continue;
            void* pv = g_dui.ElemGetValue(src, ppiSheet, 2 /* PI_Specified */, nullptr);
            if (!pv) continue;
            const int valType = (*reinterpret_cast<const int*>(pv)) & 0x3F;
            void* payload = *reinterpret_cast<void* const*>(reinterpret_cast<const unsigned char*>(pv) + 8);
            if (valType != 0 && payload == rawSheet) {
                pvDevicesSheet = pv;
                break;
            }
            g_dui.ValueRelease(pv);
        }
    }

    HWND hwndProxy = FindDeviceHierarchyProxyHwnd(pDeviceHierarchy);
    HMODULE hTwinUi = GetModuleHandleW(L"twinui.dll");

    // Genuine Windows 8.1 UIFILE #2501 duib bytecode structure (verified byte-for-byte from twinui_9600.dll):
    //   <AnimatedTouchButton id="atom(ePlayToView)" layoutpos="top" layout="borderlayout()" class="SystemButton"
    //                        accname="resstr(9523)" active="keyboard|mouse|pointer" behaviors="PVL::ImplicitAnimation()">
    //     <Element id="atom(eIcon)" width="40rp" height="40rp" layoutpos="left" class="BorderlessTileIcon"/>
    //     <RichText content="resstr(9523)" layoutpos="top"/>
    //   </AnimatedTouchButton>
    const std::wstring sPlay    = XmlEscape(LoadTwinUiResStr(hTwinUi, 9523, L"Play"));
    const std::wstring sPrint   = XmlEscape(LoadTwinUiResStr(hTwinUi, 9521, L"Print"));
    const std::wstring sProject = XmlEscape(LoadTwinUiResStr(hTwinUi, 9522, L"Project"));

    auto buildTileXml = [](const wchar_t* resId, const wchar_t* atomName, const std::wstring& label) {
        std::wstring s;
        s += L"<AnimatedTouchButton resid=\"";
        s += resId;
        s += L"\" id=\"atom(";
        s += atomName;
        s += L")\" layoutpos=\"top\" layout=\"borderlayout()\" class=\"SystemButton\" accname=\"";
        s += label;
        s += L"\" accessible=\"true\" accrole=\"pushbutton\" active=\"keyboard|mouse|pointer\" behaviors=\"PVL::ImplicitAnimation()\">";
        s += L"  <Element id=\"atom(eIcon)\" width=\"40rp\" height=\"40rp\" layoutpos=\"left\" class=\"BorderlessTileIcon\"/>";
        s += L"  <RichText content=\"";
        s += label;
        s += L"\" layoutpos=\"top\"/>";
        s += L"</AnimatedTouchButton>";
        return s;
    };

    std::wstring xml = L"<duixml>";
    xml += buildTileXml(L"resPlayTile",  L"ePlayToView",     sPlay);
    xml += buildTileXml(L"resPrintTile", L"ePrintView",      sPrint);
    xml += buildTileXml(L"resProjTile",  L"eProjectionView", sProject);
    xml += L"</duixml>";

    void* btnPlay  = CreateDuiFragmentInto(container, xml, L"resPlayTile");
    void* btnPrint = CreateDuiFragmentInto(container, xml, L"resPrintTile");
    void* btnProj  = CreateDuiFragmentInto(container, xml, L"resProjTile");
    if (!btnPlay && !btnPrint && !btnProj) {
        if (pvDevicesSheet && g_dui.ValueRelease) g_dui.ValueRelease(pvDevicesSheet);
        ModLog(L"DeviceHierarchy::InitializeUI hook: failed to create AnimatedTouchButton tiles");
        return;
    }

    if (pvDevicesSheet) {
        ApplySharedSheetValueRecursive(btnPlay,  pvDevicesSheet);
        ApplySharedSheetValueRecursive(btnPrint, pvDevicesSheet);
        ApplySharedSheetValueRecursive(btnProj,  pvDevicesSheet);
        g_dui.ValueRelease(pvDevicesSheet);
    }

    // Order tiles [ePlayToView, ePrintView, eTapToSendView, eProjectionView] matching rgDeviceHierarchyTiles
    if (tapElem && g_dui.ElemRemove && g_dui.ElemInsert) {
        if (btnPlay && SUCCEEDED(g_dui.ElemRemove(container, btnPlay))) {
            g_dui.ElemInsert(container, btnPlay, 0);
        }
        if (btnPrint && SUCCEEDED(g_dui.ElemRemove(container, btnPrint))) {
            g_dui.ElemInsert(container, btnPrint, btnPlay ? 1 : 0);
        }
    }

    if (btnPlay)  ApplyAnimatedTouchButtonThemedIcon(hTwinUi, btnPlay,  9604, 9605);
    if (btnPrint) ApplyAnimatedTouchButtonThemedIcon(hTwinUi, btnPrint, 9606, 9607);
    if (btnProj)  ApplyAnimatedTouchButtonThemedIcon(hTwinUi, btnProj,  9600, 9601);

    auto* listener = new DevicesFlyoutListener();
    listener->deviceHierarchy = pDeviceHierarchy;
    listener->hwndProxy = hwndProxy;
    g_dui.ElemAddListener(container, listener);
    ModLog(L"DeviceHierarchy::InitializeUI hook: injected genuine UIFILE #2501 Play/Print/Project tiles (sheetVal=%p, hwndProxy=%p)",
           pvDevicesSheet, hwndProxy);
}


// ---------------------------------------------------------------------------
// 3. PROJECT CHARM: Genuine Windows 8.1 DisplaySwitch.exe (CLSID_ProjectionUI + UIFILE #9300)
// ---------------------------------------------------------------------------
static const CLSID kClsidProjectionUI = {
    0xa19141ce, 0xd197, 0x4c8b, {0x82, 0xc9, 0x49, 0x95, 0xf5, 0x30, 0x34, 0x97}};
static const IID kIidProjectionUI = {
    0x483c2fd8, 0x0508, 0x47a0, {0x8a, 0xb5, 0x69, 0xff, 0x51, 0x62, 0xc0, 0xfb}};
static const IID kIidPopupEventHandler = {
    0x9e6d89ee, 0x4752, 0x465f, {0x80, 0x01, 0x9c, 0x71, 0x93, 0xee, 0x62, 0xa0}};

struct IProjectionUI_ : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE CreateAndShow(
        IUnknown* pPrevPopup, const wchar_t* pszTitle, BOOL bHideConnectLink) = 0;
    virtual HRESULT STDMETHODCALLTYPE Command(int cmd, BOOL bAutoCommit) = 0;
};

struct IPopupEventHandler_ : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Invoke(IUnknown* pSender) = 0;
};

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

enum class DisplaySwitchCliCmd {
    None = 0,       // DisplaySwitch.exe (Win+P)
    CycleNext = 1,
    CyclePrev = 2,  // /reverse
    Internal = 3,   // /internal
    Clone = 4,      // /clone
    Extend = 5,     // /extend
    External = 6,   // /external
    Embedding = 7,  // -Embedding / /Embedding
};

bool HasCiArgToken(const wchar_t* cmdLine, const wchar_t* needle) {
    if (!cmdLine || !needle) return false;
    size_t nlen = wcslen(needle);
    for (const wchar_t* p = cmdLine; *p; ++p) {
        if (_wcsnicmp(p, needle, nlen) == 0) {
            wchar_t prev = (p == cmdLine) ? L' ' : p[-1];
            wchar_t next = p[nlen];
            if ((prev == L' ' || prev == L'\t' || prev == L'"') &&
                (next == L'\0' || next == L' ' || next == L'\t' || next == L'"')) {
                return true;
            }
        }
    }
    return false;
}

DisplaySwitchCliCmd ParseDisplaySwitchCli(const wchar_t* cmdLine, bool& outFromDevices) {
    outFromDevices = HasCiArgToken(cmdLine, L"/fromdevices") || HasCiArgToken(cmdLine, L"-fromdevices");
    if (HasCiArgToken(cmdLine, L"-Embedding") || HasCiArgToken(cmdLine, L"/Embedding")) {
        return DisplaySwitchCliCmd::Embedding;
    }
    if (HasCiArgToken(cmdLine, L"/internal") || HasCiArgToken(cmdLine, L"-internal") || HasCiArgToken(cmdLine, L"1")) {
        return DisplaySwitchCliCmd::Internal;
    }
    if (HasCiArgToken(cmdLine, L"/clone") || HasCiArgToken(cmdLine, L"-clone") || HasCiArgToken(cmdLine, L"2")) {
        return DisplaySwitchCliCmd::Clone;
    }
    if (HasCiArgToken(cmdLine, L"/extend") || HasCiArgToken(cmdLine, L"-extend") || HasCiArgToken(cmdLine, L"3")) {
        return DisplaySwitchCliCmd::Extend;
    }
    if (HasCiArgToken(cmdLine, L"/external") || HasCiArgToken(cmdLine, L"-external") || HasCiArgToken(cmdLine, L"4")) {
        return DisplaySwitchCliCmd::External;
    }
    if (HasCiArgToken(cmdLine, L"/reverse") || HasCiArgToken(cmdLine, L"-reverse")) {
        return DisplaySwitchCliCmd::CyclePrev;
    }
    return DisplaySwitchCliCmd::None;
}

std::wstring LoadDisplaySwitchResStr(UINT resId, const wchar_t* fallback) {
    wchar_t buf[256]{};
    int len = LoadStringW(GetModuleHandleW(nullptr), resId, buf, 256);
    if (len > 0 && buf[0] != L'\0') return std::wstring(buf, static_cast<size_t>(len));
    return fallback ? std::wstring(fallback) : std::wstring();
}

// Genuine Windows 8.1 / 10 CProjectionUI::_InitializeMiracastInformation check:
// queries kernel D3DKMTNetDispQueryMiracastDisplayDeviceSupport and WiFiDisplay.dll!IsMiracastSupportedByWlan.
// Note: Windows 10/11 dxgkrnl!DxgkNetDispQueryMiracastDisplayDeviceSupport copies
// 12 bytes (0x0C: BOOLEAN + DWORD + BOOLEAN), larger than Win8.1's 8-byte struct.
// Pad generously to 64 bytes so future kernel extensions can never overflow the stack.
bool IsMiracastProjectionSupported() {
    HMODULE hGdi = GetModuleHandleW(L"gdi32.dll");
    if (!hGdi) return false;
    struct MiracastDeviceSupport {
        unsigned char bSupported;
        unsigned char pad0[3];
        unsigned int capabilities;
        unsigned char extraFlag;
        unsigned char reserved[55];
    };
    static_assert(sizeof(MiracastDeviceSupport) >= 64, "Buffer must exceed Win10/11 12-byte kernel copy");
    using FnQueryMiracast = LONG(WINAPI*)(MiracastDeviceSupport*);
    auto pQuery = reinterpret_cast<FnQueryMiracast>(
        GetProcAddress(hGdi, "D3DKMTNetDispQueryMiracastDisplayDeviceSupport"));
    if (!pQuery) return false;
    MiracastDeviceSupport sup{};
    LONG st = pQuery(&sup);
    if (st < 0 || !sup.bSupported) return false;

    HMODULE hWifiDisp = LoadLibraryExW(L"WiFiDisplay.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!hWifiDisp) return false;
    using FnIsMiracastSupportedByWlan = BOOL(WINAPI*)();
    auto pWlan = reinterpret_cast<FnIsMiracastSupportedByWlan>(
        GetProcAddress(hWifiDisp, "IsMiracastSupportedByWlan"));
    const bool wlanOk = (pWlan && pWlan() != FALSE);
    FreeLibrary(hWifiDisp);
    return wlanOk;
}

// Matches Win8.1 DisplaySwitch!FindConnectedMiracastDevice + CProjectionUI::_InitializeMiracastInformation
bool FindConnectedMiracastDevicePath(std::wstring& outDevicePath) {
    outDevicePath.clear();
    UINT32 numPaths = 0, numModes = 0;
    if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &numPaths, &numModes) != ERROR_SUCCESS || numPaths == 0) {
        return false;
    }
    std::vector<DISPLAYCONFIG_PATH_INFO> paths(numPaths);
    std::vector<DISPLAYCONFIG_MODE_INFO> modes(numModes);
    if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &numPaths, paths.data(), &numModes, modes.data(), nullptr) != ERROR_SUCCESS) {
        return false;
    }
    // DISPLAYCONFIG_OUTPUT_TECHNOLOGY_MIRACAST == 15
    constexpr DWORD kOutputTechMiracast = 15u;
    for (UINT32 i = 0; i < numPaths; ++i) {
        if ((paths[i].flags & DISPLAYCONFIG_PATH_ACTIVE) == 0) continue;
        if (static_cast<DWORD>(paths[i].targetInfo.outputTechnology) == kOutputTechMiracast) {
            DISPLAYCONFIG_TARGET_DEVICE_NAME targetName{};
            targetName.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME;
            targetName.header.size = sizeof(targetName);
            targetName.header.adapterId = paths[i].targetInfo.adapterId;
            targetName.header.id = paths[i].targetInfo.id;
            if (DisplayConfigGetDeviceInfo(&targetName.header) == ERROR_SUCCESS &&
                targetName.monitorDevicePath[0] != L'\0') {
                outDevicePath = targetName.monitorDevicePath;
            }
            return true;
        }
    }
    return false;
}

// Matches Win8.1 DisplaySwitch!CProjectionUIController::OnListenedEvent+0x177 &
// Win11 dxgkrnl!DxgkNetDispStopMiracastDisplayDevice(LPCWSTR pszDeviceInterfaceId, HANDLE hStopEvent):
// kernel probes a 0x208-byte range on pszDeviceInterfaceId and accepts an optional KEVENT handle (nullptr).
bool StopMiracastDisplay(const std::wstring& devicePath) {
    if (!devicePath.empty() && devicePath.size() < 0x208u) {
        if (HMODULE hGdi = GetModuleHandleW(L"gdi32.dll")) {
            using FnStopMiracast = LONG(WINAPI*)(LPCWSTR, HANDLE);
            if (auto pStop = reinterpret_cast<FnStopMiracast>(
                    GetProcAddress(hGdi, "D3DKMTNetDispStopMiracastDisplayDevice"))) {
                wchar_t pathBuf[0x208]{};
                wcsncpy_s(pathBuf, devicePath.c_str(), _TRUNCATE);
                LONG st = pStop(pathBuf, nullptr);
                ModLog(L"StopMiracastDisplay(%ls) -> status=0x%08lX", pathBuf, static_cast<unsigned long>(st));
                if (st >= 0) return true;
            }
        }
    }
    return ApplyProjectMode(ProjectMode::Internal) == ERROR_SUCCESS;
}

// Matches Win8.1 DisplaySwitch!CProjectionUI::CreateAndShow availability check:
// IsSessionRemoteable (SM_REMOTESESSION) or GetProjectionAvailability (no CCD paths and no Miracast).
bool IsProjectionAvailable() {
    if (GetSystemMetrics(SM_REMOTESESSION) != 0) {
        return false;
    }
    UINT32 numPaths = 0, numModes = 0;
    if (GetDisplayConfigBufferSizes(QDC_ALL_PATHS, &numPaths, &numModes) == ERROR_SUCCESS && numPaths > 0) {
        return true;
    }
    return IsMiracastProjectionSupported();
}

// Genuine Windows 8.1 CProjectionUI::_HandleTopologyChange internal-panel check:
// shows 15-second ConfirmationMain when switching to DISPLAYCONFIG_TOPOLOGY_EXTERNAL on a PC
// with an internal panel (or Mobile/Slate platform role) so the user cannot black-screen lock out.
bool ShouldConfirmExternalOnlySwitch() {
    UINT32 numPaths = 0, numModes = 0;
    if (GetDisplayConfigBufferSizes(QDC_ALL_PATHS, &numPaths, &numModes) == ERROR_SUCCESS && numPaths > 0) {
        std::vector<DISPLAYCONFIG_PATH_INFO> paths(numPaths);
        std::vector<DISPLAYCONFIG_MODE_INFO> modes(numModes);
        if (QueryDisplayConfig(QDC_ALL_PATHS, &numPaths, paths.data(), &numModes, modes.data(), nullptr) == ERROR_SUCCESS) {
            for (UINT32 i = 0; i < numPaths; ++i) {
                const auto tech = paths[i].targetInfo.outputTechnology;
                if ((paths[i].targetInfo.statusFlags & 0x8u) != 0 ||
                    tech == DISPLAYCONFIG_OUTPUT_TECHNOLOGY_INTERNAL ||
                    tech == DISPLAYCONFIG_OUTPUT_TECHNOLOGY_LVDS ||
                    tech == DISPLAYCONFIG_OUTPUT_TECHNOLOGY_DISPLAYPORT_EMBEDDED ||
                    tech == DISPLAYCONFIG_OUTPUT_TECHNOLOGY_UDI_EMBEDDED) {
                    return true;
                }
            }
        }
    }
    if (HMODULE hPowr = LoadLibraryExW(L"powrprof.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32)) {
        using FnPowerRole = ULONG(WINAPI*)(ULONG);
        if (auto pRole = reinterpret_cast<FnPowerRole>(GetProcAddress(hPowr, "PowerDeterminePlatformRoleEx"))) {
            ULONG role = pRole(2);
            FreeLibrary(hPowr);
            if (role == 2 /*PlatformRoleMobile*/ || role == 8 /*PlatformRoleSlate*/) {
                return true;
            }
            return false;
        }
        FreeLibrary(hPowr);
    }
    return false;
}

static std::atomic<LONG> g_wirelessConnectActive{0};

// Genuine Windows 8.1 / 10 ConnectToDifferentDisplayLink action:
// CLSID_ImmersiveShellBroker -> IImmersiveShellBroker::QueryService(SID_DevicesFlow) ->
// IDevicesFlow::vt[3](8 = Project) + IDevicesFlow::vt[7](1 = SetProjectForceDisplayDeviceList) ->
// QI(IActionSpaceFlow) -> CoAllowSetForegroundWindow -> SID_IImmersiveMonitorService::GetMonitor(0) ->
// IActionSpaceFlow::StartFlow(pMonitor, 0). Falls back to ms-settings-connectabledevices:devicediscovery
// if StartFlow fails (e.g. stripped wireless list on Windows 11).
DWORD WINAPI OpenWirelessConnectFlowThread(LPVOID) {
    struct WirelessWorkScope {
        ~WirelessWorkScope() {
            g_wirelessConnectActive.fetch_sub(1, std::memory_order_acq_rel);
            g_dsDrain.activeCalls.fetch_sub(1, std::memory_order_acq_rel);
        }
    } workScope;
    HRESULT hrCom = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    bool opened = false;
    static constexpr CLSID kClsidImmShellBroker = {
        0x228826af, 0x02e1, 0x4226, {0xa9, 0xe0, 0x99, 0xa8, 0x55, 0xe4, 0x55, 0xa6}};
    static constexpr IID kIidImmShellBroker = {
        0x9767060c, 0x9476, 0x42e2, {0x8f, 0x7b, 0x2f, 0x10, 0xfd, 0x13, 0x76, 0x5c}};
    static constexpr GUID kSidDevicesFlow = {
        0x768bdc50, 0xd256, 0x4ce5, {0x8d, 0x32, 0x69, 0x9e, 0xc0, 0xc9, 0xdc, 0x3f}};
    static constexpr IID kIidDevicesFlowUnknown = {
        0xf230b678, 0x5fc3, 0x49f4, {0x94, 0xb4, 0xaf, 0xdc, 0x0e, 0xf9, 0xfa, 0x13}};
    static constexpr IID kIidDevicesCharmFlow = {
        0x5b0d0ad4, 0x9dcd, 0x48c0, {0xbf, 0xa0, 0x7a, 0x40, 0x7d, 0x50, 0x66, 0x4d}};
    static constexpr IID kIidActionSpaceFlow = {
        0x00d0f427, 0xebb3, 0x4304, {0xb6, 0xf8, 0xae, 0x4f, 0xa0, 0xfa, 0x7c, 0x20}};
    static constexpr CLSID kClsidImmShell = {
        0xc2f03a33, 0x21f5, 0x47fa, {0xb4, 0xbb, 0x15, 0x63, 0x62, 0xa2, 0xf2, 0x39}};
    static constexpr GUID kSidImmMonitorSvc = {
        0x47094e3a, 0x0cf2, 0x430f, {0x80, 0x6f, 0xcf, 0x9e, 0x4f, 0x0f, 0x12, 0xdd}};
    static constexpr IID kIidImmMonitorSvc = {
        0x4d4c1e64, 0xe410, 0x4faa, {0xba, 0xfa, 0x59, 0xca, 0x06, 0x9b, 0xfe, 0xc2}};
    static constexpr IID kIidImmMonitor = {
        0x880b26f8, 0x9197, 0x43d0, {0x80, 0x45, 0x87, 0x02, 0xd0, 0xd7, 0x20, 0x00}};

    IUnknown* pBroker = nullptr;
    if (SUCCEEDED(CoCreateInstance(kClsidImmShellBroker, nullptr, CLSCTX_LOCAL_SERVER,
                                   kIidImmShellBroker, reinterpret_cast<void**>(&pBroker))) && pBroker) {
        auto** bvt = *reinterpret_cast<void***>(pBroker);
        using FnBrokerQueryService = HRESULT(STDMETHODCALLTYPE*)(void*, REFGUID, REFIID, void**);
        IUnknown* pFlowObj = nullptr;
        HRESULT hrFlow = reinterpret_cast<FnBrokerQueryService>(bvt[12])(
            pBroker, kSidDevicesFlow, kIidDevicesFlowUnknown, reinterpret_cast<void**>(&pFlowObj));
        if (SUCCEEDED(hrFlow) && pFlowObj) {
            bool configured = false;
            IUnknown* pDevFlow = nullptr;
            if (SUCCEEDED(pFlowObj->QueryInterface(kIidDevicesCharmFlow, reinterpret_cast<void**>(&pDevFlow))) && pDevFlow) {
                auto** fvt = *reinterpret_cast<void***>(pDevFlow);
                using FnSetDword = HRESULT(STDMETHODCALLTYPE*)(void*, DWORD);
                if (SUCCEEDED(reinterpret_cast<FnSetDword>(fvt[3])(pDevFlow, 8 /*Project*/)) &&
                    SUCCEEDED(reinterpret_cast<FnSetDword>(fvt[7])(pDevFlow, 1 /*ForceDisplayDeviceList*/))) {
                    configured = true;
                }
                pDevFlow->Release();
            }
            if (configured) {
                IUnknown* pActionFlow = nullptr;
                if (SUCCEEDED(pFlowObj->QueryInterface(kIidActionSpaceFlow, reinterpret_cast<void**>(&pActionFlow))) && pActionFlow) {
                    CoAllowSetForegroundWindow(pActionFlow, nullptr);
                    IServiceProvider* pSp = nullptr;
                    if (SUCCEEDED(CoCreateInstance(
                            kClsidImmShell, nullptr, CLSCTX_LOCAL_SERVER | CLSCTX_NO_CODE_DOWNLOAD,
                            IID_IServiceProvider, reinterpret_cast<void**>(&pSp))) && pSp) {
                        IUnknown* pMonSvc = nullptr;
                        if (SUCCEEDED(pSp->QueryService(
                                kSidImmMonitorSvc, kIidImmMonitorSvc, reinterpret_cast<void**>(&pMonSvc))) && pMonSvc) {
                            auto** mvt = *reinterpret_cast<void***>(pMonSvc);
                            using FnGetMonitor = HRESULT(STDMETHODCALLTYPE*)(void*, HMONITOR, REFIID, REFIID, void**);
                            IUnknown* pMonitor = nullptr;
                            if (SUCCEEDED(reinterpret_cast<FnGetMonitor>(mvt[9])(
                                    pMonSvc, nullptr, kIidImmMonitor, kIidImmMonitor,
                                    reinterpret_cast<void**>(&pMonitor))) && pMonitor) {
                                auto** avt = *reinterpret_cast<void***>(pActionFlow);
                                using FnStartFlow = HRESULT(STDMETHODCALLTYPE*)(void*, IUnknown*, DWORD);
                                if (SUCCEEDED(reinterpret_cast<FnStartFlow>(avt[3])(pActionFlow, pMonitor, 0))) {
                                    opened = true;
                                }
                                pMonitor->Release();
                            }
                            pMonSvc->Release();
                        }
                        pSp->Release();
                    }
                    pActionFlow->Release();
                }
            }
            pFlowObj->Release();
        }
        pBroker->Release();
    }
    if (!opened) {
        ShellExecuteW(nullptr, L"open", L"ms-settings-connectabledevices:devicediscovery", nullptr, nullptr, SW_SHOWNORMAL);
    }
    if (SUCCEEDED(hrCom)) CoUninitialize();
    return 0;
}

// ---------------------------------------------------------------------------
// DirectUI Custom Control Registration for UIFILE #9300 (<TopologyList> & <TopologyTile>)
// ---------------------------------------------------------------------------
static void* g_pTopologyListClassInfo = nullptr;
static void* g_pTopologyTileClassInfo = nullptr;
static void* g_topologyListElemVt[64]{};
static void* g_topologyTileElemVt[64]{};
static bool g_topologyListElemVtReady = false;
static bool g_topologyTileElemVtReady = false;
static void* g_topologyListCiVt[24]{};
static void* g_topologyTileCiVt[24]{};

void* TopologyList_GetClassInfoW(void*) {
    return g_pTopologyListClassInfo;
}

void* TopologyTile_GetClassInfoW(void*) {
    return g_pTopologyTileClassInfo;
}

void PatchElementGetClassInfoVtable(
    void* sampleElem, void* (&outVt)[64], bool& readyFlag,
    void* expectedOrigGetter, void* replacementGetter) {
    if (!sampleElem) return;
    if (!readyFlag) {
        void** origVt = *reinterpret_cast<void***>(sampleElem);
        for (int i = 0; i < 64; ++i) outVt[i] = origVt[i];
        int slot = 35; // Verified +0x118 on Win8.1 & Win10/11 x64
        if (expectedOrigGetter) {
            for (int i = 0; i < 48; ++i) {
                if (origVt[i] == expectedOrigGetter) {
                    slot = i;
                    break;
                }
            }
        }
        outVt[slot] = replacementGetter;
        readyFlag = true;
    }
    *reinterpret_cast<void***>(sampleElem) = outVt;
}

HRESULT TopologyListCi_CreateInstance(void*, void* pParent, unsigned long* pdwCookie, void** ppElem) {
    if (!ppElem) return E_POINTER;
    *ppElem = nullptr;
    if (!g_dui.ItemListCreate) return E_FAIL;
    HRESULT hr = g_dui.ItemListCreate(pParent, pdwCookie, ppElem);
    if (SUCCEEDED(hr) && *ppElem) {
        PatchElementGetClassInfoVtable(
            *ppElem, g_topologyListElemVt, g_topologyListElemVtReady,
            reinterpret_cast<void*>(g_dui.ItemListGetClassInfoW),
            reinterpret_cast<void*>(&TopologyList_GetClassInfoW));
    }
    return hr;
}

void* TopologyListCi_GetBaseClass(const void*) {
    return g_dui.ItemListGetClassInfoPtr ? g_dui.ItemListGetClassInfoPtr() : nullptr;
}

void CustomClassInfo_Destroy(void* self) {
    if (!self) return;
    if (g_dui.ClassInfoBaseDtor) g_dui.ClassInfoBaseDtor(self);
    HeapFree(GetProcessHeap(), 0, self);
}

HRESULT CreateTopologyTileElement(void* pParent, unsigned long* pdwCookie, void** ppElem) {
    if (!ppElem) return E_POINTER;
    *ppElem = nullptr;
    if (!g_dui.TouchButtonCreateActive) return E_FAIL;
    // Active = 0xB (AE_Mouse | AE_Keyboard | AE_Pointer), matching DisplaySwitch_9600!TopologyTile::Initialize
    HRESULT hr = g_dui.TouchButtonCreateActive(0xBu, pParent, pdwCookie, ppElem);
    if (SUCCEEDED(hr) && *ppElem) {
        PatchElementGetClassInfoVtable(
            *ppElem, g_topologyTileElemVt, g_topologyTileElemVtReady,
            reinterpret_cast<void*>(g_dui.TouchButtonGetClassInfoW),
            reinterpret_cast<void*>(&TopologyTile_GetClassInfoW));
    }
    return hr;
}

HRESULT TopologyTileCi_CreateInstance(void*, void* pParent, unsigned long* pdwCookie, void** ppElem) {
    return CreateTopologyTileElement(pParent, pdwCookie, ppElem);
}

void* TopologyTileCi_GetBaseClass(const void*) {
    return g_dui.TouchButtonGetClassInfoPtr ? g_dui.TouchButtonGetClassInfoPtr() : nullptr;
}

bool RegisterCustomProjectionClass(
    const wchar_t* className,
    void* (*fnGetBasePtr)(),
    HRESULT (*fnRegisterBase)(),
    void* fnCreateInst,
    void* fnGetBase,
    void* (&ciVtStorage)[24],
    void*& outClassInfo) {
    if (outClassInfo) return true;
    if (!fnGetBasePtr || !g_dui.ClassInfoBaseCtor || !g_dui.ClassInfoBaseInitialize ||
        !g_dui.ClassInfoBaseRegister || !g_dui.ClassInfoBaseClassExist) {
        return false;
    }

    void* pBase = fnGetBasePtr();
    if (!pBase && fnRegisterBase) {
        if (FAILED(fnRegisterBase())) return false;
        pBase = fnGetBasePtr();
    } else if (pBase) {
        // ClassInfoBase::AddRef is vtable[0], matching DisplaySwitch_9600!TopologyTile::Register+0x24
        auto** bvt = *reinterpret_cast<void***>(pBase);
        reinterpret_cast<void(*)(void*)>(bvt[0])(pBase);
    }
    if (!pBase) return false;

    CRITICAL_SECTION* pLock = g_dui.ElemGetFactoryLock ? g_dui.ElemGetFactoryLock() : nullptr;
    if (pLock) EnterCriticalSection(pLock);

    HINSTANCE hExe = GetModuleHandleW(nullptr);
    void* pExisting = nullptr;
    if (g_dui.ClassInfoBaseClassExist(&pExisting, nullptr, 0, pBase, hExe, className, false) && pExisting) {
        outClassInfo = pExisting;
        if (pLock) LeaveCriticalSection(pLock);
        return true;
    }

    void* pMem = HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, 0x28);
    if (!pMem) {
        if (pLock) LeaveCriticalSection(pLock);
        return false;
    }
    g_dui.ClassInfoBaseCtor(pMem);
    void** origVt = *reinterpret_cast<void***>(pMem);
    for (int i = 0; i < 20; ++i) ciVtStorage[i] = origVt[i];
    ciVtStorage[2]  = fnCreateInst;
    ciVtStorage[7]  = fnGetBase;
    ciVtStorage[11] = reinterpret_cast<void*>(&CustomClassInfo_Destroy);
    *reinterpret_cast<void***>(pMem) = ciVtStorage;

    HRESULT hr = g_dui.ClassInfoBaseInitialize(pMem, hExe, className, false, nullptr, 0);
    if (SUCCEEDED(hr)) {
        hr = g_dui.ClassInfoBaseRegister(pMem);
    }
    if (SUCCEEDED(hr)) {
        outClassInfo = pMem;
    } else {
        CustomClassInfo_Destroy(pMem);
    }

    if (pLock) LeaveCriticalSection(pLock);
    return outClassInfo != nullptr;
}

bool EnsureProjectionDuiClassesRegistered() {
    bool okList = RegisterCustomProjectionClass(
        L"TopologyList",
        g_dui.ItemListGetClassInfoPtr,
        g_dui.ItemListRegister,
        reinterpret_cast<void*>(&TopologyListCi_CreateInstance),
        reinterpret_cast<void*>(&TopologyListCi_GetBaseClass),
        g_topologyListCiVt,
        g_pTopologyListClassInfo);
    bool okTile = RegisterCustomProjectionClass(
        L"TopologyTile",
        g_dui.TouchButtonGetClassInfoPtr,
        g_dui.RegisterTouchButton,
        reinterpret_cast<void*>(&TopologyTileCi_CreateInstance),
        reinterpret_cast<void*>(&TopologyTileCi_GetBaseClass),
        g_topologyTileCiVt,
        g_pTopologyTileClassInfo);
    ModLog(L"EnsureProjectionDuiClassesRegistered: TopologyList=%p TopologyTile=%p",
           g_pTopologyListClassInfo, g_pTopologyTileClassInfo);
    return okList && okTile;
}

// WCAG 2.0 relative luminance contrast check against white (#FFFFFF), matching
// Windows 8.1 DisplaySwitch!IsContrastRatioAcceptable (used by TopologyTile::_UpdateIcon).
bool IsWhiteContrastAcceptable(DWORD argb) {
    auto lin = [](unsigned c) -> double {
        double s = static_cast<double>(c) / 255.0;
        return (s <= 0.03928) ? (s / 12.92) : std::pow((s + 0.055) / 1.055, 2.4);
    };
    const double r = lin((argb >> 16) & 0xFFu);
    const double g = lin((argb >> 8) & 0xFFu);
    const double b = lin(argb & 0xFFu);
    const double lum = 0.2126 * r + 0.7152 * g + 0.0722 * b;
    return (1.05 / (lum + 0.05)) >= 3.0;
}

// Triggers the genuine Windows 8.1 PVL Tap-Down (4) / Tap-Up (5) tile press animation,
// matching DisplaySwitch!TopologyTile::OnPropertyChanged (0x140016140) & Win11 dui70.dll 1:1.
void TriggerTopologyTileTapAnimation(void* tileEl, bool pressed) {
    if (!tileEl || !g_dui.DuiCreateObject) return;
    static constexpr CLSID kClsidPvlAnimationTriggers = {
        0x7627b482, 0xf285, 0x41e7, {0x99, 0x6d, 0x36, 0x8e, 0xd0, 0x05, 0x26, 0x02}};
    static constexpr IID kIidPvlAnimationTriggers = {
        0x0372c617, 0xaeb1, 0x4bcc, {0x87, 0x03, 0xda, 0xd1, 0x3e, 0x0c, 0x7d, 0x8a}};

    IUnknown* pTriggers = nullptr;
    if (FAILED(g_dui.DuiCreateObject(
            kClsidPvlAnimationTriggers, kIidPvlAnimationTriggers,
            reinterpret_cast<void**>(&pTriggers))) || !pTriggers) {
        return;
    }
    auto** vt = *reinterpret_cast<void***>(pTriggers);
    // IPVLAnimationTriggers::TriggerTap is vtable[9] (+0x48) on Win8.1 & Win10/11 x64:
    //   action = 4 (TapDown when pressed == true), 5 (TapUp when pressed == false)
    using FnTriggerTap = HRESULT(STDMETHODCALLTYPE*)(void*, void*, unsigned int, POINT, unsigned long*);
    reinterpret_cast<FnTriggerTap>(vt[9])(pTriggers, tileEl, pressed ? 4u : 5u, POINT{0, 0}, nullptr);
    pTriggers->Release();
}

// Loads Icon onto a <TopologyTile>'s <RichText id="atom(Icon)"/> child matching TopologyTile::_LoadIcon / _UpdateIcon
bool PopulateTopologyTileIcon(void* tileEl, UINT normalIconId, UINT hcIconId) {
    if (!tileEl || !g_dui.ValueCreateGraphicIcon || !g_dui.ElemContentProp || !g_dui.ElemSetValue) {
        return false;
    }
    void* iconEl = g_dui.ElemFindDescendent(tileEl, g_dui.StrToID(L"Icon"));
    if (!iconEl) return false;

    bool useDarkIcon = false;
    HIGHCONTRASTW hc{};
    hc.cbSize = sizeof(hc);
    if (SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(hc), &hc, 0) && (hc.dwFlags & HCF_HIGHCONTRASTON)) {
        DWORD bgArgb = 0;
        if (g_dui.ElemBackgroundProp && g_dui.ElemGetValue && g_dui.ValueRelease) {
            if (void* pvBg = g_dui.ElemGetValue(tileEl, g_dui.ElemBackgroundProp(), 2 /*PI_Specified*/, nullptr)) {
                const int vType = (*reinterpret_cast<const int*>(pvBg)) & 0x3F;
                if (vType == 1 /*V_Int*/) {
                    bgArgb = *reinterpret_cast<const DWORD*>(reinterpret_cast<const unsigned char*>(pvBg) + 8);
                } else if (vType == 9 /*V_Fill*/ && g_dui.ValueGetFill) {
                    if (const void* pFill = g_dui.ValueGetFill(pvBg)) {
                        // DirectUI::Fill: byte dType (+0), DWORD cr (+4) for FILLTYPE_Solid (0)
                        const unsigned char fillType = *reinterpret_cast<const unsigned char*>(pFill);
                        if (fillType == 0) {
                            const DWORD cr = *reinterpret_cast<const DWORD*>(
                                reinterpret_cast<const unsigned char*>(pFill) + 4);
                            bgArgb = (cr & 0xFF00FF00u) | ((cr & 0x00FF0000u) >> 16) | ((cr & 0x000000FFu) << 16);
                        }
                    }
                }
                g_dui.ValueRelease(pvBg);
            }
        }
        if (((bgArgb >> 24) & 0xFFu) == 0) {
            const DWORD bgCol = GetImmersiveColorByName(L"ImmersiveSaturatedBackground", GetSysColor(COLOR_WINDOW));
            bgArgb = 0xFF000000u |
                     (static_cast<DWORD>(GetRValue(bgCol)) << 16) |
                     (static_cast<DWORD>(GetGValue(bgCol)) << 8) |
                     static_cast<DWORD>(GetBValue(bgCol));
        }
        useDarkIcon = !IsWhiteContrastAcceptable(bgArgb);
    }

    int w = 0, h = 0;
    if (g_dui.ElemGetValue && g_dui.ValueRelease) {
        if (g_dui.ElemWidthProp) {
            if (void* pv = g_dui.ElemGetValue(iconEl, g_dui.ElemWidthProp(), 1, nullptr)) {
                w = *reinterpret_cast<int*>(reinterpret_cast<unsigned char*>(pv) + 8);
                g_dui.ValueRelease(pv);
            }
        }
        if (g_dui.ElemHeightProp) {
            if (void* pv = g_dui.ElemGetValue(iconEl, g_dui.ElemHeightProp(), 1, nullptr)) {
                h = *reinterpret_cast<int*>(reinterpret_cast<unsigned char*>(pv) + 8);
                g_dui.ValueRelease(pv);
            }
        }
    }
    if (w <= 0 || h <= 0) {
        UINT dpi = 96;
        if (HMODULE hUser = GetModuleHandleW(L"user32.dll")) {
            using FnGetDpiForSystem = UINT(WINAPI*)();
            if (auto pDpi = reinterpret_cast<FnGetDpiForSystem>(GetProcAddress(hUser, "GetDpiForSystem"))) {
                UINT d = pDpi();
                if (d >= 96) dpi = d;
            }
        }
        w = h = MulDiv(90, static_cast<int>(dpi), 96);
    }

    HINSTANCE hExe = GetModuleHandleW(nullptr);
    const UINT resId = useDarkIcon ? hcIconId : normalIconId;
    HICON hIcon = nullptr;
    HMODULE hComctl = GetModuleHandleW(L"comctl32.dll");
    if (!hComctl) hComctl = LoadLibraryExW(L"comctl32.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (hComctl) {
        using FnLoadIconWithScaleDown = HRESULT(WINAPI*)(HINSTANCE, PCWSTR, int, int, HICON*);
        if (auto pLoad = reinterpret_cast<FnLoadIconWithScaleDown>(GetProcAddress(hComctl, "LoadIconWithScaleDown"))) {
            pLoad(hExe, MAKEINTRESOURCEW(resId), w, h, &hIcon);
        }
    }
    if (!hIcon) {
        hIcon = static_cast<HICON>(LoadImageW(
            hExe, MAKEINTRESOURCEW(resId), IMAGE_ICON, w, h, LR_DEFAULTCOLOR));
    }
    if (!hIcon) return false;

    void* pv = g_dui.ValueCreateGraphicIcon(hIcon, false, false, false);
    if (!pv) {
        DestroyIcon(hIcon);
        return false;
    }
    HRESULT hr = g_dui.ElemSetValue(iconEl, g_dui.ElemContentProp(), 1, pv);
    if (g_dui.ValueRelease) g_dui.ValueRelease(pv);
    return SUCCEEDED(hr);
}

void* CreateDisplaySwitchUifileParser() {
    if (!g_dui.ParserCreate || !g_dui.ParserSetXMLFromResource) return nullptr;
    void* parser = nullptr;
    HRESULT hr = g_dui.ParserCreate(&parser, nullptr, nullptr, DuiXmlErrorCb, nullptr);
    if (FAILED(hr) || !parser) {
        LogHResult(L"DisplaySwitch: DUIXmlParser::Create", hr);
        return nullptr;
    }
    HINSTANCE hExe = GetModuleHandleW(nullptr);
    hr = g_dui.ParserSetXMLFromResource(parser, 9300u, hExe, hExe);
    if (FAILED(hr)) {
        LogHResult(L"DisplaySwitch: DUIXmlParser::SetXMLFromResource(9300)", hr);
        g_dui.ParserDestroy(parser);
        return nullptr;
    }
    return parser;
}

static constexpr DWORD kZbidImmersiveEdgy = 7;
static constexpr UINT kWmDisplaySwitchCycle = WM_APP + 0x51;
static constexpr UINT kWmDisplaySwitchFocus = WM_APP + 0x52;
static constexpr UINT kWmDisplaySwitchCommit = WM_APP + 0x53;
static constexpr UINT kWmDisplaySwitchDismiss = WM_APP + 0x54;
static constexpr UINT_PTR kTimerWatchdog = 1;
static constexpr UINT_PTR kTimerAutoCommit = 2;
static constexpr UINT_PTR kTimerConfirmRevert = 3;
static constexpr UINT_PTR kTimerServerIdle = 4;
static constexpr UINT_PTR kTimerDismissQuit = 5;
static constexpr wchar_t kDisplaySwitchIpcClass[] = L"CharmTray_DisplaySwitch_IPC";

using FnCreateWindowInBand = HWND(WINAPI*)(
    DWORD dwExStyle, LPCWSTR lpClassName, LPCWSTR lpWindowName, DWORD dwStyle,
    int x, int y, int nWidth, int nHeight, HWND hWndParent, HMENU hMenu,
    HINSTANCE hInstance, LPVOID lpParam, DWORD dwBand);
using FnCreateWindowInBandEx = HWND(WINAPI*)(
    DWORD dwExStyle, LPCWSTR lpClassName, LPCWSTR lpWindowName, DWORD dwStyle,
    int x, int y, int nWidth, int nHeight, HWND hWndParent, HMENU hMenu,
    HINSTANCE hInstance, LPVOID lpParam, DWORD dwBand, DWORD dwTypeFlags);

static std::atomic<bool> g_redirectCharmBand{false};
static FnCreateWindowInBand g_origCreateWindowInBand = nullptr;
static FnCreateWindowInBandEx g_origCreateWindowInBandEx = nullptr;

// Keep genuine ZBID_IMMERSIVE_MOGO (0xD) + dwTypeFlags (1) untouched so twinui.pcshell!CCharmsWindowManager
// drives the real CSlideInCharm (0x52) / CSlideOutCharm (0x53) background slide transitions.
// Only retry with ZBID_IMMERSIVE_EDGY (7) / 0 if CreateWindowInBand(Ex) fails.
HWND WINAPI DisplaySwitch_CreateWindowInBand_Hook(
    DWORD dwExStyle, LPCWSTR lpClassName, LPCWSTR lpWindowName, DWORD dwStyle,
    int x, int y, int nWidth, int nHeight, HWND hWndParent, HMENU hMenu,
    HINSTANCE hInstance, LPVOID lpParam, DWORD dwBand) {
    wh_common::ActiveHookGuard guard(g_dsDrain);
    if (!g_origCreateWindowInBand) return nullptr;
    HWND hwnd = g_origCreateWindowInBand(
        dwExStyle, lpClassName, lpWindowName, dwStyle,
        x, y, nWidth, nHeight, hWndParent, hMenu, hInstance, lpParam, dwBand);
    if (!hwnd && !guard.IsUnloading() &&
        g_redirectCharmBand.load(std::memory_order_acquire) &&
        dwBand != kZbidImmersiveEdgy) {
        const DWORD err = GetLastError();
        ModLog(L"DisplaySwitch: CreateWindowInBand(band=%lu) failed (err=%lu), retrying with Edgy band",
               dwBand, err);
        hwnd = g_origCreateWindowInBand(
            dwExStyle, lpClassName, lpWindowName, dwStyle,
            x, y, nWidth, nHeight, hWndParent, hMenu, hInstance, lpParam, kZbidImmersiveEdgy);
    }
    return hwnd;
}

HWND WINAPI DisplaySwitch_CreateWindowInBandEx_Hook(
    DWORD dwExStyle, LPCWSTR lpClassName, LPCWSTR lpWindowName, DWORD dwStyle,
    int x, int y, int nWidth, int nHeight, HWND hWndParent, HMENU hMenu,
    HINSTANCE hInstance, LPVOID lpParam, DWORD dwBand, DWORD dwTypeFlags) {
    wh_common::ActiveHookGuard guard(g_dsDrain);
    if (!g_origCreateWindowInBandEx) return nullptr;
    HWND hwnd = g_origCreateWindowInBandEx(
        dwExStyle, lpClassName, lpWindowName, dwStyle,
        x, y, nWidth, nHeight, hWndParent, hMenu, hInstance, lpParam, dwBand, dwTypeFlags);
    if (!hwnd && !guard.IsUnloading() &&
        g_redirectCharmBand.load(std::memory_order_acquire) &&
        (dwBand != kZbidImmersiveEdgy || dwTypeFlags != 0)) {
        const DWORD err = GetLastError();
        ModLog(L"DisplaySwitch: CreateWindowInBandEx(band=%lu, flags=0x%lX) failed (err=%lu), retrying with Edgy band",
               dwBand, dwTypeFlags, err);
        hwnd = g_origCreateWindowInBandEx(
            dwExStyle, lpClassName, lpWindowName, dwStyle,
            x, y, nWidth, nHeight, hWndParent, hMenu, hInstance, lpParam, kZbidImmersiveEdgy, 0);
    }
    return hwnd;
}

// Genuine Windows 8.1 / 10 CProjectionUI::_ShowAndSetFocus foreground activation helper.
// Do NOT strip the DWM cloak synchronously here — CCharmsWindowManager uncloaks the window in sync
// with CSlideInCharm (0x52); kTimerWatchdog provides a 450ms fail-safe if it ever stays cloaked.
void ActivateCharmPopupForeground(HWND hwndPopup) {
    if (!hwndPopup || !IsWindow(hwndPopup)) return;
    if (!SetForegroundWindow(hwndPopup)) {
        INPUT inp{};
        inp.type = INPUT_KEYBOARD;
        inp.ki.wVk = VK_MENU;
        if (SendInput(1, &inp, sizeof(inp)) != 0) {
            SetForegroundWindow(hwndPopup);
        }
        inp.ki.dwFlags = KEYEVENTF_KEYUP;
        SendInput(1, &inp, sizeof(inp));
    }
}

class NativeProjectionSession;
static NativeProjectionSession* g_activeProjectionSession = nullptr;

class PopupDismissCallback final : public IPopupEventHandler_ {
    std::atomic<LONG> m_refs{1};
    NativeProjectionSession* m_owner = nullptr;
    bool m_isConfirmation = false;
    bool m_isDestroyEvent = false;
public:
    PopupDismissCallback(NativeProjectionSession* owner, bool isConfirmation, bool isDestroyEvent)
        : m_owner(owner), m_isConfirmation(isConfirmation), m_isDestroyEvent(isDestroyEvent) {}

    void DetachOwner() { m_owner = nullptr; }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, kIidPopupEventHandler)) {
            *ppv = static_cast<IPopupEventHandler_*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return static_cast<ULONG>(++m_refs); }
    ULONG STDMETHODCALLTYPE Release() override {
        LONG r = --m_refs;
        if (r == 0) delete this;
        return static_cast<ULONG>(r);
    }
    HRESULT STDMETHODCALLTYPE Invoke(IUnknown* pSender) override;
};

struct TopologyTileEntry {
    void* tile = nullptr;
    ProjectMode mode = ProjectMode::Internal;
};

// Mirrors Windows 8.1 DisplaySwitch!TopologyTile::OnPropertyChanged (0x140016140):
//   - TouchButton::PressedProp -> IPVLAnimationTriggers::TriggerTap (4=TapDown, 5=TapUp)
//   - Element::BackgroundProp / SizeInLayoutProp -> refresh contrast-checked / DPI-scaled icon
class TopologyTileListener final : public IDuiElementListener {
public:
    UINT normIconId = 9310;
    UINT hcIconId = 9314;

    void OnListenerAttach(void*) override {}
    void OnListenerDetach(void*) override { delete this; }
    bool OnListenedPropertyChanging(void*, const void*, int, void*, void*) override { return true; }
    void OnListenedPropertyChanged(void* peFrom, const void* ppi, int iIndex, void*, void* pvNew) override {
        if (!peFrom || !ppi) return;
        const int expectedIdx = (*reinterpret_cast<const int*>(
            reinterpret_cast<const unsigned char*>(ppi) + 8)) & 3;
        if (iIndex != expectedIdx) return;

        if (g_dui.TouchButtonPressedProp && ppi == g_dui.TouchButtonPressedProp() && pvNew) {
            const bool pressed = (*reinterpret_cast<const unsigned char*>(
                reinterpret_cast<const unsigned char*>(pvNew) + 8)) != 0;
            TriggerTopologyTileTapAnimation(peFrom, pressed);
            return;
        }
        if ((g_dui.ElemBackgroundProp && ppi == g_dui.ElemBackgroundProp()) ||
            (g_dui.ElemSizeInLayoutProp && ppi == g_dui.ElemSizeInLayoutProp())) {
            PopulateTopologyTileIcon(peFrom, normIconId, hcIconId);
        }
    }
    void OnListenedInput(void*, void*) override {}
    void OnListenedEvent(void*, DuiEvent*) override {}
};

class SelectorDuiListener final : public IDuiElementListener {
public:
    NativeProjectionSession* session = nullptr;
    void OnListenerAttach(void*) override {}
    void OnListenerDetach(void*) override;
    bool OnListenedPropertyChanging(void*, const void*, int, void*, void*) override { return true; }
    void OnListenedPropertyChanged(void*, const void*, int, void*, void*) override {}
    void OnListenedInput(void*, void* pInput) override;
    void OnListenedEvent(void*, DuiEvent* ev) override;
};

class ConfirmDuiListener final : public IDuiElementListener {
public:
    NativeProjectionSession* session = nullptr;
    void OnListenerAttach(void*) override {}
    void OnListenerDetach(void*) override;
    bool OnListenedPropertyChanging(void*, const void*, int, void*, void*) override { return true; }
    void OnListenedPropertyChanged(void*, const void*, int, void*, void*) override {}
    void OnListenedInput(void*, void*) override {}
    void OnListenedEvent(void*, DuiEvent* ev) override;
};

class NativeProjectionSession {
public:
    HWND hwndIpc = nullptr;
    IUnknown* pPopup = nullptr;
    HWND hwndPopup = nullptr;
    HWND hwndStandaloneHost = nullptr;
    HBRUSH hStandaloneBgBrush = nullptr;
    bool hasWin10Factory = true;
    bool isDefaultDesktop = true;
    bool inConfirmation = false;
    bool inErrorUi = false;
    bool miracastConnected = false;
    std::wstring miracastDevicePath;
    bool revertOnConfirmDismiss = false;
    bool suppressDismissQuit = false;
    bool dismissing = false;
    bool seenPopupVisible = false;
    bool seenPopupUncloaked = false;
    bool cycledWithWinKey = false;
    ULONGLONG popupShownTick = 0;
    int revertSecondsRemaining = 15;

    void* selectorRoot = nullptr;
    void* topologyList = nullptr;
    TopologyTileEntry tiles[4]{};
    SelectorDuiListener* selectorListener = nullptr;

    void* confirmRoot = nullptr;
    ConfirmDuiListener* confirmListener = nullptr;
    PopupDismissCallback* dismissCb = nullptr;
    PopupDismissCallback* destroyCb = nullptr;
    HHOOK hKbdHook = nullptr;

    ProjectMode initialMode = ProjectMode::Internal;
    ProjectMode selectedMode = ProjectMode::Internal;

    ~NativeProjectionSession() {
        CleanupHookAndCallbacks();
        ReleasePopup();
    }

    void DetachEventCallbacks() {
        if (dismissCb) {
            dismissCb->DetachOwner();
            dismissCb->Release();
            dismissCb = nullptr;
        }
        if (destroyCb) {
            destroyCb->DetachOwner();
            destroyCb->Release();
            destroyCb = nullptr;
        }
    }

    void CleanupHookAndCallbacks() {
        if (hKbdHook) {
            UnhookWindowsHookEx(hKbdHook);
            hKbdHook = nullptr;
        }
        if (hwndIpc && IsWindow(hwndIpc)) {
            KillTimer(hwndIpc, kTimerWatchdog);
            KillTimer(hwndIpc, kTimerAutoCommit);
            KillTimer(hwndIpc, kTimerConfirmRevert);
            KillTimer(hwndIpc, kTimerDismissQuit);
        }
        DetachEventCallbacks();
        if (selectorListener) {
            selectorListener->session = nullptr;
            selectorListener = nullptr;
        }
        if (confirmListener) {
            confirmListener->session = nullptr;
            confirmListener = nullptr;
        }
    }

    void ReleasePopup() {
        if (pPopup) {
            IUnknown* old = pPopup;
            pPopup = nullptr;
            hwndPopup = nullptr;
            auto** pvt = *reinterpret_cast<void***>(old);
            using FnPutEvent = HRESULT(STDMETHODCALLTYPE*)(void*, IUnknown*);
            reinterpret_cast<FnPutEvent>(pvt[21])(old, nullptr);
            reinterpret_cast<FnPutEvent>(pvt[40])(old, nullptr);
            old->Release();
        }
        if (hwndStandaloneHost && IsWindow(hwndStandaloneHost)) {
            HWND h = hwndStandaloneHost;
            hwndStandaloneHost = nullptr;
            DestroyWindow(h);
        }
        if (hStandaloneBgBrush) {
            DeleteObject(hStandaloneBgBrush);
            hStandaloneBgBrush = nullptr;
        }
    }

    bool CreateCharmPopupWindow(IUnknown* pPrevPopup, const wchar_t* pszTitle, IUnknown** ppOutPopup) {
        *ppOutPopup = nullptr;
        IUnknown* pFactory = nullptr;
        if (!CreatePopupWindowFactory(&pFactory, hasWin10Factory) || !pFactory) {
            return false;
        }

        auto** fvt = *reinterpret_cast<void***>(pFactory);
        using FnSetOptions = HRESULT(STDMETHODCALLTYPE*)(void*, DWORD);
        using FnCreateCharmWindow = HRESULT(STDMETHODCALLTYPE*)(void*, DWORD, IUnknown**);
        using FnCreateDockedCharmWindow = HRESULT(STDMETHODCALLTYPE*)(void*, HWND, DWORD, IUnknown**);

        // On Winlogon / Secure Desktop, set POPUP_OPTION_LOWER_BAND (0x4), matching s_ShouldUseLowerBand
        if (!isDefaultDesktop) {
            reinterpret_cast<FnSetOptions>(fvt[3])(pFactory, 0x4u);
        }

        IUnknown* created = nullptr;
        g_redirectCharmBand.store(true, std::memory_order_release);
        // Genuine Windows 8.1 CProjectionUI::_CreateCharmWindow calls fvt[11] (CreateCharmWindow)
        // so PrepareForChainedTransition and the Back (<-) button work natively with SetPreviousPopup.
        HRESULT hr = reinterpret_cast<FnCreateCharmWindow>(fvt[11])(pFactory, 0, &created);
        if ((FAILED(hr) || !created) && hasWin10Factory) {
            LogHResult(L"DisplaySwitch: CreateCharmWindow(0)", hr);
            // fvt[13] is CreateDockedCharmWindow on Win10/11 (on Win8.1 fvt[13] is CreateHostingContainer).
            hr = reinterpret_cast<FnCreateDockedCharmWindow>(fvt[13])(pFactory, nullptr, 0, &created);
        }
        g_redirectCharmBand.store(false, std::memory_order_release);
        pFactory->Release();

        if (FAILED(hr) || !created) {
            LogHResult(L"DisplaySwitch: CreatePopupWindow fallback", hr);
            return false;
        }

        auto** pvt = *reinterpret_cast<void***>(created);
        using FnPutTitle = HRESULT(STDMETHODCALLTYPE*)(void*, const wchar_t*);
        using FnSetPrevPopup = HRESULT(STDMETHODCALLTYPE*)(void*, IUnknown*);
        using FnSetUiaOpts = HRESULT(STDMETHODCALLTYPE*)(void*, const wchar_t*, DWORD);

        HRESULT hrPrev = reinterpret_cast<FnSetPrevPopup>(pvt[18])(created, pPrevPopup);
        if (FAILED(hrPrev)) {
            LogHResult(L"DisplaySwitch: CCharmWindow::SetPreviousPopup", hrPrev);
            reinterpret_cast<FnSetPrevPopup>(pvt[18])(created, nullptr);
        }

        const std::wstring defaultTitle = LoadDisplaySwitchResStr(9320, L"Project");
        const std::wstring defaultUia   = LoadDisplaySwitchResStr(9321, L"Project");
        const wchar_t* useTitle = (pszTitle && *pszTitle) ? pszTitle : defaultTitle.c_str();
        const wchar_t* useUia   = (pszTitle && *pszTitle) ? pszTitle : defaultUia.c_str();
        reinterpret_cast<FnPutTitle>(pvt[4])(created, useTitle);
        reinterpret_cast<FnSetUiaOpts>(pvt[32])(created, useUia, 1u);

        *ppOutPopup = created;
        return true;
    }

    void* BuildSelectorElementTree(bool showConnectLink) {
        void* parser = CreateDisplaySwitchUifileParser();
        if (!parser) return nullptr;

        unsigned long deferCookie = 0;
        void* root = nullptr;
        HRESULT hr = g_dui.ParserCreateElement(parser, L"SelectorMain", nullptr, nullptr, &deferCookie, &root);
        if (FAILED(hr) || !root) {
            LogHResult(L"DisplaySwitch: CreateElement(SelectorMain) from UIFILE #9300", hr);
            g_dui.ParserDestroy(parser);
            return nullptr;
        }

        void* listEl = g_dui.ElemFindDescendent(root, g_dui.StrToID(L"TopologyList"));
        topologyList = listEl;

        const struct {
            ProjectMode mode;
            UINT normIcon;
            UINT hcIcon;
            UINT titleStr;
            const wchar_t* fallbackTitle;
        } kSpecs[4] = {
            {ProjectMode::Internal, 9310, 9314,
             miracastConnected ? 9328u : 9323u,
             miracastConnected ? L"Disconnect" : L"PC screen only"},
            {ProjectMode::Clone,    9311, 9315, 9324, L"Duplicate"},
            {ProjectMode::Extend,   9312, 9316, 9325, L"Extend"},
            {ProjectMode::External, 9313, 9317, 9326, L"Second screen only"},
        };

        for (int i = 0; i < 4; ++i) {
            tiles[i] = {};
            tiles[i].mode = kSpecs[i].mode;
            if (!listEl) continue;

            void* tile = nullptr;
            if (FAILED(CreateTopologyTileElement(nullptr, nullptr, &tile)) || !tile) continue;

            void* populated = nullptr;
            HRESULT thr = g_dui.ParserCreateElement(parser, L"TopologyTile", tile, listEl, nullptr, &populated);
            if (FAILED(thr)) {
                g_dui.ElemDestroy(tile, false);
                continue;
            }
            if (g_dui.ElemAdd) {
                void* curPar = g_dui.ElemGetParent ? g_dui.ElemGetParent(tile) : nullptr;
                if (curPar != listEl) g_dui.ElemAdd(listEl, tile);
            }

            PopulateTopologyTileIcon(tile, kSpecs[i].normIcon, kSpecs[i].hcIcon);
            const std::wstring title = LoadDisplaySwitchResStr(kSpecs[i].titleStr, kSpecs[i].fallbackTitle);
            if (void* titleEl = g_dui.ElemFindDescendent(tile, g_dui.StrToID(L"Title"))) {
                g_dui.ElemSetContentString(titleEl, title.c_str());
            }
            if (g_dui.ElemSetAccName) {
                g_dui.ElemSetAccName(tile, title.c_str());
            }
            auto* tileListener = new TopologyTileListener();
            tileListener->normIconId = kSpecs[i].normIcon;
            tileListener->hcIconId = kSpecs[i].hcIcon;
            if (FAILED(g_dui.ElemAddListener(tile, tileListener))) {
                delete tileListener;
            }
            tiles[i].tile = tile;
        }

        // UIFILE #9300 starts ConnectToDifferentDisplayArea at layoutpos="none" (-3);
        // DisplaySwitch_9600!CProjectionUI::_CreateAndShowProjectionUI sets layoutpos=3 (bottom)
        // ONLY when Miracast is supported, not connected, and not opened from Devices.
        if (showConnectLink && g_dui.ElemSetLayoutPos) {
            if (void* area = g_dui.ElemFindDescendent(root, g_dui.StrToID(L"ConnectToDifferentDisplayArea"))) {
                g_dui.ElemSetLayoutPos(area, 3 /*LP_Bottom*/);
            }
        }

        if (deferCookie) g_dui.ElemEndDefer(root, deferCookie);
        g_dui.ParserDestroy(parser);
        return root;
    }

    // Mirrors Windows 8.1 DisplaySwitch!CProjectionUIController::SetSelection (0x140016904):
    //   updateActiveClass == true  (initial open / explicit mode): sets class="active" on the active topology
    //   updateActiveClass == false (Up/Down / Win+P cycling): keeps class="active" on the active topology,
    //     clears UISF_HIDEFOCUS (matching HWNDElement::ShowUIState(false, true)) so the native 2rp white
    //     focus rect appears, and moves selection & keyboard focus.
    void SetSelection(ProjectMode mode, bool updateActiveClass = true) {
        selectedMode = mode;
        if (!updateActiveClass && hwndPopup && IsWindow(hwndPopup)) {
            HWND hwndDui = FindDirectUiChildHwnd(hwndPopup);
            HWND hwndTarget = (hwndDui && IsWindow(hwndDui)) ? hwndDui : hwndPopup;
            SendMessageW(hwndTarget, WM_CHANGEUISTATE, MAKEWPARAM(UIS_CLEAR, UISF_HIDEFOCUS), 0);
        }
        for (int i = 0; i < 4; ++i) {
            void* tile = tiles[i].tile;
            if (!tile) continue;
            if (tiles[i].mode == mode) {
                if (topologyList && g_dui.SelectorSetSelection) {
                    g_dui.SelectorSetSelection(topologyList, tile);
                }
                if (g_dui.ElemSetKeyFocus) {
                    g_dui.ElemSetKeyFocus(tile);
                }
                if (updateActiveClass && g_dui.ElemSetClass) {
                    g_dui.ElemSetClass(tile, L"active");
                }
            } else if (updateActiveClass) {
                if (g_dui.ElemRemoveLocalValue && g_dui.ElemClassProp) {
                    g_dui.ElemRemoveLocalValue(tile, g_dui.ElemClassProp());
                } else if (g_dui.ElemSetClass) {
                    g_dui.ElemSetClass(tile, L"");
                }
            }
        }
    }

    void CycleSelection(bool reverse, bool fromWinPKey) {
        if (inConfirmation || inErrorUi) return;
        if (fromWinPKey) cycledWithWinKey = true;
        int idx = 0;
        for (int i = 0; i < 4; ++i) {
            if (tiles[i].mode == selectedMode) {
                idx = i;
                break;
            }
        }
        int nextIdx = reverse ? ((idx + 3) % 4) : ((idx + 1) % 4);
        SetSelection(tiles[nextIdx].mode, /*updateActiveClass=*/false);
    }

    // Genuine Windows 8.1 UIFILE #9300 ErrorMain (resstr(9340) / resstr(9341))
    // Matches DisplaySwitch_9600!CProjectionUI::_CreateAndShowError.
    bool ShowErrorUi(UINT errorStrId, const wchar_t* fallbackText, IUnknown* pPrevPopup, const wchar_t* pszTitle) {
        void* parser = CreateDisplaySwitchUifileParser();
        if (!parser) return false;

        unsigned long cookie = 0;
        void* errRoot = nullptr;
        HRESULT hr = g_dui.ParserCreateElement(parser, L"ErrorMain", nullptr, nullptr, &cookie, &errRoot);
        if (SUCCEEDED(hr) && errRoot) {
            const std::wstring errText = LoadDisplaySwitchResStr(errorStrId, fallbackText);
            if (void* txtEl = g_dui.ElemFindDescendent(errRoot, g_dui.StrToID(L"ErrorText"))) {
                g_dui.ElemSetContentString(txtEl, errText.c_str());
            }
            if (cookie) g_dui.ElemEndDefer(errRoot, cookie);
        }
        g_dui.ParserDestroy(parser);
        if (FAILED(hr) || !errRoot) return false;

        IUnknown* pErrPopup = nullptr;
        if (!CreateCharmPopupWindow(pPrevPopup, pszTitle, &pErrPopup) || !pErrPopup) {
            g_dui.ElemDestroy(errRoot, false);
            return false;
        }

        suppressDismissQuit = true;
        dismissing = false;
        if (hwndIpc && IsWindow(hwndIpc)) {
            KillTimer(hwndIpc, kTimerDismissQuit);
        }
        if (hKbdHook) {
            UnhookWindowsHookEx(hKbdHook);
            hKbdHook = nullptr;
        }
        DetachEventCallbacks();
        if (pPopup) {
            DestroyPopupWindow(pPopup);
            ReleasePopup();
        }
        seenPopupUncloaked = false;
        selectorRoot = nullptr;
        topologyList = nullptr;
        confirmRoot = nullptr;
        inConfirmation = false;
        inErrorUi = true;

        auto** pvt = *reinterpret_cast<void***>(pErrPopup);
        using FnPutEvent = HRESULT(STDMETHODCALLTYPE*)(void*, IUnknown*);
        using FnShowPopup = HRESULT(STDMETHODCALLTYPE*)(void*);

        auto* cbDismiss = new PopupDismissCallback(this, /*isConfirmation=*/false, /*isDestroyEvent=*/false);
        auto* cbDestroy = new PopupDismissCallback(this, /*isConfirmation=*/false, /*isDestroyEvent=*/true);
        dismissCb = cbDismiss;
        destroyCb = cbDestroy;
        reinterpret_cast<FnPutEvent>(pvt[21])(pErrPopup, cbDismiss);
        reinterpret_cast<FnPutEvent>(pvt[40])(pErrPopup, cbDestroy);

        if (g_dui.ElemSetLayoutPos) g_dui.ElemSetLayoutPos(errRoot, 4 /*LP_Client*/);
        hr = SetPopupDuiContent(pErrPopup, errRoot);
        if (FAILED(hr)) {
            DetachEventCallbacks();
            pErrPopup->Release();
            g_dui.ElemDestroy(errRoot, false);
            inErrorUi = false;
            suppressDismissQuit = false;
            return false;
        }

        pPopup = pErrPopup;
        hr = reinterpret_cast<FnShowPopup>(pvt[34])(pPopup);
        hwndPopup = QueryPopupExactHwnd(pPopup);
        if (FAILED(hr) || !hwndPopup) {
            ReleasePopup();
            inErrorUi = false;
            suppressDismissQuit = false;
            return false;
        }

        ActivateCharmPopupForeground(hwndPopup);
        seenPopupVisible = IsWindowVisible(hwndPopup) != FALSE;
        seenPopupUncloaked = (GetWindowCloakedState(hwndPopup) == 0);
        popupShownTick = GetTickCount64();
        suppressDismissQuit = false;
        if (hwndIpc && IsWindow(hwndIpc)) {
            SetTimer(hwndIpc, kTimerWatchdog, 120, nullptr);
        }
        ModLog(L"DisplaySwitch: showing UIFILE #9300 ErrorMain (res=%u, hwnd=%p)", errorStrId, hwndPopup);
        return true;
    }

    void UpdateConfirmationCountdownText() {
        if (!confirmRoot) return;
        void* revEl = g_dui.ElemFindDescendent(confirmRoot, g_dui.StrToID(L"RevertText"));
        if (!revEl) return;
        unsigned long cookie = 0;
        if (g_dui.ElemStartDefer) g_dui.ElemStartDefer(confirmRoot, &cookie);
        std::wstring text;
        if (revertSecondsRemaining == 1) {
            text = LoadDisplaySwitchResStr(9333, L"Switching to your previous settings in 1 second.");
        } else {
            std::wstring fmt = LoadDisplaySwitchResStr(9334, L"Switching to your previous settings in %d seconds.");
            wchar_t buf[256]{};
            swprintf_s(buf, fmt.c_str(), revertSecondsRemaining);
            text = buf;
        }
        g_dui.ElemSetContentString(revEl, text.c_str());
        if (cookie) g_dui.ElemEndDefer(confirmRoot, cookie);
    }

    bool ShowExternalConfirmation() {
        void* parser = CreateDisplaySwitchUifileParser();
        if (!parser) return false;

        unsigned long cookie = 0;
        void* cRoot = nullptr;
        HRESULT hr = g_dui.ParserCreateElement(parser, L"ConfirmationMain", nullptr, nullptr, &cookie, &cRoot);
        if (cookie && cRoot) g_dui.ElemEndDefer(cRoot, cookie);
        g_dui.ParserDestroy(parser);
        if (FAILED(hr) || !cRoot) return false;

        IUnknown* pConfirmPopup = nullptr;
        if (!CreateCharmPopupWindow(nullptr, nullptr, &pConfirmPopup) || !pConfirmPopup) {
            g_dui.ElemDestroy(cRoot, false);
            return false;
        }

        suppressDismissQuit = true;
        dismissing = false;
        if (hwndIpc && IsWindow(hwndIpc)) {
            KillTimer(hwndIpc, kTimerDismissQuit);
        }
        if (hKbdHook) {
            UnhookWindowsHookEx(hKbdHook);
            hKbdHook = nullptr;
        }
        DetachEventCallbacks();
        if (pPopup) {
            DestroyPopupWindow(pPopup);
            ReleasePopup();
        }
        seenPopupUncloaked = false;
        selectorRoot = nullptr;
        topologyList = nullptr;

        inConfirmation = true;
        revertOnConfirmDismiss = true;
        revertSecondsRemaining = 15;
        confirmRoot = cRoot;

        auto* cl = new ConfirmDuiListener();
        cl->session = this;
        confirmListener = cl;
        g_dui.ElemAddListener(confirmRoot, cl);
        UpdateConfirmationCountdownText();

        auto** pvt = *reinterpret_cast<void***>(pConfirmPopup);
        using FnPutEvent = HRESULT(STDMETHODCALLTYPE*)(void*, IUnknown*);
        using FnShowPopup = HRESULT(STDMETHODCALLTYPE*)(void*);

        auto* cbDismiss = new PopupDismissCallback(this, /*isConfirmation=*/true, /*isDestroyEvent=*/false);
        auto* cbDestroy = new PopupDismissCallback(this, /*isConfirmation=*/true, /*isDestroyEvent=*/true);
        dismissCb = cbDismiss;
        destroyCb = cbDestroy;
        reinterpret_cast<FnPutEvent>(pvt[21])(pConfirmPopup, cbDismiss);
        reinterpret_cast<FnPutEvent>(pvt[40])(pConfirmPopup, cbDestroy);

        if (g_dui.ElemSetLayoutPos) g_dui.ElemSetLayoutPos(confirmRoot, 4 /*LP_Client*/);
        hr = SetPopupDuiContent(pConfirmPopup, confirmRoot);
        if (FAILED(hr)) {
            DetachEventCallbacks();
            pConfirmPopup->Release();
            g_dui.ElemDestroy(confirmRoot, false);
            confirmRoot = nullptr;
            suppressDismissQuit = false;
            return false;
        }

        pPopup = pConfirmPopup;
        hr = reinterpret_cast<FnShowPopup>(pvt[34])(pPopup);
        hwndPopup = QueryPopupExactHwnd(pPopup);
        if (FAILED(hr) || !hwndPopup) {
            ReleasePopup();
            suppressDismissQuit = false;
            return false;
        }

        ActivateCharmPopupForeground(hwndPopup);
        if (void* noBtn = g_dui.ElemFindDescendent(confirmRoot, g_dui.StrToID(L"NoButton"))) {
            if (g_dui.ElemSetKeyFocus) g_dui.ElemSetKeyFocus(noBtn);
        }

        seenPopupVisible = IsWindowVisible(hwndPopup) != FALSE;
        seenPopupUncloaked = (GetWindowCloakedState(hwndPopup) == 0);
        popupShownTick = GetTickCount64();
        suppressDismissQuit = false;
        if (hwndIpc && IsWindow(hwndIpc)) {
            SetTimer(hwndIpc, kTimerConfirmRevert, 1000, nullptr);
        }
        ModLog(L"DisplaySwitch: showing UIFILE #9300 ConfirmationMain (15s revert to mode=%d)",
               static_cast<int>(initialMode));
        return true;
    }

    void CloakPopupWindow() const {
        if (!hwndPopup || !IsWindow(hwndPopup)) return;
        HMODULE hDwm = GetModuleHandleW(L"dwmapi.dll");
        if (!hDwm) hDwm = LoadLibraryExW(L"dwmapi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!hDwm) return;
        using FnDwmSetWindowAttribute = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
        auto pSetAttr = reinterpret_cast<FnDwmSetWindowAttribute>(
            GetProcAddress(hDwm, "DwmSetWindowAttribute"));
        if (pSetAttr) {
            BOOL cloak = TRUE;
            pSetAttr(hwndPopup, 13 /*DWMWA_CLOAK*/, &cloak, sizeof(cloak));
        }
    }

    void CommitSelectedMode() {
        if (inConfirmation || inErrorUi) return;
        cycledWithWinKey = false;
        if (hwndIpc && IsWindow(hwndIpc)) {
            KillTimer(hwndIpc, kTimerAutoCommit);
        }

        const ProjectMode target = selectedMode;
        if (miracastConnected && target == ProjectMode::Internal) {
            StopMiracastDisplay(miracastDevicePath);
            DismissAndExit();
            return;
        }
        if (target != initialMode) {
            // Match genuine Windows 8.1/10 DisplaySwitch!CProjectionUI::ChangeTopology:
            // cloak before changing display topology; skip pre-cloaking when the
            // topology is unchanged so CSlideOutCharm (0x53) plays cleanly.
            CloakPopupWindow();
            const LONG rc = ApplyProjectMode(target);
            if (rc != ERROR_SUCCESS) {
                if (ShowErrorUi(
                        9341u,
                        L"We couldn\u2019t find another screen to connect to. Check your connections and try again.",
                        nullptr, nullptr)) {
                    return;
                }
                DismissAndExit();
                return;
            }
            if (target == ProjectMode::External && pPopup && ShouldConfirmExternalOnlySwitch()) {
                if (ShowExternalConfirmation()) {
                    return;
                }
                // Confirmation UI could not be shown; revert immediately so the user
                // is never stranded on a black disconnected external display.
                ApplyProjectMode(initialMode);
            }
        }
        DismissAndExit();
    }

    void HandleConfirmChoice(bool keepChanges) {
        if (!inConfirmation) return;
        if (hwndIpc && IsWindow(hwndIpc)) {
            KillTimer(hwndIpc, kTimerConfirmRevert);
        }
        if (keepChanges) {
            revertOnConfirmDismiss = false;
        } else if (revertOnConfirmDismiss) {
            revertOnConfirmDismiss = false;
            // Match DisplaySwitch!CProjectionUI::RevertTopology: cloak before SetDisplayConfig.
            CloakPopupWindow();
            LONG rc = ApplyProjectMode(initialMode);
            if (rc != ERROR_SUCCESS &&
                ShowErrorUi(
                    9341u,
                    L"We couldn\u2019t find another screen to connect to. Check your connections and try again.",
                    nullptr, nullptr)) {
                return;
            }
        }
        DismissAndExit();
    }

    void OnConfirmTimerTick() {
        if (!inConfirmation) return;
        --revertSecondsRemaining;
        if (revertSecondsRemaining <= 0) {
            HandleConfirmChoice(/*keepChanges=*/false);
            return;
        }
        UpdateConfirmationCountdownText();
    }

    void DismissAndExit() {
        if (dismissing) return;
        if (pPopup) {
            // Match genuine Windows 8.1/10 DisplaySwitch: call IPopupBase::Dismiss()
            // WITHOUT pre-setting `dismissing`, so CPopupWindowImpl::DismissWindow()
            // fires put_DismissEvent -> OnPopupDismissStarting() -> IPopupBase::Destroy()
            // -> _HideWindow() -> TryToReturnActivation(10000) -> CSlideOutCharm (0x53)
            // and waits for put_DestroyEvent after the 750ms hide delay timer.
            DismissPopupWindow(pPopup);
            if (!dismissing) {
                OnPopupDismissStarting(inConfirmation);
            }
            return;
        }
        dismissing = true;
        if (hKbdHook) {
            UnhookWindowsHookEx(hKbdHook);
            hKbdHook = nullptr;
        }
        if (hwndIpc && IsWindow(hwndIpc)) {
            KillTimer(hwndIpc, kTimerWatchdog);
            KillTimer(hwndIpc, kTimerAutoCommit);
            KillTimer(hwndIpc, kTimerConfirmRevert);
        }
        if (hwndStandaloneHost && IsWindow(hwndStandaloneHost)) {
            ShowWindow(hwndStandaloneHost, SW_HIDE);
        }
        PostQuitMessage(0);
    }

    void OnPopupDismissStarting(bool fromConfirmation) {
        if (suppressDismissQuit && !fromConfirmation) {
            return;
        }
        if (inConfirmation && revertOnConfirmDismiss) {
            revertOnConfirmDismiss = false;
            CloakPopupWindow();
            ApplyProjectMode(initialMode);
        }
        if (dismissing) return;
        dismissing = true;
        if (hKbdHook) {
            UnhookWindowsHookEx(hKbdHook);
            hKbdHook = nullptr;
        }
        if (hwndIpc && IsWindow(hwndIpc)) {
            KillTimer(hwndIpc, kTimerWatchdog);
            KillTimer(hwndIpc, kTimerAutoCommit);
            KillTimer(hwndIpc, kTimerConfirmRevert);
        }
        if (pPopup) {
            // Match genuine DisplaySwitch!CProjectionUIController::OnDismiss:
            // detach DismissEvent (leaving DestroyEvent wired) and call IPopupBase::Destroy()
            // (vtable[37]) so CPopupWindowImpl runs HideWindow() -> TryToReturnActivation()
            // and defers HWND teardown for the 750ms GetHideAnimationDelay() timer.
            auto** pvt = *reinterpret_cast<void***>(pPopup);
            using FnPutEvent = HRESULT(STDMETHODCALLTYPE*)(void*, IUnknown*);
            reinterpret_cast<FnPutEvent>(pvt[21])(pPopup, nullptr);
            if (dismissCb) {
                dismissCb->DetachOwner();
                dismissCb->Release();
                dismissCb = nullptr;
            }
            DestroyPopupWindow(pPopup);
            if (hwndIpc && IsWindow(hwndIpc)) {
                SetTimer(hwndIpc, kTimerDismissQuit, 1100, nullptr);
                return;
            }
        }
        CleanupHookAndCallbacks();
        PostQuitMessage(0);
    }

    void OnPopupDestroyed(bool fromConfirmation) {
        if (suppressDismissQuit && !fromConfirmation) {
            return;
        }
        if (inConfirmation && revertOnConfirmDismiss) {
            revertOnConfirmDismiss = false;
            ApplyProjectMode(initialMode);
        }
        CleanupHookAndCallbacks();
        PostQuitMessage(0);
    }

    static LRESULT CALLBACK LowLevelKbdProc(int nCode, WPARAM wp, LPARAM lp) {
        if (nCode == HC_ACTION && g_activeProjectionSession && lp) {
            const auto* kb = reinterpret_cast<const KBDLLHOOKSTRUCT*>(lp);
            auto* sess = g_activeProjectionSession;
            const bool isKeyUp = (wp == WM_KEYUP || wp == WM_SYSKEYUP);
            const bool isKeyDown = (wp == WM_KEYDOWN || wp == WM_SYSKEYDOWN);
            if (isKeyUp && (kb->vkCode == VK_LWIN || kb->vkCode == VK_RWIN) && sess->cycledWithWinKey) {
                sess->cycledWithWinKey = false;
                if (sess->hwndIpc && IsWindow(sess->hwndIpc)) {
                    PostMessageW(sess->hwndIpc, kWmDisplaySwitchCommit, 0, 0);
                }
            } else if (isKeyDown && kb->vkCode == VK_TAB &&
                       ((GetAsyncKeyState(VK_LMENU) & 0x8000) || (GetAsyncKeyState(VK_RMENU) & 0x8000))) {
                // Matches Win8.1 CProjectionUIController::OnKeyboardProc+0x10f: Alt+Tab dismisses flyout.
                if (sess->hwndIpc && IsWindow(sess->hwndIpc)) {
                    PostMessageW(sess->hwndIpc, kWmDisplaySwitchDismiss, 0, 0);
                }
            } else if (isKeyDown && kb->vkCode == 'P' &&
                       ((GetAsyncKeyState(VK_LWIN) & 0x8000) || (GetAsyncKeyState(VK_RWIN) & 0x8000))) {
                bool rev = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
                if (sess->hwndIpc && IsWindow(sess->hwndIpc)) {
                    // Send a benign mask key so releasing Win afterwards does not pop open the Start Menu.
                    INPUT maskInputs[2]{};
                    maskInputs[0].type = INPUT_KEYBOARD;
                    maskInputs[0].ki.wVk = 0xFF;
                    maskInputs[1].type = INPUT_KEYBOARD;
                    maskInputs[1].ki.wVk = 0xFF;
                    maskInputs[1].ki.dwFlags = KEYEVENTF_KEYUP;
                    SendInput(2, maskInputs, sizeof(INPUT));
                    PostMessageW(sess->hwndIpc, kWmDisplaySwitchCycle, rev ? 1 : 0, 1);
                    return 1;
                }
            }
        }
        return CallNextHookEx(nullptr, nCode, wp, lp);
    }

    static LRESULT CALLBACK StandaloneFallbackWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
        if (msg == WM_ACTIVATE && LOWORD(wp) == WA_INACTIVE) {
            if (g_activeProjectionSession) g_activeProjectionSession->DismissAndExit();
            return 0;
        }
        if (msg == WM_KEYDOWN && wp == VK_ESCAPE) {
            if (g_activeProjectionSession) g_activeProjectionSession->DismissAndExit();
            return 0;
        }
        if (msg == WM_CLOSE || msg == WM_DESTROY) {
            PostQuitMessage(0);
            return 0;
        }
        return DefWindowProcW(hwnd, msg, wp, lp);
    }

    bool ShowStandaloneUifileFallback(bool showConnectLink) {
        if (!g_dui.TouchHwndElementCreate && !g_dui.HwndElementCreate) return false;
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

        HINSTANCE hMod = GetModInstance();
        static constexpr wchar_t kFallbackClass[] = L"CharmTray_ProjectionFallbackHost";
        DWORD bgAbgr = GetImmersiveColorByName(L"ImmersiveSaturatedBackground", RGB(0x18, 0x00, 0x52));
        if (!hStandaloneBgBrush) {
            hStandaloneBgBrush = CreateSolidBrush(RGB(GetRValue(bgAbgr), GetGValue(bgAbgr), GetBValue(bgAbgr)));
        }
        WNDCLASSEXW wcx{};
        wcx.cbSize = sizeof(wcx);
        wcx.lpfnWndProc = StandaloneFallbackWndProc;
        wcx.hInstance = hMod;
        wcx.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wcx.hbrBackground = hStandaloneBgBrush;
        wcx.lpszClassName = kFallbackClass;
        RegisterClassExW(&wcx);

        HMODULE hU32 = GetModuleHandleW(L"user32.dll");
        auto pCwib = hU32 ? reinterpret_cast<FnCreateWindowInBand>(GetProcAddress(hU32, "CreateWindowInBand")) : nullptr;
        DWORD exStyle = WS_EX_TOPMOST | WS_EX_TOOLWINDOW;
        DWORD style = WS_POPUP | WS_CLIPCHILDREN | WS_CLIPSIBLINGS;
        HWND hwnd = pCwib
            ? pCwib(exStyle, kFallbackClass, L"Project", style, x, y, width, height, nullptr, nullptr, hMod, nullptr, kZbidImmersiveEdgy)
            : nullptr;
        if (!hwnd) {
            hwnd = CreateWindowExW(exStyle, kFallbackClass, L"Project", style, x, y, width, height, nullptr, nullptr, hMod, nullptr);
        }
        if (!hwnd) return false;

        DWORD cookie = 0;
        void* pHwndElem = nullptr;
        HRESULT hr = g_dui.TouchHwndElementCreate
            ? g_dui.TouchHwndElementCreate(hwnd, true, 0, nullptr, &cookie, &pHwndElem)
            : g_dui.HwndElementCreate(hwnd, true, 0, nullptr, &cookie, &pHwndElem);
        if (FAILED(hr) || !pHwndElem) {
            DestroyWindow(hwnd);
            return false;
        }
        if (g_dui.ElemSetBackgroundColor) {
            g_dui.ElemSetBackgroundColor(pHwndElem, AbgrToDuiArgb(bgAbgr));
        }

        void* root = BuildSelectorElementTree(showConnectLink);
        if (!root) {
            if (cookie) g_dui.ElemEndDefer(pHwndElem, cookie);
            DestroyWindow(hwnd);
            return false;
        }
        g_dui.ElemAdd(pHwndElem, root);
        if (cookie) g_dui.ElemEndDefer(pHwndElem, cookie);

        selectorRoot = root;
        auto* sl = new SelectorDuiListener();
        sl->session = this;
        selectorListener = sl;
        g_dui.ElemAddListener(root, sl);

        hwndStandaloneHost = hwnd;
        hwndPopup = hwnd;
        ShowWindow(hwnd, SW_SHOWNORMAL);
        ActivateCharmPopupForeground(hwnd);
        SetSelection(initialMode);
        seenPopupVisible = true;
        popupShownTick = GetTickCount64();
        return true;
    }

    HRESULT CreateAndShow(IUnknown* pPrevPopup, const wchar_t* pszTitle, BOOL bHideConnectLink) {
        if (pPopup || hwndStandaloneHost) {
            return HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS);
        }
        if (hwndIpc && IsWindow(hwndIpc)) {
            KillTimer(hwndIpc, kTimerServerIdle);
        }

        isDefaultDesktop = IsCurrentDesktopDefault();
        if (!IsProjectionAvailable()) {
            if (ShowErrorUi(
                    9340u,
                    L"Your PC can\u2019t project to another screen. Try reinstalling the driver or using a different video card.",
                    pPrevPopup, pszTitle)) {
                return S_OK;
            }
            return E_FAIL;
        }

        miracastConnected = FindConnectedMiracastDevicePath(miracastDevicePath);
        ProjectMode cur = GetCurrentProjectMode();
        if (cur == ProjectMode::Unknown) cur = ProjectMode::Internal;
        initialMode = cur;
        selectedMode = cur;

        // Exact Windows 8.1 / 10 CProjectionUI::_CreateAndShowProjectionUI condition:
        // Win+P passes bHideConnectLink=TRUE (link hidden); Devices -> Project passes FALSE
        // and only shows the link when Miracast is supported and not currently connected.
        const bool showConnectLink =
            isDefaultDesktop && !bHideConnectLink && !miracastConnected && IsMiracastProjectionSupported();

        IUnknown* createdPopup = nullptr;
        if (CreateCharmPopupWindow(pPrevPopup, pszTitle, &createdPopup) && createdPopup) {
            void* root = BuildSelectorElementTree(showConnectLink);
            if (!root) {
                createdPopup->Release();
                return E_FAIL;
            }

            selectorRoot = root;
            auto* sl = new SelectorDuiListener();
            sl->session = this;
            selectorListener = sl;
            g_dui.ElemAddListener(root, sl);

            auto** pvt = *reinterpret_cast<void***>(createdPopup);
            using FnPutEvent = HRESULT(STDMETHODCALLTYPE*)(void*, IUnknown*);
            using FnShowPopup = HRESULT(STDMETHODCALLTYPE*)(void*);

            auto* cbDismiss = new PopupDismissCallback(this, /*isConfirmation=*/false, /*isDestroyEvent=*/false);
            auto* cbDestroy = new PopupDismissCallback(this, /*isConfirmation=*/false, /*isDestroyEvent=*/true);
            dismissCb = cbDismiss;
            destroyCb = cbDestroy;
            reinterpret_cast<FnPutEvent>(pvt[21])(createdPopup, cbDismiss);
            reinterpret_cast<FnPutEvent>(pvt[40])(createdPopup, cbDestroy);

            if (g_dui.ElemSetLayoutPos) g_dui.ElemSetLayoutPos(root, 4 /*LP_Client*/);
            int setDuiSlot = 43;
            HRESULT hr = SetPopupDuiContent(createdPopup, root, &setDuiSlot);
            if (FAILED(hr)) {
                LogHResult(L"DisplaySwitch(UIFILE #9300): SetDUIContent", hr);
                DetachEventCallbacks();
                createdPopup->Release();
                // ElemDestroy detaches & deletes selectorListener via OnListenerDetach (no double-free!)
                g_dui.ElemDestroy(root, false);
                selectorRoot = nullptr;
                return hr;
            }

            pPopup = createdPopup;
            hr = reinterpret_cast<FnShowPopup>(pvt[34])(pPopup);
            hwndPopup = QueryPopupExactHwnd(pPopup);
            if (FAILED(hr) || !hwndPopup) {
                LogHResult(L"DisplaySwitch(UIFILE #9300): CCharmWindow::Show", hr);
                ReleasePopup();
                return FAILED(hr) ? hr : E_FAIL;
            }

            ActivateCharmPopupForeground(hwndPopup);
            SetSelection(initialMode);
            seenPopupVisible = IsWindowVisible(hwndPopup) != FALSE;
            seenPopupUncloaked = (GetWindowCloakedState(hwndPopup) == 0);
            popupShownTick = GetTickCount64();

            hKbdHook = SetWindowsHookExW(WH_KEYBOARD_LL, LowLevelKbdProc, GetModuleHandleW(nullptr), 0);
            if (hwndIpc && IsWindow(hwndIpc)) {
                SetTimer(hwndIpc, kTimerWatchdog, 120, nullptr);
            }
            ModLog(L"DisplaySwitch: shown genuine UIFILE #9300 CCharmWindow hwnd=%p prevPopup=%p setDuiSlot=%d showConnectLink=%d mode=%d",
                   hwndPopup, pPrevPopup, setDuiSlot, showConnectLink ? 1 : 0, static_cast<int>(initialMode));
            return S_OK;
        }

        // Fallback for environments where Windows.UI.Immersive CCharmWindow cannot be instantiated
        if (ShowStandaloneUifileFallback(showConnectLink)) {
            hKbdHook = SetWindowsHookExW(WH_KEYBOARD_LL, LowLevelKbdProc, GetModuleHandleW(nullptr), 0);
            if (hwndIpc && IsWindow(hwndIpc)) {
                SetTimer(hwndIpc, kTimerWatchdog, 120, nullptr);
            }
            ModLog(L"DisplaySwitch: shown UIFILE #9300 standalone fallback hwnd=%p", hwndStandaloneHost);
            return S_OK;
        }
        return E_FAIL;
    }

    HRESULT ExecuteCommand(int cmd, BOOL bAutoCommit) {
        if (!pPopup && !hwndStandaloneHost) return E_UNEXPECTED;
        switch (cmd) {
            case 1: CycleSelection(/*reverse=*/false, /*fromWinPKey=*/true); break;
            case 2: CycleSelection(/*reverse=*/true,  /*fromWinPKey=*/true); break;
            case 3: SetSelection(ProjectMode::Internal); break;
            case 4: SetSelection(ProjectMode::Clone);    break;
            case 5: SetSelection(ProjectMode::Extend);   break;
            case 6: SetSelection(ProjectMode::External); break;
            default: return E_UNEXPECTED;
        }
        if (bAutoCommit && hwndIpc && IsWindow(hwndIpc)) {
            SetTimer(hwndIpc, kTimerAutoCommit, 1000, nullptr);
        }
        return S_OK;
    }
};

HRESULT STDMETHODCALLTYPE PopupDismissCallback::Invoke(IUnknown*) {
    if (m_owner) {
        if (m_isDestroyEvent) {
            m_owner->OnPopupDestroyed(m_isConfirmation);
        } else {
            m_owner->OnPopupDismissStarting(m_isConfirmation);
        }
    }
    return S_OK;
}

void SelectorDuiListener::OnListenerDetach(void*) {
    if (session && session->selectorListener == this) {
        session->selectorListener = nullptr;
    }
    delete this;
}

void SelectorDuiListener::OnListenedInput(void*, void* pInput) {
    if (!session || !pInput) return;
    auto* inp = reinterpret_cast<DuiInputEvent*>(pInput);
    if (inp->nDevice != 1 /* GINPUT_KEYBOARD */) return;
    if (inp->nCode != 0 /* GKEY_DOWN */ && inp->nCode != 3 /* GKEY_REPEAT */) return;

    // Matches Win8.1 CProjectionUIController::OnListenedInput wrap-around Up/Down,
    // Enter/Space commit, and Escape dismiss.
    if (inp->ch == VK_UP) {
        session->CycleSelection(/*reverse=*/true, /*fromWinPKey=*/false);
        inp->fHandled = true;
    } else if (inp->ch == VK_DOWN) {
        session->CycleSelection(/*reverse=*/false, /*fromWinPKey=*/false);
        inp->fHandled = true;
    } else if (inp->ch == VK_ESCAPE) {
        session->DismissAndExit();
        inp->fHandled = true;
    } else if (inp->ch == VK_RETURN || inp->ch == VK_SPACE) {
        // Let ConnectToDifferentDisplayLink handle its own Enter/Space activation
        void* cur = inp->peTarget;
        for (int depth = 0; cur && depth < 4; ++depth) {
            ATOM id = g_dui.ElemGetID ? g_dui.ElemGetID(cur) : 0;
            if (id && id == g_dui.StrToID(L"ConnectToDifferentDisplayLink")) {
                return;
            }
            cur = g_dui.ElemGetParent ? g_dui.ElemGetParent(cur) : nullptr;
        }
        session->CommitSelectedMode();
        inp->fHandled = true;
    }
}

void SelectorDuiListener::OnListenedEvent(void*, DuiEvent* ev) {
    if (!session || !ev || !ev->peTarget || !g_dui.IsClickEvent(ev)) return;

    void* cur = ev->peTarget;
    for (int depth = 0; cur && depth < 4; ++depth) {
        for (int i = 0; i < 4; ++i) {
            if (session->tiles[i].tile && cur == session->tiles[i].tile) {
                session->selectedMode = session->tiles[i].mode;
                session->CommitSelectedMode();
                ev->fHandled = true;
                return;
            }
        }
        ATOM id = g_dui.ElemGetID ? g_dui.ElemGetID(cur) : 0;
        if (id && id == g_dui.StrToID(L"ConnectToDifferentDisplayLink")) {
            if (session->isDefaultDesktop && !g_dsDrain.IsUnloading()) {
                g_dsDrain.activeCalls.fetch_add(1, std::memory_order_acq_rel);
                g_wirelessConnectActive.fetch_add(1, std::memory_order_acq_rel);
                if (!QueueUserWorkItem(OpenWirelessConnectFlowThread, nullptr, WT_EXECUTEDEFAULT)) {
                    g_wirelessConnectActive.fetch_sub(1, std::memory_order_acq_rel);
                    g_dsDrain.activeCalls.fetch_sub(1, std::memory_order_acq_rel);
                }
            }
            session->DismissAndExit();
            ev->fHandled = true;
            return;
        }
        cur = g_dui.ElemGetParent ? g_dui.ElemGetParent(cur) : nullptr;
    }
}

void ConfirmDuiListener::OnListenerDetach(void*) {
    if (session && session->confirmListener == this) {
        session->confirmListener = nullptr;
    }
    delete this;
}

void ConfirmDuiListener::OnListenedEvent(void*, DuiEvent* ev) {
    if (!session || !ev || !ev->peTarget || !g_dui.IsClickEvent(ev)) return;
    void* cur = ev->peTarget;
    for (int depth = 0; cur && depth < 3; ++depth) {
        ATOM id = g_dui.ElemGetID ? g_dui.ElemGetID(cur) : 0;
        if (id == g_dui.StrToID(L"YesButton")) {
            session->HandleConfirmChoice(/*keepChanges=*/true);
            ev->fHandled = true;
            return;
        }
        if (id == g_dui.StrToID(L"NoButton")) {
            session->HandleConfirmChoice(/*keepChanges=*/false);
            ev->fHandled = true;
            return;
        }
        cur = g_dui.ElemGetParent ? g_dui.ElemGetParent(cur) : nullptr;
    }
}

// Singleton COM object + ClassFactory implementing CLSID_ProjectionUI / IID_IProjectionUI
class ProjectionUiComObject final : public IProjectionUI_ {
    std::atomic<LONG> m_refs{1};
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, kIidProjectionUI)) {
            *ppv = static_cast<IProjectionUI_*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return static_cast<ULONG>(++m_refs); }
    ULONG STDMETHODCALLTYPE Release() override {
        LONG r = --m_refs;
        if (r == 0) delete this;
        return static_cast<ULONG>(r);
    }
    HRESULT STDMETHODCALLTYPE CreateAndShow(
        IUnknown* pPrevPopup, const wchar_t* pszTitle, BOOL bHideConnectLink) override {
        if (!g_activeProjectionSession) return E_UNEXPECTED;
        return g_activeProjectionSession->CreateAndShow(pPrevPopup, pszTitle, bHideConnectLink);
    }
    HRESULT STDMETHODCALLTYPE Command(int cmd, BOOL bAutoCommit) override {
        if (!g_activeProjectionSession) return E_UNEXPECTED;
        return g_activeProjectionSession->ExecuteCommand(cmd, bAutoCommit);
    }
};

class ProjectionUiClassFactory final : public IClassFactory {
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        if (IsEqualIID(riid, IID_IUnknown) || IsEqualIID(riid, IID_IClassFactory)) {
            *ppv = static_cast<IClassFactory*>(this);
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return 2; }
    ULONG STDMETHODCALLTYPE Release() override { return 1; }
    HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown* pUnkOuter, REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        *ppv = nullptr;
        if (pUnkOuter) return CLASS_E_NOAGGREGATION;
        auto* obj = new ProjectionUiComObject();
        HRESULT hr = obj->QueryInterface(riid, ppv);
        obj->Release();
        return hr;
    }
    HRESULT STDMETHODCALLTYPE LockServer(BOOL) override { return S_OK; }
};

LRESULT CALLBACK DisplaySwitchIpcWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto* sess = g_activeProjectionSession;
    if (msg == kWmDisplaySwitchCycle) {
        if (sess) sess->CycleSelection(wp != 0, lp != 0);
        return 0;
    }
    if (msg == kWmDisplaySwitchFocus) {
        if (sess && sess->hwndPopup && IsWindow(sess->hwndPopup)) {
            ActivateCharmPopupForeground(sess->hwndPopup);
        }
        return 0;
    }
    if (msg == kWmDisplaySwitchCommit) {
        if (sess) sess->CommitSelectedMode();
        return 0;
    }
    if (msg == kWmDisplaySwitchDismiss) {
        if (sess) {
            if (sess->inConfirmation) sess->HandleConfirmChoice(/*keepChanges=*/false);
            else sess->DismissAndExit();
        }
        return 0;
    }
    if (msg == WM_TIMER && sess) {
        if (wp == kTimerServerIdle) {
            KillTimer(hwnd, kTimerServerIdle);
            if (!sess->pPopup && !sess->hwndStandaloneHost) {
                PostQuitMessage(0);
            }
            return 0;
        }
        if (wp == kTimerAutoCommit) {
            KillTimer(hwnd, kTimerAutoCommit);
            sess->CommitSelectedMode();
            return 0;
        }
        if (wp == kTimerConfirmRevert) {
            sess->OnConfirmTimerTick();
            return 0;
        }
        if (wp == kTimerDismissQuit) {
            KillTimer(hwnd, kTimerDismissQuit);
            sess->OnPopupDestroyed(sess->inConfirmation);
            return 0;
        }
        if (wp == kTimerWatchdog && !sess->suppressDismissQuit) {
            HWND hPop = sess->hwndPopup;
            const bool alive = (hPop && IsWindow(hPop));
            if (!alive) {
                if (sess->dismissing || sess->seenPopupVisible ||
                    (sess->popupShownTick != 0 && GetTickCount64() - sess->popupShownTick > 3000)) {
                    sess->OnPopupDestroyed(sess->inConfirmation);
                }
                return 0;
            }
            const DWORD cloakState = GetWindowCloakedState(hPop);
            if (cloakState == 0) {
                sess->seenPopupUncloaked = true;
            } else if (!sess->dismissing && !sess->seenPopupUncloaked &&
                       sess->popupShownTick != 0 &&
                       GetTickCount64() - sess->popupShownTick >= 450) {
                ModLog(L"DisplaySwitch: popup still cloaked after 450ms; forcing uncloak fail-safe");
                ForceUncloakTree(hPop);
                sess->seenPopupUncloaked = true;
            }
            if (IsWindowVisible(hPop)) {
                sess->seenPopupVisible = true;
            } else if (!sess->dismissing &&
                       (sess->seenPopupVisible ||
                        (sess->popupShownTick != 0 && GetTickCount64() - sess->popupShownTick > 3000))) {
                sess->OnPopupDismissStarting(sess->inConfirmation);
            }
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int RunDisplaySwitchProjectionServer(bool embeddingMode, bool fromDevicesArg, bool reverseArg) {
    const bool isDefaultDesktop = IsCurrentDesktopDefault();

    // When invoked directly on WinSta0\Default (e.g. Win+P), act as the genuine Windows 8.1 wWinMain COM client
    // to CLSID_ProjectionUI so all instances share the single out-of-proc COM server seamlessly.
    if (!embeddingMode && isDefaultDesktop) {
        HRESULT hrCom = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        if (SUCCEEDED(hrCom)) {
            IProjectionUI_* pProj = nullptr;
            HRESULT hr = CoCreateInstance(
                kClsidProjectionUI, nullptr, CLSCTX_LOCAL_SERVER,
                kIidProjectionUI, reinterpret_cast<void**>(&pProj));
            if (SUCCEEDED(hr) && pProj) {
                CoAllowSetForegroundWindow(pProj, nullptr);
                // Matches genuine Windows 8.1 & Windows 10 DisplaySwitch!wWinMain:
                // direct Win+P invocation ALWAYS passes bHideConnectLink = TRUE.
                hr = pProj->CreateAndShow(nullptr, nullptr, TRUE);
                if (hr == HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS)) {
                    hr = pProj->Command(reverseArg ? 2 : 1, FALSE);
                }
                pProj->Release();
                CoUninitialize();
                if (SUCCEEDED(hr)) {
                    return 0;
                }
            } else {
                CoUninitialize();
            }
        }
    }

    // In-process single-instance check (used for WinSta0\Winlogon Secure Desktop or direct fallback)
    if (!embeddingMode) {
        if (HWND existing = FindWindowW(kDisplaySwitchIpcClass, nullptr)) {
            if (fromDevicesArg) {
                PostMessageW(existing, kWmDisplaySwitchFocus, 0, 0);
            } else {
                PostMessageW(existing, kWmDisplaySwitchCycle, reverseArg ? 1 : 0, 1);
            }
            return 0;
        }
    }

    using FnRoInit = HRESULT(WINAPI*)(int);
    using FnRoUninit = void(WINAPI*)();
    HMODULE hCombase = GetModuleHandleW(L"combase.dll");
    if (!hCombase) hCombase = LoadLibraryExW(L"combase.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    auto pRoInit = hCombase ? reinterpret_cast<FnRoInit>(GetProcAddress(hCombase, "RoInitialize")) : nullptr;
    auto pRoUninit = hCombase ? reinterpret_cast<FnRoUninit>(GetProcAddress(hCombase, "RoUninitialize")) : nullptr;
    bool roOwned = false;
    bool comOwned = false;
    if (pRoInit && SUCCEEDED(pRoInit(0 /*RO_INIT_SINGLETHREADED*/))) {
        roOwned = true;
    } else if (SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) {
        comOwned = true;
    }

    if (!g_dui.Load(/*initProcessIfNeeded=*/true) || !EnsureProjectionDuiClassesRegistered()) {
        ModLog(L"DisplaySwitch: failed to initialize DirectUI or register TopologyList/TopologyTile");
        if (roOwned && pRoUninit) pRoUninit();
        else if (comOwned) CoUninitialize();
        return 1;
    }

    HINSTANCE hSelf = GetModInstance();
    WNDCLASSW wc{};
    wc.lpfnWndProc = DisplaySwitchIpcWndProc;
    wc.hInstance = hSelf;
    wc.lpszClassName = kDisplaySwitchIpcClass;
    RegisterClassW(&wc);

    HWND hwndIpc = CreateWindowExW(
        0, kDisplaySwitchIpcClass, L"", 0, 0, 0, 0, 0,
        nullptr, nullptr, hSelf, nullptr);

    int exitCode = 0;
    {
        NativeProjectionSession session;
        session.hwndIpc = hwndIpc;
        session.isDefaultDesktop = isDefaultDesktop;
        g_activeProjectionSession = &session;

        ProjectionUiClassFactory classFactory;
        DWORD regCookie = 0;
        bool registeredCom = false;
        if (isDefaultDesktop) {
            HRESULT hrReg = CoRegisterClassObject(
                kClsidProjectionUI, &classFactory, CLSCTX_LOCAL_SERVER, REGCLS_MULTIPLEUSE, &regCookie);
            registeredCom = SUCCEEDED(hrReg);
            if (!registeredCom) {
                LogHResult(L"DisplaySwitch: CoRegisterClassObject(CLSID_ProjectionUI)", hrReg);
            }
        }

        bool runLoop = true;
        if (embeddingMode) {
            if (hwndIpc) SetTimer(hwndIpc, kTimerServerIdle, 5000, nullptr);
        } else {
            HRESULT hrShow = session.CreateAndShow(nullptr, nullptr, TRUE);
            if (FAILED(hrShow)) {
                runLoop = false;
                exitCode = 1;
            } else if (reverseArg) {
                session.ExecuteCommand(2, FALSE);
            }
        }

        if (runLoop) {
            MSG msg{};
            while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
                if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE) {
                    if (session.inConfirmation) {
                        session.HandleConfirmChoice(/*keepChanges=*/false);
                    } else {
                        session.DismissAndExit();
                    }
                    continue;
                }
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }

        if (registeredCom) {
            CoRevokeClassObject(regCookie);
        }
        session.CleanupHookAndCallbacks();
        session.ReleasePopup();
        g_activeProjectionSession = nullptr;
    }

    // If ConnectToDifferentDisplayLink launched an async COM handoff, give it up to 2s to finish
    // before wWinMain returns and ExitProcess terminates worker threads.
    if (g_wirelessConnectActive.load(std::memory_order_acquire) > 0) {
        const ULONGLONG deadline = GetTickCount64() + 2000;
        while (g_wirelessConnectActive.load(std::memory_order_acquire) > 0 && GetTickCount64() < deadline) {
            Sleep(15);
        }
    }

    if (hwndIpc && IsWindow(hwndIpc)) {
        DestroyWindow(hwndIpc);
    }
    UnregisterClassW(kDisplaySwitchIpcClass, hSelf);
    UnregisterClassW(L"CharmTray_ProjectionFallbackHost", hSelf);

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
    return exitCode;
}

bool IsJunkPdbSymbol(const wchar_t* s) {
    if (!s || !*s) return true;
    return wcsstr(s, L"[thunk]") != nullptr ||
           wcsstr(s, L"adjustor") != nullptr ||
           wcsstr(s, L"::`1'::") != nullptr ||
           wcsstr(s, L"dtor$") != nullptr ||
           wcsstr(s, L"catch$") != nullptr ||
           wcsstr(s, L"<lambda") != nullptr;
}

// In-memory override for HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\ImmersiveShell\DevicesFlow\IsActive = 0.
// Used inside DisplaySwitch.exe (Windows 10 1507–22H2 where Microsoft's genuine CProjectionUI is still intact)
// and scoped inside explorer.exe twinui!LaunchDisplaySwitchUI so Devices -> Project always activates
// CLSID_ProjectionUI with zero persistent registry writes.
using FnRegGetValueW = LSTATUS(WINAPI*)(
    HKEY hkey, LPCWSTR lpSubKey, LPCWSTR lpValue, DWORD dwFlags,
    LPDWORD pdwType, PVOID pvData, LPDWORD pcbData);

bool TryOverrideDevicesFlowIsActive(
    HKEY hkey, LPCWSTR lpSubKey, LPCWSTR lpValue, DWORD dwFlags,
    LPDWORD pdwType, PVOID pvData, LPDWORD pcbData, LSTATUS& outStatus) {
    if (hkey != HKEY_LOCAL_MACHINE || !lpSubKey || !lpValue) {
        return false;
    }
    if (_wcsicmp(lpValue, L"IsActive") != 0 ||
        _wcsicmp(lpSubKey, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\ImmersiveShell\\DevicesFlow") != 0) {
        return false;
    }
    const DWORD typeMask = dwFlags & 0x0000FFFFu;
    if (typeMask != 0 && (typeMask & RRF_RT_REG_DWORD) == 0 && typeMask != RRF_RT_ANY) {
        return false;
    }
    if (pdwType) {
        *pdwType = REG_DWORD;
    }
    if (!pvData) {
        if (pcbData) {
            *pcbData = sizeof(DWORD);
        }
        outStatus = ERROR_SUCCESS;
        return true;
    }
    if (!pcbData) {
        outStatus = ERROR_INVALID_PARAMETER;
        return true;
    }
    if (*pcbData < sizeof(DWORD)) {
        *pcbData = sizeof(DWORD);
        outStatus = ERROR_MORE_DATA;
        return true;
    }
    *reinterpret_cast<DWORD*>(pvData) = 0;
    *pcbData = sizeof(DWORD);
    outStatus = ERROR_SUCCESS;
    return true;
}

FnRegGetValueW g_origDisplaySwitchRegGetValueW = nullptr;

LSTATUS WINAPI DisplaySwitch_RegGetValueW_Hook(
    HKEY hkey, LPCWSTR lpSubKey, LPCWSTR lpValue, DWORD dwFlags,
    LPDWORD pdwType, PVOID pvData, LPDWORD pcbData) {
    wh_common::ActiveHookGuard guard(g_dsDrain);
    if (!guard.IsUnloading()) {
        const auto s = GetNativeSettingsSnapshot();
        if (s.restoreDevices) {
            LSTATUS st = ERROR_SUCCESS;
            if (TryOverrideDevicesFlowIsActive(hkey, lpSubKey, lpValue, dwFlags, pdwType, pvData, pcbData, st)) {
                return st;
            }
        }
    }
    return g_origDisplaySwitchRegGetValueW
        ? g_origDisplaySwitchRegGetValueW(hkey, lpSubKey, lpValue, dwFlags, pdwType, pvData, pcbData)
        : ERROR_FILE_NOT_FOUND;
}

bool HookDisplaySwitchDevicesFlowRegRead() {
    HMODULE hKb = GetModuleHandleW(L"kernelbase.dll");
    if (!hKb) hKb = GetModuleHandleW(L"advapi32.dll");
    void* pRegGetValue = hKb ? reinterpret_cast<void*>(GetProcAddress(hKb, "RegGetValueW")) : nullptr;
    if (!pRegGetValue) {
        ModLog(L"InitDisplaySwitchHooks: RegGetValueW not found for native CProjectionUI override");
        return false;
    }
    if (!Wh_SetFunctionHook(pRegGetValue, reinterpret_cast<void*>(DisplaySwitch_RegGetValueW_Hook),
                            reinterpret_cast<void**>(&g_origDisplaySwitchRegGetValueW))) {
        ModLog(L"InitDisplaySwitchHooks: Wh_SetFunctionHook(RegGetValueW) failed");
        return false;
    }
    return true;
}

using FnDisplaySwitchWinMain = int(WINAPI*)(HINSTANCE, HINSTANCE, PWSTR, int);
FnDisplaySwitchWinMain g_origDisplaySwitchWinMain = nullptr;

int WINAPI DisplaySwitch_wWinMain_Hook(
    HINSTANCE hInstance, HINSTANCE hPrevInstance, PWSTR lpCmdLine, int nCmdShow) {
    wh_common::ActiveHookGuard guard(g_dsDrain);
    if (!g_dsDrain.IsUnloading()) {
        auto s = GetNativeSettingsSnapshot();
        if (s.restoreDevices) {
            bool fromDevices = false;
            const DisplaySwitchCliCmd cli = ParseDisplaySwitchCli(GetCommandLineW(), fromDevices);
            // Leave headless scripting switches (/internal, /clone, /extend, /external) to original wWinMain;
            // intercept -Embedding (CLSID_ProjectionUI COM server), Win+P (None), and /reverse.
            if (cli == DisplaySwitchCliCmd::Embedding ||
                cli == DisplaySwitchCliCmd::None ||
                cli == DisplaySwitchCliCmd::CyclePrev) {
                ModLog(L"DisplaySwitch::wWinMain hook: running genuine UIFILE #9300 Project UI (cli=%d, fromDevices=%d, defaultDesktop=%d)",
                       static_cast<int>(cli), fromDevices ? 1 : 0, IsCurrentDesktopDefault() ? 1 : 0);
                return RunDisplaySwitchProjectionServer(
                    cli == DisplaySwitchCliCmd::Embedding,
                    fromDevices,
                    cli == DisplaySwitchCliCmd::CyclePrev);
            }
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
    bool hasNativeProjectionUi = false;
    WH_FIND_SYMBOL sym{};
    HANDLE hFind = Wh_FindFirstSymbol(hSelf, nullptr, &sym);
    if (hFind) {
        do {
            if (!sym.symbol || !sym.address) continue;
            if (!addrWinMain && wcscmp(sym.symbol, L"wWinMain") == 0) {
                addrWinMain = sym.address;
                ModLog(L"Matched DisplaySwitch symbol: %ls @ %p", sym.symbol, sym.address);
            } else if (!hasNativeProjectionUi && !IsJunkPdbSymbol(sym.symbol) &&
                       (wcsstr(sym.symbol, L"CProjectionUI::CreateAndShow(") != nullptr ||
                        wcsstr(sym.symbol, L"CProjectionUI::_CreateAndShowProjectionUI(") != nullptr)) {
                hasNativeProjectionUi = true;
                ModLog(L"Detected genuine Windows native %ls @ %p", sym.symbol, sym.address);
            }
            if (addrWinMain && hasNativeProjectionUi) {
                break;
            }
        } while (Wh_FindNextSymbol(hFind, &sym));
        Wh_FindCloseSymbol(hFind);
    }

    // Windows 8.1 and Windows 10 (1507–22H2) still include Microsoft's genuine CProjectionUI
    // inside DisplaySwitch.exe, gated only by HKLM\...\ImmersiveShell\DevicesFlow\IsActive.
    // Override that read in-memory and leave DisplaySwitch.exe's native UI & transitions untouched.
    if (hasNativeProjectionUi) {
        if (!HookDisplaySwitchDevicesFlowRegRead()) {
            return false;
        }
        ModLog(L"InitDisplaySwitchHooks: native CProjectionUI detected — overriding DevicesFlow\\IsActive=0 in-memory (DisplaySwitch.exe untouched)");
        return true;
    }

    if (!addrWinMain) {
        // Offline / symbol-unavailable fallback for Windows 10 (build < 22000) where CProjectionUI is still intact.
        using FnRtlGetVersion = LONG(WINAPI*)(OSVERSIONINFOW*);
        OSVERSIONINFOW osvi{};
        osvi.dwOSVersionInfoSize = sizeof(osvi);
        HMODULE hNt = GetModuleHandleW(L"ntdll.dll");
        auto pRtlGetVersion = hNt ? reinterpret_cast<FnRtlGetVersion>(GetProcAddress(hNt, "RtlGetVersion")) : nullptr;
        if (pRtlGetVersion && pRtlGetVersion(&osvi) == 0 &&
            osvi.dwMajorVersion == 10 && osvi.dwBuildNumber < 22000) {
            if (HookDisplaySwitchDevicesFlowRegRead()) {
                ModLog(L"InitDisplaySwitchHooks: PDB unavailable on Win10 build %lu — overriding DevicesFlow\\IsActive=0 in-memory",
                       osvi.dwBuildNumber);
                return true;
            }
        }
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
    }
    return true;
}

void UninitDisplaySwitchHooks() {
    g_dsDrain.BeginUnloading();
    g_dsDrain.DrainAndPin(L"DisplaySwitchModUninit");
    ModLog(L"DisplaySwitch native Project hooks drained cleanly");
}

// ---------------------------------------------------------------------------
// 4. SEARCH CHARM: Native CoCreateInstance Forwarding Inside CSearchServicesProvider
// ---------------------------------------------------------------------------
using FnCoCreateInstance = HRESULT(WINAPI*)(
    REFCLSID rclsid, LPUNKNOWN pUnkOuter, DWORD dwClsContext, REFIID riid, LPVOID* ppv);
FnCoCreateInstance g_origCoCreateInstance = nullptr;
thread_local bool t_inSearchServicesQs = false;
thread_local bool t_sawSearchCoCreate = false;

HMODULE EnsureExplorerPatcherSearchCharmLoaded() {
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
    return g_hEpSearchCharm;
}

HRESULT TryCreateExplorerPatcherSearchServices(LPUNKNOWN pUnkOuter, REFIID riid, LPVOID* ppv) {
    HMODULE hEp = EnsureExplorerPatcherSearchCharmLoaded();
    if (!hEp) return REGDB_E_CLASSNOTREG;

    using FnDllGetClassObject = HRESULT(STDAPICALLTYPE*)(REFCLSID, REFIID, LPVOID*);
    auto pGetClassObj = reinterpret_cast<FnDllGetClassObject>(GetProcAddress(hEp, "DllGetClassObject"));
    if (!pGetClassObj) return E_NOINTERFACE;

    IClassFactory* pFactory = nullptr;
    HRESULT hr = pGetClassObj(kClsidSearchServices, IID_IClassFactory, reinterpret_cast<void**>(&pFactory));
    if (FAILED(hr) || !pFactory) return hr;

    hr = pFactory->CreateInstance(pUnkOuter, riid, ppv);
    pFactory->Release();
    return hr;
}

HRESULT WINAPI CoCreateInstance_Hook(
    REFCLSID rclsid, LPUNKNOWN pUnkOuter, DWORD dwClsContext, REFIID riid, LPVOID* ppv) {
    wh_common::ActiveHookGuard guard(g_explorerDrain);
    if (t_inSearchServicesQs && !g_explorerDrain.IsUnloading() && IsEqualCLSID(rclsid, kClsidSearchServices)) {
        t_sawSearchCoCreate = true;
        const auto s = GetNativeSettingsSnapshot();
        if (s.restoreSearch && s.preferExplorerPatcherSearch) {
            t_inSearchServicesQs = false;
            HRESULT epHr = TryCreateExplorerPatcherSearchServices(pUnkOuter, riid, ppv);
            t_inSearchServicesQs = true;
            if (SUCCEEDED(epHr) && ppv && *ppv) {
                ModLog(L"CoCreateInstance(CLSID_SearchServices): instantiated genuine Search Charm via ep_search_charm.dll");
                return epHr;
            }
        }
    }
    return g_origCoCreateInstance ? g_origCoCreateInstance(rclsid, pUnkOuter, dwClsContext, riid, ppv) : E_FAIL;
}

// ---------------------------------------------------------------------------
// twinui.dll Hooks
// ---------------------------------------------------------------------------
using FnSettingsUI_Initialize = HRESULT(*)(void* pThis, void* pAppInfo, void* pPopupWindow);
using FnSettingsUI_Show = HRESULT(*)(void* pThis, void* pMonitor);
using FnAppInfo_InitContext = HRESULT(*)(void* pThis, void* pShellSP, void* pMonitor);
using FnDeviceHierarchy_InitializeUI = HRESULT(*)(
    void* pThis, HWND hwnd, LONG flags, void* pPopupWindow, void* pBroker, IUnknown* pUnk);
using FnDeviceHierarchy_CreateChainedPopupWindow = HRESULT(*)(
    void* pThis, UINT titleResId, IUnknown** ppOutPopup);
using FnSearchServicesProvider_QueryService = HRESULT(*)(
    void* pThis, REFGUID guidService, REFIID riid, void** ppv);
using FnDeviceDisplayItem_Release = ULONG(*)(void* pThis);
using FnLaunchDisplaySwitchUI = HRESULT(*)(void* pPopupBase, const wchar_t* pszArg, bool bFlag);
using FnLoadLibraryExW = HMODULE(WINAPI*)(LPCWSTR lpLibFileName, HANDLE hFile, DWORD dwFlags);

FnSettingsUI_Initialize g_origSettingsUI_Initialize = nullptr;
FnSettingsUI_Show g_origSettingsUI_Show = nullptr;
FnAppInfo_InitContext g_origAppInfo_InitContext = nullptr;
FnDeviceHierarchy_InitializeUI g_origDeviceHierarchy_InitializeUI = nullptr;
FnDeviceHierarchy_CreateChainedPopupWindow g_origDeviceHierarchy_CreateChainedPopupWindow = nullptr;
FnSearchServicesProvider_QueryService g_origSearchServicesProvider_QueryService = nullptr;
FnDeviceDisplayItem_Release g_origDeviceDisplayItem_Release = nullptr;
FnLaunchDisplaySwitchUI g_origLaunchDisplaySwitchUI = nullptr;
FnLoadLibraryExW g_origLoadLibraryExW = nullptr;
FnRegGetValueW g_origExplorerRegGetValueW = nullptr;
thread_local bool t_inLaunchDisplaySwitchUI = false;

LSTATUS WINAPI Explorer_RegGetValueW_Hook(
    HKEY hkey, LPCWSTR lpSubKey, LPCWSTR lpValue, DWORD dwFlags,
    LPDWORD pdwType, PVOID pvData, LPDWORD pcbData) {
    wh_common::ActiveHookGuard guard(g_explorerDrain);
    if (t_inLaunchDisplaySwitchUI && !guard.IsUnloading()) {
        LSTATUS st = ERROR_SUCCESS;
        if (TryOverrideDevicesFlowIsActive(hkey, lpSubKey, lpValue, dwFlags, pdwType, pvData, pcbData, st)) {
            return st;
        }
    }
    return g_origExplorerRegGetValueW
        ? g_origExplorerRegGetValueW(hkey, lpSubKey, lpValue, dwFlags, pdwType, pvData, pcbData)
        : ERROR_FILE_NOT_FOUND;
}

bool DetectDeviceDisplayItemReleaseOffsets(const void* fnAddr, DWORD& outRefOff, DWORD& outModOff) {
    outRefOff = 0;
    outModOff = 0;
    if (!fnAddr) return false;
    MEMORY_BASIC_INFORMATION mbi{};
    if (!VirtualQuery(fnAddr, &mbi, sizeof(mbi)) || mbi.State != MEM_COMMIT) return false;
    const auto* base = reinterpret_cast<const uint8_t*>(fnAddr);
    const uintptr_t regionEnd = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
    const size_t maxBytes = std::min<size_t>(0x48, regionEnd - reinterpret_cast<uintptr_t>(fnAddr));
    DWORD refOff = 0;
    DWORD objSize = 0;
    for (size_t i = 0; i + 8 <= maxBytes; ++i) {
        // lock xadd dword ptr [rcx/rbx + disp32], reg  (F0 0F C1 <mod=10 rm=1|3> <disp32>)
        if (!refOff && base[i] == 0xF0 && base[i + 1] == 0x0F && base[i + 2] == 0xC1) {
            const uint8_t modrm = base[i + 3];
            if ((modrm & 0xC0) == 0x80 && ((modrm & 0x07) == 1 || (modrm & 0x07) == 3)) {
                DWORD disp = 0;
                memcpy(&disp, base + i + 4, sizeof(DWORD));
                if (disp >= 0x100 && disp <= 0x4000) {
                    refOff = disp;
                }
            }
        }
        // call ~DeviceDisplayItem; mov edx, <objSize> (E8 rel32; BA imm32)
        if (refOff && !objSize && i + 10 <= maxBytes && base[i] == 0xE8 && base[i + 5] == 0xBA) {
            DWORD sz = 0;
            memcpy(&sz, base + i + 6, sizeof(DWORD));
            if (sz == refOff + 0x18) {
                objSize = sz;
                break;
            }
        }
    }
    if (refOff && objSize == refOff + 0x18) {
        outRefOff = refOff;
        outModOff = refOff + 0x10;
        return true;
    }
    return false;
}

bool IsReadableMemoryRange(const void* addr, size_t len) {
    if (!addr || len == 0 || reinterpret_cast<uintptr_t>(addr) < 0x10000u) return false;
    MEMORY_BASIC_INFORMATION mbi{};
    if (!VirtualQuery(addr, &mbi, sizeof(mbi)) || mbi.State != MEM_COMMIT) return false;
    if (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)) return false;
    const uintptr_t start = reinterpret_cast<uintptr_t>(addr);
    const uintptr_t end = reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
    return start <= end && len <= (end - start);
}

// Fix Win11 twinui.dll heap corruption (0xc0000374) in DeviceDisplayItem::Release
// when ProjectFlow tears down enumerated Miracast devices on close.
ULONG DeviceDisplayItem_Release_Hook(void* pThis) {
    wh_common::ActiveHookGuard guard(g_explorerDrain);
    if (!pThis) return 0;
    if (guard.IsUnloading() || g_devItemRefOffset == 0 || g_devItemModOffset == 0) {
        return g_origDeviceDisplayItem_Release ? g_origDeviceDisplayItem_Release(pThis) : 0;
    }
    auto* pRef = reinterpret_cast<volatile LONG*>(
        reinterpret_cast<unsigned char*>(pThis) + g_devItemRefOffset);
    LONG rem = InterlockedDecrement(pRef);
    if (rem == 0) {
        auto* pMod = reinterpret_cast<HMODULE*>(
            reinterpret_cast<unsigned char*>(pThis) + g_devItemModOffset);
        if (*pMod) {
            FreeLibrary(*pMod);
            *pMod = nullptr;
        }
    }
    return static_cast<ULONG>(rem > 0 ? rem : 0);
}

static std::atomic<void*> g_lastCustomAppPaneSettingsUI{nullptr};

HRESULT AppInfo_InitContext_Hook(void* pThis, void* pShellSP, void* pMonitor) {
    wh_common::ActiveHookGuard guard(g_explorerDrain);
    ClearAppInfoStartContext(pThis);
    if (!guard.IsUnloading() && pThis && GetNativeSettingsSnapshot().restoreSettings) {
        SettingsAppContext startCtx = SettingsAppContext::Desktop;
        if (QueryVisibleStartLauncherContext(
                reinterpret_cast<IUnknown*>(pShellSP),
                reinterpret_cast<IUnknown*>(pMonitor),
                startCtx)) {
            // Exact Windows 8.1 AppInfo::_InitContext precedence: Start/Apps takes priority
            // over any background UWP app. Leave AppInfo+0x10 == 0 so Win11 AppInfo::_Initialize
            // and SettingsController::Initialize do not load a background UWP app's commands.
            RecordAppInfoStartContext(pThis, startCtx);
            ModLog(L"AppInfo::_InitContext: detected Windows 8.1 %s context (AppInfo=%p)",
                   startCtx == SettingsAppContext::AppsView ? L"Apps" : L"Start", pThis);
            return S_OK;
        }
    }
    return g_origAppInfo_InitContext ? g_origAppInfo_InitContext(pThis, pShellSP, pMonitor) : E_FAIL;
}

HRESULT SettingsUI_Initialize_Hook(void* pThis, void* pAppInfo, void* pPopupWindow) {
    wh_common::ActiveHookGuard guard(g_explorerDrain);
    HRESULT hr = g_origSettingsUI_Initialize(pThis, pAppInfo, pPopupWindow);
    if (SUCCEEDED(hr) && !g_explorerDrain.IsUnloading() && pThis) {
        auto s = GetNativeSettingsSnapshot();
        if (s.restoreSettings) {
            SettingsAppContext appCtx = SettingsAppContext::Desktop;
            if (!TakeAppInfoStartContext(pAppInfo, appCtx)) {
                bool isDesktop = true;
                if (pAppInfo) {
                    // On Win11 twinui!AppInfo::_InitContext only ever writes 1 for UWP/Immersive apps
                    // and leaves AppInfo+0x10 == 0 on Desktop (Win8.1 Desktop used 2).
                    DWORD appKind = *reinterpret_cast<const DWORD*>(
                        reinterpret_cast<const unsigned char*>(pAppInfo) + 0x10);
                    isDesktop = (appKind != 1);
                }
                if (isDesktop) {
                    // Fallback when AppInfo::_InitContext was unavailable or not hit.
                    SettingsAppContext liveStartCtx = SettingsAppContext::Desktop;
                    if (!g_origAppInfo_InitContext &&
                        QueryVisibleStartLauncherContext(nullptr, nullptr, liveStartCtx)) {
                        appCtx = liveStartCtx;
                    } else {
                        appCtx = SettingsAppContext::Desktop;
                    }
                } else {
                    appCtx = SettingsAppContext::UwpApp;
                }
            }
            const bool usesCustomAppPane = (appCtx != SettingsAppContext::UwpApp);
            g_lastCustomAppPaneSettingsUI.store(usesCustomAppPane ? pThis : nullptr, std::memory_order_release);
            InjectSettingsSixPack(pThis, pPopupWindow, appCtx);
        }
    }
    return hr;
}

HRESULT SettingsUI_Show_Hook(void* pThis, void* pMonitor) {
    wh_common::ActiveHookGuard guard(g_explorerDrain);
    if (!g_explorerDrain.IsUnloading() && pThis && g_dui.loaded) {
        ResetSettingsViewFromNetworks(pThis);
        RefreshSettingsSixPackOnShow(pThis);
    }
    if (!g_explorerDrain.IsUnloading() && pThis && g_dui.loaded &&
        g_lastCustomAppPaneSettingsUI.load(std::memory_order_acquire) == pThis) {
        void* emp = g_dui.ElemFindDescendent(pThis, g_dui.StrToID(L"eApplicationPaneEmpty"));
        void* prg = g_dui.ElemFindDescendent(pThis, g_dui.StrToID(L"eApplicationPaneProgress"));
        void* dat = g_dui.ElemFindDescendent(pThis, g_dui.StrToID(L"eApplicationPaneData"));
        if (emp && g_dui.ElemSetLayoutPos) g_dui.ElemSetLayoutPos(emp, -3);
        if (prg && g_dui.ElemSetLayoutPos) g_dui.ElemSetLayoutPos(prg, -3);
        if (dat && g_dui.ElemSetLayoutPos) g_dui.ElemSetLayoutPos(dat, 4);
    }
    HRESULT hr = g_origSettingsUI_Show(pThis, pMonitor);
    if (!g_explorerDrain.IsUnloading() && pThis && g_dui.loaded) {
        IUnknown* pPopup = FindTrackedSettingsPopupWindow(pThis);
        HWND hwndPopup = QueryPopupExactHwnd(pPopup);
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
            // Let twinui.dll's own genuine Win8.1 COM sequence (CoCreateInstance(CLSID_ProjectionUI, CLSCTX_LOCAL_SERVER)
            // -> CoAllowSetForegroundWindow -> IProjectionUI::CreateAndShow(pPopupBase, pszArg, bFlag)) marshal
            // IPopupBase* across COM into DisplaySwitch.exe -Embedding so CCharmWindow::SetPreviousPopup chains Back (<-)!
            if (g_origLaunchDisplaySwitchUI) {
                struct ScopedDevicesFlowOverride {
                    bool prev;
                    ScopedDevicesFlowOverride() : prev(t_inLaunchDisplaySwitchUI) {
                        t_inLaunchDisplaySwitchUI = true;
                    }
                    ~ScopedDevicesFlowOverride() {
                        t_inLaunchDisplaySwitchUI = prev;
                    }
                } regOverrideScope;
                HRESULT hr = g_origLaunchDisplaySwitchUI(pPopupBase, pszArg, bFlag);
                if (SUCCEEDED(hr)) {
                    ModLog(L"LaunchDisplaySwitchUI: chained via CLSID_ProjectionUI (prevPopup=%p, bHideLink=%d)",
                           pPopupBase, bFlag ? 1 : 0);
                    return hr;
                }
                if (hr == HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS)) {
                    return S_OK;
                }
                LogHResult(L"LaunchDisplaySwitchUI: CLSID_ProjectionUI COM activation failed, falling back", hr);
            }
            DismissPopupWindow(reinterpret_cast<IUnknown*>(pPopupBase));
            if (LaunchDisplaySwitchProcess()) {
                return S_OK;
            }
        }
    }
    return g_origLaunchDisplaySwitchUI ? g_origLaunchDisplaySwitchUI(pPopupBase, pszArg, bFlag) : E_FAIL;
}

HRESULT DeviceHierarchy_CreateChainedPopupWindow_Hook(
    void* pThis, UINT titleResId, IUnknown** ppOutPopup) {
    wh_common::ActiveHookGuard guard(g_explorerDrain);
    HRESULT hr = g_origDeviceHierarchy_CreateChainedPopupWindow
        ? g_origDeviceHierarchy_CreateChainedPopupWindow(pThis, titleResId, ppOutPopup)
        : E_FAIL;
    if (SUCCEEDED(hr) && !guard.IsUnloading() && ppOutPopup && *ppOutPopup &&
        t_overrideDevicesChainedTitle && *t_overrideDevicesChainedTitle) {
        // IPopupWindow::put_Title is vtable[4] (+0x20), verified at twinui!DeviceHierarchy::_CreateChainedPopupWindow+0xf4.
        IUnknown* pPopup = *ppOutPopup;
        auto** pvt = *reinterpret_cast<void***>(pPopup);
        using FnPutTitle = HRESULT(STDMETHODCALLTYPE*)(void*, const wchar_t*);
        reinterpret_cast<FnPutTitle>(pvt[4])(pPopup, t_overrideDevicesChainedTitle);
    }
    return hr;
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
    const auto s = GetNativeSettingsSnapshot();
    const bool interceptSearch =
        !g_explorerDrain.IsUnloading() && s.restoreSearch && s.preferExplorerPatcherSearch &&
        IsEqualGUID(guidService, kSidISearchFlyout);

    bool prevInQs = t_inSearchServicesQs;
    if (interceptSearch) {
        t_inSearchServicesQs = true;
        t_sawSearchCoCreate = false;
    }
    HRESULT hr = g_origSearchServicesProvider_QueryService(pThis, guidService, riid, ppv);
    const bool sawCoCreate = t_sawSearchCoCreate;
    t_inSearchServicesQs = prevInQs;

    // If CSearchServicesProvider already cached Win10/11's stripped Windows.UI.Search.dll stub at [pThis + 0x50]
    // before the mod loaded, verify the cached object's vtable belongs to Windows.UI.Search.dll, release it, and retry once.
    if (interceptSearch && hr == E_NOINTERFACE && !sawCoCreate && pThis && EnsureExplorerPatcherSearchCharmLoaded()) {
        HMODULE hStubSearch = GetModuleHandleW(L"Windows.UI.Search.dll");
        auto** ppCached = reinterpret_cast<IUnknown**>(reinterpret_cast<unsigned char*>(pThis) + 0x50);
        if (hStubSearch && IsReadableMemoryRange(ppCached, sizeof(IUnknown*)) &&
            *ppCached && IsReadableMemoryRange(*ppCached, sizeof(void*))) {
            void* vtbl = *reinterpret_cast<void**>(*ppCached);
            HMODULE hVtblOwner = nullptr;
            if (vtbl && GetModuleHandleExW(
                    GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                    reinterpret_cast<LPCWSTR>(vtbl), &hVtblOwner) && hVtblOwner == hStubSearch) {
                (*ppCached)->Release();
                *ppCached = nullptr;
                t_inSearchServicesQs = true;
                hr = g_origSearchServicesProvider_QueryService(pThis, guidService, riid, ppv);
                t_inSearchServicesQs = prevInQs;
            }
        }
    }
    return hr;
}

DWORD DetectAnimatedTouchButtonIconOffset(const void* fnAddr) {
    if (!fnAddr) return 0;
    const auto* code = reinterpret_cast<const uint8_t*>(fnAddr);
    // Scan AnimatedTouchButton::_SetThemedIcon for adjacent 32-bit displacement loads:
    //   8B <mod=10 rm!=4> <disp32 in 0x140..0x200> (e.g. [rsi+0x17C] / [rsi+0x178] on Win11, [rsi+0x174] / [rsi+0x170] on Win8.1)
    DWORD prevDisp = 0;
    size_t prevPos = 0;
    for (size_t i = 0; i + 6 <= 0x1B0; ++i) {
        if (code[i] == 0x8B) {
            uint8_t modrm = code[i + 1];
            if ((modrm & 0xC0) == 0x80 && (modrm & 0x07) != 4) {
                DWORD disp = 0;
                memcpy(&disp, code + i + 2, sizeof(DWORD));
                if (disp >= 0x140 && disp <= 0x200) {
                    if (prevDisp != 0 && (i - prevPos) <= 20 &&
                        std::abs(static_cast<int>(disp) - static_cast<int>(prevDisp)) == 4) {
                        return std::min(disp, prevDisp);
                    }
                    prevDisp = disp;
                    prevPos = i;
                }
            }
        }
    }
    return 0;
}

bool InstallTwinUiHooks(HMODULE hTwinUi, bool applyImmediately) {
    if (!hTwinUi || g_explorerDrain.IsUnloading()) return false;
    if (g_twinUiHooked.load(std::memory_order_acquire)) return true;
    bool expected = false;
    if (!g_twinUiHookInProgress.compare_exchange_strong(expected, true)) return false;

    struct InProgressReset {
        ~InProgressReset() {
            g_twinUiHookInProgress.store(false, std::memory_order_release);
        }
    } inProgressGuard;

    void* addrSettingsInit = nullptr;
    void* addrSettingsShow = nullptr;
    void* addrAppInfoInitContext = nullptr;
    void* addrDevInit = nullptr;
    void* addrDevShowErr = nullptr;
    void* addrDevCreateChained = nullptr;
    void* addrSearchQs = nullptr;
    void* addrDevItemRel = nullptr;
    void* addrAnimTouchBtnReg = nullptr;
    void* addrAnimTouchBtnSetIcon = nullptr;
    void* addrAnimTouchBtnClickDone = nullptr;
    void* addrSettingsBtnCreate = nullptr;
    void* addrLaunchDisplaySwitch = nullptr;

    WH_FIND_SYMBOL sym{};
    HANDLE hFind = Wh_FindFirstSymbol(hTwinUi, nullptr, &sym);
    if (hFind) {
        do {
            if (!sym.symbol || !sym.address || IsJunkPdbSymbol(sym.symbol)) continue;
            if (!addrSettingsInit &&
                wcsstr(sym.symbol, L" SettingsUI::Initialize(") &&
                wcsstr(sym.symbol, L"IPopupWindow")) {
                addrSettingsInit = sym.address;
                ModLog(L"Matched twinui symbol: %s @ %p", sym.symbol, sym.address);
            } else if (!addrSettingsShow &&
                       wcsstr(sym.symbol, L" SettingsUI::Show(")) {
                addrSettingsShow = sym.address;
                ModLog(L"Matched twinui symbol: %s @ %p", sym.symbol, sym.address);
            } else if (!addrAppInfoInitContext &&
                       wcsstr(sym.symbol, L" AppInfo::_InitContext(")) {
                addrAppInfoInitContext = sym.address;
                ModLog(L"Matched twinui symbol: %s @ %p", sym.symbol, sym.address);
            } else if (!addrDevInit &&
                       wcsstr(sym.symbol, L" DeviceHierarchy::InitializeUI(")) {
                addrDevInit = sym.address;
                ModLog(L"Matched twinui symbol: %s @ %p", sym.symbol, sym.address);
            } else if (!addrDevShowErr &&
                       wcsstr(sym.symbol, L" DeviceHierarchy::_ShowDevicesUIError(")) {
                addrDevShowErr = sym.address;
                g_devShowErrorTwoParams = (wcschr(sym.symbol, L',') != nullptr);
                ModLog(L"Matched twinui symbol: %s @ %p (twoParams=%d)",
                       sym.symbol, sym.address, g_devShowErrorTwoParams ? 1 : 0);
            } else if (!addrDevCreateChained &&
                       wcsstr(sym.symbol, L" DeviceHierarchy::_CreateChainedPopupWindow(")) {
                addrDevCreateChained = sym.address;
                ModLog(L"Matched twinui symbol: %s @ %p", sym.symbol, sym.address);
            } else if (!addrSearchQs &&
                       wcsstr(sym.symbol, L" CSearchServicesProvider::v_QueryService(")) {
                addrSearchQs = sym.address;
                ModLog(L"Matched twinui symbol: %s @ %p", sym.symbol, sym.address);
            } else if (!addrDevItemRel &&
                       wcsstr(sym.symbol, L" DeviceDisplayItem::Release(")) {
                addrDevItemRel = sym.address;
                ModLog(L"Matched twinui symbol: %s @ %p", sym.symbol, sym.address);
            } else if (!addrAnimTouchBtnReg &&
                       wcsstr(sym.symbol, L" AnimatedTouchButton::Register(")) {
                addrAnimTouchBtnReg = sym.address;
                ModLog(L"Matched twinui symbol: %s @ %p", sym.symbol, sym.address);
            } else if (!addrAnimTouchBtnSetIcon &&
                       wcsstr(sym.symbol, L" AnimatedTouchButton::_SetThemedIcon(")) {
                addrAnimTouchBtnSetIcon = sym.address;
                ModLog(L"Matched twinui symbol: %s @ %p", sym.symbol, sym.address);
            } else if (!addrAnimTouchBtnClickDone &&
                       wcsstr(sym.symbol, L" AnimatedTouchButton::ClickDone(")) {
                addrAnimTouchBtnClickDone = sym.address;
                ModLog(L"Matched twinui symbol: %s @ %p", sym.symbol, sym.address);
            } else if (!addrSettingsBtnCreate && wcsstr(sym.symbol, L" SettingsButton::Create(") && wcsstr(sym.symbol, L"ICommandInvoker")) {
                addrSettingsBtnCreate = sym.address;
                ModLog(L"Matched twinui symbol: %s @ %p", sym.symbol, sym.address);
            } else if (!addrLaunchDisplaySwitch && wcsstr(sym.symbol, L"LaunchDisplaySwitchUI(")) {
                addrLaunchDisplaySwitch = sym.address;
                ModLog(L"Matched twinui symbol: %s @ %p", sym.symbol, sym.address);
            }
            if (addrSettingsInit && addrSettingsShow && addrAppInfoInitContext && addrDevInit &&
                addrDevShowErr && addrDevCreateChained && addrSearchQs && addrDevItemRel &&
                addrAnimTouchBtnReg && addrAnimTouchBtnSetIcon && addrAnimTouchBtnClickDone &&
                addrSettingsBtnCreate && addrLaunchDisplaySwitch) {
                break;
            }
        } while (Wh_FindNextSymbol(hFind, &sym));
        Wh_FindCloseSymbol(hFind);
    }

    if (addrAnimTouchBtnReg) {
        g_pAnimatedTouchButtonRegister = reinterpret_cast<FnAnimatedTouchButtonRegister>(addrAnimTouchBtnReg);
    }
    if (addrAnimTouchBtnSetIcon) {
        g_pAnimatedTouchButtonSetThemedIcon = reinterpret_cast<FnAnimatedTouchButtonSetThemedIcon>(addrAnimTouchBtnSetIcon);
        g_animTouchBtnIconOffset = DetectAnimatedTouchButtonIconOffset(addrAnimTouchBtnSetIcon);
        ModLog(L"AnimatedTouchButton::_SetThemedIcon icon offset: 0x%lX", g_animTouchBtnIconOffset);
    }
    if (addrAnimTouchBtnClickDone) {
        g_addrAnimTouchBtnClickDone = addrAnimTouchBtnClickDone;
        reinterpret_cast<FnGetUid>(addrAnimTouchBtnClickDone)(&g_uidAnimTouchBtnClickDone);
    }
    if (addrDevShowErr) {
        g_pDeviceHierarchyShowError = reinterpret_cast<FnDeviceHierarchyShowError>(addrDevShowErr);
    }
    if (addrSettingsBtnCreate) {
        g_pSettingsButtonCreate = reinterpret_cast<FnSettingsButtonCreate>(addrSettingsBtnCreate);
    }

    if (g_explorerDrain.IsUnloading()) {
        return false;
    }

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
    if (addrAppInfoInitContext) {
        Wh_SetFunctionHook(addrAppInfoInitContext, reinterpret_cast<void*>(AppInfo_InitContext_Hook),
                           reinterpret_cast<void**>(&g_origAppInfo_InitContext));
    }
    if (addrDevInit &&
        Wh_SetFunctionHook(addrDevInit, reinterpret_cast<void*>(DeviceHierarchy_InitializeUI_Hook),
                           reinterpret_cast<void**>(&g_origDeviceHierarchy_InitializeUI))) {
        ++hooked;
    }
    if (addrDevCreateChained) {
        Wh_SetFunctionHook(addrDevCreateChained,
                           reinterpret_cast<void*>(DeviceHierarchy_CreateChainedPopupWindow_Hook),
                           reinterpret_cast<void**>(&g_origDeviceHierarchy_CreateChainedPopupWindow));
    }
    if (addrSearchQs &&
        Wh_SetFunctionHook(addrSearchQs, reinterpret_cast<void*>(SearchServicesProvider_QueryService_Hook),
                           reinterpret_cast<void**>(&g_origSearchServicesProvider_QueryService))) {
        ++hooked;
    }
    if (addrDevItemRel) {
        if (DetectDeviceDisplayItemReleaseOffsets(addrDevItemRel, g_devItemRefOffset, g_devItemModOffset)) {
            ModLog(L"DeviceDisplayItem::Release verified offsets: ref=0x%lX mod=0x%lX",
                   g_devItemRefOffset, g_devItemModOffset);
            Wh_SetFunctionHook(addrDevItemRel, reinterpret_cast<void*>(DeviceDisplayItem_Release_Hook),
                               reinterpret_cast<void**>(&g_origDeviceDisplayItem_Release));
        } else {
            ModLog(L"DeviceDisplayItem::Release prologue layout unrecognized; skipping workaround hook");
        }
    }
    if (addrLaunchDisplaySwitch) {
        Wh_SetFunctionHook(addrLaunchDisplaySwitch, reinterpret_cast<void*>(LaunchDisplaySwitchUI_Hook),
                           reinterpret_cast<void**>(&g_origLaunchDisplaySwitchUI));
    }

    if (applyImmediately && hooked > 0 && !g_explorerDrain.IsUnloading()) {
        if (!Wh_ApplyHookOperations()) {
            ModLog(L"InstallTwinUiHooks: Wh_ApplyHookOperations failed");
            return false;
        }
    }
    if (hooked > 0) {
        g_twinUiHooked.store(true, std::memory_order_release);
    }
    ModLog(L"InstallTwinUiHooks: hooked %d/3 native Charms flyout entry points in twinui.dll", hooked);
    return hooked > 0;
}

DWORD WINAPI DeferredTwinUiHookThreadProc(LPVOID param) {
    HMODULE hTwinUi = reinterpret_cast<HMODULE>(param);
    if (!g_explorerDrain.IsUnloading() && hTwinUi) {
        InstallTwinUiHooks(hTwinUi, true);
    }
    if (hTwinUi) {
        FreeLibrary(hTwinUi);
    }
    return 0;
}

HMODULE WINAPI LoadLibraryExW_Hook(LPCWSTR lpLibFileName, HANDLE hFile, DWORD dwFlags) {
    wh_common::ActiveHookGuard guard(g_explorerDrain);
    HMODULE hMod = g_origLoadLibraryExW(lpLibFileName, hFile, dwFlags);
    if (hMod && lpLibFileName &&
        !g_twinUiHooked.load(std::memory_order_acquire) &&
        !g_twinUiHookInProgress.load(std::memory_order_acquire) &&
        !g_explorerDrain.IsUnloading()) {
        const wchar_t* slash = wcsrchr(lpLibFileName, L'\\');
        const wchar_t* base = slash ? (slash + 1) : lpLibFileName;
        if (_wcsicmp(base, L"twinui.dll") == 0) {
            HMODULE pinnedTwinUi = nullptr;
            if (GetModuleHandleExW(0, lpLibFileName, &pinnedTwinUi) && pinnedTwinUi) {
                AcquireSRWLockExclusive(&g_deferredTwinUiLock);
                bool canSpawn = !g_explorerDrain.IsUnloading();
                if (canSpawn && g_deferredTwinUiThread) {
                    if (WaitForSingleObject(g_deferredTwinUiThread, 0) == WAIT_OBJECT_0) {
                        CloseHandle(g_deferredTwinUiThread);
                        g_deferredTwinUiThread = nullptr;
                    } else {
                        canSpawn = false;
                    }
                }
                if (canSpawn) {
                    g_deferredTwinUiThread = CreateThread(
                        nullptr, 0, DeferredTwinUiHookThreadProc, pinnedTwinUi, 0, nullptr);
                    if (!g_deferredTwinUiThread) {
                        FreeLibrary(pinnedTwinUi);
                    }
                } else {
                    FreeLibrary(pinnedTwinUi);
                }
                ReleaseSRWLockExclusive(&g_deferredTwinUiLock);
            }
        }
    }
    return hMod;
}

bool InitExplorerNativeFlyoutHooks() {
    g_explorerDrain.Reset();
    LoadNativeFlyoutSettings();

    HMODULE hCombase = GetModuleHandleW(L"combase.dll");
    if (!hCombase) hCombase = LoadLibraryExW(L"combase.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (hCombase) {
        if (void* pCoCreate = reinterpret_cast<void*>(GetProcAddress(hCombase, "CoCreateInstance"))) {
            Wh_SetFunctionHook(pCoCreate, reinterpret_cast<void*>(CoCreateInstance_Hook),
                               reinterpret_cast<void**>(&g_origCoCreateInstance));
        }
    }

    HMODULE hKbReg = GetModuleHandleW(L"kernelbase.dll");
    if (!hKbReg) hKbReg = GetModuleHandleW(L"advapi32.dll");
    if (hKbReg) {
        if (void* pRegGetValue = reinterpret_cast<void*>(GetProcAddress(hKbReg, "RegGetValueW"))) {
            Wh_SetFunctionHook(pRegGetValue, reinterpret_cast<void*>(Explorer_RegGetValueW_Hook),
                               reinterpret_cast<void**>(&g_origExplorerRegGetValueW));
        }
    }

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

void BeforeUninitExplorerNativeFlyoutHooks() {
    g_explorerDrain.BeginUnloading();
    // Do NOT join g_deferredTwinUiThread here because Windhawk holds its hook lock
    // during Wh_ModBeforeUninit and DeferredTwinUiHookThreadProc may call Wh_ApplyHookOperations.
    g_explorerDrain.DrainAndPin(
        L"ExplorerModBeforeUninit", 2000,
        reinterpret_cast<const void*>(&BeforeUninitExplorerNativeFlyoutHooks));
}

void BeforeUninitDisplaySwitchHooks() {
    g_dsDrain.BeginUnloading();
    g_dsDrain.DrainAndPin(
        L"DisplaySwitchModBeforeUninit", 2000,
        reinterpret_cast<const void*>(&BeforeUninitDisplaySwitchHooks));
}

void UninitExplorerNativeFlyoutHooks() {
    g_explorerDrain.BeginUnloading();

    HANDLE deferredThread = nullptr;
    AcquireSRWLockExclusive(&g_deferredTwinUiLock);
    deferredThread = g_deferredTwinUiThread;
    g_deferredTwinUiThread = nullptr;
    ReleaseSRWLockExclusive(&g_deferredTwinUiLock);
    if (deferredThread) {
        g_explorerDrain.WaitWorkerOrPin(
            deferredThread, 5000, L"DeferredTwinUiHookThread",
            reinterpret_cast<const void*>(&UninitExplorerNativeFlyoutHooks));
        CloseHandle(deferredThread);
    }

    // Detach any live subclassed windows / flyout listeners cleanly.
    std::vector<std::shared_ptr<std::atomic<SettingsFlyoutListener*>>> liveListeners;
    AcquireSRWLockShared(&g_settingsListenersLock);
    for (const auto& kv : g_settingsListeners) {
        if (kv.second) {
            liveListeners.push_back(kv.second->selfAlive);
        }
    }
    ReleaseSRWLockShared(&g_settingsListenersLock);
    for (const auto& alive : liveListeners) {
        if (auto* l = alive->load(std::memory_order_acquire)) {
            l->DetachTileDragSubclass();
            l->CloseChainedFlyout(/*immediate=*/true);
            l->FlushDeferredFlyoutReleases(/*forceAll=*/true);
            if (l->popupWindow) {
                DismissPopupWindow(l->popupWindow);
            }
        }
    }

    g_explorerDrain.DrainAndPin(
        L"ExplorerModUninit", 2000,
        reinterpret_cast<const void*>(&UninitExplorerNativeFlyoutHooks));

    const ULONGLONG deadline = GetTickCount64() + 2000;
    while ((g_activeAsyncLaunches.load(std::memory_order_acquire) > 0 ||
            g_activeCommandHandlers.load(std::memory_order_acquire) > 0 ||
            g_activeDuiListeners.load(std::memory_order_acquire) > 0) &&
           GetTickCount64() < deadline) {
        Sleep(10);
    }

    RevokeLauncher81ProxyStub();

    const LONG remAsync = g_activeAsyncLaunches.load(std::memory_order_acquire);
    const LONG remCmd = g_activeCommandHandlers.load(std::memory_order_acquire);
    const LONG remDui = g_activeDuiListeners.load(std::memory_order_acquire);
    const LONG remPs = g_activeLauncherPsObjects.load(std::memory_order_acquire);
    if (remAsync > 0 || remCmd > 0 || remDui > 0 || remPs > 0) {
        g_explorerDrain.PinCurrentModule(
            reinterpret_cast<const void*>(&UninitExplorerNativeFlyoutHooks));
        ModLog(L"Explorer native Charms unload: pinning module (async=%ld, cmd=%ld, dui=%ld, ps=%ld)",
               remAsync, remCmd, remDui, remPs);
    } else {
        ModLog(L"Explorer native Charms flyout hooks drained cleanly");
    }
}

} // namespace native_charms
}

#else

namespace {
namespace native_charms {
inline void LoadNativeFlyoutSettings() {}
inline bool InitExplorerNativeFlyoutHooks() { return true; }
inline void BeforeUninitExplorerNativeFlyoutHooks() {}
inline void UninitExplorerNativeFlyoutHooks() {}
inline bool InitDisplaySwitchHooks() { return true; }
inline void BeforeUninitDisplaySwitchHooks() {}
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
        ModLog(L"Charm Tray v0.7.6 initializing native in-host flyout restoration in explorer.exe (pid=%lu)",
               GetCurrentProcessId());
        return native_charms::InitExplorerNativeFlyoutHooks() ? TRUE : FALSE;
    }
    if (IsCurrentProcessDisplaySwitch()) {
        g_isDisplaySwitchHost = true;
        ModLog(L"Charm Tray v0.7.6 initializing native Project flyout in DisplaySwitch.exe (pid=%lu)",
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


void Wh_ModBeforeUninit() {
    if (g_isExplorerHost) {
        native_charms::BeforeUninitExplorerNativeFlyoutHooks();
        return;
    }
    if (g_isDisplaySwitchHost) {
        native_charms::BeforeUninitDisplaySwitchHooks();
        return;
    }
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
