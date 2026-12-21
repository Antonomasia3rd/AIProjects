// ==WindhawkMod==
// @id              charm-tray
// @name            Charm Tray
// @description     Adds a system tray launcher, global hotkeys, and native COM + DirectUI (dui70.dll) Windows 8.1 Settings & Devices flyouts
// @version         0.6.5
// @author          Antonomasia
// @github          https://github.com/Antonomasia3rd
// @include         windhawk.exe
// @include         explorer.exe
// @compilerOptions -lole32 -lshell32 -luser32 -lgdi32 -ladvapi32
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# Charm Tray

Windhawk port of **CharmTray** that restores the native Windows 8.1 **Settings**
(`SID_SettingsPane` / `ISettingsPane`) and **Devices** (`SID_IDevicesFlyout` /
`ICharmFlyout`) Charms directly behind `CLSID_ImmersiveShell`'s
`IServiceProvider::QueryService` COM service inside `explorer.exe`, rendered
natively with **DirectUI (`dui70.dll`)** (zero GDI drawing) using layouts
modeled 1:1 from Windows 8.1 `twinui.dll` (`UIFILE 5601`, `5703`–`5707`, and
`2501`).

## Features

- **Native shell COM restoration (`explorer.exe`)**: Hooks
  `IServiceProvider::QueryService` on `CLSID_ImmersiveShell` inside
  `explorer.exe` and provides `ISettingsPane` and `ICharmFlyout` whenever the
  OS returns an error (leaving native Search, Share, and Start untouched). Both
  **Charm Tray** and **ExplorerPatcher's native Charms Bar** invoke the exact
  same COM path automatically.
- **Native DirectUI (`dui70.dll`) rendering**: Renders the 346 DIP Settings
  pane, 2x3 six-pack, floating light `vol_brt_flyout` vertical `<TouchSlider>`
  popups, light TouchMenus, and Devices pane via `DirectUI::NativeHWNDHost`,
  `DirectUI::HWNDElement`, `DirectUI::DUIXmlParser`, `<TouchButton>`, and
  `<TouchSlider>`—colored live from `uxtheme.dll` Immersive Color Set.
