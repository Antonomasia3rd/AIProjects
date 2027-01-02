// ==WindhawkMod==
// @id              dwm-flyout-animation-fix
// @name            DWM Flyout & Popup Animation Fix
// @description     Fixes Windows 10/11 uDWM.dll and Settings charm regressions breaking enter/exit animations (CShowPopup, CHidePopup, CSlideInCharm, CSlideOutCharm)
// @version         0.2.2
// @author          Antonomasia
// @github          https://github.com/Antonomasia3rd
// @include         dwm.exe
// @architecture    x86-64
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# DWM Flyout & Popup Animation Fix

Fixes Windows 10 and Windows 11 `uDWM.dll` and shell charm regressions that
break native DWM enter and exit storyboards (`CShowPopup` `0x12`, `CHidePopup`
`0x13`, `CSlideInCharm` `0x52`, `CSlideOutCharm` `0x53`, and similar transition
animations) on popup, flyout, and charm windows.

## Root Causes

Five Windows 10/11 changes break popup/flyout and charm transitions even though
`aero.msstyles` still contains the original animations:

1. **Deferred brand-new window creation (`CreateSprite` / `ShowHide` / `CloakChange`)**:
   Unlike Windows 8.1, Windows 10/11 `CWindowList::CreateSprite`,
   `CWindowList::ShowHide(IDwmWindow *)`, and `CWindowList::CloakChange` query
   `CAnimationScheduler::OnWindowCloakChange` before calling
   `CWindowList::ShowHide(CWindowData *, bool)`. When a brand-new popup's
   initial `ShowWindow(SW_SHOW)` is bracketed by
   `DwmpBeginTransitionRequest` / `DwmpEndTransitionRequest`,
   `OnWindowCloakChange` defers the visibility update (`*pfDeferred = true`)
   before `CWindowList::EnsureTopLevelWindow` has created the window's
   `CTopLevelWindow`. When `DwmpEndTransitionRequest` runs immediately
   afterward, `CStoryboard::_CreateAndAddAnimationComponentControlReuse` sees a
   null `CTopLevelWindow`, fails with `E_FAIL`, and abandons the storyboard.
2. **Broken `CHidePopup` (`0x13`) exit fade on `SW_HIDE`**:
   When a popup hides via `ShowWindow(SW_HIDE)` (rather than `DWMWA_CLOAK`),
   `CWindowList::ShowHide(IDwmWindow *)` passes `pDwmWindow->IsCloaked()`
   (`false`) to `OnWindowCloakChange`, recording `endCloak = false` in
   `CWindowPropertyTracker`. Inside `CFlyoutPopup::_WindowEnumCallback`,
   `GetWindowEndCloak` then returns `S_OK` with `endCloak = false`, causing
   `CHidePopup` to call `SetBeginAlpha(0.0f)` instead of `SetBeginAlpha(1.0f)`.
   Because `aero.msstyles` `CHidePopup` animates from `BeginAlpha` to `0.0f`
   over 83 ms, it animates `0.0 -> 0.0` (instant disappearance).
3. **Silent no-op when `GetWindowEndCloak` returns `E_FAIL`**:
   In Windows 10/11, `CFlyoutPopup::_WindowEnumCallback` skips `OffsetRect`,
   `SetBeginRect`, `SetEndRect`, `SetBeginAlpha`, and `SetEndAlpha` (while
   still returning `S_OK`) whenever `CWindowPropertyTracker::GetWindowEndCloak`
   fails to find a cloak record—leaving the transition static.
4. **Windows 11 1 px / drop-shadow animation shift and edge clip**:
   Windows 11 added `CTopLevelWindow::GetOutsideMarginsWithDropShadow()` to
   `CAnimationComponent::RecordWindowRect` (storing e.g. `{-1, -1, -1, -1}` on
   `WS_BORDER` popups). `CTransitionVisualController::CreateAnimationComponent`
   expands the `SetVisual` CVI source rect by those negative margins (moving
   visual `(0, 0)` to texel `(+1, +1)`), while leaving `m_sizeSource` and
   `CFlyoutPopup::_WindowEnumCallback`'s `SetBeginRect`/`SetEndRect` at the
   unadjusted window rect. `CDrawTileImageInstruction` then draws the expanded
   CVI at 1:1 scale into the unadjusted rect, shifting the animating popup
   down-right by 1 px (or more with shadows), clipping the right/bottom border
   by 1 px, and snapping back when the animation finishes.
5. **Broken Settings charm exit slide (`CSlideOutCharm` `0x53` / `0x3080002A`)**:
   Since Windows 10, `twinui.pcshell.dll!SettingsPaneAnimationDwmTransition`
   (called only for Settings charm, `Charm_ActionType_Prop == 5`) computes the
   offscreen exit rect into a local `rcEnd` and sets bit 23 (`0x00800000`,
   explicit end rect `pRect4`) on target `0x3080002A`, but accidentally passes
   `&rcWindow` for both `pRect2` and `pRect4` instead of `&rcEnd`. Inside
   `uDWM!CSlide::_SlideWindowHorizontally`, bit 23 causes DWM to skip the
   offscreen `OffsetRect` calculation and animate `rcWindow -> rcWindow` (0 px
   movement) for 550 ms before vanishing.

This affects native Windows 8/8.1-style flyouts and apps on Windows 10/11,
including:
- **Charm Tray** Settings charm exit (`CSlideOutCharm` `0x53`) and Volume / Brightness sliders (`Windows.UI.Immersive` `CExplicitFlyout`)
- **Shutdown flyout** (`authui.dll` `CLSID_AuthUIShutdownFlyout`)
- **Open With** (`OpenWith.exe`)
- **Project** outer frame (`DisplaySwitch.exe`) and other `DwmpBeginTransitionRequest` popups

## How It Works

Uses zero hardcoded `uDWM.dll` struct offsets:
1. Tracks `CWindowData` pointers whose show/uncloak was deferred by
   `CAnimationScheduler::OnWindowCloakChange` inside
   `CWindowList::CreateSprite`, `CWindowList::ShowHide(IDwmWindow *)`, or
   `CWindowList::CloakChange` (and clears entries on normal `ShowHide`,
   re-cloak, or `CWindowData::~CWindowData`).
