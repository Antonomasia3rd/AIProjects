// ADBController product implementation overlay.
// A direct Win32 GUI for selecting and controlling ADB-over-TCP Android TVs.
//
// The application deliberately never runs `adb kill-server` or `adb start-server`.
// `adb connect` reuses the existing server and starts one only when ADB itself has
// no server yet. Every device command is scoped with `adb -s <ip>:5555` so a
// previously connected TV cannot receive a command intended for the selection.

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX

#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <dwmapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <uxtheme.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <map>
#include <functional>
#include <memory>
#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "../desktop_app_baseline.h"
#include "../named_objects.inc"
#include "../startup_shortcut.inc"
#include "../release_version.inc"

namespace
{
constexpr wchar_t kWindowClass[] = L"AIProjects.ADBController.Window";
constexpr wchar_t kControlWindowClass[] = L"AIProjects.ADBController.Control";
constexpr wchar_t kDeviceEditorClass[] = L"AIProjects.ADBController.DeviceEditor";
constexpr wchar_t kWindowTitle[] = L"ADB TV Controller";
constexpr UINT kMessageCommandCompleted = WM_APP + 31;
constexpr UINT kMessageActivateExisting = WM_APP + 32;
constexpr UINT kMessageTray = WM_APP + 33;
constexpr UINT_PTR kWorkerCompletionTimer = 1;
constexpr DWORD kAdbTimeoutMs = 30000;
constexpr size_t kMaxCapturedOutputBytes = 1024 * 1024;
constexpr wchar_t kConfigHeader[] =
    L"; ADB TV Controller settings. This file is UTF-8 with BOM.\r\n"
    L"; Add TVs under [Devices] as \"Display name\" = \"hostname[:port]\".\r\n";

enum class InstanceRequest : WPARAM
{
    Activate = 0,
    ReloadAndActivate = 1,
    Reload = 2,
    Exit = 3
};

enum ControlId
{
    IdConnect = 1001,
    IdRefreshState,
    IdDeviceList,
    IdPower,
    IdHome,
    IdBack,
    IdVolumeDown,
    IdMute,
    IdVolumeUp,
    IdScreenshot,
    IdReboot,
    IdOpenShell,
    IdDisconnectSelected,
    IdDisconnectAll,
    IdAddDevice,
    IdEditDevice,
    IdRemoveDevice,
    IdEditConfiguration,
    IdReloadConfiguration,
    IdClearOutput,
    IdMoreMenu,
    IdThemeAuto,
    IdThemeLight,
    IdThemeDark,
    IdExit,
    IdAbout,
    IdShowController,
    IdRunAtStartup,
    IdShowTrayIcon,
    IdShowMenuAsDropdown,
    IdLoggingEnabled,
    IdChooseAdbPath,
    IdEditorName = 2001,
    IdEditorHost,
    IdEditorSave,
    IdEditorNameLabel,
    IdEditorHostLabel
};

enum class ThemeMode
{
    Auto,
    Light,
    Dark
};

struct Device
{
    std::wstring name;
    std::wstring host;
    std::wstring serial;
    std::wstring status = L"Unknown";
    bool isConfigured = true;
};

struct DeviceEditorState
{
    std::wstring name;
    std::wstring host;
    bool accepted = false;
};

enum class CommandKind
{
    Connect,
    DisconnectSelected,
    DisconnectAll,
    RefreshState,
    DeviceList,
    KeyEvent,
    Reboot,
    Screenshot
};

struct ApplicationSettings
{
    std::wstring adbPath = L"adb.exe";
    ThemeMode theme = ThemeMode::Auto;
    bool runAtStartup = false;
    bool showTrayIcon = true;
    bool showMenuAsDropdown = true;
    bool loggingEnabled = true;
};

enum class CommandLineAction
{
    None,
    ListConfigured,
    DeviceList,
    Connect,
    RefreshState,
    Power,
    Home,
    Back,
    VolumeDown,
    Mute,
    VolumeUp,
    Screenshot,
    Reboot,
    Shell,
    DisconnectSelected,
    DisconnectAll
};

struct CommandLineOptions
{
    std::wstring iniPath;
    std::vector<aip::IniSetting> settings;
    std::vector<std::wstring> removedDevices;
    std::wstring target;
    CommandLineAction action = CommandLineAction::None;
    bool showHelp = false;
    bool showVersion = false;
    bool showConfig = false;
    bool showStrings = false;
    bool configureOnly = false;
    bool reload = false;
    bool exit = false;
    bool confirmed = false;
};

struct CommandRequest
{
    CommandKind kind = CommandKind::DeviceList;
    std::wstring action;
    std::wstring adbSetting;
    std::wstring executableDirectory;
    std::wstring screenshotsDirectory;
    Device device;
    std::vector<std::wstring> arguments;
};

struct CommandResult
{
    CommandKind kind = CommandKind::DeviceList;
    std::wstring action;
    std::wstring deviceSerial;
    std::wstring output;
    std::wstring screenshotPath;
    DWORD exitCode = ERROR_GEN_FAILURE;
    DWORD win32Error = ERROR_SUCCESS;
    bool launched = false;
    bool timedOut = false;
    bool outputTruncated = false;
    bool succeeded = false;
};

HINSTANCE g_instance = nullptr;
HANDLE g_instanceMutex = nullptr;
HWND g_window = nullptr;
HWND g_controlWindow = nullptr;
HWND g_deviceList = nullptr;
HWND g_statusText = nullptr;
HWND g_outputText = nullptr;
HWND g_moreButton = nullptr;
HWND g_tooltipWindow = nullptr;
HWND g_devicesHeading = nullptr;
HWND g_connectionHeading = nullptr;
HWND g_remoteHeading = nullptr;
HWND g_actionsHeading = nullptr;
HWND g_activityHeading = nullptr;
HFONT g_sectionFont = nullptr;
HFONT g_titleFont = nullptr;
HFONT g_subtitleFont = nullptr;
HFONT g_buttonFont = nullptr;
HFONT g_iconFont = nullptr;
HBRUSH g_windowBrush = nullptr;
HBRUSH g_surfaceBrush = nullptr;
HBRUSH g_controlBrush = nullptr;
std::vector<HWND> g_actionControls;
std::vector<Device> g_devices;
std::vector<Device> g_discoveredDevices;
std::vector<std::wstring> g_outputLines;
std::map<HWND, std::wstring> g_actionTooltipTexts;
std::array<RECT, 5> g_cardBounds = {};
HWND g_hoveredButton = nullptr;
std::thread g_worker;
std::mutex g_workerCompletionMutex;
std::unique_ptr<CommandResult> g_workerCompletion;
std::atomic<bool> g_cancelWorker{ false };
std::mutex g_activeProcessMutex;
HANDLE g_activeProcess = nullptr;
bool g_busy = false;
bool g_reloadRequested = false;
bool g_exitRequested = false;
bool g_existingInstanceActivated = false;
bool g_deviceEditorClassRegistered = false;
ThemeMode g_themeMode = ThemeMode::Auto;
bool g_darkMode = false;

aip::SidecarPaths g_paths;
aip::Utf8Logger g_logger;
std::unique_ptr<aip::IniConfigStore> g_config;
aip::InstanceIdentity g_instanceIdentity;
ApplicationSettings g_settings;
NOTIFYICONDATAW g_trayIcon{};
bool g_trayCreated = false;
UINT g_taskbarCreated = 0;
std::wstring g_startupError;

std::wstring UiString(const wchar_t* key, const wchar_t* fallback)
{
    if (key == nullptr || fallback == nullptr)
    {
        return fallback != nullptr ? std::wstring(fallback) : std::wstring();
    }
    if (g_paths.configPath.empty())
    {
        return fallback;
    }
    std::vector<aip::IniSectionData> stringsDoc;
    if (!aip::LoadIniDocument(g_paths.configPath, stringsDoc))
    {
        return fallback;
    }
    std::wstring value;
    if (aip::ReadIniValueFromDoc(stringsDoc, L"Strings", key, value) && !value.empty())
    {
        return value;
    }
    return fallback;
}

void ConfigureLogger();
void UpdateTrayState();
void SaveSettingAndReload(const wchar_t* key, const std::wstring& value);
void ReloadConfiguration();

const aip::IniDefaultValue kConfigDefaults[] =
{
    { L"Settings", L"AdbPath", L"adb.exe" },
    { L"Settings", L"Theme", L"Auto" },
    { L"Settings", L"RunAtStartup", L"0" },
    { L"Settings", L"ShowTrayIcon", L"1" },
    { L"Settings", L"ShowMenuAsDropdown", L"1" },
    { L"Settings", L"LoggingEnabled", L"1" },
    { L"Devices", L"TV 1", L"192.0.2.10" },
    { L"Devices", L"TV 2", L"192.0.2.11" },
    { L"Devices", L"TV 3", L"192.0.2.12" },
    { L"Devices", L"TV 4", L"192.0.2.13" },
    { L"Devices", L"TV 5", L"192.0.2.14" }
};

std::wstring GetLastErrorMessage(DWORD error)
{
    std::wstring message = aip::GetLastErrorText(error);
    if (message.empty())
    {
        message = L"Unknown Windows error";
    }
    return message;
}

void Log(const wchar_t* level, const std::wstring& text)
{
    g_logger.Write(level, text);
}

std::wstring ThemeModeText(ThemeMode mode)
{
    switch (mode)
    {
    case ThemeMode::Light: return L"Light";
    case ThemeMode::Dark: return L"Dark";
    default: return L"Auto";
    }
}

ThemeMode ParseThemeMode(const std::wstring& value)
{
    if (aip::IniEquals(aip::Trim(value), L"Light"))
    {
        return ThemeMode::Light;
    }
    if (aip::IniEquals(aip::Trim(value), L"Dark"))
    {
        return ThemeMode::Dark;
    }
    return ThemeMode::Auto;
}

bool IsWindowsAppsThemeDark()
{
    DWORD appsUseLightTheme = 1;
    DWORD size = sizeof(appsUseLightTheme);
    LONG result = RegGetValueW(
        HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"AppsUseLightTheme",
        RRF_RT_REG_DWORD,
        nullptr,
        &appsUseLightTheme,
        &size);
    return result == ERROR_SUCCESS && appsUseLightTheme == 0;
}

DWORD WindowsBuildNumber()
{
    using RtlGetVersionFn = LONG(WINAPI*)(OSVERSIONINFOW*);
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    auto rtlGetVersion = ntdll == nullptr ? nullptr :
        reinterpret_cast<RtlGetVersionFn>(GetProcAddress(ntdll, "RtlGetVersion"));
    if (rtlGetVersion == nullptr)
    {
        return 0;
    }
    OSVERSIONINFOW version = {};
    version.dwOSVersionInfoSize = sizeof(version);
    return rtlGetVersion(&version) >= 0 ? version.dwBuildNumber : 0;
}

using AllowDarkModeForWindowFn = BOOL(WINAPI*)(HWND, BOOL);
using SetPreferredAppModeFn = int(WINAPI*)(int);
using FlushMenuThemesFn = void(WINAPI*)();

AllowDarkModeForWindowFn GetAllowDarkModeForWindow()
{
    HMODULE theme = GetModuleHandleW(L"uxtheme.dll");
    return theme == nullptr ? nullptr : reinterpret_cast<AllowDarkModeForWindowFn>(GetProcAddress(theme, MAKEINTRESOURCEA(133)));
}

void ConfigurePreferredAppMode()
{
    if (WindowsBuildNumber() < 18362)
    {
        return;
    }
    HMODULE theme = GetModuleHandleW(L"uxtheme.dll");
    if (theme == nullptr)
    {
        return;
    }
    auto setPreferredAppMode = reinterpret_cast<SetPreferredAppModeFn>(GetProcAddress(theme, MAKEINTRESOURCEA(135)));
    if (setPreferredAppMode != nullptr)
    {
        // PreferredAppMode: Default=0, AllowDark=1, ForceDark=2, ForceLight=3.
        int preference = g_themeMode == ThemeMode::Dark ? 2 :
            (g_themeMode == ThemeMode::Light ? 3 : 1);
        setPreferredAppMode(preference);
    }
    auto flushMenuThemes = reinterpret_cast<FlushMenuThemesFn>(GetProcAddress(theme, MAKEINTRESOURCEA(136)));
    if (flushMenuThemes != nullptr)
    {
        flushMenuThemes();
    }
}

COLORREF WindowBackgroundColor()
{
    return g_darkMode ? RGB(32, 32, 32) : RGB(245, 245, 245);
}

COLORREF SurfaceBackgroundColor()
{
    return g_darkMode ? RGB(43, 43, 43) : RGB(255, 255, 255);
}

COLORREF ControlBackgroundColor()
{
    return g_darkMode ? RGB(54, 54, 54) : RGB(246, 246, 246);
}

COLORREF BorderColor()
{
    return g_darkMode ? RGB(73, 73, 73) : RGB(225, 225, 225);
}

COLORREF AccentColor()
{
    return g_darkMode ? RGB(96, 205, 255) : RGB(0, 103, 192);
}

COLORREF AccentPressedColor()
{
    return g_darkMode ? RGB(73, 171, 219) : RGB(0, 81, 153);
}

COLORREF DangerTextColor()
{
    return g_darkMode ? RGB(255, 153, 164) : RGB(196, 43, 28);
}

COLORREF PrimaryTextColor()
{
    return g_darkMode ? RGB(245, 245, 245) : GetSysColor(COLOR_WINDOWTEXT);
}

COLORREF MutedTextColor()
{
    return g_darkMode ? RGB(190, 190, 190) : GetSysColor(COLOR_GRAYTEXT);
}

void RecreateThemeBrushes()
{
    if (g_windowBrush != nullptr)
    {
        DeleteObject(g_windowBrush);
    }
    if (g_surfaceBrush != nullptr)
    {
        DeleteObject(g_surfaceBrush);
    }
    if (g_controlBrush != nullptr)
    {
        DeleteObject(g_controlBrush);
    }
    g_windowBrush = CreateSolidBrush(WindowBackgroundColor());
    g_surfaceBrush = CreateSolidBrush(SurfaceBackgroundColor());
    g_controlBrush = CreateSolidBrush(ControlBackgroundColor());
}

void ApplyThemeToWindow(HWND window)
{
    if (window == nullptr)
    {
        return;
    }
    if (auto allowDarkModeForWindow = GetAllowDarkModeForWindow())
    {
        allowDarkModeForWindow(window, g_darkMode ? TRUE : FALSE);
    }

    BOOL useDarkMode = g_darkMode ? TRUE : FALSE;
    HRESULT darkResult = DwmSetWindowAttribute(window, 20, &useDarkMode, sizeof(useDarkMode));
    if (FAILED(darkResult))
    {
        DwmSetWindowAttribute(window, 19, &useDarkMode, sizeof(useDarkMode));
    }
}

void ApplyThemeToControl(HWND control)
{
    if (control == nullptr)
    {
        return;
    }
    if (auto allowDarkModeForWindow = GetAllowDarkModeForWindow())
    {
        allowDarkModeForWindow(control, g_darkMode ? TRUE : FALSE);
    }
    SetWindowTheme(control, g_darkMode ? L"DarkMode_Explorer" : L"Explorer", nullptr);
}

void ApplyCurrentTheme()
{
    g_darkMode = g_themeMode == ThemeMode::Dark ||
        (g_themeMode == ThemeMode::Auto && IsWindowsAppsThemeDark());
    ConfigurePreferredAppMode();
    RecreateThemeBrushes();

    ApplyThemeToWindow(g_window);
    ApplyThemeToControl(g_deviceList);
    ApplyThemeToControl(g_outputText);
    ApplyThemeToControl(g_statusText);
    ApplyThemeToControl(g_tooltipWindow);
    for (HWND button : g_actionControls)
    {
        ApplyThemeToControl(button);
    }
    for (HWND heading : { g_devicesHeading, g_connectionHeading, g_remoteHeading, g_actionsHeading, g_activityHeading })
    {
        ApplyThemeToControl(heading);
    }

    if (g_deviceList != nullptr)
    {
        ListView_SetTextColor(g_deviceList, PrimaryTextColor());
        ListView_SetTextBkColor(g_deviceList, SurfaceBackgroundColor());
        ListView_SetBkColor(g_deviceList, SurfaceBackgroundColor());
        ApplyThemeToControl(ListView_GetHeader(g_deviceList));
    }
    if (g_outputText != nullptr)
    {
        InvalidateRect(g_outputText, nullptr, TRUE);
    }
    if (g_window != nullptr)
    {
        DrawMenuBar(g_window);
        RedrawWindow(g_window, nullptr, nullptr, RDW_ERASE | RDW_FRAME | RDW_INVALIDATE | RDW_ALLCHILDREN);
    }
}

void SetThemeMode(ThemeMode mode)
{
    SaveSettingAndReload(L"Theme", ThemeModeText(mode));
}

int ScaleForWindow(HWND window, int value)
{
    UINT dpi = window == nullptr ? 96 : GetDpiForWindow(window);
    return MulDiv(value, static_cast<int>(dpi == 0 ? 96 : dpi), 96);
}

bool UseCompactLayout(HWND window)
{
    RECT client = {};
    GetClientRect(window, &client);
    return client.bottom - client.top < ScaleForWindow(window, 790);
}

struct ContentArea
{
    int left = 0;
    int width = 1;
    int right = 1;
};

ContentArea GetContentArea(HWND window, const RECT& client, int margin)
{
    int availableWidth = std::max<int>(1, static_cast<int>(client.right - client.left) - margin * 2);
    int maximumWidth = ScaleForWindow(window, 1240);
    int width = std::min(availableWidth, maximumWidth);
    int left = client.left + (static_cast<int>(client.right - client.left) - width) / 2;
    return { left, width, left + width };
}

COLORREF BlendColors(COLORREF first, COLORREF second, int secondPercent)
{
    int firstPercent = 100 - secondPercent;
    return RGB(
        (GetRValue(first) * firstPercent + GetRValue(second) * secondPercent) / 100,
        (GetGValue(first) * firstPercent + GetGValue(second) * secondPercent) / 100,
        (GetBValue(first) * firstPercent + GetBValue(second) * secondPercent) / 100);
}

void DrawRoundedSurface(HDC dc, const RECT& bounds, COLORREF fill, COLORREF border, int radius)
{
    HBRUSH brush = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ previousBrush = SelectObject(dc, brush);
    HGDIOBJ previousPen = SelectObject(dc, pen);
    RoundRect(dc, bounds.left, bounds.top, bounds.right, bounds.bottom, radius, radius);
    SelectObject(dc, previousPen);
    SelectObject(dc, previousBrush);
    DeleteObject(pen);
    DeleteObject(brush);
}

void DrawTextInRect(HDC dc, const RECT& bounds, const std::wstring& text, HFONT font, COLORREF color, UINT format)
{
    HGDIOBJ previousFont = SelectObject(dc, font != nullptr ? font : GetStockObject(DEFAULT_GUI_FONT));
    int previousMode = SetBkMode(dc, TRANSPARENT);
    COLORREF previousColor = SetTextColor(dc, color);
    DrawTextW(dc, text.c_str(), static_cast<int>(text.size()), const_cast<RECT*>(&bounds), format);
    SetTextColor(dc, previousColor);
    SetBkMode(dc, previousMode);
    SelectObject(dc, previousFont);
}

enum class ActionButtonStyle
{
    Secondary,
    Primary,
    Destructive
};

ActionButtonStyle StyleForActionButton(int id)
{
    if (id == IdConnect)
    {
        return ActionButtonStyle::Primary;
    }
    if (id == IdRemoveDevice || id == IdDisconnectAll || id == IdReboot)
    {
        return ActionButtonStyle::Destructive;
    }
    return ActionButtonStyle::Secondary;
}

bool IsModernButton(HWND window)
{
    return window == g_moreButton ||
        std::find(g_actionControls.begin(), g_actionControls.end(), window) != g_actionControls.end();
}

const wchar_t* IconForAction(int id)
{
    switch (id)
    {
    case IdConnect: return L"\xE71B";             // Link
    case IdRefreshState: return L"\xE72C";        // Refresh
    case IdDeviceList: return L"\xE772";          // Devices
    case IdAddDevice: return L"\xE710";           // Add
    case IdEditDevice: return L"\xE70F";          // Edit
    case IdRemoveDevice: return L"\xE74D";        // Delete
    case IdPower: return L"\xE7E8";               // Power
    case IdHome: return L"\xE80F";                // Home
    case IdBack: return L"\xE72B";                // Back
    case IdVolumeDown: return L"\xE994";          // Volume down
    case IdMute: return L"\xE74F";                // Mute
    case IdVolumeUp: return L"\xE995";            // Volume up
    case IdScreenshot: return L"\xE722";          // Camera
    case IdReboot: return L"\xE72C";              // Refresh
    case IdOpenShell: return L"\xE756";           // Command prompt
    case IdDisconnectSelected: return L"\xE711";  // Cancel
    case IdDisconnectAll: return L"\xE711";       // Cancel
    case IdClearOutput: return L"\xE74D";         // Delete
    default: return nullptr;
    }
}

int MeasureTextWidth(HDC dc, const wchar_t* text, HFONT font)
{
    SIZE size = {};
    HGDIOBJ previousFont = SelectObject(dc, font != nullptr ? font : GetStockObject(DEFAULT_GUI_FONT));
    GetTextExtentPoint32W(dc, text, lstrlenW(text), &size);
    SelectObject(dc, previousFont);
    return size.cx;
}

void PaintActionButton(const DRAWITEMSTRUCT& draw)
{
    const ActionButtonStyle style = StyleForActionButton(static_cast<int>(draw.CtlID));
    const bool enabled = IsWindowEnabled(draw.hwndItem) != FALSE;
    const bool pressed = (draw.itemState & ODS_SELECTED) != 0;
    const bool focused = (draw.itemState & ODS_FOCUS) != 0;
    const bool hovered = g_hoveredButton == draw.hwndItem;
    COLORREF fill = ControlBackgroundColor();
    COLORREF border = BorderColor();
    COLORREF text = PrimaryTextColor();

    if (!enabled)
    {
        fill = BlendColors(ControlBackgroundColor(), WindowBackgroundColor(), 45);
        border = BlendColors(BorderColor(), WindowBackgroundColor(), 50);
        text = MutedTextColor();
    }
    else if (style == ActionButtonStyle::Primary)
    {
        fill = pressed ? AccentPressedColor() : (hovered ? BlendColors(AccentColor(), RGB(255, 255, 255), g_darkMode ? 10 : 14) : AccentColor());
        border = fill;
        text = g_darkMode ? RGB(20, 20, 20) : RGB(255, 255, 255);
    }
    else if (style == ActionButtonStyle::Destructive)
    {
        text = DangerTextColor();
        if (hovered || pressed)
        {
            fill = g_darkMode ? RGB(82, 43, 47) : RGB(255, 235, 233);
            border = g_darkMode ? RGB(155, 70, 78) : RGB(219, 122, 112);
        }
    }
    else if (hovered || pressed)
    {
        fill = pressed ? BlendColors(ControlBackgroundColor(), WindowBackgroundColor(), 45) :
            BlendColors(ControlBackgroundColor(), PrimaryTextColor(), g_darkMode ? 10 : 5);
    }

    RECT bounds = draw.rcItem;
    HBRUSH backdrop = CreateSolidBrush(draw.hwndItem == g_moreButton ? WindowBackgroundColor() : SurfaceBackgroundColor());
    FillRect(draw.hDC, &bounds, backdrop);
    DeleteObject(backdrop);
    DrawRoundedSurface(draw.hDC, bounds, fill, border, ScaleForWindow(g_window, 5));
    wchar_t label[128] = {};
    GetWindowTextW(draw.hwndItem, label, static_cast<int>(std::size(label)));
    RECT textBounds = bounds;
    InflateRect(&textBounds, -ScaleForWindow(g_window, 10), 0);
    const wchar_t* icon = IconForAction(static_cast<int>(draw.CtlID));
    int iconWidth = icon == nullptr ? 0 : MeasureTextWidth(draw.hDC, icon, g_iconFont);
    int labelWidth = MeasureTextWidth(draw.hDC, label, g_buttonFont);
    int iconGap = iconWidth == 0 ? 0 : ScaleForWindow(g_window, 6);
    int groupWidth = iconWidth + iconGap + labelWidth;
    if (iconWidth == 0 || groupWidth > textBounds.right - textBounds.left)
    {
        DrawTextInRect(draw.hDC, textBounds, label, g_buttonFont, text, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
    else
    {
        int groupLeft = textBounds.left + (textBounds.right - textBounds.left - groupWidth) / 2;
        RECT iconBounds = { groupLeft, textBounds.top, groupLeft + iconWidth, textBounds.bottom };
        RECT labelBounds = { iconBounds.right + iconGap, textBounds.top, textBounds.right, textBounds.bottom };
        DrawTextInRect(draw.hDC, iconBounds, icon, g_iconFont, text, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        DrawTextInRect(draw.hDC, labelBounds, label, g_buttonFont, text, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    }
    if (focused && enabled)
    {
        RECT focusBounds = bounds;
        InflateRect(&focusBounds, -ScaleForWindow(g_window, 4), -ScaleForWindow(g_window, 4));
        DrawFocusRect(draw.hDC, &focusBounds);
    }
}

LRESULT CALLBACK ActionButtonSubclassProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam, UINT_PTR subclassId, DWORD_PTR)
{
    switch (message)
    {
    case WM_MOUSEMOVE:
    {
        if (g_hoveredButton != window)
        {
            HWND previous = g_hoveredButton;
            g_hoveredButton = window;
            if (previous != nullptr)
            {
                InvalidateRect(previous, nullptr, FALSE);
            }
            InvalidateRect(window, nullptr, FALSE);
        }
        TRACKMOUSEEVENT tracking = {};
        tracking.cbSize = sizeof(tracking);
        tracking.dwFlags = TME_LEAVE;
        tracking.hwndTrack = window;
        TrackMouseEvent(&tracking);
        break;
    }
    case WM_MOUSELEAVE:
        if (g_hoveredButton == window)
        {
            g_hoveredButton = nullptr;
            InvalidateRect(window, nullptr, FALSE);
        }
        break;
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
    case WM_ENABLE:
        InvalidateRect(window, nullptr, FALSE);
        break;
    case WM_NCDESTROY:
        if (g_hoveredButton == window)
        {
            g_hoveredButton = nullptr;
        }
        RemoveWindowSubclass(window, ActionButtonSubclassProcedure, subclassId);
        break;
    default:
        break;
    }
    return DefSubclassProc(window, message, wParam, lParam);
}

void PaintApplicationChrome(HWND window, HDC dc)
{
    RECT client = {};
    GetClientRect(window, &client);
    FillRect(dc, &client, g_windowBrush != nullptr ? g_windowBrush : GetSysColorBrush(COLOR_WINDOW));

    for (const RECT& card : g_cardBounds)
    {
        if (!IsRectEmpty(&card))
        {
            DrawRoundedSurface(dc, card, SurfaceBackgroundColor(), BorderColor(), ScaleForWindow(window, 6));
        }
    }

    const bool compact = UseCompactLayout(window);
    const int margin = ScaleForWindow(window, compact ? 10 : 14);
    ContentArea content = GetContentArea(window, client, margin);
    const int glyphSize = ScaleForWindow(window, compact ? 34 : 38);
    const int headerTop = ScaleForWindow(window, compact ? 10 : 16);
    RECT glyph = { content.left, headerTop, content.left + glyphSize, headerTop + glyphSize };
    DrawRoundedSurface(dc, glyph, AccentColor(), AccentColor(), ScaleForWindow(window, 10));
    DrawTextInRect(dc, glyph, L"TV", g_sectionFont, g_darkMode ? RGB(20, 20, 20) : RGB(255, 255, 255), DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    RECT title = { glyph.right + ScaleForWindow(window, 12), headerTop - ScaleForWindow(window, 2), 0, headerTop + ScaleForWindow(window, 26) };
    title.right = content.right - (g_moreButton != nullptr ? ScaleForWindow(window, 42) : 0);
    DrawTextInRect(dc, title, L"ADB TV Controller", g_titleFont, PrimaryTextColor(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

    RECT subtitle = title;
    subtitle.top = headerTop + ScaleForWindow(window, compact ? 21 : 27);
    subtitle.bottom = headerTop + glyphSize + ScaleForWindow(window, compact ? 5 : 8);
    DrawTextInRect(dc, subtitle, L"Direct ADB-over-TCP control  ·  The server stays running when you switch TVs", g_subtitleFont, MutedTextColor(), DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

std::wstring QuoteWindowsArgument(const std::wstring& value)
{
    if (value.empty())
    {
        return L"\"\"";
    }

    bool needsQuotes = value.find_first_of(L" \t\n\v\"") != std::wstring::npos;
    if (!needsQuotes)
    {
        return value;
    }

    std::wstring quoted;
    quoted.reserve(value.size() + 2);
    quoted.push_back(L'\"');
    size_t slashes = 0;
    for (wchar_t ch : value)
    {
        if (ch == L'\\')
        {
            ++slashes;
            continue;
        }
        if (ch == L'\"')
        {
            quoted.append(slashes * 2 + 1, L'\\');
            quoted.push_back(ch);
            slashes = 0;
            continue;
        }
        quoted.append(slashes, L'\\');
        slashes = 0;
        quoted.push_back(ch);
    }
    quoted.append(slashes * 2, L'\\');
    quoted.push_back(L'\"');
    return quoted;
}

std::wstring JoinCommandLine(const std::wstring& executable, const std::vector<std::wstring>& arguments)
{
    std::wstring line = QuoteWindowsArgument(executable);
    for (const auto& argument : arguments)
    {
        line.push_back(L' ');
        line += QuoteWindowsArgument(argument);
    }
    return line;
}

bool IsSafeDeviceName(const std::wstring& name)
{
    if (name.empty() || name.size() > 80)
    {
        return false;
    }
    return std::none_of(name.begin(), name.end(), [](wchar_t ch) {
        return ch < 0x20 || ch == 0x7f || ch == L'[' || ch == L']';
    });
}

bool TryNormalizeDeviceEndpoint(const std::wstring& value, std::wstring& endpoint)
{
    endpoint.clear();
    std::wstring input = aip::Trim(value);
    if (input.empty() || input.size() > 259)
    {
        return false;
    }

    if (input.front() == L'[')
    {
        size_t closeBracket = input.find(L']');
        if (closeBracket == std::wstring::npos || closeBracket <= 1)
        {
            return false;
        }
        std::wstring ipv6 = input.substr(1, closeBracket - 1);
        std::wstring remainder = input.substr(closeBracket + 1);
        std::wstring port;
        if (!remainder.empty())
        {
            if (remainder.front() != L':' || remainder.size() < 2)
            {
                return false;
            }
            port = remainder.substr(1);
            if (port.size() > 5 ||
                !std::all_of(port.begin(), port.end(), [](wchar_t ch) { return ch >= L'0' && ch <= L'9'; }))
            {
                return false;
            }
            unsigned long parsedPort = 0;
            for (wchar_t ch : port)
            {
                parsedPort = parsedPort * 10 + static_cast<unsigned long>(ch - L'0');
            }
            if (parsedPort == 0 || parsedPort > 65535)
            {
                return false;
            }
            port = std::to_wstring(parsedPort);
        }
        if (ipv6.size() > 45 || ipv6.find(L':') == std::wstring::npos ||
            !std::all_of(ipv6.begin(), ipv6.end(), [](wchar_t ch) {
                return iswxdigit(ch) != 0 || ch == L':' || ch == L'.';
            }))
        {
            return false;
        }
        endpoint = L"[" + ipv6 + L"]" + (port.empty() ? L"" : L":" + port);
        return true;
    }

    std::wstring host = input;
    std::wstring port;
    size_t colon = input.rfind(L':');
    if (colon != std::wstring::npos)
    {
        host = input.substr(0, colon);
        port = input.substr(colon + 1);
        if (host.empty() || port.empty() || input.find(L':') != colon || port.size() > 5 ||
            !std::all_of(port.begin(), port.end(), [](wchar_t ch) { return ch >= L'0' && ch <= L'9'; }))
        {
            return false;
        }
        unsigned long parsedPort = 0;
        for (wchar_t ch : port)
        {
            parsedPort = parsedPort * 10 + static_cast<unsigned long>(ch - L'0');
        }
        if (parsedPort == 0 || parsedPort > 65535)
        {
            return false;
        }
        port = std::to_wstring(parsedPort);
    }

    if (host.empty() || host.size() > 253 || host.front() == L'.' || host.back() == L'.' || host.front() == L'-' ||
        !std::all_of(host.begin(), host.end(), [](wchar_t ch) {
        return iswalnum(ch) != 0 || ch == L'.' || ch == L'-';
        }))
    {
        return false;
    }

    endpoint = host + (port.empty() ? L"" : L":" + port);
    return true;
}

bool IsSafeDeviceHost(const std::wstring& host)
{
    std::wstring endpoint;
    return TryNormalizeDeviceEndpoint(host, endpoint);
}

bool ValidateCommandLineSetting(aip::IniSetting& setting, std::wstring& error)
{
    if (aip::IniEquals(setting.section, L"Strings"))
    {
        setting.section = L"Strings";
        setting.key = aip::Trim(setting.key);
        if (setting.key.empty() || setting.key.find_first_of(L"=[]\r\n\0") != std::wstring::npos)
        {
            error = L"Strings key must be a non-empty single-line identifier.";
            return false;
        }
        if (setting.value.find_first_of(L"\r\n\0") != std::wstring::npos)
        {
            error = L"Strings values must be single-line.";
            return false;
        }
        return true;
    }
    if (aip::IniEquals(setting.section, L"Settings"))
    {
        setting.section = L"Settings";
        if (aip::IniEquals(setting.key, L"AdbPath"))
        {
            setting.key = L"AdbPath";
            setting.value = aip::Trim(setting.value);
            if (setting.value.empty() || setting.value.size() >= 32768 ||
                setting.value.find_first_of(L"\"\r\n") != std::wstring::npos)
            {
                error = L"Settings.AdbPath must be a non-empty executable path without quote or line-break characters.";
                return false;
            }
            return true;
        }
        if (aip::IniEquals(setting.key, L"Theme"))
        {
            setting.key = L"Theme";
            std::wstring value = aip::Trim(setting.value);
            if (aip::IniEquals(value, L"Auto"))
            {
                setting.value = L"Auto";
                return true;
            }
            if (aip::IniEquals(value, L"Light"))
            {
                setting.value = L"Light";
                return true;
            }
            if (aip::IniEquals(value, L"Dark"))
            {
                setting.value = L"Dark";
                return true;
            }
            error = L"Settings.Theme must be Auto, Light, or Dark.";
            return false;
        }
        for (const auto* key : {L"RunAtStartup", L"ShowTrayIcon", L"ShowMenuAsDropdown", L"LoggingEnabled"})
        {
            if (!aip::IniEquals(setting.key, key)) continue;
            bool value = false;
            if (!aip::ParseBoolValue(setting.value, value))
            {
                error = std::wstring(L"Settings.") + key + L" must be 0/1, true/false, yes/no, or on/off.";
                return false;
            }
            setting.key = key;
            setting.value = value ? L"1" : L"0";
            return true;
        }
        error = L"Supported [Settings] keys are AdbPath, Theme, RunAtStartup, ShowTrayIcon, ShowMenuAsDropdown, and LoggingEnabled.";
        return false;
    }

    if (aip::IniEquals(setting.section, L"Devices"))
    {
        setting.section = L"Devices";
        setting.key = aip::Trim(setting.key);
        std::wstring endpoint;
        if (!IsSafeDeviceName(setting.key))
        {
            error = L"A device display name must be 1-80 characters and cannot contain control characters or brackets.";
            return false;
        }
        if (!TryNormalizeDeviceEndpoint(setting.value, endpoint))
        {
            error = L"A device endpoint must be a hostname or IPv4 address, optionally followed by :port (1-65535).";
            return false;
        }
        setting.value = endpoint;
        return true;
    }

    error = L"ADBController only supports the [Settings] and [Devices] sections.";
    return false;
}

bool ParseApplicationSettings(const std::wstring& text, ApplicationSettings& settings, std::wstring& error)
{
    settings = {};
    error.clear();
    for (const auto& section : aip::ParseIniDocument(text))
    {
        if (!aip::IniEquals(section.name, L"Settings")) continue;
        for (const auto& entry : section.entries)
        {
            aip::IniSetting setting{L"Settings", entry.key, entry.value};
            if (!ValidateCommandLineSetting(setting, error)) return false;
            if (setting.key == L"AdbPath") settings.adbPath = setting.value;
            else if (setting.key == L"Theme") settings.theme = ParseThemeMode(setting.value);
            else if (setting.key == L"RunAtStartup") settings.runAtStartup = setting.value == L"1";
            else if (setting.key == L"ShowTrayIcon") settings.showTrayIcon = setting.value == L"1";
            else if (setting.key == L"ShowMenuAsDropdown") settings.showMenuAsDropdown = setting.value == L"1";
            else if (setting.key == L"LoggingEnabled") settings.loggingEnabled = setting.value == L"1";
        }
    }
    return true;
}

bool ReadApplicationSettings(ApplicationSettings& settings, std::wstring& error)
{
    std::wstring text;
    if (!aip::LoadIniText(g_config->Path(), text))
    {
        error = L"Could not read application settings: " + GetLastErrorMessage(GetLastError());
        return false;
    }
    return ParseApplicationSettings(text, settings, error);
}

aip::StartupShortcutSpec StartupSpec()
{
    aip::StartupShortcutSpec spec;
    spec.executablePath = g_paths.exePath;
    spec.identityPath = g_paths.configPath;
    spec.fallbackBaseName = L"ADBController";
    spec.arguments = L"--ini " + aip::QuoteCommandLineArg(g_paths.configPath);
    spec.workingDirectory = g_paths.exeDir;
    spec.description = kWindowTitle;
    return spec;
}

using SettingsMutator = std::function<bool(std::wstring&)>;
using StartupCommit = std::function<bool(bool, const SettingsMutator&, std::wstring&)>;

bool CommitStartupSettings(bool desired, const SettingsMutator& mutate, std::wstring& error)
{
    return aip::CommitStartupShortcutIniState(StartupSpec(), g_config->Path(), kConfigHeader,
        L"Settings", L"RunAtStartup", false, desired, mutate, &error, 5000);
}

void ReconcileStartup()
{
    bool previous = false;
    g_startupError.clear();
    if (!aip::SetStartupShortcutDesired(StartupSpec(), g_settings.runAtStartup, previous, &g_startupError))
        Log(L"error", L"Startup reconciliation failed: " + g_startupError);
}

bool QueueCommandLineSetting(
    CommandLineOptions& options,
    const std::wstring& section,
    const std::wstring& key,
    const std::wstring& value,
    std::wstring& error)
{
    aip::IniSetting setting;
    setting.section = section;
    setting.key = key;
    setting.value = value;
    if (!ValidateCommandLineSetting(setting, error))
    {
        return false;
    }
    options.settings.push_back(std::move(setting));
    return true;
}

bool SetCommandLineAction(
    CommandLineOptions& options,
    CommandLineAction action,
    const std::wstring& option,
    std::wstring& error)
{
    if (options.action != CommandLineAction::None)
    {
        error = L"Only one ADB action can be requested at a time (conflict at " + option + L").";
        return false;
    }
    options.action = action;
    return true;
}

bool CommandLineActionNeedsTarget(CommandLineAction action)
{
    switch (action)
    {
    case CommandLineAction::Connect:
    case CommandLineAction::RefreshState:
    case CommandLineAction::Power:
    case CommandLineAction::Home:
    case CommandLineAction::Back:
    case CommandLineAction::VolumeDown:
    case CommandLineAction::Mute:
    case CommandLineAction::VolumeUp:
    case CommandLineAction::Screenshot:
    case CommandLineAction::Reboot:
    case CommandLineAction::Shell:
    case CommandLineAction::DisconnectSelected:
        return true;
    default:
        return false;
    }
}

bool ParseCommandLine(CommandLineOptions& options, std::wstring& error, const wchar_t* commandLine = nullptr)
{
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(commandLine != nullptr ? commandLine : GetCommandLineW(), &argc);
    if (argv == nullptr)
    {
        error = L"Could not parse the command line: " + GetLastErrorMessage(GetLastError());
        return false;
    }

    // Informational commands deliberately short-circuit strict parsing and all
    // filesystem, INI, logging, ADB, and single-instance side effects.
    for (int i = 1; i < argc; ++i)
    {
        std::wstring arg = argv[i] != nullptr ? argv[i] : L"";
        if (aip::EqualsI(arg, L"--help") || aip::EqualsI(arg, L"-h") ||
            aip::EqualsI(arg, L"/?"))
        {
            options.showHelp = true;
            LocalFree(argv);
            return true;
        }
        if (aip::EqualsI(arg, L"--version") || aip::EqualsI(arg, L"-v"))
        {
            options.showVersion = true;
            LocalFree(argv);
            return true;
        }
    }

    int startupToggle = 0;
    int trayToggle = 0;
    int menuToggle = 0;
    int loggingToggle = 0;
    auto recordToggle = [&](int& slot, int direction, const wchar_t* positiveFlag, const wchar_t* negativeFlag) -> bool {
        if (slot != 0 && slot != direction)
        {
            error = std::wstring(L"Cannot combine ") + positiveFlag + L" and " + negativeFlag + L".";
            return false;
        }
        slot = direction;
        return true;
    };
    bool ok = true;
    for (int i = 1; ok && i < argc; ++i)
    {
        std::wstring arg = argv[i] != nullptr ? argv[i] : L"";
        std::wstring value;
        if (aip::IsOptionOrInlineValue(arg, L"--ini"))
        {
            if (!aip::TakeCommandLineValue(argc, argv, i, arg, value, error))
            {
                ok = false;
                break;
            }
            std::wstring pathError;
            if (!aip::TryResolveConfigFilePath(value, options.iniPath, &pathError))
            {
                error = L"Invalid --ini path: " + pathError;
                ok = false;
            }
        }
        else if (aip::IsOptionOrInlineValue(arg, L"--set"))
        {
            if (!aip::TakeCommandLineValue(argc, argv, i, arg, value, error))
            {
                ok = false;
                break;
            }
            aip::IniSetting setting;
            if (!aip::ParseIniSetSpec(value, setting, error) ||
                !ValidateCommandLineSetting(setting, error))
            {
                ok = false;
                break;
            }
            options.settings.push_back(std::move(setting));
        }
        else if (aip::IsOptionOrInlineValue(arg, L"--adb-path"))
        {
            ok = aip::TakeCommandLineValue(argc, argv, i, arg, value, error) &&
                QueueCommandLineSetting(options, L"Settings", L"AdbPath", value, error);
        }
        else if (aip::IsOptionOrInlineValue(arg, L"--theme"))
        {
            ok = aip::TakeCommandLineValue(argc, argv, i, arg, value, error) &&
                QueueCommandLineSetting(options, L"Settings", L"Theme", value, error);
        }
        else if (aip::EqualsI(arg, L"--startup") || aip::EqualsI(arg, L"--no-startup"))
        {
            bool enabled = aip::EqualsI(arg, L"--startup");
            ok = recordToggle(startupToggle, enabled ? 1 : -1, L"--startup", L"--no-startup") &&
                QueueCommandLineSetting(options, L"Settings", L"RunAtStartup", enabled ? L"1" : L"0", error);
        }
        else if (aip::EqualsI(arg, L"--tray") || aip::EqualsI(arg, L"--no-tray"))
        {
            bool enabled = aip::EqualsI(arg, L"--tray");
            ok = recordToggle(trayToggle, enabled ? 1 : -1, L"--tray", L"--no-tray") &&
                QueueCommandLineSetting(options, L"Settings", L"ShowTrayIcon", enabled ? L"1" : L"0", error);
        }
        else if (aip::EqualsI(arg, L"--menu-dropdown") || aip::EqualsI(arg, L"--menu-flat"))
        {
            bool dropdown = aip::EqualsI(arg, L"--menu-dropdown");
            ok = recordToggle(menuToggle, dropdown ? 1 : -1, L"--menu-dropdown", L"--menu-flat") &&
                QueueCommandLineSetting(options, L"Settings", L"ShowMenuAsDropdown", dropdown ? L"1" : L"0", error);
        }
        else if (aip::EqualsI(arg, L"--logging") || aip::EqualsI(arg, L"--no-logging"))
        {
            bool enabled = aip::EqualsI(arg, L"--logging");
            ok = recordToggle(loggingToggle, enabled ? 1 : -1, L"--logging", L"--no-logging") &&
                QueueCommandLineSetting(options, L"Settings", L"LoggingEnabled", enabled ? L"1" : L"0", error);
        }
        else if (aip::IsOptionOrInlineValue(arg, L"--device"))
        {
            if (!aip::TakeCommandLineValue(argc, argv, i, arg, value, error))
            {
                ok = false;
                break;
            }
            size_t equals = value.find(L'=');
            if (equals == std::wstring::npos)
            {
                error = L"--device expects Display name=hostname[:port].";
                ok = false;
                break;
            }
            ok = QueueCommandLineSetting(
                options,
                L"Devices",
                value.substr(0, equals),
                value.substr(equals + 1),
                error);
        }
        else if (aip::IsOptionOrInlineValue(arg, L"--remove-device"))
        {
            if (!aip::TakeCommandLineValue(argc, argv, i, arg, value, error))
            {
                ok = false;
                break;
            }
            value = aip::Trim(value);
            if (!IsSafeDeviceName(value))
            {
                error = L"--remove-device requires a valid configured device display name.";
                ok = false;
                break;
            }
            bool duplicate = std::any_of(
                options.removedDevices.begin(),
                options.removedDevices.end(),
                [&](const std::wstring& existing) { return aip::IniEquals(existing, value.c_str()); });
            if (duplicate)
            {
                error = L"The same device cannot be removed twice in one command.";
                ok = false;
                break;
            }
            options.removedDevices.push_back(std::move(value));
        }
        else if (aip::IsOptionOrInlineValue(arg, L"--target") ||
                 aip::IsOptionOrInlineValue(arg, L"--select"))
        {
            if (!aip::TakeCommandLineValue(argc, argv, i, arg, value, error))
            {
                ok = false;
                break;
            }
            if (!options.target.empty())
            {
                error = L"Specify --target only once.";
                ok = false;
                break;
            }
            options.target = aip::Trim(value);
            if (options.target.empty())
            {
                error = L"--target requires a configured device name or endpoint.";
                ok = false;
            }
        }
        else if (aip::EqualsI(arg, L"--configure-only"))
        {
            options.configureOnly = true;
        }
        else if (aip::EqualsI(arg, L"--show-config") || aip::EqualsI(arg, L"--print-config"))
        {
            options.showConfig = true;
        }
        else if (aip::EqualsI(arg, L"--show-strings") || aip::EqualsI(arg, L"--print-strings"))
        {
            options.showStrings = true;
        }
        else if (aip::EqualsI(arg, L"--yes"))
        {
            options.confirmed = true;
        }
        else if (aip::EqualsI(arg, L"--reload"))
        {
            options.reload = true;
        }
        else if (aip::EqualsI(arg, L"--exit") || aip::EqualsI(arg, L"--quit"))
        {
            options.exit = true;
        }
        else if (aip::EqualsI(arg, L"--list-configured"))
        {
            ok = SetCommandLineAction(options, CommandLineAction::ListConfigured, arg, error);
        }
        else if (aip::EqualsI(arg, L"--devices"))
        {
            ok = SetCommandLineAction(options, CommandLineAction::DeviceList, arg, error);
        }
        else if (aip::EqualsI(arg, L"--connect"))
        {
            ok = SetCommandLineAction(options, CommandLineAction::Connect, arg, error);
        }
        else if (aip::EqualsI(arg, L"--refresh"))
        {
            ok = SetCommandLineAction(options, CommandLineAction::RefreshState, arg, error);
        }
        else if (aip::EqualsI(arg, L"--power"))
        {
            ok = SetCommandLineAction(options, CommandLineAction::Power, arg, error);
        }
        else if (aip::EqualsI(arg, L"--home"))
        {
            ok = SetCommandLineAction(options, CommandLineAction::Home, arg, error);
        }
        else if (aip::EqualsI(arg, L"--back"))
        {
            ok = SetCommandLineAction(options, CommandLineAction::Back, arg, error);
        }
        else if (aip::EqualsI(arg, L"--volume-down"))
        {
            ok = SetCommandLineAction(options, CommandLineAction::VolumeDown, arg, error);
        }
        else if (aip::EqualsI(arg, L"--mute"))
        {
            ok = SetCommandLineAction(options, CommandLineAction::Mute, arg, error);
        }
        else if (aip::EqualsI(arg, L"--volume-up"))
        {
            ok = SetCommandLineAction(options, CommandLineAction::VolumeUp, arg, error);
        }
        else if (aip::EqualsI(arg, L"--screenshot"))
        {
            ok = SetCommandLineAction(options, CommandLineAction::Screenshot, arg, error);
        }
        else if (aip::EqualsI(arg, L"--reboot"))
        {
            ok = SetCommandLineAction(options, CommandLineAction::Reboot, arg, error);
        }
        else if (aip::EqualsI(arg, L"--shell"))
        {
            ok = SetCommandLineAction(options, CommandLineAction::Shell, arg, error);
        }
        else if (aip::EqualsI(arg, L"--disconnect"))
        {
            ok = SetCommandLineAction(options, CommandLineAction::DisconnectSelected, arg, error);
        }
        else if (aip::EqualsI(arg, L"--disconnect-all"))
        {
            ok = SetCommandLineAction(options, CommandLineAction::DisconnectAll, arg, error);
        }
        else
        {
            error = L"Unknown argument: " + arg;
            ok = false;
        }
    }
    LocalFree(argv);

    bool hasChanges = !options.settings.empty() || !options.removedDevices.empty();
    if (ok && options.reload && options.exit)
    {
        error = L"--reload and --exit cannot be used together.";
        ok = false;
    }
    if (ok && (options.reload || options.exit) && options.action != CommandLineAction::None)
    {
        error = L"Resident-window controls cannot be combined with an ADB action.";
        ok = false;
    }
    if (ok && options.exit && hasChanges)
    {
        error = L"--exit cannot be combined with persistent configuration changes.";
        ok = false;
    }
    if (ok && options.configureOnly && !hasChanges)
    {
        error = L"--configure-only requires at least one setting or device change.";
        ok = false;
    }
    if (ok && options.configureOnly &&
        (options.action != CommandLineAction::None || options.reload || options.exit))
    {
        error = L"--configure-only cannot be combined with an action, --reload, or --exit.";
        ok = false;
    }
    if (ok && CommandLineActionNeedsTarget(options.action) && options.target.empty())
    {
        error = L"This action requires --target <configured name-or-endpoint>.";
        ok = false;
    }
    if (ok && !CommandLineActionNeedsTarget(options.action) && !options.target.empty())
    {
        error = L"--target is only valid with a selected-device action.";
        ok = false;
    }
    if (ok && (options.action == CommandLineAction::Reboot ||
               options.action == CommandLineAction::DisconnectAll) && !options.confirmed)
    {
        error = L"The requested destructive action requires --yes.";
        ok = false;
    }
    if (ok && options.confirmed &&
        options.action != CommandLineAction::Reboot &&
        options.action != CommandLineAction::DisconnectAll)
    {
        error = L"--yes is only valid with --reboot or --disconnect-all.";
        ok = false;
    }
    bool showInspection = options.showConfig || options.showStrings;
    if (ok && showInspection && (options.reload || options.exit))
    {
        error = L"--show-config and --show-strings cannot be combined with --reload or --exit.";
        ok = false;
    }
    if (ok && showInspection && options.action != CommandLineAction::None)
    {
        error = L"--show-config and --show-strings cannot be combined with an ADB action.";
        ok = false;
    }
    if (ok && showInspection && hasChanges && !options.configureOnly)
    {
        error = L"--show-config and --show-strings are read-only; add --configure-only to persist changes first.";
        ok = false;
    }
    return ok;
}

std::wstring CommandLineHelpText()
{
    return
        UiString(L"MenuHeaderTitle", L"ADB TV Controller") + L" " + aip::ReleaseVersionDisplayText() + L"\r\n\r\n"
        L"Usage: ADBController.exe [options]\r\n\r\n"
        L"Information:\r\n"
        L"  --help, -h, /?                   Show help without creating files.\r\n"
        L"  --version, -v                    Show version without creating files.\r\n"
        L"  --show-config | --print-config   Inspect effective settings without creating files.\r\n"
        L"  --show-strings | --print-strings Inspect effective [Strings] overrides without creating files.\r\n\r\n"
        L"Configuration (persisted atomically before any action):\r\n"
        L"  --ini <path>                     Use an alternate INI file.\r\n"
        L"  --set Section.Key=Value          Set any documented Settings, Strings, or Devices entry.\r\n"
        L"  --adb-path <path>                Set Settings.AdbPath.\r\n"
        L"  --theme <auto|light|dark>        Set Settings.Theme.\r\n"
        L"  --startup | --no-startup         Set per-user Startup-folder launch (default off).\r\n"
        L"  --tray | --no-tray               Set ShowTrayIcon.\r\n"
        L"  --menu-dropdown | --menu-flat    Set ShowMenuAsDropdown.\r\n"
        L"  --logging | --no-logging         Set LoggingEnabled.\r\n"
        L"  --device \"Name=host[:port]\"    Add or replace a configured TV.\r\n"
        L"  --remove-device <name>           Remove a configured TV (at least one must remain).\r\n"
        L"  --configure-only                 Save changes and exit without ADB or GUI activity.\r\n\r\n"
        L"Actions:\r\n"
        L"  --list-configured | --devices\r\n"
        L"  --target <name-or-endpoint> with one of:\r\n"
        L"    --connect --refresh --power --home --back --volume-down --mute --volume-up\r\n"
        L"    --screenshot --shell --disconnect --reboot --yes\r\n"
        L"  --disconnect-all --yes           Disconnect every network ADB device.\r\n"
        L"  --reload | --exit                Control an already-open GUI for this INI.\r\n\r\n"
        L"With no action or configure-only flag, the foreground GUI opens with an optional tray icon. Closing the window exits.\r\n";
}

void ShowCommandLineText(const std::wstring& text, bool error)
{
    if (!aip::WriteCommandLineText(text, error))
    {
        MessageBoxW(
            nullptr,
            text.c_str(),
            kWindowTitle,
            MB_OK | (error ? MB_ICONERROR : MB_ICONINFORMATION));
    }
}

std::wstring FormatSettingValueForDisplay(const std::wstring& key, const std::wstring& value)
{
    if (aip::IsLikelySensitiveSettingName(key))
    {
        return value.empty() ? L"" : L"[REDACTED]";
    }
    return value;
}

std::wstring FormatConfigurationSummary()
{
    std::vector<aip::IniSectionData> doc;
    if (!g_paths.configPath.empty())
    {
        aip::LoadIniDocument(g_paths.configPath, doc);
    }

    auto findSection = [&](const wchar_t* name) -> const aip::IniSectionData*
    {
        for (const auto& section : doc)
        {
            if (aip::IniEquals(section.name, name))
            {
                return &section;
            }
        }
        return nullptr;
    };

    std::wstring output = L"Configuration: " + g_paths.configPath + L"\r\n";
    const aip::IniSectionData* settingsSection = findSection(L"Settings");
    for (const auto& def : kConfigDefaults)
    {
        if (!aip::IniEquals(def.section, L"Settings"))
        {
            continue;
        }
        std::wstring value = def.value;
        if (settingsSection != nullptr)
        {
            for (const auto& entry : settingsSection->entries)
            {
                if (aip::IniEquals(entry.key, def.key))
                {
                    value = entry.value;
                }
            }
        }
        output += std::wstring(def.key) + L" = " + FormatSettingValueForDisplay(def.key, value) + L"\r\n";
    }
    if (settingsSection != nullptr)
    {
        for (const auto& entry : settingsSection->entries)
        {
            bool isDefaultKey = false;
            for (const auto& def : kConfigDefaults)
            {
                if (aip::IniEquals(def.section, L"Settings") && aip::IniEquals(def.key, entry.key))
                {
                    isDefaultKey = true;
                    break;
                }
            }
            if (!isDefaultKey)
            {
                output += entry.key + L" = " + FormatSettingValueForDisplay(entry.key, entry.value) + L"\r\n";
            }
        }
    }

    const aip::IniSectionData* devicesSection = findSection(L"Devices");
    if (devicesSection != nullptr)
    {
        for (const auto& entry : devicesSection->entries)
        {
            output += L"Devices." + entry.key + L" = " + FormatSettingValueForDisplay(entry.key, entry.value) + L"\r\n";
        }
    }
    else
    {
        for (const auto& def : kConfigDefaults)
        {
            if (aip::IniEquals(def.section, L"Devices"))
            {
                output += L"Devices." + std::wstring(def.key) + L" = " + FormatSettingValueForDisplay(def.key, def.value) + L"\r\n";
            }
        }
    }

    for (const auto& section : doc)
    {
        if (aip::IniEquals(section.name, L"Settings") ||
            aip::IniEquals(section.name, L"Devices") ||
            aip::IniEquals(section.name, L"Strings"))
        {
            continue;
        }
        for (const auto& entry : section.entries)
        {
            output += section.name + L"." + entry.key + L" = " + FormatSettingValueForDisplay(entry.key, entry.value) + L"\r\n";
        }
    }
    return output;
}

std::wstring FormatStringsSummary()
{
    std::vector<aip::IniSectionData> doc;
    if (!g_paths.configPath.empty())
    {
        aip::LoadIniDocument(g_paths.configPath, doc);
    }

    std::vector<std::pair<std::wstring, std::wstring>> entries;
    for (const auto& section : doc)
    {
        if (!aip::IniEquals(section.name, L"Strings"))
        {
            continue;
        }
        for (const auto& entry : section.entries)
        {
            entries.emplace_back(entry.key, entry.value);
        }
    }
    std::sort(
        entries.begin(),
        entries.end(),
        [](const auto& left, const auto& right)
        {
            return _wcsicmp(left.first.c_str(), right.first.c_str()) < 0;
        });

    std::wstring output = L"Strings: " + g_paths.configPath + L"\r\n";
    for (const auto& entry : entries)
    {
        output += L"Strings." + entry.first + L" = " + entry.second + L"\r\n";
    }
    return output;
}

std::wstring SerialForConfiguredEndpoint(const std::wstring& endpoint)
{
    if (!endpoint.empty() && endpoint.front() == L'[')
    {
        return endpoint.find(L"]:") == std::wstring::npos ? endpoint + L":5555" : endpoint;
    }
    return endpoint.find(L':') == std::wstring::npos ? endpoint + L":5555" : endpoint;
}

std::wstring GetWindowTextValue(HWND window)
{
    int length = GetWindowTextLengthW(window);
    if (length <= 0)
    {
        return L"";
    }
    std::wstring value(static_cast<size_t>(length) + 1, L'\0');
    value.resize(static_cast<size_t>(GetWindowTextW(window, value.data(), length + 1)));
    return value;
}

std::wstring SelectedAdbPath()
{
    return g_settings.adbPath;
}

bool TryUseExistingExecutablePath(const std::wstring& candidate, std::wstring& fullPath)
{
    fullPath.clear();
    std::wstring absolute;
    if (!aip::TryMakeAbsolutePath(candidate, absolute, nullptr))
    {
        return false;
    }
    if (!aip::FileExists(absolute))
    {
        SetLastError(ERROR_FILE_NOT_FOUND);
        return false;
    }
    fullPath = std::move(absolute);
    SetLastError(ERROR_SUCCESS);
    return true;
}

bool TrySearchEnvironmentPath(const std::wstring& fileName, std::wstring& fullPath)
{
    fullPath.clear();
    DWORD required = GetEnvironmentVariableW(L"PATH", nullptr, 0);
    if (required == 0 || required > 32768)
    {
        SetLastError(required > 32768 ? ERROR_BUFFER_OVERFLOW : GetLastError());
        return false;
    }

    std::vector<wchar_t> buffer(static_cast<size_t>(required));
    DWORD copied = GetEnvironmentVariableW(
        L"PATH",
        buffer.data(),
        static_cast<DWORD>(buffer.size()));
    if (copied == 0 || copied >= buffer.size())
    {
        return false;
    }

    std::wstring environmentPath(buffer.data(), copied);
    size_t start = 0;
    while (start <= environmentPath.size())
    {
        size_t separator = environmentPath.find(L';', start);
        std::wstring directory = aip::Trim(environmentPath.substr(
            start,
            separator == std::wstring::npos
                ? std::wstring::npos
                : separator - start));
        if (directory.size() >= 2 &&
            directory.front() == L'"' &&
            directory.back() == L'"')
        {
            directory = aip::Trim(directory.substr(1, directory.size() - 2));
        }
        // Search only explicitly drive-qualified or UNC PATH entries. Generic
        // executable search and drive-relative paths (e.g. \foo) depend on the
        // process current directory/drive.
        bool hasDriveOrUncPrefix =
            (directory.size() >= 3 &&
                ((directory[0] >= L'A' && directory[0] <= L'Z') || (directory[0] >= L'a' && directory[0] <= L'z')) &&
                directory[1] == L':' &&
                (directory[2] == L'\\' || directory[2] == L'/')) ||
            (directory.size() >= 2 &&
                ((directory[0] == L'\\' && directory[1] == L'\\') || (directory[0] == L'/' && directory[1] == L'/')));
        if (!directory.empty() && !PathIsRelativeW(directory.c_str()) && hasDriveOrUncPrefix)
        {
            std::wstring candidate = aip::PathJoin(directory, fileName);
            if (TryUseExistingExecutablePath(candidate, fullPath))
            {
                return true;
            }
        }

        if (separator == std::wstring::npos)
        {
            break;
        }
        start = separator + 1;
    }

    SetLastError(ERROR_FILE_NOT_FOUND);
    return false;
}

bool IsDriveQualifiedOrUncPath(const std::wstring& path)
{
    if (path.size() >= 3 &&
        ((path[0] >= L'A' && path[0] <= L'Z') || (path[0] >= L'a' && path[0] <= L'z')) &&
        path[1] == L':' &&
        (path[2] == L'\\' || path[2] == L'/'))
    {
        return true;
    }
    return path.size() >= 2 &&
        ((path[0] == L'\\' && path[1] == L'\\') || (path[0] == L'/' && path[1] == L'/'));
}

bool IsDriveRelativePath(const std::wstring& path)
{
    if (path.empty())
    {
        return false;
    }
    if ((path[0] == L'\\' || path[0] == L'/') && !IsDriveQualifiedOrUncPath(path))
    {
        return true;
    }
    if (path.size() >= 2 &&
        ((path[0] >= L'A' && path[0] <= L'Z') || (path[0] >= L'a' && path[0] <= L'z')) &&
        path[1] == L':' &&
        !IsDriveQualifiedOrUncPath(path))
    {
        return true;
    }
    return false;
}

bool ResolveAdbExecutable(const std::wstring& setting, const std::wstring& executableDirectory, std::wstring& adbPath, std::wstring& error)
{
    adbPath.clear();
    std::wstring value = aip::Trim(setting);
    if (value.empty() || value.find(L'\"') != std::wstring::npos)
    {
        error = L"[Settings] AdbPath must be a non-empty executable path without quote characters.";
        SetLastError(ERROR_INVALID_PARAMETER);
        return false;
    }
    if (IsDriveRelativePath(value))
    {
        error = L"[Settings] AdbPath must not be a drive-relative path; use a relative path or a full drive/UNC path.";
        SetLastError(ERROR_INVALID_PARAMETER);
        return false;
    }

    bool hasPathSeparator = value.find_first_of(L"\\/") != std::wstring::npos;
    if (!hasPathSeparator)
    {
        std::wstring besideProgram = aip::PathJoin(executableDirectory, value);
        if (TryUseExistingExecutablePath(besideProgram, adbPath))
        {
            return true;
        }
        if (TrySearchEnvironmentPath(value, adbPath))
        {
            return true;
        }
    }
    else
    {
        std::wstring candidate = IsDriveQualifiedOrUncPath(value)
            ? value
            : aip::PathJoin(executableDirectory, value);
        if (TryUseExistingExecutablePath(candidate, adbPath))
        {
            return true;
        }
    }

    DWORD lookupError = GetLastError();
    error = L"Could not find adb.exe. Put adb.exe beside ADBController.exe, use an absolute directory in PATH, or set [Settings] AdbPath in:\r\n" +
        (g_config ? g_config->Path() : L"ADBController.ini");
    SetLastError(lookupError == ERROR_SUCCESS ? ERROR_FILE_NOT_FOUND : lookupError);
    return false;
}

void AppendCapturedBytes(std::vector<BYTE>& output, const BYTE* bytes, DWORD count, bool& truncated)
{
    if (count == 0 || truncated)
    {
        return;
    }
    size_t room = kMaxCapturedOutputBytes - output.size();
    size_t toCopy = std::min(room, static_cast<size_t>(count));
    output.insert(output.end(), bytes, bytes + toCopy);
    if (toCopy != count)
    {
        truncated = true;
    }
}

void TrimIncompleteTrailingUtf8Sequence(std::vector<BYTE>& bytes)
{
    if (bytes.empty())
    {
        return;
    }
    size_t tail = bytes.size();
    size_t continuationCount = 0;
    while (tail > 0 && continuationCount < 3 && (bytes[tail - 1] & 0xC0) == 0x80)
    {
        --tail;
        ++continuationCount;
    }
    if (tail == 0)
    {
        return;
    }
    const BYTE lead = bytes[tail - 1];
    size_t expectedLength = 0;
    if ((lead & 0x80) == 0x00)
    {
        return;
    }
    else if ((lead & 0xE0) == 0xC0)
    {
        expectedLength = 2;
    }
    else if ((lead & 0xF0) == 0xE0)
    {
        expectedLength = 3;
    }
    else if ((lead & 0xF8) == 0xF0)
    {
        expectedLength = 4;
    }
    else
    {
        return;
    }
    if (1 + continuationCount < expectedLength)
    {
        bytes.resize(tail - 1);
    }
}

void DrainAvailablePipe(
    HANDLE pipe,
    std::vector<BYTE>& output,
    bool& truncated,
    ULONGLONG deadlineTick,
    size_t maxBytesPerCall)
{
    size_t drained = 0;
    while (drained < maxBytesPerCall && GetTickCount64() < deadlineTick)
    {
        DWORD available = 0;
        if (!PeekNamedPipe(pipe, nullptr, 0, nullptr, &available, nullptr))
        {
            return;
        }
        if (available == 0)
        {
            return;
        }

        std::array<BYTE, 4096> buffer = {};
        DWORD read = 0;
        size_t remaining = maxBytesPerCall - drained;
        DWORD requested = static_cast<DWORD>(
            std::min<size_t>(
                static_cast<size_t>(available),
                std::min<size_t>(buffer.size(), remaining)));
        if (requested == 0 || !ReadFile(pipe, buffer.data(), requested, &read, nullptr) || read == 0)
        {
            return;
        }
        drained += read;
        AppendCapturedBytes(output, buffer.data(), read, truncated);
    }
}

void DrainAvailablePipeToFile(
    HANDLE pipe,
    HANDLE targetFile,
    ULONGLONG deadlineTick,
    size_t maxBytesPerCall,
    DWORD& writeError)
{
    size_t drained = 0;
    while (drained < maxBytesPerCall && GetTickCount64() < deadlineTick)
    {
        DWORD available = 0;
        if (!PeekNamedPipe(pipe, nullptr, 0, nullptr, &available, nullptr) || available == 0)
        {
            return;
        }

        std::array<BYTE, 16384> buffer = {};
        DWORD read = 0;
        size_t remaining = maxBytesPerCall - drained;
        DWORD requested = static_cast<DWORD>(
            std::min<size_t>(
                static_cast<size_t>(available),
                std::min<size_t>(buffer.size(), remaining)));
        if (requested == 0 || !ReadFile(pipe, buffer.data(), requested, &read, nullptr) || read == 0)
        {
            return;
        }
        drained += read;

        if (writeError == ERROR_SUCCESS)
        {
            DWORD totalWritten = 0;
            while (totalWritten < read)
            {
                DWORD written = 0;
                if (!WriteFile(targetFile, buffer.data() + totalWritten, read - totalWritten, &written, nullptr) ||
                    written == 0)
                {
                    writeError = GetLastError();
                    if (writeError == ERROR_SUCCESS)
                    {
                        writeError = ERROR_WRITE_FAULT;
                    }
                    break;
                }
                totalWritten += written;
            }
        }
    }
}

CommandResult RunProcessCapture(
    const std::wstring& executable,
    const std::vector<std::wstring>& arguments,
    DWORD timeoutMs,
    HANDLE stdoutFile = INVALID_HANDLE_VALUE)
{
    CommandResult result;
    std::vector<BYTE> bytes;

    SECURITY_ATTRIBUTES security = {};
    security.nLength = sizeof(security);
    security.bInheritHandle = TRUE;

    HANDLE pipeRead = nullptr;
    HANDLE pipeWrite = nullptr;
    HANDLE stdoutPipeRead = nullptr;
    HANDLE stdoutPipeWrite = nullptr;
    HANDLE nulInput = INVALID_HANDLE_VALUE;
    HANDLE process = nullptr;
    HANDLE thread = nullptr;
    DWORD stdoutWriteError = ERROR_SUCCESS;

    auto cleanup = [&]() {
        if (thread != nullptr) CloseHandle(thread);
        if (process != nullptr) CloseHandle(process);
        if (stdoutPipeWrite != nullptr) CloseHandle(stdoutPipeWrite);
        if (stdoutPipeRead != nullptr) CloseHandle(stdoutPipeRead);
        if (pipeWrite != nullptr) CloseHandle(pipeWrite);
        if (pipeRead != nullptr) CloseHandle(pipeRead);
        if (nulInput != INVALID_HANDLE_VALUE) CloseHandle(nulInput);
    };

    if (!CreatePipe(&pipeRead, &pipeWrite, &security, 0) ||
        !SetHandleInformation(pipeRead, HANDLE_FLAG_INHERIT, 0))
    {
        result.win32Error = GetLastError();
        result.output = L"Could not prepare ADB output capture: " + GetLastErrorMessage(result.win32Error);
        cleanup();
        return result;
    }

    if (stdoutFile != INVALID_HANDLE_VALUE)
    {
        // Route binary stdout (e.g. screencap) through a separate pipe so
        // adb fork-server never inherits a handle to the destination .tmp file.
        if (!CreatePipe(&stdoutPipeRead, &stdoutPipeWrite, &security, 0) ||
            !SetHandleInformation(stdoutPipeRead, HANDLE_FLAG_INHERIT, 0))
        {
            result.win32Error = GetLastError();
            result.output = L"Could not prepare ADB binary stdout capture: " + GetLastErrorMessage(result.win32Error);
            cleanup();
            return result;
        }
    }

    nulInput = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &security, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (nulInput == INVALID_HANDLE_VALUE)
    {
        result.win32Error = GetLastError();
        result.output = L"Could not prepare ADB input handle: " + GetLastErrorMessage(result.win32Error);
        cleanup();
        return result;
    }

    HANDLE inheritedHandles[3] = { nulInput, pipeWrite, nullptr };
    DWORD inheritedHandleCount = 2;
    if (stdoutPipeWrite != nullptr)
    {
        inheritedHandles[inheritedHandleCount++] = stdoutPipeWrite;
    }

    STARTUPINFOEXW startupEx = {};
    startupEx.StartupInfo.cb = sizeof(startupEx);
    startupEx.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    startupEx.StartupInfo.hStdInput = nulInput;
    startupEx.StartupInfo.hStdOutput = stdoutPipeWrite != nullptr ? stdoutPipeWrite : pipeWrite;
    startupEx.StartupInfo.hStdError = pipeWrite;

    SIZE_T attrListSize = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &attrListSize);
    std::vector<BYTE> attrListBuffer(attrListSize);
    bool attrListInitialized = false;
    if (attrListSize > 0)
    {
        startupEx.lpAttributeList = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(attrListBuffer.data());
        if (!InitializeProcThreadAttributeList(startupEx.lpAttributeList, 1, 0, &attrListSize))
        {
            result.win32Error = GetLastError();
            result.output = L"Could not prepare ADB inherited handle list: " + GetLastErrorMessage(result.win32Error);
            cleanup();
            return result;
        }
        attrListInitialized = true;
        if (!UpdateProcThreadAttribute(
                startupEx.lpAttributeList,
                0,
                PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
                inheritedHandles,
                inheritedHandleCount * sizeof(HANDLE),
                nullptr,
                nullptr))
        {
            result.win32Error = GetLastError();
            DeleteProcThreadAttributeList(startupEx.lpAttributeList);
            result.output = L"Could not prepare ADB inherited handle list: " + GetLastErrorMessage(result.win32Error);
            cleanup();
            return result;
        }
    }

    PROCESS_INFORMATION processInfo = {};
    std::wstring commandLine = JoinCommandLine(executable, arguments);
    std::wstring childDirectory = aip::GetDirectoryName(executable);
    DWORD creationFlags = CREATE_NO_WINDOW | (attrListInitialized ? EXTENDED_STARTUPINFO_PRESENT : 0);
    BOOL created = CreateProcessW(
            executable.c_str(),
            commandLine.data(),
            nullptr,
            nullptr,
            TRUE,
            creationFlags,
            nullptr,
            childDirectory.c_str(),
            &startupEx.StartupInfo,
            &processInfo);
    if (attrListInitialized)
    {
        DeleteProcThreadAttributeList(startupEx.lpAttributeList);
    }
    if (!created)
    {
        result.win32Error = GetLastError();
        result.output = UiString(L"ErrorStartAdb", L"Could not start adb.exe: ") + GetLastErrorMessage(result.win32Error);
        cleanup();
        return result;
    }

    process = processInfo.hProcess;
    thread = processInfo.hThread;
    {
        std::lock_guard<std::mutex> lock(g_activeProcessMutex);
        g_activeProcess = process;
    }
    result.launched = true;
    CloseHandle(pipeWrite);
    pipeWrite = nullptr;
    if (stdoutPipeWrite != nullptr)
    {
        CloseHandle(stdoutPipeWrite);
        stdoutPipeWrite = nullptr;
    }
    CloseHandle(nulInput);
    nulInput = INVALID_HANDLE_VALUE;

    constexpr size_t kMaxDrainBytesPerPoll = 64 * 1024;
    constexpr size_t kMaxStdoutDrainBytesPerPoll = 512 * 1024;
    constexpr size_t kMaxFinalStdoutDrainBytes = 64 * 1024 * 1024;
    ULONGLONG started = GetTickCount64();
    ULONGLONG deadline = started + timeoutMs;
    for (;;)
    {
        if (g_cancelWorker.load())
        {
            TerminateProcess(process, ERROR_CANCELLED);
            WaitForSingleObject(process, 2000);
            result.win32Error = ERROR_CANCELLED;
            break;
        }
        DrainAvailablePipe(pipeRead, bytes, result.outputTruncated, deadline, kMaxDrainBytesPerPoll);
        if (stdoutPipeRead != nullptr)
        {
            DrainAvailablePipeToFile(stdoutPipeRead, stdoutFile, deadline, kMaxStdoutDrainBytesPerPoll, stdoutWriteError);
        }
        DWORD wait = WaitForSingleObject(process, 25);
        if (wait == WAIT_OBJECT_0)
        {
            DrainAvailablePipe(pipeRead, bytes, result.outputTruncated, GetTickCount64() + 1000, kMaxCapturedOutputBytes);
            if (stdoutPipeRead != nullptr)
            {
                DrainAvailablePipeToFile(stdoutPipeRead, stdoutFile, GetTickCount64() + 2000, kMaxFinalStdoutDrainBytes, stdoutWriteError);
            }
            break;
        }
        if (wait == WAIT_FAILED)
        {
            result.win32Error = GetLastError();
            TerminateProcess(process, ERROR_GEN_FAILURE);
            WaitForSingleObject(process, 2000);
            break;
        }
        if (GetTickCount64() - started >= timeoutMs)
        {
            result.timedOut = true;
            TerminateProcess(process, ERROR_TIMEOUT);
            WaitForSingleObject(process, 5000);
            DrainAvailablePipe(pipeRead, bytes, result.outputTruncated, GetTickCount64() + 1000, kMaxDrainBytesPerPoll);
            if (stdoutPipeRead != nullptr)
            {
                DrainAvailablePipeToFile(stdoutPipeRead, stdoutFile, GetTickCount64() + 1000, kMaxStdoutDrainBytesPerPoll, stdoutWriteError);
            }
            break;
        }
    }
    if (stdoutWriteError != ERROR_SUCCESS && result.win32Error == ERROR_SUCCESS)
    {
        result.win32Error = stdoutWriteError;
    }

    {
        std::lock_guard<std::mutex> lock(g_activeProcessMutex);
        if (g_activeProcess == process)
        {
            g_activeProcess = nullptr;
        }
    }
    if (!GetExitCodeProcess(process, &result.exitCode))
    {
        result.win32Error = GetLastError();
    }
    if (result.outputTruncated)
    {
        TrimIncompleteTrailingUtf8Sequence(bytes);
    }
    if (!aip::DecodeTextBytes(bytes, result.output) && !bytes.empty())
    {
        const BYTE* data = bytes.data();
        size_t size = bytes.size();
        if (size >= 3 && data[0] == 0xEF && data[1] == 0xBB && data[2] == 0xBF)
        {
            data += 3;
            size -= 3;
        }
        if (!aip::DecodeCodePageText(CP_UTF8, data, size, result.output, 0))
        {
            aip::DecodeCodePageText(CP_ACP, data, size, result.output, 0);
        }
    }
    if (result.outputTruncated)
    {
        result.output += L"\r\n[ADB output was truncated after 1 MiB.]";
    }
    cleanup();
    return result;
}

bool OutputReportsFailure(const std::wstring& output)
{
    std::wstring lower = aip::ToLower(output);
    // Match only line-anchored ADB/error prefixes so benign stdout returned
    // with exit code 0 (e.g. package names, filenames, logs) cannot trigger
    // false-positive transport-failure detection.
    static const wchar_t* linePrefixes[] =
    {
        L"adb: error:",
        L"adb: failed",
        L"error: device",
        L"error: no devices",
        L"error: more than one",
        L"error: closed",
        L"error: protocol fault",
        L"error: transport",
        L"error: cannot connect",
        L"error: failed to",
        L"error: unknown host service",
        L"failed to connect",
        L"cannot connect to",
        L"unable to connect to",
        L"adb server didn't ack",
        L"daemon still not running",
        L"* daemon still not running"
    };
    size_t lineStart = 0;
    while (lineStart < lower.size())
    {
        size_t lineEnd = lower.find_first_of(L"\r\n", lineStart);
        if (lineEnd == std::wstring::npos)
        {
            lineEnd = lower.size();
        }
        size_t pos = lineStart;
        while (pos < lineEnd && (lower[pos] == L' ' || lower[pos] == L'\t'))
        {
            ++pos;
        }
        for (const wchar_t* prefix : linePrefixes)
        {
            const size_t prefixLen = wcslen(prefix);
            if (lineEnd - pos >= prefixLen && lower.compare(pos, prefixLen, prefix) == 0)
            {
                return true;
            }
        }
        lineStart = lineEnd + 1;
    }
    return false;
}

CommandResult RunAdb(
    const std::wstring& adbSetting,
    const std::wstring& executableDirectory,
    const std::vector<std::wstring>& arguments,
    DWORD timeoutMs = kAdbTimeoutMs)
{
    CommandResult result;
    std::wstring adbPath;
    std::wstring error;
    if (!ResolveAdbExecutable(adbSetting, executableDirectory, adbPath, error))
    {
        result.win32Error = GetLastError();
        result.output = error;
        return result;
    }

    result = RunProcessCapture(adbPath, arguments, timeoutMs);
    result.succeeded = result.launched && !result.timedOut && result.win32Error == ERROR_SUCCESS &&
        result.exitCode == 0 && !OutputReportsFailure(result.output);
    return result;
}

std::wstring SafeFileNameComponent(const std::wstring& value)
{
    std::wstring result;
    result.reserve(value.size());
    for (wchar_t ch : value)
    {
        result.push_back((iswalnum(ch) != 0 || ch == L'-' || ch == L'_') ? ch : L'_');
    }
    while (!result.empty() && result.back() == L'_')
    {
        result.pop_back();
    }
    return result.empty() ? L"device" : result;
}

std::wstring BuildScreenshotPath(const std::wstring& directory, const Device& device)
{
    SYSTEMTIME now = {};
    GetLocalTime(&now);
    wchar_t timestamp[64] = {};
    swprintf_s(timestamp,
        L"%04u%02u%02u_%02u%02u%02u_%03u.png",
        now.wYear,
        now.wMonth,
        now.wDay,
        now.wHour,
        now.wMinute,
        now.wSecond,
        now.wMilliseconds);
    return aip::PathJoin(directory, SafeFileNameComponent(device.name) + L"_" + timestamp);
}

CommandResult RunScreenshot(const CommandRequest& request)
{
    CommandResult result;
    std::wstring adbPath;
    std::wstring resolveError;
    if (!ResolveAdbExecutable(request.adbSetting, request.executableDirectory, adbPath, resolveError))
    {
        result.win32Error = GetLastError();
        result.output = resolveError;
        return result;
    }

    aip::EnsureDirectory(request.screenshotsDirectory);
    DWORD attrs = GetFileAttributesW(request.screenshotsDirectory.c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES || (attrs & FILE_ATTRIBUTE_DIRECTORY) == 0)
    {
        result.win32Error = attrs == INVALID_FILE_ATTRIBUTES ? GetLastError() : ERROR_DIRECTORY;
        result.output = L"Could not create screenshot directory: " + request.screenshotsDirectory + L"\r\n" +
            GetLastErrorMessage(result.win32Error);
        return result;
    }

    std::wstring target = BuildScreenshotPath(request.screenshotsDirectory, request.device);
    std::wstring temporary = target + L".tmp." + std::to_wstring(GetCurrentProcessId()) + L"." + std::to_wstring(GetTickCount64());
    HANDLE output = CreateFileW(
        temporary.c_str(),
        GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr,
        CREATE_NEW,
        FILE_ATTRIBUTE_NORMAL,
        nullptr);
    if (output == INVALID_HANDLE_VALUE)
    {
        result.win32Error = GetLastError();
        result.output = L"Could not create screenshot file: " + GetLastErrorMessage(result.win32Error);
        return result;
    }

    result = RunProcessCapture(adbPath, request.arguments, kAdbTimeoutMs, output);
    if (!CloseHandle(output) && result.win32Error == ERROR_SUCCESS)
    {
        result.win32Error = GetLastError();
    }
    const bool processOk = result.launched && !result.timedOut && result.win32Error == ERROR_SUCCESS && result.exitCode == 0;
    result.succeeded = false;
    if (processOk)
    {
        LARGE_INTEGER size = {};
        HANDLE verify = CreateFileW(temporary.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        DWORD verifyError = ERROR_SUCCESS;
        bool valid = false;
        if (verify == INVALID_HANDLE_VALUE)
        {
            verifyError = GetLastError();
        }
        else if (!GetFileSizeEx(verify, &size))
        {
            verifyError = GetLastError();
        }
        else if (size.QuadPart < 8)
        {
            verifyError = ERROR_INVALID_DATA;
        }
        else
        {
            static const unsigned char kPngSignature[8] = { 0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A };
            unsigned char header[8] = {};
            DWORD bytesRead = 0;
            if (!ReadFile(verify, header, sizeof(header), &bytesRead, nullptr))
            {
                verifyError = GetLastError();
            }
            else if (bytesRead != sizeof(header) || std::memcmp(header, kPngSignature, sizeof(header)) != 0)
            {
                verifyError = ERROR_INVALID_DATA;
            }
            else
            {
                valid = true;
            }
        }
        if (verify != INVALID_HANDLE_VALUE)
        {
            CloseHandle(verify);
        }
        if (valid && MoveFileExW(temporary.c_str(), target.c_str(), MOVEFILE_WRITE_THROUGH))
        {
            result.succeeded = true;
            result.screenshotPath = target;
        }
        else
        {
            result.succeeded = false;
            result.win32Error = verifyError == ERROR_SUCCESS ? GetLastError() : verifyError;
            result.output += L"\r\nThe screenshot was not saved: " + GetLastErrorMessage(result.win32Error);
            DeleteFileW(temporary.c_str());
        }
    }
    else
    {
        DeleteFileW(temporary.c_str());
    }
    return result;
}

CommandResult ExecuteRequest(const CommandRequest& request)
{
    CommandResult result = request.kind == CommandKind::Screenshot
        ? RunScreenshot(request)
        : RunAdb(request.adbSetting, request.executableDirectory, request.arguments);
    result.kind = request.kind;
    result.action = request.action;
    result.deviceSerial = request.device.serial;
    return result;
}

void SetWindowTextSafe(HWND window, const std::wstring& text)
{
    if (window != nullptr)
    {
        SetWindowTextW(window, text.c_str());
    }
}

void AddWrappedOutputLine(HDC dc, const std::wstring& line, int maximumWidth)
{
    if (line.empty())
    {
        SendMessageW(g_outputText, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L""));
        return;
    }

    size_t start = 0;
    while (start < line.size())
    {
        const int remaining = static_cast<int>(std::min<size_t>(line.size() - start, static_cast<size_t>(INT_MAX)));
        int fit = 0;
        SIZE measured = {};
        if (!GetTextExtentExPointW(dc, line.c_str() + start, remaining, maximumWidth, &fit, nullptr, &measured))
        {
            fit = remaining;
        }
        if (fit <= 0)
        {
            fit = 1;
        }

        size_t end = start + static_cast<size_t>(fit);
        if (end >= line.size())
        {
            SendMessageW(g_outputText, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(line.substr(start).c_str()));
            break;
        }

        size_t lineEnd = end;
        if (line[end] != L' ' && line[end] != L'\t')
        {
            size_t lastBreak = line.find_last_of(L" \t", end - 1);
            if (lastBreak != std::wstring::npos && lastBreak > start)
            {
                lineEnd = lastBreak;
            }
        }
        SendMessageW(g_outputText, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(line.substr(start, lineEnd - start).c_str()));
        start = lineEnd;
        while (start < line.size() && (line[start] == L' ' || line[start] == L'\t'))
        {
            ++start;
        }
    }
}

void ReflowActivityOutput()
{
    if (g_outputText == nullptr)
    {
        return;
    }

    SendMessageW(g_outputText, LB_RESETCONTENT, 0, 0);
    RECT client = {};
    GetClientRect(g_outputText, &client);
    int maximumWidth = std::max<int>(ScaleForWindow(g_window, 24),
        static_cast<int>(client.right - client.left) - ScaleForWindow(g_window, 12) - GetSystemMetrics(SM_CXVSCROLL));
    HDC dc = GetDC(g_outputText);
    HGDIOBJ previousFont = SelectObject(dc, g_buttonFont != nullptr ? g_buttonFont : GetStockObject(DEFAULT_GUI_FONT));
    for (const std::wstring& line : g_outputLines)
    {
        AddWrappedOutputLine(dc, line, maximumWidth);
    }
    SelectObject(dc, previousFont);
    ReleaseDC(g_outputText, dc);

    int count = static_cast<int>(SendMessageW(g_outputText, LB_GETCOUNT, 0, 0));
    if (count > 0)
    {
        SendMessageW(g_outputText, LB_SETTOPINDEX, static_cast<WPARAM>(count - 1), 0);
    }
}

void AppendOutput(const std::wstring& text)
{
    if (text.empty())
    {
        return;
    }

    size_t start = 0;
    while (start <= text.size())
    {
        size_t end = text.find_first_of(L"\r\n", start);
        g_outputLines.push_back(end == std::wstring::npos ? text.substr(start) : text.substr(start, end - start));
        if (end == std::wstring::npos)
        {
            break;
        }
        start = end + 1;
        if (start < text.size() && text[end] == L'\r' && text[start] == L'\n')
        {
            ++start;
        }
    }

    while (g_outputLines.size() > 1000)
    {
        g_outputLines.erase(g_outputLines.begin());
    }
    ReflowActivityOutput();
}

void ClearOutput()
{
    g_outputLines.clear();
    ReflowActivityOutput();
    Log(L"info", L"Activity output cleared from the window.");
}

void SetBusy(bool busy)
{
    g_busy = busy;
    for (HWND control : g_actionControls)
    {
        EnableWindow(control, !busy);
    }
    // The request already owns a copy of the selected device, so leaving the
    // list enabled is safe and avoids Windows repainting it as a white disabled
    // control while ADB is working.
    SetWindowTextSafe(g_statusText, busy ? L"Running ADB command..." : L"Ready");
    UpdateTrayState();
    InvalidateRect(g_window, nullptr, FALSE);
    if (!busy && g_exitRequested)
    {
        g_exitRequested = false;
        g_reloadRequested = false;
        if (g_window != nullptr)
        {
            PostMessageW(g_window, WM_CLOSE, 0, 0);
        }
        return;
    }
    if (!busy && g_reloadRequested)
    {
        g_reloadRequested = false;
        ReloadConfiguration();
    }
}

int SelectedDeviceIndex()
{
    if (g_deviceList == nullptr)
    {
        return -1;
    }
    int row = ListView_GetNextItem(g_deviceList, -1, LVNI_SELECTED);
    if (row < 0)
    {
        return -1;
    }
    LVITEMW item = {};
    item.mask = LVIF_PARAM;
    item.iItem = row;
    if (!ListView_GetItem(g_deviceList, &item) || item.lParam < 0 ||
        static_cast<size_t>(item.lParam) >= g_devices.size())
    {
        return -1;
    }
    return static_cast<int>(item.lParam);
}

std::wstring SelectedTargetForTooltip()
{
    int selected = SelectedDeviceIndex();
    if (selected >= 0)
    {
        return g_devices[static_cast<size_t>(selected)].serial;
    }
    return L"<selected device>";
}

std::wstring TooltipForAction(int id)
{
    const std::wstring target = SelectedTargetForTooltip();
    const std::wstring scopedPrefix = L"adb -s " + target + L" ";
    switch (id)
    {
    case IdConnect:
        return L"Connects the selected TV without restarting the ADB server.\r\nRuns: adb connect " + target;
    case IdRefreshState:
        return L"Reads the selected TV's current ADB connection state.\r\nRuns: " + scopedPrefix + L"get-state";
    case IdDeviceList:
        return L"Scans connected USB and wireless devices, then refreshes this list.\r\nRuns: adb devices -l";
    case IdAddDevice:
        return L"Adds a named TV entry to the local [Devices] configuration.\r\nNo ADB command is run.";
    case IdEditDevice:
        return L"Edits the selected [Devices] entry in the local configuration.\r\nNo ADB command is run.";
    case IdRemoveDevice:
        return L"Removes the selected [Devices] entry from the local configuration.\r\nNo ADB command is run.";
    case IdPower:
        return L"Sends the Android Power key event to the selected TV.\r\nRuns: " + scopedPrefix + L"shell input keyevent 26";
    case IdHome:
        return L"Sends the Android Home key event to the selected TV.\r\nRuns: " + scopedPrefix + L"shell input keyevent 3";
    case IdBack:
        return L"Sends the Android Back key event to the selected TV.\r\nRuns: " + scopedPrefix + L"shell input keyevent 4";
    case IdVolumeDown:
        return L"Sends the Android Volume Down key event to the selected TV.\r\nRuns: " + scopedPrefix + L"shell input keyevent 25";
    case IdMute:
        return L"Sends the Android Mute key event to the selected TV.\r\nRuns: " + scopedPrefix + L"shell input keyevent 164";
    case IdVolumeUp:
        return L"Sends the Android Volume Up key event to the selected TV.\r\nRuns: " + scopedPrefix + L"shell input keyevent 24";
    case IdScreenshot:
        return L"Captures a PNG screenshot and saves it in the local Screenshots folder.\r\nRuns: " + scopedPrefix + L"exec-out screencap -p";
    case IdReboot:
        return L"Reboots the selected TV after confirmation.\r\nRuns: " + scopedPrefix + L"reboot";
    case IdOpenShell:
        return L"Opens a separate Command Prompt connected to the selected TV.\r\nRuns: " + scopedPrefix + L"shell";
    case IdDisconnectSelected:
        return L"Disconnects only the selected network TV; the ADB server stays running.\r\nRuns: adb disconnect " + target;
    case IdDisconnectAll:
        return L"Disconnects every network device known to this ADB server after confirmation.\r\nRuns: adb disconnect";
    case IdClearOutput:
        return L"Clears only the activity display in this window.\r\nNo ADB command is run.";
    default:
        return L"Action details are unavailable.";
    }
}

void CreateActionTooltips(HWND parent)
{
    g_tooltipWindow = CreateWindowExW(
        WS_EX_TOPMOST,
        TOOLTIPS_CLASSW,
        nullptr,
        WS_POPUP | TTS_ALWAYSTIP | TTS_BALLOON | TTS_NOPREFIX,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        parent,
        nullptr,
        g_instance,
        nullptr);
    if (g_tooltipWindow != nullptr)
    {
        SendMessageW(g_tooltipWindow, TTM_SETMAXTIPWIDTH, 0, ScaleForWindow(parent, 460));
        SendMessageW(g_tooltipWindow, TTM_SETDELAYTIME, TTDT_INITIAL, 300);
        SendMessageW(g_tooltipWindow, TTM_ACTIVATE, TRUE, 0);
        ApplyThemeToControl(g_tooltipWindow);
    }
}

void RegisterActionTooltip(HWND control)
{
    if (g_tooltipWindow == nullptr || control == nullptr)
    {
        return;
    }

    TOOLINFOW tool = {};
    tool.cbSize = sizeof(tool);
    tool.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
    tool.hwnd = g_window;
    tool.uId = reinterpret_cast<UINT_PTR>(control);
    auto item = g_actionTooltipTexts.emplace(control, TooltipForAction(GetDlgCtrlID(control))).first;
    tool.lpszText = const_cast<wchar_t*>(item->second.c_str());
    SendMessageW(g_tooltipWindow, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&tool));
}

void UpdateActionTooltips()
{
    if (g_tooltipWindow == nullptr)
    {
        return;
    }

    for (HWND control : g_actionControls)
    {
        auto& text = g_actionTooltipTexts[control];
        text = TooltipForAction(GetDlgCtrlID(control));
        TOOLINFOW tool = {};
        tool.cbSize = sizeof(tool);
        tool.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
        tool.hwnd = g_window;
        tool.uId = reinterpret_cast<UINT_PTR>(control);
        tool.lpszText = const_cast<wchar_t*>(text.c_str());
        SendMessageW(g_tooltipWindow, TTM_UPDATETIPTEXTW, 0, reinterpret_cast<LPARAM>(&tool));
    }
}

bool GetSelectedDevice(Device& device)
{
    int index = SelectedDeviceIndex();
    if (index < 0)
    {
        MessageBoxW(g_window, L"Select a TV first.", kWindowTitle, MB_OK | MB_ICONINFORMATION);
        return false;
    }
    device = g_devices[static_cast<size_t>(index)];
    return true;
}

void UpdateDeviceRow(size_t index)
{
    if (index >= g_devices.size() || g_deviceList == nullptr)
    {
        return;
    }
    int row = -1;
    LVFINDINFOW find = {};
    find.flags = LVFI_PARAM;
    find.lParam = static_cast<LPARAM>(index);
    row = ListView_FindItem(g_deviceList, -1, &find);
    if (row >= 0)
    {
        ListView_SetItemText(g_deviceList, row, 2, const_cast<wchar_t*>(g_devices[index].status.c_str()));
    }
}

void SetDeviceStatus(const std::wstring& serial, const std::wstring& status)
{
    for (size_t i = 0; i < g_devices.size(); ++i)
    {
        if (g_devices[i].serial == serial)
        {
            g_devices[i].status = status;
            UpdateDeviceRow(i);
        }
    }
}

bool LoadDevicesFromConfiguration(std::wstring& error)
{
    error.clear();
    std::vector<aip::IniSectionData> document;
    if (!aip::LoadIniDocument(g_config->Path(), document))
    {
        error = L"Could not read the configuration file:\r\n" + g_config->Path() + L"\r\n\r\n" +
            GetLastErrorMessage(GetLastError());
        return false;
    }

    std::vector<Device> loaded;
    for (const auto& section : document)
    {
        if (!aip::IniEquals(section.name, L"Devices"))
        {
            continue;
        }
        for (const auto& entry : section.entries)
        {
            std::wstring name = aip::Trim(entry.key);
            std::wstring host;
            if (!IsSafeDeviceName(name) || !TryNormalizeDeviceEndpoint(entry.value, host))
            {
                Log(L"warning", L"Ignored invalid [Devices] entry: " + name + L" = " + aip::Trim(entry.value));
                continue;
            }
            Device device;
            device.name = name;
            device.host = host;
            device.serial = SerialForConfiguredEndpoint(host);
            for (const Device& previous : g_devices)
            {
                if (previous.serial == device.serial)
                {
                    device.status = previous.status;
                    break;
                }
            }
            for (const Device& discovered : g_discoveredDevices)
            {
                if (discovered.serial == device.serial)
                {
                    device.status = discovered.status;
                    break;
                }
            }
            loaded.push_back(std::move(device));
        }
    }

    if (loaded.empty())
    {
        error = L"No valid TV entries were found in [Devices].\r\n\r\nEdit:\r\n" + g_config->Path();
        return false;
    }

    for (const Device& discovered : g_discoveredDevices)
    {
        bool alreadyConfigured = std::any_of(loaded.begin(), loaded.end(), [&](const Device& device) {
            return device.serial == discovered.serial;
        });
        if (!alreadyConfigured)
        {
            loaded.push_back(discovered);
        }
    }
    g_devices = std::move(loaded);
    return true;
}

bool EnsureInitialConfiguration(std::wstring& error)
{
    error.clear();
    DWORD attributes = GetFileAttributesW(g_config->Path().c_str());
    if (attributes != INVALID_FILE_ATTRIBUTES)
    {
        if ((attributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
        {
            error = L"The configuration path is a directory, not a file:\r\n" + g_config->Path();
            SetLastError(ERROR_DIRECTORY);
            return false;
        }
        return true;
    }

    DWORD lookupError = GetLastError();
    if (lookupError != ERROR_FILE_NOT_FOUND && lookupError != ERROR_PATH_NOT_FOUND)
    {
        error = L"Could not access the configuration file:\r\n" + g_config->Path() + L"\r\n\r\n" +
            GetLastErrorMessage(lookupError);
        return false;
    }
    if (!g_config->EnsureDefaults(kConfigDefaults, ARRAYSIZE(kConfigDefaults)))
    {
        error = L"Could not create the initial configuration file:\r\n" + g_config->Path() + L"\r\n\r\n" +
            GetLastErrorMessage(GetLastError());
        return false;
    }
    return true;
}

bool ApplyCommandLineConfiguration(const CommandLineOptions& options, std::wstring& error,
    const StartupCommit& startupCommit = CommitStartupSettings)
{
    error.clear();
    if (options.settings.empty() && options.removedDevices.empty())
    {
        return true;
    }

    DWORD writeError = ERROR_SUCCESS;
    std::wstring detail;
    bool startupExplicit = false, startupDesired = false;
    for (auto setting : options.settings)
    {
        if (!ValidateCommandLineSetting(setting, error)) return false;
        if (setting.section == L"Settings" && setting.key == L"RunAtStartup")
        {
            startupExplicit = true;
            startupDesired = setting.value == L"1";
        }
    }
    auto mutateSettings = [&](std::wstring& text)
    {
        for (auto setting : options.settings)
        {
            if (!ValidateCommandLineSetting(setting, detail)) return false;
            if (!aip::WriteIniValueToText(
                    text,
                    setting.section.c_str(),
                    setting.key.c_str(),
                    setting.value,
                    kConfigHeader))
            {
                writeError = GetLastError();
                detail = L"Could not save " + setting.section + L"." + setting.key + L".";
                return false;
            }
        }

        for (const std::wstring& name : options.removedDevices)
        {
            bool removed = false;
            if (!aip::RemoveIniValueFromText(text, L"Devices", name.c_str(), &removed) || !removed)
            {
                writeError = removed ? GetLastError() : ERROR_NOT_FOUND;
                detail = L"Configured device not found: " + name;
                SetLastError(writeError);
                return false;
            }
        }

        size_t validDeviceCount = 0;
        for (const aip::IniSectionData& section : aip::ParseIniDocument(text))
        {
            if (!aip::IniEquals(section.name, L"Devices"))
            {
                continue;
            }
            for (const auto& entry : section.entries)
            {
                std::wstring endpoint;
                if (IsSafeDeviceName(aip::Trim(entry.key)) &&
                    TryNormalizeDeviceEndpoint(entry.value, endpoint))
                {
                    ++validDeviceCount;
                }
            }
        }
        if (validDeviceCount == 0)
        {
            writeError = ERROR_INVALID_DATA;
            detail = L"At least one valid [Devices] entry must remain.";
            SetLastError(writeError);
            return false;
        }
        ApplicationSettings prospective;
        if (!ParseApplicationSettings(text, prospective, detail))
        {
            writeError = ERROR_INVALID_DATA;
            SetLastError(writeError);
            return false;
        }
        return true;
    };
    bool saved = startupExplicit
        ? startupCommit(startupDesired, mutateSettings, error)
        : g_config->MutateFresh(mutateSettings);
    if (!saved)
    {
        DWORD resultError = writeError == ERROR_SUCCESS ? GetLastError() : writeError;
        if (!detail.empty()) error = detail;
        if (error.empty()) error = L"Could not update the configuration.";
        error += L"\r\n" + GetLastErrorMessage(resultError);
        return false;
    }
    return true;
}

void PopulateDeviceList()
{
    std::wstring selectedSerial;
    int selected = SelectedDeviceIndex();
    if (selected >= 0)
    {
        selectedSerial = g_devices[static_cast<size_t>(selected)].serial;
    }
    ListView_DeleteAllItems(g_deviceList);
    for (size_t i = 0; i < g_devices.size(); ++i)
    {
        LVITEMW item = {};
        item.mask = LVIF_TEXT | LVIF_PARAM;
        item.iItem = static_cast<int>(i);
        item.pszText = const_cast<wchar_t*>(g_devices[i].name.c_str());
        item.lParam = static_cast<LPARAM>(i);
        int row = ListView_InsertItem(g_deviceList, &item);
        ListView_SetItemText(g_deviceList, row, 1, const_cast<wchar_t*>(g_devices[i].host.c_str()));
        ListView_SetItemText(g_deviceList, row, 2, const_cast<wchar_t*>(g_devices[i].status.c_str()));
    }

    if (!g_devices.empty())
    {
        int select = 0;
        for (size_t i = 0; i < g_devices.size(); ++i)
        {
            if (g_devices[i].serial == selectedSerial)
            {
                select = static_cast<int>(i);
                break;
            }
        }
        ListView_SetItemState(g_deviceList, select, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    }
    UpdateActionTooltips();
}

void SelectDeviceByName(const std::wstring& name)
{
    for (size_t i = 0; i < g_devices.size(); ++i)
    {
        if (aip::IniEquals(g_devices[i].name, name.c_str()))
        {
            ListView_SetItemState(g_deviceList, static_cast<int>(i), LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
            ListView_EnsureVisible(g_deviceList, static_cast<int>(i), FALSE);
            return;
        }
    }
}

bool IsNetworkAdbSerial(const std::wstring& serial)
{
    std::wstring endpoint;
    return TryNormalizeDeviceEndpoint(serial, endpoint) && endpoint.find(L':') != std::wstring::npos;
}

bool IsSafeAdbSerial(const std::wstring& serial)
{
    if (serial.empty() || serial.front() == L'-')
    {
        return false;
    }
    return std::none_of(serial.begin(), serial.end(), [](wchar_t ch) {
        return ch <= 0x20 || ch == 0x7f || iswspace(ch) != 0;
    });
}

bool TryParseKnownAdbDeviceState(const std::wstring& line, size_t stateStart, std::wstring& state)
{
    static const wchar_t* const kSingleTokenStates[] = {
        L"device",
        L"offline",
        L"unauthorized",
        L"recovery",
        L"sideload",
        L"bootloader",
        L"authorizing",
        L"connecting"
    };
    const std::wstring noPermissions = L"no permissions";
    if (line.compare(stateStart, noPermissions.size(), noPermissions) == 0)
    {
        size_t after = stateStart + noPermissions.size();
        if (after == line.size() || line[after] == L' ' || line[after] == L'\t')
        {
            state = noPermissions;
            return true;
        }
    }
    size_t stateEnd = line.find_first_of(L" \t", stateStart);
    std::wstring token = line.substr(stateStart, stateEnd == std::wstring::npos ? std::wstring::npos : stateEnd - stateStart);
    for (const wchar_t* known : kSingleTokenStates)
    {
        if (token == known)
        {
            state = token;
            return true;
        }
    }
    return false;
}

size_t MergeDiscoveredAdbDevices(const std::wstring& output)
{
    std::vector<Device> discovered;
    bool sawHeader = false;
    size_t start = 0;
    while (start < output.size())
    {
        size_t end = output.find_first_of(L"\r\n", start);
        std::wstring line = aip::Trim(output.substr(start, end == std::wstring::npos ? std::wstring::npos : end - start));
        if (line.rfind(L"List of devices attached", 0) == 0)
        {
            sawHeader = true;
        }
        else if (sawHeader && !line.empty() && line.front() != L'*')
        {
            size_t serialEnd = line.find_first_of(L" \t");
            if (serialEnd != std::wstring::npos)
            {
                std::wstring serial = line.substr(0, serialEnd);
                size_t stateStart = line.find_first_not_of(L" \t", serialEnd);
                std::wstring state;
                if (IsSafeAdbSerial(serial) &&
                    stateStart != std::wstring::npos &&
                    TryParseKnownAdbDeviceState(line, stateStart, state) &&
                    !std::any_of(discovered.begin(), discovered.end(), [&](const Device& device) {
                    return device.serial == serial;
                }))
                {
                    Device device;
                    device.name = (IsNetworkAdbSerial(serial) ? L"Wireless — " : L"USB / local — ") + serial;
                    device.host = serial;
                    device.serial = serial;
                    device.status = state;
                    device.isConfigured = false;
                    discovered.push_back(std::move(device));
                }
            }
        }

        if (end == std::wstring::npos)
        {
            break;
        }
        start = end + 1;
        if (start < output.size() && output[end] == L'\r' && output[start] == L'\n')
        {
            ++start;
        }
    }

    g_discoveredDevices = std::move(discovered);
    std::vector<Device> merged;
    for (const Device& existing : g_devices)
    {
        if (!existing.isConfigured)
        {
            continue;
        }
        Device configured = existing;
        auto match = std::find_if(g_discoveredDevices.begin(), g_discoveredDevices.end(), [&](const Device& device) {
            return device.serial == configured.serial;
        });
        configured.status = match == g_discoveredDevices.end() ? L"Not connected" : match->status;
        merged.push_back(std::move(configured));
    }
    for (const Device& device : g_discoveredDevices)
    {
        bool alreadyConfigured = std::any_of(merged.begin(), merged.end(), [&](const Device& configured) {
            return configured.serial == device.serial;
        });
        if (!alreadyConfigured)
        {
            merged.push_back(device);
        }
    }
    g_devices = std::move(merged);
    PopulateDeviceList();
    return g_discoveredDevices.size();
}

void ReloadConfiguration()
{
    if (g_busy)
    {
        return;
    }
    std::wstring error;
    ApplicationSettings settings;
    if (!ReadApplicationSettings(settings, error) || !LoadDevicesFromConfiguration(error))
    {
        Log(L"error", error);
        MessageBoxW(g_window, error.c_str(), kWindowTitle, MB_OK | MB_ICONERROR);
        return;
    }
    g_settings = std::move(settings);
    g_themeMode = g_settings.theme;
    ConfigureLogger();
    ReconcileStartup();
    ApplyCurrentTheme();
    UpdateTrayState();
    PopulateDeviceList();
    AppendOutput(L"Configuration reloaded from: " + g_config->Path());
    Log(L"info", L"Configuration reloaded.");
    if (!g_startupError.empty()) AppendOutput(L"Startup could not be applied: " + g_startupError);
}

void SaveSettingAndReload(const wchar_t* key, const std::wstring& value)
{
    if (g_busy) return;
    CommandLineOptions options;
    std::wstring error;
    if (!QueueCommandLineSetting(options, L"Settings", key, value, error) ||
        !ApplyCommandLineConfiguration(options, error))
    {
        MessageBoxW(g_window, error.c_str(), kWindowTitle, MB_OK | MB_ICONERROR);
        return;
    }
    ReloadConfiguration();
}

bool SaveDeviceToConfiguration(
    const std::wstring& originalName,
    const std::wstring& name,
    std::wstring& host,
    std::wstring& error)
{
    error.clear();
    if (!IsSafeDeviceName(name))
    {
        error = L"Enter a display name up to 80 characters. Control characters and [ ] are not allowed.";
        return false;
    }
    std::wstring endpoint;
    if (!TryNormalizeDeviceEndpoint(host, endpoint))
    {
        error = L"Enter a hostname, IPv4 address, or bracketed IPv6 address (e.g. [fe80::1]), optionally followed by :port (1-65535). Port 5555 is used when omitted.";
        return false;
    }
    host = endpoint;

    DWORD writeError = ERROR_SUCCESS;
    bool saved = g_config->MutateFresh([&](std::wstring& text) {
        std::vector<aip::IniSectionData> document = aip::ParseIniDocument(text);
        for (const auto& section : document)
        {
            if (!aip::IniEquals(section.name, L"Devices"))
            {
                continue;
            }
            for (const auto& entry : section.entries)
            {
                if (aip::IniEquals(entry.key, name.c_str()) &&
                    (originalName.empty() || !aip::IniEquals(entry.key, originalName.c_str())))
                {
                    writeError = ERROR_ALREADY_EXISTS;
                    SetLastError(writeError);
                    return false;
                }
            }
        }

        if (!originalName.empty() && !aip::IniEquals(originalName, name.c_str()))
        {
            bool removed = false;
            if (!aip::RemoveIniValueFromText(text, L"Devices", originalName.c_str(), &removed) || !removed)
            {
                writeError = ERROR_NOT_FOUND;
                SetLastError(writeError);
                return false;
            }
        }
        if (!aip::WriteIniValueToText(text, L"Devices", name.c_str(), host))
        {
            writeError = GetLastError();
            return false;
        }
        return true;
    });
    if (!saved)
    {
        DWORD resultError = writeError == ERROR_SUCCESS ? GetLastError() : writeError;
        if (resultError == ERROR_ALREADY_EXISTS)
        {
            error = L"A device named \"" + name + L"\" already exists.";
        }
        else if (resultError == ERROR_NOT_FOUND)
        {
            error = L"The device was changed outside this window. Reload the list and try again.";
        }
        else
        {
            error = L"Could not save the device:\r\n" + GetLastErrorMessage(resultError);
        }
        return false;
    }
    return true;
}

bool RemoveDeviceFromConfiguration(const std::wstring& name, std::wstring& error)
{
    error.clear();
    DWORD writeError = ERROR_SUCCESS;
    bool removed = g_config->MutateFresh([&](std::wstring& text) {
        size_t configuredCount = 0;
        for (const aip::IniSectionData& section : aip::ParseIniDocument(text))
        {
            if (!aip::IniEquals(section.name, L"Devices"))
            {
                continue;
            }
            for (const auto& entry : section.entries)
            {
                std::wstring endpoint;
                if (IsSafeDeviceName(aip::Trim(entry.key)) &&
                    TryNormalizeDeviceEndpoint(entry.value, endpoint))
                {
                    ++configuredCount;
                }
            }
        }
        if (configuredCount <= 1)
        {
            writeError = ERROR_INVALID_DATA;
            SetLastError(writeError);
            return false;
        }
        bool didRemove = false;
        if (!aip::RemoveIniValueFromText(text, L"Devices", name.c_str(), &didRemove) || !didRemove)
        {
            writeError = ERROR_NOT_FOUND;
            SetLastError(writeError);
            return false;
        }
        return true;
    });
    if (!removed)
    {
        DWORD resultError = writeError == ERROR_SUCCESS ? GetLastError() : writeError;
        if (resultError == ERROR_INVALID_DATA)
        {
            error = L"Keep at least one device in the list. Add another device before removing this one.";
        }
        else if (resultError == ERROR_NOT_FOUND)
        {
            error = L"The device was changed outside this window. Reload the list and try again.";
        }
        else
        {
            error = L"Could not remove the device:\r\n" + GetLastErrorMessage(resultError);
        }
        return false;
    }
    return true;
}

void LayoutDeviceEditor(HWND window)
{
    RECT client = {};
    GetClientRect(window, &client);
    const int margin = ScaleForWindow(window, 14);
    const int labelWidth = ScaleForWindow(window, 138);
    const int controlLeft = margin + labelWidth;
    const int controlWidth = std::max<int>(ScaleForWindow(window, 120), static_cast<int>(client.right) - controlLeft - margin);
    const int row1Y = ScaleForWindow(window, 20);
    const int row2Y = ScaleForWindow(window, 60);
    const int controlHeight = ScaleForWindow(window, 24);
    const int buttonWidth = ScaleForWindow(window, 86);
    const int buttonHeight = ScaleForWindow(window, 30);
    const int buttonGap = ScaleForWindow(window, 8);
    const int buttonY = static_cast<int>(client.bottom) - margin - buttonHeight;

    if (HWND nameLabel = GetDlgItem(window, IdEditorNameLabel))
    {
        MoveWindow(nameLabel, margin, row1Y, labelWidth - buttonGap, controlHeight, TRUE);
    }
    if (HWND hostLabel = GetDlgItem(window, IdEditorHostLabel))
    {
        MoveWindow(hostLabel, margin, row2Y, labelWidth - buttonGap, controlHeight, TRUE);
    }
    MoveWindow(GetDlgItem(window, IdEditorName), controlLeft, row1Y, controlWidth, controlHeight, TRUE);
    MoveWindow(GetDlgItem(window, IdEditorHost), controlLeft, row2Y, controlWidth, controlHeight, TRUE);
    MoveWindow(GetDlgItem(window, IdEditorSave), static_cast<int>(client.right) - margin - buttonWidth * 2 - buttonGap, buttonY, buttonWidth, buttonHeight, TRUE);
    MoveWindow(GetDlgItem(window, IDCANCEL), static_cast<int>(client.right) - margin - buttonWidth, buttonY, buttonWidth, buttonHeight, TRUE);
}

LRESULT CALLBACK DeviceEditorProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    auto state = reinterpret_cast<DeviceEditorState*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    switch (message)
    {
    case WM_CREATE:
    {
        auto create = reinterpret_cast<CREATESTRUCTW*>(lParam);
        state = static_cast<DeviceEditorState*>(create->lpCreateParams);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(state));
        HFONT font = g_buttonFont != nullptr ? g_buttonFont : static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
        HWND nameLabel = CreateWindowExW(0, L"STATIC", L"Display name:", WS_CHILD | WS_VISIBLE, 0, 0, 0, 0, window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IdEditorNameLabel)), g_instance, nullptr);
        HWND hostLabel = CreateWindowExW(0, L"STATIC", L"Address / port:", WS_CHILD | WS_VISIBLE, 0, 0, 0, 0, window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IdEditorHostLabel)), g_instance, nullptr);
        HWND name = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", state ? state->name.c_str() : L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL, 0, 0, 0, 0, window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IdEditorName)), g_instance, nullptr);
        HWND host = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", state ? state->host.c_str() : L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL, 0, 0, 0, 0, window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IdEditorHost)), g_instance, nullptr);
        HWND save = CreateWindowExW(0, L"BUTTON", L"Save", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, 0, 0, 0, 0, window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IdEditorSave)), g_instance, nullptr);
        HWND cancel = CreateWindowExW(0, L"BUTTON", L"Cancel", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 0, 0, 0, 0, window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDCANCEL)), g_instance, nullptr);
        if (!nameLabel || !hostLabel || !name || !host || !save || !cancel)
        {
            return -1;
        }
        for (HWND control : { nameLabel, hostLabel, name, host, save, cancel })
        {
            SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
            ApplyThemeToControl(control);
        }
        ApplyThemeToWindow(window);
        LayoutDeviceEditor(window);
        SetFocus(name);
        return 0;
    }

    case WM_SIZE:
        LayoutDeviceEditor(window);
        return 0;

    case WM_COMMAND:
        if (LOWORD(wParam) == IdEditorSave)
        {
            if (state == nullptr)
            {
                return 0;
            }
            state->name = aip::Trim(GetWindowTextValue(GetDlgItem(window, IdEditorName)));
            state->host = aip::Trim(GetWindowTextValue(GetDlgItem(window, IdEditorHost)));
            if (!IsSafeDeviceName(state->name))
            {
                MessageBoxW(window, L"Enter a display name up to 80 characters. Control characters and [ ] are not allowed.", kWindowTitle, MB_OK | MB_ICONWARNING);
                SetFocus(GetDlgItem(window, IdEditorName));
                return 0;
            }
            if (!IsSafeDeviceHost(state->host))
            {
                MessageBoxW(window, L"Enter a hostname, IPv4 address, or bracketed IPv6 address (e.g. [fe80::1]), optionally followed by :port (1-65535). Port 5555 is used when omitted.", kWindowTitle, MB_OK | MB_ICONWARNING);
                SetFocus(GetDlgItem(window, IdEditorHost));
                return 0;
            }
            state->accepted = true;
            DestroyWindow(window);
            return 0;
        }
        if (LOWORD(wParam) == IDCANCEL)
        {
            DestroyWindow(window);
            return 0;
        }
        break;

    case WM_CLOSE:
        DestroyWindow(window);
        return 0;

    case WM_NCDESTROY:
        SetWindowLongPtrW(window, GWLP_USERDATA, 0);
        break;

    case WM_ERASEBKGND:
    {
        RECT client = {};
        GetClientRect(window, &client);
        FillRect(reinterpret_cast<HDC>(wParam), &client, g_windowBrush != nullptr ? g_windowBrush : reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1));
        return 1;
    }

    case WM_CTLCOLORSTATIC:
        SetTextColor(reinterpret_cast<HDC>(wParam), PrimaryTextColor());
        SetBkColor(reinterpret_cast<HDC>(wParam), WindowBackgroundColor());
        return reinterpret_cast<LRESULT>(g_windowBrush != nullptr ? g_windowBrush : GetSysColorBrush(COLOR_BTNFACE));

    case WM_CTLCOLOREDIT:
        SetTextColor(reinterpret_cast<HDC>(wParam), PrimaryTextColor());
        SetBkColor(reinterpret_cast<HDC>(wParam), SurfaceBackgroundColor());
        return reinterpret_cast<LRESULT>(g_surfaceBrush != nullptr ? g_surfaceBrush : GetSysColorBrush(COLOR_WINDOW));

    default:
        break;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

bool EnsureDeviceEditorClass()
{
    if (g_deviceEditorClassRegistered)
    {
        return true;
    }
    WNDCLASSEXW windowClass = {};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.hInstance = g_instance;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.hbrBackground = nullptr;
    windowClass.lpszClassName = kDeviceEditorClass;
    windowClass.lpfnWndProc = DeviceEditorProcedure;
    if (!RegisterClassExW(&windowClass) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
    {
        MessageBoxW(g_window, (L"Could not create the device editor:\r\n" + GetLastErrorMessage(GetLastError())).c_str(), kWindowTitle, MB_OK | MB_ICONERROR);
        return false;
    }
    g_deviceEditorClassRegistered = true;
    return true;
}

bool ShowDeviceEditor(const wchar_t* title, DeviceEditorState& state)
{
    if (!EnsureDeviceEditorClass())
    {
        return false;
    }
    HWND editor = CreateWindowExW(
        WS_EX_DLGMODALFRAME | WS_EX_CONTROLPARENT,
        kDeviceEditorClass,
        title,
        WS_CAPTION | WS_SYSMENU | WS_POPUP | WS_CLIPCHILDREN,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        ScaleForWindow(g_window, 480),
        ScaleForWindow(g_window, 154),
        g_window,
        nullptr,
        g_instance,
        &state);
    if (editor == nullptr)
    {
        MessageBoxW(g_window, (L"Could not open the device editor:\r\n" + GetLastErrorMessage(GetLastError())).c_str(), kWindowTitle, MB_OK | MB_ICONERROR);
        return false;
    }

    RECT parent = {};
    RECT editorRect = {};
    GetWindowRect(g_window, &parent);
    GetWindowRect(editor, &editorRect);
    SetWindowPos(
        editor,
        nullptr,
        parent.left + ((parent.right - parent.left) - (editorRect.right - editorRect.left)) / 2,
        parent.top + ((parent.bottom - parent.top) - (editorRect.bottom - editorRect.top)) / 2,
        0,
        0,
        SWP_NOSIZE | SWP_NOZORDER);

    EnableWindow(g_window, FALSE);
    ShowWindow(editor, SW_SHOW);
    SetForegroundWindow(editor);
    MSG message = {};
    BOOL result = 1;
    while (IsWindow(editor) && (result = GetMessageW(&message, nullptr, 0, 0)) > 0)
    {
        if (!IsDialogMessageW(editor, &message))
        {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
    if (IsWindow(editor))
    {
        DestroyWindow(editor);
    }
    EnableWindow(g_window, TRUE);
    SetForegroundWindow(g_window);
    if (result == 0)
    {
        PostQuitMessage(static_cast<int>(message.wParam));
    }
    return state.accepted;
}

void AddDevice()
{
    if (g_busy)
    {
        return;
    }
    DeviceEditorState editor;
    if (!ShowDeviceEditor(L"Add TV", editor))
    {
        return;
    }
    std::wstring error;
    if (!SaveDeviceToConfiguration(L"", editor.name, editor.host, error))
    {
        MessageBoxW(g_window, error.c_str(), kWindowTitle, MB_OK | MB_ICONERROR);
        return;
    }
    ReloadConfiguration();
    SelectDeviceByName(editor.name);
    AppendOutput(L"Added device: " + editor.name + L" (" + editor.host + L")");
    Log(L"info", L"Added device: " + editor.name + L" (" + editor.host + L").");
}

void EditSelectedDevice()
{
    if (g_busy)
    {
        return;
    }
    Device device;
    if (!GetSelectedDevice(device))
    {
        return;
    }
    if (!device.isConfigured)
    {
        MessageBoxW(g_window,
            L"This device was discovered from the current ADB server and is not a saved configuration entry.\r\n\r\n"
            L"Use Add TV to save a named wireless endpoint. USB devices remain available while ADB can see them.",
            kWindowTitle,
            MB_OK | MB_ICONINFORMATION);
        return;
    }
    DeviceEditorState editor;
    editor.name = device.name;
    editor.host = device.host;
    if (!ShowDeviceEditor(L"Edit TV", editor))
    {
        return;
    }
    std::wstring error;
    if (!SaveDeviceToConfiguration(device.name, editor.name, editor.host, error))
    {
        MessageBoxW(g_window, error.c_str(), kWindowTitle, MB_OK | MB_ICONERROR);
        return;
    }
    ReloadConfiguration();
    SelectDeviceByName(editor.name);
    AppendOutput(L"Updated device: " + editor.name + L" (" + editor.host + L")");
    Log(L"info", L"Updated device: " + editor.name + L" (" + editor.host + L").");
}

void RemoveSelectedDevice()
{
    if (g_busy)
    {
        return;
    }
    Device device;
    if (!GetSelectedDevice(device))
    {
        return;
    }
    if (!device.isConfigured)
    {
        MessageBoxW(g_window,
            UiString(L"DialogDiscoveredNotStored",
                L"This device was discovered from the current ADB server and is not stored in the local configuration.\r\n\r\n"
                L"It will disappear only when ADB no longer sees it or the device list is refreshed.").c_str(),
            kWindowTitle,
            MB_OK | MB_ICONINFORMATION);
        return;
    }
    if (MessageBoxW(
            g_window,
            (UiString(L"ConfirmRemoveDevicePrefix", L"Remove \"") + device.name +
                UiString(L"ConfirmRemoveDeviceSuffix", L"\" from the device list?")).c_str(),
            kWindowTitle,
            MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES)
    {
        return;
    }
    std::wstring error;
    if (!RemoveDeviceFromConfiguration(device.name, error))
    {
        MessageBoxW(g_window, error.c_str(), kWindowTitle, MB_OK | MB_ICONERROR);
        return;
    }
    ReloadConfiguration();
    AppendOutput(L"Removed device: " + device.name);
    Log(L"info", L"Removed device: " + device.name + L".");
}

std::unique_ptr<CommandResult> ExecuteRequestSafely(CommandRequest& request) noexcept
{
    try
    {
        return std::make_unique<CommandResult>(ExecuteRequest(request));
    }
    catch (...)
    {
        // No exception may escape the worker thread: an uncaught exception in
        // std::thread invokes std::terminate. Best-effort construction also
        // preserves enough request identity for the normal completion path to
        // repair device status and re-enable the window.
        try
        {
            auto failure = std::make_unique<CommandResult>();
            failure->kind = request.kind;
            failure->action = request.action;
            failure->deviceSerial = request.device.serial;
            failure->win32Error = ERROR_UNHANDLED_EXCEPTION;
            return failure;
        }
        catch (...)
        {
            return nullptr;
        }
    }
}

void PublishWorkerCompletion(
    HWND destination,
    std::unique_ptr<CommandResult> result) noexcept
{
    bool published = false;
    if (result != nullptr)
    {
        try
        {
            std::lock_guard<std::mutex> lock(g_workerCompletionMutex);
            g_workerCompletion = std::move(result);
            published = true;
        }
        catch (...)
        {
            result.reset();
        }
    }

    // The UI timer installed before thread creation is the fallback when the
    // destination queue is temporarily full. wParam carries the only failure
    // state that cannot be represented by a CommandResult under extreme OOM.
    PostMessageW(
        destination,
        kMessageCommandCompleted,
        published ? ERROR_SUCCESS : ERROR_UNHANDLED_EXCEPTION,
        0);
}

void BeginRequest(CommandRequest request)
{
    if (g_busy)
    {
        return;
    }
    if (g_worker.joinable())
    {
        g_worker.join();
    }

    SetBusy(true);
    AppendOutput(request.action + L"...");
    Log(L"info", request.action + L" started.");
    SetTimer(g_window, kWorkerCompletionTimer, 200, nullptr);
    HWND destination = g_window;
    const CommandKind requestKind = request.kind;
    const std::wstring requestSerial = request.device.serial;
    try
    {
        g_worker = std::thread([request = std::move(request), destination]() mutable {
            PublishWorkerCompletion(destination, ExecuteRequestSafely(request));
        });
    }
    catch (...)
    {
        KillTimer(g_window, kWorkerCompletionTimer);
        SetBusy(false);
        const std::wstring failure = L"Could not create the ADB background worker thread.";
        AppendOutput(failure);
        Log(L"error", failure);
        if (requestKind == CommandKind::Connect)
        {
            SetDeviceStatus(requestSerial, L"Connection failed");
        }
        MessageBoxW(g_window, failure.c_str(), kWindowTitle, MB_OK | MB_ICONERROR);
    }
}

void BeginSelectedCommand(CommandKind kind, const std::wstring& action, std::vector<std::wstring> command)
{
    Device device;
    if (!GetSelectedDevice(device))
    {
        return;
    }

    CommandRequest request;
    request.kind = kind;
    request.action = action + L" — " + device.name;
    request.adbSetting = SelectedAdbPath();
    request.executableDirectory = g_paths.exeDir;
    request.screenshotsDirectory = aip::PathJoin(g_paths.exeDir, L"Screenshots");
    request.device = std::move(device);
    request.arguments = { L"-s", request.device.serial };
    request.arguments.insert(request.arguments.end(), command.begin(), command.end());
    BeginRequest(std::move(request));
}

void BeginConnect()
{
    Device device;
    if (!GetSelectedDevice(device))
    {
        return;
    }
    CommandRequest request;
    request.kind = CommandKind::Connect;
    request.action = L"Connect — " + device.name;
    request.adbSetting = SelectedAdbPath();
    request.executableDirectory = g_paths.exeDir;
    request.device = std::move(device);
    request.arguments = { L"connect", request.device.serial };
    SetDeviceStatus(request.device.serial, L"Connecting...");
    BeginRequest(std::move(request));
}

void BeginDisconnectSelected()
{
    Device device;
    if (!GetSelectedDevice(device))
    {
        return;
    }
    CommandRequest request;
    request.kind = CommandKind::DisconnectSelected;
    request.action = L"Disconnect — " + device.name;
    request.adbSetting = SelectedAdbPath();
    request.executableDirectory = g_paths.exeDir;
    request.device = std::move(device);
    request.arguments = { L"disconnect", request.device.serial };
    BeginRequest(std::move(request));
}

void BeginDisconnectAll()
{
    if (MessageBoxW(
            g_window,
            UiString(L"ConfirmDisconnectAll",
                L"Disconnect every network device known to this ADB server?\r\n\r\nThe ADB server will stay running.").c_str(),
            kWindowTitle,
            MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES)
    {
        return;
    }
    CommandRequest request;
    request.kind = CommandKind::DisconnectAll;
    request.action = L"Disconnect all network devices";
    request.adbSetting = SelectedAdbPath();
    request.executableDirectory = g_paths.exeDir;
    request.arguments = { L"disconnect" };
    BeginRequest(std::move(request));
}

void OpenConfiguration()
{
    if (g_busy)
    {
        return;
    }
    std::wstring systemDirectory = aip::GetSystemDirectoryPath();
    std::wstring notepadPath = systemDirectory.empty()
        ? L""
        : (systemDirectory + L"\\notepad.exe");
    std::wstring commandLine = aip::QuoteCommandLineArg(notepadPath) + L" " +
        aip::QuoteCommandLineArg(g_config->Path());
    STARTUPINFOW si = {};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_SHOWNORMAL;
    PROCESS_INFORMATION pi = {};
    DWORD error = ERROR_SUCCESS;
    if (notepadPath.empty())
    {
        error = ERROR_PATH_NOT_FOUND;
    }
    else if (!CreateProcessW(
                 notepadPath.c_str(),
                 commandLine.data(),
                 nullptr,
                 nullptr,
                 FALSE,
                 0,
                 nullptr,
                 nullptr,
                 &si,
                 &pi))
    {
        error = GetLastError();
    }
    else
    {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return;
    }
    std::wstring detail = GetLastErrorMessage(error);
    MessageBoxW(g_window,
        (UiString(L"ErrorOpenConfig", L"Could not open the configuration file:") + L"\r\n" + g_config->Path() + L"\r\n\r\n" + detail).c_str(),
        kWindowTitle,
        MB_OK | MB_ICONERROR);
}

bool LaunchAdbShell(const Device& device, std::wstring& error)
{
    std::wstring adbPath;
    if (!ResolveAdbExecutable(SelectedAdbPath(), g_paths.exeDir, adbPath, error))
    {
        return false;
    }

    std::wstring systemDirectory = aip::GetSystemDirectoryPath();
    if (systemDirectory.empty())
    {
        DWORD systemError = GetLastError();
        error = L"Could not resolve the Windows system directory: " +
            GetLastErrorMessage(systemError == ERROR_SUCCESS ? ERROR_PATH_NOT_FOUND : systemError);
        return false;
    }
    std::wstring cmdPath;
    if (!TryUseExistingExecutablePath(aip::PathJoin(systemDirectory, L"cmd.exe"), cmdPath))
    {
        error = L"Could not find the trusted Windows command processor: " + GetLastErrorMessage(GetLastError());
        return false;
    }

    // Reject cmd.exe metacharacters before passing paths/serials into cmd /k.
    // Allow '(' and ')' in adbPath so paths under "Program Files (x86)" work.
    auto hasUnsafeAdbPathChars = [](const std::wstring& s) {
        return s.find_first_of(L"&|^%<>\r\n\";,=!") != std::wstring::npos;
    };
    auto hasUnsafeSerialChars = [](const std::wstring& s) {
        for (wchar_t ch : s) {
            const bool allowed =
                (ch >= L'A' && ch <= L'Z') ||
                (ch >= L'a' && ch <= L'z') ||
                (ch >= L'0' && ch <= L'9') ||
                ch == L'.' || ch == L'_' || ch == L':' || ch == L'-' ||
                ch == L'[' || ch == L']';
            if (!allowed)
                return true;
        }
        return s.empty();
    };
    if (hasUnsafeAdbPathChars(adbPath) || !IsSafeAdbSerial(device.serial) || hasUnsafeSerialChars(device.serial))
    {
        error = L"Refused to open ADB shell because the ADB path or device serial contains unsafe shell characters.";
        return false;
    }
    std::wstring commandLine = L"\"" + cmdPath + L"\" /d /v:off /k \"\"" +
        adbPath + L"\" -s " + QuoteWindowsArgument(device.serial) + L" shell\"";
    std::wstring adbDirectory = aip::GetDirectoryName(adbPath);
    STARTUPINFOW startup = {};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process = {};
    if (!CreateProcessW(
            cmdPath.c_str(),
            commandLine.data(),
            nullptr,
            nullptr,
            FALSE,
            CREATE_NEW_CONSOLE,
            nullptr,
            adbDirectory.c_str(),
            &startup,
            &process))
    {
        error = L"Could not open the ADB shell: " + GetLastErrorMessage(GetLastError());
        return false;
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    Log(L"info", L"Opened an ADB shell for " + device.serial + L".");
    return true;
}

void OpenSelectedShell()
{
    Device device;
    if (!GetSelectedDevice(device))
    {
        return;
    }
    std::wstring error;
    if (!LaunchAdbShell(device, error))
    {
        MessageBoxW(g_window, error.c_str(), kWindowTitle, MB_OK | MB_ICONERROR);
    }
}

bool FindCommandLineDevice(const std::wstring& target, Device& device)
{
    for (const Device& candidate : g_devices)
    {
        if (candidate.isConfigured &&
            (aip::IniEquals(candidate.name, target.c_str()) ||
             aip::IniEquals(candidate.host, target.c_str()) ||
             aip::IniEquals(candidate.serial, target.c_str())))
        {
            device = candidate;
            return true;
        }
    }

    std::wstring endpoint;
    if (TryNormalizeDeviceEndpoint(target, endpoint))
    {
        std::wstring serial = SerialForConfiguredEndpoint(endpoint);
        for (const Device& candidate : g_devices)
        {
            if (candidate.isConfigured && aip::IniEquals(candidate.serial, serial.c_str()))
            {
                device = candidate;
                return true;
            }
        }
    }
    return false;
}

int RunCommandLineAction(const CommandLineOptions& options)
{
    if (options.action == CommandLineAction::ListConfigured)
    {
        std::wstring output = L"Configured devices in " + g_config->Path() + L":\r\n";
        for (const Device& device : g_devices)
        {
            if (device.isConfigured)
            {
                output += L"  " + device.name + L" = " + device.host + L"\r\n";
            }
        }
        ShowCommandLineText(output, false);
        return 0;
    }

    Device device;
    if (CommandLineActionNeedsTarget(options.action) &&
        !FindCommandLineDevice(options.target, device))
    {
        ShowCommandLineText(
            L"No configured device matches --target: " + options.target +
                L"\r\nUse --list-configured to see accepted names and endpoints.",
            true);
        return 2;
    }

    if (options.action == CommandLineAction::Shell)
    {
        std::wstring error;
        if (!LaunchAdbShell(device, error))
        {
            ShowCommandLineText(error, true);
            return 1;
        }
        ShowCommandLineText(L"Opened an ADB shell for " + device.serial + L".", false);
        return 0;
    }

    CommandRequest request;
    request.adbSetting = SelectedAdbPath();
    request.executableDirectory = g_paths.exeDir;
    request.screenshotsDirectory = aip::PathJoin(g_paths.exeDir, L"Screenshots");
    request.device = device;
    switch (options.action)
    {
    case CommandLineAction::DeviceList:
        request.kind = CommandKind::DeviceList;
        request.action = L"ADB device list";
        request.arguments = { L"devices", L"-l" };
        break;
    case CommandLineAction::Connect:
        request.kind = CommandKind::Connect;
        request.action = L"Connect " + device.name;
        request.arguments = { L"connect", device.serial };
        break;
    case CommandLineAction::RefreshState:
        request.kind = CommandKind::RefreshState;
        request.action = L"Refresh " + device.name;
        request.arguments = { L"-s", device.serial, L"get-state" };
        break;
    case CommandLineAction::Power:
        request.kind = CommandKind::KeyEvent;
        request.action = L"Power " + device.name;
        request.arguments = { L"-s", device.serial, L"shell", L"input", L"keyevent", L"26" };
        break;
    case CommandLineAction::Home:
        request.kind = CommandKind::KeyEvent;
        request.action = L"Home " + device.name;
        request.arguments = { L"-s", device.serial, L"shell", L"input", L"keyevent", L"3" };
        break;
    case CommandLineAction::Back:
        request.kind = CommandKind::KeyEvent;
        request.action = L"Back " + device.name;
        request.arguments = { L"-s", device.serial, L"shell", L"input", L"keyevent", L"4" };
        break;
    case CommandLineAction::VolumeDown:
        request.kind = CommandKind::KeyEvent;
        request.action = L"Volume down " + device.name;
        request.arguments = { L"-s", device.serial, L"shell", L"input", L"keyevent", L"25" };
        break;
    case CommandLineAction::Mute:
        request.kind = CommandKind::KeyEvent;
        request.action = L"Mute " + device.name;
        request.arguments = { L"-s", device.serial, L"shell", L"input", L"keyevent", L"164" };
        break;
    case CommandLineAction::VolumeUp:
        request.kind = CommandKind::KeyEvent;
        request.action = L"Volume up " + device.name;
        request.arguments = { L"-s", device.serial, L"shell", L"input", L"keyevent", L"24" };
        break;
    case CommandLineAction::Screenshot:
        request.kind = CommandKind::Screenshot;
        request.action = L"Screenshot " + device.name;
        request.arguments = { L"-s", device.serial, L"exec-out", L"screencap", L"-p" };
        break;
    case CommandLineAction::Reboot:
        request.kind = CommandKind::Reboot;
        request.action = L"Reboot " + device.name;
        request.arguments = { L"-s", device.serial, L"reboot" };
        break;
    case CommandLineAction::DisconnectSelected:
        request.kind = CommandKind::DisconnectSelected;
        request.action = L"Disconnect " + device.name;
        request.arguments = { L"disconnect", device.serial };
        break;
    case CommandLineAction::DisconnectAll:
        request.kind = CommandKind::DisconnectAll;
        request.action = L"Disconnect all network devices";
        request.arguments = { L"disconnect" };
        break;
    default:
        ShowCommandLineText(L"No command-line action was selected.", true);
        return 2;
    }

    CommandResult result = ExecuteRequest(request);
    std::wstring output = result.action + (result.succeeded ? L" succeeded." : L" failed.");
    if (!result.output.empty())
    {
        output += L"\r\n" + result.output;
    }
    if (!result.screenshotPath.empty())
    {
        output += L"\r\nSaved: " + result.screenshotPath;
    }
    if (result.timedOut)
    {
        output += L"\r\nADB did not finish within 30 seconds.";
    }
    else if (result.win32Error != ERROR_SUCCESS)
    {
        output += L"\r\n" + GetLastErrorMessage(result.win32Error);
    }
    else if (result.launched && result.exitCode != 0)
    {
        output += L"\r\nadb.exe exited with code " + std::to_wstring(result.exitCode) + L".";
    }
    Log(result.succeeded ? L"info" : L"error", output);
    ShowCommandLineText(output, !result.succeeded);
    return result.succeeded ? 0 : 1;
}

void HandleCommandCompleted(CommandResult* result)
{
    std::unique_ptr<CommandResult> owned(result);
    SetBusy(false);
    if (g_worker.joinable())
    {
        g_worker.join();
    }

    std::wstring headline = owned->action + (owned->succeeded ? L" succeeded." : L" failed.");
    if (owned->timedOut)
    {
        headline += L" ADB did not finish within 30 seconds.";
    }
    else if (owned->win32Error != ERROR_SUCCESS)
    {
        headline += L" " + GetLastErrorMessage(owned->win32Error);
    }
    else if (owned->launched && owned->exitCode != 0)
    {
        headline += L" adb.exe exited with code " + std::to_wstring(owned->exitCode) + L".";
    }

    if (owned->kind == CommandKind::Connect)
    {
        SetDeviceStatus(owned->deviceSerial, owned->succeeded ? L"Connected" : L"Connection failed");
    }
    else if (owned->kind == CommandKind::DisconnectSelected)
    {
        SetDeviceStatus(owned->deviceSerial, owned->succeeded ? L"Disconnected" : L"Disconnect failed");
    }
    else if (owned->kind == CommandKind::DisconnectAll && owned->succeeded)
    {
        for (size_t i = 0; i < g_devices.size(); ++i)
        {
            g_devices[i].status = L"Disconnected";
            UpdateDeviceRow(i);
        }
    }
    else if (owned->kind == CommandKind::RefreshState && owned->succeeded)
    {
        std::wstring state = aip::Trim(owned->output);
        SetDeviceStatus(owned->deviceSerial, state.empty() ? L"Connected" : state);
    }
    else if (owned->kind == CommandKind::DeviceList && owned->succeeded)
    {
        MergeDiscoveredAdbDevices(owned->output);
    }

    if (!owned->screenshotPath.empty())
    {
        headline += L" Saved to: " + owned->screenshotPath;
    }
    AppendOutput(headline);
    if (!owned->output.empty())
    {
        AppendOutput(owned->output);
    }
    Log(owned->succeeded ? L"info" : L"error", headline + (owned->output.empty() ? L"" : L"\r\n" + owned->output));
    SetWindowTextSafe(g_statusText, owned->succeeded ? L"Ready" : L"Last command failed — see output below.");
}

bool CompletePendingCommand(DWORD fallbackError)
{
    std::unique_ptr<CommandResult> result;
    try
    {
        std::lock_guard<std::mutex> lock(g_workerCompletionMutex);
        result = std::move(g_workerCompletion);
    }
    catch (...)
    {
        fallbackError = ERROR_UNHANDLED_EXCEPTION;
    }

    if (result == nullptr && fallbackError == ERROR_SUCCESS)
    {
        return false;
    }

    KillTimer(g_window, kWorkerCompletionTimer);
    if (result != nullptr)
    {
        HandleCommandCompleted(result.release());
        return true;
    }

    SetBusy(false);
    if (g_worker.joinable())
    {
        g_worker.join();
    }
    const std::wstring failure =
        L"The ADB background worker failed before it could return a result. " +
        GetLastErrorMessage(fallbackError);
    AppendOutput(failure);
    Log(L"error", failure);
    SetWindowTextSafe(g_statusText, L"Last command failed — see output below.");
    return true;
}

HWND MakeButton(HWND parent, int id, const wchar_t* text)
{
    HWND button = CreateWindowExW(
        0,
        L"BUTTON",
        text,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
        0,
        0,
        0,
        0,
        parent,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
        g_instance,
        nullptr);
    if (button == nullptr)
    {
        return nullptr;
    }
    SendMessageW(button, WM_SETFONT, reinterpret_cast<WPARAM>(g_buttonFont != nullptr ? g_buttonFont : GetStockObject(DEFAULT_GUI_FONT)), TRUE);
    ApplyThemeToControl(button);
    SetWindowSubclass(button, ActionButtonSubclassProcedure, 1, 0);
    g_actionControls.push_back(button);
    RegisterActionTooltip(button);
    return button;
}

HWND MakeHeaderButton(HWND parent, int id, const wchar_t* text)
{
    HWND button = CreateWindowExW(
        0,
        L"BUTTON",
        text,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
        0,
        0,
        0,
        0,
        parent,
        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
        g_instance,
        nullptr);
    if (button == nullptr)
    {
        return nullptr;
    }
    SendMessageW(button, WM_SETFONT, reinterpret_cast<WPARAM>(g_sectionFont != nullptr ? g_sectionFont : GetStockObject(DEFAULT_GUI_FONT)), TRUE);
    ApplyThemeToControl(button);
    SetWindowSubclass(button, ActionButtonSubclassProcedure, 1, 0);
    return button;
}

HWND MakeSectionHeading(HWND parent, const wchar_t* text)
{
    HWND heading = CreateWindowExW(
        0,
        L"STATIC",
        text,
        WS_CHILD | WS_VISIBLE | SS_NOPREFIX,
        0,
        0,
        0,
        0,
        parent,
        nullptr,
        g_instance,
        nullptr);
    if (heading == nullptr)
    {
        return nullptr;
    }
    SendMessageW(heading, WM_SETFONT, reinterpret_cast<WPARAM>(g_sectionFont != nullptr ? g_sectionFont : GetStockObject(DEFAULT_GUI_FONT)), TRUE);
    ApplyThemeToControl(heading);
    return heading;
}

void LayoutWindow(HWND window)
{
    RECT client = {};
    GetClientRect(window, &client);
    const bool compact = UseCompactLayout(window);
    const int margin = ScaleForWindow(window, compact ? 10 : 14);
    const int gap = ScaleForWindow(window, compact ? 4 : 6);
    const int cardGap = ScaleForWindow(window, compact ? 4 : 6);
    const int cardPadding = ScaleForWindow(window, compact ? 3 : 4);
    ContentArea content = GetContentArea(window, client, margin);
    const int cardInset = ScaleForWindow(window, compact ? 6 : 10);
    const int innerLeft = content.left + cardInset;
    const int innerRight = content.right - cardInset;
    const int innerWidth = std::max<int>(1, innerRight - innerLeft);
    const int buttonWidth = (innerWidth - gap * 2) / 3;
    const int buttonHeight = ScaleForWindow(window, compact ? 26 : 30);
    const int headingHeight = ScaleForWindow(window, compact ? 16 : 18);
    const int headerHeight = ScaleForWindow(window, compact ? 52 : 64);
    int y = headerHeight + margin;
    g_cardBounds.fill(RECT{});
    if (g_moreButton != nullptr)
    {
        const int moreSize = ScaleForWindow(window, compact ? 30 : 34);
        MoveWindow(g_moreButton, content.right - moreSize, ScaleForWindow(window, compact ? 12 : 18), moreSize, moreSize, TRUE);
    }

    auto placeHeading = [&](HWND heading) {
        MoveWindow(heading, innerLeft, y, innerWidth, headingHeight, TRUE);
        y += headingHeight + ScaleForWindow(window, compact ? 2 : 4);
    };
    auto placeRow = [&](const std::array<int, 3>& controls) {
        int x = innerLeft;
        for (int column = 0; column < 3; ++column)
        {
            int controlWidth = column == 2 ? innerRight - x : buttonWidth;
            if (controls[static_cast<size_t>(column)] != 0)
            {
                MoveWindow(
                    GetDlgItem(window, controls[static_cast<size_t>(column)]),
                    x,
                    y,
                    controlWidth,
                    buttonHeight,
                    TRUE);
            }
            x += controlWidth + gap;
        }
        y += buttonHeight + gap;
    };
    auto beginCard = [&]() {
        int top = y;
        y += cardPadding;
        return top;
    };
    auto finishCard = [&](size_t index, int top) {
        y += cardPadding;
        g_cardBounds[index] = { content.left, top, content.right, y };
        y += cardGap;
    };

    int cardTop = beginCard();
    placeHeading(g_devicesHeading);
    const int listHeight = ScaleForWindow(window, compact ? 104 : 138);
    MoveWindow(g_deviceList, innerLeft, y, innerWidth, listHeight, TRUE);
    ListView_SetColumnWidth(g_deviceList, 0, innerWidth * 40 / 100);
    ListView_SetColumnWidth(g_deviceList, 1, innerWidth * 28 / 100);
    ListView_SetColumnWidth(g_deviceList, 2, std::max<int>(ScaleForWindow(window, 100), innerWidth - innerWidth * 68 / 100 - GetSystemMetrics(SM_CXVSCROLL)));
    y += listHeight + ScaleForWindow(window, compact ? 4 : 6);
    const int statusHeight = ScaleForWindow(window, compact ? 16 : 20);
    MoveWindow(g_statusText, innerLeft, y, innerWidth, statusHeight, TRUE);
    y += statusHeight;
    finishCard(0, cardTop);

    cardTop = beginCard();
    placeHeading(g_connectionHeading);
    placeRow({ IdConnect, IdRefreshState, IdDeviceList });
    placeRow({ IdAddDevice, IdEditDevice, IdRemoveDevice });
    finishCard(1, cardTop);

    cardTop = beginCard();
    placeHeading(g_remoteHeading);
    placeRow({ IdPower, IdHome, IdBack });
    placeRow({ IdVolumeDown, IdMute, IdVolumeUp });
    finishCard(2, cardTop);

    cardTop = beginCard();
    placeHeading(g_actionsHeading);
    placeRow({ IdScreenshot, IdReboot, IdOpenShell });
    placeRow({ IdDisconnectSelected, IdDisconnectAll, IdClearOutput });
    finishCard(3, cardTop);

    cardTop = beginCard();
    placeHeading(g_activityHeading);
    int outputHeight = std::max<int>(ScaleForWindow(window, compact ? 36 : 72), static_cast<int>(client.bottom) - y - margin - cardPadding);
    MoveWindow(g_outputText, innerLeft, y, innerWidth, outputHeight, TRUE);
    ReflowActivityOutput();
    RedrawWindow(g_outputText, nullptr, nullptr, RDW_ERASE | RDW_FRAME | RDW_INVALIDATE | RDW_UPDATENOW);
    y += outputHeight;
    finishCard(4, cardTop);
    // A resize can move every child control to a different column. Force the
    // complete surface to repaint so old card/header pixels cannot remain.
    RedrawWindow(window, nullptr, nullptr, RDW_ERASE | RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
}

std::wstring TrayTooltip()
{
    std::vector<aip::IniSectionData> stringsDoc;
    if (!g_paths.configPath.empty()) aip::LoadIniDocument(g_paths.configPath, stringsDoc);
    auto uiStr = [&](const wchar_t* key, const wchar_t* fallback) -> std::wstring {
        std::wstring value;
        if (aip::ReadIniValueFromDoc(stringsDoc, L"Strings", key, value) && !value.empty()) return value;
        return fallback;
    };
    std::wstring text = std::wstring(kWindowTitle) +
        (!g_startupError.empty() ? uiStr(L"TrayStatusStartupUnavailable", L" - Startup unavailable")
                                 : (g_busy ? uiStr(L"TrayStatusBusy", L" - Running ADB command")
                                           : uiStr(L"TrayStatusReady", L" - Ready")));
    const int selected = SelectedDeviceIndex();
    if (selected >= 0) text += L" - " + g_devices[static_cast<size_t>(selected)].name;
    return aip::NormalizeTrayTooltip(text, kWindowTitle);
}

void RemoveTrayIcon()
{
    if (g_trayCreated) aip::UnregisterTrayIcon(g_trayIcon);
    g_trayCreated = false;
    g_trayIcon = {};
}

void UpdateTrayState()
{
    if (!g_settings.showTrayIcon)
    {
        RemoveTrayIcon();
        return;
    }
    if (g_window == nullptr) return;
    DWORD error = ERROR_SUCCESS;
    if (!g_trayCreated)
    {
        g_trayCreated = aip::RegisterTrayIcon(g_trayIcon, g_window, 1, kMessageTray,
            LoadIconW(nullptr, IDI_APPLICATION), TrayTooltip(), kWindowTitle, true, &error);
        if (!g_trayCreated) Log(L"error", L"Could not create tray icon: " + GetLastErrorMessage(error));
    }
    else if (!aip::ModifyTrayIconTooltip(g_trayIcon, TrayTooltip(), kWindowTitle, true, &error))
        Log(L"error", L"Could not update tray tooltip: " + GetLastErrorMessage(error));
}

enum class TrayActivation { None, Menu, Controller };
TrayActivation TrayActivationFor(LPARAM notification)
{
    switch (LOWORD(notification))
    {
    case WM_CONTEXTMENU:
    case WM_RBUTTONUP:
    case NIN_KEYSELECT: return TrayActivation::Menu;
    case NIN_SELECT:
    case WM_LBUTTONDBLCLK: return TrayActivation::Controller;
    default: return TrayActivation::None;
    }
}

HMENU BuildConfigurationMenu()
{
    HMENU menu = aip::CreateTrayPopupMenu();
    if (menu == nullptr) return nullptr;
    std::vector<aip::IniSectionData> stringsDoc;
    if (!g_paths.configPath.empty()) aip::LoadIniDocument(g_paths.configPath, stringsDoc);
    auto uiStr = [&](const wchar_t* key, const wchar_t* fallback) -> std::wstring {
        std::wstring value;
        if (aip::ReadIniValueFromDoc(stringsDoc, L"Strings", key, value) && !value.empty()) return value;
        return fallback;
    };
    const std::wstring headerTitle = uiStr(L"MenuHeaderTitle", L"ADB TV Controller") + L" " + aip::ReleaseVersionDisplayText();
    aip::AppendBaselineTrayMenuHeader(menu, IdShowMenuAsDropdown, uiStr(L"MenuShowAsDropdown", L"Show menu as dropdown").c_str(),
        g_settings.showMenuAsDropdown, IdShowController, uiStr(L"MenuShowController", L"Show controller").c_str(), headerTitle.c_str());
    aip::TraySectionLayout layout(menu, g_settings.showMenuAsDropdown);
    const std::wstring generalTitle = uiStr(L"MenuSectionGeneral", L"General");
    HMENU general = layout.Begin(generalTitle.c_str());
    aip::AppendTrayMenuItem(general, IdRunAtStartup, uiStr(L"MenuRunAtStartup", L"Run at sign-in (Startup folder)").c_str(), g_settings.runAtStartup, !g_busy);
    aip::AppendTrayMenuItem(general, IdShowTrayIcon, uiStr(L"MenuShowTrayIcon", L"Show tray icon").c_str(), g_settings.showTrayIcon, !g_busy);
    aip::AppendTrayMenuItem(general, IdLoggingEnabled, uiStr(L"MenuWriteLogFile", L"Write log file").c_str(), g_settings.loggingEnabled, !g_busy);
    if (!g_startupError.empty()) aip::AppendTrayMenuItem(general, 0, uiStr(L"MenuStartupError", L"Startup could not be applied; see activity/log").c_str(), false, false);
    aip::AppendTrayMenuItem(general, IdChooseAdbPath, uiStr(L"MenuChooseAdbPath", L"Choose ADB executable...").c_str(), false, !g_busy);
    aip::AppendTrayMenuItem(general, IdEditConfiguration, uiStr(L"MenuOpenConfiguration", L"Open configuration").c_str());
    aip::AppendTrayMenuItem(general, IdReloadConfiguration, uiStr(L"MenuReloadConfiguration", L"Reload configuration").c_str(), false, !g_busy);
    layout.End(general, generalTitle.c_str());
    const std::wstring appearanceTitle = uiStr(L"MenuSectionAppearance", L"Appearance");
    HMENU appearance = layout.Begin(appearanceTitle.c_str());
    aip::AppendTrayMenuItem(appearance, IdThemeAuto, uiStr(L"MenuThemeAuto", L"Follow Windows").c_str(), false, !g_busy);
    aip::AppendTrayMenuItem(appearance, IdThemeLight, uiStr(L"MenuThemeLight", L"Light").c_str(), false, !g_busy);
    aip::AppendTrayMenuItem(appearance, IdThemeDark, uiStr(L"MenuThemeDark", L"Dark").c_str(), false, !g_busy);
    UINT selected = g_themeMode == ThemeMode::Light ? IdThemeLight :
        (g_themeMode == ThemeMode::Dark ? IdThemeDark : IdThemeAuto);
    CheckMenuRadioItem(appearance, IdThemeAuto, IdThemeDark, selected, MF_BYCOMMAND);
    layout.End(appearance, appearanceTitle.c_str());
    const std::wstring devicesTitle = uiStr(L"MenuSectionDevices", L"Devices");
    HMENU devices = layout.Begin(devicesTitle.c_str());
    aip::AppendTrayMenuItem(devices, IdAddDevice, uiStr(L"MenuAddDevice", L"Add TV...").c_str(), false, !g_busy);
    aip::AppendTrayMenuItem(devices, IdEditDevice, uiStr(L"MenuEditDevice", L"Edit selected TV...").c_str(), false, !g_busy);
    aip::AppendTrayMenuItem(devices, IdRemoveDevice, uiStr(L"MenuRemoveDevice", L"Remove selected TV...").c_str(), false, !g_busy);
    layout.End(devices, devicesTitle.c_str());
    layout.AppendFinalSeparator();
    aip::AppendTrayMenuItem(menu, IdAbout, uiStr(L"MenuAbout", L"About").c_str());
    aip::AppendTrayMenuItem(menu, IdExit, uiStr(L"MenuExit", L"Exit").c_str(), false, !g_busy);
    return menu;
}

void ShowMoreMenu(HWND anchor)
{
    HMENU menu = BuildConfigurationMenu();
    if (menu == nullptr) return;

    RECT bounds = {};
    GetWindowRect(anchor, &bounds);
    SetForegroundWindow(g_window);
    UINT command = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTALIGN | TPM_TOPALIGN, bounds.right, bounds.bottom, 0, g_window, nullptr);
    PostMessageW(g_window, WM_NULL, 0, 0);
    DestroyMenu(menu);
    if (command != 0)
    {
        SendMessageW(g_window, WM_COMMAND, MAKEWPARAM(command, 0), 0);
    }
}

void ShowTrayMenu()
{
    HMENU menu = BuildConfigurationMenu();
    if (menu == nullptr) return;
    POINT position{};
    GetCursorPos(&position);
    SetForegroundWindow(g_window);
    aip::TrackPostAndDestroyTrayMenu(menu, g_window, position, TPM_RIGHTBUTTON);
}

void ChooseAdbExecutable()
{
    if (g_busy) return;
    std::array<wchar_t, 32768> path{};
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = g_window;
    dialog.lpstrFilter = L"ADB executable\0adb.exe\0Programs\0*.exe\0All files\0*.*\0\0";
    dialog.lpstrFile = path.data();
    dialog.nMaxFile = static_cast<DWORD>(path.size());
    dialog.lpstrInitialDir = g_paths.exeDir.c_str();
    dialog.lpstrTitle = L"Choose ADB executable";
    dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (GetOpenFileNameW(&dialog)) SaveSettingAndReload(L"AdbPath", path.data());
}

void ApplyWindowFonts(HWND window)
{
    HFONT sectionFont = g_sectionFont != nullptr ? g_sectionFont : static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
    HFONT subtitleFont = g_subtitleFont != nullptr ? g_subtitleFont : static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
    HFONT buttonFont = g_buttonFont != nullptr ? g_buttonFont : static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));

    for (HWND heading : { g_moreButton, g_devicesHeading, g_connectionHeading, g_remoteHeading, g_actionsHeading, g_activityHeading })
    {
        if (heading != nullptr)
        {
            SendMessageW(heading, WM_SETFONT, reinterpret_cast<WPARAM>(sectionFont), TRUE);
        }
    }
    if (g_statusText != nullptr)
    {
        SendMessageW(g_statusText, WM_SETFONT, reinterpret_cast<WPARAM>(subtitleFont), TRUE);
    }
    if (g_deviceList != nullptr)
    {
        SendMessageW(g_deviceList, WM_SETFONT, reinterpret_cast<WPARAM>(buttonFont), TRUE);
    }
    if (g_outputText != nullptr)
    {
        SendMessageW(g_outputText, WM_SETFONT, reinterpret_cast<WPARAM>(buttonFont), TRUE);
    }
    constexpr int actionButtonIds[] = {
        IdConnect, IdRefreshState, IdDeviceList,
        IdAddDevice, IdEditDevice, IdRemoveDevice,
        IdPower, IdHome, IdBack,
        IdVolumeDown, IdMute, IdVolumeUp,
        IdScreenshot, IdReboot, IdOpenShell,
        IdDisconnectSelected, IdDisconnectAll, IdClearOutput
    };
    for (int id : actionButtonIds)
    {
        if (HWND button = GetDlgItem(window, id))
        {
            SendMessageW(button, WM_SETFONT, reinterpret_cast<WPARAM>(buttonFont), TRUE);
        }
    }
}

void RecreateWindowFonts(HWND window, bool reapplyToControls)
{
    HFONT oldSectionFont = g_sectionFont;
    HFONT oldTitleFont = g_titleFont;
    HFONT oldSubtitleFont = g_subtitleFont;
    HFONT oldButtonFont = g_buttonFont;
    HFONT oldIconFont = g_iconFont;

    const int sectionHeight = ScaleForWindow(window, 14);
    const int titleHeight = ScaleForWindow(window, 22);
    const int subtitleHeight = ScaleForWindow(window, 12);
    g_sectionFont = CreateFontW(-sectionHeight, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI Variable");
    g_titleFont = CreateFontW(-titleHeight, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI Variable Display");
    g_subtitleFont = CreateFontW(-subtitleHeight, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI Variable Text");
    g_buttonFont = CreateFontW(-sectionHeight, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI Variable Text");
    g_iconFont = CreateFontW(-ScaleForWindow(window, 15), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe MDL2 Assets");

    if (reapplyToControls)
    {
        ApplyWindowFonts(window);
    }

    if (oldSectionFont != nullptr) DeleteObject(oldSectionFont);
    if (oldTitleFont != nullptr) DeleteObject(oldTitleFont);
    if (oldSubtitleFont != nullptr) DeleteObject(oldSubtitleFont);
    if (oldButtonFont != nullptr) DeleteObject(oldButtonFont);
    if (oldIconFont != nullptr) DeleteObject(oldIconFont);
}

LRESULT CALLBACK WindowProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (g_taskbarCreated != 0 && message == g_taskbarCreated)
    {
        g_trayCreated = false;
        g_trayIcon = {};
        UpdateTrayState();
        return 0;
    }
    switch (message)
    {
    case WM_CREATE:
    {
        g_window = window;
        if (g_sectionFont == nullptr)
        {
            RecreateWindowFonts(window, false);
        }
        CreateActionTooltips(window);
        g_moreButton = MakeHeaderButton(window, IdMoreMenu, L"•••");
        g_devicesHeading = MakeSectionHeading(window, L"Devices");
        g_connectionHeading = MakeSectionHeading(window, L"Quick actions");
        g_remoteHeading = MakeSectionHeading(window, L"Remote controls");
        g_actionsHeading = MakeSectionHeading(window, L"Tools and session");
        g_activityHeading = MakeSectionHeading(window, L"Activity");
        g_deviceList = CreateWindowExW(
            0,
            WC_LISTVIEWW,
            nullptr,
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
            0,
            0,
            0,
            0,
            window,
            nullptr,
            g_instance,
            nullptr);
        if (g_deviceList == nullptr)
        {
            return -1;
        }
        ListView_SetExtendedListViewStyle(g_deviceList, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_BORDERSELECT);
        SendMessageW(g_deviceList, WM_SETFONT, reinterpret_cast<WPARAM>(g_buttonFont != nullptr ? g_buttonFont : GetStockObject(DEFAULT_GUI_FONT)), TRUE);
        const std::array<std::pair<const wchar_t*, int>, 3> columns =
        {
            std::make_pair(L"TV", 260),
            std::make_pair(L"IP address", 180),
            std::make_pair(L"Status", 180)
        };
        for (int i = 0; i < static_cast<int>(columns.size()); ++i)
        {
            LVCOLUMNW column = {};
            column.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
            column.pszText = const_cast<wchar_t*>(columns[static_cast<size_t>(i)].first);
            column.cx = columns[static_cast<size_t>(i)].second;
            column.iSubItem = i;
            ListView_InsertColumn(g_deviceList, i, &column);
        }

        g_statusText = CreateWindowExW(0, L"STATIC", L"Ready", WS_CHILD | WS_VISIBLE | SS_NOPREFIX, 0, 0, 0, 0, window, nullptr, g_instance, nullptr);
        if (g_statusText == nullptr)
        {
            return -1;
        }
        SendMessageW(g_statusText, WM_SETFONT, reinterpret_cast<WPARAM>(g_subtitleFont != nullptr ? g_subtitleFont : GetStockObject(DEFAULT_GUI_FONT)), TRUE);
        g_outputText = CreateWindowExW(
            0,
            L"LISTBOX",
            L"",
            WS_CHILD | WS_VISIBLE | WS_VSCROLL | LBS_NOINTEGRALHEIGHT | LBS_NOSEL,
            0,
            0,
            0,
            0,
            window,
            nullptr,
            g_instance,
            nullptr);
        if (g_outputText == nullptr)
        {
            return -1;
        }
        SendMessageW(g_outputText, WM_SETFONT, reinterpret_cast<WPARAM>(g_buttonFont != nullptr ? g_buttonFont : GetStockObject(DEFAULT_GUI_FONT)), TRUE);

        MakeButton(window, IdConnect, L"Connect selected");
        MakeButton(window, IdRefreshState, L"Refresh selected");
        MakeButton(window, IdDeviceList, L"ADB device list");
        MakeButton(window, IdAddDevice, L"Add TV");
        MakeButton(window, IdEditDevice, L"Edit selected TV");
        MakeButton(window, IdRemoveDevice, L"Remove selected TV");
        MakeButton(window, IdPower, L"Power");
        MakeButton(window, IdHome, L"Home");
        MakeButton(window, IdBack, L"Back");
        MakeButton(window, IdVolumeDown, L"Volume -");
        MakeButton(window, IdMute, L"Mute");
        MakeButton(window, IdVolumeUp, L"Volume +");
        MakeButton(window, IdScreenshot, L"Take screenshot");
        MakeButton(window, IdReboot, L"Reboot TV");
        MakeButton(window, IdOpenShell, L"Open ADB shell");
        MakeButton(window, IdDisconnectSelected, L"Disconnect selected");
        MakeButton(window, IdDisconnectAll, L"Disconnect all");
        MakeButton(window, IdClearOutput, L"Clear activity output");
        PopulateDeviceList();
        ApplyCurrentTheme();
        AppendOutput(L"Ready. Select a TV, then connect. The ADB server is kept running when switching TVs.");
        return 0;
    }

    case WM_SIZE:
        LayoutWindow(window);
        return 0;

    case WM_DPICHANGED:
    {
        if (lParam != 0)
        {
            const RECT* suggested = reinterpret_cast<const RECT*>(lParam);
            SetWindowPos(
                window,
                nullptr,
                suggested->left,
                suggested->top,
                suggested->right - suggested->left,
                suggested->bottom - suggested->top,
                SWP_NOZORDER | SWP_NOACTIVATE);
        }
        RecreateWindowFonts(window, true);
        if (g_tooltipWindow != nullptr)
        {
            SendMessageW(g_tooltipWindow, TTM_SETMAXTIPWIDTH, 0, ScaleForWindow(window, 460));
        }
        LayoutWindow(window);
        InvalidateRect(window, nullptr, TRUE);
        return 0;
    }

    case WM_DRAWITEM:
    {
        auto draw = reinterpret_cast<DRAWITEMSTRUCT*>(lParam);
        if (draw != nullptr && draw->CtlType == ODT_BUTTON && IsModernButton(draw->hwndItem))
        {
            PaintActionButton(*draw);
            return TRUE;
        }
        break;
    }

    case WM_NOTIFY:
    {
        auto notification = reinterpret_cast<NMHDR*>(lParam);
        if (notification != nullptr && notification->hwndFrom == g_tooltipWindow &&
            notification->code == TTN_GETDISPINFOW)
        {
            auto tooltip = reinterpret_cast<NMTTDISPINFOW*>(lParam);
            HWND control = reinterpret_cast<HWND>(tooltip->hdr.idFrom);
            auto& text = g_actionTooltipTexts[control];
            text = TooltipForAction(GetDlgCtrlID(control));
            tooltip->lpszText = const_cast<wchar_t*>(text.c_str());
            return 0;
        }
        if (notification != nullptr && notification->hwndFrom == g_deviceList &&
            notification->code == LVN_ITEMCHANGED)
        {
            int selected = SelectedDeviceIndex();
            if (selected >= 0)
            {
                SetWindowTextSafe(g_statusText, L"Selected: " + g_devices[static_cast<size_t>(selected)].name + L" (" + g_devices[static_cast<size_t>(selected)].serial + L")");
                UpdateTrayState();
            }
            UpdateActionTooltips();
        }
        break;
    }

    case WM_COMMAND:
        if (HIWORD(wParam) != 0 && HIWORD(wParam) != BN_CLICKED)
        {
            break;
        }
        switch (LOWORD(wParam))
        {
        case IdConnect: BeginConnect(); return 0;
        case IdRefreshState: BeginSelectedCommand(CommandKind::RefreshState, L"Refresh connection state", { L"get-state" }); return 0;
        case IdDeviceList:
        {
            CommandRequest request;
            request.kind = CommandKind::DeviceList;
            request.action = L"ADB device list";
            request.adbSetting = SelectedAdbPath();
            request.executableDirectory = g_paths.exeDir;
            request.arguments = { L"devices", L"-l" };
            BeginRequest(std::move(request));
            return 0;
        }
        case IdPower: BeginSelectedCommand(CommandKind::KeyEvent, L"Power", { L"shell", L"input", L"keyevent", L"26" }); return 0;
        case IdHome: BeginSelectedCommand(CommandKind::KeyEvent, L"Home", { L"shell", L"input", L"keyevent", L"3" }); return 0;
        case IdBack: BeginSelectedCommand(CommandKind::KeyEvent, L"Back", { L"shell", L"input", L"keyevent", L"4" }); return 0;
        case IdVolumeDown: BeginSelectedCommand(CommandKind::KeyEvent, L"Volume down", { L"shell", L"input", L"keyevent", L"25" }); return 0;
        case IdMute: BeginSelectedCommand(CommandKind::KeyEvent, L"Mute", { L"shell", L"input", L"keyevent", L"164" }); return 0;
        case IdVolumeUp: BeginSelectedCommand(CommandKind::KeyEvent, L"Volume up", { L"shell", L"input", L"keyevent", L"24" }); return 0;
        case IdScreenshot: BeginSelectedCommand(CommandKind::Screenshot, L"Screenshot", { L"exec-out", L"screencap", L"-p" }); return 0;
        case IdReboot:
            if (MessageBoxW(g_window, UiString(L"ConfirmRebootTv", L"Reboot the selected TV now?").c_str(), kWindowTitle, MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) == IDYES)
            {
                BeginSelectedCommand(CommandKind::Reboot, L"Reboot", { L"reboot" });
            }
            return 0;
        case IdOpenShell: OpenSelectedShell(); return 0;
        case IdDisconnectSelected: BeginDisconnectSelected(); return 0;
        case IdDisconnectAll: BeginDisconnectAll(); return 0;
        case IdAddDevice: AddDevice(); return 0;
        case IdEditDevice: EditSelectedDevice(); return 0;
        case IdRemoveDevice: RemoveSelectedDevice(); return 0;
        case IdEditConfiguration: OpenConfiguration(); return 0;
        case IdReloadConfiguration: ReloadConfiguration(); return 0;
        case IdClearOutput: ClearOutput(); return 0;
        case IdMoreMenu: ShowMoreMenu(g_moreButton); return 0;
        case IdShowController:
            ShowWindow(window, IsIconic(window) ? SW_RESTORE : SW_SHOW);
            SetForegroundWindow(window);
            return 0;
        case IdRunAtStartup: SaveSettingAndReload(L"RunAtStartup", g_settings.runAtStartup ? L"0" : L"1"); return 0;
        case IdShowTrayIcon: SaveSettingAndReload(L"ShowTrayIcon", g_settings.showTrayIcon ? L"0" : L"1"); return 0;
        case IdShowMenuAsDropdown: SaveSettingAndReload(L"ShowMenuAsDropdown", g_settings.showMenuAsDropdown ? L"0" : L"1"); return 0;
        case IdLoggingEnabled: SaveSettingAndReload(L"LoggingEnabled", g_settings.loggingEnabled ? L"0" : L"1"); return 0;
        case IdChooseAdbPath: ChooseAdbExecutable(); return 0;
        case IdThemeAuto: SetThemeMode(ThemeMode::Auto); return 0;
        case IdThemeLight: SetThemeMode(ThemeMode::Light); return 0;
        case IdThemeDark: SetThemeMode(ThemeMode::Dark); return 0;
        case IdExit: SendMessageW(window, WM_CLOSE, 0, 0); return 0;
        case IdAbout:
            MessageBoxW(window,
                UiString(L"DialogAboutText",
                    L"ADB TV Controller\r\n\r\nA direct GUI for ADB-over-TCP TV control.\r\n\r\nIt reuses the ADB server when switching TVs and scopes every command to the selected IP:5555 device.").c_str(),
                kWindowTitle,
                MB_OK | MB_ICONINFORMATION);
            return 0;
        default:
            break;
        }
        break;

    case kMessageCommandCompleted:
        CompletePendingCommand(static_cast<DWORD>(wParam));
        return 0;

    case kMessageTray:
        if (TrayActivationFor(lParam) == TrayActivation::Menu) ShowTrayMenu();
        else if (TrayActivationFor(lParam) == TrayActivation::Controller)
            SendMessageW(window, WM_COMMAND, IdShowController, 0);
        return 0;

    case WM_TIMER:
        if (wParam == kWorkerCompletionTimer)
        {
            CompletePendingCommand(ERROR_SUCCESS);
            return 0;
        }
        break;

    case kMessageActivateExisting:
    {
        InstanceRequest request = static_cast<InstanceRequest>(wParam);
        if (request == InstanceRequest::Exit)
        {
            if (g_busy)
            {
                g_exitRequested = true;
                return aip::INSTANCE_REQUEST_HANDLED;
            }
            SendMessageW(window, WM_CLOSE, 0, 0);
            return aip::INSTANCE_REQUEST_HANDLED;
        }
        if (request == InstanceRequest::Reload ||
            request == InstanceRequest::ReloadAndActivate)
        {
            if (g_busy)
            {
                g_reloadRequested = true;
            }
            else
            {
                PostMessageW(window, WM_COMMAND, MAKEWPARAM(IdReloadConfiguration, 0), 0);
            }
        }
        if (request == InstanceRequest::Activate ||
            request == InstanceRequest::ReloadAndActivate)
        {
            ShowWindow(window, IsIconic(window) ? SW_RESTORE : SW_SHOW);
            SetForegroundWindow(window);
        }
        return aip::INSTANCE_REQUEST_HANDLED;
    }

    case WM_SETTINGCHANGE:
        if (g_themeMode == ThemeMode::Auto)
        {
            ApplyCurrentTheme();
        }
        break;

    case WM_ERASEBKGND:
    {
        RECT client = {};
        GetClientRect(window, &client);
        FillRect(reinterpret_cast<HDC>(wParam), &client, g_windowBrush != nullptr ? g_windowBrush : reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1));
        return 1;
    }

    case WM_PAINT:
    {
        PAINTSTRUCT paint = {};
        HDC dc = BeginPaint(window, &paint);
        PaintApplicationChrome(window, dc);
        EndPaint(window, &paint);
        return 0;
    }

    case WM_CTLCOLORSTATIC:
        SetTextColor(reinterpret_cast<HDC>(wParam), PrimaryTextColor());
        SetBkMode(reinterpret_cast<HDC>(wParam), OPAQUE);
        SetBkColor(reinterpret_cast<HDC>(wParam), SurfaceBackgroundColor());
        return reinterpret_cast<LRESULT>(g_surfaceBrush != nullptr ? g_surfaceBrush : GetSysColorBrush(COLOR_WINDOW));

    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX:
        SetTextColor(reinterpret_cast<HDC>(wParam), PrimaryTextColor());
        SetBkColor(reinterpret_cast<HDC>(wParam), ControlBackgroundColor());
        return reinterpret_cast<LRESULT>(g_controlBrush != nullptr ? g_controlBrush : GetSysColorBrush(COLOR_WINDOW));

    case WM_GETMINMAXINFO:
    {
        auto info = reinterpret_cast<MINMAXINFO*>(lParam);
        info->ptMinTrackSize.x = ScaleForWindow(window, 600);
        info->ptMinTrackSize.y = ScaleForWindow(window, 620);
        return 0;
    }

    case WM_QUERYENDSESSION:
        return TRUE;

    case WM_ENDSESSION:
        if (wParam != FALSE)
        {
            g_cancelWorker.store(true);
            {
                std::lock_guard<std::mutex> lock(g_activeProcessMutex);
                if (g_activeProcess != nullptr)
                {
                    TerminateProcess(g_activeProcess, ERROR_CANCELLED);
                }
            }
            DestroyWindow(window);
        }
        return 0;

    case WM_CLOSE:
        if (g_busy)
        {
            MessageBoxW(window,
                UiString(L"DialogBusyClosing", L"An ADB command is still running. Wait for it to finish before closing the program.").c_str(),
                kWindowTitle,
                MB_OK | MB_ICONINFORMATION);
            return 0;
        }
        DestroyWindow(window);
        return 0;

    case WM_DESTROY:
        KillTimer(window, kWorkerCompletionTimer);
        RemoveTrayIcon();
        if (g_window == window)
        {
            g_window = nullptr;
        }
        g_cancelWorker.store(true);
        {
            std::lock_guard<std::mutex> lock(g_activeProcessMutex);
            if (g_activeProcess != nullptr)
            {
                TerminateProcess(g_activeProcess, ERROR_CANCELLED);
            }
        }
        if (g_worker.joinable())
        {
            g_worker.join();
        }
        if (g_sectionFont != nullptr)
        {
            DeleteObject(g_sectionFont);
            g_sectionFont = nullptr;
        }
        if (g_titleFont != nullptr)
        {
            DeleteObject(g_titleFont);
            g_titleFont = nullptr;
        }
        if (g_subtitleFont != nullptr)
        {
            DeleteObject(g_subtitleFont);
            g_subtitleFont = nullptr;
        }
        if (g_buttonFont != nullptr)
        {
            DeleteObject(g_buttonFont);
            g_buttonFont = nullptr;
        }
        if (g_iconFont != nullptr)
        {
            DeleteObject(g_iconFont);
            g_iconFont = nullptr;
        }
        if (g_windowBrush != nullptr)
        {
            DeleteObject(g_windowBrush);
            g_windowBrush = nullptr;
        }
        if (g_surfaceBrush != nullptr)
        {
            DeleteObject(g_surfaceBrush);
            g_surfaceBrush = nullptr;
        }
        if (g_controlBrush != nullptr)
        {
            DeleteObject(g_controlBrush);
            g_controlBrush = nullptr;
        }
        if (g_controlWindow != nullptr)
        {
            DestroyWindow(g_controlWindow);
            g_controlWindow = nullptr;
        }
        PostQuitMessage(0);
        return 0;

    default:
        break;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

LRESULT CALLBACK ControlWindowProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == kMessageActivateExisting && g_window != nullptr)
    {
        return SendMessageW(g_window, message, wParam, lParam);
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

bool PrepareApplicationPaths(const CommandLineOptions& options, std::wstring& error)
{
    if (!aip::TryBuildCurrentProcessSidecarPaths(
            L"ADBController",
            options.iniPath,
            g_paths,
            &error))
    {
        return false;
    }
    g_config = std::make_unique<aip::IniConfigStore>(
        g_paths.configPath,
        kConfigHeader,
        5000);
    g_instanceIdentity = aip::BuildPathScopedInstanceIdentity(
        L"ADBController",
        L"ADBController.Message",
        kControlWindowClass,
        L"ADBController",
        g_paths.configPath);
    return true;
}

void ConfigureLogger()
{
    aip::Utf8LoggerOptions logging;
    logging.filePath = g_paths.defaultLogPath;
    logging.lockWaitMs = 5000;
    logging.fileEnabled = g_settings.loggingEnabled;
    g_logger.Configure(logging);
}

bool InitializeApplication(const CommandLineOptions& options)
{
    ConfigureLogger();
    bool mutexAlreadyExists = false;
    g_instanceMutex = aip::named_objects::CreateCurrentUserScopedMutex(
        g_instanceIdentity.mutexName,
        FALSE,
        &mutexAlreadyExists);
    DWORD mutexError = GetLastError();
    if (g_instanceMutex == nullptr && mutexError != ERROR_ACCESS_DENIED)
    {
        MessageBoxW(nullptr, (L"Could not create the instance lock:\r\n" + GetLastErrorMessage(mutexError)).c_str(), kWindowTitle, MB_OK | MB_ICONERROR);
        return false;
    }
    if ((g_instanceMutex == nullptr && mutexError == ERROR_ACCESS_DENIED) ||
        mutexAlreadyExists ||
        mutexError == ERROR_ALREADY_EXISTS)
    {
        InstanceRequest request = options.exit ? InstanceRequest::Exit :
            (options.reload ? InstanceRequest::Reload :
             ((!options.settings.empty() || !options.removedDevices.empty())
                ? InstanceRequest::ReloadAndActivate
                : InstanceRequest::Activate));
        bool delivered = aip::SendInstanceWindowRequest(
            kControlWindowClass,
            g_instanceIdentity.windowTitle.c_str(),
            kMessageActivateExisting,
            static_cast<WPARAM>(request),
            20,
            100,
            3000,
            true);
        g_existingInstanceActivated = true;
        if (g_instanceMutex != nullptr)
        {
            CloseHandle(g_instanceMutex);
            g_instanceMutex = nullptr;
        }
        if (!delivered)
        {
            ShowCommandLineText(
                L"Another ADBController instance owns this INI profile, but it did not acknowledge the request.",
                true);
            g_existingInstanceActivated = false;
        }
        return false;
    }

    if (options.reload || options.exit)
    {
        ShowCommandLineText(L"No running ADBController GUI uses the selected INI profile.", true);
        return false;
    }

    std::wstring error;
    if (!LoadDevicesFromConfiguration(error))
    {
        Log(L"error", error);
        MessageBoxW(nullptr, error.c_str(), kWindowTitle, MB_OK | MB_ICONERROR);
        return false;
    }
    g_themeMode = g_settings.theme;
    ReconcileStartup();
    ApplyCurrentTheme();
    return true;
}
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int showCommand)
{
    g_instance = instance;
    CommandLineOptions commandLine;
    std::wstring commandLineError;
    if (!ParseCommandLine(commandLine, commandLineError))
    {
        ShowCommandLineText(commandLineError + L"\r\n\r\nUse --help for usage.", true);
        return 2;
    }
    if (commandLine.showHelp)
    {
        ShowCommandLineText(CommandLineHelpText(), false);
        return 0;
    }
    if (commandLine.showVersion)
    {
        ShowCommandLineText(L"ADB TV Controller " + aip::ReleaseVersionDisplayText(), false);
        return 0;
    }

    std::wstring pathError;
    if (!PrepareApplicationPaths(commandLine, pathError))
    {
        ShowCommandLineText(L"Could not prepare application paths: " + pathError, true);
        return 2;
    }

    bool hasChanges = !commandLine.settings.empty() || !commandLine.removedDevices.empty();
    bool showInspection = commandLine.showConfig || commandLine.showStrings;
    bool needsConfiguration = hasChanges ||
        commandLine.action != CommandLineAction::None ||
        (!commandLine.reload && !commandLine.exit && !showInspection);
    if (needsConfiguration && !EnsureInitialConfiguration(commandLineError))
    {
        ShowCommandLineText(commandLineError, true);
        return 1;
    }
    if (hasChanges && !ApplyCommandLineConfiguration(commandLine, commandLineError))
    {
        ShowCommandLineText(commandLineError, true);
        return 1;
    }
    if (needsConfiguration && !ReadApplicationSettings(g_settings, commandLineError))
    {
        ShowCommandLineText(commandLineError, true);
        return 1;
    }
    if (hasChanges && (commandLine.configureOnly || commandLine.action != CommandLineAction::None) &&
        aip::FindInstanceWindow(kControlWindowClass, g_instanceIdentity.windowTitle.c_str(), 0, 0, true) != nullptr)
    {
        if (!aip::SendInstanceWindowRequest(kControlWindowClass, g_instanceIdentity.windowTitle.c_str(),
            kMessageActivateExisting, static_cast<WPARAM>(InstanceRequest::Reload), 0, 0, 3000, true))
            ShowCommandLineText(L"Settings saved, but the running controller did not acknowledge a reload.", true);
    }
    if (commandLine.configureOnly)
    {
        if (commandLine.showConfig)
        {
            ShowCommandLineText(FormatConfigurationSummary(), false);
        }
        if (commandLine.showStrings)
        {
            ShowCommandLineText(FormatStringsSummary(), false);
        }
        ShowCommandLineText(L"Configuration updated atomically: " + g_config->Path(), false);
        return 0;
    }
    if (showInspection)
    {
        if (commandLine.showConfig)
        {
            ShowCommandLineText(FormatConfigurationSummary(), false);
        }
        if (commandLine.showStrings)
        {
            ShowCommandLineText(FormatStringsSummary(), false);
        }
        return 0;
    }
    if (commandLine.action != CommandLineAction::None)
    {
        ConfigureLogger();
        if (!LoadDevicesFromConfiguration(commandLineError))
        {
            Log(L"error", commandLineError);
            ShowCommandLineText(commandLineError, true);
            return 1;
        }
        return RunCommandLineAction(commandLine);
    }

    INITCOMMONCONTROLSEX commonControls = {};
    commonControls.dwSize = sizeof(commonControls);
    commonControls.dwICC = ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES | ICC_WIN95_CLASSES;
    InitCommonControlsEx(&commonControls);

    if (!InitializeApplication(commandLine))
    {
        if (g_instanceMutex != nullptr)
        {
            CloseHandle(g_instanceMutex);
            g_instanceMutex = nullptr;
        }
        return g_existingInstanceActivated ? 0 : 1;
    }

    g_taskbarCreated = aip::RegisterTaskbarCreatedMessage();
    WNDCLASSEXW windowClass = {};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.hInstance = instance;
    windowClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    windowClass.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    windowClass.hbrBackground = nullptr;
    windowClass.lpszClassName = kWindowClass;
    windowClass.lpfnWndProc = WindowProcedure;
    auto cleanupStartupFailure = [&]()
    {
        if (g_windowBrush != nullptr) { DeleteObject(g_windowBrush); g_windowBrush = nullptr; }
        if (g_surfaceBrush != nullptr) { DeleteObject(g_surfaceBrush); g_surfaceBrush = nullptr; }
        if (g_controlBrush != nullptr) { DeleteObject(g_controlBrush); g_controlBrush = nullptr; }
        if (g_instanceMutex != nullptr) { CloseHandle(g_instanceMutex); g_instanceMutex = nullptr; }
    };

    if (!RegisterClassExW(&windowClass))
    {
        MessageBoxW(nullptr, (L"Could not register the main window:\r\n" + GetLastErrorMessage(GetLastError())).c_str(), kWindowTitle, MB_OK | MB_ICONERROR);
        cleanupStartupFailure();
        return 1;
    }

    WNDCLASSEXW controlClass = {};
    controlClass.cbSize = sizeof(controlClass);
    controlClass.hInstance = instance;
    controlClass.lpfnWndProc = ControlWindowProcedure;
    controlClass.lpszClassName = kControlWindowClass;
    if (!RegisterClassExW(&controlClass))
    {
        MessageBoxW(nullptr, (L"Could not register the control window:\r\n" + GetLastErrorMessage(GetLastError())).c_str(), kWindowTitle, MB_OK | MB_ICONERROR);
        cleanupStartupFailure();
        return 1;
    }

    g_window = CreateWindowExW(
        WS_EX_APPWINDOW,
        kWindowClass,
        kWindowTitle,
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        820,
        860,
        nullptr,
        nullptr,
        instance,
        nullptr);
    if (g_window == nullptr)
    {
        MessageBoxW(nullptr, (L"Could not create the main window:\r\n" + GetLastErrorMessage(GetLastError())).c_str(), kWindowTitle, MB_OK | MB_ICONERROR);
        cleanupStartupFailure();
        return 1;
    }

    g_controlWindow = CreateWindowExW(
        0,
        kControlWindowClass,
        g_instanceIdentity.windowTitle.c_str(),
        0,
        0,
        0,
        0,
        0,
        HWND_MESSAGE,
        nullptr,
        instance,
        nullptr);
    if (g_controlWindow == nullptr)
    {
        MessageBoxW(nullptr, (L"Could not create the control window:\r\n" + GetLastErrorMessage(GetLastError())).c_str(), kWindowTitle, MB_OK | MB_ICONERROR);
        DestroyWindow(g_window);
        g_window = nullptr;
        CloseHandle(g_instanceMutex);
        g_instanceMutex = nullptr;
        return 1;
    }

    ShowWindow(g_window, showCommand == 0 ? SW_SHOWDEFAULT : showCommand);
    UpdateWindow(g_window);
    UpdateTrayState();
    if (!g_startupError.empty()) AppendOutput(L"Startup could not be applied: " + g_startupError);
    Log(L"info", L"ADB TV Controller started.");

    MSG message = {};
    BOOL messageResult = 0;
    while ((messageResult = GetMessageW(&message, nullptr, 0, 0)) > 0)
    {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    if (messageResult < 0)
    {
        if (g_window != nullptr && IsWindow(g_window))
        {
            DestroyWindow(g_window);
        }
        else
        {
            RemoveTrayIcon();
            g_cancelWorker.store(true);
            {
                std::lock_guard<std::mutex> lock(g_activeProcessMutex);
                if (g_activeProcess != nullptr)
                {
                    TerminateProcess(g_activeProcess, ERROR_CANCELLED);
                }
            }
            if (g_worker.joinable())
            {
                g_worker.join();
            }
        }
        if (g_controlWindow != nullptr && IsWindow(g_controlWindow))
        {
            DestroyWindow(g_controlWindow);
            g_controlWindow = nullptr;
        }
    }

    if (g_instanceMutex != nullptr)
    {
        CloseHandle(g_instanceMutex);
        g_instanceMutex = nullptr;
    }
    return messageResult < 0 ? 1 : static_cast<int>(message.wParam);
}
