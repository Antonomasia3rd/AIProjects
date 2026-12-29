// ==WindhawkMod==
// @id              window-lock-band
// @name            Window Lock Band
// @description     Moves allowlisted windows into a configurable Z-order band via IAM or CreateWindowInBand/Ex hooks
// @version         2.4.0
// @author          Antonomasia
// @github          https://github.com/Antonomasia3rd
// @include         explorer.exe
// @compilerOptions -luser32 -lwtsapi32
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
## How it works

Windows 10+ restricts SetWindowBand — used to move a window into a special
Z-order band such as "above the lock screen" or "alongside Action Center" — to
processes that hold the IAM (Immersive Application Management) key. Normally
only explorer.exe has this key, obtained once at session start via
NtUserAcquireIAMKey inside twinui.pcshell.dll.

This mod hooks NtUserAcquireIAMKey and NtUserEnableIAMAccess inside explorer.exe
to capture that key silently at startup (or on first use), then evaluates a small
list of user-defined rules
("trigger -> band") to decide which band each allowlisted target window should
currently be in. Whenever a trigger's state changes (session lock/unlock,
display on/off, screensaver, or a configured shell window appearing/
disappearing), every matching target window is moved to the band of the first
currently-active rule — or back to whatever band it was at before this mod
ever touched it, if no rule is currently active. All band changes happen
entirely from within explorer.exe's process context, which is the only place
the IAM key is valid.

## Setup

1. Add explorer.exe to this mod's Windhawk process inclusion list.
2. List target executables in the allowlist setting below.
3. Add one or more rows to the bandRules table (see the bandRules setting).
   At minimum, one row with Trigger: Locked and Band: LOCK keeps target
   windows at their normal band all the time except while the session is
   actually locked.
4. The IAM key is captured automatically: NtUserAcquireIAMKey captures it
   silently when Explorer starts. If Windhawk injects after Explorer has already
   started, a background fallback trigger thread briefly cycles Start menu focus
   to coax twinui.pcshell.dll into calling NtUserEnableIAMAccess (or opening the
   Start menu once captures it). Windows created before the key is available are
   queued and handled as soon as the key is captured.

## Triggers

  Locked                  - the session is locked (Win+L, idle lock, etc.)
  Display off              - the display has been turned off (not just dimmed)
  Screensaver running      - the screen saver is currently running
  Window class is open     - a *visible* top-level window whose class matches
                              the row's "Window class" field currently exists
                              anywhere on the system. Use the logWindowClasses
                              setting to discover the right class name for a
                              given shell surface on your build — see "Finding
                              a window_class name" below.
  Default (always)         - always matches; put it last as a catch-all band.

Rows are evaluated top to bottom; the band belonging to the *first* currently
active trigger wins. If none are active, target windows are restored to the
band they were at before this mod elevated them (or just left alone if they
were never elevated). The Window class field is only read when a row's
Trigger is "Window class is open"; it's ignored otherwise. The Band dropdown
lists all 19 ZBID_* values by name.

## Finding a window_class name

Shell surfaces like Action Center, Quick Settings, and Start all moved between
processes and class names across Windows 10/11 feature updates (confirmed as
recently as the 24H2 update moving Windows 11's Control Center from
ShellExperienceHost.exe to a different process entirely), so hardcoding a
specific class name into this mod would likely be wrong for your build, or
correct today and silently wrong after your next Windows update. Instead:

1. Turn on the diagnostics.logWindowClasses setting.
2. Check Windhawk's mod log (or file log under Diagnostics) for "[class log]" lines.
3. Open the shell surface you care about (Action Center, Start, etc.).
4. Note the class name that gets logged at that moment, add a bandRules row
   with Trigger: Window class is open, Window class: <that name>, and the
   Band you want, then turn logWindowClasses back off — it logs every
   visible top-level window system-wide and is meant to be temporary.

Many shell surfaces in Windows reuse the same generic class name
(e.g. "Windows.UI.Core.CoreWindow" hosts Start, Search, Action Center, and Quick
Settings). Prefix the class with a process name and "!" to distinguish them —
for example:
  StartMenuExperienceHost.exe!Windows.UI.Core.CoreWindow
  SearchHost.exe!Windows.UI.Core.CoreWindow
  ShellExperienceHost.exe!Windows.UI.Core.CoreWindow
The [class log] diagnostic lines print the exact "Process.exe!ClassName" value
ready to copy into the Window class field.

