// ==WindhawkMod==
// @id              explorerpatcher-tablet-mode-toggle
// @name            Tablet Mode toggle for ExplorerPatcher
// @description     Adds an Explorer tray toggle for the native Tablet Mode controller, with optional ExplorerPatcher taskbar integration
// @version         0.4.1
// @author          AI-assisted reverse-engineering experiment
// @include         explorer.exe
// @architecture    x86-64
// @compilerOptions -lole32 -luser32 -lshell32 -lgdi32 -ladvapi32
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# Tablet Mode toggle for ExplorerPatcher

This candidate's primary control is a native notification-area icon managed by
Explorer. Its checked `Tablet mode` menu item calls the real
ITabletModeController::SetMode through ImmersiveShell, so toggling the
controller does not require ExplorerPatcher. The icon is the shell's own
Tablet Mode glyph (Segoe MDL2 Assets U+EBFC), dimmed while Tablet Mode is off
and full strength while it is on. Windows places a newly registered
notification icon in the overflow flyout until it is dragged to the taskbar or
enabled under taskbar settings, so look there first. The ExplorerPatcher taskbar menu
and task-button sizing hooks are optional integrations that expose additional
Tablet Mode behavior when a compatible EP taskbar is loaded. The mod discovers
the loaded
`ep_taskbar.*.dll` module by name and validates the required decorated exports
and their executable module ranges. That covers the five x64 taskbar variants
inside the local `ep_setup.exe` (`rs2`, `co`, `fe`, `ni`, and `ge`) without
assuming their different image sizes are interchangeable.

The extracted local package's x64 taskbar identities are:

| Variant | PE timestamp | Image size |
| --- | ---: | ---: |
| `rs2` | `6A4A871E` | `00934000` |
| `co` | `6A4A870D` | `00934000` |
| `fe` | `6A4A871C` | `00932000` |
| `ge` | `6A4A8711` | `00958000` |
| `ni` | `6A4A871F` | `00957000` |

All five exported the same four required decorated methods when inspected.
At runtime, the mod still resolves and validates each export instead of relying
on these timestamps, so other family DLLs are considered only when their ABI
surface matches.

Matching PDBs and binaries contain the controller method in the sampled
Windows 10 1511, 1809, 22H2, and Windows 11 25H2 `twinui.dll` images. The
optional availability bypass is more restricted: it runs only when timestamp,
image size, CodeView
GUID/age, and the `GetMode`/`SetMode` RVAs match one of the exact symbolized
layouts below. The returned object and its active vtable slots must belong to
that same in-process `twinui.dll`. The byte offsets are relative to
the queried ITabletModeController interface pointer and were derived from each
image's `TabletModeController::SetMode` -> `SetModeInternal` disassembly.

| Windows image | `twinui.dll` PE / PDB identity | Availability offset |
| --- | --- | ---: |
| 10.0.10586.0 | `56CC01C3` / `B0B000`, PDB `F3A10074E9134D498944BEF76860C12E:1` | `+0x2A0` |
| 10.0.17763.1 | `87FD012A` / `6AB000`, PDB `5EE08652FE576C43576A79237A4F0A4B:1` | `+0x230` |
| 10.0.19041.3636 | `15FB3EA7` / `61B000`, PDB `F8BC08557F2FC0C9216601E9E3B6284A:1` | `+0x240` |
| 25H2 VHDX, twinui 10.0.26100.8328 | `F6316973` / `517000`, PDB `DA5179B96A98CC5D5C7843BE1FD387E5:1` | `+0x258` |
| 10.0.26100.1 | `7827BEC5` / `4FD000`, PDB `703B71F36094508A2C32634A12CB2DBC1:1` | `+0x250` |

On any other `twinui.dll` image, the private availability workaround is
disabled and the mod still calls the public controller interface normally.
If Windows rejects the transition because Tablet Mode is unavailable, the
menu remains usable but that transition can fail. No guessed offset is used.
These controller records do not imply that ExplorerPatcher bundles its
reimplemented taskbar for every listed Windows release; the menu hook only
runs when an `ep_taskbar.*.dll` with the required exports is loaded.

The local setup contains `.rs2`, `.co`, `.fe`, `.ni`, and `.ge`; it did not
contain an `.rs3` taskbar DLL. Other taskbar variants are considered only if
they expose the same four decorated exports in executable sections. This
recognition is static; the unbundled `.rs3` variant has not been inspected.

The controller transition is real shell state. This mod does not publish the
legacy Tablet Mode WNF state, force the broad TabletModeHelpers gates, change
StartMenuExperienceHost, or alter window-management behavior. It only supplies
the ExplorerPatcher taskbar control and its tablet-mode taskbar queries.

The candidate is x64. On 2026-11-22 it was installed and run on Windows 11
25H2 (`twinui.dll` 10.0.26100.1, ExplorerPatcher `.ge` taskbar): COM handed the
worker thread the in-process controller, so the availability write engaged,
and the tray toggle switched Tablet Mode on and off without restarting
Explorer. The ExplorerPatcher taskbar context-menu entry was not exercised. Its
command id 0x7E10 appears in none of the `.ge` image's menu resources (the
taskbar menu spans 0x193-0x272), and the id is claimed only when this mod
appended the item to the menu just built. The
current setup's five taskbar images were individually checked for the four
required exports. A future/other image is hooked only when those same decorated
exports resolve to executable code in that image. The `.rs3` image mentioned
by the user was not present in this setup and remains unverified. Windows 8.1
is outside ExplorerPatcher's documented taskbar support. Do not run this
alongside `windows-10-tablet-mode-restoration`; both hook the same controller
and ExplorerPatcher methods.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- bypassAvailabilityGate: true
  $name: Enable the matching controller's cached Tablet Mode availability
  $description: Writes only a symbolized, exact-image availability byte. Other twinui builds still use SetMode without a private write.
- forceTouchFriendlyButtons: true
  $name: Use ExplorerPatcher's touch-friendly task button width
  $description: Private +0x540 flag is used only on the exact symbolized .ge image; other taskbar variants skip this optional adjustment.
- refreshTaskbarAfterModeTransition: true
  $name: Refresh ExplorerPatcher after a mode change
- showNativeTrayToggle: true
  $name: Show the Explorer notification-area Tablet Mode toggle
- enableExplorerPatcherIntegration: true
  $name: Add Tablet Mode behavior to compatible ExplorerPatcher taskbars
  $description: Optional. The native tray toggle and TabletModeController work when this is disabled.
- restoreOriginalModeOnUnload: true
  $name: Restore the original controller mode when this mod unloads
- explorerPatcherWaitMs: 30000
  $name: Wait for ExplorerPatcher's taskbar DLL (ms)
*/
// ==/WindhawkModSettings==

#include <windows.h>
#include <objbase.h>
#include <servprov.h>
#include <shellapi.h>
#include <tlhelp32.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cwchar>

namespace {

const GUID kClsidImmersiveShell = {
    0xC2F03A33, 0x21F5, 0x47FA,
    {0xB4, 0xBB, 0x15, 0x63, 0x62, 0xA2, 0xF2, 0x39}};

const GUID kIidServiceProvider = {
    0x6D5140C1, 0x7436, 0x11CE,
    {0x80, 0x34, 0x00, 0xAA, 0x00, 0x60, 0x09, 0xFA}};

const GUID kIidTabletModeController = {
    0x4FDA780A, 0xACD2, 0x41F7,
    {0xB4, 0xF2, 0xEB, 0xE6, 0x74, 0xC9, 0xBF, 0x2A}};

struct ITabletModeController : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetMode(int* mode) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetMode(int mode, int trigger) = 0;
};

constexpr DWORD kExpectedEpTaskbarTimestamp = 0x6A4A8711;
constexpr DWORD kExpectedEpTaskbarSizeOfImage = 0x00958000;
constexpr GUID kEpTaskbarGePdbGuid = {
    0xADADA389, 0xD8C9, 0x4DAB,
    {0xB6, 0xBA, 0xA0, 0xB2, 0xF5, 0x2D, 0x92, 0x2E}};
constexpr DWORD kEpTaskbarGePdbAge = 6;
constexpr ptrdiff_t kEpTaskListTouchFlagOffset = 0x540;
constexpr int kTabletMode = 1;
constexpr int kDesktopMode = 0;
constexpr int kManualModeTrigger = 4;
constexpr UINT_PTR kTabletModeMenuCommand = 0x7E10;
constexpr UINT kTrayCallbackMessage = WM_APP + 0x731;
constexpr UINT kTrayModeChangedMessage = WM_APP + 0x732;
constexpr UINT kTrayIconId = 1;
constexpr wchar_t kTrayWindowClassName[] =
    L"Windhawk.ExplorerTabletModeToggle.TrayWindow";
