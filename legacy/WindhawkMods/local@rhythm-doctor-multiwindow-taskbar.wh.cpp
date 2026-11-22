// ==WindhawkMod==
// @id              rhythm-doctor-multiwindow-taskbar
// @name            Rhythm Doctor multi-window taskbar entries
// @description     Expose Rhythm Doctor's auxiliary windows with opt-in multi-monitor ownership experiment
// @version         0.5.3
// @author          ChatGPT
// @include         Rhythm Doctor.exe
// @compilerOptions -lole32 -lshell32 -luuid
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# Rhythm Doctor multi-window taskbar entries (experimental)

Rhythm Doctor can create multiple visible windows of class `multiwindow`,
but Windows/ExplorerPatcher may show only one taskbar entry. v0.1's
`ITaskbarList::AddTab` reported S_OK without making extra buttons, so v0.2
defaults to promoting the native HWND styles instead.

This mod runs **inside Rhythm Doctor.exe only**. It discovers visible,
top-level `multiwindow` HWNDs and sets `WS_EX_APPWINDOW` / clears
`WS_EX_TOOLWINDOW` to make those windows taskbar-eligible. The default
**does not assign AppUserModelIDs**; Windows and taskbar mods keep control
of grouping and combining. A separate-IDs override remains optional.
Since the shell
usually decides eligibility when a window becomes visible, the mod briefly
hides and reshow each matching HWND **once** by default. This can cause a
momentary flicker or a game focus notification; disable that refresh in the
settings if it is disruptive (but the buttons might then remain missing).

The mod also handles windows opened after the game starts. It restores the
original style bits and any AppUserModelIDs *it changed* when disabled.

v0.5.3 can keep a hidden auxiliary HWND registered until it is destroyed,
instead of restoring its style on each hide and promoting it again on each
show. Rhythm Doctor levels can show/hide dancers repeatedly, so this reduces
taskbar churn and avoids repeated synthetic hide/show refreshes. The option
`retainHiddenWindowStyles` is on by default, and can be turned off to restore
the previous behavior. Transitions are logged as `HIDDEN KEEP` and
`VISIBLE AGAIN` only when the polling loop observes them; rapid transitions
shorter than `pollMs` may not appear in the log.

v0.4 uses an observational probe of Rhythm Doctor to choose the right
windows: `UnityWndClass` is the original taskbar-eligible host;
`multiwindow_parent` is a hidden tool window owning the real auxiliary
`multiwindow` HWNDs. Only the actual `multiwindow` HWNDs are promoted;
the hidden owner is left untouched. While auxiliary HWNDs exist, the original
Unity host is temporarily hidden from the taskbar to avoid a redundant
preview. Its entry is restored when the auxiliary windows close. A short
grace period prevents the host button flashing during transitions between
game windows.

## v0.5: Multi-monitor investigation

The old Windows taskbar sometimes keeps all of the promoted auxiliary
windows' buttons on the primary monitor even after the windows move to a
secondary monitor. Unique AppUserModelIDs did not change that behavior.

v0.5 logs `MONITOR` whenever a visible auxiliary HWND changes monitors,
including the monitor associated with its owner HWND. When the experiment
is enabled, it also hooks both ANSI and Unicode `CreateWindowEx` to log
`CREATE` for class `multiwindow`.

An **off-by-default experiment** (`experimentalNoOwnerAtCreation`) can
create a `multiwindow` without the hidden `multiwindow_parent` owner. This
only applies when the caller supplied a real, same-process top-level owner
whose class is exactly `multiwindow_parent`. It does not detach existing
windows or modify any other window classes. This can affect stacking,
minimization, activation or the game's automatic window cleanup. First test
with a short level in windowed mode. Disabling this setting does not
retroactively restore ownership of windows already created by the test:
**restart Rhythm Doctor** to return to ordinary game behavior. If the
game misbehaves, disable the experiment and restart immediately.

With the experiment on, avoid changing `forceUniqueAppIds` or other
settings at the same time: we want to isolate the owner relationship.

Notes:
- If the first attempt does not show the extra buttons, open Windhawk's log
  for this mod and report the `STYLE`, `AppID`, and `TRACK` messages, along with
  whether hovering the original game icon shows multiple thumbnails.
