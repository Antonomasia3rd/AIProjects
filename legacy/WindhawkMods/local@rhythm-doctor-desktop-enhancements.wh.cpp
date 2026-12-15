// ==WindhawkMod==
// @id              rhythm-doctor-desktop-enhancements
// @name            Rhythm Doctor Desktop Enhancements
// @description     Enhances Rhythm Doctor's real desktop window-dance mode: gives every auxiliary window its own taskbar button and syncs the real Windows wallpaper with Desktop Color events
// @version         0.8.2
// @author          ChatGPT, Claude, Gemini
// @include         Rhythm Doctor.exe
// @compilerOptions -lole32 -lshell32 -luuid -lgdi32 -ld2d1 -ld3d11 -ldxgi -lwindowscodecs
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# Rhythm Doctor Desktop Enhancements

Enhances Rhythm Doctor's real desktop window-dance mode (`RealWindowChoreographer`)
with two features inside `Rhythm Doctor.exe` (no `explorer.exe` injection):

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
monitors. The mod only runs inside `Rhythm Doctor.exe`.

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
- promoteAtCreation: 1
  $name: Fix taskbar style when the window is created (recommended)
  $description: Hooks CreateWindowEx so every matching window is born taskbar-eligible. Needs no hide/show refresh and cannot miss short-lived windows.
- promoteStyle: 1
  $name: Force taskbar-eligible window styles
  $description: Add WS_EX_APPWINDOW and remove WS_EX_TOOLWINDOW on matching HWNDs (creation hook and scan).
- deferOffscreenShow: 1
  $name: Keep a window hidden until it is on a monitor
  $description: Levels show some windows while they are still parked offscreen and move them in a beat later. The mod holds that show back and applies it as soon as the window reaches a monitor, so the taskbar button is created for a window that is really on screen.
- hideOffscreenWindows: 1
  $name: Hide windows the game moves completely offscreen
  $description: Hides a visible window while the game keeps it off every monitor and shows it again when it returns. Turn it off if the taskbar buttons flicker too much.
- refreshVisibility: 1
  $name: Refresh already visible windows by briefly hiding and showing them
  $description: Only used by the scan, for windows that were already on screen when the mod loaded. May cause a one-time flicker.
- pollMs: 250
  $name: Safety-net scan interval (ms)
  $description: Between 100 and 2000 milliseconds. The creation hook does not depend on this.
- logWindowActivity: 0
  $name: Log show/hide and style activity per window
  $description: Hooks ShowWindow and SetWindowLongPtrW to print one ACTIVITY line per second for each touched window. Shows whether a level spams visibility or decoration.
- logMonitorChanges: 0
  $name: Log monitors for auxiliary windows and their owners
  $description: Read-only MONITOR log lines whenever a tracked HWND or its owner changes monitor. No files are written.
- suppressHostEntry: 1
  $name: Hide redundant main-window taskbar entry while auxiliary windows exist
  $description: Temporarily makes the Unity host a tool window. Restores its taskbar entry when the multiwindows close.
- hostRestoreGraceMs: 1000
  $name: Delay before restoring the host taskbar entry (ms)
  $description: From 0 to 5000. Avoids extra taskbar buttons briefly flashing when the game hides its auxiliary windows between scenes.
- hostWindowClass: UnityWndClass
  $name: Main-window class to suppress
  $description: Exact Win32 class name; UnityWndClass is expected for Rhythm Doctor. Never set this to multiwindow.
- forceUniqueAppIds: 0
  $name: Override natural grouping with unique AppUserModelIDs
  $description: Off by default. Enable only if your taskbar cannot expose the windows using the game's normal application identity.
- useAddTab: 0
  $name: Also use ITaskbarList::AddTab (diagnostic)
  $description: Experimental old API. v0.1 reported success without creating extra buttons.
- experimentalNoOwnerAtCreation: 0
  $name: "EXPERIMENT: Create multiwindow HWNDs without their hidden owner"
  $description: Dangerous diagnostic. Off by default. Requires starting a fresh level after enabling; disabling and restarting the game restores the stock creation path. May affect z-order, minimization and cleanup.
- enableWallpaperSync: 1
  $name: Sync real desktop wallpaper with Desktop Color events
  $description: Mirrors Rhythm Doctor's simulated DesktopColor level events onto your real Windows wallpaper when playing in real desktop window-dance mode. No explorer.exe injection or disk writes.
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
- wallpaperClearOnPause: 0
  $name: Restore original wallpaper while paused
  $description: Temporarily hides the wallpaper effect whenever the game is paused.