// "TabletMode" in Segoe MDL2 Assets; the same glyph Windows 10's quick action
// used. The font ships with every Windows 10 and Windows 11 release.
constexpr wchar_t kTrayGlyphFace[] = L"Segoe MDL2 Assets";
constexpr wchar_t kTabletModeGlyph[] = L"\xEBFC";

struct ControllerPrivateLayout {
    DWORD timestamp;
    DWORD imageSize;
    GUID pdbGuid;
    DWORD pdbAge;
    uintptr_t getModeRva;
    uintptr_t setModeRva;
    ptrdiff_t availabilityOffset;
    PCWSTR description;
};

// These entries bind the private byte access to exact PE/PDB and method
// addresses. Unknown or updated LCUs continue through COM without a raw write.
const ControllerPrivateLayout kControllerLayouts[] = {
    {0x56CC01C3, 0x00B0B000,
     {0xF3A10074, 0xE913, 0x4D49,
      {0x89, 0x44, 0xBE, 0xF7, 0x68, 0x60, 0xC1, 0x2E}},
     1, 0x000625F0, 0x000303D0, 0x2A0,
     L"Windows 10 1511 / twinui 10.0.10586.0"},
    {0x87FD012A, 0x006AB000,
     {0x5EE08652, 0xFE57, 0x6C43,
      {0x57, 0x6A, 0x79, 0x23, 0x7A, 0x4F, 0x0A, 0x4B}},
     1, 0x00088A00, 0x003D0AF0, 0x230,
     L"Windows 10 1809 / twinui 10.0.17763.1"},
    {0x15FB3EA7, 0x0061B000,
     {0xF8BC0855, 0x7F2F, 0xC0C9,
      {0x21, 0x66, 0x01, 0xE9, 0xE3, 0xB6, 0x28, 0x4A}},
     1, 0x0008C090, 0x003D9D70, 0x240,
     L"Windows 10 22H2 / twinui 10.0.19041.3636"},
    {0xF6316973, 0x00517000,
     {0xDA5179B9, 0x6A98, 0xCC5D,
      {0x5C, 0x78, 0x43, 0xBE, 0x1F, 0xD3, 0x87, 0xE5}},
     1, 0x000C3E40, 0x00356990, 0x258,
     L"Windows 11 25H2 VHDX / twinui 10.0.26100.8328"},
    {0x7827BEC5, 0x004FD000,
     {0x703B71F3, 0x6094, 0x508A,
      {0x2C, 0x32, 0x63, 0x4A, 0x12, 0xCB, 0x2D, 0xBC}},
     1, 0x000C96A0, 0x00346E20, 0x250,
     L"Windows 11 25H2 / twinui 10.0.26100.1"},
};

HMODULE g_twinui = nullptr;
bool g_loadedTwinui = false;
const ControllerPrivateLayout* g_controllerLayout = nullptr;
HANDLE g_stopEvent = nullptr;
HANDLE g_toggleEvent = nullptr;
HANDLE g_controllerThread = nullptr;
HANDLE g_epThread = nullptr;
HANDLE g_trayThread = nullptr;
std::atomic<HWND> g_trayWindow{nullptr};
UINT g_taskbarCreatedMessage = 0;
// The following tray state is touched only on the tray UI thread.
bool g_trayIconAdded = false;
int g_trayNotifyVersion = 0;   // 4, 3, or 0 when the shell accepted neither
bool g_trayMenuOpen = false;
HICON g_trayGlyphOff = nullptr;  // owned; null falls back to a stock icon
HICON g_trayGlyphOn = nullptr;

std::atomic<bool> g_afterInit{false};
std::atomic<bool> g_unloading{false};
std::atomic<bool> g_togglePending{false};
std::atomic<int> g_controllerMode{-1};
// -1 means use ExplorerPatcher's original answer; 0/1 mirrors the controller.
std::atomic<int> g_modeOverride{-1};
std::atomic<bool> g_epHooksInstalled{false};

std::atomic<bool> g_bypassAvailability{true};
std::atomic<bool> g_forceTouchFriendlyButtons{true};
std::atomic<bool> g_refreshTaskbar{true};
std::atomic<bool> g_restoreOriginalModeOnUnload{true};
std::atomic<bool> g_showNativeTrayToggle{true};
std::atomic<bool> g_enableExplorerPatcherIntegration{true};
std::atomic<DWORD> g_epWaitMs{30000};
// True while the taskbar menu most recently built by ExplorerPatcher carries
// this mod's item. 0x7E10 is claimed only then, so if ExplorerPatcher ever
// uses that id itself its own command still reaches it.
std::atomic<bool> g_taskbarMenuItemAppended{false};

int g_originalMode = -1;
int g_originalAvailability = -1;
bool g_modeChangedByMod = false;
bool g_availabilityChangedByMod = false;

using TrayTabletQuery_t = bool(__cdecl*)(void* pThis);
using TaskBandTabletQuery_t = bool(__cdecl*)(void* pThis);
using BuildContextMenu_t = HMENU(__cdecl*)(void* pThis, int flags);
using ContextMenuInvoke_t = void(__cdecl*)(void* pThis, int command,
                                           const RECT* rect);
using ComputeSingleButtonWidth_t = int(__cdecl*)(
    void* pThis, int groupType, void* taskBtnGroup, int* constrainedWidth);

TrayTabletQuery_t TrayUI_IsTabletModeEnabled_Original = nullptr;
TaskBandTabletQuery_t CTaskBand_IsTabletModeEnabled_Original = nullptr;
BuildContextMenu_t TrayUI_BuildContextMenu_Original = nullptr;
ContextMenuInvoke_t TrayUI_ContextMenuInvoke_Original = nullptr;
ComputeSingleButtonWidth_t ComputeSingleButtonWidth_Original = nullptr;

LRESULT CALLBACK TabletModeTrayWindowProc(HWND hwnd, UINT message,
                                           WPARAM wParam, LPARAM lParam);
void UpdateTrayIconTooltip();
void NotifyTrayModeChanged();
bool QueueToggleRequest();
DWORD WINAPI TrayUiThreadProc(void*);
void StopTrayUiThread();
bool WaitForShellOwner();

void RefreshTaskbarLayoutAfterModeTransition();
bool __cdecl EP_TrayUI_IsTabletModeEnabled_Hook(void* pThis);
bool __cdecl EP_CTaskBand_IsTabletModeEnabled_Hook(void* pThis);
HMENU __cdecl EP_TrayUI_BuildContextMenu_Hook(void* pThis, int flags);
void __cdecl EP_TrayUI_ContextMenuInvoke_Hook(void* pThis, int command,
                                              const RECT* rect);
int __cdecl EP_ComputeSingleButtonWidth_Hook(void* pThis, int groupType,
                                             void* taskBtnGroup,
                                             int* constrainedWidth);

void LoadSettings() {
    g_bypassAvailability =
        Wh_GetIntSetting(L"bypassAvailabilityGate") != 0;
    g_forceTouchFriendlyButtons =
        Wh_GetIntSetting(L"forceTouchFriendlyButtons") != 0;
    g_refreshTaskbar =
        Wh_GetIntSetting(L"refreshTaskbarAfterModeTransition") != 0;
    g_restoreOriginalModeOnUnload =
        Wh_GetIntSetting(L"restoreOriginalModeOnUnload") != 0;
    g_showNativeTrayToggle =
        Wh_GetIntSetting(L"showNativeTrayToggle") != 0;
    g_enableExplorerPatcherIntegration =
        Wh_GetIntSetting(L"enableExplorerPatcherIntegration") != 0;

    int waitMs = Wh_GetIntSetting(L"explorerPatcherWaitMs");
    if (waitMs < 1000) waitMs = 1000;
    if (waitMs > 120000) waitMs = 120000;
    g_epWaitMs = static_cast<DWORD>(waitMs);
}

PCWSTR GetCurrentTrayTooltip() {
    if (g_togglePending.load(std::memory_order_acquire)) {
        return L"Tablet mode: switching";
    }

    const int override = g_modeOverride.load(std::memory_order_acquire);
    const int mode = override >= 0
                         ? override
                         : g_controllerMode.load(std::memory_order_acquire);
    if (mode == kTabletMode) return L"Tablet mode: on";
    if (mode == kDesktopMode) return L"Tablet mode: off";
    return L"Tablet mode";
}

bool TaskbarUsesLightTheme() {
    DWORD value = 0;
    DWORD size = sizeof(value);
    return RegGetValueW(
               HKEY_CURRENT_USER,
               L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
               L"SystemUsesLightTheme", RRF_RT_REG_DWORD, nullptr, &value,
               &size) == ERROR_SUCCESS &&
           value != 0;
}