2. When `CStoryboard::_CreateAndAddAnimationComponentControlReuse` returns
   `E_FAIL` for a tracked deferred window during an enter storyboard while
   `CDesktopManager::s_csDwmInstance` is already held, materializes the window
   via `CWindowList::ShowHide(CWindowData *, false)` and retries
   `_CreateAndAddAnimationComponentControlReuse` atomically—zero visual flash,
   full native `aero.msstyles` / PVL enter storyboard playback.
3. Inside `CFlyoutPopup::_WindowEnumCallback`, repairs
   `CWindowPropertyTracker::GetWindowEndCloak` so `CShowPopup` (`0x12`)
   receives `S_OK` + `endCloak = false` and `CHidePopup` (`0x13`) receives
   `S_OK` + `endCloak = true`, restoring both the 40-DIP slide/fade-in and the
   83 ms `1.0 -> 0.0` fade-out.
4. On Windows 11, zeroes `CTopLevelWindow::GetOutsideMarginsWithDropShadow()`
   only during `CAnimationComponent::RecordWindowRect` inside
   `CFlyoutPopup::_WindowEnumCallback` (when the window did not receive
   margin-adjusted explicit transition rects), matching Windows 8.1/10 pixel-
   exact 1:1 alignment with zero 1 px shift or border clip.
5. In `CAnimationScheduler::OnWindowTransitionTargetChanged`, detects the
   Windows 10/11 Settings charm exit typo (`target` having bit 23 `0x00800000`
   and base target `0x2A`, with non-empty `pRect2 == pRect4`) and clears bit 23
   (`0x3080002A -> 0x3000002A`), restoring `CSlide::_SlideWindowHorizontally`'s
   native monitor-edge slide-out calculation used by Windows 8.1 and all other
   charms.

## Supported Windows Versions
- Windows 10 (1511–22H2) and Windows 11 (21H2–25H2), `x86-64` and `arm64`
  (requires Microsoft symbols for `uDWM.dll`, downloaded automatically by Windhawk).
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
  - verboseTrace: false
    $name: Verbose popup transition trace
    $description: Opt-in trace of popup/flyout DWM storyboard, transition target, cloak deferral, and animation component calls.
  $name: Diagnostics
*/
// ==/WindhawkModSettings==

// @include-dep "dependencies/WindhawkCommon/wh_hook_drain.h"
// @include-dep "dependencies/WindhawkCommon/wh_file_log.h"

static wh_common::FileLogger g_fileLogger;

#define ModLog(...)                                                    \
    do {                                                               \
        Wh_Log(__VA_ARGS__);                                           \
        if (g_fileLogger.IsEnabled()) {                                \
            g_fileLogger.Logf(__LINE__, __func__, __VA_ARGS__);        \
        }                                                              \
    } while (0)

#include <uxtheme.h>
#include <windhawk_utils.h>

#include <atomic>
#include <unordered_map>
#include <unordered_set>

namespace {

constexpr int kStoryboardShowPopup = 0x12;
constexpr int kStoryboardHidePopup = 0x13;
constexpr int kStoryboardSlideInCharm = 0x52;
constexpr int kStoryboardSlideOutCharm = 0x53;
constexpr int kTargetCharmWindow = 0x2A;
constexpr int kTargetExplicitEndRectFlag = 0x00800000;
constexpr int kTargetExplicitBeginRectFlag = 0x01000000;

enum class DeferSource {
    None = 0,
    CreateSprite,
    ShowHide,
    CloakChange,
};

struct DeferredShowEntry {
    void* windowList = nullptr;
    DeferSource source = DeferSource::None;
};

wh_common::HookDrainState g_hookDrain;
SRWLOCK g_stateLock = SRWLOCK_INIT;
std::unordered_map<const void*, DeferredShowEntry> g_deferredShows;
std::unordered_set<const void*> g_explicitRectsMarginAdjusted;

std::atomic<bool> g_verboseTrace{false};
std::atomic<ULONGLONG> g_lastPopupBeginTick{0};
std::atomic<unsigned long> g_recoveredCount{0};
std::atomic<unsigned long> g_enterCloakFixCount{0};
std::atomic<unsigned long> g_exitCloakFixCount{0};
std::atomic<unsigned long> g_marginFixCount{0};
std::atomic<unsigned long> g_charmExitRectFixCount{0};

thread_local void* t_activeWindowList = nullptr;
thread_local DeferSource t_activeDeferSource = DeferSource::None;
thread_local bool t_inSyntheticShowHide = false;
thread_local int t_endingStoryboardId = 0;
thread_local bool t_inFlyoutEnumCallback = false;
thread_local const void* t_flyoutEnumWindowData = nullptr;
thread_local bool t_inRecordWindowRect = false;
thread_local bool t_targetChangedCalled = false;
thread_local bool t_inTargetChanged = false;
thread_local bool t_targetChangedAdjustedMargins = false;

const wchar_t* DeferSourceName(DeferSource source) noexcept {
    switch (source) {
        case DeferSource::CreateSprite:
            return L"CreateSprite";
        case DeferSource::ShowHide:
            return L"ShowHide";
        case DeferSource::CloakChange:
            return L"CloakChange";
        default:
            return L"None";
    }
}

bool IsTrackedPopupStoryboard(int storyboardId) noexcept {
    return storyboardId == kStoryboardShowPopup ||
           storyboardId == kStoryboardHidePopup ||
           storyboardId == kStoryboardSlideInCharm ||
           storyboardId == kStoryboardSlideOutCharm;
}

bool IsPopupTransitionTarget(int target) noexcept {
    const int baseTarget = target & 0xFFF;
    return (baseTarget >= 0x0C && baseTarget <= 0x10) ||
           baseTarget == 0x28 ||
           baseTarget == 0x29 ||
           baseTarget == kTargetCharmWindow ||
           (baseTarget >= 0x4D && baseTarget <= 0x52) ||
           baseTarget == 0x57 ||
           (baseTarget >= 0x58 && baseTarget <= 0x5B);
}

bool IsInRecentPopupWindow() noexcept {
    const ULONGLONG lastTick = g_lastPopupBeginTick.load(std::memory_order_relaxed);
    return lastTick != 0 && (GetTickCount64() - lastTick) < 3000;
}

class ScopedWindowListContext {
public:
    ScopedWindowListContext(void* windowList, DeferSource source) noexcept
        : m_prevWindowList(t_activeWindowList),
          m_prevSource(t_activeDeferSource) {
        t_activeWindowList = windowList;
        t_activeDeferSource = windowList ? source : DeferSource::None;
    }

