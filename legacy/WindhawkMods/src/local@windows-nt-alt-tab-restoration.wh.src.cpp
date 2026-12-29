// ==WindhawkMod==
// @id              windows-nt-alt-tab-restoration
// @name            Windows NT Alt+Tab restoration
// @description     Restores the classic Alt+Tab switcher (Windows NT-11 23H2) removed in Windows 11 24H2
// @version         0.1.1
// @author          Antonomasia
// @github          https://github.com/Antonomasia3rd
// @include         windhawk.exe
// @include         explorer.exe
// @compilerOptions -luser32 -lgdi32 -ldwmapi -lshell32 -ladvapi32
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# Windows NT Alt+Tab restoration

Windows has had a switcher of its own since Windows NT: a grey box with the
open windows' icons and the selected window's title in a sunken field below
them. Up to Windows 11 23H2 it was part of the kernel (`win32kfull.sys`) and
appeared whenever no program had claimed Alt+Tab: with Explorer closed, or
with Explorer told to leave Alt+Tab alone (`AltTabSettings` = 1 under
`HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer`, which
ExplorerPatcher calls the "Windows NT" switcher). Windows 11 24H2 removed it
from the kernel; since then Alt+Tab with no switcher only jumps to the next
window.

This mod brings that switcher back, rebuilt from 23H2's kernel code. It runs
in a Windhawk process of its own, so it keeps working while Explorer is
closed, has crashed or is restarting.

## When it appears

As before 24H2, only while no program has Alt+Tab registered:

- Explorer isn't running.
- `AltTabSettings` is 1 (restart Explorer after changing it), or
  ExplorerPatcher's window switcher is set to "Windows NT".

Whenever Explorer, or a switcher running inside it such as ExplorerPatcher's,
registers Alt+Tab, the mod lets go of it first, so Explorer's own switcher
keeps working as it does without the mod.

## What it reproduces

Read from 23H2's `win32kfull.sys` (22631.6060) and its symbols:

- The list: top-level windows from the top of the z-order down, visible and
  not cloaked (so not those of other virtual desktops), without tool and
  no-activate windows unless they have the app-window style, and without
  windows whose last active popup is disabled. Owned windows are listed
  through their owner chain's last active popup, as Windows did.
- The selection starts on the window after the active one (Alt+Shift+Tab: the
  one before). With only one window there is no box: Alt+Tab switches to it
  at once.
- Layout: a grid of at most `CoolSwitchColumns` by `CoolSwitchRows` icons
  (`HKCU\Control Panel\Desktop`, 7 by 3 by default; read when the mod starts,
  as Windows read them at sign-in). The box keeps the width of a full row and
  is centred in the primary monitor's work area. With more windows than the
  grid holds it scrolls a row at a time. Sizes follow the system DPI.
- Look: dialog frame, 3D face background, a 2-pixel highlight-colour frame
  around the selected icon, its title in the caption font, left aligned and
  cut with an ellipsis, in a sunken field.
- Icons: the root owner's large icon, else its class icon, else the icon it
  gives for `WM_QUERYDRAGICON` (asked without waiting and drawn when it comes),
  else the default application icon.
- Keys: Tab and Shift+Tab move the selection (also while held down); letting
  go of Alt switches to the selected window and restores it if it is
  minimised; Esc closes the box without switching; any other key closes it
  too and still goes to the window in front. The mouse doesn't affect it.
- The switch start, switch end and focus events Windows sent to accessibility
  tools.

## What it can't reproduce

- Screen readers: Windows' `GetAltTabInfo` and the accessibility support
  built into Windows for the switcher's window class (`#32771`) don't apply
  to a window a program creates. The events above are still sent.
- While an elevated window is in front and Windhawk isn't elevated, Windows
  doesn't let the mod see the keyboard directly. Letting go of Alt and Esc
  still work; other keys close the box a moment later instead of at once; a
  menu open in that elevated window isn't closed when the box opens.
- Windows also left out windows under an active lock screen, which programs
  can't ask about. The box can't open over the lock screen anyway.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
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

#include <dwmapi.h>
#include <shellapi.h>

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <memory>
#include <vector>

extern "C" IMAGE_DOS_HEADER __ImageBase;

namespace {

constexpr WCHAR kHostClass[] = L"WindhawkNtAltTabHost";
constexpr WCHAR kSwitchClass[] = L"WindhawkNtAltTabSwitch";
constexpr WCHAR kReleaseMessageName[] = L"WindhawkNtAltTabRelease";

HINSTANCE ModuleInstance() {
    return reinterpret_cast<HINSTANCE>(&__ImageBase);
}

bool g_isExplorer;

////////////////////////////////////////////////////////////////////////////////
// explorer.exe part.
//
// Windows showed its switcher only while no program had Alt+Tab registered.
// The tool process registers Alt+Tab whenever it is free; this part makes it
// let go each time Explorer, or a switcher running inside it, registers
// Alt+Tab. Explorer so always gets Alt+Tab first, as it did when the switcher
// was in the kernel.

using RegisterHotKey_t = BOOL(WINAPI*)(HWND, int, UINT, UINT);
RegisterHotKey_t RegisterHotKey_Original;
wh_common::HookDrainState g_hookDrain;

BOOL WINAPI RegisterHotKey_Hook(HWND hWnd, int id, UINT fsModifiers, UINT vk) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    if (!g_hookDrain.IsUnloading() && vk == VK_TAB &&
        (fsModifiers & (MOD_ALT | MOD_CONTROL | MOD_WIN)) == MOD_ALT) {
        HWND host = FindWindowExW(HWND_MESSAGE, nullptr, kHostClass, nullptr);
        if (host && !g_hookDrain.IsUnloading()) {
            DWORD_PTR released = 0;
            SendMessageTimeoutW(host, RegisterWindowMessageW(kReleaseMessageName),
                                0, 0, SMTO_ABORTIFHUNG, 250, &released);
            ModLog(L"Explorer registers Alt+%sTab; the switcher let go: %d",
                   (fsModifiers & MOD_SHIFT) ? L"Shift+" : L"", (int)released);
        }
    }

    return RegisterHotKey_Original(hWnd, id, fsModifiers, vk);
}

bool IsExplorerProcess() {
    WCHAR path[MAX_PATH];
    DWORD length = GetModuleFileNameW(nullptr, path, ARRAYSIZE(path));
    if (length == 0 || length >= ARRAYSIZE(path)) {
        return false;
    }

    PCWSTR name = wcsrchr(path, L'\\');
    name = name ? name + 1 : path;
    return _wcsicmp(name, L"explorer.exe") == 0;
}

BOOL ExplorerModInit() {
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    void* target =
        user32 ? (void*)GetProcAddress(user32, "RegisterHotKey") : nullptr;
    if (!target) {
        ModLog(L"RegisterHotKey not found");
        return FALSE;
    }

    if (!Wh_SetFunctionHook(target, (void*)RegisterHotKey_Hook,
                            (void**)&RegisterHotKey_Original)) {
        ModLog(L"Wh_SetFunctionHook(RegisterHotKey) failed");
        return FALSE;
    }
    return TRUE;
}

////////////////////////////////////////////////////////////////////////////////
// Tool process part: the switcher, rebuilt from Windows 11 23H2's
// win32kfull.sys (22631.6060). Functions are named after the kernel functions
// they follow; the offsets in comments are those of tagSwitchWndInfo and the
// kernel's DPI server info.

enum : int {
    kHotkeyAltTab = 1,
    kHotkeyAltShiftTab = 2,
    kHotkeyAltEsc = 3,
    kHotkeyAltShiftEsc = 4,
};

enum : UINT_PTR {
    kTimerGrab = 1,
    kTimerKeys = 2,
};

constexpr UINT kMsgAltUp = WM_APP + 1;
constexpr UINT kMsgCancel = WM_APP + 2;

using InternalGetWindowIcon_t = HICON(WINAPI*)(HWND, UINT);
using InternalGetWindowText_t = int(WINAPI*)(HWND, LPWSTR, int);
using SwitchToThisWindow_t = void(WINAPI*)(HWND, BOOL);

