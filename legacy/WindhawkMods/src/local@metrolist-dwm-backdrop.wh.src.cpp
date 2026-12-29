// ==WindhawkMod==
// @id              metrolist-dwm-backdrop
// @name            Metrolist DWM Backdrop
// @description     Adds Acrylic, Mica, Tabbed, or BlurBehind backdrops to Metrolist Desktop with background-only translucency
// @version         2.3.1
// @author          Antonomasia
// @github          https://github.com/Antonomasia3rd
// @include         Metrolist.exe
// @architecture    x86-64
// @compilerOptions -ldwmapi -lgdi32 -lcomctl32 -luuid
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# Metrolist DWM Backdrop

Brings `pear-desktop`-style translucent DWM backdrops to **Metrolist Desktop**
(`Metrolist.exe`) on Windows 10 and Windows 11 — supporting Windows 11 system
backdrops (**Acrylic**, **Mica**, **Tabbed / Mica Alt**), classic
`DwmEnableBlurBehindWindow` (for Aero Glass / OpenGlass), and
`SetWindowCompositionAttribute` accent blur/acrylic.

## Features

1. **DXGI swapchain upgrade (symbol-free):** Hooks
   `IDXGIFactory2::CreateSwapChainForHwnd` and upgrades Metrolist's opaque
   swapchain to `CreateSwapChainForComposition` (`DXGI_ALPHA_MODE_PREMULTIPLIED`)
   hosted in a DirectComposition visual.
2. **Background-only Skia translucency (default):** Hooks Skiko's exported JNI
   `Canvas` / `Paint` entry points in `skiko-windows-x64.dll` (`_nClear`,
   `_nDrawRect`, `_nDrawRRect`, `_nDrawPaint`) to make surface, sidebar, bar,
   and expanded-player gradient backgrounds translucent while keeping **text,
   icons, album covers, and accent controls 100% crisp and opaque**.
3. **Configurable inner content card (`Content card layer`):** Choose whether
   the inner rounded Home / Speed Dial container (`drawRRect`) is removed for a
   single seamless glass layer (default), drawn subtly at half opacity, or
   matched to the outer background opacity.
4. **Instant live updates (zero-resize AWT layout invalidation):** Changing
   settings in Windhawk updates DWM / DirectComposition immediately and
   dispatches a synthetic 1dp `WM_SIZE` to `SunAwtFrame` (with thread-local
   `GetWindowRect`/`GetClientRect` matching during the single `SendMessageW`
   call), forcing Compose to re-record cached `SkiaGraphicsLayer` `SkPicture`s
   without ever resizing the OS window, pulsing focus, or breaking maximized
   state, then restores exact layout 60 ms later.
5. **Clean GDI backing & unload:** Subclasses `SunAwtFrame` and `SunAwtCanvas`
   on the owning AWT UI thread via `WH_GETMESSAGE` to erase `WM_ERASEBKGND` to
   transparent black `RGBA(0,0,0,0)` without mutating global window class
   brushes, tracks Skia paint shaders cleanly via Skiko's `Paint` finalizer,
   and restores stock state when disabled.

## Notes

- **Restart `Metrolist.exe` once after enabling the mod** so the DXGI swapchain
  hook intercepts window creation. After that, all settings update live.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- backdropType: acrylic
  $name: Backdrop type
  $description: DWM backdrop applied to Metrolist windows. Acrylic, Mica, and Tabbed match pear-desktop Windows 11 materials; DwmEnableBlurBehindWindow works with Aero Glass / OpenGlass.
  $options:
  - acrylic: Acrylic (DWMWA_SYSTEMBACKDROP_TYPE = TransientWindow)
  - mica: Mica (DWMWA_SYSTEMBACKDROP_TYPE = MainWindow)
  - tabbed: Tabbed / Mica Alt (DWMWA_SYSTEMBACKDROP_TYPE = TabbedWindow)
  - blurBehind: DwmEnableBlurBehindWindow (Aero / OpenGlass)
  - accentBlur: Accent BlurBehind (SetWindowCompositionAttribute)
  - accentAcrylic: Accent Acrylic (SetWindowCompositionAttribute)
  - none: None (disable backdrop override)
- opacityMode: backgroundOnly
  $name: Translucency mode
  $description: Background only keeps text, icons, and album covers 100% opaque while making surface fills translucent. Whole window fades the entire DirectComposition visual uniformly.
  $options:
  - backgroundOnly: Background only (keep UI & album art crisp)
  - wholeWindow: Whole window (DirectComposition visual opacity)
- backgroundOpacity: 25
  $name: Background / content opacity (%)
  $description: Opacity percentage (0-100). For Background only mode, 10-35 works like pear-desktop; for Whole window mode, 75-88 is recommended.
- innerSurfaceMode: remove
  $name: Content card layer (Home / Speed Dial)
  $description: Controls the extra rounded background card behind Home / Speed Dial so it does not double-darken over the main window background.
  $options:
  - remove: Remove extra card layer (single seamless glass)
  - subtle: Subtle tint (half of background opacity)
  - match: Match main background opacity (two-layer look)
- transparentPlayerBackground: true
  $name: Translucent expanded player background
  $description: Applies background opacity to the full-window gradient/shader background in the expanded player view while keeping album art and controls 100% opaque.
- extendFrameIntoClientArea: true
  $name: Extend frame into client area
  $description: Calls DwmExtendFrameIntoClientArea with {-1, -1, -1, -1} so the DWM backdrop covers the entire window.
- clearGdiBackground: true
  $name: Clear GDI background to transparent black
  $description: Erases WM_ERASEBKGND with BLACK_BRUSH (RGBA 0,0,0,0) so AWT never bleeds white/grey behind the glass.
- accentTintColor: CC141414
  $name: Accent tint color (AARRGGBB hex)
  $description: Tint color used only when Backdrop type is Accent BlurBehind or Accent Acrylic (e.g. CC141414 for a dark translucent tint).
- darkModeOverride: dark
  $name: Immersive dark mode override
  $description: Controls DWMWA_USE_IMMERSIVE_DARK_MODE (Windows 11 Acrylic/Mica/Tabbed renders bright white unless set to Dark).
  $options:
  - dark: Force Dark
  - light: Force Light
  - system: Do not override (follow app/system)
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

#include <windhawk_api.h>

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

#include <commctrl.h>
#include <dcomp.h>
#include <dwmapi.h>
#include <dxgi1_3.h>
#include <tlhelp32.h>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cwchar>
#include <cwctype>
#include <iterator>
#include <string>
#include <unordered_set>
#include <vector>

namespace {

// Win11 22H2+ DWM constants (defined explicitly for MinGW-w64 compatibility).
constexpr DWORD kDwmwaUseImmersiveDarkMode = 20;
constexpr DWORD kDwmwaSystemBackdropType = 38;

constexpr DWORD kDwmsbtNone = 1;
constexpr DWORD kDwmsbtMainWindow = 2;       // Mica
constexpr DWORD kDwmsbtTransientWindow = 3;  // Acrylic
constexpr DWORD kDwmsbtTabbedWindow = 4;     // Mica Alt / Tabbed

enum WINDOWCOMPOSITIONATTRIB : DWORD {
    WCA_ACCENT_POLICY = 19,
};

enum ACCENT_STATE : DWORD {
    ACCENT_DISABLED = 0,
    ACCENT_ENABLE_BLURBEHIND = 3,
    ACCENT_ENABLE_ACRYLICBLURBEHIND = 4,
};

struct ACCENT_POLICY {
    DWORD AccentState;
    DWORD AccentFlags;
    DWORD GradientColor;  // 0xAABBGGRR
    DWORD AnimationId;
};

struct WINDOWCOMPOSITIONATTRIBDATA {
    WINDOWCOMPOSITIONATTRIB Attrib;
    PVOID pvData;
    SIZE_T cbData;
};

using SetWindowCompositionAttribute_t = BOOL(WINAPI*)(HWND, WINDOWCOMPOSITIONATTRIBDATA*);
using DwmSetWindowAttribute_t = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
using DwmExtendFrameIntoClientArea_t = HRESULT(WINAPI*)(HWND, const MARGINS*);
using DwmEnableBlurBehindWindow_t = HRESULT(WINAPI*)(HWND, const DWM_BLURBEHIND*);
using DCompositionCreateDevice_t = HRESULT(WINAPI*)(IDXGIDevice*, REFIID, void**);
using CreateDXGIFactory1_t = HRESULT(WINAPI*)(REFIID, void**);
using GetWindowRect_t = BOOL(WINAPI*)(HWND, LPRECT);
using GetClientRect_t = BOOL(WINAPI*)(HWND, LPRECT);
using DxgiCreateSwapChainForHwnd_t = HRESULT(STDMETHODCALLTYPE*)(
    IDXGIFactory2*,
    IUnknown*,
    HWND,
    const DXGI_SWAP_CHAIN_DESC1*,
    const DXGI_SWAP_CHAIN_FULLSCREEN_DESC*,
    IDXGIOutput*,
    IDXGISwapChain1**);

using SkiaCanvasClear_t = void(WINAPI*)(void*, void*, int64_t, int32_t);
using SkiaCanvasDrawRect_t = void(WINAPI*)(void*, void*, int64_t, float, float, float, float, int64_t);
using SkiaCanvasDrawRRect_t = void(WINAPI*)(void*, void*, int64_t, float, float, float, float, void*, int32_t, int64_t);
using SkiaCanvasDrawPaint_t = void(WINAPI*)(void*, void*, int64_t, int64_t);
using SkiaPaintGetColor_t = int32_t(WINAPI*)(void*, void*, int64_t);
using SkiaPaintSetColor_t = void(WINAPI*)(void*, void*, int64_t, int32_t);
using SkiaPaintGetMode_t = int32_t(WINAPI*)(void*, void*, int64_t);
using SkiaPaintGetBlendMode_t = int32_t(WINAPI*)(void*, void*, int64_t);
using SkiaPaintSetBlendMode_t = void(WINAPI*)(void*, void*, int64_t, int32_t);
using SkiaPaintSetShader_t = void(WINAPI*)(void*, void*, int64_t, int64_t);
using SkiaPaintReset_t = void(WINAPI*)(void*, void*, int64_t);
using SkiaPaintMakeClone_t = int64_t(WINAPI*)(void*, void*, int64_t);
using SkiaPaintGetFinalizer_t = int64_t(WINAPI*)(void*, void*);
using SkiaPaintDelete_t = void (*)(void*);

constexpr UINT_PTR kEraseBkgndSubclassId = 0x4D4C4244;  // 'MLBD'
constexpr UINT kMsgAttachAndSyncSubclass = WM_APP + 0x14D;
constexpr UINT kMsgInvalidateComposeCanvas = WM_APP + 0x14E;
constexpr UINT kMsgRestoreCanvasSize = WM_APP + 0x14F;
constexpr UINT_PTR kTimerSafetyRestoreCanvas = 0x4D4C0002u;
constexpr int32_t kSkBlendModeClear = 0;  // SkBlendMode::kClear
constexpr int32_t kSkBlendModeSrc = 1;    // SkBlendMode::kSrc
constexpr size_t kDxgiFactory2VtblCreateSwapChainForHwnd = 15;

enum class BackdropMode {
    BlurBehind,
    Acrylic,
    Mica,
    Tabbed,
    AccentBlur,
    AccentAcrylic,
    None,
};

enum class OpacityMode {
    BackgroundOnly,
    WholeWindow,
};

enum class InnerSurfaceMode {
    Remove,
    Subtle,
    Match,
};

enum class DarkModeOverride {
    System,
    Dark,
    Light,
};

struct ModSettings {
    BackdropMode backdrop = BackdropMode::Acrylic;
    OpacityMode opacityMode = OpacityMode::BackgroundOnly;
    int opacityPercent = 25;
    InnerSurfaceMode innerSurfaceMode = InnerSurfaceMode::Remove;
    bool transparentPlayerBackground = true;
    bool extendFrame = true;
    bool clearGdiBackground = true;
    DWORD accentGradientColor = 0xCC141414;  // ABGR
    DarkModeOverride darkMode = DarkModeOverride::Dark;
};

struct TrackedVisual {
    HWND hwnd = nullptr;
    IDCompositionDevice* device = nullptr;
    IDCompositionTarget* target = nullptr;
    IDCompositionVisual* visual = nullptr;
    IDCompositionEffectGroup* effectGroup = nullptr;
};

struct PendingThreadHook {
    DWORD threadId = 0;
    HHOOK hook = nullptr;
};

struct PendingCanvasRestore {
    HWND root = nullptr;
    HWND canvas = nullptr;
};

class SrwExclusiveGuard {
public:
    explicit SrwExclusiveGuard(SRWLOCK& lock) : lock_(lock) {
        AcquireSRWLockExclusive(&lock_);
    }
    ~SrwExclusiveGuard() {
        ReleaseSRWLockExclusive(&lock_);
    }
    SrwExclusiveGuard(const SrwExclusiveGuard&) = delete;
    SrwExclusiveGuard& operator=(const SrwExclusiveGuard&) = delete;

private:
    SRWLOCK& lock_;
};

// Originals & dynamic module handles.
DwmSetWindowAttribute_t g_origDwmSetWindowAttribute = nullptr;
DwmExtendFrameIntoClientArea_t g_origDwmExtendFrameIntoClientArea = nullptr;
DwmEnableBlurBehindWindow_t g_origDwmEnableBlurBehindWindow = nullptr;
SetWindowCompositionAttribute_t g_setWindowCompositionAttribute = nullptr;
DCompositionCreateDevice_t g_dcompCreateDevice = nullptr;
DxgiCreateSwapChainForHwnd_t g_origDxgiCreateSwapChainForHwnd = nullptr;
GetWindowRect_t g_origGetWindowRect = nullptr;
GetClientRect_t g_origGetClientRect = nullptr;

SkiaCanvasClear_t g_origSkiaClear = nullptr;
SkiaCanvasDrawRect_t g_origSkiaDrawRect = nullptr;
SkiaCanvasDrawRRect_t g_origSkiaDrawRRect = nullptr;
SkiaCanvasDrawPaint_t g_origSkiaDrawPaint = nullptr;
SkiaPaintSetShader_t g_origSkiaPaintSetShader = nullptr;
SkiaPaintReset_t g_origSkiaPaintReset = nullptr;
SkiaPaintMakeClone_t g_origSkiaPaintMakeClone = nullptr;
SkiaPaintDelete_t g_origSkiaPaintDelete = nullptr;
SkiaPaintGetColor_t g_skiaPaintGetColor = nullptr;
SkiaPaintSetColor_t g_skiaPaintSetColor = nullptr;
SkiaPaintGetMode_t g_skiaPaintGetMode = nullptr;
SkiaPaintGetBlendMode_t g_skiaPaintGetBlendMode = nullptr;
SkiaPaintSetBlendMode_t g_skiaPaintSetBlendMode = nullptr;

HMODULE g_loadedDcomp = nullptr;
HMODULE g_loadedDxgi = nullptr;
HMODULE g_loadedDwmapi = nullptr;

// State & lifecycle synchronization.
SRWLOCK g_stateLock = SRWLOCK_INIT;
SRWLOCK g_shaderSetLock = SRWLOCK_INIT;
SRWLOCK g_skiaInitLock = SRWLOCK_INIT;
ModSettings g_settings{};
std::vector<TrackedVisual> g_trackedVisuals;
std::vector<HWND> g_subclassedWindows;
std::vector<HWND> g_extendedFrameWindows;
std::vector<PendingThreadHook> g_pendingUiHooks;
std::vector<PendingCanvasRestore> g_pendingCanvasRestores;
std::unordered_set<int64_t> g_paintsWithShader;

wh_common::HookDrainState g_hookDrain;
std::atomic<bool> g_restoringForUnload{false};
std::atomic<bool> g_loggedNoVisualWarning{false};
std::atomic<bool> g_keptLiveDcompObjects{false};
std::atomic<bool> g_skiaHooksAttempted{false};
std::atomic<bool> g_skiaHooksActive{false};
std::atomic<bool> g_skiaInitQueued{false};
std::atomic<LONG> g_skiaInitInFlight{0};
std::atomic<int> g_canvasLogicalWidth{0};
std::atomic<int> g_canvasLogicalHeight{0};

thread_local bool t_inInternalDwmCall = false;
thread_local HWND t_spoofRectHwnd = nullptr;
thread_local int t_spoofRectDelta = 0;

template <typename Fn>
Fn GetProcAddressAs(HMODULE module, const char* name) {
    return reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(module, name)));
}