## Band notes (community reverse-engineering, not Microsoft documentation)

  ZBID_DEFAULT (0)               CreateWindow default; not a useful target
  ZBID_DESKTOP (1)                normal application windows live here
  ZBID_UIACCESS (2)               magnifier, on-screen keyboard. Gated by a
                                   *separate* UIAccess-token check on the
                                   target process, independent of the IAM key
                                   this mod uses — almost certainly will NOT
                                   work for ordinary target apps even if
                                   SetWindowBand returns TRUE (this mod always
                                   verifies with GetWindowBand and logs a
                                   mismatch if the change didn't really take).
  ZBID_IMMERSIVE_IHM (3)          touch keyboard / input host
  ZBID_IMMERSIVE_NOTIFICATION (4) Action Center / Notification Center, toast
                                   notifications, Network/Volume flyouts
  ZBID_IMMERSIVE_APPCHROME (5)
  ZBID_IMMERSIVE_MOGO (6)         Start menu, and the taskbar itself while
                                   Start is open
  ZBID_IMMERSIVE_EDGY (7)
  ZBID_IMMERSIVE_INACTIVEMOBODY (8)
  ZBID_IMMERSIVE_INACTIVEDOCK (9)
  ZBID_IMMERSIVE_ACTIVEMOBODY (10)
  ZBID_IMMERSIVE_ACTIVEDOCK (11)
  ZBID_IMMERSIVE_BACKGROUND (12)
  ZBID_IMMERSIVE_SEARCH (13)      search pane / Cortana
  ZBID_GENUINE_WINDOWS (14)       the "Activate Windows" watermark window
  ZBID_IMMERSIVE_RESTRICTED (15)
  ZBID_SYSTEM_TOOLS (16)          Task Manager "always on top", Alt+Tab view
  ZBID_LOCK (17)                  above the lock screen
  ZBID_ABOVELOCK_UX (18)          "Now Playing"-style controls, also above
                                   the lock screen

  Only LOCK and ABOVELOCK_UX have actually been exercised through this mod's
  SetWindowBand-via-stolen-IAM-key path so far. The rest are exposed because
  they were asked for, but are unverified through this specific mechanism —
  test and watch the log.

## Migrating to the rule table (2.1+)

bandRules is now a table (Trigger / Window class / Band dropdowns) instead of
free text. Settings schemas can't carry old values over automatically across
this kind of change, so on upgrading from any pre-2.1 version, re-enter your
rule(s) once in the new table:
  pre-2.1 text line "locked -> LOCK"             -> Trigger: Locked, Band: LOCK
  pre-2.1 text line "default -> ABOVELOCK_UX"     -> Trigger: Default (always), Band: ABOVELOCK_UX
  pre-2.1 text line "window_class:Foo -> LOCK"    -> Trigger: Window class is open, Window class: Foo, Band: LOCK

Migrating from the original targetBand / elevateOnlyWhenLocked settings
(pre-2.0) goes directly to the table too:
  elevateOnlyWhenLocked=true,  targetBand=lock        ->  Trigger: Locked, Band: LOCK
  elevateOnlyWhenLocked=true,  targetBand=abovelock   ->  Trigger: Locked, Band: ABOVELOCK_UX
  elevateOnlyWhenLocked=false, targetBand=lock        ->  Trigger: Default (always), Band: LOCK
  elevateOnlyWhenLocked=false, targetBand=abovelock   ->  Trigger: Default (always), Band: ABOVELOCK_UX

## CreateWindowInBand / CreateWindowInBandEx override (merged from Window Band Preference)

In addition to moving existing windows from explorer.exe via the IAM key, this
mod can optionally hook user32.dll's CreateWindowInBand and CreateWindowInBandEx
in specific processes to replace the requested ZBID at window-creation time.

- Leave "CreateWindowInBand override target processes" empty to disable this
  hook completely (default).
- Supports executable names, full paths, wildcards (* and ?), and
  %ENVIRONMENT_VARIABLES% (case-insensitive).
- When targeting ZBID_UIACCESS (2) on top-level windows, WS_EX_TOPMOST is added
  automatically because win32k rejects non-topmost ZBID_UIACCESS windows with
  ERROR_INVALID_PARAMETER (87).
- Because this mod's default `@include` is `explorer.exe` only, targeting any
  other process also requires adding that process to Windhawk's
  Advanced -> Custom process inclusion list.
- Selecting a protected band does not grant permission to use it. If Windows
  refuses the band (ERROR_ACCESS_DENIED or ERROR_INVALID_PARAMETER), the hook
  retries the app's original band. Shell hosts that Windows already trusts
  with bands (Explorer, Start, Search, LockApp, LogonUI, DWM) will honor the
  override and log a warning.

## Notes

- Only explorer.exe needs to be in the Windhawk include list. Target processes
  do NOT need to be present.
- Requires Windows 10 or later (bands above ZBID_DESKTOP do not exist in 8.x).
- A window is only ever moved off its normal band once a rule actually
  applies to it. Elevation is triggered off a target window becoming visible
  (EVENT_OBJECT_SHOW, with an EVENT_OBJECT_CREATE fallback for windows visible
  from creation), with a short grace period afterward (kShowGraceMs). Apps
  that create their window hidden and show it later — e.g. Electron's
  `new BrowserWindow({show: false})` + `.show()` on 'ready-to-show' — would
  otherwise have their band changed before Explorer ever registers a normal
  taskbar/Alt+Tab entry for them, causing the window to never appear in
  either. Apps that are visible immediately (e.g. winver.exe) are handled by
  the EVENT_OBJECT_CREATE fallback.
- A permanently-elevated window appears to lose Explorer's normal "this is the
  active window" tracking — its taskbar button never shows the focused state
  and clicking it tries to activate the window instead of toggling
  minimize/restore, and drag-to-edge/drag-to-maximize snapping stops working,
  even though the window itself stays perfectly interactive (Win+Arrow still
  works). Writing rules so target windows spend most of their time back at
  their normal band — e.g. a Locked rule rather than a Default rule — avoids
  this for the vast majority of time the window is on screen.
*/
// ==/WindhawkModReadme==


// ==WindhawkModSettings==
/*
- bandRules:
    - - trigger: locked
        $name: Trigger
        $description: >-
          The condition that activates this rule's Band. "Window class is
          open" reads the Window class field below; the others ignore it.
        $options:
          - locked: Locked
          - display_off: Display off
          - screensaver: Screensaver running
          - window_class: Window class is open
          - default: Default (always)
      - windowClass: ""
        $name: Window class
        $description: >-
          Only read when this row's Trigger is "Window class is open". Supports
          either a plain class name or "Process.exe!ClassName" to distinguish
          shared classes like Windows.UI.Core.CoreWindow (wildcards supported in
          the process prefix). Turn on logWindowClasses below to discover values.
      - band: LOCK
        $name: Band
        $description: >-
          The Z-order band applied to matching windows while this row's
          Trigger is active. See "Band notes" in the readme.
        $options:
          - DEFAULT: ZBID_DEFAULT (0)
          - DESKTOP: ZBID_DESKTOP (1) - normal application windows
          - UIACCESS: ZBID_UIACCESS (2) - magnifier/OSK, likely unreachable
          - IMMERSIVE_IHM: ZBID_IMMERSIVE_IHM (3) - touch keyboard
          - IMMERSIVE_NOTIFICATION: ZBID_IMMERSIVE_NOTIFICATION (4) - Action Center
          - IMMERSIVE_APPCHROME: ZBID_IMMERSIVE_APPCHROME (5)
          - IMMERSIVE_MOGO: ZBID_IMMERSIVE_MOGO (6) - Start menu
          - IMMERSIVE_EDGY: ZBID_IMMERSIVE_EDGY (7)
          - IMMERSIVE_INACTIVEMOBODY: ZBID_IMMERSIVE_INACTIVEMOBODY (8)
          - IMMERSIVE_INACTIVEDOCK: ZBID_IMMERSIVE_INACTIVEDOCK (9)
          - IMMERSIVE_ACTIVEMOBODY: ZBID_IMMERSIVE_ACTIVEMOBODY (10)
          - IMMERSIVE_ACTIVEDOCK: ZBID_IMMERSIVE_ACTIVEDOCK (11)
          - IMMERSIVE_BACKGROUND: ZBID_IMMERSIVE_BACKGROUND (12)
          - IMMERSIVE_SEARCH: ZBID_IMMERSIVE_SEARCH (13)
          - GENUINE_WINDOWS: ZBID_GENUINE_WINDOWS (14) - Activate Windows watermark
          - IMMERSIVE_RESTRICTED: ZBID_IMMERSIVE_RESTRICTED (15)
          - SYSTEM_TOOLS: ZBID_SYSTEM_TOOLS (16) - Task Manager / Alt+Tab
          - LOCK: ZBID_LOCK (17) - above the lock screen
          - ABOVELOCK_UX: ZBID_ABOVELOCK_UX (18) - Now Playing-style controls
      - processes: ""
        $name: Target processes
        $description: >-
          Which processes this rule applies to. Semicolon-separated list of
          executable names or full paths; wildcards (* and ?) and
          %ENVIRONMENT_VARIABLES% are supported. An empty list applies the
          rule to no process; list every program explicitly, because a
          band such as LOCK shows its windows over the lock screen.
          Examples: YouTube Music.exe;winver.exe
      - excludeClasses: ""
        $name: Excluded window classes
        $description: >-
          Optional semicolon-separated list of window class names to skip for
          this rule (wildcards * and ? supported). Useful for excluding splash
          screens, tooltips, or hidden helper windows of a targeted process.
  $name: Band rules
  $description: >-
    Each row applies its Band to matching windows when its Trigger is active.
    Rows are evaluated top to bottom PER WINDOW: the first row where the
    Trigger is active AND the window's process is in that row's Target
    processes list wins. If no row matches, the window is restored to whatever
    band it had before this mod first touched it.
- scanExistingWindows: true
  $name: Apply rules to already-open windows too
  $description: >-
    Whenever a trigger's state changes (or the IAM key is first captured),
    also re-check every already-open window belonging to a targeted process,
    not just newly-created ones.
- elevateOwnedPopups: true
  $name: Elevate owned popups and dialogs
  $description: >-
    Automatically apply the same Z-order band to menus, dropdowns, tooltips,
    and modal dialogs owned (GW_OWNER) by an elevated window so they do not
    appear behind their own parent window, and restore them together.
- createInBandTargetProcesses:
  - ""
  $name: CreateWindowInBand override target processes
  $description: >-
    Optional CreateWindowInBand/Ex override (merged from
    window-band-preference). Executable names or full paths, one per row
    (case-insensitive; wildcards * and ? and %ENVIRONMENT_VARIABLES% supported).
    While empty, no CreateWindowInBand
    hooks are installed. To target a process other than explorer.exe, also
    add it in Windhawk's Advanced -> Custom process inclusion list.
- createInBandPreferredBand: passThrough
  $name: CreateWindowInBand preferred ZBID
  $description: >-
    Replace the requested band for CreateWindowInBand/Ex calls in processes
    listed above. Protected bands can still be rejected by Windows; band
    refusals fall back to the app's original band.
  $options:
  - passThrough: Pass through (keep the app's requested ZBID)
  - default: ZBID_DEFAULT (0)
  - desktop: ZBID_DESKTOP (1)
  - uiAccess: ZBID_UIACCESS (2)
  - immersiveIhm: ZBID_IMMERSIVE_IHM (3)
  - immersiveNotification: ZBID_IMMERSIVE_NOTIFICATION (4)
  - immersiveAppChrome: ZBID_IMMERSIVE_APPCHROME (5)
  - immersiveMogo: ZBID_IMMERSIVE_MOGO (6)
  - immersiveEdgy: ZBID_IMMERSIVE_EDGY (7)
  - immersiveInactiveMobody: ZBID_IMMERSIVE_INACTIVEMOBODY (8)
  - immersiveInactiveDock: ZBID_IMMERSIVE_INACTIVEDOCK (9)
  - immersiveActiveMobody: ZBID_IMMERSIVE_ACTIVEMOBODY (10)
  - immersiveActiveDock: ZBID_IMMERSIVE_ACTIVEDOCK (11)
  - immersiveBackground: ZBID_IMMERSIVE_BACKGROUND (12)
  - immersiveSearch: ZBID_IMMERSIVE_SEARCH (13)
  - genuineWindows: ZBID_GENUINE_WINDOWS (14)
  - immersiveRestricted: ZBID_IMMERSIVE_RESTRICTED (15)
  - systemTools: ZBID_SYSTEM_TOOLS (16)
  - lock: ZBID_LOCK (17)
  - aboveLockUx: ZBID_ABOVELOCK_UX (18)
- diagnostics:
  - fileLogging: false
    $name: Enable file logging
    $description: Opt-in file logging for headless diagnostics (e.g. via tools/CollectWindhawkLogs.ps1).
  - fileLogPath: ""
    $name: File log path
    $description: Target .log file path (supports environment variables like %USERPROFILE%).
  - logWindowClasses: false
    $name: Log window classes (diagnostic)
    $description: >-
      Logs the class name and process of every top-level window that becomes
      visible anywhere on the system. Use this temporarily to find the class
      name of a shell surface for a Window class is open rule (see the
      readme), then turn it back off — it is noisy and has a real per-window
      cost left on.
  $name: Diagnostics
*/
// ==/WindhawkModSettings==

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX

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

#include <wtsapi32.h>
#include <string>
#include <vector>
#include <deque>
#include <mutex>
#include <atomic>
#include <cstddef>
#include <utility>
#include <unordered_map>
#include <unordered_set>
#include <cwctype>
#include <cwchar>
#include <cstring>

// ============================================================================
// Z-band IDs (Windows 10+) — full table, see readme "Band notes"
// ============================================================================

struct ZbidEntry { DWORD value; LPCWSTR name; };

// Name strings are compared WITHOUT a "ZBID_" prefix (callers strip it first).
static constexpr ZbidEntry kZbidTable[] = {
    { 0,  L"DEFAULT" },
    { 1,  L"DESKTOP" },
    { 2,  L"UIACCESS" },
    { 3,  L"IMMERSIVE_IHM" },
    { 4,  L"IMMERSIVE_NOTIFICATION" },
    { 5,  L"IMMERSIVE_APPCHROME" },
    { 6,  L"IMMERSIVE_MOGO" },
    { 7,  L"IMMERSIVE_EDGY" },
    { 8,  L"IMMERSIVE_INACTIVEMOBODY" },
    { 9,  L"IMMERSIVE_INACTIVEDOCK" },
    { 10, L"IMMERSIVE_ACTIVEMOBODY" },
    { 11, L"IMMERSIVE_ACTIVEDOCK" },
    { 12, L"IMMERSIVE_BACKGROUND" },
    { 13, L"IMMERSIVE_SEARCH" },
    { 14, L"GENUINE_WINDOWS" },
    { 15, L"IMMERSIVE_RESTRICTED" },
    { 16, L"SYSTEM_TOOLS" },
    { 17, L"LOCK" },
    { 18, L"ABOVELOCK_UX" },
};

// Convenience aliases for bands referenced directly in code.
static constexpr DWORD kZbidDesktop  = 1;   // normal application windows
static constexpr DWORD kZbidUiAccess = 2;   // UIAccess band (requires WS_EX_TOPMOST)

static LPCWSTR ZbidName(DWORD v) {
    for (const auto& e : kZbidTable)
        if (e.value == v) return e.name;
    return L"UNKNOWN";
}

// Accepts "LOCK", "ZBID_LOCK", "lock" (case-insensitive, prefix optional), or
// a raw decimal number — the latter so future bands this table doesn't know
// about yet can still be targeted.
static bool ZbidFromName(const std::wstring& nameIn, DWORD& out) {
    std::wstring name = nameIn;
    if (name.empty()) return false;

    std::wstring upper = name;
    for (auto& c : upper) c = static_cast<wchar_t>(towupper(c));
    LPCWSTR cmp = upper.c_str();
    if (wcsncmp(cmp, L"ZBID_", 5) == 0) cmp += 5;

    for (const auto& e : kZbidTable) {
        if (wcscmp(cmp, e.name) == 0) { out = e.value; return true; }
    }

    wchar_t* end = nullptr;
    unsigned long v = wcstoul(name.c_str(), &end, 10);
    if (end && *end == L'\0') { out = static_cast<DWORD>(v); return true; }
    return false;
}

// Grace period between a target window first becoming visible and the moment we
// actually bump its z-band. Explorer appears to decide whether a window gets a
// normal taskbar/Alt+Tab entry at the moment it transitions to visible; changing
// the band before that transition has happened (common with apps that create
// their window hidden and show it later, e.g. Electron's `show:false` pattern)
// seems to make Explorer skip that registration entirely. See WinEventProc.
static constexpr UINT kShowGraceMs = 350;

// Manually defined to avoid SDK-version-conditional declaration issues with the
// macro form in some headers; this is a stable, public, documented GUID value.
static const GUID kGuidConsoleDisplayState = {
    0x6fe69556, 0x704a, 0x47a0, {0x8f, 0x24, 0xc2, 0x8d, 0x93, 0x6f, 0xda, 0x47}
};

// Sentinel timer id for the screensaver poll, distinguished from the
// per-window grace-period timers (which use the target HWND's value as their
// id — real window handles are never literally 1).
static constexpr UINT_PTR kScreensaverPollTimerId = 1;

// ============================================================================
// Private user32 / win32u API types
// ============================================================================

// NtUserAcquireIAMKey: acquires the session-wide IAM key once at Explorer
// startup inside twinui.pcshell.dll.
// NtUserEnableIAMAccess: enables/disables IAM access for SetWindowBand on the
// calling thread, authenticated by the session-wide IAM key.
//   Windows 10 1809+  →  win32u.dll
//   Earlier builds    →  user32.dll
using NtUserAcquireIAMKey_t   = BOOL (WINAPI*)(ULONG64* pKey);
using NtUserEnableIAMAccess_t = BOOL (WINAPI*)(ULONG64 key, BOOL enable);

// SetWindowBand / GetWindowBand: undocumented exports in user32.dll
using SetWindowBand_t = BOOL (WINAPI*)(HWND hWnd, HWND hwndInsertAfter, DWORD dwBand);
using GetWindowBand_t = BOOL (WINAPI*)(HWND hWnd, PDWORD pdwBand);

// ============================================================================
// Trigger / rule types
// ============================================================================

enum class TriggerKind { Locked, DisplayOff, Screensaver, WindowClass, Default };

struct BandRule {
    TriggerKind               kind;
    std::wstring              classNameFilter;      // only used when kind == WindowClass
    std::wstring              classProcessFilter;   // optional Process!Class qualifier
    DWORD                     band;
    std::vector<std::wstring> processPatterns;      // empty = match no process
    std::vector<std::wstring> excludeClassPatterns; // optional per-rule class exclusions
};

// A window awaiting a band change, queued for the IAM piggyback/proactive flush.
// isRestore distinguishes "apply an active rule's band" (record the window's
// pre-change band if not already recorded) from "restore to the recorded
// band" (forget the recorded band once done) — see NtUserEnableIAMAccess_Hook.
struct PendingBandChange {
    HWND  hwnd;
    DWORD band;
    bool  isRestore;
    bool  isOwnedPopup;
};

struct TrackedBandInfo {
    DWORD     origBand         = kZbidDesktop;
    DWORD     targetBand       = kZbidDesktop;
    ULONGLONG lastReassertTick = 0;
    bool      isOwnedPopup     = false;
};

// ============================================================================
// Global state
// ============================================================================

// Private API pointers
static NtUserAcquireIAMKey_t   g_NtUserAcquireIAMKey_Orig   = nullptr;
static NtUserEnableIAMAccess_t g_NtUserEnableIAMAccess_Orig = nullptr;
static SetWindowBand_t         g_SetWindowBand              = nullptr;
static GetWindowBand_t         g_GetWindowBand              = nullptr;

// IAM key — captured once from NtUserAcquireIAMKey or NtUserEnableIAMAccess.
static std::atomic<ULONG64> g_iamKey         { 0 };
static std::atomic<bool>    g_iamKeyCaptured { false };
static std::mutex           g_iamAccessMtx;
static thread_local int     g_threadIamEnableDepth = 0;

// Background threads and their synchronisation
static HANDLE        g_stopEvent      = nullptr;  // manual-reset; set to stop all threads
static HANDLE        g_threadReadyEvt = nullptr;  // set when WinEvent thread is ready
static HANDLE        g_wineventThread   = nullptr;
static std::mutex        g_iamTriggerMtx;
static HANDLE            g_iamTriggerThread = nullptr;
static std::atomic<bool> g_hooksApplied     { false };
static DWORD         g_wineventTid    = 0;
static HWINEVENTHOOK    g_wineventHook   = nullptr;
static HWINEVENTHOOK    g_foregroundHook = nullptr;
static std::atomic<HWND> g_dispatchHwnd  { nullptr };  // message-only window, WinEvent thread

// Trigger source state, each updated only on the WinEvent thread but read from
// there too, so plain atomics (no extra locking needed).
static std::atomic<bool> g_sessionLocked    { false };
static std::atomic<bool> g_displayOff       { false };
static std::atomic<bool> g_screensaverActive{ false };

// Whether WTSRegisterSessionNotification succeeded. If this is false, the
// `locked` trigger can never become active — see Wh_ModInit's WinEvent thread
// setup. Other triggers are unaffected.
static std::atomic<bool> g_sessionNotifyAvailable { false };

// Cached per-rule trigger-active state, populated by ReevaluateRules (WinEvent
// thread only — no mutex needed since both writer and reader are on that thread).
// g_anyTriggerActive is the quick gate: if false, no window needs action.
static std::vector<bool> g_ruleTriggerActive;
static std::atomic<bool> g_anyTriggerActive{false};

// Unload fence for NtUserEnableIAMAccess_Hook
static wh_common::HookDrainState g_hookDrain;

// Settings
static std::atomic<bool>     g_scanOnStartup       { true };
static std::atomic<bool>     g_elevateOwnedPopups  { true };
static std::atomic<bool>     g_logWindowClasses    { false };
static std::mutex            g_bandRulesMtx;
static std::vector<BandRule> g_bandRules;
static bool                  g_hasWindowClassRules = false;
static std::atomic<bool>     g_hasDisplayOffRule   { false };
static std::atomic<bool>     g_hasScreensaverRule  { false };

// (PID, creationTime) -> full process path cache. Keying by creation time
// prevents PID reuse from misclassifying an unrelated process.
struct PidCacheEntry {
    ULONGLONG creationTime = 0;
    std::wstring path;
};
static constexpr size_t                        kMaxPidCacheEntries = 512;
static std::mutex                              g_pidCacheMtx;
static std::unordered_map<DWORD, PidCacheEntry> g_pidPathCache;

// Records each window's band immediately before a rule first elevates it, so
// it can be restored exactly once no rule applies any more, instead of
// guessing. Entries are added when a rule is first applied to a window,
// removed on restore (or on EVENT_OBJECT_DESTROY, since HWND values get
// reused).
static constexpr ULONGLONG                       kDriftReassertCooldownMs = 500;
static std::mutex                                g_origBandMtx;
static std::unordered_map<HWND, TrackedBandInfo> g_origBand;
// Tracks HWNDs that matched a window_class trigger while alive so
// EVENT_OBJECT_DESTROY can still trigger re-evaluation after GetClassNameW fails.
static std::unordered_set<HWND>                  g_triggerHwnds;

static constexpr size_t              kMaxPendingQueueSize = 256;
static std::mutex                    g_pendingMtx;
static std::deque<PendingBandChange> g_pendingQueue;

static void FlushPendingBandChangesProactively();

static void EnqueuePendingBandChange(HWND hwnd, DWORD band, bool isRestore,
                                     bool isOwnedPopup = false) {
    {
        std::lock_guard<std::mutex> lk(g_pendingMtx);
        bool updated = false;
        for (auto& item : g_pendingQueue) {
            if (item.hwnd == hwnd) {
                item.band = band;
                item.isRestore = isRestore;
                item.isOwnedPopup = isOwnedPopup;
                updated = true;
                break;
            }
        }
        if (!updated) {
            if (g_pendingQueue.size() >= kMaxPendingQueueSize) {
                g_pendingQueue.pop_front();
            }
            g_pendingQueue.push_back({hwnd, band, isRestore, isOwnedPopup});
        }
    }
    if (g_iamKeyCaptured.load(std::memory_order_acquire) &&
        !g_hookDrain.IsUnloading()) {
        FlushPendingBandChangesProactively();
    }
}

// Power notification / screensaver-poll handles, only touched on the WinEvent
// thread (registration, message handling, and teardown all happen there).
static HPOWERNOTIFY g_powerNotifyHandle     = nullptr;
static bool          g_screensaverTimerActive = false;

// Custom window messages for the dispatch window
static constexpr UINT    WM_LB_REEVALUATE       = WM_USER + 1;
static constexpr UINT    WM_LB_SETTINGS_CHANGED = WM_USER + 2;
static constexpr UINT    WM_LB_FLUSH_PENDING    = WM_USER + 3;
static constexpr LPCWSTR kDispatchWndClass      = L"WH_WindowLockBand_v1";

// ============================================================================
// Path / allowlist helpers (same style as always-uiaccess)
// ============================================================================

static bool IsSlash(WCHAR c) { return c == L'\\' || c == L'/'; }

static bool IsAbsolutePath(LPCWSTR p) {
    if (!p || !*p) return false;
    if (IsSlash(p[0]) && IsSlash(p[1])) return true;
    return (((p[0] >= L'A' && p[0] <= L'Z') || (p[0] >= L'a' && p[0] <= L'z'))
            && p[1] == L':' && IsSlash(p[2]));
}

static void TrimStr(std::wstring& s) {
    auto ws = [](WCHAR c) { return c == L' ' || c == L'\t' || c == L'\r' || c == L'\n'; };
    size_t a = 0; while (a < s.size() && ws(s[a])) ++a;
    size_t b = s.size(); while (b > a && ws(s[b - 1])) --b;
    s = s.substr(a, b - a);
    if (s.size() >= 2 && s.front() == L'"' && s.back() == L'"') {
        s = s.substr(1, s.size() - 2);
        TrimStr(s);
    }
}

static std::wstring ExpandEnv(LPCWSTR v) {
    if (!v) return {};
    DWORD n = ExpandEnvironmentStringsW(v, nullptr, 0);
    if (!n) return v;
    std::wstring r(n, L'\0');
    ExpandEnvironmentStringsW(v, r.data(), n);
    if (!r.empty() && r.back() == L'\0') r.pop_back();
    return r;
}

static std::wstring FullPath(LPCWSTR v) {
    if (!v || !*v) return {};
    DWORD needed = GetFullPathNameW(v, 0, nullptr, nullptr);
    if (needed == 0) return v;
    std::wstring buf(needed, L'\0');
    DWORD written = GetFullPathNameW(v, needed, buf.data(), nullptr);
    if (written == 0 || written >= needed) return v;
    buf.resize(written);
    return buf;
}

static bool WildcardMatchI(LPCWSTR pat, LPCWSTR text) {
    LPCWSTR star = nullptr, retry = nullptr;
    while (*text) {
        if (*pat == L'*') { star = pat++; retry = text; continue; }
        if (*pat == L'?' || towlower((wint_t)*pat) == towlower((wint_t)*text))
            { ++pat; ++text; continue; }
        if (star) { pat = star + 1; text = ++retry; continue; }
        return false;
    }
    while (*pat == L'*') ++pat;
    return !*pat;
}

static LPCWSTR PathBaseName(LPCWSTR p) {
    if (!p) return L"";
    LPCWSTR b = wcsrchr(p, L'\\'), bf = wcsrchr(p, L'/');
    if (bf && (!b || bf > b)) b = bf;
    return b ? b + 1 : p;
}

static bool PatternHasDir(LPCWSTR p) {
    return p && (IsAbsolutePath(p) || wcschr(p, L'\\') || wcschr(p, L'/')
                 || (p[0] && p[1] == L':'));
}

static std::wstring NormalizePattern(std::wstring s) {
    TrimStr(s);
    if (s.empty()) return {};
    s = ExpandEnv(s.c_str());
    TrimStr(s);
    if (IsAbsolutePath(s.c_str()) || wcschr(s.c_str(), L'\\') || wcschr(s.c_str(), L'/'))
        return FullPath(s.c_str());
    return s;
}

// Parses a semicolon-or-newline-separated process pattern list into a vector
// of normalised patterns, the same way the old global allowlist was parsed.
static std::vector<std::wstring> ParseProcessPatterns(const std::wstring& text) {
    std::vector<std::wstring> out;
    std::wstring mutable_text = text;
    for (WCHAR& c : mutable_text) if (c == L';') c = L'\n';
    size_t pos = 0;
    while (pos <= mutable_text.size()) {
        size_t nl = mutable_text.find(L'\n', pos);
        std::wstring line = mutable_text.substr(pos, nl == std::wstring::npos
                                                        ? std::wstring::npos : nl - pos);
        pos = nl == std::wstring::npos ? mutable_text.size() + 1 : nl + 1;
        TrimStr(line);
        if (line.empty() || line[0] == L'#') continue;
        std::wstring norm = NormalizePattern(line);
        if (!norm.empty()) out.push_back(std::move(norm));
    }
    return out;
}

// Parses a semicolon-or-newline-separated list of window class patterns
// (without file-path normalization).
static std::vector<std::wstring> ParseClassPatterns(const std::wstring& text) {
    std::vector<std::wstring> out;
    std::wstring mutable_text = text;
    for (WCHAR& c : mutable_text) if (c == L';') c = L'\n';
    size_t pos = 0;
    while (pos <= mutable_text.size()) {
        size_t nl = mutable_text.find(L'\n', pos);
        std::wstring line = mutable_text.substr(pos, nl == std::wstring::npos
                                                        ? std::wstring::npos : nl - pos);
        pos = nl == std::wstring::npos ? mutable_text.size() + 1 : nl + 1;
        TrimStr(line);
        if (line.empty() || line[0] == L'#') continue;
        out.push_back(std::move(line));
    }
    return out;
}

static bool IsClassInPatterns(LPCWSTR cls, const std::vector<std::wstring>& patterns) {
    if (patterns.empty() || !cls || !*cls) return false;
    for (const auto& pat : patterns) {
        if (WildcardMatchI(pat.c_str(), cls)) return true;
    }
    return false;
}

static std::wstring GetWindowClassNameStr(HWND hwnd) {
    WCHAR buf[256]{};
    int len = GetClassNameW(hwnd, buf, ARRAYSIZE(buf));
    if (len <= 0) return {};
    return std::wstring(buf, static_cast<size_t>(len));
}

static HWND GetRootOwner(HWND hwnd) {
    HWND cur = GetWindow(hwnd, GW_OWNER);
    if (!cur) return nullptr;
    HWND root = cur;
    for (int depth = 0; depth < 16; ++depth) {
        HWND next = GetWindow(cur, GW_OWNER);
        if (!next || next == cur || next == hwnd) break;
        root = next;
        cur = next;
    }
    return root;
}

static bool FindTrackedOwnerBand(HWND hwnd, DWORD& outTargetBand) {
    HWND cur = GetWindow(hwnd, GW_OWNER);
    if (!cur) return false;
    std::lock_guard<std::mutex> lk(g_origBandMtx);
    for (int depth = 0; depth < 16 && cur; ++depth) {
        auto it = g_origBand.find(cur);
        if (it != g_origBand.end()) {
            outTargetBand = it->second.targetBand;
            return true;
        }
        HWND next = GetWindow(cur, GW_OWNER);
        if (!next || next == cur || next == hwnd) break;
        cur = next;
    }
    return false;
}

static bool MatchesSingleProcessPattern(LPCWSTR processPath, const std::wstring& pat) {
    if (pat.empty() || !processPath || !*processPath) return false;
    std::wstring norm = processPath;
    TrimStr(norm);
    if (!norm.empty() && !IsAbsolutePath(norm.c_str()))
        norm = FullPath(norm.c_str());
    if (norm.empty()) return false;
    LPCWSTR base = PathBaseName(norm.c_str());
    if (PatternHasDir(pat.c_str())) {
        return WildcardMatchI(pat.c_str(), norm.c_str());
    }
    return WildcardMatchI(pat.c_str(), base);
}

// Returns true if processPath matches at least one pattern from the list.
// An empty list matches nothing: with the default "Locked" -> LOCK rule, an
// empty list used to put every process's windows above the lock screen.
static bool IsProcessPathInPatterns(LPCWSTR processPath,
                                    const std::vector<std::wstring>& patterns) {
    if (patterns.empty()) return false;
    if (!processPath || !*processPath) return false;

    std::wstring norm = processPath;
    TrimStr(norm);
    if (!norm.empty() && !IsAbsolutePath(norm.c_str()))
        norm = FullPath(norm.c_str());
    if (norm.empty()) return false;

    LPCWSTR base = PathBaseName(norm.c_str());
    for (const auto& pat : patterns) {
        if (PatternHasDir(pat.c_str())) {
            if (WildcardMatchI(pat.c_str(), norm.c_str())) return true;
        } else {
            if (WildcardMatchI(pat.c_str(), base)) return true;
        }
    }
    return false;
}

// Returns the full process image path for the process owning hwnd, or empty
// string if it can't be determined or belongs to explorer.exe itself.
// Results are cached per-PID; the cache is cleared on settings reload.
static void PruneDeadPidCacheEntriesLocked() {
    for (auto it = g_pidPathCache.begin(); it != g_pidPathCache.end(); ) {
        bool alive = false;
        HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, it->first);
        if (p) {
            FILETIME ftCreate{}, ftExit{}, ftKernel{}, ftUser{};
            DWORD exitCode = 0;
            if (GetExitCodeProcess(p, &exitCode) && exitCode == STILL_ACTIVE &&
                GetProcessTimes(p, &ftCreate, &ftExit, &ftKernel, &ftUser)) {
                const ULONGLONG createTime =
                    (static_cast<ULONGLONG>(ftCreate.dwHighDateTime) << 32) |
                    ftCreate.dwLowDateTime;
                alive = (createTime == it->second.creationTime);
            }
            CloseHandle(p);
        }
        if (!alive) {
            it = g_pidPathCache.erase(it);
        } else {
            ++it;
        }
    }
    if (g_pidPathCache.size() >= kMaxPidCacheEntries) {
        g_pidPathCache.clear();
    }
}

