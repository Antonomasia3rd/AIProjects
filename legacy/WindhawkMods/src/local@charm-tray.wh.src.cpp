// ==WindhawkMod==
// @id              charm-tray
// @name            Charm Tray
// @description     Adds a system tray launcher, global hotkeys, and 1:1 Windows 8.1 Settings & Devices flyouts for Windows Charms
// @version         0.5.0
// @author          Antonomasia
// @github          https://github.com/Antonomasia3rd
// @include         windhawk.exe
// @compilerOptions -lole32 -lshell32 -luser32 -lgdi32 -ladvapi32
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# Charm Tray

Windhawk port of the standalone **CharmTray** utility with 1:1 restored
Windows 8.1 **Settings** (six-pack + floating light popups) and **Devices**
flyouts modeled directly from Windows 8.1 `twinui.dll` (`UIFILE 5601`,
`IMMERSIVESETTINGSSTYLES`, `5703`–`5707`, and `2501`). Runs as a dedicated
Windhawk tool mod (`windhawk.exe` / `windhawk-mod.exe`) without injecting into
`explorer.exe`.

## Features

- **Native shell COM flyouts**: Invokes `CLSID_ImmersiveShell` /
  `twinui.dll` flyout services (`Search`, `Share`, `Devices`, `Settings`)
  verified from `CharmBar.exe` disassembly, plus `WM_SYSCOMMAND` / `SC_TASKLIST`
  for **Start**.
- **1:1 Windows 8.1 Settings pane (`UIFILE 5601` / `5703`–`5707`)**:
  Self-contained, per-monitor DPI-aware 346 DIP right-edge pane using live
  `uxtheme.dll` Immersive Color Set colors (`ImmersiveSaturatedBackground`),
  40 DIP margins, 283 DIP bottom `eSystemPane`, 90 DIP 2x3 six-pack tiles
  (**Network**, **Volume**, **Screen**, **Notifications**, **Power**,
  **Keyboard** with bold `LangName` tile), and **separate floating light-themed
  popups** (`66 DIP` `vol_brt_flyout` vertical sliders and light popup menus)
  anchored directly above each tile while keeping the Settings pane open.
- **1:1 Windows 8.1 Devices pane (`UIFILE 2501`)**: Self-contained 346 DIP
  right-edge pane matching `DeviceHierarchy` (**Play**, **Print**, **Project /
  Second screen** via `QueryDisplayConfig` and `DisplaySwitch.exe`, plus
  **Add a wireless display** / **Add a printer**).
- **Configurable global hotkeys**: Register hotkeys for the tray menu and every
  charm using `Win+Alt+Shift+...` defaults (`C` Menu, `Q` Search, `H` Share,
  `K` Devices, `I` Settings; `Start` disabled by default) so they avoid app
  and Windows shortcut conflicts.
- **Isolated tool-mod process & clean unload**: Runs in its own single-instance
  tool process (so crashes cannot affect `explorer.exe`), survives Explorer
  restarts via `TaskbarCreated`, and cleans up hotkeys, flyout/popup windows,
  and the tray icon on mod unload.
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

