// ==WindhawkMod==
// @id              dwm-flyout-animation-fix
// @name            DWM Flyout & Popup Animation Fix
// @description     Fixes Windows 10/11 uDWM.dll cancelling enter animations (CShowPopup, CSlideInCharm, etc.) on newly created popup and flyout windows
// @version         0.1.0
// @author          Antonomasia
// @github          https://github.com/Antonomasia3rd
// @include         dwm.exe
// @architecture    x86-64
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# DWM Flyout & Popup Animation Fix

Fixes a Windows 10 and Windows 11 `uDWM.dll` regression where DWM enter
storyboards (`CShowPopup` `0x12`, `CSlideInCharm` `0x52`, and similar
transition animations) are silently cancelled on newly created windows that
have never been shown before.

## Root Cause

Starting in Windows 10, `CWindowList::ShowHide(IDwmWindow *)` (and
`CWindowList::CloakChange`) query `CAnimationScheduler::OnWindowCloakChange`
before calling `CWindowList::ShowHide(CWindowData *, bool)`. When a client
brackets a brand-new window's initial `ShowWindow(SW_SHOW)` with
`DwmpBeginTransitionRequest` / `DwmpEndTransitionRequest`,
`OnWindowCloakChange` defers the visibility update (`*pfDeferred = true`)
before `CWindowList::EnsureTopLevelWindow` has created the window's
`CTopLevelWindow`.

When `DwmpEndTransitionRequest` runs immediately afterward,
`CStoryboard::_CreateAndAddAnimationComponentControlReuse` checks for a
non-null `CTopLevelWindow`, fails with `E_FAIL`, and aborts the storyboard—so
the popup simply snaps onto screen without its slide/fade transition.

This affects native Windows 8/8.1-style flyouts and apps on Windows 10/11,
including:
- **Charm Tray** Volume / Brightness sliders (`Windows.UI.Immersive` `CExplicitFlyout`)
- **Shutdown flyout** (`authui.dll` `CLSID_AuthUIShutdownFlyout`)
- **Open With** (`OpenWith.exe`)
- **Project** outer frame (`DisplaySwitch.exe`) and other `DwmpBeginTransitionRequest` popups

## How It Works

Uses zero hardcoded `uDWM.dll` struct offsets:
1. Tracks `CWindowData` pointers whose show/uncloak was deferred by
   `CAnimationScheduler::OnWindowCloakChange` inside `CWindowList::ShowHide`
   or `CWindowList::CloakChange` (and clears entries on normal `ShowHide`,
   re-cloak, or `CWindowData::~CWindowData`).
2. When `CStoryboard::_CreateAndAddAnimationComponentControlReuse` returns
   `E_FAIL` for a tracked deferred window while `CDesktopManager::s_csDwmInstance`
   is already held, materializes the window via
   `CWindowList::ShowHide(CWindowData *, false)` and retries
   `_CreateAndAddAnimationComponentControlReuse` atomically—zero visual flash,
   full native `aero.msstyles` / PVL enter storyboard playback.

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

#include <windhawk_utils.h>

#include <atomic>
#include <unordered_map>

namespace {

wh_common::HookDrainState g_hookDrain;
SRWLOCK g_stateLock = SRWLOCK_INIT;
std::unordered_map<const void*, void*> g_deferredShows;
std::atomic<unsigned long> g_recoveredCount{0};

thread_local void* t_activeWindowList = nullptr;
thread_local bool t_inSyntheticShowHide = false;

class ScopedWindowListContext {
public:
    explicit ScopedWindowListContext(void* windowList) noexcept
        : m_prev(t_activeWindowList) {
        t_activeWindowList = windowList;
    }

    ~ScopedWindowListContext() noexcept {
        t_activeWindowList = m_prev;
    }

    ScopedWindowListContext(const ScopedWindowListContext&) = delete;
    ScopedWindowListContext& operator=(const ScopedWindowListContext&) = delete;

private:
    void* m_prev;
};

class ScopedBoolFlag {
public:
    explicit ScopedBoolFlag(bool& target) noexcept
        : m_target(target), m_prev(target) {
        m_target = true;
    }

    ~ScopedBoolFlag() noexcept {
        m_target = m_prev;
    }