static std::wstring GetProcessPathForHwnd(HWND hwnd, bool allowOwnProcess = false) {
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (!pid || (!allowOwnProcess && pid == GetCurrentProcessId())) return {};

    HANDLE proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!proc) {
        std::lock_guard<std::mutex> lk(g_pidCacheMtx);
        g_pidPathCache.erase(pid);
        return {};
    }

    FILETIME ftCreate{}, ftExit{}, ftKernel{}, ftUser{};
    ULONGLONG createTime = 0;
    if (GetProcessTimes(proc, &ftCreate, &ftExit, &ftKernel, &ftUser)) {
        createTime =
            (static_cast<ULONGLONG>(ftCreate.dwHighDateTime) << 32) |
            ftCreate.dwLowDateTime;
    }

    if (createTime != 0) {
        std::lock_guard<std::mutex> lk(g_pidCacheMtx);
        auto it = g_pidPathCache.find(pid);
        if (it != g_pidPathCache.end() && it->second.creationTime == createTime) {
            std::wstring cached = it->second.path;
            CloseHandle(proc);
            return cached;
        }
    }

    std::wstring path;
    std::wstring buf(MAX_PATH, L'\0');
    for (;;) {
        DWORD len = static_cast<DWORD>(buf.size());
        if (QueryFullProcessImageNameW(proc, 0, &buf[0], &len)) {
            buf.resize(len);
            path = std::move(buf);
            break;
        }
        if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || buf.size() >= 32768) {
            break;
        }
        buf.resize(buf.size() * 2);
    }
    CloseHandle(proc);

    if (createTime != 0) {
        std::lock_guard<std::mutex> lk(g_pidCacheMtx);
        if (g_pidPathCache.size() >= kMaxPidCacheEntries) {
            PruneDeadPidCacheEntriesLocked();
        }
        g_pidPathCache[pid] = PidCacheEntry{createTime, path};
    }
    return path;
}

// Per-window rule evaluation: iterate g_bandRules in order and return the
// band from the first rule whose trigger is currently active, whose process
// list includes processPath, and whose class exclusions do not match. Returns
// false if no rule matched (caller should restore the window). Reads
// g_ruleTriggerActive — must only be called from the WinEvent thread.
static bool ComputeDesiredBandForWindow(LPCWSTR processPath,
                                        LPCWSTR windowClass,
                                        DWORD& outBand,
                                        LPCWSTR popupClass = nullptr) {
    std::lock_guard<std::mutex> lk(g_bandRulesMtx);
    const size_t count = (g_bandRules.size() < g_ruleTriggerActive.size())
                             ? g_bandRules.size()
                             : g_ruleTriggerActive.size();
    for (size_t i = 0; i < count; i++) {
        if (!g_ruleTriggerActive[i]) continue;
        const auto& r = g_bandRules[i];
        if (!IsProcessPathInPatterns(processPath, r.processPatterns)) continue;
        if (IsClassInPatterns(windowClass, r.excludeClassPatterns))   continue;
        if (IsClassInPatterns(popupClass, r.excludeClassPatterns))    continue;
        outBand = r.band;
        return true;
    }
    return false;
}

// ============================================================================
// Band rules — read from the bandRules array-of-nested-options setting.
// Each row is read via indexed valueNames (bandRules[%d].trigger, etc.);
// Wh_GetStringSetting returns an empty string once the index runs past the
// last row, which is how the end of the array is detected.
// ============================================================================

static void LoadBandRules() {
    std::vector<BandRule> newRules;
    bool hasWindowClassRules = false;
    bool hasDisplayOffRule   = false;
    bool hasScreensaverRule  = false;

    for (int i = 0; ; i++) {
        LPCWSTR rawTrigger = Wh_GetStringSetting(L"bandRules[%d].trigger", i);
        std::wstring trigger = (rawTrigger && *rawTrigger) ? rawTrigger : L"";
        if (rawTrigger) Wh_FreeStringSetting(rawTrigger);
        if (trigger.empty()) break;  // past the last row

        for (auto& c : trigger) c = static_cast<wchar_t>(towlower(c));

        LPCWSTR rawBand = Wh_GetStringSetting(L"bandRules[%d].band", i);
        std::wstring bandName = rawBand ? rawBand : L"";
        if (rawBand) Wh_FreeStringSetting(rawBand);

        DWORD band;
        if (!ZbidFromName(bandName, band)) {
            ModLog(L"[LockBand] Rule row %d: invalid band \"%s\", skipping row", i, bandName.c_str());
            continue;
        }

        BandRule rule{};
        rule.band = band;

        if (trigger == L"locked") {
            rule.kind = TriggerKind::Locked;
        } else if (trigger == L"display_off") {
            rule.kind = TriggerKind::DisplayOff;
            hasDisplayOffRule = true;
        } else if (trigger == L"screensaver") {
            rule.kind = TriggerKind::Screensaver;
            hasScreensaverRule = true;
        } else if (trigger == L"default") {
            rule.kind = TriggerKind::Default;
        } else if (trigger == L"window_class") {
            LPCWSTR rawCls = Wh_GetStringSetting(L"bandRules[%d].windowClass", i);
            std::wstring cls = rawCls ? rawCls : L"";
            if (rawCls) Wh_FreeStringSetting(rawCls);
            TrimStr(cls);
            if (cls.empty()) {
                ModLog(L"[LockBand] Rule row %d: \"Window class is open\" trigger has no "
                       L"Window class value, skipping row", i);
                continue;
            }
            const size_t bang = cls.find(L'!');
            if (bang != std::wstring::npos) {
                std::wstring procPart = cls.substr(0, bang);
                std::wstring clsPart  = cls.substr(bang + 1);
                TrimStr(procPart);
                TrimStr(clsPart);
                if (clsPart.empty()) {
                    ModLog(L"[LockBand] Rule row %d: \"Window class is open\" trigger \"%s\" has empty class after '!', skipping row",
                           i, cls.c_str());
                    continue;
                }
                rule.classProcessFilter = NormalizePattern(procPart);
                rule.classNameFilter    = clsPart;
            } else {
                rule.classNameFilter = cls;
            }
            rule.kind = TriggerKind::WindowClass;
            hasWindowClassRules = true;
        } else {
            ModLog(L"[LockBand] Rule row %d: unrecognized trigger \"%s\", skipping row", i, trigger.c_str());
            continue;
        }

        // Parse the per-row process list (semicolon-separated, same format as
        // the old global targetPathAllowlist).
        LPCWSTR rawProcs = Wh_GetStringSetting(L"bandRules[%d].processes", i);
        std::wstring procsText = rawProcs ? rawProcs : L"";
        if (rawProcs) Wh_FreeStringSetting(rawProcs);
        rule.processPatterns = ParseProcessPatterns(procsText);
        if (rule.processPatterns.empty()) {
            ModLog(L"[LockBand] Rule row %d has no target processes, so it applies to none", i);
        }

        LPCWSTR rawExcl = Wh_GetStringSetting(L"bandRules[%d].excludeClasses", i);
        std::wstring exclText = rawExcl ? rawExcl : L"";
        if (rawExcl) Wh_FreeStringSetting(rawExcl);
        rule.excludeClassPatterns = ParseClassPatterns(exclText);

        newRules.push_back(std::move(rule));
    }

    std::lock_guard<std::mutex> lk(g_bandRulesMtx);
    g_bandRules = std::move(newRules);
    g_ruleTriggerActive.assign(g_bandRules.size(), false);
    g_anyTriggerActive.store(false, std::memory_order_release);
    g_hasWindowClassRules = hasWindowClassRules;
    g_hasDisplayOffRule.store(hasDisplayOffRule, std::memory_order_relaxed);
    g_hasScreensaverRule.store(hasScreensaverRule, std::memory_order_relaxed);
}