const wchar_t* BackdropModeName(BackdropMode mode) {
    switch (mode) {
        case BackdropMode::BlurBehind: return L"blurBehind";
        case BackdropMode::Acrylic: return L"acrylic";
        case BackdropMode::Mica: return L"mica";
        case BackdropMode::Tabbed: return L"tabbed";
        case BackdropMode::AccentBlur: return L"accentBlur";
        case BackdropMode::AccentAcrylic: return L"accentAcrylic";
        case BackdropMode::None: return L"none";
    }
    return L"unknown";
}

ModSettings GetSettingsSnapshot() {
    SrwExclusiveGuard guard(g_stateLock);
    return g_settings;
}

void UpdateCanvasLogicalSize(HWND hwnd) {
    if (!hwnd || !IsWindow(hwnd)) {
        return;
    }
    RECT rc{};
    if (!GetClientRect(hwnd, &rc)) {
        return;
    }
    const UINT dpi = GetDpiForWindow(hwnd);
    const float scale = (dpi > 0) ? (static_cast<float>(dpi) / 96.0f) : 1.0f;
    const int lw = static_cast<int>(static_cast<float>(rc.right - rc.left) / scale);
    const int lh = static_cast<int>(static_cast<float>(rc.bottom - rc.top) / scale);
    if (lw > 0 && lh > 0) {
        g_canvasLogicalWidth.store(lw, std::memory_order_release);
        g_canvasLogicalHeight.store(lh, std::memory_order_release);
    }
}

DWORD ParseArgbToAbgr(const wchar_t* hexStr, DWORD fallbackAbgr) {
    if (!hexStr) {
        return fallbackAbgr;
    }
    std::wstring cleaned;
    for (const wchar_t* p = hexStr; *p; ++p) {
        if (*p == L'#' || *p == L' ') {
            continue;
        }
        if (*p == L'0' && (p[1] == L'x' || p[1] == L'X')) {
            ++p;
            continue;
        }
        if (std::iswxdigit(*p)) {
            cleaned.push_back(*p);
        }
    }
    if (cleaned.size() != 6 && cleaned.size() != 8) {
        return fallbackAbgr;
    }
    wchar_t* endPtr = nullptr;
    const unsigned long parsed = wcstoul(cleaned.c_str(), &endPtr, 16);
    if (!endPtr || *endPtr != L'\0') {
        return fallbackAbgr;
    }
    uint32_t value = static_cast<uint32_t>(parsed);
    if (cleaned.size() == 6) {
        value |= 0xCC000000u;
    }
    const DWORD a = (value >> 24) & 0xFFu;
    const DWORD r = (value >> 16) & 0xFFu;
    const DWORD g = (value >> 8) & 0xFFu;
    const DWORD b = value & 0xFFu;
    return (a << 24) | (b << 16) | (g << 8) | r;
}

void LoadSettings() {
    ModSettings next{};

    PCWSTR backdropStr = Wh_GetStringSetting(L"backdropType");
    if (backdropStr) {
        if (wcscmp(backdropStr, L"blurBehind") == 0) {
            next.backdrop = BackdropMode::BlurBehind;
        } else if (wcscmp(backdropStr, L"mica") == 0) {
            next.backdrop = BackdropMode::Mica;
        } else if (wcscmp(backdropStr, L"tabbed") == 0) {
            next.backdrop = BackdropMode::Tabbed;
        } else if (wcscmp(backdropStr, L"accentBlur") == 0) {
            next.backdrop = BackdropMode::AccentBlur;
        } else if (wcscmp(backdropStr, L"accentAcrylic") == 0) {
            next.backdrop = BackdropMode::AccentAcrylic;
        } else if (wcscmp(backdropStr, L"none") == 0) {
            next.backdrop = BackdropMode::None;
        } else {
            next.backdrop = BackdropMode::Acrylic;
        }
        Wh_FreeStringSetting(backdropStr);
    }

    PCWSTR modeStr = Wh_GetStringSetting(L"opacityMode");
    if (modeStr) {
        if (wcscmp(modeStr, L"wholeWindow") == 0) {
            next.opacityMode = OpacityMode::WholeWindow;
        } else {
            next.opacityMode = OpacityMode::BackgroundOnly;
        }
        Wh_FreeStringSetting(modeStr);
    }

    const int opacity = Wh_GetIntSetting(L"backgroundOpacity");
    next.opacityPercent = std::clamp(opacity, 0, 100);

    PCWSTR innerStr = Wh_GetStringSetting(L"innerSurfaceMode");
    if (innerStr) {
        if (wcscmp(innerStr, L"subtle") == 0) {
            next.innerSurfaceMode = InnerSurfaceMode::Subtle;
        } else if (wcscmp(innerStr, L"match") == 0) {
            next.innerSurfaceMode = InnerSurfaceMode::Match;
        } else {
            next.innerSurfaceMode = InnerSurfaceMode::Remove;
        }
        Wh_FreeStringSetting(innerStr);
    }

    next.transparentPlayerBackground = Wh_GetIntSetting(L"transparentPlayerBackground") != 0;
    next.extendFrame = Wh_GetIntSetting(L"extendFrameIntoClientArea") != 0;
    next.clearGdiBackground = Wh_GetIntSetting(L"clearGdiBackground") != 0;

    PCWSTR tintStr = Wh_GetStringSetting(L"accentTintColor");
    next.accentGradientColor = ParseArgbToAbgr(tintStr, 0xCC141414);
    if (tintStr) {
        Wh_FreeStringSetting(tintStr);
    }

    PCWSTR darkStr = Wh_GetStringSetting(L"darkModeOverride");
    if (darkStr) {
        if (wcscmp(darkStr, L"light") == 0) {
            next.darkMode = DarkModeOverride::Light;
        } else if (wcscmp(darkStr, L"system") == 0) {
            next.darkMode = DarkModeOverride::System;
        } else {
            next.darkMode = DarkModeOverride::Dark;
        }
        Wh_FreeStringSetting(darkStr);
    }

    SrwExclusiveGuard guard(g_stateLock);
    g_settings = next;
}

bool IsCurrentProcessTopLevelAppWindow(HWND hwnd) {
    if (!hwnd || !IsWindow(hwnd)) {
        return false;
    }
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid != GetCurrentProcessId()) {
        return false;
    }
    if (GetAncestor(hwnd, GA_ROOT) != hwnd) {
        return false;
    }
    const LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_STYLE);
    if (style & WS_CHILD) {
        return false;
    }
    const LONG_PTR exStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    if (exStyle & WS_EX_TOOLWINDOW) {
        return false;
    }

    wchar_t className[64] = {};
    if (GetClassNameW(hwnd, className, static_cast<int>(std::size(className))) > 0) {
        return wcscmp(className, L"SunAwtFrame") == 0 ||
               wcscmp(className, L"SunAwtDialog") == 0 ||
               wcscmp(className, L"SunAwtWindow") == 0;
    }
    return false;
}

bool IsChildCanvasWindow(HWND hwnd) {
    if (!hwnd || !IsWindow(hwnd)) {
        return false;
    }
    const LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_STYLE);
    if (!(style & WS_CHILD)) {
        return false;
    }
    wchar_t className[64] = {};
    if (GetClassNameW(hwnd, className, static_cast<int>(std::size(className))) > 0) {
        return wcscmp(className, L"SunAwtCanvas") == 0;
    }
    return false;
}

HWND FindChildCanvasWindow(HWND root) {
    if (!root || !IsWindow(root)) {
        return nullptr;
    }
    HWND found = nullptr;
    EnumChildWindows(
        root,
        [](HWND child, LPARAM lParam) -> BOOL {
            if (IsChildCanvasWindow(child)) {
                *reinterpret_cast<HWND*>(lParam) = child;
                return FALSE;
            }
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&found));
    return found;
}