bool ShowNativeSettingsPane() {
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

UINT GetMonitorDpi(HMONITOR hMon) {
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

int ScaleDip(int dip, UINT dpi) {
    return MulDiv(dip, static_cast<int>(dpi), 96);
}

int CALLBACK FontProbeCallback(const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM lp) {
    *reinterpret_cast<bool*>(lp) = true;
    return 0;
}

bool IsFontAvailable(const wchar_t* familyName) {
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

CharmPalette QueryCharmPalette(bool accentTheme) {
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

AppContextInfo CaptureAppContext(HWND fg) {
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
bool GetMasterAudioState(int& percentOut, bool& mutedOut) {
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

bool SetMasterAudioVolume(int percent) {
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

bool SetMasterAudioMute(bool muted) {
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

std::vector<AudioDeviceItem> EnumerateAudioRenderDevices() {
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

BrightnessState QueryMonitorBrightnessState(HMONITOR hMon) {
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

bool ApplyMonitorBrightness(HMONITOR hMon, const BrightnessState& st, int percent) {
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

NetworkStatusInfo QueryNetworkStatus() {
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
bool AreNotificationsEnabled() {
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

PowerCapabilitiesMini QueryPowerCapabilities() {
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

void ExecutePowerAction(int action) {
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

std::vector<KeyboardLayoutItem> EnumerateKeyboardLayouts(HWND targetHwnd) {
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

ProjectTopology QueryCurrentProjectTopology() {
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

std::vector<PrinterInfoMini> EnumerateInstalledPrinters() {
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
// 1:1 Windows 8.1 Settings & Devices Flyout + Floating Light Popups
// ===========================================================================

enum class FlyoutKind {
    None,
    Settings,
    Devices,
};

enum class DevicesSubView {
    Main,
    Play,
    Print,
    Project,
};

enum class PopupKind {
    None,
    VolumeSlider,      // UIFILE 5704 vol_brt_flyout (66rp wide, light theme)
    BrightnessSlider,  // UIFILE 5704 vol_brt_flyout (66rp wide, light theme)
    NotificationsMenu, // Floating light TouchMenu above Notifications tile
    PowerMenu,         // Floating light TouchMenu above Power tile
    KeyboardMenu,      // Floating light TouchMenu above Keyboard tile
};

enum class ActionKind {
    None,
    BackToMain,
    LaunchUri,
    LaunchExe,
    NativeAppSettings,
    SixPackNetwork,
    SixPackVolume,
    SixPackBrightness,
    SixPackNotifications,
    SixPackPower,
    SixPackKeyboard,
    ToggleMute,
    SetNotificationsHide,
    PowerAction,
    SwitchKeyboardLayout,
    OpenDevicesPlay,
    OpenDevicesPrint,
    OpenDevicesProject,
    ProjectSwitch,
    OpenPrinterQueue,
    PrintActiveWindow,
};

struct InteractiveItem {
    RECT rc{};
    ActionKind action = ActionKind::None;
    int paramInt = 0;
    std::wstring paramStr1;
    std::wstring paramStr2;
    HKL paramHkl = nullptr;
    bool isTile = false;
    bool isKeyboardTile = false;
    bool isPrimaryFooter = false;
    bool isChecked = false;
    bool disabled = false;
    std::wstring glyph;
    std::wstring title;
    std::wstring subtitle;
};

struct FlyoutState {
    HWND hwnd = nullptr;
    FlyoutKind kind = FlyoutKind::None;
    DevicesSubView devView = DevicesSubView::Main;
    HMONITOR hMon = nullptr;
    RECT monitorRect{};
    UINT dpi = 96;
    int widthPx = 346;
    int heightPx = 768;

    CharmPalette palette;

    // Slide-in animation
    bool animating = false;
    DWORD animStartTick = 0;
    int animDurationMs = 120;

    // Live system snapshots
    AppContextInfo appCtx;
    NetworkStatusInfo netInfo;
    int volumePct = 50;
    bool volumeMuted = false;
    bool volumeAvailable = false;
    BrightnessState brightness;
    bool notificationsEnabled = true;
    PowerCapabilitiesMini powerCaps;
    std::vector<KeyboardLayoutItem> kbLayouts;
    std::vector<AudioDeviceItem> audioDevices;
    std::vector<PrinterInfoMini> printers;
    ProjectTopology projectTopology = ProjectTopology::Unknown;

    // Layout & interaction
    std::vector<InteractiveItem> items;
    int hoverIndex = -1;
    int focusIndex = -1;
    int pressedIndex = -1;

    // Fonts matching twinui.dll_9600.mui resstr(5651..5659, 5782)
    HFONT fontHeader = nullptr;       // 20pt Segoe UI Light
    HFONT fontSemilight11 = nullptr;  // 11pt Segoe UI Semilight (resstr 5653)
    HFONT fontNormal11 = nullptr;     // 11pt Segoe UI Normal (resstr 5652)
    HFONT fontWidgetText = nullptr;   // 9pt Segoe UI Normal (resstr 5656)
    HFONT fontLangCode = nullptr;     // 12pt Segoe UI Bold (resstr 5782)
    HFONT fontGlyph20 = nullptr;      // 20pt Segoe MDL2 Assets / Segoe UI Symbol
    HFONT fontGlyph16 = nullptr;      // 16pt Segoe MDL2 Assets / Segoe UI Symbol
    HFONT fontGlyph12 = nullptr;      // 12pt Segoe MDL2 Assets / Segoe UI Symbol
    bool useMdl2 = true;

    void DestroyFonts() {
        auto del = [](HFONT& f) {
            if (f) {
                DeleteObject(f);
                f = nullptr;
            }
        };
        del(fontHeader);
        del(fontSemilight11);
        del(fontNormal11);
        del(fontWidgetText);
        del(fontLangCode);
        del(fontGlyph20);
        del(fontGlyph16);
        del(fontGlyph12);
    }

    void CreateFonts() {
        DestroyFonts();
        useMdl2 = IsFontAvailable(L"Segoe MDL2 Assets");
        const wchar_t* glyphFace = useMdl2 ? L"Segoe MDL2 Assets" : L"Segoe UI Symbol";
        auto makeFont = [&](int pt, int weight, const wchar_t* face) -> HFONT {
            return CreateFontW(
                -MulDiv(pt, static_cast<int>(dpi), 72), 0, 0, 0,
                weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                DEFAULT_PITCH | FF_DONTCARE, face);
        };
        fontHeader = makeFont(20, FW_LIGHT, L"Segoe UI Light");
        fontSemilight11 = makeFont(11, FW_NORMAL, L"Segoe UI Semilight");
        fontNormal11 = makeFont(11, FW_NORMAL, L"Segoe UI");
        fontWidgetText = makeFont(9, FW_NORMAL, L"Segoe UI");
        fontLangCode = makeFont(12, FW_BOLD, L"Segoe UI");
        fontGlyph20 = makeFont(20, FW_NORMAL, glyphFace);
        fontGlyph16 = makeFont(16, FW_NORMAL, glyphFace);
        fontGlyph12 = makeFont(12, FW_NORMAL, glyphFace);
    }
};

struct PopupState {
    HWND hwnd = nullptr;
    PopupKind kind = PopupKind::None;
    RECT anchorTileScreen{};
    int widthPx = 66;
    int heightPx = 240;
    RECT topButtonRect{};
    RECT dividerRect{};
    RECT sliderTrackRect{};
    bool draggingSlider = false;
    bool topBtnHover = false;
    bool topBtnPressed = false;
    std::vector<InteractiveItem> menuItems;
    int hoverIndex = -1;
    int focusIndex = -1;
    int pressedIndex = -1;
};

FlyoutState g_flyout;
PopupState g_popup;

void CloseRestoredPopup();
void CloseRestoredFlyout();
void RefreshFlyoutData();
void RebuildFlyoutLayout();

std::wstring GetGlyph(bool mdl2, const wchar_t* mdl2Glyph, const wchar_t* fallbackGlyph) {
    return mdl2 ? mdl2Glyph : fallbackGlyph;
}

std::wstring GetNetworkGlyph(const NetworkStatusInfo& net, bool mdl2) {
    if (!net.connected) return GetGlyph(mdl2, L"\uEB55", L"\u2715");
    if (!net.isWifi) return GetGlyph(mdl2, L"\uE839", L"\u25A3");
    if (net.signalQuality >= 75) return GetGlyph(mdl2, L"\uE701", L"\u25CE");
    if (net.signalQuality >= 50) return GetGlyph(mdl2, L"\uE874", L"\u25CE");
    if (net.signalQuality >= 25) return GetGlyph(mdl2, L"\uE873", L"\u25CE");
    return GetGlyph(mdl2, L"\uE872", L"\u25CE");
}

std::wstring GetVolumeGlyph(int pct, bool muted, bool mdl2) {
    if (muted || pct == 0) return GetGlyph(mdl2, L"\uE74F", L"\u2715");
    if (pct < 33) return GetGlyph(mdl2, L"\uE993", L"\u266A");
    if (pct < 66) return GetGlyph(mdl2, L"\uE994", L"\u266A");
    return GetGlyph(mdl2, L"\uE767", L"\u266B");
}

void RefreshFlyoutData() {
    g_flyout.netInfo = QueryNetworkStatus();
    g_flyout.volumeAvailable = GetMasterAudioState(g_flyout.volumePct, g_flyout.volumeMuted);
    g_flyout.brightness = QueryMonitorBrightnessState(g_flyout.hMon);
    g_flyout.notificationsEnabled = AreNotificationsEnabled();
    g_flyout.powerCaps = QueryPowerCapabilities();
    g_flyout.kbLayouts = EnumerateKeyboardLayouts(g_flyout.appCtx.targetHwnd);
    if (g_flyout.kind == FlyoutKind::Devices) {
        g_flyout.projectTopology = QueryCurrentProjectTopology();
        if (g_flyout.devView == DevicesSubView::Play) {
            g_flyout.audioDevices = EnumerateAudioRenderDevices();
        } else if (g_flyout.devView == DevicesSubView::Print) {
            g_flyout.printers = EnumerateInstalledPrinters();
        }
    }
}

void RebuildFlyoutLayout() {
    g_flyout.items.clear();

    const UINT dpi = g_flyout.dpi;
    const int w = g_flyout.widthPx;
    const int h = g_flyout.heightPx;
    const bool mdl2 = g_flyout.useMdl2;

    if (g_flyout.kind == FlyoutKind::Settings) {
        // UIFILE 5601 + IMMERSIVESETTINGSSTYLES exact geometry:
        // Header "Settings" at y=30rp, x=40rp
        // eApplicationInfoSection at y=82rp, x=40rp (name + optional publisher, no icon)
        // eApplicationButtonsSection (clSettingsButton: padding 40rp, 14rp, 40rp, 16rp -> ~48rp)
        int y = g_flyout.appCtx.publisher.empty() ? ScaleDip(122, dpi) : ScaleDip(144, dpi);
        const int btnH = ScaleDip(46, dpi);
        auto addSettingsLink = [&](ActionKind act, const std::wstring& title, const std::wstring& p1 = L"") {
            InteractiveItem it;
            it.rc = {0, y, w, y + btnH};
            it.action = act;
            it.title = title;
            it.paramStr1 = p1;
            g_flyout.items.push_back(std::move(it));
            y += btnH;
        };

        if (g_flyout.appCtx.isUwp) {
            addSettingsLink(ActionKind::NativeAppSettings, L"App settings");
            addSettingsLink(ActionKind::LaunchUri, L"Permissions", L"ms-settings:appsfeatures");
        }
        addSettingsLink(ActionKind::LaunchExe, L"Control Panel", L"control.exe");
        addSettingsLink(ActionKind::LaunchUri, L"Personalization", L"ms-settings:personalization");
        addSettingsLink(ActionKind::LaunchUri, L"PC info", L"ms-settings:about");
        addSettingsLink(ActionKind::LaunchUri, L"Help", L"https://support.microsoft.com/windows");

        // Bottom eSystemPane: exact 283rp tall (UIFILE 5601)
        const int sysPaneH = ScaleDip(283, dpi);
        const int sysPaneTop = h - sysPaneH;
        const int gridLeft = ScaleDip(26, dpi);
        const int gridW = w - gridLeft * 2;
        const int tileW = gridW / 3;
        const int tileH = ScaleDip(90, dpi);  // exact clSettingsWidget height="90rp"
        const int gridTop = sysPaneTop + ScaleDip(14, dpi);

        auto addTile = [&](int row, int col, ActionKind act, const std::wstring& glyph,
                           const std::wstring& label, const std::wstring& sub = L"",
                           bool disabled = false, bool isKb = false) {
            InteractiveItem it;
            const int left = gridLeft + col * tileW;
            const int top = gridTop + row * tileH;
            it.rc = {left, top, left + tileW, top + tileH};
            it.action = act;
            it.isTile = true;
            it.isKeyboardTile = isKb;
            it.glyph = glyph;
            it.title = label;
            it.subtitle = sub;
            it.disabled = disabled;
            g_flyout.items.push_back(std::move(it));
        };

        // Row 0: Network, Volume, Screen (Brightness)
        addTile(0, 0, ActionKind::SixPackNetwork,
                GetNetworkGlyph(g_flyout.netInfo, mdl2),
                g_flyout.netInfo.label);

        std::wstring volLabel = L"Unavailable";
        if (g_flyout.volumeAvailable) {
            volLabel = g_flyout.volumeMuted ? L"Muted" : std::to_wstring(g_flyout.volumePct);
        }
        addTile(0, 1, ActionKind::SixPackVolume,
                GetVolumeGlyph(g_flyout.volumePct, g_flyout.volumeMuted, mdl2),
                volLabel, L"", !g_flyout.volumeAvailable);

        addTile(0, 2, ActionKind::SixPackBrightness,
                GetGlyph(mdl2, L"\uE706", L"\u2600"),
                g_flyout.brightness.supported ? L"Screen" : L"Unavailable",
                L"", !g_flyout.brightness.supported);

        // Row 1: Notifications, Power, Keyboard (InputIndicatorMoshTile: bold LangName in icon slot!)
        std::wstring notifLabel = g_flyout.notificationsEnabled
            ? L"Notifications"
            : (g_notificationsHideHours > 0
                   ? (L"Hide " + std::to_wstring(g_notificationsHideHours) + L"h")
                   : L"Off");
        addTile(1, 0, ActionKind::SixPackNotifications,
                GetGlyph(mdl2, g_flyout.notificationsEnabled ? L"\uE7E7" : L"\uE8F2", L"\u25A0"),
                notifLabel);

        addTile(1, 1, ActionKind::SixPackPower,
                GetGlyph(mdl2, L"\uE7E8", L"\u23FB"),
                L"Power");

        std::wstring kbCode = L"ENG";
        std::wstring kbLayout = L"Keyboard";
        for (const auto& kb : g_flyout.kbLayouts) {
            if (kb.active) {
                kbCode = kb.shortCode;
                kbLayout = kb.layoutShort;
                break;
            }
        }
        addTile(1, 2, ActionKind::SixPackKeyboard, kbCode, kbLayout, L"", false, true);

        // eSystemSettingsButtonSection: "Change PC settings" (clSettingsButton: 40rp, 14rp, 40rp, 16rp)
        const int footerTop = gridTop + tileH * 2 + ScaleDip(12, dpi);
        InteractiveItem footer;
        footer.rc = {0, footerTop, w, h - ScaleDip(20, dpi)};
        footer.action = ActionKind::LaunchUri;
        footer.paramStr1 = L"ms-settings:";
        footer.title = L"Change PC settings";
        footer.isPrimaryFooter = true;
        g_flyout.items.push_back(std::move(footer));
    } else if (g_flyout.kind == FlyoutKind::Devices) {
        // UIFILE 2501 DevicesUI / DeviceHierarchy
        if (g_flyout.devView != DevicesSubView::Main) {
            InteractiveItem back;
            back.rc = {ScaleDip(30, dpi), ScaleDip(30, dpi), ScaleDip(62, dpi), ScaleDip(62, dpi)};
            back.action = ActionKind::BackToMain;
            back.glyph = GetGlyph(mdl2, L"\uE72B", L"<");
            back.title = L"Back";
            g_flyout.items.push_back(std::move(back));
        }

        auto addDevRow = [&](int& y, int rowH, ActionKind act, const std::wstring& title,
                             const std::wstring& subtitle = L"", const std::wstring& glyph = L"",
                             const std::wstring& p1 = L"", bool checked = false, bool disabled = false) {
            InteractiveItem it;
            it.rc = {0, y, w, y + rowH};
            it.action = act;
            it.title = title;
            it.subtitle = subtitle;
            it.glyph = glyph;
            it.paramStr1 = p1;
            it.isChecked = checked;
            it.disabled = disabled;
            g_flyout.items.push_back(std::move(it));
            y += rowH;
        };

        if (g_flyout.devView == DevicesSubView::Main) {
            int y = ScaleDip(124, dpi);
            const int rowH = ScaleDip(60, dpi);
            addDevRow(y, rowH, ActionKind::OpenDevicesPlay, L"Play", L"",
                      GetGlyph(mdl2, L"\uE768", L"\u25B6"));
            addDevRow(y, rowH, ActionKind::OpenDevicesPrint, L"Print", L"",
                      GetGlyph(mdl2, L"\uE749", L"\u2399"));
            addDevRow(y, rowH, ActionKind::OpenDevicesProject, L"Project", L"",
                      GetGlyph(mdl2, L"\uE7F4", L"\u25A3"));
            y += ScaleDip(12, dpi);
            addDevRow(y, ScaleDip(46, dpi), ActionKind::LaunchUri, L"Add a device", L"",
                      L"", L"ms-settings:connecteddevices");
        } else if (g_flyout.devView == DevicesSubView::Project) {
            int y = ScaleDip(104, dpi);
            const int rowH = ScaleDip(60, dpi);
            addDevRow(y, rowH, ActionKind::ProjectSwitch, L"PC screen only", L"",
                      GetGlyph(mdl2, L"\uE7F4", L"1"), L"/internal",
                      g_flyout.projectTopology == ProjectTopology::Internal);
            addDevRow(y, rowH, ActionKind::ProjectSwitch, L"Duplicate", L"",
                      GetGlyph(mdl2, L"\uE7F4", L"="), L"/clone",
                      g_flyout.projectTopology == ProjectTopology::Clone);
            addDevRow(y, rowH, ActionKind::ProjectSwitch, L"Extend", L"",
                      GetGlyph(mdl2, L"\uE7F4", L"+"), L"/extend",
                      g_flyout.projectTopology == ProjectTopology::Extend);
            addDevRow(y, rowH, ActionKind::ProjectSwitch, L"Second screen only", L"",
                      GetGlyph(mdl2, L"\uE7F4", L"2"), L"/external",
                      g_flyout.projectTopology == ProjectTopology::External);
            y += ScaleDip(16, dpi);
            addDevRow(y, ScaleDip(46, dpi), ActionKind::LaunchUri, L"Add a wireless display", L"",
                      L"", L"ms-settings-connectabledevices:devicediscovery");
        } else if (g_flyout.devView == DevicesSubView::Play) {
            int y = ScaleDip(104, dpi);
            const int rowH = ScaleDip(52, dpi);
            for (const auto& dev : g_flyout.audioDevices) {
                addDevRow(y, rowH, ActionKind::LaunchUri, dev.name,
                          dev.isDefault ? L"Default" : L"Ready",
                          GetGlyph(mdl2, L"\uE767", L"\u266B"),
                          L"ms-settings:sound", dev.isDefault);
            }
            if (g_flyout.audioDevices.empty()) {
                addDevRow(y, rowH, ActionKind::None, L"To play content, connect a device.",
                          L"", L"", L"", false, true);
            }
            y += ScaleDip(12, dpi);
            addDevRow(y, ScaleDip(46, dpi), ActionKind::LaunchUri, L"Add a wireless display", L"",
                      L"", L"ms-settings-connectabledevices:devicediscovery");
        } else if (g_flyout.devView == DevicesSubView::Print) {
            int y = ScaleDip(104, dpi);
            const int rowH = ScaleDip(52, dpi);
            if (!g_flyout.appCtx.isDesktop && g_flyout.appCtx.targetHwnd) {
                addDevRow(y, rowH, ActionKind::PrintActiveWindow,
                          L"Print " + g_flyout.appCtx.displayName,
                          L"Send Ctrl+P to active window",
                          GetGlyph(mdl2, L"\uE749", L"P"));
            }
            for (const auto& pr : g_flyout.printers) {
                std::wstring sub = pr.isDefault ? L"Default" : (pr.offline ? L"Offline" : L"Ready");
                addDevRow(y, rowH, ActionKind::OpenPrinterQueue, pr.name, sub,
                          GetGlyph(mdl2, L"\uE749", L"P"), pr.name, pr.isDefault);
            }
            if (g_flyout.printers.empty()) {
                addDevRow(y, rowH, ActionKind::None, L"To print content, connect a printer.",
                          L"", L"", L"", false, true);
            }
            y += ScaleDip(12, dpi);
            addDevRow(y, ScaleDip(46, dpi), ActionKind::LaunchUri, L"Add a printer", L"",
                      L"", L"ms-settings:printers");
        }
    }

    if (g_flyout.hoverIndex >= static_cast<int>(g_flyout.items.size())) g_flyout.hoverIndex = -1;
    if (g_flyout.focusIndex >= static_cast<int>(g_flyout.items.size())) g_flyout.focusIndex = -1;
}

// ===========================================================================
// Floating Light-Themed Popup (UIFILE 5704 vol_brt_flyout & Win 8.1 TouchMenus)
// ===========================================================================

void CloseRestoredPopup() {
    if (g_popup.hwnd && IsWindow(g_popup.hwnd)) {
        DestroyWindow(g_popup.hwnd);
    }
    g_popup.hwnd = nullptr;
    g_popup.kind = PopupKind::None;
    g_popup.draggingSlider = false;
    g_popup.topBtnHover = false;
    g_popup.topBtnPressed = false;
    g_popup.menuItems.clear();
    g_popup.hoverIndex = -1;
    g_popup.focusIndex = -1;
    g_popup.pressedIndex = -1;
}

void UpdatePopupSliderFromY(int y) {
    const RECT& tr = g_popup.sliderTrackRect;
    const int h = tr.bottom - tr.top;
    if (h <= 0) {
        return;
    }
    const int clampedY = std::clamp(y, static_cast<int>(tr.top), static_cast<int>(tr.bottom));
    const int pct = std::clamp(static_cast<int>(std::lround(100.0 * (tr.bottom - clampedY) / h)), 0, 100);
    if (g_popup.kind == PopupKind::VolumeSlider) {
        if (pct != g_flyout.volumePct || g_flyout.volumeMuted) {
            g_flyout.volumePct = pct;
            if (pct > 0) g_flyout.volumeMuted = false;
            SetMasterAudioVolume(pct);
            RebuildFlyoutLayout();
            if (g_flyout.hwnd) InvalidateRect(g_flyout.hwnd, nullptr, FALSE);
            if (g_popup.hwnd) InvalidateRect(g_popup.hwnd, nullptr, FALSE);
        }
    } else if (g_popup.kind == PopupKind::BrightnessSlider) {
        if (pct != g_flyout.brightness.percent) {
            g_flyout.brightness.percent = pct;
            ApplyMonitorBrightness(g_flyout.hMon, g_flyout.brightness, pct);
            RebuildFlyoutLayout();
            if (g_flyout.hwnd) InvalidateRect(g_flyout.hwnd, nullptr, FALSE);
            if (g_popup.hwnd) InvalidateRect(g_popup.hwnd, nullptr, FALSE);
        }
    }
}

void AdjustPopupSliderByDelta(int delta) {
    if (g_popup.kind == PopupKind::VolumeSlider) {
        const int next = std::clamp(g_flyout.volumePct + delta, 0, 100);
        g_flyout.volumePct = next;
        if (next > 0) g_flyout.volumeMuted = false;
        SetMasterAudioVolume(next);
        RebuildFlyoutLayout();
        if (g_flyout.hwnd) InvalidateRect(g_flyout.hwnd, nullptr, FALSE);
        if (g_popup.hwnd) InvalidateRect(g_popup.hwnd, nullptr, FALSE);
    } else if (g_popup.kind == PopupKind::BrightnessSlider) {
        const int next = std::clamp(g_flyout.brightness.percent + delta, 0, 100);
        g_flyout.brightness.percent = next;
        ApplyMonitorBrightness(g_flyout.hMon, g_flyout.brightness, next);
        RebuildFlyoutLayout();
        if (g_flyout.hwnd) InvalidateRect(g_flyout.hwnd, nullptr, FALSE);
        if (g_popup.hwnd) InvalidateRect(g_popup.hwnd, nullptr, FALSE);
    }
}

void PaintRestoredPopup(HWND hwnd) {
    PAINTSTRUCT ps{};
    HDC hdc = BeginPaint(hwnd, &ps);
    if (!hdc) return;

    RECT rc{};
    GetClientRect(hwnd, &rc);
    const int w = rc.right - rc.left;
    const int h = rc.bottom - rc.top;
    const UINT dpi = g_flyout.dpi;

    HDC memDc = CreateCompatibleDC(hdc);
    HBITMAP memBmp = CreateCompatibleBitmap(hdc, w, h);
    HGDIOBJ oldBmp = SelectObject(memDc, memBmp);

    // Light theme background (#FFFFFF) + 2px #CCCCCC border (UIFILE 5704 ImmersiveStyles Light)
    HBRUSH bgBr = CreateSolidBrush(RGB(0xFF, 0xFF, 0xFF));
    FillRect(memDc, &rc, bgBr);
    DeleteObject(bgBr);

    const int bdr = std::max(1, ScaleDip(2, dpi));
    HBRUSH borderBr = CreateSolidBrush(RGB(0xCC, 0xCC, 0xCC));
    RECT topB = {0, 0, w, bdr};
    RECT botB = {0, h - bdr, w, h};
    RECT leftB = {0, 0, bdr, h};
    RECT rightB = {w - bdr, 0, w, h};
    FillRect(memDc, &topB, borderBr);
    FillRect(memDc, &botB, borderBr);
    FillRect(memDc, &leftB, borderBr);
    FillRect(memDc, &rightB, borderBr);
    DeleteObject(borderBr);

    SetBkMode(memDc, TRANSPARENT);

    if (g_popup.kind == PopupKind::VolumeSlider || g_popup.kind == PopupKind::BrightnessSlider) {
        const bool isVol = (g_popup.kind == PopupKind::VolumeSlider);
        const int pct = isVol ? g_flyout.volumePct : g_flyout.brightness.percent;

        // Top 46rp x 34rp button (Mute for Volume; Autorotation lock icon for Screen)
        if (isVol && (g_popup.topBtnHover || g_popup.topBtnPressed)) {
            HBRUSH btnBg = CreateSolidBrush(g_popup.topBtnPressed ? RGB(0xCC, 0xCC, 0xCC) : RGB(0xE5, 0xE5, 0xE5));
            FillRect(memDc, &g_popup.topButtonRect, btnBg);
            DeleteObject(btnBg);
        }
        SelectObject(memDc, g_flyout.fontGlyph20);
        SetTextColor(memDc, isVol ? RGB(0x00, 0x00, 0x00) : RGB(0x99, 0x99, 0x99));
        std::wstring topGlyph = isVol
            ? GetVolumeGlyph(g_flyout.volumePct, g_flyout.volumeMuted, g_flyout.useMdl2)
            : GetGlyph(g_flyout.useMdl2, L"\uE755", L"\u21BB");  // Rotation lock
        RECT btnRc = g_popup.topButtonRect;
        DrawTextW(memDc, topGlyph.c_str(), -1, &btnRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

        // 1rp divider (20244)
        HBRUSH divBr = CreateSolidBrush(RGB(0xD4, 0xD4, 0xD4));
        FillRect(memDc, &g_popup.dividerRect, divBr);
        DeleteObject(divBr);

        // Vertical TouchSlider (175rp tall, 11rp track + accent fill + white/dark thumb)
        const RECT& tr = g_popup.sliderTrackRect;
        const int cx = (tr.left + tr.right) / 2;
        const int barW = ScaleDip(11, dpi);
        RECT barBg = {cx - barW / 2, tr.top, cx + barW / 2, tr.bottom};
        HBRUSH trackBr = CreateSolidBrush(RGB(0xD4, 0xD4, 0xD4));
        FillRect(memDc, &barBg, trackBr);
        DeleteObject(trackBr);

        const int trackH = tr.bottom - tr.top;
        const int fillH = MulDiv(trackH, std::clamp(pct, 0, 100), 100);
        RECT barFill = {cx - barW / 2, tr.bottom - fillH, cx + barW / 2, tr.bottom};
        HBRUSH fillBr = CreateSolidBrush(g_flyout.palette.sliderAccent);
        FillRect(memDc, &barFill, fillBr);
        DeleteObject(fillBr);

        const int thumbW = ScaleDip(22, dpi);
        const int thumbH = ScaleDip(11, dpi);
        const int thumbY = tr.bottom - fillH;
        RECT thumbRc = {cx - thumbW / 2, thumbY - thumbH / 2, cx + thumbW / 2, thumbY + thumbH / 2};
        HBRUSH thumbBr = CreateSolidBrush(RGB(0x1F, 0x1F, 0x1F));
        FillRect(memDc, &thumbRc, thumbBr);
        DeleteObject(thumbBr);
    } else {
        // Light-themed Windows 8.1 TouchMenu (Notifications / Power / Keyboard)
        for (int i = 0; i < static_cast<int>(g_popup.menuItems.size()); ++i) {
            const auto& it = g_popup.menuItems[static_cast<size_t>(i)];
            const bool hov = (i == g_popup.hoverIndex);
            const bool prs = (i == g_popup.pressedIndex);
            const bool foc = (i == g_popup.focusIndex);
            if (prs || hov) {
                HBRUSH rowBr = CreateSolidBrush(prs ? RGB(0xCC, 0xCC, 0xCC) : RGB(0xE5, 0xE5, 0xE5));
                FillRect(memDc, &it.rc, rowBr);
                DeleteObject(rowBr);
            }
            if (foc) {
                HBRUSH fBr = CreateSolidBrush(RGB(0x00, 0x00, 0x00));
                FrameRect(memDc, &it.rc, fBr);
                DeleteObject(fBr);
            }

            int textLeft = it.rc.left + ScaleDip(16, dpi);
            int textRight = it.rc.right - ScaleDip(16, dpi);
            if (it.isChecked) {
                RECT chkRc = {textRight - ScaleDip(20, dpi), it.rc.top, textRight, it.rc.bottom};
                SelectObject(memDc, g_flyout.fontGlyph12);
                SetTextColor(memDc, RGB(0x00, 0x00, 0x00));
                std::wstring chk = GetGlyph(g_flyout.useMdl2, L"\uE73E", L"*");
                DrawTextW(memDc, chk.c_str(), -1, &chkRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                textRight -= ScaleDip(24, dpi);
            }
            RECT tRc = {textLeft, it.rc.top, textRight, it.rc.bottom};
            SelectObject(memDc, g_flyout.fontNormal11);
            SetTextColor(memDc, RGB(0x00, 0x00, 0x00));
            DrawTextW(memDc, it.title.c_str(), -1, &tRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        }
    }

    BitBlt(hdc, 0, 0, w, h, memDc, 0, 0, SRCCOPY);
    SelectObject(memDc, oldBmp);
    DeleteObject(memBmp);
    DeleteDC(memDc);
    EndPaint(hwnd, &ps);
}

void ExecutePopupMenuItem(int idx) {
    if (idx < 0 || idx >= static_cast<int>(g_popup.menuItems.size())) {
        return;
    }
    const InteractiveItem item = g_popup.menuItems[static_cast<size_t>(idx)];
    switch (item.action) {
        case ActionKind::SetNotificationsHide:
            SetNotificationsEnabled(item.paramInt == 0, item.paramInt);
            CloseRestoredPopup();
            RefreshFlyoutData();
            RebuildFlyoutLayout();
            if (g_flyout.hwnd) {
                InvalidateRect(g_flyout.hwnd, nullptr, FALSE);
                SetForegroundWindow(g_flyout.hwnd);
            }
            break;

        case ActionKind::PowerAction:
            CloseRestoredFlyout();
            ExecutePowerAction(item.paramInt);
            break;

        case ActionKind::SwitchKeyboardLayout: {
            HWND target = g_flyout.appCtx.targetHwnd;
            HKL hkl = item.paramHkl;
            CloseRestoredFlyout();
            if (hkl) {
                ActivateKeyboardLayout(hkl, KLF_SETFORPROCESS);
                if (target && IsWindow(target)) {
                    SetForegroundWindow(target);
                    PostMessageW(target, WM_INPUTLANGCHANGEREQUEST, 0, reinterpret_cast<LPARAM>(hkl));
                }
            }
            break;
        }

        case ActionKind::LaunchUri:
            CloseRestoredFlyout();
            LaunchShellTarget(item.paramStr1.c_str());
            break;

        default:
            break;
    }
}

LRESULT CALLBACK PopupWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT:
            PaintRestoredPopup(hwnd);
            return 0;

        case WM_ACTIVATE:
            if (LOWORD(wParam) == WA_INACTIVE) {
                HWND other = reinterpret_cast<HWND>(lParam);
                CloseRestoredPopup();
                // If user clicked outside BOTH the popup and the Settings pane, dismiss Settings too
                if (other != g_flyout.hwnd) {
                    CloseRestoredFlyout();
                }
                return 0;
            }
            break;

        case WM_MOUSEMOVE: {
            POINT pt{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            if (g_popup.draggingSlider) {
                UpdatePopupSliderFromY(pt.y);
                return 0;
            }
            TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd, 0};
            TrackMouseEvent(&tme);
            if (g_popup.kind == PopupKind::VolumeSlider || g_popup.kind == PopupKind::BrightnessSlider) {
                const bool hov = (PtInRect(&g_popup.topButtonRect, pt) != FALSE);
                if (hov != g_popup.topBtnHover) {
                    g_popup.topBtnHover = hov;
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
            } else {
                int hit = -1;
                for (int i = 0; i < static_cast<int>(g_popup.menuItems.size()); ++i) {
                    if (PtInRect(&g_popup.menuItems[static_cast<size_t>(i)].rc, pt)) {
                        hit = i;
                        break;
                    }
                }
                if (hit != g_popup.hoverIndex) {
                    g_popup.hoverIndex = hit;
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
            }
            return 0;
        }

        case WM_MOUSELEAVE:
            g_popup.topBtnHover = false;
            g_popup.hoverIndex = -1;
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;

        case WM_LBUTTONDOWN: {
            POINT pt{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            if (g_popup.kind == PopupKind::VolumeSlider || g_popup.kind == PopupKind::BrightnessSlider) {
                if (PtInRect(&g_popup.sliderTrackRect, pt)) {
                    g_popup.draggingSlider = true;
                    SetCapture(hwnd);
                    UpdatePopupSliderFromY(pt.y);
                    return 0;
                }
                if (g_popup.kind == PopupKind::VolumeSlider && PtInRect(&g_popup.topButtonRect, pt)) {
                    g_popup.topBtnPressed = true;
                    InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                }
            } else {
                g_popup.pressedIndex = -1;
                for (int i = 0; i < static_cast<int>(g_popup.menuItems.size()); ++i) {
                    if (PtInRect(&g_popup.menuItems[static_cast<size_t>(i)].rc, pt)) {
                        g_popup.pressedIndex = i;
                        InvalidateRect(hwnd, nullptr, FALSE);
                        break;
                    }
                }
            }
            return 0;
        }

        case WM_LBUTTONUP: {
            if (g_popup.draggingSlider) {
                g_popup.draggingSlider = false;
                ReleaseCapture();
                return 0;
            }
            POINT pt{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            if (g_popup.kind == PopupKind::VolumeSlider && g_popup.topBtnPressed) {
                g_popup.topBtnPressed = false;
                if (PtInRect(&g_popup.topButtonRect, pt)) {
                    g_flyout.volumeMuted = !g_flyout.volumeMuted;
                    SetMasterAudioMute(g_flyout.volumeMuted);
                    RebuildFlyoutLayout();
                    if (g_flyout.hwnd) InvalidateRect(g_flyout.hwnd, nullptr, FALSE);
                }
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }
            const int pressed = g_popup.pressedIndex;
            g_popup.pressedIndex = -1;
            InvalidateRect(hwnd, nullptr, FALSE);
            if (pressed >= 0 && pressed < static_cast<int>(g_popup.menuItems.size()) &&
                PtInRect(&g_popup.menuItems[static_cast<size_t>(pressed)].rc, pt)) {
                ExecutePopupMenuItem(pressed);
            }
            return 0;
        }

        case WM_MOUSEWHEEL: {
            if (g_popup.kind == PopupKind::VolumeSlider || g_popup.kind == PopupKind::BrightnessSlider) {
                const int d = GET_WHEEL_DELTA_WPARAM(wParam);
                AdjustPopupSliderByDelta(d > 0 ? 5 : -5);
                return 0;
            }
            break;
        }

        case WM_KEYDOWN: {
            const UINT vk = static_cast<UINT>(wParam);
            if (vk == VK_ESCAPE) {
                HWND parent = g_flyout.hwnd;
                CloseRestoredPopup();
                if (parent && IsWindow(parent)) SetForegroundWindow(parent);
                return 0;
            }
            if (g_popup.kind == PopupKind::VolumeSlider || g_popup.kind == PopupKind::BrightnessSlider) {
                if (vk == VK_UP || vk == VK_RIGHT) { AdjustPopupSliderByDelta(2); return 0; }
                if (vk == VK_DOWN || vk == VK_LEFT) { AdjustPopupSliderByDelta(-2); return 0; }
                if (vk == VK_PRIOR) { AdjustPopupSliderByDelta(10); return 0; }
                if (vk == VK_NEXT) { AdjustPopupSliderByDelta(-10); return 0; }
                if (vk == 'M' && g_popup.kind == PopupKind::VolumeSlider) {
                    g_flyout.volumeMuted = !g_flyout.volumeMuted;
                    SetMasterAudioMute(g_flyout.volumeMuted);
                    RebuildFlyoutLayout();
                    if (g_flyout.hwnd) InvalidateRect(g_flyout.hwnd, nullptr, FALSE);
                    InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                }
            } else if (!g_popup.menuItems.empty()) {
                const int count = static_cast<int>(g_popup.menuItems.size());
                if (vk == VK_DOWN || vk == VK_TAB) {
                    g_popup.focusIndex = (g_popup.focusIndex + 1) % count;
                    InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                }
                if (vk == VK_UP) {
                    g_popup.focusIndex = (g_popup.focusIndex <= 0) ? count - 1 : g_popup.focusIndex - 1;
                    InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                }
                if (vk == VK_RETURN || vk == VK_SPACE) {
                    if (g_popup.focusIndex >= 0) ExecutePopupMenuItem(g_popup.focusIndex);
                    return 0;
                }
            }
            break;
        }

        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void ShowAnchoredPopup(PopupKind kind, const RECT& tileClientRect) {
    if (g_popup.hwnd && IsWindow(g_popup.hwnd) && g_popup.kind == kind) {
        CloseRestoredPopup();
        return;
    }
    CloseRestoredPopup();
    if (!g_flyout.hwnd || !IsWindow(g_flyout.hwnd)) {
        return;
    }

    const UINT dpi = g_flyout.dpi;
    g_popup.kind = kind;
    RECT tileScr = tileClientRect;
    MapWindowPoints(g_flyout.hwnd, nullptr, reinterpret_cast<LPPOINT>(&tileScr), 2);
    g_popup.anchorTileScreen = tileScr;

    if (kind == PopupKind::VolumeSlider || kind == PopupKind::BrightnessSlider) {
        // Exact UIFILE 5704 vol_brt_flyout: 66rp wide, 10rp padding, 46x34 button, 10rp gap, 1rp div, 175rp slider
        const int pad = ScaleDip(10, dpi);
        const int btnW = ScaleDip(46, dpi);
        const int btnH = ScaleDip(34, dpi);
        const int btnGap = ScaleDip(10, dpi);
        const int divH = std::max(1, ScaleDip(1, dpi));
        const int sliderH = ScaleDip(175, dpi);
        const int sliderPad = ScaleDip(5, dpi);

        g_popup.widthPx = ScaleDip(66, dpi);
        g_popup.heightPx = pad + btnH + btnGap + divH + sliderPad + sliderH + sliderPad + pad;

        const int btnLeft = (g_popup.widthPx - btnW) / 2;
        g_popup.topButtonRect = {btnLeft, pad, btnLeft + btnW, pad + btnH};
        const int divY = pad + btnH + btnGap;
        g_popup.dividerRect = {pad + ScaleDip(6, dpi), divY, g_popup.widthPx - pad - ScaleDip(6, dpi), divY + divH};
        const int trackTop = divY + divH + sliderPad;
        g_popup.sliderTrackRect = {pad, trackTop, g_popup.widthPx - pad, trackTop + sliderH};
    } else {
        g_popup.menuItems.clear();
        const int rowH = ScaleDip(40, dpi);
        const int padV = ScaleDip(6, dpi);
        int y = padV;
        int w = ScaleDip(210, dpi);

        auto addMenu = [&](ActionKind act, const std::wstring& title, int pInt = 0,
                           const std::wstring& p1 = L"", HKL hkl = nullptr, bool checked = false) {
            InteractiveItem it;
            it.rc = {ScaleDip(2, dpi), y, w - ScaleDip(2, dpi), y + rowH};
            it.action = act;
            it.title = title;
            it.paramInt = pInt;
            it.paramStr1 = p1;
            it.paramHkl = hkl;
            it.isChecked = checked;
            g_popup.menuItems.push_back(std::move(it));
            y += rowH;
        };

        if (kind == PopupKind::NotificationsMenu) {
            if (!g_flyout.notificationsEnabled) {
                addMenu(ActionKind::SetNotificationsHide, L"Turn on notifications", 0);
            }
            addMenu(ActionKind::SetNotificationsHide, L"Hide for 1 hour", 1, L"", nullptr,
                    !g_flyout.notificationsEnabled && g_notificationsHideHours == 1);
            addMenu(ActionKind::SetNotificationsHide, L"Hide for 3 hours", 3, L"", nullptr,
                    !g_flyout.notificationsEnabled && g_notificationsHideHours == 3);
            addMenu(ActionKind::SetNotificationsHide, L"Hide for 8 hours", 8, L"", nullptr,
                    !g_flyout.notificationsEnabled && g_notificationsHideHours == 8);
        } else if (kind == PopupKind::PowerMenu) {
            w = ScaleDip(168, dpi);
            if (g_flyout.powerCaps.canSleep) {
                addMenu(ActionKind::PowerAction, L"Sleep", 0);
            }
            if (g_flyout.powerCaps.canHibernate) {
                addMenu(ActionKind::PowerAction, L"Hibernate", 1);
            }
            addMenu(ActionKind::PowerAction, L"Shut down", 2);
            addMenu(ActionKind::PowerAction, L"Restart", 3);
            for (auto& it : g_popup.menuItems) it.rc.right = w - ScaleDip(2, dpi);
        } else if (kind == PopupKind::KeyboardMenu) {
            w = ScaleDip(260, dpi);
            for (const auto& kb : g_flyout.kbLayouts) {
                addMenu(ActionKind::SwitchKeyboardLayout, kb.shortCode + L"   " + kb.displayName,
                        0, L"", kb.hkl, kb.active);
            }
            addMenu(ActionKind::LaunchUri, L"Language preferences", 0, L"ms-settings:regionlanguage");
            for (auto& it : g_popup.menuItems) it.rc.right = w - ScaleDip(2, dpi);
        }

        g_popup.widthPx = w;
        g_popup.heightPx = y + padV;
    }

    // Position centered directly above the clicked six-pack tile, clamped to monitor bounds
    const int tileCenterX = (tileScr.left + tileScr.right) / 2;
    int px = tileCenterX - g_popup.widthPx / 2;
    int py = tileScr.top - g_popup.heightPx - ScaleDip(6, dpi);
    px = std::clamp(px, static_cast<int>(g_flyout.monitorRect.left + ScaleDip(8, dpi)),
                    static_cast<int>(g_flyout.monitorRect.right - g_popup.widthPx - ScaleDip(8, dpi)));
    py = std::max(py, static_cast<int>(g_flyout.monitorRect.top + ScaleDip(8, dpi)));

    g_popup.hwnd = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        kPopupClassName,
        L"CharmPopup",
        WS_POPUP,
        px, py, g_popup.widthPx, g_popup.heightPx,
        g_flyout.hwnd,
        nullptr,
        GetModInstance(),
        nullptr);
    if (g_popup.hwnd) {
        ShowWindow(g_popup.hwnd, SW_SHOW);
        SetForegroundWindow(g_popup.hwnd);
    }
}

void CloseRestoredFlyout() {
    CloseRestoredPopup();
    if (g_flyout.hwnd && IsWindow(g_flyout.hwnd)) {
        KillTimer(g_flyout.hwnd, kTimerFlyoutAnim);
        DestroyWindow(g_flyout.hwnd);
    }
    g_flyout.hwnd = nullptr;
    g_flyout.kind = FlyoutKind::None;
    g_flyout.devView = DevicesSubView::Main;
    g_flyout.animating = false;
    g_flyout.items.clear();
    g_flyout.DestroyFonts();
}

void PaintRestoredFlyout(HWND hwnd) {
    PAINTSTRUCT ps{};
    HDC hdc = BeginPaint(hwnd, &ps);
    if (!hdc) return;

    RECT rc{};
    GetClientRect(hwnd, &rc);
    const int w = rc.right - rc.left;
    const int h = rc.bottom - rc.top;
    const UINT dpi = g_flyout.dpi;

    HDC memDc = CreateCompatibleDC(hdc);
    HBITMAP memBmp = CreateCompatibleBitmap(hdc, w, h);
    HGDIOBJ oldBmp = SelectObject(memDc, memBmp);

    HBRUSH bgBrush = CreateSolidBrush(g_flyout.palette.bg);
    FillRect(memDc, &rc, bgBrush);
    DeleteObject(bgBrush);

    RECT borderRc = {0, 0, std::max(1, ScaleDip(1, dpi)), h};
    HBRUSH borderBrush = CreateSolidBrush(g_flyout.palette.border);
    FillRect(memDc, &borderRc, borderBrush);
    DeleteObject(borderBrush);

    SetBkMode(memDc, TRANSPARENT);
    const COLORREF textWhite = RGB(0xFF, 0xFF, 0xFF);
    const COLORREF textMuted = RGB(0xB8, 0xB8, 0xB8);
    const COLORREF textDisabled = RGB(0x88, 0x88, 0x88);

    // Header title
    std::wstring headerTitle = (g_flyout.kind == FlyoutKind::Settings) ? L"Settings" : L"Devices";
    if (g_flyout.kind == FlyoutKind::Devices) {
        switch (g_flyout.devView) {
            case DevicesSubView::Play:    headerTitle = L"Play"; break;
            case DevicesSubView::Print:   headerTitle = L"Print"; break;
            case DevicesSubView::Project: headerTitle = L"Second screen"; break;
            default: break;
        }
    }

    const bool hasBack = (g_flyout.kind == FlyoutKind::Devices && g_flyout.devView != DevicesSubView::Main);
    const int titleLeft = hasBack ? ScaleDip(74, dpi) : ScaleDip(40, dpi);
    RECT titleRc = {titleLeft, ScaleDip(26, dpi), w - ScaleDip(24, dpi), ScaleDip(70, dpi)};
    SelectObject(memDc, g_flyout.fontHeader);
    SetTextColor(memDc, textWhite);
    DrawTextW(memDc, headerTitle.c_str(), -1, &titleRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    // App / Desktop header (UIFILE 5601 eApplicationInfoSection: x=40rp, no icon)
    if (g_flyout.kind == FlyoutKind::Settings ||
        (g_flyout.kind == FlyoutKind::Devices && g_flyout.devView == DevicesSubView::Main)) {
        RECT appRc = {ScaleDip(40, dpi), ScaleDip(82, dpi), w - ScaleDip(40, dpi), ScaleDip(106, dpi)};
        SelectObject(memDc, g_flyout.fontNormal11);
        SetTextColor(memDc, textWhite);
        DrawTextW(memDc, g_flyout.appCtx.displayName.c_str(), -1, &appRc,
                  DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        if (!g_flyout.appCtx.publisher.empty()) {
            RECT pubRc = {ScaleDip(40, dpi), ScaleDip(106, dpi), w - ScaleDip(40, dpi), ScaleDip(126, dpi)};
            SelectObject(memDc, g_flyout.fontWidgetText);
            SetTextColor(memDc, textMuted);
            DrawTextW(memDc, g_flyout.appCtx.publisher.c_str(), -1, &pubRc,
                      DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        }
    }

    // Settings bottom eSystemPane 1rp divider (UIFILE 5601: rect(40rp, 0rp, 40rp, 0rp))
    if (g_flyout.kind == FlyoutKind::Settings) {
        const int sysPaneTop = h - ScaleDip(283, dpi);
        RECT divRc = {ScaleDip(40, dpi), sysPaneTop, w - ScaleDip(40, dpi), sysPaneTop + std::max(1, ScaleDip(1, dpi))};
        HBRUSH divBrush = CreateSolidBrush(g_flyout.palette.divider);
        FillRect(memDc, &divRc, divBrush);
        DeleteObject(divBrush);
    }

    // Draw interactive items
    for (int i = 0; i < static_cast<int>(g_flyout.items.size()); ++i) {
        const auto& it = g_flyout.items[static_cast<size_t>(i)];
        const bool hovered = (i == g_flyout.hoverIndex) && !it.disabled;
        const bool pressed = (i == g_flyout.pressedIndex) && !it.disabled;
        const bool focused = (i == g_flyout.focusIndex) && !it.disabled;

        if (pressed || hovered || it.isChecked) {
            COLORREF fill = pressed ? g_flyout.palette.press
                                    : (hovered ? g_flyout.palette.hover : g_flyout.palette.activeRow);
            HBRUSH hBr = CreateSolidBrush(fill);
            FillRect(memDc, &it.rc, hBr);
            DeleteObject(hBr);
        }
        if (focused) {
            HBRUSH fBr = CreateSolidBrush(RGB(0xFF, 0xFF, 0xFF));
            FrameRect(memDc, &it.rc, fBr);
            DeleteObject(fBr);
        }

        if (it.action == ActionKind::BackToMain) {
            HPEN pen = CreatePen(PS_SOLID, ScaleDip(2, dpi), textWhite);
            HGDIOBJ oldPen = SelectObject(memDc, pen);
            HGDIOBJ oldBr = SelectObject(memDc, GetStockObject(HOLLOW_BRUSH));
            Ellipse(memDc, it.rc.left + 2, it.rc.top + 2, it.rc.right - 2, it.rc.bottom - 2);
            SelectObject(memDc, oldBr);
            SelectObject(memDc, oldPen);
            DeleteObject(pen);

            SelectObject(memDc, g_flyout.fontGlyph12);
            SetTextColor(memDc, textWhite);
            RECT gRc = it.rc;
            DrawTextW(memDc, it.glyph.c_str(), -1, &gRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            continue;
        }

        if (it.isTile) {
            // Exact IMMERSIVESETTINGSSTYLES clSettingsWidget:
            // top padding 15rp, 32rp icon box, 5rp margin, 9pt Segoe UI text
            const int iconTop = it.rc.top + ScaleDip(15, dpi);
            const int iconH = ScaleDip(32, dpi);
            RECT gRc = {it.rc.left, iconTop, it.rc.right, iconTop + iconH};
            SelectObject(memDc, it.isKeyboardTile ? g_flyout.fontLangCode : g_flyout.fontGlyph20);
            SetTextColor(memDc, it.disabled ? textDisabled : textWhite);
            DrawTextW(memDc, it.glyph.c_str(), -1, &gRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

            RECT tRc = {it.rc.left + ScaleDip(2, dpi), iconTop + iconH + ScaleDip(5, dpi),
                        it.rc.right - ScaleDip(2, dpi), it.rc.bottom - ScaleDip(4, dpi)};
            SelectObject(memDc, g_flyout.fontWidgetText);
            SetTextColor(memDc, it.disabled ? textDisabled : textWhite);
            DrawTextW(memDc, it.title.c_str(), -1, &tRc, DT_CENTER | DT_TOP | DT_WORDBREAK | DT_END_ELLIPSIS);
            continue;
        }

        // Standard row item (clSettingsButton / Devices SystemButton: 40rp left/right padding)
        int textLeft = it.rc.left + ScaleDip(40, dpi);
        if (!it.glyph.empty()) {
            const int iconW = ScaleDip(36, dpi);
            RECT gRc = {textLeft, it.rc.top, textLeft + iconW, it.rc.bottom};
            SelectObject(memDc, g_flyout.fontGlyph16);
            SetTextColor(memDc, it.disabled ? textDisabled : textWhite);
            DrawTextW(memDc, it.glyph.c_str(), -1, &gRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            textLeft += iconW + ScaleDip(8, dpi);
        }

        int textRight = it.rc.right - ScaleDip(40, dpi);
        if (it.isChecked) {
            RECT chkRc = {textRight - ScaleDip(22, dpi), it.rc.top, textRight, it.rc.bottom};
            SelectObject(memDc, g_flyout.fontGlyph12);
            SetTextColor(memDc, textWhite);
            std::wstring chk = GetGlyph(g_flyout.useMdl2, L"\uE73E", L"*");
            DrawTextW(memDc, chk.c_str(), -1, &chkRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            textRight -= ScaleDip(26, dpi);
        }

        if (it.subtitle.empty()) {
            RECT tRc = {textLeft, it.rc.top, textRight, it.rc.bottom};
            SelectObject(memDc, g_flyout.fontSemilight11);
            SetTextColor(memDc, it.disabled ? textDisabled : textWhite);
            DrawTextW(memDc, it.title.c_str(), -1, &tRc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        } else {
            const int mid = (it.rc.top + it.rc.bottom) / 2;
            RECT tRc = {textLeft, it.rc.top + ScaleDip(6, dpi), textRight, mid + ScaleDip(2, dpi)};
            RECT sRc = {textLeft, mid, textRight, it.rc.bottom - ScaleDip(6, dpi)};
            SelectObject(memDc, g_flyout.fontSemilight11);
            SetTextColor(memDc, it.disabled ? textDisabled : textWhite);
            DrawTextW(memDc, it.title.c_str(), -1, &tRc, DT_LEFT | DT_BOTTOM | DT_SINGLELINE | DT_END_ELLIPSIS);
            SelectObject(memDc, g_flyout.fontWidgetText);
            SetTextColor(memDc, it.disabled ? textDisabled : textMuted);
            DrawTextW(memDc, it.subtitle.c_str(), -1, &sRc, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS);
        }
    }

    BitBlt(hdc, 0, 0, w, h, memDc, 0, 0, SRCCOPY);
    SelectObject(memDc, oldBmp);
    DeleteObject(memBmp);
    DeleteDC(memDc);
    EndPaint(hwnd, &ps);
}

void ExecuteFlyoutItem(int idx) {
    if (idx < 0 || idx >= static_cast<int>(g_flyout.items.size())) return;
    const InteractiveItem item = g_flyout.items[static_cast<size_t>(idx)];
    if (item.disabled || item.action == ActionKind::None) return;

    switch (item.action) {
        case ActionKind::BackToMain:
            g_flyout.devView = DevicesSubView::Main;
            RefreshFlyoutData();
            RebuildFlyoutLayout();
            InvalidateRect(g_flyout.hwnd, nullptr, FALSE);
            break;

        case ActionKind::LaunchUri:
            CloseRestoredFlyout();
            LaunchShellTarget(item.paramStr1.c_str());
            break;

        case ActionKind::LaunchExe:
            CloseRestoredFlyout();
            LaunchShellTarget(item.paramStr1.c_str(),
                              item.paramStr2.empty() ? nullptr : item.paramStr2.c_str());
            break;

        case ActionKind::NativeAppSettings: {
            HWND target = g_flyout.appCtx.targetHwnd;
            CloseRestoredFlyout();
            if (target && IsWindow(target)) SetForegroundWindow(target);
            ShowNativeSettingsPane();
            break;
        }

        case ActionKind::SixPackNetwork:
            CloseRestoredFlyout();
            if (!LaunchShellTarget(L"ms-availablenetworks:")) {
                LaunchShellTarget(L"ms-settings:network");
            }
            break;

        case ActionKind::SixPackVolume:
            RefreshFlyoutData();
            ShowAnchoredPopup(PopupKind::VolumeSlider, item.rc);
            break;

        case ActionKind::SixPackBrightness:
            RefreshFlyoutData();
            ShowAnchoredPopup(PopupKind::BrightnessSlider, item.rc);
            break;

        case ActionKind::SixPackNotifications:
            RefreshFlyoutData();
            ShowAnchoredPopup(PopupKind::NotificationsMenu, item.rc);
            break;

        case ActionKind::SixPackPower:
            RefreshFlyoutData();
            ShowAnchoredPopup(PopupKind::PowerMenu, item.rc);
            break;

        case ActionKind::SixPackKeyboard:
            RefreshFlyoutData();
            ShowAnchoredPopup(PopupKind::KeyboardMenu, item.rc);
            break;

        case ActionKind::OpenDevicesPlay:
            g_flyout.devView = DevicesSubView::Play;
            RefreshFlyoutData();
            RebuildFlyoutLayout();
            InvalidateRect(g_flyout.hwnd, nullptr, FALSE);
            break;

        case ActionKind::OpenDevicesPrint:
            g_flyout.devView = DevicesSubView::Print;
            RefreshFlyoutData();
            RebuildFlyoutLayout();
            InvalidateRect(g_flyout.hwnd, nullptr, FALSE);
            break;

        case ActionKind::OpenDevicesProject:
            g_flyout.devView = DevicesSubView::Project;
            RefreshFlyoutData();
            RebuildFlyoutLayout();
            InvalidateRect(g_flyout.hwnd, nullptr, FALSE);
            break;

        case ActionKind::ProjectSwitch:
            CloseRestoredFlyout();
            LaunchShellTarget(L"DisplaySwitch.exe", item.paramStr1.c_str());
            break;

        case ActionKind::OpenPrinterQueue: {
            const std::wstring params = L"printui.dll,PrintUIEntry /o /n \"" + item.paramStr1 + L"\"";
            CloseRestoredFlyout();
            LaunchShellTarget(L"rundll32.exe", params.c_str());
            break;
        }

        case ActionKind::PrintActiveWindow: {
            HWND target = g_flyout.appCtx.targetHwnd;
            CloseRestoredFlyout();
            if (target && IsWindow(target)) {
                SetForegroundWindow(target);
                INPUT inputs[4]{};
                inputs[0].type = INPUT_KEYBOARD;
                inputs[0].ki.wVk = VK_CONTROL;
                inputs[1].type = INPUT_KEYBOARD;
                inputs[1].ki.wVk = 'P';
                inputs[2].type = INPUT_KEYBOARD;
                inputs[2].ki.wVk = 'P';
                inputs[2].ki.dwFlags = KEYEVENTF_KEYUP;
                inputs[3].type = INPUT_KEYBOARD;
                inputs[3].ki.wVk = VK_CONTROL;
                inputs[3].ki.dwFlags = KEYEVENTF_KEYUP;
                SendInput(4, inputs, sizeof(INPUT));
            }
            break;
        }

        default:
            break;
    }
}

int HitTestFlyoutItem(POINT pt) {
    for (int i = 0; i < static_cast<int>(g_flyout.items.size()); ++i) {
        if (PtInRect(&g_flyout.items[static_cast<size_t>(i)].rc, pt)) return i;
    }
    return -1;
}

LRESULT CALLBACK FlyoutWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT:
            PaintRestoredFlyout(hwnd);
            return 0;

        case WM_TIMER:
            if (wParam == kTimerFlyoutAnim && g_flyout.animating) {
                const DWORD elapsed = GetTickCount() - g_flyout.animStartTick;
                double t = std::min(1.0, static_cast<double>(elapsed) / std::max(1, g_flyout.animDurationMs));
                const double eased = 1.0 - std::pow(1.0 - t, 3.0);
                const int targetX = g_flyout.monitorRect.right - g_flyout.widthPx;
                const int startX = g_flyout.monitorRect.right;
                const int curX = startX + static_cast<int>(std::lround((targetX - startX) * eased));
                SetWindowPos(hwnd, HWND_TOPMOST, curX, g_flyout.monitorRect.top,
                             g_flyout.widthPx, g_flyout.heightPx,
                             SWP_NOACTIVATE | SWP_NOOWNERZORDER);
                if (t >= 1.0) {
                    g_flyout.animating = false;
                    KillTimer(hwnd, kTimerFlyoutAnim);
                }
                return 0;
            }
            break;

        case WM_ACTIVATE:
            if (LOWORD(wParam) == WA_INACTIVE) {
                HWND other = reinterpret_cast<HWND>(lParam);
                // Keep Settings pane open while its own floating light popup is active
                if (g_popup.hwnd && other == g_popup.hwnd) {
                    return 0;
                }
                CloseRestoredFlyout();
                return 0;
            }
            break;

        case WM_MOUSEMOVE: {
            POINT pt{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            TRACKMOUSEEVENT tme{sizeof(tme), TME_LEAVE, hwnd, 0};
            TrackMouseEvent(&tme);
            const int hit = HitTestFlyoutItem(pt);
            if (hit != g_flyout.hoverIndex) {
                g_flyout.hoverIndex = hit;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }

        case WM_MOUSELEAVE:
            if (g_flyout.hoverIndex != -1) {
                g_flyout.hoverIndex = -1;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;

        case WM_LBUTTONDOWN: {
            POINT pt{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            g_flyout.pressedIndex = HitTestFlyoutItem(pt);
            if (g_flyout.pressedIndex >= 0) {
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }

        case WM_LBUTTONUP: {
            POINT pt{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            const int hit = HitTestFlyoutItem(pt);
            const int pressed = g_flyout.pressedIndex;
            g_flyout.pressedIndex = -1;
            InvalidateRect(hwnd, nullptr, FALSE);
            if (hit >= 0 && hit == pressed) {
                ExecuteFlyoutItem(hit);
            }
            return 0;
        }

        case WM_KEYDOWN: {
            const UINT vk = static_cast<UINT>(wParam);
            if (vk == VK_ESCAPE) {
                if (g_flyout.kind == FlyoutKind::Devices && g_flyout.devView != DevicesSubView::Main) {
                    g_flyout.devView = DevicesSubView::Main;
                    RefreshFlyoutData();
                    RebuildFlyoutLayout();
                    InvalidateRect(hwnd, nullptr, FALSE);
                } else {
                    CloseRestoredFlyout();
                }
                return 0;
            }
            if (vk == VK_TAB || vk == VK_DOWN || vk == VK_RIGHT) {
                if (!g_flyout.items.empty()) {
                    const int count = static_cast<int>(g_flyout.items.size());
                    const bool reverse = (vk == VK_TAB && (GetKeyState(VK_SHIFT) & 0x8000) != 0);
                    int next = g_flyout.focusIndex;
                    for (int step = 0; step < count; ++step) {
                        next = reverse ? ((next <= 0) ? count - 1 : next - 1) : ((next + 1) % count);
                        if (!g_flyout.items[static_cast<size_t>(next)].disabled) {
                            g_flyout.focusIndex = next;
                            InvalidateRect(hwnd, nullptr, FALSE);
                            break;
                        }
                    }
                }
                return 0;
            }
            if (vk == VK_UP || vk == VK_LEFT) {
                if (!g_flyout.items.empty()) {
                    const int count = static_cast<int>(g_flyout.items.size());
                    int next = g_flyout.focusIndex;
                    for (int step = 0; step < count; ++step) {
                        next = (next <= 0) ? count - 1 : next - 1;
                        if (!g_flyout.items[static_cast<size_t>(next)].disabled) {
                            g_flyout.focusIndex = next;
                            InvalidateRect(hwnd, nullptr, FALSE);
                            break;
                        }
                    }
                }
                return 0;
            }
            if (vk == VK_RETURN || vk == VK_SPACE) {
                if (g_flyout.focusIndex >= 0) ExecuteFlyoutItem(g_flyout.focusIndex);
                return 0;
            }
            break;
        }

        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

bool ShowRestoredFlyout(FlyoutKind kind, const CharmSettings& settings) {
    if (g_flyout.hwnd && IsWindow(g_flyout.hwnd) && g_flyout.kind == kind) {
        CloseRestoredFlyout();
        return true;
    }
    CloseRestoredFlyout();

    HWND fg = GetForegroundWindow();
    if (fg && fg != g_hostHwnd.load(std::memory_order_acquire)) {
        g_lastForegroundWindow = fg;
    }
    g_flyout.appCtx = CaptureAppContext(g_lastForegroundWindow);

    g_flyout.kind = kind;
    g_flyout.devView = DevicesSubView::Main;
    g_flyout.hMon = ResolveTargetMonitor();
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(g_flyout.hMon, &mi)) {
        mi.rcMonitor = {0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
    }
    g_flyout.monitorRect = mi.rcMonitor;
    g_flyout.dpi = GetMonitorDpi(g_flyout.hMon);
    g_flyout.widthPx = ScaleDip(kFlyoutWidthDip, g_flyout.dpi);
    g_flyout.heightPx = mi.rcMonitor.bottom - mi.rcMonitor.top;
    g_flyout.palette = QueryCharmPalette(settings.accentTheme);

    g_flyout.CreateFonts();
    RefreshFlyoutData();
    RebuildFlyoutLayout();

    BOOL sysAnim = TRUE;
    SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &sysAnim, 0);
    const bool doAnim = settings.animateSlide && (sysAnim != FALSE);
    const int finalX = mi.rcMonitor.right - g_flyout.widthPx;
    const int initialX = doAnim ? mi.rcMonitor.right : finalX;

    g_flyout.hwnd = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        kFlyoutClassName,
        (kind == FlyoutKind::Settings) ? L"Settings" : L"Devices",
        WS_POPUP | WS_CLIPCHILDREN,
        initialX,
        mi.rcMonitor.top,
        g_flyout.widthPx,
        g_flyout.heightPx,
        nullptr,
        nullptr,
        GetModInstance(),
        nullptr);
    if (!g_flyout.hwnd) {
        ModLog(L"CreateWindowExW(Flyout) failed: %lu", GetLastError());
        CloseRestoredFlyout();
        return false;
    }

    ShowWindow(g_flyout.hwnd, SW_SHOW);
    SetForegroundWindow(g_flyout.hwnd);

    if (doAnim) {
        g_flyout.animating = true;
        g_flyout.animStartTick = GetTickCount();
        g_flyout.animDurationMs = 120;
        SetTimer(g_flyout.hwnd, kTimerFlyoutAnim, 15, nullptr);
    }
    return true;
}

// ===========================================================================
// Charm Dispatcher
// ===========================================================================

bool ShowCharm(int charmId, const CharmSettings& settings) {
    if (charmId == kCharmSettings && settings.restoredSettingsFlyout) {
        return ShowRestoredFlyout(FlyoutKind::Settings, settings);
    }
    if (charmId == kCharmDevices && settings.restoredDevicesFlyout) {
        return ShowRestoredFlyout(FlyoutKind::Devices, settings);
    }

    CloseRestoredFlyout();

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
        if (g_lastForegroundWindow && IsWindow(g_lastForegroundWindow)) {
            SetForegroundWindow(g_lastForegroundWindow);
        }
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
    if (fg && fg != hwnd && fg != g_flyout.hwnd && fg != g_popup.hwnd) {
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
            if (fg && fg != hwnd && fg != g_flyout.hwnd && fg != g_popup.hwnd) {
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
            CloseRestoredFlyout();
            UpdateTrayTooltip();
            RegisterConfiguredHotkeys(hwnd);
            return 0;

        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;

        case WM_DESTROY:
            CloseRestoredFlyout();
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

    WNDCLASSEXW fwc{};
    fwc.cbSize = sizeof(fwc);
    fwc.lpfnWndProc = FlyoutWndProc;
    fwc.hInstance = hInst;
    fwc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    fwc.lpszClassName = kFlyoutClassName;
    const ATOM flyoutAtom = RegisterClassExW(&fwc);

    WNDCLASSEXW pwc{};
    pwc.cbSize = sizeof(pwc);
    pwc.lpfnWndProc = PopupWndProc;
    pwc.hInstance = hInst;
    pwc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    pwc.lpszClassName = kPopupClassName;
    const ATOM popupAtom = RegisterClassExW(&pwc);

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

    CloseRestoredFlyout();
    if (popupAtom) UnregisterClassW(kPopupClassName, hInst);
    if (flyoutAtom) UnregisterClassW(kFlyoutClassName, hInst);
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