// Renders the shell's Tablet Mode glyph into a small alpha icon so the entry
// is recognizable in the notification area. The glyph is dimmed while Tablet
// Mode is off and full strength while it is on. Returns null when the icon
// font or GDI is unavailable, and the caller then uses a stock icon.
HICON CreateTabletGlyphIcon(bool tabletOn) {
    const int size = GetSystemMetrics(SM_CXSMICON);
    if (size < 8 || size > 256) return nullptr;

    HDC dc = CreateCompatibleDC(nullptr);
    if (!dc) return nullptr;

    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = size;
    info.bmiHeader.biHeight = -size;  // top-down rows
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    HBITMAP color =
        CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    HBITMAP mask = CreateBitmap(size, size, 1, 1, nullptr);
    HFONT font = CreateFontW(-size, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                             DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                             CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                             DEFAULT_PITCH | FF_DONTCARE, kTrayGlyphFace);

    bool drawn = false;
    if (color && bits && mask && font) {
        // An all-zero mask marks every pixel as colour; alpha does the rest.
        HGDIOBJ oldBitmap = SelectObject(dc, mask);
        PatBlt(dc, 0, 0, size, size, BLACKNESS);
        SelectObject(dc, color);
        HGDIOBJ oldFont = SelectObject(dc, font);

        // GDI substitutes a missing face silently; a substituted font would
        // draw an unrelated or empty glyph.
        wchar_t face[LF_FACESIZE] = L"";
        GetTextFaceW(dc, ARRAYSIZE(face), face);
        if (_wcsicmp(face, kTrayGlyphFace) == 0) {
            std::memset(bits, 0, static_cast<size_t>(size) * size * 4);
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, RGB(255, 255, 255));
            RECT rect{0, 0, size, size};
            DrawTextW(dc, kTabletModeGlyph, 1, &rect,
                      DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOCLIP |
                          DT_NOPREFIX);
            GdiFlush();

            // Greyscale antialiasing leaves glyph coverage in the colour
            // channels and no alpha. Turn coverage into premultiplied alpha
            // in the taskbar's foreground tone.
            const int tone = TaskbarUsesLightTheme() ? 0 : 255;
            const int strength = tabletOn ? 255 : 140;  // off is dimmed
            auto* pixel = static_cast<BYTE*>(bits);
            bool anyAlpha = false;
            for (int i = 0; i < size * size; ++i, pixel += 4) {
                const int alpha = pixel[1] * strength / 255;
                const BYTE premultiplied =
                    static_cast<BYTE>(tone * alpha / 255);
                pixel[0] = pixel[1] = pixel[2] = premultiplied;
                pixel[3] = static_cast<BYTE>(alpha);
                anyAlpha = anyAlpha || alpha != 0;
            }
            // A bitmap with no alpha at all would be drawn as an opaque block.
            drawn = anyAlpha;
        }

        SelectObject(dc, oldFont);
        SelectObject(dc, oldBitmap);
    }

    HICON icon = nullptr;
    if (drawn) {
        ICONINFO iconInfo{};
        iconInfo.fIcon = TRUE;
        iconInfo.hbmMask = mask;
        iconInfo.hbmColor = color;
        icon = CreateIconIndirect(&iconInfo);
    }

    if (font) DeleteObject(font);
    if (mask) DeleteObject(mask);
    if (color) DeleteObject(color);
    DeleteDC(dc);
    return icon;
}

void DestroyTrayGlyphIcons() {
    if (g_trayGlyphOff) {
        DestroyIcon(g_trayGlyphOff);
        g_trayGlyphOff = nullptr;
    }
    if (g_trayGlyphOn) {
        DestroyIcon(g_trayGlyphOn);
        g_trayGlyphOn = nullptr;
    }
}

HICON GetCurrentTrayIcon() {
    const int override = g_modeOverride.load(std::memory_order_acquire);
    const int mode = override >= 0
                         ? override
                         : g_controllerMode.load(std::memory_order_acquire);
    HICON& glyph = mode == kTabletMode ? g_trayGlyphOn : g_trayGlyphOff;
    if (!glyph) glyph = CreateTabletGlyphIcon(mode == kTabletMode);
    return glyph ? glyph : LoadIconW(nullptr, IDI_APPLICATION);
}

void UpdateTrayIconTooltip() {
    HWND hwnd = g_trayWindow.load(std::memory_order_acquire);
    if (!hwnd || !g_trayIconAdded) return;

    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd = hwnd;
    nid.uID = kTrayIconId;
    nid.uFlags = NIF_ICON | NIF_TIP | NIF_SHOWTIP;
    nid.hIcon = GetCurrentTrayIcon();
    lstrcpynW(nid.szTip, GetCurrentTrayTooltip(), ARRAYSIZE(nid.szTip));
    Shell_NotifyIconW(NIM_MODIFY, &nid);
}

bool AddTrayIcon(HWND hwnd) {
    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd = hwnd;
    nid.uID = kTrayIconId;
    nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
    nid.uCallbackMessage = kTrayCallbackMessage;
    nid.hIcon = GetCurrentTrayIcon();
    lstrcpynW(nid.szTip, GetCurrentTrayTooltip(), ARRAYSIZE(nid.szTip));

    if (!nid.hIcon || !Shell_NotifyIconW(NIM_ADD, &nid)) {
        Wh_Log(L"[tablet-toggle] couldn't add native notification-area icon: %lu",
               GetLastError());
        return false;
    }

    g_trayIconAdded = true;
    // The callback's parameter layout depends on the accepted version, so
    // remember which one the shell took instead of guessing per message.
    g_trayNotifyVersion = 0;
    nid.uVersion = NOTIFYICON_VERSION_4;
    if (Shell_NotifyIconW(NIM_SETVERSION, &nid)) {
        g_trayNotifyVersion = 4;
    } else {
        nid.uVersion = NOTIFYICON_VERSION;
        if (Shell_NotifyIconW(NIM_SETVERSION, &nid)) g_trayNotifyVersion = 3;
    }
    Wh_Log(L"[tablet-toggle] native notification-area toggle is available (callback version %d, glyph icon %d)",
           g_trayNotifyVersion,
           (g_trayGlyphOff || g_trayGlyphOn) ? 1 : 0);
    return true;
}

void RemoveTrayIcon(HWND hwnd) {
    if (!g_trayIconAdded) return;

    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd = hwnd;
    nid.uID = kTrayIconId;
    Shell_NotifyIconW(NIM_DELETE, &nid);
    g_trayIconAdded = false;
}

void ShowTrayToggleMenu(HWND hwnd) {
    if (g_unloading.load(std::memory_order_acquire)) return;

    // The menu loop dispatches further callback messages to this window. One
    // click can produce more than one of them, so never nest a second menu.
    if (g_trayMenuOpen) return;
    struct MenuOpenScope {
        MenuOpenScope() { g_trayMenuOpen = true; }
        ~MenuOpenScope() { g_trayMenuOpen = false; }
    } menuOpenScope;

    HMENU menu = CreatePopupMenu();
    if (!menu) return;

    UINT flags = MF_STRING;
    const int override = g_modeOverride.load(std::memory_order_acquire);
    const int mode = override >= 0
                         ? override
                         : g_controllerMode.load(std::memory_order_acquire);
    if (mode == kTabletMode) flags |= MF_CHECKED;
    if (g_togglePending.load(std::memory_order_acquire)) flags |= MF_GRAYED;

    if (!AppendMenuW(menu, flags, kTabletModeMenuCommand, L"Tablet mode")) {
        DestroyMenu(menu);
        return;
    }

    POINT cursor{};
    GetCursorPos(&cursor);
    SetForegroundWindow(hwnd);
    const UINT command = TrackPopupMenu(
        menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, cursor.x, cursor.y, 0, hwnd,
        nullptr);
    PostMessageW(hwnd, WM_NULL, 0, 0);
    DestroyMenu(menu);

    if (command == kTabletModeMenuCommand) {
        QueueToggleRequest();
    }
}