// ============================================================================
// Settings
// ============================================================================

static void LoadSettings() {
    LoadBandRules();

    g_scanOnStartup.store(Wh_GetIntSetting(L"scanExistingWindows") != 0, std::memory_order_relaxed);
    g_elevateOwnedPopups.store(Wh_GetIntSetting(L"elevateOwnedPopups") != 0, std::memory_order_relaxed);
    g_logWindowClasses.store(Wh_GetIntSetting(L"diagnostics.logWindowClasses") != 0, std::memory_order_relaxed);

    // Invalidate PID path cache — per-rule process lists may have changed.
    {
        std::lock_guard<std::mutex> lk(g_pidCacheMtx);
        g_pidPathCache.clear();
    }
}

// ============================================================================
// Trigger evaluation
// ============================================================================

struct ClassMatchCtx {
    LPCWSTR cls;
    const std::wstring* procFilter;
    bool found;
};

static BOOL CALLBACK ClassMatchEnumProc(HWND hwnd, LPARAM lp) {
    auto& ctx = *reinterpret_cast<ClassMatchCtx*>(lp);
    if (!IsWindowVisible(hwnd)) return TRUE;
    WCHAR buf[256]{};
    if (!GetClassNameW(hwnd, buf, ARRAYSIZE(buf)) || _wcsicmp(buf, ctx.cls) != 0) {
        return TRUE;
    }
    if (ctx.procFilter && !ctx.procFilter->empty()) {
        std::wstring procPath = GetProcessPathForHwnd(hwnd, /*allowOwnProcess=*/true);
        if (!MatchesSingleProcessPattern(procPath.c_str(), *ctx.procFilter)) {
            return TRUE;
        }
    }
    g_triggerHwnds.insert(hwnd);
    ctx.found = true;
    return FALSE;
}

// EnumWindows-based; only called from ReevaluateRules when computing whether
// a window_class trigger is active, never on every individual window event.
static bool AnyVisibleWindowWithClass(const BandRule& r) {
    ClassMatchCtx ctx{ r.classNameFilter.c_str(), &r.classProcessFilter, false };
    EnumWindows(ClassMatchEnumProc, reinterpret_cast<LPARAM>(&ctx));
    return ctx.found;
}

static bool IsTriggerActive(const BandRule& r) {
    switch (r.kind) {
        case TriggerKind::Locked:      return g_sessionLocked.load(std::memory_order_relaxed);
        case TriggerKind::DisplayOff:  return g_displayOff.load(std::memory_order_relaxed);
        case TriggerKind::Screensaver: return g_screensaverActive.load(std::memory_order_relaxed);
        case TriggerKind::WindowClass: return AnyVisibleWindowWithClass(r);
        case TriggerKind::Default:     return true;
    }
    return false;
}

// Cheap per-event check: does this window's class (and optional process
// qualifier) match one of the configured window_class filters? Used only to
// decide whether an event is *worth* triggering a full re-evaluation.
static bool ClassMatchesAnyRule(HWND hwnd) {
    WCHAR buf[256]{};
    if (!GetClassNameW(hwnd, buf, ARRAYSIZE(buf))) return false;
    std::vector<std::wstring> procFilters;
    bool matchedUnqualified = false;
    {
        std::lock_guard<std::mutex> lk(g_bandRulesMtx);
        if (!g_hasWindowClassRules) return false;
        for (const auto& r : g_bandRules) {
            if (r.kind == TriggerKind::WindowClass &&
                _wcsicmp(buf, r.classNameFilter.c_str()) == 0) {
                if (r.classProcessFilter.empty()) {
                    matchedUnqualified = true;
                    break;
                }
                procFilters.push_back(r.classProcessFilter);
            }
        }
    }
    if (matchedUnqualified) return true;
    if (procFilters.empty()) return false;
    std::wstring procPath = GetProcessPathForHwnd(hwnd, /*allowOwnProcess=*/true);
    for (const auto& pf : procFilters) {
        if (MatchesSingleProcessPattern(procPath.c_str(), pf)) return true;
    }
    return false;
}

// ============================================================================
// WinEvent callback (delivered to the WinEvent thread via WINEVENT_OUTOFCONTEXT)
// ============================================================================

static void CALLBACK WinEventProc(
    HWINEVENTHOOK /*hook*/,
    DWORD         event,
    HWND          hwnd,
    LONG          idObject,
    LONG          idChild,
    DWORD         /*idEventThread*/,
    DWORD         /*dwmsEventTime*/)
{
    // Only real window events (not sub-object / accessibility events)
    if (idObject != OBJID_WINDOW || idChild != CHILDID_SELF) return;
    if (!hwnd) return;

    HWND dispatchHwnd = g_dispatchHwnd.load(std::memory_order_acquire);
    if (hwnd == dispatchHwnd) return;

    if (event == EVENT_OBJECT_DESTROY) {
        if (dispatchHwnd) KillTimer(dispatchHwnd, reinterpret_cast<UINT_PTR>(hwnd));
        { std::lock_guard<std::mutex> lk(g_origBandMtx); g_origBand.erase(hwnd); }
        const bool wasTrigger = (g_triggerHwnds.erase(hwnd) > 0);
        if ((wasTrigger || ClassMatchesAnyRule(hwnd)) && dispatchHwnd)
            PostMessage(dispatchHwnd, WM_LB_REEVALUATE, 0, 0);
        return;
    }

    if (event == EVENT_OBJECT_HIDE) {
        // Many shell flyouts (Action Center, Start menu, etc.) are hidden, not
        // destroyed, when dismissed — this is the only reliable signal that a
        // window_class: trigger just went inactive.
        const bool wasTrigger = (g_triggerHwnds.erase(hwnd) > 0);
        if ((wasTrigger || ClassMatchesAnyRule(hwnd)) && dispatchHwnd)
            PostMessage(dispatchHwnd, WM_LB_REEVALUATE, 0, 0);
        return;
    }

    if (event == EVENT_OBJECT_REORDER || event == EVENT_SYSTEM_FOREGROUND) {
        // Fast O(1) band-drift check for windows we are actively elevating.
        if (!g_GetWindowBand || g_hookDrain.IsUnloading()) return;
        DWORD expectedBand = 0;
        bool isOwnedPopup = false;
        const ULONGLONG now = GetTickCount64();
        {
            std::lock_guard<std::mutex> lk(g_origBandMtx);
            auto it = g_origBand.find(hwnd);
            if (it == g_origBand.end()) return;
            if (now - it->second.lastReassertTick < kDriftReassertCooldownMs) return;
            expectedBand = it->second.targetBand;
            isOwnedPopup = it->second.isOwnedPopup;
        }
        DWORD actualBand = 0;
        if (g_GetWindowBand(hwnd, &actualBand) && actualBand != expectedBand) {
            bool stillTracked = false;
            {
                std::lock_guard<std::mutex> lk(g_origBandMtx);
                auto it = g_origBand.find(hwnd);
                if (it != g_origBand.end() && it->second.targetBand == expectedBand) {
                    it->second.lastReassertTick = now;
                    stillTracked = true;
                }
            }
            if (stillTracked) {
                ModLog(L"[LockBand] Band drift on HWND %p (actual=%u/%s, expected=%u/%s); re-asserting",
                       hwnd, actualBand, ZbidName(actualBand),
                       expectedBand, ZbidName(expectedBand));
                EnqueuePendingBandChange(hwnd, expectedBand, /*isRestore=*/false, isOwnedPopup);
            }
        }
        return;
    }

    // Only root top-level windows from here on
    if (GetAncestor(hwnd, GA_ROOT) != hwnd)            return;
    if (GetWindowLongPtrW(hwnd, GWL_STYLE) & WS_CHILD) return;

    // We want to act once a window first becomes visible, not at raw creation
    // time — see kShowGraceMs above for why. EVENT_OBJECT_SHOW is the primary
    // trigger; EVENT_OBJECT_CREATE is only used as a fallback for windows that
    // are already WS_VISIBLE the moment they're created.
    if (event == EVENT_OBJECT_CREATE) {
        if (!(GetWindowLongPtrW(hwnd, GWL_STYLE) & WS_VISIBLE)) return;
    } else if (event != EVENT_OBJECT_SHOW) {
        return;
    }

    std::wstring clsStr = GetWindowClassNameStr(hwnd);

    if (g_logWindowClasses.load(std::memory_order_relaxed)) {
        DWORD pid = 0;
        GetWindowThreadProcessId(hwnd, &pid);
        std::wstring logProcPath = GetProcessPathForHwnd(hwnd, /*allowOwnProcess=*/true);
        LPCWSTR logBase = logProcPath.empty() ? L"<unknown>" : PathBaseName(logProcPath.c_str());
        ModLog(L"[LockBand] [class log] HWND %p PID %u (%s) class \"%s\" -> trigger \"%s!%s\"",
               hwnd, pid, logBase, clsStr.c_str(), logBase, clsStr.c_str());
    }

    if (ClassMatchesAnyRule(hwnd) && dispatchHwnd) {
        g_triggerHwnds.insert(hwnd);
        PostMessage(dispatchHwnd, WM_LB_REEVALUATE, 0, 0);
        // Don't return — this window could coincidentally also be targeted by
        // an active rule, so still run the elevation check below.
    }

    // Fast gate: if no rule's trigger is currently active, a brand-new window
    // needs no action (it was never elevated, so nothing to restore either).
    if (!g_anyTriggerActive.load(std::memory_order_acquire)) return;

    // Owned popups (menus, dropdowns, tooltips, modal sub-dialogs) of an
    // already-elevated window need immediate elevation without the 350ms grace
    // delay so they never flicker behind their own parent window.
    if (g_elevateOwnedPopups.load(std::memory_order_relaxed)) {
        DWORD ownerBand = 0;
        if (FindTrackedOwnerBand(hwnd, ownerBand)) {
            HWND rootOwner = GetRootOwner(hwnd);
            std::wstring ownerPath = rootOwner ? GetProcessPathForHwnd(rootOwner) : std::wstring{};
            std::wstring ownerCls  = rootOwner ? GetWindowClassNameStr(rootOwner) : std::wstring{};
            DWORD verifiedBand = ownerBand;
            if (ownerPath.empty() ||
                ComputeDesiredBandForWindow(ownerPath.c_str(), ownerCls.c_str(),
                                            verifiedBand, clsStr.c_str())) {
                EnqueuePendingBandChange(hwnd, verifiedBand, /*isRestore=*/false,
                                         /*isOwnedPopup=*/true);
                return;
            }
        }
    }

    // Check whether this window matches any currently-active rule.
    std::wstring procPath = GetProcessPathForHwnd(hwnd);
    if (procPath.empty()) return;
    DWORD desiredBand = 0;
    if (!ComputeDesiredBandForWindow(procPath.c_str(), clsStr.c_str(), desiredBand)) {
        return;
    }

    // Don't queue immediately — give Explorer time to finish whatever it does
    // in response to the window becoming visible (taskbar button + Alt+Tab
    // registration) before we change the band out from under it.
    if (dispatchHwnd) {
        SetTimer(dispatchHwnd, reinterpret_cast<UINT_PTR>(hwnd), kShowGraceMs, nullptr);
        ModLog(L"[LockBand] HWND %p visible, band evaluation scheduled in %u ms", hwnd, kShowGraceMs);
    }
}

// ============================================================================
// Scan + re-evaluation
// ============================================================================

struct OwnedPopupScanCtx {
    HWND         ownerHwnd;
    std::wstring ownerPath;
    std::wstring ownerCls;
    DWORD        band;
};

static BOOL CALLBACK OwnedPopupScanEnumProc(HWND hwnd, LPARAM lp) {
    auto& ctx = *reinterpret_cast<OwnedPopupScanCtx*>(lp);
    if (!hwnd || hwnd == ctx.ownerHwnd) return TRUE;
    if (GetAncestor(hwnd, GA_ROOT) != hwnd) return TRUE;
    if (GetWindowLongPtrW(hwnd, GWL_STYLE) & WS_CHILD) return TRUE;

    HWND cur = GetWindow(hwnd, GW_OWNER);
    bool owned = false;
    for (int depth = 0; depth < 16 && cur; ++depth) {
        if (cur == ctx.ownerHwnd) {
            owned = true;
            break;
        }
        HWND next = GetWindow(cur, GW_OWNER);
        if (!next || next == cur || next == hwnd) break;
        cur = next;
    }
    if (!owned) return TRUE;

    std::wstring popupCls = GetWindowClassNameStr(hwnd);
    DWORD desiredBand = ctx.band;
    if (!ComputeDesiredBandForWindow(ctx.ownerPath.c_str(), ctx.ownerCls.c_str(),
                                     desiredBand, popupCls.c_str())) {
        return TRUE;
    }
    EnqueuePendingBandChange(hwnd, desiredBand, /*isRestore=*/false, /*isOwnedPopup=*/true);
    return TRUE;
}

static void EnqueueOwnedPopupsForOwner(HWND ownerHwnd,
                                       const std::wstring& ownerPath,
                                       const std::wstring& ownerCls,
                                       DWORD band) {
    if (!g_elevateOwnedPopups.load(std::memory_order_relaxed)) return;
    OwnedPopupScanCtx ctx{ ownerHwnd, ownerPath, ownerCls, band };
    EnumWindows(OwnedPopupScanEnumProc, reinterpret_cast<LPARAM>(&ctx));
}