- **Tray launcher & global hotkeys (`windhawk.exe`)**: Isolated tool-mod
  process providing the system tray menu and configurable `Win+Alt+Shift+...`
  global hotkeys (`C` Menu, `Q` Search, `H` Share, `K` Devices, `I` Settings;
  `Start` disabled by default) that call `CLSID_ImmersiveShell` COM directly.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- flyouts:
  - settingsMode: restored
    $name: Settings charm behavior
    $description: >-
      Use the 1:1 Windows 8.1 Settings pane (six-pack + floating light popups)
      or invoke the native shell COM ISettingsPane::Show interface.
    $options:
      - restored: Restored Windows 8.1 Settings pane (six-pack)
      - native: Native shell COM (ISettingsPane::Show)
  - devicesMode: restored
    $name: Devices charm behavior
    $description: >-
      Use the 1:1 Windows 8.1 Devices pane (Play, Print, Project) or invoke the
      native shell COM IDevicesFlyout::Show interface.
    $options:
      - restored: Restored Windows 8.1 Devices pane
      - native: Native shell COM (IDevicesFlyout::Show)
  - theme: accent
    $name: Flyout color theme
    $description: >-
      Use Windows's live ImmersiveSaturatedBackground accent color (matching
      Start/Search) or a neutral dark charcoal background.
    $options:
      - accent: Windows 8.1 Immersive Accent (matches Start/Search)
      - dark: Dark charcoal (#1F1F1F)
  - animateSlide: true
    $name: Slide-in animation
    $description: Smoothly slide restored flyouts in from the right edge (respects system animation setting).
  $name: Restored Flyouts
- nonNativeSettingsFallback: false
  $name: Non-native Settings fallback (ms-settings:)
  $description: >-
    Launch ms-settings: when native Settings charm COM mode is selected and
    ISettingsPane::Show is unavailable (useful on Windows 8.0). Off by default.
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
#include <windowsx.h>
#include <objbase.h>
#include <shellapi.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <netlistmgr.h>
#include <propidl.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cwchar>
#include <string>
#include <vector>

// @include-dep "dependencies/WindhawkCommon/wh_hook_drain.h"
// @include-dep "dependencies/WindhawkCommon/wh_file_log.h"
// @include-dep "dependencies/WindhawkCommon/wh_hotkey_parse.h"

namespace {

constexpr wchar_t kModTag[] = L"[CharmTray]";
constexpr wchar_t kWindowClassName[] = L"WindhawkCharmTrayHostWindow";
constexpr wchar_t kFlyoutClassName[] = L"WindhawkCharmFlyoutWindow";
constexpr wchar_t kPopupClassName[] = L"WindhawkCharmPopupWindow";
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
constexpr UINT_PTR kTimerRestoreNotifications = 2;
constexpr UINT_PTR kTimerFlyoutAnim = 10;
constexpr int kMaxTrayRetries = 30;
constexpr int kFlyoutWidthDip = 346;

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
    bool restoredSettingsFlyout = true;
    bool restoredDevicesFlyout = true;
    bool accentTheme = true;
    bool animateSlide = true;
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
const IID kIidIUnknown =
    {0x00000000, 0x0000, 0x0000, {0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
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

// Explicit COM GUIDs for Core Audio & Network List Manager
const CLSID kClsidMMDeviceEnumerator =
    {0xbcde0395, 0xe52f, 0x467c, {0x8e, 0x3d, 0xc4, 0x57, 0x92, 0x91, 0x69, 0x2e}};
const IID kIidIMMDeviceEnumerator =
    {0xa95664d2, 0x9614, 0x4f35, {0xa7, 0x46, 0xde, 0x8d, 0xb6, 0x36, 0x17, 0xe6}};
const IID kIidIAudioEndpointVolume =
    {0x5cdf2c82, 0x841e, 0x4546, {0x97, 0x22, 0x0c, 0xf7, 0x40, 0x78, 0x22, 0x9a}};
const CLSID kClsidNetworkListManager =
    {0xdcb00c01, 0x570f, 0x4a9b, {0x8d, 0x69, 0x19, 0x9f, 0xdb, 0xa5, 0x72, 0x3b}};
const IID kIidINetworkListManager =
    {0xdcb00000, 0x570f, 0x4a9b, {0x8d, 0x69, 0x19, 0x9f, 0xdb, 0xa5, 0x72, 0x3b}};
const PROPERTYKEY kPkeyDeviceFriendlyName = {
    {0xa45c254e, 0xdf1c, 0x4efd, {0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0}},
    14
};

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
int g_notificationsHideHours = 0;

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
    const std::wstring settingsMode = GetStringOrDefault(L"flyouts.settingsMode", L"restored");
    const std::wstring devicesMode = GetStringOrDefault(L"flyouts.devicesMode", L"restored");
    const std::wstring theme = GetStringOrDefault(L"flyouts.theme", L"accent");
    s.restoredSettingsFlyout = (_wcsicmp(settingsMode.c_str(), L"native") != 0);
    s.restoredDevicesFlyout = (_wcsicmp(devicesMode.c_str(), L"native") != 0);
    s.accentTheme = (_wcsicmp(theme.c_str(), L"dark") != 0);
    s.animateSlide = Wh_GetIntSetting(L"flyouts.animateSlide") != 0;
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

HINSTANCE GetModInstance() {
    HMODULE hMod = nullptr;
    GetModuleHandleExW(
        GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(&GetModInstance),
        &hMod);
    return hMod;
}

bool LaunchShellTarget(const wchar_t* target, const wchar_t* params = nullptr) {
    AllowSetForegroundWindow(ASFW_ANY);
    HINSTANCE res = ShellExecuteW(nullptr, L"open", target, params, nullptr, SW_SHOWNORMAL);
    return reinterpret_cast<INT_PTR>(res) > 32;
}

// ===========================================================================
// Native Shell COM Charms Backend (Search, Share, Native Devices/Settings)
// ===========================================================================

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

HMONITOR ResolveTargetMonitor() {
    POINT pt{};
    if (g_useLastTrayAnchor) {
        pt = g_lastTrayAnchor;
        g_useLastTrayAnchor = false;
    } else if (!GetCursorPos(&pt)) {
        return MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
    }
    HMONITOR hMon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    return hMon ? hMon : MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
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

    HMONITOR hMon = ResolveTargetMonitor();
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

[[maybe_unused]] bool ShowNativeSettingsPane() {
    AllowSetForegroundWindow(ASFW_ANY);
    IServiceProvider_* pSP = nullptr;
    if (!GetShellSP(&pSP)) {
        return false;
    }
    bool shown = false;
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
    pSP->Release();
    return shown;
}

// ===========================================================================
// System Hardware, Immersive Color Set & OS Backends
// ===========================================================================

[[maybe_unused]] UINT GetMonitorDpi(HMONITOR hMon) {
    if (hMon) {
        HMODULE hShcore = LoadLibraryW(L"shcore.dll");
        if (hShcore) {
            using GetDpiForMonitorFn = HRESULT(WINAPI*)(HMONITOR, int, UINT*, UINT*);
            auto fn = reinterpret_cast<GetDpiForMonitorFn>(GetProcAddress(hShcore, "GetDpiForMonitor"));
            UINT dpiX = 96;
            UINT dpiY = 96;
            const bool ok = fn && SUCCEEDED(fn(hMon, 0 /* MDT_EFFECTIVE_DPI */, &dpiX, &dpiY)) && dpiX >= 96;
            FreeLibrary(hShcore);
            if (ok) {
                return dpiX;
            }
        }
    }
    HDC hdc = GetDC(nullptr);
    UINT dpi = 96;
    if (hdc) {
        dpi = static_cast<UINT>(GetDeviceCaps(hdc, LOGPIXELSY));
        ReleaseDC(nullptr, hdc);
    }
    return dpi >= 96 ? dpi : 96;
}

[[maybe_unused]] int ScaleDip(int dip, UINT dpi) {
    return MulDiv(dip, static_cast<int>(dpi), 96);
}

int CALLBACK FontProbeCallback(const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM lp) {
    *reinterpret_cast<bool*>(lp) = true;
    return 0;
}

[[maybe_unused]] bool IsFontAvailable(const wchar_t* familyName) {
    bool found = false;
    HDC hdc = GetDC(nullptr);
    if (!hdc) {
        return false;
    }
    LOGFONTW lf{};
    lf.lfCharSet = DEFAULT_CHARSET;
    wcsncpy_s(lf.lfFaceName, _countof(lf.lfFaceName), familyName, _TRUNCATE);
    EnumFontFamiliesExW(hdc, &lf, FontProbeCallback, reinterpret_cast<LPARAM>(&found), 0);
    ReleaseDC(nullptr, hdc);
    return found;
}

// --- Live uxtheme.dll Immersive Color Set resolution (exact match for twinui_9600.dll) ---
bool QueryImmersiveColorByName(const wchar_t* colorName, COLORREF& outColor) {
    HMODULE hUx = LoadLibraryW(L"uxtheme.dll");
    if (!hUx) {
        return false;
    }
    using GetColorFromSetFn = DWORD(WINAPI*)(UINT, UINT, bool, UINT);
    using GetColorTypeFn = int(WINAPI*)(const WCHAR*);
    using GetUserColorSetFn = UINT(WINAPI*)(bool, bool);
    auto pGetFromSet = reinterpret_cast<GetColorFromSetFn>(
        GetProcAddress(hUx, MAKEINTRESOURCEA(95)));
    auto pGetType = reinterpret_cast<GetColorTypeFn>(
        GetProcAddress(hUx, MAKEINTRESOURCEA(96)));
    auto pGetSet = reinterpret_cast<GetUserColorSetFn>(
        GetProcAddress(hUx, MAKEINTRESOURCEA(98)));
    bool ok = false;
    if (pGetFromSet && pGetType && pGetSet) {
        const int colorType = pGetType(colorName);
        if (colorType >= 0) {
            const UINT colorSet = pGetSet(false, false);
            const DWORD abgr = pGetFromSet(colorSet, static_cast<UINT>(colorType), false, 0);
            if ((abgr & 0xFF000000u) != 0) {
                outColor = RGB(GetRValue(abgr), GetGValue(abgr), GetBValue(abgr));
                ok = true;
            }
        }
    }
    FreeLibrary(hUx);
    return ok;
}

COLORREF BlendColor(COLORREF base, COLORREF overlay, int alpha255) {
    const int inv = 255 - alpha255;
    const int r = (GetRValue(base) * inv + GetRValue(overlay) * alpha255) / 255;
    const int g = (GetGValue(base) * inv + GetGValue(overlay) * alpha255) / 255;
    const int b = (GetBValue(base) * inv + GetBValue(overlay) * alpha255) / 255;
    return RGB(r, g, b);
}

struct CharmPalette {
    COLORREF bg = RGB(0x1F, 0x1F, 0x1F);
    COLORREF border = RGB(0x3D, 0x3D, 0x3D);
    COLORREF hover = RGB(0x36, 0x36, 0x36);
    COLORREF press = RGB(0x4A, 0x4A, 0x4A);
    COLORREF divider = RGB(0x4A, 0x4A, 0x4A);
    COLORREF activeRow = RGB(0x3F, 0x3F, 0x3F);
    COLORREF sliderAccent = RGB(0x00, 0x78, 0xD7);
};

[[maybe_unused]] CharmPalette QueryCharmPalette(bool accentTheme) {
    CharmPalette pal;
    COLORREF dwmAccent = RGB(0x46, 0x17, 0xB4);
    DWORD abgr = 0;
    DWORD sz = sizeof(abgr);
    if (RegGetValueW(HKEY_CURRENT_USER, L"SOFTWARE\\Microsoft\\Windows\\DWM", L"AccentColor",
                     RRF_RT_REG_DWORD, nullptr, &abgr, &sz) == ERROR_SUCCESS) {
        dwmAccent = RGB(GetRValue(abgr), GetGValue(abgr), GetBValue(abgr));
    }
    pal.sliderAccent = dwmAccent;

    if (!accentTheme) {
        pal.bg = RGB(0x1F, 0x1F, 0x1F);
        pal.border = RGB(0x3D, 0x3D, 0x3D);
        pal.hover = RGB(0x36, 0x36, 0x36);
        pal.press = RGB(0x4A, 0x4A, 0x4A);
        pal.divider = RGB(0x4A, 0x4A, 0x4A);
        pal.activeRow = RGB(0x3A, 0x3A, 0x3A);
        return pal;
    }

    COLORREF satBg = 0;
    if (QueryImmersiveColorByName(L"ImmersiveSaturatedBackground", satBg) ||
        QueryImmersiveColorByName(L"ImmersiveStartBackground", satBg)) {
        pal.bg = satBg;
    } else {
        // Fallback: saturated dark variant of DWM AccentColor
        const double lum = 0.2126 * GetRValue(dwmAccent) + 0.7152 * GetGValue(dwmAccent) + 0.0722 * GetBValue(dwmAccent);
        const double scale = (lum > 120.0) ? (46.0 / lum) : 0.42;
        pal.bg = RGB(
            std::clamp(static_cast<int>(std::lround(GetRValue(dwmAccent) * scale)), 14, 96),
            std::clamp(static_cast<int>(std::lround(GetGValue(dwmAccent) * scale)), 14, 96),
            std::clamp(static_cast<int>(std::lround(GetBValue(dwmAccent) * scale)), 14, 118));
    }

    COLORREF c = 0;
    pal.hover = QueryImmersiveColorByName(L"ImmersiveSaturatedCommandRowHover", c)
        ? c : BlendColor(pal.bg, RGB(255, 255, 255), 28);
    pal.press = QueryImmersiveColorByName(L"ImmersiveSaturatedCommandRowPressed", c)
        ? c : BlendColor(pal.bg, RGB(255, 255, 255), 54);
    pal.divider = QueryImmersiveColorByName(L"ImmersiveSaturatedDivider", c)
        ? c : BlendColor(pal.bg, RGB(255, 255, 255), 48);
    pal.border = BlendColor(pal.bg, RGB(255, 255, 255), 42);
    pal.activeRow = BlendColor(pal.bg, RGB(255, 255, 255), 36);
    if (QueryImmersiveColorByName(L"ImmersiveSystemAccent", c)) {
        pal.sliderAccent = c;
    }
    return pal;
}

// --- Foreground App Context (Matches UIFILE 5601 eApplicationInfoSection: name + publisher, no icon) ---
struct AppContextInfo {
    HWND targetHwnd = nullptr;
    bool isDesktop = true;
    bool isUwp = false;
    std::wstring displayName = L"Desktop";
    std::wstring publisher;
};

[[maybe_unused]] AppContextInfo CaptureAppContext(HWND fg) {
    AppContextInfo info;
    if (!fg || !IsWindow(fg)) {
        return info;
    }
    wchar_t cls[128] = {};
    GetClassNameW(fg, cls, _countof(cls));
    if (_wcsicmp(cls, L"Progman") == 0 ||
        _wcsicmp(cls, L"WorkerW") == 0 ||
        _wcsicmp(cls, L"Shell_TrayWnd") == 0 ||
        _wcsicmp(cls, L"Shell_SecondaryTrayWnd") == 0 ||
        _wcsicmp(cls, kWindowClassName) == 0 ||
        _wcsicmp(cls, kFlyoutClassName) == 0 ||
        _wcsicmp(cls, kPopupClassName) == 0) {
        return info;
    }

    info.targetHwnd = fg;
    info.isDesktop = false;
    info.isUwp = (_wcsicmp(cls, L"ApplicationFrameWindow") == 0 ||
                  _wcsicmp(cls, L"Windows.UI.Core.CoreWindow") == 0);

    wchar_t title[256] = {};
    if (GetWindowTextW(fg, title, _countof(title)) > 0 && title[0] != L'\0') {
        info.displayName = title;
    } else {
        info.displayName = L"Desktop";
        info.isDesktop = true;
    }

    if (!info.isDesktop) {
        DWORD pid = 0;
        GetWindowThreadProcessId(fg, &pid);
        if (pid) {
            HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
            if (hProc) {
                wchar_t exePath[MAX_PATH] = {};
                DWORD pathLen = _countof(exePath);
                if (QueryFullProcessImageNameW(hProc, 0, exePath, &pathLen)) {
                    const wchar_t* base = wcsrchr(exePath, L'\\');
                    info.publisher = base ? (base + 1) : exePath;
                }
                CloseHandle(hProc);
            }
        }
    }
    return info;
}

// --- Core Audio Volume & Playback Devices ---
[[maybe_unused]] bool GetMasterAudioState(int& percentOut, bool& mutedOut) {
    percentOut = 0;
    mutedOut = false;
    IMMDeviceEnumerator* pEnum = nullptr;
    if (FAILED(CoCreateInstance(
            kClsidMMDeviceEnumerator, nullptr, CLSCTX_ALL,
            kIidIMMDeviceEnumerator, reinterpret_cast<void**>(&pEnum))) || !pEnum) {
        return false;
    }
    IMMDevice* pDev = nullptr;
    HRESULT hr = pEnum->GetDefaultAudioEndpoint(eRender, eConsole, &pDev);
    pEnum->Release();
    if (FAILED(hr) || !pDev) {
        return false;
    }
    IAudioEndpointVolume* pVol = nullptr;
    hr = pDev->Activate(kIidIAudioEndpointVolume, CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&pVol));
    pDev->Release();
    if (FAILED(hr) || !pVol) {
        return false;
    }
    float scalar = 0.0f;
    BOOL muted = FALSE;
    const bool ok = SUCCEEDED(pVol->GetMasterVolumeLevelScalar(&scalar)) && SUCCEEDED(pVol->GetMute(&muted));
    pVol->Release();
    if (!ok) {
        return false;
    }
    percentOut = std::clamp(static_cast<int>(std::lround(scalar * 100.0f)), 0, 100);
    mutedOut = (muted != FALSE);
    return true;
}

[[maybe_unused]] bool SetMasterAudioVolume(int percent) {
    percent = std::clamp(percent, 0, 100);
    IMMDeviceEnumerator* pEnum = nullptr;
    if (FAILED(CoCreateInstance(
            kClsidMMDeviceEnumerator, nullptr, CLSCTX_ALL,
            kIidIMMDeviceEnumerator, reinterpret_cast<void**>(&pEnum))) || !pEnum) {
        return false;
    }
    IMMDevice* pDev = nullptr;
    HRESULT hr = pEnum->GetDefaultAudioEndpoint(eRender, eConsole, &pDev);
    pEnum->Release();
    if (FAILED(hr) || !pDev) {
        return false;
    }
    IAudioEndpointVolume* pVol = nullptr;
    hr = pDev->Activate(kIidIAudioEndpointVolume, CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&pVol));
    pDev->Release();
    if (FAILED(hr) || !pVol) {
        return false;
    }
    const float scalar = static_cast<float>(percent) / 100.0f;
    hr = pVol->SetMasterVolumeLevelScalar(scalar, nullptr);
    if (SUCCEEDED(hr) && percent > 0) {
        pVol->SetMute(FALSE, nullptr);
    }
    pVol->Release();
    return SUCCEEDED(hr);
}

[[maybe_unused]] bool SetMasterAudioMute(bool muted) {
    IMMDeviceEnumerator* pEnum = nullptr;
    if (FAILED(CoCreateInstance(
            kClsidMMDeviceEnumerator, nullptr, CLSCTX_ALL,
            kIidIMMDeviceEnumerator, reinterpret_cast<void**>(&pEnum))) || !pEnum) {
        return false;
    }
    IMMDevice* pDev = nullptr;
    HRESULT hr = pEnum->GetDefaultAudioEndpoint(eRender, eConsole, &pDev);
    pEnum->Release();
    if (FAILED(hr) || !pDev) {
        return false;
    }
    IAudioEndpointVolume* pVol = nullptr;
    hr = pDev->Activate(kIidIAudioEndpointVolume, CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&pVol));
    pDev->Release();
    if (FAILED(hr) || !pVol) {
        return false;
    }
    hr = pVol->SetMute(muted ? TRUE : FALSE, nullptr);
    pVol->Release();
    return SUCCEEDED(hr);
}

struct AudioDeviceItem {
    std::wstring id;
    std::wstring name;
    bool isDefault = false;
};

[[maybe_unused]] std::vector<AudioDeviceItem> EnumerateAudioRenderDevices() {
    std::vector<AudioDeviceItem> items;
    IMMDeviceEnumerator* pEnum = nullptr;
    if (FAILED(CoCreateInstance(
            kClsidMMDeviceEnumerator, nullptr, CLSCTX_ALL,
            kIidIMMDeviceEnumerator, reinterpret_cast<void**>(&pEnum))) || !pEnum) {
        return items;
    }
    std::wstring defaultId;
    IMMDevice* pDef = nullptr;
    if (SUCCEEDED(pEnum->GetDefaultAudioEndpoint(eRender, eConsole, &pDef)) && pDef) {
        LPWSTR rawId = nullptr;
        if (SUCCEEDED(pDef->GetId(&rawId)) && rawId) {
            defaultId = rawId;
            CoTaskMemFree(rawId);
        }
        pDef->Release();
    }
    IMMDeviceCollection* pCol = nullptr;
    if (SUCCEEDED(pEnum->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &pCol)) && pCol) {
        UINT count = 0;
        if (SUCCEEDED(pCol->GetCount(&count))) {
            for (UINT i = 0; i < count && i < 12; ++i) {
                IMMDevice* pDev = nullptr;
                if (SUCCEEDED(pCol->Item(i, &pDev)) && pDev) {
                    AudioDeviceItem item;
                    LPWSTR rawId = nullptr;
                    if (SUCCEEDED(pDev->GetId(&rawId)) && rawId) {
                        item.id = rawId;
                        item.isDefault = (_wcsicmp(rawId, defaultId.c_str()) == 0);
                        CoTaskMemFree(rawId);
                    }
                    IPropertyStore* pStore = nullptr;
                    if (SUCCEEDED(pDev->OpenPropertyStore(STGM_READ, &pStore)) && pStore) {
                        PROPVARIANT pv;
                        PropVariantInit(&pv);
                        if (SUCCEEDED(pStore->GetValue(kPkeyDeviceFriendlyName, &pv)) &&
                            pv.vt == VT_LPWSTR && pv.pwszVal) {
                            item.name = pv.pwszVal;
                        }
                        PropVariantClear(&pv);
                        pStore->Release();
                    }
                    if (!item.name.empty()) {
                        items.push_back(std::move(item));
                    }
                    pDev->Release();
                }
            }
        }
        pCol->Release();
    }
    pEnum->Release();
    return items;
}

// --- Monitor Brightness (Internal LCD IOCTL + External DDC/CI via dxva2.dll) ---
constexpr DWORD kIoctlQueryDisplayBrightness = 0x00230498;
constexpr DWORD kIoctlSetDisplayBrightness = 0x0023049C;

struct LcdDisplayBrightness {
    UCHAR ucDisplayPolicy;
    UCHAR ucACBrightness;
    UCHAR ucDCBrightness;
};

struct DxvaPhysicalMonitor {
    HANDLE hPhysicalMonitor;
    WCHAR szPhysicalMonitorDescription[128];
};

bool QueryLcdBrightness(int& percentOut) {
    HANDLE hLcd = CreateFileW(L"\\\\.\\LCD", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                              nullptr, OPEN_EXISTING, 0, nullptr);
    if (hLcd == INVALID_HANDLE_VALUE) {
        return false;
    }
    LcdDisplayBrightness db{};
    DWORD returned = 0;
    const BOOL ok = DeviceIoControl(
        hLcd, kIoctlQueryDisplayBrightness, nullptr, 0, &db, sizeof(db), &returned, nullptr);
    CloseHandle(hLcd);
    if (!ok) {
        return false;
    }
    SYSTEM_POWER_STATUS sps{};
    const bool onBattery = (GetSystemPowerStatus(&sps) && sps.ACLineStatus == 0);
    percentOut = std::clamp(static_cast<int>(onBattery ? db.ucDCBrightness : db.ucACBrightness), 0, 100);
    return true;
}

bool SetLcdBrightness(int percent) {
    percent = std::clamp(percent, 0, 100);
    HANDLE hLcd = CreateFileW(L"\\\\.\\LCD", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                              nullptr, OPEN_EXISTING, 0, nullptr);
    if (hLcd == INVALID_HANDLE_VALUE) {
        return false;
    }
    LcdDisplayBrightness db{};
    db.ucDisplayPolicy = 3;
    db.ucACBrightness = static_cast<UCHAR>(percent);
    db.ucDCBrightness = static_cast<UCHAR>(percent);
    DWORD returned = 0;
    const BOOL ok = DeviceIoControl(
        hLcd, kIoctlSetDisplayBrightness, &db, sizeof(db), nullptr, 0, &returned, nullptr);
    CloseHandle(hLcd);
    return ok != FALSE;
}

bool QueryDdcBrightness(HMONITOR hMon, int& percentOut) {
    if (!hMon) {
        return false;
    }
    HMODULE hDxva = LoadLibraryW(L"dxva2.dll");
    if (!hDxva) {
        return false;
    }
    using GetNumFn = BOOL(WINAPI*)(HMONITOR, LPDWORD);
    using GetPhysFn = BOOL(WINAPI*)(HMONITOR, DWORD, DxvaPhysicalMonitor*);
    using GetBrtFn = BOOL(WINAPI*)(HANDLE, LPDWORD, LPDWORD, LPDWORD);
    using DestroyFn = BOOL(WINAPI*)(DWORD, DxvaPhysicalMonitor*);
    auto pGetNum = reinterpret_cast<GetNumFn>(GetProcAddress(hDxva, "GetNumberOfPhysicalMonitorsFromHMONITOR"));
    auto pGetPhys = reinterpret_cast<GetPhysFn>(GetProcAddress(hDxva, "GetPhysicalMonitorsFromHMONITOR"));
    auto pGetBrt = reinterpret_cast<GetBrtFn>(GetProcAddress(hDxva, "GetMonitorBrightness"));
    auto pDestroy = reinterpret_cast<DestroyFn>(GetProcAddress(hDxva, "DestroyPhysicalMonitors"));
    bool ok = false;
    if (pGetNum && pGetPhys && pGetBrt && pDestroy) {
        DWORD count = 0;
        if (pGetNum(hMon, &count) && count > 0) {
            std::vector<DxvaPhysicalMonitor> mons(count);
            if (pGetPhys(hMon, count, mons.data())) {
                DWORD minB = 0, curB = 0, maxB = 100;
                if (pGetBrt(mons[0].hPhysicalMonitor, &minB, &curB, &maxB) && maxB > minB) {
                    percentOut = std::clamp(
                        static_cast<int>(std::lround(100.0 * (curB - minB) / (maxB - minB))), 0, 100);
                    ok = true;
                }
                pDestroy(count, mons.data());
            }
        }
    }
    FreeLibrary(hDxva);
    return ok;
}

bool SetDdcBrightness(HMONITOR hMon, int percent) {
    if (!hMon) {
        return false;
    }
    percent = std::clamp(percent, 0, 100);
    HMODULE hDxva = LoadLibraryW(L"dxva2.dll");
    if (!hDxva) {
        return false;
    }
    using GetNumFn = BOOL(WINAPI*)(HMONITOR, LPDWORD);
    using GetPhysFn = BOOL(WINAPI*)(HMONITOR, DWORD, DxvaPhysicalMonitor*);
    using GetBrtFn = BOOL(WINAPI*)(HANDLE, LPDWORD, LPDWORD, LPDWORD);
    using SetBrtFn = BOOL(WINAPI*)(HANDLE, DWORD);
    using DestroyFn = BOOL(WINAPI*)(DWORD, DxvaPhysicalMonitor*);
    auto pGetNum = reinterpret_cast<GetNumFn>(GetProcAddress(hDxva, "GetNumberOfPhysicalMonitorsFromHMONITOR"));
    auto pGetPhys = reinterpret_cast<GetPhysFn>(GetProcAddress(hDxva, "GetPhysicalMonitorsFromHMONITOR"));
    auto pGetBrt = reinterpret_cast<GetBrtFn>(GetProcAddress(hDxva, "GetMonitorBrightness"));
    auto pSetBrt = reinterpret_cast<SetBrtFn>(GetProcAddress(hDxva, "SetMonitorBrightness"));
    auto pDestroy = reinterpret_cast<DestroyFn>(GetProcAddress(hDxva, "DestroyPhysicalMonitors"));
    bool ok = false;
    if (pGetNum && pGetPhys && pGetBrt && pSetBrt && pDestroy) {
        DWORD count = 0;
        if (pGetNum(hMon, &count) && count > 0) {
            std::vector<DxvaPhysicalMonitor> mons(count);
            if (pGetPhys(hMon, count, mons.data())) {
                DWORD minB = 0, curB = 0, maxB = 100;
                if (pGetBrt(mons[0].hPhysicalMonitor, &minB, &curB, &maxB) && maxB > minB) {
                    const DWORD target = minB + static_cast<DWORD>(std::lround((maxB - minB) * (percent / 100.0)));
                    ok = (pSetBrt(mons[0].hPhysicalMonitor, target) != FALSE);
                }
                pDestroy(count, mons.data());
            }
        }
    }
    FreeLibrary(hDxva);
    return ok;
}

struct BrightnessState {
    bool supported = false;
    bool useLcd = false;
    int percent = 100;
};

[[maybe_unused]] BrightnessState QueryMonitorBrightnessState(HMONITOR hMon) {
    BrightnessState st;
    int pct = 0;
    if (QueryLcdBrightness(pct)) {
        st.supported = true;
        st.useLcd = true;
        st.percent = pct;
        return st;
    }
    if (QueryDdcBrightness(hMon, pct)) {
        st.supported = true;
        st.useLcd = false;
        st.percent = pct;
    }
    return st;
}

[[maybe_unused]] bool ApplyMonitorBrightness(HMONITOR hMon, const BrightnessState& st, int percent) {
    if (!st.supported) {
        return false;
    }
    return st.useLcd ? SetLcdBrightness(percent) : SetDdcBrightness(hMon, percent);
}

// --- Network Status (INetworkListManager + dynamic wlanapi.dll) ---
struct NetworkStatusInfo {
    bool connected = false;
    bool isWifi = false;
    int signalQuality = 100;
    std::wstring label = L"Unavailable";
};

struct WlanInterfaceInfoMini {
    GUID InterfaceGuid;
    WCHAR strInterfaceDescription[256];
    DWORD isState;
};
struct WlanInterfaceInfoListMini {
    DWORD dwNumberOfItems;
    DWORD dwIndex;
    WlanInterfaceInfoMini InterfaceInfo[1];
};
struct WlanDot11SsidMini {
    ULONG uSSIDLength;
    UCHAR ucSSID[32];
};
struct WlanAssociationAttrsMini {
    WlanDot11SsidMini dot11Ssid;
    DWORD dot11BssType;
    UCHAR dot11Bssid[6];
    DWORD dot11PhyType;
    ULONG uDot11PhyIndex;
    ULONG wlanSignalQuality;
    ULONG ulRxRate;
    ULONG ulTxRate;
};
struct WlanConnectionAttrsMini {
    DWORD isState;
    DWORD wlanConnectionMode;
    WCHAR strProfileName[256];
    WlanAssociationAttrsMini wlanAssociationAttributes;
};

[[maybe_unused]] NetworkStatusInfo QueryNetworkStatus() {
    NetworkStatusInfo info;
    HMODULE hWlan = LoadLibraryW(L"wlanapi.dll");
    if (hWlan) {
        using WlanOpenHandleFn = DWORD(WINAPI*)(DWORD, PVOID, PDWORD, PHANDLE);
        using WlanCloseHandleFn = DWORD(WINAPI*)(HANDLE, PVOID);
        using WlanEnumInterfacesFn = DWORD(WINAPI*)(HANDLE, PVOID, WlanInterfaceInfoListMini**);
        using WlanQueryInterfaceFn = DWORD(WINAPI*)(HANDLE, const GUID*, DWORD, PVOID, PDWORD, PVOID*, PDWORD);
        using WlanFreeMemoryFn = VOID(WINAPI*)(PVOID);
        auto pOpen = reinterpret_cast<WlanOpenHandleFn>(GetProcAddress(hWlan, "WlanOpenHandle"));
        auto pClose = reinterpret_cast<WlanCloseHandleFn>(GetProcAddress(hWlan, "WlanCloseHandle"));
        auto pEnum = reinterpret_cast<WlanEnumInterfacesFn>(GetProcAddress(hWlan, "WlanEnumInterfaces"));
        auto pQuery = reinterpret_cast<WlanQueryInterfaceFn>(GetProcAddress(hWlan, "WlanQueryInterface"));
        auto pFree = reinterpret_cast<WlanFreeMemoryFn>(GetProcAddress(hWlan, "WlanFreeMemory"));
        if (pOpen && pClose && pEnum && pQuery && pFree) {
            DWORD negVer = 0;
            HANDLE hClient = nullptr;
            if (pOpen(2, nullptr, &negVer, &hClient) == ERROR_SUCCESS && hClient) {
                WlanInterfaceInfoListMini* list = nullptr;
                if (pEnum(hClient, nullptr, &list) == ERROR_SUCCESS && list) {
                    for (DWORD i = 0; i < list->dwNumberOfItems; ++i) {
                        if (list->InterfaceInfo[i].isState == 1) {
                            DWORD dataSize = 0;
                            WlanConnectionAttrsMini* attrs = nullptr;
                            DWORD opcodeType = 0;
                            if (pQuery(hClient, &list->InterfaceInfo[i].InterfaceGuid,
                                       7, nullptr, &dataSize, reinterpret_cast<PVOID*>(&attrs),
                                       &opcodeType) == ERROR_SUCCESS && attrs) {
                                info.connected = true;
                                info.isWifi = true;
                                info.signalQuality = static_cast<int>(
                                    std::min<ULONG>(attrs->wlanAssociationAttributes.wlanSignalQuality, 100));
                                const ULONG ssidLen = std::min<ULONG>(
                                    attrs->wlanAssociationAttributes.dot11Ssid.uSSIDLength, 32);
                                if (ssidLen > 0) {
                                    int wlen = MultiByteToWideChar(
                                        CP_UTF8, 0,
                                        reinterpret_cast<const char*>(attrs->wlanAssociationAttributes.dot11Ssid.ucSSID),
                                        static_cast<int>(ssidLen), nullptr, 0);
                                    if (wlen > 0) {
                                        info.label.resize(static_cast<size_t>(wlen));
                                        MultiByteToWideChar(
                                            CP_UTF8, 0,
                                            reinterpret_cast<const char*>(attrs->wlanAssociationAttributes.dot11Ssid.ucSSID),
                                            static_cast<int>(ssidLen), info.label.data(), wlen);
                                    }
                                }
                                if (info.label.empty() || info.label == L"Unavailable") {
                                    info.label = attrs->strProfileName[0] ? attrs->strProfileName : L"Wi-Fi";
                                }
                                pFree(attrs);
                                break;
                            }
                        }
                    }
                    pFree(list);
                }
                pClose(hClient, nullptr);
            }
        }
        FreeLibrary(hWlan);
    }

    if (info.connected) {
        return info;
    }

    INetworkListManager* pNlm = nullptr;
    if (SUCCEEDED(CoCreateInstance(
            kClsidNetworkListManager, nullptr, CLSCTX_ALL,
            kIidINetworkListManager, reinterpret_cast<void**>(&pNlm))) && pNlm) {
        VARIANT_BOOL isInet = VARIANT_FALSE;
        VARIANT_BOOL isConn = VARIANT_FALSE;
        pNlm->IsConnectedToInternet(&isInet);
        pNlm->IsConnected(&isConn);
        pNlm->Release();
        if (isInet == VARIANT_TRUE || isConn == VARIANT_TRUE) {
            info.connected = true;
            info.isWifi = false;
            info.label = (isInet == VARIANT_TRUE) ? L"Internet access" : L"Limited";
        }
    }
    return info;
}

// --- Notifications (Quiet Hours / Toast Toggle) ---
[[maybe_unused]] bool AreNotificationsEnabled() {
    DWORD val = 1;
    DWORD sz = sizeof(val);
    LONG rc = RegGetValueW(
        HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Notifications\\Settings",
        L"NOC_GLOBAL_SETTING_TOASTS_ENABLED",
        RRF_RT_REG_DWORD,
        nullptr,
        &val,
        &sz);
    return (rc != ERROR_SUCCESS) || (val != 0);
}

void SetNotificationsEnabled(bool enabled, int hideHours) {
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
    HWND host = g_hostHwnd.load(std::memory_order_acquire);
    if (enabled || hideHours <= 0) {
        g_notificationsHideHours = 0;
        if (host) {
            KillTimer(host, kTimerRestoreNotifications);
        }
    } else {
        g_notificationsHideHours = hideHours;
        if (host) {
            SetTimer(host, kTimerRestoreNotifications,
                     static_cast<UINT>(hideHours) * 3600u * 1000u, nullptr);
        }
    }
}

// --- Power Actions ---
struct PowerCapabilitiesMini {
    bool canSleep = true;
    bool canHibernate = false;
};

[[maybe_unused]] PowerCapabilitiesMini QueryPowerCapabilities() {
    PowerCapabilitiesMini res;
    HMODULE hPowr = LoadLibraryW(L"powrprof.dll");
    if (!hPowr) {
        return res;
    }
    using GetPwrCapsFn = BOOLEAN(WINAPI*)(PSYSTEM_POWER_CAPABILITIES);
    auto fn = reinterpret_cast<GetPwrCapsFn>(GetProcAddress(hPowr, "GetPwrCapabilities"));
    if (fn) {
        SYSTEM_POWER_CAPABILITIES caps{};
        if (fn(&caps)) {
            res.canSleep = true;  // Covers S1-S3 and Modern Standby (S0ix/AoAc)
            res.canHibernate = (caps.SystemS4 && caps.HiberFilePresent);
        }
    }
    FreeLibrary(hPowr);
    return res;
}

bool EnableShutdownPrivilege() {
    HANDLE hToken = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &hToken)) {
        return false;
    }
    TOKEN_PRIVILEGES tp{};
    bool ok = false;
    if (LookupPrivilegeValueW(nullptr, L"SeShutdownPrivilege", &tp.Privileges[0].Luid)) {
        tp.PrivilegeCount = 1;
        tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
        ok = (AdjustTokenPrivileges(hToken, FALSE, &tp, 0, nullptr, nullptr) != FALSE) &&
             (GetLastError() == ERROR_SUCCESS);
    }
    CloseHandle(hToken);
    return ok;
}