    ~ScopedWindowListContext() noexcept {
        t_activeWindowList = m_prevWindowList;
        t_activeDeferSource = m_prevSource;
    }

    ScopedWindowListContext(const ScopedWindowListContext&) = delete;
    ScopedWindowListContext& operator=(const ScopedWindowListContext&) = delete;

private:
    void* m_prevWindowList;
    DeferSource m_prevSource;
};

class ScopedBoolValue {
public:
    ScopedBoolValue(bool& target, bool value) noexcept
        : m_target(target), m_prev(target) {
        m_target = value;
    }

    ~ScopedBoolValue() noexcept {
        m_target = m_prev;
    }

    ScopedBoolValue(const ScopedBoolValue&) = delete;
    ScopedBoolValue& operator=(const ScopedBoolValue&) = delete;

private:
    bool& m_target;
    bool m_prev;
};

class ScopedIntValue {
public:
    ScopedIntValue(int& target, int value) noexcept
        : m_target(target), m_prev(target) {
        m_target = value;
    }

    ~ScopedIntValue() noexcept {
        m_target = m_prev;
    }

    ScopedIntValue(const ScopedIntValue&) = delete;
    ScopedIntValue& operator=(const ScopedIntValue&) = delete;

private:
    int& m_target;
    int m_prev;
};

class ScopedConstPtrValue {
public:
    ScopedConstPtrValue(const void*& target, const void* value) noexcept
        : m_target(target), m_prev(target) {
        m_target = value;
    }

    ~ScopedConstPtrValue() noexcept {
        m_target = m_prev;
    }

    ScopedConstPtrValue(const ScopedConstPtrValue&) = delete;
    ScopedConstPtrValue& operator=(const ScopedConstPtrValue&) = delete;

private:
    const void*& m_target;
    const void* m_prev;
};

void TrackDeferredShow(const void* pWindowData,
                       void* pWindowList,
                       DeferSource source) {
    if (!pWindowData || !pWindowList) {
        return;
    }
    AcquireSRWLockExclusive(&g_stateLock);
    g_deferredShows[pWindowData] = DeferredShowEntry{pWindowList, source};
    ReleaseSRWLockExclusive(&g_stateLock);
}

void UntrackDeferredShow(const void* pWindowData) {
    if (!pWindowData) {
        return;
    }
    AcquireSRWLockExclusive(&g_stateLock);
    g_deferredShows.erase(pWindowData);
    ReleaseSRWLockExclusive(&g_stateLock);
}

void SetExplicitRectsMarginAdjusted(const void* pWindowData, bool adjusted) {
    if (!pWindowData) {
        return;
    }
    AcquireSRWLockExclusive(&g_stateLock);
    if (adjusted) {
        g_explicitRectsMarginAdjusted.insert(pWindowData);
    } else {
        g_explicitRectsMarginAdjusted.erase(pWindowData);
    }
    ReleaseSRWLockExclusive(&g_stateLock);
}

bool IsExplicitRectsMarginAdjusted(const void* pWindowData) {
    if (!pWindowData) {
        return false;
    }
    AcquireSRWLockShared(&g_stateLock);
    const bool adjusted =
        g_explicitRectsMarginAdjusted.find(pWindowData) !=
        g_explicitRectsMarginAdjusted.end();
    ReleaseSRWLockShared(&g_stateLock);
    return adjusted;
}

void UntrackWindowData(const void* pWindowData) {
    if (!pWindowData) {
        return;
    }
    AcquireSRWLockExclusive(&g_stateLock);
    g_deferredShows.erase(pWindowData);
    g_explicitRectsMarginAdjusted.erase(pWindowData);
    ReleaseSRWLockExclusive(&g_stateLock);
}

DeferredShowEntry TakeDeferredShowEntry(const void* pWindowData) {
    DeferredShowEntry entry{};
    if (!pWindowData) {
        return entry;
    }
    AcquireSRWLockExclusive(&g_stateLock);
    auto it = g_deferredShows.find(pWindowData);
    if (it != g_deferredShows.end()) {
        entry = it->second;
        g_deferredShows.erase(it);
    }
    ReleaseSRWLockExclusive(&g_stateLock);
    return entry;
}

void LoadDiagnosticsSettings() {
    wh_common::LoadWindhawkFileLoggerSettings(g_fileLogger);
    g_verboseTrace.store(
        Wh_GetIntSetting(L"diagnostics.verboseTrace") != 0,
        std::memory_order_relaxed);
}

using CWindowList_CreateSprite_t =
    HRESULT(__cdecl*)(void* pThis, void* pDwmWindow);
CWindowList_CreateSprite_t CWindowList_CreateSprite_orig = nullptr;

using CWindowList_ShowHide_DwmWindow_t =
    HRESULT(__cdecl*)(void* pThis, void* pDwmWindow);
CWindowList_ShowHide_DwmWindow_t CWindowList_ShowHide_DwmWindow_orig = nullptr;

using CWindowList_CloakChange_t =
    HRESULT(__cdecl*)(void* pThis, void* pDwmWindow, void* pOwnerWindow, bool fDesktopSwitch);
CWindowList_CloakChange_t CWindowList_CloakChange_orig = nullptr;

using CWindowList_ShowHide_WindowData_t =
    HRESULT(__cdecl*)(void* pThis, void* pWindowData, bool fCheckDesktopReplacement);
CWindowList_ShowHide_WindowData_t CWindowList_ShowHide_WindowData_orig = nullptr;

using CAnimationScheduler_OnWindowCloakChange_t =
    HRESULT(__cdecl*)(void* pThis, const void* pWindowData, bool fCloaked, bool fArg4, bool* pfDeferred);
CAnimationScheduler_OnWindowCloakChange_t CAnimationScheduler_OnWindowCloakChange_orig = nullptr;

using CStoryboard_CreateAndAddAnimationComponentControlReuse_t =
    HRESULT(__cdecl*)(void* pThis,
                      void* pWindowData,
                      bool fReuse,
                      int pvlTarget,
                      RECT* pSrcRect,
                      RECT* pDstRect,
                      int nOrder,
                      bool fUseRects,
                      void** ppOutComponent);
CStoryboard_CreateAndAddAnimationComponentControlReuse_t
    CStoryboard_CreateAndAddAnimationComponentControlReuse_orig = nullptr;

using CWindowData_Destructor_t = void(__cdecl*)(void* pThis);
CWindowData_Destructor_t CWindowData_Destructor_orig = nullptr;

using CAnimationScheduler_OnBeginTransitionRequestFromStoryboard_t =
    HRESULT(__cdecl*)(void* pThis,
                      int storyboardId,
                      const GUID* pClockId,
                      void* pParentStoryboard,
                      GUID* pOutClockId);
CAnimationScheduler_OnBeginTransitionRequestFromStoryboard_t
    CAnimationScheduler_OnBeginTransitionRequestFromStoryboard_orig = nullptr;

using CAnimationScheduler_OnEndTransitionRequestFromStoryboard_t =
    HRESULT(__cdecl*)(void* pThis, int storyboardId, void* pParentStoryboard);
CAnimationScheduler_OnEndTransitionRequestFromStoryboard_t
    CAnimationScheduler_OnEndTransitionRequestFromStoryboard_orig = nullptr;

using CFlyoutPopup_WindowEnumCallback_t =
    bool(__cdecl*)(void* pThis, void* pWindowData, int enumFlags, HRESULT* phr);
CFlyoutPopup_WindowEnumCallback_t CFlyoutPopup_WindowEnumCallback_orig = nullptr;

using CWindowPropertyTracker_GetWindowEndCloak_t =
    HRESULT(__cdecl*)(void* pThis, HWND hwnd, bool* pfEndCloak);
CWindowPropertyTracker_GetWindowEndCloak_t
    CWindowPropertyTracker_GetWindowEndCloak_orig = nullptr;

using CWindowList_WindowTransitionChange_t =
    HRESULT(__cdecl*)(void* pThis,
                      void* pDwmWindow,
                      int target,
                      const RECT* pRect1,
                      const RECT* pRect2,
                      const RECT* pRect3,
                      const RECT* pRect4,
                      const RECT* pRect5);
CWindowList_WindowTransitionChange_t
    CWindowList_WindowTransitionChange_orig = nullptr;

using CAnimationScheduler_OnWindowTransitionTargetChanged_t =
    HRESULT(__cdecl*)(void* pThis,
                      void* pWindowData,
                      int target,
                      const RECT* pRect1,
                      const RECT* pRect2,
                      const RECT* pRect3,
                      const RECT* pRect4,
                      const RECT* pRect5);
CAnimationScheduler_OnWindowTransitionTargetChanged_t
    CAnimationScheduler_OnWindowTransitionTargetChanged_orig = nullptr;

using CAnimationComponent_RecordWindowRect_t = void(__cdecl*)(void* pThis);
CAnimationComponent_RecordWindowRect_t
    CAnimationComponent_RecordWindowRect_orig = nullptr;

// MSVC x64 and ARM64 C++ member-function ABI for returning a 16-byte struct
// (_MARGINS) by value passes `this` in arg0 (rcx / x0), the hidden sret buffer
// pointer in arg1 (rdx / x1), and returns that buffer pointer in rax / x0.
using CTopLevelWindow_GetOutsideMarginsWithDropShadow_t =
    MARGINS*(__cdecl*)(const void* pThis, MARGINS* pOut);
CTopLevelWindow_GetOutsideMarginsWithDropShadow_t
    CTopLevelWindow_GetOutsideMarginsWithDropShadow_orig = nullptr;

HRESULT __cdecl CWindowList_CreateSprite_hook(
    void* pThis,
    void* pDwmWindow) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    ScopedWindowListContext ctx(
        guard.IsUnloading() ? nullptr : pThis, DeferSource::CreateSprite);
    return CWindowList_CreateSprite_orig(pThis, pDwmWindow);
}