// Per-window enum proc: evaluates each top-level window independently
// against the current per-rule trigger cache (g_ruleTriggerActive).
// Queues a band-change or restore for every window that needs one.
static BOOL CALLBACK BandScanEnumProc(HWND hwnd, LPARAM /*lp*/) {
    if (!hwnd) return TRUE;
    if (GetAncestor(hwnd, GA_ROOT) != hwnd)            return TRUE;
    if (GetWindowLongPtrW(hwnd, GWL_STYLE) & WS_CHILD) return TRUE;

    bool isTracked = false;
    DWORD trackedOrigBand = kZbidDesktop;
    bool trackedOwnedPopup = false;
    {
        std::lock_guard<std::mutex> lk(g_origBandMtx);
        auto it = g_origBand.find(hwnd);
        if (it != g_origBand.end()) {
            isTracked = true;
            trackedOrigBand = it->second.origBand;
            trackedOwnedPopup = it->second.isOwnedPopup;
        }
    }

    const bool visible = IsWindowVisible(hwnd) != FALSE;
    if (!visible && !isTracked) return TRUE;

    std::wstring path = GetProcessPathForHwnd(hwnd);
    if (path.empty()) return TRUE;

    std::wstring cls = GetWindowClassNameStr(hwnd);

    DWORD band = kZbidDesktop;
    bool isRestore = false;
    bool isOwnedPopup = false;
    bool matched = false;
    if (visible) {
        matched = ComputeDesiredBandForWindow(path.c_str(), cls.c_str(), band);

        if (!matched && g_elevateOwnedPopups.load(std::memory_order_relaxed)) {
            HWND rootOwner = GetRootOwner(hwnd);
            if (rootOwner && IsWindow(rootOwner)) {
                std::wstring ownerPath = GetProcessPathForHwnd(rootOwner);
                if (!ownerPath.empty()) {
                    std::wstring ownerCls = GetWindowClassNameStr(rootOwner);
                    if (ComputeDesiredBandForWindow(ownerPath.c_str(), ownerCls.c_str(),
                                                    band, cls.c_str())) {
                        matched = true;
                        isOwnedPopup = true;
                    }
                }
            }
        }
    }

    if (!matched) {
        if (!isTracked) return TRUE;  // never elevated, nothing to do
        band = trackedOrigBand;
        isRestore = true;
        isOwnedPopup = trackedOwnedPopup;
    }

    EnqueuePendingBandChange(hwnd, band, isRestore, isOwnedPopup);
    return TRUE;
}

// Recomputes which rules have active triggers, updates g_ruleTriggerActive and
// g_anyTriggerActive, then sweeps already-open windows (when scanExistingWindows
// is on) or already-tracked windows (when scanExistingWindows is off) so every
// elevated window restores cleanly when triggers deactivate.
static void ReevaluateRules() {
    std::vector<BandRule> rulesSnapshot;
    {
        std::lock_guard<std::mutex> lk(g_bandRulesMtx);
        rulesSnapshot = g_bandRules;
    }

    std::vector<bool> active(rulesSnapshot.size(), false);
    bool anyActive = false;
    for (size_t i = 0; i < rulesSnapshot.size(); i++) {
        active[i] = IsTriggerActive(rulesSnapshot[i]);
        if (active[i]) anyActive = true;
    }

    {
        std::lock_guard<std::mutex> lk(g_bandRulesMtx);
        g_ruleTriggerActive = std::move(active);
    }
    g_anyTriggerActive.store(anyActive, std::memory_order_release);

    if (g_scanOnStartup.load(std::memory_order_relaxed)) {
        EnumWindows(BandScanEnumProc, 0);
    } else {
        std::vector<HWND> trackedHwnds;
        {
            std::lock_guard<std::mutex> lk(g_origBandMtx);
            trackedHwnds.reserve(g_origBand.size());
            for (const auto& kv : g_origBand) {
                trackedHwnds.push_back(kv.first);
            }
        }
        for (HWND h : trackedHwnds) {
            if (IsWindow(h)) {
                BandScanEnumProc(h, 0);
            } else {
                std::lock_guard<std::mutex> lk(g_origBandMtx);
                g_origBand.erase(h);
            }
        }
    }
}

static DWORD WINAPI IAMTriggerThreadProc(LPVOID);

static void TryStartIAMTriggerThread(const wchar_t* reason) {
    if (!g_hooksApplied.load(std::memory_order_acquire) ||
        g_iamKeyCaptured.load(std::memory_order_acquire) ||
        g_hookDrain.IsUnloading()) {
        return;
    }
    std::lock_guard<std::mutex> lk(g_iamTriggerMtx);
    if (g_iamTriggerThread &&
        WaitForSingleObject(g_iamTriggerThread, 0) == WAIT_OBJECT_0) {
        CloseHandle(g_iamTriggerThread);
        g_iamTriggerThread = nullptr;
    }
    if (!g_iamTriggerThread &&
        !g_iamKeyCaptured.load(std::memory_order_acquire) &&
        !g_hookDrain.IsUnloading()) {
        g_iamTriggerThread = CreateThread(nullptr, 0, IAMTriggerThreadProc, nullptr, 0, nullptr);
        if (g_iamTriggerThread) {
            ModLog(L"[LockBand] Spawned IAM trigger thread (%ls)", reason);
        } else {
            ModLog(L"[LockBand] CreateThread(IAMTrigger) failed: %u", GetLastError());
        }
    }
}

static LRESULT CALLBACK DispatchWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_LB_REEVALUATE) {
        ReevaluateRules();
        return 0;
    }

    if (msg == WM_LB_FLUSH_PENDING) {
        FlushPendingBandChangesProactively();
        return 0;
    }

    if (msg == WM_LB_SETTINGS_CHANGED) {
        // wp == 1: new settings. Rebuild the rules here, on the thread that
        // reads them, instead of on Windhawk's thread while this one iterates.
        if (wp == 1) {
            LoadSettings();
            size_t ruleCount = 0;
            {
                std::lock_guard<std::mutex> lk(g_bandRulesMtx);
                ruleCount = g_bandRules.size();
            }
            ModLog(L"[LockBand] Settings reloaded. %lu band rule(s)", static_cast<unsigned long>(ruleCount));
        }

        // (Re-)register the display-off watcher if a rule now needs it.
        if (g_hasDisplayOffRule.load(std::memory_order_relaxed) && !g_powerNotifyHandle) {
            g_powerNotifyHandle = RegisterPowerSettingNotification(
                hwnd, &kGuidConsoleDisplayState, DEVICE_NOTIFY_WINDOW_HANDLE);
            if (!g_powerNotifyHandle)
                ModLog(L"[LockBand] RegisterPowerSettingNotification failed: %u", GetLastError());
        } else if (!g_hasDisplayOffRule.load(std::memory_order_relaxed) && g_powerNotifyHandle) {
            UnregisterPowerSettingNotification(g_powerNotifyHandle);
            g_powerNotifyHandle = nullptr;
            g_displayOff.store(false, std::memory_order_relaxed);
        }

        // (Re-)start the screensaver poll if a rule now needs it.
        if (g_hasScreensaverRule.load(std::memory_order_relaxed) && !g_screensaverTimerActive) {
            SetTimer(hwnd, kScreensaverPollTimerId, 1500, nullptr);
            g_screensaverTimerActive = true;
        } else if (!g_hasScreensaverRule.load(std::memory_order_relaxed) && g_screensaverTimerActive) {
            KillTimer(hwnd, kScreensaverPollTimerId);
            g_screensaverTimerActive = false;
            g_screensaverActive.store(false, std::memory_order_relaxed);
        }

        bool hasActiveProcessRules = false;
        {
            std::lock_guard<std::mutex> lk(g_bandRulesMtx);
            for (const auto& r : g_bandRules) {
                if (!r.processPatterns.empty()) {
                    hasActiveProcessRules = true;
                    break;
                }
            }
        }
        if (hasActiveProcessRules) {
            TryStartIAMTriggerThread(L"process rules became active");
        }

        ReevaluateRules();
        return 0;
    }

    if (msg == WM_WTSSESSION_CHANGE) {
        if (wp == WTS_SESSION_LOCK) {
            g_sessionLocked.store(true, std::memory_order_relaxed);
            ModLog(L"[LockBand] Session locked");
            ReevaluateRules();
        } else if (wp == WTS_SESSION_UNLOCK) {
            g_sessionLocked.store(false, std::memory_order_relaxed);
            ModLog(L"[LockBand] Session unlocked");
            ReevaluateRules();
        } else if (wp == WTS_CONSOLE_CONNECT || wp == WTS_REMOTE_CONNECT) {
            ModLog(L"[LockBand] Session connected (%u); re-evaluating rules",
                   static_cast<unsigned int>(wp));
            ReevaluateRules();
        }
        return 0;
    }

    if (msg == WM_POWERBROADCAST) {
        if (wp == PBT_POWERSETTINGCHANGE) {
            auto* setting = reinterpret_cast<POWERBROADCAST_SETTING*>(lp);
            if (setting && memcmp(&setting->PowerSetting, &kGuidConsoleDisplayState, sizeof(GUID)) == 0
                && setting->DataLength >= sizeof(DWORD)) {
                DWORD state = *reinterpret_cast<const DWORD*>(setting->Data);
                bool  isOff = (state == 0);  // 0=off, 1=on, 2=dimmed (treated as on)
                if (isOff != g_displayOff.exchange(isOff, std::memory_order_acq_rel)) {
                    ModLog(L"[LockBand] Display %s", isOff ? L"off" : L"on");
                    ReevaluateRules();
                }
            }
        }
        return TRUE;
    }

    if (msg == WM_TIMER) {
        if (wp == kScreensaverPollTimerId) {
            BOOL running = FALSE;
            SystemParametersInfoW(SPI_GETSCREENSAVERRUNNING, 0, &running, 0);
            bool isOn = !!running;
            if (isOn != g_screensaverActive.exchange(isOn, std::memory_order_acq_rel)) {
                ModLog(L"[LockBand] Screensaver %s", isOn ? L"started" : L"stopped");
                ReevaluateRules();
            }
            return 0;
        }

        // Otherwise this is a per-window grace-period timer; wp is the HWND
        // we scheduled it for in WinEventProc (timer id == HWND value).
        KillTimer(hwnd, wp);
        HWND target = reinterpret_cast<HWND>(wp);
        if (!IsWindow(target) || !IsWindowVisible(target)) return 0;
        if (GetAncestor(target, GA_ROOT) != target)        return 0;
        if (GetWindowLongPtrW(target, GWL_STYLE) & WS_CHILD) return 0;
        if (!g_anyTriggerActive.load(std::memory_order_acquire)) return 0;

        std::wstring path = GetProcessPathForHwnd(target);
        if (path.empty()) return 0;
        std::wstring cls = GetWindowClassNameStr(target);

        DWORD band = kZbidDesktop;
        if (ComputeDesiredBandForWindow(path.c_str(), cls.c_str(), band)) {
            EnqueuePendingBandChange(target, band, /*isRestore=*/false, /*isOwnedPopup=*/false);
            EnqueueOwnedPopupsForOwner(target, path, cls, band);
            ModLog(L"[LockBand] Grace period elapsed, queued HWND %p for band %u (%s)",
                   target, band, ZbidName(band));
        }
        return 0;
    }

    return DefWindowProcW(hwnd, msg, wp, lp);
}

// ============================================================================
// WinEvent thread
// ============================================================================

static bool QueryInitialSessionLockedState() {
    // Local layout prefix for WTSINFOEXW / WTSINFOEX_LEVEL1_W because
    // MinGW-w64 wtsapi32.h omits WTSSessionInfoEx (25) and WTS_SESSIONSTATE_LOCK (0).
    constexpr WTS_INFO_CLASS kWtsSessionInfoEx = static_cast<WTS_INFO_CLASS>(25);
    constexpr LONG kWtsSessionStateLock = 0;
    struct WtsInfoExLevel1Header {
        DWORD level;
        DWORD reservedPad;  // 4-byte alignment padding before 8-byte-aligned WTSINFOEX_LEVEL1_W
        ULONG sessionId;
        WTS_CONNECTSTATE_CLASS sessionState;
        LONG sessionFlags;
    };
    static_assert(offsetof(WtsInfoExLevel1Header, sessionFlags) == 16,
                  "WTSINFOEX_LEVEL1_W.SessionFlags must be at offset 16");

    LPWSTR buf = nullptr;
    DWORD bytes = 0;
    if (!WTSQuerySessionInformationW(
            WTS_CURRENT_SERVER_HANDLE,
            WTS_CURRENT_SESSION,
            kWtsSessionInfoEx,
            &buf,
            &bytes) ||
        !buf) {
        return false;
    }
    bool locked = false;
    if (bytes >= sizeof(WtsInfoExLevel1Header)) {
        const auto* infoEx = reinterpret_cast<const WtsInfoExLevel1Header*>(buf);
        if (infoEx->level == 1) {
            locked = (infoEx->sessionFlags == kWtsSessionStateLock);
        }
    }
    WTSFreeMemory(buf);
    return locked;
}

static HINSTANCE GetModInstance() {
    HMODULE mod = nullptr;
    GetModuleHandleExW(
        GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
            GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(&GetModInstance), &mod);
    return mod ? mod : GetModuleHandleW(nullptr);
}