[[maybe_unused]] void ExecutePowerAction(int action) {
    if (action == 0 || action == 1) {
        HMODULE hPowr = LoadLibraryW(L"powrprof.dll");
        if (hPowr) {
            using SetSuspendStateFn = BOOLEAN(WINAPI*)(BOOLEAN, BOOLEAN, BOOLEAN);
            auto fn = reinterpret_cast<SetSuspendStateFn>(GetProcAddress(hPowr, "SetSuspendState"));
            if (fn) {
                fn(action == 1 ? TRUE : FALSE, FALSE, FALSE);
            }
            FreeLibrary(hPowr);
        }
        return;
    }
    EnableShutdownPrivilege();
    if (action == 2) {
        constexpr UINT kEwxHybridShutdown = 0x00400000;
        if (!ExitWindowsEx(EWX_SHUTDOWN | kEwxHybridShutdown,
                           SHTDN_REASON_MAJOR_OTHER | SHTDN_REASON_FLAG_PLANNED)) {
            LaunchShellTarget(L"shutdown.exe", L"/s /hybrid /t 0");
        }
    } else if (action == 3) {
        if (!ExitWindowsEx(EWX_REBOOT, SHTDN_REASON_MAJOR_OTHER | SHTDN_REASON_FLAG_PLANNED)) {
            LaunchShellTarget(L"shutdown.exe", L"/r /t 0");
        }
    }
}

// --- Keyboard Layout Switcher (Matches UIFILE 5705 InputIndicatorMoshTile) ---
struct KeyboardLayoutItem {
    HKL hkl = nullptr;
    std::wstring shortCode;
    std::wstring layoutShort;
    std::wstring displayName;
    bool active = false;
};

[[maybe_unused]] std::vector<KeyboardLayoutItem> EnumerateKeyboardLayouts(HWND targetHwnd) {
    std::vector<KeyboardLayoutItem> items;
    DWORD tid = targetHwnd && IsWindow(targetHwnd) ? GetWindowThreadProcessId(targetHwnd, nullptr) : 0;
    HKL activeHkl = GetKeyboardLayout(tid);

    int count = GetKeyboardLayoutList(0, nullptr);
    if (count <= 0) {
        return items;
    }
    std::vector<HKL> hkls(static_cast<size_t>(count));
    count = GetKeyboardLayoutList(count, hkls.data());
    for (int i = 0; i < count; ++i) {
        KeyboardLayoutItem item;
        item.hkl = hkls[static_cast<size_t>(i)];
        item.active = (item.hkl == activeHkl);
        const LCID lcid = MAKELCID(LOWORD(reinterpret_cast<UINT_PTR>(item.hkl)), SORT_DEFAULT);
        wchar_t iso[16] = {};
        if (GetLocaleInfoW(lcid, LOCALE_SISO639LANGNAME2, iso, _countof(iso)) > 0) {
            for (wchar_t* p = iso; *p; ++p) {
                *p = static_cast<wchar_t>(towupper(*p));
            }
            item.shortCode = iso;
        } else {
            item.shortCode = L"ENG";
        }
        wchar_t ctry[16] = {};
        if (GetLocaleInfoW(lcid, LOCALE_SISO3166CTRYNAME, ctry, _countof(ctry)) > 0) {
            item.layoutShort = ctry;
        } else {
            item.layoutShort = L"Keyboard";
        }
        wchar_t disp[128] = {};
        if (GetLocaleInfoW(lcid, LOCALE_SLOCALIZEDDISPLAYNAME, disp, _countof(disp)) > 0) {
            item.displayName = disp;
        } else {
            item.displayName = item.shortCode;
        }
        items.push_back(std::move(item));
    }
    return items;
}

// --- Display Project Topology (QueryDisplayConfig + DisplaySwitch.exe) ---
enum class ProjectTopology {
    Unknown,
    Internal,
    Clone,
    Extend,
    External,
};

[[maybe_unused]] ProjectTopology QueryCurrentProjectTopology() {
    UINT32 pathCount = 0;
    UINT32 modeCount = 0;
    if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &pathCount, &modeCount) != ERROR_SUCCESS ||
        pathCount == 0) {
        return ProjectTopology::Unknown;
    }
    std::vector<DISPLAYCONFIG_PATH_INFO> paths(pathCount);
    std::vector<DISPLAYCONFIG_MODE_INFO> modes(modeCount);
    DISPLAYCONFIG_TOPOLOGY_ID topoId = DISPLAYCONFIG_TOPOLOGY_INTERNAL;
    if (QueryDisplayConfig(QDC_DATABASE_CURRENT, &pathCount, paths.data(),
                           &modeCount, modes.data(), &topoId) == ERROR_SUCCESS) {
        switch (topoId) {
            case DISPLAYCONFIG_TOPOLOGY_INTERNAL: return ProjectTopology::Internal;
            case DISPLAYCONFIG_TOPOLOGY_CLONE:    return ProjectTopology::Clone;
            case DISPLAYCONFIG_TOPOLOGY_EXTEND:   return ProjectTopology::Extend;
            case DISPLAYCONFIG_TOPOLOGY_EXTERNAL: return ProjectTopology::External;
            default: break;
        }
    }
    return ProjectTopology::Unknown;
}

// --- Printers Enumeration (dynamic winspool.drv) ---
struct PrinterInfoMini {
    std::wstring name;
    bool isDefault = false;
    bool offline = false;
};

struct PrinterInfo2Mini {
    LPWSTR pServerName;
    LPWSTR pPrinterName;
    LPWSTR pShareName;
    LPWSTR pPortName;
    LPWSTR pDriverName;
    LPWSTR pComment;
    LPWSTR pLocation;
    LPVOID pDevMode;
    LPWSTR pSepFile;
    LPWSTR pPrintProcessor;
    LPWSTR pDatatype;
    LPWSTR pParameters;
    LPVOID pSecurityDescriptor;
    DWORD Attributes;
    DWORD Priority;
    DWORD DefaultPriority;
    DWORD StartTime;
    DWORD UntilTime;
    DWORD Status;
    DWORD cJobs;
    DWORD AveragePPM;
};

[[maybe_unused]] std::vector<PrinterInfoMini> EnumerateInstalledPrinters() {
    std::vector<PrinterInfoMini> list;
    HMODULE hSpool = LoadLibraryW(L"winspool.drv");
    if (!hSpool) {
        return list;
    }
    using EnumPrintersFn = BOOL(WINAPI*)(DWORD, LPWSTR, DWORD, LPBYTE, DWORD, LPDWORD, LPDWORD);
    using GetDefaultPrinterFn = BOOL(WINAPI*)(LPWSTR, LPDWORD);
    auto pEnum = reinterpret_cast<EnumPrintersFn>(GetProcAddress(hSpool, "EnumPrintersW"));
    auto pDef = reinterpret_cast<GetDefaultPrinterFn>(GetProcAddress(hSpool, "GetDefaultPrinterW"));

    std::wstring defName;
    if (pDef) {
        DWORD len = 0;
        pDef(nullptr, &len);
        if (len > 0) {
            defName.resize(len);
            if (pDef(defName.data(), &len)) {
                while (!defName.empty() && defName.back() == L'\0') {
                    defName.pop_back();
                }
            } else {
                defName.clear();
            }
        }
    }

    if (pEnum) {
        constexpr DWORD kFlags = 0x00000002 | 0x00000004;
        DWORD needed = 0;
        DWORD returned = 0;
        pEnum(kFlags, nullptr, 2, nullptr, 0, &needed, &returned);
        if (needed > 0) {
            std::vector<BYTE> buf(needed);
            if (pEnum(kFlags, nullptr, 2, buf.data(), needed, &needed, &returned)) {
                auto* arr = reinterpret_cast<const PrinterInfo2Mini*>(buf.data());
                for (DWORD i = 0; i < returned && i < 12; ++i) {
                    if (arr[i].pPrinterName && arr[i].pPrinterName[0]) {
                        PrinterInfoMini pi;
                        pi.name = arr[i].pPrinterName;
                        pi.isDefault = (!defName.empty() && _wcsicmp(pi.name.c_str(), defName.c_str()) == 0);
                        pi.offline = ((arr[i].Attributes & 0x00000400) != 0);
                        list.push_back(std::move(pi));
                    }
                }
            }
        }
    }
    FreeLibrary(hSpool);
    return list;
}

// ===========================================================================
// Native DirectUI (dui70.dll) Engine & explorer.exe COM Service Hook
// ===========================================================================

enum class FlyoutKind {
    None = 0,
    Settings,
    Devices,
};

enum class DevicesSubView {
    Root = 0,
    Play,
    Print,
    Project,
};

enum class PopupKind {
    None = 0,
    Volume,
    Screen,
    Notifications,
    Power,
    Keyboard,
};

enum class ActionKind {
    None = 0,
    OpenControlPanel,
    OpenPersonalization,
    OpenPcInfo,
    OpenHelp,
    OpenPcSettings,
    OpenAppSettings,
    CloseAppWindow,
    TileNetwork,
    TileVolume,
    TileScreen,
    TileNotifications,
    TilePower,
    TileKeyboard,
    PopupMuteToggle,
    PopupRotationToggle,
    NotifyOn,
    NotifyOff,
    NotifyHide1h,
    NotifyHide3h,
    NotifyHide8h,
    PowerSleep,
    PowerShutdown,
    PowerRestart,
    SwitchKeyboardLayout,
    DevicesShowPlay,
    DevicesShowPrint,
    DevicesShowProject,
    DevicesBackToRoot,
    ProjectModeInternal,
    ProjectModeClone,
    ProjectModeExtend,
    ProjectModeExternal,
    OpenDisplaySwitch,
    OpenAddPrinter,
    OpenAddWirelessDisplay,
    OpenAddDevice,
    OpenPrinterQueue,
    OpenSoundSettings,
    OpenConnectFlyout,
};

struct DuiActionEntry {
    ActionKind kind = ActionKind::None;
    std::wstring paramStr;
    int paramInt = 0;
    HKL hkl = nullptr;
};

#if defined(_M_X64) || defined(__x86_64__) || defined(_M_ARM64) || defined(__aarch64__)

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
    virtual void OnListenedEvent(void* peFrom, DuiEvent* pEvent) = 0;
    virtual void OnListenedInput(void* peFrom, void* pInput) = 0;
};

using FnInitProcessPriv = HRESULT(WINAPI*)(unsigned long, HINSTANCE, unsigned char, unsigned int, unsigned char);
using FnUnInitProcessPriv = HRESULT(WINAPI*)(HINSTANCE);
using FnInitThread = HRESULT(WINAPI*)(unsigned int);
using FnUnInitThread = void(WINAPI*)();
using FnStrToID = ATOM(WINAPI*)(const wchar_t*);

using FnDuiXmlParserCreate = HRESULT(*)(
    void** ppParser, void* pGetSheetCb, void* pSheetCtx,
    void (*pErrorCb)(const wchar_t*, const wchar_t*, int, void*), void* pErrorCtx);
using FnDuiXmlParserSetXML = HRESULT(*)(void* self, const wchar_t* pszXML, HINSTANCE hInst, HINSTANCE hTheme);
using FnDuiXmlParserCreateElement = HRESULT(*)(
    void* self, const wchar_t* pszResId, void* peSubstitute, void* peParent,
    unsigned long* pdwDeferCookie, void** ppElement);
using FnDuiXmlParserDestroy = void(*)(void* self);
using FnDuiXmlParserSetRootWindow = void(*)(void* self, HWND hwnd);

using FnNativeHostCreate = HRESULT(*)(
    const wchar_t* pszTitle, HWND hwndParent, HICON hIcon,
    int dX, int dY, int dWidth, int dHeight,
    int iExStyle, int iStyle, unsigned int nOptions, void** ppHost);
using FnNativeHostHost = void(*)(void* self, void* pe);
using FnNativeHostShowWindow = void(*)(void* self, int iShow);
using FnNativeHostHideWindow = void(*)(void* self);
using FnNativeHostGetHWND = HWND(*)(void* self);
using FnNativeHostDestroy = void(*)(void* self);
using FnNativeHostSyncDestroy = void(*)(void* self);

using FnHwndElementCreate = HRESULT(*)(
    HWND hwndParent, bool fDblBuffer, unsigned int nCreate,
    void* peParent, unsigned long* pdwDeferCookie, void** ppElement);

using FnElementFindDescendent = void*(*)(void* self, ATOM id);
using FnElementGetID = ATOM(*)(void* self);
using FnElementGetParent = void*(*)(void* self);
using FnElementSetContentString = HRESULT(*)(void* self, const wchar_t* psz);
using FnElementSetVisible = HRESULT(*)(void* self, bool fVisible);
using FnElementEndDefer = void(*)(void* self, unsigned long dwCookie);
using FnElementAddListener = HRESULT(*)(void* self, IDuiElementListener* pel);
using FnElementRemoveListener = void(*)(void* self, IDuiElementListener* pel);
using FnElementDestroy = HRESULT(*)(void* self, bool fDelayed);
using FnElementDestroyAll = HRESULT(*)(void* self, bool fDelayed);

using FnGetUid = void*(*)(DuiUid* out);

inline DuiUid CallDuiGetUid(FnGetUid fn) {
    if (!fn) return {nullptr};
    DuiUid out{nullptr};
    void* ret = fn(&out);
    if (out.ptr != nullptr) return out;
    return {ret};
}
using FnTouchSliderSetValue = void(*)(void* self, int val, bool fAnimate);
using FnTouchSliderGetValue = int(*)(void* self);
using FnTouchSliderSetContinuous = void(*)(void* self, bool fContinuous);
using FnRegisterControl = HRESULT(*)();