InternalGetWindowIcon_t pInternalGetWindowIcon;
InternalGetWindowText_t pInternalGetWindowText;
SwitchToThisWindow_t pSwitchToThisWindow;

HANDLE g_uiThread;
HANDLE g_uiReady;
std::atomic<HWND> g_host{nullptr};
UINT g_releaseMsg;
std::atomic<bool> g_haveAltTab{false};
bool g_grabPaused;
DWORD g_grabPausedUntil;

// gnFastAltTabColumns and gnFastAltTabRows.
int g_maxColumns = 7;
int g_maxRows = 3;

// The kernel's DPI server info for the system DPI, taken when a switch
// starts.
struct Metrics {
    UINT dpi = 96;
    int border = 1;          // +0x04
    HFONT font = nullptr;    // +0x08: the caption font
    int cxChar = 7;          // +0x10
    int cyChar = 15;         // +0x14
};

Metrics g_metrics;

// tagSwitchWndInfo.
struct SwitchInfo {
    std::vector<HWND> tasks;  // the list, top of the z-order first
    int cTotal = 0;           // +0x28
    int cShown = 0;           // +0x2C
    bool fScroll = false;     // +0x30: more windows than the grid holds
    int iFirst = 0;           // +0x34: the first window shown
    int cols = 0;             // +0x38
    int rows = 0;             // +0x3C
    int lastRowCols = 0;      // +0x40
    int iCol = 0;             // +0x44
    int iRow = 0;             // +0x48
    int cx = 0;               // +0x4C
    int cy = 0;               // +0x50
    int xFirst = 0;           // +0x54
    int yFirst = 0;           // +0x58
    RECT rcText{};            // +0x5C
    int iconSize = 0;         // +0x70
    int cellSize = 0;         // +0x74
    int iSel = 0;             // +0x20 (phwndCurrent), as an index
};

std::shared_ptr<SwitchInfo> g_pswi;  // the switch window's info (Getpswi)
HWND g_hwndSwitch;                   // gspwndAltTab
HWND g_hwndActivate;                 // gspwndActivate: where Alt's release goes

HHOOK g_keyboardHook;
bool g_keyWasDown[256];

HICON g_defaultIcon;              // the kernel's default application icon
std::vector<BYTE> g_noIconBits;   // InternalGetWindowIcon for an icon-less window

void StopKeyWatch();
void PaintIconsInSwitchWindow(const std::shared_ptr<SwitchInfo>& p,
                              HDC hdcIn,
                              int iTask,
                              int count,
                              bool fScroll,
                              bool fScrollDown,
                              HICON oneIcon);

bool AltDown() {
    return GetAsyncKeyState(VK_MENU) < 0;
}

LONG_PTR Style(HWND hwnd) {
    return GetWindowLongPtrW(hwnd, GWL_STYLE);
}

LONG_PTR ExStyle(HWND hwnd) {
    return GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
}

int ReadDesktopInt(PCWSTR name, int fallback) {
    BYTE data[64]{};
    DWORD size = sizeof(data) - sizeof(WCHAR);
    DWORD type = 0;
    if (RegGetValueW(HKEY_CURRENT_USER, L"Control Panel\\Desktop", name,
                     RRF_RT_REG_SZ | RRF_RT_REG_DWORD, &type, data,
                     &size) != ERROR_SUCCESS) {
        return fallback;
    }

    if (type == REG_DWORD) {
        return (int)*reinterpret_cast<DWORD*>(data);
    }

    return _wtoi(reinterpret_cast<PCWSTR>(data));
}

FARPROC GetUser32Proc(LPCSTR name) {
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    return user32 ? GetProcAddress(user32, name) : nullptr;
}

UINT GetSystemDpiCompat() {
    using GetDpiForSystem_t = UINT(WINAPI*)();
    static const auto pGetDpiForSystem =
        reinterpret_cast<GetDpiForSystem_t>(GetUser32Proc("GetDpiForSystem"));
    if (pGetDpiForSystem) {
        UINT dpi = pGetDpiForSystem();
        if (dpi > 0) {
            return dpi;
        }
    }
    if (HDC hdc = GetDC(nullptr)) {
        int dpi = GetDeviceCaps(hdc, LOGPIXELSX);
        ReleaseDC(nullptr, hdc);
        if (dpi > 0) {
            return static_cast<UINT>(dpi);
        }
    }
    return 96;
}

BOOL SystemParametersInfoForDpiCompat(UINT uiAction,
                                      UINT uiParam,
                                      PVOID pvParam,
                                      UINT fWinIni,
                                      UINT dpi) {
    using SystemParametersInfoForDpi_t =
        BOOL(WINAPI*)(UINT, UINT, PVOID, UINT, UINT);
    static const auto pSystemParametersInfoForDpi =
        reinterpret_cast<SystemParametersInfoForDpi_t>(
            GetUser32Proc("SystemParametersInfoForDpi"));
    if (pSystemParametersInfoForDpi) {
        return pSystemParametersInfoForDpi(uiAction, uiParam, pvParam, fWinIni,
                                           dpi);
    }
    return SystemParametersInfoW(uiAction, uiParam, pvParam, fWinIni);
}

int GetSystemMetricsForDpiCompat(int nIndex, UINT dpi) {
    using GetSystemMetricsForDpi_t = int(WINAPI*)(int, UINT);
    static const auto pGetSystemMetricsForDpi =
        reinterpret_cast<GetSystemMetricsForDpi_t>(
            GetUser32Proc("GetSystemMetricsForDpi"));
    if (pGetSystemMetricsForDpi) {
        return pGetSystemMetricsForDpi(nIndex, dpi);
    }
    return GetSystemMetrics(nIndex);
}

void SetThreadDpiAwarenessContextCompat(DPI_AWARENESS_CONTEXT dpiContext) {
    using SetThreadDpiAwarenessContext_t =
        DPI_AWARENESS_CONTEXT(WINAPI*)(DPI_AWARENESS_CONTEXT);
    static const auto pSetThreadDpiAwarenessContext =
        reinterpret_cast<SetThreadDpiAwarenessContext_t>(
            GetUser32Proc("SetThreadDpiAwarenessContext"));
    if (pSetThreadDpiAwarenessContext) {
        pSetThreadDpiAwarenessContext(dpiContext);
    }
}

void LoadMetrics() {
    if (g_metrics.font) {
        DeleteObject(g_metrics.font);
        g_metrics.font = nullptr;
    }

    const UINT prevDpi = g_metrics.dpi;
    g_metrics.dpi = GetSystemDpiCompat();
    if (prevDpi != g_metrics.dpi) {
        g_noIconBits.clear();
    }

    NONCLIENTMETRICSW ncm{};
    ncm.cbSize = sizeof(ncm);
    if (!SystemParametersInfoForDpiCompat(SPI_GETNONCLIENTMETRICS, sizeof(ncm),
                                           &ncm, 0, g_metrics.dpi)) {
        ncm.cbSize = sizeof(ncm);
        SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0);
    }

    g_metrics.font = CreateFontIndirectW(&ncm.lfCaptionFont);

    // GetCharDimensions, as the kernel measured the font.
    TEXTMETRICW tm{};
    SIZE size{};
    if (HDC hdc = GetDC(nullptr)) {
        HGDIOBJ oldFont = SelectObject(hdc, g_metrics.font);
        GetTextMetricsW(hdc, &tm);
        GetTextExtentPoint32W(
            hdc, L"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ", 52, &size);
        SelectObject(hdc, oldFont);
        ReleaseDC(nullptr, hdc);
    }

    g_metrics.cxChar = size.cx > 0 ? (size.cx / 26 + 1) / 2 : 8;
    g_metrics.cyChar = tm.tmHeight > 0 ? tm.tmHeight : 16;

    // The border width, scaled from 96 DPI as EnsureServerInfoForDpi does.
    UINT border = 1;
    SystemParametersInfoW(SPI_GETBORDER, 0, &border, 0);
    if (border < 1) {
        border = 1;
    }

    g_metrics.border = (int)((g_metrics.dpi * border + 48) / 96);
}