HRESULT __cdecl CWindowList_ShowHide_DwmWindow_hook(
    void* pThis,
    void* pDwmWindow) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    ScopedWindowListContext ctx(
        guard.IsUnloading() ? nullptr : pThis, DeferSource::ShowHide);
    return CWindowList_ShowHide_DwmWindow_orig(pThis, pDwmWindow);
}

HRESULT __cdecl CWindowList_CloakChange_hook(
    void* pThis,
    void* pDwmWindow,
    void* pOwnerWindow,
    bool fDesktopSwitch) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    ScopedWindowListContext ctx(
        guard.IsUnloading() ? nullptr : pThis, DeferSource::CloakChange);
    return CWindowList_CloakChange_orig(pThis, pDwmWindow, pOwnerWindow, fDesktopSwitch);
}

HRESULT __cdecl CWindowList_ShowHide_WindowData_hook(
    void* pThis,
    void* pWindowData,
    bool fCheckDesktopReplacement) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    if (!guard.IsUnloading() && !t_inSyntheticShowHide && pWindowData) {
        UntrackDeferredShow(pWindowData);
    }
    return CWindowList_ShowHide_WindowData_orig(
        pThis, pWindowData, fCheckDesktopReplacement);
}

HRESULT __cdecl CAnimationScheduler_OnWindowCloakChange_hook(
    void* pThis,
    const void* pWindowData,
    bool fCloaked,
    bool fArg4,
    bool* pfDeferred) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    HRESULT hr = CAnimationScheduler_OnWindowCloakChange_orig(
        pThis, pWindowData, fCloaked, fArg4, pfDeferred);
    if (!guard.IsUnloading() && pWindowData) {
        const bool deferred = (pfDeferred && *pfDeferred);
        if (t_activeWindowList && !fCloaked && deferred) {
            TrackDeferredShow(pWindowData, t_activeWindowList, t_activeDeferSource);
        } else if (fCloaked || !deferred) {
            UntrackDeferredShow(pWindowData);
        }

        if (g_verboseTrace.load(std::memory_order_relaxed) &&
            (deferred || IsInRecentPopupWindow())) {
            ModLog(L"[trace] OnWindowCloakChange(win=%p, cloaked=%d, childLayered=%d, deferred=%d, src=%ls, hr=0x%08lX)",
                   pWindowData,
                   fCloaked ? 1 : 0,
                   fArg4 ? 1 : 0,
                   deferred ? 1 : 0,
                   DeferSourceName(t_activeDeferSource),
                   static_cast<unsigned long>(hr));
        }
    }
    return hr;
}