struct DuiApi {
    HMODULE hDui = nullptr;
    bool loaded = false;

    FnInitProcessPriv InitProcessPriv = nullptr;
    FnUnInitProcessPriv UnInitProcessPriv = nullptr;
    FnInitThread InitThread = nullptr;
    FnUnInitThread UnInitThread = nullptr;
    FnStrToID StrToID = nullptr;

    FnDuiXmlParserCreate ParserCreate = nullptr;
    FnDuiXmlParserSetXML ParserSetXML = nullptr;
    FnDuiXmlParserCreateElement ParserCreateElement = nullptr;
    FnDuiXmlParserDestroy ParserDestroy = nullptr;
    FnDuiXmlParserSetRootWindow ParserSetRootWindow = nullptr;

    FnNativeHostCreate HostCreate = nullptr;
    FnNativeHostHost HostHost = nullptr;
    FnNativeHostShowWindow HostShowWindow = nullptr;
    FnNativeHostHideWindow HostHideWindow = nullptr;
    FnNativeHostGetHWND HostGetHWND = nullptr;
    FnNativeHostDestroy HostDestroy = nullptr;
    FnNativeHostSyncDestroy HostSyncDestroy = nullptr;

    FnHwndElementCreate HwndElemCreate = nullptr;

    FnElementFindDescendent ElemFindDescendent = nullptr;
    FnElementGetID ElemGetID = nullptr;
    FnElementGetParent ElemGetParent = nullptr;
    FnElementSetContentString ElemSetContentString = nullptr;
    FnElementSetVisible ElemSetVisible = nullptr;
    FnElementEndDefer ElemEndDefer = nullptr;
    FnElementAddListener ElemAddListener = nullptr;
    FnElementRemoveListener ElemRemoveListener = nullptr;
    FnElementDestroy ElemDestroy = nullptr;
    FnElementDestroyAll ElemDestroyAll = nullptr;

    FnGetUid TouchButtonClick = nullptr;
    FnGetUid ButtonClick = nullptr;
    FnGetUid TouchSliderUpdated = nullptr;
    FnTouchSliderSetValue SliderSetValue = nullptr;
    FnTouchSliderGetValue SliderGetValue = nullptr;
    FnTouchSliderSetContinuous SliderSetContinuous = nullptr;

    FnRegisterControl RegisterTouchButton = nullptr;
    FnRegisterControl RegisterTouchSlider = nullptr;
    FnRegisterControl RegisterTouchScrollViewer = nullptr;

    DuiUid uidTouchButtonClick{nullptr};
    DuiUid uidButtonClick{nullptr};
    DuiUid uidTouchSliderUpdated{nullptr};

    template <typename T>
    bool Resolve(T& out, const char* name, bool required = true) {
        out = reinterpret_cast<T>(GetProcAddress(hDui, name));
        if (!out && required) {
            ModLog(L"dui70.dll missing required export: %S", name);
            return false;
        }
        return true;
    }

    bool Load() {
        if (loaded) return true;
        hDui = GetModuleHandleW(L"dui70.dll");
        if (!hDui) hDui = LoadLibraryW(L"dui70.dll");
        if (!hDui) {
            ModLog(L"Failed to load dui70.dll (err=%lu)", GetLastError());
            return false;
        }

        bool ok = true;
        ok &= Resolve(InitProcessPriv, "InitProcessPriv");
        ok &= Resolve(UnInitProcessPriv, "UnInitProcessPriv");
        ok &= Resolve(InitThread, "InitThread");
        ok &= Resolve(UnInitThread, "UnInitThread");
        ok &= Resolve(StrToID, "StrToID");

        ok &= Resolve(ParserCreate, "?Create@DUIXmlParser@DirectUI@@SAJPEAPEAV12@P6APEAVValue@2@PEBGPEAX@Z2P6AX11H2@Z2@Z");
        ok &= Resolve(ParserSetXML, "?SetXML@DUIXmlParser@DirectUI@@QEAAJPEBGPEAUHINSTANCE__@@1@Z");
        ok &= Resolve(ParserCreateElement, "?CreateElement@DUIXmlParser@DirectUI@@QEAAJPEBGPEAVElement@2@1PEAKPEAPEAV32@@Z");
        ok &= Resolve(ParserDestroy, "?Destroy@DUIXmlParser@DirectUI@@QEAAXXZ");
        Resolve(ParserSetRootWindow, "?SetRootWindowForTheming@DUIXmlParser@DirectUI@@QEAAXPEAUHWND__@@@Z", false);

        ok &= Resolve(HostCreate, "?Create@NativeHWNDHost@DirectUI@@SAJPEBGPEAUHWND__@@PEAUHICON__@@HHHHHHIPEAPEAV12@@Z");
        ok &= Resolve(HostHost, "?Host@NativeHWNDHost@DirectUI@@QEAAXPEAVElement@2@@Z");
        ok &= Resolve(HostShowWindow, "?ShowWindow@NativeHWNDHost@DirectUI@@QEAAXH@Z");
        Resolve(HostHideWindow, "?HideWindow@NativeHWNDHost@DirectUI@@QEAAXXZ", false);
        ok &= Resolve(HostGetHWND, "?GetHWND@NativeHWNDHost@DirectUI@@QEAAPEAUHWND__@@XZ");
        ok &= Resolve(HostDestroy, "?Destroy@NativeHWNDHost@DirectUI@@QEAAXXZ");
        Resolve(HostSyncDestroy, "?SyncDestroyWindow@NativeHWNDHost@DirectUI@@QEAAXXZ", false);

        ok &= Resolve(HwndElemCreate, "?Create@HWNDElement@DirectUI@@SAJPEAUHWND__@@_NIPEAVElement@2@PEAKPEAPEAV42@@Z");

        ok &= Resolve(ElemFindDescendent, "?FindDescendent@Element@DirectUI@@QEAAPEAV12@G@Z");
        ok &= Resolve(ElemGetID, "?GetID@Element@DirectUI@@QEAAGXZ");
        Resolve(ElemGetParent, "?GetParent@Element@DirectUI@@QEAAPEAV12@XZ", false);
        ok &= Resolve(ElemSetContentString, "?SetContentString@Element@DirectUI@@QEAAJPEBG@Z");
        Resolve(ElemSetVisible, "?SetVisible@Element@DirectUI@@QEAAJ_N@Z", false);
        ok &= Resolve(ElemEndDefer, "?EndDefer@Element@DirectUI@@QEAAXK@Z");
        ok &= Resolve(ElemAddListener, "?AddListener@Element@DirectUI@@QEAAJPEAUIElementListener@2@@Z");
        ok &= Resolve(ElemRemoveListener, "?RemoveListener@Element@DirectUI@@QEAAXPEAUIElementListener@2@@Z");
        ok &= Resolve(ElemDestroy, "?Destroy@Element@DirectUI@@QEAAJ_N@Z");
        Resolve(ElemDestroyAll, "?DestroyAll@Element@DirectUI@@QEAAJ_N@Z", false);

        Resolve(TouchButtonClick, "?Click@TouchButton@DirectUI@@SA?AVUID@@XZ", false);
        Resolve(ButtonClick, "?Click@Button@DirectUI@@SA?AVUID@@XZ", false);
        Resolve(TouchSliderUpdated, "?SliderUpdated@TouchSlider@DirectUI@@SA?AVUID@@XZ", false);
        Resolve(SliderSetValue, "?SetThumbValue@TouchSlider@DirectUI@@QEAAXH_N@Z", false);
        Resolve(SliderGetValue, "?GetThumbValue@TouchSlider@DirectUI@@QEAAHXZ", false);
        Resolve(SliderSetContinuous, "?SetFireContinuousSliderEvent@TouchSlider@DirectUI@@QEAAX_N@Z", false);

        Resolve(RegisterTouchButton, "?Register@TouchButton@DirectUI@@SAJXZ", false);
        Resolve(RegisterTouchSlider, "?Register@TouchSlider@DirectUI@@SAJXZ", false);
        Resolve(RegisterTouchScrollViewer, "?Register@TouchScrollViewer@DirectUI@@SAJXZ", false);

        if (!ok) return false;
        loaded = true;
        return true;
    }
};

DuiApi g_dui;

void DuiParseErrorCb(const wchar_t* pszError, const wchar_t* pszToken, int dLine, void*) {
    ModLog(L"DirectUI XML parse error (line %d): %s [token=%s]",
           dLine, pszError ? pszError : L"(null)", pszToken ? pszToken : L"(null)");
}

std::wstring XmlEscape(const std::wstring& s) {
    std::wstring out;
    out.reserve(s.size() + 16);
    for (wchar_t c : s) {
        switch (c) {
            case L'&':  out += L"&amp;"; break;
            case L'<':  out += L"&lt;"; break;
            case L'>':  out += L"&gt;"; break;
            case L'"':  out += L"&quot;"; break;
            case L'\'': out += L"&apos;"; break;
            default:    out.push_back(c); break;
        }
    }
    return out;
}

std::wstring ArgbStr(COLORREF c, BYTE alpha = 255) {
    wchar_t buf[48];
    swprintf_s(buf, L"argb(%u,%u,%u,%u)",
               static_cast<unsigned>(alpha),
               static_cast<unsigned>(GetRValue(c)),
               static_cast<unsigned>(GetGValue(c)),
               static_cast<unsigned>(GetBValue(c)));
    return buf;
}

constexpr UINT kMsgDuiShowSettings = WM_APP + 0x20;
constexpr UINT kMsgDuiShowDevices  = WM_APP + 0x21;
constexpr UINT kMsgDuiCloseAll     = WM_APP + 0x22;
constexpr UINT kMsgDuiClosePopup   = WM_APP + 0x23;
constexpr UINT kMsgDuiQuit         = WM_APP + 0x24;

struct DuiSession {
    HWND dispatchHwnd = nullptr;
    HANDLE uiThread = nullptr;
    HANDLE readyEvent = nullptr;
    bool readyOk = false;
    bool quitting = false;
    ULONGLONG paneShownTick = 0;

    // Main pane (Settings or Devices)
    FlyoutKind activeKind = FlyoutKind::None;
    DevicesSubView devicesSubView = DevicesSubView::Root;
    void* paneHost = nullptr;
    HWND paneHwnd = nullptr;
    WNDPROC origPaneProc = nullptr;
    void* paneHwndElem = nullptr;
    void* paneRoot = nullptr;
    void* paneParser = nullptr;
    HMONITOR monitorHandle = nullptr;
    RECT monitorRect{};
    UINT dpi = 96;
    AppContextInfo appCtx;
    CharmPalette palette;
    std::vector<std::pair<ATOM, DuiActionEntry>> paneActions;

    // Floating light popup (vol_brt_flyout or TouchMenu)
    PopupKind popupKind = PopupKind::None;
    void* popupHost = nullptr;
    HWND popupHwnd = nullptr;
    WNDPROC origPopupProc = nullptr;
    void* popupHwndElem = nullptr;
    void* popupRoot = nullptr;
    void* popupParser = nullptr;
    void* popupSliderElem = nullptr;
    bool suppressSliderEvent = false;
    std::vector<std::pair<ATOM, DuiActionEntry>> popupActions;

    // Cached state for Settings six-pack
    int volumePercent = 50;
    bool volumeMuted = false;
    BrightnessState brightness;
    NetworkStatusInfo network;
    int notifyHideHours = 0;
    bool notificationsOff = false;
    std::vector<KeyboardLayoutItem> layouts;
};

DuiSession g_duiSession;

HINSTANCE GetSelfModInstance() {
    HMODULE hMod = nullptr;
    GetModuleHandleExW(
        GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(&GetSelfModInstance),
        &hMod);
    return hMod ? hMod : GetModuleHandleW(nullptr);
}

void CloseDuiPopup();
void CloseDuiPane();
void ShowDuiPane(FlyoutKind kind, DevicesSubView subView);
void ShowDuiPopup(PopupKind kind);
void ExecuteDuiAction(const DuiActionEntry& act);

LRESULT CALLBACK DuiPaneSubclassProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_ACTIVATE) {
        if (LOWORD(wParam) == WA_INACTIVE) {
            const ULONGLONG elapsed = GetTickCount64() - g_duiSession.paneShownTick;
            HWND next = reinterpret_cast<HWND>(lParam);
            if (elapsed >= 350 &&
                (!next || (next != g_duiSession.popupHwnd && next != g_duiSession.paneHwnd))) {
                if (g_duiSession.dispatchHwnd) {
                    PostMessageW(g_duiSession.dispatchHwnd, kMsgDuiCloseAll, 0, 0);
                }
            }
        }
    } else if (msg == WM_KEYDOWN && wParam == VK_ESCAPE) {
        if (g_duiSession.popupHwnd) {
            PostMessageW(g_duiSession.dispatchHwnd, kMsgDuiClosePopup, 0, 0);
        } else {
            PostMessageW(g_duiSession.dispatchHwnd, kMsgDuiCloseAll, 0, 0);
        }
        return 0;
    }
    return CallWindowProcW(g_duiSession.origPaneProc, hwnd, msg, wParam, lParam);
}

LRESULT CALLBACK DuiPopupSubclassProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_ACTIVATE) {
        if (LOWORD(wParam) == WA_INACTIVE) {
            HWND next = reinterpret_cast<HWND>(lParam);
            if (next == g_duiSession.paneHwnd) {
                PostMessageW(g_duiSession.dispatchHwnd, kMsgDuiClosePopup, 0, 0);
            } else if (next != g_duiSession.popupHwnd) {
                PostMessageW(g_duiSession.dispatchHwnd, kMsgDuiCloseAll, 0, 0);
            }
        }
    } else if (msg == WM_KEYDOWN && wParam == VK_ESCAPE) {
        PostMessageW(g_duiSession.dispatchHwnd, kMsgDuiClosePopup, 0, 0);
        return 0;
    }
    return CallWindowProcW(g_duiSession.origPopupProc, hwnd, msg, wParam, lParam);
}

class CharmDuiListener final : public IDuiElementListener {
public:
    bool isPopup = false;

    void OnListenerAttach(void*) override {}
    void OnListenerDetach(void*) override {}
    bool OnListenedPropertyChanging(void*, const void*, int, void*, void*) override {
        return true;
    }
    void OnListenedPropertyChanged(void*, const void*, int, void*, void*) override {}
    void OnListenedInput(void*, void*) override {}

    void OnListenedEvent(void*, DuiEvent* pEvent) override {
        if (!pEvent || !pEvent->peTarget) return;

        // TouchSlider value change
        if (g_dui.uidTouchSliderUpdated.ptr &&
            pEvent->uidType.ptr == g_dui.uidTouchSliderUpdated.ptr) {
            if (!g_duiSession.suppressSliderEvent && g_duiSession.popupSliderElem &&
                g_dui.SliderGetValue) {
                int val = g_dui.SliderGetValue(g_duiSession.popupSliderElem);
                if (val < 0) val = 0;
                if (val > 100) val = 100;
                if (g_duiSession.popupKind == PopupKind::Volume) {
                    SetMasterAudioVolume(val); SetMasterAudioMute(false);
                    g_duiSession.volumePercent = val;
                    g_duiSession.volumeMuted = false;
                    // Update tile label live
                    if (g_duiSession.paneRoot) {
                        ATOM aLbl = g_dui.StrToID(L"idVolLabel");
                        void* el = g_dui.ElemFindDescendent(g_duiSession.paneRoot, aLbl);
                        if (el) {
                            wchar_t buf[16];
                            swprintf_s(buf, L"%d", val);
                            g_dui.ElemSetContentString(el, buf);
                        }
                    }
                } else if (g_duiSession.popupKind == PopupKind::Screen) {
                    if (ApplyMonitorBrightness(g_duiSession.monitorHandle, g_duiSession.brightness, val)) {
                        g_duiSession.brightness.percent = val;
                    }
                }
            }
            pEvent->fHandled = true;
            return;
        }

        // TouchButton / Button click
        bool isClick =
            (g_dui.uidTouchButtonClick.ptr && pEvent->uidType.ptr == g_dui.uidTouchButtonClick.ptr) ||
            (g_dui.uidButtonClick.ptr && pEvent->uidType.ptr == g_dui.uidButtonClick.ptr);
        if (!isClick) return;

        const auto& actions = isPopup ? g_duiSession.popupActions : g_duiSession.paneActions;
        void* cur = pEvent->peTarget;
        for (int depth = 0; cur && depth < 6; ++depth) {
            ATOM id = g_dui.ElemGetID(cur);
            if (id != 0) {
                for (const auto& kv : actions) {
                    if (kv.first == id) {
                        pEvent->fHandled = true;
                        ExecuteDuiAction(kv.second);
                        return;
                    }
                }
            }
            cur = g_dui.ElemGetParent ? g_dui.ElemGetParent(cur) : nullptr;
        }
    }
};

CharmDuiListener g_paneListener;
CharmDuiListener g_popupListener;

void CloseDuiPopup() {
    if (g_duiSession.popupRoot && g_dui.ElemRemoveListener) {
        g_dui.ElemRemoveListener(g_duiSession.popupRoot, &g_popupListener);
    }
    if (g_duiSession.popupHwnd && g_duiSession.origPopupProc) {
        SetWindowLongPtrW(g_duiSession.popupHwnd, GWLP_WNDPROC,
                          reinterpret_cast<LONG_PTR>(g_duiSession.origPopupProc));
        g_duiSession.origPopupProc = nullptr;
    }
    if (g_duiSession.popupHost) {
        if (g_dui.HostSyncDestroy) {
            g_dui.HostSyncDestroy(g_duiSession.popupHost);
        } else if (g_duiSession.popupHwnd) {
            DestroyWindow(g_duiSession.popupHwnd);
        }
        g_dui.HostDestroy(g_duiSession.popupHost);
        g_duiSession.popupHost = nullptr;
    }
    if (g_duiSession.popupParser) {
        g_dui.ParserDestroy(g_duiSession.popupParser);
        g_duiSession.popupParser = nullptr;
    }
    g_duiSession.popupHwnd = nullptr;
    g_duiSession.popupHwndElem = nullptr;
    g_duiSession.popupRoot = nullptr;
    g_duiSession.popupSliderElem = nullptr;
    g_duiSession.popupKind = PopupKind::None;
    g_duiSession.popupActions.clear();
}