void GetPrimaryMonitorRects(RECT* monitor, RECT* work) {
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    if (GetMonitorInfoW(MonitorFromPoint(POINT{}, MONITOR_DEFAULTTOPRIMARY),
                        &info)) {
        *monitor = info.rcMonitor;
        *work = info.rcWork;
        return;
    }

    SetRect(monitor, 0, 0, GetSystemMetrics(SM_CXSCREEN),
            GetSystemMetrics(SM_CYSCREEN));
    *work = *monitor;
}

bool IsCloaked(HWND hwnd) {
    DWORD cloaked = 0;
    return SUCCEEDED(DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &cloaked,
                                           sizeof(cloaked))) &&
           cloaked;
}

bool IsIcon(HICON icon) {
    ICONINFO info{};
    if (!GetIconInfo(icon, &info)) {
        return false;
    }

    if (info.hbmColor) {
        DeleteObject(info.hbmColor);
    }

    if (info.hbmMask) {
        DeleteObject(info.hbmMask);
    }

    return true;
}

std::vector<BYTE> IconBits(HICON icon) {
    std::vector<BYTE> bits;
    ICONINFO info{};
    if (!GetIconInfo(icon, &info)) {
        return bits;
    }

    HDC hdc = GetDC(nullptr);
    if (hdc) {
        for (HBITMAP bitmap : {info.hbmColor, info.hbmMask}) {
            BITMAP bm{};
            if (!bitmap || !GetObjectW(bitmap, sizeof(bm), &bm)) {
                continue;
            }
            const int width = bm.bmWidth;
            const int height = std::abs(bm.bmHeight);
            if (width <= 0 || height <= 0) {
                continue;
            }

            BITMAPINFO bi{};
            bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
            bi.bmiHeader.biWidth = width;
            bi.bmiHeader.biHeight = height;
            bi.bmiHeader.biPlanes = 1;
            bi.bmiHeader.biBitCount = 32;
            bi.bmiHeader.biCompression = BI_RGB;

            size_t offset = bits.size();
            bits.resize(offset + 8 +
                        static_cast<size_t>(width) *
                            static_cast<size_t>(height) * 4);
            memcpy(&bits[offset], &width, 4);
            memcpy(&bits[offset + 4], &height, 4);
            GetDIBits(hdc, bitmap, 0, height, &bits[offset + 8], &bi,
                      DIB_RGB_COLORS);
        }

        ReleaseDC(nullptr, hdc);
    }

    if (info.hbmColor) {
        DeleteObject(info.hbmColor);
    }

    if (info.hbmMask) {
        DeleteObject(info.hbmMask);
    }

    return bits;
}

// The window's own large icon (WM_SETICON) or else its class's: what the
// kernel read from the window and its class without asking the window.
// InternalGetWindowIcon reads the same field, but falls back to a default
// icon, which is told apart by its pixels. The caller destroys the icon when
// *owned is set.
HICON WindowOrClassIcon(HWND hwnd, bool* owned) {
    *owned = false;
    HICON classIcon = (HICON)GetClassLongPtrW(hwnd, GCLP_HICON);
    if (pInternalGetWindowIcon) {
        HICON copy = pInternalGetWindowIcon(hwnd, ICON_BIG);
        if (copy) {
            if (!classIcon && !g_noIconBits.empty() &&
                IconBits(copy) == g_noIconBits) {
                DestroyIcon(copy);
                return nullptr;
            }

            *owned = true;
            return copy;
        }
    }

    return classIcon;
}

// BuildHwndList(desktop's first child, BWL_ENUMLIST): every top-level window,
// in z-order.
std::vector<HWND> BuildTopLevelList() {
    std::vector<HWND> list;
    for (int attempt = 0; attempt < 3; attempt++) {
        list.clear();
        bool complete = true;
        for (HWND hwnd = GetWindow(GetDesktopWindow(), GW_CHILD); hwnd;) {
            list.push_back(hwnd);
            if (list.size() > 0x10000) {
                break;
            }

            HWND next = GetWindow(hwnd, GW_HWNDNEXT);
            if (!next && !IsWindow(hwnd)) {
                // Destroyed while walking the list: start again.
                complete = false;
                break;
            }

            hwnd = next;
        }

        if (complete) {
            break;
        }
    }

    return list;
}

// _IsTaskWindow.
bool IsTaskWindow(HWND hwnd, HWND hwndCurrent) {
    LONG_PTR exStyle = ExStyle(hwnd);
    if (!(exStyle & WS_EX_APPWINDOW) &&
        (exStyle & (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE))) {
        return false;
    }

    if (!((Style(hwnd) & WS_VISIBLE) && !IsCloaked(hwnd)) &&
        hwnd != hwndCurrent) {
        return false;
    }

    HWND lastActive = GetLastActivePopup(hwnd);
    if (lastActive && (Style(lastActive) & WS_DISABLED)) {
        return false;
    }

    // The kernel also left out windows under an active lock screen
    // (IsWindowUnderActiveLockScreen), which programs can't ask about.
    return true;
}

// _RemoveNonTaskWindows.
std::vector<HWND> RemoveNonTaskWindows(const std::vector<HWND>& list,
                                       HWND hwndCurrent,
                                       int* piCurrent) {
    std::vector<HWND> tasks;
    *piCurrent = -1;
    for (HWND hwnd : list) {
        if (!IsWindow(hwnd) || !IsTaskWindow(hwnd, hwndCurrent)) {
            continue;
        }

        // The window that stands for this one's owner chain: the first with
        // WS_EX_APPWINDOW, else the root owner. A window owned by a tool
        // window stands for itself if it's a control parent (a dialog) and
        // the tool window has no owner; otherwise it's left out.
        HWND root = hwnd;
        bool skip = false;
        for (int depth = 0; depth < 64; ++depth) {
            if (ExStyle(root) & WS_EX_APPWINDOW) {
                break;
            }

            HWND owner = GetWindow(root, GW_OWNER);
            if (!owner) {
                break;
            }

            if (ExStyle(owner) & WS_EX_TOOLWINDOW) {
                if (!(ExStyle(root) & WS_EX_CONTROLPARENT) ||
                    GetWindow(owner, GW_OWNER)) {
                    skip = true;
                } else {
                    root = hwnd;
                }
                break;
            }

            root = owner;
        }

        if (skip) {
            continue;
        }

        // Listed only if it's the first task window from that window's last
        // active popup up the owner chain.
        HWND popup = GetLastActivePopup(root);
        if (!popup) {
            continue;
        }

        HWND task = popup;
        for (int depth = 0; task && !IsTaskWindow(task, hwndCurrent) && depth < 64;
             ++depth) {
            task = GetWindow(task, GW_OWNER);
        }

        if (task && task != hwnd) {
            continue;
        }

        if (hwnd == hwndCurrent) {
            *piCurrent = (int)tasks.size();
        }

        tasks.push_back(hwnd);
    }

    return tasks;
}

// NextPrevTaskIndex.
int NextPrevTaskIndex(const SwitchInfo& s, int index, int count, bool next) {
    if (s.cTotal <= 0) {
        return 0;
    }
    if (index < 0) {
        return next ? 0 : s.cTotal - 1;
    }
    if (next) {
        int i = index + count;
        return i < s.cTotal ? i : i - s.cTotal;
    }

    int i = index - count;
    return i < 0 ? i + s.cTotal : i;
}

// NextPrevPhwnd, with an index for the pointer.
int NextPrevPhwnd(const SwitchInfo& s, int index, bool next) {
    if (next) {
        return index + 1 == s.cTotal ? 0 : index + 1;
    }

    return index == 0 ? s.cTotal - 1 : index - 1;
}