HRESULT __cdecl CStoryboard_CreateAndAddAnimationComponentControlReuse_hook(
    void* pThis,
    void* pWindowData,
    bool fReuse,
    int pvlTarget,
    RECT* pSrcRect,
    RECT* pDstRect,
    int nOrder,
    bool fUseRects,
    void** ppOutComponent) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    void* origOut = ppOutComponent ? *ppOutComponent : nullptr;
    HRESULT hr = CStoryboard_CreateAndAddAnimationComponentControlReuse_orig(
        pThis, pWindowData, fReuse, pvlTarget, pSrcRect, pDstRect, nOrder,
        fUseRects, ppOutComponent);

    if (!guard.IsUnloading() && pWindowData) {
        if (SUCCEEDED(hr)) {
            UntrackDeferredShow(pWindowData);
        } else if (hr == E_FAIL &&
                   (!ppOutComponent || *ppOutComponent == origOut) &&
                   t_endingStoryboardId != kStoryboardHidePopup &&
                   t_endingStoryboardId != kStoryboardSlideOutCharm) {
            const DeferredShowEntry deferredEntry = TakeDeferredShowEntry(pWindowData);
            if (deferredEntry.windowList && CWindowList_ShowHide_WindowData_orig) {
                // CAnimationScheduler::OnEndTransitionRequestFromStoryboard
                // already holds CDesktopManager::s_csDwmInstance here, so
                // materializing the deferred CTopLevelWindow and retrying
                // animation component creation executes atomically with zero
                // visible flash.
                HRESULT hrShow = E_FAIL;
                {
                    ScopedBoolValue synthGuard(t_inSyntheticShowHide, true);
                    hrShow = CWindowList_ShowHide_WindowData_orig(
                        deferredEntry.windowList, pWindowData, false);
                }
                if (SUCCEEDED(hrShow)) {
                    hr = CStoryboard_CreateAndAddAnimationComponentControlReuse_orig(
                        pThis, pWindowData, fReuse, pvlTarget, pSrcRect,
                        pDstRect, nOrder, fUseRects, ppOutComponent);
                    if (SUCCEEDED(hr)) {
                        g_recoveredCount.fetch_add(1, std::memory_order_relaxed);
                    }
                    ModLog(L"Recovered deferred popup animation for window %p (sb=0x%X, src=%ls, pvlTarget=%d, showHr=0x%08lX, retryHr=0x%08lX)",
                           pWindowData,
                           t_endingStoryboardId,
                           DeferSourceName(deferredEntry.source),
                           pvlTarget,
                           static_cast<unsigned long>(hrShow),
                           static_cast<unsigned long>(hr));
                } else {
                    ModLog(L"Synthetic ShowHide failed for deferred window %p (sb=0x%X, src=%ls, pvlTarget=%d, showHr=0x%08lX)",
                           pWindowData,
                           t_endingStoryboardId,
                           DeferSourceName(deferredEntry.source),
                           pvlTarget,
                           static_cast<unsigned long>(hrShow));
                }
            }
        }

        if (g_verboseTrace.load(std::memory_order_relaxed) &&
            (t_inFlyoutEnumCallback || FAILED(hr))) {
            ModLog(L"[trace] _CreateAndAddAnimationComponentControlReuse(sb=0x%X, win=%p, pvl=%d, hr=0x%08lX)",
                   t_endingStoryboardId,
                   pWindowData,
                   pvlTarget,
                   static_cast<unsigned long>(hr));
        }
    }
    return hr;
}

void __cdecl CWindowData_Destructor_hook(void* pThis) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    if (!guard.IsUnloading() && pThis) {
        UntrackWindowData(pThis);
    }
    CWindowData_Destructor_orig(pThis);
}

HRESULT __cdecl CAnimationScheduler_OnBeginTransitionRequestFromStoryboard_hook(
    void* pThis,
    int storyboardId,
    const GUID* pClockId,
    void* pParentStoryboard,
    GUID* pOutClockId) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    const bool tracked = !guard.IsUnloading() && IsTrackedPopupStoryboard(storyboardId);
    if (tracked) {
        g_lastPopupBeginTick.store(GetTickCount64(), std::memory_order_relaxed);
    }
    HRESULT hr = CAnimationScheduler_OnBeginTransitionRequestFromStoryboard_orig(
        pThis, storyboardId, pClockId, pParentStoryboard, pOutClockId);
    if (tracked && g_verboseTrace.load(std::memory_order_relaxed)) {
        ModLog(L"[trace] OnBeginTransitionRequest(sb=0x%X, parent=%p, hr=0x%08lX)",
               storyboardId,
               pParentStoryboard,
               static_cast<unsigned long>(hr));
    }
    return hr;
}

HRESULT __cdecl CAnimationScheduler_OnEndTransitionRequestFromStoryboard_hook(
    void* pThis,
    int storyboardId,
    void* pParentStoryboard) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    ScopedIntValue endSbGuard(
        t_endingStoryboardId, guard.IsUnloading() ? 0 : storyboardId);
    HRESULT hr = CAnimationScheduler_OnEndTransitionRequestFromStoryboard_orig(
        pThis, storyboardId, pParentStoryboard);
    if (!guard.IsUnloading() &&
        g_verboseTrace.load(std::memory_order_relaxed) &&
        IsTrackedPopupStoryboard(storyboardId)) {
        ModLog(L"[trace] OnEndTransitionRequest(sb=0x%X, parent=%p, hr=0x%08lX)",
               storyboardId,
               pParentStoryboard,
               static_cast<unsigned long>(hr));
    }
    return hr;
}

bool __cdecl CFlyoutPopup_WindowEnumCallback_hook(
    void* pThis,
    void* pWindowData,
    int enumFlags,
    HRESULT* phr) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    ScopedBoolValue enumGuard(t_inFlyoutEnumCallback, !guard.IsUnloading());
    ScopedConstPtrValue winGuard(
        t_flyoutEnumWindowData, guard.IsUnloading() ? nullptr : pWindowData);
    const bool result = CFlyoutPopup_WindowEnumCallback_orig(
        pThis, pWindowData, enumFlags, phr);
    if (!guard.IsUnloading() && g_verboseTrace.load(std::memory_order_relaxed)) {
        ModLog(L"[trace] CFlyoutPopup::_WindowEnumCallback(sb=0x%X, win=%p, flags=0x%X, ret=%d, outHr=0x%08lX)",
               t_endingStoryboardId,
               pWindowData,
               enumFlags,
               result ? 1 : 0,
               static_cast<unsigned long>(phr ? *phr : S_OK));
    }
    return result;
}