HRESULT CallOrigDwmSetWindowAttribute(HWND hwnd, DWORD attr, LPCVOID data, DWORD size) {
    t_inInternalDwmCall = true;
    const HRESULT hr = g_origDwmSetWindowAttribute
                           ? g_origDwmSetWindowAttribute(hwnd, attr, data, size)
                           : DwmSetWindowAttribute(hwnd, attr, data, size);
    t_inInternalDwmCall = false;
    return hr;
}

HRESULT CallOrigDwmExtendFrame(HWND hwnd, const MARGINS* margins) {
    t_inInternalDwmCall = true;
    const HRESULT hr = g_origDwmExtendFrameIntoClientArea
                           ? g_origDwmExtendFrameIntoClientArea(hwnd, margins)
                           : DwmExtendFrameIntoClientArea(hwnd, margins);
    t_inInternalDwmCall = false;
    return hr;
}

HRESULT CallOrigDwmEnableBlurBehind(HWND hwnd, const DWM_BLURBEHIND* bb) {
    t_inInternalDwmCall = true;
    const HRESULT hr = g_origDwmEnableBlurBehindWindow
                           ? g_origDwmEnableBlurBehindWindow(hwnd, bb)
                           : DwmEnableBlurBehindWindow(hwnd, bb);
    t_inInternalDwmCall = false;
    return hr;
}

void ApplyAccentPolicy(HWND hwnd, ACCENT_STATE state, DWORD gradientColor) {
    if (!g_setWindowCompositionAttribute) {
        return;
    }
    ACCENT_POLICY policy{};
    policy.AccentState = state;
    policy.AccentFlags = (state == ACCENT_ENABLE_ACRYLICBLURBEHIND) ? 2u : 0u;
    policy.GradientColor = gradientColor;
    policy.AnimationId = 0;

    WINDOWCOMPOSITIONATTRIBDATA data{};
    data.Attrib = WCA_ACCENT_POLICY;
    data.pvData = &policy;
    data.cbData = sizeof(policy);
    g_setWindowCompositionAttribute(hwnd, &data);
}

void MarkFrameExtended(HWND hwnd) {
    SrwExclusiveGuard guard(g_stateLock);
    if (std::find(g_extendedFrameWindows.begin(), g_extendedFrameWindows.end(), hwnd) ==
        g_extendedFrameWindows.end()) {
        g_extendedFrameWindows.push_back(hwnd);
    }
}

bool ConsumeFrameExtended(HWND hwnd) {
    SrwExclusiveGuard guard(g_stateLock);
    auto it = std::find(g_extendedFrameWindows.begin(), g_extendedFrameWindows.end(), hwnd);
    if (it == g_extendedFrameWindows.end()) {
        return false;
    }
    g_extendedFrameWindows.erase(it);
    return true;
}

void ApplyBackdropToWindow(HWND hwnd, const ModSettings& settings) {
    if (!IsCurrentProcessTopLevelAppWindow(hwnd)) {
        return;
    }

    if (settings.darkMode != DarkModeOverride::System) {
        const BOOL useDark = (settings.darkMode == DarkModeOverride::Dark) ? TRUE : FALSE;
        CallOrigDwmSetWindowAttribute(hwnd, kDwmwaUseImmersiveDarkMode, &useDark, sizeof(useDark));
    }

    if (settings.backdrop == BackdropMode::None) {
        DWM_BLURBEHIND bb{};
        bb.dwFlags = DWM_BB_ENABLE;
        bb.fEnable = FALSE;
        CallOrigDwmEnableBlurBehind(hwnd, &bb);
        ApplyAccentPolicy(hwnd, ACCENT_DISABLED, 0);
        if (ConsumeFrameExtended(hwnd)) {
            const MARGINS noExtend = {0, 0, 0, 0};
            CallOrigDwmExtendFrame(hwnd, &noExtend);
        }
        const DWORD sbNone = kDwmsbtNone;
        CallOrigDwmSetWindowAttribute(hwnd, kDwmwaSystemBackdropType, &sbNone, sizeof(sbNone));
        return;
    }

    HRESULT hrExtend = S_OK;
    if (settings.extendFrame) {
        const MARGINS margins = {-1, -1, -1, -1};
        hrExtend = CallOrigDwmExtendFrame(hwnd, &margins);
        if (SUCCEEDED(hrExtend)) {
            MarkFrameExtended(hwnd);
        }
    } else if (ConsumeFrameExtended(hwnd)) {
        const MARGINS noExtend = {0, 0, 0, 0};
        hrExtend = CallOrigDwmExtendFrame(hwnd, &noExtend);
    }

    HRESULT hrPrimary = S_OK;
    switch (settings.backdrop) {
        case BackdropMode::BlurBehind: {
            const DWORD sbNone = kDwmsbtNone;
            CallOrigDwmSetWindowAttribute(hwnd, kDwmwaSystemBackdropType, &sbNone, sizeof(sbNone));
            ApplyAccentPolicy(hwnd, ACCENT_DISABLED, 0);

            DWM_BLURBEHIND bb{};
            bb.dwFlags = DWM_BB_ENABLE | DWM_BB_TRANSITIONONMAXIMIZED;
            bb.fEnable = TRUE;
            bb.hRgnBlur = nullptr;
            bb.fTransitionOnMaximized = FALSE;
            hrPrimary = CallOrigDwmEnableBlurBehind(hwnd, &bb);
            break;
        }
        case BackdropMode::Acrylic:
        case BackdropMode::Mica:
        case BackdropMode::Tabbed: {
            DWM_BLURBEHIND bb{};
            bb.dwFlags = DWM_BB_ENABLE;
            bb.fEnable = FALSE;
            CallOrigDwmEnableBlurBehind(hwnd, &bb);
            ApplyAccentPolicy(hwnd, ACCENT_DISABLED, 0);

            DWORD sbType = kDwmsbtMainWindow;
            if (settings.backdrop == BackdropMode::Acrylic) {
                sbType = kDwmsbtTransientWindow;
            } else if (settings.backdrop == BackdropMode::Tabbed) {
                sbType = kDwmsbtTabbedWindow;
            }
            hrPrimary = CallOrigDwmSetWindowAttribute(hwnd, kDwmwaSystemBackdropType, &sbType, sizeof(sbType));
            break;
        }
        case BackdropMode::AccentBlur:
        case BackdropMode::AccentAcrylic: {
            const DWORD sbNone = kDwmsbtNone;
            CallOrigDwmSetWindowAttribute(hwnd, kDwmwaSystemBackdropType, &sbNone, sizeof(sbNone));
            DWM_BLURBEHIND bb{};
            bb.dwFlags = DWM_BB_ENABLE;
            bb.fEnable = FALSE;
            CallOrigDwmEnableBlurBehind(hwnd, &bb);

            const ACCENT_STATE accentState =
                (settings.backdrop == BackdropMode::AccentAcrylic)
                    ? ACCENT_ENABLE_ACRYLICBLURBEHIND
                    : ACCENT_ENABLE_BLURBEHIND;
            ApplyAccentPolicy(hwnd, accentState, settings.accentGradientColor);
            break;
        }
        case BackdropMode::None:
            break;
    }

    wchar_t className[64] = {};
    GetClassNameW(hwnd, className, static_cast<int>(std::size(className)));
    ModLog(L"Metrolist DWM Backdrop: Applied %s to HWND=%p (%s) extend=0x%08X primary=0x%08X mode=%s opacity=%d%%.",
           BackdropModeName(settings.backdrop),
           hwnd,
           className,
           static_cast<unsigned int>(hrExtend),
           static_cast<unsigned int>(hrPrimary),
           settings.opacityMode == OpacityMode::BackgroundOnly ? L"backgroundOnly" : L"wholeWindow",
           settings.opacityPercent);
}

void RestoreWindowBackdrop(HWND hwnd) {
    if (!IsCurrentProcessTopLevelAppWindow(hwnd)) {
        return;
    }
    DWM_BLURBEHIND bb{};
    bb.dwFlags = DWM_BB_ENABLE;
    bb.fEnable = FALSE;
    CallOrigDwmEnableBlurBehind(hwnd, &bb);
    ApplyAccentPolicy(hwnd, ACCENT_DISABLED, 0);

    ConsumeFrameExtended(hwnd);
    const MARGINS noExtend = {0, 0, 0, 0};
    CallOrigDwmExtendFrame(hwnd, &noExtend);

    const DWORD sbStock = kDwmsbtNone;
    CallOrigDwmSetWindowAttribute(hwnd, kDwmwaSystemBackdropType, &sbStock, sizeof(sbStock));
    SetWindowPos(
        hwnd,
        nullptr,
        0,
        0,
        0,
        0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}

// ---------------- Frame-Synchronized Child Canvas Invalidation ----------------

void UntrackSubclassedWindow(HWND hwnd) {
    SrwExclusiveGuard guard(g_stateLock);
    g_subclassedWindows.erase(
        std::remove(g_subclassedWindows.begin(), g_subclassedWindows.end(), hwnd),
        g_subclassedWindows.end());
}

BOOL WINAPI GetWindowRect_Hook(HWND hWnd, LPRECT lpRect) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    const BOOL ok = g_origGetWindowRect(hWnd, lpRect);
    if (ok && lpRect && t_spoofRectHwnd && hWnd == t_spoofRectHwnd) {
        if (lpRect->right - lpRect->left > t_spoofRectDelta + 8) {
            lpRect->right -= t_spoofRectDelta;
        }
    }
    return ok;
}

BOOL WINAPI GetClientRect_Hook(HWND hWnd, LPRECT lpRect) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    const BOOL ok = g_origGetClientRect(hWnd, lpRect);
    if (ok && lpRect && t_spoofRectHwnd && hWnd == t_spoofRectHwnd) {
        if (lpRect->right - lpRect->left > t_spoofRectDelta + 8) {
            lpRect->right -= t_spoofRectDelta;
        }
    }
    return ok;
}