LRESULT CALLBACK TabletModeTrayWindowProc(HWND hwnd, UINT message,
                                           WPARAM wParam, LPARAM lParam) {
    if (g_taskbarCreatedMessage && message == g_taskbarCreatedMessage) {
        g_trayIconAdded = false;
        if (!AddTrayIcon(hwnd)) SetTimer(hwnd, 1, 2000, nullptr);
        return 0;
    }

    if (message == kTrayModeChangedMessage) {
        UpdateTrayIconTooltip();
        return 0;
    }

    if (message == WM_TIMER && wParam == 1) {
        if (AddTrayIcon(hwnd)) KillTimer(hwnd, 1);
        return 0;
    }

    if (message == WM_SETTINGCHANGE && lParam &&
        lstrcmpiW(reinterpret_cast<PCWSTR>(lParam), L"ImmersiveColorSet") ==
            0) {
        // Light/dark taskbar switch: redraw the glyph in the new tone. The
        // shell keeps its own copy of an icon, so the old handles can go.
        DestroyTrayGlyphIcons();
        UpdateTrayIconTooltip();
        return 0;
    }

    if (message == kTrayCallbackMessage) {
        // Version 4 packs the event and icon id into lParam; earlier versions
        // pass the id in wParam and the event in lParam.
        const UINT event = g_trayNotifyVersion == 4
                               ? LOWORD(lParam)
                               : static_cast<UINT>(lParam);
        const UINT iconId = g_trayNotifyVersion == 4
                                ? HIWORD(lParam)
                                : static_cast<UINT>(wParam);
        if (iconId != kTrayIconId) return 0;

        // Versions 3 and 4 report an activation as NIN_SELECT/NIN_KEYSELECT
        // and a right click as WM_CONTEXTMENU, each after the raw button
        // messages. Reacting to both would open the menu twice. Only the
        // unversioned protocol has nothing but the raw button messages.
        const bool open =
            g_trayNotifyVersion != 0
                ? (event == WM_CONTEXTMENU || event == NIN_SELECT ||
                   event == NIN_KEYSELECT)
                : (event == WM_RBUTTONUP || event == WM_LBUTTONUP);
        if (open) ShowTrayToggleMenu(hwnd);
        return 0;
    }

    if (message == WM_CLOSE) {
        DestroyWindow(hwnd);
        return 0;
    }

    if (message == WM_DESTROY) {
        KillTimer(hwnd, 1);
        RemoveTrayIcon(hwnd);
        if (g_trayWindow.load(std::memory_order_acquire) == hwnd) {
            g_trayWindow.store(nullptr, std::memory_order_release);
        }
        PostQuitMessage(0);
        return 0;
    }

    return DefWindowProcW(hwnd, message, wParam, lParam);
}

DWORD WINAPI TrayUiThreadProc(void*) {
    if (g_unloading.load(std::memory_order_acquire)) return 0;
    if (!WaitForShellOwner()) return 0;

    HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.lpfnWndProc = TabletModeTrayWindowProc;
    windowClass.hInstance = instance;
    windowClass.lpszClassName = kTrayWindowClassName;

    if (!RegisterClassExW(&windowClass)) {
        // An instance that did not unload cleanly leaves a class whose window
        // procedure no longer exists. Replace it rather than reuse it; this
        // fails safely if a window of that class is somehow still alive.
        if (GetLastError() != ERROR_CLASS_ALREADY_EXISTS ||
            !UnregisterClassW(kTrayWindowClassName, instance) ||
            !RegisterClassExW(&windowClass)) {
            Wh_Log(L"[tablet-toggle] RegisterClassExW for tray window failed: %lu",
                   GetLastError());
            return 0;
        }
    }

    g_taskbarCreatedMessage = RegisterWindowMessageW(L"TaskbarCreated");
    HWND hwnd = CreateWindowExW(
        WS_EX_TOOLWINDOW, kTrayWindowClassName, L"Tablet mode toggle",
        WS_POPUP, -32000, -32000, 0, 0, nullptr, nullptr, instance, nullptr);
    if (!hwnd) {
        Wh_Log(L"[tablet-toggle] CreateWindowExW for tray window failed: %lu",
               GetLastError());
        UnregisterClassW(kTrayWindowClassName, instance);
        return 0;
    }

    g_trayWindow.store(hwnd, std::memory_order_release);
    if (g_unloading.load(std::memory_order_acquire)) {
        PostMessageW(hwnd, WM_CLOSE, 0, 0);
    }
    if (!AddTrayIcon(hwnd)) SetTimer(hwnd, 1, 2000, nullptr);

    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    RemoveTrayIcon(hwnd);
    if (IsWindow(hwnd)) DestroyWindow(hwnd);
    g_trayWindow.store(nullptr, std::memory_order_release);
    DestroyTrayGlyphIcons();
    UnregisterClassW(kTrayWindowClassName, instance);
    return 0;
}

void StopTrayUiThread() {
    if (!g_trayThread) return;

    HWND hwnd = g_trayWindow.load(std::memory_order_acquire);
    if (hwnd) {
        PostMessageW(hwnd, WM_CANCELMODE, 0, 0);
        PostMessageW(hwnd, WM_CLOSE, 0, 0);
    }
    const DWORD threadId = GetThreadId(g_trayThread);
    if (threadId) PostThreadMessageW(threadId, WM_QUIT, 0, 0);
    WaitForSingleObject(g_trayThread, INFINITE);
    CloseHandle(g_trayThread);
    g_trayThread = nullptr;
    g_trayWindow.store(nullptr, std::memory_order_release);
}

bool QueueToggleRequest() {
    if (!g_toggleEvent ||
        g_togglePending.exchange(true, std::memory_order_acq_rel)) {
        return false;
    }

    if (SetEvent(g_toggleEvent)) return true;

    g_togglePending.store(false, std::memory_order_release);
    NotifyTrayModeChanged();
    Wh_Log(L"[tablet-toggle] couldn't queue mode toggle: %lu", GetLastError());
    return false;
}

void NotifyTrayModeChanged() {
    HWND hwnd = g_trayWindow.load(std::memory_order_acquire);
    if (hwnd) PostMessageW(hwnd, kTrayModeChangedMessage, 0, 0);
}

IMAGE_NT_HEADERS* GetImageNtHeaders(HMODULE module) {
    if (!module) return nullptr;

    auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(module);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0) {
        return nullptr;
    }

    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(
        reinterpret_cast<BYTE*>(module) + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE ||
        nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
        nt->FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64) {
        return nullptr;
    }

    return nt;
}

bool ReadCodeViewIdentity(HMODULE module, GUID* guid, DWORD* age) {
    if (!guid || !age) return false;

    IMAGE_NT_HEADERS* nt = GetImageNtHeaders(module);
    if (!nt) return false;

    const IMAGE_DATA_DIRECTORY& directory =
        nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_DEBUG];
    if (!directory.VirtualAddress ||
        directory.Size < sizeof(IMAGE_DEBUG_DIRECTORY) ||
        directory.VirtualAddress + directory.Size >
            nt->OptionalHeader.SizeOfImage) {
        return false;
    }

    auto* records = reinterpret_cast<IMAGE_DEBUG_DIRECTORY*>(
        reinterpret_cast<BYTE*>(module) + directory.VirtualAddress);
    const size_t count = directory.Size / sizeof(IMAGE_DEBUG_DIRECTORY);
    for (size_t i = 0; i < count; ++i) {
        if (records[i].Type != IMAGE_DEBUG_TYPE_CODEVIEW ||
            records[i].SizeOfData < 24 ||
            records[i].AddressOfRawData + records[i].SizeOfData >
                nt->OptionalHeader.SizeOfImage) {
            continue;
        }

        auto* data = reinterpret_cast<const BYTE*>(module) +
                     records[i].AddressOfRawData;
        if (std::memcmp(data, "RSDS", 4) != 0) continue;

        std::memcpy(guid, data + 4, sizeof(*guid));
        std::memcpy(age, data + 20, sizeof(*age));
        return true;
    }

    return false;
}

bool ImageMatches(HMODULE module, DWORD timestamp, DWORD imageSize,
                  const GUID& pdbGuid, DWORD pdbAge) {
    IMAGE_NT_HEADERS* nt = GetImageNtHeaders(module);
    if (!nt || nt->FileHeader.TimeDateStamp != timestamp ||
        nt->OptionalHeader.SizeOfImage != imageSize) {
        return false;
    }

    GUID actualGuid{};
    DWORD actualAge = 0;
    return ReadCodeViewIdentity(module, &actualGuid, &actualAge) &&
           IsEqualGUID(actualGuid, pdbGuid) && actualAge == pdbAge;
}

const ControllerPrivateLayout* FindControllerPrivateLayout(HMODULE module) {
    IMAGE_NT_HEADERS* nt = GetImageNtHeaders(module);
    if (!nt) return nullptr;

    for (const ControllerPrivateLayout& layout : kControllerLayouts) {
        if (!ImageMatches(module, layout.timestamp, layout.imageSize,
                          layout.pdbGuid, layout.pdbAge)) {
            continue;
        }

        const uintptr_t image = reinterpret_cast<uintptr_t>(module);
        if (image + layout.getModeRva >= image + layout.imageSize ||
            image + layout.setModeRva >= image + layout.imageSize) {
            continue;
        }

        return &layout;
    }

    return nullptr;
}