void CloseDuiPane() {
    CloseDuiPopup();
    if (g_duiSession.paneRoot && g_dui.ElemRemoveListener) {
        g_dui.ElemRemoveListener(g_duiSession.paneRoot, &g_paneListener);
    }
    if (g_duiSession.paneHwnd && g_duiSession.origPaneProc) {
        SetWindowLongPtrW(g_duiSession.paneHwnd, GWLP_WNDPROC,
                          reinterpret_cast<LONG_PTR>(g_duiSession.origPaneProc));
        g_duiSession.origPaneProc = nullptr;
    }
    if (g_duiSession.paneHost) {
        if (g_dui.HostSyncDestroy) {
            g_dui.HostSyncDestroy(g_duiSession.paneHost);
        } else if (g_duiSession.paneHwnd) {
            DestroyWindow(g_duiSession.paneHwnd);
        }
        g_dui.HostDestroy(g_duiSession.paneHost);
        g_duiSession.paneHost = nullptr;
    }
    if (g_duiSession.paneParser) {
        g_dui.ParserDestroy(g_duiSession.paneParser);
        g_duiSession.paneParser = nullptr;
    }
    g_duiSession.paneHwnd = nullptr;
    g_duiSession.paneHwndElem = nullptr;
    g_duiSession.paneRoot = nullptr;
    g_duiSession.activeKind = FlyoutKind::None;
    g_duiSession.paneActions.clear();
}

std::wstring BuildSettingsXml(std::vector<std::pair<ATOM, DuiActionEntry>>& actions) {
    actions.clear();
    auto reg = [&](const wchar_t* idName, ActionKind kind, const std::wstring& pStr = L"", int pInt = 0, HKL hkl = nullptr) {
        ATOM a = g_dui.StrToID(idName);
        DuiActionEntry e;
        e.kind = kind;
        e.paramStr = pStr;
        e.paramInt = pInt;
        e.hkl = hkl;
        actions.push_back({a, e});
    };

    const CharmPalette& pal = g_duiSession.palette;
    const std::wstring bg = ArgbStr(pal.bg, 255);
    const std::wstring hov = ArgbStr(pal.hover, 255);
    const std::wstring prs = ArgbStr(pal.press, 255);
    const std::wstring div = L"argb(56,255,255,255)";
    const std::wstring sec = L"argb(178,255,255,255)";

    // Volume glyph & label
    const wchar_t* volGlyph = L"\xE15D";
    std::wstring volText;
    if (g_duiSession.volumeMuted || g_duiSession.volumePercent == 0) {
        volGlyph = L"\xE198";
        volText = g_duiSession.volumeMuted ? L"Mute" : L"0";
    } else {
        wchar_t b[16];
        swprintf_s(b, L"%d", g_duiSession.volumePercent);
        volText = b;
    }

    // Network glyph & label
    const wchar_t* netGlyph = g_duiSession.network.connected
        ? (g_duiSession.network.isWifi ? L"\xE1E5" : L"\xE12B")
        : L"\xE1BA";
    std::wstring netText = g_duiSession.network.label.empty() ? L"Network" : g_duiSession.network.label;

    // Notifications label
    std::wstring notifText = L"Notifications";
    if (g_duiSession.notificationsOff) notifText = L"Off";
    else if (g_duiSession.notifyHideHours > 0) {
        wchar_t b[32];
        swprintf_s(b, L"Off (%dh)", g_duiSession.notifyHideHours);
        notifText = b;
    }

    // Keyboard LangName & Layout (UIFILE 5705)
    std::wstring langCode = L"ENG";
    std::wstring layoutShort = L"US";
    for (const auto& k : g_duiSession.layouts) {
        if (k.active) {
            if (!k.shortCode.empty()) langCode = k.shortCode;
            if (!k.layoutShort.empty()) layoutShort = k.layoutShort;
            break;
        }
    }

    std::wstring xml;
    xml.reserve(8192);
    xml += L"<duixml><stylesheets><style resid=\"settings_style\">";
    xml += L"<Element background=\"argb(0,0,0,0)\" foreground=\"argb(255,255,255,255)\" font=\"11pt;Semilight;None;Segoe UI\"/>";
    xml += L"<TouchButton background=\"argb(0,0,0,0)\" foreground=\"argb(255,255,255,255)\" font=\"11pt;Semilight;None;Segoe UI\" handleenter=\"true\" accessible=\"true\" accrole=\"pushbutton\"/>";
    xml += L"<if mousefocused=\"true\" pressed=\"false\"><TouchButton background=\"" + hov + L"\"/></if>";
    xml += L"<if pressed=\"true\"><TouchButton background=\"" + prs + L"\"/></if>";
    xml += L"<if class=\"clSettingsButton\"><TouchButton contentalign=\"middleleft|endellipsis\" padding=\"rect(40rp,11rp,40rp,11rp)\" height=\"44rp\"/></if>";
    xml += L"<if class=\"clSettingsWidget\"><TouchButton height=\"90rp\" padding=\"rect(4rp,15rp,4rp,6rp)\"/></if>";
    xml += L"<if class=\"clHeaderTitle\"><Element font=\"20pt;Light;None;Segoe UI\" foreground=\"argb(255,255,255,255)\" contentalign=\"middleleft|endellipsis\"/></if>";
    xml += L"<if class=\"clAppSubtitle\"><Element font=\"11pt;Semilight;None;Segoe UI\" foreground=\"" + sec + L"\" contentalign=\"middleleft|endellipsis\"/></if>";
    xml += L"<if class=\"clWidgetGlyph\"><Element font=\"20pt;Normal;None;Segoe UI Symbol\" foreground=\"argb(255,255,255,255)\" contentalign=\"middlecenter\" height=\"32rp\"/></if>";
    xml += L"<if class=\"clWidgetLang\"><Element font=\"12pt;Bold;None;Segoe UI\" foreground=\"argb(255,255,255,255)\" contentalign=\"middlecenter\" height=\"32rp\"/></if>";
    xml += L"<if class=\"clWidgetText\"><Element font=\"9pt;Normal;None;Segoe UI\" foreground=\"argb(255,255,255,255)\" contentalign=\"topcenter|endellipsis\"/></if>";
    xml += L"</style></stylesheets>";

    xml += L"<Element resid=\"main\" id=\"atom(eSettingsPane)\" sheet=\"settings_style\" layout=\"borderlayout()\" background=\"" + bg + L"\">";

    // Top section: Header + app subtitle + context links
    xml += L"<Element layoutpos=\"top\" layout=\"verticalflowlayout(0,0,0,0)\">";
    xml += L"<Element padding=\"rect(40rp,34rp,40rp,4rp)\" layout=\"verticalflowlayout(0,0,0,0)\">";
    xml += L"<Element class=\"clHeaderTitle\" content=\"Settings\" height=\"38rp\"/>";
    std::wstring appName = g_duiSession.appCtx.isDesktop ? L"Desktop" : g_duiSession.appCtx.displayName;
    xml += L"<Element class=\"clAppSubtitle\" content=\"" + XmlEscape(appName) + L"\" padding=\"rect(0rp,4rp,0rp,14rp)\"/>";
    xml += L"</Element>";

    if (g_duiSession.appCtx.isDesktop) {
        reg(L"btnControlPanel", ActionKind::OpenControlPanel);
        reg(L"btnPersonalize", ActionKind::OpenPersonalization);
        reg(L"btnPcInfo", ActionKind::OpenPcInfo);
        reg(L"btnHelp", ActionKind::OpenHelp);
        xml += L"<TouchButton id=\"atom(btnControlPanel)\" class=\"clSettingsButton\" content=\"Control Panel\"/>";
        xml += L"<TouchButton id=\"atom(btnPersonalize)\" class=\"clSettingsButton\" content=\"Personalization\"/>";
        xml += L"<TouchButton id=\"atom(btnPcInfo)\" class=\"clSettingsButton\" content=\"PC info\"/>";
        xml += L"<TouchButton id=\"atom(btnHelp)\" class=\"clSettingsButton\" content=\"Help\"/>";
    } else {
        reg(L"btnAppSettings", ActionKind::OpenAppSettings);
        reg(L"btnControlPanel", ActionKind::OpenControlPanel);
        reg(L"btnHelp", ActionKind::OpenHelp);
        xml += L"<TouchButton id=\"atom(btnAppSettings)\" class=\"clSettingsButton\" content=\"App settings\"/>";
        xml += L"<TouchButton id=\"atom(btnControlPanel)\" class=\"clSettingsButton\" content=\"Control Panel\"/>";
        xml += L"<TouchButton id=\"atom(btnHelp)\" class=\"clSettingsButton\" content=\"Help\"/>";
    }
    xml += L"</Element>";

    // Bottom eSystemPane (283rp)
    xml += L"<Element id=\"atom(eSystemPane)\" layoutpos=\"bottom\" height=\"283rp\" layout=\"borderlayout()\">";

    // 1rp translucent divider
    xml += L"<Element layoutpos=\"top\" height=\"1rp\" margin=\"rect(40rp,0rp,40rp,12rp)\" background=\"" + div + L"\"/>";

    // Change PC settings button at bottom
    reg(L"btnChangePcSettings", ActionKind::OpenPcSettings);
    xml += L"<TouchButton id=\"atom(btnChangePcSettings)\" layoutpos=\"bottom\" class=\"clSettingsButton\" height=\"52rp\" padding=\"rect(40rp,10rp,40rp,18rp)\" content=\"Change PC settings\"/>";

    // Six-pack 2x3 grid in client area
    xml += L"<Element layoutpos=\"client\" padding=\"rect(20rp,0rp,20rp,0rp)\" layout=\"gridlayout(2,3)\">";

    reg(L"tileNetwork", ActionKind::TileNetwork);
    xml += L"<TouchButton id=\"atom(tileNetwork)\" class=\"clSettingsWidget\" layout=\"borderlayout()\">";
    xml += L"<Element layoutpos=\"top\" class=\"clWidgetGlyph\" content=\"" + XmlEscape(netGlyph) + L"\"/>";
    xml += L"<Element layoutpos=\"client\" class=\"clWidgetText\" padding=\"rect(2rp,5rp,2rp,0rp)\" content=\"" + XmlEscape(netText) + L"\"/>";
    xml += L"</TouchButton>";

    reg(L"tileVolume", ActionKind::TileVolume);
    xml += L"<TouchButton id=\"atom(tileVolume)\" class=\"clSettingsWidget\" layout=\"borderlayout()\">";
    xml += L"<Element layoutpos=\"top\" class=\"clWidgetGlyph\" content=\"" + XmlEscape(volGlyph) + L"\"/>";
    xml += L"<Element id=\"atom(idVolLabel)\" layoutpos=\"client\" class=\"clWidgetText\" padding=\"rect(2rp,5rp,2rp,0rp)\" content=\"" + XmlEscape(volText) + L"\"/>";
    xml += L"</TouchButton>";

    reg(L"tileScreen", ActionKind::TileScreen);
    xml += L"<TouchButton id=\"atom(tileScreen)\" class=\"clSettingsWidget\" layout=\"borderlayout()\">";
    xml += L"<Element layoutpos=\"top\" class=\"clWidgetGlyph\" content=\"&#xE1A1;\"/>";
    xml += L"<Element layoutpos=\"client\" class=\"clWidgetText\" padding=\"rect(2rp,5rp,2rp,0rp)\" content=\"Screen\"/>";
    xml += L"</TouchButton>";

    reg(L"tileNotifications", ActionKind::TileNotifications);
    xml += L"<TouchButton id=\"atom(tileNotifications)\" class=\"clSettingsWidget\" layout=\"borderlayout()\">";
    xml += L"<Element layoutpos=\"top\" class=\"clWidgetGlyph\" content=\"&#xE134;\"/>";
    xml += L"<Element layoutpos=\"client\" class=\"clWidgetText\" padding=\"rect(2rp,5rp,2rp,0rp)\" content=\"" + XmlEscape(notifText) + L"\"/>";
    xml += L"</TouchButton>";

    reg(L"tilePower", ActionKind::TilePower);
    xml += L"<TouchButton id=\"atom(tilePower)\" class=\"clSettingsWidget\" layout=\"borderlayout()\">";
    xml += L"<Element layoutpos=\"top\" class=\"clWidgetGlyph\" content=\"&#xE115;\"/>";
    xml += L"<Element layoutpos=\"client\" class=\"clWidgetText\" padding=\"rect(2rp,5rp,2rp,0rp)\" content=\"Power\"/>";
    xml += L"</TouchButton>";

    reg(L"tileKeyboard", ActionKind::TileKeyboard);
    xml += L"<TouchButton id=\"atom(tileKeyboard)\" class=\"clSettingsWidget\" layout=\"borderlayout()\">";
    xml += L"<Element layoutpos=\"top\" class=\"clWidgetLang\" content=\"" + XmlEscape(langCode) + L"\"/>";
    xml += L"<Element layoutpos=\"client\" class=\"clWidgetText\" padding=\"rect(2rp,5rp,2rp,0rp)\" content=\"" + XmlEscape(layoutShort) + L"\"/>";
    xml += L"</TouchButton>";

    xml += L"</Element></Element></Element></duixml>";
    return xml;
}

std::wstring BuildDevicesXml(DevicesSubView subView, std::vector<std::pair<ATOM, DuiActionEntry>>& actions) {
    actions.clear();
    auto reg = [&](const wchar_t* idName, ActionKind kind, const std::wstring& pStr = L"") {
        ATOM a = g_dui.StrToID(idName);
        DuiActionEntry e;
        e.kind = kind;
        e.paramStr = pStr;
        actions.push_back({a, e});
    };

    const CharmPalette& pal = g_duiSession.palette;
    const std::wstring bg = ArgbStr(pal.bg, 255);
    const std::wstring hov = ArgbStr(pal.hover, 255);
    const std::wstring prs = ArgbStr(pal.press, 255);
    const std::wstring sec = L"argb(178,255,255,255)";
    const std::wstring div = L"argb(56,255,255,255)";

    std::wstring xml;
    xml.reserve(6144);
    xml += L"<duixml><stylesheets><style resid=\"devices_style\">";
    xml += L"<Element background=\"argb(0,0,0,0)\" foreground=\"argb(255,255,255,255)\" font=\"11pt;Semilight;None;Segoe UI\"/>";
    xml += L"<TouchButton background=\"argb(0,0,0,0)\" foreground=\"argb(255,255,255,255)\" font=\"11pt;Semilight;None;Segoe UI\" handleenter=\"true\" accessible=\"true\" accrole=\"pushbutton\"/>";
    xml += L"<if mousefocused=\"true\" pressed=\"false\"><TouchButton background=\"" + hov + L"\"/></if>";
    xml += L"<if pressed=\"true\"><TouchButton background=\"" + prs + L"\"/></if>";
    xml += L"<if class=\"clDevRow\"><TouchButton padding=\"rect(40rp,12rp,40rp,12rp)\" height=\"64rp\"/></if>";
    xml += L"<if class=\"clDevLink\"><TouchButton contentalign=\"middleleft|endellipsis\" padding=\"rect(40rp,10rp,40rp,10rp)\" height=\"44rp\"/></if>";
    xml += L"<if class=\"clHeaderTitle\"><Element font=\"20pt;Light;None;Segoe UI\" foreground=\"argb(255,255,255,255)\" contentalign=\"middleleft|endellipsis\"/></if>";
    xml += L"<if class=\"clDevGlyph\"><Element font=\"20pt;Normal;None;Segoe UI Symbol\" foreground=\"argb(255,255,255,255)\" contentalign=\"middlecenter\" width=\"40rp\"/></if>";
    xml += L"<if class=\"clDevTitle\"><Element font=\"11pt;Semilight;None;Segoe UI\" foreground=\"argb(255,255,255,255)\" contentalign=\"middleleft|endellipsis\"/></if>";
    xml += L"<if class=\"clDevSub\"><Element font=\"9pt;Normal;None;Segoe UI\" foreground=\"" + sec + L"\" contentalign=\"middleleft|endellipsis\"/></if>";
    xml += L"</style></stylesheets>";

    xml += L"<Element resid=\"main\" id=\"atom(eDevicesPane)\" sheet=\"devices_style\" layout=\"borderlayout()\" background=\"" + bg + L"\">";

    // Header
    xml += L"<Element layoutpos=\"top\" padding=\"rect(40rp,34rp,40rp,18rp)\" layout=\"borderlayout()\">";
    if (subView != DevicesSubView::Root) {
        reg(L"btnDevBack", ActionKind::DevicesBackToRoot);
        xml += L"<TouchButton id=\"atom(btnDevBack)\" layoutpos=\"left\" width=\"38rp\" height=\"38rp\" font=\"18pt;Normal;None;Segoe UI Symbol\" contentalign=\"middlecenter\" content=\"&#xE112;\" margin=\"rect(0rp,0rp,10rp,0rp)\"/>";
    }
    const wchar_t* title = L"Devices";
    if (subView == DevicesSubView::Play) title = L"Play";
    else if (subView == DevicesSubView::Print) title = L"Print";
    else if (subView == DevicesSubView::Project) title = L"Project";
    xml += L"<Element layoutpos=\"client\" class=\"clHeaderTitle\" content=\"" + std::wstring(title) + L"\" height=\"38rp\"/>";
    xml += L"</Element>";

    auto addRow = [&](const wchar_t* id, ActionKind act, const wchar_t* glyph, const std::wstring& label, const std::wstring& sub = L"", const std::wstring& pStr = L"") {
        reg(id, act, pStr);
        xml += L"<TouchButton id=\"atom(" + std::wstring(id) + L")\" class=\"clDevRow\" layout=\"borderlayout()\">";
        xml += L"<Element layoutpos=\"left\" class=\"clDevGlyph\" content=\"" + std::wstring(glyph) + L"\" margin=\"rect(0rp,0rp,14rp,0rp)\"/>";
        xml += L"<Element layoutpos=\"client\" layout=\"verticalflowlayout(0,2,0,2)\">";
        xml += L"<Element class=\"clDevTitle\" content=\"" + XmlEscape(label) + L"\"/>";
        if (!sub.empty()) {
            xml += L"<Element class=\"clDevSub\" content=\"" + XmlEscape(sub) + L"\"/>";
        }
        xml += L"</Element></TouchButton>";
    };

    xml += L"<Element layoutpos=\"client\" layout=\"verticalflowlayout(0,0,0,0)\">";
    if (subView == DevicesSubView::Root) {
        addRow(L"devPlay", ActionKind::DevicesShowPlay, L"&#xE102;", L"Play", L"Audio &amp; wireless playback");
        addRow(L"devPrint", ActionKind::DevicesShowPrint, L"&#xE15B;", L"Print", L"Printers &amp; queues");
        addRow(L"devProject", ActionKind::DevicesShowProject, L"&#xE191;", L"Project", L"Second screen");
    } else if (subView == DevicesSubView::Project) {
        addRow(L"projInternal", ActionKind::ProjectModeInternal, L"&#xE211;", L"PC screen only");
        addRow(L"projClone", ActionKind::ProjectModeClone, L"&#xE212;", L"Duplicate");
        addRow(L"projExtend", ActionKind::ProjectModeExtend, L"&#xE213;", L"Extend");
        addRow(L"projExternal", ActionKind::ProjectModeExternal, L"&#xE214;", L"Second screen only");
        xml += L"<Element height=\"1rp\" margin=\"rect(40rp,12rp,40rp,12rp)\" background=\"" + div + L"\"/>";
        reg(L"btnAddWireless", ActionKind::OpenAddWirelessDisplay);
        xml += L"<TouchButton id=\"atom(btnAddWireless)\" class=\"clDevLink\" content=\"Add a wireless display\"/>";
    } else if (subView == DevicesSubView::Print) {
        auto printers = EnumerateInstalledPrinters();
        int idx = 0;
        for (const auto& pr : printers) {
            if (idx >= 6) break;
            wchar_t idBuf[32];
            swprintf_s(idBuf, L"prn_%d", idx++);
            addRow(idBuf, ActionKind::OpenPrinterQueue, L"&#xE15B;", pr.name, pr.offline ? L"Offline" : (pr.isDefault ? L"Default printer" : L"Ready"), pr.name);
        }
        if (printers.empty()) {
            xml += L"<Element padding=\"rect(40rp,12rp,40rp,12rp)\" class=\"clDevSub\" content=\"No printers found\"/>";
        }
        xml += L"<Element height=\"1rp\" margin=\"rect(40rp,12rp,40rp,12rp)\" background=\"" + div + L"\"/>";
        reg(L"btnAddPrinter", ActionKind::OpenAddPrinter);
        xml += L"<TouchButton id=\"atom(btnAddPrinter)\" class=\"clDevLink\" content=\"Add a printer\"/>";
    } else if (subView == DevicesSubView::Play) {
        addRow(L"playSound", ActionKind::OpenSoundSettings, L"&#xE15D;", L"Sound output devices", L"Manage playback devices");
        addRow(L"playWireless", ActionKind::OpenConnectFlyout, L"&#xE191;", L"Wireless display &amp; audio", L"Connect to a wireless device");
    }
    xml += L"</Element>";

    if (subView == DevicesSubView::Root) {
        xml += L"<Element layoutpos=\"bottom\" layout=\"verticalflowlayout(0,0,0,0)\" padding=\"rect(0rp,0rp,0rp,16rp)\">";
        xml += L"<Element height=\"1rp\" margin=\"rect(40rp,0rp,40rp,10rp)\" background=\"" + div + L"\"/>";
        reg(L"btnAddDevice", ActionKind::OpenAddDevice);
        xml += L"<TouchButton id=\"atom(btnAddDevice)\" class=\"clDevLink\" content=\"Add a device\"/>";
        xml += L"</Element>";
    }

    xml += L"</Element></duixml>";
    return xml;
}