void RestoreCanvasSizeOnUiThread(HWND root) {
    if (!root || !IsWindow(root)) {
        return;
    }
    KillTimer(root, kTimerSafetyRestoreCanvas);

    PendingCanvasRestore entry{};
    bool found = false;
    {
        SrwExclusiveGuard guard(g_stateLock);
        for (auto it = g_pendingCanvasRestores.begin(); it != g_pendingCanvasRestores.end(); ++it) {
            if (it->root == root) {
                entry = *it;
                g_pendingCanvasRestores.erase(it);
                found = true;
                break;
            }
        }
    }

    if (!found) {
        return;
    }

    RECT rcClient{};
    if (GetClientRect(root, &rcClient)) {
        const int cw = rcClient.right - rcClient.left;
        const int ch = rcClient.bottom - rcClient.top;
        if (cw > 0 && ch > 0) {
            const WPARAM sizeType = IsZoomed(root) ? SIZE_MAXIMIZED : SIZE_RESTORED;
            SendMessageW(root, WM_SIZE, sizeType, MAKELPARAM(cw, ch));
        }
    }

    if (entry.canvas && IsWindow(entry.canvas)) {
        UpdateCanvasLogicalSize(entry.canvas);
        RedrawWindow(entry.canvas, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
    }
    ModLog(L"Metrolist DWM Backdrop: Restored AWT layout for frame=%p.", root);
}

void InvalidateComposeCanvasOnUiThread(HWND root) {
    if (!root || !IsWindow(root) || IsIconic(root)) {
        return;
    }

    // If a synthetic WM_SIZE nudge is already pending (e.g. rapid Save clicks), restoring
    // exact layout is itself a 1dp delta that forces Compose to re-record.
    bool alreadyPending = false;
    {
        SrwExclusiveGuard guard(g_stateLock);
        for (const auto& item : g_pendingCanvasRestores) {
            if (item.root == root) {
                alreadyPending = true;
                break;
            }
        }
    }
    if (alreadyPending) {
        RestoreCanvasSizeOnUiThread(root);
        return;
    }

    RECT rcClient{};
    if (!GetClientRect(root, &rcClient)) {
        return;
    }
    const int cw = rcClient.right - rcClient.left;
    const int ch = rcClient.bottom - rcClient.top;
    if (cw <= 16 || ch <= 16) {
        return;
    }

    const UINT dpi = GetDpiForWindow(root);
    const int delta = std::max(1, static_cast<int>(((dpi > 0 ? dpi : 96u) + 95u) / 96u));
    HWND canvas = FindChildCanvasWindow(root);

    {
        SrwExclusiveGuard guard(g_stateLock);
        g_pendingCanvasRestores.push_back(PendingCanvasRestore{root, canvas});
    }

    // Dispatch a synthetic WM_SIZE to SunAwtFrame with thread-local GetWindowRect/GetClientRect
    // trimmed by 1 logical dp. OpenJDK AwtWindow::WmSize reads the rect synchronously and fires
    // COMPONENT_RESIZED to Compose without resizing the OS window, pulsing focus, or breaking
    // WS_MAXIMIZE (works identically on GraalVM Native Image builds).
    const WPARAM sizeType = IsZoomed(root) ? SIZE_MAXIMIZED : SIZE_RESTORED;
    t_spoofRectHwnd = root;
    t_spoofRectDelta = delta;
    SendMessageW(root, WM_SIZE, sizeType, MAKELPARAM(cw - delta, ch));
    t_spoofRectHwnd = nullptr;
    t_spoofRectDelta = 0;

    SetTimer(root, kTimerSafetyRestoreCanvas, 60, nullptr);
    ModLog(L"Metrolist DWM Backdrop: Dispatched synthetic WM_SIZE to frame=%p (%dx%d -> %dx%d, delta=%d).",
           root,
           cw,
           ch,
           cw - delta,
           ch,
           delta);
}

void TryAttachEraseBkgndSubclassTreeOnOwningThread(HWND rootOrChild);

LRESULT CALLBACK EraseBkgndSubclassProc(
    HWND hwnd,
    UINT uMsg,
    WPARAM wParam,
    LPARAM lParam,
    UINT_PTR uIdSubclass,
    DWORD_PTR /*dwRefData*/) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    if (g_hookDrain.IsUnloading()) {
        KillTimer(hwnd, kTimerSafetyRestoreCanvas);
        if (IsCurrentProcessTopLevelAppWindow(hwnd)) {
            RestoreCanvasSizeOnUiThread(hwnd);
        }
        RemoveWindowSubclass(hwnd, EraseBkgndSubclassProc, uIdSubclass);
        UntrackSubclassedWindow(hwnd);
        if (uMsg == kMsgInvalidateComposeCanvas || uMsg == kMsgRestoreCanvasSize ||
            uMsg == kMsgAttachAndSyncSubclass) {
            return 0;
        }
        return DefSubclassProc(hwnd, uMsg, wParam, lParam);
    }

    if (uMsg == WM_NCDESTROY) {
        KillTimer(hwnd, kTimerSafetyRestoreCanvas);
        {
            SrwExclusiveGuard lock(g_stateLock);
            g_pendingCanvasRestores.erase(
                std::remove_if(
                    g_pendingCanvasRestores.begin(),
                    g_pendingCanvasRestores.end(),
                    [hwnd](const PendingCanvasRestore& item) {
                        return item.root == hwnd || item.canvas == hwnd;
                    }),
                g_pendingCanvasRestores.end());
            g_extendedFrameWindows.erase(
                std::remove(g_extendedFrameWindows.begin(), g_extendedFrameWindows.end(), hwnd),
                g_extendedFrameWindows.end());
        }
        RemoveWindowSubclass(hwnd, EraseBkgndSubclassProc, uIdSubclass);
        UntrackSubclassedWindow(hwnd);
        return DefSubclassProc(hwnd, uMsg, wParam, lParam);
    }

    if (uMsg == WM_TIMER && wParam == kTimerSafetyRestoreCanvas &&
        IsCurrentProcessTopLevelAppWindow(hwnd)) {
        RestoreCanvasSizeOnUiThread(hwnd);
        return 0;
    }

    if ((uMsg == WM_SIZE || uMsg == WM_DPICHANGED) && IsChildCanvasWindow(hwnd)) {
        UpdateCanvasLogicalSize(hwnd);
    }

    if (uMsg == WM_DPICHANGED && IsCurrentProcessTopLevelAppWindow(hwnd)) {
        if (HWND canvas = FindChildCanvasWindow(hwnd)) {
            UpdateCanvasLogicalSize(canvas);
        }
    }

    if (uMsg == kMsgAttachAndSyncSubclass && IsCurrentProcessTopLevelAppWindow(hwnd)) {
        TryAttachEraseBkgndSubclassTreeOnOwningThread(hwnd);
        return 0;
    }

    if (uMsg == kMsgInvalidateComposeCanvas && IsCurrentProcessTopLevelAppWindow(hwnd)) {
        TryAttachEraseBkgndSubclassTreeOnOwningThread(hwnd);
        InvalidateComposeCanvasOnUiThread(hwnd);
        return 0;
    }

    if (uMsg == kMsgRestoreCanvasSize && IsCurrentProcessTopLevelAppWindow(hwnd)) {
        RestoreCanvasSizeOnUiThread(hwnd);
        return 0;
    }

    if (uMsg == WM_ERASEBKGND && !g_restoringForUnload.load(std::memory_order_acquire)) {
        const ModSettings settings = GetSettingsSnapshot();
        if (settings.clearGdiBackground && settings.backdrop != BackdropMode::None) {
            if (IsCurrentProcessTopLevelAppWindow(hwnd)) {
                TryAttachEraseBkgndSubclassTreeOnOwningThread(hwnd);
            }
            HDC hdc = reinterpret_cast<HDC>(wParam);
            RECT rc{};
            if (hdc && GetClientRect(hwnd, &rc)) {
                FillRect(hdc, &rc, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
                return 1;
            }
        }
    }

    // Never swallow WM_PAINT on SunAwtCanvas: OpenJDK AwtCanvas::WmPaint dispatches
    // PaintEvent to SkiaLayer.paint(), driving Skiko/Compose rendering.
    return DefSubclassProc(hwnd, uMsg, wParam, lParam);
}

void TryAttachEraseBkgndSubclassSingleOnOwningThread(HWND hwnd) {
    if (!hwnd || !IsWindow(hwnd) || g_hookDrain.IsUnloading()) {
        return;
    }
    DWORD pid = 0;
    const DWORD tid = GetWindowThreadProcessId(hwnd, &pid);
    if (pid != GetCurrentProcessId() || tid != GetCurrentThreadId()) {
        return;
    }

    if (IsChildCanvasWindow(hwnd)) {
        UpdateCanvasLogicalSize(hwnd);
    }

    {
        SrwExclusiveGuard guard(g_stateLock);
        if (std::find(g_subclassedWindows.begin(), g_subclassedWindows.end(), hwnd) !=
            g_subclassedWindows.end()) {
            return;
        }
    }

    if (SetWindowSubclass(hwnd, EraseBkgndSubclassProc, kEraseBkgndSubclassId, 0)) {
        SrwExclusiveGuard guard(g_stateLock);
        if (std::find(g_subclassedWindows.begin(), g_subclassedWindows.end(), hwnd) ==
            g_subclassedWindows.end()) {
            g_subclassedWindows.push_back(hwnd);
        }
        wchar_t className[64] = {};
        GetClassNameW(hwnd, className, static_cast<int>(std::size(className)));
        ModLog(L"Metrolist DWM Backdrop: Subclassed GDI background for HWND=%p (%s).", hwnd, className);
    }
}

void TryAttachEraseBkgndSubclassTreeOnOwningThread(HWND rootOrChild) {
    if (!rootOrChild || !IsWindow(rootOrChild)) {
        return;
    }
    TryAttachEraseBkgndSubclassSingleOnOwningThread(rootOrChild);
    EnumChildWindows(
        rootOrChild,
        [](HWND child, LPARAM /*lParam*/) -> BOOL {
            TryAttachEraseBkgndSubclassSingleOnOwningThread(child);
            return TRUE;
        },
        0);
}

LRESULT CALLBACK OneShotUiAttachGetMsgProc(int code, WPARAM wParam, LPARAM lParam) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    if (code >= 0) {
        const DWORD tid = GetCurrentThreadId();
        HHOOK hookToRemove = nullptr;
        {
            SrwExclusiveGuard guard(g_stateLock);
            for (auto it = g_pendingUiHooks.begin(); it != g_pendingUiHooks.end(); ++it) {
                if (it->threadId == tid) {
                    hookToRemove = it->hook;
                    g_pendingUiHooks.erase(it);
                    break;
                }
            }
        }
        if (hookToRemove) {
            UnhookWindowsHookEx(hookToRemove);
        }

        if (!g_hookDrain.IsUnloading()) {
            EnumThreadWindows(
                tid,
                [](HWND hwnd, LPARAM /*lParam*/) -> BOOL {
                    if (IsCurrentProcessTopLevelAppWindow(hwnd)) {
                        TryAttachEraseBkgndSubclassTreeOnOwningThread(hwnd);
                    }
                    return TRUE;
                },
                0);
        }
    }
    return CallNextHookEx(nullptr, code, wParam, lParam);
}

void EnsureWindowSubclassed(HWND root) {
    if (!root || !IsWindow(root) || g_hookDrain.IsUnloading()) {
        return;
    }

    if (HWND canvas = FindChildCanvasWindow(root)) {
        UpdateCanvasLogicalSize(canvas);
    }

    DWORD pid = 0;
    const DWORD tid = GetWindowThreadProcessId(root, &pid);
    if (pid != GetCurrentProcessId() || tid == 0) {
        return;
    }
    if (tid == GetCurrentThreadId()) {
        TryAttachEraseBkgndSubclassTreeOnOwningThread(root);
        return;
    }

    bool alreadySubclassed = false;
    bool reservedHookSlot = false;
    {
        SrwExclusiveGuard guard(g_stateLock);
        alreadySubclassed =
            std::find(g_subclassedWindows.begin(), g_subclassedWindows.end(), root) !=
            g_subclassedWindows.end();
        if (!alreadySubclassed && !g_hookDrain.IsUnloading()) {
            bool hookAlreadyPending = false;
            for (const auto& entry : g_pendingUiHooks) {
                if (entry.threadId == tid) {
                    hookAlreadyPending = true;
                    break;
                }
            }
            if (!hookAlreadyPending) {
                g_pendingUiHooks.push_back(PendingThreadHook{tid, nullptr});
                reservedHookSlot = true;
            }
        }
    }

    if (alreadySubclassed) {
        PostMessageW(root, kMsgAttachAndSyncSubclass, 0, 0);
        return;
    }

    if (reservedHookSlot) {
        HHOOK hook = SetWindowsHookExW(WH_GETMESSAGE, OneShotUiAttachGetMsgProc, nullptr, tid);
        bool keepHook = false;
        {
            SrwExclusiveGuard guard(g_stateLock);
            for (auto it = g_pendingUiHooks.begin(); it != g_pendingUiHooks.end(); ++it) {
                if (it->threadId == tid && it->hook == nullptr) {
                    if (hook && !g_hookDrain.IsUnloading()) {
                        it->hook = hook;
                        keepHook = true;
                    } else {
                        g_pendingUiHooks.erase(it);
                    }
                    break;
                }
            }
        }
        if (keepHook) {
            PostMessageW(root, kMsgAttachAndSyncSubclass, 0, 0);
        } else if (hook) {
            UnhookWindowsHookEx(hook);
        }
    }
}

void RequestComposeInvalidation(HWND root) {
    if (!root || !IsWindow(root)) {
        return;
    }
    DWORD pid = 0;
    const DWORD tid = GetWindowThreadProcessId(root, &pid);
    if (pid != GetCurrentProcessId() || tid == 0) {
        return;
    }
    if (tid == GetCurrentThreadId()) {
        InvalidateComposeCanvasOnUiThread(root);
    } else {
        PostMessageW(root, kMsgInvalidateComposeCanvas, 0, 0);
    }
}

// ---------------- DirectComposition Visual Tracking ----------------

void ReleaseTrackedVisualEntry(TrackedVisual& tv, bool clearEffectFirst) {
    if (clearEffectFirst && tv.device && tv.visual) {
        BOOL valid = FALSE;
        if (SUCCEEDED(tv.device->CheckDeviceState(&valid)) && valid) {
            tv.visual->SetEffect(nullptr);
            tv.device->Commit();
        }
    }
    if (tv.effectGroup) {
        tv.effectGroup->Release();
        tv.effectGroup = nullptr;
    }
    if (tv.visual) {
        tv.visual->Release();
        tv.visual = nullptr;
    }
    if (tv.target) {
        tv.target->Release();
        tv.target = nullptr;
    }
    if (tv.device) {
        tv.device->Release();
        tv.device = nullptr;
    }
}