// InitSwitchWndInfo. Returns the window to select first; *ppswi stays empty
// when there are fewer than two windows to list.
HWND InitSwitchWndInfo(std::shared_ptr<SwitchInfo>* ppswi,
                       HWND hwndCurrent,
                       bool fPrev) {
    ppswi->reset();

    int iCurrent;
    std::vector<HWND> tasks =
        RemoveNonTaskWindows(BuildTopLevelList(), hwndCurrent, &iCurrent);
    int count = (int)tasks.size();
    if (count < 2) {
        // One window: no box, the caller switches to it. None: the shell
        // window, as the kernel did.
        return count == 1 ? tasks[0] : GetShellWindow();
    }

    auto p = std::make_shared<SwitchInfo>();
    p->tasks = std::move(tasks);
    p->cTotal = count;
    p->cShown = count;
    p->iconSize = GetSystemMetricsForDpiCompat(SM_CXICON, g_metrics.dpi);
    p->cellSize = p->iconSize + MulDiv(11, g_metrics.dpi, 96);
    p->iSel = (iCurrent < 0)
                  ? (fPrev ? p->cTotal - 1 : 0)
                  : NextPrevTaskIndex(*p, iCurrent, 1, !fPrev);

    int cols = count < g_maxColumns ? count : g_maxColumns;
    int rows = count / cols;
    int rem = count - rows * cols;
    if (rem) {
        rows++;
    }

    if (rows > g_maxRows) {
        rows = g_maxRows;
        rem = cols;
        p->cShown = rows * cols;
        p->fScroll = true;
    }

    p->cols = cols;
    p->rows = rows;
    p->lastRowCols = rem ? rem : cols;

    if (p->iSel >= rows * cols) {
        p->iRow = (std::min)((rows >> 2) + 1, rows - 1);
        p->iCol = (std::min)((cols >> 2) + 1, cols - 1);
        p->iFirst = (std::max)(0, p->iSel - p->iRow * cols - p->iCol);
    } else {
        p->iRow = p->iSel / cols;
        p->iCol = p->iSel - p->iRow * cols;
        p->iFirst = 0;
    }

    // The box keeps the width of a full row, whatever the number of windows.
    RECT monitor, work;
    GetPrimaryMonitorRects(&monitor, &work);
    const Metrics& m = g_metrics;

    int cx = p->cellSize * g_maxColumns + 6 * m.border + m.cxChar +
             p->iconSize / 2;
    int monitorWidth = monitor.right - monitor.left;
    if (monitorWidth < cx) {
        cx = monitorWidth;
    }

    int cy = m.cyChar / 2 + p->iconSize + p->cellSize * rows + 2 * m.cyChar;
    int monitorHeight = monitor.bottom - monitor.top;
    if (monitorHeight < cy) {
        cy = monitorHeight;
    }

    p->cx = cx;
    p->cy = cy;

    int iconColumns = rows == 1 ? p->lastRowCols : cols;
    p->xFirst = (cx - 4 * m.border - p->cellSize * iconColumns) >> 1;
    p->yFirst = p->iconSize >> 1;

    *ppswi = p;

    HWND first = p->tasks[p->iSel];
    return IsWindow(first) ? first : nullptr;
}

// DrawFrame(hdc, prc, 2, color << 3): a frame two pixels wide.
void DrawSwitchFrame(HDC hdc, const RECT& rc, int width, int colorIndex) {
    HGDIOBJ oldBrush = SelectObject(hdc, GetSysColorBrush(colorIndex));
    int right = rc.right - width;
    int bottom = rc.bottom - width;
    int cx = right - rc.left;
    int cy = bottom - rc.top;
    PatBlt(hdc, rc.left, rc.top, width, cy, PATCOPY);
    PatBlt(hdc, rc.left + width, rc.top, cx, width, PATCOPY);
    PatBlt(hdc, rc.left, bottom, cx, width, PATCOPY);
    PatBlt(hdc, right, rc.top + width, width, cy, PATCOPY);
    SelectObject(hdc, oldBrush);
}

// xxxDrawSwitchWndHilite.
void DrawSwitchWndHilite(const std::shared_ptr<SwitchInfo>& p,
                         HDC hdcIn,
                         int iCol,
                         int iRow,
                         bool fShow) {
    HDC hdc = hdcIn ? hdcIn : GetDC(g_hwndSwitch);
    if (!hdc) {
        return;
    }

    RECT rc;
    rc.left = p->xFirst + iCol * p->cellSize;
    rc.top = p->yFirst + iRow * p->cellSize;
    rc.right = rc.left + p->cellSize;
    rc.bottom = rc.top + p->cellSize;
    DrawSwitchFrame(hdc, rc, 2, fShow ? COLOR_HIGHLIGHT : COLOR_3DFACE);

    if (fShow) {
        COLORREF oldText = SetTextColor(hdc, GetSysColor(COLOR_BTNTEXT));
        COLORREF oldBack = SetBkColor(hdc, GetSysColor(COLOR_3DFACE));
        HGDIOBJ oldFont = SelectObject(hdc, g_metrics.font);

        HWND hwnd = p->tasks[p->iSel];
        if (IsWindow(hwnd)) {
            // The window's own text, read without asking the window, up to
            // 255 characters.
            WCHAR text[256];
            text[0] = L'\0';
            int length = pInternalGetWindowText
                             ? pInternalGetWindowText(hwnd, text, 256)
                             : GetWindowTextW(hwnd, text, 256);
            if (length < 0) {
                length = 0;
            }

            RECT rcText = p->rcText;
            FillRect(hdc, &rcText, GetSysColorBrush(COLOR_3DFACE));

            DRAWTEXTPARAMS params{};
            params.cbSize = sizeof(params);
            DrawTextExW(hdc, text, length, &rcText,
                        DT_NOPREFIX | DT_END_ELLIPSIS | DT_SINGLELINE, &params);
        }

        SelectObject(hdc, oldFont);
        SetBkColor(hdc, oldBack);
        SetTextColor(hdc, oldText);
    }

    if (!hdcIn) {
        ReleaseDC(g_hwndSwitch, hdc);
    }
}

// DrawIconCallBack: the answer to WM_QUERYDRAGICON.
void CALLBACK DrawIconCallBack(HWND hwnd,
                               UINT /*msg*/,
                               ULONG_PTR data,
                               LRESULT result) {
    HWND hwndSwitch = reinterpret_cast<HWND>(data);
    std::shared_ptr<SwitchInfo> p = g_pswi;
    if (!p || !hwndSwitch || hwndSwitch != g_hwndSwitch ||
        !(Style(hwndSwitch) & WS_VISIBLE)) {
        return;
    }

    for (int i = 0; i < p->cTotal; i++) {
        HWND w = p->tasks[i];
        for (int depth = 0; w && depth < 64; w = GetWindow(w, GW_OWNER), ++depth) {
            if (w != hwnd) {
                continue;
            }

            HICON icon = reinterpret_cast<HICON>(result);
            if (!icon || !IsIcon(icon)) {
                icon = g_defaultIcon;
            }

            PaintIconsInSwitchWindow(p, nullptr, i, 1, false, false, icon);
            return;
        }
    }
}