HRESULT __cdecl CWindowPropertyTracker_GetWindowEndCloak_hook(
    void* pThis,
    HWND hwnd,
    bool* pfEndCloak) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    HRESULT hr = CWindowPropertyTracker_GetWindowEndCloak_orig(
        pThis, hwnd, pfEndCloak);
    if (!guard.IsUnloading() && t_inFlyoutEnumCallback && pfEndCloak) {
        const HRESULT origHr = hr;
        const bool origEndCloak = *pfEndCloak;
        bool repaired = false;

        if (t_endingStoryboardId == kStoryboardShowPopup) {
            if (FAILED(hr) || *pfEndCloak) {
                *pfEndCloak = false;
                hr = S_OK;
                repaired = true;
                g_enterCloakFixCount.fetch_add(1, std::memory_order_relaxed);
            }
        } else if (t_endingStoryboardId == kStoryboardHidePopup) {
            if (FAILED(hr) || !*pfEndCloak) {
                *pfEndCloak = true;
                hr = S_OK;
                repaired = true;
                g_exitCloakFixCount.fetch_add(1, std::memory_order_relaxed);
            }
        }

        if (repaired) {
            ModLog(L"Repaired GetWindowEndCloak(sb=0x%X, hwnd=%p, origHr=0x%08lX origEndCloak=%d -> hr=0x%08lX endCloak=%d)",
                   t_endingStoryboardId,
                   hwnd,
                   static_cast<unsigned long>(origHr),
                   origEndCloak ? 1 : 0,
                   static_cast<unsigned long>(hr),
                   *pfEndCloak ? 1 : 0);
        } else if (g_verboseTrace.load(std::memory_order_relaxed)) {
            ModLog(L"[trace] GetWindowEndCloak(sb=0x%X, hwnd=%p, hr=0x%08lX, endCloak=%d)",
                   t_endingStoryboardId,
                   hwnd,
                   static_cast<unsigned long>(hr),
                   *pfEndCloak ? 1 : 0);
        }
    }
    return hr;
}

HRESULT __cdecl CWindowList_WindowTransitionChange_hook(
    void* pThis,
    void* pDwmWindow,
    int target,
    const RECT* pRect1,
    const RECT* pRect2,
    const RECT* pRect3,
    const RECT* pRect4,
    const RECT* pRect5) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    ScopedBoolValue targetAppliedGuard(t_targetChangedCalled, false);
    HRESULT hr = CWindowList_WindowTransitionChange_orig(
        pThis, pDwmWindow, target, pRect1, pRect2, pRect3, pRect4, pRect5);
    if (!guard.IsUnloading() &&
        g_verboseTrace.load(std::memory_order_relaxed) &&
        (IsPopupTransitionTarget(target) || IsInRecentPopupWindow())) {
        ModLog(L"[trace] WindowTransitionChange(dwmWin=%p, target=0x%08lX, applied=%d, hr=0x%08lX)",
               pDwmWindow,
               static_cast<unsigned long>(target),
               t_targetChangedCalled ? 1 : 0,
               static_cast<unsigned long>(hr));
    }
    return hr;
}

HRESULT __cdecl CAnimationScheduler_OnWindowTransitionTargetChanged_hook(
    void* pThis,
    void* pWindowData,
    int target,
    const RECT* pRect1,
    const RECT* pRect2,
    const RECT* pRect3,
    const RECT* pRect4,
    const RECT* pRect5) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    int effectiveTarget = target;
    bool fixedCharmExitRect = false;
    if (!guard.IsUnloading()) {
        t_targetChangedCalled = true;
        if ((effectiveTarget & kTargetExplicitEndRectFlag) != 0 &&
            (effectiveTarget & 0x00000FFF) == kTargetCharmWindow &&
            pRect2 && pRect4 &&
            pRect2->right > pRect2->left && pRect2->bottom > pRect2->top &&
            pRect2->left == pRect4->left && pRect2->top == pRect4->top &&
            pRect2->right == pRect4->right && pRect2->bottom == pRect4->bottom) {
            // twinui.pcshell!SettingsPaneAnimationDwmTransition (Win10/11) computes
            // rcEnd offscreen on exit (0x3080002A) but accidentally passes &rcWindow
            // for both pRect2 and pRect4. Clearing bit 23 (0x00800000 -> 0x3000002A)
            // lets CSlide::_SlideWindowHorizontally compute the offscreen edge slide.
            effectiveTarget &= ~kTargetExplicitEndRectFlag;
            fixedCharmExitRect = true;
            g_charmExitRectFixCount.fetch_add(1, std::memory_order_relaxed);
        }
    }
    ScopedBoolValue inTargetGuard(t_inTargetChanged, !guard.IsUnloading());
    ScopedBoolValue adjGuard(t_targetChangedAdjustedMargins, false);
    HRESULT hr = CAnimationScheduler_OnWindowTransitionTargetChanged_orig(
        pThis, pWindowData, effectiveTarget, pRect1, pRect2, pRect3, pRect4, pRect5);
    if (!guard.IsUnloading()) {
        if (pWindowData) {
            // Bits 23 (0x00800000 = rcEnd) and 24 (0x01000000 = rcBegin) select
            // explicit transition rects that OnWindowTransitionTargetChanged
            // adjusts by GetOutsideMarginsWithDropShadow() when pTopLevelWindow
            // already exists.
            constexpr int kExplicitTransitionRectBits =
                kTargetExplicitEndRectFlag | kTargetExplicitBeginRectFlag;
            const bool adjusted =
                ((effectiveTarget & kExplicitTransitionRectBits) != 0) &&
                t_targetChangedAdjustedMargins;
            SetExplicitRectsMarginAdjusted(pWindowData, adjusted);
        }
        if (fixedCharmExitRect) {
            ModLog(L"Repaired Settings charm exit target(win=%p, origTarget=0x%08lX -> 0x%08lX, rect={%ld,%ld,%ld,%ld}, hr=0x%08lX)",
                   pWindowData,
                   static_cast<unsigned long>(target),
                   static_cast<unsigned long>(effectiveTarget),
                   pRect4->left,
                   pRect4->top,
                   pRect4->right,
                   pRect4->bottom,
                   static_cast<unsigned long>(hr));
        } else if (g_verboseTrace.load(std::memory_order_relaxed) &&
                   (IsPopupTransitionTarget(effectiveTarget) || IsInRecentPopupWindow())) {
            ModLog(L"[trace] OnWindowTransitionTargetChanged(win=%p, target=0x%08lX, marginAdj=%d, hr=0x%08lX)",
                   pWindowData,
                   static_cast<unsigned long>(effectiveTarget),
                   t_targetChangedAdjustedMargins ? 1 : 0,
                   static_cast<unsigned long>(hr));
        }
    }
    return hr;
}

