// ==WindhawkMod==
// @id              rhythm-doctor-desktop-enhancements
// @name            Rhythm Doctor Desktop Enhancements
// @description     Adds per-window taskbar buttons and live wallpaper tint sync for Rhythm Doctor's desktop window-dance mode
// @version         0.9.4
// @author          Antonomasia
// @github          https://github.com/Antonomasia3rd
// @include         Rhythm Doctor.exe
// @include         explorer.exe
// @architecture    x86-64
// @compilerOptions -lole32 -lshell32 -luuid -lgdi32 -ld2d1 -ld3d11 -ldxgi -lwindowscodecs -lcomctl32
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# Rhythm Doctor Desktop Enhancements

Enhances Rhythm Doctor's real desktop window-dance mode (`RealWindowChoreographer`)
with two features inside `Rhythm Doctor.exe` (plus a Composition wallpaper host
in `explorer.exe` starting in v0.9.0):

1. **Multi-window taskbar entries:** gives every auxiliary `multiwindow` its own
   taskbar button and keeps offscreen parked windows out of the taskbar.
2. **Real desktop wallpaper color/hue sync (v0.8):** mirrors simulated-mode
   `DesktopColor` level events onto your real Windows desktop wallpaper in real
   time at 60 FPS using GPU Direct2D effects behind your desktop icons.

Rhythm Doctor's window-dance levels open extra top-level windows of class
`multiwindow`. They are owned by a hidden helper window (`multiwindow_parent`),
so Windows normally gives the whole game a single taskbar button. This mod makes
every `multiwindow` taskbar-eligible (`WS_EX_APPWINDOW` on, `WS_EX_TOOLWINDOW`
off) so each one gets its own button. With Windows' "show taskbar buttons on:
taskbar where window is open" setting, a button follows its window between
monitors. Taskbar management runs inside `Rhythm Doctor.exe`; since v0.9.0,
the mod also injects into `explorer.exe` for the Composition wallpaper host.

## How it works

1. **Creation hook (default).** `CreateWindowExW/A` is hooked and the style bits
   are fixed *before the window exists*. The game creates each extra window
   hidden and shows it later, so the shell sees a taskbar-eligible window from
   the very first `ShowWindow`. Nothing is polled and nothing is hidden and
   re-shown, so windows that flash on and off faster than the scan interval
   still get their button.
2. **Safety net.** A background scan (default every 250 ms) also covers windows
   created before the mod was loaded. It looks at every `multiwindow`, hidden
   ones included: hidden windows are promoted silently, visible ones get one
   short hide/show refresh. If the style bits are ever reset they are applied
   again, and `SetWindowLongPtrW(GWL_EXSTYLE)` calls on these windows are
   corrected on the spot.
3. **Effective visibility (v0.7).** A level can show a window while it is still
   parked offscreen (it "pre-shows" it a beat before moving it in) and can move a
   shown window offscreen instead of hiding it. The shell chooses the taskbar
   button, and the taskbar it goes on, at the moment a window becomes visible,
   so such a window gets a useless button or one on the wrong monitor. The mod
   holds the show back until the window is on a monitor, and hides the window
   again while the game keeps it off every monitor. What the game asked for is
   remembered and restored when the mod unloads. Both parts have their own
   setting.
4. **Main window button.** While extra windows are on screen, the original game
   window's (`UnityWndClass`) button is hidden as redundant. It comes back
   shortly after the last extra window hides.
5. Everything the mod changed is restored when the mod is disabled.

## What the game files show

Read from `Assembly-CSharp.dll`, `MultiWindow.dll` and `multiwindow_unity.dll`:

* The extra windows come from the Rust plugin `multiwindow_unity.dll`. They are
  created when a level that uses window dance starts (one per window-dance
  window, only if Window Dance is enabled in the game options), each on its own
  thread with its own message loop. They are created hidden, with style
  `WS_CAPTION|WS_SYSMENU|WS_THICKFRAME|WS_MINIMIZEBOX` (`WS_POPUP` when
  frameless), extended style `WS_EX_NOREDIRECTIONBITMAP`, and the hidden
  `multiwindow_parent` as owner. They live until the level is left.
* **Visibility is real.** `show_window` is `ShowWindow(SW_SHOWNOACTIVATE)` and
  `hide_window` is `ShowWindow(SW_HIDE)`.
* **Decoration is a separate call.** `set_window_frame_visible` only rewrites
  the caption/sysmenu/thickframe/min/max bits of `GWL_STYLE` and calls
  `SetWindowPos(SWP_FRAMECHANGED | SWP_NOACTIVATE | ...)`. It never shows or
  hides a window and never touches `GWL_EXSTYLE`, so it cannot undo the taskbar
  style.
* A **Hide Window** level event is a plain `ShowWindow` (show or hide) on the
  window it names. It only touches the frame when the event itself carries a
  `frameless` or `transparent` value; in the shipped Montage and Montage2 levels
  only a few late events do. Pausing hides all extra windows and unpausing shows
  the ones that should be visible again.
* Window positions come from separate `NewWindowDance` events and are applied
  to every enabled window every frame, visible or not. Levels use that to park a
  window at (50 %, -50 %) with scale 0.01 (offscreen, minimum size), show it, and
  move it in a beat later.

## Spammy levels (Montage2 / 7-X2)

Around bars 59 to 73 this level shows and hides windows 1 to 3 every beat or two,
and shows each window one beat before moving it in. Logs from v0.6 showed that
every window was promoted at creation (so detection was fine), that the game does
not touch the frame there (`style=0`), and that windows were visible while parked
at the offscreen position. That last part is what v0.7 addresses. v0.5's scan
could in addition miss a window that was visible for less than one scan interval.

## Diagnosing a level (option `logWindowActivity`)

Once per second, for every extra window that was touched, the log shows

`ACTIVITY hwnd=... show=N hide=N otherShow=N style=N exstyle=N guarded=N deferred=N revealed=N parked=N visible=0/1`

`show` and `hide` are the game's own visibility calls, `style` counts `GWL_STYLE`
writes (decoration toggles), `exstyle` should stay 0 (a non-zero `guarded` means
the game tried to change the extended style and the mod kept the taskbar bits).
`deferred` counts shows that were held back because the window was offscreen,
`revealed` the times the mod showed such a window once it reached a monitor, and
`parked` the times it hid a window that left every monitor. The individual
`HOLD`, `REVEAL` and `PARK` lines (with the window rectangle) are logged as well.
If a level still misbehaves, report the `CREATE-W`, `TRACK`, `STYLE`, `HOLD`,
`REVEAL`, `PARK` and `ACTIVITY` lines.

## Real desktop wallpaper sync (v0.8)

In Rhythm Doctor's `Assembly-CSharp.dll`, `RDLevelEditor.LevelEvent_DesktopColor`
animates `scnGame.simulateWD.background.m_Color` via DOTween even when the level
runs in real desktop mode (`RealWindowChoreographer`). This mod reads that live
color through `mono-2.0-bdwgc.dll` and renders a GPU-accelerated Direct2D effect
directly behind your desktop icons (supporting both Windows 11 24H2/26100/26200+
raised-desktop `Progman` layering and classic Windows 10/11 `WorkerW` layering):

* **`hue` (default):** shifts the real wallpaper's hue (`CLSID_D2D1HueRotation`)
  and brightness/saturation (`CLSID_D2D1ColorMatrix`) relative to the game's
  default `RDConstants.simulatedDesktopColor`.
* **`tint`:** multiplies/tints the real wallpaper by the normalized event color.
* **`overlay`:** renders a translucent color overlay without replacing the
  underlying wallpaper, compatible with animated wallpapers (Wallpaper Engine,
  Lively Wallpaper).
* Never writes to disk or registry; levels without `DesktopColor` events leave
  the desktop untouched, and leaving the level or disabling the mod restores the
  native wallpaper immediately.

## Changes since v0.7.0

* Rebranded to **Rhythm Doctor Desktop Enhancements** (`rhythm-doctor-desktop-enhancements`).
* New: Real desktop wallpaper color/hue sync (`enableWallpaperSync`,
  `wallpaperColorMode`, `wallpaperEffectIntensity`, `wallpaperFps`,
  `wallpaperClearOnPause`, `logWallpaperSync`).

## Changes since v0.6.0

* New: effective visibility (`deferOffscreenShow`, `hideOffscreenWindows`).
  Hooks `SetWindowPos`; the show/hide reactions run on the worker thread.
* Corrected: the notes above no longer claim that Hide Window events re-apply
  the frame; they do not.

## Changes since v0.5.3

* New: creation-time promotion (`promoteAtCreation`), the scan now also covers
  hidden windows, lost style bits are re-applied, and `GWL_EXSTYLE` writes are
  guarded.
* New: `logWindowActivity` (per-window ACTIVITY log lines).
* Removed: `retainHiddenWindowStyles`. Hidden windows are simply never
  un-promoted any more, so there is nothing to retain.
* Fixed: unloading the mod could deadlock if it ran on a thread that owns one of
  the windows being restored.

## Notes

* With `deferOffscreenShow` a pre-shown window appears at the moment the game
  moves it onto a monitor instead of one beat earlier. If you ever see a blank
  flash when windows pop in, turn that option off. `hideOffscreenWindows` adds
  extra taskbar button changes in levels that park windows offscreen while they
  are shown; turn it off if the buttons flicker too much. The multi-monitor
  Windows setting "show taskbar apps on" still decides which taskbars list a
  window; the mod only makes sure a button is not created for a window that is
  not on any monitor.
* Alt+Tab lists the promoted windows as well, because that is what
  `WS_EX_APPWINDOW` means.
* Closing a window from its taskbar button sends a normal close request. The game
  decides what to do with it.
* `forceUniqueAppIds` gives each window its own AppUserModelID. It is off by
  default because it breaks natural grouping and the group-level
  "Close all windows".
* `experimentalNoOwnerAtCreation` creates `multiwindow` windows without their
  hidden owner. It is a dangerous diagnostic that can affect stacking,
  minimizing and cleanup; restart the game after turning it off.
* The `*` window-class value is for troubleshooting only. It disables the
  creation hook and affects every visible titled top-level window.
* The `UnityWndClass` host is only touched by the optional host suppression.
  If the wrong button disappears, disable `suppressHostEntry` and report the
  log lines starting with `HOST`.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- windowClass: multiwindow
  $name: Window class to expose
  $description: Exact Win32 class name (case insensitive). Use * only to diagnose.
- promoteAtCreation: true
  $name: Fix taskbar style when the window is created (recommended)
  $description: Hooks CreateWindowEx so every matching window is born taskbar-eligible. Needs no hide/show refresh and cannot miss short-lived windows.
- promoteStyle: true
  $name: Force taskbar-eligible window styles
  $description: Add WS_EX_APPWINDOW and remove WS_EX_TOOLWINDOW on matching HWNDs (creation hook and scan).
- deferOffscreenShow: true
  $name: Keep a window hidden until it is on a monitor
  $description: Levels show some windows while they are still parked offscreen and move them in a beat later. The mod holds that show back and applies it as soon as the window reaches a monitor, so the taskbar button is created for a window that is really on screen.
- hideOffscreenWindows: true
  $name: Hide windows the game moves completely offscreen
  $description: Hides a visible window while the game keeps it off every monitor and shows it again when it returns. Turn it off if the taskbar buttons flicker too much.
- refreshVisibility: true
  $name: Refresh already visible windows by briefly hiding and showing them
  $description: Only used by the scan, for windows that were already on screen when the mod loaded. May cause a one-time flicker.
- pollMs: 250
  $name: Safety-net scan interval (ms)
  $description: Between 100 and 2000 milliseconds. The creation hook does not depend on this.
- suppressHostEntry: true
  $name: Hide redundant main-window taskbar entry while auxiliary windows exist
  $description: Temporarily makes the Unity host a tool window. Restores its taskbar entry when the multiwindows close.
- hostRestoreGraceMs: 1000
  $name: Delay before restoring the host taskbar entry (ms)
  $description: From 0 to 5000. Avoids extra taskbar buttons briefly flashing when the game hides its auxiliary windows between scenes.
- hostWindowClass: UnityWndClass
  $name: Main-window class to suppress
  $description: Exact Win32 class name; UnityWndClass is expected for Rhythm Doctor. Never set this to multiwindow.
- forceUniqueAppIds: false
  $name: Override natural grouping with unique AppUserModelIDs
  $description: Off by default. Enable only if your taskbar cannot expose the windows using the game's normal application identity.
- useAddTab: false
  $name: Also use ITaskbarList::AddTab (diagnostic)
  $description: Experimental old API. v0.1 reported success without creating extra buttons.
- experimentalNoOwnerAtCreation: false
  $name: "EXPERIMENT: Create multiwindow HWNDs without their hidden owner"
  $description: Dangerous diagnostic. Off by default. Requires starting a fresh level after enabling; disabling and restarting the game restores the stock creation path. May affect z-order, minimization and cleanup.
- enableWallpaperSync: true
  $name: Sync real desktop wallpaper with Desktop Color events
  $description: Mirrors Rhythm Doctor's simulated DesktopColor level events onto your real Windows wallpaper when playing in real desktop window-dance mode.
- useExplorerComposition: true
  $name: Use Explorer DirectComposition backdrop hook (Windows 11 24H2+)
  $description: Attaches a zero-copy GPU HueRotation/ArithmeticComposite backdrop visual directly to explorer.exe's CWallpaperWindow (instant startup, zero pixel jump). Automatically falls back to the in-process Direct2D overlay on older Windows builds.
- wallpaperColorMode: hue
  $name: Wallpaper color effect mode
  $description: How DesktopColor events transform your real wallpaper.
  $options:
  - hue: Hue shift + brightness (recommended)
  - tint: Color multiply / tint
  - overlay: Translucent overlay (for animated wallpapers)
- wallpaperEffectIntensity: 100
  $name: Wallpaper effect intensity (%)
  $description: Strength of the wallpaper hue/tint/overlay effect, from 0 to 100.
- wallpaperFps: 60
  $name: Wallpaper sync frame rate (FPS)
  $description: Target update rate (15 to 120 FPS) while a DesktopColor transition is animating. Idle levels use near-zero CPU.
- wallpaperClearOnPause: false
  $name: Restore original wallpaper while paused
  $description: Temporarily hides the wallpaper effect whenever the game is paused.
- diagnostics:
  - fileLogging: false
    $name: Enable file logging
    $description: Opt-in file logging for headless diagnostics (e.g. via tools/CollectWindhawkLogs.ps1).
  - fileLogPath: ""
    $name: File log path
    $description: Target .log file path (supports environment variables like %USERPROFILE%).
  - logWindowActivity: false
    $name: Log show/hide and style activity per window
    $description: Hooks ShowWindow and SetWindowLongPtrW to print one ACTIVITY line per second for each touched window. Shows whether a level spams visibility or decoration.
  - logMonitorChanges: false
    $name: Log monitors for auxiliary windows and their owners
    $description: Read-only MONITOR log lines whenever a tracked HWND or its owner changes monitor. No files are written.
  - logWallpaperSync: false
    $name: Log wallpaper sync state and color transitions
    $description: Prints diagnostic WALLPAPER lines to the Windhawk log when attaching to Mono, the desktop layer, or applying DesktopColor updates.
  $name: Diagnostics
*/
// ==/WindhawkModSettings==

#ifndef NOMINMAX
#define NOMINMAX
#endif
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

#include <shobjidl.h>
#include <shellapi.h>
#include <propidl.h>
#include <d2d1.h>
#include <d2d1_1.h>
#include <d2d1effects.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <wincodec.h>
#include <commctrl.h>
#include <inspectable.h>

#include <algorithm>
#include <cmath>
#include <type_traits>
#include <atomic>
#include <cstdint>
#include <cwchar>
#include <map>
#include <memory>
#include <string.h>
#include <string>
#include <utility>
#include <vector>

namespace {

constexpr PROPERTYKEY kAppUserModelId = {
    {0x9f4c2855, 0x9f79, 0x4b39,
     {0xa8, 0xd0, 0xe1, 0xd4, 0x2d, 0xe1, 0xd5, 0xf3}},
    5};
constexpr wchar_t kWindowMarker[] =
    L"Windhawk.RhythmDoctor.MultiWindowTaskbar.Record.v1";
constexpr wchar_t kHostMarker[] =
    L"Windhawk.RhythmDoctor.MultiWindowTaskbar.HostRecord.v1";
constexpr LONG_PTR kTaskbarStyleBits = WS_EX_APPWINDOW | WS_EX_TOOLWINDOW;

std::wstring g_windowClass = L"multiwindow";
bool g_forceUniqueAppIds = false;
bool g_promoteStyle = true;
bool g_promoteAtCreation = true;
bool g_refreshVisibility = true;
bool g_useAddTab = false;
bool g_suppressHostEntry = true;
bool g_experimentalNoOwnerAtCreation = false;
bool g_logMonitorChanges = false;
bool g_logWindowActivity = false;
bool g_deferOffscreenShow = true;
bool g_hideOffscreenWindows = true;
std::wstring g_hostWindowClass = L"UnityWndClass";
DWORD g_pollMs = 250;
DWORD g_hostRestoreGraceMs = 1000;
bool g_enableWallpaperSync = true;
bool g_useExplorerComposition = true;
bool g_isExplorerProcess = false;
std::wstring g_wallpaperColorMode = L"hue";
int g_wallpaperEffectIntensity = 100;
int g_wallpaperFps = 60;
bool g_wallpaperClearOnPause = false;
bool g_logWallpaperSync = false;
HANDLE g_stopEvent = nullptr;
HANDLE g_worker = nullptr;
HANDLE g_wallpaperWorker = nullptr;
HANDLE g_monoPollWorker = nullptr;
HANDLE g_monoStopEvent = nullptr;
SRWLOCK g_monoLifecycleLock = SRWLOCK_INIT;
SRWLOCK g_monoHookOpLock = SRWLOCK_INIT;
wh_common::HookDrainState g_hookDrain;
std::atomic<DWORD> g_monoPollThreadId{0};
std::atomic<bool> g_monoShuttingDown{false};
std::atomic<bool> g_monoUnloaded{false};
std::atomic<HMODULE> g_monoModule{nullptr};
std::atomic<bool> g_monoCleanupHooked{false};
std::atomic<bool> g_gamePaused{false};
// Auto-reset event the hooks signal when the worker has visibility work to do.
HANDLE g_wakeEvent = nullptr;
SRWLOCK g_wakeEventLock = SRWLOCK_INIT;
volatile LONG g_shuttingDown = 0;

void SignalWakeEvent() {
    AcquireSRWLockShared(&g_wakeEventLock);
    if (g_wakeEvent && InterlockedCompareExchange(&g_shuttingDown, 0, 0) == 0) {
        SetEvent(g_wakeEvent);
    }
    ReleaseSRWLockShared(&g_wakeEventLock);
}
// Thread id of our own worker. Hooks ignore calls from it so the mod never
// counts or "corrects" its own style/visibility changes.
std::atomic<DWORD> g_workerThreadId{0};

using CreateWindowExW_t = HWND(WINAPI*)(DWORD, LPCWSTR, LPCWSTR, DWORD,
    int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID);
using CreateWindowExA_t = HWND(WINAPI*)(DWORD, LPCSTR, LPCSTR, DWORD,
    int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID);
using ShowWindow_t = BOOL(WINAPI*)(HWND, int);
using SetWindowLongPtrW_t = LONG_PTR(WINAPI*)(HWND, int, LONG_PTR);
using SetWindowPos_t = BOOL(WINAPI*)(HWND, HWND, int, int, int, int, UINT);
CreateWindowExW_t g_CreateWindowExW_Original = nullptr;
CreateWindowExA_t g_CreateWindowExA_Original = nullptr;
ShowWindow_t g_ShowWindow_Original = nullptr;
SetWindowLongPtrW_t g_SetWindowLongPtrW_Original = nullptr;
SetWindowPos_t g_SetWindowPos_Original = nullptr;

// ---------------------------------------------------------------------------
// State shared between the hooks (any thread) and the worker thread. Rhythm
// Doctor runs every extra window on its own thread, so every access goes
// through g_stateLock. Never call a window API while holding it.
// ---------------------------------------------------------------------------
SRWLOCK g_stateLock = SRWLOCK_INIT;

class StateLock {
 public:
    StateLock() { AcquireSRWLockExclusive(&g_stateLock); }
    ~StateLock() { ReleaseSRWLockExclusive(&g_stateLock); }
    StateLock(const StateLock&) = delete;
    StateLock& operator=(const StateLock&) = delete;
};

struct CreatedInfo {
    DWORD requestedExStyle = 0;  // what the game asked for
    DWORD appliedExStyle = 0;    // what we passed to CreateWindowEx
    bool hasOwner = false;       // owner after creation
};

struct Activity {
    unsigned show = 0;
    unsigned hide = 0;
    unsigned showOther = 0;  // minimize, maximize, ...
    unsigned frameStyle = 0; // SetWindowLongPtrW(GWL_STYLE): decoration toggles
    unsigned exStyle = 0;    // SetWindowLongPtrW(GWL_EXSTYLE)
    unsigned guarded = 0;    // GWL_EXSTYLE writes we had to correct
    unsigned deferred = 0;   // game showed it while offscreen; we held it back
    unsigned revealed = 0;   // we showed it because it reached a monitor
    unsigned parked = 0;     // we hid it because it left every monitor
    bool any() const {
        return show || hide || showOther || frameStyle || exStyle || guarded ||
               deferred || revealed || parked;
    }
};

// What the game asked for, versus what the user gets to see (see "Effective
// visibility" below).
struct VisibilityState {
    bool wantVisible = false;             // last show/hide intent of the game
    int showCommand = SW_SHOWNOACTIVATE;  // command to use when we show it
    bool heldBack = false;                // hidden by us, game wants it shown
};

std::map<HWND, CreatedInfo> g_created;
std::map<HWND, Activity> g_activity;
std::map<HWND, VisibilityState> g_visibility;
ULONGLONG g_transitionLogWindowStart = 0;
unsigned g_transitionLogCount = 0;

struct WindowRecord {
    PROPVARIANT oldAppId;
    std::wstring assignedAppId;
    bool savedAppId = false;
    bool changedAppId = false;
    bool registered = false;
    bool originallyTaskbarEligible = false;
    bool createdPromoted = false;  // style bits were fixed by the creation hook
    LONG_PTR originalExStyle = 0;
    LONG_PTR promotedExStyle = 0;
    bool changedStyle = false;
    ULONGLONG lastRegistrationAttempt = 0;
    ULONGLONG lastStyleAttempt = 0;
    HMONITOR lastMonitor = nullptr;
    HMONITOR lastOwnerMonitor = nullptr;
    HWND lastOwner = nullptr;

    WindowRecord() { PropVariantInit(&oldAppId); }
    ~WindowRecord() { PropVariantClear(&oldAppId); }