// xxxPaintIconsInSwitchWindow.
void PaintIconsInSwitchWindow(const std::shared_ptr<SwitchInfo>& p,
                              HDC hdcIn,
                              int iTask,
                              int count,
                              bool fScroll,
                              bool fScrollDown,
                              HICON oneIcon) {
    HWND hwndSwitch = g_hwndSwitch;
    HDC hdc = hdcIn ? hdcIn : GetDC(hwndSwitch);
    if (!hdc) {
        return;
    }
    const int cell = p->cellSize;
    const int iconSize = p->iconSize;
    const int gap = cell - iconSize;
    int row = 0;
    int col = 0;

    if (fScroll) {
        RECT rcScroll{p->xFirst, p->yFirst, p->xFirst + cell * p->cols,
                      p->yFirst + cell * p->rows};
        ScrollDC(hdc, 0, fScrollDown ? -cell : cell, &rcScroll, &rcScroll,
                 nullptr, nullptr);
        if (fScrollDown) {
            row = p->rows - 1;
        }

        count = p->cols;
        iTask = fScrollDown ? NextPrevTaskIndex(*p, p->iFirst,
                                                (p->rows - 1) * p->cols, true)
                            : p->iFirst;
    }

    bool paint = true;
    if (oneIcon) {
        int position = iTask - p->iFirst;
        if (position < 0) {
            position += p->cTotal;
        }

        row = position / p->cols;
        if (row >= p->rows) {
            paint = false;
        } else {
            col = position - row * p->cols;
        }
    }

    const int xStart = gap / 2 + p->xFirst;
    int x = cell * col + xStart;
    int y = p->yFirst + cell * row + gap / 2;
    HBRUSH face = GetSysColorBrush(COLOR_3DFACE);
    int index = iTask;

    while (paint && count > 0) {
        count--;
        if (!AltDown()) {
            break;
        }

        HICON icon = oneIcon;
        bool owned = false;
        HWND hwnd = p->tasks[index];
        if (!icon && IsWindow(hwnd)) {
            // DSW_GetTopLevelCreatorWindow: the root owner gives the icon.
            HWND root = hwnd;
            for (int depth = 0; depth < 64; ++depth) {
                HWND owner = GetWindow(root, GW_OWNER);
                if (!owner) {
                    break;
                }
                root = owner;
            }

            icon = WindowOrClassIcon(root, &owned);
            if (!icon) {
                // Asked without waiting; DrawIconCallBack draws the answer.
                SendMessageCallbackW(root, WM_QUERYDRAGICON, 0, 0,
                                     DrawIconCallBack,
                                     reinterpret_cast<ULONG_PTR>(g_hwndSwitch));
                if (g_pswi != p) {
                    break;
                }
            }
        }

        if (icon) {
            DrawIconEx(hdc, x, y, icon, iconSize, iconSize, 0, face,
                       DI_NORMAL);
            if (owned) {
                DestroyIcon(icon);
            }
        } else if (fScroll) {
            RECT rcIcon{x, y, x + iconSize, y + iconSize};
            FillRect(hdc, &rcIcon, face);
        }

        oneIcon = nullptr;
        if (count <= 0) {
            break;
        }

        index = NextPrevPhwnd(*p, index, true);
        if (col + 1 < p->cols) {
            col++;
            x += cell;
        } else {
            col = 0;
            x = xStart;
            y += cell;
        }
    }

    if (!hdcIn) {
        ReleaseDC(hwndSwitch, hdc);
    }
}

// xxxPaintSwitchWindow, which the kernel ran on WM_ERASEBKGND.
void PaintSwitchWindow(HWND hwnd, HDC hdcIn = nullptr) {
    std::shared_ptr<SwitchInfo> p = g_pswi;
    if (!p || hwnd != g_hwndSwitch || !(Style(hwnd) & WS_VISIBLE)) {
        return;
    }

    HDC hdc = hdcIn ? hdcIn : GetDC(hwnd);
    if (!hdc) {
        return;
    }
    const Metrics& m = g_metrics;

    if (AltDown()) {
        RECT& rc = p->rcText;
        GetClientRect(hwnd, &rc);
        FillRect(hdc, &rc, GetSysColorBrush(COLOR_3DFACE));

        // The title field: one character height high, one above the bottom,
        // two character widths in from the sides.
        int bottom = rc.bottom - m.cyChar;
        rc.left += 2 * m.cxChar;
        rc.right -= 2 * m.cxChar;
        rc.bottom = bottom;
        rc.top = bottom - m.cyChar;

        if (AltDown()) {
            RECT rcEdge{rc.left - (m.cxChar >> 1), rc.top - (m.cyChar >> 1),
                        rc.right + (m.cxChar >> 1),
                        rc.bottom + (m.cyChar >> 1)};
            DrawEdge(hdc, &rcEdge, EDGE_SUNKEN, BF_RECT);

            if (AltDown()) {
                PaintIconsInSwitchWindow(p, hdc, p->iFirst, p->cShown, false,
                                         false, nullptr);
                if (g_pswi == p && AltDown()) {
                    DrawSwitchWndHilite(p, hdc, p->iCol, p->iRow, true);
                }
            }
        }
    }

    if (!hdcIn) {
        ReleaseDC(hwnd, hdc);
    }
}

// xxxMoveSwitchWndHilite. Returns the window now selected.
HWND MoveSwitchWndHilite(const std::shared_ptr<SwitchInfo>& p, bool fPrev) {
    int iCol = p->iCol;
    int iRow = p->iRow;
    bool fScroll = false;

    if (fPrev) {
        if (iCol > 0) {
            iCol--;
        } else if (iRow > 0) {
            iRow--;
            iCol = p->cols - 1;
        } else if (p->fScroll) {
            fScroll = true;
            iCol = p->cols - 1;
            int first = p->iFirst - p->cols;
            p->iFirst = first < 0 ? first + p->cTotal : first;
        } else {
            iRow = p->rows - 1;
            iCol = p->lastRowCols - 1;
        }
    } else {
        bool lastRow = iRow == p->rows - 1;
        int lastCol = (lastRow ? p->lastRowCols : p->cols) - 1;
        if (iCol < lastCol) {
            iCol++;
        } else if (!lastRow) {
            iRow++;
            iCol = 0;
        } else if (p->fScroll) {
            fScroll = true;
            p->iFirst = NextPrevTaskIndex(*p, p->iFirst, p->cols, true);
            iCol = 0;
        } else {
            iRow = 0;
            iCol = 0;
        }
    }

    p->iSel = NextPrevPhwnd(*p, p->iSel, !fPrev);

    HWND hwnd = g_hwndSwitch;
    HDC hdc = GetDC(hwnd);
    if (!hdc) {
        return nullptr;
    }
    DrawSwitchWndHilite(p, hdc, p->iCol, p->iRow, false);
    if (g_pswi != p) {
        ReleaseDC(hwnd, hdc);
        return nullptr;
    }

    p->iRow = iRow;
    p->iCol = iCol;
    HWND selected = p->tasks[p->iSel];

    if (fScroll) {
        PaintIconsInSwitchWindow(p, hdc, p->iFirst, 0, true, !fPrev, nullptr);
        if (g_pswi != p) {
            ReleaseDC(hwnd, hdc);
            return selected;
        }
    }

    DrawSwitchWndHilite(p, hdc, iCol, iRow, true);
    ReleaseDC(hwnd, hdc);

    if (g_pswi == p) {
        NotifyWinEvent(EVENT_OBJECT_FOCUS, g_hwndSwitch, OBJID_CLIENT,
                       iRow * p->cols + iCol + 1);
    }

    return selected;
}

// xxxShowSwitchWindow.
bool ShowSwitchWindow() {
    HWND hwnd = g_hwndSwitch;
    std::shared_ptr<SwitchInfo> p = g_pswi;
    if (!hwnd || !p || !AltDown()) {
        return false;
    }

    RECT monitor, work;
    GetPrimaryMonitorRects(&monitor, &work);

    SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0,
                 SWP_NOSIZE | SWP_NOMOVE | SWP_NOREDRAW | SWP_NOACTIVATE);
    if (!(Style(hwnd) & WS_VISIBLE)) {
        int x = (work.right - p->cx + work.left) / 2;
        int y = (work.bottom - p->cy + work.top) / 2;
        SetWindowPos(hwnd, HWND_TOPMOST, x, y, p->cx, p->cy,
                     SWP_SHOWWINDOW | SWP_NOACTIVATE);
    }

    UpdateWindow(hwnd);
    if (g_hwndSwitch != hwnd) {
        return false;
    }

    NotifyWinEvent(EVENT_SYSTEM_SWITCHSTART, hwnd, OBJID_CLIENT, CHILDID_SELF);
    if (g_pswi != p) {
        return false;
    }

    NotifyWinEvent(EVENT_OBJECT_FOCUS, hwnd, OBJID_CLIENT,
                   p->iRow * p->cols + p->iCol + 1);
    return true;
}