static DWORD WINAPI WinEventThreadProc(LPVOID) {
    HINSTANCE modInst = GetModInstance();
    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof(wc);
    wc.lpfnWndProc   = DispatchWndProc;
    wc.hInstance     = modInst;
    wc.lpszClassName = kDispatchWndClass;
    ATOM clsAtom = RegisterClassExW(&wc);
    if (!clsAtom && GetLastError() == ERROR_CLASS_ALREADY_EXISTS) {
        WNDCLASSEXW existing{};
        existing.cbSize = sizeof(existing);
        if (GetClassInfoExW(modInst, kDispatchWndClass, &existing) &&
            existing.lpfnWndProc == DispatchWndProc) {
            UnregisterClassW(kDispatchWndClass, modInst);
            clsAtom = RegisterClassExW(&wc);
        }
    }

    HWND dispatchHwnd = clsAtom
        ? CreateWindowExW(
              0, kDispatchWndClass, nullptr, 0,
              0, 0, 0, 0,
              HWND_MESSAGE, nullptr, modInst, nullptr)
        : nullptr;
    g_dispatchHwnd.store(dispatchHwnd, std::memory_order_release);

    if (!dispatchHwnd) {
        ModLog(L"[LockBand] Dispatch window creation failed: %u", GetLastError());
    } else if (WTSRegisterSessionNotification(dispatchHwnd, NOTIFY_FOR_THIS_SESSION)) {
        g_sessionNotifyAvailable.store(true, std::memory_order_relaxed);
        const bool initiallyLocked = QueryInitialSessionLockedState();
        g_sessionLocked.store(initiallyLocked, std::memory_order_relaxed);
        if (initiallyLocked) {
            ModLog(L"[LockBand] Initial session state: locked");
        }
    } else {
        // Not fatal — the `locked` trigger just never activates in this case;
        // every other trigger type is unaffected.
        ModLog(L"[LockBand] WTSRegisterSessionNotification failed: %u", GetLastError());
    }

    // Apply whatever settings were already loaded by Wh_ModInit: registers the
    // display-off watcher / screensaver poll if needed, and runs the first
    // rule evaluation (queued band changes wait harmlessly in g_pendingQueue
    // until the IAM key is captured, whenever that happens relative to this).
    if (dispatchHwnd) {
        SendMessageW(dispatchHwnd, WM_LB_SETTINGS_CHANGED, 0, 0);
    }

    // Install a global out-of-context WinEvent hook covering EVENT_OBJECT_CREATE
    // through EVENT_OBJECT_HIDE (also picks up DESTROY and SHOW in between,
    // since WinEvent hooks are registered as a contiguous ID range). HIDE
    // matters because many shell flyouts are hidden, not destroyed, when
    // dismissed. WinEventProc filters by the actual event id.
    // WINEVENT_OUTOFCONTEXT: events are posted to this thread's message queue
    //   and delivered through GetMessage / PeekMessage.
    // Do NOT pass WINEVENT_SKIPOWNPROCESS so explorer.exe!ClassName triggers
    // and [class log] still observe shell windows owned by explorer.exe.
    g_wineventHook = SetWinEventHook(
        EVENT_OBJECT_CREATE, EVENT_OBJECT_REORDER,
        nullptr, WinEventProc,
        0, 0,
        WINEVENT_OUTOFCONTEXT);

    if (g_wineventHook) {
        ModLog(L"[LockBand] WinEvent hook installed (TID %u)", GetCurrentThreadId());
    } else {
        ModLog(L"[LockBand] SetWinEventHook(OBJECT) failed: %u", GetLastError());
    }

    g_foregroundHook = SetWinEventHook(
        EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND,
        nullptr, WinEventProc,
        0, 0,
        WINEVENT_OUTOFCONTEXT);
    if (!g_foregroundHook) {
        ModLog(L"[LockBand] SetWinEventHook(FOREGROUND) failed: %u", GetLastError());
    }

    SetEvent(g_threadReadyEvt);

    // ---- Message loop ----
    HANDLE stopHandles[] = { g_stopEvent };
    for (;;) {
        DWORD wait = MsgWaitForMultipleObjectsEx(
            ARRAYSIZE(stopHandles), stopHandles,
            INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);

        if (wait == WAIT_OBJECT_0) {
            break;
        }

        if (wait == WAIT_OBJECT_0 + ARRAYSIZE(stopHandles)) {
            MSG msg;
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
                if (msg.message == WM_QUIT) goto thread_exit;
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
    }

thread_exit:
    if (g_foregroundHook) {
        UnhookWinEvent(g_foregroundHook);
        g_foregroundHook = nullptr;
    }
    if (g_wineventHook) {
        UnhookWinEvent(g_wineventHook);
        g_wineventHook = nullptr;
    }
    if (g_powerNotifyHandle) {
        UnregisterPowerSettingNotification(g_powerNotifyHandle);
        g_powerNotifyHandle = nullptr;
    }
    if (HWND hwndToDestroy = g_dispatchHwnd.exchange(nullptr, std::memory_order_acq_rel)) {
        WTSUnRegisterSessionNotification(hwndToDestroy);
        DestroyWindow(hwndToDestroy);
    }
    if (clsAtom) {
        UnregisterClassW(kDispatchWndClass, modInst);
    }
    ModLog(L"[LockBand] WinEvent thread exited");
    return 0;
}

// ============================================================================
// IAM key acquisition trigger thread
//
// The SetForegroundWindow focus-cycle trick only works when called from an
// *external* process; from within explorer.exe an internal focus change does
// not drive twinui.pcshell.dll through its band-management code path.
//
// Instead we use SendInput to briefly open and close the Start menu.  Opening
// the Start menu causes twinui to move Shell_TrayWnd from ZBID_DESKTOP to
// ZBID_IMMERSIVE_MOGO, which requires a call to NtUserEnableIAMAccess — the
// exact call our hook intercepts to capture the key.  We then immediately send
// Escape to close it again.  The whole sequence is fast enough to be barely
// perceptible and only happens once per mod load.
// ============================================================================

static bool AreUserModifiersHeld() {
    return (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0 ||
           (GetAsyncKeyState(VK_MENU)    & 0x8000) != 0 ||
           (GetAsyncKeyState(VK_SHIFT)   & 0x8000) != 0 ||
           (GetAsyncKeyState(VK_LWIN)    & 0x8000) != 0 ||
           (GetAsyncKeyState(VK_RWIN)    & 0x8000) != 0;
}

static bool IsForegroundFullscreenOrDialog() {
    HWND fg = GetForegroundWindow();
    if (!fg || !IsWindow(fg)) return false;

    WCHAR cls[64]{};
    if (GetClassNameW(fg, cls, ARRAYSIZE(cls)) > 0) {
        if (wcscmp(cls, L"#32770") == 0) {
            return true;
        }
        if (wcscmp(cls, L"Progman") == 0 ||
            wcscmp(cls, L"WorkerW") == 0 ||
            wcscmp(cls, L"Shell_TrayWnd") == 0) {
            return false;
        }
    }

    const LONG_PTR exStyle = GetWindowLongPtrW(fg, GWL_EXSTYLE);
    if (exStyle & WS_EX_DLGMODALFRAME) {
        return true;
    }

    HMONITOR mon = MonitorFromWindow(fg, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    RECT rc{};
    if (mon && GetMonitorInfoW(mon, &mi) && GetWindowRect(fg, &rc)) {
        if (rc.left <= mi.rcMonitor.left &&
            rc.top <= mi.rcMonitor.top &&
            rc.right >= mi.rcMonitor.right &&
            rc.bottom >= mi.rcMonitor.bottom) {
            return true;
        }
    }
    return false;
}

static bool CurrentProcessOwnsShellTray();

static DWORD WINAPI IAMTriggerThreadProc(LPVOID) {
    // Wait for twinui.pcshell.dll and our own Shell_TrayWnd to come up (e.g.
    // during logon or Explorer restart) before attempting synthetic capture.
    for (int waitShell = 0; waitShell < 60; ++waitShell) {
        if (g_iamKeyCaptured.load(std::memory_order_acquire)) return 0;
        if (GetModuleHandleW(L"twinui.pcshell.dll") && CurrentProcessOwnsShellTray()) {
            break;
        }
        if (WaitForSingleObject(g_stopEvent, 500) == WAIT_OBJECT_0) return 0;
    }

    if (WaitForSingleObject(g_stopEvent, 1500) == WAIT_OBJECT_0) return 0;
    if (g_iamKeyCaptured.load(std::memory_order_acquire))        return 0;
    if (!GetModuleHandleW(L"twinui.pcshell.dll") || !CurrentProcessOwnsShellTray()) {
        return 0;
    }

    // Defer synthetic Start-key injection while user modifiers are held or the
    // foreground window is a fullscreen app/dialog so we don't disrupt input.
    constexpr int kMaxSafeWaitAttempts = 10;
    for (int attempt = 0; attempt < kMaxSafeWaitAttempts; ++attempt) {
        if (g_iamKeyCaptured.load(std::memory_order_acquire)) return 0;
        if (!AreUserModifiersHeld() && !IsForegroundFullscreenOrDialog()) {
            break;
        }
        if (attempt + 1 == kMaxSafeWaitAttempts) {
            ModLog(L"[LockBand] Skipping synthetic IAM trigger (modifiers held or fullscreen/dialog active); waiting for natural capture");
            return 0;
        }
        if (WaitForSingleObject(g_stopEvent, 1000) == WAIT_OBJECT_0) return 0;
    }

    if (g_iamKeyCaptured.load(std::memory_order_acquire)) return 0;

    ModLog(L"[LockBand] Triggering IAM key capture via Start menu open");

    INPUT open[2]{};
    open[0].type       = INPUT_KEYBOARD;
    open[0].ki.wVk     = VK_LWIN;
    open[1].type       = INPUT_KEYBOARD;
    open[1].ki.wVk     = VK_LWIN;
    open[1].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(ARRAYSIZE(open), open, sizeof(INPUT));

    for (int i = 0; i < 12; ++i) {
        if (WaitForSingleObject(g_stopEvent, 50) == WAIT_OBJECT_0) break;
        if (g_iamKeyCaptured.load(std::memory_order_acquire))      break;
    }

    if (!AreUserModifiersHeld()) {
        INPUT close[2]{};
        close[0].type       = INPUT_KEYBOARD;
        close[0].ki.wVk     = VK_ESCAPE;
        close[1].type       = INPUT_KEYBOARD;
        close[1].ki.wVk     = VK_ESCAPE;
        close[1].ki.dwFlags = KEYEVENTF_KEYUP;
        SendInput(ARRAYSIZE(close), close, sizeof(INPUT));
    }

    return 0;
}

// ============================================================================
// NtUserEnableIAMAccess hook
//
// Two jobs:
//
//  1. KEY CAPTURE — steal the session-wide IAM key on the first non-zero call
//     (from twinui.pcshell.dll) and store it. (Picking up already-pending band
//     changes doesn't need a separate trigger here — Job 2 below drains the
//     queue on every enable=TRUE call regardless, including this first one.)
//
//  2. PIGGYBACK DRAIN — on every enable=TRUE call, drain the pending queue
//     *inline* while IAM is already active on this thread. We call
//     SetWindowBand directly here without our own NtUserEnableIAMAccess
//     wrapper because IAM is already enabled for this thread by the original
//     call we just forwarded.
// ============================================================================

static void ApplyPendingBandChanges(const std::deque<PendingBandChange>& local,
                                    const wchar_t* tag) {
    for (const auto& item : local) {
        HWND h = item.hwnd;
        if (!IsWindow(h)) {
            std::lock_guard<std::mutex> lk(g_origBandMtx);
            g_origBand.erase(h);
            continue;
        }
        if (GetAncestor(h, GA_ROOT) != h)               continue;
        if (GetWindowLongPtrW(h, GWL_STYLE) & WS_CHILD) continue;
        DWORD pid = 0;
        GetWindowThreadProcessId(h, &pid);
        if (!pid || pid == GetCurrentProcessId())        continue;

        DWORD preBand = 0;
        bool  hasPre  = g_GetWindowBand && !!g_GetWindowBand(h, &preBand);

        if (hasPre && preBand == item.band) {
            ModLog(L"[LockBand] %ls: HWND %p already at band %u (%s), skipping",
                   tag, h, preBand, ZbidName(preBand));
            std::lock_guard<std::mutex> lk(g_origBandMtx);
            if (item.isRestore) {
                g_origBand.erase(h);
            } else {
                auto it = g_origBand.find(h);
                if (it != g_origBand.end()) {
                    it->second.targetBand = item.band;
                    it->second.lastReassertTick = GetTickCount64();
                    if (!item.isOwnedPopup) {
                        it->second.isOwnedPopup = false;
                    }
                }
            }
            continue;
        }

        if (g_SetWindowBand && g_SetWindowBand(h, nullptr, item.band)) {
            DWORD postBand = 0;
            bool  hasPost  = g_GetWindowBand && !!g_GetWindowBand(h, &postBand);
            bool  ok       = !hasPost || postBand == item.band;

            if (ok) {
                ModLog(L"[LockBand] %ls: HWND %p (PID %u) band %u(%s) -> %u(%s) OK (%s)",
                       tag, h, pid,
                       hasPre ? preBand : 0, ZbidName(hasPre ? preBand : 0),
                       item.band, ZbidName(item.band),
                       item.isRestore ? L"restore" : L"apply rule");

                std::lock_guard<std::mutex> lk(g_origBandMtx);
                if (item.isRestore) {
                    g_origBand.erase(h);
                } else {
                    // Preserve the TRUE pre-any-rule baseline even when a
                    // window moves between two different rule-driven bands
                    // without going back through "no rule active" in between.
                    auto it = g_origBand.find(h);
                    if (it == g_origBand.end()) {
                        TrackedBandInfo info{};
                        info.origBand = hasPre ? preBand : kZbidDesktop;
                        info.targetBand = item.band;
                        info.lastReassertTick = GetTickCount64();
                        info.isOwnedPopup = item.isOwnedPopup;
                        g_origBand.emplace(h, info);
                    } else {
                        it->second.targetBand = item.band;
                        it->second.lastReassertTick = GetTickCount64();
                        if (!item.isOwnedPopup) {
                            it->second.isOwnedPopup = false;
                        }
                    }
                }
            } else {
                ModLog(L"[LockBand] %ls: HWND %p (PID %u) SetWindowBand "
                       L"returned TRUE but GetWindowBand shows %u (%s), expected %u (%s) "
                       L"— change may not have taken effect",
                       tag, h, pid, postBand, ZbidName(postBand),
                       item.band, ZbidName(item.band));
            }
        } else {
            ModLog(L"[LockBand] %ls: SetWindowBand(%p, band %u/%s) failed: err %u "
                   L"(pre-band was %u/%s)",
                   tag, h, item.band, ZbidName(item.band), GetLastError(),
                   hasPre ? preBand : 0, ZbidName(hasPre ? preBand : 0));
        }
    }
}

static void FlushPendingBandChangesProactively() {
    if (g_hookDrain.IsUnloading() ||
        !g_iamKeyCaptured.load(std::memory_order_acquire) ||
        !g_NtUserEnableIAMAccess_Orig || !g_SetWindowBand) {
        return;
    }

    const ULONG64 key = g_iamKey.load(std::memory_order_acquire);
    if (key == 0) {
        return;
    }

    std::lock_guard<std::mutex> iamLk(g_iamAccessMtx);

    std::deque<PendingBandChange> local;
    {
        std::lock_guard<std::mutex> lk(g_pendingMtx);
        if (g_pendingQueue.empty()) {
            return;
        }
        local.swap(g_pendingQueue);
    }

    // If Explorer already has IAM access enabled on this thread, reuse it
    // without calling EnableIAMAccess(key, FALSE) out from under Explorer.
    const bool alreadyEnabledOnThread = (g_threadIamEnableDepth > 0);
    if (alreadyEnabledOnThread) {
        ApplyPendingBandChanges(local, L"Proactive");
    } else if (g_NtUserEnableIAMAccess_Orig(key, TRUE)) {
        ApplyPendingBandChanges(local, L"Proactive");
        g_NtUserEnableIAMAccess_Orig(key, FALSE);
    } else {
        // Re-enqueue so the next piggyback IAM call can still apply them.
        std::lock_guard<std::mutex> lk(g_pendingMtx);
        for (const auto& item : local) {
            if (g_pendingQueue.size() >= kMaxPendingQueueSize) {
                g_pendingQueue.pop_front();
            }
            g_pendingQueue.push_back(item);
        }
    }
}

static BOOL WINAPI NtUserAcquireIAMKey_Hook(ULONG64* pKey) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    BOOL result = g_NtUserAcquireIAMKey_Orig(pKey);
    if (!g_hookDrain.IsUnloading() && result && pKey && *pKey != 0) {
        if (!g_iamKeyCaptured.load(std::memory_order_relaxed)) {
            g_iamKey.store(*pKey, std::memory_order_release);
            g_iamKeyCaptured.store(true, std::memory_order_release);
            ModLog(L"[LockBand] IAM key captured silently via NtUserAcquireIAMKey on TID %u",
                   GetCurrentThreadId());
            HWND dispatchHwnd = g_dispatchHwnd.load(std::memory_order_acquire);
            if (dispatchHwnd) {
                PostMessageW(dispatchHwnd, WM_LB_FLUSH_PENDING, 0, 0);
            }
        }
    }
    return result;
}

static BOOL WINAPI NtUserEnableIAMAccess_Hook(ULONG64 key, BOOL enable) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    BOOL result = g_NtUserEnableIAMAccess_Orig(key, enable);
    if (result) {
        if (enable) {
            ++g_threadIamEnableDepth;
        } else if (g_threadIamEnableDepth > 0) {
            --g_threadIamEnableDepth;
        }
    }
    if (g_hookDrain.IsUnloading()) {
        return result;
    }

    if (key != 0 && enable && result) {
        if (!g_iamKeyCaptured.load(std::memory_order_relaxed)) {
            g_iamKey.store(key, std::memory_order_release);
            g_iamKeyCaptured.store(true, std::memory_order_release);
            ModLog(L"[LockBand] IAM key captured on TID %u", GetCurrentThreadId());
        }

        std::deque<PendingBandChange> local;
        {
            std::lock_guard<std::mutex> lk(g_pendingMtx);
            if (!g_pendingQueue.empty())
                local.swap(g_pendingQueue);
        }

        if (!local.empty()) {
            ApplyPendingBandChanges(local, L"Piggyback");
        }
    }

    return result;
}

// Named CALLBACK helpers for EnumWindows (lambdas can't convert to __stdcall).
struct FindShellTrayCtx { DWORD pid; bool found; };
static BOOL CALLBACK FindShellTrayProc(HWND hwnd, LPARAM lp) {
    auto& c = *reinterpret_cast<FindShellTrayCtx*>(lp);
    WCHAR cls[32]{};
    GetClassNameW(hwnd, cls, ARRAYSIZE(cls));
    if (wcscmp(cls, L"Shell_TrayWnd") != 0) return TRUE;
    DWORD pid = 0; GetWindowThreadProcessId(hwnd, &pid);
    if (pid == c.pid) { c.found = true; return FALSE; }
    return TRUE;
}

// ============================================================================
// Optional CreateWindowInBand / CreateWindowInBandEx override
// (merged from local@window-band-preference)
// ============================================================================

namespace CreateInBandOverride {

using CreateWindowInBand_t = HWND(WINAPI*)(DWORD dwExStyle,
                                           LPCWSTR lpClassName,
                                           LPCWSTR lpWindowName,
                                           DWORD dwStyle,
                                           int X,
                                           int Y,
                                           int nWidth,
                                           int nHeight,
                                           HWND hWndParent,
                                           HMENU hMenu,
                                           HINSTANCE hInstance,
                                           PVOID lpParam,
                                           DWORD dwBand);

using CreateWindowInBandEx_t = HWND(WINAPI*)(DWORD dwExStyle,
                                             LPCWSTR lpClassName,
                                             LPCWSTR lpWindowName,
                                             DWORD dwStyle,
                                             int X,
                                             int Y,
                                             int nWidth,
                                             int nHeight,
                                             HWND hWndParent,
                                             HMENU hMenu,
                                             HINSTANCE hInstance,
                                             PVOID lpParam,
                                             DWORD dwBand,
                                             DWORD dwTypeFlags);

static CreateWindowInBand_t g_CreateWindowInBand_Original = nullptr;
static CreateWindowInBandEx_t g_CreateWindowInBandEx_Original = nullptr;
static std::atomic<int> g_preferredBand{-1};
static std::atomic<unsigned int> g_loggedFallbackCount{0};
static HMODULE g_loadedUser32 = nullptr;
static bool g_hooksInstalled = false;

static int ParsePreferredBand(PCWSTR value) {
    if (!value || _wcsicmp(value, L"passThrough") == 0) {
        return -1;
    }

    struct BandOption {
        PCWSTR key;
        int value;
    };

    static constexpr BandOption kBandOptions[] = {
        {L"default", 0},
        {L"desktop", 1},
        {L"uiAccess", 2},
        {L"immersiveIhm", 3},
        {L"immersiveNotification", 4},
        {L"immersiveAppChrome", 5},
        {L"immersiveMogo", 6},
        {L"immersiveEdgy", 7},
        {L"immersiveInactiveMobody", 8},
        {L"immersiveInactiveDock", 9},
        {L"immersiveActiveMobody", 10},
        {L"immersiveActiveDock", 11},
        {L"immersiveBackground", 12},
        {L"immersiveSearch", 13},
        {L"genuineWindows", 14},
        {L"immersiveRestricted", 15},
        {L"systemTools", 16},
        {L"lock", 17},
        {L"aboveLockUx", 18},
    };

    for (const BandOption& option : kBandOptions) {
        if (_wcsicmp(value, option.key) == 0) {
            return option.value;
        }
    }

    ModLog(L"[LockBand/CreateInBand] Unknown createInBandPreferredBand '%s'; passing through.",
           value);
    return -1;
}

static void LoadSettings(bool stillTargeted) {
    if (!stillTargeted) {
        g_preferredBand.store(-1, std::memory_order_release);
        ModLog(L"[LockBand/CreateInBand] Process removed from target list; passing through.");
        return;
    }

    PCWSTR value = Wh_GetStringSetting(L"createInBandPreferredBand");
    const int preferredBand = ParsePreferredBand(value);
    if (value) {
        Wh_FreeStringSetting(value);
    }

    g_preferredBand.store(preferredBand, std::memory_order_release);
    ModLog(L"[LockBand/CreateInBand] Preferred ZBID loaded: %d (%s)",
           preferredBand,
           preferredBand < 0 ? L"pass through" : L"override enabled");
}

static std::wstring CurrentProcessFullPath() {
    std::wstring path(MAX_PATH, L'\0');
    for (;;) {
        const DWORD length =
            GetModuleFileNameW(nullptr, path.data(),
                               static_cast<DWORD>(path.size()));
        if (!length) {
            return {};
        }
        if (length < path.size()) {
            path.resize(length);
            break;
        }
        if (path.size() >= 32768) {
            return {};
        }
        path.resize(path.size() * 2);
    }
    return path;
}

// Case-insensitive match on executable name or full path (wildcards * and ?
// and %ENVIRONMENT_VARIABLES% supported). Stops only after several consecutive
// blank rows so entries below the default blank row are still read.
static bool IsCurrentProcessTargeted(PCWSTR processPath) {
    if (!processPath || !*processPath) {
        return false;
    }

    constexpr int kBlankRowsEndingList = 8;
    std::vector<std::wstring> patterns;
    int blankRows = 0;
    for (int index = 0; index < 256; ++index) {
        PCWSTR entry = Wh_GetStringSetting(L"createInBandTargetProcesses[%d]", index);
        const bool blank = !entry || !*entry;
        blankRows = blank ? blankRows + 1 : 0;
        const bool listEnded = blankRows >= kBlankRowsEndingList;

        if (!blank) {
            std::wstring norm = NormalizePattern(entry);
            if (!norm.empty()) {
                patterns.push_back(std::move(norm));
            }
        }

        if (entry) {
            Wh_FreeStringSetting(entry);
        }
        if (listEnded) {
            break;
        }
    }

    return IsProcessPathInPatterns(processPath, patterns);
}

static bool IsWindowBandPrivilegedHost(PCWSTR processName) {
    static constexpr PCWSTR kHosts[] = {
        L"explorer.exe",
        L"ShellExperienceHost.exe",
        L"StartMenuExperienceHost.exe",
        L"SearchHost.exe",
        L"SearchApp.exe",
        L"TextInputHost.exe",
        L"LockApp.exe",
        L"LogonUI.exe",
        L"dwm.exe",
    };

    for (PCWSTR host : kHosts) {
        if (_wcsicmp(processName, host) == 0) {
            return true;
        }
    }
    return false;
}

static bool IsBandRefusal(DWORD error) {
    return error == ERROR_ACCESS_DENIED || error == ERROR_INVALID_PARAMETER;
}

static void LogFallback(DWORD preferredBand,
                        DWORD originalBand,
                        DWORD error,
                        PCWSTR apiName) {
    if (g_loggedFallbackCount.fetch_add(1, std::memory_order_relaxed) < 5) {
        ModLog(L"[LockBand/CreateInBand] %s rejected preferred ZBID %u (error %u); retrying original ZBID %u.",
               apiName,
               preferredBand,
               error,
               originalBand);
    }
}

HWND WINAPI CreateWindowInBand_Hook(DWORD dwExStyle,
                                    LPCWSTR lpClassName,
                                    LPCWSTR lpWindowName,
                                    DWORD dwStyle,
                                    int X,
                                    int Y,
                                    int nWidth,
                                    int nHeight,
                                    HWND hWndParent,
                                    HMENU hMenu,
                                    HINSTANCE hInstance,
                                    PVOID lpParam,
                                    DWORD dwBand) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    const int preferredBand = g_preferredBand.load(std::memory_order_acquire);
    if (!g_CreateWindowInBand_Original ||
        g_hookDrain.IsUnloading() || preferredBand < 0 ||
        static_cast<DWORD>(preferredBand) == dwBand) {
        return g_CreateWindowInBand_Original
                   ? g_CreateWindowInBand_Original(
                         dwExStyle, lpClassName, lpWindowName, dwStyle, X, Y,
                         nWidth, nHeight, hWndParent, hMenu, hInstance, lpParam,
                         dwBand)
                   : nullptr;
    }

    DWORD effectiveExStyle = dwExStyle;
    if (static_cast<DWORD>(preferredBand) >= kZbidUiAccess &&
        !(dwStyle & WS_CHILD) && hWndParent != HWND_MESSAGE) {
        effectiveExStyle |= WS_EX_TOPMOST;
    }

    HWND window = g_CreateWindowInBand_Original(
        effectiveExStyle, lpClassName, lpWindowName, dwStyle, X, Y, nWidth, nHeight,
        hWndParent, hMenu, hInstance, lpParam,
        static_cast<DWORD>(preferredBand));
    if (window) {
        return window;
    }

    const DWORD preferredError = GetLastError();
    if (!IsBandRefusal(preferredError)) {
        SetLastError(preferredError);
        return nullptr;
    }

    LogFallback(static_cast<DWORD>(preferredBand), dwBand, preferredError,
                L"CreateWindowInBand");
    return g_CreateWindowInBand_Original(
        dwExStyle, lpClassName, lpWindowName, dwStyle, X, Y, nWidth, nHeight,
        hWndParent, hMenu, hInstance, lpParam, dwBand);
}

HWND WINAPI CreateWindowInBandEx_Hook(DWORD dwExStyle,
                                      LPCWSTR lpClassName,
                                      LPCWSTR lpWindowName,
                                      DWORD dwStyle,
                                      int X,
                                      int Y,
                                      int nWidth,
                                      int nHeight,
                                      HWND hWndParent,
                                      HMENU hMenu,
                                      HINSTANCE hInstance,
                                      PVOID lpParam,
                                      DWORD dwBand,
                                      DWORD dwTypeFlags) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    const int preferredBand = g_preferredBand.load(std::memory_order_acquire);
    if (!g_CreateWindowInBandEx_Original ||
        g_hookDrain.IsUnloading() || preferredBand < 0 ||
        static_cast<DWORD>(preferredBand) == dwBand) {
        return g_CreateWindowInBandEx_Original
                   ? g_CreateWindowInBandEx_Original(
                         dwExStyle, lpClassName, lpWindowName, dwStyle, X, Y,
                         nWidth, nHeight, hWndParent, hMenu, hInstance, lpParam,
                         dwBand, dwTypeFlags)
                   : nullptr;
    }

    DWORD effectiveExStyle = dwExStyle;
    if (static_cast<DWORD>(preferredBand) >= kZbidUiAccess &&
        !(dwStyle & WS_CHILD) && hWndParent != HWND_MESSAGE) {
        effectiveExStyle |= WS_EX_TOPMOST;
    }

    HWND window = g_CreateWindowInBandEx_Original(
        effectiveExStyle, lpClassName, lpWindowName, dwStyle, X, Y, nWidth, nHeight,
        hWndParent, hMenu, hInstance, lpParam,
        static_cast<DWORD>(preferredBand), dwTypeFlags);
    if (window) {
        return window;
    }

    const DWORD preferredError = GetLastError();
    if (!IsBandRefusal(preferredError)) {
        SetLastError(preferredError);
        return nullptr;
    }

    LogFallback(static_cast<DWORD>(preferredBand), dwBand, preferredError,
                L"CreateWindowInBandEx");
    return g_CreateWindowInBandEx_Original(
        dwExStyle, lpClassName, lpWindowName, dwStyle, X, Y, nWidth, nHeight,
        hWndParent, hMenu, hInstance, lpParam, dwBand, dwTypeFlags);
}