    WindowRecord(const WindowRecord&) = delete;
    WindowRecord& operator=(const WindowRecord&) = delete;
};

struct HostRecord {
    LONG_PTR originalExStyle = 0;
    LONG_PTR suppressedExStyle = 0;
    bool changedStyle = false;
};

// ---------------------------------------------------------------------------
// Small helpers
// ---------------------------------------------------------------------------
std::wstring MonitorDescription(HMONITOR monitor) {
    if (!monitor) return L"<none>";
    MONITORINFOEXW info{};
    info.cbSize = sizeof(info);
    if (!GetMonitorInfoW(monitor, &info)) return L"<unknown>";
    wchar_t bounds[96] = {};
    swprintf_s(bounds, ARRAYSIZE(bounds), L" [%ld,%ld,%ld,%ld]",
               info.rcMonitor.left, info.rcMonitor.top,
               info.rcMonitor.right, info.rcMonitor.bottom);
    return std::wstring(info.szDevice) + bounds;
}

std::wstring MonitorDescriptionForWindow(HWND hwnd) {
    if (!hwnd || !IsWindow(hwnd)) return L"<none>";
    return MonitorDescription(MonitorFromWindow(
        hwnd, MONITOR_DEFAULTTONEAREST));
}

bool HasWindowClass(HWND hwnd, const std::wstring& expected) {
    if (!hwnd) return false;
    wchar_t className[256] = {};
    return GetClassNameW(hwnd, className, ARRAYSIZE(className)) &&
           _wcsicmp(className, expected.c_str()) == 0;
}

// True for the windows this mod exposes. Never true for the "*" diagnostic
// class, which is scan-only.
bool IsTrackedClass(HWND hwnd) {
    return g_windowClass != L"*" && HasWindowClass(hwnd, g_windowClass);
}

bool IsExpectedOwner(HWND candidate) {
    if (!candidate || !IsWindow(candidate)) return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(candidate, &pid);
    if (pid != GetCurrentProcessId()) return false;
    if (GetWindowLongPtrW(candidate, GWL_STYLE) & WS_CHILD) return false;
    wchar_t ownerClass[256] = {};
    return GetClassNameW(candidate, ownerClass, ARRAYSIZE(ownerClass)) &&
        _wcsicmp(ownerClass, L"multiwindow_parent") == 0;
}

bool StyleIsTaskbarEligible(LONG_PTR exStyle, bool hasOwner) {
    if (exStyle & WS_EX_APPWINDOW) return true;
    if (exStyle & (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE)) return false;
    return !hasOwner;
}

bool IsNormallyTaskbarEligible(HWND hwnd) {
    return StyleIsTaskbarEligible(GetWindowLongPtrW(hwnd, GWL_EXSTYLE),
                                  GetWindow(hwnd, GW_OWNER) != nullptr);
}

bool LookupCreated(HWND hwnd, CreatedInfo* out) {
    StateLock guard;
    auto it = g_created.find(hwnd);
    if (it == g_created.end()) return false;
    *out = it->second;
    return true;
}

// ---------------------------------------------------------------------------
// Effective visibility
//
// A level can "pre-show" a window one beat before it moves it in, and it moves
// shown windows offscreen instead of hiding them. The shell picks the taskbar
// button (and the taskbar it goes on) at the moment a window becomes visible,
// so a window that is visible but not on any monitor gets a useless button, or
// one on the wrong taskbar. The mod therefore keeps such a window hidden until
// it reaches a monitor and hides it again if it is moved off every monitor.
// What the game asked for is remembered and restored when the mod unloads.
// Reactions to position changes run on the worker thread, never inside the
// game's own call into the plugin.
// ---------------------------------------------------------------------------
BOOL RealShowWindow(HWND hwnd, int command) {
    return g_ShowWindow_Original ? g_ShowWindow_Original(hwnd, command)
                                 : ShowWindow(hwnd, command);
}

bool IsShowCommand(int command) {
    switch (command) {
        case SW_SHOWNORMAL:
        case SW_SHOWNOACTIVATE:
        case SW_SHOW:
        case SW_SHOWNA:
        case SW_RESTORE:
        case SW_SHOWDEFAULT:
            return true;
        default:
            return false;
    }
}

// A minimized window counts as "on screen": the game did not park it.
bool IsOnAnyMonitor(HWND hwnd) {
    if (IsIconic(hwnd)) return true;
    RECT rect;
    if (!GetWindowRect(hwnd, &rect)) return true;
    return MonitorFromRect(&rect, MONITOR_DEFAULTTONULL) != nullptr;
}

void EnsureVisibilityState(HWND hwnd, bool wantVisible) {
    VisibilityState state;
    state.wantVisible = wantVisible;
    StateLock guard;
    g_visibility.emplace(hwnd, state);  // keeps an entry that already exists
}

bool GetVisibilityState(HWND hwnd, VisibilityState* out) {
    StateLock guard;
    auto it = g_visibility.find(hwnd);
    if (it == g_visibility.end()) return false;
    *out = it->second;
    return true;
}

void CountActivity(HWND hwnd, unsigned Activity::*counter) {
    if (!g_logWindowActivity) return;
    StateLock guard;
    ++(g_activity[hwnd].*counter);
}

// Individual transition lines are capped so a very busy level cannot flood the
// log; the ACTIVITY counters stay exact.
void LogVisibilityEvent(const wchar_t* what, HWND hwnd) {
    bool allowed;
    {
        StateLock guard;
        ULONGLONG now = GetTickCount64();
        if (now - g_transitionLogWindowStart >= 1000) {
            g_transitionLogWindowStart = now;
            g_transitionLogCount = 0;
        }
        allowed = g_transitionLogCount++ < 40;
    }
    if (!allowed) return;
    RECT rect{};
    GetWindowRect(hwnd, &rect);
    ModLog(L"%s HWND=%p rect=[%ld,%ld,%ld,%ld] onMonitor=%d visible=%d",
           what, hwnd, rect.left, rect.top, rect.right, rect.bottom,
           int(IsOnAnyMonitor(hwnd)), int(IsWindowVisible(hwnd) != FALSE));
}

enum class VisibilityAction { None, Reveal, Park };

VisibilityAction DecideVisibilityAction(HWND hwnd,
                                        const VisibilityState& state) {
    if (!state.wantVisible || !IsWindow(hwnd)) return VisibilityAction::None;
    bool visible = IsWindowVisible(hwnd) != FALSE;
    bool onScreen = IsOnAnyMonitor(hwnd);
    if (!visible && onScreen && state.heldBack) return VisibilityAction::Reveal;
    if (visible && !onScreen && g_hideOffscreenWindows)
        return VisibilityAction::Park;
    return VisibilityAction::None;
}

// Brings one window in line with "the game wants it shown AND it is on a
// monitor". Re-checks after acting, because the game keeps running meanwhile.
void ReconcileVisibility(HWND hwnd) {
    for (int attempt = 0; attempt < 3 && !g_shuttingDown; ++attempt) {
        VisibilityState state;
        if (!GetVisibilityState(hwnd, &state)) return;
        VisibilityAction action = DecideVisibilityAction(hwnd, state);
        if (action == VisibilityAction::None) return;
        if (action == VisibilityAction::Reveal) {
            RealShowWindow(hwnd, state.showCommand);
            bool stillWanted = true;
            {
                StateLock guard;
                auto it = g_visibility.find(hwnd);
                if (it != g_visibility.end()) {
                    it->second.heldBack = false;
                    stillWanted = it->second.wantVisible;
                }
            }
            // The game may have hidden the window while we were showing it.
            if (!stillWanted) RealShowWindow(hwnd, SW_HIDE);
            CountActivity(hwnd, &Activity::revealed);
            LogVisibilityEvent(L"REVEAL", hwnd);
        } else {
            RealShowWindow(hwnd, SW_HIDE);
            {
                StateLock guard;
                auto it = g_visibility.find(hwnd);
                if (it != g_visibility.end()) {
                    it->second.heldBack = it->second.wantVisible;
                }
            }
            CountActivity(hwnd, &Activity::parked);
            LogVisibilityEvent(L"PARK", hwnd);
        }
    }
}

void ReconcileAllVisibility() {
    if (!g_deferOffscreenShow && !g_hideOffscreenWindows) return;
    std::vector<HWND> windows;
    {
        StateLock guard;
        for (const auto& item : g_visibility) windows.push_back(item.first);
    }
    for (HWND hwnd : windows) ReconcileVisibility(hwnd);
}

// When the mod unloads, windows we are still holding back are shown again so
// the game ends up in the state it asked for.
void RestoreHeldBackWindows() {
    std::vector<std::pair<HWND, int>> held;
    {
        StateLock guard;
        for (auto& item : g_visibility) {
            if (item.second.heldBack && item.second.wantVisible) {
                held.emplace_back(item.first, item.second.showCommand);
            }
            item.second.heldBack = false;
        }
    }
    for (const auto& item : held) {
        if (!IsWindow(item.first)) continue;
        RealShowWindow(item.first, item.second);
        ModLog(L"RESTORE-SHOW HWND=%p", item.first);
    }
}

// The game's own ShowWindow call, for a window of our class. Runs on the
// game's thread and does exactly what the game's call would have done (a
// cross-thread ShowWindow), or nothing when the window must stay hidden.
BOOL HandleGameShowWindow(HWND hwnd, int command) {
    bool visibleNow = IsWindowVisible(hwnd) != FALSE;
    bool show = IsShowCommand(command);
    bool hide = command == SW_HIDE;
    bool wasHeldBack = false;
    {
        StateLock guard;
        auto inserted = g_visibility.emplace(hwnd, VisibilityState());
        VisibilityState& state = inserted.first->second;
        if (inserted.second) state.wantVisible = visibleNow;
        if (show) {
            state.wantVisible = true;
            state.showCommand = command;
        } else if (hide) {
            state.wantVisible = false;
            wasHeldBack = state.heldBack;
            state.heldBack = false;
        }
        if (g_logWindowActivity) {
            Activity& activity = g_activity[hwnd];
            if (hide) ++activity.hide;
            else if (show) ++activity.show;
            else ++activity.showOther;
        }
    }

    if (hide) {
        BOOL previous = RealShowWindow(hwnd, SW_HIDE);
        return wasHeldBack ? TRUE : previous;
    }
    if (!show) return RealShowWindow(hwnd, command);  // minimize, maximize...

    // The game wants the window shown.
    if (IsOnAnyMonitor(hwnd)) {
        BOOL previous = RealShowWindow(hwnd, command);
        StateLock guard;
        auto it = g_visibility.find(hwnd);
        if (it != g_visibility.end()) it->second.heldBack = false;
        return previous;
    }
    if (!visibleNow && g_deferOffscreenShow) {
        {
            StateLock guard;
            auto it = g_visibility.find(hwnd);
            if (it != g_visibility.end()) it->second.heldBack = true;
        }
        CountActivity(hwnd, &Activity::deferred);
        LogVisibilityEvent(L"HOLD", hwnd);
        return FALSE;  // "the window was hidden before"
    }
    if (visibleNow && g_hideOffscreenWindows) {
        RealShowWindow(hwnd, SW_HIDE);
        {
            StateLock guard;
            auto it = g_visibility.find(hwnd);
            if (it != g_visibility.end()) it->second.heldBack = true;
        }
        CountActivity(hwnd, &Activity::parked);
        LogVisibilityEvent(L"PARK", hwnd);
        return TRUE;
    }
    return RealShowWindow(hwnd, command);
}

// ---------------------------------------------------------------------------
// Creation hooks: this is where the taskbar style is fixed.
// ---------------------------------------------------------------------------
struct CreationPlan {
    bool match = false;
    bool dropOwner = false;
    DWORD exStyle = 0;
    HWND owner = nullptr;
};

CreationPlan PlanCreation(bool classMatches, DWORD style, DWORD exStyle,
                          HWND owner) {
    CreationPlan plan;
    plan.match = classMatches && !(style & WS_CHILD);
    plan.exStyle = exStyle;
    plan.owner = owner;
    if (!plan.match) return plan;
    if (g_promoteStyle && g_promoteAtCreation) {
        plan.exStyle = (exStyle | WS_EX_APPWINDOW) &
                       ~static_cast<DWORD>(WS_EX_TOOLWINDOW);
    }
    if (g_experimentalNoOwnerAtCreation && IsExpectedOwner(owner)) {
        plan.dropOwner = true;
        plan.owner = nullptr;
    }
    return plan;
}

void OnWindowCreated(const wchar_t* api, HWND created,
                     const CreationPlan& plan, HWND originalOwner,
                     DWORD style, DWORD requestedExStyle,
                     DWORD creationError) {
    if (!created) {
        ModLog(L"CREATE-%s FAILED requestedOwner=%p override=%d error=%lu",
               api, originalOwner, int(plan.dropOwner), creationError);
        return;
    }
    HWND actualOwner = GetWindow(created, GW_OWNER);
    {
        StateLock guard;
        CreatedInfo& info = g_created[created];
        info.requestedExStyle = requestedExStyle;
        info.appliedExStyle = plan.exStyle;
        info.hasOwner = actualOwner != nullptr;
    }
    EnsureVisibilityState(created, (style & WS_VISIBLE) != 0);
    ModLog(L"CREATE-%s hwnd=%p originalOwner=%p actualOwner=%p override=%d "
           L"style=0x%08X ex=0x%08X->0x%08X windowMonitor=%s ownerMonitor=%s",
           api, created, originalOwner, actualOwner,
           int(plan.dropOwner), static_cast<unsigned>(style),
           static_cast<unsigned>(requestedExStyle),
           static_cast<unsigned>(plan.exStyle),
           MonitorDescriptionForWindow(created).c_str(),
           MonitorDescriptionForWindow(actualOwner).c_str());
}

HWND WINAPI CreateWindowExW_Hook(DWORD exStyle, LPCWSTR className,
    LPCWSTR title, DWORD style, int x, int y, int width, int height,
    HWND owner, HMENU menu, HINSTANCE instance, LPVOID param) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    if (InterlockedCompareExchange(&g_shuttingDown, 0, 0) != 0) {
        return g_CreateWindowExW_Original(
            exStyle, className, title, style, x, y, width, height,
            owner, menu, instance, param);
    }
    bool classMatches = className && !IS_INTRESOURCE(className) &&
                        g_windowClass != L"*" &&
                        _wcsicmp(className, g_windowClass.c_str()) == 0;
    CreationPlan plan = PlanCreation(classMatches, style, exStyle, owner);
    HWND result = g_CreateWindowExW_Original(
        plan.exStyle, className, title, style, x, y, width, height,
        plan.owner, menu, instance, param);
    DWORD creationError = GetLastError();
    if (plan.match && InterlockedCompareExchange(&g_shuttingDown, 0, 0) == 0) {
        OnWindowCreated(L"W", result, plan, owner, style, exStyle,
                        creationError);
    }
    SetLastError(creationError);
    return result;
}

HWND WINAPI CreateWindowExA_Hook(DWORD exStyle, LPCSTR className,
    LPCSTR title, DWORD style, int x, int y, int width, int height,
    HWND owner, HMENU menu, HINSTANCE instance, LPVOID param) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    if (InterlockedCompareExchange(&g_shuttingDown, 0, 0) != 0) {
        return g_CreateWindowExA_Original(
            exStyle, className, title, style, x, y, width, height,
            owner, menu, instance, param);
    }
    bool classMatches = false;
    if (className && !IS_INTRESOURCE(className) && g_windowClass != L"*") {
        wchar_t wide[256] = {};
        classMatches =
            MultiByteToWideChar(CP_ACP, 0, className, -1, wide,
                                ARRAYSIZE(wide)) > 0 &&
            _wcsicmp(wide, g_windowClass.c_str()) == 0;
    }
    CreationPlan plan = PlanCreation(classMatches, style, exStyle, owner);
    HWND result = g_CreateWindowExA_Original(
        plan.exStyle, className, title, style, x, y, width, height,
        plan.owner, menu, instance, param);
    DWORD creationError = GetLastError();
    if (plan.match && InterlockedCompareExchange(&g_shuttingDown, 0, 0) == 0) {
        OnWindowCreated(L"A", result, plan, owner, style, exStyle,
                        creationError);
    }
    SetLastError(creationError);
    return result;
}

// ---------------------------------------------------------------------------
// ShowWindow / SetWindowLongPtrW hooks: counters for the ACTIVITY log, and a
// guard that keeps the taskbar bits if the game ever rewrites GWL_EXSTYLE.
// ---------------------------------------------------------------------------
bool IsForeignThread() {
    return GetCurrentThreadId() != g_workerThreadId.load(std::memory_order_acquire);
}

void RecordStyleCall(HWND hwnd, int index, bool guarded) {
    if (!g_logWindowActivity) return;
    StateLock guard;
    Activity& activity = g_activity[hwnd];
    if (index == GWL_STYLE) ++activity.frameStyle;
    if (index == GWL_EXSTYLE) ++activity.exStyle;
    if (guarded) ++activity.guarded;
}

BOOL WINAPI ShowWindow_Hook(HWND hwnd, int command) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    if (InterlockedCompareExchange(&g_shuttingDown, 0, 0) != 0) {
        return RealShowWindow(hwnd, command);
    }
    DWORD error = GetLastError();
    bool tracked = !g_shuttingDown && IsForeignThread() && IsTrackedClass(hwnd);
    SetLastError(error);
    if (tracked) {
        return HandleGameShowWindow(hwnd, command);
    }
    return RealShowWindow(hwnd, command);
}

// The game moves its windows with SetWindowPos every frame. When a move
// brings a held-back window onto a monitor (or takes a visible one off every
// monitor) the worker thread is woken to act on it.
BOOL WINAPI SetWindowPos_Hook(HWND hwnd, HWND insertAfter, int x, int y,
                              int cx, int cy, UINT flags) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    BOOL result = g_SetWindowPos_Original(hwnd, insertAfter, x, y, cx, cy,
                                          flags);
    if (result && InterlockedCompareExchange(&g_shuttingDown, 0, 0) == 0 &&
        IsForeignThread() &&
        (flags & (SWP_NOMOVE | SWP_NOSIZE)) != (SWP_NOMOVE | SWP_NOSIZE)) {
        DWORD error = GetLastError();
        VisibilityState state;
        if (GetVisibilityState(hwnd, &state) &&
            DecideVisibilityAction(hwnd, state) != VisibilityAction::None) {
            SignalWakeEvent();
        }
        SetLastError(error);
    }
    return result;
}

LONG_PTR WINAPI SetWindowLongPtrW_Hook(HWND hwnd, int index, LONG_PTR value) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    if (InterlockedCompareExchange(&g_shuttingDown, 0, 0) != 0) {
        return g_SetWindowLongPtrW_Original(hwnd, index, value);
    }
    if ((index == GWL_STYLE || index == GWL_EXSTYLE) && IsForeignThread()) {
        DWORD error = GetLastError();
        if (IsTrackedClass(hwnd)) {
            bool guarded = false;
            if (index == GWL_EXSTYLE && g_promoteStyle &&
                g_promoteAtCreation) {
                LONG_PTR fixed = (value | WS_EX_APPWINDOW) &
                                 ~static_cast<LONG_PTR>(WS_EX_TOOLWINDOW);
                guarded = fixed != value;
                value = fixed;
            }
            RecordStyleCall(hwnd, index, guarded);
        }
        SetLastError(error);
    }
    return g_SetWindowLongPtrW_Original(hwnd, index, value);
}

void LogMonitorIfChanged(HWND hwnd, WindowRecord& record) {
    if (!g_logMonitorChanges || !IsWindow(hwnd)) return;
    HMONITOR monitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    HWND owner = GetWindow(hwnd, GW_OWNER);
    HMONITOR ownerMonitor = owner ? MonitorFromWindow(
        owner, MONITOR_DEFAULTTONEAREST) : nullptr;
    if (monitor == record.lastMonitor && owner == record.lastOwner &&
        ownerMonitor == record.lastOwnerMonitor) return;
    RECT bounds{};
    GetWindowRect(hwnd, &bounds);
    ModLog(L"MONITOR hwnd=%p owner=%p rect=[%ld,%ld,%ld,%ld] "
           L"windowMonitor=%s ownerMonitor=%s",
           hwnd, owner, bounds.left, bounds.top, bounds.right, bounds.bottom,
           MonitorDescription(monitor).c_str(),
           MonitorDescription(ownerMonitor).c_str());
    record.lastMonitor = monitor;
    record.lastOwner = owner;
    record.lastOwnerMonitor = ownerMonitor;
}

// Prints one ACTIVITY line per second for each window the game touched.
void FlushActivityLog(ULONGLONG& lastLogAt, ULONGLONG now) {
    if (!g_logWindowActivity || now - lastLogAt < 1000) return;
    unsigned long elapsed = static_cast<unsigned long>(now - lastLogAt);
    lastLogAt = now;

    std::vector<std::pair<HWND, Activity>> snapshot;
    {
        StateLock guard;
        for (auto it = g_activity.begin(); it != g_activity.end();) {
            if (!IsWindow(it->first)) {
                it = g_activity.erase(it);
                continue;
            }
            if (it->second.any()) {
                snapshot.emplace_back(it->first, it->second);
                it->second = Activity();
            }
            ++it;
        }
    }
    for (const auto& item : snapshot) {
        const Activity& a = item.second;
        ModLog(L"ACTIVITY hwnd=%p over=%lums show=%u hide=%u otherShow=%u "
               L"style=%u exstyle=%u guarded=%u deferred=%u revealed=%u "
               L"parked=%u visible=%d",
               item.first, elapsed, a.show, a.hide, a.showOther,
               a.frameStyle, a.exStyle, a.guarded, a.deferred, a.revealed,
               a.parked, int(IsWindowVisible(item.first) != FALSE));
    }
}

void ForgetDeadWindowState() {
    StateLock guard;
    for (auto it = g_created.begin(); it != g_created.end();) {
        if (!IsWindow(it->first)) it = g_created.erase(it);
        else ++it;
    }
    for (auto it = g_visibility.begin(); it != g_visibility.end();) {
        if (!IsWindow(it->first)) it = g_visibility.erase(it);
        else ++it;
    }
}

// ---------------------------------------------------------------------------
// Window discovery (safety net)
// ---------------------------------------------------------------------------
bool IsOurWindow(HWND hwnd, bool requireVisible) {
    if (!IsWindow(hwnd)) return false;

    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid != GetCurrentProcessId()) return false;

    LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_STYLE);
    if (style & WS_CHILD) return false;
    if (GetAncestor(hwnd, GA_ROOT) != hwnd) return false;
    if (requireVisible && !IsWindowVisible(hwnd)) return false;

    wchar_t className[256] = {};
    if (!GetClassNameW(hwnd, className, ARRAYSIZE(className))) return false;
    if (g_windowClass != L"*" &&
        _wcsicmp(className, g_windowClass.c_str()) != 0) {
        return false;
    }
    if (g_windowClass == L"*" && GetWindowTextLengthW(hwnd) == 0)
        return false;

    // The size filter is only for discovery, not property restoration. A game
    // window may shrink or hide after we assign it a temporary AppUserModelID.
    if (requireVisible && !IsIconic(hwnd)) {
        RECT rect;
        if (!GetWindowRect(hwnd, &rect) ||
            rect.right <= rect.left || rect.bottom <= rect.top) {
            return false;
        }
    }
    return true;
}

// Collects every matching window, visible or hidden. Hidden windows are
// promoted silently, which is why short-lived windows cannot slip through.
// The "*" diagnostic class stays limited to visible windows because it would
// otherwise also grab hidden helper windows such as IME windows.
BOOL CALLBACK CollectMatchingWindow(HWND hwnd, LPARAM parameter) {
    auto* windows = reinterpret_cast<std::vector<HWND>*>(parameter);
    if (IsOurWindow(hwnd, g_windowClass == L"*")) windows->push_back(hwnd);
    return TRUE;
}

bool IsHostCandidate(HWND hwnd) {
    if (!IsWindow(hwnd) || !IsWindowVisible(hwnd)) return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid != GetCurrentProcessId()) return false;
    if ((GetWindowLongPtrW(hwnd, GWL_STYLE) & WS_CHILD) ||
        GetAncestor(hwnd, GA_ROOT) != hwnd) {
        return false;
    }
    wchar_t className[256] = {};
    return GetClassNameW(hwnd, className, ARRAYSIZE(className)) &&
           _wcsicmp(className, g_hostWindowClass.c_str()) == 0;
}

BOOL CALLBACK CollectHostWindow(HWND hwnd, LPARAM parameter) {
    auto* windows = reinterpret_cast<std::vector<HWND>*>(parameter);
    if (IsHostCandidate(hwnd)) windows->push_back(hwnd);
    return TRUE;
}

// ---------------------------------------------------------------------------
// Host (UnityWndClass) button suppression
// ---------------------------------------------------------------------------
void SuppressHost(HWND hwnd, HostRecord& record, ITaskbarList* taskbar) {
    record.originalExStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    record.suppressedExStyle =
        (record.originalExStyle & ~WS_EX_APPWINDOW) | WS_EX_TOOLWINDOW;

    bool shouldChange = record.originalExStyle != record.suppressedExStyle;
    bool wasVisible = IsWindowVisible(hwnd) != FALSE;
    bool bounceVisibility =
        shouldChange && g_refreshVisibility && wasVisible && !taskbar;
    if (bounceVisibility) {
        SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                         SWP_NOACTIVATE | SWP_HIDEWINDOW);
    }

    if (shouldChange) {
        SetLastError(ERROR_SUCCESS);
        LONG_PTR previous = SetWindowLongPtrW(
            hwnd, GWL_EXSTYLE, record.suppressedExStyle);
        DWORD error = GetLastError();
        if (previous == 0 && error != ERROR_SUCCESS) {
            ModLog(L"HOST SUPPRESS FAILED HWND=%p error=%lu", hwnd, error);
        } else {
            record.changedStyle = true;
            SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                             SWP_NOACTIVATE | SWP_FRAMECHANGED);
        }
    }

    if (bounceVisibility) {
        SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                         SWP_NOACTIVATE | SWP_SHOWWINDOW);
    } else if (taskbar && record.changedStyle && wasVisible) {
        taskbar->DeleteTab(hwnd);
    }
    ModLog(L"HOST SUPPRESS HWND=%p owner=%p ex=0x%08X -> 0x%08X "
           L"actual=0x%08X changed=%d taskbar=%d bounce=%d",
           hwnd, GetWindow(hwnd, GW_OWNER),
           static_cast<unsigned>(record.originalExStyle),
           static_cast<unsigned>(record.suppressedExStyle),
           static_cast<unsigned>(GetWindowLongPtrW(hwnd, GWL_EXSTYLE)),
           int(record.changedStyle), int(taskbar != nullptr),
           int(bounceVisibility));
}

void RestoreHost(HWND hwnd, HostRecord& record, ITaskbarList* taskbar) {
    bool sameHwnd = IsWindow(hwnd) &&
        GetPropW(hwnd, kHostMarker) == reinterpret_cast<HANDLE>(&record);
    if (!sameHwnd) return;

    LONG_PTR current = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    constexpr LONG_PTR mask = WS_EX_APPWINDOW | WS_EX_TOOLWINDOW;
    // Restore whenever we added WS_EX_TOOLWINDOW and it is still present,
    // even if Unity touched WS_EX_APPWINDOW while the window was suppressed.
    bool stillSuppressed =
        (current & mask) == (record.suppressedExStyle & mask) ||
        (!(record.originalExStyle & WS_EX_TOOLWINDOW) &&
         (current & WS_EX_TOOLWINDOW) != 0);
    bool canRestore = record.changedStyle && stillSuppressed;
    bool wasVisible = IsWindowVisible(hwnd) != FALSE;
    bool bounceVisibility =
        canRestore && g_refreshVisibility && wasVisible && !taskbar;
    if (bounceVisibility) {
        SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                         SWP_NOACTIVATE | SWP_HIDEWINDOW);
    }

    if (canRestore) {
        // Preserve all styles the game changed except the two we own.
        LONG_PTR restored = (current & ~mask) |
                            (record.originalExStyle & mask);
        SetLastError(ERROR_SUCCESS);
        LONG_PTR previous = SetWindowLongPtrW(hwnd, GWL_EXSTYLE, restored);
        DWORD error = GetLastError();
        if (previous == 0 && error != ERROR_SUCCESS) {
            ModLog(L"HOST RESTORE FAILED HWND=%p error=%lu", hwnd, error);
        } else {
            SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                             SWP_NOACTIVATE | SWP_FRAMECHANGED);
            ModLog(L"HOST RESTORE HWND=%p ex=0x%08X taskbar=%d bounce=%d",
                   hwnd, static_cast<unsigned>(restored),
                   int(taskbar != nullptr), int(bounceVisibility));
        }
    } else if (record.changedStyle) {
        ModLog(L"HOST RESTORE SKIPPED HWND=%p; game changed bits ex=0x%08X",
               hwnd, static_cast<unsigned>(current));
    }

    if (bounceVisibility) {
        SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                         SWP_NOACTIVATE | SWP_SHOWWINDOW);
    } else if (taskbar && canRestore && IsWindowVisible(hwnd)) {
        taskbar->AddTab(hwnd);
    }
    RemovePropW(hwnd, kHostMarker);
}

// ---------------------------------------------------------------------------
// Per-window promotion (used by the safety-net scan)
// ---------------------------------------------------------------------------
bool SaveAndSetAppId(HWND hwnd, WindowRecord& record) {
    if (!g_forceUniqueAppIds) return true;

    IPropertyStore* store = nullptr;
    HRESULT hr = SHGetPropertyStoreForWindow(
        hwnd, IID_PPV_ARGS(&store));
    if (FAILED(hr)) {
        ModLog(L"AppID property store failed HWND=%p hr=0x%08X",
               hwnd, static_cast<unsigned>(hr));
        return false;
    }

    hr = store->GetValue(kAppUserModelId, &record.oldAppId);
    if (SUCCEEDED(hr)) {
        record.savedAppId = true;
        record.assignedAppId = L"Windhawk.RhythmDoctor.MultiWindow." +
                               std::to_wstring(GetCurrentProcessId()) + L"." +
                               std::to_wstring(
                                   reinterpret_cast<uintptr_t>(hwnd));
        PROPVARIANT value;
        PropVariantInit(&value);
        value.vt = VT_LPWSTR;
        value.pwszVal = const_cast<LPWSTR>(record.assignedAppId.c_str());
        hr = store->SetValue(kAppUserModelId, value);
        if (SUCCEEDED(hr)) {
            record.changedAppId = true;
            HRESULT commit = store->Commit();
            if (FAILED(commit)) {
                ModLog(L"AppID commit HWND=%p hr=0x%08X",
                       hwnd, static_cast<unsigned>(commit));
            } else {
                ModLog(L"AppID HWND=%p applied=%s",
                       hwnd, record.assignedAppId.c_str());
            }
        }
    }

    store->Release();
    if (FAILED(hr)) {
        ModLog(L"AppID set failed HWND=%p hr=0x%08X",
               hwnd, static_cast<unsigned>(hr));
    }
    return SUCCEEDED(hr);
}

void RestoreAppId(HWND hwnd, WindowRecord& record) {
    if (!record.changedAppId || !record.savedAppId ||
        GetPropW(hwnd, kWindowMarker) !=
            reinterpret_cast<HANDLE>(&record)) {
        return;
    }

    IPropertyStore* store = nullptr;
    if (SUCCEEDED(SHGetPropertyStoreForWindow(
            hwnd, IID_PPV_ARGS(&store)))) {
        PROPVARIANT current;
        PropVariantInit(&current);
        HRESULT hr = store->GetValue(kAppUserModelId, &current);
        // If the game replaced the value after us, preserve its newer choice.
        if (SUCCEEDED(hr) && current.vt == VT_LPWSTR &&
            current.pwszVal &&
            record.assignedAppId == current.pwszVal) {
            hr = store->SetValue(kAppUserModelId, record.oldAppId);
            if (SUCCEEDED(hr)) hr = store->Commit();
            if (FAILED(hr)) {
                ModLog(L"AppID restore failed HWND=%p hr=0x%08X",
                       hwnd, static_cast<unsigned>(hr));
            }
        }
        PropVariantClear(&current);
        store->Release();
    }
    record.changedAppId = false;
}

// initial=true: first time we see the window. initial=false: the game reset
// the taskbar bits and we put them back.
void PromoteWindow(HWND hwnd, WindowRecord& record, bool initial) {
    LONG_PTR current = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    if (initial && !record.createdPromoted) record.originalExStyle = current;

    LONG_PTR desired = current;
    if (g_promoteStyle) {
        desired = (current | WS_EX_APPWINDOW) &
                  ~static_cast<LONG_PTR>(WS_EX_TOOLWINDOW);
    }
    record.promotedExStyle = desired;
    if (initial && record.createdPromoted) {
        // The creation hook already did the work; remember that we own it.
        record.changedStyle = (record.originalExStyle & kTaskbarStyleBits) !=
                              (desired & kTaskbarStyleBits);
    }

    bool styleChanged = desired != current;
    bool wasVisible = IsWindowVisible(hwnd) != FALSE;
    bool wasMinimized = IsIconic(hwnd) != FALSE;
    // Hidden windows need no refresh: the shell evaluates them when they are
    // shown. Only a window that is already on screen has to be bounced.
    bool refresh = g_refreshVisibility && wasVisible &&
                   (styleChanged || (initial && record.changedAppId));

    if (refresh) ShowWindow(hwnd, SW_HIDE);

    if (styleChanged) {
        SetLastError(ERROR_SUCCESS);
        LONG_PTR previous = SetWindowLongPtrW(
            hwnd, GWL_EXSTYLE, desired);
        DWORD error = GetLastError();
        if (previous == 0 && error != ERROR_SUCCESS) {
            ModLog(L"STYLE FAILED HWND=%p error=%lu", hwnd, error);
        } else {
            record.changedStyle = true;
            if (!SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                              SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                                  SWP_NOACTIVATE | SWP_FRAMECHANGED)) {
                ModLog(L"FRAMECHANGED failed HWND=%p error=%lu",
                       hwnd, GetLastError());
            }
        }
    }

    if (refresh) {
        ShowWindow(hwnd, wasMinimized ? SW_SHOWMINNOACTIVE : SW_SHOWNA);
    }

    ModLog(L"STYLE HWND=%p owner=%p ex=0x%08X -> 0x%08X "
           L"actual=0x%08X changed=%d refresh=%d visible=%d initial=%d "
           L"atCreation=%d",
           hwnd, GetWindow(hwnd, GW_OWNER),
           static_cast<unsigned>(record.originalExStyle),
           static_cast<unsigned>(record.promotedExStyle),
           static_cast<unsigned>(GetWindowLongPtrW(hwnd, GWL_EXSTYLE)),
           int(record.changedStyle), int(refresh), int(wasVisible),
           int(initial), int(record.createdPromoted));
}

bool AdoptWindow(HWND hwnd,
                 std::map<HWND, std::unique_ptr<WindowRecord>>& tracked) {
    auto record = std::make_unique<WindowRecord>();
    if (!SetPropW(hwnd, kWindowMarker,
                  reinterpret_cast<HANDLE>(record.get()))) {
        ModLog(L"SetProp failed HWND=%p error=%lu", hwnd, GetLastError());
        return false;
    }

    EnsureVisibilityState(hwnd, IsWindowVisible(hwnd) != FALSE);
    CreatedInfo created;
    bool hasCreated = LookupCreated(hwnd, &created);
    if (hasCreated) {
        record->createdPromoted = true;
        record->originalExStyle = created.requestedExStyle;
        record->originallyTaskbarEligible = StyleIsTaskbarEligible(
            created.requestedExStyle, created.hasOwner);
    } else {
        record->originallyTaskbarEligible = IsNormallyTaskbarEligible(hwnd);
    }
    SaveAndSetAppId(hwnd, *record);
    ModLog(L"TRACK HWND=%p source=%s visible=%d normallyEligible=%d",
           hwnd, hasCreated ? L"creation-hook" : L"scan",
           int(IsWindowVisible(hwnd) != FALSE),
           int(record->originallyTaskbarEligible));
    PromoteWindow(hwnd, *record, true);
    tracked.emplace(hwnd, std::move(record));
    return true;
}