// xxxCancelCoolSwitch.
bool CancelCoolSwitch() {
    HWND hwnd = g_hwndSwitch;
    if (!hwnd) {
        return false;
    }

    NotifyWinEvent(EVENT_SYSTEM_SWITCHEND, hwnd, OBJID_CLIENT, CHILDID_SELF);
    StopKeyWatch();
    g_hwndSwitch = nullptr;
    g_pswi.reset();
    DestroyWindow(hwnd);
    return true;
}

// The kernel switched with xxxSetForegroundWindow2 and SFW_SWITCH |
// SFW_ACTIVATERESTORE. SwitchToThisWindow(hwnd, TRUE) makes the same switch:
// the foreground as for a task switch, then SC_RESTORE for a minimised
// window.
void SwitchToTask(HWND hwnd) {
    if (pSwitchToThisWindow) {
        pSwitchToThisWindow(hwnd, TRUE);
    } else {
        SetForegroundWindow(hwnd);
    }
}

// xxxNextWindow's switch without a box, for a single window: the active
// window goes to the bottom first (not for Alt+Shift+Tab or a topmost one).
void SwitchDirectly(HWND active, HWND next, bool fPrev) {
    if (!fPrev && active && IsWindow(active) &&
        !(ExStyle(active) & WS_EX_TOPMOST)) {
        SetWindowPos(active, HWND_BOTTOM, 0, 0, 0, 0,
                     SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE |
                         SWP_NOSENDCHANGING | SWP_DEFERERASE |
                         SWP_ASYNCWINDOWPOS);
    }

    SwitchToTask(next);
}

// EditionHandleAltTab: Alt was let go.
void OnAltUp() {
    if (!g_hwndSwitch) {
        return;
    }

    HWND target = g_hwndActivate;
    CancelCoolSwitch();
    g_hwndActivate = nullptr;
    if (target && IsWindow(target)) {
        SwitchToTask(target);
    }
}

// EditionHandleAltTabCancel: any key but Tab, Shift and Alt closes the box
// without switching.
void CancelSwitch() {
    if (CancelCoolSwitch()) {
        g_hwndActivate = nullptr;
    }
}

UINT GenericVk(DWORD vk) {
    switch (vk) {
        case VK_LSHIFT:
        case VK_RSHIFT:
            return VK_SHIFT;
        case VK_LCONTROL:
        case VK_RCONTROL:
            return VK_CONTROL;
        case VK_LMENU:
        case VK_RMENU:
            return VK_MENU;
    }

    return vk;
}

// The kernel saw the keyboard first. The keyboard hook does the same for
// windows of Windhawk's integrity level or lower.
LRESULT CALLBACK KeyboardProc(int code, WPARAM wParam, LPARAM lParam) {
    if (code == HC_ACTION && g_hwndSwitch) {
        auto* key = reinterpret_cast<KBDLLHOOKSTRUCT*>(lParam);
        UINT vk = GenericVk(key->vkCode);
        if (key->flags & LLKHF_UP) {
            // The window in front gets Alt's release first, as from the
            // kernel; the switch follows.
            if (vk == VK_MENU) {
                HWND host = g_host.load(std::memory_order_acquire);
                if (host) {
                    PostMessageW(host, kMsgAltUp, 0, 0);
                }
            }
        } else if (vk != VK_TAB && vk != VK_SHIFT && vk != VK_MENU) {
            HWND host = g_host.load(std::memory_order_acquire);
            if (host) {
                PostMessageW(host, kMsgCancel, 0, 0);
            }
            if (vk == VK_ESCAPE) {
                return 1;
            }
        }
    }

    return CallNextHookEx(nullptr, code, wParam, lParam);
}

bool IsSwitchKey(int vk) {
    switch (vk) {
        case VK_TAB:
        case VK_SHIFT:
        case VK_LSHIFT:
        case VK_RSHIFT:
        case VK_MENU:
        case VK_LMENU:
        case VK_RMENU:
            return true;
    }

    return false;
}

void StartKeyWatch() {
    for (int vk = 0; vk < 256; vk++) {
        g_keyWasDown[vk] = GetAsyncKeyState(vk) < 0;
    }

    if (!g_keyboardHook) {
        g_keyboardHook = SetWindowsHookExW(WH_KEYBOARD_LL, KeyboardProc,
                                           ModuleInstance(), 0);
    }

    // For an elevated window in front, which the hook doesn't see: Alt's
    // release and other keys by polling, Esc as a hotkey.
    HWND host = g_host.load(std::memory_order_acquire);
    if (host) {
        SetTimer(host, kTimerKeys, USER_TIMER_MINIMUM, nullptr);
        RegisterHotKey(host, kHotkeyAltEsc, MOD_ALT, VK_ESCAPE);
        RegisterHotKey(host, kHotkeyAltShiftEsc, MOD_ALT | MOD_SHIFT, VK_ESCAPE);
    }
}

void StopKeyWatch() {
    if (g_keyboardHook) {
        UnhookWindowsHookEx(g_keyboardHook);
        g_keyboardHook = nullptr;
    }

    HWND host = g_host.load(std::memory_order_acquire);
    if (host) {
        KillTimer(host, kTimerKeys);
        UnregisterHotKey(host, kHotkeyAltEsc);
        UnregisterHotKey(host, kHotkeyAltShiftEsc);
    }
}

void PollKeys() {
    if (!g_hwndSwitch) {
        StopKeyWatch();
        return;
    }

    if (!AltDown()) {
        OnAltUp();
        return;
    }

    // Only keys that went down since the box opened, as only new key
    // presses reached the kernel's handler.
    for (int vk = 0x08; vk < 0xFF; vk++) {
        if (IsSwitchKey(vk)) {
            continue;
        }

        bool down = GetAsyncKeyState(vk) < 0;
        bool wasDown = g_keyWasDown[vk];
        g_keyWasDown[vk] = down;
        if (down && !wasDown) {
            CancelSwitch();
            return;
        }
    }
}

HWND CreateSwitchWindow() {
    // As xxxNextWindow created it: a disabled popup with a dialog frame,
    // never activated.
    return CreateWindowExW(
        WS_EX_DLGMODALFRAME | WS_EX_TOOLWINDOW | WS_EX_WINDOWEDGE, kSwitchClass,
        nullptr, WS_POPUP | WS_DISABLED | WS_BORDER, 0, 0, 10, 10, nullptr,
        nullptr, ModuleInstance(), nullptr);
}

// xxxNextWindow for Alt+Tab.
void NextWindow() {
    const bool fPrev = GetAsyncKeyState(VK_SHIFT) < 0;

    if (g_hwndSwitch) {
        // Move on, past windows closed meanwhile.
        HWND first = nullptr;
        HWND found = nullptr;
        for (int step = 0;; ++step) {
            std::shared_ptr<SwitchInfo> p = g_pswi;
            if (!p) {
                return;
            }
            if (step >= p->cTotal) {
                break;
            }

            HWND hwnd = MoveSwitchWndHilite(p, fPrev);
            if (!hwnd) {
                break;
            }
            if (!first) {
                first = hwnd;
            } else if (first == hwnd) {
                break;
            }

            if (IsWindow(hwnd)) {
                found = hwnd;
                break;
            }
        }

        g_hwndActivate = found;
        if (!g_hwndActivate) {
            CancelCoolSwitch();
        }

        return;
    }

    HWND active = GetForegroundWindow();
    if (!active) {
        active = GetWindow(GetDesktopWindow(), GW_CHILD);
        if (!active) {
            return;
        }
    }

    DWORD_PTR result;
    SendMessageTimeoutW(active, WM_CANCELMODE, 0, 0, SMTO_ABORTIFHUNG, 100,
                        &result);

    LoadMetrics();
    if (g_noIconBits.empty() && pInternalGetWindowIcon) {
        HWND host = g_host.load(std::memory_order_acquire);
        if (host) {
            HICON copy = pInternalGetWindowIcon(host, ICON_BIG);
            if (copy) {
                g_noIconBits = IconBits(copy);
                DestroyIcon(copy);
            }
        }
    }

    std::shared_ptr<SwitchInfo> p;
    HWND next = InitSwitchWndInfo(&p, active, fPrev);
    if (!p) {
        if (next) {
            SwitchDirectly(active, next, fPrev);
        }
        return;
    }

    if (!next) {
        return;
    }

    g_defaultIcon = (HICON)LoadImageW(nullptr, MAKEINTRESOURCEW(32512),
                                      IMAGE_ICON, p->iconSize, p->iconSize,
                                      LR_SHARED);

    HWND hwnd = CreateSwitchWindow();
    if (!hwnd) {
        SwitchDirectly(active, next, fPrev);
        return;
    }

    g_hwndSwitch = hwnd;
    g_pswi = p;
    g_hwndActivate = next;

    StartKeyWatch();
    ShowSwitchWindow();

    // Alt may have been let go before the hotkey arrived: a quick Alt+Tab
    // switches without showing the box, as Windows did.
    if (g_hwndSwitch && !AltDown()) {
        OnAltUp();
    }
}