- Only visible, nonzero-sized, top-level windows of class `multiwindow` are
  promoted by default. `multiwindow_parent`, IME, and helper windows are
  excluded. `UnityWndClass` is changed only for optional host suppression.
- The default preserves the game's own window-level AppUserModelID (none was
  explicitly set in our October 2026 probe), so users can group windows and
  use the taskbar's group actions (where supported). An enabled taskbar
  ungrouping mod may intentionally override this in Explorer.
- The optional `forceUniqueAppIds` setting forces a unique AppUserModelID per
  selected HWND; it is disabled by default because it interferes with natural
  grouping and a group-level **Close all windows** action. It deliberately
  uses a new setting key so a saved v0.2/v0.3 `separateButtons: true` cannot
  silently override the new grouping-preserving default.
- Closing multiple auxiliary game windows from the taskbar sends normal close
  requests. The game may handle those specially; this mod cannot guarantee
  that it will treat the operation like leaving a level.
- The `*` window-class option is for troubleshooting only: it affects **all**
  visible titled top-level windows in Rhythm Doctor.
- The redundant-host filter defaults to `UnityWndClass`, confirmed by the
  read-only audit. It does not destroy the host, detach owners, or remove the
  game from memory. Suppression changes only taskbar-related style bits.
- If the wrong taskbar button disappears, disable `suppressHostEntry` and
  report the log lines beginning `HOST`.
- The basic taskbar exposure was tested successfully; the ownership
  experiment is not tested. It might prevent the game from automatically
  destroying auxiliary windows when the hidden owner closes.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- windowClass: multiwindow
  $name: Window class to expose
  $description: Exact Win32 class name (case insensitive). Use * only to diagnose.
- forceUniqueAppIds: 0
  $name: Override natural grouping with unique AppUserModelIDs
  $description: Off by default. Enable only if your taskbar cannot expose the windows using the game's normal application identity.
- pollMs: 250
  $name: Window discovery interval (ms)
  $description: Between 100 and 2000 milliseconds. Lower values find short-lived windows sooner.
- promoteStyle: 1
  $name: Force taskbar-eligible window styles
  $description: Add WS_EX_APPWINDOW and remove WS_EX_TOOLWINDOW on matching HWNDs.
- refreshVisibility: 1
  $name: Refresh by briefly hiding and showing each window
  $description: Ensures Windows notices the new styles. May cause a one-time flicker or focus event.
- retainHiddenWindowStyles: 1
  $name: Retain auxiliary window styles while temporarily hidden
  $description: Avoids repeated taskbar style restoration and re-promotion during level-controlled visibility changes. Set to 0 for v0.5.2 behavior.
- useAddTab: 0
  $name: Also use ITaskbarList::AddTab (diagnostic)
  $description: Experimental old API. v0.1 reported success without creating extra buttons.
- suppressHostEntry: 1
  $name: Hide redundant main-window taskbar entry while auxiliary windows exist
  $description: Temporarily makes the Unity host a tool window. Restores its taskbar entry when the multiwindows close.
- hostRestoreGraceMs: 1000
  $name: Delay before restoring the host taskbar entry (ms)
  $description: From 0 to 5000. Avoids extra taskbar buttons briefly flashing when the game hides its auxiliary windows between scenes.
- hostWindowClass: UnityWndClass
  $name: Main-window class to suppress
  $description: Exact Win32 class name; UnityWndClass is expected for Rhythm Doctor. Never set this to multiwindow.
- experimentalNoOwnerAtCreation: 0
  $name: "EXPERIMENT: Create multiwindow HWNDs without their hidden owner"
  $description: Dangerous diagnostic. Off by default. Requires starting a fresh level after enabling; disabling and restarting the game restores the stock creation path. May affect z-order, minimization and cleanup.
- logMonitorChanges: 1
  $name: Log monitors for auxiliary windows and their owners
  $description: Read-only MONITOR log lines whenever a tracked HWND or its owner changes monitor. No files are written.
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
#include <cstdint>
#include <cwchar>
#include <map>
#include <memory>
#include <string.h>
#include <string>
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