void RemoveRegistration(ITaskbarList* taskbar, HWND hwnd,
                        WindowRecord& record) {
    bool stillOurWindow = IsWindow(hwnd) &&
        GetPropW(hwnd, kWindowMarker) ==
            reinterpret_cast<HANDLE>(&record);

    // DeleteTab is also necessary for HWNDs destroyed between scans. Guard
    // against inadvertently touching a different window that reused its HWND.
    if (taskbar && record.registered &&
        (!IsWindow(hwnd) || stillOurWindow)) {
        HRESULT hr = taskbar->DeleteTab(hwnd);
        ModLog(L"DeleteTab HWND=%p hr=0x%08X",
               hwnd, static_cast<unsigned>(hr));
    }

    bool refresh = stillOurWindow && g_refreshVisibility &&
                   (record.changedStyle || record.changedAppId) &&
                   IsWindowVisible(hwnd);
    bool wasMinimized = refresh && IsIconic(hwnd);
    if (refresh) ShowWindow(hwnd, SW_HIDE);

    RestoreAppId(hwnd, record);

    if (stillOurWindow && record.changedStyle) {
        LONG_PTR now = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
        constexpr LONG_PTR changedBits = WS_EX_APPWINDOW | WS_EX_TOOLWINDOW;
        if ((now & changedBits) ==
            (record.promotedExStyle & changedBits)) {
            // Keep unrelated style changes made by the game in the meantime.
            LONG_PTR restored = (now & ~changedBits) |
                                (record.originalExStyle & changedBits);
            SetLastError(ERROR_SUCCESS);
            LONG_PTR previous = SetWindowLongPtrW(
                hwnd, GWL_EXSTYLE, restored);
            DWORD error = GetLastError();
            if (previous == 0 && error != ERROR_SUCCESS) {
                ModLog(L"STYLE RESTORE FAILED HWND=%p error=%lu",
                       hwnd, error);
            } else {
                SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                             SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                                 SWP_NOACTIVATE | SWP_FRAMECHANGED);
                ModLog(L"STYLE RESTORE HWND=%p ex=0x%08X",
                       hwnd, static_cast<unsigned>(restored));
            }
        } else {
            ModLog(L"STYLE RESTORE SKIPPED HWND=%p; game changed bits",
                   hwnd);
        }
    }

    if (refresh) {
        ShowWindow(hwnd, wasMinimized ? SW_SHOWMINNOACTIVE : SW_SHOWNA);
    }

    // Recreate a naturally eligible button after restoring its original ID.
    // For an owned/tool window, doing this would leave an unwanted extra tab.
    if (taskbar && record.registered && record.originallyTaskbarEligible &&
        stillOurWindow && IsOurWindow(hwnd, true)) {
        taskbar->AddTab(hwnd);
    }
    if (stillOurWindow) RemovePropW(hwnd, kWindowMarker);
    record.registered = false;
}

DWORD WINAPI WorkerThread(LPVOID) {
    g_workerThreadId.store(GetCurrentThreadId(), std::memory_order_release);
    // The worker reacts to window moves from the hooks; keep that snappy.
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(hr)) {
        ModLog(L"CoInitializeEx failed: 0x%08X", static_cast<unsigned>(hr));
        return 0;
    }

    std::map<HWND, std::unique_ptr<WindowRecord>> tracked;
    std::map<HWND, std::unique_ptr<HostRecord>> hostWindows;
    ITaskbarList* taskbar = nullptr;
    HWND previousTaskbar = nullptr;
    bool missingHostLogged = false;
    ULONGLONG lastAuxiliaryVisibleAt = 0;
    ULONGLONG lastActivityLogAt = GetTickCount64();

    bool running = true;
    while (running) {
        HWND shellTaskbar = FindWindowW(L"Shell_TrayWnd", nullptr);
        if (shellTaskbar != previousTaskbar) {
            ModLog(L"Taskbar changed: %p -> %p",
                   previousTaskbar, shellTaskbar);
            previousTaskbar = shellTaskbar;
            for (auto& item : tracked) item.second->registered = false;
            if (taskbar) {
                taskbar->Release();
                taskbar = nullptr;
            }
        }

        if ((g_useAddTab || g_suppressHostEntry) && shellTaskbar && !taskbar) {
            hr = CoCreateInstance(CLSID_TaskbarList, nullptr,
                                  CLSCTX_INPROC_SERVER,
                                  IID_PPV_ARGS(&taskbar));
            if (SUCCEEDED(hr)) hr = taskbar->HrInit();
            if (FAILED(hr)) {
                ModLog(L"Taskbar COM init failed: 0x%08X",
                       static_cast<unsigned>(hr));
                if (taskbar) taskbar->Release();
                taskbar = nullptr;
            }
        }

        // Every extra window that currently exists (hidden or not), and the
        // subset that is on screen right now.
        std::vector<HWND> matchingWindows;
        EnumWindows(CollectMatchingWindow,
                    reinterpret_cast<LPARAM>(&matchingWindows));
        std::vector<HWND> visibleWindows;
        for (HWND hwnd : matchingWindows) {
            if (IsOurWindow(hwnd, true)) visibleWindows.push_back(hwnd);
        }
        ULONGLONG scanTime = GetTickCount64();
        if (!visibleWindows.empty()) lastAuxiliaryVisibleAt = scanTime;

        // Forget windows that were destroyed (or stopped being ours). A window
        // being merely hidden is NOT a reason to forget it: the game toggles
        // visibility all the time and the taskbar style must survive that.
        for (auto it = tracked.begin(); it != tracked.end();) {
            HWND hwnd = it->first;
            WindowRecord& record = *it->second;
            bool stillOurWindow = IsOurWindow(hwnd, false) &&
                GetPropW(hwnd, kWindowMarker) ==
                    reinterpret_cast<HANDLE>(&record);
            if (!stillOurWindow) {
                RemoveRegistration(taskbar, hwnd, record);
                it = tracked.erase(it);
            } else {
                ++it;
            }
        }
        ForgetDeadWindowState();

        for (HWND hwnd : matchingWindows) {
            auto it = tracked.find(hwnd);
            if (it == tracked.end()) {
                if (!AdoptWindow(hwnd, tracked)) continue;
                it = tracked.find(hwnd);
                if (it == tracked.end()) continue;
            }
            WindowRecord& record = *it->second;

            // Safety net: put the taskbar bits back if something reset them.
            // Retry at most once per second so a failing call cannot flood
            // the log.
            if (g_promoteStyle) {
                LONG_PTR ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
                bool lost = !(ex & WS_EX_APPWINDOW) ||
                            (ex & WS_EX_TOOLWINDOW);
                if (lost && scanTime - record.lastStyleAttempt >= 1000) {
                    record.lastStyleAttempt = scanTime;
                    ModLog(L"STYLE LOST HWND=%p ex=0x%08X; applying again",
                           hwnd, static_cast<unsigned>(ex));
                    PromoteWindow(hwnd, record, false);
                }
            }

            if (std::find(visibleWindows.begin(), visibleWindows.end(),
                          hwnd) != visibleWindows.end()) {
                LogMonitorIfChanged(hwnd, record);
            }
            if (g_useAddTab && taskbar && !record.registered) {
                ULONGLONG now = GetTickCount64();
                if (!record.lastRegistrationAttempt ||
                    now - record.lastRegistrationAttempt >= 1500) {
                    record.lastRegistrationAttempt = now;
                    // Re-register already eligible windows under the new
                    // AppID, rather than trusting live regrouping.
                    if (record.originallyTaskbarEligible &&
                        record.changedAppId) {
                        taskbar->DeleteTab(hwnd);
                    }
                    hr = taskbar->AddTab(hwnd);
                    record.registered = SUCCEEDED(hr);
                    ModLog(L"AddTab HWND=%p hr=0x%08X",
                           hwnd, static_cast<unsigned>(hr));
                }
            }
        }

        std::vector<HWND> visibleHosts;
        bool gamePaused = g_gamePaused.load(std::memory_order_acquire);
        bool hostGracePeriod = !gamePaused &&
                               visibleWindows.empty() &&
                               !hostWindows.empty() &&
                               lastAuxiliaryVisibleAt &&
                               scanTime - lastAuxiliaryVisibleAt <
                                   g_hostRestoreGraceMs;
        // Never suppress the only natural taskbar entry unless we are also
        // promoting the auxiliary HWNDs, and always restore it immediately
        // while the game is paused so the pause menu has its taskbar button.
        if (g_suppressHostEntry && g_promoteStyle && !gamePaused &&
            (!visibleWindows.empty() || hostGracePeriod)) {
            EnumWindows(CollectHostWindow,
                        reinterpret_cast<LPARAM>(&visibleHosts));
            if (visibleHosts.empty() && !missingHostLogged) {
                ModLog(L"HOST NOT FOUND class=%s (%Iu auxiliary windows visible)",
                       g_hostWindowClass.c_str(), visibleWindows.size());
                missingHostLogged = true;
            } else if (!visibleHosts.empty()) {
                missingHostLogged = false;
            }
        } else {
            missingHostLogged = false;
        }

        for (auto it = hostWindows.begin(); it != hostWindows.end();) {
            if (std::find(visibleHosts.begin(), visibleHosts.end(),
                          it->first) == visibleHosts.end()) {
                RestoreHost(it->first, *it->second, taskbar);
                it = hostWindows.erase(it);
            } else {
                ++it;
            }
        }

        for (HWND hwnd : visibleHosts) {
            if (hostWindows.find(hwnd) != hostWindows.end()) continue;
            auto record = std::make_unique<HostRecord>();
            if (!SetPropW(hwnd, kHostMarker,
                          reinterpret_cast<HANDLE>(record.get()))) {
                ModLog(L"HOST SetProp failed HWND=%p error=%lu",
                       hwnd, GetLastError());
                continue;
            }
            SuppressHost(hwnd, *record, taskbar);
            hostWindows.emplace(hwnd, std::move(record));
        }

        ReconcileAllVisibility();
        FlushActivityLog(lastActivityLogAt, GetTickCount64());

        // Sleep until the next scan, but wake up at once when a hook reports
        // that a window moved onto or off a monitor or pause state changed.
        ULONGLONG deadline = GetTickCount64() + g_pollMs;
        for (;;) {
            if (g_gamePaused.load(std::memory_order_acquire) != gamePaused) {
                break;
            }
            ULONGLONG nowTick = GetTickCount64();
            if (nowTick >= deadline) break;
            HANDLE handles[2] = {g_stopEvent, g_wakeEvent};
            DWORD wait = WaitForMultipleObjects(
                2, handles, FALSE, static_cast<DWORD>(deadline - nowTick));
            if (wait == WAIT_OBJECT_0) {
                running = false;
                break;
            }
            if (wait == WAIT_OBJECT_0 + 1) {
                ReconcileAllVisibility();
                if (g_gamePaused.load(std::memory_order_acquire) != gamePaused) {
                    break;
                }
                continue;
            }
            break;  // timeout: scan again
        }
    }

    for (auto& item : hostWindows) {
        RestoreHost(item.first, *item.second, taskbar);
    }
    for (auto& item : tracked) {
        RemoveRegistration(taskbar, item.first, *item.second);
    }
    RestoreHeldBackWindows();
    if (taskbar) taskbar->Release();
    CoUninitialize();
    return 0;
}


// ---------------------------------------------------------------------------
// Real desktop wallpaper color/hue sync (v0.8)
//
// Reads Rhythm Doctor's live simulated desktop color
// (`scnGame.simulateWD.background.m_Color`) via Mono's embedded C API in
// `mono-2.0-bdwgc.dll` whenever `scnGame.windowChoreographer` is a
// `RealWindowChoreographer`, and renders a GPU-accelerated Direct2D effect
// directly behind desktop icons (Windows 11 24H2/26100/26200+ raised desktop
// and classic Windows 10/11 WorkerW).
// ---------------------------------------------------------------------------
namespace wallpaper_sync {

constexpr GUID kClsidD2D1ColorMatrix = {
    0x921f03d6, 0x641c, 0x47df,
    {0x85, 0x2d, 0xb4, 0xbb, 0x61, 0x53, 0xae, 0x11}};
constexpr GUID kClsidD2D1HueRotation = {
    0x0f4458ec, 0x4b32, 0x491b,
    {0x9e, 0x85, 0xbd, 0x73, 0xf4, 0x4d, 0x3e, 0xb6}};
constexpr wchar_t kWallpaperHostClass[] = L"WindhawkRDWallpaperHost";

struct UnityColor {
    float r = 1.0f;
    float g = 1.0f;
    float b = 1.0f;
    float a = 1.0f;
};

struct HsvColor {
    float h = 0.0f;  // degrees [0, 360)
    float s = 0.0f;  // [0, 1]
    float v = 0.0f;  // [0, 1]
};

float Clamp01(float x) {
    return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x);
}

float ColorDistanceRgb(const UnityColor& a, const UnityColor& b) {
    float dr = std::fabs(a.r - b.r);
    float dg = std::fabs(a.g - b.g);
    float db = std::fabs(a.b - b.b);
    return std::max(dr, std::max(dg, db));
}

HsvColor RgbToHsv(const UnityColor& c) {
    float r = Clamp01(c.r);
    float g = Clamp01(c.g);
    float b = Clamp01(c.b);
    float maxC = std::max(r, std::max(g, b));
    float minC = std::min(r, std::min(g, b));
    float delta = maxC - minC;

    HsvColor out;
    out.v = maxC;
    out.s = (maxC > 1e-5f) ? (delta / maxC) : 0.0f;
    if (delta <= 1e-5f) {
        out.h = 0.0f;
    } else if (maxC == r) {
        out.h = 60.0f * std::fmod(((g - b) / delta), 6.0f);
    } else if (maxC == g) {
        out.h = 60.0f * (((b - r) / delta) + 2.0f);
    } else {
        out.h = 60.0f * (((r - g) / delta) + 4.0f);
    }
    if (out.h < 0.0f) out.h += 360.0f;
    return out;
}

template <typename T>
void SafeRelease(T*& ptr) {
    if (ptr) {
        ptr->Release();
        ptr = nullptr;
    }
}

// ---------------------------------------------------------------------------
// Mono C API reader for Rhythm Doctor's live DesktopColor state
// ---------------------------------------------------------------------------
struct MonoDomain;
struct MonoThread;
struct MonoAssembly;
struct MonoImage;
struct MonoClass;
struct MonoClassField;
struct MonoVTable;
struct MonoObject;

using mono_get_root_domain_t = MonoDomain* (*)(void);
using mono_thread_attach_t = MonoThread* (*)(MonoDomain*);
using mono_thread_detach_t = void (*)(MonoThread*);
using mono_assembly_foreach_t = void (*)(void (*)(void*, void*), void*);
using mono_assembly_get_image_t = MonoImage* (*)(MonoAssembly*);
using mono_image_get_name_t = const char* (*)(MonoImage*);
using mono_class_from_name_t = MonoClass* (*)(MonoImage*, const char*, const char*);
using mono_class_get_parent_t = MonoClass* (*)(MonoClass*);
using mono_class_get_field_from_name_t = MonoClassField* (*)(MonoClass*, const char*);
using mono_field_get_value_t = void (*)(MonoObject*, MonoClassField*, void*);
using mono_field_static_get_value_t = void (*)(MonoVTable*, MonoClassField*, void*);
using mono_class_vtable_t = MonoVTable* (*)(MonoDomain*, MonoClass*);
using mono_object_get_class_t = MonoClass* (*)(MonoObject*);
using mono_jit_cleanup_t = void (*)(MonoDomain*);
using FreeLibrary_t = BOOL(WINAPI*)(HMODULE);

mono_jit_cleanup_t g_mono_jit_cleanup_Original = nullptr;
FreeLibrary_t g_FreeLibrary_Original = nullptr;

void StopMonoPollWorkerForUnload(bool markUnloaded) {
    g_monoShuttingDown.store(true, std::memory_order_release);
    if (markUnloaded) {
        g_monoUnloaded.store(true, std::memory_order_release);
    }
    HANDLE hDupThread = nullptr;
    AcquireSRWLockShared(&g_monoLifecycleLock);
    if (g_monoStopEvent) {
        SetEvent(g_monoStopEvent);
    }
    if (g_monoPollWorker) {
        DuplicateHandle(GetCurrentProcess(), g_monoPollWorker,
                        GetCurrentProcess(), &hDupThread, SYNCHRONIZE,
                        FALSE, 0);
    }
    ReleaseSRWLockShared(&g_monoLifecycleLock);

    DWORD pollTid = g_monoPollThreadId.load(std::memory_order_acquire);
    if (hDupThread) {
        if (GetCurrentThreadId() != pollTid) {
            WaitForSingleObject(hDupThread, 2000);
        }
        CloseHandle(hDupThread);
    }
}

void mono_jit_cleanup_Hook(MonoDomain* domain) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    // Detach and stop the Mono poll worker BEFORE Unity tears down the domain
    // and unloads mono-2.0-bdwgc.dll, preventing exit-time crashes.
    StopMonoPollWorkerForUnload(/*markUnloaded=*/false);
    g_monoUnloaded.store(true, std::memory_order_release);
    if (g_mono_jit_cleanup_Original) {
        g_mono_jit_cleanup_Original(domain);
    }
}

BOOL WINAPI FreeLibrary_Hook(HMODULE hLibModule) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    HMODULE trackedMono = g_monoModule.load(std::memory_order_acquire);
    const bool isTrackedMono = (trackedMono && hLibModule == trackedMono);
    if (isTrackedMono) {
        StopMonoPollWorkerForUnload(/*markUnloaded=*/true);
    }
    BOOL result = g_FreeLibrary_Original ? g_FreeLibrary_Original(hLibModule) : FALSE;
    if (isTrackedMono && result) {
        HMODULE probe = nullptr;
        const bool stillLoaded =
            GetModuleHandleExW(
                GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                    GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                reinterpret_cast<LPCWSTR>(trackedMono), &probe) &&
            probe == trackedMono;
        if (!stillLoaded) {
            g_monoModule.compare_exchange_strong(
                trackedMono, nullptr, std::memory_order_acq_rel);
        }
    }
    return result;
}

void TryHookMonoJitCleanup(HMODULE mono, bool applyNow) {
    if (!mono || g_monoCleanupHooked.load(std::memory_order_acquire)) return;
    if (g_hookDrain.IsUnloading() ||
        InterlockedCompareExchange(&g_shuttingDown, 0, 0) != 0) {
        return;
    }
    FARPROC cleanupFn = GetProcAddress(mono, "mono_jit_cleanup");
    if (!cleanupFn) return;
    AcquireSRWLockExclusive(&g_monoHookOpLock);
    if (g_hookDrain.IsUnloading() ||
        InterlockedCompareExchange(&g_shuttingDown, 0, 0) != 0 ||
        g_monoCleanupHooked.load(std::memory_order_acquire)) {
        ReleaseSRWLockExclusive(&g_monoHookOpLock);
        return;
    }
    bool expected = false;
    if (!g_monoCleanupHooked.compare_exchange_strong(
            expected, true, std::memory_order_acq_rel)) {
        ReleaseSRWLockExclusive(&g_monoHookOpLock);
        return;
    }
    if (!Wh_SetFunctionHook(
            reinterpret_cast<void*>(cleanupFn),
            reinterpret_cast<void*>(mono_jit_cleanup_Hook),
            reinterpret_cast<void**>(&g_mono_jit_cleanup_Original))) {
        ModLog(L"WALLPAPER: Failed to hook mono_jit_cleanup");
        g_monoCleanupHooked.store(false, std::memory_order_release);
        ReleaseSRWLockExclusive(&g_monoHookOpLock);
        return;
    }
    // Release g_monoHookOpLock before calling Wh_ApplyHookOperations() so
    // Wh_ModBeforeUninit cannot AB-BA deadlock with Windhawk's hook lock.
    ReleaseSRWLockExclusive(&g_monoHookOpLock);
    if (applyNow && !Wh_ApplyHookOperations()) {
        ModLog(L"WALLPAPER: Wh_ApplyHookOperations failed for mono_jit_cleanup");
        Wh_RemoveFunctionHook(reinterpret_cast<void*>(cleanupFn));
        g_monoCleanupHooked.store(false, std::memory_order_release);
        return;
    }
}

struct GameDesktopState {
    bool inRealDesktopLevel = false;
    bool paused = false;
    bool hasDefaultColor = false;
    void* gameInstance = nullptr;
    UnityColor bgColor{};
    UnityColor defaultColor{};
};

class MonoDesktopReader {
 public:
    ~MonoDesktopReader() { Detach(); }

    bool IsMonoAlive() const {
        if (g_monoUnloaded.load(std::memory_order_acquire)) return false;
        if (!m_monoModule) return false;
        return GetModuleHandleW(L"mono-2.0-bdwgc.dll") == m_monoModule;
    }

    void Detach() {
        if (m_attachedThread && m_mono_thread_detach && IsMonoAlive()) {
            m_mono_thread_detach(m_attachedThread);
        }
        m_attachedThread = nullptr;
    }

    bool Poll(GameDesktopState& out) {
        out = GameDesktopState{};
        if (g_monoShuttingDown.load(std::memory_order_acquire) ||
            g_monoUnloaded.load(std::memory_order_acquire)) {
            return false;
        }
        if (!EnsureInitialized()) return false;
        if (!IsMonoAlive()) return false;

        MonoVTable* scnBaseVTable = m_mono_class_vtable(m_domain, m_scnBaseClass);
        if (!scnBaseVTable) return false;

        MonoObject* inst = nullptr;
        m_mono_field_static_get_value(scnBaseVTable, m_scnBaseInstanceField, &inst);
        if (!IsUnityObjectAlive(inst)) return true;
        if (m_mono_object_get_class(inst) != m_scnGameClass) return true;

        if (m_scnGamePausedField) {
            uint8_t pausedByte = 0;
            m_mono_field_get_value(inst, m_scnGamePausedField, &pausedByte);
            out.paused = pausedByte != 0;
        }

        MonoObject* choreo = nullptr;
        m_mono_field_get_value(inst, m_windowChoreographerField, &choreo);
        if (!choreo || m_mono_object_get_class(choreo) != m_realChoreoClass) {
            return true;
        }

        MonoObject* simWd = nullptr;
        m_mono_field_get_value(inst, m_simulateWdField, &simWd);
        if (!IsUnityObjectAlive(simWd)) return true;

        MonoObject* bg = nullptr;
        m_mono_field_get_value(simWd, m_simWdBackgroundField, &bg);
        if (!IsUnityObjectAlive(bg)) return true;

        if (!m_graphicColorField) {
            MonoClass* bgClass = m_mono_object_get_class(bg);
            m_graphicColorField = FindFieldInHierarchy(bgClass, "m_Color");
            if (!m_graphicColorField) {
                if (!m_loggedMissingColorField) {
                    ModLog(L"WALLPAPER: Graphic.m_Color field not found");
                    m_loggedMissingColorField = true;
                }
                return false;
            }
        }

        UnityColor currentColor{};
        m_mono_field_get_value(bg, m_graphicColorField, &currentColor);

        if (m_rdConstantsClass && m_rdConstantsDataField) {
            MonoVTable* constVTable =
                m_mono_class_vtable(m_domain, m_rdConstantsClass);
            if (constVTable) {
                MonoObject* constData = nullptr;
                m_mono_field_static_get_value(
                    constVTable, m_rdConstantsDataField, &constData);
                if (IsUnityObjectAlive(constData)) {
                    if (!m_rdConstantsDesktopColorField) {
                        MonoClass* constDataClass =
                            m_mono_object_get_class(constData);
                        if (constDataClass) {
                            m_rdConstantsDesktopColorField = FindFieldInHierarchy(
                                constDataClass, "simulatedDesktopColor");
                        }
                    }
                    if (m_rdConstantsDesktopColorField) {
                        m_mono_field_get_value(
                            constData, m_rdConstantsDesktopColorField,
                            &out.defaultColor);
                        out.hasDefaultColor = true;
                    }
                }
            }
        }

        out.inRealDesktopLevel = true;
        out.gameInstance = inst;
        out.bgColor = currentColor;
        return true;
    }

 private:
    struct FindImageCtx {
        MonoDesktopReader* self;
        const char* targetName;
        MonoImage* found;
    };

    static void AssemblyCallback(void* assemblyPtr, void* userData) {
        auto* ctx = reinterpret_cast<FindImageCtx*>(userData);
        if (!ctx || ctx->found || !assemblyPtr) return;
        MonoImage* img = ctx->self->m_mono_assembly_get_image(
            reinterpret_cast<MonoAssembly*>(assemblyPtr));
        if (!img) return;
        const char* name = ctx->self->m_mono_image_get_name(img);
        if (name && _stricmp(name, ctx->targetName) == 0) {
            ctx->found = img;
        }
    }

    MonoClassField* FindFieldInHierarchy(MonoClass* klass, const char* name) {
        while (klass) {
            MonoClassField* field =
                m_mono_class_get_field_from_name(klass, name);
            if (field) return field;
            klass = m_mono_class_get_parent(klass);
        }
        return nullptr;
    }

    bool IsUnityObjectAlive(MonoObject* obj) {
        if (!obj) return false;
        if (!m_unityCachedPtrField) {
            MonoClass* klass = m_mono_object_get_class(obj);
            m_unityCachedPtrField = FindFieldInHierarchy(klass, "m_CachedPtr");
            if (!m_unityCachedPtrField) return true;
        }
        void* cachedPtr = nullptr;
        m_mono_field_get_value(obj, m_unityCachedPtrField, &cachedPtr);
        return cachedPtr != nullptr;
    }

    static bool HasVisibleHostWindow() {
        struct ProbeCtx {
            DWORD pid;
            const wchar_t* targetClass;
            bool found;
        };
        const wchar_t* hostClass =
            g_hostWindowClass.empty() ? L"UnityWndClass" : g_hostWindowClass.c_str();
        ProbeCtx ctx{GetCurrentProcessId(), hostClass, false};
        EnumWindows(
            [](HWND hwnd, LPARAM lParam) -> BOOL {
                auto* c = reinterpret_cast<ProbeCtx*>(lParam);
                if (!c || c->found) return FALSE;
                DWORD pid = 0;
                GetWindowThreadProcessId(hwnd, &pid);
                if (pid != c->pid || !IsWindowVisible(hwnd)) return TRUE;
                wchar_t cls[128]{};
                if (GetClassNameW(hwnd, cls, ARRAYSIZE(cls)) > 0 &&
                    _wcsicmp(cls, c->targetClass) == 0) {
                    c->found = true;
                    return FALSE;
                }
                return TRUE;
            },
            reinterpret_cast<LPARAM>(&ctx));
        return ctx.found;
    }