// xxxSwitchWndProc.
LRESULT CALLBACK SwitchWndProc(HWND hwnd,
                               UINT msg,
                               WPARAM wParam,
                               LPARAM lParam) {
    switch (msg) {
        case WM_CREATE:
            SetCursor(LoadCursorW(nullptr, IDC_ARROW));
            break;

        case WM_CLOSE:
            SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                         SWP_HIDEWINDOW | SWP_NOACTIVATE | SWP_NOZORDER |
                             SWP_NOMOVE | SWP_NOSIZE);
            if (hwnd == g_hwndSwitch) {
                CancelSwitch();
                return 0;
            }
            break;

        case WM_ERASEBKGND:
            return 1;

        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC paintDc = BeginPaint(hwnd, &ps);
            PaintSwitchWindow(hwnd, paintDc);
            EndPaint(hwnd, &ps);
            return 0;
        }
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void ReleaseAltTab() {
    if (!g_haveAltTab.load(std::memory_order_acquire)) {
        return;
    }

    HWND host = g_host.load(std::memory_order_acquire);
    if (host) {
        UnregisterHotKey(host, kHotkeyAltTab);
        UnregisterHotKey(host, kHotkeyAltShiftTab);
    }
    g_haveAltTab.store(false, std::memory_order_release);
    ModLog(L"Alt+Tab released");
}

DWORD GetOsBuildNumber() {
    using RtlGetVersion_t = LONG(WINAPI*)(PRTL_OSVERSIONINFOW);
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    auto pRtlGetVersion =
        ntdll ? reinterpret_cast<RtlGetVersion_t>(
                    GetProcAddress(ntdll, "RtlGetVersion"))
              : nullptr;
    if (!pRtlGetVersion) {
        return 0;
    }
    RTL_OSVERSIONINFOW info{};
    info.dwOSVersionInfoSize = sizeof(info);
    if (pRtlGetVersion(&info) != 0) {
        return 0;
    }
    return info.dwBuildNumber;
}

void TryGrabAltTab() {
    if (GetOsBuildNumber() < 26100) {
        return;
    }

    if (g_haveAltTab.load(std::memory_order_acquire)) {
        return;
    }

    if (g_grabPaused) {
        if ((int)(GetTickCount() - g_grabPausedUntil) < 0) {
            return;
        }

        g_grabPaused = false;
    }

    HWND host = g_host.load(std::memory_order_acquire);
    if (!host) {
        return;
    }

    if (!RegisterHotKey(host, kHotkeyAltTab, MOD_ALT, VK_TAB)) {
        return;
    }

    if (!RegisterHotKey(host, kHotkeyAltShiftTab, MOD_ALT | MOD_SHIFT,
                        VK_TAB)) {
        UnregisterHotKey(host, kHotkeyAltTab);
        return;
    }

    g_haveAltTab.store(true, std::memory_order_release);
    ModLog(L"Alt+Tab is free: the switcher took it");
}

LRESULT CALLBACK HostWndProc(HWND hwnd,
                             UINT msg,
                             WPARAM wParam,
                             LPARAM lParam) {
    if (g_releaseMsg && msg == g_releaseMsg) {
        // Explorer is about to register Alt+Tab.
        CancelSwitch();
        ReleaseAltTab();
        g_grabPaused = true;
        g_grabPausedUntil = GetTickCount() + 2000;
        return 1;
    }

    switch (msg) {
        case WM_HOTKEY:
            switch (wParam) {
                case kHotkeyAltTab:
                case kHotkeyAltShiftTab:
                    NextWindow();
                    break;
                case kHotkeyAltEsc:
                case kHotkeyAltShiftEsc:
                    CancelSwitch();
                    break;
            }
            return 0;

        case WM_TIMER:
            if (wParam == kTimerGrab) {
                TryGrabAltTab();
            } else if (wParam == kTimerKeys) {
                PollKeys();
            }
            return 0;

        case kMsgAltUp:
            OnAltUp();
            return 0;

        case kMsgCancel:
            CancelSwitch();
            return 0;

        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;

        case WM_DESTROY:
            CancelSwitch();
            ReleaseAltTab();
            KillTimer(hwnd, kTimerGrab);
            PostQuitMessage(0);
            return 0;
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

bool RegisterSwitcherClasses() {
    WNDCLASSEXW host{};
    host.cbSize = sizeof(host);
    host.lpfnWndProc = HostWndProc;
    host.hInstance = ModuleInstance();
    host.lpszClassName = kHostClass;
    if (!RegisterClassExW(&host)) {
        return false;
    }

    // The styles and cursor of the kernel's #32771 class.
    WNDCLASSEXW switchClass{};
    switchClass.cbSize = sizeof(switchClass);
    switchClass.style = CS_SAVEBITS | CS_HREDRAW | CS_VREDRAW;
    switchClass.lpfnWndProc = SwitchWndProc;
    switchClass.hInstance = ModuleInstance();
    switchClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    switchClass.lpszClassName = kSwitchClass;
    if (!RegisterClassExW(&switchClass)) {
        UnregisterClassW(kHostClass, ModuleInstance());
        return false;
    }

    return true;
}

void UnregisterSwitcherClasses() {
    UnregisterClassW(kSwitchClass, ModuleInstance());
    UnregisterClassW(kHostClass, ModuleInstance());
}

DWORD WINAPI UiThreadProc(LPVOID) {
    // The kernel drew the box at the system DPI.
    SetThreadDpiAwarenessContextCompat(DPI_AWARENESS_CONTEXT_SYSTEM_AWARE);

    g_releaseMsg = RegisterWindowMessageW(kReleaseMessageName);

    HWND host = nullptr;
    if (RegisterSwitcherClasses()) {
        host = CreateWindowExW(0, kHostClass, nullptr, 0, 0, 0, 0, 0,
                               HWND_MESSAGE, nullptr, ModuleInstance(),
                               nullptr);
        if (!host) {
            UnregisterSwitcherClasses();
        }
    }
    g_host.store(host, std::memory_order_release);

    if (host) {
        // Explorer may run at a lower integrity level than Windhawk.
        ChangeWindowMessageFilterEx(host, g_releaseMsg, MSGFLT_ALLOW,
                                    nullptr);

        if (pInternalGetWindowIcon) {
            HICON copy = pInternalGetWindowIcon(host, ICON_BIG);
            if (copy) {
                g_noIconBits = IconBits(copy);
                DestroyIcon(copy);
            }
        }

        TryGrabAltTab();
        SetTimer(host, kTimerGrab, 500, nullptr);
    }

    SetEvent(g_uiReady);
    if (!host) {
        return 1;
    }

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        DispatchMessageW(&msg);
    }

    g_host.store(nullptr, std::memory_order_release);
    if (g_metrics.font) {
        DeleteObject(g_metrics.font);
        g_metrics.font = nullptr;
    }

    UnregisterSwitcherClasses();
    return 0;
}

}  // namespace