bool PrepareAndVerifyTwinui() {
    g_twinui = GetModuleHandleW(L"twinui.dll");
    if (!g_twinui) {
        g_twinui = LoadLibraryExW(L"twinui.dll", nullptr,
                                  LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!g_twinui) {
            Wh_Log(L"[tablet-toggle] couldn't load twinui.dll: %lu",
                   GetLastError());
            return false;
        }
        g_loadedTwinui = true;
    }

    g_controllerLayout = FindControllerPrivateLayout(g_twinui);
    if (g_controllerLayout) {
        Wh_Log(L"[tablet-toggle] exact controller layout recognized: %s, availability +0x%llX",
               g_controllerLayout->description,
               static_cast<unsigned long long>(
                   g_controllerLayout->availabilityOffset));
    } else {
        Wh_Log(L"[tablet-toggle] twinui.dll private layout is unknown; normal COM mode changes remain available, private availability bypass is disabled");
    }
    return true;
}

bool CurrentProcessOwnsTaskbar() {
    HWND tray = FindWindowW(L"Shell_TrayWnd", nullptr);
    if (!tray) return false;

    DWORD trayPid = 0;
    GetWindowThreadProcessId(tray, &trayPid);
    return trayPid == GetCurrentProcessId();
}

bool IsAddressInsideImage(const void* address, HMODULE image) {
    if (!address || !image) return false;

    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(
        reinterpret_cast<BYTE*>(image) +
        reinterpret_cast<IMAGE_DOS_HEADER*>(image)->e_lfanew);
    const uintptr_t begin = reinterpret_cast<uintptr_t>(image);
    const uintptr_t value = reinterpret_cast<uintptr_t>(address);
    const uintptr_t end = begin + nt->OptionalHeader.SizeOfImage;
    return value >= begin && value < end;
}

bool IsExecutableImageAddress(const void* address, HMODULE image) {
    IMAGE_NT_HEADERS* nt = GetImageNtHeaders(image);
    if (!nt || !IsAddressInsideImage(address, image)) return false;

    const uintptr_t base = reinterpret_cast<uintptr_t>(image);
    const uintptr_t rva = reinterpret_cast<uintptr_t>(address) - base;
    const IMAGE_SECTION_HEADER* section = IMAGE_FIRST_SECTION(nt);
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i) {
        const uintptr_t begin = section[i].VirtualAddress;
        const uintptr_t virtualSize = section[i].Misc.VirtualSize;
        const uintptr_t rawSize = section[i].SizeOfRawData;
        const uintptr_t size = virtualSize > rawSize ? virtualSize : rawSize;
        if (rva >= begin && rva - begin < size) {
            return (section[i].Characteristics & IMAGE_SCN_MEM_EXECUTE) != 0;
        }
    }

    return false;
}

bool IsKnownEpGeTouchWidthImage(HMODULE module) {
    return ImageMatches(module, kExpectedEpTaskbarTimestamp,
                        kExpectedEpTaskbarSizeOfImage,
                        kEpTaskbarGePdbGuid, kEpTaskbarGePdbAge);
}

bool CanReadAndWriteAvailability(ITabletModeController* controller) {
    if (!controller || !g_twinui || !g_controllerLayout) return false;

    // Refuse the private field write unless COM returned an in-process
    // controller object and its vtable methods belong to the PE/PDB-identified
    // twinui image. Some releases add adjustor thunks, so accept executable
    // in-module slot targets while still verifying the PDB's exact GetMode and
    // SetMode RVAs are present in this image.
    void*** object = reinterpret_cast<void***>(controller);
    if (!object || !*object ||
        !IsAddressInsideImage(*object, g_twinui) ||
        !IsExecutableImageAddress((*object)[3], g_twinui) ||
        !IsExecutableImageAddress((*object)[4], g_twinui) ||
        !IsExecutableImageAddress(
            reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(g_twinui) +
                                    g_controllerLayout->getModeRva),
            g_twinui) ||
        !IsExecutableImageAddress(
            reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(g_twinui) +
                                    g_controllerLayout->setModeRva),
            g_twinui)) {
        return false;
    }

    BYTE* target = reinterpret_cast<BYTE*>(controller) +
                   g_controllerLayout->availabilityOffset;
    MEMORY_BASIC_INFORMATION mbi{};
    if (VirtualQuery(target, &mbi, sizeof(mbi)) != sizeof(mbi) ||
        mbi.State != MEM_COMMIT || (mbi.Protect & PAGE_GUARD) != 0) {
        return false;
    }

    const DWORD protection = mbi.Protect & 0xFF;
    return protection == PAGE_READWRITE || protection == PAGE_WRITECOPY ||
           protection == PAGE_EXECUTE_READWRITE ||
           protection == PAGE_EXECUTE_WRITECOPY;
}

BYTE ReadAvailability(ITabletModeController* controller) {
    auto* value = reinterpret_cast<volatile BYTE*>(
        reinterpret_cast<BYTE*>(controller) +
        g_controllerLayout->availabilityOffset);
    return *value;
}

void WriteAvailability(ITabletModeController* controller, BYTE value) {
    auto* target = reinterpret_cast<volatile BYTE*>(
        reinterpret_cast<BYTE*>(controller) +
        g_controllerLayout->availabilityOffset);
    *target = value;
    MemoryBarrier();
}

HRESULT GetTabletModeController(ITabletModeController** controller) {
    if (!controller) return E_POINTER;
    *controller = nullptr;

    IServiceProvider* serviceProvider = nullptr;
    HRESULT hr = CoCreateInstance(
        kClsidImmersiveShell, nullptr, CLSCTX_LOCAL_SERVER,
        kIidServiceProvider, reinterpret_cast<void**>(&serviceProvider));
    if (FAILED(hr)) return hr;

    hr = serviceProvider->QueryService(
        kIidTabletModeController, kIidTabletModeController,
        reinterpret_cast<void**>(controller));
    serviceProvider->Release();
    return hr;
}

bool WaitForShellOwner() {
    const ULONGLONG deadline = GetTickCount64() + 60000;
    while (!g_unloading.load(std::memory_order_acquire) &&
           GetTickCount64() < deadline) {
        HWND tray = FindWindowW(L"Shell_TrayWnd", nullptr);
        if (tray) {
            DWORD trayPid = 0;
            GetWindowThreadProcessId(tray, &trayPid);
            if (trayPid != GetCurrentProcessId()) {
                Wh_Log(L"[tablet-toggle] this explorer.exe does not own Shell_TrayWnd; stopping worker");
                return false;
            }
            return true;
        }

        if (WaitForSingleObject(g_stopEvent, 100) != WAIT_TIMEOUT) {
            return false;
        }
    }

    return false;
}

bool PollControllerMode(ITabletModeController* controller, bool captureOriginal) {
    if (!controller) return false;

    int mode = -1;
    HRESULT hr = controller->GetMode(&mode);
    if (FAILED(hr) || (mode != kTabletMode && mode != kDesktopMode)) {
        Wh_Log(L"[tablet-toggle] GetMode failed: hr=0x%08X mode=%d",
               static_cast<unsigned>(hr), mode);
        return false;
    }

    if (captureOriginal && g_originalMode < 0) {
        g_originalMode = mode;
        if (CanReadAndWriteAvailability(controller)) {
            g_originalAvailability = ReadAvailability(controller);
        }
        Wh_Log(L"[tablet-toggle] initial controller mode=%d availability=%d",
               mode, g_originalAvailability);
    }

    const int previous = g_controllerMode.exchange(
        mode, std::memory_order_acq_rel);
    g_modeOverride.store(mode, std::memory_order_release);
    NotifyTrayModeChanged();

    if (previous >= 0 && previous != mode) {
        Wh_Log(L"[tablet-toggle] controller mode changed outside the menu: %d -> %d",
               previous, mode);
        RefreshTaskbarLayoutAfterModeTransition();
    }

    return true;
}

enum class TrayDockEdge { Unknown, Left, Top, Right, Bottom };

TrayDockEdge DetectTrayDockEdge(HWND tray, const RECT& trayRect) {
    HMONITOR monitor = MonitorFromWindow(tray, MONITOR_DEFAULTTONEAREST);
    if (!monitor) return TrayDockEdge::Unknown;

    MONITORINFO info{};
    info.cbSize = sizeof(info);
    if (!GetMonitorInfoW(monitor, &info)) return TrayDockEdge::Unknown;

    const RECT& bounds = info.rcMonitor;
    const int width = trayRect.right - trayRect.left;
    const int height = trayRect.bottom - trayRect.top;
    const auto absLong = [](LONG value) -> LONG {
        return value < 0 ? -value : value;
    };
    if (height > width) {
        const LONG left = absLong(trayRect.left - bounds.left);
        const LONG right = absLong(bounds.right - trayRect.right);
        return right <= left ? TrayDockEdge::Right : TrayDockEdge::Left;
    }

    const LONG top = absLong(trayRect.top - bounds.top);
    const LONG bottom = absLong(bounds.bottom - trayRect.bottom);
    return bottom <= top ? TrayDockEdge::Bottom : TrayDockEdge::Top;
}