void ApplyOpacityToTrackedVisualLocked(TrackedVisual& tv, const ModSettings& settings) {
    if (!tv.device || !tv.visual) {
        return;
    }
    BOOL valid = FALSE;
    if (FAILED(tv.device->CheckDeviceState(&valid)) || !valid) {
        return;
    }

    const bool useWholeWindowOpacity =
        settings.backdrop != BackdropMode::None &&
        settings.opacityPercent < 100 &&
        (settings.opacityMode == OpacityMode::WholeWindow ||
         !g_skiaHooksActive.load(std::memory_order_acquire));

    if (!useWholeWindowOpacity) {
        tv.visual->SetEffect(nullptr);
        tv.device->Commit();
        return;
    }

    if (!tv.effectGroup) {
        if (FAILED(tv.device->CreateEffectGroup(&tv.effectGroup)) || !tv.effectGroup) {
            tv.device->Commit();
            return;
        }
    }

    const int clamped = std::clamp(settings.opacityPercent, 10, 100);
    const float opacity = static_cast<float>(clamped) / 100.0f;
    tv.effectGroup->SetOpacity(opacity);
    tv.visual->SetEffect(tv.effectGroup);
    tv.device->Commit();
}

void PruneDeadVisualsLocked(HWND replaceHwnd) {
    g_trackedVisuals.erase(
        std::remove_if(
            g_trackedVisuals.begin(),
            g_trackedVisuals.end(),
            [replaceHwnd](TrackedVisual& existing) {
                BOOL valid = FALSE;
                const bool deadDevice =
                    !existing.device ||
                    FAILED(existing.device->CheckDeviceState(&valid)) ||
                    !valid;
                const bool deadWindow = existing.hwnd && !IsWindow(existing.hwnd);
                const bool replacing = replaceHwnd && existing.hwnd == replaceHwnd;
                if (deadDevice || deadWindow || replacing) {
                    ReleaseTrackedVisualEntry(existing, false);
                    return true;
                }
                return false;
            }),
        g_trackedVisuals.end());
}

// ---------------- Skia Background-Only Hooks ----------------

bool IsNeutralSurfaceColor(uint32_t argb) {
    const uint32_t a = (argb >> 24) & 0xFFu;
    if (a < 245u) {
        return false;
    }
    const int r = static_cast<int>((argb >> 16) & 0xFFu);
    const int g = static_cast<int>((argb >> 8) & 0xFFu);
    const int b = static_cast<int>(argb & 0xFFu);
    const int maxC = std::max({r, g, b});
    const int minC = std::min({r, g, b});
    return (maxC - minC) <= 44;
}

bool IsLargeBackgroundShape(float left, float top, float right, float bottom) {
    const float w = (right > left) ? (right - left) : (left - right);
    const float h = (bottom > top) ? (bottom - top) : (top - bottom);
    return (w >= 260.0f && h >= 140.0f) ||
           (w >= 500.0f && h >= 44.0f) ||
           (h >= 300.0f && w >= 56.0f);
}

bool IsFullWindowShape(float left, float top, float right, float bottom) {
    const float w = (right > left) ? (right - left) : (left - right);
    const float h = (bottom > top) ? (bottom - top) : (top - bottom);
    const int lw = g_canvasLogicalWidth.load(std::memory_order_acquire);
    const int lh = g_canvasLogicalHeight.load(std::memory_order_acquire);
    if (lw > 200 && lh > 200) {
        return w >= static_cast<float>(lw) * 0.80f && h >= static_cast<float>(lh) * 0.80f;
    }
    return w >= 700.0f && h >= 500.0f;
}

bool PaintHasShader(int64_t paintPtr) {
    SrwExclusiveGuard guard(g_shaderSetLock);
    return g_paintsWithShader.find(paintPtr) != g_paintsWithShader.end();
}

enum class BackgroundDrawAction {
    PassThrough,
    SkipDraw,
    ModifyAlpha,
    ReplaceWithAlpha,  // SkBlendMode::kSrc — replaces covered UI (e.g. Home behind expanded player)
    ClearDest,         // SkBlendMode::kClear — clears covered UI to pure glass at 0% opacity
};

BackgroundDrawAction EvaluateBackgroundDraw(
    void* env,
    void* cls,
    int64_t paintPtr,
    bool isRRect,
    bool isFullWindow,
    const ModSettings& settings,
    uint32_t* outOriginalArgb,
    uint32_t* outNewArgb) {
    if (!paintPtr || !g_skiaPaintGetColor || !g_skiaPaintSetColor || !g_skiaPaintGetMode) {
        return BackgroundDrawAction::PassThrough;
    }
    if (settings.backdrop == BackdropMode::None ||
        settings.opacityMode != OpacityMode::BackgroundOnly ||
        settings.opacityPercent >= 100) {
        return BackgroundDrawAction::PassThrough;
    }
    if (g_skiaPaintGetMode(env, cls, paintPtr) != 0) {
        return BackgroundDrawAction::PassThrough;
    }

    const uint32_t argb = static_cast<uint32_t>(g_skiaPaintGetColor(env, cls, paintPtr));
    const bool hasShader = PaintHasShader(paintPtr);
    const bool canReplaceBlend = (g_skiaPaintGetBlendMode != nullptr && g_skiaPaintSetBlendMode != nullptr);

    if (hasShader) {
        if (!settings.transparentPlayerBackground || !isFullWindow || ((argb >> 24) & 0xFFu) < 245u) {
            return BackgroundDrawAction::PassThrough;
        }
        if (!canReplaceBlend) {
            return BackgroundDrawAction::PassThrough;
        }
        if (settings.opacityPercent <= 0) {
            return BackgroundDrawAction::ClearDest;
        }
        const uint32_t newAlpha = static_cast<uint32_t>((settings.opacityPercent * 255 + 50) / 100);
        *outOriginalArgb = argb;
        *outNewArgb = (newAlpha << 24) | (argb & 0x00FFFFFFu);
        return BackgroundDrawAction::ReplaceWithAlpha;
    }

    if (!IsNeutralSurfaceColor(argb)) {
        return BackgroundDrawAction::PassThrough;
    }

    int targetPercent = settings.opacityPercent;
    if (isRRect && !isFullWindow) {
        if (settings.innerSurfaceMode == InnerSurfaceMode::Remove) {
            return BackgroundDrawAction::SkipDraw;
        }
        if (settings.innerSurfaceMode == InnerSurfaceMode::Subtle) {
            targetPercent = settings.opacityPercent / 2;
        }
    }

    if (targetPercent <= 0) {
        return (isFullWindow && canReplaceBlend)
            ? BackgroundDrawAction::ClearDest
            : BackgroundDrawAction::SkipDraw;
    }

    const uint32_t newAlpha = static_cast<uint32_t>((targetPercent * 255 + 50) / 100);
    *outOriginalArgb = argb;
    *outNewArgb = (newAlpha << 24) | (argb & 0x00FFFFFFu);
    return (isFullWindow && canReplaceBlend)
        ? BackgroundDrawAction::ReplaceWithAlpha
        : BackgroundDrawAction::ModifyAlpha;
}

void WINAPI SkiaCanvasClear_Hook(void* env, void* cls, int64_t canvasPtr, int32_t color) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    if (!g_hookDrain.IsUnloading() && !g_restoringForUnload.load(std::memory_order_acquire)) {
        const ModSettings settings = GetSettingsSnapshot();
        if (settings.backdrop != BackdropMode::None &&
            settings.opacityMode == OpacityMode::BackgroundOnly &&
            settings.opacityPercent < 100) {
            g_origSkiaClear(env, cls, canvasPtr, 0);
            return;
        }
    }
    g_origSkiaClear(env, cls, canvasPtr, color);
}

struct ScopedSkiaPaintGuard {
    void* env;
    void* cls;
    int64_t paintPtr;
    bool restoreColor = false;
    bool restoreBlendMode = false;
    uint32_t origColor = 0;
    int32_t origMode = 0;

    ScopedSkiaPaintGuard(void* e, void* c, int64_t p,
                         BackgroundDrawAction action, uint32_t origArgb, uint32_t newArgb)
        : env(e), cls(c), paintPtr(p) {
        if (action == BackgroundDrawAction::ClearDest) {
            origMode = g_skiaPaintGetBlendMode(env, cls, paintPtr);
            restoreBlendMode = true;
            g_skiaPaintSetBlendMode(env, cls, paintPtr, kSkBlendModeClear);
        } else if (action == BackgroundDrawAction::ReplaceWithAlpha) {
            origMode = g_skiaPaintGetBlendMode(env, cls, paintPtr);
            restoreBlendMode = true;
            g_skiaPaintSetBlendMode(env, cls, paintPtr, kSkBlendModeSrc);
            origColor = origArgb;
            restoreColor = true;
            g_skiaPaintSetColor(env, cls, paintPtr, static_cast<int32_t>(newArgb));
        } else if (action == BackgroundDrawAction::ModifyAlpha) {
            origColor = origArgb;
            restoreColor = true;
            g_skiaPaintSetColor(env, cls, paintPtr, static_cast<int32_t>(newArgb));
        }
    }

    ~ScopedSkiaPaintGuard() {
        if (restoreColor) {
            g_skiaPaintSetColor(env, cls, paintPtr, static_cast<int32_t>(origColor));
        }
        if (restoreBlendMode) {
            g_skiaPaintSetBlendMode(env, cls, paintPtr, origMode);
        }
    }

    ScopedSkiaPaintGuard(const ScopedSkiaPaintGuard&) = delete;
    ScopedSkiaPaintGuard& operator=(const ScopedSkiaPaintGuard&) = delete;
};

void WINAPI SkiaCanvasDrawRect_Hook(
    void* env,
    void* cls,
    int64_t canvasPtr,
    float left,
    float top,
    float right,
    float bottom,
    int64_t paintPtr) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    if (!g_hookDrain.IsUnloading() && !g_restoringForUnload.load(std::memory_order_acquire) &&
        IsLargeBackgroundShape(left, top, right, bottom)) {
        const ModSettings settings = GetSettingsSnapshot();
        const bool isFull = IsFullWindowShape(left, top, right, bottom);
        uint32_t origArgb = 0;
        uint32_t newArgb = 0;
        const BackgroundDrawAction action = EvaluateBackgroundDraw(
            env, cls, paintPtr, false, isFull, settings, &origArgb, &newArgb);
        if (action == BackgroundDrawAction::SkipDraw) {
            return;
        }
        if (action == BackgroundDrawAction::ClearDest ||
            action == BackgroundDrawAction::ReplaceWithAlpha ||
            action == BackgroundDrawAction::ModifyAlpha) {
            ScopedSkiaPaintGuard paintGuard(env, cls, paintPtr, action, origArgb, newArgb);
            g_origSkiaDrawRect(env, cls, canvasPtr, left, top, right, bottom, paintPtr);
            return;
        }
    }
    g_origSkiaDrawRect(env, cls, canvasPtr, left, top, right, bottom, paintPtr);
}

void WINAPI SkiaCanvasDrawRRect_Hook(
    void* env,
    void* cls,
    int64_t canvasPtr,
    float left,
    float top,
    float right,
    float bottom,
    void* jradii,
    int32_t jradiiSize,
    int64_t paintPtr) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    if (!g_hookDrain.IsUnloading() && !g_restoringForUnload.load(std::memory_order_acquire) &&
        IsLargeBackgroundShape(left, top, right, bottom)) {
        const ModSettings settings = GetSettingsSnapshot();
        const bool isFull = IsFullWindowShape(left, top, right, bottom);
        uint32_t origArgb = 0;
        uint32_t newArgb = 0;
        const BackgroundDrawAction action = EvaluateBackgroundDraw(
            env, cls, paintPtr, true, isFull, settings, &origArgb, &newArgb);
        if (action == BackgroundDrawAction::SkipDraw) {
            return;
        }
        if (action == BackgroundDrawAction::ClearDest ||
            action == BackgroundDrawAction::ReplaceWithAlpha ||
            action == BackgroundDrawAction::ModifyAlpha) {
            ScopedSkiaPaintGuard paintGuard(env, cls, paintPtr, action, origArgb, newArgb);
            g_origSkiaDrawRRect(env, cls, canvasPtr, left, top, right, bottom, jradii, jradiiSize, paintPtr);
            return;
        }
    }
    g_origSkiaDrawRRect(env, cls, canvasPtr, left, top, right, bottom, jradii, jradiiSize, paintPtr);
}