std::wstring g_windowClass = L"multiwindow";
bool g_forceUniqueAppIds = false;
bool g_promoteStyle = true;
bool g_refreshVisibility = true;
bool g_retainHiddenWindowStyles = true;
bool g_useAddTab = false;
bool g_suppressHostEntry = true;
bool g_experimentalNoOwnerAtCreation = false;
bool g_logMonitorChanges = true;
std::wstring g_hostWindowClass = L"UnityWndClass";
DWORD g_pollMs = 250;
DWORD g_hostRestoreGraceMs = 1000;
HANDLE g_stopEvent = nullptr;
HANDLE g_worker = nullptr;

using CreateWindowExW_t = HWND(WINAPI*)(DWORD, LPCWSTR, LPCWSTR, DWORD,
    int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID);
using CreateWindowExA_t = HWND(WINAPI*)(DWORD, LPCSTR, LPCSTR, DWORD,
    int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID);
CreateWindowExW_t g_CreateWindowExW_Original = nullptr;
CreateWindowExA_t g_CreateWindowExA_Original = nullptr;

struct WindowRecord {
    PROPVARIANT oldAppId;
    std::wstring assignedAppId;
    bool savedAppId = false;
    bool changedAppId = false;
    bool registered = false;
    bool originallyTaskbarEligible = false;
    LONG_PTR originalExStyle = 0;
    LONG_PTR promotedExStyle = 0;
    bool changedStyle = false;
    bool lastKnownVisible = true;
    ULONGLONG lastRegistrationAttempt = 0;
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

void LogCreatedWindow(const wchar_t* api, HWND created,
                      HWND originalOwner, bool ownerOverridden,
                      DWORD style, DWORD exStyle, DWORD creationError) {
    if (!created) {
        Wh_Log(L"CREATE-%s FAILED requestedOwner=%p override=%d error=%lu",
               api, originalOwner, int(ownerOverridden), creationError);
        return;
    }
    HWND actualOwner = GetWindow(created, GW_OWNER);
    Wh_Log(L"CREATE-%s hwnd=%p originalOwner=%p actualOwner=%p "
           L"override=%d style=0x%08X ex=0x%08X "
           L"windowMonitor=%s ownerMonitor=%s",
           api, created, originalOwner, actualOwner,
           int(ownerOverridden), static_cast<unsigned>(style),
           static_cast<unsigned>(exStyle),
           MonitorDescriptionForWindow(created).c_str(),
           MonitorDescriptionForWindow(actualOwner).c_str());
}

HWND WINAPI CreateWindowExW_Hook(DWORD exStyle, LPCWSTR className,
    LPCWSTR title, DWORD style, int x, int y, int width, int height,
    HWND owner, HMENU menu, HINSTANCE instance, LPVOID param) {
    bool match = className && !IS_INTRESOURCE(className) &&
                 _wcsicmp(className, L"multiwindow") == 0;
    bool overrideOwner = match && !(style & WS_CHILD) &&
                         g_experimentalNoOwnerAtCreation &&
                         IsExpectedOwner(owner);
    HWND result = g_CreateWindowExW_Original(
        exStyle, className, title, style, x, y, width, height,
        overrideOwner ? nullptr : owner, menu, instance, param);
    DWORD creationError = GetLastError();
    if (match) LogCreatedWindow(L"W", result, owner, overrideOwner,
                                style, exStyle, creationError);
    SetLastError(creationError);
    return result;
}

HWND WINAPI CreateWindowExA_Hook(DWORD exStyle, LPCSTR className,
    LPCSTR title, DWORD style, int x, int y, int width, int height,
    HWND owner, HMENU menu, HINSTANCE instance, LPVOID param) {
    bool match = className && !IS_INTRESOURCE(className) &&
                 _stricmp(className, "multiwindow") == 0;
    bool overrideOwner = match && !(style & WS_CHILD) &&
                         g_experimentalNoOwnerAtCreation &&
                         IsExpectedOwner(owner);
    HWND result = g_CreateWindowExA_Original(
        exStyle, className, title, style, x, y, width, height,
        overrideOwner ? nullptr : owner, menu, instance, param);
    DWORD creationError = GetLastError();
    if (match) LogCreatedWindow(L"A", result, owner, overrideOwner,
                                style, exStyle, creationError);
    SetLastError(creationError);
    return result;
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

bool IsNormallyTaskbarEligible(HWND hwnd) {
    LONG_PTR exStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    if (exStyle & WS_EX_APPWINDOW) return true;
    if (exStyle & (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE)) return false;
    return GetWindow(hwnd, GW_OWNER) == nullptr;
}

BOOL CALLBACK CollectMatchingWindow(HWND hwnd, LPARAM parameter) {
    auto* windows = reinterpret_cast<std::vector<HWND>*>(parameter);
    if (IsOurWindow(hwnd, true)) windows->push_back(hwnd);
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

void PromoteWindow(HWND hwnd, WindowRecord& record) {
    record.originalExStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    record.promotedExStyle = record.originalExStyle;
    if (g_promoteStyle) {
        record.promotedExStyle =
            (record.originalExStyle | WS_EX_APPWINDOW) & ~WS_EX_TOOLWINDOW;
    }

    bool styleChanged = record.promotedExStyle != record.originalExStyle;
    bool refresh = g_refreshVisibility &&
                   (styleChanged || record.changedAppId);
    bool wasVisible = IsWindowVisible(hwnd) != FALSE;
    bool wasMinimized = IsIconic(hwnd) != FALSE;

    // USER32 generally notifies the taskbar as visibility changes, not just
    // when arbitrary style bits are rewritten. Change eligibility while hidden.
    if (refresh && wasVisible) ShowWindow(hwnd, SW_HIDE);

    if (styleChanged) {
        SetLastError(ERROR_SUCCESS);
        LONG_PTR previous = SetWindowLongPtrW(
            hwnd, GWL_EXSTYLE, record.promotedExStyle);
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

    if (refresh && wasVisible) {
        ShowWindow(hwnd, wasMinimized ? SW_SHOWMINNOACTIVE : SW_SHOWNA);
    }

    Wh_Log(L"STYLE HWND=%p owner=%p ex=0x%08X -> 0x%08X "
           L"actual=0x%08X changed=%d refresh=%d visible=%d",
           hwnd, GetWindow(hwnd, GW_OWNER),
           static_cast<unsigned>(record.originalExStyle),
           static_cast<unsigned>(record.promotedExStyle),
           static_cast<unsigned>(GetWindowLongPtrW(hwnd, GWL_EXSTYLE)),
           int(record.changedStyle), int(refresh), int(wasVisible));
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

    do {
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

        std::vector<HWND> visibleWindows;
        EnumWindows(CollectMatchingWindow,
                    reinterpret_cast<LPARAM>(&visibleWindows));
        ULONGLONG scanTime = GetTickCount64();
        if (!visibleWindows.empty()) lastAuxiliaryVisibleAt = scanTime;

        // Keep the taskbar style through temporary hides, avoiding repeated
        // synthetic ShowWindow(SW_HIDE/SW_SHOWNA) on subsequent reappearance.
        // Never keep a record after HWND destruction/reuse or class changes.
        for (auto it = tracked.begin(); it != tracked.end();) {
            HWND hwnd = it->first;
            WindowRecord& record = *it->second;
            bool visible = std::find(visibleWindows.begin(),
                                     visibleWindows.end(), hwnd) !=
                           visibleWindows.end();
            bool stillOurWindow = IsOurWindow(hwnd, false) &&
                GetPropW(hwnd, kWindowMarker) ==
                    reinterpret_cast<HANDLE>(&record);
            if (!stillOurWindow || (!visible && !g_retainHiddenWindowStyles)) {
                RemoveRegistration(taskbar, it->first, *it->second);
                it = tracked.erase(it);
            } else {
                if (record.lastKnownVisible != visible) {
                    if (visible) {
                        Wh_Log(L"VISIBLE AGAIN HWND=%p", hwnd);
                    } else {
                        Wh_Log(L"HIDDEN KEEP HWND=%p", hwnd);
                    }
                    record.lastKnownVisible = visible;
                }
                ++it;
            }
        }

        for (HWND hwnd : visibleWindows) {
            auto it = tracked.find(hwnd);
            if (it == tracked.end()) {
                auto record = std::make_unique<WindowRecord>();
                if (!SetPropW(hwnd, kWindowMarker,
                              reinterpret_cast<HANDLE>(record.get()))) {
                    Wh_Log(L"SetProp failed HWND=%p error=%lu",
                           hwnd, GetLastError());
                    continue;
                }
                record->originallyTaskbarEligible =
                    IsNormallyTaskbarEligible(hwnd);
                SaveAndSetAppId(hwnd, *record);
                Wh_Log(L"TRACK HWND=%p normallyEligible=%d",
                       hwnd, int(record->originallyTaskbarEligible));
                PromoteWindow(hwnd, *record);
                it = tracked.emplace(hwnd, std::move(record)).first;
            }

            WindowRecord& record = *it->second;
            LogMonitorIfChanged(hwnd, record);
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
                Wh_Log(L"HOST NOT FOUND class=%s (%zu auxiliary windows visible)",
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
    } while (WaitForSingleObject(g_stopEvent, g_pollMs) == WAIT_TIMEOUT);

    for (auto& item : hostWindows) {
        RestoreHost(item.first, *item.second);
    }
    for (auto& item : tracked) {
        RemoveRegistration(taskbar, item.first, *item.second);
    }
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
    g_refreshVisibility = Wh_GetIntSetting(L"refreshVisibility") != 0;
    g_retainHiddenWindowStyles =
        Wh_GetIntSetting(L"retainHiddenWindowStyles") != 0;
    g_useAddTab = Wh_GetIntSetting(L"useAddTab") != 0;
    g_suppressHostEntry = Wh_GetIntSetting(L"suppressHostEntry") != 0;
    g_experimentalNoOwnerAtCreation =
        Wh_GetIntSetting(L"experimentalNoOwnerAtCreation") != 0;
    g_logMonitorChanges = Wh_GetIntSetting(L"logMonitorChanges") != 0;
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

    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    bool hookedA = false;
    bool hookedW = false;
    // Keep the normal v0.4 behavior free of extra creation-time detours.
    if (g_experimentalNoOwnerAtCreation && user32) {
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
    Wh_Log(L"CREATION HOOKS A=%d W=%d experimentalNoOwner=%d",
           int(hookedA), int(hookedW),
           int(g_experimentalNoOwnerAtCreation));
    if (g_experimentalNoOwnerAtCreation && !hookedA && !hookedW) {
        Wh_Log(L"EXPERIMENT UNAVAILABLE: CreateWindowEx hooks not installed");
    }

    g_stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!g_stopEvent) return FALSE;
    g_worker = CreateThread(nullptr, 0, WorkerThread, nullptr, 0, nullptr);
    if (!g_worker) {
        CloseHandle(g_stopEvent);
        g_stopEvent = nullptr;
        return FALSE;
    }
    Wh_Log(L"Started: class=%s uniqueIDs=%d style=%d refresh=%d keepHidden=%d addTab=%d "
           L"hostSuppress=%d hostClass=%s grace=%lu interval=%lu "
           L"experiment=%d monitorLog=%d",
           g_windowClass.c_str(), int(g_forceUniqueAppIds),
           int(g_promoteStyle), int(g_refreshVisibility),
           int(g_retainHiddenWindowStyles),
           int(g_useAddTab), int(g_suppressHostEntry),
           g_hostWindowClass.c_str(), g_hostRestoreGraceMs, g_pollMs,
           int(g_experimentalNoOwnerAtCreation), int(g_logMonitorChanges));
    return TRUE;
}

void Wh_ModUninit() {
    if (g_stopEvent) SetEvent(g_stopEvent);
    if (g_worker) {
        // Do not unload the DLL while the worker still executes mod code.
        WaitForSingleObject(g_worker, INFINITE);
        CloseHandle(g_worker);
        g_worker = nullptr;
    }
    if (g_stopEvent) {
        CloseHandle(g_stopEvent);
        g_stopEvent = nullptr;
    }
}

BOOL Wh_ModSettingsChanged(BOOL* reload) {
    *reload = TRUE;
    return TRUE;
}