- logWallpaperSync: 0
  $name: Log wallpaper sync state and color transitions
  $description: Prints diagnostic WALLPAPER lines to the Windhawk log when attaching to Mono, the desktop layer, or applying DesktopColor updates.
*/
// ==/WindhawkModSettings==

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shobjidl.h>
#include <shellapi.h>
#include <propidl.h>
#include <d2d1.h>
#include <d2d1_1.h>
#include <d2d1effects.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <wincodec.h>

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
std::wstring g_wallpaperColorMode = L"hue";
int g_wallpaperEffectIntensity = 100;
int g_wallpaperFps = 60;
bool g_wallpaperClearOnPause = false;
bool g_logWallpaperSync = false;
HANDLE g_stopEvent = nullptr;
HANDLE g_worker = nullptr;
HANDLE g_wallpaperWorker = nullptr;
HANDLE g_monoPollWorker = nullptr;
// Auto-reset event the hooks signal when the worker has visibility work to do.
HANDLE g_wakeEvent = nullptr;
SRWLOCK g_wakeEventLock = SRWLOCK_INIT;
volatile LONG g_shuttingDown = 0;
volatile LONG g_activeHookCalls = 0;

struct ActiveHookGuard {
    ActiveHookGuard() { InterlockedIncrement(&g_activeHookCalls); }
    ~ActiveHookGuard() { InterlockedDecrement(&g_activeHookCalls); }
    ActiveHookGuard(const ActiveHookGuard&) = delete;
    ActiveHookGuard& operator=(const ActiveHookGuard&) = delete;
};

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
    swprintf(bounds, ARRAYSIZE(bounds), L" [%ld,%ld,%ld,%ld]",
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
    Wh_Log(L"%s HWND=%p rect=[%ld,%ld,%ld,%ld] onMonitor=%d visible=%d",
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
        Wh_Log(L"RESTORE-SHOW HWND=%p", item.first);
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
        Wh_Log(L"CREATE-%s FAILED requestedOwner=%p override=%d error=%lu",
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
    Wh_Log(L"CREATE-%s hwnd=%p originalOwner=%p actualOwner=%p override=%d "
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
    ActiveHookGuard activeGuard;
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
    ActiveHookGuard activeGuard;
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
    ActiveHookGuard activeGuard;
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
    ActiveHookGuard activeGuard;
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
    ActiveHookGuard activeGuard;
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
    Wh_Log(L"MONITOR hwnd=%p owner=%p rect=[%ld,%ld,%ld,%ld] "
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
        Wh_Log(L"ACTIVITY hwnd=%p over=%lums show=%u hide=%u otherShow=%u "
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
void SuppressHost(HWND hwnd, HostRecord& record) {
    record.originalExStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    record.suppressedExStyle =
        (record.originalExStyle & ~WS_EX_APPWINDOW) | WS_EX_TOOLWINDOW;

    bool shouldChange = record.originalExStyle != record.suppressedExStyle;
    bool refresh = shouldChange && g_refreshVisibility &&
                   IsWindowVisible(hwnd);
    bool wasMinimized = refresh && IsIconic(hwnd);
    if (refresh) ShowWindow(hwnd, SW_HIDE);

    if (shouldChange) {
        SetLastError(ERROR_SUCCESS);
        LONG_PTR previous = SetWindowLongPtrW(
            hwnd, GWL_EXSTYLE, record.suppressedExStyle);
        DWORD error = GetLastError();
        if (previous == 0 && error != ERROR_SUCCESS) {
            Wh_Log(L"HOST SUPPRESS FAILED HWND=%p error=%lu", hwnd, error);
        } else {
            record.changedStyle = true;
            SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                             SWP_NOACTIVATE | SWP_FRAMECHANGED);
        }
    }

    if (refresh) {
        ShowWindow(hwnd, wasMinimized ? SW_SHOWMINNOACTIVE : SW_SHOWNA);
    }
    Wh_Log(L"HOST SUPPRESS HWND=%p owner=%p ex=0x%08X -> 0x%08X "
           L"actual=0x%08X changed=%d refresh=%d",
           hwnd, GetWindow(hwnd, GW_OWNER),
           static_cast<unsigned>(record.originalExStyle),
           static_cast<unsigned>(record.suppressedExStyle),
           static_cast<unsigned>(GetWindowLongPtrW(hwnd, GWL_EXSTYLE)),
           int(record.changedStyle), int(refresh));
}

void RestoreHost(HWND hwnd, HostRecord& record) {
    bool sameHwnd = IsWindow(hwnd) &&
        GetPropW(hwnd, kHostMarker) == reinterpret_cast<HANDLE>(&record);
    if (!sameHwnd) return;

    LONG_PTR current = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    constexpr LONG_PTR mask = WS_EX_APPWINDOW | WS_EX_TOOLWINDOW;
    bool canRestore = record.changedStyle &&
                      (current & mask) == (record.suppressedExStyle & mask);
    bool refresh = canRestore && g_refreshVisibility &&
                   IsWindowVisible(hwnd);
    bool wasMinimized = refresh && IsIconic(hwnd);
    if (refresh) ShowWindow(hwnd, SW_HIDE);

    if (canRestore) {
        // Preserve all styles the game changed except the two we own.
        LONG_PTR restored = (current & ~mask) |
                            (record.originalExStyle & mask);
        SetLastError(ERROR_SUCCESS);
        LONG_PTR previous = SetWindowLongPtrW(hwnd, GWL_EXSTYLE, restored);
        DWORD error = GetLastError();
        if (previous == 0 && error != ERROR_SUCCESS) {
            Wh_Log(L"HOST RESTORE FAILED HWND=%p error=%lu", hwnd, error);
        } else {
            SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                             SWP_NOACTIVATE | SWP_FRAMECHANGED);
            Wh_Log(L"HOST RESTORE HWND=%p ex=0x%08X",
                   hwnd, static_cast<unsigned>(restored));
        }
    } else if (record.changedStyle) {
        Wh_Log(L"HOST RESTORE SKIPPED HWND=%p; game changed bits", hwnd);
    }

    if (refresh) {
        ShowWindow(hwnd, wasMinimized ? SW_SHOWMINNOACTIVE : SW_SHOWNA);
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
        Wh_Log(L"AppID property store failed HWND=%p hr=0x%08X",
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
                Wh_Log(L"AppID commit HWND=%p hr=0x%08X",
                       hwnd, static_cast<unsigned>(commit));
            } else {
                Wh_Log(L"AppID HWND=%p applied=%s",
                       hwnd, record.assignedAppId.c_str());
            }
        }
    }

    store->Release();
    if (FAILED(hr)) {
        Wh_Log(L"AppID set failed HWND=%p hr=0x%08X",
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
                Wh_Log(L"AppID restore failed HWND=%p hr=0x%08X",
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
            Wh_Log(L"STYLE FAILED HWND=%p error=%lu", hwnd, error);
        } else {
            record.changedStyle = true;
            if (!SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                              SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                                  SWP_NOACTIVATE | SWP_FRAMECHANGED)) {
                Wh_Log(L"FRAMECHANGED failed HWND=%p error=%lu",
                       hwnd, GetLastError());
            }
        }
    }

    if (refresh) {
        ShowWindow(hwnd, wasMinimized ? SW_SHOWMINNOACTIVE : SW_SHOWNA);
    }

    Wh_Log(L"STYLE HWND=%p owner=%p ex=0x%08X -> 0x%08X "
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
        Wh_Log(L"SetProp failed HWND=%p error=%lu", hwnd, GetLastError());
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
    Wh_Log(L"TRACK HWND=%p source=%s visible=%d normallyEligible=%d",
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
        Wh_Log(L"DeleteTab HWND=%p hr=0x%08X",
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
                Wh_Log(L"STYLE RESTORE FAILED HWND=%p error=%lu",
                       hwnd, error);
            } else {
                SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                             SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                                 SWP_NOACTIVATE | SWP_FRAMECHANGED);
                Wh_Log(L"STYLE RESTORE HWND=%p ex=0x%08X",
                       hwnd, static_cast<unsigned>(restored));
            }
        } else {
            Wh_Log(L"STYLE RESTORE SKIPPED HWND=%p; game changed bits",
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
        Wh_Log(L"CoInitializeEx failed: 0x%08X", static_cast<unsigned>(hr));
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
            Wh_Log(L"Taskbar changed: %p -> %p",
                   previousTaskbar, shellTaskbar);
            previousTaskbar = shellTaskbar;
            for (auto& item : tracked) item.second->registered = false;
            if (taskbar) {
                taskbar->Release();
                taskbar = nullptr;
            }
        }

        if (g_useAddTab && shellTaskbar && !taskbar) {
            hr = CoCreateInstance(CLSID_TaskbarList, nullptr,
                                  CLSCTX_INPROC_SERVER,
                                  IID_PPV_ARGS(&taskbar));
            if (SUCCEEDED(hr)) hr = taskbar->HrInit();
            if (FAILED(hr)) {
                Wh_Log(L"Taskbar COM init failed: 0x%08X",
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
                    Wh_Log(L"STYLE LOST HWND=%p ex=0x%08X; applying again",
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
                    Wh_Log(L"AddTab HWND=%p hr=0x%08X",
                           hwnd, static_cast<unsigned>(hr));
                }
            }
        }

        std::vector<HWND> visibleHosts;
        bool hostGracePeriod = visibleWindows.empty() &&
                               !hostWindows.empty() &&
                               lastAuxiliaryVisibleAt &&
                               scanTime - lastAuxiliaryVisibleAt <
                                   g_hostRestoreGraceMs;
        // Never suppress the only natural taskbar entry unless we are also
        // promoting the auxiliary HWNDs. Keep the host suppressed briefly
        // through a gap in visibility to avoid taskbar button flicker.
        if (g_suppressHostEntry && g_promoteStyle &&
            (!visibleWindows.empty() || hostGracePeriod)) {
            EnumWindows(CollectHostWindow,
                        reinterpret_cast<LPARAM>(&visibleHosts));
            if (visibleHosts.empty() && !missingHostLogged) {
                Wh_Log(L"HOST NOT FOUND class=%s (%Iu auxiliary windows visible)",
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
                RestoreHost(it->first, *it->second);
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
                Wh_Log(L"HOST SetProp failed HWND=%p error=%lu",
                       hwnd, GetLastError());
                continue;
            }
            SuppressHost(hwnd, *record);
            hostWindows.emplace(hwnd, std::move(record));
        }

        ReconcileAllVisibility();
        FlushActivityLog(lastActivityLogAt, GetTickCount64());

        // Sleep until the next scan, but wake up at once when a hook reports
        // that a window moved onto or off a monitor.
        ULONGLONG deadline = GetTickCount64() + g_pollMs;
        for (;;) {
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
                continue;
            }
            break;  // timeout: scan again
        }
    }

    for (auto& item : hostWindows) {
        RestoreHost(item.first, *item.second);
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

    void Detach() {
        if (m_attachedThread && m_mono_thread_detach) {
            m_mono_thread_detach(m_attachedThread);
            m_attachedThread = nullptr;
        }
    }

    bool Poll(GameDesktopState& out) {
        out = GameDesktopState{};
        if (!EnsureInitialized()) return false;

        MonoVTable* scnBaseVTable = m_mono_class_vtable(m_domain, m_scnBaseClass);
        if (!scnBaseVTable) return false;

        MonoObject* inst = nullptr;
        m_mono_field_static_get_value(scnBaseVTable, m_scnBaseInstanceField, &inst);
        if (!IsUnityObjectAlive(inst)) return true;
        if (m_mono_object_get_class(inst) != m_scnGameClass) return true;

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
                    Wh_Log(L"WALLPAPER: Graphic.m_Color field not found");
                    m_loggedMissingColorField = true;
                }
                return false;
            }
        }

        UnityColor currentColor{};
        m_mono_field_get_value(bg, m_graphicColorField, &currentColor);

        uint8_t pausedByte = 0;
        if (m_scnGamePausedField) {
            m_mono_field_get_value(inst, m_scnGamePausedField, &pausedByte);
        }

        if (m_rdConstantsClass && m_rdConstantsDataField &&
            m_rdConstantsDesktopColorField) {
            MonoVTable* constVTable =
                m_mono_class_vtable(m_domain, m_rdConstantsClass);
            if (constVTable) {
                MonoObject* constData = nullptr;
                m_mono_field_static_get_value(
                    constVTable, m_rdConstantsDataField, &constData);
                if (IsUnityObjectAlive(constData)) {
                    m_mono_field_get_value(
                        constData, m_rdConstantsDesktopColorField,
                        &out.defaultColor);
                    out.hasDefaultColor = true;
                }
            }
        }

        out.inRealDesktopLevel = true;
        out.paused = pausedByte != 0;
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

    bool EnsureInitialized() {
        if (m_ready) return true;

        HMODULE mono = GetModuleHandleW(L"mono-2.0-bdwgc.dll");
        if (!mono) return false;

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
                    Wh_Log(L"WALLPAPER: Required Mono exports missing in mono-2.0-bdwgc.dll");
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
            m_rdConstantsDesktopColorField = FindFieldInHierarchy(
                m_rdConstantsClass, "simulatedDesktopColor");
        }

        if (!m_scnBaseInstanceField || !m_windowChoreographerField ||
            !m_simulateWdField || !m_simWdBackgroundField) {
            return false;
        }

        m_ready = true;
        if (g_logWallpaperSync) {
            Wh_Log(L"WALLPAPER: Bound Mono Assembly-CSharp DesktopColor symbols");
        }
        return true;
    }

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
struct DesktopHostTarget {
    HWND parent = nullptr;
    HWND insertAfter = nullptr;  // SHELLDLL_DefView on Win11 24H2+ raised desktop
    HWND workerBelow = nullptr;  // WorkerW child on Win11 24H2+ raised desktop
    bool raisedDesktop = false;
};

BOOL CALLBACK FindClassicWorkerWProc(HWND hwnd, LPARAM lParam) {
    HWND defView = FindWindowExW(hwnd, nullptr, L"SHELLDLL_DefView", nullptr);
    if (defView) {
        auto* outWorker = reinterpret_cast<HWND*>(lParam);
        *outWorker = FindWindowExW(nullptr, hwnd, L"WorkerW", nullptr);
        return FALSE;
    }
    return TRUE;
}

DesktopHostTarget FindDesktopHostTarget() {
    DesktopHostTarget target;
    HWND progman = FindWindowW(L"Progman", nullptr);
    if (!progman) return target;

    DWORD_PTR result = 0;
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
        return target;
    }

    // Classic Windows 10 / Windows 11 <=23H2 WorkerW hierarchy
    HWND classicWorker = nullptr;
    EnumWindows(FindClassicWorkerWProc,
                reinterpret_cast<LPARAM>(&classicWorker));
    if (classicWorker) {
        target.parent = classicWorker;
        return target;
    }

    if (workerChild) {
        target.parent = workerChild;
        return target;
    }

    target.parent = progman;
    target.insertAfter = defViewChild;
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
            UnregisterClassW(kWallpaperHostClass, GetModuleHandleW(nullptr));
            m_classAtom = 0;
        }
        SafeRelease(m_wicFactory);
    }

    void Hide() {
        if (m_hwnd && m_visible) {
            ShowWindow(m_hwnd, SW_HIDE);
            m_visible = false;
            m_hasLastRendered = false;
            if (g_logWallpaperSync) {
                Wh_Log(L"WALLPAPER: Overlay hidden");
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

        if (!EnsureHostWindow()) return;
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
            Wh_Log(L"WALLPAPER: Prewarmed in %lums (spec=%lums host=%lums gfx=%lums bmp=%lums reloaded=%d)",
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

        if (!EnsureHostWindow()) return false;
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
            SetLayeredWindowAttributes(m_hwnd, 0, 255, LWA_ALPHA);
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
                Wh_Log(L"WALLPAPER: Overlay shown mode=%s raised=%d size=%dx%d",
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
                               : HWND_BOTTOM;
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

    bool EnsureHostWindow() {
        int vx = GetSystemMetrics(SM_XVIRTUALSCREEN);
        int vy = GetSystemMetrics(SM_YVIRTUALSCREEN);
        int vw = GetSystemMetrics(SM_CXVIRTUALSCREEN);
        int vh = GetSystemMetrics(SM_CYVIRTUALSCREEN);
        if (vw <= 0 || vh <= 0) return false;

        bool sizeChanged = (vw != m_width || vh != m_height ||
                            vx != m_virtualX || vy != m_virtualY);
        if (m_hwnd && IsWindow(m_hwnd) && m_host.parent &&
            IsWindow(m_host.parent) && !sizeChanged) {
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
        if (!m_host.parent || !IsWindow(m_host.parent)) return false;

        m_virtualX = vx;
        m_virtualY = vy;
        m_width = vw;
        m_height = vh;

        HINSTANCE hInst = GetModuleHandleW(nullptr);
        if (!m_classAtom) {
            WNDCLASSEXW wc{};
            wc.cbSize = sizeof(wc);
            wc.lpfnWndProc = WallpaperHostWndProc;
            wc.hInstance = hInst;
            wc.lpszClassName = kWallpaperHostClass;
            m_classAtom = RegisterClassExW(&wc);
            if (!m_classAtom && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
                return false;
            }
        }

        DWORD exStyle = WS_EX_LAYERED | WS_EX_TRANSPARENT |
                        WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW;
        m_hwnd = CreateWindowExW(
            exStyle, kWallpaperHostClass, L"", WS_POPUP,
            vx, vy, vw, vh, nullptr, nullptr, hInst, nullptr);
        if (!m_hwnd) return false;

        SetLayeredWindowAttributes(m_hwnd, 0, 255, LWA_ALPHA);
        SetParent(m_hwnd, m_host.parent);
        LONG_PTR style = GetWindowLongPtrW(m_hwnd, GWL_STYLE);
        style = (style & ~static_cast<LONG_PTR>(WS_POPUP)) | WS_CHILD;
        SetWindowLongPtrW(m_hwnd, GWL_STYLE, style);
        ApplyHostZOrder();

        if (g_logWallpaperSync) {
            Wh_Log(L"WALLPAPER: Attached host hwnd=%p parent=%p raised=%d rect=[%d,%d,%d,%d]",
                   m_hwnd, m_host.parent, int(m_host.raisedDesktop),
                   vx, vy, vw, vh);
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
            Wh_Log(L"WALLPAPER: D3D11CreateDevice failed hr=0x%08X",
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
            Wh_Log(L"WALLPAPER: CreateSwapChainForHwnd failed hr=0x%08X",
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
            ReleaseGraphics();
            return false;
        }

        hr = m_d2dFactory->CreateDevice(dxgiDevice, &m_d2dDevice);
        SafeRelease(dxgiDevice);
        if (FAILED(hr)) { ReleaseGraphics(); return false; }

        hr = m_d2dDevice->CreateDeviceContext(
            D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &m_d2dContext);
        if (FAILED(hr)) { ReleaseGraphics(); return false; }

        IDXGISurface* backBuffer = nullptr;
        hr = m_swapChain->GetBuffer(0, IID_PPV_ARGS(&backBuffer));
        if (FAILED(hr)) { ReleaseGraphics(); return false; }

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
        if (FAILED(hr)) { ReleaseGraphics(); return false; }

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
            Wh_Log(L"WALLPAPER: Captured desktop wallpaper bitmap (%dx%d, image=%d, pos=%d)",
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
    DesktopHostTarget m_host{};
    int m_virtualX = 0;
    int m_virtualY = 0;
    int m_width = 0;
    int m_height = 0;
    bool m_visible = false;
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

SRWLOCK g_wpStateLock = SRWLOCK_INIT;
GameDesktopState g_latestState{};
bool g_latestStateValid = false;

// Dedicated Mono polling thread: owns NO HWNDs and makes NO COM/SendMessage
// calls, so Mono Stop-The-World GC can safely suspend it without ever
// deadlocking Explorer's Progman or the game's main UI thread.
DWORD WINAPI MonoPollWorkerThread(LPVOID) {
    MonoDesktopReader reader;
    const DWORD activeFrameMs = static_cast<DWORD>(
        std::max(8, 1000 / std::max(15, std::min(120, g_wallpaperFps))));

    while (InterlockedCompareExchange(&g_shuttingDown, 0, 0) == 0) {
        GameDesktopState state{};
        bool ok = reader.Poll(state);

        AcquireSRWLockExclusive(&g_wpStateLock);
        g_latestState = state;
        g_latestStateValid = ok;
        ReleaseSRWLockExclusive(&g_wpStateLock);

        DWORD waitMs = (ok && state.inRealDesktopLevel) ? activeFrameMs : 250;
        if (WaitForSingleObject(g_stopEvent, waitMs) == WAIT_OBJECT_0) {
            break;
        }
    }

    reader.Detach();
    return 0;
}

// Dedicated UI/GPU wallpaper thread: never attaches to Mono, and ALWAYS pumps
// its HWND message queue via MsgWaitForMultipleObjects(QS_ALLINPUT) so
// Progman/Explorer and Rhythm Doctor never block waiting on m_hwnd.
DWORD WINAPI WallpaperWorkerThread(LPVOID) {
    HRESULT coHr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(coHr)) {
        Wh_Log(L"WALLPAPER: CoInitializeEx failed hr=0x%08X",
               static_cast<unsigned>(coHr));
        return 0;
    }

    DesktopWallpaperRenderer renderer;

    void* activeGameInstance = nullptr;
    UnityColor initialBgColor{};
    UnityColor defaultDesktopColor{0.18f, 0.25f, 0.34f, 1.0f};
    bool eventTriggered = false;

    if (InterlockedCompareExchange(&g_shuttingDown, 0, 0) == 0) {
        renderer.Prewarm(g_wallpaperColorMode);
    }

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
                renderer.Prewarm(g_wallpaperColorMode);
                if (g_logWallpaperSync) {
                    Wh_Log(L"WALLPAPER: Entered real desktop level inst=%p initRGB=(%.3f,%.3f,%.3f) defaultRGB=(%.3f,%.3f,%.3f)",
                           activeGameInstance,
                           initialBgColor.r, initialBgColor.g, initialBgColor.b,
                           defaultDesktopColor.r, defaultDesktopColor.g, defaultDesktopColor.b);
                }
            }

            if (!eventTriggered &&
                ColorDistanceRgb(state.bgColor, initialBgColor) > 0.004f) {
                eventTriggered = true;
                if (g_logWallpaperSync) {
                    Wh_Log(L"WALLPAPER: DesktopColor event active RGB=(%.3f,%.3f,%.3f)",
                           state.bgColor.r, state.bgColor.g, state.bgColor.b);
                }
            }

            bool isNeutral =
                ColorDistanceRgb(state.bgColor, defaultDesktopColor) <= 0.004f;
            if (!eventTriggered || isNeutral ||
                (state.paused && g_wallpaperClearOnPause)) {
                renderer.Hide();
            } else {
                renderer.RenderColor(state.bgColor, defaultDesktopColor,
                                     g_wallpaperColorMode,
                                     g_wallpaperEffectIntensity);
            }
        } else {
            if (activeGameInstance != nullptr) {
                activeGameInstance = nullptr;
                eventTriggered = false;
                renderer.Hide();
                if (g_logWallpaperSync) {
                    Wh_Log(L"WALLPAPER: Left real desktop level; restored wallpaper");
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

    renderer.Shutdown();
    CoUninitialize();
    return 0;
}

}  // namespace wallpaper_sync

std::atomic<bool> g_workerTimedOut{false};

}  // namespace

BOOL Wh_ModInit() {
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
    g_logMonitorChanges = Wh_GetIntSetting(L"logMonitorChanges") != 0;
    g_logWindowActivity = Wh_GetIntSetting(L"logWindowActivity") != 0;
    g_deferOffscreenShow = Wh_GetIntSetting(L"deferOffscreenShow") != 0;
    g_hideOffscreenWindows = Wh_GetIntSetting(L"hideOffscreenWindows") != 0;
    InterlockedExchange(&g_shuttingDown, 0);
    InterlockedExchange(&g_activeHookCalls, 0);
    g_workerTimedOut.store(false, std::memory_order_release);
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
        Wh_Log(L"Host suppression disabled: window classes overlap");
        g_suppressHostEntry = false;
    }
    if (!g_promoteStyle && g_suppressHostEntry) {
        Wh_Log(L"Host suppression disabled: auxiliary style promotion is off");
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
    g_logWallpaperSync = Wh_GetIntSetting(L"logWallpaperSync") != 0;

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
        Wh_Log(L"OFFSCREEN HANDLING PARTLY UNAVAILABLE: show hook=%d "
               L"move hook=%d", int(hookedShow), int(hookedPos));
    }
    Wh_Log(L"HOOKS createA=%d createW=%d show=%d style=%d move=%d "
           L"experimentalNoOwner=%d",
           int(hookedA), int(hookedW), int(hookedShow), int(hookedStyle),
           int(hookedPos), int(g_experimentalNoOwnerAtCreation));
    if (wantCreationHooks && !hookedA && !hookedW) {
        Wh_Log(L"CREATION HOOKS UNAVAILABLE: relying on the periodic scan");
    }
    if (g_experimentalNoOwnerAtCreation && !hookedA && !hookedW) {
        Wh_Log(L"EXPERIMENT UNAVAILABLE: CreateWindowEx hooks not installed");
    }

    g_stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!g_stopEvent) return FALSE;
    g_wakeEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!g_wakeEvent) {
        CloseHandle(g_stopEvent);
        g_stopEvent = nullptr;
        return FALSE;
    }
    DWORD workerTid = 0;
    g_worker = CreateThread(nullptr, 0, WorkerThread, nullptr, 0, &workerTid);
    if (!g_worker) {
        CloseHandle(g_wakeEvent);
        g_wakeEvent = nullptr;
        CloseHandle(g_stopEvent);
        g_stopEvent = nullptr;
        return FALSE;
    }
    g_workerThreadId.store(workerTid, std::memory_order_release);
    if (g_enableWallpaperSync) {
        g_monoPollWorker = CreateThread(
            nullptr, 0, wallpaper_sync::MonoPollWorkerThread,
            nullptr, 0, nullptr);
        if (!g_monoPollWorker) {
            Wh_Log(L"WALLPAPER: Failed to start Mono poll thread error=%lu",
                   GetLastError());
        }
        g_wallpaperWorker = CreateThread(
            nullptr, 0, wallpaper_sync::WallpaperWorkerThread,
            nullptr, 0, nullptr);
        if (!g_wallpaperWorker) {
            Wh_Log(L"WALLPAPER: Failed to start render thread error=%lu",
                   GetLastError());
        }
    }
    Wh_Log(L"Started v0.8.2: class=%s uniqueIDs=%d style=%d atCreation=%d "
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
        HMODULE pinned = nullptr;
        GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                GET_MODULE_HANDLE_EX_FLAG_PIN,
            reinterpret_cast<LPCWSTR>(&JoinWorkerThread), &pinned);
        Wh_Log(L"JoinWorkerThread: timed out waiting for worker thread; pinning module");
    }
    CloseHandle(g_worker);
    g_worker = nullptr;
    g_workerThreadId.store(0, std::memory_order_release);
}

static void JoinWallpaperWorkerThread() {
    auto joinOne = [](HANDLE& h, const wchar_t* label) {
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
            HMODULE pinned = nullptr;
            GetModuleHandleExW(
                GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                    GET_MODULE_HANDLE_EX_FLAG_PIN,
                reinterpret_cast<LPCWSTR>(&JoinWallpaperWorkerThread), &pinned);
            Wh_Log(L"JoinWallpaperWorkerThread (%s): timed out; pinning module", label);
        }
        CloseHandle(h);
        h = nullptr;
    };
    joinOne(g_monoPollWorker, L"mono");
    joinOne(g_wallpaperWorker, L"render");
}

static void DrainActiveHookCalls(const wchar_t* phase) {
    const ULONGLONG drainDeadline = GetTickCount64() + 2000;
    while (InterlockedCompareExchange(&g_activeHookCalls, 0, 0) > 0 &&
           GetTickCount64() < drainDeadline) {
        Sleep(1);
    }

    const LONG remaining = InterlockedCompareExchange(&g_activeHookCalls, 0, 0);
    if (remaining > 0) {
        HMODULE pinned = nullptr;
        GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
            reinterpret_cast<LPCWSTR>(&DrainActiveHookCalls),
            &pinned);
        Wh_Log(L"%ls: timed out waiting for %ld active hook call(s); pinning module",
               phase, remaining);
    }
}

void Wh_ModBeforeUninit() {
    // From now on the hooks only pass calls through.
    InterlockedExchange(&g_shuttingDown, 1);
    if (g_stopEvent) SetEvent(g_stopEvent);

    // Join g_worker BEFORE returning from Wh_ModBeforeUninit so its cleanup
    // calls to g_ShowWindow_Original complete while trampolines are still valid.
    JoinWorkerThread();
    JoinWallpaperWorkerThread();
    DrainActiveHookCalls(L"Wh_ModBeforeUninit");
}

void Wh_ModUninit() {
    InterlockedExchange(&g_shuttingDown, 1);
    if (g_stopEvent) SetEvent(g_stopEvent);
    JoinWorkerThread();
    JoinWallpaperWorkerThread();
    // Re-drain after Windhawk removes hooks so any call that entered between
    // Wh_ModBeforeUninit returning and unhooking completing drains safely.
    DrainActiveHookCalls(L"Wh_ModUninit");
    if (!g_workerTimedOut.load(std::memory_order_acquire)) {
        if (g_stopEvent) {
            CloseHandle(g_stopEvent);
            g_stopEvent = nullptr;
        }
        HANDLE wakeToClose = nullptr;
        AcquireSRWLockExclusive(&g_wakeEventLock);
        wakeToClose = g_wakeEvent;
        g_wakeEvent = nullptr;
        ReleaseSRWLockExclusive(&g_wakeEventLock);
        if (wakeToClose) {
            CloseHandle(wakeToClose);
        }
    }
    StateLock guard;
    g_created.clear();
    g_activity.clear();
    g_visibility.clear();
}

BOOL Wh_ModSettingsChanged(BOOL* reload) {
    if (reload) *reload = TRUE;
    return TRUE;
}