    bool EnsureInitialized() {
        if (g_monoShuttingDown.load(std::memory_order_acquire) ||
            g_monoUnloaded.load(std::memory_order_acquire)) {
            return false;
        }
        if (m_ready) return IsMonoAlive();

        // Wait until Unity has created and shown its main window (plus a short settle)
        // before calling mono_thread_attach(). Calling mono_thread_attach() while
        // mono-2.0-bdwgc.dll is mid-initialization on a cold launch aborts inside
        // mono_class_vtable with RaiseException(0xE0000001).
        if (!HasVisibleHostWindow()) {
            m_hostWindowFirstSeenTick = 0;
            return false;
        }
        const ULONGLONG nowTick = GetTickCount64();
        if (m_hostWindowFirstSeenTick == 0) {
            m_hostWindowFirstSeenTick = nowTick;
            return false;
        }
        if (nowTick - m_hostWindowFirstSeenTick < 1000) {
            return false;
        }

        HMODULE mono = GetModuleHandleW(L"mono-2.0-bdwgc.dll");
        if (!mono) return false;
        m_monoModule = mono;
        g_monoModule.store(mono, std::memory_order_release);
        // Hook mono_jit_cleanup before attaching this thread to Mono so Unity's
        // exit teardown always drains and detaches us before FreeLibrary.
        TryHookMonoJitCleanup(mono, /*applyNow=*/true);

        auto loadProc = [mono](auto& outFn, const char* name) {
            void* sym = reinterpret_cast<void*>(GetProcAddress(mono, name));
            outFn = reinterpret_cast<std::decay_t<decltype(outFn)>>(sym);
        };
        if (!m_apiBound) {
            loadProc(m_mono_get_root_domain, "mono_get_root_domain");
            loadProc(m_mono_thread_attach, "mono_thread_attach");
            loadProc(m_mono_thread_detach, "mono_thread_detach");
            loadProc(m_mono_assembly_foreach, "mono_assembly_foreach");
            loadProc(m_mono_assembly_get_image, "mono_assembly_get_image");
            loadProc(m_mono_image_get_name, "mono_image_get_name");
            loadProc(m_mono_class_from_name, "mono_class_from_name");
            loadProc(m_mono_class_get_parent, "mono_class_get_parent");
            loadProc(m_mono_class_get_field_from_name, "mono_class_get_field_from_name");
            loadProc(m_mono_field_get_value, "mono_field_get_value");
            loadProc(m_mono_field_static_get_value, "mono_field_static_get_value");
            loadProc(m_mono_class_vtable, "mono_class_vtable");
            loadProc(m_mono_object_get_class, "mono_object_get_class");

            if (!m_mono_get_root_domain || !m_mono_thread_attach ||
                !m_mono_thread_detach || !m_mono_assembly_foreach ||
                !m_mono_assembly_get_image || !m_mono_image_get_name ||
                !m_mono_class_from_name || !m_mono_class_get_parent ||
                !m_mono_class_get_field_from_name || !m_mono_field_get_value ||
                !m_mono_field_static_get_value || !m_mono_class_vtable ||
                !m_mono_object_get_class) {
                if (!m_loggedApiError) {
                    ModLog(L"WALLPAPER: Required Mono exports missing in mono-2.0-bdwgc.dll");
                    m_loggedApiError = true;
                }
                return false;
            }
            m_apiBound = true;
        }

        m_domain = m_mono_get_root_domain();
        if (!m_domain) return false;
        if (!m_attachedThread) {
            m_attachedThread = m_mono_thread_attach(m_domain);
            if (!m_attachedThread) return false;
        }

        FindImageCtx ctx{this, "Assembly-CSharp", nullptr};
        m_mono_assembly_foreach(AssemblyCallback, &ctx);
        if (!ctx.found) return false;
        MonoImage* gameImg = ctx.found;

        m_scnBaseClass = m_mono_class_from_name(gameImg, "", "scnBase");
        m_scnGameClass = m_mono_class_from_name(gameImg, "", "scnGame");
        m_realChoreoClass =
            m_mono_class_from_name(gameImg, "", "RealWindowChoreographer");
        m_simulateWdClass =
            m_mono_class_from_name(gameImg, "", "SimulateWDController");
        m_rdConstantsClass = m_mono_class_from_name(gameImg, "", "RDConstants");

        if (!m_scnBaseClass || !m_scnGameClass || !m_realChoreoClass ||
            !m_simulateWdClass) {
            return false;
        }

        m_scnBaseInstanceField =
            FindFieldInHierarchy(m_scnBaseClass, "_instance");
        m_windowChoreographerField =
            FindFieldInHierarchy(m_scnGameClass, "windowChoreographer");
        m_simulateWdField = FindFieldInHierarchy(m_scnGameClass, "simulateWD");
        m_scnGamePausedField = FindFieldInHierarchy(m_scnGameClass, "paused");
        m_simWdBackgroundField =
            FindFieldInHierarchy(m_simulateWdClass, "background");

        if (m_rdConstantsClass) {
            m_rdConstantsDataField =
                FindFieldInHierarchy(m_rdConstantsClass, "internalData");
        }

        if (!m_scnBaseInstanceField || !m_windowChoreographerField ||
            !m_simulateWdField || !m_simWdBackgroundField) {
            return false;
        }

        m_ready = true;
        if (g_logWallpaperSync) {
            ModLog(L"WALLPAPER: Bound Mono Assembly-CSharp DesktopColor symbols");
        }
        return true;
    }

    ULONGLONG m_hostWindowFirstSeenTick = 0;
    bool m_apiBound = false;
    bool m_ready = false;
    bool m_loggedApiError = false;
    bool m_loggedMissingColorField = false;

    mono_get_root_domain_t m_mono_get_root_domain = nullptr;
    mono_thread_attach_t m_mono_thread_attach = nullptr;
    mono_thread_detach_t m_mono_thread_detach = nullptr;
    mono_assembly_foreach_t m_mono_assembly_foreach = nullptr;
    mono_assembly_get_image_t m_mono_assembly_get_image = nullptr;
    mono_image_get_name_t m_mono_image_get_name = nullptr;
    mono_class_from_name_t m_mono_class_from_name = nullptr;
    mono_class_get_parent_t m_mono_class_get_parent = nullptr;
    mono_class_get_field_from_name_t m_mono_class_get_field_from_name = nullptr;
    mono_field_get_value_t m_mono_field_get_value = nullptr;
    mono_field_static_get_value_t m_mono_field_static_get_value = nullptr;
    mono_class_vtable_t m_mono_class_vtable = nullptr;
    mono_object_get_class_t m_mono_object_get_class = nullptr;

    HMODULE m_monoModule = nullptr;
    MonoDomain* m_domain = nullptr;
    MonoThread* m_attachedThread = nullptr;
    MonoClass* m_scnBaseClass = nullptr;
    MonoClass* m_scnGameClass = nullptr;
    MonoClass* m_realChoreoClass = nullptr;
    MonoClass* m_simulateWdClass = nullptr;
    MonoClass* m_rdConstantsClass = nullptr;
    MonoClassField* m_scnBaseInstanceField = nullptr;
    MonoClassField* m_windowChoreographerField = nullptr;
    MonoClassField* m_simulateWdField = nullptr;
    MonoClassField* m_scnGamePausedField = nullptr;
    MonoClassField* m_simWdBackgroundField = nullptr;
    MonoClassField* m_rdConstantsDataField = nullptr;
    MonoClassField* m_rdConstantsDesktopColorField = nullptr;
    MonoClassField* m_unityCachedPtrField = nullptr;
    MonoClassField* m_graphicColorField = nullptr;
};

// ---------------------------------------------------------------------------
// Desktop wallpaper layer host + Direct2D 1.1 GPU effect renderer
// ---------------------------------------------------------------------------
enum class DesktopHostKind {
    None = 0,
    RaisedProgman,
    ClassicWorkerW,
    ProgmanChildWorkerW,
    ProgmanFallback,
};

const wchar_t* DesktopHostKindName(DesktopHostKind kind) {
    switch (kind) {
        case DesktopHostKind::RaisedProgman:
            return L"raised-progman";
        case DesktopHostKind::ClassicWorkerW:
            return L"classic-workerw";
        case DesktopHostKind::ProgmanChildWorkerW:
            return L"progman-child-workerw";
        case DesktopHostKind::ProgmanFallback:
            return L"progman-fallback";
        default:
            return L"none";
    }
}

struct DesktopHostTarget {
    HWND parent = nullptr;
    HWND insertAfter = nullptr;  // SHELLDLL_DefView on Win11 24H2+ raised desktop
    HWND workerBelow = nullptr;  // WorkerW child on Win11 24H2+ raised desktop
    bool raisedDesktop = false;
    bool animationsDisabled = false;
    DesktopHostKind kind = DesktopHostKind::None;
};

struct ClassicWorkerSearchCtx {
    DWORD progmanPid = 0;
    HWND foundWorker = nullptr;
};

bool IsUsableClassicWorkerW(HWND candidate, DWORD progmanPid) {
    if (!candidate || !IsWindow(candidate) || !IsWindowVisible(candidate)) {
        return false;
    }
    if (FindWindowExW(candidate, nullptr, L"SHELLDLL_DefView", nullptr)) {
        return false;
    }
    if (progmanPid != 0) {
        DWORD candPid = 0;
        GetWindowThreadProcessId(candidate, &candPid);
        if (candPid != progmanPid) {
            return false;
        }
    }
    RECT rc{};
    if (!GetWindowRect(candidate, &rc) ||
        (rc.right - rc.left) <= 0 || (rc.bottom - rc.top) <= 0) {
        return false;
    }
    return true;
}

BOOL CALLBACK FindClassicWorkerWProc(HWND hwnd, LPARAM lParam) {
    HWND defView = FindWindowExW(hwnd, nullptr, L"SHELLDLL_DefView", nullptr);
    if (defView) {
        auto* ctx = reinterpret_cast<ClassicWorkerSearchCtx*>(lParam);
        // Walk top-level WorkerW windows behind the SHELLDLL_DefView host,
        // skipping hidden or zero-sized shell helper WorkerW windows.
        HWND cur = hwnd;
        for (int i = 0; i < 32; ++i) {
            cur = FindWindowExW(nullptr, cur, L"WorkerW", nullptr);
            if (!cur) break;
            if (IsUsableClassicWorkerW(cur, ctx->progmanPid)) {
                ctx->foundWorker = cur;
                break;
            }
        }
        return FALSE;
    }
    return TRUE;
}

DesktopHostTarget FindDesktopHostTarget() {
    DesktopHostTarget target;
    HWND progman = FindWindowW(L"Progman", nullptr);
    if (!progman) return target;

    BOOL animEnabled = TRUE;
    if (SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animEnabled, 0)) {
        target.animationsDisabled = (animEnabled == FALSE);
    }

    // Classic Win10 / Win11 <=23H2 split expects (0xD, 0) then (0xD, 1);
    // Win11 24H2+ raised desktop accepts the same sequence cleanly.
    DWORD_PTR result = 0;
    SendMessageTimeoutW(progman, 0x052C, 0xD, 0x0, SMTO_NORMAL, 1000, &result);
    SendMessageTimeoutW(progman, 0x052C, 0xD, 0x1, SMTO_NORMAL, 1000, &result);

    LONG_PTR progmanEx = GetWindowLongPtrW(progman, GWL_EXSTYLE);
    HWND defViewChild =
        FindWindowExW(progman, nullptr, L"SHELLDLL_DefView", nullptr);
    HWND workerChild = FindWindowExW(progman, nullptr, L"WorkerW", nullptr);

    if ((progmanEx & WS_EX_NOREDIRECTIONBITMAP) && defViewChild) {
        // Windows 11 24H2 / 26100 / 26200+ raised desktop:
        // Progman -> SHELLDLL_DefView (icons) -> [our layered window] -> WorkerW
        target.parent = progman;
        target.insertAfter = defViewChild;
        target.workerBelow = workerChild;
        target.raisedDesktop = true;
        target.kind = DesktopHostKind::RaisedProgman;
        return target;
    }

    // Classic Windows 10 / Windows 11 <=23H2 WorkerW hierarchy
    DWORD progmanPid = 0;
    GetWindowThreadProcessId(progman, &progmanPid);
    ClassicWorkerSearchCtx ctx{progmanPid, nullptr};
    EnumWindows(FindClassicWorkerWProc, reinterpret_cast<LPARAM>(&ctx));
    if (ctx.foundWorker) {
        target.parent = ctx.foundWorker;
        target.kind = DesktopHostKind::ClassicWorkerW;
        return target;
    }

    if (workerChild && IsWindowVisible(workerChild)) {
        target.parent = workerChild;
        target.kind = DesktopHostKind::ProgmanChildWorkerW;
        return target;
    }

    target.parent = progman;
    target.insertAfter = defViewChild;
    target.kind = DesktopHostKind::ProgmanFallback;
    return target;
}