void WINAPI SkiaCanvasDrawPaint_Hook(void* env, void* cls, int64_t canvasPtr, int64_t paintPtr) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    if (!g_hookDrain.IsUnloading() && !g_restoringForUnload.load(std::memory_order_acquire)) {
        const ModSettings settings = GetSettingsSnapshot();
        uint32_t origArgb = 0;
        uint32_t newArgb = 0;
        const BackgroundDrawAction action = EvaluateBackgroundDraw(
            env, cls, paintPtr, false, true, settings, &origArgb, &newArgb);
        if (action == BackgroundDrawAction::SkipDraw) {
            return;
        }
        if (action == BackgroundDrawAction::ClearDest ||
            action == BackgroundDrawAction::ReplaceWithAlpha ||
            action == BackgroundDrawAction::ModifyAlpha) {
            ScopedSkiaPaintGuard paintGuard(env, cls, paintPtr, action, origArgb, newArgb);
            g_origSkiaDrawPaint(env, cls, canvasPtr, paintPtr);
            return;
        }
    }
    g_origSkiaDrawPaint(env, cls, canvasPtr, paintPtr);
}

void WINAPI SkiaPaintSetShader_Hook(void* env, void* cls, int64_t paintPtr, int64_t shaderPtr) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    if (!g_hookDrain.IsUnloading() && paintPtr) {
        SrwExclusiveGuard lock(g_shaderSetLock);
        if (shaderPtr) {
            g_paintsWithShader.insert(paintPtr);
        } else {
            g_paintsWithShader.erase(paintPtr);
        }
    }
    g_origSkiaPaintSetShader(env, cls, paintPtr, shaderPtr);
}

void WINAPI SkiaPaintReset_Hook(void* env, void* cls, int64_t paintPtr) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    if (!g_hookDrain.IsUnloading() && paintPtr) {
        SrwExclusiveGuard lock(g_shaderSetLock);
        g_paintsWithShader.erase(paintPtr);
    }
    g_origSkiaPaintReset(env, cls, paintPtr);
}

int64_t WINAPI SkiaPaintMakeClone_Hook(void* env, void* cls, int64_t paintPtr) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    const int64_t clonedPtr = g_origSkiaPaintMakeClone(env, cls, paintPtr);
    if (!g_hookDrain.IsUnloading() && paintPtr && clonedPtr) {
        SrwExclusiveGuard lock(g_shaderSetLock);
        if (g_paintsWithShader.find(paintPtr) != g_paintsWithShader.end()) {
            g_paintsWithShader.insert(clonedPtr);
        }
    }
    return clonedPtr;
}

void SkiaPaintDelete_Hook(void* paintPtr) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    if (!g_hookDrain.IsUnloading() && paintPtr) {
        SrwExclusiveGuard lock(g_shaderSetLock);
        g_paintsWithShader.erase(reinterpret_cast<int64_t>(paintPtr));
    }
    g_origSkiaPaintDelete(paintPtr);
}

HMODULE FindLoadedSkikoModule() {
    if (HMODULE direct = GetModuleHandleW(L"skiko-windows-x64.dll")) {
        return direct;
    }
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
    if (snap == INVALID_HANDLE_VALUE) {
        return nullptr;
    }
    HMODULE found = nullptr;
    MODULEENTRY32W me{};
    me.dwSize = sizeof(me);
    if (Module32FirstW(snap, &me)) {
        do {
            std::wstring lowerName(me.szModule);
            for (auto& ch : lowerName) {
                ch = static_cast<wchar_t>(std::towlower(ch));
            }
            if (lowerName.find(L"skiko") != std::wstring::npos &&
                lowerName.ends_with(L".dll")) {
                found = me.hModule;
                break;
            }
        } while (Module32NextW(snap, &me));
    }
    CloseHandle(snap);
    return found;
}

void TryInitSkiaHooks(bool applyImmediately) {
    if (g_skiaHooksActive.load(std::memory_order_acquire) ||
        g_hookDrain.IsUnloading()) {
        return;
    }

    std::vector<void*> registeredHooks;
    HMODULE hSkiko = nullptr;
    bool makeCloneHooked = false;
    bool finalizerHooked = false;

    auto rollbackHooks = [&](bool needApply) {
        if (registeredHooks.empty()) {
            return;
        }
        for (void* target : registeredHooks) {
            Wh_RemoveFunctionHook(target);
        }
        registeredHooks.clear();
        if (needApply) {
            Wh_ApplyHookOperations();
        }
    };

    {
        SrwExclusiveGuard initLock(g_skiaInitLock);
        if (g_skiaHooksActive.load(std::memory_order_acquire) ||
            g_skiaHooksAttempted.load(std::memory_order_acquire) ||
            g_hookDrain.IsUnloading()) {
            return;
        }

        hSkiko = FindLoadedSkikoModule();
        if (!hSkiko) {
            return;
        }
        g_skiaHooksAttempted.store(true, std::memory_order_release);

        void* pClear = reinterpret_cast<void*>(GetProcAddress(hSkiko, "Java_org_jetbrains_skia_CanvasKt__1nClear"));
        void* pDrawRect = reinterpret_cast<void*>(GetProcAddress(hSkiko, "Java_org_jetbrains_skia_CanvasKt__1nDrawRect"));
        void* pDrawRRect = reinterpret_cast<void*>(GetProcAddress(hSkiko, "Java_org_jetbrains_skia_CanvasKt__1nDrawRRect"));
        void* pDrawPaint = reinterpret_cast<void*>(GetProcAddress(hSkiko, "Java_org_jetbrains_skia_CanvasKt__1nDrawPaint"));
        void* pSetShader = reinterpret_cast<void*>(GetProcAddress(hSkiko, "Java_org_jetbrains_skia_PaintKt__1nSetShader"));
        void* pReset = reinterpret_cast<void*>(GetProcAddress(hSkiko, "Java_org_jetbrains_skia_PaintKt_Paint_1nReset"));

        g_skiaPaintGetColor = GetProcAddressAs<SkiaPaintGetColor_t>(hSkiko, "Java_org_jetbrains_skia_PaintKt_Paint_1nGetColor");
        g_skiaPaintSetColor = GetProcAddressAs<SkiaPaintSetColor_t>(hSkiko, "Java_org_jetbrains_skia_PaintKt__1nSetColor");
        g_skiaPaintGetMode = GetProcAddressAs<SkiaPaintGetMode_t>(hSkiko, "Java_org_jetbrains_skia_PaintKt__1nGetMode");
        g_skiaPaintGetBlendMode = GetProcAddressAs<SkiaPaintGetBlendMode_t>(hSkiko, "Java_org_jetbrains_skia_PaintKt__1nGetBlendMode");
        if (!g_skiaPaintGetBlendMode) {
            g_skiaPaintGetBlendMode = GetProcAddressAs<SkiaPaintGetBlendMode_t>(hSkiko, "Java_org_jetbrains_skia_PaintKt_Paint_1nGetBlendMode");
        }
        g_skiaPaintSetBlendMode = GetProcAddressAs<SkiaPaintSetBlendMode_t>(hSkiko, "Java_org_jetbrains_skia_PaintKt__1nSetBlendMode");
        if (!g_skiaPaintSetBlendMode) {
            g_skiaPaintSetBlendMode = GetProcAddressAs<SkiaPaintSetBlendMode_t>(hSkiko, "Java_org_jetbrains_skia_PaintKt_Paint_1nSetBlendMode");
        }

        if (!pClear || !pDrawRect || !pDrawRRect || !pDrawPaint ||
            !pSetShader || !pReset ||
            !g_skiaPaintGetColor || !g_skiaPaintSetColor || !g_skiaPaintGetMode) {
            ModLog(L"Metrolist DWM Backdrop: Skiko module found (%p) but some JNI exports were missing; falling back to whole-window opacity.",
                   hSkiko);
            return;
        }

        auto registerHook = [&](void* target, void* hook, void** orig) -> bool {
            if (!Wh_SetFunctionHook(target, hook, orig)) {
                return false;
            }
            registeredHooks.push_back(target);
            return true;
        };

        const bool ok =
            registerHook(pClear, reinterpret_cast<void*>(SkiaCanvasClear_Hook), reinterpret_cast<void**>(&g_origSkiaClear)) &&
            registerHook(pDrawRect, reinterpret_cast<void*>(SkiaCanvasDrawRect_Hook), reinterpret_cast<void**>(&g_origSkiaDrawRect)) &&
            registerHook(pDrawRRect, reinterpret_cast<void*>(SkiaCanvasDrawRRect_Hook), reinterpret_cast<void**>(&g_origSkiaDrawRRect)) &&
            registerHook(pDrawPaint, reinterpret_cast<void*>(SkiaCanvasDrawPaint_Hook), reinterpret_cast<void**>(&g_origSkiaDrawPaint)) &&
            registerHook(pSetShader, reinterpret_cast<void*>(SkiaPaintSetShader_Hook), reinterpret_cast<void**>(&g_origSkiaPaintSetShader)) &&
            registerHook(pReset, reinterpret_cast<void*>(SkiaPaintReset_Hook), reinterpret_cast<void**>(&g_origSkiaPaintReset));

        if (!ok) {
            rollbackHooks(false);
            ModLog(L"Metrolist DWM Backdrop: Failed to register Skiko JNI hooks; rolled back partial hooks.");
            return;
        }

        // Best-effort hook for Paint.makeClone so cloned shader paints are also tracked.
        void* pMakeClone = reinterpret_cast<void*>(
            GetProcAddress(hSkiko, "Java_org_jetbrains_skia_PaintKt__1nMakeClone"));
        if (!pMakeClone) {
            pMakeClone = reinterpret_cast<void*>(
                GetProcAddress(hSkiko, "Java_org_jetbrains_skia_PaintKt_Paint_1nMakeClone"));
        }
        if (pMakeClone) {
            makeCloneHooked = registerHook(
                pMakeClone,
                reinterpret_cast<void*>(SkiaPaintMakeClone_Hook),
                reinterpret_cast<void**>(&g_origSkiaPaintMakeClone));
        }

        // Hook Skiko's native Paint finalizer so g_paintsWithShader evicts destroyed SkPaint* entries cleanly.
        auto getFinalizer = GetProcAddressAs<SkiaPaintGetFinalizer_t>(
            hSkiko, "Java_org_jetbrains_skia_PaintKt_Paint_1nGetFinalizer");
        if (!getFinalizer) {
            getFinalizer = GetProcAddressAs<SkiaPaintGetFinalizer_t>(
                hSkiko, "Java_org_jetbrains_skia_PaintKt__1nGetFinalizer");
        }
        if (getFinalizer) {
            const int64_t finalizerAddr = getFinalizer(nullptr, nullptr);
            if (finalizerAddr != 0) {
                finalizerHooked = registerHook(
                    reinterpret_cast<void*>(finalizerAddr),
                    reinterpret_cast<void*>(SkiaPaintDelete_Hook),
                    reinterpret_cast<void**>(&g_origSkiaPaintDelete));
            }
        }
    }

    // Apply outside g_skiaInitLock so unload cannot lock-order invert.
    if (applyImmediately && !Wh_ApplyHookOperations()) {
        rollbackHooks(false);
        ModLog(L"Metrolist DWM Backdrop: Wh_ApplyHookOperations failed for Skiko JNI hooks.");
        return;
    }

    g_skiaHooksActive.store(true, std::memory_order_release);
    ModLog(
        L"Metrolist DWM Backdrop: Skia background-only JNI hooks active on module %p (blendMode=%d, makeClone=%d, finalizer=%d).",
        hSkiko,
        (g_skiaPaintGetBlendMode && g_skiaPaintSetBlendMode) ? 1 : 0,
        makeCloneHooked ? 1 : 0,
        finalizerHooked ? 1 : 0);
}

