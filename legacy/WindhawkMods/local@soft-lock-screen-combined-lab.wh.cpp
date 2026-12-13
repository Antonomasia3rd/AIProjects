// ==WindhawkMod==
// @id              soft-lock-screen-combined-lab
// @name            Soft Lock Screen Combined Lab
// @description     Exact-build standalone LockApp presentation with standalone-only crash cleanup and narrow native media-overlay experiment.
// @version         0.3.53f
// @author          Vivo GKB / ChatGPT
// @include         explorer.exe
// @include         LockApp.exe
// @include         RuntimeBroker.exe
// @architecture    amd64
// ==/WindhawkMod==


// ==WindhawkModReadme==
/*
# Soft Lock Screen Combined Lab

Exact-build research/lab mod for reproducing and tracing the Windows 11
dismissible LockApp presentation without invoking the real authentication or
unlock state machine.

## Current build

This revision targets the validated Windows 11 build 26200.6584 environment
used by the RE project. Internal targets are resolved and checked against the
known exact-build RVAs; the mod fails closed when required targets do not match.

## Passive stock-behavior probe

Leave `runTest` disabled and keep **Passive stock LockController / Backstop
probe** enabled to observe the genuine Windows presentation path.

The passive probe traces the Windows-owned presentation calls, including:

- `VisualsController::Show`
- `VisualsController::Terminate`
- `VisualsController::HideOcclusions`
- `BackstopController::Show`
- `BackstopController::Hide`
- `BackstopController::NotifyUserActivity`
- `LockScreenControllerImpl::NotifyUserActivity` (raw native event argument, pass-through only)
- `LockScreenControllerImpl::IsAppViewRunningAsLockOrAboveLock` (natural-call lock/above-lock results, pass-through only)
- input-occlusion show/hide operations
- `BackstopWindow::UpdateBackstop`
- `BackstopController::OnIdleStateFlagsChanged` (raw flags, pass-through only)
- LockApp pointer pressed/released/lost classification boundaries
- uncapped exact-native 65% threshold UP/DOWN crossings

The hooks call the Microsoft originals unchanged and log before/after state.
The real controller-side `NotifyUserActivity` hook is observation-only: it
records the raw enum value and immediately forwards the exact original call.
With `runTest=false`, LockApp does not signal the standalone reveal/dismiss
bridge.

## Standalone presentation lab

Toggle `runTest` from **false -> true** only after the Explorer role reports
`READY/ARMED` to launch one standalone presentation test.

Reveal behavior can be configured independently for precision touchpad,
mouse-drag, touchscreen-drag, pen/other pointer drags, and mouse-click
dismissal. `windows` follows the native behavior established by the stock
probe; `immediate`, `threshold`, and `never` are user overrides.

The confirmed native profile is: PTP/direct-manipulation reveals at the
65% threshold; mouse/touch reveal immediately; reversing below the
threshold does not re-black; idle/display-off flag bit 0x8 restores black.
For the standalone lab, v0.3.20 reproduces that primary black reset with
BackstopWindow::UpdateBackstop(false) instead of re-showing the secondary
input-occlusion windows, which otherwise cover the whole standalone XAML
surface after display-off.

The configured threshold keeps the native formula shape:

`threshold = (native metric - inset DIP) * percent / 100`

with defaults of 5 DIP and 65%.

v0.3.53f keeps the standalone presentation under the existing
SYNCHRONIZE-only LockApp process-lifetime watchdog, but rolls back the
experimental real-lock crash handoff from v0.3.53a-c. If the standalone LockApp
exits before normal dismissal, Explorer restores the opaque standalone Backstop
and then performs canonical standalone `VisualsController::Terminate()` cleanup.
It does **not** call `LockWorkStation()` or enter the real authentication/lock
state machine.

This rollback is deliberate. Runtime testing showed that starting a real
workstation lock while the standalone VisualsController was still alive could
both expose a brief Desktop frame during the desktop/compositor transition and
interfere with the genuine native lock presentation. The native crash fallback
is therefore being reverse-engineered statically before any further active
handoff experiment.

The deterministic `PROCESS_TERMINATE` crash injector from v0.3.42 has been
removed again now that the lifetime-watchdog path was validated. The production
watchdog handle is back to **SYNCHRONIZE only**.

## Safety boundary

The standalone presentation does not create or call the real
LockScreenController authentication path and does not call `RequestUnlock`,
real `Unlock`, `UpdateCredentialsRequired`, private Winlogon/LogonUI
authentication RPC, or `LockWorkStation()`. It is a presentation lab, not a
security boundary. If standalone LockApp dies, canonical cleanup can expose the
Desktop; do not treat the standalone presentation as equivalent to a real
Windows lock.

## v0.3.53e narrow media-overlay experiment

The exact-build LockApp `MainPage::_LoadOrUnloadMediaControls(bool)` path was
statically mapped. Its load branch calls
`BaseLockScreenPage::_EnsurePrivateLockApplicationHost()` and abandons media
construction when that single gate returns false. On this standalone
presentation the natural public/private LockApplicationHost acquisition still
fails, but `ILockScreenInfoPrivate` is valid.

For the standalone bridge only, v0.3.53e calls the original
`_EnsurePrivateLockApplicationHost()` first and changes only its return value
for the one exact callsite inside `_LoadOrUnloadMediaControls`. No host pointer
is fabricated or stored. LockApp then follows its own native media construction
path with its genuine `MainPage`, genuine `ILockScreenInfoPrivate`, and a null
`ILockApplicationHostPrivate` pointer.

This is deliberately scoped to the exact media-gate return address and requires
both the standalone bridge and active presentation latch. Stock/native LockApp
calls are unchanged. Additional passive hooks trace the legacy
`DesktopMediaControlsOverlay` and its ViewModel constructor used by this exact
MainPage path.
*/
// ==/WindhawkModReadme==

//
// v0.3.1 POSTMORTEM FIX:
//
//   v0.3.0 had two ABI bugs:
//     1) it queried IID_IInspectable but mislabeled/passed it as
//        ILogonUIDataContext, so Show() dispatched slot 3 to GetIids.
//     2) the LOGONUI_DATA_CONTEXT source-field order was wrong.
//
//   v0.3.1 uses the constructor-derived source layout and borrows the exact
//   classObject+0x08 ILogonUIDataContext subobject only after exact-build
//   vtable validation. The concrete owner stays alive through Terminate().
//
// v0.3.2 TRANSPORT / SESSION FIX:
//
//   v0.3.1 proved the corrected CLogonUIDataContext path:
//     - Show() returned S_OK
//     - LockApp received non-null wallpaper streams
//     - the normal wallpaper appeared
//
//   This revision changes only two surrounding safety/IPC details:
//     1) LogonUI detection is scoped to the current Windows session.
//        A LogonUI.exe belonging to another Fast User Switching session no
//        longer blocks this user's presentation test.
//     2) the Explorer -> LockApp dismissal event gets an explicit low-IL /
//        ALL APPLICATION PACKAGES-compatible security descriptor. LockApp is
//        AppContainer-isolated, so Explorer's default event DACL was not
//        sufficient for OpenEvent(EVENT_MODIFY_STATE).
//
//   No authentication/controller method is added or called.
//
// v0.3.3 TRANSPARENT BACKSTOP EXPERIMENT:
//
//   Static analysis of the matching LockController.dll/PDB shows that the
//   black surface exposed while LockApp slides upward is the standalone
//   BackstopWindow itself:
//
//     BackstopController::PrepareWindows
//       -> GetBackstopColor()                         (default 0xFF000000)
//       -> BackstopWindow + 0xC8
//
//     BackstopController::Show(false)
//       -> SetWindowCompositionAttribute(
//              WCA_ACCENT_POLICY / attribute 19,
//              ACCENT_ENABLE_GRADIENT,
//              color = BackstopWindow + 0xC8)
//
//   v0.3.3 changes only that per-instance color alpha for THIS standalone
//   VisualsController. It exact-build validates the BackstopController and
//   BackstopWindow vtables before touching the color field, and restores the
//   original field before canonical Terminate().
//
//   This does not call or emulate any Windows authentication/unlock method.
//
//   Also fixes repeated tests in a persistent LockApp.exe process by resetting
//   the observer's one-shot dismissal-signal state when a new options=8 image
//   synchronization begins.
//
// v0.3.4 DISABLE-BACKSTOP-ACCENT EXPERIMENT:
//
//   v0.3.3 proved that changing BackstopWindow+0xC8 from 0xFF000000 to
//   0x00000000 is NOT enough: the exposed area while LockApp moves upward
//   remains black.
//
//   Exact-build disassembly shows that BackstopController::Show(false)
//   still applies WCA_ACCENT_POLICY (attribute 19) with:
//       AccentState = 1
//       AccentFlags = 0x0D
//       GradientColor = BackstopWindow+0xC8
//
//   The BackstopWindow class itself is registered with NULL_BRUSH. Therefore
//   this revision disables that accent policy *after* the native Show()
//   succeeds, while leaving Windows' normal visual lifetime intact.
//
//   The native Show(false) policy is restored immediately before canonical
//   VisualsController::Terminate(). No authentication/controller method is
//   added, emulated, or forwarded.
//
// v0.3.6 LOCKAPP-NATIVE SWIPE-THRESHOLD BRIDGE:
//
//   v0.3.5a proved that VisualsController::OnBackstopPositionChanging()
//   is not called by this standalone presentation path.
//
//   Static analysis of the exact matching LockApp.exe/PDB found the native
//   precision-swipe decision inside MainPage::_OnViewChanging:
//
//       threshold = (MainPage+0x5C4 - 5.0f) * 0.65f
//       finalView = args->FinalView
//       finalOffset = finalView->VerticalOffset
//       reveal-intent branch requires:
//           MainPage+0x5C8 != 0
//           finalOffset > threshold
//           args->IsInertial == true
//
//   The constants 5.0f and 0.65f are the exact values compiled into this
//   LockApp build (RVA 0x009B2CB0 / 0x009B2CB4). This is not an invented
//   gesture threshold.
//
//   In stock Windows that native decision can continue through the real
//   controller/interop path. Our standalone VisualsController intentionally
//   has no real unlock/controller interop, so v0.3.6 bridges only the visual
//   reveal intent:
//
//       LockApp::_OnViewChanging native criterion
//           -> per-session AppContainer-writable named event
//           -> Explorer owner thread
//           -> disable only this standalone Backstop accent
//
//   LockApp's original _OnViewChanging always runs unchanged. The bridge does
//   not call RequestUnlock/Unlock/UpdateCredentialsRequired or Winlogon RPC.
//   Final dismissal still uses the native _OnViewChanged completion + normal
//   VisualsController::Terminate() path.
//
//// v0.3.7 NATIVE HIDE-OCCLUSIONS EXPERIMENT:
//
//   v0.3.6 proved that LockApp's live native manipulation threshold is observable and
//   that the AppContainer -> Explorer bridge works, but disabling only the
//   BackstopWindow accent still leaves a black surface visible.
//
//   Exact matching LockController.dll/PDB analysis shows that
//   VisualsController::HideOcclusions() (RVA 0x0000BCFC) is the native
//   presentation-side operation which obtains this VisualsController's
//   BackstopController and hides both the ordinary occlusion/backstop surface
//   and the BackstopController InputOcclusionWindow entries.
//
//   v0.3.7 therefore keeps all occlusions native/opaque until LockApp's
//   already-proven swipe-transition event, then calls Microsoft's own
//   VisualsController::HideOcclusions() on exactly this standalone
//   VisualsController instance.
//
//   No real controller, authentication, Winlogon, RequestUnlock, Unlock, or
//   UpdateCredentialsRequired path is called. Final _OnViewChanged still
//   triggers canonical VisualsController::Terminate()/Release cleanup.
//
//// v0.3.10 LIVE NATIVE MANIPULATION-THRESHOLD BRIDGE:
//
//   v0.3.9 identified the exact blocker in the standalone presentation.
//   The MainPage+0x20 vtable slot +0x108 resolves to RVA 0x002D76D0,
//   BaseLockScreenPage::_EnsurePrivateLockApplicationHost(). It returns false
//   here because this presentation intentionally has no real private host.
//
//   Stock _OnViewChanging normally continues from that host check by sampling
//   args->FinalView->VerticalOffset and scheduling lambda_352654. That lambda
//   uses the live bidirectional comparison:
//       threshold = (MainPage+0x5C4 - 5.0f) * 0.65f
//       UP when sampledOffset > threshold
//       DOWN when sampledOffset < threshold
//   with no IsInertial requirement.
//
//   v0.3.10 does not fake the private host. It locally observes the same exact
//   FinalView/VerticalOffset values and signals Explorer on the first live UP
//   crossing. Explorer then calls Microsoft's own presentation-only
//   VisualsController::HideOcclusions() on this standalone instance.
//
//   This revision intentionally validates only the UP transition. No real
//   controller/authentication state is created or forwarded.
//
//// v0.3.11 PRECISION-TOUCHPAD-ONLY LIVE THRESHOLD:
//
//   v0.3.10 proved the timing works, but the local bridge was too broad:
//   mouse and touchscreen drags also crossed the same FinalView threshold.
//
//   The exact LockApp pointer-press code classifies PointerDeviceType into
//   MainPage+0x6BC as follows on this build:
//       1 = mouse
//       2 = touch
//       4 = pen
//       5 = other/unknown explicit pointer type
//
//   Precision touchpad/direct-manipulation does not go through that explicit
//   pointer-press classification path and remains 0. The user's three-run
//   trace confirms exactly:
//       precision touchpad -> state6BC=0
//       touchscreen        -> state6BC=2
//       mouse              -> state6BC=1
//
//   Historical note: v0.3.11 used state6BC==0 as a temporary reveal filter.
//   Later stock-behavior testing showed that explicit mouse/touch drags should
//   reveal immediately; v0.3.14 corrects that policy.
//
//   This revision intentionally remains one-way (black -> desktop). The real
//   native lambda also has a DOWN notification path, but static analysis only
//   proves that the notification/state bit is reversed; it does not yet prove
//   that stock immediately re-shows the black occlusion surface. We therefore
//   do not invent a visual restore behavior here.
//
//// v0.3.12 STATE-PRESERVING REVEAL EXPERIMENT:
//
//   v0.3.11 got the input-modality split right:
//       state6BC == 0 -> precision touchpad/direct manipulation
//       state6BC == 1 -> mouse
//       state6BC == 2 -> touch
//
//   But its UP action used VisualsController::HideOcclusions(), which calls
//   BackstopController::Hide() and transitions the BackstopController state
//   from Showing(2) to Hidden(1). Static analysis of the real controller's
//   NotifyUserActivity path shows this is stronger than stock.
//
//   On the exact build:
//       LockScreenControllerImpl::NotifyUserActivity(arg 3/4)
//           -> BackstopController::NotifyUserActivity() RVA 0x0002DCB4
//           -> SyncShowingStateIfNecessary() RVA 0x0002DD70
//
//   SyncShowingStateIfNecessary() only re-runs BackstopController::Show(...)
//   while the Backstop state is still 2. v0.3.12 therefore tests a narrower
//   UP reveal that preserves state 2:
//       1) disable only the primary BackstopWindow WCA accent;
//       2) HideAllInputOcclusionWindowEntries() RVA 0x0000C2B4;
//       3) verify BackstopController+0x50 remains 2.
//
//   DOWN is intentionally not wired yet. If this keeps the same successful
//   PTP reveal, the next revision can feed the native DOWN transition into
//   BackstopController::NotifyUserActivity() and observe native resync.
//
//   No real controller/authentication state or Winlogon/LogonUI RPC is used.
//
// v0.3.13 BIDIRECTIONAL NATIVE-BACKSTOP RESYNC EXPERIMENT:
//
//   v0.3.12 proved that the state-preserving UP action works:
//       - primary BackstopWindow WCA accent disabled;
//       - input-occlusion entries hidden;
//       - BackstopController+0x50 remains 2 (showing).
//
//   The latest three-input trace also refined the state6BC interpretation.
//   state6BC==0 is NOT exclusively a precision-touchpad marker. It means the
//   current _OnViewChanging transition is not an explicit pointer-drag path.
//   That includes:
//       - precision-touchpad/direct-manipulation lazy reveal, and
//       - the programmatic transition started by MainPage::_MouseDismiss.
//   Historical note: v0.3.13 still kept explicit mouse/touch drags black.
//   That was an experimental policy and is corrected by v0.3.14; mouse click
//   classification remains useful because it has its own configurable mode.
//
//   Exact LockController.dll disassembly proves the stock DOWN path:
//       LockScreenControllerImpl::NotifyUserActivity(arg 3 or 4)
//           -> BackstopController::NotifyUserActivity()
//              RVA 0x0002DCB4
//
//   BackstopController::NotifyUserActivity() has no extra argument. It:
//       1) sets BackstopController+0x40 = 1 under its lock;
//       2) calls SyncShowingStateIfNecessary() at RVA 0x0002DD70.
//
//   SyncShowingStateIfNecessary() reads BackstopController+0x50 and, only
//   when it is still 2, re-runs BackstopController::Show() using the stored
//   presentation mode at BackstopController+0x30. Our dismissible Show(false)
//   path stores false there, so this is the exact native Backstop resync path
//   that follows the real LockApp DOWN notification.
//
//   v0.3.13 therefore keeps the v0.3.12 state-preserving UP action and adds
//   one local DOWN event. When the same state6BC==0 transition falls back
//   below the exact native threshold after an UP crossing, Explorer calls
//   BackstopController::NotifyUserActivity() on this standalone instance.
//
//   No real LockScreenController, ILockApplicationHostPrivate, Winlogon,
//   authentication state, RequestUnlock, Unlock, or UpdateCredentialsRequired
//   is created or called.
//
//// v0.3.14 CONFIGURABLE STOCK-STYLE REVEAL BEHAVIOR:
//
//   Correction from v0.3.11-v0.3.13 testing:
//       - explicit mouse DRAG: stock exposes Desktop immediately;
//       - explicit touch DRAG: stock exposes Desktop immediately;
//       - precision-touchpad/direct manipulation: stock keeps black until the
//         exact native FinalView threshold, then exposes Desktop;
//       - normal mouse CLICK dismissal: stock exposes Desktop during the
//         programmatic dismissal transition;
//       - once exposed, reversing below the threshold does not immediately
//         re-black the Desktop on the tested build.
//
//   v0.3.14 makes those behaviors configurable like the Battery/Volume mod.
//   Each input class defaults to "windows". The Windows profile for this exact
//   tested build currently resolves to:
//       precision touchpad/direct manipulation -> threshold
//       mouse drag                           -> immediate
//       touch drag                           -> immediate
//       pen drag                             -> immediate (profile default;
//                                                    not yet separately tested)
//       other explicit pointer drag          -> immediate
//       mouse-click _MouseDismiss            -> immediate
//
//   User-selectable modes are immediate / threshold / never. The threshold
//   keeps the exact native formula shape but exposes its two constants:
//       threshold = (metric - insetDip) * percent / 100
//   Defaults remain the native 5 DIP inset and 65 percent multiplier.
//
//   The experimental DOWN-resync bridge from v0.3.13 is removed. A dedicated
//   per-presentation lifecycle gate prevents stale _OnViewChanging callbacks
//   from a previous presentation from triggering the next one.
//
//   No real controller/authentication state, RequestUnlock, Unlock,
//   UpdateCredentialsRequired, or Winlogon/LogonUI RPC is touched.
//
//// ONE MOD, TWO PROCESS ROLES:
//
// explorer.exe:
//   - waits for LockController.dll to be lazily loaded
//   - exact-build validates it
//   - arms the one-shot VisualsController Stage 2 presentation test
//
// LockApp.exe:
//   - exact-build validates LockApp.exe + RSDS identity
//   - installs exact-build wallpaper/dismiss observers plus the native swipe-threshold visual bridge
//
// The active Explorer-side Stage 2 presentation intentionally DOES NOT call:
//   LockScreenDirector::CreateController
//   LockScreenControllerProxy::Lock
//   UpdateCredentialsRequired
//   AreCredentialsRequired
//   RequestUnlock
//   Unlock
//   Winlogon/LogonUI RPC
//
// The LockApp-side observer does NOT call or modify:
//   RequestUnlock
//   NotifyBeginUnlock
//   SignalUnlock
//   UpdateCredentialsRequired
//   AreCredentialsRequired
//   Winlogon/LogonUI RPC
//
// v0.3.53f MEDIA CHECKPOINT CLEANUP:
//
//   v0.3.53e runtime testing validated the narrow media gate:
//       * natural private-host acquisition remained false;
//       * only MainPage::_LoadOrUnloadMediaControls return RVA 0x001D8F07
//         was promoted false->true;
//       * DesktopMediaControlsOverlay constructed successfully with a genuine
//         MainPage, genuine ILockScreenInfoPrivate, and NULL
//         ILockApplicationHostPrivate;
//       * MTC CurrentSession became non-null and Microsoft's visibility getter
//         became true;
//       * normal standalone dismissal/Terminate remained clean.
//
//   This revision does NOT alter that behavior.
//
//   Cleanup only:
//       * remove the now-dead WTS session-lock query helper left behind after
//         the v0.3.53d rollback of the LockWorkStation crash experiment;
//       * use the MainPage::_LoadOrUnloadMediaControls start RVA in the exact
//         media-gate predicate so its diagnostic constant is no longer unused;
//       * refresh remaining live runtime version banners from v0.3.53d to
//         v0.3.53f.
//
//   The desktop-shell OSD is intentionally NOT hidden. Native-behavior work
//   must preserve the volume flyout while suppressing only the duplicate
//   desktop media-transport presentation.
//
//
// v0.3.53e NARROW STANDALONE MEDIA-GATE EXPERIMENT:
//
//   Exact-build static RE proved that MainPage::_LoadOrUnloadMediaControls(bool)
//   (RVA 0x001D8CC4) uses the protected MainPage vtable +0x108 slot, mapped to
//   BaseLockScreenPage::_EnsurePrivateLockApplicationHost(), as the single gate
//   before constructing the legacy DesktopMediaControlsOverlay.
//
//   Standalone naturally returns false because there is no real
//   LockApplicationHost.  For ONE exact caller only -- return RVA 0x001D8F07
//   inside _LoadOrUnloadMediaControls -- this revision calls the Microsoft
//   original first, then promotes false->true only while:
//       * the standalone bridge is enabled, and
//       * the standalone presentation is active.
//
//   It DOES NOT fabricate, store, or QI a private host.  The native MainPage
//   code consequently reads its still-null m_lockAppHostPrivate and passes:
//       MainPage*,
//       genuine ILockScreenInfoPrivate*,
//       nullptr ILockApplicationHostPrivate*
//   into Microsoft's own legacy DesktopMediaControlsOverlay constructor.
//
//   Static review corrected an earlier offset mistake: MediaControlsOverlayBase
//   stores MainPage / LockScreenInfoPrivate / LockApplicationHostPrivate at
//   base +0x158 / +0x160 / +0x168.  The derived overlay embeds that base at
//   +0x10, so derived +0x168 is MainPage -- NOT the private host.  The reviewed
//   media-overlay methods retain/release the private-host field but do not
//   invoke it; destruction null-checks it.  Therefore a narrowly scoped null
//   host experiment is substantially safer than faking a real host/controller.
//
//   Two new passive constructor hooks cover the legacy overlay actually created
//   by this MainPage path:
//       DesktopMediaControlsOverlay              RVA 0x0030DDB0
//       DesktopMediaControlsOverlayViewModel     RVA 0x0022B13C
//
//   No real lock/authentication state is entered or modified.
//
//
// v0.3.53d ROLLBACK OF EXPERIMENTAL REAL-LOCK CRASH HANDOFF:
//
//   Test D on v0.3.53c proved that calling LockWorkStation() while the
//   standalone VisualsController remains alive is not a safe/native-quality
//   handoff.
//
//   Two independent symptoms were observed:
//     * the Desktop can still flash during the workstation-lock desktop/
//       compositor transition even though the standalone Backstop is held;
//     * after the genuine native LockScreenController/VisualsController has
//       started, terminating the standalone VisualsController overlaps the
//       native controller lifetime and the real LockApp may fail to present,
//       after which Windows falls through to the sign-in UI.
//
//   Therefore the active LockWorkStation() crash handoff is DISABLED again.
//   Unexpected standalone LockApp death now restores the opaque standalone
//   Backstop and performs canonical standalone teardown only. This preserves
//   the presentation-only safety boundary while the genuine native crash
//   fallback is reverse-engineered statically.
//
//   Important: this is a presentation fallback, NOT an authentication
//   boundary. If LockApp dies, the Desktop may become visible after canonical
//   teardown. Do not treat standalone presentation as a secure lock.
//
//
// v0.3.53d FAIL-SECURE VISUAL-HANDOFF BARRIER:
//
//   v0.3.53b correctly called LockWorkStation() and correctly waited for
//   WTS_SESSIONSTATE_LOCK, but Test D proved that WTS "locked" becomes true
//   before Explorer has finished showing the genuine native lock Backstop.
//   The lab therefore tore down its own black Backstop about 0.28 s too early,
//   briefly exposing Desktop before the real lock presentation appeared.
//
//   This revision adds a second handoff barrier. After unexpected standalone
//   LockApp death:
//       1. restore/keep the lab Backstop opaque,
//       2. reset the standalone PresentationActive latch,
//       3. request LockWorkStation(),
//       4. wait for corrected WTS SessionFlags == LOCK,
//       5. ALSO wait for a successful non-lab VisualsController::Show()
//          observed after the lock request,
//       6. allow a short compositor settle interval,
//       7. only then Terminate() the standalone VisualsController.
//
//   The non-lab VisualsController::Show observer is already an exact-build,
//   pass-through hook required by the lab's arm sequence. The new signal is
//   observation-only; no native lock-controller method is synthesized.
//
//   LockApp-side bridge enablement is also tightened: runTest=true alone is
//   no longer enough. A LockApp process may use the standalone reveal/dismiss
//   bridge only while Explorer's PresentationActive latch is actually signaled.
//   This prevents the genuine LockApp launched by LockWorkStation() from
//   inheriting standalone bridge behavior merely because runTest remains true.
//
//
// v0.3.53b WTSINFOEX X64-LAYOUT FIX + UNCONDITIONAL LOCK REQUEST:
//
//   Test D exposed a fail-secure bug in v0.3.53a. The hand-written prefix for
//   WTSINFOEXW incorrectly assumed that Data.WTSInfoExLevel1 began immediately
//   after the 4-byte Level field. On the target x64 ABI the Data union is
//   8-byte-aligned, so there are 4 bytes of padding:
//       Level        @ +0x00
//       Data         @ +0x08
//       SessionId    @ +0x08
//       SessionState @ +0x0C
//       SessionFlags @ +0x10
//
//   v0.3.53a therefore read SessionState (WTSActive == 0) as SessionFlags and
//   falsely concluded that an unlocked active console session was already
//   WTS_SESSIONSTATE_LOCK. Because of that false pre-check it returned before
//   calling LockWorkStation(), then tore down the Backstop and exposed Desktop.
//
//   This revision corrects the x64 prefix layout, validates the returned
//   session id, and removes the pre-lock early-return entirely. Unexpected
//   LockApp death now ALWAYS requests LockWorkStation() first, then keeps the
//   opaque Backstop until the corrected WTS SessionFlags query confirms LOCK.
//   A pre-request WTS sample remains diagnostic only and can never authorize
//   teardown.
//
//
// v0.3.53a FORWARD-DECLARATION COMPILE FIX:
//
//   The first v0.3.53 source placed RestoreOpaqueBackstopForCrash() before the
//   definition of SetStandaloneBackstopAccentPolicy(), but did not provide a
//   prior declaration. Clang therefore rejected the otherwise-valid call with
//   use-of-undeclared-identifier. This revision adds the missing prototype only.
//   Crash-locking, Backstop, media-probe, exact-build, and safety semantics are
//   unchanged.
//
// v0.3.53a FAIL-SECURE LOCKAPP-DEATH HANDOFF + MEDIA ABI CORRECTION:
//
//   Two changes are made without altering the normal standalone presentation:
//
//   1) Unexpected standalone LockApp death no longer exposes the Desktop.
//      Explorer restores the native opaque Backstop first, calls the documented
//      LockWorkStation() API, and polls the current session's WTSSessionInfoEx
//      state until Windows reports WTS_SESSIONSTATE_LOCK. Canonical
//      VisualsController::Terminate()/Release runs only after that confirmation.
//      If confirmation cannot be obtained, the worker intentionally holds the
//      black Backstop until explicit stop/unload rather than failing open.
//
//   2) Static PDB/disassembly revalidation found that the existing passive
//      DesktopMediaControlsOverlaySV2 constructor hook had an incomplete ABI.
//      The exact constructor is:
//
//        DesktopMediaControlsOverlaySV2(
//          MainPage^,
//          lockframework::ILockScreenInfoPrivate*,
//          lockframework::ILockApplicationHostPrivate*)
//
//      v0.3.53a forwards all three original arguments unchanged and logs them.
//      The ViewModel constructor remains parameterless. This correction is
//      required before using stock media traces as evidence. A new pass-through
//      hook also records MediaControlsOverlayViewModelBase::CurrentSession::get
//      (RVA 0x002041D0) so stock media visibility can be correlated directly
//      with the presence of an MTC session.
//
//   Static media RE also establishes that IsMediaControlsOverlayVisible is
//   effectively gated by MediaControlsOverlayViewModelBase::CurrentSession plus
//   an internal suppression byte, while the overlay object itself is created
//   with both private lock-screen interfaces. No media/private-host object is
//   fabricated by this revision.
//
// v0.3.52 VALIDATED-CHECKPOINT DIAGNOSTIC CONSOLIDATION:
//
//   v0.3.51 closed the outstanding broker/platform-host questions on this exact
//   build. This revision therefore reduces diagnostic noise without changing
//   presentation behavior, target RVAs, hook semantics, or fail-closed build
//   validation.
//
//   Preserved:
//     - exact LockController identity + direct-edge/vtable validation
//     - exact provider identity + critical broker/server validation
//     - caller-classification/lifecycle/pass-through runtime hooks
//     - ILockAppHostPlatform live vtable cross-check
//     - exact PDB resolution for the small set of required symbols
//     - standalone presentation, reveal, dismissal and crash-lifetime behavior
//
//   Suppressed by default:
//     - multi-kilobyte LockController byte dumps
//     - provider implementation/helper byte dumps
//     - broad LockController PDB-neighborhood symbol spam
//
//   The legacy dump helpers remain available behind one internal diagnostic
//   constant so they can be re-enabled for a future RE question without
//   perturbing the validated runtime path.
//
//   No controller/authentication/query method is newly invoked by this cleanup.
//
//// v0.3.51 ISINITIALIZED A/B CLOSED + ILOCKAPPHOSTPLATFORM SEMANTICS:
//
//   v0.3.50 closes the broker-gate differential on the exact build:
//     genuine stock:
//       LockScreenControllerProxy::IsInitialized -> S_OK, initialized=1
//       CLockAppBrokerFactory::GetLockAppHost -> S_OK + non-null ILockAppHost
//     standalone presentation after native controller teardown:
//       LockScreenControllerProxy::IsInitialized -> 0x8007139F
//       CLockAppBrokerFactory::GetLockAppHost -> 0x8007139F + null
//
//   The same Proxy object can remain reachable after DestroyController while
//   its backing LockScreenControllerImpl has already been detached. Therefore
//   the broker's +0x90 IsInitialized gate is the exact operational-lifetime
//   discriminator, not a standalone LockApp/XAML property.
//
//   The matching LockAppBroker.dll/PDB plus the observed returned vtable also
//   settle the private platform interface:
//     ILockAppHostPlatform vtable RVA 0x447A8
//       +0x18 -> lockframework::CLockAppBrokerFactory::GetLockAppHost
//                RVA 0x0000F790
//       +0x28 -> lockframework::CLockAppBrokerFactory::IsWindowInLockZBand
//                RVA 0x0002B690
//
//   This makes ValidateCaller fallback semantics exact as well:
//     fallback +0x28 = IsWindowInLockZBand(coreWindow, &isAboveLockView)
//     and it can only promote the isAboveLockView/output#2 bucket.
//
//   The temporary Proxy::IsInitialized natural-call hook is removed now that
//   the A/B result is settled. Exact Proxy/Impl vtable validation remains.
//
//   This revision remains observation-only. It does not invoke IsInitialized,
//   GetLockAppHost, IsWindowInLockZBand, any controller/authentication method,
//   or any Winlogon/LogonUI RPC.
//
//// v0.3.50 ISINITIALIZED GATE + PROXY/IMPL VTABLE CORRECTION:
//
//   v0.3.49 produced the decisive exact-build correction:
//     LockScreenControllerImpl ILockAppHostEndpoint vtable RVA 0x77388
//     slot +0x90 -> RVA 0x45180
//     PDB: LockScreenControllerImpl::IsInitialized(BYTE*)
//
//   Historical static LockController mapping also gives the corresponding
//   LockScreenControllerProxy interface vtable at RVA 0x79728:
//     +0x80 -> IsAppViewRunningAsLockOrAboveLock
//     +0x90 -> IsInitialized
//     +0xA0 -> ShouldRequireSecureGesture
//
//   Therefore the exact LockAppBroker GetLockAppHost gate is IsInitialized,
//   not ShouldRequireSecureGesture. This revision validates both Proxy and Impl
//   +0x90 entries against the exact build, validates Proxy +0xA0 separately,
//   and moves the pass-through natural-call observer to
//   LockScreenControllerProxy::IsInitialized.
//
//   It also removes the now-unused v0.3.48
//   ProbeControllerProxyShouldRequireSecureGesture_Hook, eliminating the
//   clang -Wunused-function warning.
//
//   No query is invoked by the mod. The IsInitialized observer only forwards
//   Windows' natural call and records HRESULT + returned BYTE.
//
// v0.3.49 ILOCKAPPHOSTENDPOINT +0x90 DISPATCH OBSERVER:
//
//   v0.3.48 proved the stock/standalone GetLockAppHost split, but its new
//   secure-gesture hook watched LockScreenControllerProxy::ShouldRequireSecureGesture.
//   No natural calls reached that proxy entry. The exact LockAppBroker reduction
//   actually calls ILockAppHostEndpoint vtable +0x90 on the controller endpoint.
//
//   This revision therefore reads the exact validated
//   LockScreenControllerImpl::ILockAppHostEndpoint vtable at RVA 0x77388,
//   resolves slot +0x90 directly from the mapped Microsoft vtable, validates that
//   target remains inside this exact LockController image, and passively hooks
//   that dispatch entry. PDB enumeration also reports the exact decorated symbol
//   if the public symbols name the resolved target.
//
//   The observer only forwards Windows' natural call and records HRESULT + BYTE.
//   It never invokes the endpoint itself and adds no authentication, controller,
//   unlock, credential, or Winlogon/LogonUI action.
//
// v0.3.48 LOCKAPPBROKER GETLOCKAPPHOST STATIC REDUCTION + SECURE-GESTURE OBSERVER:
//
//   Offline analysis of the exact matching LockAppBroker.dll/PDB pair resolves
//   the standalone 0x8007139F branch inside
//   lockframework::CLockAppBrokerFactory::GetLockAppHost (RVA 0xF790).
//   The broker obtains ImmersiveShell's ILockScreenDirector, calls its
//   read-only GetController method, QIs the returned ILockAppHost for
//   ILockAppHostEndpoint, then calls endpoint vtable +0x90. v0.3.48 initially
//   associated that semantic with the similarly named Proxy entry; v0.3.49
//   corrects the observer to the actual endpoint vtable dispatch. S_OK with
//   FALSE is deliberately translated to HRESULT_FROM_WIN32(ERROR_INVALID_STATE);
//   TRUE returns the current ILockAppHost.
//
//   This revision adds one Explorer-side pass-through observer for the exact
//   ShouldRequireSecureGesture symbol so natural stock/standalone broker calls
//   can confirm the returned Boolean without invoking the query ourselves.
//   No authentication, credential mutation, unlock, controller creation, or
//   Winlogon/LogonUI RPC path is added.
//
// v0.3.47 EARLY LOCKAPP PROVIDER ARM + ORIGINAL-IMAGE SNAPSHOT:
//
//   v0.3.46 captured the complete genuine-stock RuntimeBroker transaction,
//   but the LockApp-local 12-hook provider observer still armed after the
//   initial stock host acquisition because it emitted the large static byte
//   map before Wh_ApplyHookOperations().
//
//   This revision removes that remaining observer race. After exact provider
//   and twinapi identity/ordinal checks, LockApp snapshots the original mapped
//   provider image, queues/applies all 12 existing pass-through hooks first,
//   reports READY, and only then emits the large static diagnostics from that
//   immutable snapshot. RuntimeBroker uses the same snapshot mechanism for its
//   post-arm static map, so entrypoint dumps remain Microsoft's original bytes
//   even though the live functions are already hooked.
//
//   The snapshot is read-only diagnostic evidence, is never executed, and is
//   freed immediately after the deferred map is emitted. If allocation fails,
//   runtime observation still arms and the bulk static dump is skipped.
//
//   No private broker method is invoked by the mod. No authentication,
//   credential, secure-lock, RequestUnlock/Unlock, or Winlogon/LogonUI RPC
//   path is added.
//
// v0.3.46 PLATFORM-HOST SYMBOL + EARLY BROKER ARM:
//
//   v0.3.45 located the standalone failure exactly one layer deeper:
//   _GetLockPlatformHost succeeds and returns an object from lockappbroker.dll,
//   but GetLockAppHost then receives HRESULT_FROM_WIN32(ERROR_INVALID_STATE)
//   from that object's vtable +0x18 method. The naturally returned platform
//   host also exposes a +0x28 method in the same module.
//
//   This revision remains observation-only and makes two targeted changes:
//
//     1) RuntimeBroker validates the exact provider identity and a small set
//        of critical original call/byte edges, then applies the five existing
//        pass-through broker-server hooks BEFORE emitting the large static
//        diagnostic byte map. This removes the startup race that caused the
//        first genuine-stock Create/Validate transaction to occur before the
//        v0.3.45 hooks became active.
//
//     2) On the first naturally returned platform-host object, a detached
//        symbol-only worker takes a temporary reference to the already-loaded
//        owner module and resolves exact public PDB symbols for vtable +0x18
//        and +0x28. It never calls either slot.
//
//   No private broker method is invoked by the mod. No authentication,
//   credential, secure-lock, RequestUnlock/Unlock, or Winlogon/LogonUI RPC
//   path is added.
//
// v0.3.45 BROKER-SERVER PASSIVE TRACE:
//
//   v0.3.44 proved an instrumentation-placement issue: the provider DLL copy
//   loaded inside LockApp.exe is the COM client-side copy. The naturally
//   executing CLockFrameworkBrokerFactory::ValidateCaller /
//   CreateLockApplicationHost and PlatformInteropLockAppHost methods run in
//   the out-of-process LockAppBroker server, so LockApp-local hooks never saw
//   those calls.
//
//   This revision adds RuntimeBroker.exe as an observation-only process role.
//   It waits for the exact matching Windows.ApplicationModel.LockScreen.dll
//   to appear, validates its timestamp/SizeOfImage/RSDS identity, then installs
//   ONLY five pass-through hooks in that broker process:
//
//       CLockFrameworkBrokerFactory::CreateLockApplicationHost
//       CLockFrameworkBrokerFactory::ValidateCaller
//       CallerIdentity::GetCoreWindowHandleForCurrentThread
//       PlatformInteropLockAppHost::GetLockAppHost
//       PlatformInteropLockAppHost::_GetLockPlatformHost
//
//   No broker method is invoked by the mod. The hooks observe naturally
//   occurring calls and forward the Microsoft originals unchanged. No
//   window-service registration/query hook, authentication transition,
//   RequestUnlock/Unlock, credential update, or Winlogon/LogonUI RPC is
//   introduced in the RuntimeBroker role.
//
// v0.3.44 PLATFORMINTEROP HOST-ACQUISITION PASSIVE TRACE:
//
//   v0.3.40-v0.3.43 closed the caller-classification path and proved that a
//   standalone LockApp is rejected before Explorer's
//   IsAppViewRunningAsLockOrAboveLock callback is ever reached. The remaining
//   earliest divergence is inside
//   PlatformInteropLockAppHost::GetLockAppHost().
//
//   This revision adds two exact-build PASSIVE/pass-through provider hooks:
//
//       PlatformInteropLockAppHost::_GetLockPlatformHost @0x4330
//       PlatformInteropLockAppHost::GetLockAppHost      @0x4504
//
//   Both hooks only observe naturally occurring Windows calls and immediately
//   forward the original unchanged. The inner _GetLockPlatformHost result is
//   correlated per-thread with the enclosing GetLockAppHost call so the log
//   distinguishes:
//
//       (A) platform-host acquisition itself failed, or
//       (B) platform-host acquisition succeeded but its vtable +0x18 method
//           rejected the calling LockApp view.
//
//   Static original-byte validation also proves the exact inner call
//   0x4531 -> 0x4330, the vtable +0x18 load at 0x454D, and the explicit
//   special-case HRESULT 0x8007139F (HRESULT_FROM_WIN32(ERROR_INVALID_STATE))
//   in GetLockAppHost. When _GetLockPlatformHost succeeds, the hook passively
//   records the returned interface vtable and the +0x18/+0x28 method owners;
//   neither virtual method is invoked by the mod.
//
//   No broker/platform-host method, classifier, authentication operation,
//   registration, unlock, credential transition, or Winlogon RPC is newly
//   invoked or modified by this revision.
//
//// v0.3.43 FAIL-SECURE WORKSTATION LOCK + SYNCHRONIZE-ONLY WATCHDOG:
//
//   The v0.3.42 deterministic self-kill run validated the standalone
//   LockApp process-lifetime watchdog: after the process object signaled,
//   Explorer immediately reached canonical VisualsController cleanup and
//   returned to the Desktop. A brief black frame remained because the XAML
//   surface vanished before the native black Backstop was torn down.
//
//   v0.3.43 removes the lab-only PROCESS_TERMINATE setting/code again. The
//   observed LockApp handle is SYNCHRONIZE-only. When that handle signals
//   before normal dismissal, the owner thread now best-effort disables the
//   standalone Backstop WCA accent and hides input-occlusion entries while
//   preserving Backstop state, then keeps that Desktop-exposed state through
//   VisualsController::Terminate(). No real lock/authentication transition is
//   requested.
//
// v0.3.42 DETERMINISTIC STANDALONE LOCKAPP CRASH TEST:
//
//   Adds one opt-in lab-only setting, crashTestKillStandaloneLockAppAfterMs.
//   When nonzero, it is honored only if no current-session LockApp existed
//   before the standalone presentation began. After the fresh LockApp signals
//   the version-specific Ready event, Explorer opens that exact PID with
//   SYNCHRONIZE | PROCESS_TERMINATE. Once the configured delay expires, the
//   owner thread calls TerminateProcess on that already-validated PID exactly
//   once, then waits for the process handle to become signaled. The existing
//   lifetime-watchdog branch performs immediate canonical presentation cleanup.
//
//   This is intentionally narrower than launching arbitrary UIAccess tools on
//   the lock screen: it can terminate only the fresh standalone LockApp observed
//   by this lab run. A resident/native LockApp disables the crash injection.
//
// v0.3.41 CALLER-VALIDATION CLOSURE + LOCKAPP-DEATH CLEANUP:
//
//   The clean v0.3.40 A/B produced the decisive stock classifier result:
//
//       appId = Microsoft.LockApp_cw5n1h2txyewy!WindowsDefaultLockScreen
//       isLockControllingView = 1
//       isAboveLockView       = 0
//
//   The clean standalone run repeatedly returned S_OK + null from
//   CLockApplicationHostFactory::_GetForCurrentViewInternal, but produced
//   ZERO LockScreenControllerImpl::IsAppViewRunningAsLockOrAboveLock calls.
//   That hook is unconditional when stockProbeLogging is enabled, regardless
//   of stockProbeIncludeStandalone.
//
//   Re-reading the exact server implementation makes the missing callback
//   decisive. In CLockFrameworkBrokerFactory::ValidateCaller:
//
//       PlatformInteropLockAppHost::GetLockAppHost() @ 0x64B8
//           FAILED -> 0x667F
//                  -> both classification outputs remain zero
//                  -> *valid = false
//                  -> return S_OK
//
//   By contrast, later QI/endpoint failures propagate failure HRESULTs, and
//   endpoint-success/both-false necessarily executes the classifier callback.
//   Therefore the standalone S_OK+null path is rejected BEFORE the endpoint
//   classifier because server-side GetLockAppHost fails; CreateLockApplicationHost
//   sees valid=false, skips host construction, and returns S_OK + null.
//
//   This revision also implements the presentation-only crash recovery noted
//   during manual testing: after a fresh standalone LockApp signals the
//   version-specific Ready event, Explorer opens that process with SYNCHRONIZE
//   only and waits on its lifetime alongside stop/dismiss/reveal. Unexpected
//   LockApp death now triggers immediate canonical VisualsController cleanup
//   instead of waiting for durationMs. It does NOT escalate to a secure lock.
//
// v0.3.40 LOCK / ABOVE-LOCK CALLER-CLASSIFICATION A/B TRACE:
//
//   v0.3.39 resolved the previously anonymous controller+0x78 / vtable+0x58
//   method to the exact matching AboveLockAppHost public symbol:
//
//       CAboveLockActivationManager::IsAppViewRunningAboveLock(
//           PCWSTR appId, uint64_t view, int* result)
//
//   Together with the matching LockController PDB and the provider's original
//   ValidateCaller bytes, the two endpoint outputs are now named exactly:
//
//       output #1 = isLockControllingView
//                   <- VisualsController::IsControllingAppView
//
//       output #2 = isAboveLockView
//                   <- CAboveLockActivationManager::IsAppViewRunningAboveLock
//
//   The provider stack map is also unambiguous: endpoint output #1 is the
//   DWORD at [rsp+0x48], output #2 is the DWORD at [rsp+0x34].  If both are
//   false, the existing fallback may only promote [rsp+0x34] to 1; the final
//   ValidateCaller result is therefore:
//
//       valid = isLockControllingView || isAboveLockView
//
//   v0.3.40 adds one observation-only Explorer hook at the exact-build
//   LockScreenControllerImpl::IsAppViewRunningAsLockOrAboveLock entry
//   (RVA 0x22F90).  It logs Microsoft's naturally occurring calls before and
//   after forwarding the original unchanged, including appId/view, HRESULT,
//   the two now-named outputs, and whether the standalone lab is currently
//   running.  This lets a clean stock + standalone A/B directly prove which
//   caller classification differs, without invoking the classifier ourselves.
//
//   No classifier, endpoint, AboveLockAppHost method, authentication
//   operation, registration, unlock, credential transition, or Winlogon RPC
//   is newly invoked or modified by this revision.
//
// v0.3.39 ABOVELOCKAPPHOST SECONDARY-CLASSIFIER SYMBOL MAP:
//
//   v0.3.38 passively observed the still-unresolved controller+0x78 /
//   vtable+0x58 method on a genuine Windows controller instance.  The method
//   does not belong to LockController.dll: its exact owner is
//   C:\Windows\System32\AboveLockAppHost.dll, RVA 0x0001E250.
//
//   That closes the semantic split at the module level:
//     * output #1 comes from VisualsController::IsControllingAppView;
//     * output #2 is delegated to the AboveLockAppHost component.
//
//   This revision remains PASSIVE.  It keeps the already-loaded owner module
//   referenced long enough for a detached diagnostic thread to ask Windhawk's
//   symbol resolver for the exact public-PDB symbol at the observed slot
//   address.  It also logs the owner's PE timestamp/SizeOfImage and, when no
//   exact symbol exists, the nearest lower public symbol for provenance.
//
//   The virtual slot is never called.  No controller query, endpoint method,
//   authentication operation, registration, unlock, or credential-state
//   transition is invoked or modified.
//
// v0.3.38 CONTROLLER QUERY SEMANTIC / SECONDARY-SLOT MAP:
//
//   v0.3.38 resolved the two previously anonymous direct helpers through the
//   matching LockController PDB:
//
//       0x48CDC = VisualsController::IsControllingAppView(
//                      PCWSTR appId, HWND hwnd, bool* result)
//
//       0x6FF38 = IsShellCaller(PCWSTR appId, HWND hwnd)
//
//   Therefore the first output of
//   LockScreenControllerImpl::IsAppViewRunningAsLockOrAboveLock is no longer
//   an anonymous "primary" result: it is exactly the boolean produced by
//   VisualsController::IsControllingAppView.  IsCallerOnLock first accepts
//   IsShellCaller, otherwise ORs that controlling-app-view result with the
//   still-unresolved second controller query.
//
//   The remaining semantic question is the second output.  Static bytes show
//   it comes from controller+0x78, virtual slot +0x58, but do not name that
//   interface method.  v0.3.38 stays PASSIVE and resolves only that missing
//   identity from an already-running genuine controller instance:
//
//     * the existing observation-only
//       LockScreenControllerImpl::NotifyUserActivity hook reads this+0x78;
//     * it reads the object's vtable +0x58 method pointer without calling it;
//     * it logs the owning module/RVA;
//     * if the method belongs to the exact LockController image, a detached
//       one-shot diagnostic thread enumerates the already-required PDB and
//       logs any exact symbol(s) at that address.
//
//   No controller query, virtual slot, endpoint method, authentication
//   operation, registration, unlock, or credential-state transition is
//   invoked or modified by this diagnostic.
//
// v0.3.37 CONTROLLER QUERY OUTPUT / HELPER MAP:
//
//   v0.3.36 validated both proxy forwarding edges and captured the complete
//   forwarded implementations. Offline disassembly establishes the concrete
//   output/reduction shape without invoking either query:
//
//       forwarded IsAppViewRunningAsLockOrAboveLock @0x22F90
//         - initializes both int outputs to zero;
//         - calls a primary classifier at 0x48CDC with the identity/string,
//           CoreWindow and a local byte result;
//         - if that byte is false, it can consult a secondary object stored at
//           controller+0x78 through vtable slot +0x58;
//         - writes the primary byte to output #1 and the secondary boolean to
//           output #2.
//
//       forwarded IsCallerOnLock @0x62220
//         - first tries a direct helper at 0x6FF38;
//         - otherwise calls the 0x22F90 two-output query;
//         - reports true when EITHER output is non-zero.
//
//   The semantic ordering of the two outputs is still intentionally unnamed.
//   v0.3.37 therefore remains fully PASSIVE and narrows the next static step:
//     * validate the direct edges 0x230F9->0x48CDC, 0x6225C->0x6FF38, and
//       0x62299->0x22F90 from original bytes;
//     * dump bounded helper windows at 0x48CDC and 0x6FF38;
//     * while the already-required LockController PDB enumeration is running,
//       log exact/nearby private symbols around the forwarded/helper RVAs.
//
//   v0.3.36 also showed that provider RVA 0x53018 starts with a NUL wide
//   character. The 0x49B0 identity helper uses it as an empty-string/default
//   sentinel; following bytes are adjacent constants, not a SYSAPPID format
//   string. The data dump is retained under the corrected label.
//
//   No query, endpoint method, helper, authentication operation, registration,
//   unlock, or credential-state transition is invoked or modified.
//
// v0.3.36 FORWARDED CONTROLLER QUERY IMPLEMENTATION MAP:
//
//   v0.3.35 proved that the two exact LockController query symbols we dumped
//   are thin proxy wrappers, rather than the implementations that decide the
//   results.  Their original bytes expose two direct forwarding edges:
//
//       Proxy::IsAppViewRunningAsLockOrAboveLock
//           call @0x155E5 -> forwarded target @0x22F90
//
//       Proxy::IsCallerOnLock
//           call @0x5A3CB -> forwarded target @0x62220
//
//   This revision remains fully PASSIVE.  After the exact LockController
//   timestamp/SizeOfImage check, it validates both E8 rel32 edges against the
//   expected targets.  Only when both original-byte edges match does it dump
//   bounded 0x400-byte windows beginning at 0x22F90 and 0x62220 for offline
//   disassembly.  The bounds are diagnostic windows, not claimed symbol
//   sizes.  The existing proxy windows remain in the log as provenance.
//
//   The provider-side v0.3.35 identity helper is now known to contain its full
//   function body through the 0x50FA return.  v0.3.36 additionally dumps a
//   tiny read-only data window at provider RVA 0x53018, referenced by that
//   helper while constructing the SYSAPPID-derived identity string.  It does
//   not query a token, controller, endpoint, platform host, or authentication
//   state.
//
//   No controller query, endpoint method, fallback method, authentication
//   operation, registration, unlock, or credential-state transition is
//   invoked or modified by these diagnostics.
//
// v0.3.35 IDENTITY / CONTROLLER QUERY MAP:
//
//   v0.3.34 statically validated the complete provider-side endpoint/fallback
//   call shape.  In particular, ValidateCaller obtains an identity/string,
//   obtains the calling CoreWindow, queries ILockAppHostEndpoint, and invokes
//   its +0x80 IsAppViewRunningAsLockOrAboveLock method with two int outputs.
//   If both are zero it can fall back through _GetLockPlatformHost and an
//   unresolved platform-host +0x28 query.
//
//   This revision stays fully observational and narrows the remaining names:
//     * extend the 0x49B0 identity helper dump through 0x5200 so the
//       WIN://SYSAPPID/token-security-attribute branch and function epilogue
//       are captured in one bounded window;
//     * decode/log the two _GetLockPlatformHost GUIDs at 0x526D8 and 0x527A0,
//       while intentionally leaving the second interface name unresolved;
//     * dump the exact-PDB-bounded LockController implementations of
//       LockScreenControllerProxy::IsAppViewRunningAsLockOrAboveLock
//       [0x15580,0x15640) and LockScreenControllerProxy::IsCallerOnLock
//       [0x5A370,0x5A420) from the already exact-build-validated module.
//
//   No controller query, endpoint method, fallback method, authentication
//   operation, registration, unlock, or credential-state transition is
//   invoked or modified by these diagnostics.
//
//// v0.3.34 ENDPOINT / FALLBACK QUERY MAP:
//
//   v0.3.33 proved that ValidateCaller QIs the exact IID
//   {A79322C5-4826-4038-A97E-678BDF944375}.  The matching exact-build
//   LockController PDB identifies that interface as ILockAppHostEndpoint and
//   identifies its +0x80 method as:
//
//       LockScreenControllerProxy::IsAppViewRunningAsLockOrAboveLock
//
//   Its decorated signature is ABI-compatible with the provider call setup:
//
//       HRESULT method(PCWSTR, uint64_t, int*, int*)
//
//   v0.3.34 remains PASSIVE and validates the surrounding original-byte map:
//
//       ValidateCaller -> identity/string helper @0x49B0     call @0x63E0
//       ValidateCaller -> GetCoreWindowHandle... @0x5FF4    call @0x643C
//       ValidateCaller -> GetLockAppHost @0x4504            call @0x64B8
//       ILockAppHostEndpoint method load +0x80               insn @0x6574
//       fallback -> _GetLockPlatformHost @0x4330            call @0x2D18C
//       fallback platform-host method load +0x28             insn @0x2D1AC
//
//   The two +0x80 result integers are deliberately left unnamed until their
//   exact parameter ordering is proven.  Likewise the platform-host +0x28
//   fallback method is left unnamed.  This revision adds bounded byte dumps
//   for _GetLockPlatformHost, GetLockAppHost, and the 0x49B0 identity helper
//   so the remaining names can be resolved offline without invoking them.
//
//   No endpoint method, fallback method, helper, authentication operation, or
//   controller transition is called or modified by the lab.
//
// v0.3.33 BROKER-VALIDATION HELPER MAP:
//
//   The v0.3.32 static server dump established the exact local implementation
//   shape behind the remote broker interface:
//
//       CLockFrameworkBrokerFactory::CreateLockApplicationHost @0x6190
//         *outHost = null
//         ValidateCaller(&valid)                     call @0x61F1
//         if (FAILED(hr)) return hr
//         if (valid) helper @0x1AC08(outHost)         call @0x6231
//         return S_OK
//
//   and the matching ValidateCaller body contains the following exact-build
//   helper edges / interface data references:
//
//       early prerequisite helper        @0x60A0   call @0x630E
//       GetCoreWindowHandle...            @0x5FF4   call @0x643C
//       PlatformInterop GetLockAppHost     @0x4504   call @0x64B8
//       QI-like IID data                   @0x52730  loaded @0x64DF
//       platform interface method +0x80              call @0x657B
//       fallback boolean helper            @0x370A0  call @0x664B
//       fallback result helper             @0x2D160  call @0x6665
//
//   v0.3.33 remains PASSIVE. Before provider hooks are applied it:
//
//       1) verifies the four helper E8 edges, the Create->Validate edge, and
//          the IID RIP-relative load against the original Microsoft image;
//       2) emits bounded original-byte dumps beginning exactly at 0x60A0,
//          0x1AC08, 0x370A0, and 0x2D160 for offline disassembly;
//       3) logs and byte-dumps the exact 16-byte IID stored at provider
//          RVA 0x52730, without QueryInterface-ing it or invoking any helper.
//
//   No helper is called by the lab. No validation result is changed, no host is
//   fabricated, no window service is registered by the lab, and no
//   authentication/controller transition is touched.
//
// v0.3.32 REMOTE-BROKER SERVER-IMPLEMENTATION BYTE MAP:
//
//   The clean v0.3.31 A/B closed the client-side branch question:
//
//       stock:
//         CoreQueryWindowService @0x160F3 -> miss/null
//         helper @0x2CB78 from 0x1643A -> AL=0
//         remote broker +0x30 returns a non-null host
//         CoreRegisterWindowService @0x1686A -> S_OK
//
//       standalone:
//         same CoreQueryWindowService miss/null
//         same helper @0x2CB78 -> AL=0
//         same COM proxy vtable and same combase.dll +0x30 dispatch target
//         _GetForCurrentViewInternal -> S_OK + null host
//         no CoreRegisterWindowService call
//
//   Therefore the first real stock-vs-standalone decision is no longer in
//   _GetForCurrentViewInternal itself.  Both client-side paths call the same
//   private broker interface method.  The broker proxy's +0x30 slot dispatches
//   through combase.dll, while the exact provider's local server-side WCI
//   implementation maps slot 6/+0x30 to:
//
//       CLockFrameworkBrokerFactory::CreateLockApplicationHost  RVA 0x6190
//
//   and slot 7/+0x38 to:
//
//       CLockFrameworkBrokerFactory::ValidateCaller             RVA 0x6290
//
//   v0.3.32 remains PASSIVE. Before any provider hooks are applied it:
//
//       1) validates/logs the exact local server WCI vtable entries for
//          CreateLockApplicationHost and ValidateCaller;
//       2) emits a bounded original-byte dump spanning provider RVA
//          [0x6100, 0x6900), covering both server-side implementations;
//       3) scans only that bounded original-byte range for direct E8 calls to
//          ValidateCaller, so the server-side validation edge can be located
//          without executing or invoking the broker implementation.
//
//   The existing client-side hooks remain observation-only.  The lab does not
//   invoke CreateLockApplicationHost or ValidateCaller, does not fabricate a
//   host, does not register a window service itself, and does not touch an
//   authentication/controller transition.
//
// v0.3.31 BRANCH-SELECTOR + BROKER-SLOT DIFFERENTIAL PROBE:
//
//   A clean fresh-LockApp v0.3.30 A/B reproduced the decisive split with no
//   process-local contamination:
//
//       stock first query @0x160F3 -> 0x80040155/null
//       stock register @0x1686A    -> S_OK -> non-null host
//
//       standalone same query @0x160F3 -> 0x80040155/null
//       standalone never enters CoreRegisterWindowService -> null host
//
//   The complete v0.3.30 dump also narrows the post-query decision to two
//   passive observables.  After the query miss, both paths reach a direct call
//   to provider RVA 0x2CB78 with RCX=&provider+0x67D68.  The return byte is
//   immediately tested at 0x1643F/0x16441; AL==0 selects the branch beginning
//   at 0x1671D that eventually reaches the observed stock registration at
//   0x1686A.
//
//   The 0x1671D branch obtains a method pointer from [object-vtable+0x30], calls
//   it with (object, &localOutput), then registers only when that output object
//   is non-null.  The exact semantic identity of the helper and of that
//   interface object is intentionally NOT asserted yet.
//
//   v0.3.31 therefore remains PASSIVE and adds only:
//       1) an exact-build pass-through hook at provider RVA 0x2CB78 which logs
//          its raw RCX, exact direct-callsite RVA, and returned AL;
//       2) a read-only snapshot of the object returned by
//          _EnsurePrivateBrokerStatics, including vtable+0x30 target and the
//          owning module/RVA for that target;
//       3) a bounded original-byte dump from _GetForCurrentViewInternal entry
//          through the actually observed second register xref, so the origin
//          of the local object later used at [rsp+0x38] can be reconstructed;
//       4) suppression of unchanged CoreQueryWindowService spam after the first
//          six matching calls while still surfacing any later non-null result.
//
//   No branch is forced, no window service is registered by the lab, no
//   private host is fabricated, and no authentication/controller endpoint is
//   called.
//
// v0.3.30 FRESH-LOCKAPP A/B + COMPLETE REGISTER-XREF DUMP:
//
//   v0.3.29 proved the genuine stock creation path uses the SECOND
//   CoreRegisterWindowService callsite at provider RVA 0x1686A. The first
//   diagnostic bulk dump ended after the first register xref (0x165BE), so it
//   did not include the actually executed registration branch.
//
//   v0.3.30 therefore spans the byte dump through the highest in-function
//   CoreRegisterWindowService xref, covering the observed 0x1686A stock path.
//
//   It also protects the A/B experiment from process-local contamination.
//   When passive stock logging + includeStandalone are enabled, standalone now
//   FAILS CLOSED if a current-session LockApp.exe is already resident. A stock
//   LockApp can retain the public host/window service into the later standalone
//   presentation, which invalidates the clean differential and can leave the
//   wallpaper/image surface in the same stale state observed in v0.3.29.
//
//   Correct clean sequence:
//       stock runTest=false -> dismiss -> terminate LockApp.exe ->
//       reload/re-arm mod with runTest=false -> wait READY/ARMED ->
//       toggle runTest false -> true.
//
//   No authentication/controller transition or window service is fabricated.
//
//
// v0.3.30 WINDOW-SERVICE REGISTRATION-BRANCH / CALLSITE PROBE:
//
//   v0.3.28a produced the first decisive OS-provider differential:
//
//       genuine stock:
//           GetCoreWindowHandleForCurrentThread -> S_OK
//           CoreQueryWindowService              -> 0x80040155 / null
//           CoreRegisterWindowService           -> S_OK
//           _GetForCurrentViewInternal          -> non-null host
//
//       standalone:
//           GetCoreWindowHandleForCurrentThread -> S_OK
//           CoreQueryWindowService              -> 0x80040155 / null
//           CoreRegisterWindowService           -> NOT CALLED
//           _GetForCurrentViewInternal          -> null host
//
//   The two paths therefore match through the initial window-service lookup.
//   The first proven divergence is the provider's decision to enter or skip its
//   registration branch after that lookup misses.
//
//   v0.3.30 remains PASSIVE.  It adds exact-build diagnostics only:
//
//       A) record the provider-relative return/callsite RVA for the provider
//          helper and twinapi window-service hooks;
//
//       B) scan executable provider sections for RIP-relative indirect calls to
//          the exact CoreQuery/CoreRegister/CoreUnregister IAT slots;
//
//       C) dump a bounded exact-memory byte window spanning the query/register
//          callsites when both are found inside the known
//          _GetForCurrentViewInternal diagnostic range.
//
//   The byte dump is observational and is intended for offline disassembly of
//   the branch between query miss and registration.  No internal basic block is
//   hooked, patched, or executed manually.
//
//   The FastCheck first register argument is now logged as rawArg0 instead of
//   being mislabeled as `this`; v0.3.28a showed that value is not a plausible
//   factory pointer.  Forwarding ABI/behavior is unchanged until its exact
//   signature is re-proven.
//
// v0.3.28a FORWARD-DECLARATION COMPILE FIX:
//
//   The recovered v0.3.28 artifact contained the intended provider probe, but
//   GetPrivateLockScreenInfo_Hook called ScheduleProviderProbeInstall() before
//   that function had been declared. C++ therefore rejects the file with an
//   undeclared-identifier error even though the implementation appears later.
//
//   v0.3.28a adds the missing forward declaration only. Provider/caller/service
//   hook targets, ABIs, exact-build identities, and passive behavior are unchanged.
//
// v0.3.28 LOCKAPPLICATIONHOST PROVIDER DIFFERENTIAL PROBE:
//
//   v0.3.27 exhausted the LockApp-local activation-state branch: genuine stock
//   and cold standalone both use the same OnLaunched -> _Activate route, the
//   same activation-interface vtables, private LockScreenInfo succeeds in both,
//   and the exact BaseLockScreenPage state remains:
//
//       m_isLockScreenActivated = false
//       m_lockInstanceType      = 0
//
//   The only decisive split remains LockApplicationHost::GetForCurrentView:
//       stock      -> non-null
//       standalone -> null
//
//   Registry + exact DLL/PDB analysis identifies the WinRT provider as:
//
//       C:\Windows\System32\Windows.ApplicationModel.LockScreen.dll
//
//   Exact provider symbols:
//       CLockApplicationHostFactory::_GetForCurrentViewInternal  RVA 0x15AD0
//       CLockApplicationHostFactory::_FastCheckLockedAndDefaultLockApp 0x5770
//       CLockApplicationHostFactory::_EnsurePrivateBrokerStatics 0x13FA0
//       CallerIdentity::GetCoreWindowHandleForCurrentThread      0x1E01C
//       CLockFrameworkBrokerFactory::CreateLockApplicationHost   0x6190
//       CLockFrameworkBrokerFactory::ValidateCaller              0x6290
//
//   The provider imports twinapi.appcore.dll only by ordinals 7, 6, 9.  The
//   exact matching twinapi.appcore PDB resolves those exports to:
//
//       ordinal 7 -> CoreQueryWindowService       RVA 0x10B20
//       ordinal 6 -> CoreRegisterWindowService    RVA 0x132A0
//       ordinal 9 -> CoreUnregisterWindowService  RVA 0x12120
//
//   v0.3.28 adds PASSIVE exact-build hooks for those provider/caller/service
//   boundaries.  They are installed only after LockApp's first successful
//   GetPrivateLockScreenInfo call has caused the provider DLL to load.  The
//   hooks forward every argument/result unchanged; no service is registered,
//   unregistered, created, validated, or mutated by the lab itself.
//
//   Purpose: identify the first stock-vs-standalone divergence in the OS-side
//   eligibility/current-view-host path without fabricating a real private host
//   or invoking any authentication/controller transition.
//
//// v0.3.27 RAW ACTIVATION-STATE SNAPSHOT PROBE:
//
//   v0.3.26 proved stock and standalone both execute:
//       m_isLockScreenActivated::set(false)
//   and neither run invokes the public m_lockInstanceType setter.
//
//   Therefore v0.3.27 does not add another uncertain WinRT hook.  Instead it
//   passively reads the already-proven exact-build BaseLockScreenPage storage
//   captured from the existing m_isLockScreenActivated setter:
//
//       +0x180  m_isLockScreenActivated (BYTE)
//       +0x1C8  m_lockInstanceType      (DWORD)
//
//   Exact matching-binary leaf accessors prove these offsets:
//       getter/setter isLockScreenActivated -> [this + 0x180]
//       getter/setter lockInstanceType      -> [this + 0x1C8]
//
//   Snapshots are emitted:
//       - after App::_Activate returns
//       - at _RegisterRemoteEventHandlers entry
//       - at _RegisterRemoteEventHandlers leave
//
//   The captured page pointer is reset at each App::OnLaunched entry.  No
//   field is modified; this is read-only exact-build observation.
//
//// v0.3.26 ACTIVATION-STATE DIFFERENTIAL PROBE:
//
//   v0.3.25 established that cold stock and cold standalone use the SAME
//   high-level route and the SAME activation-args interface vtables:
//
//       App::OnLaunched -> App::_ExecuteInitialActivationTasks -> App::_Activate
//
//   The decisive difference remains external current-view host state:
//       stock      GetForCurrentView -> non-null
//       standalone GetForCurrentView -> null
//
//   v0.3.26 stays PASSIVE and observes two exact trivial BaseLockScreenPage
//   property setters populated during activation/initialization:
//
//       m_isLockScreenActivated::set(bool)      RVA 0x2E36A0
//       m_lockInstanceType::set(enum/int)       RVA 0x2E3710
//
//   Exact-build disassembly proves these are leaf stores only:
//       [this + 0x180] = DL
//       [this + 0x1C8] = EDX
//
//   This lets us test whether the stock/standalone split is encoded in the
//   activation-derived page state, without QI'ing or mutating any argument.
//
//   Repeated LockApplicationHost::GetForCurrentView logging is also rate-
//   limited after the first 12 unchanged results; state/pointer changes remain
//   visible. Originals are always forwarded unchanged.
//
//// v0.3.25 LOCKAPP ACTIVATION-ROUTE DIFFERENTIAL PROBE:
//
//   v0.3.24a established the cold-start split conclusively:
//
//       genuine soft lock:
//           LockApplicationHost::GetForCurrentView -> non-null
//           _EnsureLockApplicationHost             -> 1
//           GetPrivateLockApplicationHost          -> non-null
//           _EnsurePrivateLockApplicationHost      -> 1
//
//       cold standalone VisualsController:
//           LockScreenInfo/public+private           -> valid
//           LockApplicationHost::GetForCurrentView -> null
//           _EnsureLockApplicationHost             -> 0
//           _EnsurePrivateLockApplicationHost      -> 0
//
//   v0.3.25 remains PASSIVE and moves one layer earlier.  Exact matching-PDB
//   signatures and exact-build disassembly confirm the following ABIs:
//
//       App::OnActivated(IActivatedEventArgs^)
//       App::OnLaunched(LaunchActivatedEventArgs^)
//       App::_Activate(IActivatedEventArgs^)
//       App::_ExecuteInitialActivationTasks()
//
//   OnLaunched's exact implementation also QIs its LaunchActivatedEventArgs
//   to IActivatedEventArgs and forwards that object to App::_Activate.
//
//   The new hooks only log call ordering, object pointers, and the COM vtable
//   pointer already present at the supplied activation-args object.  They do
//   not QI, mutate, replace, or synthesize activation arguments.
//
//   Goal: determine whether genuine Windows enters LockApp through a different
//   activation route from standalone VisualsController, and correlate that
//   route with when the current-view LockApplicationHost becomes available.
//
//// v0.3.24a COLD-START CRASH FIX:
//
//   Two clean standalone cold starts crashed LockApp.exe immediately after
//   entering LockAppBroker::GetPrivateLockScreenInfo. Static disassembly of
//   the exact matching LockApp.exe proved the v0.3.24 hook ABI was wrong:
//
//       GetPrivateLockScreenInfo(publicLockScreenInfo) -> private interface
//       GetPrivateLockApplicationHost(publicLockApplicationHost) -> private interface
//
//   Both wrappers preserve their incoming object in RCX and pass it onward as
//   the second argument to the broker statics interface. v0.3.24 incorrectly
//   declared both as zero-argument functions, so logging clobbered RCX before
//   forwarding. On a cold start the original then received garbage and faulted
//   in combase.dll.
//
//   v0.3.24a fixes BOTH hooks to accept and forward the original public object.
//   No behavior/state is changed; these remain passive observation hooks.
//
//// v0.3.24 LOCKAPP HOST-ACQUISITION DIFFERENTIAL PROBE:
//
//   v0.3.23 established the decisive runtime difference:
//       genuine dismissible LockApp: _EnsurePrivateLockApplicationHost -> 1
//       standalone VisualsController: _EnsurePrivateLockApplicationHost -> 0
//
//   v0.3.24 remains PASSIVE and adds exact-build observation of the layer
//   immediately before that private-host split:
//
//       BaseLockScreenPage::_EnsureLockApplicationHost
//       Windows::ApplicationModel::LockScreen::LockApplicationHost::GetForCurrentView
//       lockframework::LockAppBroker::GetPrivateLockScreenInfo
//
//   This distinguishes three possibilities without fabricating or injecting
//   any host:
//       1) standalone never receives even the public LockApplicationHost;
//       2) the public host exists, but its private extension is unavailable;
//       3) private LockScreenInfo/broker state diverges independently.
//
//   The existing LockAppBroker::CreateLockScreenInfo and
//   GetPrivateLockApplicationHost probes remain enabled for correlation.
//
//   To keep traces readable, repeated _EnsurePrivateLockApplicationHost calls
//   are now logged only for the first 12 calls and whenever the returned state
//   changes. Originals are always forwarded unchanged.
//
//// v0.3.23 PRIVATE-HOST / BIOMETRIC / MEDIA DIFFERENTIAL PROBE:
//
//   Tests A/B/C plus v0.3.22 resolved controller promotion and ownership.
//   v0.3.23 therefore stops expanding destruction tracing and adds PASSIVE
//   differential probes for the pieces that are present on the genuine soft
//   lock but missing from the standalone VisualsController presentation.
//
//   Explorer / LockController.dll:
//       LockScreenControllerProxy::ExternalBioFeedbackChanged(...)
//       LockScreenControllerProxy::GetBioFeedbackState(...)
//
//   LockApp.exe exact-build RVAs:
//       BaseLockScreenPage::_EnsurePrivateLockApplicationHost
//       LockAppBroker::GetPrivateLockApplicationHost
//       MainPage::_RegisterRemoteEventHandlers
//       MainPage::_OnBioFeedbackStateChanged
//       DesktopMediaControlsOverlaySV2::DesktopMediaControlsOverlaySV2
//       DesktopMediaControlsOverlayViewModelSV2::DesktopMediaControlsOverlayViewModelSV2
//       DesktopMediaControlsOverlayViewModelSV2::IsMediaControlsOverlayVisible::get
//
//   All new hooks only log and forward the original Microsoft call. No
//   private host is fabricated and no biometric/media state is changed.
//
//   Use the SAME build for two controlled traces:
//       A) genuine Power/Sleep soft lock with runTest=false
//       B) standalone presentation with runTest=true
//
//// v0.3.22 REAL CONTROLLER OWNERSHIP / DESTRUCTION PROBE:
//
//   Tests A/B/C established:
//
//       A) active soft-lock + Win+L promotes the SAME live controller
//          credentialsRequired 0 -> 1 and Lock(1) -> Lock(0);
//
//       B) once the presentation is dismissed, a later Win+L calls
//          CreateController again and receives a NEW Visuals/Backstop graph;
//
//       C) Ctrl+Alt+Delete does not promote credentialsRequired or Lock mode.
//
//   v0.3.22 remains PASSIVE and adds five exact-symbol hooks to identify the
//   ownership/cleanup path that was still invisible in v0.3.21:
//
//       LockScreenDirector::CreateController(INT64, ILockAppHost**)
//       LockScreenDirector::DestroyController()
//       LockScreenDirector::DestroyControllerImpl(bool)
//       LockScreenControllerProxy::Shutdown(LockAppHostShutdownOptions)
//       LockScreenControllerProxy::~LockScreenControllerProxy()
//
//   These hooks only log and forward Microsoft's original calls. They do not
//   create/destroy a controller themselves and do not change credential state.
//
//   Director::CreateController additionally logs the incoming lifetime HANDLE,
//   WaitForSingleObject(handle, 0), and the returned ILockAppHost pointer. The
//   handle is known statically to be stored in ProcessWaiter and used only as a
//   process-lifetime wait target.
//
//   KEEP runTest=false for this phase.
//
// v0.3.21 REAL CONTROLLER LIFECYCLE PROBE:
//
//   Runtime testing established that a standalone VisualsController is not the
//   complete Windows soft-lock lifecycle: the genuine path also owns LogonUI,
//   biometric/private-host integration, shell media ownership, CAD behavior,
//   and suspend/resume state.
//
//   Before considering any active use of a real controller, v0.3.21 adds a
//   PASSIVE tracer for the genuine LockScreenControllerProxy lifecycle:
//
//       CreateController()
//       DestroyController(bool)
//       SetLogonUIProcessHandle(INT64)
//       UpdateCredentialsRequired(int)
//       Lock(int)
//       AreCredentialsRequired(BYTE*)
//
//   Every hook logs the proxy object address, raw arguments, return HRESULT,
//   and (for AreCredentialsRequired) the returned boolean. The original
//   Microsoft call is forwarded unchanged.
//
//   This lets us answer the critical lifecycle question without mutating any
//   authentication state:
//       - does a dismissible controller later get switched back to
//         credentialsRequired=TRUE?
//       - is the same proxy/controller reused, or destroyed/recreated?
//       - when is the LogonUI lifetime handle attached relative to Lock()?
//
//   For this phase KEEP runTest=false. The standalone active path is retained
//   only so the file remains a direct continuation of the lab; it should not
//   be triggered while collecting real-controller traces.
//
//// v0.3.20 NON-OCCLUDING STANDALONE IDLE RESET:
//
//   v0.3.19 fixed the LockApp hot-reload race and produced a clean standalone
//   presentation. A new stock-vs-standalone difference became visible:
//
//       - stock: idle/display-off flag bit 0x8 resets the presentation to black
//         while LockApp itself remains visible after wake;
//       - standalone v0.3.19: forwarding bit 0x8 into the standalone
//         BackstopController re-ran Show(false), which also re-showed the
//         standalone input-occlusion windows. Without the real controller's
//         occlusion-position choreography those windows can cover the entire
//         LockApp surface, yielding a full black screen (no clock/widgets).
//
//   v0.3.20 therefore does NOT forward bit 0x8 into the standalone Backstop
//   instance. Stock-owned BackstopController instances remain byte-for-byte
//   untouched. For the standalone lab only:
//
//       1) strip bit 0x8 before forwarding OnIdleStateFlagsChanged;
//       2) call the already validated BackstopWindow::UpdateBackstop(false)
//          directly on the standalone BackstopWindow. This restores the
//          primary native black Backstop policy without ShowAllInput...;
//       3) signal the existing IdleReset lifecycle event so LockApp rearms
//          its reveal one-shot for the post-wake interaction.
//
//   This deliberately leaves secondary input-occlusion windows hidden after a
//   reveal until we reproduce Microsoft's real occlusion-position lifecycle.
//   It is a presentation-first exact-build fix for the full-screen-black bug,
//   not a claim that standalone now reproduces every stock occlusion detail.
//
//   Media controls are intentionally NOT forced here. The exact LockApp PDB
//   confirms DesktopMediaControlsOverlaySV2 and its MTC view model exist, but
//   standalone visibility/initialization gating still needs passive RE before
//   we instantiate or drive any private media object.
//
//// v0.3.19 LOCKAPP HOT-RELOAD / PRESENTATION-LIFECYCLE HARDENING:
//
//   The first v0.3.18 standalone run was invalidated by a process-local
//   Windhawk hot reload in the already-running LockApp.exe:
//
//       Show(false) began the standalone presentation;
//       the OLD LockApp observer saw options=8 and marked presentationActive;
//       LockApp then ran options=0 / UpdateLockScreenImage(nullptr, false);
//       the old observer unloaded and v0.3.18 loaded in the SAME LockApp PID;
//       the new module had a fresh presentationActive=false;
//       every later _OnViewChanging therefore stayed active=0.
//
//   That race can temporarily leave the LockApp image surface black and also
//   prevents the reveal bridge from firing.
//
//   v0.3.19 fixes this structurally:
//
//       A) version-specific LockAppReady handshake.
//          Explorer creates the event while arming. The v0.3.19 LockApp role
//          signals it from AfterInit / SettingsChanged. If a resident LockApp
//          exists, the standalone worker refuses to Show until the matching
//          v0.3.25 observer is actually ready.
//
//       B) version-specific PresentationActive latch.
//          Explorer sets it before Show and keeps it set through the standalone
//          presentation. A LockApp module that is reloaded mid-presentation
//          reconstructs its local presentationActive state from this event.
//
//       C) active recovery is no longer tied to passive stock-probe mode.
//          Pointer/ViewChanging/MouseDismiss can recover local state only when
//          the Explorer-owned v0.3.19 PresentationActive event is really set.
//
//       D) remove the speculative 0x2D99B0 direct-manipulation reset hook.
//          We know the RVA is involved in direct manipulation, but its complete
//          ABI has not been proven. Exact-build fail-closed policy wins: keep
//          the explicit pointer latch across CaptureLost and clear it on
//          PointerReleased / PointerLost / new presentation / final dismissal.
//
//   No authentication/controller-state API is added or invoked.
//
//// v0.3.18 STOCK-MATCHED STANDALONE INPUT / IDLE BEHAVIOR:
//
//   Stock tracing on build 26200.6584 now establishes:
//       - precision touchpad/direct manipulation:
//             black until (metric - 5 DIP) * 0.65, then Desktop;
//       - mouse drag:
//             controller activity begins on PointerPressed, before meaningful
//             movement; Desktop is exposed immediately;
//       - touchscreen drag:
//             same immediate PointerPressed behavior;
//       - plain mouse click:
//             immediate pointer-start exposure, then _MouseDismiss drives the
//             programmatic upward transition;
//       - crossing back below the 65% threshold:
//             controller arg 5, but NO re-black;
//       - idle/display-off path with raw flag bit 0x8:
//             userActivity 1 -> 0 and native Show(storedMode), restoring black.
//
//   v0.3.18 moves those confirmed behaviors into the standalone bridge:
//
//       A) immediate explicit-pointer reveal is signaled after Microsoft's
//          original PointerPressed returns. For mouse, pointer-down is used
//          immediately only when mouse-drag and mouse-click policies both
//          resolve to Immediate; differing custom policies are deferred until
//          the gesture becomes distinguishable.
//
//       B) capture-lost no longer ends the explicit-pointer classification.
//          Stock touch loses capture almost immediately while its manipulation
//          continues. The latch is instead cleared by the exact-build direct
//          manipulation state reset at RVA 0x002D99B0, PointerReleased,
//          PointerLost, presentation reset, or final dismissal.
//
//       C) the standalone Backstop's real OnIdleStateFlagsChanged(bit 0x8)
//          path is allowed to restore native black. A small local IdleReset
//          event tells LockApp to reset its reveal one-shot so the next
//          interaction can reveal again after wake.
//
//       D) idle reset is user-configurable. "windows" and "restore" preserve
//          the native bit-0x8 black reset; "keep" strips bit 0x8 only for the
//          standalone lab instance while still forwarding all other flags.
//
//   Passive stock-probe behavior remains unchanged when runTest=false.
//
//// v0.3.17 IDLE-STATE / DISPLAY-OFF RESET PROBE:
//
//   A stock PTP quick-test established a separate reset behavior:
//       - after Desktop has been exposed, reversing/releasing does NOT re-black;
//       - turning the display off / entering sleep while LockApp remains active
//         DOES restore the black Backstop presentation.
//
//   Exact-build disassembly identifies
//       BackstopController::OnIdleStateFlagsChanged
//       RVA 0x0002DE00
//   as the relevant presentation-side path. Its virtual interface 'this'
//   is BackstopController+8 on this build. When raw flags contain bit 0x8 it:
//       1) clears the Backstop user-activity latch (+0x40) to 0;
//       2) calls SyncShowingStateIfNecessary();
//       3) while state remains 2, that re-runs Show(storedMode).
//
//   v0.3.17 passively hooks that exact method and logs:
//       - raw SESSION_IDLE_STATE_FLAGS value;
//       - whether bit 0x8 is present;
//       - Backstop state / stored mode / userActivity before and after.
//
//   The hook forwards Microsoft's original call unchanged. The mod does not
//   assign a semantic enum name to bit 0x8 yet; runtime tests will establish
//   which display-off / sleep transitions set it.
//
//// v0.3.16 STOCK-PROBE CORRELATION / RELOAD HARDENING:
//
//   The first genuine Power/Sleep PTP probe established two useful facts:
//       - Desktop becomes exposed around the exact native 65% threshold;
//       - reversing below that point does not immediately re-black Desktop.
//     It also exposed two observer problems:
//       1) Windhawk can reload the LockApp observer after options=8, causing
//          the local presentationActive bit to be lost;
//       2) MainPage+0x6BC can retain an old explicit-pointer value, so reading
//          that field alone is not a reliable long-lived modality classifier.
//
//   v0.3.16 keeps the configurable standalone behavior, but improves pure
//   stock tracing in four ways:
//
//       A) raw threshold transitions are logged independently of
//          presentationActive and independently of the configurable policy;
//          the probe uses the exact stock formula (metric - 5 DIP) * 0.65.
//
//       B) the observer can recover a passive presentation after a mid-session
//          reload on the first real movement callback, without enabling any
//          active bridge.
//
//       C) explicit pointer state is bracketed by the genuine LockApp
//          PointerPressed / Released / CaptureLost / PointerLost handlers.
//          A stale +0x6BC value is therefore not treated as a fresh touch/mouse
//          gesture when no explicit pointer gesture is active.
//
//       D) Explorer passively hooks the exact-build
//          LockScreenControllerImpl::NotifyUserActivity RVA 0x0002D2C0.
//          The hook logs the raw LockAppHostEventArg and forwards the original
//          unchanged. It is never invoked manually by this mod.
//
//   No real authentication/unlock method is initiated by the probe.
//
// v0.3.15 PASSIVE STOCK-BEHAVIOR PROBE:
//
//   Keep the configurable reveal policies from v0.3.14, but add an exact-build
//   passive tracer for the REAL Windows presentation path.
//
//   With runTest=false:
//       - no standalone VisualsController is created;
//       - no named reveal/dismiss bridge is opened from LockApp;
//       - LockApp hooks remain observational;
//       - Explorer passively traces the native LockController Backstop methods.
//
//   For the controller-lifecycle phase, keep `runTest=false`. The new
//   proxy hooks are observation-only and are intended to run while Windows itself
//   enters/exits genuine Power/Sleep soft lock or Win+L.
//
//   The stock probe watches:
//       VisualsController::Show
//       VisualsController::Terminate
//       VisualsController::HideOcclusions
//       BackstopController::Show
//       BackstopController::Hide
//       BackstopController::NotifyUserActivity
//       BackstopController::HideAllInputOcclusionWindowEntries
//       BackstopController::ShowAllInputOcclusionWindowEntries
//       BackstopWindow::UpdateBackstop
//
//   This lets a genuine Power/Sleep lock-screen session act as the oracle for:
//       - precision-touchpad delayed reveal;
//       - mouse/touch/pen drag reveal timing;
//       - mouse-click dismissal;
//       - whether reversing an active gesture ever re-obscures Desktop.
//
//   All hooks call Microsoft's original function unchanged and log only
//   before/after state. Active bridge behavior is still used only when the
//   user explicitly toggles runTest false -> true.
//
// ==WindhawkModSettings==
/*
- runTest: false
  $name: Run one standalone lock-screen presentation test
  $description: Starts only on a false -> true transition after READY/ARMED.

- stockProbeLogging: true
  $name: Passive stock LockController / Backstop probe
  $description: >-
    Log the real Windows VisualsController, BackstopController, and
    BackstopWindow presentation transitions. Works with runTest=false and
    does not alter the native call arguments or return values.

- stockProbeIncludeStandalone: false
  $name: Include standalone lab instance in stock-probe logs
  $description: >-
    Normally off so [stockprobe] lines describe only Windows-owned instances.
    Enable when comparing the standalone runTest path against stock in one log.

- precisionTouchpadReveal: windows
  $name: Precision touchpad / direct-manipulation Desktop reveal
  $description: Windows default keeps the Backstop black until the native live threshold is crossed.
  $options:
  - windows: Windows default (native threshold)
  - immediate: Reveal Desktop as soon as upward movement begins
  - threshold: Reveal at the configured threshold
  - never: Keep the Backstop black

- mouseDragReveal: windows
  $name: Mouse drag Desktop reveal
  $description: Windows default reveals Desktop immediately when an upward mouse drag begins.
  $options:
  - windows: Windows default (immediate)
  - immediate: Reveal as soon as upward movement begins
  - threshold: Reveal at the configured threshold
  - never: Keep the Backstop black

- touchDragReveal: windows
  $name: Touchscreen drag Desktop reveal
  $description: Windows default reveals Desktop immediately when an upward touch drag begins.
  $options:
  - windows: Windows default (immediate)
  - immediate: Reveal as soon as upward movement begins
  - threshold: Reveal at the configured threshold
  - never: Keep the Backstop black

- penDragReveal: windows
  $name: Pen drag Desktop reveal
  $description: The current Windows profile treats pen like the other explicit pointer-drag paths. This default is inferred and should be revalidated on pen hardware.
  $options:
  - windows: Windows profile default (immediate)
  - immediate: Reveal as soon as upward movement begins
  - threshold: Reveal at the configured threshold
  - never: Keep the Backstop black

- otherPointerDragReveal: windows
  $name: Other explicit pointer drag Desktop reveal
  $options:
  - windows: Windows profile default (immediate)
  - immediate: Reveal as soon as upward movement begins
  - threshold: Reveal at the configured threshold
  - never: Keep the Backstop black

- mouseClickReveal: windows
  $name: Mouse click dismissal Desktop reveal
  $description: >-
    Windows exposes Desktop from pointer start. If custom mouse-drag and
    mouse-click policies differ, the click-specific policy is applied once
    MainPage::_MouseDismiss proves that the interaction was a click.
  $options:
  - windows: Windows default (immediate)
  - immediate: Reveal as soon as the click is identified
  - threshold: Wait for the configured threshold in the dismissal transition
  - never: Keep the Backstop black during click dismissal

- idleResetBehavior: windows
  $name: Display-off / idle reset after Desktop reveal
  $description: >-
    Stock Windows restores the black Backstop when native idle-state bit 0x8
    arrives. In the standalone lab, windows/restore use a non-occluding
    BackstopWindow refresh rather than re-showing secondary input-occlusion
    windows, which lack the real controller's position choreography.
  $options:
  - windows: Windows visual behavior (restore primary black Backstop on native idle bit 0x8)
  - restore: Restore primary black Backstop on native idle bit 0x8
  - keep: Keep Desktop exposed across native idle bit 0x8

- revealThresholdPercent: 65
  $name: Reveal threshold multiplier (%)
  $description: Native default is 65. Used only by input modes set to Threshold or whose Windows default is Threshold.

- revealThresholdInsetDip: 5
  $name: Reveal threshold top inset (DIP)
  $description: Native default is 5 DIP. Threshold = (native metric - inset) × percent / 100.

- backstopAlpha: 255
  $name: Initial standalone Backstop alpha (0-255)
  $description: Native default is 255 (opaque black). Reveal behavior above controls when the Desktop becomes exposed.

- durationMs: 8000
  $name: Watchdog duration (ms)
  $description: Automatically requests VisualsController::Terminate after this many milliseconds. Valid range is 3000-300000; 60000 is recommended for manual differential testing.

- logViewChanged: true
  $name: Verbose LockApp ScrollViewer diagnostics
  $description: Development logging only. Disable for normal use.
*/
// ==/WindhawkModSettings==

#include <windows.h>
#include <tlhelp32.h>
#include <atomic>
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <cwchar>

// Capture the address to which the currently hooked function will return.
// Evaluating this macro directly in each hook preserves the original caller
// frame; wrapping it in a helper function would capture the helper's caller.
#if defined(__clang__) || defined(__GNUC__)
#define SL_CAPTURE_RETURN_ADDRESS() __builtin_return_address(0)
#elif defined(_MSC_VER)
#include <intrin.h>
#define SL_CAPTURE_RETURN_ADDRESS() _ReturnAddress()
#else
#define SL_CAPTURE_RETURN_ADDRESS() nullptr
#endif

// ============================================================================
// Shared process-role dispatch.
// ============================================================================

enum class ProcessRole {
    Unknown,
    Explorer,
    LockApp,
    BrokerServer,
};

ProcessRole g_processRole = ProcessRole::Unknown;

PCWSTR CurrentProcessBaseName() {
    static wchar_t path[MAX_PATH]{};
    static PCWSTR baseName = nullptr;

    if (baseName) {
        return baseName;
    }

    DWORD n = GetModuleFileNameW(nullptr, path, ARRAYSIZE(path));
    if (!n || n >= ARRAYSIZE(path)) {
        baseName = L"";
        return baseName;
    }

    wchar_t* slash = wcsrchr(path, L'\\');
    baseName = slash ? slash + 1 : path;
    return baseName;
}

// v0.3.52: settled RE branches no longer emit bulk provenance dumps during
// ordinary validation runs. Set true only while investigating a new static-map
// question; this does not affect the presentation/runtime hook path.
//
// Translation-unit scope is intentional: both the stage1 Explorer diagnostics
// and the provider/RuntimeBroker diagnostics use this switch.
constexpr bool kEmitLegacyBulkStaticDiagnostics = false;

// ============================================================================
// Explorer role: standalone VisualsController Stage 1.
// ============================================================================

namespace stage1 {
namespace {

constexpr DWORD kExpectedTimestamp   = 0x823859CD;
constexpr DWORD kExpectedSizeOfImage = 0x000AA000;
constexpr SIZE_T kVisualsControllerSize = 0x188;

// v0.3.36 exact-build, read-only LockController query map.  The proxy
// windows are exact PDB-bounded symbols.  The forwarded targets below were
// recovered from their original direct E8 instructions in v0.3.35.  The
// implementation end RVAs are diagnostic bounds only, not claimed symbol
// sizes.  Nothing in this map is invoked by the diagnostic.
constexpr uintptr_t RVA_CONTROLLER_IS_APP_VIEW_LOCK_OR_ABOVE = 0x00015580;
constexpr uintptr_t RVA_CONTROLLER_IS_APP_VIEW_LOCK_OR_ABOVE_END = 0x00015640;
constexpr uintptr_t RVA_CONTROLLER_PROXY_CALL_IS_APP_VIEW_IMPL = 0x000155E5;
constexpr uintptr_t RVA_CONTROLLER_IS_APP_VIEW_IMPL = 0x00022F90;
constexpr uintptr_t RVA_CONTROLLER_IS_APP_VIEW_IMPL_DIAG_END = 0x00023390;

// v0.3.38: direct helper/reduction edges plus exact PDB semantic names.
constexpr uintptr_t RVA_CONTROLLER_APP_VIEW_CALL_PRIMARY = 0x000230F9;
constexpr uintptr_t RVA_CONTROLLER_APP_VIEW_PRIMARY = 0x00048CDC;
constexpr uintptr_t RVA_CONTROLLER_APP_VIEW_PRIMARY_DIAG_END = 0x000490DC;

constexpr uintptr_t RVA_CONTROLLER_IS_CALLER_ON_LOCK = 0x0005A370;
constexpr uintptr_t RVA_CONTROLLER_IS_CALLER_ON_LOCK_END = 0x0005A420;
constexpr uintptr_t RVA_CONTROLLER_PROXY_CALL_IS_CALLER_ON_LOCK_IMPL = 0x0005A3CB;
constexpr uintptr_t RVA_CONTROLLER_IS_CALLER_ON_LOCK_IMPL = 0x00062220;
constexpr uintptr_t RVA_CONTROLLER_IS_CALLER_ON_LOCK_IMPL_DIAG_END = 0x00062620;
constexpr uintptr_t RVA_CONTROLLER_IS_CALLER_CALL_FAST = 0x0006225C;
constexpr uintptr_t RVA_CONTROLLER_IS_CALLER_FAST = 0x0006FF38;
constexpr uintptr_t RVA_CONTROLLER_IS_CALLER_FAST_DIAG_END = 0x00070338;
constexpr uintptr_t RVA_CONTROLLER_IS_CALLER_CALL_APP_VIEW = 0x00062299;

// v0.3.38 exact PDB semantic names and the remaining read-only runtime slot.
constexpr SIZE_T OFFSET_CONTROLLER_SECONDARY_QUERY_OBJECT = 0x78;
constexpr SIZE_T OFFSET_SECONDARY_QUERY_VTABLE_METHOD = 0x58;
constexpr SIZE_T INDEX_SECONDARY_QUERY_VTABLE_METHOD =
    OFFSET_SECONDARY_QUERY_VTABLE_METHOD / sizeof(void*);


HMODULE g_lockController = nullptr;

std::atomic<bool> g_unloading{false};
std::atomic<bool> g_armed{false};
std::atomic<bool> g_running{false};
std::atomic<bool> g_everStarted{false};
std::atomic<bool> g_previousRunSetting{false};
std::atomic<bool> g_stockProbeLogging{true};
std::atomic<bool> g_stockProbeIncludeStandalone{false};
std::atomic<bool> g_restoreOnIdle{true};
std::atomic<bool> g_afterInit{false};
std::atomic<bool> g_stockProbeHooksQueued{false};
std::atomic<unsigned long> g_stockProbeSequence{0};
std::atomic<bool> g_secondaryClassifierMapLogged{false};
std::atomic<void*> g_labVisualsController{nullptr};
std::atomic<void*> g_labBackstopController{nullptr};

HANDLE g_stopEvent = nullptr;
HANDLE g_armStopEvent = nullptr;
HANDLE g_armThread = nullptr;
HANDLE g_workerThread = nullptr;
std::atomic<HANDLE> g_secondaryClassifierSymbolThread{nullptr};
HANDLE g_instanceGuard = nullptr;
HANDLE g_dismissEvent = nullptr;
HANDLE g_revealEvent = nullptr;
HANDLE g_idleResetEvent = nullptr;
HANDLE g_lockAppReadyEvent = nullptr;
HANDLE g_presentationActiveEvent = nullptr;

constexpr PCWSTR kDismissEventName =
    L"Local\\SoftLockCombinedLab-v0353-Dismiss";
constexpr PCWSTR kRevealEventName =
    L"Local\\SoftLockCombinedLab-v0353-Reveal";
constexpr PCWSTR kIdleResetEventName =
    L"Local\\SoftLockCombinedLab-v0353-IdleReset";
constexpr PCWSTR kLockAppReadyEventName =
    L"Local\\SoftLockCombinedLab-v0353-LockAppReady";
constexpr PCWSTR kPresentationActiveEventName =
    L"Local\\SoftLockCombinedLab-v0353-PresentationActive";

using OperatorNew_t = void* (__cdecl*)(SIZE_T);
using VisualsCtor_t = void* (__fastcall*)(void*);
using VisualsInit_t = HRESULT (__fastcall*)(void*, unsigned int, void*);
using VisualsStart_t = HRESULT (__fastcall*)(void*);
using VisualsShow_t = HRESULT (__fastcall*)(void*, bool, void*, unsigned int);
using VisualsTerminate_t = HRESULT (__fastcall*)(void*);
using VisualsHideOcclusions_t = HRESULT (__fastcall*)(void*);
using BackstopShow_t = HRESULT (__fastcall*)(void*, unsigned char);
using BackstopHide_t = HRESULT (__fastcall*)(void*);
using BackstopNotifyUserActivity_t = HRESULT (__fastcall*)(void*);
using BackstopOnIdleStateFlagsChanged_t = HRESULT (__fastcall*)(void*, unsigned int);
using ControllerImplNotifyUserActivity_t = HRESULT (__fastcall*)(void*, int);
using ControllerImplIsAppViewRunningAsLockOrAboveLock_t =
    HRESULT (__fastcall*)(void*, PCWSTR, unsigned long long, int*, int*);
using ControllerProxyCreateController_t = HRESULT (__fastcall*)(void*);
using ControllerProxyDestroyController_t = HRESULT (__fastcall*)(void*, bool);
using ControllerProxyLock_t = HRESULT (__fastcall*)(void*, int);
using ControllerProxyUpdateCredentialsRequired_t = HRESULT (__fastcall*)(void*, int);
using ControllerProxySetLogonUIProcessHandle_t = HRESULT (__fastcall*)(void*, long long);
using ControllerProxyAreCredentialsRequired_t = HRESULT (__fastcall*)(void*, unsigned char*);
using ControllerProxyShouldRequireSecureGesture_t = HRESULT (__fastcall*)(void*, unsigned char*);
using ControllerProxyIsInitialized_t = HRESULT (__fastcall*)(void*, unsigned char*);
using DirectorCreateController_t = HRESULT (__fastcall*)(void*, long long, void**);
using DirectorDestroyController_t = HRESULT (__fastcall*)(void*);
using DirectorDestroyControllerImpl_t = HRESULT (__fastcall*)(void*, bool);
using ControllerProxyShutdown_t = HRESULT (__fastcall*)(void*, int);
using ControllerProxyDestructor_t = void (__fastcall*)(void*);
using ControllerProxyExternalBioFeedbackChanged_t =
    HRESULT (__fastcall*)(void*, unsigned long, const wchar_t*, const wchar_t*);
using ControllerProxyGetBioFeedbackState_t =
    HRESULT (__fastcall*)(void*, unsigned long*);
using BackstopHideAllInputOcclusions_t = HRESULT (__fastcall*)(void*);
using BackstopShowAllInputOcclusions_t = void (__fastcall*)(void*);
using BackstopWindowUpdateBackstop_t = HRESULT (__fastcall*)(void*, bool);

// Exact LOGONUI_DATA_CONTEXT source layout recovered from the matching
// LockController.dll CLogonUIDataContext MakeAndInitialize implementation.
//
// IMPORTANT: this is the source structure consumed by MakeAndInitialize.
// It is NOT the CLogonUIDataContext object layout.
struct NativeLogonUIDataContext {
    int32_t  shouldRequireSecureGesture; // +0x00
    int32_t  shouldShowSpeedBump;        // +0x04
    PCWSTR   speedBumpText;              // +0x08
    PCWSTR   secureGestureText;           // +0x10
    uint32_t lockInstanceCookie;          // +0x18
    int32_t  isAltView;                   // +0x1C
    int32_t  areCredentialsRequired;      // +0x20
};
static_assert(sizeof(NativeLogonUIDataContext) == 0x28);
static_assert(offsetof(NativeLogonUIDataContext, shouldRequireSecureGesture) == 0x00);
static_assert(offsetof(NativeLogonUIDataContext, shouldShowSpeedBump) == 0x04);
static_assert(offsetof(NativeLogonUIDataContext, speedBumpText) == 0x08);
static_assert(offsetof(NativeLogonUIDataContext, secureGestureText) == 0x10);
static_assert(offsetof(NativeLogonUIDataContext, lockInstanceCookie) == 0x18);
static_assert(offsetof(NativeLogonUIDataContext, isAltView) == 0x1C);
static_assert(offsetof(NativeLogonUIDataContext, areCredentialsRequired) == 0x20);

using MakeLogonUIDataContext_t =
    HRESULT (__fastcall*)(
        void** outClassObject,
        const NativeLogonUIDataContext** contextRef);

using ReleaseObject_t =
    ULONG (__fastcall*)(void* object);

constexpr uintptr_t RVA_DATACONTEXT_BASE_VTABLE = 0x00077DC8;
constexpr uintptr_t RVA_DATACONTEXT_IFACE_VTABLE = 0x00077EB8;

constexpr uintptr_t RVA_DC_QI                         = 0x00071CF0;
constexpr uintptr_t RVA_DC_ADDREF                     = 0x00071A30;
constexpr uintptr_t RVA_DC_RELEASE                    = 0x00071D20;
constexpr uintptr_t RVA_DC_GET_REQUIRE_SECURE_GESTURE = 0x00071B30;
constexpr uintptr_t RVA_DC_GET_SHOW_SPEED_BUMP        = 0x00071B40;
constexpr uintptr_t RVA_DC_GET_SECURE_GESTURE_TEXT    = 0x00071B10;
constexpr uintptr_t RVA_DC_GET_SPEED_BUMP_TEXT        = 0x00071B50;
constexpr uintptr_t RVA_DC_GET_LOCK_INSTANCE_COOKIE   = 0x0004A9B0;
constexpr uintptr_t RVA_DC_GET_IS_ALT_VIEW            = 0x00071B00;
constexpr uintptr_t RVA_DC_GET_CREDENTIALS_REQUIRED   = 0x000508D0;

constexpr uintptr_t RVA_VISUALS_RELEASE = 0x0002DA80;
constexpr uintptr_t RVA_VISUALS_HIDE_OCCLUSIONS = 0x0000BCFC;
constexpr uintptr_t RVA_BACKSTOP_SHOW = 0x00006A70;
constexpr uintptr_t RVA_BACKSTOP_HIDE = 0x0000BF1C;
constexpr uintptr_t RVA_BACKSTOP_HIDE_ALL_INPUT_OCCLUSIONS = 0x0000C2B4;
constexpr uintptr_t RVA_BACKSTOP_WINDOW_UPDATE_BACKSTOP = 0x0002ACA8;
constexpr uintptr_t RVA_BACKSTOP_NOTIFY_USER_ACTIVITY = 0x0002DCB4;
constexpr uintptr_t RVA_BACKSTOP_ON_IDLE_STATE_FLAGS_CHANGED = 0x0002DE00;
constexpr uintptr_t RVA_CONTROLLER_IMPL_NOTIFY_USER_ACTIVITY = 0x0002D2C0;
constexpr uintptr_t RVA_CONTROLLER_IMPL_IS_APP_VIEW_RUNNING_AS_LOCK_OR_ABOVE_LOCK = 0x00022F90;
constexpr uintptr_t RVA_CONTROLLER_IMPL_IS_INITIALIZED = 0x00045180;
constexpr uintptr_t RVA_CONTROLLER_PROXY_IS_INITIALIZED = 0x000261A0;
constexpr uintptr_t RVA_CONTROLLER_IMPL_ILOCKAPPHOSTENDPOINT_VTABLE = 0x00077388;
constexpr uintptr_t RVA_CONTROLLER_PROXY_ILOCKAPPHOSTENDPOINT_VTABLE = 0x00079728;
constexpr SIZE_T OFFSET_ILOCKAPPHOSTENDPOINT_IS_INITIALIZED = 0x90;
constexpr SIZE_T OFFSET_ILOCKAPPHOSTENDPOINT_SHOULD_REQUIRE_SECURE_GESTURE = 0xA0;

// Exact-build presentation-only Backstop object layout.
// VisualsController owns GuardedData<ComPtr<BackstopController>> at +0x58;
// the guarded ComPtr value itself is at +0x60. Start() has completed its
// controller-thread readiness handshake before we read this stable owner.
//
// BackstopController +0x20 is the BackstopWindow ComPtr.
// BackstopWindow +0xC8 is the DWORD gradient color later copied into the
// 16-byte WCA_ACCENT_POLICY payload used by BackstopController::Show().
constexpr SIZE_T OFFSET_VISUALS_BACKSTOP_VALUE = 0x60;
constexpr SIZE_T OFFSET_BACKSTOP_WINDOW         = 0x20;
constexpr SIZE_T OFFSET_BACKSTOP_COLOR          = 0xC8;

constexpr uintptr_t RVA_BACKSTOP_CONTROLLER_VTABLE = 0x00077F50;
constexpr uintptr_t RVA_BACKSTOP_WINDOW_VTABLE     = 0x00077C68;
constexpr uintptr_t RVA_BACKSTOP_WINDOW_OCCL_VTABLE = 0x00077C28;
constexpr uintptr_t RVA_IAT_SET_WINDOW_COMPOSITION_ATTRIBUTE = 0x000A6050;

OperatorNew_t       g_operatorNew = nullptr;
VisualsCtor_t       g_ctor = nullptr;
VisualsInit_t       g_init = nullptr;
VisualsStart_t      g_start = nullptr;
VisualsShow_t       g_show = nullptr;
VisualsTerminate_t  g_terminate = nullptr;
VisualsHideOcclusions_t g_visualsHideOcclusionsTarget = nullptr;
BackstopShow_t g_backstopShowTarget = nullptr;
BackstopHide_t g_backstopHideTarget = nullptr;
BackstopNotifyUserActivity_t g_backstopNotifyUserActivityTarget = nullptr;
BackstopOnIdleStateFlagsChanged_t g_backstopOnIdleStateFlagsChangedTarget = nullptr;
ControllerImplNotifyUserActivity_t g_controllerImplNotifyUserActivityTarget = nullptr;
ControllerImplIsAppViewRunningAsLockOrAboveLock_t
    g_controllerImplIsAppViewRunningAsLockOrAboveLockTarget = nullptr;
ControllerProxyCreateController_t g_controllerProxyCreateControllerTarget = nullptr;
ControllerProxyDestroyController_t g_controllerProxyDestroyControllerTarget = nullptr;
ControllerProxyLock_t g_controllerProxyLockTarget = nullptr;
ControllerProxyUpdateCredentialsRequired_t g_controllerProxyUpdateCredentialsRequiredTarget = nullptr;
ControllerProxySetLogonUIProcessHandle_t g_controllerProxySetLogonUIProcessHandleTarget = nullptr;
ControllerProxyAreCredentialsRequired_t g_controllerProxyAreCredentialsRequiredTarget = nullptr;
ControllerProxyShouldRequireSecureGesture_t g_controllerProxyShouldRequireSecureGestureTarget = nullptr;
ControllerProxyIsInitialized_t g_controllerProxyIsInitializedTarget = nullptr;
DirectorCreateController_t g_directorCreateControllerTarget = nullptr;
DirectorDestroyController_t g_directorDestroyControllerTarget = nullptr;
DirectorDestroyControllerImpl_t g_directorDestroyControllerImplTarget = nullptr;
ControllerProxyShutdown_t g_controllerProxyShutdownTarget = nullptr;
ControllerProxyDestructor_t g_controllerProxyDestructorTarget = nullptr;
ControllerProxyExternalBioFeedbackChanged_t
    g_controllerProxyExternalBioFeedbackChangedTarget = nullptr;
ControllerProxyGetBioFeedbackState_t
    g_controllerProxyGetBioFeedbackStateTarget = nullptr;
BackstopHideAllInputOcclusions_t g_hideAllInputOcclusions = nullptr;
BackstopShowAllInputOcclusions_t g_showAllInputOcclusionsTarget = nullptr;
BackstopWindowUpdateBackstop_t g_backstopWindowUpdateBackstopTarget = nullptr;

// Hook trampolines. The target pointers above remain the exact module entry
// points; Windhawk writes callable-original trampolines here.
VisualsShow_t g_probeVisualsShowOriginal = nullptr;
VisualsTerminate_t g_probeVisualsTerminateOriginal = nullptr;
VisualsHideOcclusions_t g_probeVisualsHideOcclusionsOriginal = nullptr;
BackstopShow_t g_probeBackstopShowOriginal = nullptr;
BackstopHide_t g_probeBackstopHideOriginal = nullptr;
BackstopNotifyUserActivity_t g_probeBackstopNotifyUserActivityOriginal = nullptr;
BackstopOnIdleStateFlagsChanged_t g_probeBackstopOnIdleStateFlagsChangedOriginal = nullptr;
ControllerImplNotifyUserActivity_t g_probeControllerImplNotifyUserActivityOriginal = nullptr;
ControllerImplIsAppViewRunningAsLockOrAboveLock_t
    g_probeControllerImplIsAppViewRunningAsLockOrAboveLockOriginal = nullptr;
ControllerProxyCreateController_t g_probeControllerProxyCreateControllerOriginal = nullptr;
ControllerProxyDestroyController_t g_probeControllerProxyDestroyControllerOriginal = nullptr;
ControllerProxyLock_t g_probeControllerProxyLockOriginal = nullptr;
ControllerProxyUpdateCredentialsRequired_t g_probeControllerProxyUpdateCredentialsRequiredOriginal = nullptr;
ControllerProxySetLogonUIProcessHandle_t g_probeControllerProxySetLogonUIProcessHandleOriginal = nullptr;
ControllerProxyAreCredentialsRequired_t g_probeControllerProxyAreCredentialsRequiredOriginal = nullptr;
DirectorCreateController_t g_probeDirectorCreateControllerOriginal = nullptr;
DirectorDestroyController_t g_probeDirectorDestroyControllerOriginal = nullptr;
DirectorDestroyControllerImpl_t g_probeDirectorDestroyControllerImplOriginal = nullptr;
ControllerProxyShutdown_t g_probeControllerProxyShutdownOriginal = nullptr;
ControllerProxyDestructor_t g_probeControllerProxyDestructorOriginal = nullptr;
ControllerProxyExternalBioFeedbackChanged_t
    g_probeControllerProxyExternalBioFeedbackChangedOriginal = nullptr;
ControllerProxyGetBioFeedbackState_t
    g_probeControllerProxyGetBioFeedbackStateOriginal = nullptr;
BackstopHideAllInputOcclusions_t g_probeHideAllInputOcclusionsOriginal = nullptr;
BackstopShowAllInputOcclusions_t g_probeShowAllInputOcclusionsOriginal = nullptr;
BackstopWindowUpdateBackstop_t g_probeBackstopWindowUpdateBackstopOriginal = nullptr;

MakeLogonUIDataContext_t g_makeLogonUIDataContext = nullptr;
ReleaseObject_t     g_visualsRelease = nullptr;

using CoInitializeEx_t = HRESULT (WINAPI*)(LPVOID, DWORD);
using CoUninitialize_t = void (WINAPI*)();

CoInitializeEx_t g_CoInitializeEx = nullptr;
CoUninitialize_t g_CoUninitialize = nullptr;

using ConvertStringSecurityDescriptorToSecurityDescriptorW_t =
    BOOL (WINAPI*)(
        LPCWSTR stringSecurityDescriptor,
        DWORD stringSDRevision,
        PSECURITY_DESCRIPTOR* securityDescriptor,
        PULONG securityDescriptorSize);

ConvertStringSecurityDescriptorToSecurityDescriptorW_t
    g_ConvertStringSecurityDescriptorToSecurityDescriptorW = nullptr;

struct SymbolWanted {
    PCWSTR decorated;
    void** out;
    PCWSTR label;
    bool found;
};

bool ResolveComApis() {
    HMODULE combase = GetModuleHandleW(L"combase.dll");
    if (!combase) {
        combase = LoadLibraryW(L"combase.dll");
    }

    if (!combase) {
        Wh_Log(L"[combined/stage1] combase.dll unavailable err=%lu",
               GetLastError());
        return false;
    }

    g_CoInitializeEx = reinterpret_cast<CoInitializeEx_t>(
        GetProcAddress(combase, "CoInitializeEx"));
    g_CoUninitialize = reinterpret_cast<CoUninitialize_t>(
        GetProcAddress(combase, "CoUninitialize"));

    if (!g_CoInitializeEx || !g_CoUninitialize) {
        Wh_Log(L"[combined/stage1] failed to resolve COM APIs "
               L"CoInitializeEx=%p CoUninitialize=%p",
               reinterpret_cast<void*>(g_CoInitializeEx),
               reinterpret_cast<void*>(g_CoUninitialize));
        return false;
    }

    HMODULE advapi32 = GetModuleHandleW(L"advapi32.dll");
    if (!advapi32) {
        advapi32 = LoadLibraryW(L"advapi32.dll");
    }

    if (!advapi32) {
        Wh_Log(
            L"[combined/stage1] advapi32.dll unavailable err=%lu",
            GetLastError());
        return false;
    }

    g_ConvertStringSecurityDescriptorToSecurityDescriptorW =
        reinterpret_cast<
            ConvertStringSecurityDescriptorToSecurityDescriptorW_t>(
                GetProcAddress(
                    advapi32,
                    "ConvertStringSecurityDescriptorToSecurityDescriptorW"));

    if (!g_ConvertStringSecurityDescriptorToSecurityDescriptorW) {
        Wh_Log(
            L"[combined/stage1] failed to resolve "
            L"ConvertStringSecurityDescriptorToSecurityDescriptorW");
        return false;
    }

    Wh_Log(
        L"[combined/stage1] resolved COM + security APIs dynamically");
    return true;
}

bool ValidateModule(HMODULE module) {
    const auto* base = reinterpret_cast<const BYTE*>(module);
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (!dos || dos->e_magic != IMAGE_DOS_SIGNATURE) {
        return false;
    }

    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(
        base + dos->e_lfanew);

    if (nt->Signature != IMAGE_NT_SIGNATURE ||
        nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC) {
        return false;
    }

    const DWORD ts = nt->FileHeader.TimeDateStamp;
    const DWORD image = nt->OptionalHeader.SizeOfImage;

    Wh_Log(
        L"[combined/stage1] LockController identity "
        L"timestamp=0x%08X size=0x%08X",
        ts, image);

    return ts == kExpectedTimestamp &&
           image == kExpectedSizeOfImage;
}

void DumpLockControllerBytes(
    uintptr_t beginRva,
    uintptr_t endRva,
    PCWSTR label)
{
    if (!g_lockController ||
        beginRva >= endRva ||
        beginRva >= kExpectedSizeOfImage) {
        return;
    }

    if (endRva > kExpectedSizeOfImage) {
        endRva = kExpectedSizeOfImage;
    }

    constexpr uintptr_t kMaximumDumpBytes = 0x1000;
    if (endRva - beginRva > kMaximumDumpBytes) {
        Wh_Log(
            L"[stockprobe/controller-cfg] %s span too large "
            L"begin=0x%08llX end=0x%08llX; refusing bulk dump",
            label,
            static_cast<unsigned long long>(beginRva),
            static_cast<unsigned long long>(endRva));
        return;
    }

    const BYTE* const base =
        reinterpret_cast<const BYTE*>(g_lockController);
    constexpr wchar_t digits[] = L"0123456789ABCDEF";

    Wh_Log(
        L"[stockprobe/controller-cfg] BEGIN BYTE DUMP %s "
        L"rva=[0x%08llX,0x%08llX) bytes=%llu",
        label,
        static_cast<unsigned long long>(beginRva),
        static_cast<unsigned long long>(endRva),
        static_cast<unsigned long long>(endRva - beginRva));

    for (uintptr_t rva = beginRva; rva < endRva; rva += 16) {
        const size_t n =
            static_cast<size_t>(
                (endRva - rva) < 16 ? (endRva - rva) : 16);

        wchar_t hex[16 * 3]{};
        size_t pos = 0;
        for (size_t i = 0; i < n; ++i) {
            const BYTE value = base[rva + i];
            hex[pos++] = digits[(value >> 4) & 0xF];
            hex[pos++] = digits[value & 0xF];
            if (i + 1 != n) {
                hex[pos++] = L' ';
            }
        }
        hex[pos] = L'\0';

        Wh_Log(
            L"[stockprobe/controller-cfg] 0x%08llX: %s",
            static_cast<unsigned long long>(rva),
            hex);
    }

    Wh_Log(
        L"[stockprobe/controller-cfg] END BYTE DUMP %s",
        label);
}

bool ValidateLockControllerDirectCallEdge(
    uintptr_t callRva,
    uintptr_t targetRva,
    PCWSTR label)
{
    if (!g_lockController ||
        callRva + 5 > kExpectedSizeOfImage ||
        targetRva >= kExpectedSizeOfImage) {
        Wh_Log(
            L"[stockprobe/controller-cfg] FAIL CLOSED diagnostic: "
            L"%s edge range invalid call=0x%08llX target=0x%08llX",
            label,
            static_cast<unsigned long long>(callRva),
            static_cast<unsigned long long>(targetRva));
        return false;
    }

    const BYTE* const base =
        reinterpret_cast<const BYTE*>(g_lockController);
    const BYTE* const p = base + callRva;
    if (p[0] != 0xE8) {
        Wh_Log(
            L"[stockprobe/controller-cfg] FAIL CLOSED diagnostic: "
            L"%s expected direct E8 at 0x%08llX but opcode=0x%02X",
            label,
            static_cast<unsigned long long>(callRva),
            static_cast<unsigned int>(p[0]));
        return false;
    }

    int32_t rel = 0;
    std::memcpy(&rel, p + 1, sizeof(rel));
    const uintptr_t resolved =
        static_cast<uintptr_t>(
            static_cast<intptr_t>(callRva + 5) +
            static_cast<intptr_t>(rel));

    const bool ok = resolved == targetRva;
    Wh_Log(
        L"[stockprobe/controller-cfg] direct edge %s "
        L"callsite=0x%08llX -> target=0x%08llX expected=0x%08llX ok=%u",
        label,
        static_cast<unsigned long long>(callRva),
        static_cast<unsigned long long>(resolved),
        static_cast<unsigned long long>(targetRva),
        ok ? 1u : 0u);
    return ok;
}

void LogLockControllerValidationQueryMap()
{
    Wh_Log(
        L"[stockprobe/controller-cfg] v0.3.52 query-semantic/classifier-A-B map; "
        L"static original bytes only, no query invocation");

    if (kEmitLegacyBulkStaticDiagnostics) {
        // Historical provenance only. Exact edge/vtable checks below are the
        // active compact validation path in v0.3.52.
        DumpLockControllerBytes(
            RVA_CONTROLLER_IS_APP_VIEW_LOCK_OR_ABOVE,
            RVA_CONTROLLER_IS_APP_VIEW_LOCK_OR_ABOVE_END,
            L"LockScreenControllerProxy::IsAppViewRunningAsLockOrAboveLock");
        DumpLockControllerBytes(
            RVA_CONTROLLER_IS_CALLER_ON_LOCK,
            RVA_CONTROLLER_IS_CALLER_ON_LOCK_END,
            L"LockScreenControllerProxy::IsCallerOnLock");
    }

    bool edgesOk = true;
    edgesOk &= ValidateLockControllerDirectCallEdge(
        RVA_CONTROLLER_PROXY_CALL_IS_APP_VIEW_IMPL,
        RVA_CONTROLLER_IS_APP_VIEW_IMPL,
        L"IsAppViewRunningAsLockOrAboveLock proxy -> forwarded implementation");
    edgesOk &= ValidateLockControllerDirectCallEdge(
        RVA_CONTROLLER_PROXY_CALL_IS_CALLER_ON_LOCK_IMPL,
        RVA_CONTROLLER_IS_CALLER_ON_LOCK_IMPL,
        L"IsCallerOnLock proxy -> forwarded implementation");
    edgesOk &= ValidateLockControllerDirectCallEdge(
        RVA_CONTROLLER_APP_VIEW_CALL_PRIMARY,
        RVA_CONTROLLER_APP_VIEW_PRIMARY,
        L"forwarded app-view query -> primary classifier");
    edgesOk &= ValidateLockControllerDirectCallEdge(
        RVA_CONTROLLER_IS_CALLER_CALL_FAST,
        RVA_CONTROLLER_IS_CALLER_FAST,
        L"forwarded IsCallerOnLock -> fast classifier");
    edgesOk &= ValidateLockControllerDirectCallEdge(
        RVA_CONTROLLER_IS_CALLER_CALL_APP_VIEW,
        RVA_CONTROLLER_IS_APP_VIEW_IMPL,
        L"forwarded IsCallerOnLock -> two-output app-view query");

    if (!edgesOk) {
        Wh_Log(
            L"[stockprobe/controller-cfg] FAIL CLOSED diagnostic: "
            L"v0.3.52 forwarding/helper edge mismatch; deeper implementation "
            L"byte dumps suppressed");
        return;
    }

    Wh_Log(
        L"[stockprobe/controller-cfg] v0.3.52 forwarding/helper edges validated; "
        L"compact semantic map retained (legacy bulk dumps suppressed)");
    Wh_Log(
        L"[stockprobe/controller-cfg] exact semantic reduction map: "
        L"output#1/isLockControllingView <- VisualsController::IsControllingAppView; "
        L"output#2/isAboveLockView <- "
        L"CAboveLockActivationManager::IsAppViewRunningAboveLock; "
        L"IsCallerOnLock accepts IsShellCaller first, otherwise reduces "
        L"isLockControllingView || isAboveLockView");

    if (kEmitLegacyBulkStaticDiagnostics) {
        DumpLockControllerBytes(
            RVA_CONTROLLER_IS_APP_VIEW_IMPL,
            RVA_CONTROLLER_IS_APP_VIEW_IMPL_DIAG_END,
            L"IsAppViewRunningAsLockOrAboveLock forwarded implementation @0x22F90");
        DumpLockControllerBytes(
            RVA_CONTROLLER_APP_VIEW_PRIMARY,
            RVA_CONTROLLER_APP_VIEW_PRIMARY_DIAG_END,
            L"VisualsController::IsControllingAppView @0x48CDC");
        DumpLockControllerBytes(
            RVA_CONTROLLER_IS_CALLER_ON_LOCK_IMPL,
            RVA_CONTROLLER_IS_CALLER_ON_LOCK_IMPL_DIAG_END,
            L"IsCallerOnLock forwarded implementation @0x62220");
        DumpLockControllerBytes(
            RVA_CONTROLLER_IS_CALLER_FAST,
            RVA_CONTROLLER_IS_CALLER_FAST_DIAG_END,
            L"IsShellCaller @0x6FF38");
    }
}

bool IsControllerQueryDiagnosticSymbolRva(uintptr_t rva)
{
    // Small symbol-neighborhood windows only. These are PDB enumeration
    // diagnostics; no target is called or hooked by this helper.
    return
        (rva >= 0x00022F40 && rva < 0x00023240) ||
        (rva >= 0x00048C80 && rva < 0x00049140) ||
        (rva >= 0x000621E0 && rva < 0x00062320) ||
        (rva >= 0x0006FEC0 && rva < 0x00070380);
}

bool ResolveSymbols() {
    SymbolWanted wanted[] = {
        {
            L"??2@YAPEAX_K@Z",
            reinterpret_cast<void**>(&g_operatorNew),
            L"module operator new(size_t)",
            false,
        },
        {
            L"??0VisualsController@@QEAA@XZ",
            reinterpret_cast<void**>(&g_ctor),
            L"VisualsController::VisualsController",
            false,
        },
        {
            L"?RuntimeClassInitialize@VisualsController@@QEAAJIPEAUILockAppHostInteropLocal@@@Z",
            reinterpret_cast<void**>(&g_init),
            L"VisualsController::RuntimeClassInitialize",
            false,
        },
        {
            L"?Start@VisualsController@@QEAAJXZ",
            reinterpret_cast<void**>(&g_start),
            L"VisualsController::Start",
            false,
        },
        {
            L"?Show@VisualsController@@QEAAJ_NPEAUILogonUIDataContext@@I@Z",
            reinterpret_cast<void**>(&g_show),
            L"VisualsController::Show",
            false,
        },
        {
            L"?Terminate@VisualsController@@QEAAJXZ",
            reinterpret_cast<void**>(&g_terminate),
            L"VisualsController::Terminate",
            false,
        },
        {
            L"?HideAllInputOcclusionWindowEntries@BackstopController@@AEAAJXZ",
            reinterpret_cast<void**>(&g_hideAllInputOcclusions),
            L"BackstopController::HideAllInputOcclusionWindowEntries",
            false,
        },
        {
            L"?HideOcclusions@VisualsController@@QEAAJXZ",
            reinterpret_cast<void**>(&g_visualsHideOcclusionsTarget),
            L"VisualsController::HideOcclusions",
            false,
        },
        {
            L"?Show@BackstopController@@QEAAJE@Z",
            reinterpret_cast<void**>(&g_backstopShowTarget),
            L"BackstopController::Show",
            false,
        },
        {
            L"?Hide@BackstopController@@QEAAJXZ",
            reinterpret_cast<void**>(&g_backstopHideTarget),
            L"BackstopController::Hide",
            false,
        },
        {
            L"?NotifyUserActivity@BackstopController@@QEAAJXZ",
            reinterpret_cast<void**>(&g_backstopNotifyUserActivityTarget),
            L"BackstopController::NotifyUserActivity",
            false,
        },
        {
            L"?CreateController@LockScreenControllerProxy@@QEAAJXZ",
            reinterpret_cast<void**>(&g_controllerProxyCreateControllerTarget),
            L"LockScreenControllerProxy::CreateController",
            false,
        },
        {
            L"?DestroyController@LockScreenControllerProxy@@QEAAJ_N@Z",
            reinterpret_cast<void**>(&g_controllerProxyDestroyControllerTarget),
            L"LockScreenControllerProxy::DestroyController",
            false,
        },
        {
            L"?Lock@LockScreenControllerProxy@@UEAAJH@Z",
            reinterpret_cast<void**>(&g_controllerProxyLockTarget),
            L"LockScreenControllerProxy::Lock",
            false,
        },
        {
            L"?UpdateCredentialsRequired@LockScreenControllerProxy@@UEAAJH@Z",
            reinterpret_cast<void**>(&g_controllerProxyUpdateCredentialsRequiredTarget),
            L"LockScreenControllerProxy::UpdateCredentialsRequired",
            false,
        },
        {
            L"?SetLogonUIProcessHandle@LockScreenControllerProxy@@UEAAJ_J@Z",
            reinterpret_cast<void**>(&g_controllerProxySetLogonUIProcessHandleTarget),
            L"LockScreenControllerProxy::SetLogonUIProcessHandle",
            false,
        },
        {
            L"?AreCredentialsRequired@LockScreenControllerProxy@@UEAAJPEAE@Z",
            reinterpret_cast<void**>(&g_controllerProxyAreCredentialsRequiredTarget),
            L"LockScreenControllerProxy::AreCredentialsRequired",
            false,
        },
        {
            L"?ShouldRequireSecureGesture@LockScreenControllerProxy@@UEAAJPEAE@Z",
            reinterpret_cast<void**>(&g_controllerProxyShouldRequireSecureGestureTarget),
            L"LockScreenControllerProxy::ShouldRequireSecureGesture",
            false,
        },
        {
            L"?IsInitialized@LockScreenControllerProxy@@UEAAJPEAE@Z",
            reinterpret_cast<void**>(&g_controllerProxyIsInitializedTarget),
            L"LockScreenControllerProxy::IsInitialized",
            false,
        },
        {
            L"?CreateController@LockScreenDirector@@UEAAJ_JPEAPEAUILockAppHost@@@Z",
            reinterpret_cast<void**>(&g_directorCreateControllerTarget),
            L"LockScreenDirector::CreateController",
            false,
        },
        {
            L"?DestroyController@LockScreenDirector@@UEAAJXZ",
            reinterpret_cast<void**>(&g_directorDestroyControllerTarget),
            L"LockScreenDirector::DestroyController",
            false,
        },
        {
            L"?DestroyControllerImpl@LockScreenDirector@@AEAAJ_N@Z",
            reinterpret_cast<void**>(&g_directorDestroyControllerImplTarget),
            L"LockScreenDirector::DestroyControllerImpl",
            false,
        },
        {
            L"?Shutdown@LockScreenControllerProxy@@UEAAJW4LockAppHostShutdownOptions@@@Z",
            reinterpret_cast<void**>(&g_controllerProxyShutdownTarget),
            L"LockScreenControllerProxy::Shutdown",
            false,
        },
        {
            L"??1LockScreenControllerProxy@@EEAA@XZ",
            reinterpret_cast<void**>(&g_controllerProxyDestructorTarget),
            L"LockScreenControllerProxy::~LockScreenControllerProxy",
            false,
        },
        {
            L"?ExternalBioFeedbackChanged@LockScreenControllerProxy@@UEAAJKPEBG0@Z",
            reinterpret_cast<void**>(&g_controllerProxyExternalBioFeedbackChangedTarget),
            L"LockScreenControllerProxy::ExternalBioFeedbackChanged",
            false,
        },
        {
            L"?GetBioFeedbackState@LockScreenControllerProxy@@UEAAJPEAK@Z",
            reinterpret_cast<void**>(&g_controllerProxyGetBioFeedbackStateTarget),
            L"LockScreenControllerProxy::GetBioFeedbackState",
            false,
        },
        {
            L"?ShowAllInputOcclusionWindowEntries@BackstopController@@AEAAXXZ",
            reinterpret_cast<void**>(&g_showAllInputOcclusionsTarget),
            L"BackstopController::ShowAllInputOcclusionWindowEntries",
            false,
        },
        {
            L"?UpdateBackstop@BackstopWindow@@QEAAJ_N@Z",
            reinterpret_cast<void**>(&g_backstopWindowUpdateBackstopTarget),
            L"BackstopWindow::UpdateBackstop",
            false,
        },
        {
            L"??$MakeAndInitialize@VCLogonUIDataContext@@V1@AEAPEBULOGONUI_DATA_CONTEXT@@@Details@WRL@Microsoft@@YAJPEAPEAVCLogonUIDataContext@@AEAPEBULOGONUI_DATA_CONTEXT@@@Z",
            reinterpret_cast<void**>(&g_makeLogonUIDataContext),
            L"WRL::MakeAndInitialize<CLogonUIDataContext>",
            false,
        },
    };

    WH_FIND_SYMBOL_OPTIONS options{};
    options.optionsSize = sizeof(options);
    options.noUndecoratedSymbols = TRUE;

    WH_FIND_SYMBOL symbol{};
    HANDLE search = Wh_FindFirstSymbol(
        g_lockController, &options, &symbol);

    if (!search) {
        Wh_Log(
            L"[combined/stage1] Wh_FindFirstSymbol failed "
            L"for LockController.dll");
        return false;
    }

    size_t foundCount = 0;

    do {
        PCWSTR decorated = symbol.symbolDecorated;
        if (!decorated || !*decorated) {
            decorated = symbol.symbol;
        }
        if (!decorated || !*decorated) {
            continue;
        }

        const uintptr_t moduleBase =
            reinterpret_cast<uintptr_t>(g_lockController);
        const uintptr_t symbolAddress =
            reinterpret_cast<uintptr_t>(symbol.address);
        if (symbolAddress >= moduleBase &&
            symbolAddress < moduleBase + kExpectedSizeOfImage) {
            const uintptr_t symbolRva = symbolAddress - moduleBase;
            if (kEmitLegacyBulkStaticDiagnostics &&
                IsControllerQueryDiagnosticSymbolRva(symbolRva)) {
                Wh_Log(
                    L"[stockprobe/controller-symbol] PDB symbol "
                    L"rva=0x%08llX decorated=%s",
                    static_cast<unsigned long long>(symbolRva),
                    decorated);
            }

        }

        for (auto& item : wanted) {
            if (item.found ||
                wcscmp(decorated, item.decorated) != 0) {
                continue;
            }

            *item.out = symbol.address;
            item.found = true;
            ++foundCount;

            Wh_Log(
                L"[combined/stage1] resolved %s at %p",
                item.label, symbol.address);
            break;
        }
    } while (Wh_FindNextSymbol(search, &symbol));

    Wh_FindCloseSymbol(search);

    bool ok = true;
    for (const auto& item : wanted) {
        if (!item.found) {
            Wh_Log(
                L"[combined/stage1] MISSING required symbol: %s (%s)",
                item.label, item.decorated);
            ok = false;
        }
    }

    Wh_Log(
        L"[combined/stage1] symbol resolution %llu/%llu",
        static_cast<unsigned long long>(foundCount),
        static_cast<unsigned long long>(ARRAYSIZE(wanted)));

    return ok;
}


struct SecondaryClassifierSymbolRequest {
    HMODULE module;
    void* target;
    uintptr_t targetRva;
    DWORD timeDateStamp;
    DWORD sizeOfImage;
    wchar_t modulePath[MAX_PATH];
};

DWORD WINAPI ResolveSecondaryClassifierSymbolThreadProc(LPVOID parameter)
{
    auto* const request =
        static_cast<SecondaryClassifierSymbolRequest*>(parameter);
    if (!request) {
        return 0;
    }

    const auto cleanup = [&]() {
        if (request->module) {
            FreeLibrary(request->module);
        }
        HeapFree(GetProcessHeap(), 0, request);
    };

    if (!request->module ||
        !request->target ||
        g_unloading.load(std::memory_order_acquire)) {
        cleanup();
        return 0;
    }

    WH_FIND_SYMBOL_OPTIONS options{};
    options.optionsSize = sizeof(options);
    options.noUndecoratedSymbols = TRUE;

    WH_FIND_SYMBOL symbol{};
    HANDLE search = Wh_FindFirstSymbol(
        request->module, &options, &symbol);

    if (!search) {
        Wh_Log(
            L"[stockprobe/controller-secondary] "
            L"Wh_FindFirstSymbol failed owner=%s target=%p "
            L"rva=0x%08llX timestamp=0x%08X size=0x%08X",
            request->modulePath[0] ? request->modulePath : L"<unknown>",
            request->target,
            static_cast<unsigned long long>(request->targetRva),
            request->timeDateStamp,
            request->sizeOfImage);
        cleanup();
        return 0;
    }

    bool foundExact = false;
    uintptr_t nearestAddress = 0;
    wchar_t nearestDecorated[768]{};

    do {
        PCWSTR decorated = symbol.symbolDecorated;
        if (!decorated || !*decorated) {
            decorated = symbol.symbol;
        }
        if (!decorated || !*decorated) {
            continue;
        }

        const uintptr_t address =
            reinterpret_cast<uintptr_t>(symbol.address);
        const uintptr_t targetAddress =
            reinterpret_cast<uintptr_t>(request->target);

        if (symbol.address == request->target) {
            foundExact = true;
            Wh_Log(
                L"[stockprobe/controller-secondary] exact owner PDB symbol "
                L"owner=%s target=%p rva=0x%08llX decorated=%s",
                request->modulePath[0] ? request->modulePath : L"<unknown>",
                request->target,
                static_cast<unsigned long long>(request->targetRva),
                decorated);
        }

        if (address <= targetAddress &&
            address >= reinterpret_cast<uintptr_t>(request->module) &&
            address > nearestAddress) {
            nearestAddress = address;
            wcsncpy_s(
                nearestDecorated,
                ARRAYSIZE(nearestDecorated),
                decorated,
                _TRUNCATE);
        }
    } while (Wh_FindNextSymbol(search, &symbol));

    Wh_FindCloseSymbol(search);

    if (!foundExact) {
        if (nearestAddress && nearestDecorated[0]) {
            const uintptr_t targetAddress =
                reinterpret_cast<uintptr_t>(request->target);
            Wh_Log(
                L"[stockprobe/controller-secondary] no exact owner symbol; "
                L"nearest lower owner=%s targetRva=0x%08llX "
                L"symbolRva=0x%08llX delta=0x%llX decorated=%s",
                request->modulePath[0] ? request->modulePath : L"<unknown>",
                static_cast<unsigned long long>(request->targetRva),
                static_cast<unsigned long long>(
                    nearestAddress -
                    reinterpret_cast<uintptr_t>(request->module)),
                static_cast<unsigned long long>(
                    targetAddress - nearestAddress),
                nearestDecorated);
        } else {
            Wh_Log(
                L"[stockprobe/controller-secondary] no public owner PDB symbol "
                L"available at/below slot+0x58 owner=%s rva=0x%08llX",
                request->modulePath[0] ? request->modulePath : L"<unknown>",
                static_cast<unsigned long long>(request->targetRva));
        }
    }

    cleanup();
    return 0;
}

void ObserveControllerSecondaryClassifier(void* controller)
{
    if (!controller ||
        g_secondaryClassifierMapLogged.load(std::memory_order_acquire)) {
        return;
    }

    void* const secondaryObject =
        *reinterpret_cast<void**>(
            reinterpret_cast<BYTE*>(controller) +
            OFFSET_CONTROLLER_SECONDARY_QUERY_OBJECT);

    if (!secondaryObject) {
        Wh_Log(
            L"[stockprobe/controller-secondary] controller=%p "
            L"+0x78 secondary object is null; will retry on a later "
            L"NotifyUserActivity call",
            controller);
        return;
    }

    void** const vtable =
        *reinterpret_cast<void***>(secondaryObject);
    if (!vtable) {
        Wh_Log(
            L"[stockprobe/controller-secondary] controller=%p "
            L"secondary=%p vtable is null; will retry",
            controller,
            secondaryObject);
        return;
    }

    void* const method =
        vtable[INDEX_SECONDARY_QUERY_VTABLE_METHOD];
    if (!method) {
        Wh_Log(
            L"[stockprobe/controller-secondary] controller=%p "
            L"secondary=%p vtable=%p slot+0x58 is null; will retry",
            controller,
            secondaryObject,
            vtable);
        return;
    }

    bool expected = false;
    if (!g_secondaryClassifierMapLogged.compare_exchange_strong(
            expected,
            true,
            std::memory_order_acq_rel,
            std::memory_order_acquire)) {
        return;
    }

    HMODULE owner = nullptr;
    wchar_t ownerPath[MAX_PATH]{};
    uintptr_t ownerRva = 0;
    DWORD ownerTimeDateStamp = 0;
    DWORD ownerSizeOfImage = 0;

    // Intentionally take a temporary module reference so the detached symbol
    // resolver cannot race a module unload.  This does not load a new module:
    // GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS succeeds only for the already-
    // mapped image which owns the observed method address.
    if (GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
            reinterpret_cast<LPCWSTR>(method),
            &owner) &&
        owner) {
        ownerRva =
            reinterpret_cast<uintptr_t>(method) -
            reinterpret_cast<uintptr_t>(owner);
        GetModuleFileNameW(owner, ownerPath, ARRAYSIZE(ownerPath));

        const auto* base = reinterpret_cast<const BYTE*>(owner);
        const auto* dos =
            reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
        if (dos && dos->e_magic == IMAGE_DOS_SIGNATURE) {
            const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(
                base + dos->e_lfanew);
            if (nt->Signature == IMAGE_NT_SIGNATURE &&
                nt->OptionalHeader.Magic ==
                    IMAGE_NT_OPTIONAL_HDR64_MAGIC) {
                ownerTimeDateStamp = nt->FileHeader.TimeDateStamp;
                ownerSizeOfImage = nt->OptionalHeader.SizeOfImage;
            }
        }
    }

    const uintptr_t moduleBase =
        reinterpret_cast<uintptr_t>(g_lockController);
    const uintptr_t methodAddress =
        reinterpret_cast<uintptr_t>(method);
    const bool inLockController =
        methodAddress >= moduleBase &&
        methodAddress < moduleBase + kExpectedSizeOfImage;
    const uintptr_t controllerRva =
        inLockController ? methodAddress - moduleBase : 0;

    Wh_Log(
        L"[stockprobe/controller-secondary] PASSIVE slot map "
        L"controller=%p secondary(+0x78)=%p vtable=%p "
        L"slot+0x58=%p inLockController=%u controllerRva=0x%08llX "
        L"owner=%p ownerRva=0x%08llX ownerTimestamp=0x%08X "
        L"ownerSize=0x%08X ownerPath=%s",
        controller,
        secondaryObject,
        vtable,
        method,
        inLockController ? 1u : 0u,
        static_cast<unsigned long long>(controllerRva),
        owner,
        static_cast<unsigned long long>(ownerRva),
        ownerTimeDateStamp,
        ownerSizeOfImage,
        ownerPath[0] ? ownerPath : L"<unknown>");

    if (owner &&
        !g_unloading.load(std::memory_order_acquire)) {
        auto* const request =
            static_cast<SecondaryClassifierSymbolRequest*>(
                HeapAlloc(
                    GetProcessHeap(),
                    HEAP_ZERO_MEMORY,
                    sizeof(SecondaryClassifierSymbolRequest)));

        if (request) {
            request->module = owner;
            request->target = method;
            request->targetRva = ownerRva;
            request->timeDateStamp = ownerTimeDateStamp;
            request->sizeOfImage = ownerSizeOfImage;
            wcsncpy_s(
                request->modulePath,
                ARRAYSIZE(request->modulePath),
                ownerPath[0] ? ownerPath : L"<unknown>",
                _TRUNCATE);

            HANDLE thread = CreateThread(
                nullptr,
                0,
                ResolveSecondaryClassifierSymbolThreadProc,
                request,
                0,
                nullptr);

            if (thread) {
                HANDLE prev = g_secondaryClassifierSymbolThread.exchange(
                    thread, std::memory_order_acq_rel);
                if (prev) {
                    CloseHandle(prev);
                }
                owner = nullptr; // resolver owns the temporary module reference
            } else {
                Wh_Log(
                    L"[stockprobe/controller-secondary] symbol resolver "
                    L"thread creation failed err=%lu",
                    GetLastError());
                HeapFree(GetProcessHeap(), 0, request);
            }
        } else {
            Wh_Log(
                L"[stockprobe/controller-secondary] symbol resolver "
                L"request allocation failed");
        }
    }

    if (owner) {
        FreeLibrary(owner);
    }
}

bool IsDefaultInputDesktop() {
    HDESK desktop = OpenInputDesktop(
        0, FALSE, DESKTOP_READOBJECTS);

    if (!desktop) {
        Wh_Log(
            L"[combined/stage1] OpenInputDesktop failed err=%lu",
            GetLastError());
        return false;
    }

    wchar_t name[256]{};
    DWORD needed = 0;

    const BOOL ok = GetUserObjectInformationW(
        desktop,
        UOI_NAME,
        name,
        sizeof(name),
        &needed);

    const DWORD err = ok ? ERROR_SUCCESS : GetLastError();
    CloseDesktop(desktop);

    if (!ok) {
        Wh_Log(
            L"[combined/stage1] "
            L"GetUserObjectInformation(UOI_NAME) failed err=%lu",
            err);
        return false;
    }

    Wh_Log(L"[combined/stage1] input desktop=%s", name);
    return _wcsicmp(name, L"Default") == 0;
}

enum class ProcessPresence {
    Absent,
    Present,
    Error,
};

ProcessPresence QueryProcessInCurrentSession(
    PCWSTR imageName,
    DWORD* outPid)
{
    if (outPid) {
        *outPid = 0;
    }

    if (!imageName || !*imageName) {
        return ProcessPresence::Error;
    }

    DWORD currentSessionId = 0;
    if (!ProcessIdToSessionId(
            GetCurrentProcessId(),
            &currentSessionId)) {
        return ProcessPresence::Error;
    }

    HANDLE snapshot =
        CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);

    if (snapshot == INVALID_HANDLE_VALUE) {
        return ProcessPresence::Error;
    }

    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);

    ProcessPresence result = ProcessPresence::Absent;

    if (Process32FirstW(snapshot, &entry)) {
        do {
            if (_wcsicmp(entry.szExeFile, imageName) != 0) {
                continue;
            }

            DWORD candidateSessionId = 0;
            if (!ProcessIdToSessionId(
                    entry.th32ProcessID,
                    &candidateSessionId)) {
                result = ProcessPresence::Error;
                break;
            }

            if (candidateSessionId != currentSessionId) {
                continue;
            }

            if (outPid) {
                *outPid = entry.th32ProcessID;
            }

            result = ProcessPresence::Present;
            break;
        } while (Process32NextW(snapshot, &entry));
    }

    CloseHandle(snapshot);
    return result;
}

bool IsLogonUiRunningInCurrentSession() {
    DWORD currentSessionId = 0;
    if (!ProcessIdToSessionId(
            GetCurrentProcessId(),
            &currentSessionId)) {
        Wh_Log(
            L"[combined/stage1] ProcessIdToSessionId(self) failed "
            L"err=%lu; failing closed",
            GetLastError());
        return true;
    }

    HANDLE snapshot =
        CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);

    if (snapshot == INVALID_HANDLE_VALUE) {
        Wh_Log(
            L"[combined/stage1] process snapshot failed "
            L"err=%lu; failing closed",
            GetLastError());
        return true;
    }

    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);

    bool found = false;

    if (Process32FirstW(snapshot, &entry)) {
        do {
            if (_wcsicmp(entry.szExeFile, L"LogonUI.exe") != 0) {
                continue;
            }

            DWORD candidateSessionId = 0;
            if (!ProcessIdToSessionId(
                    entry.th32ProcessID,
                    &candidateSessionId)) {
                Wh_Log(
                    L"[combined/stage1] LogonUI.exe pid=%lu session "
                    L"query failed err=%lu; failing closed",
                    entry.th32ProcessID,
                    GetLastError());
                found = true;
                break;
            }

            if (candidateSessionId != currentSessionId) {
                Wh_Log(
                    L"[combined/stage1] ignoring LogonUI.exe pid=%lu "
                    L"from other session=%lu (current=%lu)",
                    entry.th32ProcessID,
                    candidateSessionId,
                    currentSessionId);
                continue;
            }

            found = true;
            Wh_Log(
                L"[combined/stage1] LogonUI.exe is running in current "
                L"session=%lu pid=%lu; refusing test",
                currentSessionId,
                entry.th32ProcessID);
            break;
        } while (Process32NextW(snapshot, &entry));
    }

    CloseHandle(snapshot);
    return found;
}


// Forward declaration: the fail-secure helper below restores the native
// Backstop accent before the full helper implementation appears later in the
// presentation utility section.
bool SetStandaloneBackstopAccentPolicy(
    HWND hwnd,
    int accentState,
    int accentFlags,
    DWORD gradientColor);

// The active LockWorkStation/WTS crash-handoff experiment was rolled back
// in v0.3.53d. Keep only the opaque-Backstop restoration helper used by
// standalone crash cleanup; no session-lock query remains live.
bool RestoreOpaqueBackstopForCrash(
    void* backstopController,
    void* backstopWindow,
    HWND backstopHwnd,
    DWORD originalBackstopColor,
    bool* backstopAccentDisabled)
{
    bool opaque = false;

    if (backstopWindow && g_backstopWindowUpdateBackstopTarget) {
        const HRESULT hr =
            g_backstopWindowUpdateBackstopTarget(
                backstopWindow,
                false);
        Wh_Log(
            L"[combined/stage21] fail-secure "
            L"BackstopWindow::UpdateBackstop(false) -> 0x%08X",
            static_cast<unsigned int>(hr));
        opaque = SUCCEEDED(hr);
    }

    if (backstopHwnd &&
        SetStandaloneBackstopAccentPolicy(
            backstopHwnd,
            1,
            0x0D,
            originalBackstopColor)) {
        opaque = true;
        if (backstopAccentDisabled) {
            *backstopAccentDisabled = false;
        }
    }

    DWORD state = 0;
    if (backstopController) {
        state = *reinterpret_cast<volatile const DWORD*>(
            reinterpret_cast<const BYTE*>(backstopController) + 0x50);
    }

    Wh_Log(
        L"[combined/stage21] fail-secure privacy Backstop "
        L"restore result=%u state=%lu hwnd=%p",
        opaque ? 1u : 0u,
        state,
        backstopHwnd);

    return opaque;
}

uintptr_t ModuleAddress(uintptr_t rva) {
    return reinterpret_cast<uintptr_t>(g_lockController) + rva;
}

bool ValidateDataContextObject(
    void* classObject,
    void** outInterface)
{
    if (!classObject || !outInterface || !g_lockController) {
        return false;
    }

    *outInterface = nullptr;

    BYTE* objectBytes = reinterpret_cast<BYTE*>(classObject);
    void* baseVtable =
        *reinterpret_cast<void**>(objectBytes + 0x00);
    void* ifaceVtable =
        *reinterpret_cast<void**>(objectBytes + 0x08);

    const void* expectedBaseVtable =
        reinterpret_cast<void*>(
            ModuleAddress(RVA_DATACONTEXT_BASE_VTABLE));
    const void* expectedIfaceVtable =
        reinterpret_cast<void*>(
            ModuleAddress(RVA_DATACONTEXT_IFACE_VTABLE));

    if (baseVtable != expectedBaseVtable ||
        ifaceVtable != expectedIfaceVtable) {
        Wh_Log(
            L"[combined/stage2] FAIL CLOSED: CLogonUIDataContext "
            L"subobject layout mismatch baseVtable=%p expected=%p "
            L"ifaceVtable=%p expected=%p",
            baseVtable,
            expectedBaseVtable,
            ifaceVtable,
            expectedIfaceVtable);
        return false;
    }

    void** slots = reinterpret_cast<void**>(ifaceVtable);

    const uintptr_t expectedSlots[] = {
        RVA_DC_QI,
        RVA_DC_ADDREF,
        RVA_DC_RELEASE,
        RVA_DC_GET_REQUIRE_SECURE_GESTURE,
        RVA_DC_GET_SHOW_SPEED_BUMP,
        RVA_DC_GET_SECURE_GESTURE_TEXT,
        RVA_DC_GET_SPEED_BUMP_TEXT,
        RVA_DC_GET_LOCK_INSTANCE_COOKIE,
        RVA_DC_GET_IS_ALT_VIEW,
        RVA_DC_GET_CREDENTIALS_REQUIRED,
    };

    for (size_t i = 0; i < ARRAYSIZE(expectedSlots); ++i) {
        void* expected =
            reinterpret_cast<void*>(
                ModuleAddress(expectedSlots[i]));

        if (slots[i] != expected) {
            Wh_Log(
                L"[combined/stage2] FAIL CLOSED: "
                L"ILogonUIDataContext vtable slot %llu mismatch "
                L"actual=%p expected=%p",
                static_cast<unsigned long long>(i),
                slots[i],
                expected);
            return false;
        }
    }

    *outInterface = objectBytes + 0x08;

    Wh_Log(
        L"[combined/stage2] CLogonUIDataContext exact-build "
        L"subobject/vtable validation passed owner=%p iface=%p",
        classObject,
        *outInterface);

    return true;
}

ULONG ReleaseDataContextOwner(void* classObject) {
    if (!classObject || !g_lockController) {
        return 0;
    }

    BYTE* objectBytes = reinterpret_cast<BYTE*>(classObject);
    void** baseVtable =
        *reinterpret_cast<void***>(objectBytes + 0x00);

    const void* expectedBaseVtable =
        reinterpret_cast<void*>(
            ModuleAddress(RVA_DATACONTEXT_BASE_VTABLE));

    if (reinterpret_cast<void*>(baseVtable) != expectedBaseVtable ||
        !baseVtable[2]) {
        Wh_Log(
            L"[combined/stage2] FAIL CLOSED: refusing owner Release "
            L"because base vtable is not the exact validated vtable "
            L"actual=%p expected=%p",
            baseVtable,
            expectedBaseVtable);
        return 0;
    }

    auto release =
        reinterpret_cast<ReleaseObject_t>(baseVtable[2]);
    return release(classObject);
}

HRESULT CreatePresentationDataContext(
    unsigned int cookie,
    void** outOwner,
    void** outDataContext)
{
    if (!outOwner || !outDataContext) {
        return E_POINTER;
    }

    *outOwner = nullptr;
    *outDataContext = nullptr;

    if (!g_makeLogonUIDataContext) {
        return E_POINTER;
    }

    static constexpr wchar_t kEmpty[] = L"";

    NativeLogonUIDataContext native{};

    // Presentation metadata only. These values are copied into a standalone
    // CLogonUIDataContext. This does NOT call UpdateCredentialsRequired and
    // does not mutate a real LockScreenController's authentication state.
    native.shouldRequireSecureGesture = 0;
    native.shouldShowSpeedBump = 0;
    native.speedBumpText = kEmpty;
    native.secureGestureText = kEmpty;
    native.lockInstanceCookie = cookie;
    native.isAltView = 0;
    native.areCredentialsRequired = 0;

    const NativeLogonUIDataContext* nativePtr = &native;
    void* classObject = nullptr;

    HRESULT hr =
        g_makeLogonUIDataContext(&classObject, &nativePtr);

    Wh_Log(
        L"[combined/stage2] native CLogonUIDataContext "
        L"MakeAndInitialize -> 0x%08X owner=%p cookie=%u",
        static_cast<unsigned int>(hr),
        classObject,
        cookie);

    if (FAILED(hr) || !classObject) {
        if (classObject) {
            ReleaseDataContextOwner(classObject);
        }
        return FAILED(hr) ? hr : E_FAIL;
    }

    void* iface = nullptr;
    if (!ValidateDataContextObject(classObject, &iface)) {
        ULONG refs = ReleaseDataContextOwner(classObject);

        Wh_Log(
            L"[combined/stage2] rejected CLogonUIDataContext "
            L"owner; Release -> remaining=%lu",
            refs);

        return E_NOINTERFACE;
    }

    // Keep the base-object owner reference alive until AFTER Terminate().
    // The +0x08 interface is borrowed from that live owner and is never
    // independently released.
    *outOwner = classObject;
    *outDataContext = iface;
    return S_OK;
}

ULONG ReleaseVisuals(void* object) {
    if (!object || !g_visualsRelease) {
        return 0;
    }

    return g_visualsRelease(object);
}

HANDLE CreateLockAppWritableEvent(PCWSTR name) {
    if (!name ||
        !g_ConvertStringSecurityDescriptorToSecurityDescriptorW) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return nullptr;
    }

    // LockApp.exe runs in AppContainer. Explorer's default named-event DACL
    // isn't enough for the packaged process to open EVENT_MODIFY_STATE.
    //
    // AC = ALL APPLICATION PACKAGES. The low mandatory label allows a
    // low-integrity/AppContainer client to set the event. WD keeps ordinary
    // current-session processes compatible with the explicit DACL.
    //
    // The object is Local\ (per-session) and the only effect of signaling it
    // is requesting our own presentation cleanup.
    constexpr PCWSTR kEventSddl =
        L"D:(A;;GA;;;WD)(A;;GA;;;AC)S:(ML;;NW;;;LW)";

    PSECURITY_DESCRIPTOR descriptor = nullptr;
    if (!g_ConvertStringSecurityDescriptorToSecurityDescriptorW(
            kEventSddl,
            1, // SDDL_REVISION_1
            &descriptor,
            nullptr)) {
        return nullptr;
    }

    SECURITY_ATTRIBUTES attributes{};
    attributes.nLength = sizeof(attributes);
    attributes.lpSecurityDescriptor = descriptor;
    attributes.bInheritHandle = FALSE;

    HANDLE eventHandle =
        CreateEventW(
            &attributes,
            TRUE,
            FALSE,
            name);

    DWORD createError = GetLastError();
    LocalFree(descriptor);
    SetLastError(createError);

    return eventHandle;
}

struct LabAccentPolicy {
    int accentState;
    int accentFlags;
    DWORD gradientColor;
    int animationId;
};

struct LabWindowCompositionAttributeData {
    int attribute;
    PVOID data;
    SIZE_T sizeOfData;
};

using SetWindowCompositionAttribute_t =
    BOOL (WINAPI*)(
        HWND hwnd,
        LabWindowCompositionAttributeData* data);

bool ResolveBackstopWindowFromVisuals(
    void* visuals,
    void** outBackstopController,
    void** outBackstopWindow,
    HWND* outHwnd)
{
    if (!visuals || !g_lockController ||
        !outBackstopController || !outBackstopWindow || !outHwnd) {
        return false;
    }

    *outBackstopController = nullptr;
    *outBackstopWindow = nullptr;
    *outHwnd = nullptr;

    BYTE* const moduleBase =
        reinterpret_cast<BYTE*>(g_lockController);
    BYTE* const visualsBytes =
        reinterpret_cast<BYTE*>(visuals);

    void* backstopController =
        *reinterpret_cast<void**>(
            visualsBytes + OFFSET_VISUALS_BACKSTOP_VALUE);

    if (!backstopController) {
        Wh_Log(
            L"[combined/stage4] FAIL CLOSED: "
            L"VisualsController BackstopController is null");
        return false;
    }

    void* const controllerVtable =
        *reinterpret_cast<void**>(backstopController);
    void* const expectedControllerVtable =
        moduleBase + RVA_BACKSTOP_CONTROLLER_VTABLE;

    if (controllerVtable != expectedControllerVtable) {
        Wh_Log(
            L"[combined/stage4] FAIL CLOSED: BackstopController "
            L"vtable mismatch actual=%p expected=%p",
            controllerVtable,
            expectedControllerVtable);
        return false;
    }

    BYTE* const controllerBytes =
        reinterpret_cast<BYTE*>(backstopController);

    void* backstopWindow =
        *reinterpret_cast<void**>(
            controllerBytes + OFFSET_BACKSTOP_WINDOW);

    if (!backstopWindow) {
        Wh_Log(
            L"[combined/stage4] FAIL CLOSED: "
            L"BackstopController BackstopWindow is null");
        return false;
    }

    BYTE* const windowBytes =
        reinterpret_cast<BYTE*>(backstopWindow);

    void* const primaryVtable =
        *reinterpret_cast<void**>(windowBytes);
    void* const occlusionVtable =
        *reinterpret_cast<void**>(windowBytes + 0x10);

    void* const expectedPrimaryVtable =
        moduleBase + RVA_BACKSTOP_WINDOW_VTABLE;
    void* const expectedOcclusionVtable =
        moduleBase + RVA_BACKSTOP_WINDOW_OCCL_VTABLE;

    if (primaryVtable != expectedPrimaryVtable ||
        occlusionVtable != expectedOcclusionVtable) {
        Wh_Log(
            L"[combined/stage4] FAIL CLOSED: BackstopWindow "
            L"vtable mismatch primary=%p/%p occlusion=%p/%p",
            primaryVtable,
            expectedPrimaryVtable,
            occlusionVtable,
            expectedOcclusionVtable);
        return false;
    }

    // Exact build: BackstopWindow stores its HWND at +0x18.
    HWND const hwnd =
        *reinterpret_cast<HWND*>(windowBytes + 0x18);

    if (!hwnd) {
        Wh_Log(
            L"[combined/stage4] FAIL CLOSED: "
            L"BackstopWindow HWND is null");
        return false;
    }

    *outBackstopController = backstopController;
    *outBackstopWindow = backstopWindow;
    *outHwnd = hwnd;

    Wh_Log(
        L"[combined/stage4] Backstop exact-build HWND validation "
        L"passed controller=%p window=%p hwnd=%p",
        backstopController,
        backstopWindow,
        hwnd);

    return true;
}

bool SetStandaloneBackstopAccentPolicy(
    HWND hwnd,
    int accentState,
    int accentFlags,
    DWORD gradientColor)
{
    if (!hwnd || !g_lockController) {
        return false;
    }

    BYTE* const moduleBase =
        reinterpret_cast<BYTE*>(g_lockController);

    // Native BackstopController::Show() calls through this exact delayed-IAT
    // slot. We invoke this helper only AFTER Show() succeeded, so the delay
    // import has already been exercised by Windows itself.
    auto* const iatSlot =
        reinterpret_cast<SetWindowCompositionAttribute_t*>(
            moduleBase +
            RVA_IAT_SET_WINDOW_COMPOSITION_ATTRIBUTE);

    SetWindowCompositionAttribute_t const fn = *iatSlot;

    if (!fn) {
        Wh_Log(
            L"[combined/stage4] FAIL CLOSED: "
            L"SetWindowCompositionAttribute IAT is null");
        return false;
    }

    LabAccentPolicy policy{};
    policy.accentState = accentState;
    policy.accentFlags = accentFlags;
    policy.gradientColor = gradientColor;
    policy.animationId = 0;

    LabWindowCompositionAttributeData data{};
    data.attribute = 19; // WCA_ACCENT_POLICY
    data.data = &policy;
    data.sizeOfData = sizeof(policy);

    BOOL const ok = fn(hwnd, &data);

    Wh_Log(
        L"[combined/stage4] SetWindowCompositionAttribute("
        L"hwnd=%p state=%d flags=0x%X color=0x%08X) -> %d",
        hwnd,
        accentState,
        accentFlags,
        gradientColor,
        ok ? 1 : 0);

    return ok != FALSE;
}

bool ApplyStandaloneBackstopAlpha(
    void* visuals,
    DWORD** outColorField,
    DWORD* outOriginalColor)
{
    if (!visuals || !g_lockController ||
        !outColorField || !outOriginalColor) {
        return false;
    }

    *outColorField = nullptr;
    *outOriginalColor = 0;

    BYTE* const moduleBase =
        reinterpret_cast<BYTE*>(g_lockController);
    BYTE* const visualsBytes =
        reinterpret_cast<BYTE*>(visuals);

    // GuardedData<ComPtr<BackstopController>> stores the stable ComPtr at
    // VisualsController+0x60 on this exact build. Start() has already
    // completed, and we own the VisualsController until Terminate().
    void* backstopController =
        *reinterpret_cast<void**>(
            visualsBytes + OFFSET_VISUALS_BACKSTOP_VALUE);

    if (!backstopController) {
        Wh_Log(
            L"[combined/stage3] FAIL CLOSED: "
            L"VisualsController BackstopController is null");
        return false;
    }

    void* const controllerVtable =
        *reinterpret_cast<void**>(backstopController);
    void* const expectedControllerVtable =
        moduleBase + RVA_BACKSTOP_CONTROLLER_VTABLE;

    if (controllerVtable != expectedControllerVtable) {
        Wh_Log(
            L"[combined/stage3] FAIL CLOSED: BackstopController "
            L"vtable mismatch actual=%p expected=%p",
            controllerVtable,
            expectedControllerVtable);
        return false;
    }

    BYTE* const controllerBytes =
        reinterpret_cast<BYTE*>(backstopController);

    void* backstopWindow =
        *reinterpret_cast<void**>(
            controllerBytes + OFFSET_BACKSTOP_WINDOW);

    if (!backstopWindow) {
        Wh_Log(
            L"[combined/stage3] FAIL CLOSED: "
            L"BackstopController BackstopWindow is null");
        return false;
    }

    BYTE* const windowBytes =
        reinterpret_cast<BYTE*>(backstopWindow);

    void* const primaryVtable =
        *reinterpret_cast<void**>(windowBytes);
    void* const occlusionVtable =
        *reinterpret_cast<void**>(windowBytes + 0x10);

    void* const expectedPrimaryVtable =
        moduleBase + RVA_BACKSTOP_WINDOW_VTABLE;
    void* const expectedOcclusionVtable =
        moduleBase + RVA_BACKSTOP_WINDOW_OCCL_VTABLE;

    if (primaryVtable != expectedPrimaryVtable ||
        occlusionVtable != expectedOcclusionVtable) {
        Wh_Log(
            L"[combined/stage3] FAIL CLOSED: BackstopWindow "
            L"vtable mismatch primary=%p/%p occlusion=%p/%p",
            primaryVtable,
            expectedPrimaryVtable,
            occlusionVtable,
            expectedOcclusionVtable);
        return false;
    }

    DWORD* const colorField =
        reinterpret_cast<DWORD*>(
            windowBytes + OFFSET_BACKSTOP_COLOR);

    const DWORD originalColor = *colorField;

    int alpha = Wh_GetIntSetting(L"backstopAlpha");
    if (alpha < 0) {
        alpha = 0;
    } else if (alpha > 255) {
        alpha = 255;
    }

    const DWORD patchedColor =
        (originalColor & 0x00FFFFFFu) |
        (static_cast<DWORD>(alpha) << 24);

    *colorField = patchedColor;

    *outColorField = colorField;
    *outOriginalColor = originalColor;

    Wh_Log(
        L"[combined/stage3] BackstopWindow exact-build validation "
        L"passed controller=%p window=%p colorField=%p",
        backstopController,
        backstopWindow,
        colorField);

    Wh_Log(
        L"[combined/stage3] standalone Backstop gradient color "
        L"0x%08X -> 0x%08X (alpha=%d)",
        originalColor,
        patchedColor,
        alpha);

    return true;
}

DWORD GetDurationMs() {
    int value = Wh_GetIntSetting(L"durationMs");

    if (value < 3000) {
        value = 3000;
    } else if (value > 300000) {
        value = 300000;
    }

    return static_cast<DWORD>(value);
}

void CloseGuard() {
    if (g_instanceGuard) {
        CloseHandle(g_instanceGuard);
        g_instanceGuard = nullptr;
    }
}

void LoadStockProbeSettings() {
    g_stockProbeLogging.store(
        Wh_GetIntSetting(L"stockProbeLogging") != 0,
        std::memory_order_release);
    g_stockProbeIncludeStandalone.store(
        Wh_GetIntSetting(L"stockProbeIncludeStandalone") != 0,
        std::memory_order_release);

    bool restoreOnIdle = true;
    PCWSTR idleReset =
        Wh_GetStringSetting(L"idleResetBehavior");

    if (idleReset &&
        _wcsicmp(idleReset, L"keep") == 0) {
        restoreOnIdle = false;
    }

    // "windows", "restore", and unknown values fail to the exact-build
    // native profile: restore black on raw idle flag bit 0x8.
    Wh_FreeStringSetting(idleReset);

    g_restoreOnIdle.store(
        restoreOnIdle,
        std::memory_order_release);
}

struct ProbeBackstopState {
    DWORD state;
    unsigned int storedShowMode;
    unsigned int userActivity;
    void* window;
};

ProbeBackstopState ReadProbeBackstopState(void* self) {
    ProbeBackstopState s{};
    if (!self) {
        return s;
    }

    const BYTE* const p =
        reinterpret_cast<const BYTE*>(self);

    s.storedShowMode =
        static_cast<unsigned int>(
            *reinterpret_cast<volatile const BYTE*>(p + 0x30));
    s.userActivity =
        static_cast<unsigned int>(
            *reinterpret_cast<volatile const BYTE*>(p + 0x40));
    s.state =
        *reinterpret_cast<volatile const DWORD*>(p + 0x50);
    s.window =
        *reinterpret_cast<void* const volatile*>(p + 0x20);
    return s;
}

bool IsLabBackstop(void* self) {
    return self &&
           self == g_labBackstopController.load(
                       std::memory_order_acquire);
}

bool IsLabVisuals(void* self) {
    return self &&
           self == g_labVisualsController.load(
                       std::memory_order_acquire);
}

bool ShouldProbeLog(bool lab) {
    if (!g_stockProbeLogging.load(std::memory_order_acquire)) {
        return false;
    }

    return !lab ||
           g_stockProbeIncludeStandalone.load(
               std::memory_order_acquire);
}

unsigned long NextProbeSequence() {
    return g_stockProbeSequence.fetch_add(
               1, std::memory_order_relaxed) + 1;
}

HRESULT __fastcall ProbeVisualsShow_Hook(
    void* self,
    bool credentialsRequired,
    void* dataContext,
    unsigned int cookie)
{
    const bool lab = IsLabVisuals(self);
    const bool log = ShouldProbeLog(lab);
    unsigned long seq = 0;

    if (log) {
        seq = NextProbeSequence();
        Wh_Log(
            L"[stockprobe] #%lu t=%llu tid=%lu "
            L"ENTER VisualsController::Show "
            L"this=%p lab=%u credentialsRequired=%u "
            L"dataContext=%p cookie=%u",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            self,
            lab ? 1u : 0u,
            credentialsRequired ? 1u : 0u,
            dataContext,
            cookie);
    }

    const HRESULT hr =
        g_probeVisualsShowOriginal(
            self,
            credentialsRequired,
            dataContext,
            cookie);

    if (log) {
        void* backstop = nullptr;
        if (self) {
            backstop =
                *reinterpret_cast<void* const volatile*>(
                    reinterpret_cast<const BYTE*>(self) +
                    OFFSET_VISUALS_BACKSTOP_VALUE);
        }

        Wh_Log(
            L"[stockprobe] #%lu t=%llu tid=%lu "
            L"LEAVE VisualsController::Show -> 0x%08X "
            L"backstop=%p",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            static_cast<unsigned int>(hr),
            backstop);
    }

    return hr;
}

HRESULT __fastcall ProbeVisualsTerminate_Hook(void* self) {
    const bool lab = IsLabVisuals(self);
    const bool log = ShouldProbeLog(lab);
    unsigned long seq = 0;

    if (log) {
        seq = NextProbeSequence();
        Wh_Log(
            L"[stockprobe] #%lu t=%llu tid=%lu "
            L"ENTER VisualsController::Terminate this=%p lab=%u",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            self,
            lab ? 1u : 0u);
    }

    const HRESULT hr =
        g_probeVisualsTerminateOriginal(self);

    if (log) {
        Wh_Log(
            L"[stockprobe] #%lu t=%llu tid=%lu "
            L"LEAVE VisualsController::Terminate -> 0x%08X",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            static_cast<unsigned int>(hr));
    }

    return hr;
}

HRESULT __fastcall ProbeVisualsHideOcclusions_Hook(void* self) {
    const bool lab = IsLabVisuals(self);
    const bool log = ShouldProbeLog(lab);
    unsigned long seq = 0;

    if (log) {
        seq = NextProbeSequence();
        Wh_Log(
            L"[stockprobe] #%lu t=%llu tid=%lu "
            L"ENTER VisualsController::HideOcclusions this=%p lab=%u",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            self,
            lab ? 1u : 0u);
    }

    const HRESULT hr =
        g_probeVisualsHideOcclusionsOriginal(self);

    if (log) {
        Wh_Log(
            L"[stockprobe] #%lu t=%llu tid=%lu "
            L"LEAVE VisualsController::HideOcclusions -> 0x%08X",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            static_cast<unsigned int>(hr));
    }

    return hr;
}

HRESULT __fastcall ProbeBackstopShow_Hook(
    void* self,
    unsigned char mode)
{
    const bool lab = IsLabBackstop(self);
    const bool log = ShouldProbeLog(lab);
    ProbeBackstopState before{};
    unsigned long seq = 0;

    if (log) {
        before = ReadProbeBackstopState(self);
        seq = NextProbeSequence();

        Wh_Log(
            L"[stockprobe] #%lu t=%llu tid=%lu "
            L"ENTER BackstopController::Show "
            L"this=%p lab=%u arg=%u "
            L"state=%lu storedMode=%u userActivity=%u window=%p",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            self,
            lab ? 1u : 0u,
            static_cast<unsigned int>(mode),
            before.state,
            before.storedShowMode,
            before.userActivity,
            before.window);
    }

    const HRESULT hr =
        g_probeBackstopShowOriginal(self, mode);

    if (log) {
        const auto after = ReadProbeBackstopState(self);

        Wh_Log(
            L"[stockprobe] #%lu t=%llu tid=%lu "
            L"LEAVE BackstopController::Show -> 0x%08X "
            L"state=%lu->%lu storedMode=%u->%u "
            L"userActivity=%u->%u window=%p",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            static_cast<unsigned int>(hr),
            before.state,
            after.state,
            before.storedShowMode,
            after.storedShowMode,
            before.userActivity,
            after.userActivity,
            after.window);
    }

    return hr;
}

HRESULT __fastcall ProbeBackstopHide_Hook(void* self) {
    const bool lab = IsLabBackstop(self);
    const bool log = ShouldProbeLog(lab);
    ProbeBackstopState before{};
    unsigned long seq = 0;

    if (log) {
        before = ReadProbeBackstopState(self);
        seq = NextProbeSequence();

        Wh_Log(
            L"[stockprobe] #%lu t=%llu tid=%lu "
            L"ENTER BackstopController::Hide "
            L"this=%p lab=%u state=%lu storedMode=%u userActivity=%u",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            self,
            lab ? 1u : 0u,
            before.state,
            before.storedShowMode,
            before.userActivity);
    }

    const HRESULT hr =
        g_probeBackstopHideOriginal(self);

    if (log) {
        const auto after = ReadProbeBackstopState(self);

        Wh_Log(
            L"[stockprobe] #%lu t=%llu tid=%lu "
            L"LEAVE BackstopController::Hide -> 0x%08X "
            L"state=%lu->%lu storedMode=%u->%u userActivity=%u->%u",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            static_cast<unsigned int>(hr),
            before.state,
            after.state,
            before.storedShowMode,
            after.storedShowMode,
            before.userActivity,
            after.userActivity);
    }

    return hr;
}

HRESULT __fastcall ProbeControllerProxyExternalBioFeedbackChanged_Hook(
    void* self,
    unsigned long state,
    const wchar_t* label,
    const wchar_t* accessibilityText)
{
    const bool log = g_stockProbeLogging.load(std::memory_order_acquire);
    unsigned long seq = 0;

    if (log) {
        seq = NextProbeSequence();
        Wh_Log(
            L"[stockprobe/bio] #%lu t=%llu tid=%lu "
            L"ENTER LockScreenControllerProxy::ExternalBioFeedbackChanged "
            L"this=%p state=%lu label=%p accessibility=%p",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            self,
            state,
            label,
            accessibilityText);
    }

    const HRESULT hr =
        g_probeControllerProxyExternalBioFeedbackChangedOriginal(
            self, state, label, accessibilityText);

    if (log) {
        Wh_Log(
            L"[stockprobe/bio] #%lu t=%llu tid=%lu "
            L"LEAVE LockScreenControllerProxy::ExternalBioFeedbackChanged "
            L"this=%p state=%lu -> 0x%08X",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            self,
            state,
            static_cast<unsigned int>(hr));
    }

    return hr;
}

HRESULT __fastcall ProbeControllerProxyGetBioFeedbackState_Hook(
    void* self,
    unsigned long* state)
{
    const bool log = g_stockProbeLogging.load(std::memory_order_acquire);
    unsigned long seq = 0;

    if (log) {
        seq = NextProbeSequence();
        Wh_Log(
            L"[stockprobe/bio] #%lu t=%llu tid=%lu "
            L"ENTER LockScreenControllerProxy::GetBioFeedbackState "
            L"this=%p out=%p",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            self,
            state);
    }

    const HRESULT hr =
        g_probeControllerProxyGetBioFeedbackStateOriginal(self, state);

    if (log) {
        const unsigned long value =
            (SUCCEEDED(hr) && state) ? *state : 0xFFFFFFFFul;

        Wh_Log(
            L"[stockprobe/bio] #%lu t=%llu tid=%lu "
            L"LEAVE LockScreenControllerProxy::GetBioFeedbackState "
            L"this=%p -> 0x%08X state=%lu",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            self,
            static_cast<unsigned int>(hr),
            value);
    }

    return hr;
}

HRESULT __fastcall ProbeDirectorCreateController_Hook(
    void* self,
    long long processHandleValue,
    void** outLockAppHost)
{
    const bool log = g_stockProbeLogging.load(std::memory_order_acquire);
    unsigned long seq = 0;

    DWORD waitResult = WAIT_FAILED;
    DWORD waitError = ERROR_SUCCESS;

    if (log) {
        seq = NextProbeSequence();

        if (processHandleValue) {
            SetLastError(ERROR_SUCCESS);
            waitResult = WaitForSingleObject(
                reinterpret_cast<HANDLE>(
                    static_cast<uintptr_t>(processHandleValue)),
                0);
            waitError = GetLastError();
        }

        Wh_Log(
            L"[stockprobe/ownership] #%lu t=%llu tid=%lu "
            L"ENTER LockScreenDirector::CreateController "
            L"this=%p lifetimeHandle=0x%llX wait=0x%08X waitErr=%lu out=%p",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            self,
            static_cast<unsigned long long>(processHandleValue),
            static_cast<unsigned int>(waitResult),
            waitError,
            outLockAppHost);
    }

    const HRESULT hr =
        g_probeDirectorCreateControllerOriginal(
            self,
            processHandleValue,
            outLockAppHost);

    if (log) {
        void* host =
            (SUCCEEDED(hr) && outLockAppHost)
                ? *outLockAppHost
                : nullptr;

        Wh_Log(
            L"[stockprobe/ownership] #%lu t=%llu tid=%lu "
            L"LEAVE LockScreenDirector::CreateController "
            L"this=%p -> 0x%08X ILockAppHost=%p",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            self,
            static_cast<unsigned int>(hr),
            host);
    }

    return hr;
}

HRESULT __fastcall ProbeDirectorDestroyController_Hook(
    void* self)
{
    const bool log = g_stockProbeLogging.load(std::memory_order_acquire);
    unsigned long seq = 0;

    if (log) {
        seq = NextProbeSequence();
        Wh_Log(
            L"[stockprobe/ownership] #%lu t=%llu tid=%lu "
            L"ENTER LockScreenDirector::DestroyController this=%p",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            self);
    }

    const HRESULT hr =
        g_probeDirectorDestroyControllerOriginal(self);

    if (log) {
        Wh_Log(
            L"[stockprobe/ownership] #%lu t=%llu tid=%lu "
            L"LEAVE LockScreenDirector::DestroyController "
            L"this=%p -> 0x%08X",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            self,
            static_cast<unsigned int>(hr));
    }

    return hr;
}

HRESULT __fastcall ProbeDirectorDestroyControllerImpl_Hook(
    void* self,
    bool processExited)
{
    const bool log = g_stockProbeLogging.load(std::memory_order_acquire);
    unsigned long seq = 0;

    if (log) {
        seq = NextProbeSequence();
        Wh_Log(
            L"[stockprobe/ownership] #%lu t=%llu tid=%lu "
            L"ENTER LockScreenDirector::DestroyControllerImpl "
            L"this=%p flag=%u",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            self,
            processExited ? 1u : 0u);
    }

    const HRESULT hr =
        g_probeDirectorDestroyControllerImplOriginal(
            self,
            processExited);

    if (log) {
        Wh_Log(
            L"[stockprobe/ownership] #%lu t=%llu tid=%lu "
            L"LEAVE LockScreenDirector::DestroyControllerImpl "
            L"this=%p flag=%u -> 0x%08X",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            self,
            processExited ? 1u : 0u,
            static_cast<unsigned int>(hr));
    }

    return hr;
}

HRESULT __fastcall ProbeControllerProxyShutdown_Hook(
    void* self,
    int option)
{
    const bool log = g_stockProbeLogging.load(std::memory_order_acquire);
    unsigned long seq = 0;

    if (log) {
        seq = NextProbeSequence();
        Wh_Log(
            L"[stockprobe/ownership] #%lu t=%llu tid=%lu "
            L"ENTER LockScreenControllerProxy::Shutdown "
            L"this=%p option=%d",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            self,
            option);
    }

    const HRESULT hr =
        g_probeControllerProxyShutdownOriginal(self, option);

    if (log) {
        Wh_Log(
            L"[stockprobe/ownership] #%lu t=%llu tid=%lu "
            L"LEAVE LockScreenControllerProxy::Shutdown "
            L"this=%p option=%d -> 0x%08X",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            self,
            option,
            static_cast<unsigned int>(hr));
    }

    return hr;
}

void __fastcall ProbeControllerProxyDestructor_Hook(
    void* self)
{
    const bool log = g_stockProbeLogging.load(std::memory_order_acquire);
    unsigned long seq = 0;

    if (log) {
        seq = NextProbeSequence();
        Wh_Log(
            L"[stockprobe/ownership] #%lu t=%llu tid=%lu "
            L"ENTER LockScreenControllerProxy::~LockScreenControllerProxy "
            L"this=%p",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            self);
    }

    g_probeControllerProxyDestructorOriginal(self);

    if (log) {
        Wh_Log(
            L"[stockprobe/ownership] #%lu t=%llu tid=%lu "
            L"LEAVE LockScreenControllerProxy::~LockScreenControllerProxy "
            L"this=%p",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            self);
    }
}

HRESULT __fastcall ProbeControllerProxyCreateController_Hook(
    void* self)
{
    const bool log = g_stockProbeLogging.load(std::memory_order_acquire);
    unsigned long seq = 0;

    if (log) {
        seq = NextProbeSequence();
        Wh_Log(
            L"[stockprobe/lifecycle] #%lu t=%llu tid=%lu "
            L"ENTER LockScreenControllerProxy::CreateController this=%p",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            self);
    }

    const HRESULT hr =
        g_probeControllerProxyCreateControllerOriginal(self);

    if (log) {
        Wh_Log(
            L"[stockprobe/lifecycle] #%lu t=%llu tid=%lu "
            L"LEAVE LockScreenControllerProxy::CreateController "
            L"this=%p -> 0x%08X",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            self,
            static_cast<unsigned int>(hr));
    }

    return hr;
}

HRESULT __fastcall ProbeControllerProxyDestroyController_Hook(
    void* self,
    bool option)
{
    const bool log = g_stockProbeLogging.load(std::memory_order_acquire);
    unsigned long seq = 0;

    if (log) {
        seq = NextProbeSequence();
        Wh_Log(
            L"[stockprobe/lifecycle] #%lu t=%llu tid=%lu "
            L"ENTER LockScreenControllerProxy::DestroyController "
            L"this=%p option=%u",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            self,
            option ? 1u : 0u);
    }

    const HRESULT hr =
        g_probeControllerProxyDestroyControllerOriginal(self, option);

    if (log) {
        Wh_Log(
            L"[stockprobe/lifecycle] #%lu t=%llu tid=%lu "
            L"LEAVE LockScreenControllerProxy::DestroyController "
            L"this=%p option=%u -> 0x%08X",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            self,
            option ? 1u : 0u,
            static_cast<unsigned int>(hr));
    }

    return hr;
}

HRESULT __fastcall ProbeControllerProxySetLogonUIProcessHandle_Hook(
    void* self,
    long long processHandleValue)
{
    const bool log = g_stockProbeLogging.load(std::memory_order_acquire);
    unsigned long seq = 0;

    if (log) {
        seq = NextProbeSequence();
        Wh_Log(
            L"[stockprobe/lifecycle] #%lu t=%llu tid=%lu "
            L"ENTER LockScreenControllerProxy::SetLogonUIProcessHandle "
            L"this=%p handle=0x%llX",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            self,
            static_cast<unsigned long long>(processHandleValue));
    }

    const HRESULT hr =
        g_probeControllerProxySetLogonUIProcessHandleOriginal(
            self,
            processHandleValue);

    if (log) {
        Wh_Log(
            L"[stockprobe/lifecycle] #%lu t=%llu tid=%lu "
            L"LEAVE LockScreenControllerProxy::SetLogonUIProcessHandle "
            L"this=%p -> 0x%08X",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            self,
            static_cast<unsigned int>(hr));
    }

    return hr;
}

HRESULT __fastcall ProbeControllerProxyUpdateCredentialsRequired_Hook(
    void* self,
    int required)
{
    const bool log = g_stockProbeLogging.load(std::memory_order_acquire);
    unsigned long seq = 0;

    if (log) {
        seq = NextProbeSequence();
        Wh_Log(
            L"[stockprobe/lifecycle] #%lu t=%llu tid=%lu "
            L"ENTER LockScreenControllerProxy::UpdateCredentialsRequired "
            L"this=%p required=%d",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            self,
            required);
    }

    const HRESULT hr =
        g_probeControllerProxyUpdateCredentialsRequiredOriginal(
            self,
            required);

    if (log) {
        Wh_Log(
            L"[stockprobe/lifecycle] #%lu t=%llu tid=%lu "
            L"LEAVE LockScreenControllerProxy::UpdateCredentialsRequired "
            L"this=%p required=%d -> 0x%08X",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            self,
            required,
            static_cast<unsigned int>(hr));
    }

    return hr;
}

HRESULT __fastcall ProbeControllerProxyLock_Hook(
    void* self,
    int mode)
{
    const bool log = g_stockProbeLogging.load(std::memory_order_acquire);
    unsigned long seq = 0;

    if (log) {
        seq = NextProbeSequence();
        Wh_Log(
            L"[stockprobe/lifecycle] #%lu t=%llu tid=%lu "
            L"ENTER LockScreenControllerProxy::Lock "
            L"this=%p mode=%d",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            self,
            mode);
    }

    const HRESULT hr =
        g_probeControllerProxyLockOriginal(self, mode);

    if (log) {
        Wh_Log(
            L"[stockprobe/lifecycle] #%lu t=%llu tid=%lu "
            L"LEAVE LockScreenControllerProxy::Lock "
            L"this=%p mode=%d -> 0x%08X",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            self,
            mode,
            static_cast<unsigned int>(hr));
    }

    return hr;
}

HRESULT __fastcall ProbeControllerProxyAreCredentialsRequired_Hook(
    void* self,
    unsigned char* required)
{
    const bool log = g_stockProbeLogging.load(std::memory_order_acquire);
    unsigned long seq = 0;

    if (log) {
        seq = NextProbeSequence();
        Wh_Log(
            L"[stockprobe/lifecycle] #%lu t=%llu tid=%lu "
            L"ENTER LockScreenControllerProxy::AreCredentialsRequired "
            L"this=%p out=%p",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            self,
            required);
    }

    const HRESULT hr =
        g_probeControllerProxyAreCredentialsRequiredOriginal(self, required);

    if (log) {
        const unsigned int value =
            (SUCCEEDED(hr) && required)
                ? static_cast<unsigned int>(*required)
                : 0xFFFFFFFFu;

        Wh_Log(
            L"[stockprobe/lifecycle] #%lu t=%llu tid=%lu "
            L"LEAVE LockScreenControllerProxy::AreCredentialsRequired "
            L"this=%p -> 0x%08X required=%u",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            self,
            static_cast<unsigned int>(hr),
            value);
    }

    return hr;
}

HRESULT __fastcall ProbeControllerImplIsAppViewRunningAsLockOrAboveLock_Hook(
    void* self,
    PCWSTR appId,
    unsigned long long view,
    int* isLockControllingView,
    int* isAboveLockView)
{
    const bool log =
        g_stockProbeLogging.load(std::memory_order_acquire);
    unsigned long seq = 0;

    if (log) {
        seq = NextProbeSequence();
        Wh_Log(
            L"[stockprobe/caller-classify] #%lu t=%llu tid=%lu ENTER "
            L"LockScreenControllerImpl::IsAppViewRunningAsLockOrAboveLock "
            L"this=%p mode=%s appId=%s view=0x%016llX "
            L"outLock=%p outAbove=%p",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            self,
            g_running.load(std::memory_order_acquire)
                ? L"standalone-lab"
                : L"stock/other",
            appId ? appId : L"<null>",
            view,
            isLockControllingView,
            isAboveLockView);
    }

    const HRESULT hr =
        g_probeControllerImplIsAppViewRunningAsLockOrAboveLockOriginal(
            self,
            appId,
            view,
            isLockControllingView,
            isAboveLockView);

    if (log) {
        const int lockValue =
            isLockControllingView ? *isLockControllingView : -1;
        const int aboveValue =
            isAboveLockView ? *isAboveLockView : -1;

        Wh_Log(
            L"[stockprobe/caller-classify] #%lu t=%llu tid=%lu LEAVE "
            L"IsAppViewRunningAsLockOrAboveLock -> 0x%08X "
            L"isLockControllingView=%d isAboveLockView=%d validOr=%u",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            static_cast<unsigned int>(hr),
            lockValue,
            aboveValue,
            (lockValue > 0 || aboveValue > 0) ? 1u : 0u);
    }

    return hr;
}

HRESULT __fastcall ProbeControllerImplNotifyUserActivity_Hook(
    void* self,
    int eventArg)
{
    const bool log =
        g_stockProbeLogging.load(std::memory_order_acquire);

    unsigned long seq = 0;

    if (log) {
        seq = NextProbeSequence();

        Wh_Log(
            L"[stockprobe/controller] #%lu t=%llu tid=%lu "
            L"ENTER LockScreenControllerImpl::NotifyUserActivity "
            L"this=%p arg=%d",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            self,
            eventArg);

        // Passive only: read the already-existing secondary query interface
        // and its vtable +0x58 method pointer.  Never invoke the slot here.
        ObserveControllerSecondaryClassifier(self);
    }

    const HRESULT hr =
        g_probeControllerImplNotifyUserActivityOriginal(
            self,
            eventArg);

    if (log) {
        Wh_Log(
            L"[stockprobe/controller] #%lu t=%llu tid=%lu "
            L"LEAVE LockScreenControllerImpl::NotifyUserActivity "
            L"arg=%d -> 0x%08X",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            eventArg,
            static_cast<unsigned int>(hr));
    }

    return hr;
}

HRESULT __fastcall ProbeBackstopOnIdleStateFlagsChanged_Hook(
    void* interfaceThis,
    unsigned int flags)
{
    // Exact-build ABI: this virtual interface is BackstopController+8.
    void* const backstopBase =
        interfaceThis
            ? reinterpret_cast<void*>(
                  reinterpret_cast<BYTE*>(interfaceThis) - 8)
            : nullptr;

    const bool lab = IsLabBackstop(backstopBase);
    const bool log = ShouldProbeLog(lab);

    const bool nativeBit8 =
        (flags & 0x8u) != 0;

    const bool restoreOnIdle =
        g_restoreOnIdle.load(
            std::memory_order_acquire);

    unsigned int forwardedFlags = flags;

    // IMPORTANT:
    //   Stock-owned controllers are ALWAYS forwarded unchanged.
    //
    //   For our standalone Backstop only, native bit 0x8 cannot be forwarded
    //   when restoreOnIdle is enabled: native Show(false) also performs
    //   ShowAllInputOcclusionWindowEntries(), but the standalone object does
    //   not receive the real controller's occlusion-position choreography.
    //   The result is a full-screen black occlusion over LockApp itself.
    //
    //   v0.3.20 strips bit 0x8 for the standalone instance and separately
    //   restores only the primary BackstopWindow composition policy below.
    if (lab && nativeBit8) {
        forwardedFlags &= ~0x8u;
    }

    // Read exact-build state even when stock-probe logging is disabled: the
    // standalone reset needs the stable BackstopWindow pointer at +0x20.
    ProbeBackstopState before{};
    if (backstopBase && (log || (lab && nativeBit8))) {
        before = ReadProbeBackstopState(backstopBase);
    }

    unsigned long seq = 0;

    if (log) {
        seq = NextProbeSequence();

        Wh_Log(
            L"[stockprobe/idle] #%lu t=%llu tid=%lu "
            L"ENTER BackstopController::OnIdleStateFlagsChanged "
            L"ifaceThis=%p base=%p lab=%u flags=0x%08X "
            L"forwarded=0x%08X bit8=%u restoreOnIdle=%u "
            L"state=%lu storedMode=%u userActivity=%u window=%p",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            interfaceThis,
            backstopBase,
            lab ? 1u : 0u,
            flags,
            forwardedFlags,
            nativeBit8 ? 1u : 0u,
            restoreOnIdle ? 1u : 0u,
            before.state,
            before.storedShowMode,
            before.userActivity,
            before.window);
    }

    const HRESULT hr =
        g_probeBackstopOnIdleStateFlagsChangedOriginal(
            interfaceThis,
            forwardedFlags);

    if (lab && nativeBit8) {
        if (restoreOnIdle) {
            HRESULT updateHr = E_POINTER;

            if (before.window &&
                g_backstopWindowUpdateBackstopTarget) {
                // Exact-build, presentation-only primary Backstop refresh.
                // `false` is the same mode used by the dismissible
                // Show(false) path on this build.
                updateHr =
                    g_backstopWindowUpdateBackstopTarget(
                        before.window,
                        false);
            }

            if (SUCCEEDED(hr) &&
                SUCCEEDED(updateHr) &&
                g_idleResetEvent) {
                SetEvent(g_idleResetEvent);
            }

            Wh_Log(
                L"[combined/stage20] standalone idle bit 0x8 "
                L"NON-OCCLUDING RESET: forwardedFlags=0x%08X "
                L"UpdateBackstop(false)=0x%08X lifecycleEvent=%s "
                L"base=%p window=%p",
                forwardedFlags,
                static_cast<unsigned int>(updateHr),
                (SUCCEEDED(hr) &&
                 SUCCEEDED(updateHr) &&
                 g_idleResetEvent)
                    ? L"signaled"
                    : L"not-signaled",
                backstopBase,
                before.window);
        } else {
            Wh_Log(
                L"[combined/stage20] standalone idle bit 0x8 "
                L"suppressed by idleResetBehavior=keep; "
                L"forwardedFlags=0x%08X hr=0x%08X",
                forwardedFlags,
                static_cast<unsigned int>(hr));
        }
    }

    if (log) {
        const auto after =
            ReadProbeBackstopState(backstopBase);

        Wh_Log(
            L"[stockprobe/idle] #%lu t=%llu tid=%lu "
            L"LEAVE BackstopController::OnIdleStateFlagsChanged "
            L"flags=0x%08X forwarded=0x%08X bit8=%u -> 0x%08X "
            L"state=%lu->%lu storedMode=%u->%u "
            L"userActivity=%u->%u window=%p",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            flags,
            forwardedFlags,
            nativeBit8 ? 1u : 0u,
            static_cast<unsigned int>(hr),
            before.state,
            after.state,
            before.storedShowMode,
            after.storedShowMode,
            before.userActivity,
            after.userActivity,
            after.window);
    }

    return hr;
}

HRESULT __fastcall ProbeBackstopNotifyUserActivity_Hook(void* self) {
    const bool lab = IsLabBackstop(self);
    const bool log = ShouldProbeLog(lab);
    ProbeBackstopState before{};
    unsigned long seq = 0;

    if (log) {
        before = ReadProbeBackstopState(self);
        seq = NextProbeSequence();

        Wh_Log(
            L"[stockprobe] #%lu t=%llu tid=%lu "
            L"ENTER BackstopController::NotifyUserActivity "
            L"this=%p lab=%u state=%lu storedMode=%u userActivity=%u",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            self,
            lab ? 1u : 0u,
            before.state,
            before.storedShowMode,
            before.userActivity);
    }

    const HRESULT hr =
        g_probeBackstopNotifyUserActivityOriginal(self);

    if (log) {
        const auto after = ReadProbeBackstopState(self);

        Wh_Log(
            L"[stockprobe] #%lu t=%llu tid=%lu "
            L"LEAVE BackstopController::NotifyUserActivity -> 0x%08X "
            L"state=%lu->%lu storedMode=%u->%u userActivity=%u->%u",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            static_cast<unsigned int>(hr),
            before.state,
            after.state,
            before.storedShowMode,
            after.storedShowMode,
            before.userActivity,
            after.userActivity);
    }

    return hr;
}

HRESULT __fastcall ProbeHideAllInputOcclusions_Hook(void* self) {
    const bool lab = IsLabBackstop(self);
    const bool log = ShouldProbeLog(lab);
    unsigned long seq = 0;

    if (log) {
        seq = NextProbeSequence();
        const auto s = ReadProbeBackstopState(self);

        Wh_Log(
            L"[stockprobe] #%lu t=%llu tid=%lu "
            L"ENTER BackstopController::HideAllInputOcclusionWindowEntries "
            L"this=%p lab=%u state=%lu",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            self,
            lab ? 1u : 0u,
            s.state);
    }

    const HRESULT hr =
        g_probeHideAllInputOcclusionsOriginal(self);

    if (log) {
        const auto s = ReadProbeBackstopState(self);

        Wh_Log(
            L"[stockprobe] #%lu t=%llu tid=%lu "
            L"LEAVE HideAllInputOcclusionWindowEntries -> 0x%08X "
            L"state=%lu",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            static_cast<unsigned int>(hr),
            s.state);
    }

    return hr;
}

void __fastcall ProbeShowAllInputOcclusions_Hook(void* self) {
    const bool lab = IsLabBackstop(self);
    const bool log = ShouldProbeLog(lab);
    unsigned long seq = 0;

    if (log) {
        seq = NextProbeSequence();
        const auto s = ReadProbeBackstopState(self);

        Wh_Log(
            L"[stockprobe] #%lu t=%llu tid=%lu "
            L"ENTER BackstopController::ShowAllInputOcclusionWindowEntries "
            L"this=%p lab=%u state=%lu",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            self,
            lab ? 1u : 0u,
            s.state);
    }

    g_probeShowAllInputOcclusionsOriginal(self);

    if (log) {
        const auto s = ReadProbeBackstopState(self);

        Wh_Log(
            L"[stockprobe] #%lu t=%llu tid=%lu "
            L"LEAVE ShowAllInputOcclusionWindowEntries state=%lu",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            s.state);
    }
}

HRESULT __fastcall ProbeBackstopWindowUpdateBackstop_Hook(
    void* self,
    bool obscure)
{
    bool lab = false;
    void* labBackstop =
        g_labBackstopController.load(std::memory_order_acquire);

    if (labBackstop) {
        void* labWindow =
            *reinterpret_cast<void* const volatile*>(
                reinterpret_cast<const BYTE*>(labBackstop) +
                OFFSET_BACKSTOP_WINDOW);
        lab = self && self == labWindow;
    }

    const bool log = ShouldProbeLog(lab);
    unsigned long seq = 0;
    HWND hwnd = nullptr;
    DWORD color = 0;

    if (log && self) {
        const BYTE* const p =
            reinterpret_cast<const BYTE*>(self);
        hwnd =
            *reinterpret_cast<HWND const volatile*>(
                p + 0x18);
        color =
            *reinterpret_cast<volatile const DWORD*>(
                p + OFFSET_BACKSTOP_COLOR);
        seq = NextProbeSequence();

        Wh_Log(
            L"[stockprobe] #%lu t=%llu tid=%lu "
            L"ENTER BackstopWindow::UpdateBackstop "
            L"this=%p lab=%u arg=%u hwnd=%p color=0x%08X",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            self,
            lab ? 1u : 0u,
            obscure ? 1u : 0u,
            hwnd,
            color);
    }

    const HRESULT hr =
        g_probeBackstopWindowUpdateBackstopOriginal(
            self,
            obscure);

    if (log) {
        Wh_Log(
            L"[stockprobe] #%lu t=%llu tid=%lu "
            L"LEAVE BackstopWindow::UpdateBackstop -> 0x%08X",
            seq,
            static_cast<unsigned long long>(GetTickCount64()),
            GetCurrentThreadId(),
            static_cast<unsigned int>(hr));
    }

    return hr;
}

bool QueueStockProbeHook(
    void* target,
    void* hook,
    void** original,
    PCWSTR name)
{
    if (!target || !hook || !original) {
        Wh_Log(
            L"[stockprobe] FAIL CLOSED: null hook target for %s",
            name);
        return false;
    }

    if (!Wh_SetFunctionHook(
            target,
            hook,
            original)) {
        Wh_Log(
            L"[stockprobe] FAIL CLOSED: Wh_SetFunctionHook(%s) failed "
            L"target=%p",
            name,
            target);
        return false;
    }

    Wh_Log(
        L"[stockprobe] queued %s target=%p",
        name,
        target);
    return true;
}

bool InstallStockProbeHooks() {
    if (g_stockProbeHooksQueued.load(std::memory_order_acquire)) {
        return true;
    }

    bool ok = true;

    ok &= QueueStockProbeHook(
        reinterpret_cast<void*>(g_show),
        reinterpret_cast<void*>(&ProbeVisualsShow_Hook),
        reinterpret_cast<void**>(&g_probeVisualsShowOriginal),
        L"VisualsController::Show");

    ok &= QueueStockProbeHook(
        reinterpret_cast<void*>(g_terminate),
        reinterpret_cast<void*>(&ProbeVisualsTerminate_Hook),
        reinterpret_cast<void**>(&g_probeVisualsTerminateOriginal),
        L"VisualsController::Terminate");

    ok &= QueueStockProbeHook(
        reinterpret_cast<void*>(g_visualsHideOcclusionsTarget),
        reinterpret_cast<void*>(&ProbeVisualsHideOcclusions_Hook),
        reinterpret_cast<void**>(&g_probeVisualsHideOcclusionsOriginal),
        L"VisualsController::HideOcclusions");

    ok &= QueueStockProbeHook(
        reinterpret_cast<void*>(g_backstopShowTarget),
        reinterpret_cast<void*>(&ProbeBackstopShow_Hook),
        reinterpret_cast<void**>(&g_probeBackstopShowOriginal),
        L"BackstopController::Show");

    ok &= QueueStockProbeHook(
        reinterpret_cast<void*>(g_backstopHideTarget),
        reinterpret_cast<void*>(&ProbeBackstopHide_Hook),
        reinterpret_cast<void**>(&g_probeBackstopHideOriginal),
        L"BackstopController::Hide");

    ok &= QueueStockProbeHook(
        reinterpret_cast<void*>(g_controllerProxyExternalBioFeedbackChangedTarget),
        reinterpret_cast<void*>(&ProbeControllerProxyExternalBioFeedbackChanged_Hook),
        reinterpret_cast<void**>(&g_probeControllerProxyExternalBioFeedbackChangedOriginal),
        L"LockScreenControllerProxy::ExternalBioFeedbackChanged");

    ok &= QueueStockProbeHook(
        reinterpret_cast<void*>(g_controllerProxyGetBioFeedbackStateTarget),
        reinterpret_cast<void*>(&ProbeControllerProxyGetBioFeedbackState_Hook),
        reinterpret_cast<void**>(&g_probeControllerProxyGetBioFeedbackStateOriginal),
        L"LockScreenControllerProxy::GetBioFeedbackState");

    ok &= QueueStockProbeHook(
        reinterpret_cast<void*>(g_directorCreateControllerTarget),
        reinterpret_cast<void*>(&ProbeDirectorCreateController_Hook),
        reinterpret_cast<void**>(&g_probeDirectorCreateControllerOriginal),
        L"LockScreenDirector::CreateController");

    ok &= QueueStockProbeHook(
        reinterpret_cast<void*>(g_directorDestroyControllerTarget),
        reinterpret_cast<void*>(&ProbeDirectorDestroyController_Hook),
        reinterpret_cast<void**>(&g_probeDirectorDestroyControllerOriginal),
        L"LockScreenDirector::DestroyController");

    ok &= QueueStockProbeHook(
        reinterpret_cast<void*>(g_directorDestroyControllerImplTarget),
        reinterpret_cast<void*>(&ProbeDirectorDestroyControllerImpl_Hook),
        reinterpret_cast<void**>(&g_probeDirectorDestroyControllerImplOriginal),
        L"LockScreenDirector::DestroyControllerImpl");

    ok &= QueueStockProbeHook(
        reinterpret_cast<void*>(g_controllerProxyShutdownTarget),
        reinterpret_cast<void*>(&ProbeControllerProxyShutdown_Hook),
        reinterpret_cast<void**>(&g_probeControllerProxyShutdownOriginal),
        L"LockScreenControllerProxy::Shutdown");

    ok &= QueueStockProbeHook(
        reinterpret_cast<void*>(g_controllerProxyDestructorTarget),
        reinterpret_cast<void*>(&ProbeControllerProxyDestructor_Hook),
        reinterpret_cast<void**>(&g_probeControllerProxyDestructorOriginal),
        L"LockScreenControllerProxy::~LockScreenControllerProxy");

    ok &= QueueStockProbeHook(
        reinterpret_cast<void*>(g_controllerProxyCreateControllerTarget),
        reinterpret_cast<void*>(&ProbeControllerProxyCreateController_Hook),
        reinterpret_cast<void**>(&g_probeControllerProxyCreateControllerOriginal),
        L"LockScreenControllerProxy::CreateController");

    ok &= QueueStockProbeHook(
        reinterpret_cast<void*>(g_controllerProxyDestroyControllerTarget),
        reinterpret_cast<void*>(&ProbeControllerProxyDestroyController_Hook),
        reinterpret_cast<void**>(&g_probeControllerProxyDestroyControllerOriginal),
        L"LockScreenControllerProxy::DestroyController");

    ok &= QueueStockProbeHook(
        reinterpret_cast<void*>(g_controllerProxySetLogonUIProcessHandleTarget),
        reinterpret_cast<void*>(&ProbeControllerProxySetLogonUIProcessHandle_Hook),
        reinterpret_cast<void**>(&g_probeControllerProxySetLogonUIProcessHandleOriginal),
        L"LockScreenControllerProxy::SetLogonUIProcessHandle");

    ok &= QueueStockProbeHook(
        reinterpret_cast<void*>(g_controllerProxyUpdateCredentialsRequiredTarget),
        reinterpret_cast<void*>(&ProbeControllerProxyUpdateCredentialsRequired_Hook),
        reinterpret_cast<void**>(&g_probeControllerProxyUpdateCredentialsRequiredOriginal),
        L"LockScreenControllerProxy::UpdateCredentialsRequired");

    ok &= QueueStockProbeHook(
        reinterpret_cast<void*>(g_controllerProxyLockTarget),
        reinterpret_cast<void*>(&ProbeControllerProxyLock_Hook),
        reinterpret_cast<void**>(&g_probeControllerProxyLockOriginal),
        L"LockScreenControllerProxy::Lock");

    ok &= QueueStockProbeHook(
        reinterpret_cast<void*>(g_controllerProxyAreCredentialsRequiredTarget),
        reinterpret_cast<void*>(&ProbeControllerProxyAreCredentialsRequired_Hook),
        reinterpret_cast<void**>(&g_probeControllerProxyAreCredentialsRequiredOriginal),
        L"LockScreenControllerProxy::AreCredentialsRequired");

    ok &= QueueStockProbeHook(
        reinterpret_cast<void*>(
            g_controllerImplIsAppViewRunningAsLockOrAboveLockTarget),
        reinterpret_cast<void*>(
            &ProbeControllerImplIsAppViewRunningAsLockOrAboveLock_Hook),
        reinterpret_cast<void**>(
            &g_probeControllerImplIsAppViewRunningAsLockOrAboveLockOriginal),
        L"LockScreenControllerImpl::IsAppViewRunningAsLockOrAboveLock");

    ok &= QueueStockProbeHook(
        reinterpret_cast<void*>(g_controllerImplNotifyUserActivityTarget),
        reinterpret_cast<void*>(&ProbeControllerImplNotifyUserActivity_Hook),
        reinterpret_cast<void**>(&g_probeControllerImplNotifyUserActivityOriginal),
        L"LockScreenControllerImpl::NotifyUserActivity");

    ok &= QueueStockProbeHook(
        reinterpret_cast<void*>(g_backstopNotifyUserActivityTarget),
        reinterpret_cast<void*>(&ProbeBackstopNotifyUserActivity_Hook),
        reinterpret_cast<void**>(&g_probeBackstopNotifyUserActivityOriginal),
        L"BackstopController::NotifyUserActivity");

    ok &= QueueStockProbeHook(
        reinterpret_cast<void*>(g_backstopOnIdleStateFlagsChangedTarget),
        reinterpret_cast<void*>(&ProbeBackstopOnIdleStateFlagsChanged_Hook),
        reinterpret_cast<void**>(&g_probeBackstopOnIdleStateFlagsChangedOriginal),
        L"BackstopController::OnIdleStateFlagsChanged");

    ok &= QueueStockProbeHook(
        reinterpret_cast<void*>(g_hideAllInputOcclusions),
        reinterpret_cast<void*>(&ProbeHideAllInputOcclusions_Hook),
        reinterpret_cast<void**>(&g_probeHideAllInputOcclusionsOriginal),
        L"BackstopController::HideAllInputOcclusionWindowEntries");

    ok &= QueueStockProbeHook(
        reinterpret_cast<void*>(g_showAllInputOcclusionsTarget),
        reinterpret_cast<void*>(&ProbeShowAllInputOcclusions_Hook),
        reinterpret_cast<void**>(&g_probeShowAllInputOcclusionsOriginal),
        L"BackstopController::ShowAllInputOcclusionWindowEntries");

    ok &= QueueStockProbeHook(
        reinterpret_cast<void*>(g_backstopWindowUpdateBackstopTarget),
        reinterpret_cast<void*>(&ProbeBackstopWindowUpdateBackstop_Hook),
        reinterpret_cast<void**>(&g_probeBackstopWindowUpdateBackstopOriginal),
        L"BackstopWindow::UpdateBackstop");

    if (!ok) {
        return false;
    }

    g_stockProbeHooksQueued.store(
        true, std::memory_order_release);

    Wh_Log(
        L"[stockprobe] 25/25 exact-build passive hooks queued");

    if (g_afterInit.load(std::memory_order_acquire)) {
        Wh_ApplyHookOperations();
        Wh_Log(
            L"[stockprobe] late Explorer probe hooks applied");
    }

    return true;
}

bool ValidateProbeTarget(
    void* actual,
    uintptr_t expectedRva,
    PCWSTR name)
{
    void* const expected =
        reinterpret_cast<void*>(
            reinterpret_cast<BYTE*>(g_lockController) +
            expectedRva);

    if (actual != expected) {
        Wh_Log(
            L"[stockprobe] FAIL CLOSED: %s symbol/RVA mismatch "
            L"actual=%p expected=%p rva=0x%08llX",
            name,
            actual,
            expected,
            static_cast<unsigned long long>(expectedRva));
        return false;
    }

    return true;
}

bool ValidateControllerEndpointVtables()
{
    if (!g_lockController ||
        !g_controllerProxyIsInitializedTarget ||
        !g_controllerProxyShouldRequireSecureGestureTarget) {
        return false;
    }

    const uintptr_t base =
        reinterpret_cast<uintptr_t>(g_lockController);
    const uintptr_t imageEnd =
        base + kExpectedSizeOfImage;

    const auto readSlot =
        [&](uintptr_t vtableRva, SIZE_T slotOffset, void** out) -> bool {
            if (!out) {
                return false;
            }

            const uintptr_t slotAddress =
                base + vtableRva + slotOffset;
            if (slotAddress < base ||
                slotAddress + sizeof(void*) > imageEnd) {
                return false;
            }

            *out = *reinterpret_cast<void* const*>(slotAddress);
            return *out != nullptr;
        };

    void* impl90 = nullptr;
    void* proxy90 = nullptr;
    void* proxyA0 = nullptr;

    if (!readSlot(
            RVA_CONTROLLER_IMPL_ILOCKAPPHOSTENDPOINT_VTABLE,
            OFFSET_ILOCKAPPHOSTENDPOINT_IS_INITIALIZED,
            &impl90) ||
        !readSlot(
            RVA_CONTROLLER_PROXY_ILOCKAPPHOSTENDPOINT_VTABLE,
            OFFSET_ILOCKAPPHOSTENDPOINT_IS_INITIALIZED,
            &proxy90) ||
        !readSlot(
            RVA_CONTROLLER_PROXY_ILOCKAPPHOSTENDPOINT_VTABLE,
            OFFSET_ILOCKAPPHOSTENDPOINT_SHOULD_REQUIRE_SECURE_GESTURE,
            &proxyA0)) {
        Wh_Log(
            L"[stockprobe/controller-vtable] FAIL CLOSED: "
            L"could not read exact endpoint vtable slots");
        return false;
    }

    void* const expectedImpl90 =
        reinterpret_cast<void*>(base + RVA_CONTROLLER_IMPL_IS_INITIALIZED);
    void* const expectedProxy90 =
        reinterpret_cast<void*>(g_controllerProxyIsInitializedTarget);
    void* const expectedProxyA0 =
        reinterpret_cast<void*>(g_controllerProxyShouldRequireSecureGestureTarget);

    const auto inImage =
        [&](void* address) -> bool {
            const uintptr_t value =
                reinterpret_cast<uintptr_t>(address);
            return value >= base && value < imageEnd;
        };

    const bool implOk =
        inImage(impl90) &&
        impl90 == expectedImpl90;
    const bool proxy90Ok =
        inImage(proxy90) &&
        proxy90 == expectedProxy90 &&
        reinterpret_cast<uintptr_t>(proxy90) - base ==
            RVA_CONTROLLER_PROXY_IS_INITIALIZED;
    const bool proxyA0Ok =
        inImage(proxyA0) &&
        proxyA0 == expectedProxyA0;

    Wh_Log(
        L"[stockprobe/controller-vtable] "
        L"Impl endpoint vtable rva=0x%08llX +0x90=%p "
        L"targetRva=0x%08llX expected IsInitialized rva=0x%08llX ok=%u",
        static_cast<unsigned long long>(
            RVA_CONTROLLER_IMPL_ILOCKAPPHOSTENDPOINT_VTABLE),
        impl90,
        static_cast<unsigned long long>(
            reinterpret_cast<uintptr_t>(impl90) - base),
        static_cast<unsigned long long>(
            RVA_CONTROLLER_IMPL_IS_INITIALIZED),
        implOk ? 1u : 0u);

    Wh_Log(
        L"[stockprobe/controller-vtable] "
        L"Proxy endpoint vtable rva=0x%08llX +0x90=%p "
        L"targetRva=0x%08llX expected Proxy::IsInitialized=%p ok=%u; "
        L"+0xA0=%p expected Proxy::ShouldRequireSecureGesture=%p ok=%u",
        static_cast<unsigned long long>(
            RVA_CONTROLLER_PROXY_ILOCKAPPHOSTENDPOINT_VTABLE),
        proxy90,
        static_cast<unsigned long long>(
            reinterpret_cast<uintptr_t>(proxy90) - base),
        expectedProxy90,
        proxy90Ok ? 1u : 0u,
        proxyA0,
        expectedProxyA0,
        proxyA0Ok ? 1u : 0u);

    if (!implOk || !proxy90Ok || !proxyA0Ok) {
        Wh_Log(
            L"[stockprobe/controller-vtable] FAIL CLOSED: "
            L"exact endpoint mapping mismatch");
        return false;
    }

    Wh_Log(
        L"[stockprobe/controller-vtable] exact endpoint ordering confirmed: "
        L"+0x90=IsInitialized(BYTE*), +0xA0=ShouldRequireSecureGesture(BYTE*)");

    return true;
}

bool TryArmNow() {
    if (g_unloading.load(std::memory_order_acquire) ||
        g_armed.load(std::memory_order_acquire)) {
        return g_armed.load(std::memory_order_acquire);
    }

    HMODULE module = GetModuleHandleW(L"LockController.dll");
    if (!module) {
        return false;
    }

    Wh_Log(
        L"[combined/stage1] LockController.dll appeared; "
        L"attempting exact-build arm");

    g_lockController = module;

    if (!ValidateModule(g_lockController)) {
        Wh_Log(
            L"[combined/stage1] unsupported LockController build; "
            L"will not arm");
        return false;
    }

    if (g_stockProbeLogging.load(std::memory_order_acquire)) {
        LogLockControllerValidationQueryMap();
    }

    g_visualsRelease =
        reinterpret_cast<ReleaseObject_t>(
            ModuleAddress(RVA_VISUALS_RELEASE));

    Wh_Log(
        L"[combined/stage2] exact VisualsController::Release=%p "
        L"(RVA 0x%08llX)",
        reinterpret_cast<void*>(g_visualsRelease),
        static_cast<unsigned long long>(RVA_VISUALS_RELEASE));

    if (!ResolveSymbols()) {
        Wh_Log(
            L"[combined/stage1] required private symbols unavailable; "
            L"will not arm");
        return false;
    }

    if (!ValidateControllerEndpointVtables()) {
        Wh_Log(
            L"[combined/stage1] endpoint vtable validation failed; "
            L"will not arm");
        return false;
    }

    g_controllerImplIsAppViewRunningAsLockOrAboveLockTarget =
        reinterpret_cast<ControllerImplIsAppViewRunningAsLockOrAboveLock_t>(
            reinterpret_cast<BYTE*>(g_lockController) +
            RVA_CONTROLLER_IMPL_IS_APP_VIEW_RUNNING_AS_LOCK_OR_ABOVE_LOCK);

    g_controllerImplNotifyUserActivityTarget =
        reinterpret_cast<ControllerImplNotifyUserActivity_t>(
            reinterpret_cast<BYTE*>(g_lockController) +
            RVA_CONTROLLER_IMPL_NOTIFY_USER_ACTIVITY);

    g_backstopOnIdleStateFlagsChangedTarget =
        reinterpret_cast<BackstopOnIdleStateFlagsChanged_t>(
            reinterpret_cast<BYTE*>(g_lockController) +
            RVA_BACKSTOP_ON_IDLE_STATE_FLAGS_CHANGED);

    // Exact entry bytes at RVA 0x2DE00:
    //   mov [rsp+8],rbx; push rdi; sub rsp,20h; mov rdi,rcx; test dl,8
    static const BYTE kOnIdleStateFlagsChangedPrologue[] = {
        0x48, 0x89, 0x5C, 0x24, 0x08,
        0x57,
        0x48, 0x83, 0xEC, 0x20,
        0x48, 0x8B, 0xF9,
        0xF6, 0xC2, 0x08,
    };

    if (std::memcmp(
            reinterpret_cast<void*>(
                g_backstopOnIdleStateFlagsChangedTarget),
            kOnIdleStateFlagsChangedPrologue,
            sizeof(kOnIdleStateFlagsChangedPrologue)) != 0) {
        Wh_Log(
            L"[stockprobe] FAIL CLOSED: "
            L"BackstopController::OnIdleStateFlagsChanged "
            L"RVA 0x%08llX prologue mismatch",
            static_cast<unsigned long long>(
                RVA_BACKSTOP_ON_IDLE_STATE_FLAGS_CHANGED));
        return false;
    }

    Wh_Log(
        L"[stockprobe] exact passive idle target "
        L"BackstopController::OnIdleStateFlagsChanged=%p "
        L"(RVA 0x%08llX)",
        reinterpret_cast<void*>(
            g_backstopOnIdleStateFlagsChangedTarget),
        static_cast<unsigned long long>(
            RVA_BACKSTOP_ON_IDLE_STATE_FLAGS_CHANGED));

    // Exact entry bytes at RVA 0x22F90 from the already validated
    // LockController implementation dump. This hook is observation-only.
    static const BYTE kIsAppViewRunningAsLockOrAboveLockPrologue[] = {
        0x40, 0x55, 0x53, 0x56, 0x57,
        0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57,
        0x48, 0x8D, 0xAC, 0x24, 0x48, 0xFF, 0xFF, 0xFF,
    };

    if (std::memcmp(
            reinterpret_cast<void*>(
                g_controllerImplIsAppViewRunningAsLockOrAboveLockTarget),
            kIsAppViewRunningAsLockOrAboveLockPrologue,
            sizeof(kIsAppViewRunningAsLockOrAboveLockPrologue)) != 0) {
        Wh_Log(
            L"[stockprobe] FAIL CLOSED: "
            L"LockScreenControllerImpl::IsAppViewRunningAsLockOrAboveLock "
            L"RVA 0x%08llX prologue mismatch",
            static_cast<unsigned long long>(
                RVA_CONTROLLER_IMPL_IS_APP_VIEW_RUNNING_AS_LOCK_OR_ABOVE_LOCK));
        return false;
    }

    Wh_Log(
        L"[stockprobe] exact passive caller-classifier target "
        L"LockScreenControllerImpl::IsAppViewRunningAsLockOrAboveLock=%p "
        L"(RVA 0x%08llX)",
        reinterpret_cast<void*>(
            g_controllerImplIsAppViewRunningAsLockOrAboveLockTarget),
        static_cast<unsigned long long>(
            RVA_CONTROLLER_IMPL_IS_APP_VIEW_RUNNING_AS_LOCK_OR_ABOVE_LOCK));

    static const BYTE kNotifyUserActivityPrologue[] = {
        0x48, 0x89, 0x5C, 0x24, 0x08,
        0x48, 0x89, 0x6C, 0x24, 0x10,
        0x56, 0x57, 0x41, 0x56,
        0x48, 0x83, 0xEC, 0x30,
        0x8B, 0xEA, 0x48, 0x8B, 0xF1,
    };

    if (std::memcmp(
            reinterpret_cast<void*>(
                g_controllerImplNotifyUserActivityTarget),
            kNotifyUserActivityPrologue,
            sizeof(kNotifyUserActivityPrologue)) != 0) {
        Wh_Log(
            L"[stockprobe] FAIL CLOSED: "
            L"LockScreenControllerImpl::NotifyUserActivity "
            L"RVA 0x%08llX prologue mismatch",
            static_cast<unsigned long long>(
                RVA_CONTROLLER_IMPL_NOTIFY_USER_ACTIVITY));
        return false;
    }

    Wh_Log(
        L"[stockprobe] exact passive controller target "
        L"LockScreenControllerImpl::NotifyUserActivity=%p "
        L"(RVA 0x%08llX)",
        reinterpret_cast<void*>(
            g_controllerImplNotifyUserActivityTarget),
        static_cast<unsigned long long>(
            RVA_CONTROLLER_IMPL_NOTIFY_USER_ACTIVITY));

    if (!ValidateProbeTarget(
            reinterpret_cast<void*>(g_visualsHideOcclusionsTarget),
            RVA_VISUALS_HIDE_OCCLUSIONS,
            L"VisualsController::HideOcclusions") ||
        !ValidateProbeTarget(
            reinterpret_cast<void*>(g_backstopShowTarget),
            RVA_BACKSTOP_SHOW,
            L"BackstopController::Show") ||
        !ValidateProbeTarget(
            reinterpret_cast<void*>(g_backstopHideTarget),
            RVA_BACKSTOP_HIDE,
            L"BackstopController::Hide") ||
        !ValidateProbeTarget(
            reinterpret_cast<void*>(g_backstopWindowUpdateBackstopTarget),
            RVA_BACKSTOP_WINDOW_UPDATE_BACKSTOP,
            L"BackstopWindow::UpdateBackstop") ||
        !ValidateProbeTarget(
            reinterpret_cast<void*>(g_backstopNotifyUserActivityTarget),
            RVA_BACKSTOP_NOTIFY_USER_ACTIVITY,
            L"BackstopController::NotifyUserActivity")) {
        return false;
    }

    void* const expectedHideAllInputOcclusions =
        reinterpret_cast<void*>(
            reinterpret_cast<BYTE*>(g_lockController) +
            RVA_BACKSTOP_HIDE_ALL_INPUT_OCCLUSIONS);

    if (reinterpret_cast<void*>(g_hideAllInputOcclusions) !=
        expectedHideAllInputOcclusions) {
        Wh_Log(
            L"[combined/stage12] FAIL CLOSED: "
            L"HideAllInputOcclusionWindowEntries symbol/RVA mismatch "
            L"actual=%p expected=%p",
            reinterpret_cast<void*>(g_hideAllInputOcclusions),
            expectedHideAllInputOcclusions);
        return false;
    }

    Wh_Log(
        L"[combined/stage12] exact "
        L"BackstopController::HideAllInputOcclusionWindowEntries=%p "
        L"(RVA 0x%08llX)",
        reinterpret_cast<void*>(g_hideAllInputOcclusions),
        static_cast<unsigned long long>(
            RVA_BACKSTOP_HIDE_ALL_INPUT_OCCLUSIONS));

    if (!InstallStockProbeHooks()) {
        Wh_Log(
            L"[stockprobe] required passive probe hooks unavailable; "
            L"will not arm");
        return false;
    }

    if (!ResolveComApis()) {
        Wh_Log(
            L"[combined/stage1] required COM APIs unavailable; "
            L"will not arm");
        return false;
    }

    g_lockAppReadyEvent =
        CreateLockAppWritableEvent(kLockAppReadyEventName);

    if (!g_lockAppReadyEvent) {
        Wh_Log(
            L"[combined/stage19] FAIL CLOSED: "
            L"CreateLockAppWritableEvent(LockAppReady) failed err=%lu",
            GetLastError());
        return false;
    }

    ResetEvent(g_lockAppReadyEvent);

    Wh_Log(
        L"[combined/stage19] version-specific LockAppReady event "
        L"created name=%s",
        kLockAppReadyEventName);

    g_instanceGuard = CreateEventW(
        nullptr,
        TRUE,
        FALSE,
        L"Local\\SoftLockCombinedLab-v0353-26200-6584");

    if (!g_instanceGuard) {
        Wh_Log(
            L"[combined/stage1] CreateEvent(instance guard) failed "
            L"err=%lu",
            GetLastError());

        if (g_lockAppReadyEvent) {
            CloseHandle(g_lockAppReadyEvent);
            g_lockAppReadyEvent = nullptr;
        }

        return false;
    }

    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        Wh_Log(
            L"[combined/stage1] another qualified combined-lab "
            L"Explorer instance is already armed/running; refusing");
        CloseGuard();
        return false;
    }

    const bool currentRunSetting =
        Wh_GetIntSetting(L"runTest") != 0;

    g_previousRunSetting.store(
        currentRunSetting, std::memory_order_release);

    g_armed.store(true, std::memory_order_release);

    Wh_Log(
        L"[combined/stage1] READY/ARMED. Initial runTest=%u.",
        currentRunSetting ? 1u : 0u);

    if (currentRunSetting) {
        Wh_Log(
            L"[combined/stage1] SAFETY: runTest was already true "
            L"when arming completed. Toggle false, then true to start.");
    } else {
        Wh_Log(
            L"[combined/stage1] To start once: change runTest "
            L"false -> true.");
    }

    return true;
}

DWORD WINAPI ArmThreadProc(void*) {
    Wh_Log(
        L"[combined/stage1] LockController.dll not loaded yet; "
        L"waiting for Explorer lazy-load");

    while (!g_unloading.load(std::memory_order_acquire)) {
        if (TryArmNow()) {
            break;
        }

        DWORD wait = WaitForSingleObject(g_armStopEvent, 500);
        if (wait == WAIT_OBJECT_0) {
            break;
        }
    }

    return 0;
}

DWORD WINAPI WorkerThreadProc(void*) {
    g_running.store(true, std::memory_order_release);

    Wh_Log(
        L"[combined/stage1] ===== CORRECTED STAGE 2 TEST BEGIN =====");

    HRESULT coHr =
        g_CoInitializeEx(nullptr, COINIT_MULTITHREADED);

    const bool coInitialized = SUCCEEDED(coHr);

    if (FAILED(coHr) && coHr != RPC_E_CHANGED_MODE) {
        Wh_Log(
            L"[combined/stage1] CoInitializeEx failed hr=0x%08X",
            static_cast<unsigned int>(coHr));
        goto Done;
    }

    if (g_unloading.load(std::memory_order_acquire)) {
        goto Done;
    }

    if (!IsDefaultInputDesktop()) {
        Wh_Log(
            L"[combined/stage1] FAIL CLOSED: "
            L"not on Default input desktop");
        goto Done;
    }

    if (IsLogonUiRunningInCurrentSession()) {
        Wh_Log(
            L"[combined/stage1] FAIL CLOSED: "
            L"LogonUI already present");
        goto Done;
    }

    if (!g_operatorNew || !g_ctor || !g_init ||
        !g_start || !g_show || !g_terminate ||
        !g_hideAllInputOcclusions ||
        !g_makeLogonUIDataContext ||
        !g_visualsRelease) {
        Wh_Log(
            L"[combined/stage1] FAIL CLOSED: "
            L"unresolved function pointer");
        goto Done;
    }

    {
        DWORD lockAppPid = 0;
        const ProcessPresence lockAppPresence =
            QueryProcessInCurrentSession(
                L"LockApp.exe",
                &lockAppPid);

        if (lockAppPresence == ProcessPresence::Error) {
            Wh_Log(
                L"[combined/stage19] FAIL CLOSED: "
                L"could not determine current-session LockApp presence");
            goto Done;
        }

        if (lockAppPresence == ProcessPresence::Present) {
            if (g_stockProbeLogging.load(std::memory_order_acquire) &&
                g_stockProbeIncludeStandalone.load(std::memory_order_acquire)) {
                Wh_Log(
                    L"[stockprobe/provider-cfg] FAIL CLOSED: clean "
                    L"stock-vs-standalone provider differential requires "
                    L"a fresh LockApp process, but resident LockApp pid=%lu "
                    L"is still present. Set runTest=false, terminate "
                    L"LockApp.exe, reload/re-arm this mod, wait for "
                    L"READY/ARMED, then toggle false -> true.",
                    lockAppPid);
                goto Done;
            }

            if (!g_lockAppReadyEvent) {
                Wh_Log(
                    L"[combined/stage19] FAIL CLOSED: "
                    L"resident LockApp pid=%lu but LockAppReady event "
                    L"is unavailable",
                    lockAppPid);
                goto Done;
            }

            Wh_Log(
                L"[combined/stage19] resident LockApp pid=%lu; "
                L"waiting up to 3000 ms for matching v0.3.53f "
                L"observer readiness before Show",
                lockAppPid);

            const DWORD readyWait =
                WaitForSingleObject(
                    g_lockAppReadyEvent,
                    3000);

            if (readyWait != WAIT_OBJECT_0) {
                Wh_Log(
                    L"[combined/stage19] FAIL CLOSED: resident "
                    L"LockApp pid=%lu did not acknowledge v0.3.47 "
                    L"observer readiness (wait=0x%08X). "
                    L"Do not start presentation during a Windhawk "
                    L"hot reload.",
                    lockAppPid,
                    readyWait);
                goto Done;
            }

            Wh_Log(
                L"[combined/stage19] matching v0.3.53f LockApp "
                L"observer READY; presentation may start");
        } else {
            if (g_lockAppReadyEvent) {
                ResetEvent(g_lockAppReadyEvent);
                Wh_Log(
                    L"[combined/stage20] reset LockAppReady latch for "
                    L"fresh standalone process-lifetime observation");
            }

            Wh_Log(
                L"[combined/stage19] no resident current-session "
                L"LockApp; proceeding. A newly launched LockApp will "
                L"recover presentation state from the Active event.");
        }

        void* visuals = nullptr;
        void* dataContextOwner = nullptr;
        void* dataContext = nullptr; // borrowed owner+0x08 interface
        bool startSucceeded = false;
        HANDLE lockAppLifetimeHandle = nullptr;
        DWORD lockAppLifetimePid = 0;
        bool lockAppExitedBeforeDismissal = false;
        DWORD* backstopColorField = nullptr;
        DWORD originalBackstopColor = 0;
        HWND backstopHwnd = nullptr;
        void* backstopController = nullptr;
        void* backstopWindow = nullptr;
        bool backstopAccentDisabled = false;
        unsigned int presentationCookie =
            static_cast<unsigned int>(GetTickCount());
        if (presentationCookie == 0) {
            presentationCookie = 1;
        }

        Wh_Log(
            L"[combined/stage1] allocating VisualsController "
            L"size=0x%llX",
            static_cast<unsigned long long>(
                kVisualsControllerSize));

        visuals = g_operatorNew(kVisualsControllerSize);
        if (!visuals) {
            Wh_Log(
                L"[combined/stage1] operator new returned null");
            goto ObjectDone;
        }

        visuals = g_ctor(visuals);
        if (!visuals) {
            Wh_Log(
                L"[combined/stage1] constructor unexpectedly "
                L"returned null");
            goto ObjectDone;
        }

        Wh_Log(
            L"[combined/stage1] object=%p; "
            L"RuntimeClassInitialize(context=0, interop=null)",
            visuals);

        g_labVisualsController.store(
            visuals, std::memory_order_release);

        {
            HRESULT hr = g_init(visuals, 0, nullptr);

            Wh_Log(
                L"[combined/stage1] "
                L"RuntimeClassInitialize -> 0x%08X",
                static_cast<unsigned int>(hr));

            if (FAILED(hr)) {
                goto ObjectDone;
            }
        }

        {
            HRESULT hr = g_start(visuals);

            Wh_Log(
                L"[combined/stage1] Start -> 0x%08X",
                static_cast<unsigned int>(hr));

            if (FAILED(hr)) {
                goto ObjectDone;
            }

            startSucceeded = true;
        }

        // PrepareWindows ran on VisualsController's private controller thread
        // during Start() and initialized BackstopWindow+0xC8. Change only the
        // alpha of this standalone instance before Show(false) copies that
        // color into WCA_ACCENT_POLICY.
        if (!ApplyStandaloneBackstopAlpha(
                visuals,
                &backstopColorField,
                &originalBackstopColor)) {
            goto ActiveCleanup;
        }

        if (g_unloading.load(std::memory_order_acquire) ||
            WaitForSingleObject(g_stopEvent, 0) ==
                WAIT_OBJECT_0) {
            Wh_Log(
                L"[combined/stage1] cleanup requested before Show");
            goto ActiveCleanup;
        }

        {
            HRESULT hr =
                CreatePresentationDataContext(
                    presentationCookie,
                    &dataContextOwner,
                    &dataContext);

            if (FAILED(hr) || !dataContext) {
                Wh_Log(
                    L"[combined/stage2] FAIL CLOSED: "
                    L"presentation data context creation failed "
                    L"hr=0x%08X",
                    static_cast<unsigned int>(hr));
                goto ActiveCleanup;
            }
        }

        g_dismissEvent =
            CreateLockAppWritableEvent(kDismissEventName);

        if (!g_dismissEvent) {
            Wh_Log(
                L"[combined/stage2] FAIL CLOSED: "
                L"CreateLockAppWritableEvent(dismiss) failed err=%lu",
                GetLastError());
            goto ActiveCleanup;
        }

        Wh_Log(
            L"[combined/stage2] AppContainer-writable dismissal "
            L"event created name=%s",
            kDismissEventName);

        ResetEvent(g_dismissEvent);

        g_revealEvent =
            CreateLockAppWritableEvent(kRevealEventName);

        if (!g_revealEvent) {
            Wh_Log(
                L"[combined/stage6] FAIL CLOSED: "
                L"CreateLockAppWritableEvent(reveal) failed err=%lu",
                GetLastError());
            goto ActiveCleanup;
        }

        ResetEvent(g_revealEvent);

        Wh_Log(
            L"[combined/stage6] AppContainer-writable configured "
            L"reveal event created name=%s",
            kRevealEventName);

        g_idleResetEvent =
            CreateLockAppWritableEvent(kIdleResetEventName);

        if (!g_idleResetEvent) {
            Wh_Log(
                L"[combined/stage18] FAIL CLOSED: "
                L"CreateLockAppWritableEvent(idle-reset) failed err=%lu",
                GetLastError());
            goto ActiveCleanup;
        }

        ResetEvent(g_idleResetEvent);

        Wh_Log(
            L"[combined/stage18] AppContainer-readable/writable "
            L"idle-reset lifecycle event created name=%s",
            kIdleResetEventName);

        g_presentationActiveEvent =
            CreateLockAppWritableEvent(
                kPresentationActiveEventName);

        if (!g_presentationActiveEvent) {
            Wh_Log(
                L"[combined/stage19] FAIL CLOSED: "
                L"CreateLockAppWritableEvent(PresentationActive) "
                L"failed err=%lu",
                GetLastError());
            goto ActiveCleanup;
        }

        SetEvent(g_presentationActiveEvent);

        Wh_Log(
            L"[combined/stage19] PresentationActive event SET "
            L"before Show name=%s",
            kPresentationActiveEventName);

        Wh_Log(
            L"[combined/stage2] calling "
            L"Show(false, nativeDataContext, cookie=%u) "
            L"[presentation credentialsRequired=false]",
            presentationCookie);

        {
            HRESULT hr =
                g_show(
                    visuals,
                    false,
                    dataContext,
                    presentationCookie);

            Wh_Log(
                L"[combined/stage2] Show -> 0x%08X",
                static_cast<unsigned int>(hr));

            if (FAILED(hr)) {
                goto ActiveCleanup;
            }
        }

        {
            if (!ResolveBackstopWindowFromVisuals(
                    visuals,
                    &backstopController,
                    &backstopWindow,
                    &backstopHwnd)) {
                goto ActiveCleanup;
            }

            const DWORD state =
                *reinterpret_cast<volatile const DWORD*>(
                    reinterpret_cast<const BYTE*>(
                        backstopController) + 0x50);

            g_labBackstopController.store(
                backstopController, std::memory_order_release);

            Wh_Log(
                L"[combined/stage12] native Show(false) Backstop "
                L"state=%lu; occlusions intact; waiting for configured reveal transition",
                state);
        }

        {
            const DWORD duration = GetDurationMs();
            const ULONGLONG deadline =
                GetTickCount64() + duration;

            Wh_Log(
                L"[combined/stage2] presentation active; watchdog=%lu ms; "
                L"waiting for LockApp native swipe-threshold reveal + "
                L"native dismissal completion",
                duration);

            for (;;) {
                const ULONGLONG now = GetTickCount64();
                DWORD remaining = 0;

                if (now < deadline) {
                    const ULONGLONG delta = deadline - now;
                    remaining =
                        delta > static_cast<ULONGLONG>(MAXDWORD)
                            ? MAXDWORD
                            : static_cast<DWORD>(delta);
                }

                HANDLE waits[4] = {
                    g_stopEvent,
                    g_dismissEvent,
                    g_revealEvent,
                    lockAppLifetimeHandle
                        ? lockAppLifetimeHandle
                        : g_lockAppReadyEvent,
                };

                DWORD wait =
                    WaitForMultipleObjects(
                        ARRAYSIZE(waits),
                        waits,
                        FALSE,
                        remaining);

                if (wait == WAIT_OBJECT_0) {
                    Wh_Log(
                        L"[combined/stage2] early cleanup requested");
                    break;
                }

                if (wait == WAIT_OBJECT_0 + 1) {
                    Wh_Log(
                        L"[combined/stage2] LockApp native "
                        L"_OnViewChanged dismissal completed; "
                        L"requesting canonical cleanup");
                    break;
                }

                if (wait == WAIT_OBJECT_0 + 2) {
                    ResetEvent(g_revealEvent);

                    if (!backstopController || !backstopHwnd) {
                        Wh_Log(
                            L"[combined/stage12] FAIL CLOSED: "
                            L"Backstop instance unavailable at reveal");
                        break;
                    }

                    const DWORD stateBefore =
                        *reinterpret_cast<volatile const DWORD*>(
                            reinterpret_cast<const BYTE*>(
                                backstopController) + 0x50);

                    Wh_Log(
                        L"[combined/stage12] owner thread received "
                        L"eligible native UP threshold; Backstop state=%lu",
                        stateBefore);

                    if (stateBefore != 2) {
                        Wh_Log(
                            L"[combined/stage12] FAIL CLOSED: "
                            L"expected Backstop state 2, got %lu",
                            stateBefore);
                        break;
                    }

                    if (!SetStandaloneBackstopAccentPolicy(
                            backstopHwnd,
                            0,
                            0,
                            0)) {
                        Wh_Log(
                            L"[combined/stage12] FAIL CLOSED: "
                            L"primary Backstop WCA disable failed");
                        break;
                    }
                    backstopAccentDisabled = true;

                    HRESULT const hideInputsHr =
                        g_hideAllInputOcclusions(backstopController);

                    Wh_Log(
                        L"[combined/stage12] "
                        L"HideAllInputOcclusionWindowEntries -> 0x%08X",
                        static_cast<unsigned int>(hideInputsHr));

                    if (FAILED(hideInputsHr)) {
                        SetStandaloneBackstopAccentPolicy(
                            backstopHwnd,
                            1,
                            0x0D,
                            originalBackstopColor);
                        backstopAccentDisabled = false;
                        Wh_Log(
                            L"[combined/stage12] FAIL CLOSED: "
                            L"input-occlusion hide failed; restored WCA");
                        break;
                    }

                    const DWORD stateAfter =
                        *reinterpret_cast<volatile const DWORD*>(
                            reinterpret_cast<const BYTE*>(
                                backstopController) + 0x50);

                    Wh_Log(
                        L"[combined/stage12] STATE-PRESERVING "
                        L"REVEAL APPLIED; Backstop state %lu -> %lu",
                        stateBefore,
                        stateAfter);

                    if (stateAfter != stateBefore) {
                        Wh_Log(
                            L"[combined/stage12] FAIL CLOSED: "
                            L"unexpected Backstop state mutation");
                        break;
                    }

                    continue;
                }

                if (wait == WAIT_OBJECT_0 + 3) {
                    if (lockAppLifetimeHandle) {
                        lockAppExitedBeforeDismissal = true;
                        Wh_Log(
                            L"[combined/stage20] standalone LockApp "
                            L"lifetime handle signaled pid=%lu; process "
                            L"exited before normal dismissal; using "
                            L"standalone-only crash cleanup (real lock handoff disabled)",
                            lockAppLifetimePid);
                        break;
                    }

                    DWORD readyPid = 0;
                    const ProcessPresence readyPresence =
                        QueryProcessInCurrentSession(
                            L"LockApp.exe",
                            &readyPid);

                    if (readyPresence != ProcessPresence::Present ||
                        readyPid == 0) {
                        lockAppExitedBeforeDismissal = true;
                        Wh_Log(
                            L"[combined/stage20] LockAppReady signaled "
                            L"but no current-session LockApp is present "
                            L"(presence=%u pid=%lu); treating this as "
                            L"early process death; using standalone-only "
                            L"crash cleanup (real lock handoff disabled)",
                            static_cast<unsigned int>(readyPresence),
                            readyPid);
                        break;
                    }

                    HANDLE lifetimeHandle =
                        OpenProcess(
                            SYNCHRONIZE,
                            FALSE,
                            readyPid);

                    if (!lifetimeHandle) {
                        Wh_Log(
                            L"[combined/stage20] FAIL CLOSED: "
                            L"OpenProcess(SYNCHRONIZE) for standalone "
                            L"LockApp pid=%lu failed err=%lu; cleaning up",
                            readyPid,
                            GetLastError());
                        break;
                    }

                    lockAppLifetimeHandle = lifetimeHandle;
                    lockAppLifetimePid = readyPid;

                    Wh_Log(
                        L"[combined/stage20] armed SYNCHRONIZE-only "
                        L"standalone LockApp lifetime watchdog "
                        L"pid=%lu handle=%p",
                        lockAppLifetimePid,
                        lockAppLifetimeHandle);
                    continue;
                }

                if (wait == WAIT_TIMEOUT) {
                    Wh_Log(
                        L"[combined/stage2] watchdog expired; "
                        L"requesting canonical cleanup");
                    break;
                }

                Wh_Log(
                    L"[combined/stage2] wait result=0x%08X; cleaning up",
                    wait);
                break;
            }
        }

ActiveCleanup:
        if (lockAppLifetimeHandle) {
            CloseHandle(lockAppLifetimeHandle);
            Wh_Log(
                L"[combined/stage20] closed standalone LockApp "
                L"lifetime watchdog handle pid=%lu",
                lockAppLifetimePid);
            lockAppLifetimeHandle = nullptr;
            lockAppLifetimePid = 0;
        }

        if (lockAppExitedBeforeDismissal) {
            // Standalone-only rollback: restore opacity so the crash is not
            // followed by an immediate transparent/revealed frame, then use
            // the same canonical VisualsController teardown as every other
            // standalone exit. Do NOT enter real workstation/authentication
            // state from this presentation lab.
            if (backstopColorField) {
                *backstopColorField = originalBackstopColor;
                backstopColorField = nullptr;

                Wh_Log(
                    L"[combined/stage21] crash rollback restored "
                    L"BackstopWindow color field to 0x%08X before "
                    L"standalone canonical cleanup",
                    originalBackstopColor);
            }

            const bool backstopRestored =
                RestoreOpaqueBackstopForCrash(
                    backstopController,
                    backstopWindow,
                    backstopHwnd,
                    originalBackstopColor,
                    &backstopAccentDisabled);

            Wh_Log(
                L"[combined/stage21] experimental LockWorkStation crash "
                L"handoff is disabled; opaque restore=%u; continuing with "
                L"standalone canonical cleanup only",
                backstopRestored ? 1u : 0u);
        }

        if (backstopColorField) {
            *backstopColorField = originalBackstopColor;

            Wh_Log(
                L"[combined/stage3] restored BackstopWindow color "
                L"field to 0x%08X before Terminate",
                originalBackstopColor);

            backstopColorField = nullptr;
        }

        if (backstopAccentDisabled && backstopHwnd) {
            // Restore exactly what native Show(false) applied on this build.
            SetStandaloneBackstopAccentPolicy(
                backstopHwnd,
                1,
                0x0D,
                originalBackstopColor);

            Wh_Log(
                L"[combined/stage12] restored native Backstop accent "
                L"policy before Terminate");

            backstopAccentDisabled = false;
        }

        if (startSucceeded) {
            Wh_Log(
                L"[combined/stage1] calling "
                L"VisualsController::Terminate()");

            HRESULT hr = g_terminate(visuals);

            Wh_Log(
                L"[combined/stage1] Terminate -> 0x%08X",
                static_cast<unsigned int>(hr));
        }

ObjectDone:
        g_labBackstopController.store(
            nullptr, std::memory_order_release);
        g_labVisualsController.store(
            nullptr, std::memory_order_release);

        if (g_presentationActiveEvent) {
            ResetEvent(g_presentationActiveEvent);
            CloseHandle(g_presentationActiveEvent);
            g_presentationActiveEvent = nullptr;

            Wh_Log(
                L"[combined/stage19] PresentationActive event "
                L"RESET/CLOSED during canonical cleanup");
        }

        if (g_idleResetEvent) {
            CloseHandle(g_idleResetEvent);
            g_idleResetEvent = nullptr;
        }

        if (g_revealEvent) {
            CloseHandle(g_revealEvent);
            g_revealEvent = nullptr;
        }

        if (g_dismissEvent) {
            CloseHandle(g_dismissEvent);
            g_dismissEvent = nullptr;
        }

        // dataContext is a borrowed +0x08 interface subobject. Terminate()
        // has already completed above, so release only the concrete owner.
        dataContext = nullptr;

        if (dataContextOwner) {
            ULONG refs =
                ReleaseDataContextOwner(dataContextOwner);

            Wh_Log(
                L"[combined/stage2] CLogonUIDataContext owner "
                L"Release -> remaining=%lu",
                refs);

            dataContextOwner = nullptr;
        }

        if (visuals) {
            Wh_Log(
                L"[combined/stage1] releasing final owner reference");

            ULONG refs = ReleaseVisuals(visuals);

            Wh_Log(
                L"[combined/stage1] Release -> remaining=%lu",
                refs);

            visuals = nullptr;
        }
    }

Done:
    if (coInitialized) {
        g_CoUninitialize();
    }

    Wh_Log(
        L"[combined/stage1] ===== CORRECTED STAGE 2 TEST END =====");

    g_running.store(false, std::memory_order_release);
    return 0;
}

void RequestCleanup() {
    if (g_stopEvent) {
        SetEvent(g_stopEvent);
    }
}

void StartTestOnce() {
    if (!g_armed.load(std::memory_order_acquire)) {
        Wh_Log(
            L"[combined/stage1] run requested but Explorer side "
            L"is not READY/ARMED yet");
        return;
    }

    if (g_unloading.load(std::memory_order_acquire)) {
        return;
    }

    bool expected = false;
    if (!g_everStarted.compare_exchange_strong(
            expected, true, std::memory_order_acq_rel)) {
        Wh_Log(
            L"[combined/stage1] one-shot test already used in "
            L"this Explorer instance; reload mod to arm again");
        return;
    }

    if (g_running.load(std::memory_order_acquire)) {
        Wh_Log(L"[combined/stage1] test already running");
        return;
    }

    ResetEvent(g_stopEvent);

    g_workerThread = CreateThread(
        nullptr, 0, WorkerThreadProc, nullptr, 0, nullptr);

    if (!g_workerThread) {
        Wh_Log(
            L"[combined/stage1] CreateThread failed err=%lu",
            GetLastError());

        g_everStarted.store(
            false, std::memory_order_release);

        return;
    }

    Wh_Log(L"[combined/stage1] worker started");
}

} // namespace

BOOL Init() {
    Wh_Log(
        L"[combined/stage1] Explorer role initializing v0.3.53f "
        L"(NO ACTIVE TEST ON LOAD)");

    LoadStockProbeSettings();

    Wh_Log(
        L"[stockprobe] settings: enabled=%u includeStandalone=%u "
        L"idleReset=%s",
        g_stockProbeLogging.load() ? 1u : 0u,
        g_stockProbeIncludeStandalone.load() ? 1u : 0u,
        g_restoreOnIdle.load() ? L"restore" : L"keep");

    g_stopEvent =
        CreateEventW(nullptr, TRUE, FALSE, nullptr);

    g_armStopEvent =
        CreateEventW(nullptr, TRUE, FALSE, nullptr);

    if (!g_stopEvent || !g_armStopEvent) {
        Wh_Log(
            L"[combined/stage1] event creation failed err=%lu",
            GetLastError());

        if (g_stopEvent) {
            CloseHandle(g_stopEvent);
            g_stopEvent = nullptr;
        }

        if (g_armStopEvent) {
            CloseHandle(g_armStopEvent);
            g_armStopEvent = nullptr;
        }

        return FALSE;
    }

    const bool currentRun =
        Wh_GetIntSetting(L"runTest") != 0;

    g_previousRunSetting.store(
        currentRun, std::memory_order_release);

    // If LockController.dll is already present, arm immediately.
    if (GetModuleHandleW(L"LockController.dll")) {
        TryArmNow();
    } else {
        // Otherwise stay resident and wait for the normal Explorer lazy-load.
        g_armThread =
            CreateThread(
                nullptr, 0, ArmThreadProc, nullptr, 0, nullptr);

        if (!g_armThread) {
            Wh_Log(
                L"[combined/stage1] failed to create lazy-arm "
                L"thread err=%lu",
                GetLastError());
            return FALSE;
        }
    }

    return TRUE;
}

void AfterInit() {
    g_afterInit.store(true, std::memory_order_release);

    if (g_stockProbeHooksQueued.load(std::memory_order_acquire)) {
        Wh_ApplyHookOperations();

        Wh_Log(
            L"[stockprobe] Explorer post-init passive-hook "
            L"application completed");
    }
}

void SettingsChanged() {
    LoadStockProbeSettings();

    const bool now =
        Wh_GetIntSetting(L"runTest") != 0;

    const bool before =
        g_previousRunSetting.exchange(
            now, std::memory_order_acq_rel);

    Wh_Log(
        L"[combined/stage1] settings changed runTest %u -> %u; "
        L"stockProbe=%u includeStandalone=%u idleReset=%s",
        before ? 1u : 0u,
        now ? 1u : 0u,
        g_stockProbeLogging.load() ? 1u : 0u,
        g_stockProbeIncludeStandalone.load() ? 1u : 0u,
        g_restoreOnIdle.load() ? L"restore" : L"keep");

    // While not armed, only track the current setting. A pre-arm "true"
    // never auto-runs once the DLL later appears.
    if (!g_armed.load(std::memory_order_acquire)) {
        if (now) {
            Wh_Log(
                L"[combined/stage1] not armed yet; runTest=true "
                L"will be ignored until you toggle false -> true "
                L"after READY/ARMED");
        }
        return;
    }

    if (!now) {
        if (g_running.load(std::memory_order_acquire)) {
            Wh_Log(
                L"[combined/stage1] runTest=false requests "
                L"early cleanup");
            RequestCleanup();
        }
        return;
    }

    if (!before && now) {
        StartTestOnce();
    }
}

void Uninit() {
    Wh_Log(
        L"[combined/stage1] Explorer role unloading; "
        L"requesting cleanup");

    g_unloading.store(true, std::memory_order_release);

    if (g_armStopEvent) {
        SetEvent(g_armStopEvent);
    }

    RequestCleanup();

    if (g_armThread) {
        WaitForSingleObject(g_armThread, INFINITE);
        CloseHandle(g_armThread);
        g_armThread = nullptr;
    }

    if (g_workerThread) {
        Wh_Log(
            L"[combined/stage1] waiting for visual worker "
            L"to finish");

        WaitForSingleObject(g_workerThread, INFINITE);
        CloseHandle(g_workerThread);
        g_workerThread = nullptr;
    }

    if (HANDLE symbolThread = g_secondaryClassifierSymbolThread.exchange(
            nullptr, std::memory_order_acq_rel)) {
        const DWORD waitResult = WaitForSingleObject(symbolThread, 5000);
        if (waitResult != WAIT_OBJECT_0) {
            HMODULE pinnedModule = nullptr;
            static int s_stage1PinAnchor = 0;
            GetModuleHandleExW(
                GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                    GET_MODULE_HANDLE_EX_FLAG_PIN,
                reinterpret_cast<LPCWSTR>(&s_stage1PinAnchor),
                &pinnedModule);
            Wh_Log(
                L"[combined/stage1] secondary classifier symbol resolver "
                L"did not exit in time (wait=%lu); pinning module",
                waitResult);
        }
        CloseHandle(symbolThread);
    }

    CloseGuard();

    if (g_presentationActiveEvent) {
        ResetEvent(g_presentationActiveEvent);
        CloseHandle(g_presentationActiveEvent);
        g_presentationActiveEvent = nullptr;
    }

    if (g_lockAppReadyEvent) {
        CloseHandle(g_lockAppReadyEvent);
        g_lockAppReadyEvent = nullptr;
    }

    if (g_idleResetEvent) {
        CloseHandle(g_idleResetEvent);
        g_idleResetEvent = nullptr;
    }

    if (g_revealEvent) {
        CloseHandle(g_revealEvent);
        g_revealEvent = nullptr;
    }

    if (g_dismissEvent) {
        CloseHandle(g_dismissEvent);
        g_dismissEvent = nullptr;
    }

    if (g_armStopEvent) {
        CloseHandle(g_armStopEvent);
        g_armStopEvent = nullptr;
    }

    if (g_stopEvent) {
        CloseHandle(g_stopEvent);
        g_stopEvent = nullptr;
    }

    Wh_Log(L"[combined/stage1] Explorer role unloaded");
}

} // namespace stage1

// ============================================================================
// LockApp role: exact-build passive wallpaper + dismissal observer.
// ============================================================================

namespace lockobs {
namespace {

constexpr DWORD kExpectedTimestamp   = 0xA92624DD;
constexpr DWORD kExpectedSizeOfImage = 0x00AC9000;
constexpr DWORD kExpectedPdbAge      = 1;

const GUID kExpectedPdbGuid = {
    0xC736BF66, 0x8E51, 0xA140,
    {0xC1, 0x74, 0x9E, 0x5C, 0x73, 0x92, 0xC3, 0x8F}
};

constexpr uintptr_t RVA_UNLOCK_HELPER       = 0x00167FA0;
constexpr uintptr_t RVA_ON_UNLOCKING        = 0x0016D700;
constexpr uintptr_t RVA_SYNC_IMAGE_MAIN     = 0x0016E510;
constexpr uintptr_t RVA_UPDATE_IMAGE        = 0x00170DF4;
constexpr uintptr_t RVA_SYNC_IMAGE          = 0x00198118;
constexpr uintptr_t RVA_ON_VIEW_CHANGED     = 0x001D9170;
constexpr uintptr_t RVA_ON_VIEW_CHANGING    = 0x00161E40;
constexpr uintptr_t RVA_VIEWCHANGING_FINALVIEW_GET = 0x00162D5C;
constexpr uintptr_t RVA_SCROLLVIEWERVIEW_VERTICALOFFSET_GET = 0x00163014;
constexpr uintptr_t RVA_MOUSE_DISMISS       = 0x002D8000;
constexpr uintptr_t RVA_POINTER_PRESSED      = 0x0015FBB0;
constexpr uintptr_t RVA_POINTER_CAPTURE_LOST = 0x002D99C0;
constexpr uintptr_t RVA_POINTER_LOST         = 0x002D9A10;
constexpr uintptr_t RVA_POINTER_RELEASED     = 0x002D9A30;

// Deeper passive wallpaper-source trace, resolved from the exact matching PDB.
constexpr uintptr_t RVA_CREATE_LOCKSCREEN_INFO = 0x001F4DAC;
constexpr uintptr_t RVA_WALLPAPER_SOURCE_TASK   = 0x002BC62C;
constexpr uintptr_t RVA_WALLPAPER_CONTINUATION  = 0x002C80CC;
constexpr uintptr_t RVA_ON_IMAGE_CHANGED        = 0x001981B0;
// v0.3.25 exact matching-PDB activation-route / host-acquisition probes.
constexpr uintptr_t RVA_APP_ON_ACTIVATED                    = 0x00235CCC;
constexpr uintptr_t RVA_APP_ON_LAUNCHED                     = 0x00186F40;
constexpr uintptr_t RVA_APP_ACTIVATE                        = 0x001AB5A0;
constexpr uintptr_t RVA_APP_EXECUTE_INITIAL_ACTIVATION_TASKS= 0x001E6E94;
constexpr uintptr_t RVA_SET_IS_LOCKSCREEN_ACTIVATED          = 0x002E36A0;
constexpr uintptr_t RVA_SET_LOCK_INSTANCE_TYPE               = 0x002E3710;
constexpr uintptr_t RVA_ENSURE_LOCK_APPLICATION_HOST         = 0x00197A20;
constexpr uintptr_t RVA_LOCK_APPLICATION_HOST_GET_CURRENT    = 0x00169600;
constexpr uintptr_t RVA_GET_PRIVATE_LOCKSCREEN_INFO          = 0x001D18DC;
constexpr uintptr_t RVA_ENSURE_PRIVATE_LOCK_APPLICATION_HOST = 0x001A2028;
constexpr uintptr_t RVA_GET_PRIVATE_LOCK_APPLICATION_HOST    = 0x001FA338;
constexpr uintptr_t RVA_REGISTER_REMOTE_EVENT_HANDLERS       = 0x001749B0;
constexpr uintptr_t RVA_ON_BIO_FEEDBACK_STATE_CHANGED        = 0x00175A80;

// Exact MainPage media load path and the one protected-vtable gate callsite.
// The indirect CFG dispatch at 0x001D8F02 returns to 0x001D8F07.
constexpr uintptr_t RVA_MAINPAGE_LOAD_OR_UNLOAD_MEDIA        = 0x001D8CC4;
constexpr uintptr_t RVA_MAINPAGE_MEDIA_PRIVATE_GATE_RETURN   = 0x001D8F07;

// This exact MainPage path constructs the LEGACY overlay, not SV2.
constexpr uintptr_t RVA_MEDIA_OVERLAY_LEGACY_CTOR            = 0x0030DDB0;
constexpr uintptr_t RVA_MEDIA_VIEWMODEL_LEGACY_CTOR          = 0x0022B13C;

// Keep the SV2 observers as passive coverage for alternate/feature paths.
constexpr uintptr_t RVA_MEDIA_OVERLAY_SV2_CTOR               = 0x00160344;
constexpr uintptr_t RVA_MEDIA_VIEWMODEL_SV2_CTOR             = 0x00160A54;
constexpr uintptr_t RVA_MEDIA_OVERLAY_VISIBLE_GET            = 0x0016BE20;
constexpr uintptr_t RVA_MEDIA_CURRENT_SESSION_GET            = 0x002041D0;

// v0.3.28 exact Windows.ApplicationModel.LockScreen.dll provider.
constexpr DWORD kProviderExpectedTimestamp   = 0x35D895AE;
constexpr DWORD kProviderExpectedSizeOfImage = 0x00071000;
constexpr DWORD kProviderExpectedPdbAge      = 1;
const GUID kProviderExpectedPdbGuid = {
    0x37D87064, 0xBCB2, 0x671C,
    {0xE3, 0x1F, 0x6C, 0x9A, 0x98, 0xC3, 0x4E, 0x86}
};

constexpr uintptr_t RVA_PROVIDER_GET_CURRENT_INTERNAL = 0x00015AD0;
constexpr uintptr_t RVA_PROVIDER_FAST_CHECK           = 0x00005770;
constexpr uintptr_t RVA_PROVIDER_ENSURE_BROKER        = 0x00013FA0;
constexpr uintptr_t RVA_PROVIDER_GET_COREWINDOW       = 0x0001E01C;
constexpr uintptr_t RVA_PROVIDER_CREATE_HOST          = 0x00006190;
constexpr uintptr_t RVA_PROVIDER_VALIDATE_CALLER      = 0x00006290;
// Exact local server-side WCI vtable established from the matching PDB.
// Slot 6/+0x30 is CreateLockApplicationHost; slot 7/+0x38 is ValidateCaller.
constexpr uintptr_t RVA_PROVIDER_BROKER_WCI_VTABLE    = 0x0004AB38;
constexpr size_t IDX_PROVIDER_BROKER_CREATE_HOST      = 6;
constexpr size_t IDX_PROVIDER_BROKER_VALIDATE_CALLER  = 7;

// Bounded original-byte map used only for passive static RE of the server
// implementation.  Both symbol entries are inside this <0x1000 span.
constexpr uintptr_t RVA_PROVIDER_BROKER_DIAG_BEGIN    = 0x00006100;
constexpr uintptr_t RVA_PROVIDER_BROKER_DIAG_END      = 0x00006900;

// v0.3.33 exact helper/data targets recovered from the original v0.3.32
// CreateLockApplicationHost / ValidateCaller dump. These are observed only.
constexpr uintptr_t RVA_PROVIDER_VALIDATE_EARLY_HELPER       = 0x000060A0;
constexpr uintptr_t RVA_PROVIDER_CREATE_HOST_HELPER          = 0x0001AC08;
constexpr uintptr_t RVA_PROVIDER_VALIDATE_FALLBACK_GATE      = 0x000370A0;
constexpr uintptr_t RVA_PROVIDER_VALIDATE_FALLBACK_RESULT    = 0x0002D160;
constexpr uintptr_t RVA_PROVIDER_VALIDATE_INTERFACE_IID      = 0x00052730;

constexpr uintptr_t RVA_PROVIDER_CALL_CREATE_TO_VALIDATE     = 0x000061F1;
constexpr uintptr_t RVA_PROVIDER_CALL_CREATE_TO_HOST_HELPER  = 0x00006231;
constexpr uintptr_t RVA_PROVIDER_CALL_VALIDATE_TO_EARLY      = 0x0000630E;
constexpr uintptr_t RVA_PROVIDER_CALL_VALIDATE_TO_FALLBACK_GATE = 0x0000664B;
constexpr uintptr_t RVA_PROVIDER_CALL_VALIDATE_TO_FALLBACK_RESULT = 0x00006665;
constexpr uintptr_t RVA_PROVIDER_VALIDATE_IID_LOAD           = 0x000064DF;

// v0.3.34 exact ValidateCaller endpoint/fallback query map.  The +0x80
// endpoint name is cross-mapped from the matching LockController PDB; this
// provider-side code only validates Microsoft's original call shape.
constexpr uintptr_t RVA_PROVIDER_PLATFORM_GET_LOCK_PLATFORM_HOST = 0x00004330;
constexpr uintptr_t RVA_PROVIDER_PLATFORM_GET_LOCK_APP_HOST      = 0x00004504;
constexpr uintptr_t RVA_PROVIDER_VALIDATE_IDENTITY_HELPER         = 0x000049B0;
constexpr uintptr_t RVA_PROVIDER_GET_CALLING_COREWINDOW           = 0x00005FF4;

constexpr uintptr_t RVA_PROVIDER_CALL_VALIDATE_TO_IDENTITY_HELPER = 0x000063E0;
constexpr uintptr_t RVA_PROVIDER_CALL_VALIDATE_TO_COREWINDOW      = 0x0000643C;
constexpr uintptr_t RVA_PROVIDER_CALL_VALIDATE_TO_GET_LOCK_APP_HOST = 0x000064B8;
constexpr uintptr_t RVA_PROVIDER_VALIDATE_ENDPOINT_SLOT_LOAD      = 0x00006574;
constexpr uintptr_t RVA_PROVIDER_FALLBACK_CALL_GET_PLATFORM_HOST  = 0x0002D18C;
constexpr uintptr_t RVA_PROVIDER_FALLBACK_PLATFORM_SLOT_LOAD      = 0x0002D1AC;

// v0.3.46 exact inner GetLockAppHost map. These validate Microsoft's original
// code only; the mod never calls either platform-host virtual method itself.
constexpr uintptr_t RVA_PROVIDER_GET_LOCK_APP_CALL_GET_PLATFORM_HOST = 0x00004531;
constexpr uintptr_t RVA_PROVIDER_GET_LOCK_APP_PLATFORM_SLOT18_LOAD    = 0x0000454D;
constexpr uintptr_t RVA_PROVIDER_GET_LOCK_APP_INVALID_STATE_LOAD      = 0x0000456F;

constexpr BYTE kProviderGetLockAppSlot18Load[] = {
    0x48, 0x8B, 0x78, 0x18
};
constexpr BYTE kProviderGetLockAppInvalidStateLoad[] = {
    0xB8, 0x9F, 0x13, 0x07, 0x80
};

constexpr BYTE kProviderEndpointSlot80Load[] = {
    0x48, 0x8B, 0x80, 0x80, 0x00, 0x00, 0x00
};
constexpr BYTE kProviderFallbackSlot28Load[] = {
    0x48, 0x8B, 0x40, 0x28
};

// Bounded original-byte windows for offline naming only.
constexpr uintptr_t RVA_PROVIDER_GET_LOCK_PLATFORM_HOST_DIAG_END = 0x00004504;
constexpr uintptr_t RVA_PROVIDER_GET_LOCK_APP_HOST_DIAG_END      = 0x000049B0;
constexpr uintptr_t RVA_PROVIDER_IDENTITY_HELPER_DIAG_END         = 0x00005200;

// _GetLockPlatformHost constructs the LockAppBroker runtime class, obtains one
// activation interface, then QIs ILockAppHostPlatform. The exact matching
// LockAppBroker PDB/vtable map settles +0x18 GetLockAppHost and +0x28
// IsWindowInLockZBand. The mod only observes Windows' natural calls.
constexpr uintptr_t RVA_PROVIDER_LOCKAPPBROKER_RUNTIME_CLASS       = 0x000526A0;
constexpr uintptr_t RVA_PROVIDER_LOCKAPPBROKER_ACTIVATION_IID      = 0x000526D8;
constexpr uintptr_t RVA_PROVIDER_PLATFORM_HOST_QI_IID              = 0x000527A0;

// Exact matching LockAppBroker.dll/PDB used to settle ILockAppHostPlatform.
// These constants are diagnostic/fail-closed semantic validation only.
constexpr DWORD LOCKAPPBROKER_EXPECTED_TIMESTAMP                    = 0x48247B4E;
constexpr DWORD LOCKAPPBROKER_EXPECTED_SIZE_OF_IMAGE                = 0x00067000;
constexpr uintptr_t RVA_LOCKAPPBROKER_ILOCKAPPHOSTPLATFORM_VTABLE   = 0x000447A8;
constexpr uintptr_t RVA_LOCKAPPBROKER_GET_LOCK_APP_HOST             = 0x0000F790;
constexpr uintptr_t RVA_LOCKAPPBROKER_IS_WINDOW_IN_LOCK_ZBAND       = 0x0002B690;

// v0.3.37 wording correction: v0.3.36 proved this tiny read-only window
// begins with a NUL wide character. The 0x49B0 helper uses it as an empty
// string/default sentinel; following bytes are merely adjacent constants.
constexpr uintptr_t RVA_PROVIDER_IDENTITY_FORMAT_DATA              = 0x00053018;
constexpr uintptr_t RVA_PROVIDER_IDENTITY_FORMAT_DATA_DIAG_END     = 0x00053058;

// Static dump windows begin at the exact helper entry and stay intentionally
// compact. Their ends are diagnostic bounds, not claimed symbol sizes.
constexpr uintptr_t RVA_PROVIDER_EARLY_HELPER_DIAG_END       = 0x00006190;
constexpr uintptr_t RVA_PROVIDER_HOST_HELPER_DIAG_END        = 0x0001AE08;
constexpr uintptr_t RVA_PROVIDER_FALLBACK_GATE_DIAG_END      = 0x000372A0;
constexpr uintptr_t RVA_PROVIDER_FALLBACK_RESULT_DIAG_END    = 0x0002D360;
constexpr uintptr_t RVA_PROVIDER_VALIDATE_IID_DIAG_END       = 0x00052740;
// Exact-build internal boolean helper called directly at provider RVAs
// 0x1613D and 0x1643A.  Its semantics are intentionally left unnamed until
// the clean stock/standalone return differential is observed.
constexpr uintptr_t RVA_PROVIDER_BRANCH_SELECTOR      = 0x0002CB78;
constexpr uintptr_t RVA_PROVIDER_BRANCH_SELECTOR_STATE= 0x00067D68;
constexpr uintptr_t RVA_PROVIDER_BRANCH_CALL_EXISTING = 0x0001613D;
constexpr uintptr_t RVA_PROVIDER_BRANCH_CALL_QUERYMISS= 0x0001643A;
constexpr uintptr_t RVA_PROVIDER_WINDOW_SERVICE_GUID  = 0x00053158;

// Exact provider IAT slots established by the matching PDB.  v0.3.31 uses
// these only to find/log existing callsites; it does not rewrite the IAT.
constexpr uintptr_t RVA_PROVIDER_IAT_CORE_QUERY       = 0x00050588;
constexpr uintptr_t RVA_PROVIDER_IAT_CORE_REGISTER    = 0x00050590;
constexpr uintptr_t RVA_PROVIDER_IAT_CORE_UNREGISTER  = 0x00050598;

// Bounded diagnostic range known from exact-build static RE to contain the
// interesting body of _GetForCurrentViewInternal.  This is a scan/dump bound,
// not a claimed function-size ABI.
constexpr uintptr_t RVA_PROVIDER_GET_CURRENT_DIAG_BEGIN = 0x00015AD0;
constexpr uintptr_t RVA_PROVIDER_GET_CURRENT_DIAG_END   = 0x00016AD0;

const GUID kLockApplicationHostWindowServiceGuid = {
    0x38EE31AD, 0xD94F, 0x4E7C,
    {0x81, 0xFA, 0x4F, 0x44, 0x36, 0x50, 0x62, 0x81}
};

// v0.3.28 exact twinapi.appcore.dll.
constexpr DWORD kTwinApiExpectedTimestamp   = 0xB42682F9;
constexpr DWORD kTwinApiExpectedSizeOfImage = 0x00239000;
constexpr DWORD kTwinApiExpectedPdbAge      = 1;
const GUID kTwinApiExpectedPdbGuid = {
    0x4792FCAD, 0x2811, 0xD58D,
    {0x66, 0x8D, 0xCD, 0x86, 0x12, 0x6C, 0xA1, 0x17}
};

constexpr WORD kOrdinalCoreRegisterWindowService   = 6;
constexpr WORD kOrdinalCoreQueryWindowService      = 7;
constexpr WORD kOrdinalCoreUnregisterWindowService = 9;
constexpr uintptr_t RVA_TWINAPI_CORE_REGISTER_WINDOW_SERVICE   = 0x000132A0;
constexpr uintptr_t RVA_TWINAPI_CORE_QUERY_WINDOW_SERVICE      = 0x00010B20;
constexpr uintptr_t RVA_TWINAPI_CORE_UNREGISTER_WINDOW_SERVICE = 0x00012120;

HMODULE g_module = nullptr;
HMODULE g_providerModule = nullptr;
HMODULE g_twinApiModule = nullptr;

std::atomic<unsigned long> g_viewChangedCalls{0};
std::atomic<unsigned long> g_viewChangingCalls{0};
std::atomic<unsigned long> g_updateImageCalls{0};
std::atomic<unsigned long> g_syncImageCalls{0};
std::atomic<unsigned long> g_unlockHelperCalls{0};
std::atomic<unsigned long> g_activationProbeSequence{0};
std::atomic<uintptr_t> g_baseLockScreenPageStateSelf{0};
std::atomic<unsigned long> g_getCurrentViewCalls{0};
std::atomic<uintptr_t> g_lastCurrentViewHost{~uintptr_t{0}};
std::atomic<unsigned long> g_ensureLockHostCalls{0};
std::atomic<unsigned long> g_ensurePrivateHostCalls{0};
std::atomic<uintptr_t> g_lastEnsureLockHostResult{~uintptr_t{0}};
std::atomic<uintptr_t> g_lastEnsurePrivateHostResult{~uintptr_t{0}};
std::atomic<bool> g_finalViewChangedDismissSeen{false};
std::atomic<bool> g_dismissEventSignaled{false};
std::atomic<bool> g_revealEventSignaled{false};
std::atomic<bool> g_presentationActive{false};
std::atomic<bool> g_mouseDismissTransition{false};
std::atomic<bool> g_bridgeEnabled{false};
std::atomic<bool> g_passivePolicyRevealSeen{false};
std::atomic<bool> g_stockRawThresholdKnown{false};
std::atomic<bool> g_stockRawThresholdAbove{false};
std::atomic<bool> g_passiveRecoveryAllowed{true};
std::atomic<bool> g_explicitPointerGestureActive{false};
std::atomic<bool> g_providerProbeInstallScheduled{false};
std::atomic<bool> g_providerProbeInstalled{false};
HANDLE g_providerProbeInstallThread = nullptr;
std::atomic<HANDLE> g_platformHostSymbolThread{nullptr};
std::atomic<unsigned long> g_providerQueryCalls{0};
std::atomic<unsigned long> g_providerRegisterCalls{0};
std::atomic<unsigned long> g_providerUnregisterCalls{0};
std::atomic<unsigned long> g_providerBranchSelectorCalls{0};
std::atomic<int> g_providerBranchSelectorLastResult{-1};
std::atomic<unsigned long> g_providerGetLockPlatformHostCalls{0};
std::atomic<unsigned long> g_providerGetLockAppHostCalls{0};
std::atomic<bool> g_platformHostSymbolResolutionQueued{false};

// Per-thread correlation only for naturally nested
// GetLockAppHost -> _GetLockPlatformHost calls.
thread_local bool g_providerInsideGetLockAppHost = false;
thread_local bool g_providerNestedPlatformSeen = false;
thread_local HRESULT g_providerNestedPlatformHr = E_UNEXPECTED;
thread_local void* g_providerNestedPlatformHost = nullptr;
thread_local void* g_providerNestedPlatformSlot18 = nullptr;

std::atomic<int> g_explicitPointerGestureState{0};
std::atomic<unsigned long long> g_explicitPointerPressedTick{0};
bool g_stockProbeLogging = true;

constexpr PCWSTR kIdleResetEventName =
    L"Local\\SoftLockCombinedLab-v0353-IdleReset";
constexpr PCWSTR kLockAppReadyEventName =
    L"Local\\SoftLockCombinedLab-v0353-LockAppReady";
constexpr PCWSTR kPresentationActiveEventName =
    L"Local\\SoftLockCombinedLab-v0353-PresentationActive";

enum class RevealMode : int {
    Immediate = 0,
    Threshold = 1,
    Never = 2,
};

std::atomic<RevealMode> g_precisionTouchpadReveal{RevealMode::Threshold};
std::atomic<RevealMode> g_mouseDragReveal{RevealMode::Immediate};
std::atomic<RevealMode> g_touchDragReveal{RevealMode::Immediate};
std::atomic<RevealMode> g_penDragReveal{RevealMode::Immediate};
std::atomic<RevealMode> g_otherPointerDragReveal{RevealMode::Immediate};
std::atomic<RevealMode> g_mouseClickReveal{RevealMode::Immediate};
std::atomic<int> g_revealThresholdPercent{65};
std::atomic<int> g_revealThresholdInsetDip{5};

bool g_logViewChanged = true;

constexpr uintptr_t RVA_REASON_ON_VIEW_CHANGED = 0x009C5220;
constexpr PCWSTR kDismissEventName =
    L"Local\\SoftLockCombinedLab-v0353-Dismiss";
constexpr PCWSTR kRevealEventName =
    L"Local\\SoftLockCombinedLab-v0353-Reveal";

ULONGLONG Tick() {
    return GetTickCount64();
}

uintptr_t LockAppRvaFromAddress(const void* address) {
    if (!g_module || !address) {
        return 0;
    }

    const uintptr_t base =
        reinterpret_cast<uintptr_t>(g_module);
    const uintptr_t value =
        reinterpret_cast<uintptr_t>(address);

    if (value < base ||
        value >= base + kExpectedSizeOfImage) {
        return 0;
    }

    return value - base;
}

const wchar_t* RevealModeName(RevealMode mode) {
    switch (mode) {
        case RevealMode::Immediate:
            return L"immediate";
        case RevealMode::Threshold:
            return L"threshold";
        case RevealMode::Never:
            return L"never";
    }
    return L"unknown";
}

RevealMode ReadRevealModeSetting(
    PCWSTR name,
    RevealMode windowsDefault)
{
    PCWSTR value = Wh_GetStringSetting(name);
    RevealMode mode = windowsDefault;

    if (value) {
        if (_wcsicmp(value, L"immediate") == 0) {
            mode = RevealMode::Immediate;
        } else if (_wcsicmp(value, L"threshold") == 0) {
            mode = RevealMode::Threshold;
        } else if (_wcsicmp(value, L"never") == 0) {
            mode = RevealMode::Never;
        } else {
            // "windows" and unknown values both fail safely to the
            // exact-build Windows profile supplied by the caller.
            mode = windowsDefault;
        }
    }

    Wh_FreeStringSetting(value);
    return mode;
}

void LoadRevealBehaviorSettings() {
    g_precisionTouchpadReveal.store(
        ReadRevealModeSetting(
            L"precisionTouchpadReveal",
            RevealMode::Threshold),
        std::memory_order_release);

    g_mouseDragReveal.store(
        ReadRevealModeSetting(
            L"mouseDragReveal",
            RevealMode::Immediate),
        std::memory_order_release);

    g_touchDragReveal.store(
        ReadRevealModeSetting(
            L"touchDragReveal",
            RevealMode::Immediate),
        std::memory_order_release);

    g_penDragReveal.store(
        ReadRevealModeSetting(
            L"penDragReveal",
            RevealMode::Immediate),
        std::memory_order_release);

    g_otherPointerDragReveal.store(
        ReadRevealModeSetting(
            L"otherPointerDragReveal",
            RevealMode::Immediate),
        std::memory_order_release);

    g_mouseClickReveal.store(
        ReadRevealModeSetting(
            L"mouseClickReveal",
            RevealMode::Immediate),
        std::memory_order_release);

    int percent = Wh_GetIntSetting(L"revealThresholdPercent");
    if (percent < 1) {
        percent = 1;
    } else if (percent > 100) {
        percent = 100;
    }
    g_revealThresholdPercent.store(
        percent, std::memory_order_release);

    int inset = Wh_GetIntSetting(L"revealThresholdInsetDip");
    if (inset < 0) {
        inset = 0;
    } else if (inset > 200) {
        inset = 200;
    }
    g_revealThresholdInsetDip.store(
        inset, std::memory_order_release);

    Wh_Log(
        L"[combined/lockapp/config] reveal modes: "
        L"ptp=%s mouseDrag=%s touchDrag=%s penDrag=%s "
        L"otherPointer=%s mouseClick=%s threshold=%d%% inset=%dDIP",
        RevealModeName(g_precisionTouchpadReveal.load()),
        RevealModeName(g_mouseDragReveal.load()),
        RevealModeName(g_touchDragReveal.load()),
        RevealModeName(g_penDragReveal.load()),
        RevealModeName(g_otherPointerDragReveal.load()),
        RevealModeName(g_mouseClickReveal.load()),
        percent,
        inset);
}

bool GuidEqual(const GUID& a, const GUID& b) {
    return std::memcmp(&a, &b, sizeof(GUID)) == 0;
}

bool ValidateModuleIdentity(HMODULE module) {
    if (!module) {
        return false;
    }

    const auto* base =
        reinterpret_cast<const BYTE*>(module);

    const auto* dos =
        reinterpret_cast<const IMAGE_DOS_HEADER*>(base);

    if (dos->e_magic != IMAGE_DOS_SIGNATURE) {
        Wh_Log(
            L"[combined/lockapp] invalid DOS header");
        return false;
    }

    const auto* nt =
        reinterpret_cast<const IMAGE_NT_HEADERS64*>(
            base + dos->e_lfanew);

    if (nt->Signature != IMAGE_NT_SIGNATURE ||
        nt->OptionalHeader.Magic !=
            IMAGE_NT_OPTIONAL_HDR64_MAGIC) {
        Wh_Log(
            L"[combined/lockapp] invalid PE header");
        return false;
    }

    const DWORD ts =
        nt->FileHeader.TimeDateStamp;

    const DWORD size =
        nt->OptionalHeader.SizeOfImage;

    Wh_Log(
        L"[combined/lockapp] PE identity "
        L"timestamp=0x%08X size=0x%08X",
        ts, size);

    if (ts != kExpectedTimestamp ||
        size != kExpectedSizeOfImage) {
        Wh_Log(
            L"[combined/lockapp] unsupported LockApp.exe build");
        return false;
    }

    const auto& dir =
        nt->OptionalHeader
            .DataDirectory[IMAGE_DIRECTORY_ENTRY_DEBUG];

    if (!dir.VirtualAddress ||
        dir.Size < sizeof(IMAGE_DEBUG_DIRECTORY)) {
        Wh_Log(
            L"[combined/lockapp] missing PE debug directory");
        return false;
    }

    const auto* entries =
        reinterpret_cast<const IMAGE_DEBUG_DIRECTORY*>(
            base + dir.VirtualAddress);

    const size_t count =
        dir.Size / sizeof(IMAGE_DEBUG_DIRECTORY);

    for (size_t i = 0; i < count; ++i) {
        const auto& entry = entries[i];

        if (entry.Type != IMAGE_DEBUG_TYPE_CODEVIEW ||
            !entry.AddressOfRawData ||
            entry.SizeOfData < 24) {
            continue;
        }

        const BYTE* cv =
            base + entry.AddressOfRawData;

        if (std::memcmp(cv, "RSDS", 4) != 0) {
            continue;
        }

        GUID guid{};
        std::memcpy(&guid, cv + 4, sizeof(guid));

        DWORD age = 0;
        std::memcpy(&age, cv + 20, sizeof(age));

        Wh_Log(
            L"[combined/lockapp] RSDS GUID="
            L"%08X-%04X-%04X-%02X%02X-"
            L"%02X%02X%02X%02X%02X%02X age=%lu",
            guid.Data1, guid.Data2, guid.Data3,
            guid.Data4[0], guid.Data4[1],
            guid.Data4[2], guid.Data4[3],
            guid.Data4[4], guid.Data4[5],
            guid.Data4[6], guid.Data4[7],
            age);

        if (!GuidEqual(guid, kExpectedPdbGuid) ||
            age != kExpectedPdbAge) {
            Wh_Log(
                L"[combined/lockapp] RSDS identity mismatch");
            return false;
        }

        return true;
    }

    Wh_Log(
        L"[combined/lockapp] RSDS record not found");

    return false;
}

bool ValidateAuxiliaryModuleIdentity(
    HMODULE module,
    DWORD expectedTimestamp,
    DWORD expectedSizeOfImage,
    const GUID& expectedPdbGuid,
    DWORD expectedPdbAge,
    PCWSTR label)
{
    if (!module) {
        Wh_Log(
            L"[stockprobe/provider] %s module is null",
            label);
        return false;
    }

    const auto* base =
        reinterpret_cast<const BYTE*>(module);
    const auto* dos =
        reinterpret_cast<const IMAGE_DOS_HEADER*>(base);

    if (dos->e_magic != IMAGE_DOS_SIGNATURE) {
        Wh_Log(
            L"[stockprobe/provider] %s invalid DOS header",
            label);
        return false;
    }

    const auto* nt =
        reinterpret_cast<const IMAGE_NT_HEADERS64*>(
            base + dos->e_lfanew);

    if (nt->Signature != IMAGE_NT_SIGNATURE ||
        nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC) {
        Wh_Log(
            L"[stockprobe/provider] %s invalid PE header",
            label);
        return false;
    }

    const DWORD ts = nt->FileHeader.TimeDateStamp;
    const DWORD size = nt->OptionalHeader.SizeOfImage;

    Wh_Log(
        L"[stockprobe/provider] %s identity "
        L"timestamp=0x%08X size=0x%08X",
        label, ts, size);

    if (ts != expectedTimestamp ||
        size != expectedSizeOfImage) {
        Wh_Log(
            L"[stockprobe/provider] FAIL CLOSED: "
            L"%s PE identity mismatch",
            label);
        return false;
    }

    const auto& dir =
        nt->OptionalHeader
            .DataDirectory[IMAGE_DIRECTORY_ENTRY_DEBUG];

    if (!dir.VirtualAddress ||
        dir.Size < sizeof(IMAGE_DEBUG_DIRECTORY)) {
        Wh_Log(
            L"[stockprobe/provider] FAIL CLOSED: "
            L"%s missing debug directory",
            label);
        return false;
    }

    const auto* entries =
        reinterpret_cast<const IMAGE_DEBUG_DIRECTORY*>(
            base + dir.VirtualAddress);
    const size_t count =
        dir.Size / sizeof(IMAGE_DEBUG_DIRECTORY);

    for (size_t i = 0; i < count; ++i) {
        const auto& entry = entries[i];

        if (entry.Type != IMAGE_DEBUG_TYPE_CODEVIEW ||
            !entry.AddressOfRawData ||
            entry.SizeOfData < 24) {
            continue;
        }

        const BYTE* cv =
            base + entry.AddressOfRawData;

        if (std::memcmp(cv, "RSDS", 4) != 0) {
            continue;
        }

        GUID guid{};
        std::memcpy(&guid, cv + 4, sizeof(guid));

        DWORD age = 0;
        std::memcpy(&age, cv + 20, sizeof(age));

        Wh_Log(
            L"[stockprobe/provider] %s RSDS "
            L"%08X-%04X-%04X-%02X%02X-"
            L"%02X%02X%02X%02X%02X%02X age=%lu",
            label,
            guid.Data1, guid.Data2, guid.Data3,
            guid.Data4[0], guid.Data4[1],
            guid.Data4[2], guid.Data4[3],
            guid.Data4[4], guid.Data4[5],
            guid.Data4[6], guid.Data4[7],
            age);

        if (!GuidEqual(guid, expectedPdbGuid) ||
            age != expectedPdbAge) {
            Wh_Log(
                L"[stockprobe/provider] FAIL CLOSED: "
                L"%s RSDS identity mismatch",
                label);
            return false;
        }

        return true;
    }

    Wh_Log(
        L"[stockprobe/provider] FAIL CLOSED: "
        L"%s RSDS record not found",
        label);
    return false;
}

using SyncImage_t =
    void (__fastcall*)(void* self, int options);

using UpdateImage_t =
    void (__fastcall*)(
        void* self,
        void* randomAccessStream,
        bool flag);

using OnViewChanged_t =
    void (__fastcall*)(
        void* self,
        void* sender,
        void* args);

using OnViewChanging_t =
    void (__fastcall*)(
        void* self,
        void* sender,
        void* args);

using FinalViewGet_t =
    void* (__fastcall*)(void* args);

using VerticalOffsetGet_t =
    double (__fastcall*)(void* view);

using WinRtRelease_t =
    ULONG (__fastcall*)(void* object);

using MouseDismiss_t =
    void (__fastcall*)(void* self);

using PointerEventHandler_t =
    void (__fastcall*)(void* self, void* sender, void* args);

using UnlockHelper_t =
    void (__fastcall*)(
        void* self,
        const char* reason,
        bool flag);

using OnUnlocking_t =
    void (__fastcall*)(
        void* self,
        void* lockApplicationHost,
        void* eventArgs);

using CreateLockScreenInfo_t =
    void* (__fastcall*)();

using WallpaperSourceTask_t =
    void* (__fastcall*)(void* closure);

using WallpaperContinuation_t =
    void (__fastcall*)(void* closure, void* stream);

using OnLockScreenImageChanged_t =
    void (__fastcall*)(
        void* self,
        void* lockScreenInfo,
        void* args);

using AppOnActivated_t =
    void (__fastcall*)(void* self, void* activatedEventArgs);
using AppOnLaunched_t =
    void (__fastcall*)(void* self, void* launchActivatedEventArgs);
using AppActivate_t =
    void (__fastcall*)(void* self, void* activatedEventArgs);
using AppExecuteInitialActivationTasks_t =
    void (__fastcall*)(void* self);
using SetIsLockScreenActivated_t =
    void (__fastcall*)(void* self, bool value);
using SetLockInstanceType_t =
    void (__fastcall*)(void* self, int value);
using EnsureLockApplicationHost_t =
    uintptr_t (__fastcall*)(void* self);
using LockApplicationHostGetForCurrentView_t =
    void* (__fastcall*)();
using GetPrivateLockScreenInfo_t =
    void* (__fastcall*)(void* publicLockScreenInfo);
using EnsurePrivateLockApplicationHost_t =
    uintptr_t (__fastcall*)(void* self);
using GetPrivateLockApplicationHost_t =
    void* (__fastcall*)(void* publicLockApplicationHost);
using RegisterRemoteEventHandlers_t =
    uintptr_t (__fastcall*)(void* self);
using OnBioFeedbackStateChanged_t =
    void (__fastcall*)(void* self, void* sender, void* args);
using MediaOverlayCtor_t =
    void* (__fastcall*)(
        void* self,
        void* mainPage,
        void* lockScreenInfoPrivate,
        void* lockApplicationHostPrivate);
using MediaViewModelCtor_t =
    void* (__fastcall*)(void* self);
using MediaOverlayVisibleGet_t =
    bool (__fastcall*)(void* self);
using MediaCurrentSessionGet_t =
    void* (__fastcall*)(void* self);

// Windows.ApplicationModel.LockScreen.dll exact provider ABIs.
using ProviderGetCurrentInternal_t =
    HRESULT (__fastcall*)(void* self, void** outHost);
using ProviderFastCheck_t =
    bool (__fastcall*)(void* self);
using ProviderEnsurePrivateBrokerStatics_t =
    HRESULT (__fastcall*)(void* self, void** outBrokerStatics);
using ProviderGetCoreWindowHandle_t =
    HRESULT (__fastcall*)(HWND* outHwnd);
using ProviderCreateLockApplicationHost_t =
    HRESULT (__fastcall*)(void* self, void** outHost);
using ProviderValidateCaller_t =
    HRESULT (__fastcall*)(void* self, unsigned char* valid);
// Both PlatformInterop helpers receive a pointer-sized smart-pointer storage
// location in RCX, clear it on entry, and transfer the returned COM interface
// into that storage on success.
using ProviderGetLockPlatformHost_t =
    HRESULT (__fastcall*)(void** outPlatformHost);
using ProviderGetLockAppHost_t =
    HRESULT (__fastcall*)(void** outLockAppHost);
// Raw exact-build ABI inferred from both direct callsites: only RCX is
// explicitly prepared and the immediate consumer tests AL.  Keep both the
// argument and semantic name intentionally opaque.
using ProviderBranchSelector_t =
    bool (__fastcall*)(void* rawArg0);

// twinapi.appcore.dll ordinals 7/6/9 as proven by exact call sites/PDB.
using CoreQueryWindowService_t =
    HRESULT (__fastcall*)(
        HWND hwnd,
        const GUID* serviceGuid,
        const GUID* iid,
        void** outObject);
using CoreRegisterWindowService_t =
    HRESULT (__fastcall*)(
        HWND hwnd,
        const GUID* serviceGuid,
        void* serviceObject);
using CoreUnregisterWindowService_t =
    HRESULT (__fastcall*)(
        HWND hwnd,
        const GUID* serviceGuid);

SyncImage_t      g_syncImageOriginal = nullptr;
SyncImage_t      g_syncImageMainOriginal = nullptr;
UpdateImage_t    g_updateImageOriginal = nullptr;
OnViewChanged_t  g_onViewChangedOriginal = nullptr;
OnViewChanging_t g_onViewChangingOriginal = nullptr;
FinalViewGet_t g_finalViewGet = nullptr;
VerticalOffsetGet_t g_verticalOffsetGet = nullptr;
MouseDismiss_t   g_mouseDismissOriginal = nullptr;
PointerEventHandler_t g_pointerPressedOriginal = nullptr;
PointerEventHandler_t g_pointerCaptureLostOriginal = nullptr;
PointerEventHandler_t g_pointerLostOriginal = nullptr;
PointerEventHandler_t g_pointerReleasedOriginal = nullptr;
UnlockHelper_t   g_unlockHelperOriginal = nullptr;
OnUnlocking_t    g_onUnlockingOriginal = nullptr;
CreateLockScreenInfo_t g_createLockScreenInfoOriginal = nullptr;
WallpaperSourceTask_t g_wallpaperSourceTaskOriginal = nullptr;
WallpaperContinuation_t g_wallpaperContinuationOriginal = nullptr;
OnLockScreenImageChanged_t g_onImageChangedOriginal = nullptr;
AppOnActivated_t g_appOnActivatedOriginal = nullptr;
AppOnLaunched_t g_appOnLaunchedOriginal = nullptr;
AppActivate_t g_appActivateOriginal = nullptr;
AppExecuteInitialActivationTasks_t
    g_appExecuteInitialActivationTasksOriginal = nullptr;
SetIsLockScreenActivated_t
    g_setIsLockScreenActivatedOriginal = nullptr;
SetLockInstanceType_t
    g_setLockInstanceTypeOriginal = nullptr;
EnsureLockApplicationHost_t
    g_ensureLockApplicationHostOriginal = nullptr;
LockApplicationHostGetForCurrentView_t
    g_lockApplicationHostGetForCurrentViewOriginal = nullptr;
GetPrivateLockScreenInfo_t
    g_getPrivateLockScreenInfoOriginal = nullptr;
EnsurePrivateLockApplicationHost_t
    g_ensurePrivateLockApplicationHostOriginal = nullptr;
GetPrivateLockApplicationHost_t
    g_getPrivateLockApplicationHostOriginal = nullptr;
RegisterRemoteEventHandlers_t
    g_registerRemoteEventHandlersOriginal = nullptr;
OnBioFeedbackStateChanged_t
    g_onBioFeedbackStateChangedOriginal = nullptr;
MediaOverlayCtor_t
    g_mediaLegacyOverlayCtorOriginal = nullptr;
MediaViewModelCtor_t
    g_mediaLegacyViewModelCtorOriginal = nullptr;
MediaOverlayCtor_t
    g_mediaOverlayCtorOriginal = nullptr;
MediaViewModelCtor_t
    g_mediaViewModelCtorOriginal = nullptr;
MediaOverlayVisibleGet_t
    g_mediaOverlayVisibleGetOriginal = nullptr;
MediaCurrentSessionGet_t
    g_mediaCurrentSessionGetOriginal = nullptr;

ProviderGetCurrentInternal_t
    g_providerGetCurrentInternalOriginal = nullptr;
ProviderFastCheck_t
    g_providerFastCheckOriginal = nullptr;
ProviderEnsurePrivateBrokerStatics_t
    g_providerEnsurePrivateBrokerStaticsOriginal = nullptr;
ProviderGetCoreWindowHandle_t
    g_providerGetCoreWindowHandleOriginal = nullptr;
ProviderCreateLockApplicationHost_t
    g_providerCreateLockApplicationHostOriginal = nullptr;
ProviderValidateCaller_t
    g_providerValidateCallerOriginal = nullptr;
ProviderGetLockPlatformHost_t
    g_providerGetLockPlatformHostOriginal = nullptr;
ProviderGetLockAppHost_t
    g_providerGetLockAppHostOriginal = nullptr;
ProviderBranchSelector_t
    g_providerBranchSelectorOriginal = nullptr;
CoreQueryWindowService_t
    g_coreQueryWindowServiceOriginal = nullptr;
CoreRegisterWindowService_t
    g_coreRegisterWindowServiceOriginal = nullptr;
CoreUnregisterWindowService_t
    g_coreUnregisterWindowServiceOriginal = nullptr;

// Forward declaration: GetPrivateLockScreenInfo_Hook schedules this before the
// implementation appears later in the provider-probe section.
void ScheduleProviderProbeInstall();

void __fastcall SyncImage_Hook(
    void* self,
    int options)
{
    const auto n =
        g_syncImageCalls.fetch_add(
            1, std::memory_order_relaxed) + 1;

    Wh_Log(
        L"[combined/lockapp] t=%llu tid=%lu "
        L"MainPage::_SyncLockScreenImage #%lu "
        L"this=%p options=%d (0x%08X)",
        Tick(), GetCurrentThreadId(), n,
        self,
        options,
        static_cast<unsigned int>(options));

    g_syncImageOriginal(self, options);
}

void __fastcall SyncImageMain_Hook(
    void* self,
    int options)
{
    if ((options & 0x8) != 0) {
        const bool bridgeEnabled =
            g_bridgeEnabled.load(std::memory_order_acquire);

        g_finalViewChangedDismissSeen.store(
            false, std::memory_order_release);
        g_dismissEventSignaled.store(
            false, std::memory_order_release);
        g_revealEventSignaled.store(
            false, std::memory_order_release);
        g_passivePolicyRevealSeen.store(
            false, std::memory_order_release);
        g_presentationActive.store(
            bridgeEnabled, std::memory_order_release);
        g_mouseDismissTransition.store(
            false, std::memory_order_release);
        g_stockRawThresholdKnown.store(
            false, std::memory_order_release);
        g_explicitPointerGestureActive.store(
            false, std::memory_order_release);
        g_explicitPointerGestureState.store(
            0, std::memory_order_release);
        g_explicitPointerPressedTick.store(
            0, std::memory_order_release);
        g_passiveRecoveryAllowed.store(
            bridgeEnabled, std::memory_order_release);
        g_viewChangingCalls.store(
            0, std::memory_order_release);

        Wh_Log(
            L"[combined/lockapp] options=8 sync; bridgeEnabled=%u "
            L"presentationActive=%u; reset observer one-shots",
            bridgeEnabled ? 1u : 0u,
            bridgeEnabled ? 1u : 0u);
    }

    Wh_Log(
        L"[combined/lockapp] t=%llu tid=%lu "
        L"ENTER MainPage::_SyncLockScreenImage_MainThread "
        L"this=%p options=%d (0x%08X)",
        Tick(), GetCurrentThreadId(),
        self,
        options,
        static_cast<unsigned int>(options));

    g_syncImageMainOriginal(self, options);

    Wh_Log(
        L"[combined/lockapp] t=%llu tid=%lu "
        L"LEAVE MainPage::_SyncLockScreenImage_MainThread",
        Tick(), GetCurrentThreadId());
}

void __fastcall UpdateImage_Hook(
    void* self,
    void* randomAccessStream,
    bool flag)
{
    const auto n =
        g_updateImageCalls.fetch_add(
            1, std::memory_order_relaxed) + 1;

    Wh_Log(
        L"[combined/lockapp] t=%llu tid=%lu "
        L"ENTER MainPage::_UpdateLockScreenImage #%lu "
        L"this=%p stream=%p streamIsNull=%u flag=%u",
        Tick(), GetCurrentThreadId(), n,
        self,
        randomAccessStream,
        randomAccessStream ? 0u : 1u,
        flag ? 1u : 0u);

    g_updateImageOriginal(
        self, randomAccessStream, flag);

    Wh_Log(
        L"[combined/lockapp] t=%llu tid=%lu "
        L"LEAVE MainPage::_UpdateLockScreenImage #%lu",
        Tick(), GetCurrentThreadId(), n);
}

ULONG ReleaseWinRtInterface(void* object) {
    if (!object) {
        return 0;
    }

    void*** const objectAsVtable =
        reinterpret_cast<void***>(object);

    if (!objectAsVtable || !*objectAsVtable) {
        return 0;
    }

    auto release =
        reinterpret_cast<WinRtRelease_t>((*objectAsVtable)[2]);

    return release ? release(object) : 0;
}

bool SignalLocalPresentationEvent(
    PCWSTR eventName,
    PCWSTR label)
{
    HANDLE eventHandle =
        OpenEventW(
            EVENT_MODIFY_STATE,
            FALSE,
            eventName);

    if (!eventHandle) {
        Wh_Log(
            L"[combined/lockapp/live-threshold] "
            L"OpenEvent(%s) failed err=%lu",
            label,
            GetLastError());
        return false;
    }

    const BOOL ok = SetEvent(eventHandle);
    const DWORD error = ok ? ERROR_SUCCESS : GetLastError();

    CloseHandle(eventHandle);

    if (!ok) {
        Wh_Log(
            L"[combined/lockapp/live-threshold] "
            L"SetEvent(%s) failed err=%lu",
            label,
            error);
        return false;
    }

    return true;
}

void SignalRevealEventFromLockApp(
    double finalOffset,
    double threshold,
    float nativeMetric)
{
    if (!SignalLocalPresentationEvent(
            kRevealEventName,
            L"reveal")) {
        return;
    }

    g_revealEventSignaled.store(
        true, std::memory_order_release);

    Wh_Log(
        L"[combined/lockapp/live-threshold] "
        L"CONFIGURED REVEAL TRIGGER: "
        L"metric=%.3f threshold=%.3f finalOffset=%.3f; "
        L"signaled state-preserving reveal bridge",
        static_cast<double>(nativeMetric),
        threshold,
        finalOffset);
}

bool SignalLockAppReadyEvent(PCWSTR reason) {
    HANDLE eventHandle =
        OpenEventW(
            EVENT_MODIFY_STATE,
            FALSE,
            kLockAppReadyEventName);

    if (!eventHandle) {
        return false;
    }

    const BOOL ok = SetEvent(eventHandle);
    CloseHandle(eventHandle);

    if (ok) {
        Wh_Log(
            L"[combined/lockapp/stage19] signaled LockAppReady "
            L"reason=%s",
            reason ? reason : L"unknown");
    }

    return ok != FALSE;
}

bool SyncPresentationActiveFromExplorer(PCWSTR reason) {
    if (!g_bridgeEnabled.load(std::memory_order_acquire)) {
        return false;
    }

    HANDLE eventHandle =
        OpenEventW(
            SYNCHRONIZE,
            FALSE,
            kPresentationActiveEventName);

    if (!eventHandle) {
        return false;
    }

    const DWORD wait =
        WaitForSingleObject(eventHandle, 0);

    CloseHandle(eventHandle);

    if (wait != WAIT_OBJECT_0) {
        return false;
    }

    const bool wasActive =
        g_presentationActive.exchange(
            true, std::memory_order_acq_rel);

    if (!wasActive) {
        g_finalViewChangedDismissSeen.store(false, std::memory_order_release);
        g_dismissEventSignaled.store(false, std::memory_order_release);
        g_revealEventSignaled.store(false, std::memory_order_release);
        g_passivePolicyRevealSeen.store(false, std::memory_order_release);
        g_mouseDismissTransition.store(false, std::memory_order_release);
        g_stockRawThresholdKnown.store(false, std::memory_order_release);
        g_explicitPointerGestureActive.store(false, std::memory_order_release);
        g_explicitPointerGestureState.store(0, std::memory_order_release);
        g_explicitPointerPressedTick.store(0, std::memory_order_release);
        g_passiveRecoveryAllowed.store(true, std::memory_order_release);

        Wh_Log(
            L"[combined/lockapp/stage19] ACTIVE PRESENTATION "
            L"RECOVERED from Explorer latch reason=%s",
            reason ? reason : L"unknown");
    }

    return true;
}

void ResetPresentationActiveEventFromLockApp() {
    HANDLE eventHandle =
        OpenEventW(
            EVENT_MODIFY_STATE,
            FALSE,
            kPresentationActiveEventName);

    if (!eventHandle) {
        return;
    }

    ResetEvent(eventHandle);
    CloseHandle(eventHandle);

    Wh_Log(
        L"[combined/lockapp/stage19] final dismissal reset "
        L"Explorer PresentationActive latch");
}

bool ConsumeStandaloneIdleResetIfSignaled() {
    if (!g_bridgeEnabled.load(std::memory_order_acquire)) {
        return false;
    }

    HANDLE eventHandle =
        OpenEventW(
            SYNCHRONIZE | EVENT_MODIFY_STATE,
            FALSE,
            kIdleResetEventName);

    if (!eventHandle) {
        return false;
    }

    const DWORD wait =
        WaitForSingleObject(eventHandle, 0);

    if (wait != WAIT_OBJECT_0) {
        CloseHandle(eventHandle);
        return false;
    }

    ResetEvent(eventHandle);
    CloseHandle(eventHandle);

    g_revealEventSignaled.store(
        false, std::memory_order_release);
    g_passivePolicyRevealSeen.store(
        false, std::memory_order_release);
    g_mouseDismissTransition.store(
        false, std::memory_order_release);
    g_stockRawThresholdKnown.store(
        false, std::memory_order_release);
    g_explicitPointerGestureActive.store(
        false, std::memory_order_release);
    g_explicitPointerGestureState.store(
        0, std::memory_order_release);
    g_explicitPointerPressedTick.store(
        0, std::memory_order_release);

    Wh_Log(
        L"[combined/lockapp/stage18] consumed standalone "
        L"idle-reset lifecycle event; reveal one-shot rearmed");

    return true;
}

void SignalImmediateRevealFromLockApp(
    PCWSTR inputClass,
    PCWSTR reason)
{
    if (!g_bridgeEnabled.load(std::memory_order_acquire) ||
        !g_presentationActive.load(std::memory_order_acquire) ||
        g_revealEventSignaled.load(std::memory_order_acquire)) {
        return;
    }

    if (!SignalLocalPresentationEvent(
            kRevealEventName,
            L"reveal")) {
        return;
    }

    g_revealEventSignaled.store(
        true, std::memory_order_release);

    Wh_Log(
        L"[combined/lockapp/stage18] IMMEDIATE CONFIGURED REVEAL: "
        L"class=%s reason=%s; signaled state-preserving reveal bridge",
        inputClass,
        reason);
}

bool PointerPressUsesImmediateReveal(
    int explicitState,
    PCWSTR* outClass)
{
    if (!outClass) {
        return false;
    }

    *outClass = L"unknown";

    switch (explicitState) {
        case 1: {
            *outClass = L"mouse-pointer-start";

            const RevealMode mouseDrag =
                g_mouseDragReveal.load(
                    std::memory_order_acquire);
            const RevealMode mouseClick =
                g_mouseClickReveal.load(
                    std::memory_order_acquire);

            // At button-down we cannot yet know click vs drag. Windows default
            // is Immediate for BOTH, so stock behavior can be matched exactly.
            // If a user deliberately configures them differently, defer until
            // _OnViewChanging (drag) or _MouseDismiss (click) disambiguates.
            return mouseDrag == RevealMode::Immediate &&
                   mouseClick == RevealMode::Immediate;
        }

        case 2:
            *outClass = L"touch-drag";
            return g_touchDragReveal.load(
                       std::memory_order_acquire) ==
                   RevealMode::Immediate;

        case 4:
            *outClass = L"pen-drag";
            return g_penDragReveal.load(
                       std::memory_order_acquire) ==
                   RevealMode::Immediate;

        case 5:
            *outClass = L"other-pointer-drag";
            return g_otherPointerDragReveal.load(
                       std::memory_order_acquire) ==
                   RevealMode::Immediate;
    }

    return false;
}

void __fastcall PointerPressed_Hook(
    void* self,
    void* sender,
    void* args)
{
    SyncPresentationActiveFromExplorer(L"PointerPressed");
    ConsumeStandaloneIdleResetIfSignaled();

    int before = 0;
    if (self) {
        before =
            *reinterpret_cast<const int*>(
                reinterpret_cast<const BYTE*>(self) + 0x6BC);
    }

    g_pointerPressedOriginal(self, sender, args);

    int after = 0;
    if (self) {
        after =
            *reinterpret_cast<const int*>(
                reinterpret_cast<const BYTE*>(self) + 0x6BC);
    }

    const bool explicitType =
        after == 1 || after == 2 ||
        after == 4 || after == 5;

    g_explicitPointerGestureState.store(
        explicitType ? after : 0,
        std::memory_order_release);
    g_explicitPointerGestureActive.store(
        explicitType,
        std::memory_order_release);
    g_explicitPointerPressedTick.store(
        static_cast<unsigned long long>(Tick()),
        std::memory_order_release);

    if (g_stockProbeLogging) {
        Wh_Log(
            L"[stockprobe/lockapp] POINTER PRESSED "
            L"t=%llu tid=%lu this=%p state6BC %d->%d "
            L"explicit=%u",
            Tick(),
            GetCurrentThreadId(),
            self,
            before,
            after,
            explicitType ? 1u : 0u);
    }

    if (explicitType) {
        PCWSTR immediateClass = nullptr;

        if (PointerPressUsesImmediateReveal(
                after,
                &immediateClass)) {
            // Signal only AFTER Microsoft's PointerPressed handler returned.
            SignalImmediateRevealFromLockApp(
                immediateClass,
                L"pointer-pressed");
        }
    }
}

void ClearExplicitPointerGesture(
    PCWSTR reason,
    void* self)
{
    const bool wasActive =
        g_explicitPointerGestureActive.exchange(
            false, std::memory_order_acq_rel);

    const int previous =
        g_explicitPointerGestureState.exchange(
            0, std::memory_order_acq_rel);

    g_explicitPointerPressedTick.store(
        0, std::memory_order_release);

    if (g_stockProbeLogging && (wasActive || previous != 0)) {
        Wh_Log(
            L"[stockprobe/lockapp] POINTER GESTURE END "
            L"reason=%s t=%llu tid=%lu this=%p "
            L"explicitState=%d",
            reason,
            Tick(),
            GetCurrentThreadId(),
            self,
            previous);
    }
}

void __fastcall PointerCaptureLost_Hook(
    void* self,
    void* sender,
    void* args)
{
    g_pointerCaptureLostOriginal(self, sender, args);

    if (g_stockProbeLogging) {
        Wh_Log(
            L"[stockprobe/lockapp] POINTER CAPTURE LOST "
            L"t=%llu tid=%lu this=%p; explicit latch retained "
            L"until release/lost/new presentation/final dismissal",
            Tick(),
            GetCurrentThreadId(),
            self);
    }
}

void __fastcall PointerLost_Hook(
    void* self,
    void* sender,
    void* args)
{
    g_pointerLostOriginal(self, sender, args);
    ClearExplicitPointerGesture(L"pointer-lost", self);
}

void __fastcall PointerReleased_Hook(
    void* self,
    void* sender,
    void* args)
{
    g_pointerReleasedOriginal(self, sender, args);
    ClearExplicitPointerGesture(L"released", self);
}

void __fastcall OnViewChanging_Hook(
    void* self,
    void* sender,
    void* args)
{
    SyncPresentationActiveFromExplorer(L"_OnViewChanging");
    ConsumeStandaloneIdleResetIfSignaled();

    const auto n =
        g_viewChangingCalls.fetch_add(
            1, std::memory_order_relaxed) + 1;

    bool shouldReveal = false;
    bool rawThresholdCross = false;
    bool movementStarted = false;
    bool presentationActive =
        g_presentationActive.load(
            std::memory_order_acquire);
    bool mouseDismissTransition =
        g_mouseDismissTransition.load(
            std::memory_order_acquire);
    bool explicitPointerActive =
        g_explicitPointerGestureActive.load(
            std::memory_order_acquire);
    int explicitPointerState =
        g_explicitPointerGestureState.load(
            std::memory_order_acquire);

    unsigned int gate5C8 = 0;
    int state6BC = 0;
    float nativeMetric = 0.0f;
    double threshold = 0.0;
    double stockNativeThreshold = 0.0;
    double finalOffset = 0.0;
    RevealMode mode = RevealMode::Never;
    PCWSTR inputClass = L"unknown";

    if (self && args &&
        g_finalViewGet &&
        g_verticalOffsetGet) {
        const BYTE* const page =
            reinterpret_cast<const BYTE*>(self);

        nativeMetric =
            *reinterpret_cast<const float*>(page + 0x5C4);
        gate5C8 =
            *reinterpret_cast<const BYTE*>(page + 0x5C8);
        state6BC =
            *reinterpret_cast<const int*>(page + 0x6BC);

        const int percent =
            g_revealThresholdPercent.load(
                std::memory_order_acquire);
        const int insetDip =
            g_revealThresholdInsetDip.load(
                std::memory_order_acquire);

        const double usableMetric =
            nativeMetric > static_cast<float>(insetDip)
                ? static_cast<double>(nativeMetric) -
                    static_cast<double>(insetDip)
                : 0.0;

        threshold =
            usableMetric *
            static_cast<double>(percent) /
            100.0;

        const double stockUsableMetric =
            nativeMetric > 5.0f
                ? static_cast<double>(nativeMetric) - 5.0
                : 0.0;
        stockNativeThreshold =
            stockUsableMetric * 0.65;

        void* finalView = g_finalViewGet(args);

        if (finalView) {
            finalOffset =
                g_verticalOffsetGet(finalView);

            ReleaseWinRtInterface(finalView);

            movementStarted = finalOffset > 0.0;
            rawThresholdCross =
                finalOffset > threshold;

            // v0.3.16 no longer trusts MainPage+0x6BC by itself: the field
            // can survive from an older explicit pointer interaction. A mouse,
            // touch, pen, or other explicit drag is classified only while the
            // genuine LockApp PointerPressed -> Released/Lost bracket is live.
            //
            // _MouseDismiss remains its own programmatic click transition.
            if (mouseDismissTransition) {
                inputClass = L"mouse-click-dismiss";
                mode =
                    g_mouseClickReveal.load(
                        std::memory_order_acquire);
            } else if (explicitPointerActive) {
                switch (explicitPointerState) {
                    case 1:
                        inputClass = L"mouse-drag";
                        mode =
                            g_mouseDragReveal.load(
                                std::memory_order_acquire);
                        break;

                    case 2:
                        inputClass = L"touch-drag";
                        mode =
                            g_touchDragReveal.load(
                                std::memory_order_acquire);
                        break;

                    case 4:
                        inputClass = L"pen-drag";
                        mode =
                            g_penDragReveal.load(
                                std::memory_order_acquire);
                        break;

                    case 5:
                        inputClass = L"other-pointer-drag";
                        mode =
                            g_otherPointerDragReveal.load(
                                std::memory_order_acquire);
                        break;

                    default:
                        inputClass = L"explicit-pointer-unknown";
                        mode = RevealMode::Never;
                        break;
                }
            } else {
                inputClass = L"precision-touchpad/direct";
                mode =
                    g_precisionTouchpadReveal.load(
                        std::memory_order_acquire);
            }

            const bool bridgeEnabled =
                g_bridgeEnabled.load(
                    std::memory_order_acquire);

            if (!presentationActive &&
                movementStarted &&
                g_passiveRecoveryAllowed.load(
                    std::memory_order_acquire)) {
                if (bridgeEnabled) {
                    if (SyncPresentationActiveFromExplorer(
                            L"_OnViewChanging movement")) {
                        presentationActive =
                            g_presentationActive.load(
                                std::memory_order_acquire);
                    }
                } else {
                    g_presentationActive.store(
                        true, std::memory_order_release);
                    presentationActive = true;

                    if (g_stockProbeLogging) {
                        Wh_Log(
                            L"[stockprobe/lockapp] PASSIVE LIFECYCLE "
                            L"RECOVERY t=%llu tid=%lu: first movement "
                            L"after observer load; presentationActive=1",
                            Tick(),
                            GetCurrentThreadId());
                    }
                }
            }

            if (!bridgeEnabled && g_stockProbeLogging) {
                const bool stockAbove =
                    finalOffset > stockNativeThreshold;

                const bool hadBaseline =
                    g_stockRawThresholdKnown.exchange(
                        true, std::memory_order_acq_rel);

                if (!hadBaseline) {
                    g_stockRawThresholdAbove.store(
                        stockAbove, std::memory_order_release);

                    Wh_Log(
                        L"[stockprobe/lockapp] RAW NATIVE THRESHOLD BASELINE "
                        L"t=%llu tid=%lu above=%u offset=%.3f "
                        L"threshold=%.3f rawState6BC=%d "
                        L"explicitActive=%u explicitState=%d "
                        L"mouseDismiss=%u",
                        Tick(),
                        GetCurrentThreadId(),
                        stockAbove ? 1u : 0u,
                        finalOffset,
                        stockNativeThreshold,
                        state6BC,
                        explicitPointerActive ? 1u : 0u,
                        explicitPointerState,
                        mouseDismissTransition ? 1u : 0u);
                } else {
                    const bool wasAbove =
                        g_stockRawThresholdAbove.exchange(
                            stockAbove, std::memory_order_acq_rel);

                    if (stockAbove != wasAbove) {
                        Wh_Log(
                            L"[stockprobe/lockapp] RAW NATIVE THRESHOLD %s "
                            L"t=%llu tid=%lu offset=%.3f threshold=%.3f "
                            L"rawState6BC=%d explicitActive=%u "
                            L"explicitState=%d class=%s mouseDismiss=%u",
                            stockAbove ? L"UP" : L"DOWN",
                            Tick(),
                            GetCurrentThreadId(),
                            finalOffset,
                            stockNativeThreshold,
                            state6BC,
                            explicitPointerActive ? 1u : 0u,
                            explicitPointerState,
                            inputClass,
                            mouseDismissTransition ? 1u : 0u);
                    }
                }
            }

            const bool alreadyRevealed =
                bridgeEnabled
                    ? g_revealEventSignaled.load(
                          std::memory_order_acquire)
                    : g_passivePolicyRevealSeen.load(
                          std::memory_order_acquire);

            bool modeTrigger = false;

            switch (mode) {
                case RevealMode::Immediate:
                    modeTrigger = movementStarted;
                    break;

                case RevealMode::Threshold:
                    modeTrigger = rawThresholdCross;
                    break;

                case RevealMode::Never:
                    modeTrigger = false;
                    break;
            }

            shouldReveal =
                presentationActive &&
                !alreadyRevealed &&
                modeTrigger;
        }
    }

    if (g_logViewChanged &&
        (n <= 32 || shouldReveal)) {
        Wh_Log(
            L"[combined/lockapp/reveal] "
            L"t=%llu tid=%lu _OnViewChanging #%lu "
            L"class=%s mode=%s active=%u "
            L"state6BC=%d explicitActive=%u explicitState=%d "
            L"gate5C8=%u metric=%.3f "
            L"threshold=%.3f sampledOffset=%.3f "
            L"moving=%u thresholdCross=%u reveal=%u",
            Tick(),
            GetCurrentThreadId(),
            n,
            inputClass,
            RevealModeName(mode),
            presentationActive ? 1u : 0u,
            state6BC,
            explicitPointerActive ? 1u : 0u,
            explicitPointerState,
            gate5C8,
            static_cast<double>(nativeMetric),
            threshold,
            finalOffset,
            movementStarted ? 1u : 0u,
            rawThresholdCross ? 1u : 0u,
            shouldReveal ? 1u : 0u);
    }

    g_onViewChangingOriginal(self, sender, args);

    // Never modify visuals inline in LockApp. With runTest=false this is a
    // pure stock probe: record the configured-policy point but do not open
    // or signal any named bridge event.
    if (shouldReveal) {
        if (g_bridgeEnabled.load(std::memory_order_acquire)) {
            SignalRevealEventFromLockApp(
                finalOffset,
                threshold,
                nativeMetric);
        } else if (!g_passivePolicyRevealSeen.exchange(
                       true, std::memory_order_acq_rel)) {
            Wh_Log(
                L"[stockprobe/lockapp] configured-policy reveal point "
                L"observed only; bridge disabled because runTest=false "
                L"class=%s mode=%s offset=%.3f threshold=%.3f",
                inputClass,
                RevealModeName(mode),
                finalOffset,
                threshold);
        }
    }
}

void __fastcall OnViewChanged_Hook(
    void* self,
    void* sender,
    void* args)
{
    const auto n =
        g_viewChangedCalls.fetch_add(
            1, std::memory_order_relaxed) + 1;

    if (g_logViewChanged && n <= 64) {
        Wh_Log(
            L"[combined/lockapp] t=%llu tid=%lu "
            L"MainPage::_OnViewChanged #%lu "
            L"this=%p sender=%p args=%p",
            Tick(), GetCurrentThreadId(), n,
            self, sender, args);
    } else if (g_logViewChanged && n == 65) {
        Wh_Log(
            L"[combined/lockapp] MainPage::_OnViewChanged "
            L"logging capped at 64 calls");
    }

    g_onViewChangedOriginal(self, sender, args);

    // _UnlockHelper("_OnViewChanged", true) is called from the final
    // completion pass of this exact-build native ScrollViewer dismissal.
    // Signal only after the outer _OnViewChanged original has returned, so
    // Explorer tears down the presentation after LockApp has finished the
    // native animation callback.
    if (g_finalViewChangedDismissSeen.exchange(
            false, std::memory_order_acq_rel) &&
        !g_dismissEventSignaled.exchange(
            true, std::memory_order_acq_rel)) {
        if (g_bridgeEnabled.load(std::memory_order_acquire)) {
            HANDLE eventHandle =
                OpenEventW(
                    EVENT_MODIFY_STATE,
                    FALSE,
                    kDismissEventName);

            if (eventHandle) {
                SetEvent(eventHandle);
                CloseHandle(eventHandle);

                Wh_Log(
                    L"[combined/lockapp] signaled Stage 2 "
                    L"dismiss-complete event after _OnViewChanged");
            } else {
                const DWORD error = GetLastError();
                Wh_Log(
                    L"[combined/lockapp] final native dismissal seen, "
                    L"but OpenEvent(EVENT_MODIFY_STATE) failed err=%lu",
                    error);
            }
        } else {
            Wh_Log(
                L"[stockprobe/lockapp] final native dismissal observed; "
                L"bridge disabled because runTest=false");
        }
    }
}

void __fastcall MouseDismiss_Hook(void* self) {
    SyncPresentationActiveFromExplorer(L"_MouseDismiss");
    ConsumeStandaloneIdleResetIfSignaled();

    g_mouseDismissTransition.store(
        true, std::memory_order_release);

    Wh_Log(
        L"[combined/lockapp] t=%llu tid=%lu "
        L"ENTER MainPage::_MouseDismiss this=%p "
        L"(mouse-click dismissal classification armed)",
        Tick(), GetCurrentThreadId(), self);

    g_mouseDismissOriginal(self);

    // If mouse click and mouse drag were configured differently, pointer-down
    // deliberately deferred the reveal. _MouseDismiss is the first reliable
    // proof that this interaction was a click.
    if (g_mouseClickReveal.load(
            std::memory_order_acquire) ==
            RevealMode::Immediate) {
        SignalImmediateRevealFromLockApp(
            L"mouse-click-dismiss",
            L"_MouseDismiss");
    }

    Wh_Log(
        L"[combined/lockapp] t=%llu tid=%lu "
        L"LEAVE MainPage::_MouseDismiss",
        Tick(), GetCurrentThreadId());
}

void __fastcall UnlockHelper_Hook(
    void* self,
    const char* reason,
    bool flag)
{
    const auto n =
        g_unlockHelperCalls.fetch_add(
            1, std::memory_order_relaxed) + 1;

    Wh_Log(
        L"[combined/lockapp] t=%llu tid=%lu "
        L"ENTER MainPage::_UnlockHelper #%lu "
        L"this=%p reasonPtr=%p flag=%u",
        Tick(), GetCurrentThreadId(), n,
        self, reason, flag ? 1u : 0u);

    g_unlockHelperOriginal(self, reason, flag);

    const char* exactOnViewChangedReason =
        reinterpret_cast<const char*>(
            reinterpret_cast<BYTE*>(g_module) +
            RVA_REASON_ON_VIEW_CHANGED);

    if (flag && reason == exactOnViewChangedReason) {
        g_finalViewChangedDismissSeen.store(
            true, std::memory_order_release);
        g_presentationActive.store(
            false, std::memory_order_release);
        g_mouseDismissTransition.store(
            false, std::memory_order_release);
        g_passiveRecoveryAllowed.store(
            false, std::memory_order_release);

        if (g_bridgeEnabled.load(std::memory_order_acquire)) {
            ResetPresentationActiveEventFromLockApp();
        }
        g_stockRawThresholdKnown.store(
            false, std::memory_order_release);
        g_explicitPointerGestureActive.store(
            false, std::memory_order_release);
        g_explicitPointerGestureState.store(
            0, std::memory_order_release);

        Wh_Log(
            L"[combined/lockapp] exact final "
            L"_UnlockHelper(\"_OnViewChanged\", true) observed; "
            L"presentationActive=0");
    }

    Wh_Log(
        L"[combined/lockapp] t=%llu tid=%lu "
        L"LEAVE MainPage::_UnlockHelper #%lu",
        Tick(), GetCurrentThreadId(), n);
}

void __fastcall OnUnlocking_Hook(
    void* self,
    void* lockApplicationHost,
    void* eventArgs)
{
    Wh_Log(
        L"[combined/lockapp] t=%llu tid=%lu "
        L"ENTER MainPage::OnUnlocking "
        L"this=%p host=%p eventArgs=%p",
        Tick(), GetCurrentThreadId(),
        self, lockApplicationHost, eventArgs);

    g_onUnlockingOriginal(
        self, lockApplicationHost, eventArgs);

    Wh_Log(
        L"[combined/lockapp] t=%llu tid=%lu "
        L"LEAVE MainPage::OnUnlocking",
        Tick(), GetCurrentThreadId());
}


void* __fastcall CreateLockScreenInfo_Hook() {
    Wh_Log(
        L"[combined/lockapp] t=%llu tid=%lu "
        L"ENTER LockAppBroker::CreateLockScreenInfo",
        Tick(), GetCurrentThreadId());

    void* result = g_createLockScreenInfoOriginal();

    Wh_Log(
        L"[combined/lockapp] t=%llu tid=%lu "
        L"LEAVE LockAppBroker::CreateLockScreenInfo result=%p null=%u",
        Tick(), GetCurrentThreadId(),
        result, result ? 0u : 1u);

    return result;
}

void* __fastcall WallpaperSourceTask_Hook(void* closure) {
    Wh_Log(
        L"[combined/lockapp] t=%llu tid=%lu "
        L"ENTER wallpaper-source task lambda_93ba "
        L"closure=%p",
        Tick(), GetCurrentThreadId(), closure);

    void* result = g_wallpaperSourceTaskOriginal(closure);

    Wh_Log(
        L"[combined/lockapp] t=%llu tid=%lu "
        L"LEAVE wallpaper-source task lambda_93ba "
        L"stream=%p streamIsNull=%u",
        Tick(), GetCurrentThreadId(),
        result, result ? 0u : 1u);

    return result;
}

void __fastcall WallpaperContinuation_Hook(
    void* closure,
    void* stream)
{
    Wh_Log(
        L"[combined/lockapp] t=%llu tid=%lu "
        L"ENTER wallpaper continuation lambda_c939 "
        L"closure=%p stream=%p streamIsNull=%u",
        Tick(), GetCurrentThreadId(),
        closure, stream, stream ? 0u : 1u);

    g_wallpaperContinuationOriginal(closure, stream);

    Wh_Log(
        L"[combined/lockapp] t=%llu tid=%lu "
        L"LEAVE wallpaper continuation lambda_c939",
        Tick(), GetCurrentThreadId());
}

void __fastcall OnLockScreenImageChanged_Hook(
    void* self,
    void* lockScreenInfo,
    void* args)
{
    Wh_Log(
        L"[combined/lockapp] t=%llu tid=%lu "
        L"ENTER MainPage::_OnLockScreenImageChanged "
        L"this=%p info=%p args=%p",
        Tick(), GetCurrentThreadId(),
        self, lockScreenInfo, args);

    g_onImageChangedOriginal(self, lockScreenInfo, args);

    Wh_Log(
        L"[combined/lockapp] t=%llu tid=%lu "
        L"LEAVE MainPage::_OnLockScreenImageChanged",
        Tick(), GetCurrentThreadId());
}

static void* ReadInterfaceVtablePointer(void* object)
{
    if (!object) {
        return nullptr;
    }

    // A WinRT/C++/CX interface pointer is an ABI COM interface pointer.  We
    // only read its existing first machine word; no QI or method is invoked.
    return *reinterpret_cast<void**>(object);
}

void __fastcall AppOnActivated_Hook(
    void* self,
    void* activatedEventArgs)
{
    const unsigned long seq =
        g_activationProbeSequence.fetch_add(
            1, std::memory_order_relaxed) + 1;

    if (g_stockProbeLogging) {
        Wh_Log(
            L"[stockprobe/activation] #%lu t=%llu tid=%lu "
            L"ENTER App::OnActivated this=%p args=%p argsVtbl=%p",
            seq, Tick(), GetCurrentThreadId(),
            self,
            activatedEventArgs,
            ReadInterfaceVtablePointer(activatedEventArgs));
    }

    g_appOnActivatedOriginal(self, activatedEventArgs);

    if (g_stockProbeLogging) {
        Wh_Log(
            L"[stockprobe/activation] #%lu t=%llu tid=%lu "
            L"LEAVE App::OnActivated this=%p args=%p",
            seq, Tick(), GetCurrentThreadId(),
            self, activatedEventArgs);
    }
}

void __fastcall AppOnLaunched_Hook(
    void* self,
    void* launchActivatedEventArgs)
{
    g_baseLockScreenPageStateSelf.store(
        0, std::memory_order_release);

    const unsigned long seq =
        g_activationProbeSequence.fetch_add(
            1, std::memory_order_relaxed) + 1;

    if (g_stockProbeLogging) {
        Wh_Log(
            L"[stockprobe/activation] #%lu t=%llu tid=%lu "
            L"ENTER App::OnLaunched this=%p launchArgs=%p argsVtbl=%p",
            seq, Tick(), GetCurrentThreadId(),
            self,
            launchActivatedEventArgs,
            ReadInterfaceVtablePointer(launchActivatedEventArgs));
    }

    g_appOnLaunchedOriginal(self, launchActivatedEventArgs);

    if (g_stockProbeLogging) {
        Wh_Log(
            L"[stockprobe/activation] #%lu t=%llu tid=%lu "
            L"LEAVE App::OnLaunched this=%p launchArgs=%p",
            seq, Tick(), GetCurrentThreadId(),
            self, launchActivatedEventArgs);
    }
}

void LogBaseLockScreenPageActivationStateSnapshot(
    const wchar_t* phase)
{
    if (!g_stockProbeLogging) {
        return;
    }

    const uintptr_t rawSelf =
        g_baseLockScreenPageStateSelf.load(
            std::memory_order_acquire);

    if (!rawSelf) {
        Wh_Log(
            L"[stockprobe/activation-state] t=%llu tid=%lu "
            L"SNAPSHOT phase=%s pageStateSelf=null",
            Tick(), GetCurrentThreadId(), phase);
        return;
    }

    const auto* base =
        reinterpret_cast<const unsigned char*>(rawSelf);

    const unsigned int isLockScreenActivated =
        *reinterpret_cast<const volatile unsigned char*>(
            base + 0x180);

    const int lockInstanceType =
        *reinterpret_cast<const volatile int*>(
            base + 0x1C8);

    Wh_Log(
        L"[stockprobe/activation-state] t=%llu tid=%lu "
        L"SNAPSHOT phase=%s pageStateSelf=%p "
        L"isLockScreenActivated=%u "
        L"lockInstanceType=%d (0x%08X)",
        Tick(), GetCurrentThreadId(), phase,
        reinterpret_cast<void*>(rawSelf),
        isLockScreenActivated,
        lockInstanceType,
        static_cast<unsigned int>(lockInstanceType));
}

void __fastcall AppActivate_Hook(
    void* self,
    void* activatedEventArgs)
{
    const unsigned long seq =
        g_activationProbeSequence.fetch_add(
            1, std::memory_order_relaxed) + 1;

    if (g_stockProbeLogging) {
        Wh_Log(
            L"[stockprobe/activation] #%lu t=%llu tid=%lu "
            L"ENTER App::_Activate this=%p args=%p argsVtbl=%p",
            seq, Tick(), GetCurrentThreadId(),
            self,
            activatedEventArgs,
            ReadInterfaceVtablePointer(activatedEventArgs));
    }

    g_appActivateOriginal(self, activatedEventArgs);

    LogBaseLockScreenPageActivationStateSnapshot(
        L"after-App::_Activate");

    if (g_stockProbeLogging) {
        Wh_Log(
            L"[stockprobe/activation] #%lu t=%llu tid=%lu "
            L"LEAVE App::_Activate this=%p args=%p",
            seq, Tick(), GetCurrentThreadId(),
            self, activatedEventArgs);
    }
}

void __fastcall AppExecuteInitialActivationTasks_Hook(
    void* self)
{
    const unsigned long seq =
        g_activationProbeSequence.fetch_add(
            1, std::memory_order_relaxed) + 1;

    if (g_stockProbeLogging) {
        Wh_Log(
            L"[stockprobe/activation] #%lu t=%llu tid=%lu "
            L"ENTER App::_ExecuteInitialActivationTasks this=%p",
            seq, Tick(), GetCurrentThreadId(), self);
    }

    g_appExecuteInitialActivationTasksOriginal(self);

    if (g_stockProbeLogging) {
        Wh_Log(
            L"[stockprobe/activation] #%lu t=%llu tid=%lu "
            L"LEAVE App::_ExecuteInitialActivationTasks this=%p",
            seq, Tick(), GetCurrentThreadId(), self);
    }
}

void __fastcall SetIsLockScreenActivated_Hook(
    void* self,
    bool value)
{
    g_baseLockScreenPageStateSelf.store(
        reinterpret_cast<uintptr_t>(self),
        std::memory_order_release);

    if (g_stockProbeLogging) {
        Wh_Log(
            L"[stockprobe/activation-state] t=%llu tid=%lu "
            L"BaseLockScreenPage::m_isLockScreenActivated::set "
            L"this=%p value=%u",
            Tick(), GetCurrentThreadId(),
            self, value ? 1u : 0u);
    }

    g_setIsLockScreenActivatedOriginal(self, value);
}

void __fastcall SetLockInstanceType_Hook(
    void* self,
    int value)
{
    g_baseLockScreenPageStateSelf.store(
        reinterpret_cast<uintptr_t>(self),
        std::memory_order_release);

    if (g_stockProbeLogging) {
        Wh_Log(
            L"[stockprobe/activation-state] t=%llu tid=%lu "
            L"BaseLockScreenPage::m_lockInstanceType::set "
            L"this=%p rawValue=%d (0x%08X)",
            Tick(), GetCurrentThreadId(),
            self, value, static_cast<unsigned int>(value));
    }

    g_setLockInstanceTypeOriginal(self, value);
}

uintptr_t __fastcall EnsureLockApplicationHost_Hook(
    void* self)
{
    const uintptr_t result =
        g_ensureLockApplicationHostOriginal(self);

    if (g_stockProbeLogging) {
        const unsigned long n =
            g_ensureLockHostCalls.fetch_add(
                1, std::memory_order_relaxed) + 1;

        const uintptr_t previous =
            g_lastEnsureLockHostResult.exchange(
                result, std::memory_order_relaxed);

        if (n <= 12 || result != previous) {
            Wh_Log(
                L"[stockprobe/hostacq] t=%llu tid=%lu "
                L"BaseLockScreenPage::_EnsureLockApplicationHost "
                L"#%lu this=%p -> rax=0x%llX%s",
                Tick(), GetCurrentThreadId(),
                n,
                self,
                static_cast<unsigned long long>(result),
                result != previous ? L" [state-change]" : L"");
        } else if (n == 13) {
            Wh_Log(
                L"[stockprobe/hostacq] "
                L"_EnsureLockApplicationHost unchanged-call logging "
                L"suppressed after #12; state changes remain visible");
        }
    }

    return result;
}

void* __fastcall LockApplicationHostGetForCurrentView_Hook()
{
    void* const host =
        g_lockApplicationHostGetForCurrentViewOriginal();

    if (g_stockProbeLogging) {
        const unsigned long n =
            g_getCurrentViewCalls.fetch_add(
                1, std::memory_order_relaxed) + 1;

        const uintptr_t current =
            reinterpret_cast<uintptr_t>(host);
        const uintptr_t previous =
            g_lastCurrentViewHost.exchange(
                current, std::memory_order_relaxed);

        if (n <= 12 || current != previous) {
            Wh_Log(
                L"[stockprobe/hostacq] t=%llu tid=%lu "
                L"LockApplicationHost::GetForCurrentView "
                L"#%lu host=%p null=%u%s",
                Tick(), GetCurrentThreadId(),
                n,
                host,
                host ? 0u : 1u,
                current != previous ? L" [state-change]" : L"");
        } else if (n == 13) {
            Wh_Log(
                L"[stockprobe/hostacq] "
                L"GetForCurrentView unchanged-call logging suppressed "
                L"after #12; pointer/state changes remain visible");
        }
    }

    return host;
}

void* __fastcall GetPrivateLockScreenInfo_Hook(
    void* publicLockScreenInfo)
{
    if (g_stockProbeLogging) {
        Wh_Log(
            L"[stockprobe/hostacq] t=%llu tid=%lu "
            L"ENTER LockAppBroker::GetPrivateLockScreenInfo "
            L"publicInfo=%p",
            Tick(), GetCurrentThreadId(),
            publicLockScreenInfo);
    }

    void* const info =
        g_getPrivateLockScreenInfoOriginal(publicLockScreenInfo);

    // The call above is what reliably causes the exact provider DLL to be
    // loaded on a cold LockApp process. Install passive provider hooks now,
    // leaving ample time before RegisterRemoteEventHandlers/GetForCurrentView.
    ScheduleProviderProbeInstall();

    if (g_stockProbeLogging) {
        Wh_Log(
            L"[stockprobe/hostacq] t=%llu tid=%lu "
            L"LEAVE LockAppBroker::GetPrivateLockScreenInfo "
            L"publicInfo=%p privateInfo=%p null=%u",
            Tick(), GetCurrentThreadId(),
            publicLockScreenInfo,
            info,
            info ? 0u : 1u);
    }

    return info;
}

uintptr_t __fastcall EnsurePrivateLockApplicationHost_Hook(
    void* self)
{
    void* const caller =
        SL_CAPTURE_RETURN_ADDRESS();
    const uintptr_t callerRva =
        LockAppRvaFromAddress(caller);

    // Always run Microsoft's normal acquisition logic first.  The experiment
    // never suppresses, substitutes, or fabricates a real host.
    const uintptr_t naturalResult =
        g_ensurePrivateLockApplicationHostOriginal(self);

    if (g_stockProbeLogging) {
        const unsigned long n =
            g_ensurePrivateHostCalls.fetch_add(
                1, std::memory_order_relaxed) + 1;

        const uintptr_t previous =
            g_lastEnsurePrivateHostResult.exchange(
                naturalResult, std::memory_order_relaxed);

        if (n <= 12 || naturalResult != previous) {
            Wh_Log(
                L"[stockprobe/privatehost] t=%llu tid=%lu "
                L"BaseLockScreenPage::_EnsurePrivateLockApplicationHost "
                L"#%lu this=%p caller=%p callerRva=0x%08llX "
                L"naturalRax=0x%llX%s",
                Tick(), GetCurrentThreadId(),
                n,
                self,
                caller,
                static_cast<unsigned long long>(callerRva),
                static_cast<unsigned long long>(naturalResult),
                naturalResult != previous ? L" [state-change]" : L"");
        } else if (n == 13) {
            Wh_Log(
                L"[stockprobe/privatehost] "
                L"_EnsurePrivateLockApplicationHost unchanged-call logging "
                L"suppressed after #12; state changes and media bypass remain visible");
        }
    }

    const bool standaloneMediaGate =
        naturalResult == 0 &&
        callerRva >= RVA_MAINPAGE_LOAD_OR_UNLOAD_MEDIA &&
        callerRva == RVA_MAINPAGE_MEDIA_PRIVATE_GATE_RETURN &&
        g_bridgeEnabled.load(std::memory_order_acquire) &&
        g_presentationActive.load(std::memory_order_acquire);

    if (standaloneMediaGate) {
        // Presentation-only experiment.  Do not populate m_lockAppHostPrivate.
        // The caller will immediately read the still-null property and pass it
        // to Microsoft's own legacy media-overlay constructor.
        Wh_Log(
            L"[media-lab] SELECTIVE private-host gate bypass: "
            L"MainPage::_LoadOrUnloadMediaControls startRva=0x%08llX "
            L"callerRva=0x%08llX this=%p "
            L"naturalResult=0 -> effectiveResult=1; "
            L"NO LockApplicationHost fabricated/stored",
            static_cast<unsigned long long>(
                RVA_MAINPAGE_LOAD_OR_UNLOAD_MEDIA),
            static_cast<unsigned long long>(callerRva),
            self);

        return 1;
    }

    return naturalResult;
}

void* __fastcall GetPrivateLockApplicationHost_Hook(
    void* publicLockApplicationHost)
{
    const bool log = g_stockProbeLogging;

    if (log) {
        Wh_Log(
            L"[stockprobe/privatehost] t=%llu tid=%lu "
            L"ENTER LockAppBroker::GetPrivateLockApplicationHost "
            L"publicHost=%p",
            Tick(), GetCurrentThreadId(),
            publicLockApplicationHost);
    }

    void* const host =
        g_getPrivateLockApplicationHostOriginal(
            publicLockApplicationHost);

    if (log) {
        Wh_Log(
            L"[stockprobe/privatehost] t=%llu tid=%lu "
            L"LEAVE LockAppBroker::GetPrivateLockApplicationHost "
            L"publicHost=%p privateHost=%p null=%u",
            Tick(), GetCurrentThreadId(),
            publicLockApplicationHost,
            host,
            host ? 0u : 1u);
    }

    return host;
}

uintptr_t __fastcall RegisterRemoteEventHandlers_Hook(
    void* self)
{
    const bool log = g_stockProbeLogging;

    if (log) {
        Wh_Log(
            L"[stockprobe/privatehost] t=%llu tid=%lu "
            L"ENTER MainPage::_RegisterRemoteEventHandlers this=%p",
            Tick(), GetCurrentThreadId(), self);
    }

    LogBaseLockScreenPageActivationStateSnapshot(
        L"RegisterRemoteEventHandlers-ENTER");

    const uintptr_t result =
        g_registerRemoteEventHandlersOriginal(self);

    LogBaseLockScreenPageActivationStateSnapshot(
        L"RegisterRemoteEventHandlers-LEAVE");

    if (log) {
        Wh_Log(
            L"[stockprobe/privatehost] t=%llu tid=%lu "
            L"LEAVE MainPage::_RegisterRemoteEventHandlers "
            L"this=%p rax=0x%llX",
            Tick(), GetCurrentThreadId(), self,
            static_cast<unsigned long long>(result));
    }

    return result;
}

void __fastcall OnBioFeedbackStateChanged_Hook(
    void* self,
    void* sender,
    void* args)
{
    const bool log = g_stockProbeLogging;

    if (log) {
        Wh_Log(
            L"[stockprobe/bio/lockapp] t=%llu tid=%lu "
            L"ENTER MainPage::_OnBioFeedbackStateChanged "
            L"this=%p sender=%p args=%p",
            Tick(), GetCurrentThreadId(), self, sender, args);
    }

    g_onBioFeedbackStateChangedOriginal(self, sender, args);

    if (log) {
        Wh_Log(
            L"[stockprobe/bio/lockapp] t=%llu tid=%lu "
            L"LEAVE MainPage::_OnBioFeedbackStateChanged this=%p",
            Tick(), GetCurrentThreadId(), self);
    }
}

void* __fastcall MediaLegacyOverlayCtor_Hook(
    void* self,
    void* mainPage,
    void* lockScreenInfoPrivate,
    void* lockApplicationHostPrivate)
{
    const bool log = g_stockProbeLogging;

    if (log || g_bridgeEnabled.load(std::memory_order_acquire)) {
        Wh_Log(
            L"[media-lab] t=%llu tid=%lu "
            L"ENTER DesktopMediaControlsOverlay::ctor "
            L"this=%p mainPage=%p lockScreenInfoPrivate=%p "
            L"lockApplicationHostPrivate=%p%s",
            Tick(), GetCurrentThreadId(),
            self, mainPage, lockScreenInfoPrivate,
            lockApplicationHostPrivate,
            lockApplicationHostPrivate
                ? L""
                : L" [NULL private host]");
    }

    void* const result =
        g_mediaLegacyOverlayCtorOriginal(
            self,
            mainPage,
            lockScreenInfoPrivate,
            lockApplicationHostPrivate);

    if (log || g_bridgeEnabled.load(std::memory_order_acquire)) {
        Wh_Log(
            L"[media-lab] t=%llu tid=%lu "
            L"LEAVE DesktopMediaControlsOverlay::ctor "
            L"this=%p result=%p",
            Tick(), GetCurrentThreadId(), self, result);
    }

    return result;
}

void* __fastcall MediaLegacyViewModelCtor_Hook(
    void* self)
{
    const bool log = g_stockProbeLogging;

    if (log || g_bridgeEnabled.load(std::memory_order_acquire)) {
        Wh_Log(
            L"[media-lab] t=%llu tid=%lu "
            L"ENTER DesktopMediaControlsOverlayViewModel::ctor this=%p",
            Tick(), GetCurrentThreadId(), self);
    }

    void* const result =
        g_mediaLegacyViewModelCtorOriginal(self);

    if (log || g_bridgeEnabled.load(std::memory_order_acquire)) {
        Wh_Log(
            L"[media-lab] t=%llu tid=%lu "
            L"LEAVE DesktopMediaControlsOverlayViewModel::ctor "
            L"this=%p result=%p",
            Tick(), GetCurrentThreadId(), self, result);
    }

    return result;
}

void* __fastcall MediaOverlayCtor_Hook(
    void* self,
    void* mainPage,
    void* lockScreenInfoPrivate,
    void* lockApplicationHostPrivate)
{
    const bool log = g_stockProbeLogging;

    if (log) {
        Wh_Log(
            L"[stockprobe/media] t=%llu tid=%lu "
            L"ENTER DesktopMediaControlsOverlaySV2::ctor "
            L"this=%p mainPage=%p lockScreenInfoPrivate=%p "
            L"lockApplicationHostPrivate=%p",
            Tick(), GetCurrentThreadId(),
            self, mainPage, lockScreenInfoPrivate,
            lockApplicationHostPrivate);
    }

    void* const result =
        g_mediaOverlayCtorOriginal(
            self,
            mainPage,
            lockScreenInfoPrivate,
            lockApplicationHostPrivate);

    if (log) {
        Wh_Log(
            L"[stockprobe/media] t=%llu tid=%lu "
            L"LEAVE DesktopMediaControlsOverlaySV2::ctor "
            L"this=%p result=%p",
            Tick(), GetCurrentThreadId(), self, result);
    }

    return result;
}

void* __fastcall MediaViewModelCtor_Hook(
    void* self)
{
    const bool log = g_stockProbeLogging;

    if (log) {
        Wh_Log(
            L"[stockprobe/media] t=%llu tid=%lu "
            L"ENTER DesktopMediaControlsOverlayViewModelSV2::ctor this=%p",
            Tick(), GetCurrentThreadId(), self);
    }

    void* const result =
        g_mediaViewModelCtorOriginal(self);

    if (log) {
        Wh_Log(
            L"[stockprobe/media] t=%llu tid=%lu "
            L"LEAVE DesktopMediaControlsOverlayViewModelSV2::ctor "
            L"this=%p result=%p",
            Tick(), GetCurrentThreadId(), self, result);
    }

    return result;
}

void* __fastcall MediaCurrentSessionGet_Hook(
    void* self)
{
    void* const session =
        g_mediaCurrentSessionGetOriginal(self);

    if (g_stockProbeLogging) {
        Wh_Log(
            L"[stockprobe/media] t=%llu tid=%lu "
            L"MediaControlsOverlayViewModelBase::CurrentSession::get "
            L"this=%p -> %p",
            Tick(), GetCurrentThreadId(), self, session);
    }

    return session;
}

bool __fastcall MediaOverlayVisibleGet_Hook(
    void* self)
{
    const bool visible =
        g_mediaOverlayVisibleGetOriginal(self);

    if (g_stockProbeLogging) {
        Wh_Log(
            L"[stockprobe/media] t=%llu tid=%lu "
            L"IsMediaControlsOverlayVisible::get this=%p -> %u",
            Tick(), GetCurrentThreadId(), self,
            visible ? 1u : 0u);
    }

    return visible;
}


uintptr_t ProviderRvaFromAddress(
    const void* address)
{
    if (!address || !g_providerModule) {
        return 0;
    }

    const uintptr_t base =
        reinterpret_cast<uintptr_t>(g_providerModule);
    const uintptr_t value =
        reinterpret_cast<uintptr_t>(address);

    if (value < base ||
        value >= base + kProviderExpectedSizeOfImage) {
        return 0;
    }

    return value - base;
}

uintptr_t ProviderRipIndirectCallRvaFromReturnAddress(
    const void* returnAddress)
{
    const uintptr_t returnRva =
        ProviderRvaFromAddress(returnAddress);

    if (!g_providerModule || returnRva < 6) {
        return 0;
    }

    const BYTE* const base =
        reinterpret_cast<const BYTE*>(g_providerModule);
    const uintptr_t callRva =
        returnRva - 6;

    // Exact form expected for the imported twinapi calls:
    //     FF 15 xx xx xx xx    call qword ptr [rip+disp32]
    if (base[callRva] != 0xFF ||
        base[callRva + 1] != 0x15) {
        return 0;
    }

    return callRva;
}


uintptr_t ProviderDirectCallRvaFromReturnAddress(
    const void* returnAddress,
    uintptr_t expectedTargetRva)
{
    const uintptr_t returnRva =
        ProviderRvaFromAddress(returnAddress);

    if (!g_providerModule || returnRva < 5) {
        return 0;
    }

    const BYTE* const base =
        reinterpret_cast<const BYTE*>(g_providerModule);
    const uintptr_t callRva = returnRva - 5;

    // x64 near relative call:
    //     E8 xx xx xx xx
    if (base[callRva] != 0xE8) {
        return 0;
    }

    int32_t displacement = 0;
    std::memcpy(
        &displacement,
        base + callRva + 1,
        sizeof(displacement));

    const uintptr_t targetRva =
        static_cast<uintptr_t>(
            static_cast<intptr_t>(returnRva) +
            static_cast<intptr_t>(displacement));

    return targetRva == expectedTargetRva
        ? callRva
        : 0;
}

void DescribeAddressOwner(
    const void* address,
    HMODULE* outModule,
    uintptr_t* outRva,
    wchar_t* outPath,
    size_t outPathCount)
{
    if (outModule) {
        *outModule = nullptr;
    }
    if (outRva) {
        *outRva = 0;
    }
    if (outPath && outPathCount) {
        outPath[0] = L'\0';
    }
    if (!address) {
        return;
    }

    HMODULE owner = nullptr;
    if (!GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(address),
            &owner) ||
        !owner) {
        return;
    }

    if (outModule) {
        *outModule = owner;
    }
    if (outRva) {
        *outRva =
            reinterpret_cast<uintptr_t>(address) -
            reinterpret_cast<uintptr_t>(owner);
    }
    if (outPath && outPathCount) {
        GetModuleFileNameW(
            owner,
            outPath,
            static_cast<DWORD>(outPathCount));
        outPath[outPathCount - 1] = L'\0';
    }
}

struct ProviderXrefList {
    uintptr_t rvas[16]{};
    size_t count = 0;
};

ProviderXrefList FindProviderRipIndirectCallXrefs(
    HMODULE module,
    uintptr_t targetRva,
    const BYTE* sourceBase = nullptr)
{
    ProviderXrefList result{};

    if (!module || targetRva >= kProviderExpectedSizeOfImage) {
        return result;
    }

    const BYTE* const base =
        sourceBase
            ? sourceBase
            : reinterpret_cast<const BYTE*>(module);
    const auto* const dos =
        reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    const auto* const nt =
        reinterpret_cast<const IMAGE_NT_HEADERS64*>(
            base + dos->e_lfanew);
    const auto* const section =
        IMAGE_FIRST_SECTION(nt);

    const uintptr_t targetAddress =
        reinterpret_cast<uintptr_t>(base + targetRva);

    for (WORD s = 0; s < nt->FileHeader.NumberOfSections; ++s) {
        if ((section[s].Characteristics & IMAGE_SCN_MEM_EXECUTE) == 0) {
            continue;
        }

        const uintptr_t sectionRva =
            section[s].VirtualAddress;
        size_t sectionSize =
            section[s].Misc.VirtualSize;

        if (sectionRva >= kProviderExpectedSizeOfImage) {
            continue;
        }

        if (sectionSize >
            kProviderExpectedSizeOfImage - sectionRva) {
            sectionSize =
                kProviderExpectedSizeOfImage - sectionRva;
        }

        if (sectionSize < 6) {
            continue;
        }

        const BYTE* const p =
            base + sectionRva;

        for (size_t i = 0; i + 6 <= sectionSize; ++i) {
            // x64: call qword ptr [rip+disp32]
            if (p[i] != 0xFF || p[i + 1] != 0x15) {
                continue;
            }

            int32_t displacement = 0;
            std::memcpy(
                &displacement,
                p + i + 2,
                sizeof(displacement));

            const uintptr_t nextInstruction =
                reinterpret_cast<uintptr_t>(p + i + 6);
            const uintptr_t referencedAddress =
                static_cast<uintptr_t>(
                    static_cast<intptr_t>(nextInstruction) +
                    static_cast<intptr_t>(displacement));

            if (referencedAddress != targetAddress) {
                continue;
            }

            if (result.count <
                sizeof(result.rvas) / sizeof(result.rvas[0])) {
                result.rvas[result.count] =
                    sectionRva + i;
            }
            ++result.count;
        }
    }

    return result;
}

void LogProviderXrefs(
    PCWSTR name,
    const ProviderXrefList& list)
{
    const size_t stored =
        list.count <
            sizeof(list.rvas) / sizeof(list.rvas[0])
        ? list.count
        : sizeof(list.rvas) / sizeof(list.rvas[0]);

    Wh_Log(
        L"[stockprobe/provider-cfg] %s xrefs=%llu stored=%llu",
        name,
        static_cast<unsigned long long>(list.count),
        static_cast<unsigned long long>(stored));

    for (size_t i = 0; i < stored; ++i) {
        Wh_Log(
            L"[stockprobe/provider-cfg] %s xref[%llu]=0x%08llX",
            name,
            static_cast<unsigned long long>(i),
            static_cast<unsigned long long>(list.rvas[i]));
    }
}

bool FindExtremeXrefInGetCurrentDiagnosticRange(
    const ProviderXrefList& list,
    bool highest,
    uintptr_t* outRva)
{
    if (!outRva) {
        return false;
    }

    const size_t stored =
        list.count <
            sizeof(list.rvas) / sizeof(list.rvas[0])
        ? list.count
        : sizeof(list.rvas) / sizeof(list.rvas[0]);

    bool found = false;
    uintptr_t selected = 0;

    for (size_t i = 0; i < stored; ++i) {
        const uintptr_t rva = list.rvas[i];
        if (rva < RVA_PROVIDER_GET_CURRENT_DIAG_BEGIN ||
            rva >= RVA_PROVIDER_GET_CURRENT_DIAG_END) {
            continue;
        }

        if (!found ||
            (highest && rva > selected) ||
            (!highest && rva < selected)) {
            selected = rva;
            found = true;
        }
    }

    if (found) {
        *outRva = selected;
    }

    return found;
}

void DumpProviderBytes(
    uintptr_t beginRva,
    uintptr_t endRva,
    PCWSTR label,
    const BYTE* sourceBase = nullptr)
{
    if (!g_providerModule ||
        beginRva >= endRva ||
        beginRva >= kProviderExpectedSizeOfImage) {
        return;
    }

    if (endRva > kProviderExpectedSizeOfImage) {
        endRva = kProviderExpectedSizeOfImage;
    }

    // Keep one diagnostic dump bounded even if a future binary unexpectedly
    // places the two imports far apart.
    constexpr uintptr_t kMaximumDumpBytes = 0x1000;
    if (endRva - beginRva > kMaximumDumpBytes) {
        Wh_Log(
            L"[stockprobe/provider-cfg] %s span too large "
            L"begin=0x%08llX end=0x%08llX; refusing bulk dump",
            label,
            static_cast<unsigned long long>(beginRva),
            static_cast<unsigned long long>(endRva));
        return;
    }

    const BYTE* const base =
        sourceBase
            ? sourceBase
            : reinterpret_cast<const BYTE*>(g_providerModule);
    constexpr wchar_t digits[] = L"0123456789ABCDEF";

    Wh_Log(
        L"[stockprobe/provider-cfg] BEGIN BYTE DUMP %s "
        L"rva=[0x%08llX,0x%08llX) bytes=%llu",
        label,
        static_cast<unsigned long long>(beginRva),
        static_cast<unsigned long long>(endRva),
        static_cast<unsigned long long>(endRva - beginRva));

    for (uintptr_t rva = beginRva;
         rva < endRva;
         rva += 16) {
        const size_t n =
            static_cast<size_t>(
                (endRva - rva) < 16
                    ? (endRva - rva)
                    : 16);

        wchar_t hex[16 * 3]{};
        size_t pos = 0;

        for (size_t i = 0; i < n; ++i) {
            const BYTE value = base[rva + i];
            hex[pos++] = digits[(value >> 4) & 0xF];
            hex[pos++] = digits[value & 0xF];
            if (i + 1 != n) {
                hex[pos++] = L' ';
            }
        }
        hex[pos] = L'\0';

        Wh_Log(
            L"[stockprobe/provider-cfg] 0x%08llX: %s",
            static_cast<unsigned long long>(rva),
            hex);
    }

    Wh_Log(
        L"[stockprobe/provider-cfg] END BYTE DUMP %s",
        label);
}

bool ValidateProviderDirectCallEdge(
    const BYTE* base,
    uintptr_t callRva,
    uintptr_t targetRva,
    PCWSTR label)
{
    if (!base ||
        callRva + 5 > kProviderExpectedSizeOfImage ||
        targetRva >= kProviderExpectedSizeOfImage) {
        Wh_Log(
            L"[stockprobe/provider-server] FAIL CLOSED diagnostic: "
            L"%s edge range invalid call=0x%08llX target=0x%08llX",
            label,
            static_cast<unsigned long long>(callRva),
            static_cast<unsigned long long>(targetRva));
        return false;
    }

    const BYTE* const p = base + callRva;
    if (p[0] != 0xE8) {
        Wh_Log(
            L"[stockprobe/provider-server] FAIL CLOSED diagnostic: "
            L"%s expected direct E8 at 0x%08llX but opcode=0x%02X",
            label,
            static_cast<unsigned long long>(callRva),
            static_cast<unsigned int>(p[0]));
        return false;
    }

    int32_t rel = 0;
    std::memcpy(&rel, p + 1, sizeof(rel));
    const uintptr_t resolved =
        static_cast<uintptr_t>(
            static_cast<intptr_t>(callRva + 5) +
            static_cast<intptr_t>(rel));

    const bool ok = resolved == targetRva;
    Wh_Log(
        L"[stockprobe/provider-server] direct edge %s "
        L"callsite=0x%08llX -> target=0x%08llX expected=0x%08llX ok=%u",
        label,
        static_cast<unsigned long long>(callRva),
        static_cast<unsigned long long>(resolved),
        static_cast<unsigned long long>(targetRva),
        ok ? 1u : 0u);
    return ok;
}

bool ValidateProviderExactBytes(
    const BYTE* base,
    uintptr_t instructionRva,
    const BYTE* expected,
    size_t expectedSize,
    PCWSTR label)
{
    if (!base || !expected || expectedSize == 0 ||
        instructionRva + expectedSize > kProviderExpectedSizeOfImage) {
        Wh_Log(
            L"[stockprobe/provider-server] FAIL CLOSED diagnostic: "
            L"%s byte range invalid instruction=0x%08llX bytes=%llu",
            label,
            static_cast<unsigned long long>(instructionRva),
            static_cast<unsigned long long>(expectedSize));
        return false;
    }

    const bool ok =
        std::memcmp(base + instructionRva, expected, expectedSize) == 0;
    Wh_Log(
        L"[stockprobe/provider-server] exact bytes %s "
        L"instruction=0x%08llX bytes=%llu ok=%u",
        label,
        static_cast<unsigned long long>(instructionRva),
        static_cast<unsigned long long>(expectedSize),
        ok ? 1u : 0u);
    return ok;
}

bool ValidateProviderLeaRdxRipTarget(
    const BYTE* base,
    uintptr_t instructionRva,
    uintptr_t targetRva,
    PCWSTR label)
{
    if (!base ||
        instructionRva + 7 > kProviderExpectedSizeOfImage ||
        targetRva >= kProviderExpectedSizeOfImage) {
        Wh_Log(
            L"[stockprobe/provider-server] FAIL CLOSED diagnostic: "
            L"%s LEA range invalid instruction=0x%08llX target=0x%08llX",
            label,
            static_cast<unsigned long long>(instructionRva),
            static_cast<unsigned long long>(targetRva));
        return false;
    }

    const BYTE* const p = base + instructionRva;
    if (p[0] != 0x48 || p[1] != 0x8D || p[2] != 0x15) {
        Wh_Log(
            L"[stockprobe/provider-server] FAIL CLOSED diagnostic: "
            L"%s expected LEA RDX,[RIP+rel32] at 0x%08llX",
            label,
            static_cast<unsigned long long>(instructionRva));
        return false;
    }

    int32_t rel = 0;
    std::memcpy(&rel, p + 3, sizeof(rel));
    const uintptr_t resolved =
        static_cast<uintptr_t>(
            static_cast<intptr_t>(instructionRva + 7) +
            static_cast<intptr_t>(rel));
    const bool ok = resolved == targetRva;

    Wh_Log(
        L"[stockprobe/provider-server] RIP-relative edge %s "
        L"instruction=0x%08llX -> target=0x%08llX expected=0x%08llX ok=%u",
        label,
        static_cast<unsigned long long>(instructionRva),
        static_cast<unsigned long long>(resolved),
        static_cast<unsigned long long>(targetRva),
        ok ? 1u : 0u);
    return ok;
}

void LogProviderGuidAtRva(
    const BYTE* base,
    uintptr_t rva,
    PCWSTR label)
{
    if (!base || rva + sizeof(GUID) > kProviderExpectedSizeOfImage) {
        Wh_Log(
            L"[stockprobe/provider-server] FAIL CLOSED diagnostic: "
            L"%s GUID range invalid rva=0x%08llX",
            label,
            static_cast<unsigned long long>(rva));
        return;
    }

    GUID guid{};
    std::memcpy(&guid, base + rva, sizeof(guid));
    Wh_Log(
        L"[stockprobe/provider-server] %s rva=0x%08llX "
        L"GUID={%08lX-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X}",
        label,
        static_cast<unsigned long long>(rva),
        static_cast<unsigned long>(guid.Data1),
        static_cast<unsigned int>(guid.Data2),
        static_cast<unsigned int>(guid.Data3),
        static_cast<unsigned int>(guid.Data4[0]),
        static_cast<unsigned int>(guid.Data4[1]),
        static_cast<unsigned int>(guid.Data4[2]),
        static_cast<unsigned int>(guid.Data4[3]),
        static_cast<unsigned int>(guid.Data4[4]),
        static_cast<unsigned int>(guid.Data4[5]),
        static_cast<unsigned int>(guid.Data4[6]),
        static_cast<unsigned int>(guid.Data4[7]));
}

void LogProviderBrokerValidationHelperMap(
    HMODULE provider,
    const BYTE* originalBase = nullptr)
{
    if (!provider || !g_providerModule) {
        return;
    }

    const BYTE* const base =
        originalBase
            ? originalBase
            : reinterpret_cast<const BYTE*>(provider);

    bool edgesOk = true;
    edgesOk &= ValidateProviderDirectCallEdge(
        base,
        RVA_PROVIDER_CALL_CREATE_TO_HOST_HELPER,
        RVA_PROVIDER_CREATE_HOST_HELPER,
        L"CreateLockApplicationHost -> host helper");
    edgesOk &= ValidateProviderDirectCallEdge(
        base,
        RVA_PROVIDER_CALL_VALIDATE_TO_EARLY,
        RVA_PROVIDER_VALIDATE_EARLY_HELPER,
        L"ValidateCaller -> early helper");
    edgesOk &= ValidateProviderDirectCallEdge(
        base,
        RVA_PROVIDER_CALL_VALIDATE_TO_FALLBACK_GATE,
        RVA_PROVIDER_VALIDATE_FALLBACK_GATE,
        L"ValidateCaller -> fallback gate");
    edgesOk &= ValidateProviderDirectCallEdge(
        base,
        RVA_PROVIDER_CALL_VALIDATE_TO_FALLBACK_RESULT,
        RVA_PROVIDER_VALIDATE_FALLBACK_RESULT,
        L"ValidateCaller -> fallback result");

    // Validate the v0.3.32-discovered Create -> Validate edge as a consistency
    // check too; this version does not depend on invoking either function.
    edgesOk &= ValidateProviderDirectCallEdge(
        base,
        RVA_PROVIDER_CALL_CREATE_TO_VALIDATE,
        RVA_PROVIDER_VALIDATE_CALLER,
        L"CreateLockApplicationHost -> ValidateCaller");
    edgesOk &= ValidateProviderLeaRdxRipTarget(
        base,
        RVA_PROVIDER_VALIDATE_IID_LOAD,
        RVA_PROVIDER_VALIDATE_INTERFACE_IID,
        L"ValidateCaller QI IID load");

    edgesOk &= ValidateProviderDirectCallEdge(
        base,
        RVA_PROVIDER_CALL_VALIDATE_TO_IDENTITY_HELPER,
        RVA_PROVIDER_VALIDATE_IDENTITY_HELPER,
        L"ValidateCaller -> identity/string helper");
    edgesOk &= ValidateProviderDirectCallEdge(
        base,
        RVA_PROVIDER_CALL_VALIDATE_TO_COREWINDOW,
        RVA_PROVIDER_GET_CALLING_COREWINDOW,
        L"ValidateCaller -> GetCoreWindowHandleForCallingThread");
    edgesOk &= ValidateProviderDirectCallEdge(
        base,
        RVA_PROVIDER_CALL_VALIDATE_TO_GET_LOCK_APP_HOST,
        RVA_PROVIDER_PLATFORM_GET_LOCK_APP_HOST,
        L"ValidateCaller -> PlatformInteropLockAppHost::GetLockAppHost");
    edgesOk &= ValidateProviderDirectCallEdge(
        base,
        RVA_PROVIDER_GET_LOCK_APP_CALL_GET_PLATFORM_HOST,
        RVA_PROVIDER_PLATFORM_GET_LOCK_PLATFORM_HOST,
        L"GetLockAppHost -> _GetLockPlatformHost");
    edgesOk &= ValidateProviderExactBytes(
        base,
        RVA_PROVIDER_GET_LOCK_APP_PLATFORM_SLOT18_LOAD,
        kProviderGetLockAppSlot18Load,
        sizeof(kProviderGetLockAppSlot18Load),
        L"GetLockAppHost platform-host +0x18 method load");
    edgesOk &= ValidateProviderExactBytes(
        base,
        RVA_PROVIDER_GET_LOCK_APP_INVALID_STATE_LOAD,
        kProviderGetLockAppInvalidStateLoad,
        sizeof(kProviderGetLockAppInvalidStateLoad),
        L"GetLockAppHost HRESULT_FROM_WIN32(ERROR_INVALID_STATE) load");
    edgesOk &= ValidateProviderExactBytes(
        base,
        RVA_PROVIDER_VALIDATE_ENDPOINT_SLOT_LOAD,
        kProviderEndpointSlot80Load,
        sizeof(kProviderEndpointSlot80Load),
        L"ILockAppHostEndpoint +0x80 method load");
    edgesOk &= ValidateProviderDirectCallEdge(
        base,
        RVA_PROVIDER_FALLBACK_CALL_GET_PLATFORM_HOST,
        RVA_PROVIDER_PLATFORM_GET_LOCK_PLATFORM_HOST,
        L"fallback -> PlatformInteropLockAppHost::_GetLockPlatformHost");
    edgesOk &= ValidateProviderExactBytes(
        base,
        RVA_PROVIDER_FALLBACK_PLATFORM_SLOT_LOAD,
        kProviderFallbackSlot28Load,
        sizeof(kProviderFallbackSlot28Load),
        L"fallback ILockAppHostPlatform::IsWindowInLockZBand(+0x28) method load");

    Wh_Log(
        L"[stockprobe/provider-server] v0.3.52 caller-validation + PlatformInterop map %s",
        edgesOk ? L"validated" : L"HAS MISMATCH (compact exact checks failed)");

    Wh_Log(
        L"[stockprobe/provider-server] exact-PDB cross-map: "
        L"ILockAppHostEndpoint +0x80 = "
        L"LockScreenControllerProxy::IsAppViewRunningAsLockOrAboveLock; "
        L"output#1/isLockControllingView <- VisualsController::IsControllingAppView; "
        L"output#2/isAboveLockView <- "
        L"CAboveLockActivationManager::IsAppViewRunningAboveLock");

    Wh_Log(
        L"[stockprobe/provider-server] ValidateCaller reduction: "
        L"endpoint out#1=[rsp+0x48], out#2=[rsp+0x34]; "
        L"fallback only promotes isAboveLockView; final valid = "
        L"isLockControllingView || isAboveLockView");

    Wh_Log(
        L"[stockprobe/provider-server] v0.3.52 GetLockAppHost reduction: "
        L"clear output -> _GetLockPlatformHost -> "
        L"ILockAppHostPlatform::GetLockAppHost(+0x18); "
        L"0x8007139F (HRESULT_FROM_WIN32(ERROR_INVALID_STATE)) is explicitly "
        L"preserved as a normal failure result");

    Wh_Log(
        L"[stockprobe/provider-server] exact LockAppBroker platform map: "
        L"ILockAppHostPlatform vtable RVA=0x%08llX; "
        L"+0x18=CLockAppBrokerFactory::GetLockAppHost RVA=0x%08llX; "
        L"+0x28=CLockAppBrokerFactory::IsWindowInLockZBand RVA=0x%08llX; "
        L"ValidateCaller fallback +0x28 only promotes isAboveLockView/output#2",
        static_cast<unsigned long long>(
            RVA_LOCKAPPBROKER_ILOCKAPPHOSTPLATFORM_VTABLE),
        static_cast<unsigned long long>(
            RVA_LOCKAPPBROKER_GET_LOCK_APP_HOST),
        static_cast<unsigned long long>(
            RVA_LOCKAPPBROKER_IS_WINDOW_IN_LOCK_ZBAND));

    Wh_Log(
        L"[stockprobe/provider-server] exact LockAppBroker reduction (offline DLL/PDB): "
        L"CLockAppBrokerFactory::GetLockAppHost -> ImmersiveShell IServiceProvider "
        L"-> ILockScreenDirector::GetController -> QI ILockAppHostEndpoint -> "
        L"endpoint +0x90 IsInitialized(BYTE*); S_OK/FALSE => "
        L"0x8007139F, S_OK/TRUE => AddRef and return current ILockAppHost");

    Wh_Log(
        L"[stockprobe/provider-server] LockAppBroker runtime class "
        L"rva=0x%08llX text=%s",
        static_cast<unsigned long long>(
            RVA_PROVIDER_LOCKAPPBROKER_RUNTIME_CLASS),
        reinterpret_cast<PCWSTR>(
            base + RVA_PROVIDER_LOCKAPPBROKER_RUNTIME_CLASS));

    LogProviderGuidAtRva(
        base,
        RVA_PROVIDER_LOCKAPPBROKER_ACTIVATION_IID,
        L"LockAppBroker activation IID");
    LogProviderGuidAtRva(
        base,
        RVA_PROVIDER_PLATFORM_HOST_QI_IID,
        L"ILockAppHostPlatform QI IID (exact LockAppBroker PDB/vtable cross-map)");

    LogProviderGuidAtRva(
        base,
        RVA_PROVIDER_VALIDATE_INTERFACE_IID,
        L"ValidateCaller QI IID");

    if (kEmitLegacyBulkStaticDiagnostics) {
        DumpProviderBytes(
            RVA_PROVIDER_VALIDATE_INTERFACE_IID,
            RVA_PROVIDER_VALIDATE_IID_DIAG_END,
            L"ValidateCaller QI IID bytes", base);
        DumpProviderBytes(
            RVA_PROVIDER_VALIDATE_EARLY_HELPER,
            RVA_PROVIDER_EARLY_HELPER_DIAG_END,
            L"ValidateCaller early helper @0x60A0", base);
        DumpProviderBytes(
            RVA_PROVIDER_CREATE_HOST_HELPER,
            RVA_PROVIDER_HOST_HELPER_DIAG_END,
            L"CreateLockApplicationHost host helper @0x1AC08", base);
        DumpProviderBytes(
            RVA_PROVIDER_VALIDATE_FALLBACK_GATE,
            RVA_PROVIDER_FALLBACK_GATE_DIAG_END,
            L"ValidateCaller fallback gate @0x370A0", base);
        DumpProviderBytes(
            RVA_PROVIDER_VALIDATE_FALLBACK_RESULT,
            RVA_PROVIDER_FALLBACK_RESULT_DIAG_END,
            L"ValidateCaller fallback result @0x2D160", base);

        DumpProviderBytes(
            RVA_PROVIDER_PLATFORM_GET_LOCK_PLATFORM_HOST,
            RVA_PROVIDER_GET_LOCK_PLATFORM_HOST_DIAG_END,
            L"PlatformInteropLockAppHost::_GetLockPlatformHost @0x4330", base);
        DumpProviderBytes(
            RVA_PROVIDER_PLATFORM_GET_LOCK_APP_HOST,
            RVA_PROVIDER_GET_LOCK_APP_HOST_DIAG_END,
            L"PlatformInteropLockAppHost::GetLockAppHost @0x4504", base);
        DumpProviderBytes(
            RVA_PROVIDER_VALIDATE_IDENTITY_HELPER,
            RVA_PROVIDER_IDENTITY_HELPER_DIAG_END,
            L"ValidateCaller identity/string helper extended @0x49B0", base);
        DumpProviderBytes(
            RVA_PROVIDER_IDENTITY_FORMAT_DATA,
            RVA_PROVIDER_IDENTITY_FORMAT_DATA_DIAG_END,
            L"ValidateCaller empty-string sentinel + adjacent constants @0x53018", base);
    }
}

void LogProviderBrokerServerImplementationMap(
    HMODULE provider,
    const BYTE* originalBase = nullptr)
{
    if (!provider || !g_providerModule) {
        return;
    }

    const BYTE* const liveBase =
        reinterpret_cast<const BYTE*>(provider);
    const BYTE* const base =
        originalBase ? originalBase : liveBase;
    const void* const* const wciVtable =
        reinterpret_cast<const void* const*>(
            base + RVA_PROVIDER_BROKER_WCI_VTABLE);

    const void* const createTarget =
        wciVtable[IDX_PROVIDER_BROKER_CREATE_HOST];
    const void* const validateTarget =
        wciVtable[IDX_PROVIDER_BROKER_VALIDATE_CALLER];

    const void* const expectedCreate =
        liveBase + RVA_PROVIDER_CREATE_HOST;
    const void* const expectedValidate =
        liveBase + RVA_PROVIDER_VALIDATE_CALLER;

    Wh_Log(
        L"[stockprobe/provider-server] local WCI vtable=0x%08llX "
        L"slot6/+0x30=%p expectedCreate=%p "
        L"slot7/+0x38=%p expectedValidate=%p",
        static_cast<unsigned long long>(
            RVA_PROVIDER_BROKER_WCI_VTABLE),
        createTarget,
        expectedCreate,
        validateTarget,
        expectedValidate);

    if (createTarget != expectedCreate ||
        validateTarget != expectedValidate) {
        Wh_Log(
            L"[stockprobe/provider-server] FAIL CLOSED diagnostic: "
            L"exact broker WCI vtable entries do not match the "
            L"matching-PDB map; server byte dump suppressed");
        return;
    }

    // Static direct-call xref scan over Microsoft's original bytes only.
    // In v0.3.52 these bytes may come from the immutable pre-hook snapshot
    // even though the diagnostic text is emitted after the hooks are active.
    size_t validateDirectCallCount = 0;
    for (uintptr_t rva = RVA_PROVIDER_BROKER_DIAG_BEGIN;
         rva + 5 <= RVA_PROVIDER_BROKER_DIAG_END;
         ++rva) {
        const BYTE* const p = base + rva;
        if (p[0] != 0xE8) {
            continue;
        }

        int32_t rel = 0;
        std::memcpy(&rel, p + 1, sizeof(rel));

        const uintptr_t next =
            reinterpret_cast<uintptr_t>(p + 5);
        const uintptr_t target =
            static_cast<uintptr_t>(
                static_cast<intptr_t>(next) +
                static_cast<intptr_t>(rel));

        if (target !=
            reinterpret_cast<uintptr_t>(
                base + RVA_PROVIDER_VALIDATE_CALLER)) {
            continue;
        }

        ++validateDirectCallCount;
        Wh_Log(
            L"[stockprobe/provider-server] direct E8 xref "
            L"ValidateCaller callsite=0x%08llX target=0x%08llX",
            static_cast<unsigned long long>(rva),
            static_cast<unsigned long long>(
                RVA_PROVIDER_VALIDATE_CALLER));
    }

    Wh_Log(
        L"[stockprobe/provider-server] direct ValidateCaller "
        L"xrefs in [0x%08llX,0x%08llX) = %llu",
        static_cast<unsigned long long>(
            RVA_PROVIDER_BROKER_DIAG_BEGIN),
        static_cast<unsigned long long>(
            RVA_PROVIDER_BROKER_DIAG_END),
        static_cast<unsigned long long>(
            validateDirectCallCount));

    if (kEmitLegacyBulkStaticDiagnostics) {
        DumpProviderBytes(
            RVA_PROVIDER_BROKER_DIAG_BEGIN,
            RVA_PROVIDER_BROKER_DIAG_END,
            L"CLockFrameworkBrokerFactory server Create/Validate", base);
    }
}

void LogProviderWindowServiceControlFlowMap(
    HMODULE provider,
    const BYTE* originalBase = nullptr)
{
    const BYTE* const base =
        originalBase
            ? originalBase
            : reinterpret_cast<const BYTE*>(provider);

    const ProviderXrefList query =
        FindProviderRipIndirectCallXrefs(
            provider,
            RVA_PROVIDER_IAT_CORE_QUERY,
            base);
    const ProviderXrefList reg =
        FindProviderRipIndirectCallXrefs(
            provider,
            RVA_PROVIDER_IAT_CORE_REGISTER,
            base);
    const ProviderXrefList unreg =
        FindProviderRipIndirectCallXrefs(
            provider,
            RVA_PROVIDER_IAT_CORE_UNREGISTER,
            base);

    LogProviderXrefs(L"CoreQueryWindowService", query);
    LogProviderXrefs(L"CoreRegisterWindowService", reg);
    LogProviderXrefs(L"CoreUnregisterWindowService", unreg);

    uintptr_t queryRva = 0;
    uintptr_t registerRva = 0;

    // Query has one exact xref on this build. Registration has two; the
    // stock creation path observed by v0.3.29 uses the SECOND/LAST one
    // (0x1686A), so intentionally span through the highest in-function xref.
    if (FindExtremeXrefInGetCurrentDiagnosticRange(
            query, false, &queryRva) &&
        FindExtremeXrefInGetCurrentDiagnosticRange(
            reg, true, &registerRva)) {
        const uintptr_t last =
            queryRva > registerRva
                ? queryRva
                : registerRva;

        // v0.3.31 needs the setup preceding CoreQuery as well, because that
        // is where the local interface later consumed from [rsp+0x38] is
        // populated.  The complete entry-to-register span is still <0x1000.
        const uintptr_t begin =
            RVA_PROVIDER_GET_CURRENT_INTERNAL;
        const uintptr_t endCandidate =
            last + 0xA0;
        const uintptr_t end =
            endCandidate < RVA_PROVIDER_GET_CURRENT_DIAG_END
                ? endCandidate
                : RVA_PROVIDER_GET_CURRENT_DIAG_END;

        if (kEmitLegacyBulkStaticDiagnostics) {
            DumpProviderBytes(
                begin,
                end,
                L"_GetForCurrentViewInternal entry-to-register", base);
        } else {
            Wh_Log(
                L"[stockprobe/provider-cfg] compact window-service map: "
                L"CoreQuery xref=0x%08llX CoreRegister(last) xref=0x%08llX",
                static_cast<unsigned long long>(queryRva),
                static_cast<unsigned long long>(registerRva));
        }
    } else {
        Wh_Log(
            L"[stockprobe/provider-cfg] query/register xrefs were not "
            L"both found in the exact diagnostic range");

        if (kEmitLegacyBulkStaticDiagnostics) {
            constexpr uintptr_t points[] = {
                0x000160F3,
                0x000161C9,
                0x000165BE,
                0x0001686A,
            };

            for (uintptr_t point : points) {
                const uintptr_t begin =
                    point > 0x50 ? point - 0x50 : 0;
                const uintptr_t end =
                    point + 0x70;
                DumpProviderBytes(
                    begin,
                    end,
                    L"_GetForCurrentViewInternal fallback-point", base);
            }
        }
    }
}

HRESULT __fastcall ProviderGetCurrentInternal_Hook(
    void* self,
    void** outHost)
{
    void* const caller =
        SL_CAPTURE_RETURN_ADDRESS();
    const uintptr_t callerRva =
        ProviderRvaFromAddress(caller);

    if (g_stockProbeLogging) {
        Wh_Log(
            L"[stockprobe/provider] t=%llu tid=%lu "
            L"ENTER CLockApplicationHostFactory::_GetForCurrentViewInternal "
            L"this=%p out=%p caller=%p providerReturnRva=0x%08llX",
            Tick(), GetCurrentThreadId(), self, outHost,
            caller,
            static_cast<unsigned long long>(callerRva));
    }

    const HRESULT hr =
        g_providerGetCurrentInternalOriginal(self, outHost);

    if (g_stockProbeLogging) {
        Wh_Log(
            L"[stockprobe/provider] t=%llu tid=%lu "
            L"LEAVE _GetForCurrentViewInternal "
            L"hr=0x%08X host=%p",
            Tick(), GetCurrentThreadId(),
            static_cast<unsigned int>(hr),
            outHost ? *outHost : nullptr);
    }

    return hr;
}

bool __fastcall ProviderBranchSelector_Hook(
    void* rawArg0)
{
    void* const caller =
        SL_CAPTURE_RETURN_ADDRESS();
    const uintptr_t callerRva =
        ProviderRvaFromAddress(caller);
    const uintptr_t callRva =
        ProviderDirectCallRvaFromReturnAddress(
            caller,
            RVA_PROVIDER_BRANCH_SELECTOR);
    const bool result =
        g_providerBranchSelectorOriginal(rawArg0);

    const bool expectedStateArg =
        g_providerModule &&
        rawArg0 ==
            reinterpret_cast<const BYTE*>(g_providerModule) +
                RVA_PROVIDER_BRANCH_SELECTOR_STATE;
    const bool targetCallsite =
        callRva == RVA_PROVIDER_BRANCH_CALL_EXISTING ||
        callRva == RVA_PROVIDER_BRANCH_CALL_QUERYMISS;

    // RVA 0x2CB78 may be shared by unrelated feature/state users.  Only count
    // and report the two exact _GetForCurrentViewInternal callsites proven by
    // the original-byte dump.
    if (!expectedStateArg || !targetCallsite) {
        return result;
    }

    const unsigned long callNumber =
        g_providerBranchSelectorCalls.fetch_add(
            1, std::memory_order_relaxed) + 1;
    const int resultInt = result ? 1 : 0;
    const int previous =
        g_providerBranchSelectorLastResult.exchange(
            resultInt,
            std::memory_order_acq_rel);
    const bool changed = previous != resultInt;

    if (g_stockProbeLogging &&
        (callNumber <= 8 || changed)) {
        Wh_Log(
            L"[stockprobe/provider-branch] t=%llu tid=%lu "
            L"helper@0x2CB78 #%lu rawArg0=%p expectedStateArg=%u "
            L"caller=%p providerReturnRva=0x%08llX "
            L"providerCallRva=0x%08llX -> AL=%u%s",
            Tick(), GetCurrentThreadId(),
            callNumber,
            rawArg0,
            expectedStateArg ? 1u : 0u,
            caller,
            static_cast<unsigned long long>(callerRva),
            static_cast<unsigned long long>(callRva),
            result ? 1u : 0u,
            changed ? L" [state-change]" : L"");
    } else if (g_stockProbeLogging && callNumber == 9) {
        Wh_Log(
            L"[stockprobe/provider-branch] helper@0x2CB78 "
            L"unchanged-call logging suppressed after #8; "
            L"return changes remain visible");
    }

    return result;
}

bool __fastcall ProviderFastCheck_Hook(
    void* rawArg0)
{
    void* const caller =
        SL_CAPTURE_RETURN_ADDRESS();
    const uintptr_t callerRva =
        ProviderRvaFromAddress(caller);

    // Preserve RCX exactly as v0.3.28a did.  The exact signature is still
    // being re-proven; do not semantically label rawArg0 as a factory `this`.
    const bool result =
        g_providerFastCheckOriginal(rawArg0);

    if (g_stockProbeLogging) {
        Wh_Log(
            L"[stockprobe/provider] t=%llu tid=%lu "
            L"_FastCheckLockedAndDefaultLockApp "
            L"rawArg0=%p caller=%p providerReturnRva=0x%08llX -> %u",
            Tick(), GetCurrentThreadId(),
            rawArg0,
            caller,
            static_cast<unsigned long long>(callerRva),
            result ? 1u : 0u);
    }

    return result;
}

HRESULT __fastcall ProviderEnsurePrivateBrokerStatics_Hook(
    void* self,
    void** outBrokerStatics)
{
    void* const caller =
        SL_CAPTURE_RETURN_ADDRESS();
    const uintptr_t callerRva =
        ProviderRvaFromAddress(caller);

    const HRESULT hr =
        g_providerEnsurePrivateBrokerStaticsOriginal(
            self, outBrokerStatics);

    if (g_stockProbeLogging) {
        void* const broker =
            outBrokerStatics ? *outBrokerStatics : nullptr;
        void* vtable = nullptr;
        void* slot30 = nullptr;

        if (SUCCEEDED(hr) && broker) {
            vtable =
                *reinterpret_cast<void**>(broker);
            if (vtable) {
                slot30 =
                    *reinterpret_cast<void**>(
                        reinterpret_cast<BYTE*>(vtable) + 0x30);
            }
        }

        HMODULE slotOwner = nullptr;
        uintptr_t slotOwnerRva = 0;
        wchar_t slotOwnerPath[MAX_PATH]{};
        DescribeAddressOwner(
            slot30,
            &slotOwner,
            &slotOwnerRva,
            slotOwnerPath,
            ARRAYSIZE(slotOwnerPath));

        Wh_Log(
            L"[stockprobe/provider] t=%llu tid=%lu "
            L"_EnsurePrivateBrokerStatics this=%p "
            L"caller=%p providerReturnRva=0x%08llX "
            L"hr=0x%08X broker=%p vtable=%p "
            L"slot30=%p slot30ProviderRva=0x%08llX "
            L"slot30Owner=%p slot30OwnerRva=0x%08llX ownerPath=%s",
            Tick(), GetCurrentThreadId(),
            self,
            caller,
            static_cast<unsigned long long>(callerRva),
            static_cast<unsigned int>(hr),
            broker,
            vtable,
            slot30,
            static_cast<unsigned long long>(
                ProviderRvaFromAddress(slot30)),
            slotOwner,
            static_cast<unsigned long long>(slotOwnerRva),
            slotOwnerPath[0] ? slotOwnerPath : L"<unknown>");
    }

    return hr;
}

HRESULT __fastcall ProviderGetCoreWindowHandle_Hook(
    HWND* outHwnd)
{
    void* const caller =
        SL_CAPTURE_RETURN_ADDRESS();
    const uintptr_t callerRva =
        ProviderRvaFromAddress(caller);

    const HRESULT hr =
        g_providerGetCoreWindowHandleOriginal(outHwnd);

    if (g_stockProbeLogging) {
        Wh_Log(
            L"[stockprobe/provider] t=%llu tid=%lu "
            L"CallerIdentity::GetCoreWindowHandleForCurrentThread "
            L"caller=%p providerReturnRva=0x%08llX "
            L"hr=0x%08X hwnd=%p",
            Tick(), GetCurrentThreadId(),
            caller,
            static_cast<unsigned long long>(callerRva),
            static_cast<unsigned int>(hr),
            outHwnd ? *outHwnd : nullptr);
    }

    return hr;
}


struct PlatformHostSymbolRequest {
    HMODULE module;
    void* slot18;
    void* slot28;
    uintptr_t slot18Rva;
    uintptr_t slot28Rva;
    DWORD timeDateStamp;
    DWORD sizeOfImage;
    wchar_t modulePath[MAX_PATH];
};

DWORD WINAPI ResolvePlatformHostSymbolsThreadProc(LPVOID parameter)
{
    auto* const request =
        static_cast<PlatformHostSymbolRequest*>(parameter);
    if (!request) {
        return 0;
    }

    const auto cleanup = [&]() {
        if (request->module) {
            FreeLibrary(request->module);
        }
        HeapFree(GetProcessHeap(), 0, request);
    };

    if (!request->module ||
        (!request->slot18 && !request->slot28)) {
        cleanup();
        return 0;
    }

    WH_FIND_SYMBOL_OPTIONS options{};
    options.optionsSize = sizeof(options);
    options.noUndecoratedSymbols = TRUE;

    WH_FIND_SYMBOL symbol{};
    HANDLE search = Wh_FindFirstSymbol(
        request->module, &options, &symbol);

    if (!search) {
        Wh_Log(
            L"[stockprobe/platform-symbol] Wh_FindFirstSymbol failed "
            L"owner=%s timestamp=0x%08X size=0x%08X "
            L"slot18Rva=0x%08llX slot28Rva=0x%08llX",
            request->modulePath[0] ? request->modulePath : L"<unknown>",
            request->timeDateStamp,
            request->sizeOfImage,
            static_cast<unsigned long long>(request->slot18Rva),
            static_cast<unsigned long long>(request->slot28Rva));
        cleanup();
        return 0;
    }

    bool exact18 = false;
    bool exact28 = false;
    uintptr_t nearest18 = 0;
    uintptr_t nearest28 = 0;
    wchar_t nearest18Decorated[768]{};
    wchar_t nearest28Decorated[768]{};

    const uintptr_t base =
        reinterpret_cast<uintptr_t>(request->module);
    const uintptr_t target18 =
        reinterpret_cast<uintptr_t>(request->slot18);
    const uintptr_t target28 =
        reinterpret_cast<uintptr_t>(request->slot28);

    do {
        PCWSTR decorated = symbol.symbolDecorated;
        if (!decorated || !*decorated) {
            decorated = symbol.symbol;
        }
        if (!decorated || !*decorated || !symbol.address) {
            continue;
        }

        const uintptr_t address =
            reinterpret_cast<uintptr_t>(symbol.address);

        if (request->slot18 && symbol.address == request->slot18) {
            exact18 = true;
            Wh_Log(
                L"[stockprobe/platform-symbol] exact owner PDB symbol "
                L"ILockAppHostPlatform::GetLockAppHost(+0x18) owner=%s "
                L"target=%p rva=0x%08llX decorated=%s",
                request->modulePath[0] ? request->modulePath : L"<unknown>",
                request->slot18,
                static_cast<unsigned long long>(request->slot18Rva),
                decorated);
        }

        if (request->slot28 && symbol.address == request->slot28) {
            exact28 = true;
            Wh_Log(
                L"[stockprobe/platform-symbol] exact owner PDB symbol "
                L"ILockAppHostPlatform::IsWindowInLockZBand(+0x28) owner=%s "
                L"target=%p rva=0x%08llX decorated=%s",
                request->modulePath[0] ? request->modulePath : L"<unknown>",
                request->slot28,
                static_cast<unsigned long long>(request->slot28Rva),
                decorated);
        }

        if (request->slot18 &&
            address >= base &&
            address <= target18 &&
            address > nearest18) {
            nearest18 = address;
            wcsncpy_s(
                nearest18Decorated,
                ARRAYSIZE(nearest18Decorated),
                decorated,
                _TRUNCATE);
        }

        if (request->slot28 &&
            address >= base &&
            address <= target28 &&
            address > nearest28) {
            nearest28 = address;
            wcsncpy_s(
                nearest28Decorated,
                ARRAYSIZE(nearest28Decorated),
                decorated,
                _TRUNCATE);
        }
    } while (Wh_FindNextSymbol(search, &symbol));

    Wh_FindCloseSymbol(search);

    if (request->slot18 && !exact18) {
        if (nearest18 && nearest18Decorated[0]) {
            Wh_Log(
                L"[stockprobe/platform-symbol] no exact +0x18 symbol; "
                L"nearest lower owner=%s targetRva=0x%08llX "
                L"symbolRva=0x%08llX delta=0x%llX decorated=%s",
                request->modulePath[0] ? request->modulePath : L"<unknown>",
                static_cast<unsigned long long>(request->slot18Rva),
                static_cast<unsigned long long>(nearest18 - base),
                static_cast<unsigned long long>(target18 - nearest18),
                nearest18Decorated);
        } else {
            Wh_Log(
                L"[stockprobe/platform-symbol] no public +0x18 owner symbol "
                L"owner=%s rva=0x%08llX",
                request->modulePath[0] ? request->modulePath : L"<unknown>",
                static_cast<unsigned long long>(request->slot18Rva));
        }
    }

    if (request->slot28 && !exact28) {
        if (nearest28 && nearest28Decorated[0]) {
            Wh_Log(
                L"[stockprobe/platform-symbol] no exact +0x28 symbol; "
                L"nearest lower owner=%s targetRva=0x%08llX "
                L"symbolRva=0x%08llX delta=0x%llX decorated=%s",
                request->modulePath[0] ? request->modulePath : L"<unknown>",
                static_cast<unsigned long long>(request->slot28Rva),
                static_cast<unsigned long long>(nearest28 - base),
                static_cast<unsigned long long>(target28 - nearest28),
                nearest28Decorated);
        } else {
            Wh_Log(
                L"[stockprobe/platform-symbol] no public +0x28 owner symbol "
                L"owner=%s rva=0x%08llX",
                request->modulePath[0] ? request->modulePath : L"<unknown>",
                static_cast<unsigned long long>(request->slot28Rva));
        }
    }

    cleanup();
    return 0;
}

void QueuePlatformHostSymbolResolution(
    void* slot18,
    void* slot28)
{
    if (g_processRole != ProcessRole::BrokerServer ||
        (!slot18 && !slot28)) {
        return;
    }

    bool expected = false;
    if (!g_platformHostSymbolResolutionQueued.compare_exchange_strong(
            expected, true,
            std::memory_order_acq_rel)) {
        return;
    }

    const void* const anchor = slot18 ? slot18 : slot28;
    HMODULE owner = nullptr;
    if (!GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
            reinterpret_cast<LPCWSTR>(anchor),
            &owner) ||
        !owner) {
        Wh_Log(
            L"[stockprobe/platform-symbol] owner lookup failed "
            L"slot18=%p slot28=%p err=%lu",
            slot18, slot28, GetLastError());
        return;
    }

    HMODULE owner28 = nullptr;
    if (slot28) {
        GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(slot28),
            &owner28);
    }

    if (slot18 && slot28 && owner28 && owner28 != owner) {
        Wh_Log(
            L"[stockprobe/platform-symbol] owner mismatch "
            L"slot18=%p owner18=%p slot28=%p owner28=%p; "
            L"resolving +0x18 owner only",
            slot18, owner, slot28, owner28);
        slot28 = nullptr;
    }

    auto* const request =
        static_cast<PlatformHostSymbolRequest*>(
            HeapAlloc(
                GetProcessHeap(),
                HEAP_ZERO_MEMORY,
                sizeof(PlatformHostSymbolRequest)));
    if (!request) {
        FreeLibrary(owner);
        return;
    }

    request->module = owner;
    request->slot18 = slot18;
    request->slot28 = slot28;
    request->slot18Rva =
        slot18
            ? reinterpret_cast<uintptr_t>(slot18) -
                reinterpret_cast<uintptr_t>(owner)
            : 0;
    request->slot28Rva =
        slot28
            ? reinterpret_cast<uintptr_t>(slot28) -
                reinterpret_cast<uintptr_t>(owner)
            : 0;

    GetModuleFileNameW(
        owner,
        request->modulePath,
        ARRAYSIZE(request->modulePath));

    const BYTE* const base =
        reinterpret_cast<const BYTE*>(owner);
    const auto* const dos =
        reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic == IMAGE_DOS_SIGNATURE &&
        dos->e_lfanew > 0) {
        const auto* const nt =
            reinterpret_cast<const IMAGE_NT_HEADERS64*>(
                base + dos->e_lfanew);
        if (nt->Signature == IMAGE_NT_SIGNATURE) {
            request->timeDateStamp =
                nt->FileHeader.TimeDateStamp;
            request->sizeOfImage =
                nt->OptionalHeader.SizeOfImage;
        }
    }

    HANDLE thread = CreateThread(
        nullptr,
        0,
        ResolvePlatformHostSymbolsThreadProc,
        request,
        0,
        nullptr);
    if (!thread) {
        FreeLibrary(owner);
        HeapFree(GetProcessHeap(), 0, request);
        return;
    }

    HANDLE prev = g_platformHostSymbolThread.exchange(
        thread, std::memory_order_acq_rel);
    if (prev) {
        CloseHandle(prev);
    }
}

bool ValidateLockAppBrokerPlatformHostMap(
    void* vtable,
    void* slot18,
    void* slot28,
    HMODULE owner)
{
    if (!vtable || !slot18 || !slot28 || !owner) {
        return false;
    }

    const uintptr_t base =
        reinterpret_cast<uintptr_t>(owner);
    const uintptr_t vtableAddress =
        reinterpret_cast<uintptr_t>(vtable);
    const uintptr_t slot18Address =
        reinterpret_cast<uintptr_t>(slot18);
    const uintptr_t slot28Address =
        reinterpret_cast<uintptr_t>(slot28);

    const auto* dos =
        reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) {
        return false;
    }

    const auto* nt =
        reinterpret_cast<const IMAGE_NT_HEADERS64*>(
            base + static_cast<uintptr_t>(dos->e_lfanew));
    if (nt->Signature != IMAGE_NT_SIGNATURE) {
        return false;
    }

    if (nt->FileHeader.TimeDateStamp !=
            LOCKAPPBROKER_EXPECTED_TIMESTAMP ||
        nt->OptionalHeader.SizeOfImage !=
            LOCKAPPBROKER_EXPECTED_SIZE_OF_IMAGE) {
        return false;
    }

    if (vtableAddress < base ||
        slot18Address < base ||
        slot28Address < base) {
        return false;
    }

    return
        vtableAddress - base ==
            RVA_LOCKAPPBROKER_ILOCKAPPHOSTPLATFORM_VTABLE &&
        slot18Address - base ==
            RVA_LOCKAPPBROKER_GET_LOCK_APP_HOST &&
        slot28Address - base ==
            RVA_LOCKAPPBROKER_IS_WINDOW_IN_LOCK_ZBAND;
}

HRESULT __fastcall ProviderGetLockPlatformHost_Hook(
    void** outPlatformHost)
{
    void* const caller =
        SL_CAPTURE_RETURN_ADDRESS();
    const uintptr_t callerRva =
        ProviderRvaFromAddress(caller);
    const uintptr_t directCallRva =
        ProviderDirectCallRvaFromReturnAddress(
            caller,
            RVA_PROVIDER_PLATFORM_GET_LOCK_PLATFORM_HOST);
    const unsigned long callNumber =
        g_providerGetLockPlatformHostCalls.fetch_add(
            1, std::memory_order_relaxed) + 1;

    if (g_stockProbeLogging) {
        Wh_Log(
            L"[stockprobe/platforminterop] t=%llu tid=%lu "
            L"ENTER _GetLockPlatformHost #%lu out=%p "
            L"caller=%p providerReturnRva=0x%08llX "
            L"providerDirectCallRva=0x%08llX mode=%s",
            Tick(), GetCurrentThreadId(),
            callNumber,
            outPlatformHost,
            caller,
            static_cast<unsigned long long>(callerRva),
            static_cast<unsigned long long>(directCallRva),
            g_processRole == ProcessRole::BrokerServer
                ? L"broker-server"
                : (g_bridgeEnabled.load(std::memory_order_acquire)
                    ? L"standalone-lab"
                    : L"stock/other"));
    }

    const HRESULT hr =
        g_providerGetLockPlatformHostOriginal(outPlatformHost);

    void* const platformHost =
        outPlatformHost ? *outPlatformHost : nullptr;
    void* vtable = nullptr;
    void* slot18 = nullptr;
    void* slot28 = nullptr;

    if (SUCCEEDED(hr) && platformHost) {
        vtable =
            *reinterpret_cast<void**>(platformHost);
        if (vtable) {
            slot18 =
                *reinterpret_cast<void**>(
                    reinterpret_cast<BYTE*>(vtable) + 0x18);
            slot28 =
                *reinterpret_cast<void**>(
                    reinterpret_cast<BYTE*>(vtable) + 0x28);
        }
    }

    if (g_providerInsideGetLockAppHost) {
        g_providerNestedPlatformSeen = true;
        g_providerNestedPlatformHr = hr;
        g_providerNestedPlatformHost = platformHost;
        g_providerNestedPlatformSlot18 = slot18;
    }

    if (g_stockProbeLogging) {
        HMODULE slot18Owner = nullptr;
        HMODULE slot28Owner = nullptr;
        uintptr_t slot18OwnerRva = 0;
        uintptr_t slot28OwnerRva = 0;
        wchar_t slot18OwnerPath[MAX_PATH]{};
        wchar_t slot28OwnerPath[MAX_PATH]{};

        DescribeAddressOwner(
            slot18,
            &slot18Owner,
            &slot18OwnerRva,
            slot18OwnerPath,
            ARRAYSIZE(slot18OwnerPath));
        DescribeAddressOwner(
            slot28,
            &slot28Owner,
            &slot28OwnerRva,
            slot28OwnerPath,
            ARRAYSIZE(slot28OwnerPath));

        QueuePlatformHostSymbolResolution(slot18, slot28);

        const bool exactPlatformMap =
            slot18Owner &&
            slot18Owner == slot28Owner &&
            ValidateLockAppBrokerPlatformHostMap(
                vtable,
                slot18,
                slot28,
                slot18Owner);

        Wh_Log(
            L"[stockprobe/platforminterop] t=%llu tid=%lu "
            L"LEAVE _GetLockPlatformHost #%lu hr=0x%08X "
            L"platformHost=%p vtable=%p "
            L"GetLockAppHost(+0x18)=%p owner18=%p owner18Rva=0x%08llX owner18Path=%s "
            L"IsWindowInLockZBand(+0x28)=%p owner28=%p owner28Rva=0x%08llX owner28Path=%s "
            L"exactILockAppHostPlatformMap=%u nestedInGetLockAppHost=%u",
            Tick(), GetCurrentThreadId(),
            callNumber,
            static_cast<unsigned int>(hr),
            platformHost,
            vtable,
            slot18,
            slot18Owner,
            static_cast<unsigned long long>(slot18OwnerRva),
            slot18OwnerPath[0] ? slot18OwnerPath : L"<unknown>",
            slot28,
            slot28Owner,
            static_cast<unsigned long long>(slot28OwnerRva),
            slot28OwnerPath[0] ? slot28OwnerPath : L"<unknown>",
            exactPlatformMap ? 1u : 0u,
            g_providerInsideGetLockAppHost ? 1u : 0u);
    }

    return hr;
}

HRESULT __fastcall ProviderGetLockAppHost_Hook(
    void** outLockAppHost)
{
    void* const caller =
        SL_CAPTURE_RETURN_ADDRESS();
    const uintptr_t callerRva =
        ProviderRvaFromAddress(caller);
    const uintptr_t directCallRva =
        ProviderDirectCallRvaFromReturnAddress(
            caller,
            RVA_PROVIDER_PLATFORM_GET_LOCK_APP_HOST);
    const unsigned long callNumber =
        g_providerGetLockAppHostCalls.fetch_add(
            1, std::memory_order_relaxed) + 1;

    const bool previousInside =
        g_providerInsideGetLockAppHost;
    const bool previousNestedSeen =
        g_providerNestedPlatformSeen;
    const HRESULT previousNestedHr =
        g_providerNestedPlatformHr;
    void* const previousNestedHost =
        g_providerNestedPlatformHost;
    void* const previousNestedSlot18 =
        g_providerNestedPlatformSlot18;

    g_providerInsideGetLockAppHost = true;
    g_providerNestedPlatformSeen = false;
    g_providerNestedPlatformHr = E_UNEXPECTED;
    g_providerNestedPlatformHost = nullptr;
    g_providerNestedPlatformSlot18 = nullptr;

    if (g_stockProbeLogging) {
        Wh_Log(
            L"[stockprobe/platforminterop] t=%llu tid=%lu "
            L"ENTER GetLockAppHost #%lu out=%p caller=%p "
            L"providerReturnRva=0x%08llX providerDirectCallRva=0x%08llX "
            L"mode=%s",
            Tick(), GetCurrentThreadId(),
            callNumber,
            outLockAppHost,
            caller,
            static_cast<unsigned long long>(callerRva),
            static_cast<unsigned long long>(directCallRva),
            g_processRole == ProcessRole::BrokerServer
                ? L"broker-server"
                : (g_bridgeEnabled.load(std::memory_order_acquire)
                    ? L"standalone-lab"
                    : L"stock/other"));
    }

    const HRESULT hr =
        g_providerGetLockAppHostOriginal(outLockAppHost);

    const bool nestedSeen =
        g_providerNestedPlatformSeen;
    const HRESULT nestedHr =
        g_providerNestedPlatformHr;
    void* const nestedHost =
        g_providerNestedPlatformHost;
    void* const nestedSlot18 =
        g_providerNestedPlatformSlot18;

    g_providerInsideGetLockAppHost = previousInside;
    g_providerNestedPlatformSeen = previousNestedSeen;
    g_providerNestedPlatformHr = previousNestedHr;
    g_providerNestedPlatformHost = previousNestedHost;
    g_providerNestedPlatformSlot18 = previousNestedSlot18;

    if (g_stockProbeLogging) {
        PCWSTR reduction = L"unresolved";
        if (nestedSeen) {
            if (FAILED(nestedHr)) {
                reduction = L"_GetLockPlatformHost failed";
            } else if (FAILED(hr)) {
                reduction =
                    static_cast<unsigned int>(hr) == 0x8007139Fu
                        ? L"platform-host +0x18 rejected view: ERROR_INVALID_STATE"
                        : L"platform-host +0x18 returned failure";
            } else {
                reduction = L"platform-host +0x18 succeeded";
            }
        }

        Wh_Log(
            L"[stockprobe/platforminterop] t=%llu tid=%lu "
            L"LEAVE GetLockAppHost #%lu hr=0x%08X lockAppHost=%p "
            L"nestedPlatformSeen=%u nestedPlatformHr=0x%08X "
            L"nestedPlatformHost=%p nestedSlot+0x18=%p "
            L"reduction=%s",
            Tick(), GetCurrentThreadId(),
            callNumber,
            static_cast<unsigned int>(hr),
            outLockAppHost ? *outLockAppHost : nullptr,
            nestedSeen ? 1u : 0u,
            static_cast<unsigned int>(nestedHr),
            nestedHost,
            nestedSlot18,
            reduction);
    }

    return hr;
}

HRESULT __fastcall ProviderCreateLockApplicationHost_Hook(
    void* self,
    void** outHost)
{
    void* const caller =
        SL_CAPTURE_RETURN_ADDRESS();
    const uintptr_t callerRva =
        ProviderRvaFromAddress(caller);

    if (g_stockProbeLogging) {
        Wh_Log(
            L"[stockprobe/provider] t=%llu tid=%lu "
            L"ENTER CLockFrameworkBrokerFactory::CreateLockApplicationHost "
            L"this=%p out=%p caller=%p providerReturnRva=0x%08llX",
            Tick(), GetCurrentThreadId(), self, outHost,
            caller,
            static_cast<unsigned long long>(callerRva));
    }

    const HRESULT hr =
        g_providerCreateLockApplicationHostOriginal(
            self, outHost);

    if (g_stockProbeLogging) {
        Wh_Log(
            L"[stockprobe/provider] t=%llu tid=%lu "
            L"LEAVE CreateLockApplicationHost "
            L"hr=0x%08X host=%p",
            Tick(), GetCurrentThreadId(),
            static_cast<unsigned int>(hr),
            outHost ? *outHost : nullptr);
    }

    return hr;
}

HRESULT __fastcall ProviderValidateCaller_Hook(
    void* self,
    unsigned char* valid)
{
    void* const caller =
        SL_CAPTURE_RETURN_ADDRESS();
    const uintptr_t callerRva =
        ProviderRvaFromAddress(caller);

    if (g_stockProbeLogging) {
        Wh_Log(
            L"[stockprobe/provider] t=%llu tid=%lu "
            L"ENTER CLockFrameworkBrokerFactory::ValidateCaller "
            L"this=%p outValid=%p caller=%p providerReturnRva=0x%08llX",
            Tick(), GetCurrentThreadId(), self, valid,
            caller,
            static_cast<unsigned long long>(callerRva));
    }

    const HRESULT hr =
        g_providerValidateCallerOriginal(self, valid);

    if (g_stockProbeLogging) {
        Wh_Log(
            L"[stockprobe/provider] t=%llu tid=%lu "
            L"LEAVE ValidateCaller "
            L"hr=0x%08X valid=%u",
            Tick(), GetCurrentThreadId(),
            static_cast<unsigned int>(hr),
            valid ? static_cast<unsigned int>(*valid) : 0xFFFFFFFFu);
    }

    return hr;
}

bool IsLockApplicationHostWindowServiceGuid(
    const GUID* guid)
{
    return guid &&
        GuidEqual(
            *guid,
            kLockApplicationHostWindowServiceGuid);
}

HRESULT __fastcall CoreQueryWindowService_Hook(
    HWND hwnd,
    const GUID* serviceGuid,
    const GUID* iid,
    void** outObject)
{
    const bool interesting =
        IsLockApplicationHostWindowServiceGuid(serviceGuid);
    void* const caller =
        SL_CAPTURE_RETURN_ADDRESS();
    const uintptr_t callerRva =
        ProviderRvaFromAddress(caller);
    const uintptr_t importCallRva =
        ProviderRipIndirectCallRvaFromReturnAddress(caller);
    const unsigned long callNumber =
        interesting
            ? g_providerQueryCalls.fetch_add(
                1, std::memory_order_relaxed) + 1
            : 0;

    const bool logInitial =
        g_stockProbeLogging && interesting && callNumber <= 6;

    if (logInitial) {
        Wh_Log(
            L"[stockprobe/provider] t=%llu tid=%lu "
            L"ENTER CoreQueryWindowService #%lu "
            L"hwnd=%p iidMatchesService=%u out=%p "
            L"caller=%p providerReturnRva=0x%08llX "
            L"providerCallRva=0x%08llX",
            Tick(), GetCurrentThreadId(),
            callNumber,
            hwnd,
            iid && GuidEqual(*iid, kLockApplicationHostWindowServiceGuid)
                ? 1u : 0u,
            outObject,
            caller,
            static_cast<unsigned long long>(callerRva),
            static_cast<unsigned long long>(importCallRva));
    } else if (g_stockProbeLogging && interesting && callNumber == 7) {
        Wh_Log(
            L"[stockprobe/provider] CoreQueryWindowService unchanged-call "
            L"logging suppressed after #6; later non-null results remain visible");
    }

    const HRESULT hr =
        g_coreQueryWindowServiceOriginal(
            hwnd, serviceGuid, iid, outObject);

    const void* const object =
        outObject ? *outObject : nullptr;
    const bool lateNonNull =
        g_stockProbeLogging && interesting &&
        callNumber > 6 && object != nullptr;

    if (logInitial || lateNonNull) {
        Wh_Log(
            L"[stockprobe/provider] t=%llu tid=%lu "
            L"LEAVE CoreQueryWindowService #%lu "
            L"hr=0x%08X object=%p providerReturnRva=0x%08llX "
            L"providerCallRva=0x%08llX%s",
            Tick(), GetCurrentThreadId(),
            callNumber,
            static_cast<unsigned int>(hr),
            object,
            static_cast<unsigned long long>(callerRva),
            static_cast<unsigned long long>(importCallRva),
            lateNonNull ? L" [late-non-null]" : L"");
    }

    return hr;
}

HRESULT __fastcall CoreRegisterWindowService_Hook(
    HWND hwnd,
    const GUID* serviceGuid,
    void* serviceObject)
{
    const bool interesting =
        IsLockApplicationHostWindowServiceGuid(serviceGuid);
    void* const caller =
        SL_CAPTURE_RETURN_ADDRESS();
    const uintptr_t callerRva =
        ProviderRvaFromAddress(caller);
    const uintptr_t importCallRva =
        ProviderRipIndirectCallRvaFromReturnAddress(caller);
    const unsigned long callNumber =
        interesting
            ? g_providerRegisterCalls.fetch_add(
                1, std::memory_order_relaxed) + 1
            : 0;

    if (g_stockProbeLogging && interesting) {
        Wh_Log(
            L"[stockprobe/provider] t=%llu tid=%lu "
            L"ENTER CoreRegisterWindowService #%lu "
            L"hwnd=%p service=%p "
            L"caller=%p providerReturnRva=0x%08llX "
            L"providerCallRva=0x%08llX",
            Tick(), GetCurrentThreadId(),
            callNumber,
            hwnd, serviceObject,
            caller,
            static_cast<unsigned long long>(callerRva),
            static_cast<unsigned long long>(importCallRva));
    }

    const HRESULT hr =
        g_coreRegisterWindowServiceOriginal(
            hwnd, serviceGuid, serviceObject);

    if (g_stockProbeLogging && interesting) {
        Wh_Log(
            L"[stockprobe/provider] t=%llu tid=%lu "
            L"LEAVE CoreRegisterWindowService #%lu "
            L"hr=0x%08X providerReturnRva=0x%08llX "
            L"providerCallRva=0x%08llX",
            Tick(), GetCurrentThreadId(),
            callNumber,
            static_cast<unsigned int>(hr),
            static_cast<unsigned long long>(callerRva),
            static_cast<unsigned long long>(importCallRva));
    }

    return hr;
}

HRESULT __fastcall CoreUnregisterWindowService_Hook(
    HWND hwnd,
    const GUID* serviceGuid)
{
    const bool interesting =
        IsLockApplicationHostWindowServiceGuid(serviceGuid);
    void* const caller =
        SL_CAPTURE_RETURN_ADDRESS();
    const uintptr_t callerRva =
        ProviderRvaFromAddress(caller);
    const uintptr_t importCallRva =
        ProviderRipIndirectCallRvaFromReturnAddress(caller);
    const unsigned long callNumber =
        interesting
            ? g_providerUnregisterCalls.fetch_add(
                1, std::memory_order_relaxed) + 1
            : 0;

    if (g_stockProbeLogging && interesting) {
        Wh_Log(
            L"[stockprobe/provider] t=%llu tid=%lu "
            L"ENTER CoreUnregisterWindowService #%lu "
            L"hwnd=%p caller=%p providerReturnRva=0x%08llX "
            L"providerCallRva=0x%08llX",
            Tick(), GetCurrentThreadId(),
            callNumber,
            hwnd,
            caller,
            static_cast<unsigned long long>(callerRva),
            static_cast<unsigned long long>(importCallRva));
    }

    const HRESULT hr =
        g_coreUnregisterWindowServiceOriginal(
            hwnd, serviceGuid);

    if (g_stockProbeLogging && interesting) {
        Wh_Log(
            L"[stockprobe/provider] t=%llu tid=%lu "
            L"LEAVE CoreUnregisterWindowService #%lu "
            L"hr=0x%08X providerReturnRva=0x%08llX "
            L"providerCallRva=0x%08llX",
            Tick(), GetCurrentThreadId(),
            callNumber,
            static_cast<unsigned int>(hr),
            static_cast<unsigned long long>(callerRva),
            static_cast<unsigned long long>(importCallRva));
    }

    return hr;
}

bool QueueExactTargetHook(
    void* target,
    void* hook,
    void** original,
    PCWSTR name)
{
    if (!target || !hook || !original) {
        Wh_Log(
            L"[stockprobe/provider] FAIL CLOSED: "
            L"null target for %s",
            name);
        return false;
    }

    if (!Wh_SetFunctionHook(target, hook, original)) {
        Wh_Log(
            L"[stockprobe/provider] FAIL CLOSED: "
            L"Wh_SetFunctionHook(%s) failed target=%p",
            name, target);
        return false;
    }

    Wh_Log(
        L"[stockprobe/provider] queued %s target=%p",
        name, target);
    return true;
}

BYTE* CaptureProviderOriginalImage(
    HMODULE provider,
    PCWSTR roleLabel)
{
    if (!provider) {
        return nullptr;
    }

    BYTE* const snapshot =
        static_cast<BYTE*>(
            HeapAlloc(
                GetProcessHeap(),
                0,
                kProviderExpectedSizeOfImage));

    if (!snapshot) {
        Wh_Log(
            L"[stockprobe/provider-cfg] %s original-image snapshot "
            L"allocation failed; runtime hooks will still arm and "
            L"bulk static diagnostics will be skipped",
            roleLabel ? roleLabel : L"provider");
        return nullptr;
    }

    std::memset(snapshot, 0, kProviderExpectedSizeOfImage);

    const BYTE* const liveBase =
        reinterpret_cast<const BYTE*>(provider);
    SIZE_T copiedBytes = 0;
    SIZE_T offset = 0;

    while (offset < kProviderExpectedSizeOfImage) {
        MEMORY_BASIC_INFORMATION mbi{};
        if (VirtualQuery(
                liveBase + offset,
                &mbi,
                sizeof(mbi)) != sizeof(mbi)) {
            Wh_Log(
                L"[stockprobe/provider-cfg] %s original-image snapshot "
                L"VirtualQuery failed offset=0x%08llX err=%lu; "
                L"bulk static diagnostics will be skipped",
                roleLabel ? roleLabel : L"provider",
                static_cast<unsigned long long>(offset),
                GetLastError());
            HeapFree(GetProcessHeap(), 0, snapshot);
            return nullptr;
        }

        const uintptr_t regionStart =
            reinterpret_cast<uintptr_t>(mbi.BaseAddress);
        const uintptr_t imageStart =
            reinterpret_cast<uintptr_t>(liveBase);
        const uintptr_t current = imageStart + offset;
        const uintptr_t regionEnd = regionStart + mbi.RegionSize;
        const uintptr_t imageEnd =
            imageStart + kProviderExpectedSizeOfImage;
        const uintptr_t copyEnd =
            regionEnd < imageEnd ? regionEnd : imageEnd;

        if (copyEnd <= current) {
            HeapFree(GetProcessHeap(), 0, snapshot);
            return nullptr;
        }

        const SIZE_T chunk =
            static_cast<SIZE_T>(copyEnd - current);
        const DWORD protection = mbi.Protect & 0xFFu;
        const bool readable =
            mbi.State == MEM_COMMIT &&
            (mbi.Protect & PAGE_GUARD) == 0 &&
            protection != PAGE_NOACCESS;

        if (readable) {
            std::memcpy(snapshot + offset, liveBase + offset, chunk);
            copiedBytes += chunk;
        }

        offset += chunk;
    }

    Wh_Log(
        L"[stockprobe/provider-cfg] %s original-image snapshot captured "
        L"imageBytes=0x%08lX readableBytes=0x%08llX before hook application",
        roleLabel ? roleLabel : L"provider",
        static_cast<unsigned long>(kProviderExpectedSizeOfImage),
        static_cast<unsigned long long>(copiedBytes));

    return snapshot;
}

void FreeProviderOriginalImage(BYTE*& snapshot)
{
    if (!snapshot) {
        return;
    }

    HeapFree(GetProcessHeap(), 0, snapshot);
    snapshot = nullptr;
}

DWORD WINAPI ProviderProbeInstallThreadProc(void*)
{
    // GetPrivateLockScreenInfo has already returned before this thread is
    // scheduled.  At that point the provider and its twinapi dependency
    // should be present.  Give loader cleanup a brief bounded window.
    HMODULE provider = nullptr;
    HMODULE twinApi = nullptr;

    for (unsigned int i = 0; i < 200; ++i) {
        provider =
            GetModuleHandleW(
                L"Windows.ApplicationModel.LockScreen.dll");
        twinApi =
            GetModuleHandleW(L"twinapi.appcore.dll");

        if (provider && twinApi) {
            break;
        }

        Sleep(5);
    }

    if (!provider || !twinApi) {
        Wh_Log(
            L"[stockprobe/provider] FAIL CLOSED: "
            L"provider modules did not appear in bounded wait "
            L"provider=%p twinapi=%p",
            provider, twinApi);
        return 0;
    }

    if (!ValidateAuxiliaryModuleIdentity(
            provider,
            kProviderExpectedTimestamp,
            kProviderExpectedSizeOfImage,
            kProviderExpectedPdbGuid,
            kProviderExpectedPdbAge,
            L"Windows.ApplicationModel.LockScreen.dll") ||
        !ValidateAuxiliaryModuleIdentity(
            twinApi,
            kTwinApiExpectedTimestamp,
            kTwinApiExpectedSizeOfImage,
            kTwinApiExpectedPdbGuid,
            kTwinApiExpectedPdbAge,
            L"twinapi.appcore.dll")) {
        return 0;
    }

    const BYTE* const providerBase =
        reinterpret_cast<const BYTE*>(provider);

    const GUID* const liveServiceGuid =
        reinterpret_cast<const GUID*>(
            providerBase + RVA_PROVIDER_WINDOW_SERVICE_GUID);

    if (!GuidEqual(
            *liveServiceGuid,
            kLockApplicationHostWindowServiceGuid)) {
        Wh_Log(
            L"[stockprobe/provider] FAIL CLOSED: "
            L"provider window-service GUID mismatch");
        return 0;
    }

    void* const ordinal7 =
        reinterpret_cast<void*>(
            GetProcAddress(
                twinApi,
                reinterpret_cast<LPCSTR>(
                    static_cast<ULONG_PTR>(
                        kOrdinalCoreQueryWindowService))));
    void* const ordinal6 =
        reinterpret_cast<void*>(
            GetProcAddress(
                twinApi,
                reinterpret_cast<LPCSTR>(
                    static_cast<ULONG_PTR>(
                        kOrdinalCoreRegisterWindowService))));
    void* const ordinal9 =
        reinterpret_cast<void*>(
            GetProcAddress(
                twinApi,
                reinterpret_cast<LPCSTR>(
                    static_cast<ULONG_PTR>(
                        kOrdinalCoreUnregisterWindowService))));

    BYTE* const twinBase =
        reinterpret_cast<BYTE*>(twinApi);

    if (ordinal7 !=
            twinBase + RVA_TWINAPI_CORE_QUERY_WINDOW_SERVICE ||
        ordinal6 !=
            twinBase + RVA_TWINAPI_CORE_REGISTER_WINDOW_SERVICE ||
        ordinal9 !=
            twinBase + RVA_TWINAPI_CORE_UNREGISTER_WINDOW_SERVICE) {
        Wh_Log(
            L"[stockprobe/provider] FAIL CLOSED: "
            L"twinapi ordinal/RVA validation failed "
            L"ord7=%p ord6=%p ord9=%p",
            ordinal7, ordinal6, ordinal9);
        return 0;
    }

    g_providerModule = provider;
    g_twinApiModule = twinApi;

    // v0.3.52: take a fast immutable copy before touching any provider
    // entrypoint. The natural-call hooks are applied first; the expensive
    // static map is emitted later from this original-byte snapshot.
    BYTE* originalSnapshot =
        g_stockProbeLogging
            ? CaptureProviderOriginalImage(provider, L"LockApp")
            : nullptr;

    BYTE* const base =
        reinterpret_cast<BYTE*>(provider);

    bool ok = true;

    ok &= QueueExactTargetHook(
        base + RVA_PROVIDER_GET_CURRENT_INTERNAL,
        reinterpret_cast<void*>(
            &ProviderGetCurrentInternal_Hook),
        reinterpret_cast<void**>(
            &g_providerGetCurrentInternalOriginal),
        L"CLockApplicationHostFactory::_GetForCurrentViewInternal");

    ok &= QueueExactTargetHook(
        base + RVA_PROVIDER_BRANCH_SELECTOR,
        reinterpret_cast<void*>(
            &ProviderBranchSelector_Hook),
        reinterpret_cast<void**>(
            &g_providerBranchSelectorOriginal),
        L"provider internal branch helper RVA 0x2CB78");

    ok &= QueueExactTargetHook(
        base + RVA_PROVIDER_FAST_CHECK,
        reinterpret_cast<void*>(
            &ProviderFastCheck_Hook),
        reinterpret_cast<void**>(
            &g_providerFastCheckOriginal),
        L"CLockApplicationHostFactory::_FastCheckLockedAndDefaultLockApp");

    ok &= QueueExactTargetHook(
        base + RVA_PROVIDER_ENSURE_BROKER,
        reinterpret_cast<void*>(
            &ProviderEnsurePrivateBrokerStatics_Hook),
        reinterpret_cast<void**>(
            &g_providerEnsurePrivateBrokerStaticsOriginal),
        L"CLockApplicationHostFactory::_EnsurePrivateBrokerStatics");

    ok &= QueueExactTargetHook(
        base + RVA_PROVIDER_GET_COREWINDOW,
        reinterpret_cast<void*>(
            &ProviderGetCoreWindowHandle_Hook),
        reinterpret_cast<void**>(
            &g_providerGetCoreWindowHandleOriginal),
        L"CallerIdentity::GetCoreWindowHandleForCurrentThread");

    ok &= QueueExactTargetHook(
        base + RVA_PROVIDER_PLATFORM_GET_LOCK_PLATFORM_HOST,
        reinterpret_cast<void*>(
            &ProviderGetLockPlatformHost_Hook),
        reinterpret_cast<void**>(
            &g_providerGetLockPlatformHostOriginal),
        L"PlatformInteropLockAppHost::_GetLockPlatformHost");

    ok &= QueueExactTargetHook(
        base + RVA_PROVIDER_PLATFORM_GET_LOCK_APP_HOST,
        reinterpret_cast<void*>(
            &ProviderGetLockAppHost_Hook),
        reinterpret_cast<void**>(
            &g_providerGetLockAppHostOriginal),
        L"PlatformInteropLockAppHost::GetLockAppHost");

    ok &= QueueExactTargetHook(
        base + RVA_PROVIDER_CREATE_HOST,
        reinterpret_cast<void*>(
            &ProviderCreateLockApplicationHost_Hook),
        reinterpret_cast<void**>(
            &g_providerCreateLockApplicationHostOriginal),
        L"CLockFrameworkBrokerFactory::CreateLockApplicationHost");

    ok &= QueueExactTargetHook(
        base + RVA_PROVIDER_VALIDATE_CALLER,
        reinterpret_cast<void*>(
            &ProviderValidateCaller_Hook),
        reinterpret_cast<void**>(
            &g_providerValidateCallerOriginal),
        L"CLockFrameworkBrokerFactory::ValidateCaller");

    ok &= QueueExactTargetHook(
        ordinal7,
        reinterpret_cast<void*>(
            &CoreQueryWindowService_Hook),
        reinterpret_cast<void**>(
            &g_coreQueryWindowServiceOriginal),
        L"twinapi!CoreQueryWindowService (ordinal 7)");

    ok &= QueueExactTargetHook(
        ordinal6,
        reinterpret_cast<void*>(
            &CoreRegisterWindowService_Hook),
        reinterpret_cast<void**>(
            &g_coreRegisterWindowServiceOriginal),
        L"twinapi!CoreRegisterWindowService (ordinal 6)");

    ok &= QueueExactTargetHook(
        ordinal9,
        reinterpret_cast<void*>(
            &CoreUnregisterWindowService_Hook),
        reinterpret_cast<void**>(
            &g_coreUnregisterWindowServiceOriginal),
        L"twinapi!CoreUnregisterWindowService (ordinal 9)");

    if (!ok) {
        Wh_Log(
            L"[stockprobe/provider] FAIL CLOSED: "
            L"one or more provider hooks could not be queued");
        FreeProviderOriginalImage(originalSnapshot);
        return 0;
    }

    Wh_ApplyHookOperations();

    g_providerProbeInstalled.store(
        true, std::memory_order_release);

    Wh_Log(
        L"[stockprobe/provider] READY: "
        L"12/12 provider/caller/window-service hooks active; "
        L"v0.3.52 early-arm natural-call observation active; "
        L"compact post-arm validation follows from original-image snapshot");

    if (g_stockProbeLogging && originalSnapshot) {
        LogProviderBrokerServerImplementationMap(
            provider, originalSnapshot);
        LogProviderBrokerValidationHelperMap(
            provider, originalSnapshot);
        LogProviderWindowServiceControlFlowMap(
            provider, originalSnapshot);
    }

    FreeProviderOriginalImage(originalSnapshot);
    return 0;
}


bool ValidateBrokerServerCriticalHookMap(HMODULE provider)
{
    if (!provider) {
        return false;
    }

    const BYTE* const base =
        reinterpret_cast<const BYTE*>(provider);

    bool ok = true;
    ok &= ValidateProviderDirectCallEdge(
        base,
        RVA_PROVIDER_CALL_CREATE_TO_VALIDATE,
        RVA_PROVIDER_VALIDATE_CALLER,
        L"critical CreateLockApplicationHost -> ValidateCaller");
    ok &= ValidateProviderDirectCallEdge(
        base,
        RVA_PROVIDER_CALL_VALIDATE_TO_GET_LOCK_APP_HOST,
        RVA_PROVIDER_PLATFORM_GET_LOCK_APP_HOST,
        L"critical ValidateCaller -> GetLockAppHost");
    ok &= ValidateProviderDirectCallEdge(
        base,
        RVA_PROVIDER_GET_LOCK_APP_CALL_GET_PLATFORM_HOST,
        RVA_PROVIDER_PLATFORM_GET_LOCK_PLATFORM_HOST,
        L"critical GetLockAppHost -> _GetLockPlatformHost");
    ok &= ValidateProviderExactBytes(
        base,
        RVA_PROVIDER_GET_LOCK_APP_PLATFORM_SLOT18_LOAD,
        kProviderGetLockAppSlot18Load,
        sizeof(kProviderGetLockAppSlot18Load),
        L"critical GetLockAppHost platform-host +0x18 load");
    ok &= ValidateProviderExactBytes(
        base,
        RVA_PROVIDER_GET_LOCK_APP_INVALID_STATE_LOAD,
        kProviderGetLockAppInvalidStateLoad,
        sizeof(kProviderGetLockAppInvalidStateLoad),
        L"critical GetLockAppHost ERROR_INVALID_STATE load");

    if (!ok) {
        Wh_Log(
            L"[stockprobe/broker-server] FAIL CLOSED: "
            L"critical exact-build broker-server map mismatch");
    }

    return ok;
}

bool InstallBrokerServerProviderHooks(HMODULE provider)
{
    if (!provider) {
        return false;
    }

    if (!ValidateAuxiliaryModuleIdentity(
            provider,
            kProviderExpectedTimestamp,
            kProviderExpectedSizeOfImage,
            kProviderExpectedPdbGuid,
            kProviderExpectedPdbAge,
            L"Windows.ApplicationModel.LockScreen.dll")) {
        return false;
    }

    g_providerModule = provider;

    // Fail closed on a compact exact-build map first. The large diagnostic
    // dump is intentionally deferred until the natural-call hooks are live.
    if (!ValidateBrokerServerCriticalHookMap(provider)) {
        return false;
    }

    BYTE* originalSnapshot =
        g_stockProbeLogging
            ? CaptureProviderOriginalImage(provider, L"RuntimeBroker")
            : nullptr;

    BYTE* const base = reinterpret_cast<BYTE*>(provider);
    bool ok = true;

    ok &= QueueExactTargetHook(
        base + RVA_PROVIDER_CREATE_HOST,
        reinterpret_cast<void*>(&ProviderCreateLockApplicationHost_Hook),
        reinterpret_cast<void**>(&g_providerCreateLockApplicationHostOriginal),
        L"CLockFrameworkBrokerFactory::CreateLockApplicationHost");

    ok &= QueueExactTargetHook(
        base + RVA_PROVIDER_VALIDATE_CALLER,
        reinterpret_cast<void*>(&ProviderValidateCaller_Hook),
        reinterpret_cast<void**>(&g_providerValidateCallerOriginal),
        L"CLockFrameworkBrokerFactory::ValidateCaller");

    ok &= QueueExactTargetHook(
        base + RVA_PROVIDER_GET_COREWINDOW,
        reinterpret_cast<void*>(&ProviderGetCoreWindowHandle_Hook),
        reinterpret_cast<void**>(&g_providerGetCoreWindowHandleOriginal),
        L"CallerIdentity::GetCoreWindowHandleForCurrentThread");

    ok &= QueueExactTargetHook(
        base + RVA_PROVIDER_PLATFORM_GET_LOCK_APP_HOST,
        reinterpret_cast<void*>(&ProviderGetLockAppHost_Hook),
        reinterpret_cast<void**>(&g_providerGetLockAppHostOriginal),
        L"PlatformInteropLockAppHost::GetLockAppHost");

    ok &= QueueExactTargetHook(
        base + RVA_PROVIDER_PLATFORM_GET_LOCK_PLATFORM_HOST,
        reinterpret_cast<void*>(&ProviderGetLockPlatformHost_Hook),
        reinterpret_cast<void**>(&g_providerGetLockPlatformHostOriginal),
        L"PlatformInteropLockAppHost::_GetLockPlatformHost");

    if (!ok) {
        Wh_Log(
            L"[stockprobe/broker-server] FAIL CLOSED: "
            L"one or more exact broker-server hooks could not be queued");
        FreeProviderOriginalImage(originalSnapshot);
        return false;
    }

    Wh_ApplyHookOperations();

    Wh_Log(
        L"[stockprobe/broker-server] READY: 5/5 exact provider broker-server "
        L"hooks active in pid=%lu; all pass-through/observation-only; "
        L"compact static validation follows after arm",
        GetCurrentProcessId());

    if (g_stockProbeLogging && originalSnapshot) {
        // Static diagnostics only, now after the hooks are active, but read
        // from the immutable pre-hook image snapshot.
        LogProviderBrokerValidationHelperMap(
            provider, originalSnapshot);
    }

    FreeProviderOriginalImage(originalSnapshot);
    return true;
}

void ScheduleProviderProbeInstall()
{
    if (g_providerProbeInstalled.load(
            std::memory_order_acquire)) {
        return;
    }

    bool expected = false;
    if (!g_providerProbeInstallScheduled.compare_exchange_strong(
            expected, true,
            std::memory_order_acq_rel)) {
        return;
    }

    g_providerProbeInstallThread =
        CreateThread(
            nullptr,
            0,
            ProviderProbeInstallThreadProc,
            nullptr,
            0,
            nullptr);

    if (!g_providerProbeInstallThread) {
        g_providerProbeInstallScheduled.store(
            false, std::memory_order_release);

        Wh_Log(
            L"[stockprobe/provider] FAIL CLOSED: "
            L"CreateThread(provider installer) failed err=%lu",
            GetLastError());
    } else {
        Wh_Log(
            L"[stockprobe/provider] provider-hook install "
            L"scheduled after GetPrivateLockScreenInfo");
    }
}

bool QueueHook(
    uintptr_t rva,
    void* hook,
    void** original,
    PCWSTR name)
{
    void* target =
        reinterpret_cast<void*>(
            reinterpret_cast<BYTE*>(g_module) + rva);

    if (!Wh_SetFunctionHook(target, hook, original)) {
        Wh_Log(
            L"[combined/lockapp] FAILED to queue hook %s "
            L"rva=0x%08llX target=%p",
            name,
            static_cast<unsigned long long>(rva),
            target);

        return false;
    }

    Wh_Log(
        L"[combined/lockapp] queued %s "
        L"rva=0x%08llX target=%p",
        name,
        static_cast<unsigned long long>(rva),
        target);

    return true;
}

} // namespace

bool InstallBrokerServerProviderHooksPublic(HMODULE provider)
{
    return InstallBrokerServerProviderHooks(provider);
}

void SetBrokerServerProbeLogging(bool enabled)
{
    g_stockProbeLogging = enabled;
}

bool GetBrokerServerProbeLogging()
{
    return g_stockProbeLogging;
}

BOOL Init() {
    Wh_Log(
        L"[combined/lockapp] LockApp role initializing "
        L"PlatformInterop host-acquisition trace + narrow standalone media-gate experiment v0.3.53f");

    g_logViewChanged =
        Wh_GetIntSetting(L"logViewChanged") != 0;
    g_stockProbeLogging =
        Wh_GetIntSetting(L"stockProbeLogging") != 0;
    const bool runTestSetting =
        Wh_GetIntSetting(L"runTest") != 0;

    bool explorerPresentationActive = false;
    HANDLE presentationActiveHandle =
        OpenEventW(
            SYNCHRONIZE,
            FALSE,
            kPresentationActiveEventName);

    if (presentationActiveHandle) {
        explorerPresentationActive =
            WaitForSingleObject(
                presentationActiveHandle,
                0) == WAIT_OBJECT_0;
        CloseHandle(presentationActiveHandle);
    }

    g_bridgeEnabled.store(
        runTestSetting && explorerPresentationActive,
        std::memory_order_release);
    LoadRevealBehaviorSettings();

    Wh_Log(
        L"[stockprobe/lockapp] bridgeEnabled=%u "
        L"runTest=%u ExplorerPresentationActive=%u",
        g_bridgeEnabled.load() ? 1u : 0u,
        runTestSetting ? 1u : 0u,
        explorerPresentationActive ? 1u : 0u);

    g_module = GetModuleHandleW(nullptr);

    if (!ValidateModuleIdentity(g_module)) {
        Wh_Log(
            L"[combined/lockapp] FAIL CLOSED: "
            L"LockApp identity validation failed");
        return FALSE;
    }

    BYTE* const base =
        reinterpret_cast<BYTE*>(g_module);

    g_finalViewGet =
        reinterpret_cast<FinalViewGet_t>(
            base + RVA_VIEWCHANGING_FINALVIEW_GET);
    g_verticalOffsetGet =
        reinterpret_cast<VerticalOffsetGet_t>(
            base + RVA_SCROLLVIEWERVIEW_VERTICALOFFSET_GET);

    Wh_Log(
        L"[combined/lockapp] exact live-threshold helpers: "
        L"FinalView=%p VerticalOffset=%p",
        reinterpret_cast<void*>(g_finalViewGet),
        reinterpret_cast<void*>(g_verticalOffsetGet));

    bool ok = true;

    ok &= QueueHook(
        RVA_SYNC_IMAGE,
        reinterpret_cast<void*>(&SyncImage_Hook),
        reinterpret_cast<void**>(&g_syncImageOriginal),
        L"MainPage::_SyncLockScreenImage");

    ok &= QueueHook(
        RVA_SYNC_IMAGE_MAIN,
        reinterpret_cast<void*>(&SyncImageMain_Hook),
        reinterpret_cast<void**>(&g_syncImageMainOriginal),
        L"MainPage::_SyncLockScreenImage_MainThread");

    ok &= QueueHook(
        RVA_UPDATE_IMAGE,
        reinterpret_cast<void*>(&UpdateImage_Hook),
        reinterpret_cast<void**>(&g_updateImageOriginal),
        L"MainPage::_UpdateLockScreenImage");

    ok &= QueueHook(
        RVA_POINTER_PRESSED,
        reinterpret_cast<void*>(&PointerPressed_Hook),
        reinterpret_cast<void**>(&g_pointerPressedOriginal),
        L"MainPage::_OnLockScrollViewerPointerPressed");

    ok &= QueueHook(
        RVA_POINTER_CAPTURE_LOST,
        reinterpret_cast<void*>(&PointerCaptureLost_Hook),
        reinterpret_cast<void**>(&g_pointerCaptureLostOriginal),
        L"MainPage::_OnLockScrollViewerPointerCaptureLost");

    ok &= QueueHook(
        RVA_POINTER_LOST,
        reinterpret_cast<void*>(&PointerLost_Hook),
        reinterpret_cast<void**>(&g_pointerLostOriginal),
        L"MainPage::_OnLockScrollViewerPointerLost");

    ok &= QueueHook(
        RVA_POINTER_RELEASED,
        reinterpret_cast<void*>(&PointerReleased_Hook),
        reinterpret_cast<void**>(&g_pointerReleasedOriginal),
        L"MainPage::_OnLockScrollViewerPointerReleased");

    ok &= QueueHook(
        RVA_ON_VIEW_CHANGING,
        reinterpret_cast<void*>(&OnViewChanging_Hook),
        reinterpret_cast<void**>(&g_onViewChangingOriginal),
        L"MainPage::_OnViewChanging");

    ok &= QueueHook(
        RVA_ON_VIEW_CHANGED,
        reinterpret_cast<void*>(&OnViewChanged_Hook),
        reinterpret_cast<void**>(&g_onViewChangedOriginal),
        L"MainPage::_OnViewChanged");

    ok &= QueueHook(
        RVA_MOUSE_DISMISS,
        reinterpret_cast<void*>(&MouseDismiss_Hook),
        reinterpret_cast<void**>(&g_mouseDismissOriginal),
        L"MainPage::_MouseDismiss");

    ok &= QueueHook(
        RVA_UNLOCK_HELPER,
        reinterpret_cast<void*>(&UnlockHelper_Hook),
        reinterpret_cast<void**>(&g_unlockHelperOriginal),
        L"MainPage::_UnlockHelper");

    ok &= QueueHook(
        RVA_ON_UNLOCKING,
        reinterpret_cast<void*>(&OnUnlocking_Hook),
        reinterpret_cast<void**>(&g_onUnlockingOriginal),
        L"MainPage::OnUnlocking");


    ok &= QueueHook(
        RVA_APP_ON_ACTIVATED,
        reinterpret_cast<void*>(&AppOnActivated_Hook),
        reinterpret_cast<void**>(&g_appOnActivatedOriginal),
        L"App::OnActivated");

    ok &= QueueHook(
        RVA_APP_ON_LAUNCHED,
        reinterpret_cast<void*>(&AppOnLaunched_Hook),
        reinterpret_cast<void**>(&g_appOnLaunchedOriginal),
        L"App::OnLaunched");

    ok &= QueueHook(
        RVA_APP_ACTIVATE,
        reinterpret_cast<void*>(&AppActivate_Hook),
        reinterpret_cast<void**>(&g_appActivateOriginal),
        L"App::_Activate");

    ok &= QueueHook(
        RVA_APP_EXECUTE_INITIAL_ACTIVATION_TASKS,
        reinterpret_cast<void*>(&AppExecuteInitialActivationTasks_Hook),
        reinterpret_cast<void**>(&g_appExecuteInitialActivationTasksOriginal),
        L"App::_ExecuteInitialActivationTasks");

    ok &= QueueHook(
        RVA_SET_IS_LOCKSCREEN_ACTIVATED,
        reinterpret_cast<void*>(&SetIsLockScreenActivated_Hook),
        reinterpret_cast<void**>(&g_setIsLockScreenActivatedOriginal),
        L"BaseLockScreenPage::m_isLockScreenActivated::set");

    ok &= QueueHook(
        RVA_SET_LOCK_INSTANCE_TYPE,
        reinterpret_cast<void*>(&SetLockInstanceType_Hook),
        reinterpret_cast<void**>(&g_setLockInstanceTypeOriginal),
        L"BaseLockScreenPage::m_lockInstanceType::set");

    ok &= QueueHook(
        RVA_ENSURE_LOCK_APPLICATION_HOST,
        reinterpret_cast<void*>(&EnsureLockApplicationHost_Hook),
        reinterpret_cast<void**>(&g_ensureLockApplicationHostOriginal),
        L"BaseLockScreenPage::_EnsureLockApplicationHost");

    ok &= QueueHook(
        RVA_LOCK_APPLICATION_HOST_GET_CURRENT,
        reinterpret_cast<void*>(&LockApplicationHostGetForCurrentView_Hook),
        reinterpret_cast<void**>(&g_lockApplicationHostGetForCurrentViewOriginal),
        L"LockApplicationHost::GetForCurrentView");

    ok &= QueueHook(
        RVA_GET_PRIVATE_LOCKSCREEN_INFO,
        reinterpret_cast<void*>(&GetPrivateLockScreenInfo_Hook),
        reinterpret_cast<void**>(&g_getPrivateLockScreenInfoOriginal),
        L"LockAppBroker::GetPrivateLockScreenInfo");

    ok &= QueueHook(
        RVA_ENSURE_PRIVATE_LOCK_APPLICATION_HOST,
        reinterpret_cast<void*>(&EnsurePrivateLockApplicationHost_Hook),
        reinterpret_cast<void**>(&g_ensurePrivateLockApplicationHostOriginal),
        L"BaseLockScreenPage::_EnsurePrivateLockApplicationHost");

    ok &= QueueHook(
        RVA_GET_PRIVATE_LOCK_APPLICATION_HOST,
        reinterpret_cast<void*>(&GetPrivateLockApplicationHost_Hook),
        reinterpret_cast<void**>(&g_getPrivateLockApplicationHostOriginal),
        L"LockAppBroker::GetPrivateLockApplicationHost");

    ok &= QueueHook(
        RVA_REGISTER_REMOTE_EVENT_HANDLERS,
        reinterpret_cast<void*>(&RegisterRemoteEventHandlers_Hook),
        reinterpret_cast<void**>(&g_registerRemoteEventHandlersOriginal),
        L"MainPage::_RegisterRemoteEventHandlers");

    ok &= QueueHook(
        RVA_ON_BIO_FEEDBACK_STATE_CHANGED,
        reinterpret_cast<void*>(&OnBioFeedbackStateChanged_Hook),
        reinterpret_cast<void**>(&g_onBioFeedbackStateChangedOriginal),
        L"MainPage::_OnBioFeedbackStateChanged");

    ok &= QueueHook(
        RVA_MEDIA_OVERLAY_LEGACY_CTOR,
        reinterpret_cast<void*>(&MediaLegacyOverlayCtor_Hook),
        reinterpret_cast<void**>(&g_mediaLegacyOverlayCtorOriginal),
        L"DesktopMediaControlsOverlay::DesktopMediaControlsOverlay");

    ok &= QueueHook(
        RVA_MEDIA_VIEWMODEL_LEGACY_CTOR,
        reinterpret_cast<void*>(&MediaLegacyViewModelCtor_Hook),
        reinterpret_cast<void**>(&g_mediaLegacyViewModelCtorOriginal),
        L"DesktopMediaControlsOverlayViewModel::DesktopMediaControlsOverlayViewModel");

    ok &= QueueHook(
        RVA_MEDIA_OVERLAY_SV2_CTOR,
        reinterpret_cast<void*>(&MediaOverlayCtor_Hook),
        reinterpret_cast<void**>(&g_mediaOverlayCtorOriginal),
        L"DesktopMediaControlsOverlaySV2::DesktopMediaControlsOverlaySV2");

    ok &= QueueHook(
        RVA_MEDIA_VIEWMODEL_SV2_CTOR,
        reinterpret_cast<void*>(&MediaViewModelCtor_Hook),
        reinterpret_cast<void**>(&g_mediaViewModelCtorOriginal),
        L"DesktopMediaControlsOverlayViewModelSV2::DesktopMediaControlsOverlayViewModelSV2");

    ok &= QueueHook(
        RVA_MEDIA_OVERLAY_VISIBLE_GET,
        reinterpret_cast<void*>(&MediaOverlayVisibleGet_Hook),
        reinterpret_cast<void**>(&g_mediaOverlayVisibleGetOriginal),
        L"DesktopMediaControlsOverlayViewModelSV2::IsMediaControlsOverlayVisible::get");

    ok &= QueueHook(
        RVA_MEDIA_CURRENT_SESSION_GET,
        reinterpret_cast<void*>(&MediaCurrentSessionGet_Hook),
        reinterpret_cast<void**>(&g_mediaCurrentSessionGetOriginal),
        L"MediaControlsOverlayViewModelBase::CurrentSession::get");

    ok &= QueueHook(
        RVA_CREATE_LOCKSCREEN_INFO,
        reinterpret_cast<void*>(&CreateLockScreenInfo_Hook),
        reinterpret_cast<void**>(&g_createLockScreenInfoOriginal),
        L"LockAppBroker::CreateLockScreenInfo");

    ok &= QueueHook(
        RVA_WALLPAPER_SOURCE_TASK,
        reinterpret_cast<void*>(&WallpaperSourceTask_Hook),
        reinterpret_cast<void**>(&g_wallpaperSourceTaskOriginal),
        L"wallpaper-source task lambda_93ba");

    ok &= QueueHook(
        RVA_WALLPAPER_CONTINUATION,
        reinterpret_cast<void*>(&WallpaperContinuation_Hook),
        reinterpret_cast<void**>(&g_wallpaperContinuationOriginal),
        L"wallpaper continuation lambda_c939");

    ok &= QueueHook(
        RVA_ON_IMAGE_CHANGED,
        reinterpret_cast<void*>(&OnLockScreenImageChanged_Hook),
        reinterpret_cast<void**>(&g_onImageChangedOriginal),
        L"MainPage::_OnLockScreenImageChanged");

    if (!ok) {
        Wh_Log(
            L"[combined/lockapp] FAIL CLOSED: "
            L"one or more hooks could not be queued");
        return FALSE;
    }

    // Hooks queued during Wh_ModInit must NOT be explicitly applied here.
    // Windhawk applies them automatically after Wh_ModInit returns and before
    // Wh_ModAfterInit. Calling Wh_ApplyHookOperations from Wh_ModInit caused
    // v0.2.0's LockApp role to fail even though all seven hooks queued.
    Wh_Log(
        L"[combined/lockapp] 35/35 hooks queued; "
        L"waiting for Windhawk post-init apply");

    return TRUE;
}

void AfterInit() {
    Wh_Log(
        L"[combined/lockapp] READY: Windhawk post-init reached; "
        L"35/35 hooks should now be active; "
        L"logViewChanged=%u",
        g_logViewChanged ? 1u : 0u);

    Wh_Log(
        L"[stockprobe/provider] provider hooks are deferred until "
        L"the first GetPrivateLockScreenInfo return");

    SignalLockAppReadyEvent(L"AfterInit");
    SyncPresentationActiveFromExplorer(L"AfterInit");
}

void SettingsChanged() {
    g_logViewChanged =
        Wh_GetIntSetting(L"logViewChanged") != 0;
    g_stockProbeLogging =
        Wh_GetIntSetting(L"stockProbeLogging") != 0;
    g_bridgeEnabled.store(
        Wh_GetIntSetting(L"runTest") != 0,
        std::memory_order_release);
    LoadRevealBehaviorSettings();

    Wh_Log(
        L"[combined/lockapp] settings changed "
        L"logViewChanged=%u bridgeEnabled=%u",
        g_logViewChanged ? 1u : 0u,
        g_bridgeEnabled.load() ? 1u : 0u);

    SignalLockAppReadyEvent(L"SettingsChanged");
    SyncPresentationActiveFromExplorer(L"SettingsChanged");
}

void Uninit() {
    if (g_providerProbeInstallThread) {
        WaitForSingleObject(
            g_providerProbeInstallThread, INFINITE);
        CloseHandle(g_providerProbeInstallThread);
        g_providerProbeInstallThread = nullptr;
    }

    if (HANDLE symbolThread = g_platformHostSymbolThread.exchange(
            nullptr, std::memory_order_acq_rel)) {
        const DWORD waitResult = WaitForSingleObject(symbolThread, 5000);
        if (waitResult != WAIT_OBJECT_0) {
            HMODULE pinnedModule = nullptr;
            static int s_lockobsPinAnchor = 0;
            GetModuleHandleExW(
                GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                    GET_MODULE_HANDLE_EX_FLAG_PIN,
                reinterpret_cast<LPCWSTR>(&s_lockobsPinAnchor),
                &pinnedModule);
            Wh_Log(
                L"[combined/lockapp] platform host symbol resolver "
                L"did not exit in time (wait=%lu); pinning module",
                waitResult);
        }
        CloseHandle(symbolThread);
    }

    Wh_Log(
        L"[combined/lockapp] passive observer unloaded");
}

} // namespace lockobs

// ============================================================================
// RuntimeBroker role: passive LockAppBroker server observation only.
// ============================================================================

namespace brokerobs {
namespace {

HANDLE g_stopEvent = nullptr;
HANDLE g_waitThread = nullptr;

DWORD WINAPI WaitForProviderAndInstallThreadProc(void*)
{
    constexpr DWORD kPollMs = 10;
    constexpr DWORD kMaxWaitMs = 60000;
    const DWORD iterations = kMaxWaitMs / kPollMs;

    for (DWORD i = 0; i < iterations; ++i) {
        if (WaitForSingleObject(g_stopEvent, 0) == WAIT_OBJECT_0) {
            return 0;
        }

        HMODULE provider =
            GetModuleHandleW(L"Windows.ApplicationModel.LockScreen.dll");
        if (provider) {
            Wh_Log(
                L"[stockprobe/broker-server] matching provider appeared "
                L"pid=%lu module=%p; validating exact build before hooking",
                GetCurrentProcessId(), provider);

            lockobs::InstallBrokerServerProviderHooksPublic(provider);
            return 0;
        }

        Sleep(kPollMs);
    }

    Wh_Log(
        L"[stockprobe/broker-server] no LockScreen provider appeared within "
        L"%lu ms in RuntimeBroker pid=%lu; no hooks installed",
        kMaxWaitMs, GetCurrentProcessId());
    return 0;
}

} // namespace

BOOL Init()
{
    lockobs::SetBrokerServerProbeLogging(
        Wh_GetIntSetting(L"stockProbeLogging") != 0);

    Wh_Log(
        L"[stockprobe/broker-server] RuntimeBroker passive role initializing "
        L"v0.3.53f pid=%lu logging=%u",
        GetCurrentProcessId(),
        lockobs::GetBrokerServerProbeLogging() ? 1u : 0u);

    g_stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!g_stopEvent) {
        Wh_Log(
            L"[stockprobe/broker-server] FAIL CLOSED: CreateEvent failed err=%lu",
            GetLastError());
        return FALSE;
    }

    g_waitThread = CreateThread(
        nullptr, 0, WaitForProviderAndInstallThreadProc, nullptr, 0, nullptr);
    if (!g_waitThread) {
        Wh_Log(
            L"[stockprobe/broker-server] FAIL CLOSED: CreateThread failed err=%lu",
            GetLastError());
        CloseHandle(g_stopEvent);
        g_stopEvent = nullptr;
        return FALSE;
    }

    return TRUE;
}

void AfterInit()
{
    Wh_Log(
        L"[stockprobe/broker-server] post-init; waiting passively for exact "
        L"LockScreen provider load (up to 60 s)");
}

void SettingsChanged()
{
    lockobs::SetBrokerServerProbeLogging(
        Wh_GetIntSetting(L"stockProbeLogging") != 0);
}

void Uninit()
{
    if (g_stopEvent) {
        SetEvent(g_stopEvent);
    }

    bool waitThreadTimedOut = false;
    if (g_waitThread) {
        const DWORD waitResult = WaitForSingleObject(g_waitThread, 2000);
        if (waitResult != WAIT_OBJECT_0) {
            waitThreadTimedOut = true;
            HMODULE pinnedModule = nullptr;
            static int s_brokerobsPinAnchor = 0;
            GetModuleHandleExW(
                GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                    GET_MODULE_HANDLE_EX_FLAG_PIN,
                reinterpret_cast<LPCWSTR>(&s_brokerobsPinAnchor),
                &pinnedModule);
            Wh_Log(
                L"[stockprobe/broker-server] wait thread did not exit in time "
                L"(wait=%lu); pinning module",
                waitResult);
        }
        CloseHandle(g_waitThread);
        g_waitThread = nullptr;
    }

    if (g_stopEvent && !waitThreadTimedOut) {
        CloseHandle(g_stopEvent);
        g_stopEvent = nullptr;
    }

    Wh_Log(L"[stockprobe/broker-server] passive RuntimeBroker role unloaded");
}

} // namespace brokerobs

// ============================================================================
// Windhawk entry points.
// ============================================================================

BOOL Wh_ModInit() {
    const PCWSTR process = CurrentProcessBaseName();

    if (_wcsicmp(process, L"explorer.exe") == 0) {
        g_processRole = ProcessRole::Explorer;
        return stage1::Init();
    }

    if (_wcsicmp(process, L"LockApp.exe") == 0) {
        g_processRole = ProcessRole::LockApp;
        return lockobs::Init();
    }

    if (_wcsicmp(process, L"RuntimeBroker.exe") == 0) {
        g_processRole = ProcessRole::BrokerServer;
        return brokerobs::Init();
    }

    Wh_Log(
        L"[combined] unexpected process %s; refusing",
        process);

    g_processRole = ProcessRole::Unknown;
    return FALSE;
}

void Wh_ModAfterInit() {
    if (g_processRole == ProcessRole::Explorer) {
        stage1::AfterInit();
    } else if (g_processRole == ProcessRole::LockApp) {
        lockobs::AfterInit();
    } else if (g_processRole == ProcessRole::BrokerServer) {
        brokerobs::AfterInit();
    }
}

void Wh_ModSettingsChanged() {
    switch (g_processRole) {
        case ProcessRole::Explorer:
            stage1::SettingsChanged();
            break;

        case ProcessRole::LockApp:
            lockobs::SettingsChanged();
            break;

        case ProcessRole::BrokerServer:
            brokerobs::SettingsChanged();
            break;

        default:
            break;
    }
}

void Wh_ModUninit() {
    switch (g_processRole) {
        case ProcessRole::Explorer:
            stage1::Uninit();
            break;

        case ProcessRole::LockApp:
            lockobs::Uninit();
            break;

        case ProcessRole::BrokerServer:
            brokerobs::Uninit();
            break;

        default:
            break;
    }
}