void RefreshTaskbarLayoutAfterModeTransition() {
    if (!g_refreshTaskbar.load(std::memory_order_relaxed)) return;

    HWND tray = FindWindowW(L"Shell_TrayWnd", nullptr);
    if (!tray) return;

    DWORD trayPid = 0;
    GetWindowThreadProcessId(tray, &trayPid);
    if (trayPid != GetCurrentProcessId()) return;

    RECT rect{};
    if (!GetWindowRect(tray, &rect)) return;

    const int width = rect.right - rect.left;
    const int height = rect.bottom - rect.top;
    int pulseX = rect.left;
    int pulseY = rect.top;
    int pulseWidth = width;
    int pulseHeight = height;

    switch (DetectTrayDockEdge(tray, rect)) {
        case TrayDockEdge::Right:
            --pulseX;
            ++pulseWidth;
            break;
        case TrayDockEdge::Left:
            ++pulseWidth;
            break;
        case TrayDockEdge::Bottom:
            --pulseY;
            ++pulseHeight;
            break;
        case TrayDockEdge::Top:
            ++pulseHeight;
            break;
        case TrayDockEdge::Unknown:
        default:
            if (height > width) {
                ++pulseWidth;
            } else {
                ++pulseHeight;
            }
            break;
    }

    SendNotifyMessageW(HWND_BROADCAST, WM_SETTINGCHANGE, 0,
                       reinterpret_cast<LPARAM>(L"TraySettings"));

    const BOOL pulseOk = SetWindowPos(
        tray, nullptr, pulseX, pulseY, pulseWidth, pulseHeight,
        SWP_NOZORDER | SWP_NOACTIVATE);
    if (pulseOk) Sleep(30);

    SetWindowPos(tray, nullptr, rect.left, rect.top, width, height,
                 SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);

    DWORD_PTR ignored = 0;
    SendMessageTimeoutW(tray, WM_DWMCOMPOSITIONCHANGED, 0, 0,
                        SMTO_ABORTIFHUNG | SMTO_BLOCK, 1000, &ignored);
    RedrawWindow(tray, nullptr, nullptr,
                 RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN);

    Wh_Log(L"[tablet-toggle] refreshed Shell_TrayWnd after mode transition pulse=%d",
           pulseOk ? 1 : 0);
}

bool ProcessToggleRequest(ITabletModeController* controller) {
    if (!controller) return false;

    int before = -1;
    HRESULT getHr = controller->GetMode(&before);
    if (FAILED(getHr) || (before != kTabletMode && before != kDesktopMode)) {
        Wh_Log(L"[tablet-toggle] couldn't read mode before toggle: hr=0x%08X mode=%d",
               static_cast<unsigned>(getHr), before);
        return false;
    }

    if (g_originalMode < 0) {
        g_originalMode = before;
        if (CanReadAndWriteAvailability(controller)) {
            g_originalAvailability = ReadAvailability(controller);
        }
    }

    const int target = before == kTabletMode ? kDesktopMode : kTabletMode;
    const int previousOverride = g_modeOverride.exchange(
        target, std::memory_order_acq_rel);

    bool patchedAvailability = false;
    BYTE availabilityBefore = 0;
    if (target == kTabletMode && g_bypassAvailability.load() &&
        CanReadAndWriteAvailability(controller)) {
        availabilityBefore = ReadAvailability(controller);
        if (availabilityBefore == 0) {
            WriteAvailability(controller, 1);
            patchedAvailability = true;
            Wh_Log(L"[tablet-toggle] enabled controller availability at interface +0x%llX",
                   static_cast<unsigned long long>(
                       g_controllerLayout->availabilityOffset));
        }
    }

    Wh_Log(L"[tablet-toggle] calling SetMode(%d, trigger=%d)", target,
           kManualModeTrigger);
    HRESULT setHr = controller->SetMode(target, kManualModeTrigger);
    int after = -1;
    HRESULT afterHr = controller->GetMode(&after);
    const bool succeeded = SUCCEEDED(setHr) && SUCCEEDED(afterHr) &&
                           after == target;

    if (succeeded) {
        g_controllerMode.store(target, std::memory_order_release);
        g_modeOverride.store(target, std::memory_order_release);
        g_modeChangedByMod = g_originalMode >= 0 && target != g_originalMode;
        if (patchedAvailability) {
            g_availabilityChangedByMod = true;
        }
        NotifyTrayModeChanged();
        Wh_Log(L"[tablet-toggle] controller mode is now %d", target);
        RefreshTaskbarLayoutAfterModeTransition();
        return true;
    }

    if (patchedAvailability) {
        WriteAvailability(controller, availabilityBefore);
    }
    g_modeOverride.store(previousOverride, std::memory_order_release);
    g_controllerMode.store(before, std::memory_order_release);
    Wh_Log(L"[tablet-toggle] SetMode failed: setHr=0x%08X getHr=0x%08X modeAfter=%d; compatibility query rolled back",
           static_cast<unsigned>(setHr), static_cast<unsigned>(afterHr), after);
    return false;
}

void RestoreControllerState(ITabletModeController* controller) {
    if (!g_restoreOriginalModeOnUnload.load() || !controller ||
        g_originalMode < 0) {
        return;
    }

    int current = -1;
    HRESULT getHr = controller->GetMode(&current);
    if (FAILED(getHr)) {
        Wh_Log(L"[tablet-toggle] couldn't query mode for unload restore: 0x%08X",
               static_cast<unsigned>(getHr));
        return;
    }

    bool temporaryAvailability = false;
    BYTE availabilityBefore = 0;
    if (current != g_originalMode && g_originalMode == kTabletMode &&
        g_bypassAvailability.load() &&
        CanReadAndWriteAvailability(controller)) {
        availabilityBefore = ReadAvailability(controller);
        if (availabilityBefore == 0) {
            WriteAvailability(controller, 1);
            temporaryAvailability = true;
        }
    }

    bool modeRestored = current == g_originalMode;
    if (!modeRestored && g_modeChangedByMod) {
        g_modeOverride.store(g_originalMode, std::memory_order_release);
        HRESULT setHr = controller->SetMode(g_originalMode,
                                            kManualModeTrigger);
        int after = -1;
        HRESULT afterHr = controller->GetMode(&after);
        modeRestored = SUCCEEDED(setHr) && SUCCEEDED(afterHr) &&
                       after == g_originalMode;
        Wh_Log(L"[tablet-toggle] unload restore mode=%d setHr=0x%08X getHr=0x%08X after=%d",
               g_originalMode, static_cast<unsigned>(setHr),
               static_cast<unsigned>(afterHr), after);
    }

    if (modeRestored && g_availabilityChangedByMod &&
        g_originalAvailability >= 0 &&
        CanReadAndWriteAvailability(controller)) {
        WriteAvailability(controller,
                          static_cast<BYTE>(g_originalAvailability));
        Wh_Log(L"[tablet-toggle] restored controller availability to %d",
               g_originalAvailability);
    } else if (temporaryAvailability) {
        WriteAvailability(controller, availabilityBefore);
    }

    if (modeRestored && current != g_originalMode) {
        RefreshTaskbarLayoutAfterModeTransition();
    }

    g_modeOverride.store(-1, std::memory_order_release);
    NotifyTrayModeChanged();
}

DWORD WINAPI ControllerThreadProc(void*) {
    while (!g_afterInit.load(std::memory_order_acquire)) {
        if (WaitForSingleObject(g_stopEvent, 50) != WAIT_TIMEOUT) return 0;
    }

    if (!WaitForShellOwner()) return 0;

    // Only the Explorer process that owns the taskbar hosts the controller.
    // Resolving twinui here keeps secondary Explorer processes from loading
    // it. A failure only disables the private layout; COM calls still work.
    PrepareAndVerifyTwinui();

    HRESULT coHr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const bool shouldUninitialize = SUCCEEDED(coHr);
    if (FAILED(coHr)) {
        Wh_Log(L"[tablet-toggle] CoInitializeEx failed: 0x%08X",
               static_cast<unsigned>(coHr));
        return 0;
    }

    ITabletModeController* controller = nullptr;
    ULONGLONG nextQuery = 0;

    while (!g_unloading.load(std::memory_order_acquire)) {
        HANDLE events[] = {g_stopEvent, g_toggleEvent};
        DWORD wait = WaitForMultipleObjects(2, events, FALSE, 1000);
        if (wait == WAIT_OBJECT_0) break;

        if (!controller) {
            HRESULT hr = GetTabletModeController(&controller);
            if (FAILED(hr) || !controller) {
                if (wait == WAIT_OBJECT_0 + 1) {
                    Wh_Log(L"[tablet-toggle] QueryService failed: 0x%08X",
                           static_cast<unsigned>(hr));
                    g_togglePending.store(false, std::memory_order_release);
                    NotifyTrayModeChanged();
                }
                continue;
            }
            nextQuery = 0;
        }

        if (wait == WAIT_OBJECT_0 + 1) {
            ProcessToggleRequest(controller);
            g_togglePending.store(false, std::memory_order_release);
            NotifyTrayModeChanged();
            nextQuery = GetTickCount64() + 1000;
            continue;
        }

        if (wait == WAIT_TIMEOUT && GetTickCount64() >= nextQuery) {
            if (!PollControllerMode(controller, true)) {
                controller->Release();
                controller = nullptr;
            }
            nextQuery = GetTickCount64() + 1000;
        }
    }

    RestoreControllerState(controller);
    if (controller) controller->Release();
    if (shouldUninitialize) CoUninitialize();
    return 0;
}