DWORD WINAPI DeferredSkiaHooksInitWorkItem(LPVOID /*param*/) {
    struct Guard {
        ~Guard() {
            g_skiaInitQueued.store(false, std::memory_order_release);
            g_skiaInitInFlight.fetch_sub(1, std::memory_order_acq_rel);
        }
    } guard;
    if (!g_hookDrain.IsUnloading()) {
        TryInitSkiaHooks(true);
    }
    return 0;
}

void QueueDeferredSkiaHooksInit() {
    if (g_skiaHooksActive.load(std::memory_order_acquire) ||
        g_skiaHooksAttempted.load(std::memory_order_acquire) ||
        g_hookDrain.IsUnloading()) {
        return;
    }
    if (g_skiaInitQueued.exchange(true, std::memory_order_acq_rel)) {
        return;
    }
    g_skiaInitInFlight.fetch_add(1, std::memory_order_acq_rel);
    if (g_hookDrain.IsUnloading()) {
        g_skiaInitQueued.store(false, std::memory_order_release);
        g_skiaInitInFlight.fetch_sub(1, std::memory_order_acq_rel);
        return;
    }
    if (!QueueUserWorkItem(DeferredSkiaHooksInitWorkItem, nullptr, WT_EXECUTEDEFAULT)) {
        g_skiaInitQueued.store(false, std::memory_order_release);
        g_skiaInitInFlight.fetch_sub(1, std::memory_order_acq_rel);
    }
}