std::wstring BuildPopupXml(PopupKind kind, bool useImmersiveSheet,
                           std::vector<std::pair<ATOM, DuiActionEntry>>& actions,
                           int& outDipWidth, int& outDipHeight) {
    actions.clear();
    auto reg = [&](const wchar_t* idName, ActionKind act, const std::wstring& pStr = L"", int pInt = 0, HKL hkl = nullptr) {
        ATOM a = g_dui.StrToID(idName);
        DuiActionEntry e;
        e.kind = act;
        e.paramStr = pStr;
        e.paramInt = pInt;
        e.hkl = hkl;
        actions.push_back({a, e});
    };

    std::wstring xml;
    xml.reserve(4096);

    if (kind == PopupKind::Volume || kind == PopupKind::Screen) {
        // Exact UIFILE 5704 vol_brt_flyout: 66rp wide, 46x34rp top button, 1rp divider, 175rp vertical TouchSlider
        outDipWidth = 66;
        outDipHeight = 252;
        xml += L"<duixml><stylesheets><style resid=\"flyout_light\">";
        xml += L"<Element background=\"argb(0,0,0,0)\" foreground=\"argb(255,0,0,0)\" font=\"11pt;Normal;None;Segoe UI\"/>";
        xml += L"<TouchButton background=\"argb(0,0,0,0)\" foreground=\"argb(255,0,0,0)\" font=\"20pt;Normal;None;Segoe UI Symbol\" contentalign=\"middlecenter\" accessible=\"true\" accrole=\"pushbutton\"/>";
        xml += L"<if mousefocused=\"true\" pressed=\"false\"><TouchButton background=\"argb(255,229,229,229)\"/></if>";
        xml += L"<if pressed=\"true\"><TouchButton background=\"argb(255,204,204,204)\"/></if>";
        xml += L"</style></stylesheets>";

        xml += L"<Element resid=\"main\" sheet=\"flyout_light\" layout=\"borderlayout()\" background=\"argb(255,255,255,255)\" borderthickness=\"rect(1rp,1rp,1rp,1rp)\" bordercolor=\"argb(255,204,204,204)\" padding=\"rect(10rp,10rp,10rp,10rp)\">";

        if (kind == PopupKind::Volume) {
            reg(L"idFlyoutButton", ActionKind::PopupMuteToggle);
            const wchar_t* g = g_duiSession.volumeMuted ? L"&#xE198;" : L"&#xE15D;";
            xml += L"<TouchButton id=\"atom(idFlyoutButton)\" layoutpos=\"top\" width=\"46rp\" height=\"34rp\" content=\"" + std::wstring(g) + L"\"/>";
        } else {
            reg(L"idFlyoutButton", ActionKind::PopupRotationToggle);
            xml += L"<TouchButton id=\"atom(idFlyoutButton)\" layoutpos=\"top\" width=\"46rp\" height=\"34rp\" content=\"&#xE1A1;\"/>";
        }

        xml += L"<Element layoutpos=\"top\" height=\"1rp\" margin=\"rect(6rp,8rp,6rp,8rp)\" background=\"argb(255,204,204,204)\"/>";
        xml += L"<TouchSlider id=\"atom(idFlyoutSlider)\" layoutpos=\"client\" isvertical=\"true\" minvalue=\"0\" maxvalue=\"100\" height=\"175rp\"";
        if (useImmersiveSheet) {
            xml += L" sheet=\"ressheet(ImmersiveStyles, library(dui70.dll), Light)\"";
        }
        xml += L"/>";
        xml += L"</Element></duixml>";
        return xml;
    }

    // Light TouchMenu (Notifications, Power, Keyboard)
    outDipWidth = 220;
    int itemCount = 0;

    xml += L"<duixml><stylesheets><style resid=\"menu_light\">";
    xml += L"<Element background=\"argb(0,0,0,0)\" foreground=\"argb(255,0,0,0)\" font=\"11pt;Normal;None;Segoe UI\"/>";
    xml += L"<TouchButton background=\"argb(0,0,0,0)\" foreground=\"argb(255,0,0,0)\" font=\"11pt;Normal;None;Segoe UI\" contentalign=\"middleleft|endellipsis\" padding=\"rect(18rp,9rp,18rp,9rp)\" height=\"40rp\" accessible=\"true\" accrole=\"menuitem\"/>";
    xml += L"<if mousefocused=\"true\" pressed=\"false\"><TouchButton background=\"argb(255,229,229,229)\"/></if>";
    xml += L"<if pressed=\"true\"><TouchButton background=\"argb(255,204,204,204)\"/></if>";
    xml += L"</style></stylesheets>";

    xml += L"<Element resid=\"main\" sheet=\"menu_light\" layout=\"verticalflowlayout(0,0,0,0)\" background=\"argb(255,255,255,255)\" borderthickness=\"rect(1rp,1rp,1rp,1rp)\" bordercolor=\"argb(255,204,204,204)\" padding=\"rect(0rp,6rp,0rp,6rp)\">";

    auto addItem = [&](const wchar_t* id, ActionKind act, const std::wstring& label, int pInt = 0, HKL hkl = nullptr) {
        reg(id, act, L"", pInt, hkl);
        xml += L"<TouchButton id=\"atom(" + std::wstring(id) + L")\" content=\"" + XmlEscape(label) + L"\"/>";
        ++itemCount;
    };

    if (kind == PopupKind::Notifications) {
        addItem(L"mNotif1h", ActionKind::NotifyHide1h, L"Hide for 1 hour");
        addItem(L"mNotif3h", ActionKind::NotifyHide3h, L"Hide for 3 hours");
        addItem(L"mNotif8h", ActionKind::NotifyHide8h, L"Hide for 8 hours");
        addItem(L"mNotifOn", ActionKind::NotifyOn, L"Turn on notifications");
        addItem(L"mNotifOff", ActionKind::NotifyOff, L"Turn off notifications");
    } else if (kind == PopupKind::Power) {
        outDipWidth = 170;
        addItem(L"mPwrSleep", ActionKind::PowerSleep, L"Sleep");
        addItem(L"mPwrShut", ActionKind::PowerShutdown, L"Shut down");
        addItem(L"mPwrRestart", ActionKind::PowerRestart, L"Restart");
    } else if (kind == PopupKind::Keyboard) {
        outDipWidth = 240;
        int idx = 0;
        for (const auto& k : g_duiSession.layouts) {
            wchar_t idBuf[32];
            swprintf_s(idBuf, L"mKbd_%d", idx++);
            std::wstring label = k.shortCode + L"  " + k.layoutShort;
            if (k.active) label = L"\x2713 " + label;
            addItem(idBuf, ActionKind::SwitchKeyboardLayout, label, 0, k.hkl);
        }
    }

    xml += L"</Element></duixml>";
    outDipHeight = 14 + itemCount * 40;
    return xml;
}

void ShowDuiPopup(PopupKind kind) {
    if (g_duiSession.popupKind == kind && g_duiSession.popupHwnd) {
        CloseDuiPopup();
        return;
    }
    CloseDuiPopup();
    if (!g_duiSession.paneHwnd) return;

    if (kind == PopupKind::Volume) {
        GetMasterAudioState(g_duiSession.volumePercent, g_duiSession.volumeMuted);
    } else if (kind == PopupKind::Screen) {
        g_duiSession.brightness = QueryMonitorBrightnessState(g_duiSession.monitorHandle);
    } else if (kind == PopupKind::Keyboard) {
        g_duiSession.layouts = EnumerateKeyboardLayouts(g_duiSession.appCtx.targetHwnd);
    }

    int dipW = 66, dipH = 252;
    std::wstring xml = BuildPopupXml(kind, true, g_duiSession.popupActions, dipW, dipH);

    const UINT dpi = g_duiSession.dpi ? g_duiSession.dpi : 96;
    const int pxW = MulDiv(dipW, static_cast<int>(dpi), 96);
    const int pxH = MulDiv(dipH, static_cast<int>(dpi), 96);

    RECT paneRc{};
    GetWindowRect(g_duiSession.paneHwnd, &paneRc);

    // Anchor above the clicked six-pack column
    int col = 1;
    if (kind == PopupKind::Volume || kind == PopupKind::Power) col = 1;
    else if (kind == PopupKind::Screen || kind == PopupKind::Keyboard) col = 2;
    else if (kind == PopupKind::Notifications) col = 0;

    int tileAreaLeft = paneRc.left + MulDiv(20, static_cast<int>(dpi), 96);
    int tileAreaW = (paneRc.right - paneRc.left) - MulDiv(40, static_cast<int>(dpi), 96);
    int colCenterX = tileAreaLeft + (tileAreaW * (col * 2 + 1)) / 6;

    int x = colCenterX - pxW / 2;
    if (x + pxW > paneRc.right - 8) x = paneRc.right - pxW - 8;
    if (x < g_duiSession.monitorRect.left + 8) x = g_duiSession.monitorRect.left + 8;

    int sysTopY = paneRc.bottom - MulDiv(283, static_cast<int>(dpi), 96);
    int y = sysTopY - pxH - MulDiv(8, static_cast<int>(dpi), 96);
    if (y < g_duiSession.monitorRect.top + 8) y = g_duiSession.monitorRect.top + 8;

    void* host = nullptr;
    HRESULT hr = g_dui.HostCreate(
        L"CharmPopup", g_duiSession.paneHwnd, nullptr,
        x, y, pxW, pxH,
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        WS_POPUP | WS_CLIPCHILDREN,
        0, &host);
    if (FAILED(hr) || !host) {
        LogHResult(L"NativeHWNDHost::Create(Popup)", hr);
        return;
    }

    HWND hwnd = g_dui.HostGetHWND(host);
    void* hwndElem = nullptr;
    unsigned long hostDefer = 0;
    hr = g_dui.HwndElemCreate(hwnd, true, 0, nullptr, &hostDefer, &hwndElem);
    if (FAILED(hr) || !hwndElem) {
        LogHResult(L"HWNDElement::Create(Popup)", hr);
        g_dui.HostDestroy(host);
        return;
    }

    void* parser = nullptr;
    hr = g_dui.ParserCreate(&parser, nullptr, nullptr, DuiParseErrorCb, nullptr);
    if (FAILED(hr) || !parser) {
        LogHResult(L"DUIXmlParser::Create(Popup)", hr);
        g_dui.ElemEndDefer(hwndElem, hostDefer);
        g_dui.HostDestroy(host);
        return;
    }
    if (g_dui.ParserSetRootWindow) g_dui.ParserSetRootWindow(parser, hwnd);

    HINSTANCE hSelf = GetSelfModInstance();
    hr = g_dui.ParserSetXML(parser, xml.c_str(), hSelf, hSelf);
    if (FAILED(hr) && (kind == PopupKind::Volume || kind == PopupKind::Screen)) {
        // Fallback without external ressheet(ImmersiveStyles)
        xml = BuildPopupXml(kind, false, g_duiSession.popupActions, dipW, dipH);
        hr = g_dui.ParserSetXML(parser, xml.c_str(), hSelf, hSelf);
    }
    if (FAILED(hr)) {
        LogHResult(L"DUIXmlParser::SetXML(Popup)", hr);
        g_dui.ParserDestroy(parser);
        g_dui.ElemEndDefer(hwndElem, hostDefer);
        g_dui.HostDestroy(host);
        return;
    }

    void* root = nullptr;
    unsigned long elemDefer = 0;
    hr = g_dui.ParserCreateElement(parser, L"main", hwndElem, nullptr, &elemDefer, &root);
    if ((FAILED(hr) || !root) && (kind == PopupKind::Volume || kind == PopupKind::Screen)) {
        // Fallback without external ressheet(ImmersiveStyles) if sheet lookup fails at CreateElement
        xml = BuildPopupXml(kind, false, g_duiSession.popupActions, dipW, dipH);
        if (SUCCEEDED(g_dui.ParserSetXML(parser, xml.c_str(), hSelf, hSelf))) {
            root = nullptr;
            elemDefer = 0;
            hr = g_dui.ParserCreateElement(parser, L"main", hwndElem, nullptr, &elemDefer, &root);
        }
    }
    if (FAILED(hr) || !root) {
        LogHResult(L"DUIXmlParser::CreateElement(Popup)", hr);
        g_dui.ParserDestroy(parser);
        g_dui.ElemEndDefer(hwndElem, hostDefer);
        g_dui.HostDestroy(host);
        return;
    }

    g_dui.ElemEndDefer(root, elemDefer);
    g_dui.ElemEndDefer(hwndElem, hostDefer);
    g_dui.HostHost(host, hwndElem);

    g_popupListener.isPopup = true;
    g_dui.ElemAddListener(root, &g_popupListener);

    g_duiSession.popupKind = kind;
    g_duiSession.popupHost = host;
    g_duiSession.popupHwnd = hwnd;
    g_duiSession.popupHwndElem = hwndElem;
    g_duiSession.popupRoot = root;
    g_duiSession.popupParser = parser;
    g_duiSession.origPopupProc = reinterpret_cast<WNDPROC>(
        SetWindowLongPtrW(hwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(DuiPopupSubclassProc)));

    if (kind == PopupKind::Volume || kind == PopupKind::Screen) {
        ATOM aSlider = g_dui.StrToID(L"idFlyoutSlider");
        void* slider = g_dui.ElemFindDescendent(root, aSlider);
        g_duiSession.popupSliderElem = slider;
        if (slider && g_dui.SliderSetValue) {
            g_duiSession.suppressSliderEvent = true;
            if (g_dui.SliderSetContinuous) g_dui.SliderSetContinuous(slider, true);
            int curVal = (kind == PopupKind::Volume) ? g_duiSession.volumePercent : g_duiSession.brightness.percent;
            g_dui.SliderSetValue(slider, curVal, false);
            g_duiSession.suppressSliderEvent = false;
        }
    }

    g_dui.HostShowWindow(host, SW_SHOW);
    SetForegroundWindow(hwnd);
}

