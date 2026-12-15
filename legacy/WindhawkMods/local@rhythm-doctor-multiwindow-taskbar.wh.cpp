// ==WindhawkMod==
// @id              rhythm-doctor-multiwindow-taskbar
// @name            Rhythm Doctor multi-window taskbar entries
// @description     Gives every auxiliary Rhythm Doctor window its own taskbar button, and keeps windows that are still offscreen out of the taskbar
// @version         0.7.0
// @author          ChatGPT, Claude
// @include         Rhythm Doctor.exe
// @compilerOptions -lole32 -lshell32 -luuid
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# Rhythm Doctor multi-window taskbar entries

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
*/
// ==/WindhawkModSettings==

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shobjidl.h>
#include <shellapi.h>
#include <propidl.h>

#include <algorithm>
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
HANDLE g_stopEvent = nullptr;
HANDLE g_worker = nullptr;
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
    Wh_Log(L"Started v0.7.0: class=%s uniqueIDs=%d style=%d atCreation=%d "
           L"refresh=%d addTab=%d hostSuppress=%d hostClass=%s grace=%lu "
           L"interval=%lu activityLog=%d monitorLog=%d deferOffscreen=%d "
           L"hideOffscreen=%d",
           g_windowClass.c_str(), int(g_forceUniqueAppIds),
           int(g_promoteStyle), int(g_promoteAtCreation),
           int(g_refreshVisibility), int(g_useAddTab),
           int(g_suppressHostEntry), g_hostWindowClass.c_str(),
           g_hostRestoreGraceMs, g_pollMs, int(g_logWindowActivity),
           int(g_logMonitorChanges), int(g_deferOffscreenShow),
           int(g_hideOffscreenWindows));
    return TRUE;
}

static std::atomic<bool> g_workerTimedOut{false};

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
    DrainActiveHookCalls(L"Wh_ModBeforeUninit");
}

void Wh_ModUninit() {
    InterlockedExchange(&g_shuttingDown, 1);
    if (g_stopEvent) SetEvent(g_stopEvent);
    JoinWorkerThread();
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