void RefreshAllVisualsAndWindows(bool restoring, bool triggerRedraw = true) {
    if (!restoring) {
        TryInitSkiaHooks(true);
    }

    const ModSettings settings = GetSettingsSnapshot();

    size_t visualCount = 0;
    {
        SrwExclusiveGuard guard(g_stateLock);
        PruneDeadVisualsLocked(nullptr);
        for (auto& tv : g_trackedVisuals) {
            if (!tv.device || !tv.visual) {
                continue;
            }
            if (restoring) {
                tv.visual->SetEffect(nullptr);
                tv.device->Commit();
            } else {
                ApplyOpacityToTrackedVisualLocked(tv, settings);
            }
            ++visualCount;
        }
    }

    struct EnumCtx {
        ModSettings settings;
        bool restoring;
        bool triggerRedraw;
        size_t windowCount;
    } ctx{settings, restoring, triggerRedraw, 0};

    EnumWindows(
        [](HWND hwnd, LPARAM lParam) -> BOOL {
            auto* c = reinterpret_cast<EnumCtx*>(lParam);
            if (IsCurrentProcessTopLevelAppWindow(hwnd)) {
                ++c->windowCount;
                if (c->restoring) {
                    RestoreWindowBackdrop(hwnd);
                    if (c->triggerRedraw) {
                        RequestComposeInvalidation(hwnd);
                    }
                } else {
                    ApplyBackdropToWindow(hwnd, c->settings);
                    SetWindowPos(
                        hwnd,
                        nullptr,
                        0,
                        0,
                        0,
                        0,
                        SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
                    EnsureWindowSubclassed(hwnd);
                    if (c->triggerRedraw) {
                        RequestComposeInvalidation(hwnd);
                    }
                }
            }
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&ctx));

    if (!restoring && ctx.windowCount > 0 && visualCount == 0 &&
        !g_loggedNoVisualWarning.exchange(true, std::memory_order_acq_rel)) {
        ModLog(L"Metrolist DWM Backdrop: Found %u window(s) but 0 tracked DirectComposition visuals. "
               L"Restart Metrolist.exe once if you want Whole window mode to track visuals.",
               static_cast<unsigned int>(ctx.windowCount));
    }
}

// ---------------- Win32 / DXGI Hooks ----------------

HRESULT WINAPI DwmSetWindowAttribute_Hook(
    HWND hwnd,
    DWORD dwAttribute,
    LPCVOID pvAttribute,
    DWORD cbAttribute) {
    wh_common::ActiveHookGuard guard(g_hookDrain);

    if (t_inInternalDwmCall || g_hookDrain.IsUnloading()) {
        return g_origDwmSetWindowAttribute(hwnd, dwAttribute, pvAttribute, cbAttribute);
    }

    if (IsCurrentProcessTopLevelAppWindow(hwnd)) {
        const ModSettings settings = GetSettingsSnapshot();
        EnsureWindowSubclassed(hwnd);

        if (dwAttribute == kDwmwaSystemBackdropType && settings.backdrop != BackdropMode::None) {
            ApplyBackdropToWindow(hwnd, settings);
            return S_OK;
        }
        if (dwAttribute == kDwmwaUseImmersiveDarkMode &&
            settings.darkMode != DarkModeOverride::System) {
            const BOOL useDark = (settings.darkMode == DarkModeOverride::Dark) ? TRUE : FALSE;
            return CallOrigDwmSetWindowAttribute(hwnd, dwAttribute, &useDark, sizeof(useDark));
        }
    }

    return g_origDwmSetWindowAttribute(hwnd, dwAttribute, pvAttribute, cbAttribute);
}

HRESULT WINAPI DwmExtendFrameIntoClientArea_Hook(HWND hwnd, const MARGINS* pMarInset) {
    wh_common::ActiveHookGuard guard(g_hookDrain);

    if (t_inInternalDwmCall || g_hookDrain.IsUnloading()) {
        return g_origDwmExtendFrameIntoClientArea(hwnd, pMarInset);
    }

    if (IsCurrentProcessTopLevelAppWindow(hwnd)) {
        const ModSettings settings = GetSettingsSnapshot();
        EnsureWindowSubclassed(hwnd);

        if (settings.backdrop != BackdropMode::None && settings.extendFrame) {
            ApplyBackdropToWindow(hwnd, settings);
            return S_OK;
        }
    }

    return g_origDwmExtendFrameIntoClientArea(hwnd, pMarInset);
}

HRESULT WINAPI DwmEnableBlurBehindWindow_Hook(HWND hwnd, const DWM_BLURBEHIND* pBlurBehind) {
    wh_common::ActiveHookGuard guard(g_hookDrain);

    if (t_inInternalDwmCall || g_hookDrain.IsUnloading()) {
        return g_origDwmEnableBlurBehindWindow(hwnd, pBlurBehind);
    }

    if (IsCurrentProcessTopLevelAppWindow(hwnd)) {
        const ModSettings settings = GetSettingsSnapshot();
        EnsureWindowSubclassed(hwnd);
        if (settings.backdrop != BackdropMode::None) {
            ApplyBackdropToWindow(hwnd, settings);
            return S_OK;
        }
    }

    return g_origDwmEnableBlurBehindWindow(hwnd, pBlurBehind);
}

HRESULT STDMETHODCALLTYPE DxgiCreateSwapChainForHwnd_Hook(
    IDXGIFactory2* self,
    IUnknown* pDevice,
    HWND hWnd,
    const DXGI_SWAP_CHAIN_DESC1* pDesc,
    const DXGI_SWAP_CHAIN_FULLSCREEN_DESC* pFullscreenDesc,
    IDXGIOutput* pRestrictToOutput,
    IDXGISwapChain1** ppSwapChain) {
    wh_common::ActiveHookGuard guard(g_hookDrain);

    const bool isWindowed = !pFullscreenDesc || pFullscreenDesc->Windowed != FALSE;
    DWORD pid = 0;
    if (hWnd) {
        GetWindowThreadProcessId(hWnd, &pid);
    }

    if (!g_hookDrain.IsUnloading() &&
        g_dcompCreateDevice &&
        self && pDevice && pDesc && ppSwapChain &&
        hWnd && IsWindow(hWnd) && pid == GetCurrentProcessId() &&
        isWindowed) {
        QueueDeferredSkiaHooksInit();
        UpdateCanvasLogicalSize(hWnd);
        const ModSettings settings = GetSettingsSnapshot();

        DXGI_SWAP_CHAIN_DESC1 compDesc = *pDesc;
        if (compDesc.Width == 0 || compDesc.Height == 0) {
            RECT rc{};
            if (GetClientRect(hWnd, &rc)) {
                if (compDesc.Width == 0) {
                    compDesc.Width = static_cast<UINT>(std::max<LONG>(1, rc.right - rc.left));
                }
                if (compDesc.Height == 0) {
                    compDesc.Height = static_cast<UINT>(std::max<LONG>(1, rc.bottom - rc.top));
                }
            } else {
                if (compDesc.Width == 0) {
                    compDesc.Width = 1;
                }
                if (compDesc.Height == 0) {
                    compDesc.Height = 1;
                }
            }
        }
        compDesc.Scaling = DXGI_SCALING_STRETCH;
        compDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
        compDesc.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
        if (compDesc.BufferCount < 2) {
            compDesc.BufferCount = 2;
        }
        compDesc.Flags &= ~static_cast<UINT>(DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH);

        IDXGISwapChain1* compSwapChain = nullptr;
        HRESULT hr = self->CreateSwapChainForComposition(
            pDevice, &compDesc, pRestrictToOutput, &compSwapChain);
        if (SUCCEEDED(hr) && compSwapChain) {
            IDCompositionDevice* dcDevice = nullptr;
            IDCompositionTarget* dcTarget = nullptr;
            IDCompositionVisual* dcVisual = nullptr;

            // Release any prior DComp target for hWnd before creating a new one to avoid
            // DCOMPOSITION_ERROR_WINDOW_ALREADY_COMPOSED on swapchain recreation.
            {
                SrwExclusiveGuard lock(g_stateLock);
                PruneDeadVisualsLocked(hWnd);
            }

            hr = g_dcompCreateDevice(
                nullptr, __uuidof(IDCompositionDevice), reinterpret_cast<void**>(&dcDevice));
            if (SUCCEEDED(hr) && dcDevice) {
                hr = dcDevice->CreateTargetForHwnd(hWnd, TRUE, &dcTarget);
            }
            if (SUCCEEDED(hr) && dcTarget) {
                hr = dcDevice->CreateVisual(&dcVisual);
            }
            if (SUCCEEDED(hr) && dcVisual) {
                hr = dcVisual->SetContent(compSwapChain);
            }
            if (SUCCEEDED(hr)) {
                hr = dcTarget->SetRoot(dcVisual);
            }
            if (SUCCEEDED(hr)) {
                TrackedVisual tv{};
                tv.hwnd = hWnd;
                tv.device = dcDevice;
                tv.target = dcTarget;
                tv.visual = dcVisual;

                {
                    SrwExclusiveGuard lock(g_stateLock);
                    ApplyOpacityToTrackedVisualLocked(tv, settings);
                    g_trackedVisuals.push_back(tv);
                }

                HWND root = GetAncestor(hWnd, GA_ROOT);
                if (root && IsCurrentProcessTopLevelAppWindow(root)) {
                    ApplyBackdropToWindow(root, settings);
                    SetWindowPos(
                        root,
                        nullptr,
                        0,
                        0,
                        0,
                        0,
                        SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
                    EnsureWindowSubclassed(root);
                } else {
                    EnsureWindowSubclassed(hWnd);
                }

                *ppSwapChain = compSwapChain;
                ModLog(L"Metrolist DWM Backdrop: Upgraded CreateSwapChainForHwnd(hwnd=%p, root=%p, %ux%u) -> DirectComposition (skiaBgHooks=%d).",
                       hWnd,
                       root,
                       compDesc.Width,
                       compDesc.Height,
                       g_skiaHooksActive.load(std::memory_order_acquire) ? 1 : 0);
                return S_OK;
            }

            ModLog(L"Metrolist DWM Backdrop: DirectComposition bind failed (0x%08X); falling back to CreateSwapChainForHwnd.",
                   static_cast<unsigned int>(hr));
            if (dcVisual) dcVisual->Release();
            if (dcTarget) dcTarget->Release();
            if (dcDevice) dcDevice->Release();
            compSwapChain->Release();
        } else {
            ModLog(L"Metrolist DWM Backdrop: CreateSwapChainForComposition failed (0x%08X); falling back to CreateSwapChainForHwnd.",
                   static_cast<unsigned int>(hr));
        }
    }

    return g_origDxgiCreateSwapChainForHwnd(
        self, pDevice, hWnd, pDesc, pFullscreenDesc, pRestrictToOutput, ppSwapChain);
}

bool InitDirectCompositionFactory() {
    HMODULE hDcomp = GetModuleHandleW(L"dcomp.dll");
    if (!hDcomp) {
        hDcomp = LoadLibraryExW(L"dcomp.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        g_loadedDcomp = hDcomp;
    }
    if (!hDcomp) {
        ModLog(L"Metrolist DWM Backdrop: dcomp.dll is unavailable.");
        return false;
    }

    g_dcompCreateDevice = GetProcAddressAs<DCompositionCreateDevice_t>(hDcomp, "DCompositionCreateDevice");
    if (!g_dcompCreateDevice) {
        ModLog(L"Metrolist DWM Backdrop: DCompositionCreateDevice export not found.");
        return false;
    }
    return true;
}

bool InitDxgiSwapChainHook() {
    HMODULE hDxgi = GetModuleHandleW(L"dxgi.dll");
    if (!hDxgi) {
        hDxgi = LoadLibraryExW(L"dxgi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        g_loadedDxgi = hDxgi;
    }
    if (!hDxgi) {
        ModLog(L"Metrolist DWM Backdrop: dxgi.dll is unavailable; skipping CreateSwapChainForHwnd hook.");
        return false;
    }

    auto createFactory1 = GetProcAddressAs<CreateDXGIFactory1_t>(hDxgi, "CreateDXGIFactory1");
    if (!createFactory1) {
        ModLog(L"Metrolist DWM Backdrop: CreateDXGIFactory1 export not found.");
        return false;
    }

    IDXGIFactory2* probeFactory = nullptr;
    const HRESULT hr = createFactory1(__uuidof(IDXGIFactory2), reinterpret_cast<void**>(&probeFactory));
    if (FAILED(hr) || !probeFactory) {
        ModLog(L"Metrolist DWM Backdrop: CreateDXGIFactory1 probe failed (0x%08X).",
               static_cast<unsigned int>(hr));
        return false;
    }

    void** vtbl = *reinterpret_cast<void***>(probeFactory);
    void* pCreateSwapChainForHwnd = vtbl[kDxgiFactory2VtblCreateSwapChainForHwnd];
    probeFactory->Release();

    const bool ok = Wh_SetFunctionHook(
        pCreateSwapChainForHwnd,
        reinterpret_cast<void*>(DxgiCreateSwapChainForHwnd_Hook),
        reinterpret_cast<void**>(&g_origDxgiCreateSwapChainForHwnd)) != FALSE;
    ModLog(L"Metrolist DWM Backdrop: DXGI CreateSwapChainForHwnd hook registered (%d).", ok ? 1 : 0);
    return ok;
}

void ReleaseTrackedVisuals() {
    std::vector<TrackedVisual> toRelease;
    {
        SrwExclusiveGuard guard(g_stateLock);
        toRelease.swap(g_trackedVisuals);
    }
    for (auto& tv : toRelease) {
        // Keep IDCompositionTarget/Visual alive while the HWND is still live because Skiko
        // continues presenting into the CreateSwapChainForComposition swapchain we created;
        // clear the effect group so whole-window opacity immediately resets to 100%.
        if (tv.device && tv.visual) {
            BOOL valid = FALSE;
            if (SUCCEEDED(tv.device->CheckDeviceState(&valid)) && valid) {
                tv.visual->SetEffect(nullptr);
                tv.device->Commit();
            }
        }
        if (tv.effectGroup) {
            tv.effectGroup->Release();
            tv.effectGroup = nullptr;
        }
        if (!tv.hwnd || !IsWindow(tv.hwnd)) {
            ReleaseTrackedVisualEntry(tv, false);
        } else if (tv.device || tv.target || tv.visual) {
            g_keptLiveDcompObjects.store(true, std::memory_order_release);
        }
    }
}

void DetachAllSubclasses() {
    std::vector<PendingThreadHook> hooksToRemove;
    std::vector<HWND> windows;
    {
        SrwExclusiveGuard guard(g_stateLock);
        hooksToRemove.swap(g_pendingUiHooks);
        windows = g_subclassedWindows;
    }
    for (const auto& entry : hooksToRemove) {
        if (entry.hook) {
            UnhookWindowsHookEx(entry.hook);
        }
    }
    for (HWND hwnd : windows) {
        if (IsWindow(hwnd)) {
            PostMessageW(hwnd, WM_NULL, 0, 0);
        }
    }

    const ULONGLONG deadline = GetTickCount64() + 500;
    size_t remaining = 0;
    for (;;) {
        {
            SrwExclusiveGuard guard(g_stateLock);
            g_subclassedWindows.erase(
                std::remove_if(
                    g_subclassedWindows.begin(),
                    g_subclassedWindows.end(),
                    [](HWND h) { return !IsWindow(h); }),
                g_subclassedWindows.end());
            remaining = g_subclassedWindows.size();
        }
        if (remaining == 0 || GetTickCount64() >= deadline) {
            break;
        }
        Sleep(10);
    }

    if (remaining > 0) {
        g_hookDrain.PinCurrentModule(
            reinterpret_cast<const void*>(&DetachAllSubclasses));
        ModLog(L"Metrolist DWM Backdrop: DetachAllSubclasses timed out with %u subclassed window(s); pinning module.",
               static_cast<unsigned int>(remaining));
    }
}

}  // namespace

// ---------------------------------------------------------------------------
// Windhawk Lifecycle
// ---------------------------------------------------------------------------

BOOL Wh_ModInit() {
    LoadFileLoggerSettings();
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModInit: file logging active");
    g_hookDrain.Reset();
    g_restoringForUnload.store(false, std::memory_order_release);
    g_loggedNoVisualWarning.store(false, std::memory_order_release);
    g_keptLiveDcompObjects.store(false, std::memory_order_release);
    g_skiaHooksAttempted.store(false, std::memory_order_release);
    g_skiaHooksActive.store(false, std::memory_order_release);
    LoadSettings();

    if (HMODULE hUser32 = GetModuleHandleW(L"user32.dll")) {
        g_setWindowCompositionAttribute =
            GetProcAddressAs<SetWindowCompositionAttribute_t>(hUser32, "SetWindowCompositionAttribute");
        if (void* pGetWindowRect = reinterpret_cast<void*>(GetProcAddress(hUser32, "GetWindowRect"))) {
            if (!Wh_SetFunctionHook(
                    pGetWindowRect,
                    reinterpret_cast<void*>(GetWindowRect_Hook),
                    reinterpret_cast<void**>(&g_origGetWindowRect))) {
                ModLog(L"Metrolist DWM Backdrop: failed to register GetWindowRect hook.");
            }
        }
        if (void* pGetClientRect = reinterpret_cast<void*>(GetProcAddress(hUser32, "GetClientRect"))) {
            if (!Wh_SetFunctionHook(
                    pGetClientRect,
                    reinterpret_cast<void*>(GetClientRect_Hook),
                    reinterpret_cast<void**>(&g_origGetClientRect))) {
                ModLog(L"Metrolist DWM Backdrop: failed to register GetClientRect hook.");
            }
        }
    }

    HMODULE hDwmapi = GetModuleHandleW(L"dwmapi.dll");
    if (!hDwmapi) {
        hDwmapi = LoadLibraryExW(L"dwmapi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        g_loadedDwmapi = hDwmapi;
    }
    if (!hDwmapi) {
        ModLog(L"Metrolist DWM Backdrop: dwmapi.dll is unavailable.");
        return FALSE;
    }

    void* pSetAttr = reinterpret_cast<void*>(GetProcAddress(hDwmapi, "DwmSetWindowAttribute"));
    void* pExtend = reinterpret_cast<void*>(GetProcAddress(hDwmapi, "DwmExtendFrameIntoClientArea"));
    void* pBlurBehind = reinterpret_cast<void*>(GetProcAddress(hDwmapi, "DwmEnableBlurBehindWindow"));
    if (!pSetAttr || !pExtend || !pBlurBehind) {
        ModLog(L"Metrolist DWM Backdrop: required dwmapi.dll exports are unavailable.");
        if (g_loadedDwmapi) {
            FreeLibrary(g_loadedDwmapi);
            g_loadedDwmapi = nullptr;
        }
        return FALSE;
    }

    if (!Wh_SetFunctionHook(
            pSetAttr,
            reinterpret_cast<void*>(DwmSetWindowAttribute_Hook),
            reinterpret_cast<void**>(&g_origDwmSetWindowAttribute)) ||
        !Wh_SetFunctionHook(
            pExtend,
            reinterpret_cast<void*>(DwmExtendFrameIntoClientArea_Hook),
            reinterpret_cast<void**>(&g_origDwmExtendFrameIntoClientArea)) ||
        !Wh_SetFunctionHook(
            pBlurBehind,
            reinterpret_cast<void*>(DwmEnableBlurBehindWindow_Hook),
            reinterpret_cast<void**>(&g_origDwmEnableBlurBehindWindow))) {
        ModLog(L"Metrolist DWM Backdrop: failed to register dwmapi hooks.");
        if (g_loadedDwmapi) {
            FreeLibrary(g_loadedDwmapi);
            g_loadedDwmapi = nullptr;
        }
        return FALSE;
    }

    InitDirectCompositionFactory();
    InitDxgiSwapChainHook();
    TryInitSkiaHooks(false);

    ModLog(L"Metrolist DWM Backdrop: initialized successfully.");
    return TRUE;
}

void Wh_ModAfterInit() {
    // Runs after Windhawk has applied all initial hooks from Wh_ModInit.
    if (g_restoringForUnload.load(std::memory_order_acquire) ||
        g_hookDrain.IsUnloading()) {
        return;
    }
    RefreshAllVisualsAndWindows(false, true);
}

void Wh_ModSettingsChanged() {
    LoadFileLoggerSettings();
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModSettingsChanged: reloaded file logger settings");
    if (g_restoringForUnload.load(std::memory_order_acquire) ||
        g_hookDrain.IsUnloading()) {
        return;
    }
    LoadSettings();
    if (g_restoringForUnload.load(std::memory_order_acquire) ||
        g_hookDrain.IsUnloading()) {
        return;
    }
    RefreshAllVisualsAndWindows(false, true);
}

void Wh_ModBeforeUninit() {
    // First switch all Skia/GDI hooks to stock opaque pass-through while keeping the
    // subclass attached so the synthetic WM_SIZE + 60ms restore cycle runs to completion
    // and Compose re-records 100% opaque layers before we detach.
    g_restoringForUnload.store(true, std::memory_order_release);
    RefreshAllVisualsAndWindows(true, true);
    Sleep(140);

    g_hookDrain.BeginUnloading();
    ReleaseTrackedVisuals();
    DetachAllSubclasses();
    g_hookDrain.DrainAndPin(L"Wh_ModBeforeUninit");
}

void Wh_ModUninit() {
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModUninit");
    g_hookDrain.BeginUnloading();
    ReleaseTrackedVisuals();
    g_hookDrain.DrainAndPin(L"Wh_ModUninit");

    // Drain deferred Wh_ApplyHookOperations worker items only in Wh_ModUninit
    // (after Windhawk releases its internal hook lock) to avoid AB-BA deadlocks
    // with Wh_ModBeforeUninit.
    const ULONGLONG skiaDeadline = GetTickCount64() + 2000;
    while (g_skiaInitInFlight.load(std::memory_order_acquire) > 0 &&
           GetTickCount64() < skiaDeadline) {
        Sleep(1);
    }
    if (g_skiaInitInFlight.load(std::memory_order_acquire) > 0) {
        g_hookDrain.PinCurrentModule(reinterpret_cast<const void*>(&Wh_ModUninit));
        ModLog(L"Metrolist DWM Backdrop: timed out waiting for deferred Skia hook init worker; pinning module.");
    }

    {
        SrwExclusiveGuard lock(g_shaderSetLock);
        g_paintsWithShader.clear();
    }
    {
        SrwExclusiveGuard lock(g_stateLock);
        g_extendedFrameWindows.clear();
    }

    if (!g_hookDrain.IsModulePinned()) {
        if (g_loadedDwmapi) {
            FreeLibrary(g_loadedDwmapi);
            g_loadedDwmapi = nullptr;
        }
        if (g_loadedDxgi) {
            FreeLibrary(g_loadedDxgi);
            g_loadedDxgi = nullptr;
        }
        if (g_loadedDcomp && !g_keptLiveDcompObjects.load(std::memory_order_acquire)) {
            FreeLibrary(g_loadedDcomp);
            g_loadedDcomp = nullptr;
        }
    }
}