static bool InitHooks(PCWSTR processName) {
    if (IsWindowBandPrivilegedHost(processName)) {
        ModLog(L"[LockBand/CreateInBand] WARNING: %s is a shell host that Windows trusts with window bands. A band override here succeeds and changes real shell z-order, including around the lock screen.",
               processName);
    }

    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (!user32) {
        user32 = LoadLibraryExW(L"user32.dll", nullptr,
                                LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (user32) {
            g_loadedUser32 = user32;
        }
    }
    if (!user32) {
        ModLog(L"[LockBand/CreateInBand] user32.dll could not be loaded (err=%lu); no CreateWindowInBand hooks installed.",
               GetLastError());
        return false;
    }

    bool hookInstalled = false;

    FARPROC createWindowInBand =
        GetProcAddress(user32, "CreateWindowInBand");
    if (createWindowInBand) {
        if (Wh_SetFunctionHook(
                reinterpret_cast<void*>(createWindowInBand),
                reinterpret_cast<void*>(CreateWindowInBand_Hook),
                reinterpret_cast<void**>(&g_CreateWindowInBand_Original))) {
            hookInstalled = true;
        } else {
            ModLog(L"[LockBand/CreateInBand] Failed to install CreateWindowInBand hook.");
        }
    }

    FARPROC createWindowInBandEx =
        GetProcAddress(user32, "CreateWindowInBandEx");
    if (createWindowInBandEx) {
        if (Wh_SetFunctionHook(
                reinterpret_cast<void*>(createWindowInBandEx),
                reinterpret_cast<void*>(CreateWindowInBandEx_Hook),
                reinterpret_cast<void**>(&g_CreateWindowInBandEx_Original))) {
            hookInstalled = true;
        } else {
            ModLog(L"[LockBand/CreateInBand] Failed to install CreateWindowInBandEx hook.");
        }
    }

    if (!hookInstalled) {
        ModLog(L"[LockBand/CreateInBand] Neither CreateWindowInBand export could be hooked in %s.",
               processName);
        if (g_loadedUser32) {
            FreeLibrary(g_loadedUser32);
            g_loadedUser32 = nullptr;
        }
        return false;
    }

    g_hooksInstalled = true;
    ModLog(L"[LockBand/CreateInBand] CreateWindowInBand hooks installed in target process %s.",
           processName);
    return true;
}

static void CleanupAfterDrain() {
    if (g_loadedUser32 && !g_hookDrain.IsModulePinned()) {
        FreeLibrary(g_loadedUser32);
        g_loadedUser32 = nullptr;
    }
    g_hooksInstalled = false;
    g_CreateWindowInBand_Original = nullptr;
    g_CreateWindowInBandEx_Original = nullptr;
    g_preferredBand.store(-1, std::memory_order_relaxed);
    g_loggedFallbackCount.store(0, std::memory_order_relaxed);
}

}  // namespace CreateInBandOverride

// ============================================================================
// Mod lifecycle
// ============================================================================

static bool IsInExplorerProcess() {
    WCHAR path[MAX_PATH]{};
    if (!GetModuleFileNameW(nullptr, path, MAX_PATH)) return false;
    LPCWSTR base = wcsrchr(path, L'\\');
    return base && _wcsicmp(base + 1, L"explorer.exe") == 0;
}

static bool CurrentProcessOwnsShellTray() {
    FindShellTrayCtx ctx { GetCurrentProcessId(), false };
    EnumWindows(FindShellTrayProc, reinterpret_cast<LPARAM>(&ctx));
    return ctx.found;
}