FARPROC ResolveTaskbarExport(HMODULE module, PCSTR exportName,
                             PCWSTR label) {
    FARPROC target = GetProcAddress(module, exportName);
    if (!target || !IsExecutableImageAddress(
                       reinterpret_cast<void*>(target), module)) {
        Wh_Log(L"[tablet-toggle] required taskbar export missing or outside executable image: %s",
               label);
        return nullptr;
    }
    return target;
}

bool QueueExportHook(FARPROC target, void* hook, void** original,
                     PCWSTR label) {
    if (!target || !Wh_SetFunctionHook(reinterpret_cast<void*>(target), hook,
                                       original)) {
        Wh_Log(L"[tablet-toggle] couldn't queue taskbar hook: %s", label);
        return false;
    }
    return true;
}

bool InstallExplorerPatcherHooks(HMODULE ep) {
    if (g_epHooksInstalled.load(std::memory_order_acquire)) return true;

    if (!GetImageNtHeaders(ep)) {
        Wh_Log(L"[tablet-toggle] ExplorerPatcher taskbar module is not a valid x64 PE");
        return false;
    }

    Wh_Log(L"[tablet-toggle] validating exported taskbar ABI in module %p",
           ep);

    FARPROC trayQueryTarget = ResolveTaskbarExport(
        ep, "?IsTabletModeEnabled@TrayUI@@UEBA_NXZ",
        L"TrayUI::IsTabletModeEnabled");
    FARPROC taskBandQueryTarget = ResolveTaskbarExport(
        ep, "?IsTabletModeEnabled@CTaskBand@@UEAA_NXZ",
        L"CTaskBand::IsTabletModeEnabled");
    FARPROC buildMenuTarget = ResolveTaskbarExport(
        ep,
        "?BuildContextMenu@TrayUI@@UEAAPEAUHMENU__@@W4TrayContextMenuItemFlags@TrayCommon@@@Z",
        L"TrayUI::BuildContextMenu");
    FARPROC invokeMenuTarget = ResolveTaskbarExport(
        ep, "?ContextMenuInvoke@TrayUI@@UEAAXHPEBUtagRECT@@@Z",
        L"TrayUI::ContextMenuInvoke");

    if (!trayQueryTarget || !taskBandQueryTarget || !buildMenuTarget ||
        !invokeMenuTarget) {
        Wh_Log(L"[tablet-toggle] refusing partial taskbar ABI; no hooks queued");
        return false;
    }

    FARPROC touchWidthTarget = nullptr;
    if (g_forceTouchFriendlyButtons.load()) {
        if (IsKnownEpGeTouchWidthImage(ep)) {
            touchWidthTarget = ResolveTaskbarExport(
                ep,
                "?_ComputeSingleButtonWidth@CTaskListWnd@@IEAAHW4eTBGROUPTYPE@@PEAUITaskBtnGroup@@PEAH@Z",
                L"CTaskListWnd::_ComputeSingleButtonWidth");
        } else {
            Wh_Log(L"[tablet-toggle] skipping private CTaskListWnd touch-width flag on this taskbar image");
        }
    }

    bool trayQuery = QueueExportHook(
        trayQueryTarget,
        reinterpret_cast<void*>(&EP_TrayUI_IsTabletModeEnabled_Hook),
        reinterpret_cast<void**>(&TrayUI_IsTabletModeEnabled_Original),
        L"TrayUI::IsTabletModeEnabled");
    bool taskBandQuery = QueueExportHook(
        taskBandQueryTarget,
        reinterpret_cast<void*>(&EP_CTaskBand_IsTabletModeEnabled_Hook),
        reinterpret_cast<void**>(&CTaskBand_IsTabletModeEnabled_Original),
        L"CTaskBand::IsTabletModeEnabled");
    bool buildMenu = QueueExportHook(
        buildMenuTarget,
        reinterpret_cast<void*>(&EP_TrayUI_BuildContextMenu_Hook),
        reinterpret_cast<void**>(&TrayUI_BuildContextMenu_Original),
        L"TrayUI::BuildContextMenu");
    bool invokeMenu = QueueExportHook(
        invokeMenuTarget,
        reinterpret_cast<void*>(&EP_TrayUI_ContextMenuInvoke_Hook),
        reinterpret_cast<void**>(&TrayUI_ContextMenuInvoke_Original),
        L"TrayUI::ContextMenuInvoke");

    bool touchWidth = false;
    if (touchWidthTarget) {
        touchWidth = QueueExportHook(
            touchWidthTarget,
            reinterpret_cast<void*>(&EP_ComputeSingleButtonWidth_Hook),
            reinterpret_cast<void**>(&ComputeSingleButtonWidth_Original),
            L"CTaskListWnd::_ComputeSingleButtonWidth");
    }

    if (!(trayQuery && taskBandQuery && buildMenu && invokeMenu) ||
        (touchWidthTarget && !touchWidth)) {
        FARPROC targets[] = {trayQueryTarget, taskBandQueryTarget,
                             buildMenuTarget, invokeMenuTarget,
                             touchWidthTarget};
        for (FARPROC target : targets) {
            if (target) Wh_RemoveFunctionHook(reinterpret_cast<void*>(target));
        }
        Wh_ApplyHookOperations();
        Wh_Log(L"[tablet-toggle] taskbar hook registration failed; rolled back pending operations");
        return false;
    }

    if (!Wh_ApplyHookOperations()) {
        FARPROC targets[] = {trayQueryTarget, taskBandQueryTarget,
                             buildMenuTarget, invokeMenuTarget,
                             touchWidthTarget};
        for (FARPROC target : targets) {
            if (target) Wh_RemoveFunctionHook(reinterpret_cast<void*>(target));
        }
        Wh_ApplyHookOperations();
        Wh_Log(L"[tablet-toggle] Wh_ApplyHookOperations failed");
        return false;
    }

    Wh_Log(L"[tablet-toggle] ExplorerPatcher hooks installed: trayQuery=%d taskBandQuery=%d buildMenu=%d invokeMenu=%d touchWidth=%d",
           trayQuery ? 1 : 0, taskBandQuery ? 1 : 0,
           buildMenu ? 1 : 0, invokeMenu ? 1 : 0,
           touchWidth ? 1 : 0);

    if (g_controllerMode.load(std::memory_order_acquire) == kTabletMode) {
        RefreshTaskbarLayoutAfterModeTransition();
    }

    g_epHooksInstalled.store(true, std::memory_order_release);
    return true;
}

HMODULE FindExplorerPatcherTaskbarModule() {
    HANDLE snapshot = CreateToolhelp32Snapshot(
        TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, GetCurrentProcessId());
    if (snapshot == INVALID_HANDLE_VALUE) return nullptr;

    HMODULE found = nullptr;
    MODULEENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    if (Module32FirstW(snapshot, &entry)) {
        do {
            const size_t nameLength = wcslen(entry.szModule);
            const bool hasTaskbarPrefix =
                _wcsnicmp(entry.szModule, L"ep_taskbar.", 11) == 0;
            const bool hasDllSuffix =
                nameLength >= 4 &&
                _wcsicmp(entry.szModule + nameLength - 4, L".dll") == 0;
            if (hasTaskbarPrefix && hasDllSuffix) {
                found = entry.hModule;
                break;
            }
        } while (Module32NextW(snapshot, &entry));
    }

    CloseHandle(snapshot);
    return found;
}

DWORD WINAPI ExplorerPatcherThreadProc(void*) {
    while (!g_afterInit.load(std::memory_order_acquire)) {
        if (WaitForSingleObject(g_stopEvent, 50) != WAIT_TIMEOUT) return 0;
    }

    const ULONGLONG deadline = GetTickCount64() + g_epWaitMs.load();
    while (!g_unloading.load(std::memory_order_acquire) &&
           GetTickCount64() < deadline) {
        if (WaitForSingleObject(g_stopEvent, 0) != WAIT_TIMEOUT) return 0;

        if (!CurrentProcessOwnsTaskbar()) {
            HWND tray = FindWindowW(L"Shell_TrayWnd", nullptr);
            if (tray) return 0;
        } else if (HMODULE ep = FindExplorerPatcherTaskbarModule()) {
            InstallExplorerPatcherHooks(ep);
            return 0;
        }

        if (WaitForSingleObject(g_stopEvent, 100) != WAIT_TIMEOUT) return 0;
    }

    Wh_Log(L"[tablet-toggle] ep_taskbar.*.dll not found before timeout");
    return 0;
}