void __cdecl CAnimationComponent_RecordWindowRect_hook(void* pThis) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    ScopedBoolValue recGuard(t_inRecordWindowRect, !guard.IsUnloading());
    CAnimationComponent_RecordWindowRect_orig(pThis);
}

MARGINS* __cdecl CTopLevelWindow_GetOutsideMarginsWithDropShadow_hook(
    const void* pThis,
    MARGINS* pOut) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    MARGINS* result =
        CTopLevelWindow_GetOutsideMarginsWithDropShadow_orig(pThis, pOut);
    if (!guard.IsUnloading() && result) {
        const bool nonZero =
            result->cxLeftWidth != 0 || result->cxRightWidth != 0 ||
            result->cyTopHeight != 0 || result->cyBottomHeight != 0;
        if (t_inTargetChanged && nonZero) {
            t_targetChangedAdjustedMargins = true;
        }
        if (t_inFlyoutEnumCallback && t_inRecordWindowRect) {
            if (nonZero &&
                !IsExplicitRectsMarginAdjusted(t_flyoutEnumWindowData)) {
                const MARGINS orig = *result;
                result->cxLeftWidth = 0;
                result->cxRightWidth = 0;
                result->cyTopHeight = 0;
                result->cyBottomHeight = 0;
                g_marginFixCount.fetch_add(1, std::memory_order_relaxed);
                ModLog(L"Cleared popup outside margins in RecordWindowRect(sb=0x%X, tlw=%p, orig={%d,%d,%d,%d} -> {0,0,0,0})",
                       t_endingStoryboardId,
                       pThis,
                       orig.cxLeftWidth,
                       orig.cxRightWidth,
                       orig.cyTopHeight,
                       orig.cyBottomHeight);
            } else if (g_verboseTrace.load(std::memory_order_relaxed)) {
                ModLog(L"[trace] GetOutsideMarginsWithDropShadow(sb=0x%X, tlw=%p, margins={%d,%d,%d,%d}, explicitAdj=%d)",
                       t_endingStoryboardId,
                       pThis,
                       result->cxLeftWidth,
                       result->cxRightWidth,
                       result->cyTopHeight,
                       result->cyBottomHeight,
                       IsExplicitRectsMarginAdjusted(t_flyoutEnumWindowData) ? 1 : 0);
            }
        }
    }
    return result;
}

}  // namespace

// ============================================================================
// Windhawk Lifecycle
// ============================================================================