void ShowDuiPane(FlyoutKind kind, DevicesSubView subView) {
    if (g_duiSession.activeKind == kind && g_duiSession.paneHwnd &&
        (kind != FlyoutKind::Devices || g_duiSession.devicesSubView == subView)) {
        CloseDuiPane();
        return;
    }
    CloseDuiPane();

    const CharmSettings s = GetSettingsSnapshot();
    g_duiSession.palette = QueryCharmPalette(s.accentTheme);
    g_duiSession.appCtx = CaptureAppContext(GetForegroundWindow());

    POINT pt{};
    GetCursorPos(&pt);
    HMONITOR hMon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    GetMonitorInfoW(hMon, &mi);
    g_duiSession.monitorHandle = hMon;
    g_duiSession.monitorRect = mi.rcMonitor;
    g_duiSession.dpi = GetMonitorDpi(hMon);

    if (kind == FlyoutKind::Settings) {
        GetMasterAudioState(g_duiSession.volumePercent, g_duiSession.volumeMuted);
        g_duiSession.brightness = QueryMonitorBrightnessState(hMon);
        g_duiSession.network = QueryNetworkStatus();
        g_duiSession.layouts = EnumerateKeyboardLayouts(g_duiSession.appCtx.targetHwnd);
    }

    std::wstring xml = (kind == FlyoutKind::Settings)
        ? BuildSettingsXml(g_duiSession.paneActions)
        : BuildDevicesXml(subView, g_duiSession.paneActions);

    const int paneW = MulDiv(346, static_cast<int>(g_duiSession.dpi), 96);
    const int paneH = mi.rcMonitor.bottom - mi.rcMonitor.top;
    const int paneX = mi.rcMonitor.right - paneW;
    const int paneY = mi.rcMonitor.top;

    void* host = nullptr;
    HRESULT hr = g_dui.HostCreate(
        (kind == FlyoutKind::Settings) ? L"Settings" : L"Devices",
        nullptr, nullptr,
        paneX, paneY, paneW, paneH,
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        WS_POPUP | WS_CLIPCHILDREN,
        0, &host);
    if (FAILED(hr) || !host) {
        LogHResult(L"NativeHWNDHost::Create(Pane)", hr);
        return;
    }

    HWND hwnd = g_dui.HostGetHWND(host);
    void* hwndElem = nullptr;
    unsigned long hostDefer = 0;
    hr = g_dui.HwndElemCreate(hwnd, true, 0, nullptr, &hostDefer, &hwndElem);
    if (FAILED(hr) || !hwndElem) {
        LogHResult(L"HWNDElement::Create(Pane)", hr);
        g_dui.HostDestroy(host);
        return;
    }

    void* parser = nullptr;
    hr = g_dui.ParserCreate(&parser, nullptr, nullptr, DuiParseErrorCb, nullptr);
    if (FAILED(hr) || !parser) {
        LogHResult(L"DUIXmlParser::Create(Pane)", hr);
        g_dui.ElemEndDefer(hwndElem, hostDefer);
        g_dui.HostDestroy(host);
        return;
    }
    if (g_dui.ParserSetRootWindow) g_dui.ParserSetRootWindow(parser, hwnd);

    HINSTANCE hSelf = GetSelfModInstance();
    hr = g_dui.ParserSetXML(parser, xml.c_str(), hSelf, hSelf);
    if (FAILED(hr)) {
        LogHResult(L"DUIXmlParser::SetXML(Pane)", hr);
        g_dui.ParserDestroy(parser);
        g_dui.ElemEndDefer(hwndElem, hostDefer);
        g_dui.HostDestroy(host);
        return;
    }

    void* root = nullptr;
    unsigned long elemDefer = 0;
    hr = g_dui.ParserCreateElement(parser, L"main", hwndElem, nullptr, &elemDefer, &root);
    if (FAILED(hr) || !root) {
        LogHResult(L"DUIXmlParser::CreateElement(Pane)", hr);
        g_dui.ParserDestroy(parser);
        g_dui.ElemEndDefer(hwndElem, hostDefer);
        g_dui.HostDestroy(host);
        return;
    }

    if (elemDefer) g_dui.ElemEndDefer(root, elemDefer);
    if (hostDefer) g_dui.ElemEndDefer(hwndElem, hostDefer);
    if (g_dui.ElemSetVisible) g_dui.ElemSetVisible(hwndElem, true);
    g_dui.HostHost(host, hwndElem);

    g_paneListener.isPopup = false;
    g_dui.ElemAddListener(root, &g_paneListener);

    g_duiSession.activeKind = kind;
    g_duiSession.devicesSubView = subView;
    g_duiSession.paneHost = host;
    g_duiSession.paneHwnd = hwnd;
    g_duiSession.paneHwndElem = hwndElem;
    g_duiSession.paneRoot = root;
    g_duiSession.paneParser = parser;
    g_duiSession.paneShownTick = GetTickCount64();
    g_duiSession.origPaneProc = reinterpret_cast<WNDPROC>(
        SetWindowLongPtrW(hwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(DuiPaneSubclassProc)));

    g_dui.HostShowWindow(host, SW_SHOW);
    SetWindowPos(hwnd, HWND_TOPMOST, paneX, paneY, paneW, paneH, SWP_SHOWWINDOW);
    SetForegroundWindow(hwnd);

    RECT actualRc{};
    GetWindowRect(hwnd, &actualRc);
    ModLog(L"ShowDuiPane: shown kind=%d hwnd=%p vis=%d rc=(%ld,%ld,%ld,%ld)",
           static_cast<int>(kind), hwnd, IsWindowVisible(hwnd) ? 1 : 0,
           actualRc.left, actualRc.top, actualRc.right, actualRc.bottom);
}

void ExecuteDuiAction(const DuiActionEntry& act) {
    switch (act.kind) {
        case ActionKind::OpenControlPanel:
            CloseDuiPane(); LaunchShellTarget(L"control.exe"); break;
        case ActionKind::OpenPersonalization:
            CloseDuiPane(); LaunchShellTarget(L"ms-settings:personalization"); break;
        case ActionKind::OpenPcInfo:
            CloseDuiPane(); LaunchShellTarget(L"control.exe", L"/name Microsoft.System"); break;
        case ActionKind::OpenHelp:
            CloseDuiPane(); LaunchShellTarget(L"ms-contact-support:"); break;
        case ActionKind::OpenPcSettings:
            CloseDuiPane(); LaunchShellTarget(L"ms-settings:"); break;
        case ActionKind::OpenAppSettings:
            CloseDuiPane(); LaunchShellTarget(L"ms-settings:appsfeatures"); break;
        case ActionKind::CloseAppWindow:
            if (g_duiSession.appCtx.targetHwnd && IsWindow(g_duiSession.appCtx.targetHwnd)) {
                PostMessageW(g_duiSession.appCtx.targetHwnd, WM_CLOSE, 0, 0);
            }
            CloseDuiPane();
            break;
        case ActionKind::TileNetwork:
            CloseDuiPane(); LaunchShellTarget(L"ms-availablenetworks:"); break;
        case ActionKind::TileVolume:
            ShowDuiPopup(PopupKind::Volume); break;
        case ActionKind::TileScreen:
            ShowDuiPopup(PopupKind::Screen); break;
        case ActionKind::TileNotifications:
            ShowDuiPopup(PopupKind::Notifications); break;
        case ActionKind::TilePower:
            ShowDuiPopup(PopupKind::Power); break;
        case ActionKind::TileKeyboard:
            ShowDuiPopup(PopupKind::Keyboard); break;
        case ActionKind::PopupMuteToggle: {
            bool newMute = !g_duiSession.volumeMuted;
            SetMasterAudioMute(newMute);
            g_duiSession.volumeMuted = newMute;
            CloseDuiPopup();
            ShowDuiPane(FlyoutKind::Settings, DevicesSubView::Root);
            break;
        }
        case ActionKind::PopupRotationToggle:
            CloseDuiPane(); LaunchShellTarget(L"ms-settings:display"); break;
        case ActionKind::NotifyOn:
            g_duiSession.notificationsOff = false; g_duiSession.notifyHideHours = 0;
            CloseDuiPopup(); break;
        case ActionKind::NotifyOff:
            g_duiSession.notificationsOff = true; g_duiSession.notifyHideHours = 0;
            CloseDuiPopup(); break;
        case ActionKind::NotifyHide1h:
            g_duiSession.notificationsOff = false; g_duiSession.notifyHideHours = 1;
            CloseDuiPopup(); break;
        case ActionKind::NotifyHide3h:
            g_duiSession.notificationsOff = false; g_duiSession.notifyHideHours = 3;
            CloseDuiPopup(); break;
        case ActionKind::NotifyHide8h:
            g_duiSession.notificationsOff = false; g_duiSession.notifyHideHours = 8;
            CloseDuiPopup(); break;
        case ActionKind::PowerSleep:
            CloseDuiPane(); ExecutePowerAction(0); break;
        case ActionKind::PowerShutdown:
            CloseDuiPane(); ExecutePowerAction(2); break;
        case ActionKind::PowerRestart:
            CloseDuiPane(); ExecutePowerAction(3); break;
        case ActionKind::SwitchKeyboardLayout:
            if (act.hkl) {
                ActivateKeyboardLayout(act.hkl, KLF_SETFORPROCESS);
                if (g_duiSession.appCtx.targetHwnd && IsWindow(g_duiSession.appCtx.targetHwnd)) {
                    PostMessageW(g_duiSession.appCtx.targetHwnd, WM_INPUTLANGCHANGEREQUEST, 0,
                                 reinterpret_cast<LPARAM>(act.hkl));
                }
            }
            CloseDuiPopup();
            break;
        case ActionKind::DevicesShowPlay:
            ShowDuiPane(FlyoutKind::Devices, DevicesSubView::Play); break;
        case ActionKind::DevicesShowPrint:
            ShowDuiPane(FlyoutKind::Devices, DevicesSubView::Print); break;
        case ActionKind::DevicesShowProject:
            ShowDuiPane(FlyoutKind::Devices, DevicesSubView::Project); break;
        case ActionKind::DevicesBackToRoot:
            ShowDuiPane(FlyoutKind::Devices, DevicesSubView::Root); break;
        case ActionKind::ProjectModeInternal:
            CloseDuiPane(); LaunchShellTarget(L"DisplaySwitch.exe", L"/internal"); break;
        case ActionKind::ProjectModeClone:
            CloseDuiPane(); LaunchShellTarget(L"DisplaySwitch.exe", L"/clone"); break;
        case ActionKind::ProjectModeExtend:
            CloseDuiPane(); LaunchShellTarget(L"DisplaySwitch.exe", L"/extend"); break;
        case ActionKind::ProjectModeExternal:
            CloseDuiPane(); LaunchShellTarget(L"DisplaySwitch.exe", L"/external"); break;
        case ActionKind::OpenDisplaySwitch:
            CloseDuiPane(); LaunchShellTarget(L"DisplaySwitch.exe"); break;
        case ActionKind::OpenAddPrinter:
            CloseDuiPane(); LaunchShellTarget(L"ms-settings:printers"); break;
        case ActionKind::OpenAddWirelessDisplay:
        case ActionKind::OpenConnectFlyout:
            CloseDuiPane(); LaunchShellTarget(L"ms-settings-connectabledevices:devicediscovery"); break;
        case ActionKind::OpenAddDevice:
            CloseDuiPane(); LaunchShellTarget(L"ms-settings:connecteddevices"); break;
        case ActionKind::OpenSoundSettings:
            CloseDuiPane(); LaunchShellTarget(L"ms-settings:sound"); break;
        case ActionKind::OpenPrinterQueue:
            CloseDuiPane(); LaunchShellTarget(L"ms-settings:printers"); break;
        default:
            break;
    }
}

LRESULT CALLBACK DuiDispatchWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case kMsgDuiShowSettings:
            ShowDuiPane(FlyoutKind::Settings, DevicesSubView::Root);
            return 0;
        case kMsgDuiShowDevices:
            ShowDuiPane(FlyoutKind::Devices, DevicesSubView::Root);
            return 0;
        case kMsgDuiClosePopup:
            CloseDuiPopup();
            return 0;
        case kMsgDuiCloseAll:
            CloseDuiPane();
            return 0;
        case kMsgDuiQuit:
            g_duiSession.quitting = true;
            CloseDuiPane();
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