bool ReadModeOverrideOrOriginal(void* pThis, TrayTabletQuery_t original) {
    const int override = g_modeOverride.load(std::memory_order_acquire);
    if (override >= 0) return override == kTabletMode;
    return original ? original(pThis) : false;
}

bool __cdecl EP_TrayUI_IsTabletModeEnabled_Hook(void* pThis) {
    return ReadModeOverrideOrOriginal(pThis,
                                      TrayUI_IsTabletModeEnabled_Original);
}

bool __cdecl EP_CTaskBand_IsTabletModeEnabled_Hook(void* pThis) {
    return ReadModeOverrideOrOriginal(
        pThis, CTaskBand_IsTabletModeEnabled_Original);
}

HMENU __cdecl EP_TrayUI_BuildContextMenu_Hook(void* pThis, int flags) {
    HMENU menu = TrayUI_BuildContextMenu_Original
                     ? TrayUI_BuildContextMenu_Original(pThis, flags)
                     : nullptr;
    g_taskbarMenuItemAppended.store(false, std::memory_order_release);
    if (!menu) return menu;

    if (GetMenuState(menu, static_cast<UINT>(kTabletModeMenuCommand),
                     MF_BYCOMMAND) != static_cast<UINT>(-1)) {
        Wh_Log(L"[tablet-toggle] the taskbar menu already uses command 0x%X; leaving it to ExplorerPatcher",
               static_cast<unsigned>(kTabletModeMenuCommand));
        return menu;
    }

    UINT itemFlags = MF_STRING;
    const int mode = g_controllerMode.load(std::memory_order_acquire);
    const int override = g_modeOverride.load(std::memory_order_acquire);
    bool tablet = override >= 0 ? override == kTabletMode
                                : mode == kTabletMode;
    if (override < 0 && mode < 0 && TrayUI_IsTabletModeEnabled_Original) {
        tablet = TrayUI_IsTabletModeEnabled_Original(pThis);
    }
    if (tablet) itemFlags |= MF_CHECKED;
    if (g_togglePending.load(std::memory_order_acquire)) {
        itemFlags |= MF_GRAYED;
    }

    if (AppendMenuW(menu, MF_SEPARATOR, 0, nullptr) &&
        AppendMenuW(menu, itemFlags, kTabletModeMenuCommand,
                    L"Tablet mode")) {
        g_taskbarMenuItemAppended.store(true, std::memory_order_release);
        Wh_Log(L"[tablet-toggle] appended taskbar context-menu item (mode=%d pending=%d)",
               mode, g_togglePending.load() ? 1 : 0);
    }

    return menu;
}

void __cdecl EP_TrayUI_ContextMenuInvoke_Hook(void* pThis, int command,
                                              const RECT* rect) {
    if (static_cast<UINT_PTR>(command) == kTabletModeMenuCommand &&
        g_taskbarMenuItemAppended.exchange(false, std::memory_order_acq_rel)) {
        Wh_Log(L"[tablet-toggle] taskbar context-menu item chosen");
        QueueToggleRequest();
        return;
    }

    if (TrayUI_ContextMenuInvoke_Original) {
        TrayUI_ContextMenuInvoke_Original(pThis, command, rect);
    }
}

int __cdecl EP_ComputeSingleButtonWidth_Hook(void* pThis, int groupType,
                                             void* taskBtnGroup,
                                             int* constrainedWidth) {
    const bool force =
        g_modeOverride.load(std::memory_order_acquire) == kTabletMode &&
        g_forceTouchFriendlyButtons.load(std::memory_order_relaxed);

    BYTE* touchFlag = nullptr;
    BYTE oldFlag = 0;
    if (force && pThis) {
        touchFlag = reinterpret_cast<BYTE*>(pThis) +
                    kEpTaskListTouchFlagOffset;
        oldFlag = *touchFlag;
        if (!oldFlag) {
            *touchFlag = 1;
            MemoryBarrier();
        }
    }

    const int width = ComputeSingleButtonWidth_Original
                          ? ComputeSingleButtonWidth_Original(
                                pThis, groupType, taskBtnGroup,
                                constrainedWidth)
                          : 0;

    if (touchFlag && !oldFlag) {
        MemoryBarrier();
        *touchFlag = oldFlag;
    }
    return width;
}

void CleanupAfterInitFailure() {
    g_unloading.store(true, std::memory_order_release);
    if (g_stopEvent) SetEvent(g_stopEvent);
    if (g_toggleEvent) SetEvent(g_toggleEvent);

    StopTrayUiThread();

    if (g_controllerThread) {
        WaitForSingleObject(g_controllerThread, INFINITE);
        CloseHandle(g_controllerThread);
        g_controllerThread = nullptr;
    }
    if (g_epThread) {
        WaitForSingleObject(g_epThread, INFINITE);
        CloseHandle(g_epThread);
        g_epThread = nullptr;
    }
    if (g_toggleEvent) {
        CloseHandle(g_toggleEvent);
        g_toggleEvent = nullptr;
    }
    if (g_stopEvent) {
        CloseHandle(g_stopEvent);
        g_stopEvent = nullptr;
    }
    if (g_loadedTwinui && g_twinui) {
        FreeLibrary(g_twinui);
    }
    g_twinui = nullptr;
    g_loadedTwinui = false;
}

}  // namespace

BOOL Wh_ModInit() {
    LoadSettings();

    g_stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    g_toggleEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!g_stopEvent || !g_toggleEvent) {
        Wh_Log(L"[tablet-toggle] CreateEvent failed: %lu", GetLastError());
        CleanupAfterInitFailure();
        return FALSE;
    }

    g_controllerThread =
        CreateThread(nullptr, 0, ControllerThreadProc, nullptr, 0, nullptr);
    if (g_enableExplorerPatcherIntegration.load()) {
        g_epThread =
            CreateThread(nullptr, 0, ExplorerPatcherThreadProc, nullptr, 0,
                         nullptr);
    }
    if (g_showNativeTrayToggle.load()) {
        g_trayThread =
            CreateThread(nullptr, 0, TrayUiThreadProc, nullptr, 0, nullptr);
    }
    if (!g_controllerThread ||
        (g_enableExplorerPatcherIntegration.load() && !g_epThread) ||
        (g_showNativeTrayToggle.load() && !g_trayThread)) {
        Wh_Log(L"[tablet-toggle] worker thread creation failed: %lu",
               GetLastError());
        CleanupAfterInitFailure();
        return FALSE;
    }

    if (!g_showNativeTrayToggle.load() &&
        !g_enableExplorerPatcherIntegration.load()) {
        Wh_Log(L"[tablet-toggle] loaded without a user control; enable the tray toggle or ExplorerPatcher integration");
    } else {
        Wh_Log(L"[tablet-toggle] loaded; native tray toggle=%d ExplorerPatcher integration=%d",
               g_showNativeTrayToggle.load() ? 1 : 0,
               g_enableExplorerPatcherIntegration.load() ? 1 : 0);
    }
    return TRUE;
}

void Wh_ModAfterInit() {
    g_afterInit.store(true, std::memory_order_release);
}

BOOL Wh_ModSettingsChanged(BOOL* bReload) {
    LoadSettings();
    *bReload = TRUE;
    return TRUE;
}

void Wh_ModBeforeUninit() {
    g_unloading.store(true, std::memory_order_release);
    if (g_stopEvent) SetEvent(g_stopEvent);
    if (g_toggleEvent) SetEvent(g_toggleEvent);
    StopTrayUiThread();

    // These workers execute mod code and hold the controller COM object. Wait
    // for the controller worker to restore the original state before unload.
    if (g_controllerThread) {
        WaitForSingleObject(g_controllerThread, INFINITE);
        CloseHandle(g_controllerThread);
        g_controllerThread = nullptr;
    }
    if (g_epThread) {
        WaitForSingleObject(g_epThread, INFINITE);
        CloseHandle(g_epThread);
        g_epThread = nullptr;
    }
}

void Wh_ModUninit() {
    if (g_toggleEvent) {
        CloseHandle(g_toggleEvent);
        g_toggleEvent = nullptr;
    }
    if (g_stopEvent) {
        CloseHandle(g_stopEvent);
        g_stopEvent = nullptr;
    }
    if (g_loadedTwinui && g_twinui) {
        FreeLibrary(g_twinui);
    }
    g_twinui = nullptr;
    g_loadedTwinui = false;
    Wh_Log(L"[tablet-toggle] unloaded");
}