BOOL Wh_ModInit() {
    LoadDiagnosticsSettings();
    g_hookDrain.Reset();
    g_lastPopupBeginTick.store(0, std::memory_order_relaxed);
    g_recoveredCount.store(0, std::memory_order_relaxed);
    g_enterCloakFixCount.store(0, std::memory_order_relaxed);
    g_exitCloakFixCount.store(0, std::memory_order_relaxed);
    g_marginFixCount.store(0, std::memory_order_relaxed);
    g_charmExitRectFixCount.store(0, std::memory_order_relaxed);

    HMODULE udwmModule = GetModuleHandleW(L"uDWM.dll");
    if (!udwmModule) {
        ModLog(L"Wh_ModInit: uDWM.dll is not loaded");
        return FALSE;
    }

    WindhawkUtils::SYMBOL_HOOK udwmHooks[] = {
        {
            {L"public: virtual long __cdecl CWindowList::CreateSprite(struct IDwmWindow *)"},
            &CWindowList_CreateSprite_orig,
            CWindowList_CreateSprite_hook,
            false,
        },
        {
            {L"public: virtual long __cdecl CWindowList::ShowHide(struct IDwmWindow *)"},
            &CWindowList_ShowHide_DwmWindow_orig,
            CWindowList_ShowHide_DwmWindow_hook,
            false,
        },
        {
            {L"public: virtual long __cdecl CWindowList::CloakChange(struct IDwmWindow *,struct IDwmWindow *,bool)"},
            &CWindowList_CloakChange_orig,
            CWindowList_CloakChange_hook,
            true,
        },
        {
            {L"public: long __cdecl CWindowList::ShowHide(class CWindowData *,bool)"},
            &CWindowList_ShowHide_WindowData_orig,
            CWindowList_ShowHide_WindowData_hook,
            false,
        },
        {
            {L"public: long __cdecl CAnimationScheduler::OnWindowCloakChange(class CWindowData const *,bool,bool,bool *)"},
            &CAnimationScheduler_OnWindowCloakChange_orig,
            CAnimationScheduler_OnWindowCloakChange_hook,
            false,
        },
        {
            {L"protected: long __cdecl CStoryboard::_CreateAndAddAnimationComponentControlReuse(class CWindowData *,bool,int,struct tagRECT *,struct tagRECT *,int,bool,class CAnimationComponent * *)"},
            &CStoryboard_CreateAndAddAnimationComponentControlReuse_orig,
            CStoryboard_CreateAndAddAnimationComponentControlReuse_hook,
            false,
        },
        {
            {L"public: __cdecl CWindowData::~CWindowData(void)"},
            &CWindowData_Destructor_orig,
            CWindowData_Destructor_hook,
            false,
        },
        {
            {L"public: long __cdecl CAnimationScheduler::OnBeginTransitionRequestFromStoryboard(int,struct _GUID const *,class CStoryboard *,struct _GUID *)"},
            &CAnimationScheduler_OnBeginTransitionRequestFromStoryboard_orig,
            CAnimationScheduler_OnBeginTransitionRequestFromStoryboard_hook,
            true,
        },
        {
            {L"public: long __cdecl CAnimationScheduler::OnEndTransitionRequestFromStoryboard(int,class CStoryboard *)"},
            &CAnimationScheduler_OnEndTransitionRequestFromStoryboard_orig,
            CAnimationScheduler_OnEndTransitionRequestFromStoryboard_hook,
            true,
        },
        {
            {
                L"public: virtual bool __cdecl CFlyoutPopup::_WindowEnumCallback(class CWindowData *,enum CStoryboard::EnumWindowFlags,long *)",
                L"protected: virtual bool __cdecl CFlyoutPopup::_WindowEnumCallback(class CWindowData *,enum CStoryboard::EnumWindowFlags,long *)",
                L"private: virtual bool __cdecl CFlyoutPopup::_WindowEnumCallback(class CWindowData *,enum CStoryboard::EnumWindowFlags,long *)",
            },
            &CFlyoutPopup_WindowEnumCallback_orig,
            CFlyoutPopup_WindowEnumCallback_hook,
            true,
        },
        {
            {L"public: long __cdecl CWindowPropertyTracker::GetWindowEndCloak(struct HWND__ *,bool *)"},
            &CWindowPropertyTracker_GetWindowEndCloak_orig,
            CWindowPropertyTracker_GetWindowEndCloak_hook,
            true,
        },
        {
            {L"public: virtual long __cdecl CWindowList::WindowTransitionChange(struct IDwmWindow *,enum DWMTRANSITION_TARGET,struct tagRECT const &,struct tagRECT const &,struct tagRECT const &,struct tagRECT const &,struct tagRECT const &)"},
            &CWindowList_WindowTransitionChange_orig,
            CWindowList_WindowTransitionChange_hook,
            true,
        },
        {
            {L"public: long __cdecl CAnimationScheduler::OnWindowTransitionTargetChanged(class CWindowData *,enum DWMTRANSITION_TARGET,struct tagRECT const &,struct tagRECT const &,struct tagRECT const &,struct tagRECT const &,struct tagRECT const &)"},
            &CAnimationScheduler_OnWindowTransitionTargetChanged_orig,
            CAnimationScheduler_OnWindowTransitionTargetChanged_hook,
            true,
        },
        {
            {L"public: void __cdecl CAnimationComponent::RecordWindowRect(void)"},
            &CAnimationComponent_RecordWindowRect_orig,
            CAnimationComponent_RecordWindowRect_hook,
            true,
        },
        {
            {
                L"public: struct _MARGINS __cdecl CTopLevelWindow::GetOutsideMarginsWithDropShadow(void)const ",
                L"public: struct _MARGINS __cdecl CTopLevelWindow::GetOutsideMarginsWithDropShadow(void)const",
            },
            &CTopLevelWindow_GetOutsideMarginsWithDropShadow_orig,
            CTopLevelWindow_GetOutsideMarginsWithDropShadow_hook,
            true,
        },
    };

    if (!WindhawkUtils::HookSymbols(udwmModule, udwmHooks, ARRAYSIZE(udwmHooks))) {
        ModLog(L"Wh_ModInit: failed to resolve required uDWM.dll symbols");
        return FALSE;
    }

    ModLog(L"Wh_ModInit: hooked uDWM.dll v0.2.2 (createSprite=%d cloakChange=%d beginReq=%d endReq=%d flyoutEnum=%d endCloak=%d transChange=%d targetChanged=%d recordRect=%d outsideMargins=%d verboseTrace=%d)",
           CWindowList_CreateSprite_orig ? 1 : 0,
           CWindowList_CloakChange_orig ? 1 : 0,
           CAnimationScheduler_OnBeginTransitionRequestFromStoryboard_orig ? 1 : 0,
           CAnimationScheduler_OnEndTransitionRequestFromStoryboard_orig ? 1 : 0,
           CFlyoutPopup_WindowEnumCallback_orig ? 1 : 0,
           CWindowPropertyTracker_GetWindowEndCloak_orig ? 1 : 0,
           CWindowList_WindowTransitionChange_orig ? 1 : 0,
           CAnimationScheduler_OnWindowTransitionTargetChanged_orig ? 1 : 0,
           CAnimationComponent_RecordWindowRect_orig ? 1 : 0,
           CTopLevelWindow_GetOutsideMarginsWithDropShadow_orig ? 1 : 0,
           g_verboseTrace.load(std::memory_order_relaxed) ? 1 : 0);
    return TRUE;
}

void Wh_ModSettingsChanged() {
    LoadDiagnosticsSettings();
    ModLog(L"Wh_ModSettingsChanged: reloaded diagnostics settings (verboseTrace=%d)",
           g_verboseTrace.load(std::memory_order_relaxed) ? 1 : 0);
}

void Wh_ModBeforeUninit() {
    g_hookDrain.BeginUnloading();
    g_hookDrain.DrainAndPin(
        L"Wh_ModBeforeUninit", 2000,
        reinterpret_cast<const void*>(&Wh_ModBeforeUninit));
}

void Wh_ModUninit() {
    g_hookDrain.BeginUnloading();
    const bool drained = g_hookDrain.DrainAndPin(
        L"Wh_ModUninit", 2000,
        reinterpret_cast<const void*>(&Wh_ModUninit));

    unsigned long remainingEntries = 0;
    if (drained) {
        AcquireSRWLockExclusive(&g_stateLock);
        remainingEntries = static_cast<unsigned long>(g_deferredShows.size());
        g_deferredShows.clear();
        g_explicitRectsMarginAdjusted.clear();
        ReleaseSRWLockExclusive(&g_stateLock);
    }

    ModLog(L"Wh_ModUninit: drained=%d recovered=%lu enterCloakFixes=%lu exitCloakFixes=%lu marginFixes=%lu charmExitRectFixes=%lu clearedPending=%lu",
           drained ? 1 : 0,
           g_recoveredCount.load(std::memory_order_relaxed),
           g_enterCloakFixCount.load(std::memory_order_relaxed),
           g_exitCloakFixCount.load(std::memory_order_relaxed),
           g_marginFixCount.load(std::memory_order_relaxed),
           g_charmExitRectFixCount.load(std::memory_order_relaxed),
           remainingEntries);
}