BOOL WhTool_ModInit() {
    const DWORD build = GetOsBuildNumber();
    if (build < 26100) {
        ModLog(L"Build %lu keeps the native kernel Alt+Tab switcher; skipping tool mod init",
               build);
        return FALSE;
    }

    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    pInternalGetWindowIcon = (InternalGetWindowIcon_t)GetProcAddress(
        user32, "InternalGetWindowIcon");
    pInternalGetWindowText = (InternalGetWindowText_t)GetProcAddress(
        user32, "InternalGetWindowText");
    pSwitchToThisWindow =
        (SwitchToThisWindow_t)GetProcAddress(user32, "SwitchToThisWindow");

    // Read once, as the kernel read them at sign-in; fewer than one means
    // the default.
    g_maxColumns = ReadDesktopInt(L"CoolSwitchColumns", 7);
    if (g_maxColumns < 1) {
        g_maxColumns = 7;
    } else if (g_maxColumns > 64) {
        g_maxColumns = 64;
    }

    g_maxRows = ReadDesktopInt(L"CoolSwitchRows", 3);
    if (g_maxRows < 1) {
        g_maxRows = 3;
    } else if (g_maxRows > 64) {
        g_maxRows = 64;
    }

    g_uiReady = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!g_uiReady) {
        return FALSE;
    }

    g_uiThread = CreateThread(nullptr, 0, UiThreadProc, nullptr, 0, nullptr);
    if (!g_uiThread) {
        CloseHandle(g_uiReady);
        g_uiReady = nullptr;
        return FALSE;
    }

    WaitForSingleObject(g_uiReady, 10000);
    ModLog(L"Switcher ready: grid of %d by %d, Alt+Tab %s", g_maxColumns,
           g_maxRows, g_haveAltTab.load(std::memory_order_acquire) ? L"taken" : L"in use by another program");
    return g_host.load(std::memory_order_acquire) != nullptr;
}

void WhTool_ModUninit() {
    HWND host = g_host.load(std::memory_order_acquire);
    if (host) {
        PostMessageW(host, WM_CLOSE, 0, 0);
    }

    bool uiThreadExited = true;
    if (g_uiThread) {
        const DWORD wr = WaitForSingleObject(g_uiThread, 10000);
        if (wr != WAIT_OBJECT_0) {
            uiThreadExited = false;
            HMODULE pinned = nullptr;
            GetModuleHandleExW(
                GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                    GET_MODULE_HANDLE_EX_FLAG_PIN,
                reinterpret_cast<LPCWSTR>(&WhTool_ModUninit), &pinned);
            ModLog(L"UI thread did not exit in time (wait=%lu); pinning module",
                   wr);
        }
        CloseHandle(g_uiThread);
        g_uiThread = nullptr;
    }

    if (uiThreadExited && g_uiReady) {
        CloseHandle(g_uiReady);
        g_uiReady = nullptr;
    }
}

////////////////////////////////////////////////////////////////////////////////
// Windhawk tool mod implementation for mods which don't need to inject to other
// processes or hook other functions. Context:
// https://github.com/ramensoftware/windhawk/wiki/Mods-as-tools:-Running-mods-in-a-dedicated-process
//
// The mod loads and runs in a dedicated windhawk.exe process. This mod also
// targets explorer.exe: there, each callback calls the explorer part instead.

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
    g_hookDrain.Reset();
    const DWORD build = GetOsBuildNumber();
    if (build < 26100) {
        ModLog(L"Build %lu keeps the native kernel Alt+Tab switcher; mod disabled",
               build);
        return FALSE;
    }

    if (IsExplorerProcess()) {
        LoadFileLoggerSettings();
        g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModInit: file logging active (explorer)");
        g_isExplorer = true;
        return ExplorerModInit();
    }

    DWORD sessionId;
    if (ProcessIdToSessionId(GetCurrentProcessId(), &sessionId) &&
        sessionId == 0) {
        return FALSE;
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

    LoadFileLoggerSettings();
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModInit: file logging active");

    if (isCurrentToolModProcess) {
        g_toolModProcessMutex =
            CreateMutexW(nullptr, TRUE, L"windhawk-tool-mod_" WH_MOD_ID);
        if (!g_toolModProcessMutex) {
            ModLog(L"CreateMutexW failed");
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
            (IMAGE_DOS_HEADER*)GetModuleHandle(nullptr);
        if (!dosHeader || dosHeader->e_magic != IMAGE_DOS_SIGNATURE ||
            dosHeader->e_lfanew < static_cast<LONG>(sizeof(IMAGE_DOS_HEADER))) {
            ModLog(L"Invalid PE DOS header");
            ExitProcess(1);
        }
        IMAGE_NT_HEADERS* ntHeaders =
            (IMAGE_NT_HEADERS*)((BYTE*)dosHeader + dosHeader->e_lfanew);
        if (ntHeaders->Signature != IMAGE_NT_SIGNATURE ||
            ntHeaders->OptionalHeader.AddressOfEntryPoint == 0) {
            ModLog(L"Invalid PE NT header or entry point");
            ExitProcess(1);
        }

        DWORD entryPointRVA = ntHeaders->OptionalHeader.AddressOfEntryPoint;
        void* entryPoint = (BYTE*)dosHeader + entryPointRVA;

        if (!Wh_SetFunctionHook(entryPoint, (void*)EntryPoint_Hook, nullptr)) {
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
    switch (GetModuleFileName(nullptr, currentProcessPath,
                              ARRAYSIZE(currentProcessPath))) {
        case 0:
        case ARRAYSIZE(currentProcessPath):
            ModLog(L"GetModuleFileName failed");
            return;
    }

    WCHAR
    commandLine[MAX_PATH + 2 +
                (sizeof(L" -tool-mod \"" WH_MOD_ID "\"") / sizeof(WCHAR)) - 1];
    swprintf_s(commandLine, L"\"%s\" -tool-mod \"%s\"", currentProcessPath,
               WH_MOD_ID);

    HMODULE kernelModule = GetModuleHandle(L"kernelbase.dll");
    if (!kernelModule) {
        kernelModule = GetModuleHandle(L"kernel32.dll");
        if (!kernelModule) {
            ModLog(L"No kernelbase.dll/kernel32.dll");
            return;
        }
    }

    using CreateProcessInternalW_t = BOOL(WINAPI*)(
        HANDLE hUserToken, LPCWSTR lpApplicationName, LPWSTR lpCommandLine,
        LPSECURITY_ATTRIBUTES lpProcessAttributes,
        LPSECURITY_ATTRIBUTES lpThreadAttributes, WINBOOL bInheritHandles,
        DWORD dwCreationFlags, LPVOID lpEnvironment, LPCWSTR lpCurrentDirectory,
        LPSTARTUPINFOW lpStartupInfo,
        LPPROCESS_INFORMATION lpProcessInformation,
        PHANDLE hRestrictedUserToken);
    CreateProcessInternalW_t pCreateProcessInternalW =
        (CreateProcessInternalW_t)GetProcAddress(kernelModule,
                                                 "CreateProcessInternalW");
    if (!pCreateProcessInternalW) {
        ModLog(L"No CreateProcessInternalW");
        return;
    }

    STARTUPINFO si{};
    si.cb = sizeof(STARTUPINFO);
    si.dwFlags = STARTF_FORCEOFFFEEDBACK;
    PROCESS_INFORMATION pi;
    if (!pCreateProcessInternalW(nullptr, currentProcessPath, commandLine,
                                 nullptr, nullptr, FALSE, NORMAL_PRIORITY_CLASS,
                                 nullptr, nullptr, &si, &pi, nullptr)) {
        ModLog(L"CreateProcess failed");
        return;
    }

    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
}

void Wh_ModBeforeUninit() {
    g_hookDrain.BeginUnloading();
}

void Wh_ModSettingsChanged() {
    LoadFileLoggerSettings();
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModSettingsChanged: reloaded file logger settings");
}

void Wh_ModUninit() {
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModUninit");
    g_hookDrain.BeginUnloading();
    if (g_isExplorer) {
        g_hookDrain.DrainAndPin(L"Wh_ModUninit", 2000, reinterpret_cast<const void*>(&Wh_ModUninit));
        return;
    }
    if (g_isToolModProcessLauncher) {
        return;
    }

    WhTool_ModUninit();
    ExitProcess(0);
}