// On multi-explorer systems (file explorer windows, Hyper-V sessions, etc.) there
// can be several explorer.exe processes. Skip secondary instances when another
// process already owns Shell_TrayWnd, but allow loading during logon / Explorer
// restart when Shell_TrayWnd has not been created yet.
static bool IsShellExplorerProcess() {
    if (!IsInExplorerProcess()) return false;

    HWND tray = FindWindowW(L"Shell_TrayWnd", nullptr);
    if (tray) {
        DWORD trayPid = 0;
        GetWindowThreadProcessId(tray, &trayPid);
        if (trayPid != 0 && trayPid != GetCurrentProcessId()) {
            return false;
        }
        return true;
    }

    // No Shell_TrayWnd exists yet (e.g. logon or Explorer restart). Skip
    // obvious secondary explorer invocations, otherwise allow loading.
    LPCWSTR cmd = GetCommandLineW();
    if (cmd) {
        std::wstring lowerCmd(cmd);
        for (auto& c : lowerCmd) c = static_cast<wchar_t>(towlower(c));
        if (lowerCmd.find(L"/factory") != std::wstring::npos ||
            lowerCmd.find(L"/separate") != std::wstring::npos) {
            return false;
        }
    }
    return true;
}

static bool g_explorerModeActive = false;

static bool InitExplorerMode() {
    ModLog(L"[LockBand] Initialising in shell explorer.exe (PID %u)", GetCurrentProcessId());

    // ---- Resolve SetWindowBand / GetWindowBand and allocate sync objects BEFORE installing IAM hooks ----
    {
        HMODULE user32 = GetModuleHandleW(L"user32.dll");
        if (user32) {
            g_SetWindowBand = reinterpret_cast<SetWindowBand_t>(
                GetProcAddress(user32, "SetWindowBand"));
            g_GetWindowBand = reinterpret_cast<GetWindowBand_t>(
                GetProcAddress(user32, "GetWindowBand"));
        }

        if (!g_SetWindowBand) {
            ModLog(L"[LockBand] SetWindowBand not found in user32.dll");
            return false;
        }
        ModLog(L"[LockBand] Got SetWindowBand (%s GetWindowBand)",
               g_GetWindowBand ? L"and" : L"without");
    }

    g_stopEvent      = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    g_threadReadyEvt = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!g_stopEvent || !g_threadReadyEvt) {
        ModLog(L"[LockBand] CreateEvent failed: %u", GetLastError());
        if (g_stopEvent)      { CloseHandle(g_stopEvent);      g_stopEvent      = nullptr; }
        if (g_threadReadyEvt) { CloseHandle(g_threadReadyEvt); g_threadReadyEvt = nullptr; }
        return false;
    }

    // ---- Resolve & hook NtUserEnableIAMAccess / NtUserAcquireIAMKey ----
    void* pfnEnable = nullptr;
    void* pfnAcquire = nullptr;
    bool hookedAcquire = false;
    {
        HMODULE win32u = GetModuleHandleW(L"win32u.dll");
        HMODULE user32 = GetModuleHandleW(L"user32.dll");

        if (win32u) pfnEnable = reinterpret_cast<void*>(GetProcAddress(win32u, "NtUserEnableIAMAccess"));
        if (!pfnEnable && user32) pfnEnable = reinterpret_cast<void*>(GetProcAddress(user32, "NtUserEnableIAMAccess"));

        if (!pfnEnable) {
            ModLog(L"[LockBand] NtUserEnableIAMAccess not found — "
                   L"unsupported Windows version?");
            CloseHandle(g_stopEvent);      g_stopEvent      = nullptr;
            CloseHandle(g_threadReadyEvt); g_threadReadyEvt = nullptr;
            return false;
        }

        if (!Wh_SetFunctionHook(pfnEnable,
                                reinterpret_cast<void*>(NtUserEnableIAMAccess_Hook),
                                reinterpret_cast<void**>(&g_NtUserEnableIAMAccess_Orig))) {
            ModLog(L"[LockBand] Wh_SetFunctionHook(NtUserEnableIAMAccess) failed");
            CloseHandle(g_stopEvent);      g_stopEvent      = nullptr;
            CloseHandle(g_threadReadyEvt); g_threadReadyEvt = nullptr;
            return false;
        }

        ModLog(L"[LockBand] Hooked NtUserEnableIAMAccess");

        if (win32u) pfnAcquire = reinterpret_cast<void*>(GetProcAddress(win32u, "NtUserAcquireIAMKey"));
        if (!pfnAcquire && user32) pfnAcquire = reinterpret_cast<void*>(GetProcAddress(user32, "NtUserAcquireIAMKey"));
        if (pfnAcquire) {
            if (Wh_SetFunctionHook(pfnAcquire,
                                   reinterpret_cast<void*>(NtUserAcquireIAMKey_Hook),
                                   reinterpret_cast<void**>(&g_NtUserAcquireIAMKey_Orig))) {
                hookedAcquire = true;
                ModLog(L"[LockBand] Hooked NtUserAcquireIAMKey (silent startup capture)");
            } else {
                ModLog(L"[LockBand] Wh_SetFunctionHook(NtUserAcquireIAMKey) failed; using NtUserEnableIAMAccess only");
            }
        }
    }

    // ---- Start WinEvent / dispatch thread ----
    g_wineventThread = CreateThread(
        nullptr, 0, WinEventThreadProc, nullptr, 0, &g_wineventTid);
    if (!g_wineventThread) {
        ModLog(L"[LockBand] CreateThread(WinEvent) failed: %u", GetLastError());
        Wh_RemoveFunctionHook(pfnEnable);
        if (hookedAcquire && pfnAcquire) {
            Wh_RemoveFunctionHook(pfnAcquire);
        }
        CloseHandle(g_stopEvent);      g_stopEvent      = nullptr;
        CloseHandle(g_threadReadyEvt); g_threadReadyEvt = nullptr;
        return false;
    }

    const DWORD readyWait = WaitForSingleObject(g_threadReadyEvt, 5000);
    if (readyWait != WAIT_OBJECT_0) {
        ModLog(L"[LockBand] WinEvent thread did not signal ready within 5000 ms (wait=%lu)", readyWait);
    }

    size_t initialRuleCount = 0;
    {
        std::lock_guard<std::mutex> lk(g_bandRulesMtx);
        initialRuleCount = g_bandRules.size();
    }

    ModLog(L"[LockBand] Initialised. %lu band rule(s)", static_cast<unsigned long>(initialRuleCount));
    return true;
}

// ---------------------------------------------------------------------------
// Windhawk Lifecycle
// ---------------------------------------------------------------------------

BOOL Wh_ModInit() {
    LoadFileLoggerSettings();
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModInit: file logging active");
    g_hookDrain.Reset();
    g_explorerModeActive = false;

    const std::wstring currentProcPath = CreateInBandOverride::CurrentProcessFullPath();
    PCWSTR procPathPtr = currentProcPath.empty() ? nullptr : currentProcPath.c_str();
    PCWSTR procBasePtr = procPathPtr ? PathBaseName(procPathPtr) : nullptr;
    const bool wantCreateInBand = CreateInBandOverride::IsCurrentProcessTargeted(procPathPtr);
    const bool isShellExplorer = IsShellExplorerProcess();

    if (!isShellExplorer && !wantCreateInBand) {
        return FALSE;
    }

    bool createInBandInstalled = false;
    if (wantCreateInBand) {
        CreateInBandOverride::LoadSettings(true);
        createInBandInstalled = CreateInBandOverride::InitHooks(procBasePtr);
    }

    if (isShellExplorer) {
        LoadSettings();
        g_explorerModeActive = InitExplorerMode();
    }

    return (g_explorerModeActive || createInBandInstalled) ? TRUE : FALSE;
}

void Wh_ModAfterInit() {
    if (g_hookDrain.IsUnloading()) {
        return;
    }

    g_hooksApplied.store(true, std::memory_order_release);

    if (!g_explorerModeActive) {
        return;
    }

    bool hasActiveProcessRules = false;
    {
        std::lock_guard<std::mutex> lk(g_bandRulesMtx);
        for (const auto& r : g_bandRules) {
            if (!r.processPatterns.empty()) {
                hasActiveProcessRules = true;
                break;
            }
        }
    }

    // ---- Start IAM trigger thread after hooks are active ----
    if (hasActiveProcessRules) {
        TryStartIAMTriggerThread(L"after init");
    } else {
        ModLog(L"[LockBand] No active process rules configured; skipping synthetic IAM trigger");
    }
}

void Wh_ModSettingsChanged() {
    LoadFileLoggerSettings();
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModSettingsChanged: reloaded file logger settings");
    if (g_hookDrain.IsUnloading()) {
        return;
    }

    if (CreateInBandOverride::g_hooksInstalled) {
        const std::wstring currentProcPath = CreateInBandOverride::CurrentProcessFullPath();
        PCWSTR procPathPtr = currentProcPath.empty() ? nullptr : currentProcPath.c_str();
        const bool stillTargeted = CreateInBandOverride::IsCurrentProcessTargeted(procPathPtr);
        CreateInBandOverride::LoadSettings(stillTargeted);
    }

    if (!g_explorerModeActive) {
        return;
    }

    // The rules are read on the WinEvent/dispatch thread; rebuild them there.
    HWND dispatchHwnd = g_dispatchHwnd.load(std::memory_order_acquire);
    if (dispatchHwnd &&
        PostMessage(dispatchHwnd, WM_LB_SETTINGS_CHANGED, 1, 0)) {
        return;
    }

    // No dispatch thread yet, so nothing reads the rules concurrently.
    LoadSettings();
    size_t ruleCount = 0;
    {
        std::lock_guard<std::mutex> lk(g_bandRulesMtx);
        ruleCount = g_bandRules.size();
    }
    ModLog(L"[LockBand] Settings reloaded. %lu band rule(s)", static_cast<unsigned long>(ruleCount));
}

static std::atomic<bool> g_workerTimedOut{false};

static void StopWorkerThreads() {
    if (g_wineventThread) {
        const DWORD waitResult = WaitForSingleObject(g_wineventThread, 5000);
        if (waitResult != WAIT_OBJECT_0) {
            g_workerTimedOut.store(true, std::memory_order_release);
            ModLog(L"[LockBand] WinEvent thread did not exit in time (wait=%lu); pinning module", waitResult);
        }
        CloseHandle(g_wineventThread);
        g_wineventThread = nullptr;
    }

    HANDLE iamThread = nullptr;
    {
        std::lock_guard<std::mutex> lk(g_iamTriggerMtx);
        iamThread = g_iamTriggerThread;
        g_iamTriggerThread = nullptr;
    }
    if (iamThread) {
        const DWORD waitResult = WaitForSingleObject(iamThread, 5000);
        if (waitResult != WAIT_OBJECT_0) {
            g_workerTimedOut.store(true, std::memory_order_release);
            ModLog(L"[LockBand] IAM trigger thread did not exit in time (wait=%lu); pinning module", waitResult);
        }
        CloseHandle(iamThread);
    }
}



void Wh_ModBeforeUninit() {
    g_workerTimedOut.store(false, std::memory_order_release);
    g_hooksApplied.store(false, std::memory_order_release);
    g_hookDrain.BeginUnloading();
    if (g_stopEvent) SetEvent(g_stopEvent);

    // Stop and join worker threads BEFORE restoring g_origBand so WinEvent
    // callbacks cannot race with or undo restoration.
    StopWorkerThreads();

    // Restore all tracked HWNDs back to their original Z-band while
    // SetWindowBand and NtUserEnableIAMAccess are still valid.
    std::unordered_map<HWND, TrackedBandInfo> toRestore;
    {
        std::lock_guard<std::mutex> lk(g_origBandMtx);
        toRestore.swap(g_origBand);
    }
    if (!toRestore.empty() && g_SetWindowBand &&
        g_iamKeyCaptured.load(std::memory_order_acquire) &&
        g_NtUserEnableIAMAccess_Orig) {
        const ULONG64 key = g_iamKey.load(std::memory_order_acquire);
        if (key != 0) {
            std::lock_guard<std::mutex> iamLk(g_iamAccessMtx);
            const bool alreadyEnabled = (g_threadIamEnableDepth > 0);
            if (alreadyEnabled || g_NtUserEnableIAMAccess_Orig(key, TRUE)) {
                for (const auto& [hwnd, info] : toRestore) {
                    if (IsWindow(hwnd)) {
                        g_SetWindowBand(hwnd, nullptr, info.origBand);
                    }
                }
                if (!alreadyEnabled) {
                    g_NtUserEnableIAMAccess_Orig(key, FALSE);
                }
            }
        }
    }

    g_hookDrain.DrainAndPin(L"Wh_ModBeforeUninit", 2000, reinterpret_cast<const void*>(&Wh_ModBeforeUninit));
}

void Wh_ModUninit() {
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModUninit");
    g_hookDrain.BeginUnloading();
    if (g_stopEvent) SetEvent(g_stopEvent);

    StopWorkerThreads();

    // Re-drain after Windhawk removes hooks so any call that entered between
    // Wh_ModBeforeUninit returning and unhooking completing drains safely.
    const bool drained = g_hookDrain.DrainAndPin(L"Wh_ModUninit", 2000, reinterpret_cast<const void*>(&Wh_ModUninit));

    if (g_workerTimedOut.load(std::memory_order_acquire) || !drained) {
        g_hookDrain.PinCurrentModule(reinterpret_cast<const void*>(&Wh_ModUninit));
        return;
    }

    CreateInBandOverride::CleanupAfterDrain();
    g_explorerModeActive = false;

    if (g_stopEvent)      { CloseHandle(g_stopEvent);      g_stopEvent      = nullptr; }
    if (g_threadReadyEvt) { CloseHandle(g_threadReadyEvt); g_threadReadyEvt = nullptr; }

    g_iamKeyCaptured.store(false, std::memory_order_relaxed);
    g_iamKey.store(0,            std::memory_order_relaxed);
    g_dispatchHwnd.store(nullptr, std::memory_order_release);
    g_wineventHook                 = nullptr;
    g_foregroundHook               = nullptr;
    g_SetWindowBand                = nullptr;
    g_GetWindowBand                = nullptr;
    g_NtUserAcquireIAMKey_Orig     = nullptr;
    g_NtUserEnableIAMAccess_Orig   = nullptr;
    g_powerNotifyHandle            = nullptr;
    g_screensaverTimerActive       = false;

    g_sessionLocked.store(false, std::memory_order_relaxed);
    g_sessionNotifyAvailable.store(false, std::memory_order_relaxed);
    g_displayOff.store(false, std::memory_order_relaxed);
    g_screensaverActive.store(false, std::memory_order_relaxed);
    g_anyTriggerActive.store(false, std::memory_order_release);

    { std::lock_guard<std::mutex> lk(g_pendingMtx);   g_pendingQueue.clear(); }
    { std::lock_guard<std::mutex> lk(g_pidCacheMtx);  g_pidPathCache.clear(); }
    { std::lock_guard<std::mutex> lk(g_origBandMtx);  g_origBand.clear();     }

    {
        std::lock_guard<std::mutex> lk(g_bandRulesMtx);
        g_ruleTriggerActive.clear();
        g_bandRules.clear();
        g_hasWindowClassRules = false;
        g_hasDisplayOffRule.store(false, std::memory_order_relaxed);
        g_hasScreensaverRule.store(false, std::memory_order_relaxed);
    }
}