    ScopedBoolFlag(const ScopedBoolFlag&) = delete;
    ScopedBoolFlag& operator=(const ScopedBoolFlag&) = delete;

private:
    bool& m_target;
    bool m_prev;
};

void TrackDeferredShow(const void* pWindowData, void* pWindowList) {
    if (!pWindowData || !pWindowList) {
        return;
    }
    AcquireSRWLockExclusive(&g_stateLock);
    g_deferredShows[pWindowData] = pWindowList;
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

void* TakeDeferredShowWindowList(const void* pWindowData) {
    if (!pWindowData) {
        return nullptr;
    }
    void* pWindowList = nullptr;
    AcquireSRWLockExclusive(&g_stateLock);
    auto it = g_deferredShows.find(pWindowData);
    if (it != g_deferredShows.end()) {
        pWindowList = it->second;
        g_deferredShows.erase(it);
    }
    ReleaseSRWLockExclusive(&g_stateLock);
    return pWindowList;
}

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

HRESULT __cdecl CWindowList_ShowHide_DwmWindow_hook(
    void* pThis,
    void* pDwmWindow) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    ScopedWindowListContext ctx(guard.IsUnloading() ? nullptr : pThis);
    return CWindowList_ShowHide_DwmWindow_orig(pThis, pDwmWindow);
}

HRESULT __cdecl CWindowList_CloakChange_hook(
    void* pThis,
    void* pDwmWindow,
    void* pOwnerWindow,
    bool fDesktopSwitch) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    ScopedWindowListContext ctx(guard.IsUnloading() ? nullptr : pThis);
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
        if (t_activeWindowList && !fCloaked && pfDeferred && *pfDeferred) {
            TrackDeferredShow(pWindowData, t_activeWindowList);
        } else if (fCloaked || (!pfDeferred || !*pfDeferred)) {
            UntrackDeferredShow(pWindowData);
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
                   (!ppOutComponent || *ppOutComponent == origOut)) {
            void* pWindowList = TakeDeferredShowWindowList(pWindowData);
            if (pWindowList && CWindowList_ShowHide_WindowData_orig) {
                // CAnimationScheduler::OnEndTransitionRequest already holds
                // CDesktopManager::s_csDwmInstance here, so materializing the
                // deferred CTopLevelWindow and retrying animation component
                // creation executes atomically with zero visible flash.
                HRESULT hrShow = E_FAIL;
                {
                    ScopedBoolFlag synthGuard(t_inSyntheticShowHide);
                    hrShow = CWindowList_ShowHide_WindowData_orig(
                        pWindowList, pWindowData, false);
                }
                if (SUCCEEDED(hrShow)) {
                    hr = CStoryboard_CreateAndAddAnimationComponentControlReuse_orig(
                        pThis, pWindowData, fReuse, pvlTarget, pSrcRect,
                        pDstRect, nOrder, fUseRects, ppOutComponent);
                    if (SUCCEEDED(hr)) {
                        g_recoveredCount.fetch_add(1, std::memory_order_relaxed);
                    }
                    ModLog(L"Recovered deferred popup animation for window %p (pvlTarget=%d, showHr=0x%08lX, retryHr=0x%08lX)",
                           pWindowData, pvlTarget,
                           static_cast<unsigned long>(hrShow),
                           static_cast<unsigned long>(hr));
                } else {
                    ModLog(L"Synthetic ShowHide failed for deferred window %p (pvlTarget=%d, showHr=0x%08lX)",
                           pWindowData, pvlTarget,
                           static_cast<unsigned long>(hrShow));
                }
            }
        }
    }
    return hr;
}

void __cdecl CWindowData_Destructor_hook(void* pThis) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    if (!guard.IsUnloading() && pThis) {
        UntrackDeferredShow(pThis);
    }
    CWindowData_Destructor_orig(pThis);
}

}  // namespace

// ============================================================================
// Windhawk Lifecycle
// ============================================================================

BOOL Wh_ModInit() {
    LoadFileLoggerSettings();
    g_hookDrain.Reset();
    g_recoveredCount.store(0, std::memory_order_relaxed);

    HMODULE udwmModule = GetModuleHandleW(L"uDWM.dll");
    if (!udwmModule) {
        ModLog(L"Wh_ModInit: uDWM.dll is not loaded");
        return FALSE;
    }

    WindhawkUtils::SYMBOL_HOOK udwmHooks[] = {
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
    };

    if (!WindhawkUtils::HookSymbols(udwmModule, udwmHooks, ARRAYSIZE(udwmHooks))) {
        ModLog(L"Wh_ModInit: failed to resolve required uDWM.dll symbols");
        return FALSE;
    }

    ModLog(L"Wh_ModInit: hooked uDWM.dll successfully (cloakChangeHook=%d)",
           CWindowList_CloakChange_orig ? 1 : 0);
    return TRUE;
}

void Wh_ModSettingsChanged() {
    LoadFileLoggerSettings();
    ModLog(L"Wh_ModSettingsChanged: reloaded diagnostics settings");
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
        ReleaseSRWLockExclusive(&g_stateLock);
    }

    ModLog(L"Wh_ModUninit: drained=%d recovered=%lu clearedPending=%lu",
           drained ? 1 : 0,
           g_recoveredCount.load(std::memory_order_relaxed),
           remainingEntries);
}