LRESULT CALLBACK WallpaperHostWndProc(HWND hwnd, UINT msg, WPARAM wParam,
                                      LPARAM lParam) {
    switch (msg) {
        case WM_NCHITTEST:
            return HTTRANSPARENT;
        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;
        case WM_ERASEBKGND:
            return 1;
        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

class DesktopWallpaperRenderer {
 public:
    ~DesktopWallpaperRenderer() { Shutdown(); }

    void Shutdown() {
        Hide();
        ReleaseGraphics();
        if (m_hwnd) {
            SetParent(m_hwnd, nullptr);
            DestroyWindow(m_hwnd);
            m_hwnd = nullptr;
        }
        if (m_classAtom) {
            UnregisterClassW(kWallpaperHostClass,
                             m_classInstance ? m_classInstance
                                             : GetModuleHandleW(nullptr));
            m_classAtom = 0;
            m_classInstance = nullptr;
        }
        SafeRelease(m_wicFactory);
    }

    void Hide() {
        if (m_hwnd && m_visible) {
            ShowWindow(m_hwnd, SW_HIDE);
            m_visible = false;
            m_hasLastRendered = false;
            if (g_logWallpaperSync) {
                ModLog(L"WALLPAPER: Overlay hidden");
            }
        }
    }

    void InvalidateWallpaper() {
        SafeRelease(m_wallpaperBitmap);
        m_wallpaperLoaded = false;
        m_wallpaperSignature.clear();
    }

    // Pre-initializes the hidden host window, D3D11/D2D1 device, shaders, and
    // wallpaper bitmap ahead of the first DesktopColor event so the first
    // visible transition starts in <15ms instead of stalling on cold GPU/WIC init.
    struct WallpaperSpec {
        COLORREF bgColor = 0;
        DESKTOP_WALLPAPER_POSITION pos = DWPOS_FILL;
        std::vector<std::pair<RECT, std::wstring>> monitors;
        std::wstring fallbackPath;
        std::wstring signature;
    };

    // Queries IDesktopWallpaper / SPI_GETDESKWALLPAPER without requiring m_hwnd.
    // Calling this before SetParent(m_hwnd, hProgman) avoids cross-process
    // Explorer/Progman COM re-entrancy stalls (HungAppTimeout).
    static WallpaperSpec QueryWallpaperSpec(int vx, int vy, int vw, int vh) {
        WallpaperSpec spec;
        spec.bgColor = GetSysColor(COLOR_DESKTOP);
        spec.signature = std::to_wstring(vx) + L"," + std::to_wstring(vy) +
                         L"," + std::to_wstring(vw) + L"x" +
                         std::to_wstring(vh) + L"|";

        IDesktopWallpaper* dw = nullptr;
        if (SUCCEEDED(CoCreateInstance(CLSID_DesktopWallpaper, nullptr,
                                       CLSCTX_ALL, IID_PPV_ARGS(&dw)))) {
            dw->GetBackgroundColor(&spec.bgColor);
            dw->GetPosition(&spec.pos);
            spec.signature += std::to_wstring(static_cast<unsigned long>(spec.bgColor)) +
                              L":" + std::to_wstring(static_cast<int>(spec.pos)) + L"|";
            UINT count = 0;
            if (SUCCEEDED(dw->GetMonitorDevicePathCount(&count))) {
                for (UINT i = 0; i < count; ++i) {
                    LPWSTR monId = nullptr;
                    if (FAILED(dw->GetMonitorDevicePathAt(i, &monId))) continue;
                    RECT monRect{};
                    LPWSTR wpPath = nullptr;
                    if (SUCCEEDED(dw->GetMonitorRECT(monId, &monRect)) &&
                        SUCCEEDED(dw->GetWallpaper(monId, &wpPath)) &&
                        wpPath && wpPath[0]) {
                        spec.monitors.emplace_back(monRect, std::wstring(wpPath));
                        spec.signature += wpPath;
                        spec.signature += L";";
                    }
                    if (wpPath) CoTaskMemFree(wpPath);
                    CoTaskMemFree(monId);
                }
            }
            dw->Release();
        }
        if (spec.monitors.empty()) {
            wchar_t wpPath[MAX_PATH] = {};
            if (SystemParametersInfoW(SPI_GETDESKWALLPAPER, MAX_PATH, wpPath, 0) &&
                wpPath[0]) {
                spec.fallbackPath = wpPath;
                spec.signature += wpPath;
            }
        }
        return spec;
    }

    // Pre-initializes the hidden host window, D3D11/D2D1 device, shaders, and
    // wallpaper bitmap ahead of the first DesktopColor event.
    void Prewarm(const std::wstring& mode) {
        ULONGLONG t0 = GetTickCount64();
        int vx = GetSystemMetrics(SM_XVIRTUALSCREEN);
        int vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
        int vw = GetSystemMetrics(SM_CXVIRTUALSCREEN);
        int vh = GetSystemMetrics(SM_CYVIRTUALSCREEN);
        if (vw <= 0 || vh <= 0) return;

        bool overlayMode = (_wcsicmp(mode.c_str(), L"overlay") == 0);
        WallpaperSpec spec;
        bool needReload = false;
        if (!overlayMode) {
            // Query Explorer COM wallpaper metadata BEFORE SetParent to Progman.
            spec = QueryWallpaperSpec(vx, vy, vw, vh);
            needReload = !m_wallpaperLoaded || (spec.signature != m_wallpaperSignature);
        }
        ULONGLONG tSpec = GetTickCount64();

        if (!EnsureHostWindow(overlayMode)) return;
        PumpMessages();
        ULONGLONG t1 = GetTickCount64();

        if (!EnsureGraphics()) return;
        PumpMessages();
        ULONGLONG t2 = GetTickCount64();

        bool reloaded = false;
        if (!overlayMode && needReload) {
            LoadDesktopWallpaperBitmapFromSpec(spec);
            m_wallpaperSignature = std::move(spec.signature);
            reloaded = true;
            if (m_wallpaperBitmap && m_d2dContext) {
                UnityColor neutral{0.5f, 0.5f, 0.5f, 1.0f};
                UnityColor slightlyShifted{0.51f, 0.50f, 0.49f, 1.0f};
                RenderWallpaperEffect(slightlyShifted, neutral, mode, 0.01f);
            }
            PumpMessages();
        }
        ULONGLONG t3 = GetTickCount64();
        if (g_logWallpaperSync && (reloaded || (t3 - t0) >= 20)) {
            ModLog(L"WALLPAPER: Prewarmed in %lums (spec=%lums host=%lums gfx=%lums bmp=%lums reloaded=%d)",
                   static_cast<unsigned long>(t3 - t0),
                   static_cast<unsigned long>(tSpec - t0),
                   static_cast<unsigned long>(t1 - tSpec),
                   static_cast<unsigned long>(t2 - t1),
                   static_cast<unsigned long>(t3 - t2),
                   int(reloaded));
        }
    }

    void PumpMessages() {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    bool RenderColor(const UnityColor& currentColor,
                     const UnityColor& defaultColor,
                     const std::wstring& mode,
                     int intensityPct) {
        float intensity = Clamp01(static_cast<float>(intensityPct) / 100.0f);
        if (intensity <= 0.001f) {
            Hide();
            return true;
        }

        if (m_hasLastRendered &&
            ColorDistanceRgb(currentColor, m_lastRenderedColor) < 0.0015f &&
            mode == m_lastMode && intensityPct == m_lastIntensityPct) {
            return true;
        }

        bool overlayMode = (_wcsicmp(mode.c_str(), L"overlay") == 0);
        WallpaperSpec pendingSpec;
        bool havePendingSpec = false;
        if (!overlayMode && !m_wallpaperLoaded) {
            int vx = GetSystemMetrics(SM_XVIRTUALSCREEN);
            int vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
            int vw = GetSystemMetrics(SM_CXVIRTUALSCREEN);
            int vh = GetSystemMetrics(SM_CYVIRTUALSCREEN);
            if (vw > 0 && vh > 0) {
                pendingSpec = QueryWallpaperSpec(vx, vy, vw, vh);
                havePendingSpec = true;
            }
        }

        if (!EnsureHostWindow(overlayMode)) return false;
        if (!EnsureGraphics()) return false;

        if (!overlayMode && !m_wallpaperLoaded) {
            if (!havePendingSpec) {
                pendingSpec = QueryWallpaperSpec(m_virtualX, m_virtualY, m_width, m_height);
            }
            LoadDesktopWallpaperBitmapFromSpec(pendingSpec);
            if (m_wallpaperLoaded) {
                m_wallpaperSignature = std::move(pendingSpec.signature);
            }
        }

        if (overlayMode) {
            float delta = ColorDistanceRgb(currentColor, defaultColor);
            float alpha = Clamp01(delta * 0.85f * intensity);
            BYTE alphaByte = static_cast<BYTE>(std::lround(alpha * 255.0f));
            if (alphaByte < 2) {
                Hide();
                return true;
            }
            SetLayeredWindowAttributes(m_hwnd, 0, alphaByte, LWA_ALPHA);
            m_d2dContext->BeginDraw();
            m_d2dContext->Clear(D2D1::ColorF(
                Clamp01(currentColor.r), Clamp01(currentColor.g),
                Clamp01(currentColor.b), 1.0f));
            HRESULT hr = m_d2dContext->EndDraw();
            if (hr == static_cast<HRESULT>(D2DERR_RECREATE_TARGET)) {
                ReleaseGraphics();
                return false;
            }
        } else {
            if (m_usesLayered) {
                SetLayeredWindowAttributes(m_hwnd, 0, 255, LWA_ALPHA);
            }
            HRESULT hr = RenderWallpaperEffect(
                currentColor, defaultColor, mode, intensity);
            if (hr == static_cast<HRESULT>(D2DERR_RECREATE_TARGET)) {
                ReleaseGraphics();
                return false;
            }
            if (FAILED(hr)) return false;
        }

        HRESULT presentHr = m_swapChain->Present(0, 0);
        if (presentHr == DXGI_ERROR_DEVICE_REMOVED ||
            presentHr == DXGI_ERROR_DEVICE_RESET) {
            ReleaseGraphics();
            return false;
        }

        if (!m_visible) {
            ShowWindow(m_hwnd, SW_SHOWNOACTIVATE);
            ApplyHostZOrder();
            m_visible = true;
            if (g_logWallpaperSync) {
                ModLog(L"WALLPAPER: Overlay shown mode=%s raised=%d size=%dx%d",
                       mode.c_str(), int(m_host.raisedDesktop),
                       m_width, m_height);
            }
        }

        m_lastRenderedColor = currentColor;
        m_lastMode = mode;
        m_lastIntensityPct = intensityPct;
        m_hasLastRendered = true;
        return true;
    }

 private:
    void ReleaseGraphics() {
        SafeRelease(m_colorMatrixEffect);
        SafeRelease(m_hueRotationEffect);
        SafeRelease(m_wallpaperBitmap);
        SafeRelease(m_targetBitmap);
        SafeRelease(m_d2dContext);
        SafeRelease(m_d2dDevice);
        SafeRelease(m_d2dFactory);
        SafeRelease(m_swapChain);
        SafeRelease(m_d3dContext);
        SafeRelease(m_d3dDevice);
        m_wallpaperLoaded = false;
        m_wallpaperSignature.clear();
        m_hasLastRendered = false;
    }

    void ApplyHostZOrder() {
        if (!m_hwnd || !m_host.parent || !IsWindow(m_host.parent)) return;
        RECT r = {m_virtualX, m_virtualY,
                  m_virtualX + m_width, m_virtualY + m_height};
        MapWindowPoints(nullptr, m_host.parent, reinterpret_cast<LPPOINT>(&r), 2);
        HWND insertAfter = (m_host.insertAfter && IsWindow(m_host.insertAfter))
                               ? m_host.insertAfter
                               : HWND_TOP;
        SetWindowPos(m_hwnd, insertAfter, r.left, r.top,
                     r.right - r.left, r.bottom - r.top,
                     SWP_NOACTIVATE | SWP_NOOWNERZORDER);
        if (m_host.raisedDesktop && m_host.workerBelow &&
            IsWindow(m_host.workerBelow)) {
            SetWindowPos(m_host.workerBelow, m_hwnd, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE |
                             SWP_NOOWNERZORDER);
        }
    }

    bool EnsureHostWindow(bool overlayMode) {
        int vx = GetSystemMetrics(SM_XVIRTUALSCREEN);
        int vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
        int vw = GetSystemMetrics(SM_CXVIRTUALSCREEN);
        int vh = GetSystemMetrics(SM_CYVIRTUALSCREEN);
        if (vw <= 0 || vh <= 0) return false;

        bool sizeChanged = (vw != m_width || vh != m_height ||
                            vx != m_virtualX || vy != m_virtualY);
        bool parentValid =
            m_host.parent && IsWindow(m_host.parent) &&
            (m_host.raisedDesktop || IsWindowVisible(m_host.parent));
        bool wantLayeredCurrent = m_host.raisedDesktop || overlayMode;
        if (m_hwnd && IsWindow(m_hwnd) && parentValid &&
            GetParent(m_hwnd) == m_host.parent &&
            m_usesLayered == wantLayeredCurrent && !sizeChanged) {
            return true;
        }

        if (m_hwnd) {
            Hide();
            ReleaseGraphics();
            SetParent(m_hwnd, nullptr);
            DestroyWindow(m_hwnd);
            m_hwnd = nullptr;
        }

        m_host = FindDesktopHostTarget();
        if (!m_host.parent || !IsWindow(m_host.parent)) {
            if (!m_loggedHostWarning) {
                ModLog(L"WALLPAPER: Could not find Progman/WorkerW desktop host");
                m_loggedHostWarning = true;
            }
            return false;
        }

        if (m_host.kind == DesktopHostKind::ProgmanFallback) {
            if (!m_loggedHostWarning) {
                ModLog(L"WALLPAPER: Classic WorkerW split unavailable (animDisabled=%d); "
                       L"enable 'Animate controls and elements inside windows' in Performance Options",
                       int(m_host.animationsDisabled));
                m_loggedHostWarning = true;
            }
        } else {
            m_loggedHostWarning = false;
        }

        m_virtualX = vx;
        m_virtualY = vy;
        m_width = vw;
        m_height = vh;
        // Win11 24H2+ Progman (WS_EX_NOREDIRECTIONBITMAP) requires WS_EX_LAYERED
        // on child HWNDs; classic Win10/11 <=23H2 WorkerW should omit WS_EX_LAYERED
        // for opaque D3D11/DXGI modes so BitBlt presents are never dropped.
        m_usesLayered = m_host.raisedDesktop || overlayMode;

        HMODULE modHandle = nullptr;
        GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&WallpaperHostWndProc), &modHandle);
        HINSTANCE hInst = modHandle ? modHandle : GetModuleHandleW(nullptr);
        if (!m_classAtom) {
            WNDCLASSEXW wc{};
            wc.cbSize = sizeof(wc);
            wc.lpfnWndProc = WallpaperHostWndProc;
            wc.hInstance = hInst;
            wc.lpszClassName = kWallpaperHostClass;
            m_classAtom = RegisterClassExW(&wc);
            if (!m_classAtom && GetLastError() == ERROR_CLASS_ALREADY_EXISTS) {
                UnregisterClassW(kWallpaperHostClass, hInst);
                m_classAtom = RegisterClassExW(&wc);
            }
            if (!m_classAtom) {
                return false;
            }
            m_classInstance = hInst;
        }

        DWORD exStyle = WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW;
        if (m_usesLayered) {
            exStyle |= WS_EX_LAYERED;
        }
        m_hwnd = CreateWindowExW(
            exStyle, kWallpaperHostClass, L"", WS_POPUP,
            vx, vy, vw, vh, nullptr, nullptr, hInst, nullptr);
        if (!m_hwnd) return false;

        SetParent(m_hwnd, m_host.parent);
        LONG_PTR style = GetWindowLongPtrW(m_hwnd, GWL_STYLE);
        style = (style & ~static_cast<LONG_PTR>(WS_POPUP)) | WS_CHILD;
        SetWindowLongPtrW(m_hwnd, GWL_STYLE, style);
        SetWindowPos(m_hwnd, nullptr, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                         SWP_NOACTIVATE | SWP_FRAMECHANGED);
        if (m_usesLayered) {
            SetLayeredWindowAttributes(m_hwnd, 0, 255, LWA_ALPHA);
        }
        ApplyHostZOrder();

        if (g_logWallpaperSync) {
            RECT pRect{};
            GetWindowRect(m_host.parent, &pRect);
            ModLog(L"WALLPAPER: Attached host hwnd=%p parent=%p kind=%ls parentVis=%d "
                   L"parentRect=[%ld,%ld,%ld,%ld] layered=%d raised=%d animDisabled=%d "
                   L"rect=[%d,%d,%d,%d]",
                   m_hwnd, m_host.parent, DesktopHostKindName(m_host.kind),
                   int(IsWindowVisible(m_host.parent)),
                   pRect.left, pRect.top, pRect.right, pRect.bottom,
                   int(m_usesLayered), int(m_host.raisedDesktop),
                   int(m_host.animationsDisabled), vx, vy, vw, vh);
        }
        return true;
    }

    bool EnsureGraphics() {
        if (m_d2dContext && m_swapChain && m_targetBitmap) return true;
        ReleaseGraphics();

        D3D_FEATURE_LEVEL levels[] = {
            D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0,
            D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};
        UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
        HRESULT hr = D3D11CreateDevice(
            nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags,
            levels, ARRAYSIZE(levels), D3D11_SDK_VERSION,
            &m_d3dDevice, nullptr, &m_d3dContext);
        if (FAILED(hr)) {
            hr = D3D11CreateDevice(
                nullptr, D3D_DRIVER_TYPE_WARP, nullptr, flags,
                levels, ARRAYSIZE(levels), D3D11_SDK_VERSION,
                &m_d3dDevice, nullptr, &m_d3dContext);
        }
        if (FAILED(hr)) {
            ModLog(L"WALLPAPER: D3D11CreateDevice failed hr=0x%08X",
                   static_cast<unsigned>(hr));
            return false;
        }

        IDXGIDevice* dxgiDevice = nullptr;
        hr = m_d3dDevice->QueryInterface(IID_PPV_ARGS(&dxgiDevice));
        if (FAILED(hr)) { ReleaseGraphics(); return false; }

        IDXGIAdapter* adapter = nullptr;
        hr = dxgiDevice->GetAdapter(&adapter);
        if (FAILED(hr)) {
            SafeRelease(dxgiDevice);
            ReleaseGraphics();
            return false;
        }

        IDXGIFactory2* dxgiFactory = nullptr;
        hr = adapter->GetParent(IID_PPV_ARGS(&dxgiFactory));
        SafeRelease(adapter);
        if (FAILED(hr)) {
            SafeRelease(dxgiDevice);
            ReleaseGraphics();
            return false;
        }

        DXGI_SWAP_CHAIN_DESC1 scDesc{};
        scDesc.Width = static_cast<UINT>(m_width);
        scDesc.Height = static_cast<UINT>(m_height);
        scDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        scDesc.SampleDesc.Count = 1;
        scDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        scDesc.BufferCount = 1;
        scDesc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
        scDesc.AlphaMode = DXGI_ALPHA_MODE_IGNORE;

        hr = dxgiFactory->CreateSwapChainForHwnd(
            m_d3dDevice, m_hwnd, &scDesc, nullptr, nullptr, &m_swapChain);
        SafeRelease(dxgiFactory);
        if (FAILED(hr)) {
            SafeRelease(dxgiDevice);
            ModLog(L"WALLPAPER: CreateSwapChainForHwnd failed hr=0x%08X",
                   static_cast<unsigned>(hr));
            ReleaseGraphics();
            return false;
        }

        hr = D2D1CreateFactory(
            D2D1_FACTORY_TYPE_SINGLE_THREADED,
            __uuidof(ID2D1Factory1), nullptr,
            reinterpret_cast<void**>(&m_d2dFactory));
        if (FAILED(hr)) {
            SafeRelease(dxgiDevice);
            ModLog(L"WALLPAPER: D2D1CreateFactory failed hr=0x%08X",
                   static_cast<unsigned>(hr));
            ReleaseGraphics();
            return false;
        }

        hr = m_d2dFactory->CreateDevice(dxgiDevice, &m_d2dDevice);
        SafeRelease(dxgiDevice);
        if (FAILED(hr)) {
            ModLog(L"WALLPAPER: ID2D1Factory1::CreateDevice failed hr=0x%08X",
                   static_cast<unsigned>(hr));
            ReleaseGraphics();
            return false;
        }

        hr = m_d2dDevice->CreateDeviceContext(
            D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &m_d2dContext);
        if (FAILED(hr)) {
            ModLog(L"WALLPAPER: CreateDeviceContext failed hr=0x%08X",
                   static_cast<unsigned>(hr));
            ReleaseGraphics();
            return false;
        }

        IDXGISurface* backBuffer = nullptr;
        hr = m_swapChain->GetBuffer(0, IID_PPV_ARGS(&backBuffer));
        if (FAILED(hr)) {
            ModLog(L"WALLPAPER: SwapChain::GetBuffer failed hr=0x%08X",
                   static_cast<unsigned>(hr));
            ReleaseGraphics();
            return false;
        }

        D2D1_BITMAP_PROPERTIES1 bp{};
        bp.pixelFormat.format = DXGI_FORMAT_B8G8R8A8_UNORM;
        bp.pixelFormat.alphaMode = D2D1_ALPHA_MODE_IGNORE;
        bp.dpiX = 96.0f;
        bp.dpiY = 96.0f;
        bp.bitmapOptions =
            D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW;
        hr = m_d2dContext->CreateBitmapFromDxgiSurface(
            backBuffer, &bp, &m_targetBitmap);
        SafeRelease(backBuffer);
        if (FAILED(hr)) {
            ModLog(L"WALLPAPER: CreateBitmapFromDxgiSurface failed hr=0x%08X",
                   static_cast<unsigned>(hr));
            ReleaseGraphics();
            return false;
        }

        m_d2dContext->SetTarget(m_targetBitmap);
        m_d2dContext->SetUnitMode(D2D1_UNIT_MODE_PIXELS);

        m_d2dContext->CreateEffect(kClsidD2D1HueRotation, &m_hueRotationEffect);
        m_d2dContext->CreateEffect(kClsidD2D1ColorMatrix, &m_colorMatrixEffect);
        return true;
    }

    ID2D1Bitmap1* LoadBitmapFromFile(const wchar_t* path) {
        if (!path || !path[0]) return nullptr;
        if (!m_wicFactory) {
            if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr,
                                        CLSCTX_INPROC_SERVER,
                                        IID_PPV_ARGS(&m_wicFactory)))) {
                return nullptr;
            }
        }
        IWICBitmapDecoder* decoder = nullptr;
        if (FAILED(m_wicFactory->CreateDecoderFromFilename(
                path, nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand,
                &decoder))) {
            return nullptr;
        }
        IWICBitmapFrameDecode* frame = nullptr;
        IWICFormatConverter* converter = nullptr;
        ID2D1Bitmap1* bmp = nullptr;
        if (SUCCEEDED(decoder->GetFrame(0, &frame)) &&
            SUCCEEDED(m_wicFactory->CreateFormatConverter(&converter)) &&
            SUCCEEDED(converter->Initialize(
                frame, GUID_WICPixelFormat32bppPBGRA,
                WICBitmapDitherTypeNone, nullptr, 0.0f,
                WICBitmapPaletteTypeCustom))) {
            D2D1_BITMAP_PROPERTIES1 props{};
            props.pixelFormat.format = DXGI_FORMAT_B8G8R8A8_UNORM;
            props.pixelFormat.alphaMode = D2D1_ALPHA_MODE_PREMULTIPLIED;
            props.dpiX = 96.0f;
            props.dpiY = 96.0f;
            m_d2dContext->CreateBitmapFromWicBitmap(converter, &props, &bmp);
        }
        SafeRelease(converter);
        SafeRelease(frame);
        SafeRelease(decoder);
        return bmp;
    }

    void DrawPositionedBitmap(ID2D1Bitmap* bmp, const D2D1_RECT_F& dest,
                              DESKTOP_WALLPAPER_POSITION pos) {
        if (!bmp) return;
        D2D1_SIZE_F img = bmp->GetSize();
        if (img.width <= 0.0f || img.height <= 0.0f) return;

        float dw = dest.right - dest.left;
        float dh = dest.bottom - dest.top;
        if (dw <= 0.0f || dh <= 0.0f) return;

        m_d2dContext->PushAxisAlignedClip(dest, D2D1_ANTIALIAS_MODE_ALIASED);
        if (pos == DWPOS_STRETCH) {
            m_d2dContext->DrawBitmap(bmp, dest, 1.0f,
                                     D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
        } else if (pos == DWPOS_CENTER) {
            float x = dest.left + (dw - img.width) * 0.5f;
            float y = dest.top + (dh - img.height) * 0.5f;
            m_d2dContext->DrawBitmap(
                bmp, D2D1::RectF(x, y, x + img.width, y + img.height),
                1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
        } else if (pos == DWPOS_TILE) {
            for (float y = dest.top; y < dest.bottom; y += img.height) {
                for (float x = dest.left; x < dest.right; x += img.width) {
                    m_d2dContext->DrawBitmap(
                        bmp, D2D1::RectF(x, y, x + img.width, y + img.height),
                        1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
                }
            }
        } else if (pos == DWPOS_FIT) {
            float scale = std::min(dw / img.width, dh / img.height);
            float rw = img.width * scale;
            float rh = img.height * scale;
            float x = dest.left + (dw - rw) * 0.5f;
            float y = dest.top + (dh - rh) * 0.5f;
            m_d2dContext->DrawBitmap(
                bmp, D2D1::RectF(x, y, x + rw, y + rh),
                1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
        } else {
            // DWPOS_FILL or DWPOS_SPAN
            float scale = std::max(dw / img.width, dh / img.height);
            float rw = img.width * scale;
            float rh = img.height * scale;
            float x = dest.left + (dw - rw) * 0.5f;
            float y = dest.top + (dh - rh) * 0.5f;
            m_d2dContext->DrawBitmap(
                bmp, D2D1::RectF(x, y, x + rw, y + rh),
                1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
        }
        m_d2dContext->PopAxisAlignedClip();
    }

    void LoadDesktopWallpaperBitmapFromSpec(const WallpaperSpec& spec) {
        SafeRelease(m_wallpaperBitmap);
        m_wallpaperLoaded = false;
        if (!m_d2dContext) return;

        D2D1_BITMAP_PROPERTIES1 bp{};
        bp.pixelFormat.format = DXGI_FORMAT_B8G8R8A8_UNORM;
        bp.pixelFormat.alphaMode = D2D1_ALPHA_MODE_PREMULTIPLIED;
        bp.dpiX = 96.0f;
        bp.dpiY = 96.0f;
        bp.bitmapOptions = D2D1_BITMAP_OPTIONS_TARGET;

        if (FAILED(m_d2dContext->CreateBitmap(
                D2D1::SizeU(static_cast<UINT32>(m_width),
                            static_cast<UINT32>(m_height)),
                nullptr, 0, &bp, &m_wallpaperBitmap))) {
            return;
        }

        D2D1_COLOR_F clearColor = D2D1::ColorF(
            GetRValue(spec.bgColor) / 255.0f,
            GetGValue(spec.bgColor) / 255.0f,
            GetBValue(spec.bgColor) / 255.0f, 1.0f);

        m_d2dContext->SetTarget(m_wallpaperBitmap);
        m_d2dContext->BeginDraw();
        m_d2dContext->Clear(clearColor);

        bool drewAny = false;
        if (!spec.monitors.empty()) {
            if (spec.pos == DWPOS_SPAN) {
                ID2D1Bitmap1* bmp = LoadBitmapFromFile(spec.monitors[0].second.c_str());
                if (bmp) {
                    DrawPositionedBitmap(
                        bmp,
                        D2D1::RectF(0.0f, 0.0f,
                                    static_cast<float>(m_width),
                                    static_cast<float>(m_height)),
                        DWPOS_SPAN);
                    drewAny = true;
                    bmp->Release();
                }
            } else {
                for (const auto& entry : spec.monitors) {
                    ID2D1Bitmap1* bmp = LoadBitmapFromFile(entry.second.c_str());
                    if (bmp) {
                        D2D1_RECT_F dest = D2D1::RectF(
                            static_cast<float>(entry.first.left - m_virtualX),
                            static_cast<float>(entry.first.top - m_virtualY),
                            static_cast<float>(entry.first.right - m_virtualX),
                            static_cast<float>(entry.first.bottom - m_virtualY));
                        DrawPositionedBitmap(bmp, dest, spec.pos);
                        drewAny = true;
                        bmp->Release();
                    }
                }
            }
        } else if (!spec.fallbackPath.empty()) {
            ID2D1Bitmap1* bmp = LoadBitmapFromFile(spec.fallbackPath.c_str());
            if (bmp) {
                DrawPositionedBitmap(
                    bmp,
                    D2D1::RectF(0.0f, 0.0f,
                                static_cast<float>(m_width),
                                static_cast<float>(m_height)),
                    spec.pos);
                drewAny = true;
                bmp->Release();
            }
        }

        HRESULT endHr = m_d2dContext->EndDraw();
        m_d2dContext->SetTarget(m_targetBitmap);
        m_wallpaperLoaded = SUCCEEDED(endHr);

        if (g_logWallpaperSync) {
            ModLog(L"WALLPAPER: Captured desktop wallpaper bitmap (%dx%d, image=%d, pos=%d)",
                   m_width, m_height, int(drewAny), int(spec.pos));
        }
    }

    HRESULT RenderWallpaperEffect(const UnityColor& currentColor,
                                  const UnityColor& defaultColor,
                                  const std::wstring& mode,
                                  float intensity) {
        if (!m_wallpaperBitmap || !m_colorMatrixEffect) {
            m_d2dContext->BeginDraw();
            m_d2dContext->Clear(D2D1::ColorF(
                Clamp01(currentColor.r), Clamp01(currentColor.g),
                Clamp01(currentColor.b), 1.0f));
            return m_d2dContext->EndDraw();
        }

        bool tintMode = (_wcsicmp(mode.c_str(), L"tint") == 0);
        D2D1_MATRIX_5X4_F matrix = D2D1::Matrix5x4F(
            1, 0, 0, 0,
            0, 1, 0, 0,
            0, 0, 1, 0,
            0, 0, 0, 1,
            0, 0, 0, 0);

        ID2D1Image* finalImage = nullptr;

        if (tintMode) {
            // Normalized RGB multiply relative to defaultColor, with smooth
            // lift toward white when target channels exceed defaultColor.
            float rr = Clamp01(currentColor.r) / std::max(defaultColor.r, 0.05f);
            float gg = Clamp01(currentColor.g) / std::max(defaultColor.g, 0.05f);
            float bb = Clamp01(currentColor.b) / std::max(defaultColor.b, 0.05f);

            float scaleR = 1.0f + (std::min(rr, 2.0f) - 1.0f) * intensity;
            float scaleG = 1.0f + (std::min(gg, 2.0f) - 1.0f) * intensity;
            float scaleB = 1.0f + (std::min(bb, 2.0f) - 1.0f) * intensity;

            float liftR = std::max(0.0f, Clamp01(currentColor.r) - defaultColor.r) *
                          0.6f * intensity;
            float liftG = std::max(0.0f, Clamp01(currentColor.g) - defaultColor.g) *
                          0.6f * intensity;
            float liftB = std::max(0.0f, Clamp01(currentColor.b) - defaultColor.b) *
                          0.6f * intensity;

            matrix._11 = scaleR;
            matrix._22 = scaleG;
            matrix._33 = scaleB;
            matrix._51 = liftR;
            matrix._52 = liftG;
            matrix._53 = liftB;

            m_colorMatrixEffect->SetInput(0, m_wallpaperBitmap);
            m_colorMatrixEffect->SetValue(
                D2D1_COLORMATRIX_PROP_COLOR_MATRIX, matrix);
            m_colorMatrixEffect->GetOutput(&finalImage);
        } else {
            // Hue shift + brightness/saturation modulation (default)
            HsvColor baseHsv = RgbToHsv(defaultColor);
            HsvColor curHsv = RgbToHsv(currentColor);

            float rawHueDelta = curHsv.h - baseHsv.h;
            while (rawHueDelta > 180.0f) rawHueDelta -= 360.0f;
            while (rawHueDelta < -180.0f) rawHueDelta += 360.0f;

            // Fade hue shift cleanly when target color is near-grayscale
            float hueWeight = Clamp01(curHsv.s / 0.15f) * intensity;
            float hueAngle = std::fmod(rawHueDelta * hueWeight + 360.0f, 360.0f);

            float brightnessScale = 1.0f;
            float whiteMix = 0.0f;
            if (curHsv.v < baseHsv.v && baseHsv.v > 0.01f) {
                float darkRatio = curHsv.v / baseHsv.v;
                brightnessScale = 1.0f + (darkRatio - 1.0f) * intensity;
            } else if (curHsv.v > baseHsv.v) {
                float brightFactor =
                    (curHsv.v - baseHsv.v) / std::max(1.0f - baseHsv.v, 0.05f);
                float desatBoost =
                    (baseHsv.s > 0.05f && curHsv.s < baseHsv.s)
                        ? Clamp01((baseHsv.s - curHsv.s) / baseHsv.s)
                        : 0.0f;
                whiteMix = Clamp01(std::max(brightFactor * 0.55f,
                                            brightFactor * desatBoost)) *
                           intensity;
                brightnessScale = 1.0f - whiteMix;
            }

            // Saturation modulation (luma-preserving matrix)
            float satFactor = 1.0f;
            if (baseHsv.s > 0.05f) {
                float targetSat = Clamp01(curHsv.s / baseHsv.s);
                satFactor = 1.0f + (targetSat - 1.0f) * 0.5f * intensity;
            }
            const float lumR = 0.2126f;
            const float lumG = 0.7152f;
            const float lumB = 0.0722f;
            float invS = 1.0f - satFactor;

            matrix._11 = (lumR * invS + satFactor) * brightnessScale;
            matrix._12 = (lumR * invS) * brightnessScale;
            matrix._13 = (lumR * invS) * brightnessScale;

            matrix._21 = (lumG * invS) * brightnessScale;
            matrix._22 = (lumG * invS + satFactor) * brightnessScale;
            matrix._23 = (lumG * invS) * brightnessScale;

            matrix._31 = (lumB * invS) * brightnessScale;
            matrix._32 = (lumB * invS) * brightnessScale;
            matrix._33 = (lumB * invS + satFactor) * brightnessScale;

            matrix._51 = whiteMix;
            matrix._52 = whiteMix;
            matrix._53 = whiteMix;

            if (m_hueRotationEffect && hueAngle > 0.05f && hueAngle < 359.95f) {
                m_hueRotationEffect->SetInput(0, m_wallpaperBitmap);
                m_hueRotationEffect->SetValue(
                    0u, hueAngle);
                m_colorMatrixEffect->SetInputEffect(0, m_hueRotationEffect);
            } else {
                m_colorMatrixEffect->SetInput(0, m_wallpaperBitmap);
            }
            m_colorMatrixEffect->SetValue(
                D2D1_COLORMATRIX_PROP_COLOR_MATRIX, matrix);
            m_colorMatrixEffect->GetOutput(&finalImage);
        }

        m_d2dContext->BeginDraw();
        if (finalImage) {
            m_d2dContext->DrawImage(finalImage);
            finalImage->Release();
        }
        return m_d2dContext->EndDraw();
    }

    HWND m_hwnd = nullptr;
    ATOM m_classAtom = 0;
    HINSTANCE m_classInstance = nullptr;
    DesktopHostTarget m_host{};
    int m_virtualX = 0;
    int m_virtualY = 0;
    int m_width = 0;
    int m_height = 0;
    bool m_visible = false;
    bool m_usesLayered = false;
    bool m_loggedHostWarning = false;
    bool m_wallpaperLoaded = false;
    bool m_hasLastRendered = false;
    UnityColor m_lastRenderedColor{};
    std::wstring m_lastMode;
    std::wstring m_wallpaperSignature;
    int m_lastIntensityPct = -1;

    IWICImagingFactory* m_wicFactory = nullptr;
    ID3D11Device* m_d3dDevice = nullptr;
    ID3D11DeviceContext* m_d3dContext = nullptr;
    IDXGISwapChain1* m_swapChain = nullptr;
    ID2D1Factory1* m_d2dFactory = nullptr;
    ID2D1Device* m_d2dDevice = nullptr;
    ID2D1DeviceContext* m_d2dContext = nullptr;
    ID2D1Bitmap1* m_targetBitmap = nullptr;
    ID2D1Bitmap1* m_wallpaperBitmap = nullptr;
    ID2D1Effect* m_hueRotationEffect = nullptr;
    ID2D1Effect* m_colorMatrixEffect = nullptr;
};

}  // namespace wallpaper_sync

// ============================================================================
// Explorer DirectComposition Wallpaper Backdrop Hook (Windows 11 24H2+ / 26100+)
// ============================================================================
// Hooks explorer.exe's CWallpaperWindow visual tree (symbol-free, self-verifying
// via QueryInterface) and attaches a Windows.UI.Composition SpriteVisual using
// Compositor::CreateBackdropBrush() + HueRotation -> ArithmeticComposite at the
// top of CWallpaperWindow's root ContainerVisual. Zero bitmap copies, zero WIC
// decode, zero pixel jump, full multi-monitor/DPI/slideshow/HDR fidelity.

namespace explorer_wallpaper {

constexpr uint32_t kIpcMagic = 0x52445750u;  // 'RDWP'
constexpr uint32_t kIpcVersion = 1u;
constexpr wchar_t kIpcMappingName[] =
    L"Local\\RhythmDoctorDesktopEnhancements_WallpaperIPC_v1";
constexpr wchar_t kMsgSyncName[] =
    L"RhythmDoctorDesktopEnhancements_WallpaperSync_v1";
constexpr wchar_t kMsgAttachName[] =
    L"RhythmDoctorDesktopEnhancements_WallpaperAttach_v1";
constexpr wchar_t kMsgDetachName[] =
    L"RhythmDoctorDesktopEnhancements_WallpaperDetach_v1";
constexpr wchar_t kTaskbarSyncEventName[] =
    L"Local\\RhythmDoctorDesktopEnhancements_TaskbarSync_v1";
constexpr UINT_PTR kSubclassId = 0x52445750u;
constexpr UINT_PTR kWatchdogTimerId = 0x52445751u;

struct WallpaperIpcState {
    uint32_t magic;
    uint32_t version;
    volatile LONG explorerReady;
    DWORD explorerPid;
    uint64_t explorerWorkerHwnd;

    // Seqlock: odd = writer in progress, even = stable snapshot
    volatile LONG seq;
    DWORD ownerPid;
    ULONGLONG lastTickMs;
    int32_t active;
    int32_t mode;          // 0 = hue, 1 = tint, 2 = overlay
    int32_t intensityPct;  // 0..100
    float r;
    float g;
    float b;
    float baseR;
    float baseG;
    float baseB;
};

class WallpaperIpcChannel {
public:
    bool EnsureOpen() {
        if (m_view) return true;
        HANDLE initMutex = CreateMutexW(
            nullptr, FALSE, L"Local\\RhythmDoctorWallpaperIpcInitMutex");
        bool locked = false;
        if (initMutex) {
            DWORD waitRes = WaitForSingleObject(initMutex, 5000);
            locked = (waitRes == WAIT_OBJECT_0 || waitRes == WAIT_ABANDONED);
        }
        auto releaseMutex = [&]() {
            if (initMutex) {
                if (locked) ReleaseMutex(initMutex);
                CloseHandle(initMutex);
            }
        };

        m_mapping = CreateFileMappingW(
            INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0,
            sizeof(WallpaperIpcState), kIpcMappingName);
        DWORD createErr = GetLastError();
        if (!m_mapping) {
            releaseMutex();
            return false;
        }
        bool alreadyExists = (createErr == ERROR_ALREADY_EXISTS);
        m_view = static_cast<WallpaperIpcState*>(MapViewOfFile(
            m_mapping, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(WallpaperIpcState)));
        if (!m_view) {
            CloseHandle(m_mapping);
            m_mapping = nullptr;
            releaseMutex();
            return false;
        }
        if (!alreadyExists || m_view->magic != kIpcMagic ||
            m_view->version != kIpcVersion) {
            ZeroMemory(m_view, sizeof(WallpaperIpcState));
            m_view->magic = kIpcMagic;
            m_view->version = kIpcVersion;
        }
        releaseMutex();
        return true;
    }

    void Close() {
        if (m_view) {
            UnmapViewOfFile(m_view);
            m_view = nullptr;
        }
        if (m_mapping) {
            CloseHandle(m_mapping);
            m_mapping = nullptr;
        }
    }

    WallpaperIpcState* View() { return m_view; }

    bool GetReadyExplorerWorker(HWND& outWorkerHwnd) {
        outWorkerHwnd = nullptr;
        if (!EnsureOpen()) return false;
        if (InterlockedCompareExchange(&m_view->explorerReady, 0, 0) == 0) {
            return false;
        }
        HWND hwnd = reinterpret_cast<HWND>(
            static_cast<uintptr_t>(m_view->explorerWorkerHwnd));
        DWORD expectedPid = m_view->explorerPid;
        if (!hwnd || expectedPid == 0 || !IsWindow(hwnd)) {
            return false;
        }
        DWORD actualPid = 0;
        GetWindowThreadProcessId(hwnd, &actualPid);
        if (actualPid != expectedPid) {
            return false;
        }
        outWorkerHwnd = hwnd;
        return true;
    }

    void PublishGameState(bool active, int mode, int intensityPct,
                          float r, float g, float b,
                          float baseR, float baseG, float baseB) {
        if (!EnsureOpen()) return;
        InterlockedIncrement(&m_view->seq);  // odd (writing)
        MemoryBarrier();
        m_view->ownerPid = GetCurrentProcessId();
        m_view->lastTickMs = GetTickCount64();
        m_view->active = active ? 1 : 0;
        m_view->mode = mode;
        m_view->intensityPct = intensityPct;
        m_view->r = r;
        m_view->g = g;
        m_view->b = b;
        m_view->baseR = baseR;
        m_view->baseG = baseG;
        m_view->baseB = baseB;
        MemoryBarrier();
        InterlockedIncrement(&m_view->seq);  // even (stable)
    }

    bool ReadGameState(WallpaperIpcState& out) {
        if (!EnsureOpen()) return false;
        for (int attempt = 0; attempt < 8; ++attempt) {
            LONG s1 = InterlockedCompareExchange(&m_view->seq, 0, 0);
            if ((s1 & 1) != 0) {
                YieldProcessor();
                continue;
            }
            MemoryBarrier();
            out = *m_view;
            MemoryBarrier();
            LONG s2 = InterlockedCompareExchange(&m_view->seq, 0, 0);
            if (s1 == s2) {
                return true;
            }
        }
        return false;
    }

private:
    HANDLE m_mapping = nullptr;
    WallpaperIpcState* m_view = nullptr;
};

static int ModeStringToInt(const std::wstring& mode) {
    if (_wcsicmp(mode.c_str(), L"tint") == 0) return 1;
    if (_wcsicmp(mode.c_str(), L"overlay") == 0) return 2;
    return 0;  // hue
}

// --- Minimal raw WinRT / Windows.UI.Composition ABI definitions ---
// Verified against microsoft/windows-rs metadata; avoids Windows SDK C++/WinRT
// header dependencies under Windhawk's Clang + MinGW-w64 toolchain.

struct WrtColor {
    uint8_t A;
    uint8_t R;
    uint8_t G;
    uint8_t B;
};

struct WrtVector2 {
    float X;
    float Y;
};

struct WrtVector3 {
    float X;
    float Y;
    float Z;
};

struct WrtVector4 {
    float X;
    float Y;
    float Z;
    float W;
};

struct WrtMatrix3x2 {
    float M11, M12, M21, M22, M31, M32;
};

struct WrtMatrix4x4 {
    float M[16];
};

struct WrtQuaternion {
    float X, Y, Z, W;
};

enum WrtGraphicsEffectPropertyMapping : int32_t {
    kPropMapUnknown = 0,
    kPropMapDirect = 1,
    kPropMapVectorX = 2,
    kPropMapVectorY = 3,
    kPropMapVectorZ = 4,
    kPropMapVectorW = 5,
    kPropMapRectToVector4 = 6,
    kPropMapRadiansToDegrees = 7,
};

static const GUID kIidICompositor = {
    0xb403ca50, 0x7f8c, 0x4e83, {0x98, 0x5f, 0xcc, 0x45, 0x06, 0x00, 0x36, 0xd8}};
static const GUID kIidICompositor2 = {
    0x735081dc, 0x5e24, 0x45da, {0xa3, 0x8f, 0xe3, 0x2c, 0xc3, 0x49, 0xa9, 0xa0}};
static const GUID kIidICompositionObject = {
    0xbcb4ad45, 0x7609, 0x4550, {0x93, 0x4f, 0x16, 0x00, 0x2a, 0x68, 0xfd, 0xed}};
static const GUID kIidIVisual = {
    0x117e202d, 0xa859, 0x4c89, {0x87, 0x3b, 0xc2, 0xaa, 0x56, 0x67, 0x88, 0xe3}};
static const GUID kIidIInspectable = {
    0xaf86e2e0, 0xb12d, 0x4c6a, {0x9c, 0x5a, 0xd7, 0xaa, 0x65, 0x10, 0x1e, 0x90}};
static const GUID kIidIContainerVisual = {
    0x02f6bc74, 0xed20, 0x4773, {0xaf, 0xe6, 0xd4, 0x9b, 0x4a, 0x93, 0xdb, 0x32}};
static const GUID kIidISpriteVisual = {
    0x08e05581, 0x1ad1, 0x4f97, {0x97, 0x57, 0x40, 0x2d, 0x76, 0xe4, 0x23, 0x3b}};
static const GUID kIidICompositionBrush = {
    0xab0d7608, 0x30c0, 0x40e9, {0xb5, 0x68, 0xb6, 0x0a, 0x6b, 0xd1, 0xfb, 0x46}};
static const GUID kIidICompositionEffectSourceParameterFactory = {
    0xb3d9f276, 0xaba3, 0x4724, {0xac, 0xf3, 0xd0, 0x39, 0x74, 0x64, 0xdb, 0x1c}};
static const GUID kIidIGraphicsEffect = {
    0xcb51c0ce, 0x8fe6, 0x4636, {0xb2, 0x02, 0x86, 0x1f, 0xaa, 0x07, 0xd8, 0xf3}};
static const GUID kIidIGraphicsEffectSource = {
    0x2d8f9ddc, 0x4339, 0x4eb9, {0x92, 0x16, 0xf9, 0xde, 0xb7, 0x56, 0x58, 0xa2}};
static const GUID kIidIGraphicsEffectD2D1Interop = {
    0x2fc57384, 0xa068, 0x44d7, {0xa3, 0x31, 0x30, 0x98, 0x2f, 0xcf, 0x71, 0x77}};
static const GUID kIidIPropertyValueStatics = {
    0x629bdbc8, 0xd932, 0x4ff4, {0x96, 0xb9, 0x8d, 0x96, 0xc5, 0xc1, 0xe8, 0x58}};
static const GUID kIidIIterableHString = {
    0xe2fcc7c1, 0x3bfc, 0x5a0b, {0xb2, 0xb0, 0x72, 0xe7, 0x69, 0xd1, 0xcb, 0x7e}};
static const GUID kIidIIteratorHString = {
    0x8c304ebb, 0x6615, 0x50a4, {0x88, 0x29, 0x87, 0x9e, 0xcd, 0x44, 0x32, 0x36}};
static const GUID kClsidD2D1HueRotationEffect = {
    0x0f4458ec, 0x4b32, 0x491b, {0x9e, 0x85, 0xbd, 0x73, 0xf4, 0x4d, 0x3e, 0xb6}};
static const GUID kClsidD2D1ArithmeticCompositeEffect = {
    0xfc151437, 0x049a, 0x4784, {0xa2, 0x4a, 0xf1, 0xc4, 0xda, 0xf2, 0x09, 0x87}};

struct IWrtGraphicsEffect : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_Name(HSTRING* name) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Name(HSTRING name) = 0;
};

struct IWrtGraphicsEffectD2D1Interop : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetEffectId(GUID* id) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetNamedPropertyMapping(
        LPCWSTR name, UINT* index,
        WrtGraphicsEffectPropertyMapping* mapping) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetPropertyCount(UINT* count) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetProperty(
        UINT index, IInspectable** value) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetSource(
        UINT index, IInspectable** source) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetSourceCount(UINT* count) = 0;
};

struct IWrtIteratorHString : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_Current(HSTRING* current) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_HasCurrent(unsigned char* hasCurrent) = 0;
    virtual HRESULT STDMETHODCALLTYPE MoveNext(unsigned char* hasCurrent) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetMany(
        UINT32 capacity, HSTRING* value, UINT32* actual) = 0;
};

struct IWrtIterableHString : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE First(IWrtIteratorHString** first) = 0;
};