DWORD WINAPI DuiUiThreadProc(LPVOID) {
    HRESULT hrCo = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    HINSTANCE hSelf = GetSelfModInstance();

    bool duiProcInit = false;
    bool duiThreadInit = false;

    if (g_dui.Load()) {
        if (SUCCEEDED(g_dui.InitProcessPriv(14, hSelf, 1, 0, 0))) {
            duiProcInit = true;
            if (SUCCEEDED(g_dui.InitThread(2))) {
                duiThreadInit = true;
                if (g_dui.RegisterTouchButton) g_dui.RegisterTouchButton();
                if (g_dui.RegisterTouchSlider) g_dui.RegisterTouchSlider();
                if (g_dui.RegisterTouchScrollViewer) g_dui.RegisterTouchScrollViewer();
                g_dui.uidTouchButtonClick = CallDuiGetUid(g_dui.TouchButtonClick);
                g_dui.uidButtonClick = CallDuiGetUid(g_dui.ButtonClick);
                g_dui.uidTouchSliderUpdated = CallDuiGetUid(g_dui.TouchSliderUpdated);
                ModLog(L"DirectUI UIDs: tbClick=%p btnClick=%p sliderUpd=%p",
                       g_dui.uidTouchButtonClick.ptr, g_dui.uidButtonClick.ptr, g_dui.uidTouchSliderUpdated.ptr);
            }
        }
    }

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = DuiDispatchWndProc;
    wc.hInstance = hSelf;
    wc.lpszClassName = L"WindhawkCharmDuiDispatcher";
    RegisterClassExW(&wc);

    g_duiSession.dispatchHwnd = CreateWindowExW(
        0, wc.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, hSelf, nullptr);
    g_duiSession.readyOk = (duiThreadInit && g_duiSession.dispatchHwnd != nullptr);
    ModLog(L"DirectUI thread ready: ok=%d hwnd=%p", g_duiSession.readyOk ? 1 : 0, g_duiSession.dispatchHwnd);

    if (g_duiSession.readyEvent) SetEvent(g_duiSession.readyEvent);

    g_duiSession.quitting = false;
    if (g_duiSession.readyOk) {
        while (!g_duiSession.quitting) {
            MSG msg{};
            BOOL r = GetMessageW(&msg, nullptr, 0, 0);
            if (r < 0) break;
            if (r == 0) {
                if (g_duiSession.quitting) break;
                ModLog(L"DuiUiThreadProc: ignoring spurious WM_QUIT from DirectUI host destroy");
                continue;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    CloseDuiPane();
    if (g_duiSession.dispatchHwnd) {
        DestroyWindow(g_duiSession.dispatchHwnd);
        g_duiSession.dispatchHwnd = nullptr;
    }
    UnregisterClassW(wc.lpszClassName, hSelf);

    if (duiThreadInit) g_dui.UnInitThread();
    if (duiProcInit) g_dui.UnInitProcessPriv(hSelf);
    if (SUCCEEDED(hrCo)) CoUninitialize();
    return 0;
}

SRWLOCK g_duiInitLock = SRWLOCK_INIT;

bool StartDuiUiThread() {
    AcquireSRWLockExclusive(&g_duiInitLock);
    if (g_duiSession.uiThread) {
        if (WaitForSingleObject(g_duiSession.uiThread, 0) == WAIT_TIMEOUT) {
            bool ok = g_duiSession.readyOk && g_duiSession.dispatchHwnd != nullptr;
            ReleaseSRWLockExclusive(&g_duiInitLock);
            return ok;
        }
        CloseHandle(g_duiSession.uiThread);
        g_duiSession.uiThread = nullptr;
        g_duiSession.readyOk = false;
    }
    g_duiSession.readyEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    g_duiSession.uiThread = CreateThread(nullptr, 0, DuiUiThreadProc, nullptr, 0, nullptr);
    if (!g_duiSession.uiThread) {
        if (g_duiSession.readyEvent) {
            CloseHandle(g_duiSession.readyEvent);
            g_duiSession.readyEvent = nullptr;
        }
        ReleaseSRWLockExclusive(&g_duiInitLock);
        return false;
    }
    WaitForSingleObject(g_duiSession.readyEvent, 5000);
    CloseHandle(g_duiSession.readyEvent);
    g_duiSession.readyEvent = nullptr;
    bool ok = g_duiSession.readyOk;
    ReleaseSRWLockExclusive(&g_duiInitLock);
    return ok;
}

void StopDuiUiThread() {
    if (g_duiSession.dispatchHwnd) {
        PostMessageW(g_duiSession.dispatchHwnd, kMsgDuiQuit, 0, 0);
    }
    if (g_duiSession.uiThread) {
        WaitForSingleObject(g_duiSession.uiThread, 4000);
        CloseHandle(g_duiSession.uiThread);
        g_duiSession.uiThread = nullptr;
    }
}

// Restored COM implementations returned by hooked IServiceProvider::QueryService
class CRestoredSettingsPane final : public ISettingsPane {
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        if (IsEqualIID(riid, kIidIUnknown) || IsEqualIID(riid, kIidISettingsPane)) {
            *ppv = static_cast<ISettingsPane*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override {
        return static_cast<ULONG>(InterlockedIncrement(&m_ref));
    }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG r = static_cast<ULONG>(InterlockedDecrement(&m_ref));
        if (r == 0) delete this;
        return r;
    }
    HRESULT STDMETHODCALLTYPE Show(IUnknown*, void*, void*) override {
        if (!StartDuiUiThread() || !g_duiSession.dispatchHwnd) return E_FAIL;
        PostMessageW(g_duiSession.dispatchHwnd, kMsgDuiShowSettings, 0, 0);
        return S_OK;
    }
    // Safe extra vtable slots in case shell/ExplorerPatcher calls Hide/IsVisible
    virtual HRESULT STDMETHODCALLTYPE Hide() {
        if (g_duiSession.dispatchHwnd) PostMessageW(g_duiSession.dispatchHwnd, kMsgDuiCloseAll, 0, 0);
        return S_OK;
    }
    virtual HRESULT STDMETHODCALLTYPE Stub5() { return S_OK; }
    virtual HRESULT STDMETHODCALLTYPE Stub6() { return S_OK; }
    virtual HRESULT STDMETHODCALLTYPE Stub7() { return S_OK; }
private:
    LONG m_ref = 1;
};

class CRestoredDevicesFlyout final : public ICharmFlyout {
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        if (IsEqualIID(riid, kIidIUnknown) || IsEqualIID(riid, kIidICharmFlyout)) {
            *ppv = static_cast<ICharmFlyout*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override {
        return static_cast<ULONG>(InterlockedIncrement(&m_ref));
    }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG r = static_cast<ULONG>(InterlockedDecrement(&m_ref));
        if (r == 0) delete this;
        return r;
    }
    HRESULT STDMETHODCALLTYPE Show(IUnknown*, HWND) override {
        if (!StartDuiUiThread() || !g_duiSession.dispatchHwnd) return E_FAIL;
        PostMessageW(g_duiSession.dispatchHwnd, kMsgDuiShowDevices, 0, 0);
        return S_OK;
    }
    virtual HRESULT STDMETHODCALLTYPE Hide() {
        if (g_duiSession.dispatchHwnd) PostMessageW(g_duiSession.dispatchHwnd, kMsgDuiCloseAll, 0, 0);
        return S_OK;
    }
    virtual HRESULT STDMETHODCALLTYPE Stub5() { return S_OK; }
    virtual HRESULT STDMETHODCALLTYPE Stub6() { return S_OK; }
    virtual HRESULT STDMETHODCALLTYPE Stub7() { return S_OK; }
private:
    LONG m_ref = 1;
};

using FnQueryService = HRESULT(STDMETHODCALLTYPE*)(IServiceProvider_* pThis, REFGUID guidService, REFIID riid, void** ppv);
FnQueryService g_origQueryService = nullptr;
std::atomic<bool> g_queryServiceHooked{false};
HANDLE g_explorerHookThread = nullptr;

HRESULT STDMETHODCALLTYPE QueryService_Hook(
    IServiceProvider_* pThis, REFGUID guidService, REFIID riid, void** ppv) {
    if (g_hookDrain.IsUnloading()) {
        return g_origQueryService(pThis, guidService, riid, ppv);
    }
    wh_common::ActiveHookGuard guard(g_hookDrain);

    if (ppv) {
        const CharmSettings s = GetSettingsSnapshot();
        if (s.restoredSettingsFlyout &&
            IsEqualGUID(guidService, kSidSettingsPane) &&
            (IsEqualIID(riid, kIidISettingsPane) || IsEqualIID(riid, kIidIUnknown))) {
            ModLog(L"QueryService_Hook: intercepting SID_SettingsPane -> CRestoredSettingsPane");
            *ppv = new (std::nothrow) CRestoredSettingsPane();
            return *ppv ? S_OK : E_OUTOFMEMORY;
        }

        if (s.restoredDevicesFlyout &&
            IsEqualGUID(guidService, kSidIDevicesFlyout) &&
            (IsEqualIID(riid, kIidICharmFlyout) || IsEqualIID(riid, kIidIUnknown))) {
            ModLog(L"QueryService_Hook: intercepting SID_IDevicesFlyout -> CRestoredDevicesFlyout");
            *ppv = new (std::nothrow) CRestoredDevicesFlyout();
            return *ppv ? S_OK : E_OUTOFMEMORY;
        }
    }

    return g_origQueryService(pThis, guidService, riid, ppv);
}

std::atomic<void*> g_probedQueryServiceAddr{nullptr};
std::atomic<bool> g_probeDone{false};

LRESULT CALLBACK TrayThreadProbeProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode >= 0 && !g_probeDone.exchange(true, std::memory_order_acq_rel)) {
        IServiceProvider_* pSp = nullptr;
        HRESULT hr = CoCreateInstance(
            kClsidImmersiveShell, nullptr,
            CLSCTX_INPROC_SERVER | CLSCTX_LOCAL_SERVER,
            kIidServiceProvider, reinterpret_cast<void**>(&pSp));
        if (SUCCEEDED(hr) && pSp) {
            void** vtable = *reinterpret_cast<void***>(pSp);
            if (vtable && vtable[3]) {
                g_probedQueryServiceAddr.store(vtable[3], std::memory_order_release);
            }
            pSp->Release();
        }
    }
    return CallNextHookEx(nullptr, nCode, wParam, lParam);
}

bool TryInstallQueryServiceHook(HWND trayHwnd) {
    if (g_queryServiceHooked.load(std::memory_order_acquire)) return true;

    void* queryServiceAddr = nullptr;
    if (trayHwnd && IsWindow(trayHwnd)) {
        DWORD trayPid = 0;
        DWORD trayTid = GetWindowThreadProcessId(trayHwnd, &trayPid);
        if (trayTid != 0 && trayPid == GetCurrentProcessId()) {
            g_probedQueryServiceAddr.store(nullptr, std::memory_order_release);
            g_probeDone.store(false, std::memory_order_release);
            HHOOK hHook = SetWindowsHookExW(WH_CALLWNDPROC, TrayThreadProbeProc, nullptr, trayTid);
            if (hHook) {
                DWORD_PTR res = 0;
                SendMessageTimeoutW(trayHwnd, WM_NULL, 0, 0, SMTO_ABORTIFHUNG, 2000, &res);
                UnhookWindowsHookEx(hHook);
                queryServiceAddr = g_probedQueryServiceAddr.load(std::memory_order_acquire);
            }
        }
    }

    if (!queryServiceAddr) {
        return false;
    }

    wchar_t modPath[MAX_PATH]{};
    HMODULE hOwner = nullptr;
    if (GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(queryServiceAddr), &hOwner) && hOwner) {
        GetModuleFileNameW(hOwner, modPath, ARRAYSIZE(modPath));
    }
    const wchar_t* modBase = wcsrchr(modPath, L'\\');
    modBase = modBase ? (modBase + 1) : modPath;

    // Never hook combase.dll cross-apartment proxy stubs
    if (_wcsicmp(modBase, L"combase.dll") == 0 || _wcsicmp(modBase, L"rpcrt4.dll") == 0) {
        ModLog(L"Skipping proxy QueryService in %s at %p", modBase, queryServiceAddr);
        return false;
    }

    if (!Wh_SetFunctionHook(
            queryServiceAddr,
            reinterpret_cast<void*>(QueryService_Hook),
            reinterpret_cast<void**>(&g_origQueryService))) {
        ModLog(L"Wh_SetFunctionHook(IServiceProvider::QueryService) failed (%s @ %p)", modBase, queryServiceAddr);
        return false;
    }

    g_queryServiceHooked.store(true, std::memory_order_release);
    ModLog(L"Hooked unproxied CLSID_ImmersiveShell::QueryService in %s at %p", modBase, queryServiceAddr);
    return true;
}

DWORD WINAPI ExplorerHookRetryThread(LPVOID) {
    HWND trayHwnd = nullptr;
    for (int i = 0; i < 120 && !g_stopping.load(std::memory_order_acquire); ++i) {
        trayHwnd = FindWindowW(L"Shell_TrayWnd", nullptr);
        if (trayHwnd) break;
        Sleep(250);
    }
    if (!trayHwnd || g_stopping.load(std::memory_order_acquire)) {
        return 0;
    }

    for (int attempt = 0; attempt < 60 && !g_stopping.load(std::memory_order_acquire); ++attempt) {
        if (TryInstallQueryServiceHook(trayHwnd)) {
            Wh_ApplyHookOperations();
            break;
        }
        Sleep(250);
    }
    return 0;
}

bool ExplorerModInit() {
    g_stopping.store(false, std::memory_order_release);
    g_hookDrain.Reset();
    LoadSettings();
    return true;
}

void ExplorerModAfterInit() {
    if (!g_explorerHookThread && !g_stopping.load(std::memory_order_acquire)) {
        g_explorerHookThread = CreateThread(nullptr, 0, ExplorerHookRetryThread, nullptr, 0, nullptr);
    }
}

void ExplorerModUninit() {
    g_stopping.store(true, std::memory_order_release);
    g_hookDrain.BeginUnloading();
    if (g_explorerHookThread) {
        WaitForSingleObject(g_explorerHookThread, 2000);
        CloseHandle(g_explorerHookThread);
        g_explorerHookThread = nullptr;
    }
    StopDuiUiThread();
    g_hookDrain.DrainAndPin(L"ExplorerModUninit");
}

#else

bool ExplorerModInit() { return false; }
void ExplorerModAfterInit() {}
void ExplorerModUninit() {}

#endif

// ===========================================================================
// Charm Dispatcher (Pure Native COM in windhawk.exe)
// ===========================================================================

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
                        if (!shown) LogHResult(L"ICharmFlyout::Show(Search)", hr);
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
                    if (!shown) LogHResult(L"ICharmFlyout::Show", hr);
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
                    if (!shown) LogHResult(L"ISettingsPane::Show", hr);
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
        ModLog(L"Falling back to ms-settings: for Settings charm");
        shown = LaunchShellTarget(L"ms-settings:");
    }

    return shown;
}

void CopyTruncated(wchar_t* dst, size_t dstCount, const std::wstring& src) {
    if (dstCount == 0) return;
    wcsncpy_s(dst, dstCount, src.c_str(), _TRUNCATE);
}

bool AddTrayIcon(HWND hwnd) {
    if (g_trayCreated) return true;
    const CharmSettings s = GetSettingsSnapshot();
    ZeroMemory(&g_nid, sizeof(g_nid));
    g_nid.cbSize = sizeof(g_nid);
    g_nid.hWnd = hwnd;
    g_nid.uID = kTrayIconId;
    g_nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
    g_nid.uCallbackMessage = kMsgTrayIcon;
    g_nid.hIcon = LoadIconW(nullptr, MAKEINTRESOURCEW(32512));
    CopyTruncated(g_nid.szTip, _countof(g_nid.szTip), s.tooltip);

    if (!Shell_NotifyIconW(NIM_ADD, &g_nid)) return false;
    g_nid.uVersion = NOTIFYICON_VERSION_4;
    Shell_NotifyIconW(NIM_SETVERSION, &g_nid);
    g_trayCreated = true;
    ModLog(L"Tray icon registered");
    return true;
}

void UpdateTrayTooltip() {
    if (!g_trayCreated) return;
    const CharmSettings s = GetSettingsSnapshot();
    g_nid.uFlags = NIF_TIP | NIF_SHOWTIP;
    CopyTruncated(g_nid.szTip, _countof(g_nid.szTip), s.tooltip);
    Shell_NotifyIconW(NIM_MODIFY, &g_nid);
}

void RemoveTrayIcon() {
    if (!g_trayCreated) return;
    Shell_NotifyIconW(NIM_DELETE, &g_nid);
    g_trayCreated = false;
}

void ShowTrayFailure(const CharmSettings& s) {
    if (!g_trayCreated) return;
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

    if (g_menuOpen) return;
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
    if (trimmed.empty()) return;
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
            if (wParam == kTimerRestoreNotifications) {
                KillTimer(hwnd, kTimerRestoreNotifications);
                SetNotificationsEnabled(true, 0);
                ModLog(L"Notification hide timer expired; notifications re-enabled");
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
            HWND fg = GetForegroundWindow();
            if (fg && fg != hwnd) {
                g_lastForegroundWindow = fg;
            }
            switch (static_cast<int>(wParam)) {
                case kHotkeyIdOpenMenu: ShowCharmMenu(hwnd); break;
                case kHotkeyIdSearch:   PostMessageW(hwnd, kMsgInvokeCharm, kCharmSearch, 0); break;
                case kHotkeyIdShare:    PostMessageW(hwnd, kMsgInvokeCharm, kCharmShare, 0); break;
                case kHotkeyIdStart:    PostMessageW(hwnd, kMsgInvokeCharm, kCharmStart, 0); break;
                case kHotkeyIdDevices:  PostMessageW(hwnd, kMsgInvokeCharm, kCharmDevices, 0); break;
                case kHotkeyIdSettings: PostMessageW(hwnd, kMsgInvokeCharm, kCharmSettings, 0); break;
                default: break;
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
            KillTimer(hwnd, kTimerRestoreNotifications);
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
    const ATOM hostAtom = RegisterClassExW(&wc);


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

    if (hostAtom) UnregisterClassW(kWindowClassName, hInst);
    if (comInit) CoUninitialize();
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

    ModLog(L"Charm Tray v0.6.5 initialized (os=%lu.%lu pid=%lu)", osMajor, osMinor, GetCurrentProcessId());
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
// Windhawk Lifecycle (Dual-Target: explorer.exe COM+DirectUI & windhawk.exe Tray)
// ---------------------------------------------------------------------------

bool g_isExplorerProcess = false;

bool DetectExplorerProcess() {
    wchar_t path[MAX_PATH]{};
    DWORD n = GetModuleFileNameW(nullptr, path, ARRAYSIZE(path));
    if (n == 0 || n >= ARRAYSIZE(path)) return false;
    const wchar_t* base = wcsrchr(path, L'\\');
    base = base ? (base + 1) : path;
    return _wcsicmp(base, L"explorer.exe") == 0;
}

BOOL Wh_ModInit() {
    wh_common::LoadWindhawkFileLoggerSettings(g_fileLogger);
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModInit: file logging active");
    DWORD sessionId;

    if (ProcessIdToSessionId(GetCurrentProcessId(), &sessionId) && sessionId == 0) {
        return FALSE;
    }

    g_isExplorerProcess = DetectExplorerProcess();
    if (g_isExplorerProcess) {
        return ExplorerModInit() ? TRUE : FALSE;
    }

    bool isExcluded = false;
    bool isToolModProcess = false;
    bool isCurrentToolModProcess = false;

    int argc;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) {
        ModLog(L"CommandLineToArgvW failed");
        return FALSE;
    }

    for (int i = 1; i < argc; i++) {
        if (wcscmp(argv[i], L"-service") == 0 ||
            wcscmp(argv[i], L"-service-start") == 0 ||
            wcscmp(argv[i], L"-service-stop") == 0) {
            isExcluded = true;
            break;
        }
    }

    for (int i = 1; i < argc - 1; i++) {
        if (wcscmp(argv[i], L"-tool-mod") == 0) {
            isToolModProcess = true;
            if (wcscmp(argv[i + 1], WH_MOD_ID) == 0) {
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
        g_toolModProcessMutex = CreateMutexW(
            nullptr, TRUE, L"windhawk-tool-mod_" WH_MOD_ID);
        if (!g_toolModProcessMutex) {
            ModLog(L"CreateMutex failed");
            ExitProcess(1);
        }
        if (GetLastError() == ERROR_ALREADY_EXISTS) {
            ModLog(L"Tool mod already running (%s)", WH_MOD_ID);
            ExitProcess(1);
        }
        if (!WhTool_ModInit()) {
            ExitProcess(1);
        }

        IMAGE_DOS_HEADER* dosHeader =
            reinterpret_cast<IMAGE_DOS_HEADER*>(GetModuleHandleW(nullptr));
        if (!dosHeader ||
            dosHeader->e_magic != IMAGE_DOS_SIGNATURE ||
            dosHeader->e_lfanew < static_cast<LONG>(sizeof(IMAGE_DOS_HEADER))) {
            ModLog(L"Invalid PE DOS header");
            ExitProcess(1);
        }

        IMAGE_NT_HEADERS* ntHeaders = reinterpret_cast<IMAGE_NT_HEADERS*>(
            reinterpret_cast<BYTE*>(dosHeader) + dosHeader->e_lfanew);
        if (ntHeaders->Signature != IMAGE_NT_SIGNATURE ||
            ntHeaders->OptionalHeader.AddressOfEntryPoint == 0) {
            ModLog(L"Invalid PE NT header or entry point");
            ExitProcess(1);
        }

        void* entryPoint = reinterpret_cast<BYTE*>(dosHeader) +
                           ntHeaders->OptionalHeader.AddressOfEntryPoint;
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
    if (g_isExplorerProcess) {
        ExplorerModAfterInit();
        return;
    }
    if (!g_isToolModProcessLauncher) {
        return;
    }

    WCHAR currentProcessPath[MAX_PATH];
    switch (GetModuleFileNameW(nullptr, currentProcessPath, ARRAYSIZE(currentProcessPath))) {
        case 0:
        case ARRAYSIZE(currentProcessPath):
            ModLog(L"GetModuleFileName failed");
            return;
    }

    WCHAR commandLine[
        MAX_PATH + 2 +
        (sizeof(L" -tool-mod \"" WH_MOD_ID "\"") / sizeof(WCHAR)) - 1];
    swprintf_s(commandLine, L"\"%s\" -tool-mod \"%s\"", currentProcessPath, WH_MOD_ID);

    HMODULE kernelModule = GetModuleHandleW(L"kernelbase.dll");
    if (!kernelModule) {
        kernelModule = GetModuleHandleW(L"kernel32.dll");
        if (!kernelModule) return;
    }

    using CreateProcessInternalW_t = BOOL(WINAPI*)(
        HANDLE, LPCWSTR, LPWSTR, LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES,
        WINBOOL, DWORD, LPVOID, LPCWSTR, LPSTARTUPINFOW, LPPROCESS_INFORMATION, PHANDLE);
    auto pCreateProcessInternalW = reinterpret_cast<CreateProcessInternalW_t>(
        GetProcAddress(kernelModule, "CreateProcessInternalW"));
    if (!pCreateProcessInternalW) return;

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_FORCEOFFFEEDBACK;
    PROCESS_INFORMATION pi{};

    if (!pCreateProcessInternalW(
            nullptr, currentProcessPath, commandLine, nullptr, nullptr, FALSE,
            NORMAL_PRIORITY_CLASS, nullptr, nullptr, &si, &pi, nullptr)) {
        ModLog(L"CreateProcess failed");
        return;
    }

    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
}

void Wh_ModSettingsChanged() {
    wh_common::LoadWindhawkFileLoggerSettings(g_fileLogger);
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModSettingsChanged: reloaded file logger settings");
    if (g_isExplorerProcess) {
        LoadSettings();
        return;
    }
    if (g_isToolModProcessLauncher) {
        return;
    }
    WhTool_ModSettingsChanged();
}

void Wh_ModUninit() {
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModUninit");
    if (g_isExplorerProcess) {
        ExplorerModUninit();
        return;
    }
    if (g_isToolModProcessLauncher) {
        return;
    }
    WhTool_ModUninit();
    ExitProcess(0);
}