struct IWrtPropertyValueStatics : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE CreateEmpty(IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateUInt8(uint8_t v, IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateInt16(int16_t v, IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateUInt16(uint16_t v, IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateInt32(int32_t v, IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateUInt32(uint32_t v, IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateInt64(int64_t v, IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateUInt64(uint64_t v, IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateSingle(float v, IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateDouble(double v, IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateChar16(wchar_t v, IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateBoolean(unsigned char v, IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateString(HSTRING v, IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateInspectable(IInspectable* v, IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateGuid(GUID v, IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateDateTime(int64_t v, IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateTimeSpan(int64_t v, IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreatePoint(WrtVector2 v, IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateSize(WrtVector2 v, IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateRect(WrtVector4 v, IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateUInt8Array(UINT32 n, const uint8_t* p, IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateInt16Array(UINT32 n, const int16_t* p, IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateUInt16Array(UINT32 n, const uint16_t* p, IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateInt32Array(UINT32 n, const int32_t* p, IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateUInt32Array(UINT32 n, const uint32_t* p, IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateInt64Array(UINT32 n, const int64_t* p, IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateUInt64Array(UINT32 n, const uint64_t* p, IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateSingleArray(UINT32 n, const float* p, IInspectable** out) = 0;
};

struct IWrtCompositionEffectSourceParameterFactory : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE Create(
        HSTRING name, IInspectable** result) = 0;
};

struct IWrtCompositionPropertySet : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE InsertColor(HSTRING key, WrtColor val) = 0;
    virtual HRESULT STDMETHODCALLTYPE InsertMatrix3x2(HSTRING key, WrtMatrix3x2 val) = 0;
    virtual HRESULT STDMETHODCALLTYPE InsertMatrix4x4(HSTRING key, WrtMatrix4x4 val) = 0;
    virtual HRESULT STDMETHODCALLTYPE InsertQuaternion(HSTRING key, WrtQuaternion val) = 0;
    virtual HRESULT STDMETHODCALLTYPE InsertScalar(HSTRING key, float val) = 0;
    virtual HRESULT STDMETHODCALLTYPE InsertVector2(HSTRING key, WrtVector2 val) = 0;
    virtual HRESULT STDMETHODCALLTYPE InsertVector3(HSTRING key, WrtVector3 val) = 0;
    virtual HRESULT STDMETHODCALLTYPE InsertVector4(HSTRING key, WrtVector4 val) = 0;
};

struct IWrtCompositionObject : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_Compositor(IInspectable** value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Dispatcher(IInspectable** value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Properties(IWrtCompositionPropertySet** value) = 0;
    virtual HRESULT STDMETHODCALLTYPE StartAnimation(HSTRING name, IInspectable* anim) = 0;
    virtual HRESULT STDMETHODCALLTYPE StopAnimation(HSTRING name) = 0;
};

struct IWrtCompositionColorBrush : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_Color(WrtColor* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Color(WrtColor value) = 0;
};

struct IWrtCompositionEffectBrush : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE GetSourceParameter(HSTRING name, IInspectable** result) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetSourceParameter(HSTRING name, IInspectable* source) = 0;
};

struct IWrtCompositionEffectFactory : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE CreateBrush(IWrtCompositionEffectBrush** result) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_ExtendedError(HRESULT* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_LoadStatus(int32_t* value) = 0;
};

struct IWrtVisual : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_AnchorPoint(WrtVector2* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_AnchorPoint(WrtVector2 value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_BackfaceVisibility(int32_t* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_BackfaceVisibility(int32_t value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_BorderMode(int32_t* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_BorderMode(int32_t value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_CenterPoint(WrtVector3* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_CenterPoint(WrtVector3 value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Clip(IInspectable** value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Clip(IInspectable* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_CompositeMode(int32_t* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_CompositeMode(int32_t value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_IsVisible(unsigned char* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_IsVisible(unsigned char value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Offset(WrtVector3* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Offset(WrtVector3 value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Opacity(float* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Opacity(float value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Orientation(WrtQuaternion* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Orientation(WrtQuaternion value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Parent(IInspectable** value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_RotationAngle(float* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_RotationAngle(float value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_RotationAngleInDegrees(float* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_RotationAngleInDegrees(float value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_RotationAxis(WrtVector3* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_RotationAxis(WrtVector3 value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Scale(WrtVector3* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Scale(WrtVector3 value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Size(WrtVector2* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Size(WrtVector2 value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_TransformMatrix(WrtMatrix4x4* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_TransformMatrix(WrtMatrix4x4 value) = 0;
};

struct IWrtVisualCollection : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_Count(int32_t* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE InsertAbove(IWrtVisual* newChild, IWrtVisual* sibling) = 0;
    virtual HRESULT STDMETHODCALLTYPE InsertAtBottom(IWrtVisual* newChild) = 0;
    virtual HRESULT STDMETHODCALLTYPE InsertAtTop(IWrtVisual* newChild) = 0;
    virtual HRESULT STDMETHODCALLTYPE InsertBelow(IWrtVisual* newChild, IWrtVisual* sibling) = 0;
    virtual HRESULT STDMETHODCALLTYPE Remove(IWrtVisual* child) = 0;
    virtual HRESULT STDMETHODCALLTYPE RemoveAll() = 0;
};

struct IWrtContainerVisual : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_Children(IWrtVisualCollection** value) = 0;
};

struct IWrtSpriteVisual : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_Brush(IInspectable** value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Brush(IInspectable* value) = 0;
};

struct IWrtCompositor : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE CreateColorKeyFrameAnimation(IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateColorBrush(IWrtCompositionColorBrush** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateColorBrushWithColor(WrtColor color, IWrtCompositionColorBrush** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateContainerVisual(IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateCubicBezierEasingFunction(WrtVector2 c1, WrtVector2 c2, IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateEffectFactory(IWrtGraphicsEffect* effect, IWrtCompositionEffectFactory** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateEffectFactoryWithProperties(
        IWrtGraphicsEffect* effect, IWrtIterableHString* animatableProps,
        IWrtCompositionEffectFactory** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateExpressionAnimation(IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateExpressionAnimationWithExpression(HSTRING expr, IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateInsetClip(IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateInsetClipWithInsets(float l, float t, float r, float b, IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateLinearEasingFunction(IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreatePropertySet(IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateQuaternionKeyFrameAnimation(IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateScalarKeyFrameAnimation(IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateScopedBatch(int32_t batchType, IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateSpriteVisual(IWrtSpriteVisual** out) = 0;
};

struct IWrtCompositor2 : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE CreateAmbientLight(IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateAnimationGroup(IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateBackdropBrush(IInspectable** out) = 0;
};

// Dynamic combase.dll WinRT helpers (no extra link library needed).
struct CombaseApi {
    using RoGetActivationFactoryFn = HRESULT(WINAPI*)(HSTRING, REFIID, void**);
    using WindowsCreateStringFn = HRESULT(WINAPI*)(LPCWSTR, UINT32, HSTRING*);
    using WindowsDeleteStringFn = HRESULT(WINAPI*)(HSTRING);
    using WindowsDuplicateStringFn = HRESULT(WINAPI*)(HSTRING, HSTRING*);

    RoGetActivationFactoryFn RoGetActivationFactory = nullptr;
    WindowsCreateStringFn WindowsCreateString = nullptr;
    WindowsDeleteStringFn WindowsDeleteString = nullptr;
    WindowsDuplicateStringFn WindowsDuplicateString = nullptr;
    HMODULE m_ownedModule = nullptr;

    ~CombaseApi() { Uninit(); }

    bool Init() {
        if (RoGetActivationFactory && WindowsCreateString &&
            WindowsDeleteString && WindowsDuplicateString) {
            return true;
        }
        HMODULE mod = GetModuleHandleW(L"combase.dll");
        bool loadedByUs = false;
        if (!mod) {
            mod = LoadLibraryExW(L"combase.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
            loadedByUs = (mod != nullptr);
        }
        if (!mod) return false;
        auto load = [mod](const char* name, auto& fn) {
            void* p = reinterpret_cast<void*>(GetProcAddress(mod, name));
            fn = reinterpret_cast<std::remove_reference_t<decltype(fn)>>(p);
        };
        load("RoGetActivationFactory", RoGetActivationFactory);
        load("WindowsCreateString", WindowsCreateString);
        load("WindowsDeleteString", WindowsDeleteString);
        load("WindowsDuplicateString", WindowsDuplicateString);
        const bool ok = RoGetActivationFactory && WindowsCreateString &&
                        WindowsDeleteString && WindowsDuplicateString;
        if (!ok) {
            RoGetActivationFactory = nullptr;
            WindowsCreateString = nullptr;
            WindowsDeleteString = nullptr;
            WindowsDuplicateString = nullptr;
            if (loadedByUs) FreeLibrary(mod);
            return false;
        }
        if (loadedByUs) {
            m_ownedModule = mod;
        }
        return true;
    }

    void Uninit() {
        RoGetActivationFactory = nullptr;
        WindowsCreateString = nullptr;
        WindowsDeleteString = nullptr;
        WindowsDuplicateString = nullptr;
        if (m_ownedModule) {
            FreeLibrary(m_ownedModule);
            m_ownedModule = nullptr;
        }
    }
};

static CombaseApi g_combase;

class ScopedHString {
public:
    ScopedHString() = default;
    explicit ScopedHString(const wchar_t* s) { Set(s); }
    ~ScopedHString() { Reset(); }
    ScopedHString(const ScopedHString&) = delete;
    ScopedHString& operator=(const ScopedHString&) = delete;

    bool Set(const wchar_t* s) {
        Reset();
        if (!s || !g_combase.WindowsCreateString) return false;
        return SUCCEEDED(g_combase.WindowsCreateString(
            s, static_cast<UINT32>(wcslen(s)), &m_hstr));
    }

    void Reset() {
        if (m_hstr && g_combase.WindowsDeleteString) {
            g_combase.WindowsDeleteString(m_hstr);
        }
        m_hstr = nullptr;
    }

    HSTRING Get() const { return m_hstr; }

private:
    HSTRING m_hstr = nullptr;
};

// Lightweight COM IIterator<HSTRING> / IIterable<HSTRING> for animatable property names.
class StringArrayIterator final : public IWrtIteratorHString {
public:
    explicit StringArrayIterator(std::vector<std::wstring> items)
        : m_items(std::move(items)) {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        *ppv = nullptr;
        if (IsEqualIID(riid, IID_IUnknown) ||
            IsEqualIID(riid, kIidIInspectable) ||
            IsEqualIID(riid, kIidIIteratorHString)) {
            *ppv = static_cast<IWrtIteratorHString*>(this);
            AddRef();
            return S_OK;
        }
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override {
        return static_cast<ULONG>(InterlockedIncrement(&m_ref));
    }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG c = static_cast<ULONG>(InterlockedDecrement(&m_ref));
        if (c == 0) delete this;
        return c;
    }
    HRESULT STDMETHODCALLTYPE GetIids(ULONG* iidCount, IID** iids) override {
        if (iidCount) *iidCount = 0;
        if (iids) *iids = nullptr;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetRuntimeClassName(HSTRING* name) override {
        if (name) *name = nullptr;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetTrustLevel(TrustLevel* level) override {
        if (level) *level = BaseTrust;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_Current(HSTRING* current) override {
        if (!current) return E_POINTER;
        *current = nullptr;
        if (m_index >= m_items.size()) return static_cast<HRESULT>(0x8000000BL);
        const std::wstring& s = m_items[m_index];
        return g_combase.WindowsCreateString(
            s.c_str(), static_cast<UINT32>(s.size()), current);
    }
    HRESULT STDMETHODCALLTYPE get_HasCurrent(unsigned char* hasCurrent) override {
        if (!hasCurrent) return E_POINTER;
        *hasCurrent = (m_index < m_items.size()) ? 1 : 0;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE MoveNext(unsigned char* hasCurrent) override {
        if (!hasCurrent) return E_POINTER;
        if (m_index < m_items.size()) ++m_index;
        *hasCurrent = (m_index < m_items.size()) ? 1 : 0;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetMany(
        UINT32 capacity, HSTRING* value, UINT32* actual) override {
        if (!actual) return E_POINTER;
        UINT32 count = 0;
        while (count < capacity && m_index < m_items.size()) {
            const std::wstring& s = m_items[m_index];
            HRESULT hr = g_combase.WindowsCreateString(
                s.c_str(), static_cast<UINT32>(s.size()), &value[count]);
            if (FAILED(hr)) break;
            ++count;
            ++m_index;
        }
        *actual = count;
        return S_OK;
    }

private:
    volatile LONG m_ref = 1;
    std::vector<std::wstring> m_items;
    size_t m_index = 0;
};

class StringArrayIterable final : public IWrtIterableHString {
public:
    explicit StringArrayIterable(std::vector<std::wstring> items)
        : m_items(std::move(items)) {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        *ppv = nullptr;
        if (IsEqualIID(riid, IID_IUnknown) ||
            IsEqualIID(riid, kIidIInspectable) ||
            IsEqualIID(riid, kIidIIterableHString)) {
            *ppv = static_cast<IWrtIterableHString*>(this);
            AddRef();
            return S_OK;
        }
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override {
        return static_cast<ULONG>(InterlockedIncrement(&m_ref));
    }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG c = static_cast<ULONG>(InterlockedDecrement(&m_ref));
        if (c == 0) delete this;
        return c;
    }
    HRESULT STDMETHODCALLTYPE GetIids(ULONG* iidCount, IID** iids) override {
        if (iidCount) *iidCount = 0;
        if (iids) *iids = nullptr;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetRuntimeClassName(HSTRING* name) override {
        if (name) *name = nullptr;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetTrustLevel(TrustLevel* level) override {
        if (level) *level = BaseTrust;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE First(IWrtIteratorHString** first) override {
        if (!first) return E_POINTER;
        *first = new StringArrayIterator(m_items);
        return S_OK;
    }

private:
    volatile LONG m_ref = 1;
    std::vector<std::wstring> m_items;
};

static std::atomic<LONG> g_activeGraphicsEffectNodes{0};

// Custom IGraphicsEffect + IGraphicsEffectD2D1Interop node for CLSID_D2D1HueRotation.
class HueRotationEffectNode final
    : public IWrtGraphicsEffect,
      public IWrtGraphicsEffectD2D1Interop {
public:
    HueRotationEffectNode(IWrtPropertyValueStatics* propStatics,
                          IInspectable* source)
        : m_propStatics(propStatics), m_source(source) {
        g_activeGraphicsEffectNodes.fetch_add(1, std::memory_order_acq_rel);
        if (m_propStatics) m_propStatics->AddRef();
        if (m_source) m_source->AddRef();
        m_name.Set(L"Hue");
    }
    ~HueRotationEffectNode() {
        if (m_source) m_source->Release();
        if (m_propStatics) m_propStatics->Release();
        g_activeGraphicsEffectNodes.fetch_sub(1, std::memory_order_acq_rel);
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        *ppv = nullptr;
        if (IsEqualIID(riid, IID_IUnknown) ||
            IsEqualIID(riid, kIidIInspectable) ||
            IsEqualIID(riid, kIidIGraphicsEffect) ||
            IsEqualIID(riid, kIidIGraphicsEffectSource)) {
            *ppv = static_cast<IWrtGraphicsEffect*>(this);
            AddRef();
            return S_OK;
        }
        if (IsEqualIID(riid, kIidIGraphicsEffectD2D1Interop)) {
            *ppv = static_cast<IWrtGraphicsEffectD2D1Interop*>(this);
            AddRef();
            return S_OK;
        }
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override {
        return static_cast<ULONG>(InterlockedIncrement(&m_ref));
    }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG c = static_cast<ULONG>(InterlockedDecrement(&m_ref));
        if (c == 0) delete this;
        return c;
    }
    HRESULT STDMETHODCALLTYPE GetIids(ULONG* iidCount, IID** iids) override {
        if (iidCount) *iidCount = 0;
        if (iids) *iids = nullptr;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetRuntimeClassName(HSTRING* name) override {
        if (name) *name = nullptr;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetTrustLevel(TrustLevel* level) override {
        if (level) *level = BaseTrust;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_Name(HSTRING* name) override {
        if (!name) return E_POINTER;
        return g_combase.WindowsDuplicateString(m_name.Get(), name);
    }
    HRESULT STDMETHODCALLTYPE put_Name(HSTRING) override { return S_OK; }

    HRESULT STDMETHODCALLTYPE GetEffectId(GUID* id) override {
        if (!id) return E_POINTER;
        *id = kClsidD2D1HueRotationEffect;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetNamedPropertyMapping(
        LPCWSTR name, UINT* index,
        WrtGraphicsEffectPropertyMapping* mapping) override {
        if (!name || !index || !mapping) return E_INVALIDARG;
        if (_wcsicmp(name, L"Angle") == 0) {
            *index = 0u;  // D2D1_HUEROTATION_PROP_ANGLE (degrees)
            *mapping = kPropMapDirect;
            return S_OK;
        }
        return E_INVALIDARG;
    }
    HRESULT STDMETHODCALLTYPE GetPropertyCount(UINT* count) override {
        if (!count) return E_POINTER;
        *count = 1u;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetProperty(
        UINT index, IInspectable** value) override {
        if (!value) return E_POINTER;
        *value = nullptr;
        if (index == 0u && m_propStatics) {
            return m_propStatics->CreateSingle(0.0f, value);
        }
        return E_INVALIDARG;
    }
    HRESULT STDMETHODCALLTYPE GetSource(
        UINT index, IInspectable** source) override {
        if (!source) return E_POINTER;
        *source = nullptr;
        if (index == 0u && m_source) {
            m_source->AddRef();
            *source = m_source;
            return S_OK;
        }
        return E_INVALIDARG;
    }
    HRESULT STDMETHODCALLTYPE GetSourceCount(UINT* count) override {
        if (!count) return E_POINTER;
        *count = 1u;
        return S_OK;
    }

private:
    volatile LONG m_ref = 1;
    IWrtPropertyValueStatics* m_propStatics = nullptr;
    IInspectable* m_source = nullptr;
    ScopedHString m_name;
};

// Custom IGraphicsEffect + IGraphicsEffectD2D1Interop node for CLSID_D2D1ArithmeticComposite.
class ArithmeticCompositeEffectNode final
    : public IWrtGraphicsEffect,
      public IWrtGraphicsEffectD2D1Interop {
public:
    ArithmeticCompositeEffectNode(IWrtPropertyValueStatics* propStatics,
                                  IInspectable* source1,
                                  IInspectable* source2)
        : m_propStatics(propStatics), m_source1(source1), m_source2(source2) {
        g_activeGraphicsEffectNodes.fetch_add(1, std::memory_order_acq_rel);
        if (m_propStatics) m_propStatics->AddRef();
        if (m_source1) m_source1->AddRef();
        if (m_source2) m_source2->AddRef();
        m_name.Set(L"Arith");
    }
    ~ArithmeticCompositeEffectNode() {
        if (m_source2) m_source2->Release();
        if (m_source1) m_source1->Release();
        if (m_propStatics) m_propStatics->Release();
        g_activeGraphicsEffectNodes.fetch_sub(1, std::memory_order_acq_rel);
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        *ppv = nullptr;
        if (IsEqualIID(riid, IID_IUnknown) ||
            IsEqualIID(riid, kIidIInspectable) ||
            IsEqualIID(riid, kIidIGraphicsEffect) ||
            IsEqualIID(riid, kIidIGraphicsEffectSource)) {
            *ppv = static_cast<IWrtGraphicsEffect*>(this);
            AddRef();
            return S_OK;
        }
        if (IsEqualIID(riid, kIidIGraphicsEffectD2D1Interop)) {
            *ppv = static_cast<IWrtGraphicsEffectD2D1Interop*>(this);
            AddRef();
            return S_OK;
        }
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override {
        return static_cast<ULONG>(InterlockedIncrement(&m_ref));
    }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG c = static_cast<ULONG>(InterlockedDecrement(&m_ref));
        if (c == 0) delete this;
        return c;
    }
    HRESULT STDMETHODCALLTYPE GetIids(ULONG* iidCount, IID** iids) override {
        if (iidCount) *iidCount = 0;
        if (iids) *iids = nullptr;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetRuntimeClassName(HSTRING* name) override {
        if (name) *name = nullptr;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetTrustLevel(TrustLevel* level) override {
        if (level) *level = BaseTrust;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE get_Name(HSTRING* name) override {
        if (!name) return E_POINTER;
        return g_combase.WindowsDuplicateString(m_name.Get(), name);
    }
    HRESULT STDMETHODCALLTYPE put_Name(HSTRING) override { return S_OK; }

    HRESULT STDMETHODCALLTYPE GetEffectId(GUID* id) override {
        if (!id) return E_POINTER;
        *id = kClsidD2D1ArithmeticCompositeEffect;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetNamedPropertyMapping(
        LPCWSTR name, UINT* index,
        WrtGraphicsEffectPropertyMapping* mapping) override {
        if (!name || !index || !mapping) return E_INVALIDARG;
        if (_wcsicmp(name, L"MultiplyAmount") == 0) {
            *index = 0u;
            *mapping = kPropMapVectorX;
            return S_OK;
        }
        if (_wcsicmp(name, L"Source1Amount") == 0) {
            *index = 0u;
            *mapping = kPropMapVectorY;
            return S_OK;
        }
        if (_wcsicmp(name, L"Source2Amount") == 0) {
            *index = 0u;
            *mapping = kPropMapVectorZ;
            return S_OK;
        }
        if (_wcsicmp(name, L"Offset") == 0) {
            *index = 0u;
            *mapping = kPropMapVectorW;
            return S_OK;
        }
        return E_INVALIDARG;
    }
    HRESULT STDMETHODCALLTYPE GetPropertyCount(UINT* count) override {
        if (!count) return E_POINTER;
        *count = 2u;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetProperty(
        UINT index, IInspectable** value) override {
        if (!value) return E_POINTER;
        *value = nullptr;
        if (!m_propStatics) return E_FAIL;
        if (index == 0u) {
            const float coeffs[4] = {0.0f, 1.0f, 0.0f, 0.0f};
            return m_propStatics->CreateSingleArray(4u, coeffs, value);
        }
        if (index == 1u) {
            return m_propStatics->CreateBoolean(1, value);
        }
        return E_INVALIDARG;
    }
    HRESULT STDMETHODCALLTYPE GetSource(
        UINT index, IInspectable** source) override {
        if (!source) return E_POINTER;
        *source = nullptr;
        if (index == 0u && m_source1) {
            m_source1->AddRef();
            *source = m_source1;
            return S_OK;
        }
        if (index == 1u && m_source2) {
            m_source2->AddRef();
            *source = m_source2;
            return S_OK;
        }
        return E_INVALIDARG;
    }
    HRESULT STDMETHODCALLTYPE GetSourceCount(UINT* count) override {
        if (!count) return E_POINTER;
        *count = 2u;
        return S_OK;
    }

private:
    volatile LONG m_ref = 1;
    IWrtPropertyValueStatics* m_propStatics = nullptr;
    IInspectable* m_source1 = nullptr;
    IInspectable* m_source2 = nullptr;
    ScopedHString m_name;
};

static bool IsReadableMemory(const void* ptr, size_t bytes) {
    if (!ptr || reinterpret_cast<uintptr_t>(ptr) < 0x10000u) return false;
    MEMORY_BASIC_INFORMATION mbi{};
    if (VirtualQuery(ptr, &mbi, sizeof(mbi)) == 0) return false;
    if (mbi.State != MEM_COMMIT) return false;
    const DWORD prot = mbi.Protect & 0xFFu;
    if (prot == PAGE_NOACCESS || (mbi.Protect & PAGE_GUARD)) return false;
    uintptr_t start = reinterpret_cast<uintptr_t>(ptr);
    uintptr_t regionEnd =
        reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
    return start + bytes <= regionEnd;
}

static bool IsPointerInModule(const void* ptr, HMODULE mod) {
    if (!ptr || !mod) return false;
    auto base = reinterpret_cast<uintptr_t>(mod);
    auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (!IsReadableMemory(dos, sizeof(IMAGE_DOS_HEADER)) ||
        dos->e_magic != IMAGE_DOS_SIGNATURE) {
        return false;
    }
    auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    if (!IsReadableMemory(nt, sizeof(IMAGE_NT_HEADERS)) ||
        nt->Signature != IMAGE_NT_SIGNATURE) {
        return false;
    }
    uintptr_t addr = reinterpret_cast<uintptr_t>(ptr);
    return addr >= base && addr < base + nt->OptionalHeader.SizeOfImage;
}

static bool IsValidComVtable(const void* vtbl) {
    if (!vtbl || reinterpret_cast<uintptr_t>(vtbl) < 0x10000u) return false;
    MEMORY_BASIC_INFORMATION vtblMbi{};
    if (VirtualQuery(vtbl, &vtblMbi, sizeof(vtblMbi)) == 0) return false;
    if (vtblMbi.State != MEM_COMMIT || vtblMbi.Type != MEM_IMAGE) return false;
    if (vtblMbi.Protect & PAGE_GUARD) return false;
    const DWORD vtblProt = vtblMbi.Protect & 0xFFu;
    if (vtblProt != PAGE_READONLY && vtblProt != PAGE_EXECUTE_READ) {
        return false;
    }
    uintptr_t vtblStart = reinterpret_cast<uintptr_t>(vtbl);
    uintptr_t vtblRegionEnd =
        reinterpret_cast<uintptr_t>(vtblMbi.BaseAddress) + vtblMbi.RegionSize;
    if (vtblStart + 3 * sizeof(void*) > vtblRegionEnd) return false;

    HMODULE vtblModule = nullptr;
    if (!GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(vtbl), &vtblModule) ||
        !vtblModule) {
        return false;
    }

    const auto* entries = reinterpret_cast<const void* const*>(vtbl);
    for (size_t i = 0; i < 3; ++i) {
        const void* fn = entries[i];
        if (!fn || reinterpret_cast<uintptr_t>(fn) < 0x10000u) return false;
        MEMORY_BASIC_INFORMATION fnMbi{};
        if (VirtualQuery(fn, &fnMbi, sizeof(fnMbi)) == 0) return false;
        if (fnMbi.State != MEM_COMMIT || fnMbi.Type != MEM_IMAGE) return false;
        if (fnMbi.Protect & PAGE_GUARD) return false;
        const DWORD fnProt = fnMbi.Protect & 0xFFu;
        if (fnProt != PAGE_EXECUTE_READ &&
            fnProt != PAGE_EXECUTE_READWRITE &&
            fnProt != PAGE_EXECUTE) {
            return false;
        }
        if (!IsPointerInModule(fn, vtblModule)) return false;
    }
    return true;
}

static uint8_t FloatToByte(float v) {
    v = std::max(0.0f, std::min(1.0f, v));
    return static_cast<uint8_t>(v * 255.0f + 0.5f);
}

static bool IsProcessAlive(DWORD pid) {
    if (pid == 0) return false;
    HANDLE h = OpenProcess(SYNCHRONIZE, FALSE, pid);
    if (!h) return false;
    bool alive = (WaitForSingleObject(h, 0) == WAIT_TIMEOUT);
    CloseHandle(h);
    return alive;
}

// Singleton controller running inside explorer.exe (on WorkerW's UI thread).
class ExplorerCompositionHost {
public:
    bool Init() {
        m_wmSync = RegisterWindowMessageW(kMsgSyncName);
        m_wmAttach = RegisterWindowMessageW(kMsgAttachName);
        m_wmDetach = RegisterWindowMessageW(kMsgDetachName);
        if (!m_wmSync || !m_wmAttach || !m_wmDetach) return false;

        m_stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (!m_stopEvent) return false;

        m_attachThread = CreateThread(
            nullptr, 0, &AttachThreadProc, this, 0, nullptr);
        if (!m_attachThread) {
            CloseHandle(m_stopEvent);
            m_stopEvent = nullptr;
            return false;
        }
        return true;
    }

    void Shutdown() {
        if (m_stopEvent) SetEvent(m_stopEvent);
        bool pinnedDll = false;
        if (m_attachThread) {
            DWORD waitRes = WaitForSingleObject(m_attachThread, 3000);
            if (waitRes != WAIT_OBJECT_0) {
                pinnedDll = true;
                ModLog(L"EXPLORER-WP: Attach thread did not exit cleanly (wait=%lu); pinning module",
                       waitRes);
            }
            CloseHandle(m_attachThread);
            m_attachThread = nullptr;
        }
        HWND hwnd = m_workerHwnd.exchange(nullptr, std::memory_order_acq_rel);
        if (hwnd) {
            if (IsWindow(hwnd)) {
                LRESULT sendRes = SendMessageTimeoutW(
                    hwnd, m_wmDetach, 0, 0,
                    SMTO_ABORTIFHUNG | SMTO_NORMAL, 2000, nullptr);
                if (sendRes == 0 ||
                    !m_detached.load(std::memory_order_acquire)) {
                    pinnedDll = true;
                    ModLog(L"EXPLORER-WP: Detach failed or timed out (res=%ld detached=%d); pinning module",
                           static_cast<long>(sendRes),
                           int(m_detached.load(std::memory_order_acquire)));
                }
            }
        }
        if (!pinnedDll) {
            const ULONGLONG effectDeadline = GetTickCount64() + 500;
            while (g_activeGraphicsEffectNodes.load(std::memory_order_acquire) > 0 &&
                   GetTickCount64() < effectDeadline) {
                Sleep(1);
            }
            const LONG remainingEffects =
                g_activeGraphicsEffectNodes.load(std::memory_order_acquire);
            if (remainingEffects > 0) {
                pinnedDll = true;
                ModLog(L"EXPLORER-WP: %ld custom IGraphicsEffect node(s) still referenced by DWM; pinning module",
                       remainingEffects);
            }
        }
        if (pinnedDll) {
            m_pinned.store(true, std::memory_order_release);
            g_hookDrain.PinCurrentModule();
        }
        if (m_ipc.View()) {
            InterlockedExchange(&m_ipc.View()->explorerReady, 0);
            m_ipc.View()->explorerWorkerHwnd = 0;
        }
        if (m_pinned.load(std::memory_order_acquire)) {
            return;
        }
        s_instance = nullptr;
        m_ipc.Close();
        if (m_stopEvent) {
            CloseHandle(m_stopEvent);
            m_stopEvent = nullptr;
        }
        m_propHueAngle.Reset();
        m_propMul.Reset();
        m_propSrc1.Reset();
        m_propSrc2.Reset();
        m_propOffset.Reset();
        g_combase.Uninit();
    }

private:
    static ExplorerCompositionHost* s_instance;

    static HWND FindCWallpaperWindowHwnd() {
        HWND progman = FindWindowW(L"Progman", nullptr);
        if (!progman) return nullptr;
        HMODULE shell32 = GetModuleHandleW(L"shell32.dll");
        if (!shell32) return nullptr;
        DWORD selfPid = GetCurrentProcessId();

        constexpr int kMaxWorkerWProbes = 64;
        HWND child = nullptr;
        for (int probed = 0;
             probed < kMaxWorkerWProbes &&
             (child = FindWindowExW(progman, child, L"WorkerW", nullptr)) !=
                 nullptr;
             ++probed) {
            if (!IsWindow(child)) continue;
            DWORD pid = 0;
            GetWindowThreadProcessId(child, &pid);
            if (pid != selfPid) continue;
            auto* pObj = reinterpret_cast<const BYTE*>(
                GetWindowLongPtrW(child, 0));
            if (!pObj) continue;
            struct CWallpaperWindowHeader {
                const void* vtbl;
                HWND storedHwnd;
            };
            CWallpaperWindowHeader hdr{};
            SIZE_T bytesRead = 0;
            if (!ReadProcessMemory(GetCurrentProcess(), pObj, &hdr,
                                   sizeof(hdr), &bytesRead) ||
                bytesRead != sizeof(hdr)) {
                continue;
            }
            if (!IsPointerInModule(hdr.vtbl, shell32)) continue;
            if (hdr.storedHwnd != child || !IsWindow(child)) continue;
            return child;
        }
        return nullptr;
    }

    static DWORD WINAPI AttachThreadProc(LPVOID param) {
        auto* self = static_cast<ExplorerCompositionHost*>(param);
        // Wait up to 30 seconds for Progman -> WorkerW (CWallpaperWindow) on
        // fresh explorer.exe startup, or attach immediately if already running.
        for (int attempt = 0; attempt < 60; ++attempt) {
            if (WaitForSingleObject(self->m_stopEvent, 0) == WAIT_OBJECT_0) {
                return 0;
            }
            HWND worker = FindCWallpaperWindowHwnd();
            if (worker) {
                if (self->AttachOnWorkerThread(worker)) {
                    return 0;
                }
            }
            if (WaitForSingleObject(self->m_stopEvent, 500) == WAIT_OBJECT_0) {
                return 0;
            }
        }
        if (g_logWallpaperSync) {
            ModLog(L"EXPLORER-WP: CWallpaperWindow not found (pre-24H2 or classic desktop); in-process fallback will be used");
        }
        return 0;
    }

    bool AttachOnWorkerThread(HWND worker) {
        DWORD tid = GetWindowThreadProcessId(worker, nullptr);
        if (!tid) return false;
        s_instance = this;
        m_pendingAttachHwnd = worker;
        m_attachSucceeded.store(false, std::memory_order_release);
        m_detached.store(false, std::memory_order_release);

        HHOOK hook = SetWindowsHookExW(
            WH_CALLWNDPROC, &OneShotAttachHookProc, nullptr, tid);
        if (!hook) {
            ModLog(L"EXPLORER-WP: SetWindowsHookExW failed err=%lu",
                   GetLastError());
            return false;
        }
        SendMessageTimeoutW(
            worker, m_wmAttach, 0, 0,
            SMTO_ABORTIFHUNG | SMTO_NORMAL, 2000, nullptr);
        UnhookWindowsHookEx(hook);
        return m_attachSucceeded.load(std::memory_order_acquire);
    }

    static LRESULT CALLBACK OneShotAttachHookProc(
        int code, WPARAM wParam, LPARAM lParam) {
        if (code == HC_ACTION && lParam && s_instance) {
            const auto* cwp = reinterpret_cast<const CWPSTRUCT*>(lParam);
            if (cwp->hwnd == s_instance->m_pendingAttachHwnd &&
                cwp->message == s_instance->m_wmAttach) {
                s_instance->OnUiThreadAttach(cwp->hwnd);
            }
        }
        return CallNextHookEx(nullptr, code, wParam, lParam);
    }

    static LRESULT CALLBACK WorkerWSubclassProc(
        HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam,
        UINT_PTR subclassId, DWORD_PTR refData) {
        auto* self = reinterpret_cast<ExplorerCompositionHost*>(refData);
        if (self) {
            if (msg == self->m_wmSync) {
                self->OnUiThreadSync();
                return 0;
            }
            if (msg == self->m_wmDetach) {
                self->OnUiThreadDetach(hwnd);
                RemoveWindowSubclass(hwnd, &WorkerWSubclassProc, subclassId);
                self->m_detached.store(true, std::memory_order_release);
                return 0;
            }
            if (msg == WM_TIMER && wParam == kWatchdogTimerId) {
                self->OnUiThreadWatchdog(hwnd);
                return 0;
            }
            if (msg == WM_NCDESTROY) {
                self->OnUiThreadDetach(hwnd);
                RemoveWindowSubclass(hwnd, &WorkerWSubclassProc, subclassId);
                self->m_detached.store(true, std::memory_order_release);
            }
        }
        return DefSubclassProc(hwnd, msg, wParam, lParam);
    }

    // Self-verifying extraction of CWallpaperWindow's Compositor and Root ContainerVisual.
    bool ExtractWallpaperComposition(HWND worker) {
        if (!worker || !IsWindow(worker)) return false;
        const auto* pObj =
            reinterpret_cast<const BYTE*>(GetWindowLongPtrW(worker, 0));
        if (!IsReadableMemory(pObj, 0x90 + sizeof(void*))) return false;

        // Probe only verified Win11 24H2/25H2 layout (+0x38 -> Composition* -> +0x10 ICompositor*).
        // Never blindly scan arbitrary offsets with QueryInterface (vtable slot 0 on non-COM objects crashes).
        auto tryCompositorPtr = [&](const void* rawPtr) -> bool {
            if (!IsReadableMemory(rawPtr, sizeof(void*))) return false;
            auto* unk = const_cast<IUnknown*>(
                reinterpret_cast<const IUnknown*>(rawPtr));
            // Verify vtable and IUnknown entries reside in valid image memory before QI.
            const void* vtbl = *reinterpret_cast<const void* const*>(rawPtr);
            if (!IsValidComVtable(vtbl)) return false;

            IWrtCompositor* comp = nullptr;
            IWrtCompositor2* comp2 = nullptr;
            if (SUCCEEDED(unk->QueryInterface(
                    kIidICompositor, reinterpret_cast<void**>(&comp))) &&
                comp) {
                if (SUCCEEDED(comp->QueryInterface(
                        kIidICompositor2, reinterpret_cast<void**>(&comp2))) &&
                    comp2) {
                    m_compositor = comp;
                    m_compositor2 = comp2;
                    return true;
                }
                comp->Release();
            }
            return false;
        };

        const void* pComp =
            *reinterpret_cast<const void* const*>(pObj + 0x38);
        if (IsReadableMemory(pComp, 0x20)) {
            const auto* compBytes = reinterpret_cast<const BYTE*>(pComp);
            const void* inner =
                *reinterpret_cast<const void* const*>(compBytes + 0x10);
            tryCompositorPtr(inner);
        }
        if (!m_compositor || !m_compositor2) return false;

        // Probe only verified root SpriteVisual/ContainerVisual at +0x50.
        const void* rawRoot =
            *reinterpret_cast<const void* const*>(pObj + 0x50);
        if (IsReadableMemory(rawRoot, sizeof(void*))) {
            const void* vtbl = *reinterpret_cast<const void* const*>(rawRoot);
            if (IsValidComVtable(vtbl)) {
                auto* unk = const_cast<IUnknown*>(
                    reinterpret_cast<const IUnknown*>(rawRoot));
                IWrtSpriteVisual* sprite = nullptr;
                IWrtContainerVisual* container = nullptr;
                if (SUCCEEDED(unk->QueryInterface(
                        kIidISpriteVisual, reinterpret_cast<void**>(&sprite))) &&
                    sprite) {
                    bool ok = SUCCEEDED(sprite->QueryInterface(
                                  kIidIContainerVisual,
                                  reinterpret_cast<void**>(&container))) &&
                              container != nullptr;
                    sprite->Release();
                    if (ok) {
                        m_rootContainer = container;
                    }
                }
            }
        }
        return m_rootContainer != nullptr;
    }

    bool BuildEffectPipeline() {
        if (!g_combase.Init()) return false;

        ScopedHString propClassName(L"Windows.Foundation.PropertyValue");
        HRESULT hr = g_combase.RoGetActivationFactory(
            propClassName.Get(), kIidIPropertyValueStatics,
            reinterpret_cast<void**>(&m_propStatics));
        if (FAILED(hr) || !m_propStatics) {
            ModLog(L"EXPLORER-WP: PropertyValue factory failed hr=0x%08X",
                   static_cast<unsigned>(hr));
            return false;
        }

        ScopedHString srcParamClass(
            L"Windows.UI.Composition.CompositionEffectSourceParameter");
        hr = g_combase.RoGetActivationFactory(
            srcParamClass.Get(), kIidICompositionEffectSourceParameterFactory,
            reinterpret_cast<void**>(&m_srcParamFactory));
        if (FAILED(hr) || !m_srcParamFactory) {
            ModLog(L"EXPLORER-WP: SourceParameter factory failed hr=0x%08X",
                   static_cast<unsigned>(hr));
            return false;
        }

        ScopedHString backdropName(L"Backdrop");
        ScopedHString tintName(L"Tint");
        IInspectable* srcBackdrop = nullptr;
        IInspectable* srcTint = nullptr;
        hr = m_srcParamFactory->Create(backdropName.Get(), &srcBackdrop);
        if (FAILED(hr) || !srcBackdrop) return false;
        hr = m_srcParamFactory->Create(tintName.Get(), &srcTint);
        if (FAILED(hr) || !srcTint) {
            srcBackdrop->Release();
            return false;
        }

        auto* hueNode = new HueRotationEffectNode(m_propStatics, srcBackdrop);
        auto* arithNode = new ArithmeticCompositeEffectNode(
            m_propStatics, static_cast<IWrtGraphicsEffect*>(hueNode), srcTint);

        auto* animProps = new StringArrayIterable({
            L"Hue.Angle",
            L"Arith.MultiplyAmount",
            L"Arith.Source1Amount",
            L"Arith.Source2Amount",
            L"Arith.Offset",
        });

        IWrtCompositionEffectFactory* factory = nullptr;
        hr = m_compositor->CreateEffectFactoryWithProperties(
            static_cast<IWrtGraphicsEffect*>(arithNode), animProps, &factory);

        animProps->Release();
        arithNode->Release();
        hueNode->Release();
        srcTint->Release();
        srcBackdrop->Release();

        if (FAILED(hr) || !factory) {
            ModLog(L"EXPLORER-WP: CreateEffectFactoryWithProperties failed hr=0x%08X",
                   static_cast<unsigned>(hr));
            return false;
        }

        int32_t loadStatus = -1;
        HRESULT extErr = S_OK;
        factory->get_LoadStatus(&loadStatus);
        factory->get_ExtendedError(&extErr);
        // CompositionEffectFactoryLoadStatus: 0 = Success, 2 = Pending (async DWM compile).
        if ((loadStatus != 0 && loadStatus != 2) || FAILED(extErr)) {
            ModLog(L"EXPLORER-WP: EffectFactory failed loadStatus=%d extErr=0x%08X",
                   loadStatus, static_cast<unsigned>(extErr));
            factory->Release();
            return false;
        }

        hr = factory->CreateBrush(&m_effectBrush);
        factory->Release();
        if (FAILED(hr) || !m_effectBrush) {
            ModLog(L"EXPLORER-WP: CreateBrush failed hr=0x%08X",
                   static_cast<unsigned>(hr));
            return false;
        }

        IWrtCompositionObject* brushObj = nullptr;
        hr = m_effectBrush->QueryInterface(
            kIidICompositionObject, reinterpret_cast<void**>(&brushObj));
        if (FAILED(hr) || !brushObj) return false;
        hr = brushObj->get_Properties(&m_effectProps);
        brushObj->Release();
        if (FAILED(hr) || !m_effectProps) return false;

        hr = m_compositor2->CreateBackdropBrush(&m_backdropBrush);
        if (FAILED(hr) || !m_backdropBrush) {
            ModLog(L"EXPLORER-WP: CreateBackdropBrush failed hr=0x%08X",
                   static_cast<unsigned>(hr));
            return false;
        }

        WrtColor white{255, 255, 255, 255};
        hr = m_compositor->CreateColorBrushWithColor(white, &m_tintBrush);
        if (FAILED(hr) || !m_tintBrush) return false;

        IInspectable* backdropAsBrush = nullptr;
        IInspectable* tintAsBrush = nullptr;
        m_backdropBrush->QueryInterface(
            kIidICompositionBrush, reinterpret_cast<void**>(&backdropAsBrush));
        m_tintBrush->QueryInterface(
            kIidICompositionBrush, reinterpret_cast<void**>(&tintAsBrush));
        if (!backdropAsBrush || !tintAsBrush) {
            if (backdropAsBrush) backdropAsBrush->Release();
            if (tintAsBrush) tintAsBrush->Release();
            return false;
        }

        hr = m_effectBrush->SetSourceParameter(
            backdropName.Get(), backdropAsBrush);
        HRESULT hr2 = m_effectBrush->SetSourceParameter(
            tintName.Get(), tintAsBrush);
        backdropAsBrush->Release();
        tintAsBrush->Release();
        if (FAILED(hr) || FAILED(hr2)) {
            ModLog(L"EXPLORER-WP: SetSourceParameter failed hr1=0x%08X hr2=0x%08X",
                   static_cast<unsigned>(hr), static_cast<unsigned>(hr2));
            return false;
        }

        hr = m_compositor->CreateSpriteVisual(&m_effectSprite);
        if (FAILED(hr) || !m_effectSprite) return false;

        hr = m_effectSprite->QueryInterface(
            kIidIVisual, reinterpret_cast<void**>(&m_effectVisual));
        if (FAILED(hr) || !m_effectVisual) return false;

        IInspectable* effectAsBrush = nullptr;
        m_effectBrush->QueryInterface(
            kIidICompositionBrush, reinterpret_cast<void**>(&effectAsBrush));
        if (!effectAsBrush) return false;
        hr = m_effectSprite->put_Brush(effectAsBrush);
        effectAsBrush->Release();
        if (FAILED(hr)) return false;

        // Match CWallpaperWindow's root virtual canvas size (32767 x 32767).
        m_effectVisual->put_Size(WrtVector2{32767.0f, 32767.0f});
        m_effectVisual->put_IsVisible(0);

        m_propHueAngle.Set(L"Hue.Angle");
        m_propMul.Set(L"Arith.MultiplyAmount");
        m_propSrc1.Set(L"Arith.Source1Amount");
        m_propSrc2.Set(L"Arith.Source2Amount");
        m_propOffset.Set(L"Arith.Offset");

        return EnsureAttachedToRoot();
    }

    bool EnsureAttachedToRoot() {
        if (!m_rootContainer || !m_effectVisual) return false;
        IInspectable* parent = nullptr;
        if (SUCCEEDED(m_effectVisual->get_Parent(&parent)) && parent) {
            parent->Release();
            return true;
        }
        IWrtVisualCollection* children = nullptr;
        if (FAILED(m_rootContainer->get_Children(&children)) || !children) {
            return false;
        }
        HRESULT hr = children->InsertAtTop(m_effectVisual);
        children->Release();
        return SUCCEEDED(hr);
    }

    void OnUiThreadAttach(HWND worker) {
        if (m_attached || !worker || !IsWindow(worker)) return;
        if (!ExtractWallpaperComposition(worker)) {
            ModLog(L"EXPLORER-WP: Could not verify CWallpaperWindow composition fields on hwnd=%p",
                   worker);
            ReleaseComObjects();
            return;
        }
        if (!BuildEffectPipeline()) {
            ReleaseComObjects();
            return;
        }
        if (!SetWindowSubclass(worker, &WorkerWSubclassProc, kSubclassId,
                               reinterpret_cast<DWORD_PTR>(this))) {
            ModLog(L"EXPLORER-WP: SetWindowSubclass failed on hwnd=%p", worker);
            ReleaseComObjects();
            return;
        }
        m_attached = true;
        m_attachSucceeded.store(true, std::memory_order_release);
        m_workerHwnd.store(worker, std::memory_order_release);

        if (m_ipc.EnsureOpen()) {
            m_ipc.View()->explorerPid = GetCurrentProcessId();
            m_ipc.View()->explorerWorkerHwnd =
                static_cast<uint64_t>(reinterpret_cast<uintptr_t>(worker));
            InterlockedExchange(&m_ipc.View()->explorerReady, 1);
        }
        ModLog(L"EXPLORER-WP: Attached zero-copy Composition backdrop effect to CWallpaperWindow hwnd=%p",
               worker);
    }

    void OnUiThreadSync() {
        if (!m_attached || !m_effectVisual || !m_effectProps || !m_tintBrush) {
            return;
        }
        WallpaperIpcState st{};
        if (!m_ipc.ReadGameState(st)) return;

        if (!st.active || st.intensityPct <= 0) {
            SetEffectVisible(false);
            return;
        }

        // Re-insert at top if CWallpaperWindow::UpdateRootVisual cleared Children().
        EnsureAttachedToRoot();

        const float intensity =
            std::max(0.0f, std::min(1.0f, st.intensityPct / 100.0f));
        float hueDeg = 0.0f;
        float k1 = 0.0f;
        float k2 = 1.0f;
        float k3 = 0.0f;
        float k4 = 0.0f;
        WrtColor tintCol{255, 255, 255, 255};

        if (st.mode == 1) {
            // Tint (1:1 multiply with UnityEngine.UI.Image.color)
            // out = intensity * (backdrop * tint) + (1 - intensity) * backdrop
            // Alpha: intensity*1*1 + (1-intensity)*1 = 1.0 (opaque)
            tintCol = WrtColor{255, FloatToByte(st.r), FloatToByte(st.g),
                               FloatToByte(st.b)};
            k1 = intensity;
            k2 = 1.0f - intensity;
        } else if (st.mode == 2) {
            // Overlay (translucent color wash)
            // out = (1 - alpha) * backdrop + alpha * overlayColor
            // Alpha: (1 - alpha)*1 + alpha*1 = 1.0 (opaque)
            const float alpha = 0.45f * intensity;
            tintCol = WrtColor{255, FloatToByte(st.r), FloatToByte(st.g),
                               FloatToByte(st.b)};
            k2 = 1.0f - alpha;
            k3 = alpha;
        } else {
            // Hue rotation + brightness (opaque premultiplied-safe)
            wallpaper_sync::UnityColor target{st.r, st.g, st.b, 1.0f};
            wallpaper_sync::UnityColor base{st.baseR, st.baseG, st.baseB, 1.0f};
            wallpaper_sync::HsvColor tHsv = wallpaper_sync::RgbToHsv(target);
            wallpaper_sync::HsvColor bHsv = wallpaper_sync::RgbToHsv(base);

            float deltaH = tHsv.h - bHsv.h;
            while (deltaH > 180.0f) deltaH -= 360.0f;
            while (deltaH < -180.0f) deltaH += 360.0f;
            float satWeight = std::min(1.0f, tHsv.s * 2.5f);
            hueDeg = deltaH * satWeight * intensity;
            while (hueDeg < 0.0f) hueDeg += 360.0f;
            while (hueDeg >= 360.0f) hueDeg -= 360.0f;

            auto lum = [](const wallpaper_sync::UnityColor& c) {
                return 0.2126f * c.r + 0.7152f * c.g + 0.0722f * c.b;
            };
            float baseLum = std::max(0.08f, lum(base));
            float targetLum = lum(target);
            float lumRatio = std::max(0.15f, std::min(2.0f, targetLum / baseLum));
            float brightness = 1.0f + (lumRatio - 1.0f) * intensity;

            if (brightness <= 1.0f) {
                uint8_t br = FloatToByte(brightness);
                tintCol = WrtColor{255, br, br, br};
                k1 = 1.0f;
                k2 = 0.0f;
            } else {
                float lift = std::max(0.0f, std::min(1.0f, brightness - 1.0f));
                tintCol = WrtColor{255, 255, 255, 255};
                k2 = 1.0f - lift;
                k3 = lift;
            }
        }

        m_tintBrush->put_Color(tintCol);
        m_effectProps->InsertScalar(m_propHueAngle.Get(), hueDeg);
        m_effectProps->InsertScalar(m_propMul.Get(), k1);
        m_effectProps->InsertScalar(m_propSrc1.Get(), k2);
        m_effectProps->InsertScalar(m_propSrc2.Get(), k3);
        m_effectProps->InsertScalar(m_propOffset.Get(), k4);

        m_lastOwnerPid = st.ownerPid;
        m_lastUpdateTickMs = GetTickCount64();
        SetEffectVisible(true);
    }

    void SetEffectVisible(bool visible) {
        if (!m_effectVisual) return;
        if (m_visible == visible) return;
        m_visible = visible;
        m_effectVisual->put_IsVisible(visible ? 1 : 0);
        HWND hwnd = m_workerHwnd.load(std::memory_order_acquire);
        if (hwnd) {
            if (visible) {
                SetTimer(hwnd, kWatchdogTimerId, 500, nullptr);
            } else {
                KillTimer(hwnd, kWatchdogTimerId);
            }
        }
        if (g_logWallpaperSync) {
            ModLog(L"EXPLORER-WP: Effect visual %ls",
                   visible ? L"SHOWN" : L"HIDDEN");
        }
    }

    void OnUiThreadWatchdog(HWND hwnd) {
        if (!m_visible) {
            KillTimer(hwnd, kWatchdogTimerId);
            return;
        }
        ULONGLONG now = GetTickCount64();
        bool stale = (now - m_lastUpdateTickMs) > 4000;
        bool dead = !IsProcessAlive(m_lastOwnerPid);
        if (stale || dead) {
            if (g_logWallpaperSync) {
                ModLog(L"EXPLORER-WP: Auto-hiding effect (stale=%d dead=%d pid=%lu)",
                       int(stale), int(dead), m_lastOwnerPid);
            }
            SetEffectVisible(false);
        }
    }

    void OnUiThreadDetach(HWND hwnd) {
        if (m_visible && hwnd) {
            KillTimer(hwnd, kWatchdogTimerId);
        }
        m_visible = false;
        if (m_rootContainer && m_effectVisual) {
            IWrtVisualCollection* children = nullptr;
            if (SUCCEEDED(m_rootContainer->get_Children(&children)) &&
                children) {
                children->Remove(m_effectVisual);
                children->Release();
            }
        }
        ReleaseComObjects();
        m_attached = false;
        m_workerHwnd.store(nullptr, std::memory_order_release);
        if (m_ipc.View()) {
            InterlockedExchange(&m_ipc.View()->explorerReady, 0);
            m_ipc.View()->explorerWorkerHwnd = 0;
        }
    }

    void ReleaseComObjects() {
        auto rel = [](auto*& p) {
            if (p) {
                p->Release();
                p = nullptr;
            }
        };
        rel(m_effectVisual);
        rel(m_effectSprite);
        rel(m_effectProps);
        rel(m_effectBrush);
        rel(m_backdropBrush);
        rel(m_tintBrush);
        rel(m_srcParamFactory);
        rel(m_propStatics);
        rel(m_rootContainer);
        rel(m_compositor2);
        rel(m_compositor);
    }

    UINT m_wmSync = 0;
    UINT m_wmAttach = 0;
    UINT m_wmDetach = 0;
    HANDLE m_stopEvent = nullptr;
    HANDLE m_attachThread = nullptr;
    HWND m_pendingAttachHwnd = nullptr;
    std::atomic<HWND> m_workerHwnd{nullptr};
    bool m_attached = false;
    std::atomic<bool> m_attachSucceeded{false};
    std::atomic<bool> m_detached{false};
    std::atomic<bool> m_pinned{false};
    bool m_visible = false;
    DWORD m_lastOwnerPid = 0;
    ULONGLONG m_lastUpdateTickMs = 0;
    WallpaperIpcChannel m_ipc;

    IWrtCompositor* m_compositor = nullptr;
    IWrtCompositor2* m_compositor2 = nullptr;
    IWrtContainerVisual* m_rootContainer = nullptr;
    IWrtPropertyValueStatics* m_propStatics = nullptr;
    IWrtCompositionEffectSourceParameterFactory* m_srcParamFactory = nullptr;
    IWrtCompositionColorBrush* m_tintBrush = nullptr;
    IInspectable* m_backdropBrush = nullptr;
    IWrtCompositionEffectBrush* m_effectBrush = nullptr;
    IWrtCompositionPropertySet* m_effectProps = nullptr;
    IWrtSpriteVisual* m_effectSprite = nullptr;
    IWrtVisual* m_effectVisual = nullptr;

    ScopedHString m_propHueAngle;
    ScopedHString m_propMul;
    ScopedHString m_propSrc1;
    ScopedHString m_propSrc2;
    ScopedHString m_propOffset;
};

ExplorerCompositionHost* ExplorerCompositionHost::s_instance = nullptr;
ExplorerCompositionHost g_explorerHost;

}  // namespace explorer_wallpaper

namespace wallpaper_sync {

SRWLOCK g_wpStateLock = SRWLOCK_INIT;
GameDesktopState g_latestState{};
bool g_latestStateValid = false;

// Dedicated Mono polling thread: owns NO HWNDs and makes NO COM/SendMessage
// calls, so Mono Stop-The-World GC can safely suspend it without ever
// deadlocking Explorer's Progman or the game's main UI thread.
DWORD WINAPI MonoPollWorkerThread(LPVOID) {
    g_monoPollThreadId.store(GetCurrentThreadId(), std::memory_order_release);
    MonoDesktopReader reader;
    const DWORD activeFrameMs = static_cast<DWORD>(
        std::max(8, 1000 / std::max(15, std::min(120, g_wallpaperFps))));

    while (InterlockedCompareExchange(&g_shuttingDown, 0, 0) == 0 &&
           !g_monoShuttingDown.load(std::memory_order_acquire)) {
        GameDesktopState state{};
        bool ok = reader.Poll(state);

        bool pausedNow = ok && state.paused;
        bool prevPaused = g_gamePaused.exchange(pausedNow, std::memory_order_acq_rel);
        if (pausedNow != prevPaused) {
            SignalWakeEvent();
        }

        AcquireSRWLockExclusive(&g_wpStateLock);
        g_latestState = state;
        g_latestStateValid = ok;
        ReleaseSRWLockExclusive(&g_wpStateLock);

        DWORD waitMs = (ok && state.inRealDesktopLevel) ? activeFrameMs : 250;
        HANDLE waitHandles[2] = {g_stopEvent, g_monoStopEvent};
        DWORD handleCount = g_monoStopEvent ? 2u : 1u;
        DWORD waitRes = WaitForMultipleObjects(handleCount, waitHandles, FALSE, waitMs);
        if (waitRes == WAIT_OBJECT_0 || waitRes == WAIT_OBJECT_0 + 1) {
            break;
        }
    }

    g_gamePaused.store(false, std::memory_order_release);
    AcquireSRWLockExclusive(&g_wpStateLock);
    g_latestState = GameDesktopState{};
    g_latestStateValid = false;
    ReleaseSRWLockExclusive(&g_wpStateLock);

    reader.Detach();
    g_monoPollThreadId.store(0, std::memory_order_release);
    return 0;
}

// Dedicated UI/GPU wallpaper thread: never attaches to Mono, and ALWAYS pumps
// its HWND message queue via MsgWaitForMultipleObjects(QS_ALLINPUT) so
// Progman/Explorer and Rhythm Doctor never block waiting on m_hwnd.
DWORD WINAPI WallpaperWorkerThread(LPVOID) {
    HRESULT coHr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(coHr)) {
        ModLog(L"WALLPAPER: CoInitializeEx failed hr=0x%08X",
               static_cast<unsigned>(coHr));
        return 0;
    }

    DesktopWallpaperRenderer renderer;
    explorer_wallpaper::WallpaperIpcChannel ipc;
    const UINT wmSync = RegisterWindowMessageW(explorer_wallpaper::kMsgSyncName);
    const int modeInt = explorer_wallpaper::ModeStringToInt(g_wallpaperColorMode);

    auto probeExplorer = [&](HWND& outWorker) -> bool {
        if (!g_useExplorerComposition || !wmSync) return false;
        return ipc.GetReadyExplorerWorker(outWorker);
    };

    bool localPrewarmed = false;
    bool ipcWasActive = false;
    bool ipcHasLast = false;
    UnityColor ipcLastColor{};
    ULONGLONG ipcLastHeartbeatMs = 0;

    HWND initialWorker = nullptr;
    if (probeExplorer(initialWorker)) {
        if (g_logWallpaperSync) {
            ModLog(L"WALLPAPER: Using Explorer zero-copy Composition hook (hwnd=%p); skipping local prewarm",
                   initialWorker);
        }
    } else if (InterlockedCompareExchange(&g_shuttingDown, 0, 0) == 0) {
        renderer.Prewarm(g_wallpaperColorMode);
        localPrewarmed = true;
    }

    ULONGLONG lastTaskbarEventMissMs = 0;
    auto notifyTaskbarSync = [&](bool forceProbe) {
        ULONGLONG nowMs = GetTickCount64();
        if (!forceProbe && lastTaskbarEventMissMs != 0 &&
            (nowMs - lastTaskbarEventMissMs) < 500) {
            return;
        }
        HANDLE hEvt = OpenEventW(
            EVENT_MODIFY_STATE, FALSE,
            explorer_wallpaper::kTaskbarSyncEventName);
        if (hEvt) {
            SetEvent(hEvt);
            CloseHandle(hEvt);
            lastTaskbarEventMissMs = 0;
        } else {
            lastTaskbarEventMissMs = nowMs;
        }
    };

    auto clearExplorerEffect = [&]() {
        if (!ipcWasActive) return;
        ipcWasActive = false;
        ipcHasLast = false;
        ipc.PublishGameState(false, modeInt, g_wallpaperEffectIntensity,
                             0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
        HWND worker = nullptr;
        if (probeExplorer(worker)) {
            PostMessageW(worker, wmSync, 0, 0);
        }
        notifyTaskbarSync(true);
    };

    void* activeGameInstance = nullptr;
    UnityColor initialBgColor{};
    UnityColor defaultDesktopColor{0.18f, 0.25f, 0.34f, 1.0f};
    bool eventTriggered = false;

    const DWORD activeFrameMs = static_cast<DWORD>(
        std::max(8, 1000 / std::max(15, std::min(120, g_wallpaperFps))));

    while (InterlockedCompareExchange(&g_shuttingDown, 0, 0) == 0) {
        GameDesktopState state{};
        bool ok = false;
        AcquireSRWLockShared(&g_wpStateLock);
        state = g_latestState;
        ok = g_latestStateValid;
        ReleaseSRWLockShared(&g_wpStateLock);

        DWORD waitMs = 100;
        HWND explorerWorker = nullptr;
        bool useExplorer = probeExplorer(explorerWorker);

        if (ok && state.inRealDesktopLevel) {
            waitMs = activeFrameMs;
            if (state.hasDefaultColor) {
                defaultDesktopColor = state.defaultColor;
            }
            if (state.gameInstance != activeGameInstance) {
                activeGameInstance = state.gameInstance;
                initialBgColor = state.bgColor;
                eventTriggered = false;
                renderer.Hide();
                clearExplorerEffect();
                if (!useExplorer) {
                    renderer.Prewarm(g_wallpaperColorMode);
                    localPrewarmed = true;
                }
                if (g_logWallpaperSync) {
                    ModLog(L"WALLPAPER: Entered real desktop level inst=%p backend=%ls initRGB=(%.3f,%.3f,%.3f) defaultRGB=(%.3f,%.3f,%.3f)",
                           activeGameInstance,
                           useExplorer ? L"explorer-dcomp" : L"local-d2d",
                           initialBgColor.r, initialBgColor.g, initialBgColor.b,
                           defaultDesktopColor.r, defaultDesktopColor.g, defaultDesktopColor.b);
                }
            }

            if (!eventTriggered &&
                ColorDistanceRgb(state.bgColor, initialBgColor) > 0.004f) {
                eventTriggered = true;
                if (g_logWallpaperSync) {
                    ModLog(L"WALLPAPER: DesktopColor event active RGB=(%.3f,%.3f,%.3f)",
                           state.bgColor.r, state.bgColor.g, state.bgColor.b);
                }
            }

            bool isNeutral =
                ColorDistanceRgb(state.bgColor, defaultDesktopColor) <= 0.004f;
            if (!eventTriggered || isNeutral ||
                (state.paused && g_wallpaperClearOnPause)) {
                renderer.Hide();
                clearExplorerEffect();
            } else {
                ULONGLONG nowMs = GetTickCount64();
                bool changed =
                    !ipcWasActive || !ipcHasLast ||
                    ColorDistanceRgb(state.bgColor, ipcLastColor) > 0.0015f ||
                    (nowMs - ipcLastHeartbeatMs) >= 1000;
                if (changed) {
                    const bool risingEdge = !ipcWasActive;
                    ipc.PublishGameState(
                        true, modeInt, g_wallpaperEffectIntensity,
                        state.bgColor.r, state.bgColor.g, state.bgColor.b,
                        defaultDesktopColor.r, defaultDesktopColor.g,
                        defaultDesktopColor.b);
                    if (useExplorer) {
                        PostMessageW(explorerWorker, wmSync, 0, 0);
                    }
                    notifyTaskbarSync(risingEdge);
                    ipcWasActive = true;
                    ipcHasLast = true;
                    ipcLastColor = state.bgColor;
                    ipcLastHeartbeatMs = nowMs;
                }
                if (useExplorer) {
                    renderer.Hide();
                } else {
                    if (!localPrewarmed) {
                        renderer.Prewarm(g_wallpaperColorMode);
                        localPrewarmed = true;
                    }
                    renderer.RenderColor(state.bgColor, defaultDesktopColor,
                                         g_wallpaperColorMode,
                                         g_wallpaperEffectIntensity);
                }
            }
        } else {
            if (activeGameInstance != nullptr) {
                activeGameInstance = nullptr;
                eventTriggered = false;
                renderer.Hide();
                clearExplorerEffect();
                if (g_logWallpaperSync) {
                    ModLog(L"WALLPAPER: Left real desktop level; restored wallpaper");
                }
            }
        }

        // Always pump messages on this thread (even in menus / idle!) so any
        // synchronous broadcast or Progman/Explorer message is serviced at once.
        ULONGLONG deadline = GetTickCount64() + waitMs;
        bool stopNow = false;
        for (;;) {
            renderer.PumpMessages();
            ULONGLONG nowTick = GetTickCount64();
            if (nowTick >= deadline) break;
            DWORD remaining = static_cast<DWORD>(deadline - nowTick);
            DWORD w = MsgWaitForMultipleObjects(
                1, &g_stopEvent, FALSE, remaining, QS_ALLINPUT);
            if (w == WAIT_OBJECT_0) {
                stopNow = true;
                break;
            }
            if (w == WAIT_OBJECT_0 + 1) {
                continue;  // pump queued messages immediately
            }
            break;  // timeout
        }
        if (stopNow) break;
    }

    clearExplorerEffect();
    ipc.Close();
    renderer.Shutdown();
    CoUninitialize();
    return 0;
}

}  // namespace wallpaper_sync

std::atomic<bool> g_workerTimedOut{false};

}  // namespace

static bool IsCurrentProcessNamed(const wchar_t* targetName) {
    wchar_t path[MAX_PATH]{};
    DWORD len = GetModuleFileNameW(nullptr, path, MAX_PATH);
    if (len == 0 || len >= MAX_PATH) return false;
    const wchar_t* base = wcsrchr(path, L'\\');
    base = base ? (base + 1) : path;
    return _wcsicmp(base, targetName) == 0;
}

// ---------------------------------------------------------------------------
// Windhawk Lifecycle
// ---------------------------------------------------------------------------

BOOL Wh_ModInit() {
    LoadFileLoggerSettings();
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModInit: file logging active");
    g_hookDrain.Reset();
    g_isExplorerProcess = IsCurrentProcessNamed(L"explorer.exe");
    g_enableWallpaperSync = Wh_GetIntSetting(L"enableWallpaperSync") != 0;
    g_useExplorerComposition = Wh_GetIntSetting(L"useExplorerComposition") != 0;
    g_logWallpaperSync = Wh_GetIntSetting(L"diagnostics.logWallpaperSync") != 0;

    if (g_isExplorerProcess) {
        if (!g_enableWallpaperSync || !g_useExplorerComposition) {
            ModLog(L"EXPLORER-WP: Disabled by settings (wallpaperSync=%d useExplorerComposition=%d)",
                   int(g_enableWallpaperSync), int(g_useExplorerComposition));
            return TRUE;
        }
        ModLog(L"EXPLORER-WP: Starting v0.9.4 zero-copy Composition host in explorer.exe");
        if (!explorer_wallpaper::g_explorerHost.Init()) {
            ModLog(L"EXPLORER-WP: Failed to initialize Composition host in explorer.exe");
            return FALSE;
        }
        return TRUE;
    }

    PCWSTR setting = Wh_GetStringSetting(L"windowClass");
    g_windowClass.assign(setting ? setting : L"multiwindow");
    if (setting) Wh_FreeStringSetting(setting);
    if (g_windowClass.empty()) g_windowClass = L"multiwindow";

    g_forceUniqueAppIds = Wh_GetIntSetting(L"forceUniqueAppIds") != 0;
    g_promoteStyle = Wh_GetIntSetting(L"promoteStyle") != 0;
    g_promoteAtCreation = Wh_GetIntSetting(L"promoteAtCreation") != 0;
    g_refreshVisibility = Wh_GetIntSetting(L"refreshVisibility") != 0;
    g_useAddTab = Wh_GetIntSetting(L"useAddTab") != 0;
    g_suppressHostEntry = Wh_GetIntSetting(L"suppressHostEntry") != 0;
    g_experimentalNoOwnerAtCreation =
        Wh_GetIntSetting(L"experimentalNoOwnerAtCreation") != 0;
    g_logMonitorChanges = Wh_GetIntSetting(L"diagnostics.logMonitorChanges") != 0;
    g_logWindowActivity = Wh_GetIntSetting(L"diagnostics.logWindowActivity") != 0;
    g_deferOffscreenShow = Wh_GetIntSetting(L"deferOffscreenShow") != 0;
    g_hideOffscreenWindows = Wh_GetIntSetting(L"hideOffscreenWindows") != 0;
    InterlockedExchange(&g_shuttingDown, 0);
    g_workerTimedOut.store(false, std::memory_order_release);
    g_monoPollThreadId.store(0, std::memory_order_release);
    g_monoShuttingDown.store(false, std::memory_order_release);
    g_monoUnloaded.store(false, std::memory_order_release);
    g_monoModule.store(nullptr, std::memory_order_release);
    g_monoCleanupHooked.store(false, std::memory_order_release);
    g_gamePaused.store(false, std::memory_order_release);
    AcquireSRWLockExclusive(&wallpaper_sync::g_wpStateLock);
    wallpaper_sync::g_latestState = wallpaper_sync::GameDesktopState{};
    wallpaper_sync::g_latestStateValid = false;
    ReleaseSRWLockExclusive(&wallpaper_sync::g_wpStateLock);
    g_hostRestoreGraceMs = static_cast<DWORD>(std::max(
        0, std::min(5000, Wh_GetIntSetting(L"hostRestoreGraceMs"))));
    PCWSTR hostClass = Wh_GetStringSetting(L"hostWindowClass");
    g_hostWindowClass.assign(hostClass ? hostClass : L"UnityWndClass");
    if (hostClass) Wh_FreeStringSetting(hostClass);
    if (g_hostWindowClass.empty()) g_hostWindowClass = L"UnityWndClass";
    if (g_windowClass == L"*" ||
        _wcsicmp(g_hostWindowClass.c_str(), g_windowClass.c_str()) == 0) {
        ModLog(L"Host suppression disabled: window classes overlap");
        g_suppressHostEntry = false;
    }
    if (!g_promoteStyle && g_suppressHostEntry) {
        ModLog(L"Host suppression disabled: auxiliary style promotion is off");
        g_suppressHostEntry = false;
    }
    int pollMs = Wh_GetIntSetting(L"pollMs");
    g_pollMs = static_cast<DWORD>(std::max(100, std::min(2000, pollMs)));

    g_enableWallpaperSync = Wh_GetIntSetting(L"enableWallpaperSync") != 0;
    PCWSTR wpMode = Wh_GetStringSetting(L"wallpaperColorMode");
    g_wallpaperColorMode.assign(wpMode ? wpMode : L"hue");
    if (wpMode) Wh_FreeStringSetting(wpMode);
    if (g_wallpaperColorMode.empty()) g_wallpaperColorMode = L"hue";
    g_wallpaperEffectIntensity =
        std::max(0, std::min(100, Wh_GetIntSetting(L"wallpaperEffectIntensity")));
    g_wallpaperFps =
        std::max(15, std::min(120, Wh_GetIntSetting(L"wallpaperFps")));
    g_wallpaperClearOnPause = Wh_GetIntSetting(L"wallpaperClearOnPause") != 0;
    g_logWallpaperSync = Wh_GetIntSetting(L"diagnostics.logWallpaperSync") != 0;

    bool specificClass = g_windowClass != L"*";
    if (!specificClass) {
        // The "*" diagnostic class is scan-only.
        g_deferOffscreenShow = false;
        g_hideOffscreenWindows = false;
    }
    bool wantVisibilityHooks = g_deferOffscreenShow || g_hideOffscreenWindows;
    bool wantCreationHooks =
        specificClass && ((g_promoteStyle && g_promoteAtCreation) ||
                          g_experimentalNoOwnerAtCreation);
    bool wantStyleHook =
        specificClass && (g_logWindowActivity ||
                          (g_promoteStyle && g_promoteAtCreation));
    bool wantShowHook =
        specificClass && (g_logWindowActivity || wantVisibilityHooks);
    bool wantPosHook = wantVisibilityHooks;

    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    bool hookedA = false;
    bool hookedW = false;
    bool hookedShow = false;
    bool hookedStyle = false;
    bool hookedPos = false;
    if (user32) {
        if (wantCreationHooks) {
            FARPROC functionW = GetProcAddress(user32, "CreateWindowExW");
            FARPROC functionA = GetProcAddress(user32, "CreateWindowExA");
            if (functionW) hookedW = Wh_SetFunctionHook(
                reinterpret_cast<void*>(functionW),
                reinterpret_cast<void*>(CreateWindowExW_Hook),
                reinterpret_cast<void**>(&g_CreateWindowExW_Original)) != FALSE;
            if (functionA) hookedA = Wh_SetFunctionHook(
                reinterpret_cast<void*>(functionA),
                reinterpret_cast<void*>(CreateWindowExA_Hook),
                reinterpret_cast<void**>(&g_CreateWindowExA_Original)) != FALSE;
        }
        if (wantShowHook) {
            FARPROC function = GetProcAddress(user32, "ShowWindow");
            if (function) hookedShow = Wh_SetFunctionHook(
                reinterpret_cast<void*>(function),
                reinterpret_cast<void*>(ShowWindow_Hook),
                reinterpret_cast<void**>(&g_ShowWindow_Original)) != FALSE;
        }
        if (wantStyleHook) {
#ifdef _WIN64
            FARPROC function = GetProcAddress(user32, "SetWindowLongPtrW");
#else
            FARPROC function = GetProcAddress(user32, "SetWindowLongW");
#endif
            if (function) hookedStyle = Wh_SetFunctionHook(
                reinterpret_cast<void*>(function),
                reinterpret_cast<void*>(SetWindowLongPtrW_Hook),
                reinterpret_cast<void**>(&g_SetWindowLongPtrW_Original)) !=
                FALSE;
        }
        if (wantPosHook) {
            FARPROC function = GetProcAddress(user32, "SetWindowPos");
            if (function) hookedPos = Wh_SetFunctionHook(
                reinterpret_cast<void*>(function),
                reinterpret_cast<void*>(SetWindowPos_Hook),
                reinterpret_cast<void**>(&g_SetWindowPos_Original)) != FALSE;
        }
    }
    if (wantVisibilityHooks && (!hookedShow || !hookedPos)) {
        ModLog(L"OFFSCREEN HANDLING PARTLY UNAVAILABLE: show hook=%d "
               L"move hook=%d", int(hookedShow), int(hookedPos));
    }
    ModLog(L"HOOKS createA=%d createW=%d show=%d style=%d move=%d "
           L"experimentalNoOwner=%d",
           int(hookedA), int(hookedW), int(hookedShow), int(hookedStyle),
           int(hookedPos), int(g_experimentalNoOwnerAtCreation));
    if (wantCreationHooks && !hookedA && !hookedW) {
        ModLog(L"CREATION HOOKS UNAVAILABLE: relying on the periodic scan");
    }
    if (g_experimentalNoOwnerAtCreation && !hookedA && !hookedW) {
        ModLog(L"EXPERIMENT UNAVAILABLE: CreateWindowEx hooks not installed");
    }

    g_stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!g_stopEvent) return FALSE;
    g_wakeEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!g_wakeEvent) {
        CloseHandle(g_stopEvent);
        g_stopEvent = nullptr;
        return FALSE;
    }
    if (g_enableWallpaperSync || g_suppressHostEntry) {
        HMODULE hKernel = GetModuleHandleW(L"kernelbase.dll");
        if (!hKernel) hKernel = GetModuleHandleW(L"kernel32.dll");
        if (hKernel) {
            FARPROC freeLibFn = GetProcAddress(hKernel, "FreeLibrary");
            if (freeLibFn) {
                if (!Wh_SetFunctionHook(
                        reinterpret_cast<void*>(freeLibFn),
                        reinterpret_cast<void*>(wallpaper_sync::FreeLibrary_Hook),
                        reinterpret_cast<void**>(&wallpaper_sync::g_FreeLibrary_Original))) {
                    ModLog(L"WALLPAPER: Failed to hook FreeLibrary");
                }
            }
        }
        if (HMODULE existingMono = GetModuleHandleW(L"mono-2.0-bdwgc.dll")) {
            g_monoModule.store(existingMono, std::memory_order_release);
            wallpaper_sync::TryHookMonoJitCleanup(existingMono, /*applyNow=*/false);
        }
        HANDLE monoStop = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        AcquireSRWLockExclusive(&g_monoLifecycleLock);
        g_monoStopEvent = monoStop;
        ReleaseSRWLockExclusive(&g_monoLifecycleLock);
    }
    ModLog(L"Started v0.9.4: class=%s uniqueIDs=%d style=%d atCreation=%d "
           L"refresh=%d addTab=%d hostSuppress=%d hostClass=%s grace=%lu "
           L"interval=%lu activityLog=%d monitorLog=%d deferOffscreen=%d "
           L"hideOffscreen=%d wallpaperSync=%d wpMode=%s wpIntensity=%d wpFps=%d",
           g_windowClass.c_str(), int(g_forceUniqueAppIds),
           int(g_promoteStyle), int(g_promoteAtCreation),
           int(g_refreshVisibility), int(g_useAddTab),
           int(g_suppressHostEntry), g_hostWindowClass.c_str(),
           g_hostRestoreGraceMs, g_pollMs, int(g_logWindowActivity),
           int(g_logMonitorChanges), int(g_deferOffscreenShow),
           int(g_hideOffscreenWindows), int(g_enableWallpaperSync),
           g_wallpaperColorMode.c_str(), g_wallpaperEffectIntensity,
           g_wallpaperFps);
    return TRUE;
}

void Wh_ModAfterInit() {
    if (g_isExplorerProcess || InterlockedCompareExchange(&g_shuttingDown, 0, 0) != 0) {
        return;
    }

    // Start worker threads after Windhawk has applied all initial hooks so
    // they never race hook installation or call Wh_ApplyHookOperations() early.
    DWORD workerTid = 0;
    g_worker = CreateThread(nullptr, 0, WorkerThread, nullptr, 0, &workerTid);
    if (g_worker) {
        g_workerThreadId.store(workerTid, std::memory_order_release);
    } else {
        ModLog(L"Failed to start worker thread error=%lu", GetLastError());
    }

    if (g_enableWallpaperSync || g_suppressHostEntry) {
        DWORD monoTid = 0;
        HANDLE monoThread = CreateThread(
            nullptr, 0, wallpaper_sync::MonoPollWorkerThread,
            nullptr, 0, &monoTid);
        if (monoThread) {
            g_monoPollThreadId.store(monoTid, std::memory_order_release);
            AcquireSRWLockExclusive(&g_monoLifecycleLock);
            g_monoPollWorker = monoThread;
            ReleaseSRWLockExclusive(&g_monoLifecycleLock);
        } else {
            ModLog(L"WALLPAPER: Failed to start Mono poll thread error=%lu",
                   GetLastError());
        }
    }

    if (g_enableWallpaperSync) {
        g_wallpaperWorker = CreateThread(
            nullptr, 0, wallpaper_sync::WallpaperWorkerThread,
            nullptr, 0, nullptr);
        if (!g_wallpaperWorker) {
            ModLog(L"WALLPAPER: Failed to start render thread error=%lu",
                   GetLastError());
        }
    }
}

static void JoinWorkerThread() {
    if (!g_worker) {
        return;
    }
    // Join the worker while hooks/trampolines are still valid (so
    // RestoreHeldBackWindows() -> RealShowWindow() -> g_ShowWindow_Original
    // never runs against a torn-down trampoline), servicing sent messages to
    // avoid cross-thread SendMessage deadlocks.
    const ULONGLONG deadline = GetTickCount64() + 5000;
    bool exited = false;
    for (;;) {
        const ULONGLONG now = GetTickCount64();
        if (now >= deadline) {
            if (WaitForSingleObject(g_worker, 0) == WAIT_OBJECT_0) {
                exited = true;
            }
            break;
        }
        const DWORD remainingMs = static_cast<DWORD>(deadline - now);
        const DWORD wait = MsgWaitForMultipleObjects(
            1, &g_worker, FALSE, remainingMs, QS_SENDMESSAGE);
        if (wait == WAIT_OBJECT_0) {
            exited = true;
            break;
        }
        if (wait == WAIT_OBJECT_0 + 1) {
            MSG msg;
            PeekMessageW(&msg, nullptr, 0, 0,
                         PM_NOREMOVE | PM_QS_SENDMESSAGE);
            continue;
        }
        if (wait == WAIT_TIMEOUT) {
            if (WaitForSingleObject(g_worker, 0) == WAIT_OBJECT_0) {
                exited = true;
            }
            break;
        }
        break;
    }
    if (!exited) {
        g_workerTimedOut.store(true, std::memory_order_release);
        g_hookDrain.PinCurrentModule(
            reinterpret_cast<const void*>(&JoinWorkerThread));
        ModLog(L"JoinWorkerThread: timed out waiting for worker thread; pinning module");
    }
    CloseHandle(g_worker);
    g_worker = nullptr;
    g_workerThreadId.store(0, std::memory_order_release);
}

static void JoinBoundedHelperThread(HANDLE& h, const wchar_t* label) {
    if (!h) return;
    const ULONGLONG deadline = GetTickCount64() + 3000;
    bool exited = false;
    for (;;) {
        const ULONGLONG now = GetTickCount64();
        if (now >= deadline) {
            exited = (WaitForSingleObject(h, 0) == WAIT_OBJECT_0);
            break;
        }
        const DWORD remainingMs = static_cast<DWORD>(deadline - now);
        const DWORD wait = MsgWaitForMultipleObjects(
            1, &h, FALSE, remainingMs, QS_SENDMESSAGE);
        if (wait == WAIT_OBJECT_0) {
            exited = true;
            break;
        }
        if (wait == WAIT_OBJECT_0 + 1) {
            MSG msg;
            PeekMessageW(&msg, nullptr, 0, 0,
                         PM_NOREMOVE | PM_QS_SENDMESSAGE);
            continue;
        }
        if (wait == WAIT_TIMEOUT) {
            exited = (WaitForSingleObject(h, 0) == WAIT_OBJECT_0);
        }
        break;
    }
    if (!exited) {
        g_workerTimedOut.store(true, std::memory_order_release);
        g_hookDrain.PinCurrentModule(
            reinterpret_cast<const void*>(&JoinBoundedHelperThread));
        ModLog(L"JoinWallpaperWorkerThread (%s): timed out; pinning module", label);
    }
    CloseHandle(h);
    h = nullptr;
}

static void JoinRenderWorkerThread() {
    JoinBoundedHelperThread(g_wallpaperWorker, L"render");
}

static void JoinMonoPollWorkerThread() {
    HANDLE monoToJoin = nullptr;
    AcquireSRWLockExclusive(&g_monoLifecycleLock);
    monoToJoin = g_monoPollWorker;
    g_monoPollWorker = nullptr;
    ReleaseSRWLockExclusive(&g_monoLifecycleLock);
    JoinBoundedHelperThread(monoToJoin, L"mono");
}

void Wh_ModBeforeUninit() {
    g_hookDrain.BeginUnloading();
    if (g_isExplorerProcess) {
        explorer_wallpaper::g_explorerHost.Shutdown();
        return;
    }
    // From now on the hooks only pass calls through.
    InterlockedExchange(&g_shuttingDown, 1);
    if (g_stopEvent) SetEvent(g_stopEvent);
    if (g_monoStopEvent) SetEvent(g_monoStopEvent);

    // Join g_worker BEFORE returning from Wh_ModBeforeUninit so its cleanup
    // calls to g_ShowWindow_Original complete while trampolines are still valid.
    // Defer joining g_monoPollWorker until Wh_ModUninit (after Windhawk releases
    // its internal hook lock) because it calls Wh_ApplyHookOperations().
    JoinWorkerThread();
    JoinRenderWorkerThread();
    g_hookDrain.DrainAndPin(L"Wh_ModBeforeUninit");
}

void Wh_ModUninit() {
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModUninit");
    g_hookDrain.BeginUnloading();
    if (g_isExplorerProcess) {
        explorer_wallpaper::g_explorerHost.Shutdown();
        return;
    }
    InterlockedExchange(&g_shuttingDown, 1);
    if (g_stopEvent) SetEvent(g_stopEvent);
    if (g_monoStopEvent) SetEvent(g_monoStopEvent);
    JoinWorkerThread();
    JoinRenderWorkerThread();
    JoinMonoPollWorkerThread();
    // Re-drain after Windhawk removes hooks so any call that entered between
    // Wh_ModBeforeUninit returning and unhooking completing drains safely.
    g_hookDrain.DrainAndPin(L"Wh_ModUninit");
    const bool anyTimedOut =
        g_workerTimedOut.load(std::memory_order_acquire) ||
        g_hookDrain.IsModulePinned();
    if (!anyTimedOut) {
        if (g_stopEvent) {
            CloseHandle(g_stopEvent);
            g_stopEvent = nullptr;
        }
        HANDLE monoStopToClose = nullptr;
        AcquireSRWLockExclusive(&g_monoLifecycleLock);
        monoStopToClose = g_monoStopEvent;
        g_monoStopEvent = nullptr;
        ReleaseSRWLockExclusive(&g_monoLifecycleLock);
        if (monoStopToClose) {
            CloseHandle(monoStopToClose);
        }
        HANDLE wakeToClose = nullptr;
        AcquireSRWLockExclusive(&g_wakeEventLock);
        wakeToClose = g_wakeEvent;
        g_wakeEvent = nullptr;
        ReleaseSRWLockExclusive(&g_wakeEventLock);
        if (wakeToClose) {
            CloseHandle(wakeToClose);
        }
        StateLock guard;
        g_created.clear();
        g_activity.clear();
        g_visibility.clear();
    }
}

BOOL Wh_ModSettingsChanged(BOOL* reload) {
    LoadFileLoggerSettings();
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModSettingsChanged: reloaded file logger settings");
    if (reload) *reload = TRUE;
    return TRUE;
}
