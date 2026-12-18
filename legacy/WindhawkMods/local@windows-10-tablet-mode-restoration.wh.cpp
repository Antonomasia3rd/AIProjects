// ==WindhawkMod==
// @id              windows-10-tablet-mode-restoration
// @name            Windows 10 Tablet Mode restoration
// @description     Restores surviving Windows 10 Tablet Mode shell, taskbar, Start, and app-switch behavior on Windows 11
// @version         0.5.22
// @author          Antonomasia
// @github          https://github.com/Antonomasia3rd
// @include         explorer.exe
// @include         StartMenuExperienceHost.exe
// @include         dwm.exe
// @include         sihost.exe
// @architecture    x86-64
// @compilerOptions -lole32 -luser32 -lshell32 -lgdi32 -ladvapi32 -ldwmapi -lruntimeobject
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# Windows 10 Tablet Mode restoration

Merged stable host mod for the Windows 10 Tablet Mode restoration project.

v0.5.22: Several icons may share an entry of that list, separated by commas.

v0.5.21: The list of notification icons in Tablet Mode also sets their order,
and Windows' own icons can be listed to move them. The switches of 0.5.20 that
left Windows' icons out are gone, as Windows has its own.

v0.5.20: While "Show all notification icons" is off, Windows 10 keeps only its
own icons in Tablet Mode. A new setting adds programs' icons to them, such as
EarTrumpet's. It is off by default, as Windows had no such thing, and works
with ExplorerPatcher's taskbar and with Windows' old one. On Windows 10 itself
the mod now leaves Tablet Mode and Start alone and has only this setting and
the divider fix of 0.5.18. (Read from Windows 10's code and checked offline;
not run on Windows 10.)

v0.5.18: Three fixes.
- Dragging the split divider to the edge of the screen no longer crashes
  Explorer now and then. When the drag starts, Windows asks both apps for
  their size limits. If an answer arrived while the divider was at the edge,
  Windows made its resize data anew from the preview of the drop, which has
  only one app left there, failed, and read the data it did not have. Windows
  10 has the same code. The data it had is now kept.
- Task Manager's "Always on top" window moves by its title bar again. The mod
  let Tablet Mode drag every resizable window, so that drag took the app
  behind it. Windows 10 handed a drag to the shell only for windows in the
  desktop's or the apps' z-order band that can be maximized, and "Always on
  top" puts Task Manager in the system tools' band. The mod now uses the same
  test.
- The optional notification-area icon no longer gets lost when Windows
  announces the taskbar again with its icons still there, as it does when the
  display's scale changes. The mod tried to add the icon again every two
  seconds, which Windows refuses for an icon it has, and the icon stopped
  following the mode.

v0.5.17: The mod no longer brings the Show Desktop button back in Tablet Mode
with ExplorerPatcher. The taskbar hides it when the mode changes, as Windows
10 did, but the mod's taskbar refresh then sent a settings notice on which
ExplorerPatcher shows the button whatever the mode. Other settings and theme
changes can still bring it back until the next switch.

v0.5.16: "Show all notification icons" in the taskbar's Tablet Mode menu
works on 24H2 and later with ExplorerPatcher. Choosing it did nothing: the
menu hands the item to Windows' own taskbar code, which no longer knows it,
while ExplorerPatcher's handler waits for the command message that code used
to act on. The mod sends that message when the item had no effect.

v0.5.15: The mod works on Windows 11 21H2 to 26H1 instead of a few exact
images. What it knows about Windows' code is now read from that code, the way
LogonUI Tweaks finds its functions: the controller's layout, the Tablet Mode
view manager, the Snap Assist, Start, Back and Task View parts. A part that
does not match a build stays off there and says so in the log. The addresses
in dwm.exe and sihost.exe come from a table of Winbindex's images and fall
back to Microsoft's symbols. Checked offline against every x64 image Winbindex
lists for Windows 11 (153 of twinui.dll, 144 of twinui.pcshell.dll, 44 of
dwmredir.dll, 34 of windowmanagement.dll). This version has not been run
yet; 0.5.14 ran on 26200.6584 and 0.5.3 on 22631.6060. Up to 23H2 the kernel still hands drags to the shell, so
the drag parts stay off there. Newer updates (26100/26200.8524, 26300 and
28000.2340 on) carry a switch that removes Tablet Mode from the shell; a shell
that starts with the mod keeps it. (Not tried on a machine where Windows has
that switch on; if the shell does not come up, the next one starts without
it.)

v0.5.14: Saving the mod's settings no longer leaves Tablet Mode and enters
it again. Windhawk applies settings by loading the mod again; the new copy
now takes the mode over from the old one, so the shell stays in the mode it
was in. Snap Assist also opens after a UWP app such as Calculator is snapped:
like an elevated app, its frame does not share its input with the shell, so
Explorer cannot take the foreground, and Snap Assist now opens without it.

v0.5.13: Start follows Tablet Mode as soon as the mod is turned back on,
updated or recompiled. The new copy of the mod found Start only when Start
next laid itself out, so an open Start could stay a menu with the shell in
Tablet Mode; it now finds the Start the previous copy used at once. Start
also switches with the taskbar instead of up to half a second after it.

v0.5.12: Full-screen Start no longer keeps a gap above its tiles after a
switch into Tablet Mode. Start places the tiles from its grid's height,
and placed them while the grid still had the menu's height; until Start
restarted, the tiles sat lower. It places them again once its layout has
settled.

v0.5.11: Snap Assist opens next to elevated apps too. Windows 11's Snap
Assist moves the foreground to Explorer and closes itself when it cannot,
and Windows refuses Explorer the foreground while an elevated app is in
front, so nothing opened. It now opens anyway, unfocused, and stays on the
empty side until an app is tapped in it; the keyboard stays with the
elevated app. (Windows 10's shell received the dragged app's input and so
could take the foreground.)

v0.5.10: Explorer no longer crashes when Snap Assist is closed two ways at
once, for example by pressing Back while it is open: the second close read
what the first had already freed. Back on a UWP app that answered at once
no longer hangs Explorer and its taskbar: the mod passed the app's answer
on while the shell held a lock that leaving the app needs. 26200's Tablet Mode also hands the empty
side to Windows 11's Snap Assist while a drop on a side is still being
committed; the dropped app then took the focus and the snap reported its
layout change, and each of those closed Snap Assist at once. The mod now
makes the same call once the drop has settled (about half a second after
it). A side Back emptied showed no Snap Assist: Windows leaves the app
Back took away as the foreground window, hidden but still over that side,
and Windows 11's Snap Assist took it for an app the user had put there
(the taskbar also kept showing that app as active). The mod no longer
counts a hidden window as filling the side, so Snap Assist opens there,
as on Windows 10. This is
Windows 11's Snap Assist: Windows 10's own Snap Assist controller is no
longer in Windows 11, so it looks like Windows 11's, not Windows 10's.
Letting go of a title-bar drag while it was still starting left the app
on the pointer until the next click; it now drops where the button went
up, as on Windows 10. The new setting "Keep an app on the pointer when it
is let go while its drag starts" (off) keeps the old behaviour.

v0.5.9: Start switches between the menu and full-screen Start with Tablet
Mode, as on Windows 10, also with "Use Start full screen" off. Leaving
Tablet Mode (or turning the mod off) no longer leaves Start half in its
tablet layout, and entering Tablet Mode no longer crashes
StartMenuExperienceHost the next time Start opens. Windows 10's shell told
Start about the switch (ShellModeChanged), and Start set its own Tablet
Mode property, whose change event lays out the navigation pane, the sizing
frame, the tiles and the rest again. Windows 11's shell sends this Start no
such event, and the mod's property overrides changed the value behind
Start's back, so that event never fired: the old layout stayed, and the
tiles were measured full screen with the menu's metrics (the crash in
TileListView::MeasureOverride). The mod now makes Start's own setter call
on Start's UI thread whenever the mode Explorer publishes changes, and puts
desktop mode back when it unloads; Start's properties are no longer
overridden.

v0.5.8:
- Title-bar drags of elevated apps work every time, not only the first time
  after another app was dragged. The mod kept an elevated app's finished
  drag as "in progress" until its mouse hook saw a button-up, which it never
  sees while an elevated app is in front, so later drags of that app did
  nothing. The drag now ends with its own window's button-up.
- Selecting text in Windows Terminal no longer starts a Tablet Mode drag.
  After a mod reload or an Explorer restart, Explorer learned that dwm.exe
  relays title-bar drags only at the next title-bar drag; until then the
  mod's own fallback started drags, asking the window under the cursor
  whether the press was on its title bar. Windows Terminal's top-level
  window says yes for any point when asked that way (its text is a XAML
  island that gets mouse input without asking). dwm.exe now leaves a marker
  that Explorer finds at once, and the fallback (used when the dwm.exe part
  is off) checks first whether a child window there, such as the island's,
  claims the point as its content.

v0.5.7: the taskbar's Back button leaves a UWP app that has nothing to go
back to, as on Windows 10: the shell then goes to the previous app or to
Start. An app's own back (Groove going back a page) still comes first.
Windows 10's Explorer asked the app and waited for its answer. Windows 11
hears the answer only in sihost.exe (windowmanagement.dll's
ViewManagerBridge, which Windows 10 had in Explorer), and Explorer's request
reports "handled" the moment it is sent, so the shell never learned that an
app such as Calculator had not handled Back. The mod now also loads into
sihost.exe, where one hook (ViewManagerBridge::OnSystemKeyPressedComplete,
exact windowmanagement.dll build only) passes each answer to Explorer.
Explorer holds its own completion step (UwpWindowWrapperBase::OnBackComplete)
until the answer comes, for at most 3 seconds, and then runs it with the
app's answer. 0.5.6's note below was wrong about the cause: the app did not
answer "handled"; nobody waited for its answer. Setting: "Let Back leave UWP
apps the way Windows 10 did".

v0.5.6:
- Title-bar drags of desktop apps: pushing the mouse against the bottom of
  the screen no longer sends the drag picture back up. The mod's mouse hook
  passed on where the mouse would have gone before Windows clipped it
  (y=1080 on a 1080-pixel screen); it now passes on the clipped position,
  as the real mouse messages Windows 10 delivered were. Elevated apps,
  whose drags take a different route, were not affected.
- UWP apps: hovering at the top shows their title bar again, in full
  screen (Win+Shift+Enter) too. Since 0.5.0 the top-edge listener has
  Windows 10's empty rectangle, which on 26200 also cut off the shell's
  title-bar invoker. It gets 26200's 4-pixel strip back while the cursor is
  at the top of a monitor over a UWP app whose title bar is hidden. Windows
  10 needed no strip for this and fed the invoker some other way, not found
  yet. Once the title bar slides down the strip steps aside, so a press
  reaches the title bar: a press on the strip then went to
  CTitleBarInvoker::v_ContinueDrag with no drag started and nothing moved.
- UWP apps: dragging the title bar (down to close, or to a side) and the
  split-view border now start Tablet Mode's drag and resize, as for desktop
  apps, instead of nothing or a desktop move. ApplicationFrameHost's frame
  threads refuse to share their input with Explorer (AttachThreadInput:
  access denied), so the shell's drag could not take the foreground and
  gave up; it now starts without it, as an elevated app's drag does, and
  the mouse hook hands it the moves and the release. A full-screen UWP
  frame loses its sizing border, and is still treated as an arranged app.
- Not fixed yet: the taskbar's Back button does not leave a UWP app that
  has nothing to go back to (Windows 10 then went to the previous app or to
  Start; desktop apps still do, and a UWP app's own back, such as closing a
  dialog, works). twinui offers Back to the app first and reads the app's
  answer; on 26200 the app answers S_OK, "handled", even then, so the
  system back never runs. The mod logs each Back ([tablet-back]) for the
  comparison with Windows 10 that is still to be done.
- Turning the mod off in Tablet Mode leaves Start in desktop mode again.
  The mod now publishes desktop mode before it switches back, as a normal
  switch does, instead of after; Start read the old value, kept its
  full-screen layout, and then lost the mod's hooks.

v0.5.5: the shell starts in Tablet Mode the way Windows 10 started it,
instead of starting in desktop mode and switching about 11 seconds later.
Windows 10's Tablet Mode controller chose the mode inside its own
initialization, before any part of the shell existed: at sign-in from "When
I sign in", after an Explorer restart the mode Explorer had. Windows 11
still has that code but always picks desktop mode at sign-in. The mod now
makes Windows 10's choice at that point (TabletModeController::
RuntimeClassInitialize, on 22000, 22621/22631 and 26200), so the taskbar,
Start and windows come up in Tablet Mode directly. Restarting Explorer now
keeps the current mode, as on Windows 10; the setting applies at sign-in
and when the mod loads into a running Explorer, where the old delayed
switch remains. An Explorer about to become the shell loads
twinui.pcshell.dll early so the crash and hang guards are in place before
its Tablet Mode startup code runs. Checked on 26200 with two Explorer
restarts: the controller started in Tablet Mode about 1.2 seconds after
Explorer did. After a cold boot Windhawk itself started about 28 seconds
after Explorer, too late for this, so that sign-in still used the delayed
switch (about 33 seconds in). The mod also starts
faster: it reads each DLL's symbols once instead of once per set of hooks
(3.5 seconds down to under 1). Because Windhawk's log is not open at
sign-in, the mod keeps one line about the last shell start in its storage
(lastShellStart).

v0.5.4: dragging the side border of a window in split view resizes the
split, as Windows 10 did and 22631 still does. The kernel's size hand-off,
relayed by dwm.exe, opens the shell's resize view at the press
(TabletModeViewManager::MoveSizeAttempted -> ShowAppResizeView), which gets
the input the way title-bar drags do; for elevated apps the drag catcher
routes it. A side border with no app beside it and the bottom border still
do nothing, as on Windows 10. Window edges still show the resize cursor:
Windows 10's kernel hid it for snapped windows, 26200's no longer does, and
only code inside every app could.

v0.5.3:the layout table also knows Windows 11 23H2 22631.6060 (twinui
10.0.22621.6060; Explorer's file properties show 10.0.22621.3085, the
version of its .mui file). Same availability byte as 22621.6489. Checked in
a 22631.6060 VM without ExplorerPatcher: the controller enters Tablet Mode
(SetMode(1) returns S_OK, GetMode reports 1), and Windows' own Tablet Mode
window management then works there: new apps open full screen, and
title-bar drags (elevated apps too), border resizes, the split divider,
Snap Assist and the side prompt all behave as on Windows 10. 22621's shell
still switches the kernel's drag hand-off on and receives it, so none of
the 26200 drag work is needed there; those 26200-only parts stay off.

v0.5.2: Tablet Mode can turn on on Windows 11 22H2/23H2 (twinui
10.0.22621.6489) and 21H2 (twinui 10.0.22000.3147). Their controller refuses
Tablet Mode while its availability byte is 0, as 26200's does; the layout
table now knows that byte for both builds (found from Microsoft's symbol
server copies through Winbindex). Untested on those builds. The rest of the
26200 fixes stay off there: they check for the exact 26200 build. (This note
used to say title-bar drags on 22621 needed more work; they turned out to
work natively, see v0.5.3.)

v0.5.1: Task View hides its desktop bar in Tablet Mode. Windows 10's Task
View showed no desktops there (it built its frames without the virtual
desktop data source while in Tablet Mode). Windows 11's Task View is told
virtual desktops are off, its own switch for editions without them, and the
bar returns when Tablet Mode ends. Exact Task View build only.

v0.5.0:
- Title-bar drags work the way Windows 10 started them, for elevated apps
  too. Windows 10's kernel handed a title-bar drag in Tablet Mode to the
  shell (DelegateMoveSizeToShell forced the mouse capture to it and let it
  take the foreground). Windows 11's kernel still intercepts the drag but
  tells only DWM, so the mod now also loads into dwm.exe, where one hook
  (dwmredir!CWindowManager::NotifyMoveSizeIntercept, exact build only)
  passes each intercept to Explorer. Normal apps then start the drag as in
  0.4.7-0.4.9. Elevated apps were out of reach before: integrity levels hide
  their input from Explorer's mouse hook, stop it attaching to their threads
  and keep the foreground from it. Their drag now runs without the
  foreground, while an invisible Explorer window in the shell's edge band,
  over the monitor, routes the drag's moves and release.
- The top-edge listener is shown with Windows 10's empty rectangle: Windows
  10's CEdgeUiInput::Position gave the title-bar edge none, while 26200's
  gives it a 4-pixel strip that caught clicks on caption buttons at the top
  pixel row. A drag from that row is the app's own title-bar drag, as in
  Windows 10. The strip is now an option, off by default.
- No busy cursor during title-bar drags: when Explorer stopped sharing the
  app's input, USER gave its thread a new input queue, and a new queue
  starts with the wait cursor. The drag now sets the arrow, as the top-edge
  drag shows (and relayed drags share no input at all).
- Startup: four of twinui's symbol lookups now share the hook pass instead
  of each walking all of twinui's symbols again.

v0.4.9:
- Task View no longer ends Explorer in Tablet Mode. Windows 10 and 11 both
  suspend virtual desktop changes in Tablet Mode (every window moves to the
  current desktop); Windows 10's Task View offered none, but Windows 11's
  still shows its desktop bar and threw on the refusal of New desktop. While
  Tablet Mode is on, refused desktop changes from Task View now do nothing
  (New desktop hands back the current desktop).
- Caption buttons work on the top pixel rows again: the top-edge listener
  Tablet Mode keeps shown covers them, so a click that starts and ends on the
  same caption button under it is given to that window as the button's
  command.
- The one-display rule shows Windows 10's notification ("You've exited
  tablet mode" / "Tablet mode isn't available while your device is connected
  to multiple displays.", from twinui's own strings and app
  Windows.System.Continuum), at most six times per user as Windows 10 did,
  and removes it when Tablet Mode returns.
- Title-bar drags share the app's input only while the drag handler takes
  the foreground and mouse capture, not for all of StartDrag; the shared
  cursor is the likely source of the brief busy cursor. A drag window that
  missed the button-up drops about 100 ms after the release, and a second
  button-up is ignored.
- Diagnostics: Explorer's synchronous waits (SHProcessMessagesUntilEventsEx
  in twinui.dll and twinui.pcshell.dll, the only code there that sets
  IDC_WAIT) of 30 ms or more are logged with the code that started them.

v0.4.8: Windows 10's one-display rule. Windows 10 allowed Tablet Mode only
with one display attached to the desktop (TabletModeController::
GetConnectedMonitorCount, Duplicate counting as one): connecting another
display switched to desktop mode, and disconnecting it switched back to
Tablet Mode if that was why it had left. On 26200 the controller's display
notifications are an empty stub, so Tablet Mode stayed on across displays.
The mod now applies the rule, at startup and when displays change, without
changing the mode remembered for "Use the mode from last time"; the optional
tray icon and taskbar item cannot turn Tablet Mode on while it applies, as
Windows 10's button could not. Setting: "Leave Tablet Mode while more than
one display is connected" (on). Windows 10's notification is not reproduced.
Also for title-bar drags: while the button is down the mouse hook hands every
move to the drag's window as well (Windows 10 gave the shell all of the
dragged window's mouse input), and delivers the button-up if that window did
not get it; the log notes each drag window's moves and gaps.

v0.4.7: dragging a window's title bar with the mouse starts the Tablet Mode
drag. 0.4.5 called TabletModeViewManager::MoveSizeAttempted, which opens the
arrangement view but expects win32k to move the mouse input to Explorer, as
Windows 10 did; on 26200 nothing appeared. A drag from the caption, top edge
or a top corner of a marked window now calls TabletModeViewManager::StartDrag
at the cursor, the call the working top-edge mouse drag makes, which creates
the mouse input handler that follows the pointer. That handler takes the
foreground and mouse capture, which Windows only allows the process that got
the press; as Windows 10 moved the dragged window's input to the shell,
Explorer shares the app's input queue for the length of that call (not when
the app is not responding). Side-edge drags are unchanged.

v0.4.6: Explorer no longer hangs after the split-view "choose a side"
prompt. Windows 11's snap groups (TaskGroupManager) update the Alt+Tab and
Task View data while holding their lock, and that update makes a COM call
whose wait dispatches sent messages. The next window-arrangement notification
then re-entered the snap-group code on the same thread and waited on the same
lock for ever (measured from a dump of the hung Explorer on 26200). Tablet
Mode's split-view flows send those notifications back to back. An event that
arrives while another one is being handled on the same thread is now queued
and delivered as soon as that one returns. This covers every snap-group event
Explorer raises: window arrangement, split-view joint resize, Snap Assist
completion, monitor migration, and view and virtual-desktop changes. Windows
10 had no snap groups; outside Tablet Mode this only changes the order of such
nested events, which also avoids the same hang there. Exact twinui.pcshell
build only.

v0.4.5: mouse drags reach Tablet Mode. In 0.4.4 a marked window stopped
moving with the mouse: on 26200 win32k reports a delegated move only to DWM,
and TabletModeViewManagerProxy::MoveSizeAttempted returns E_NOTIMPL, so
nothing in Explorer starts the Tablet Mode drag (Windows 10 delivered it to
TabletModePositionerManager, which mapped win32k's type to MOVE_SIZE_TYPE).
When a mouse drag starts on the caption or a side or top edge of a marked
window, the mod now calls the real TabletModeViewManager::MoveSizeAttempted on
the view manager's thread with Windows 10's type (move 2, left 3, right 4, top
5, top corners 6 and 7). Touch keeps Windows' own top-edge path. Explorer
creates its one view manager before the deferred hooks apply, so the mod finds
it by the four vtable pointers its constructor stores (a read-only scan of
Explorer's heap), or when a split-view divider is dragged; the destructor hook
forgets it.

v0.4.4: Tablet Mode handles dragging and resizing windows again. Windows 10
hands a title-bar drag or border resize to the shell (win32k
DelegateMoveSizeToShell, then TabletModeViewManager::MoveSizeAttempted), which
shrinks the window to drag it or resizes split view from the divider. On 26200
that hand-off checks per-window bits that only the handheld gaming posture
sets, so the desktop move or resize ran and Windows went back to Start. While
Tablet Mode is on, the mod sets the move and size bits on resizable, unowned
top-level windows through the shell's own IPrivilegedArrangementOperations,
and clears them when Tablet Mode ends. This replaces the 0.3.13 experiment,
which marked only the foreground maximized window and read the method's BOOL
result as an HRESULT. Setting: "Let Tablet Mode handle dragging and resizing
windows".

v0.4.3: guards XamlLauncher::ShowStartView. With the Tablet Mode signal
published, Windows 10 Tablet Mode paths such as dismissing an app from split
view call it without launcher flag 8, and that branch reads a helper at
this+0xA0 that Windows 11 leaves null: Explorer crashed at ShowStartView+0xC2
when the user resized a split view. When the helper is missing the call now
takes Windows 11's own flag-8 path. Exact twinui.pcshell build only.

v0.4.2 (experimental): keeps the legacy top-edge listener (edge 2) shown in
Tablet Mode. On 26200 every edge-layout pass hid all nine edge listeners even
with Tablet Mode on, so no top-edge swipe or drag reached the Tablet Mode drag
code. Setting: "Keep the top-edge swipe and drag listener shown".

v0.4.1: with the Tablet Mode signal published, Start adds its own "Open new
window" entry, so the OpenNewWindow -> TabletMode_OpenNewWindow mapping now
applies only while the signal is off. 0.4.0 showed the entry twice.

v0.4.0 merges the separate "Tablet Mode toggle for ExplorerPatcher" mod
(explorerpatcher-tablet-mode-toggle 0.4.1) into this one; uninstall that mod.
Tablet Mode can now be switched on and off while Explorer runs, and Start
follows the real mode instead of always drawing itself in Tablet Mode:
Explorer publishes the controller state and StartMenuExperienceHost reads it.

- Every switch publishes Windows 10's system-wide Tablet Mode signal again:
  the WNF state WNF_TMCN_ISTABLETMODE and the "UserInteractionMode" settings
  broadcast. Windows 11's controller still changes mode but no longer
  publishes either. Measured on 26200 with the controller in Tablet Mode: the
  state stayed 0 and UIViewSettings told an app window "Mouse"; after
  publishing 1 it said "Touch", and ExplorerPatcher's taskbar showed the
  Windows 10 Tablet Mode menu with no hook involved. Apps that follow
  UIViewSettings, such as Chrome's touch layout, see Tablet Mode this way.
- "When Explorer starts" chooses the mode at startup: Tablet Mode (the
  earlier behaviour), desktop mode, or the mode from last time.
- The notification-area icon and the "Tablet mode" item in ExplorerPatcher's
  taskbar menu come from the toggle mod. Windows never had either, so both are
  optional and off by default.
- The private availability write now runs only when twinui.dll matches one of
  the toggle's symbolized layouts (Windows 10 1511, 1809 and 22H2, and two
  Windows 11 25H2 images) and QueryService returned the in-process controller
  whose vtable belongs to that image. Other builds still switch through the
  public controller interface, without the write. Every Start, gesture and
  titlebar hook keeps its own exact-build check.
- ExplorerPatcher's taskbar module is found as any loaded `ep_taskbar.*.dll`
  that exports the required methods, not only the `.ge` variant.

v0.3.13 adds one opt-in 25H2-only per-HWND move/size-interception experiment.
Static analysis shows GamingPosturePositioner queries the real
IPrivilegedArrangementOperations service (SID/IID
4aa32b90-a324-4d8b-aa7e-c8a4b13e5b90) and its SetInterceptMoveAndSize helper
calls that interface with mask=0x6, features=0x6 to enable interception and
features=0 to disable it. When the new setting is enabled, an Explorer worker
queries that same real service object through ImmersiveShell and applies the exact
0x6/0x6 policy only to the current foreground, maximized, non-Explorer top-level
window while real Tablet Mode compatibility is active. It removes the policy on
window change, restore/unmaximize, compatibility exit, and mod unload. It does not
construct private shell objects, patch COM vtables, alter global WNF, or change
the global scenario profile. The setting defaults OFF.

v0.3.12 adds a read-only, self-identifying desktop drag observer so the next
window-management test no longer depends on guessing screen coordinates or on
mouse-7 happening to print the target window. While the diagnostic setting is
enabled, an Explorer worker samples only the left-button state and, on button
down/up, logs the HWND under the cursor, its root window, class/title/process,
placement/maximized state, and cursor coordinates. While the button is held it
also queries the target GUI thread and logs the first native hwndMoveSize that
appears. The verified ViewPresentationMediator/TabletModePositionerManager
callbacks now resolve their HWND to the same identity record, and
CTitleBarInvoker::v_StartDrag snapshots the cursor target on entry. This observer
does not inject input, alter window state, install global mouse hooks, or change
the v0.3.11 0x47F -> 0x4BF window-management experiment.

v0.3.11 narrows the shell-window-management experiment to the exact low-byte
difference that remains after the v0.3.10 negative test. v0.3.10 proved that
clearing feature 0x40 alone (0x47F -> 0x43F) does not restore ordinary maximized
Win32 move-size cooperation. Static comparison now shows that working later Win10
Tablet scenario 1 uniquely uses 0xBF (0x80 set / 0x40 clear), while Win11 21H2
already changed that same scenario to 0x7F (0x80 clear / 0x40 set). Bit 0x80 is
not obsolete on Win11: both Win11 21H2 and 25H2 still emit it in native non-tablet
profiles. When enabled, v0.3.11 therefore preserves the native 25H2 mask and all
newer high bits but changes only the Tablet scenario low-byte pair:
0x47F -> 0x4BF (set 0x80, clear 0x40).

v0.3.11 also removes the CApplicationManager::OnMoveSizeAttempted trace hook from
the read-only gesture tracer. Its exact PDB symbol is ICF/hot-path ambiguous on
this build and produced high-volume nonsensical arguments; the verified
ViewPresentationMediator and TabletModePositionerManager callbacks remain traced.

v0.3.10 added the first opt-in shell-only window-management compatibility
experiment. It hooked only
ViewPresentationMediator::ComputeMaskAndFeaturesForScenarios, called the native
implementation first, and cleared feature 0x40 while real Tablet Mode
compatibility was active and scenario bit 1 was present. The controlled test
confirmed the native 0x47F -> 0x43F adjustment occurred, but ordinary Notepad
drag still entered normal USER move-size, so that single-bit experiment is now
superseded by v0.3.11.

v0.3.9 restores the native Win10 top-edge listener visibility prerequisite on the
validated Windows 11 25H2 twinui build. Win10 keeps WNF_TMCN_ISTABLETMODE=1 in
Tablet Mode; Win11's surviving TabletModeController enters mode 1 while that
legacy WNF state remains 0. CEdgeUiInput::SetVisible consults this WNF state for
legacy edge index 2 before it actually shows the uncloaked titlebar listener.
While real Tablet Mode compatibility is active, v0.3.9 therefore makes only the
native edge-2 SetVisible(true) call observe WNF_TMCN_ISTABLETMODE=1. The
persistent/global WNF state is never modified. The deprecated raw->Win32 mouse
bridge and old edge-index remap now default OFF.

Safety note for v0.2.8:
- the v0.1.4 experiment that broadly re-enabled twinui/twinui.pcshell
  TabletModeHelpers::IsTabletMode callers has been intentionally removed;
  on Windows 11 it can awaken incompatible legacy window-positioner/snap
  paths and hang Explorer. v0.2.8 keeps that rollback. The edge-swipe forcing remains
  caller-scoped to twinui.dll CEdgeUiManager::_LayoutEdgeUiInputs and
  CEdgeUiInput::_OnPointerUpdate. v0.2.8 additionally restores only
  TitlebarOverlayHelpers::OverlayTitlebarsInTabletMode in twinui.dll and
  twinui.pcshell.dll while the real controller is in Tablet Mode. It does NOT force
  the twinui.pcshell TabletModeHelpers/SnapServiceProvider gates that caused the
  black divider/hang in v0.1.4. v0.2.8 keeps the existing read-only tracing around the surviving
  SnapServiceProvider tablet/desktop snap handlers, TabletModePositioner::ShowSnapAssist,
  and TabletModeViewManager::CreateWindowArrangementViewForDrag so a single failed
  snapping attempt can be localized without changing snap behavior.
- v0.2.8 retains the fresh-Explorer startup ordering fix: if twinui.pcshell.dll is not
  loaded when Windhawk first injects, the pcshell gesture/snap tracer and titlebar
  overlay hook are deferred and applied when the module appears instead of being
  permanently skipped until a manual mod reload.
- v0.2.8 restores the surviving Win10-style top-edge mouse drag route with a
  caller-scoped compatibility fix. Static Win10/Win11 comparison showed that the
  physical top-edge mouse input resolves to EDGEUI_INDEX 2 on Win10 but 3 on the
  tested Win11 build. The shared edge-to-component table maps index 2 to component 4
  (CTitleBarInvoker) and index 3 to component 3 (CTaskbarInvoker), while the surviving
  CEdgeUiManager::MouseDragStart implementation still accepts only legacy index 2 (or 8).
  v0.2.8 therefore remaps only CEdgeUiManager::_IndexFromEdgeInput results 3 -> 2 when
  called from MouseHitCornerOrEdge or MouseDragStart while compatibility mode is active.
  No global EDGEUI mapping, raw-input suppression, or synthetic touch injection is used.
  The v0.2.6 ObservedMouseButtonUp hook remains intentionally absent because that PDB
  symbol is LTCG/ICF-folded with an unrelated shell method on this build.
It combines the previously separate HOST-1 v0.1.4 (Explorer/controller side)
and HOST-2 v0.4.0 (StartUI side) without changing their proven defaults.

Explorer-side behavior:
- enters the surviving real ITabletModeController state with SetMode(1, 4)
- bypasses the tested controller availability cache when necessary
- restores legacy Explorer and ExplorerPatcher Tablet Mode decisions
- restores touch-friendly ExplorerPatcher task-button sizing on the tested build
- commits mode transitions with a real 1-pixel taskbar geometry pulse plus the same
  WM_DWMCOMPOSITIONCHANGED refresh family ExplorerPatcher itself uses
- restores the missing legacy WNF gate used by the original Start app reuse/focus path
  without modifying the global WNF state

StartMenuExperienceHost-side behavior:
- forces the restored StartUI native Tablet Mode property and shell-mode event
- maps canonical OpenNewWindow to the old TabletMode_OpenNewWindow metadata
- restores the genuine U+E8A7 Open-in-new-window glyph
- restores the Windows 10 normal-tile InvocationSurface2 value (0)
- keeps failed/diagnostic fallbacks disabled by default

The two subsystems are process-dispatched internally. Explorer-only code is never
initialized in StartMenuExperienceHost.exe, and StartUI-only code is never
initialized in explorer.exe.

This remains build-specific reverse-engineering code. The controller availability
layout, ExplorerPatcher touch-layout offset, StartUI symbols, and related private
interfaces are validated only against the builds used during this project.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- startMode: tablet
  $name: When I sign in
  $description: Windows 10's sign-in setting (these three choices are Windows 10 1511's). At sign-in the shell starts in this mode, as on Windows 10, with no switch after it has loaded; restarting Explorer keeps the mode it had. Also applied when this mod loads into a running Explorer.
  $options:
  - tablet: Automatically switch to tablet mode
  - desktop: Go to the desktop
  - last: Remember what I used last
- oneDisplayOnly: true
  $name: Leave Tablet Mode while more than one display is connected
  $description: Windows 10 behaviour. Windows 10 allowed Tablet Mode only with one display (Duplicate counts as one) - extending to another display switched to desktop mode with the notification "You've exited tablet mode" (shown at most six times), and disconnecting it switched back to Tablet Mode. Windows 11's controller no longer does this.
- publishTabletModeSignal: true
  $name: Tell apps when Tablet Mode is on
  $description: Publishes Windows 10's system-wide Tablet Mode state (WNF_TMCN_ISTABLETMODE) and its UserInteractionMode broadcast, so apps that ask UIViewSettings, such as Chrome, see touch mode as they did on Windows 10. Windows 11's controller no longer publishes it.
- showTrayIcon: false
  $name: Show a Tablet Mode icon in the notification area
  $description: Not Windows behaviour (Windows 10 switched Tablet Mode from Action Center). The icon's menu turns Tablet Mode on and off. Scripts can do the same by posting WM_COMMAND with wParam 0x7E10 to the icon's window (class Windhawk.Win10TabletModeRestoration.TrayWindow), which switches without closing an open Start.
- showTaskbarMenuItem: false
  $name: Add "Tablet mode" to ExplorerPatcher's taskbar menu
  $description: Not Windows behaviour. Adds a checkable item to the taskbar's right-click menu. Needs a compatible ExplorerPatcher taskbar.
- tabletModeIcons: [""]
  $name: More notification icons in Tablet Mode, and their order
  $description: >-
    Not Windows behaviour. While "Show all notification icons" is off, Tablet
    Mode keeps only Windows' own icons (Meet Now, location, battery, network,
    volume and microphone, each only when it is there). The icons of programs
    listed here stay as well. Use an entry for each icon, or separate them by
    commas. An icon is listed by its program's file name, such as
    EarTrumpet.exe, or by its GUID in braces; the mod's log names every icon
    while this is in use. To move one of Windows' icons, list it by its name -
    meetnow, location, battery, network, volume or microphone. From the left,
    the listed icons come first, in the list's order, and Windows' other ones
    after them. There are six places in all; the last programs of the list have
    none while Windows' icons need them. Programs' icons pass on clicks and
    tooltips as Windows' own do, but not the mouse wheel. Also works on Windows
    10.
- bypassAvailabilityGate: true
  $name: Enable the controller's cached Tablet Mode availability
  $description: Build-specific. Required on the tested Windows build where TabletModeController reports Tablet Mode unavailable.
- minimumExplorerAgeMs: 10000
  $name: Minimum Explorer age before the real mode transition (ms)
  $description: Only when the mode has to be switched in a fresh Explorer, because its Tablet Mode controller started before this mod loaded. Prevents the real mode-change broadcast from reaching twinui.pcshell listeners before their internal objects are initialized. A controller that starts in the mode itself, as on Windows 10, needs no switch and no wait.
- shellStableMs: 1500
  $name: Additional shell-stable time before transition (ms)
- startupDelayMs: 500
  $name: Initial controller worker delay (ms)
- modeTrigger: 4
  $name: TabletModeController SetMode trigger
- restoreOnUnload: true
  $name: Restore the original controller mode on unload
- forceExplorerTabletMode: true
  $name: Force legacy Explorer CTray Tablet Mode query
- forceExplorerImmersiveMode: false
  $name: Force legacy Explorer CTray immersive-mode query
- forceExplorerPatcherTabletMode: true
  $name: Force ExplorerPatcher Tablet Mode queries
- restoreStartAppSwitchBehavior: true
  $name: Restore Tablet Mode Start app switching
  $description: Restores Win10 focus/reuse for normal Start tile clicks by scoping the legacy WNF Tablet Mode value only to TrySwitchToAppIfTabletMode. Global WNF state is unchanged.
- forceTouchFriendlyTaskButtons: true
  $name: Make ExplorerPatcher task buttons easier to touch
- explorerPatcherWaitMs: 30000
  $name: Wait for ExplorerPatcher taskbar DLL (ms)
- refreshTaskbarAfterModeTransition: true
  $name: Refresh taskbar layout after Tablet Mode transitions
  $description: Forces a bounded real Shell_TrayWnd size pulse, TraySettings notification, composition refresh, and repaint after entering or leaving Tablet Mode so ExplorerPatcher cannot keep cached Tablet/Desktop geometry until later interaction.
- taskbarRefreshDelayMs: 150
  $name: Delay before taskbar refresh (ms)
  $description: Gives the shell-mode transition a brief chance to settle before forcing one taskbar layout/repaint pass.
- traceLegacyTabletWindowGestures: false
  $name: Trace legacy Tablet Mode window gestures
  $description: Diagnostic only. Logs the surviving TabletModeInputHandler and TabletModeViewManager swipe pipeline without forcing the unsafe broad legacy TabletModeHelpers gates.
- traceDesktopDragIdentity: false
  $name: Trace desktop drag target identity
  $description: >-
    Read-only diagnostic. Logs the window under the cursor on left-button down/up,
    its process/class/title/maximized state, and the first native USER hwndMoveSize
    observed for that target while the button is held. No mouse hook or input injection.
- restoreLegacyEdgeSwipeGate: false
  $name: Restore legacy edge-swipe Tablet Mode gate (experimental)
  $description: >-
    Narrow experiment: reports Tablet Mode only to twinui.dll CEdgeUiManager::_LayoutEdgeUiInputs
    and CEdgeUiInput::_OnPointerUpdate while the real controller is in Tablet Mode. It deliberately
    leaves twinui.pcshell TabletModeViewManager and SnapServiceProvider gates untouched.
- forceTopEdgeListener: true
  $name: Keep the top-edge listener shown in Tablet Mode
  $description: >-
    Windows 10 behaviour. Windows 10 shows its top-edge (title bar) listener in
    Tablet Mode, with an empty rectangle, so it covers nothing. Windows 11's
    edge layout hides every edge listener even in Tablet Mode.
- relayMoveSizeThroughDwm: true
  $name: Drag apps from the title bar the way Windows 10 did
  $description: >-
    Windows 10 behaviour, for every app including elevated ones. In Tablet Mode
    Windows 10's kernel handed a title-bar drag to the shell; Windows 11's
    kernel still intercepts it but tells only the desktop window manager. This
    loads a small part of the mod into dwm.exe that passes each intercepted
    drag to Explorer (only on the dwmredir.dll build it was checked against).
    Off: Explorer's mouse hook starts title-bar drags instead, which cannot
    reach elevated apps.
- keepDragAfterQuickRelease: false
  $name: Keep an app on the pointer when it is let go while its drag starts
  $description: >-
    Not Windows behaviour. When the button goes up while a title-bar drag is
    still starting (a quick flick), the app stays on the pointer until the
    next click, which guards against snapping or closing it by accident.
    Windows 10 dropped it where the button went up.
- relayBackThroughSihost: true
  $name: Let Back leave UWP apps the way Windows 10 did
  $description: >-
    Windows 10 behaviour. The taskbar's Back button first asks the app to go
    back inside itself; when the app has nothing to go back to, Windows 10
    went to the previous app or to Start. Windows 11 hears the app's answer
    only in sihost.exe and tells Explorer "handled" before the app answers,
    so Back never left a UWP app. This loads a small part of the mod into
    sihost.exe that passes each answer to Explorer (only on the
    windowmanagement.dll build it was checked against). Off: Back stays
    inside UWP apps, as on Windows 11.
- hideTaskViewDesktopBar: true
  $name: Hide Task View's desktop bar in Tablet Mode
  $description: >-
    Windows 10 behaviour. Windows 10 and 11 merge all windows onto one desktop
    in Tablet Mode and block desktop changes; Windows 10's Task View showed no
    desktops there. Windows 11's Task View still shows its desktop bar; this
    hides it the way Windows 11 does on editions without virtual desktops
    (only on the Task View build it was checked against).
- topEdgeDragStrip: false
  $name: Catch drags in a strip along the top of the screen
  $description: >-
    Not Windows 10 behaviour. Gives the top-edge listener Windows 11's
    4-pixel strip across the top of the screen, so a drag from the very top
    also works over apps without a title bar there. The strip covers the
    caption buttons on the top pixel rows; clicks on them are passed on to
    non-elevated apps only.
- restoreLegacyMouseDrag: false
  $name: Deprecated edge-index mouse remap (leave OFF)
  $description: >-
    Caller-scoped Win10 compatibility fix for the tested twinui.dll build. Remaps only
    CEdgeUiManager::_IndexFromEdgeInput results 3 -> 2 for a CEdgeUiInput that the surviving
    _IsTopEdge method identifies as the legacy top edge, and only when called from
    MouseHitCornerOrEdge or MouseDragStart while real Tablet Mode compatibility is active.
    This prevents the earlier remap from contaminating bottom-edge mouse activity.

    v0.2.9 keeps that narrow remap unchanged and adds read-only tracing of the
    derived CTitleBarInvoker/CTaskbarInvoker virtual mouse methods. This closes a
    tracer blind spot: CEdgeInvoker wrappers can dispatch to derived v_* methods,
    so the base CEdgeInvoker::StartDrag hook alone cannot prove drag recognition
    did not occur.

    v0.3.0 adds read-only tracing for the normal Win32 mouse-message path that the
    Win10 baseline proved actually initiates drag: CEdgeUiInput::_WndProc, _OnMouseMove,
    _MouseMoveToCornerOrEdge, MouseHitCornerOrEdge, HitCornerOrEdge, and
    CTitleBarInvoker::v_Invoke.

    v0.3.1 adds a narrowly-scoped mouse transport bridge for the tested Win11 build.
    The Win10 baseline proved that WM_LBUTTONDOWN -> _OnMouseDown followed by held
    WM_MOUSEMOVE -> _OnMouseMove is what actually calls MouseDragStart. Win11 no longer
    delivers those mouse messages to the edge input window, while its raw mouse observer
    still receives the same physical input. For a left-button press at a monitor's top
    edge only, v0.3.1 reroutes that raw down/move sequence through the surviving
    _OnMouseDown/_OnMouseMove handlers. All non-top-edge raw input remains native.

    v0.3.2 additionally resolves the surviving CEdgeUiInput::s_fDisableTitlebarInvocation
    gate. The tested build already reports that flag as 0, so it is not the missing mouse gate.

    v0.3.3 fixes the actual top-edge state mismatch exposed by v0.3.2. Win10 and Win11
    _IsTopEdge are still the same tiny test (legacy edge index 2 or 8), but the tested Win11
    physical top-edge object reports index 3. During one verified physical-top-edge mouse
    bridge only, that same CEdgeUiInput reports _IsTopEdge=true and remaps
    _IndexFromEdgeInput 3 -> 2 only inside a physical-top MouseHitCornerOrEdge call or the
    subsequent MouseDragStart for that exact object. Bottom-edge traffic remains native.

    v0.3.4 widens only the bridge/hit-test acquisition slop from 8 to 32 physical pixels.
    The v0.3.3 trace showed the cursor genuinely dwelling at y=0, but the raw left-button
    down arrived at y=20, so the previous 8-pixel guard never armed. This does not widen
    any global edge mapping; it applies only to this raw edge-input compatibility bridge.

    v0.3.5 makes the bridge transport-independent. Some 25H2 runs deliver the raw mouse
    stream only through CEdgeInvoker::ObservedMouse* while the CEdgeUiInput observer
    callbacks are silent. The mod now remembers the exact CEdgeUiInput passed to
    InputObserveStart and, for that exact active invoker only, can arm/continue the same
    _OnMouseDown/_OnMouseMove bridge from CEdgeInvoker::ObservedMouseButtonDown/Move.
    Native invoker dispatch is suppressed only while this one top-edge bridge is active.
- bridgeLegacyMouseWin32Path: false
  $name: Deprecated raw-to-Win32 mouse bridge (leave OFF)
  $description: >-
    Build-specific v0.3.5 experiment. Only while real Tablet Mode compatibility is active,
    a raw left-button press within 32 physical pixels of a monitor top edge is treated as the missing
    Win10 WM_LBUTTONDOWN path, and subsequent raw motion while the physical left button is
    held is passed to the surviving _OnMouseMove handler. If the CEdgeUiInput raw observer
    is silent, v0.3.5 uses the already-active CEdgeInvoker raw callbacks as a fallback
    transport for that exact edge input/invoker pair. This is mouse-only; touch and
    pointer handling are unchanged.
- restoreLegacyTitlebarMouseInvocationGate: false
  $name: Restore legacy top-edge titlebar mouse invocation gate (experimental)
  $description: >-
    Build-specific compatibility gate for the native legacy titlebar listener.
    Resolves CEdgeUiInput::s_fDisableTitlebarInvocation and clears it only while real
    Tablet Mode compatibility is active. v0.3.9 additionally scopes the already-used
    WNF compatibility hook to CEdgeUiInput::SetVisible(true) only when that exact
    CEdgeUiInput reports legacy EDGEUI_INDEX 2. This makes the native Win11 SetVisible
    decision observe WNF_TMCN_ISTABLETMODE=1 just for the edge-2 call, matching Win10,
    without modifying the persistent/global WNF state or directly showing/uncloaking
    any HWND. The original titlebar-disable byte is restored when leaving Tablet Mode
    or unloading.
- restoreTabletTitlebarOverlay: false
  $name: Restore Tablet Mode titlebar overlay / hidden close button (experimental)
  $description: >-
    Forces only TitlebarOverlayHelpers::OverlayTitlebarsInTabletMode in twinui.dll and
    twinui.pcshell.dll while the real controller is in Tablet Mode. It deliberately leaves
    twinui.pcshell TabletModeHelpers and SnapServiceProvider gates untouched.
- restoreLegacyWindowManagementProfile: false
  $name: Restore Win10 Tablet window-management low-byte profile (experimental)
  $description: >-
    Narrow 25H2 experiment. Hooks only
    ViewPresentationMediator::ComputeMaskAndFeaturesForScenarios, calls the native
    implementation first, and while real Tablet Mode compatibility is active plus
    scenario bit 1 is present, restores the later-Win10 Tablet low-byte pair:
    feature 0x80 ON and feature 0x40 OFF. On the validated 25H2 profile this changes
    features 0x47F -> 0x4BF while preserving the native 0x700004FF mask, feature
    0x400, all higher/newer Windows 11 bits, and every other scenario. Leave OFF
    except for the controlled maximized-window drag test.

- tabletModeHandlesMoveSize: true
  $name: Let Tablet Mode handle dragging and resizing windows
  $description: >-
    Windows 10 hands a title-bar drag or border resize of an app window to
    Tablet Mode: the window shrinks and follows your finger or mouse (drop it
    on a side to snap, at the bottom to close), and snapped apps resize only
    from the divider between them. Windows 11 does this only for windows the
    shell marks, and its Tablet Mode marks none, so the desktop move and resize
    ran and Windows went back to Start. This marks resizable app windows while
    Tablet Mode is on and clears the marks when it ends. Validated
    twinui.pcshell build only.

- forceStartPropertiesTabletMode: true
  $name: Show Start in Tablet Mode while Tablet Mode is on
  $description: StartUI's own Tablet Mode property follows the mode Explorer publishes.
- forceShellModeEventTabletMode: true
  $name: Pass the real mode to StartUI's shell-mode event
- traceVerbPipeline: false
  $name: Trace TabletMode_OpenNewWindow verb pipeline
- mapOpenNewWindowToTabletMode: true
  $name: Map OpenNewWindow to TabletMode_OpenNewWindow
  $description: Used only while "Tell apps when Tablet Mode is on" is off. With that signal published, Start adds its own "Open new window" entry.
- mapOpenVerbFallbackToTabletMode: false
  $name: Map shell Open fallback to TabletMode_OpenNewWindow
  $description: Leave OFF. Generic Open is not the genuine Tablet Mode command.
- disableDirectLaunchForWin32Tiles: false
  $name: Disable modern direct launch for Win32 Start tiles
  $description: Leave OFF. The tested activation path did not use DirectLaunch.
- restoreTabletOpenNewWindowIcon: true
  $name: Restore Open in new window icon
  $description: Restores the genuine Windows 10 Tablet Mode glyph U+E8A7 for command 0x1C.
- traceTileActivation: false
  $name: Trace tile activation and verb icon state
- forceWin10InvocationSurface: true
  $name: Force Windows 10 invocation surface on normal tile click
- forceProvideStartWindowIdOnTileActivation: false
  $name: Force ProvideStartWindowIdOnTileActivation
  $description: Leave OFF. Genuine Windows 10 returned false.
- focusExistingDesktopAppOnTileClick: false
  $name: Focus existing desktop app on normal tile click
  $description: Leave OFF. The restored shell/broker switch path now handles compatible apps.
- waitTimeoutMs: 30000
  $name: Wait for StartUI module (ms)

- verbose: false
  $name: Verbose diagnostic logging
*/
// ==/WindhawkModSettings==

#include <windows.h>
#include <dwmapi.h>
#include <objbase.h>
#include <roapi.h>
#include <servprov.h>
#include <winstring.h>
#include <windows.data.xml.dom.h>
#include <windows.ui.core.h>
#include <windows.ui.notifications.h>
#include <sddl.h>
#include <shellapi.h>
#include <tlhelp32.h>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <string>
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <windhawk_api.h>

// Shared between the Explorer and StartMenuExperienceHost halves through
// Windhawk's per-mod storage: 1 while the real controller is in Tablet Mode.
constexpr wchar_t kPublishedTabletModeValue[] = L"tabletModeActive";
// The last mode the user switched to, for "Use the mode from last time".
constexpr wchar_t kLastModeValue[] = L"lastMode";
// StartMenuExperienceHost's half follows that value from a message-only
// window of this class on Start's UI thread (TM27). Explorer's half posts it
// kStartModeSyncNow after each switch, so Start follows at once instead of at
// its next poll.
constexpr wchar_t kStartModeSyncClass[] = L"WindhawkTabletModeStartModeSync";
constexpr UINT kStartModeSyncNow = WM_APP + 0x31;

// Shared between the Explorer and dwm.exe halves. In Tablet Mode, Windows
// 10's win32k gave a title-bar or border drag to the shell itself:
// xxxSysCommand -> DelegateMoveSizeToShell forced the mouse capture to the
// shell's window, let the shell's thread take the foreground and told it
// (NotifyShellSimplePayload). 26200's DelegateMoveSizeToShell does none of
// that; it posts a button-up to the app, drops the capture and tells only DWM
// (DwmAsyncNotifyWindowMoveSizeIntercepted, message 0x79, handled by
// dwmredir!CWindowManager::ProcessKernelOnlyAsyncLpc ->
// NotifyMoveSizeIntercept). The dwm.exe half posts each such intercept to
// this message-only window in the shell's Explorer.
constexpr wchar_t kMoveSizeRelayWindowClass[] = L"WindhawkTabletModeMoveSizeRelay";
constexpr wchar_t kMoveSizeRelayMessageName[] = L"WindhawkTabletModeMoveSizeIntercept";
// wParam: the relaying dwm.exe's process ID, or 0 when it stops relaying.
constexpr wchar_t kMoveSizeRelayHelloName[] = L"WindhawkTabletModeMoveSizeRelayHello";
// Exists while a dwm.exe relays. Its hello reaches only an Explorer whose
// relay window existed then; after a mod reload or an Explorer restart this
// tells the new one at once instead of at dwm.exe's next hand-off.
constexpr wchar_t kMoveSizeRelayPresenceName[] = L"Local\\WindhawkTabletModeMoveSizeRelay";

// The intercept's lParam: x in bits 0-23 and y in bits 24-47 (signed 24-bit,
// physical pixels), win32k's move/size type (1-8 borders, 9 move) in 48-55.
inline LPARAM PackMoveSizeIntercept(UINT type, POINT point) {
    const ULONG_PTR x = static_cast<ULONG_PTR>(static_cast<LONG_PTR>(point.x)) & 0xFFFFFF;
    const ULONG_PTR y = static_cast<ULONG_PTR>(static_cast<LONG_PTR>(point.y)) & 0xFFFFFF;
    return static_cast<LPARAM>(x | (y << 24) |
                               (static_cast<ULONG_PTR>(type & 0xFF) << 48));
}

inline void UnpackMoveSizeIntercept(LPARAM lParam, UINT* type, POINT* point) {
    const ULONG_PTR value = static_cast<ULONG_PTR>(lParam);
    auto signed24 = [](ULONG_PTR raw) {
        const LONG field = static_cast<LONG>(raw & 0xFFFFFF);
        return (field & 0x800000) ? field - 0x1000000 : field;
    };
    point->x = signed24(value);
    point->y = signed24(value >> 24);
    *type = static_cast<UINT>((value >> 48) & 0xFF);
}

// Shared between the Explorer and sihost.exe halves (TM24). The taskbar's
// Back first asks a UWP app to go back inside itself; only when the app says
// it did not does the shell go to the previous app or to Start. Windows 10's
// Explorer sent the key through its own ViewManagerBridge and completed the
// request with the app's answer (ViewManagerBridge::OnSystemKeyPressedComplete).
// 26200 moved that bridge into sihost.exe (windowmanagement.dll), and
// Explorer's request (windowmanagementapi's UniversalAppModelInProcStatics::
// SystemKeyPressedAsync, a one-way send) completes with "handled" as soon as
// it is sent, so Back never left a UWP app. The sihost.exe half posts each
// answer to this message-only window in the shell's Explorer: wParam the
// view (the app's CoreWindow, the id Explorer asked about), lParam 1 if the
// app handled Back.
constexpr wchar_t kBackRelayWindowClass[] = L"WindhawkTabletModeBackRelay";
constexpr wchar_t kBackRelayMessageName[] = L"WindhawkTabletModeBackAnswer";
// Exists while a sihost.exe relays the answers; Explorer waits for an answer
// only then.
constexpr wchar_t kBackRelayPresenceName[] = L"Local\\WindhawkTabletModeBackRelay";

namespace {

// The Windows build, whatever version the process claims to support.
DWORD OsBuild() {
    static const DWORD build = [] {
        using RtlGetVersion_t = LONG(NTAPI*)(OSVERSIONINFOW*);
        const auto rtlGetVersion = reinterpret_cast<RtlGetVersion_t>(
            GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion"));
        OSVERSIONINFOW version{};
        version.dwOSVersionInfoSize = sizeof(version);
        return rtlGetVersion && rtlGetVersion(&version) == 0 ? version.dwBuildNumber
                                                             : DWORD{0};
    }();
    return build;
}

constexpr DWORD kFirstWindows11Build = 22000;

// A function's address in images harvested from Winbindex (PE timestamp and
// image size) and their public PDBs.
struct HarvestedFunction {
    DWORD timestamp;
    DWORD imageSize;
    DWORD rva;
};

// 0 when the table does not list the image.
template <size_t N>
DWORD HarvestedRva(HMODULE module, const HarvestedFunction (&table)[N]) {
    auto* base = reinterpret_cast<const BYTE*>(module);
    auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0 ||
        dos->e_lfanew > 0x100000) return 0;
    auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE ||
        nt->FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64) {
        return 0;
    }
    for (const HarvestedFunction& entry : table) {
        if (entry.timestamp == nt->FileHeader.TimeDateStamp &&
            entry.imageSize == nt->OptionalHeader.SizeOfImage) {
            return entry.rva;
        }
    }
    return 0;
}

// Windhawk downloads the symbols when it does not have them yet, so this is
// only called on a worker thread.
void* FindFunctionSymbol(HMODULE module, PCWSTR decoratedName) {
    WH_FIND_SYMBOL_OPTIONS options{};
    options.optionsSize = sizeof(options);
    options.noUndecoratedSymbols = TRUE;
    WH_FIND_SYMBOL symbol{};
    HANDLE search = Wh_FindFirstSymbol(module, &options, &symbol);
    if (!search) return nullptr;
    void* found = nullptr;
    do {
        PCWSTR decorated = symbol.symbolDecorated;
        if (!decorated || !*decorated) decorated = symbol.symbol;
        if (decorated && wcscmp(decorated, decoratedName) == 0) found = symbol.address;
    } while (!found && Wh_FindNextSymbol(search, &symbol));
    Wh_FindCloseSymbol(search);
    return found;
}

std::atomic<LONG> g_activeHookCalls{0};

struct ActiveHookGuard {
    ActiveHookGuard() noexcept {
        g_activeHookCalls.fetch_add(1, std::memory_order_acq_rel);
    }
    ~ActiveHookGuard() noexcept {
        g_activeHookCalls.fetch_sub(1, std::memory_order_acq_rel);
    }
    ActiveHookGuard(const ActiveHookGuard&) = delete;
    ActiveHookGuard& operator=(const ActiveHookGuard&) = delete;
};

bool DrainActiveHookCalls(const wchar_t* phase, DWORD timeoutMs = 2000) {
    const ULONGLONG deadline = GetTickCount64() + timeoutMs;
    while (g_activeHookCalls.load(std::memory_order_acquire) > 0 &&
           GetTickCount64() < deadline) {
        Sleep(1);
    }
    const LONG remaining = g_activeHookCalls.load(std::memory_order_acquire);
    if (remaining > 0) {
        HMODULE pinned = nullptr;
        GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                GET_MODULE_HANDLE_EX_FLAG_PIN,
            reinterpret_cast<LPCWSTR>(&DrainActiveHookCalls),
            &pinned);
        Wh_Log(L"%ls: timed out waiting for %ld active hook call(s); pinning module",
               phase, remaining);
        return false;
    }
    return true;
}

}  // namespace

namespace ExplorerHost {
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

const GUID kIidPrivilegedArrangementOperations = {
    0x4AA32B90, 0xA324, 0x4D8B,
    {0xAA, 0x7E, 0xC8, 0xA4, 0xB1, 0x3E, 0x5B, 0x90}};

struct ITabletModeController : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetMode(int* mode) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetMode(int mode, int trigger) = 0;
};

constexpr DWORD kExpectedTwinuiTimestamp = 0x7827BEC5;
constexpr DWORD kExpectedTwinuiSizeOfImage = 0x004FD000;
constexpr DWORD kExpectedPcshellTimestamp = 0x6A6F7B81;
constexpr DWORD kExpectedPcshellSizeOfImage = 0x0091E000;
// twinui.dll functions whose calls of TabletModeHelpers::IsTabletMode and
// CEdgeUiManager::_IndexFromEdgeInput the edge-input hooks answer differently;
// all other callers stay native. Looked up by symbol.
struct TwinuiCallers {
    uintptr_t layoutEdgeUiInputs = 0;  // CEdgeUiManager::_LayoutEdgeUiInputs
    uintptr_t edgePointerUpdate = 0;   // CEdgeUiInput::_OnPointerUpdate
    uintptr_t mouseHit = 0;            // CEdgeUiManager::MouseHitCornerOrEdge
    uintptr_t mouseDragStart = 0;      // CEdgeUiManager::MouseDragStart
};
TwinuiCallers g_twinuiCallers;

// The start of the function an address belongs to. A part of a function laid
// out elsewhere names it through chained unwind data.
uintptr_t FunctionStartOf(const void* address) {
#if defined(_M_AMD64) || defined(__x86_64__)
    DWORD64 base = 0;
    PRUNTIME_FUNCTION function =
        RtlLookupFunctionEntry(reinterpret_cast<DWORD64>(address), &base, nullptr);
    for (int depth = 0; function && depth < 8; ++depth) {
        if (function->UnwindData & 1) {
            function = reinterpret_cast<PRUNTIME_FUNCTION>(
                base + (function->UnwindData & ~DWORD{1}));
            continue;
        }
        const BYTE* info = reinterpret_cast<const BYTE*>(base + function->UnwindData);
        if (!((info[0] >> 3) & UNW_FLAG_CHAININFO)) return base + function->BeginAddress;
        const size_t codes = info[2];
        function = reinterpret_cast<PRUNTIME_FUNCTION>(
            const_cast<BYTE*>(info) + 4 + ((codes + 1) & ~size_t{1}) * 2);
    }
    return 0;
#else
    (void)address;
    return 0;
#endif
}

// Exact images whose TabletModeController availability byte is known. Each
// offset is relative to the queried ITabletModeController interface pointer and
// was derived from that image's TabletModeController::SetMode ->
// SetModeInternal disassembly (carried over from the toggle mod). Unknown or
// updated images still switch modes through COM, without the private write.
struct ControllerPrivateLayout {
    DWORD timestamp;
    DWORD imageSize;
    GUID pdbGuid;
    DWORD pdbAge;
    uintptr_t getModeRva;
    uintptr_t setModeRva;
    ptrdiff_t availabilityOffset;
    PCWSTR description;
    // TabletModeController::RuntimeClassInitialize still has Windows 10's
    // shape on this build (checked by disassembly): the mode at object +0xC0,
    // ITabletModeController at object +0x68, and the session key
    // "TabletModeControllerInitialized" telling a sign-in from an Explorer
    // restart. The startup mode can then be chosen there, as Windows 10 did
    // (ChooseControllerStartupMode). Windows 10 makes that choice itself.
    bool nativeStartup;
};

const ControllerPrivateLayout kControllerLayouts[] = {
    {0x56CC01C3, 0x00B0B000,
     {0xF3A10074, 0xE913, 0x4D49,
      {0x89, 0x44, 0xBE, 0xF7, 0x68, 0x60, 0xC1, 0x2E}},
     // SetMode passes interface-0x50, SetModeInternal checks object+0x288
     // (0x2A0, used before 0.5.15, was another field).
     1, 0x000625F0, 0x000303D0, 0x238,
     L"Windows 10 1511 / twinui 10.0.10586.0", false},
    {0x87FD012A, 0x006AB000,
     {0x5EE08652, 0xFE57, 0x6C43,
      {0x57, 0x6A, 0x79, 0x23, 0x7A, 0x4F, 0x0A, 0x4B}},
     1, 0x00088A00, 0x003D0AF0, 0x230,
     L"Windows 10 1809 / twinui 10.0.17763.1", false},
    {0x15FB3EA7, 0x0061B000,
     {0xF8BC0855, 0x7F2F, 0xC0C9,
      {0x21, 0x66, 0x01, 0xE9, 0xE3, 0xB6, 0x28, 0x4A}},
     1, 0x0008C090, 0x003D9D70, 0x240,
     L"Windows 10 22H2 / twinui 10.0.19041.3636", false},
    // Windows 11 21H2 and 22H2/23H2 (Winbindex, Microsoft's symbol server):
    // SetMode -> SetModeInternal(this - 0x68) refuses Tablet Mode with
    // 0x8007139F while object+0x2B0 is 0, as 26200 does with object+0x2B8.
    {0x3D4F3484, 0x005AA000,
     {0x6B64F818, 0x38A9, 0x3433,
      {0x99, 0xDA, 0xCB, 0xB8, 0xDB, 0x05, 0x66, 0x6B}},
     1, 0x0008BF70, 0x003DB470, 0x248,
     L"Windows 11 21H2 / twinui 10.0.22000.3147", true},
    {0x54605963, 0x005AB000,
     {0x06517E1D, 0xCF71, 0xE47B,
      {0xF8, 0x88, 0xFD, 0x9C, 0xD4, 0x5B, 0x53, 0xF7}},
     1, 0x0004AC90, 0x003DA7A0, 0x248,
     L"Windows 11 22H2/23H2 / twinui 10.0.22621.6489", true},
    // 22631.6060 install (its twinui.dll.mui still reports 10.0.22621.3085).
    {0x23866CAB, 0x005A9000,
     {0xAD21CE02, 0x9C21, 0x488A,
      {0xA7, 0xF7, 0x88, 0x31, 0x5A, 0xE9, 0xB5, 0x44}},
     1, 0x0005CEF0, 0x003D8340, 0x248,
     L"Windows 11 22H2/23H2 / twinui 10.0.22621.6060", true},
    {0xF6316973, 0x00517000,
     {0xDA5179B9, 0x6A98, 0xCC5D,
      {0x5C, 0x78, 0x43, 0xBE, 0x1F, 0xD3, 0x87, 0xE5}},
     1, 0x000C3E40, 0x00356990, 0x258,
     // Its RuntimeClassInitialize has Windows 10's shape while the RLTM
     // feature is off, and fails fast while it is on (see "Builds that remove
     // Tablet Mode").
     L"Windows 11 25H2 VHDX / twinui 10.0.26100.8328", true},
    {0x7827BEC5, 0x004FD000,
     {0x703B71F3, 0x6094, 0x508A,
      {0x2C, 0x32, 0x63, 0x4A, 0x12, 0xCB, 0x2D, 0xBC}},
     1, 0x000C96A0, 0x00346E20, 0x250,
     L"Windows 11 25H2 / twinui 10.0.26100.1", true},
};

// Object offsets shared by every layout marked nativeStartup.
constexpr ptrdiff_t kControllerInterfaceOffset = 0x68;
constexpr ptrdiff_t kControllerModeOffset = 0xC0;

constexpr int kStartModeDesktop = 0;
constexpr int kStartModeTablet = 1;
constexpr int kStartModeLast = 2;

// Optional, non-native toggles carried over from the toggle mod.
constexpr UINT_PTR kTabletModeMenuCommand = 0x7E10;
constexpr UINT kTrayCallbackMessage = WM_APP + 0x731;
constexpr UINT kTrayModeChangedMessage = WM_APP + 0x732;
constexpr UINT kTrayIconId = 1;
constexpr wchar_t kTrayWindowClassName[] =
    L"Windhawk.Win10TabletModeRestoration.TrayWindow";
// "TabletMode" in Segoe MDL2 Assets, the glyph Windows 10's quick action used.
constexpr wchar_t kTrayGlyphFace[] = L"Segoe MDL2 Assets";
constexpr wchar_t kTabletModeGlyph[] = L"\xEBFC";

// Legacy Windows 10 Tablet Mode state still consumed by the modern
// ApplicationTileActivationBroker switch/reuse path. Windows 11 leaves this
// state at 0 even after the surviving real TabletModeController enters mode 1.
constexpr unsigned long long kWnfTmcnIsTabletMode =
    0x0F850339A3BC0835ULL;

// CTaskListWnd's private touch flag in the loaded ExplorerPatcher taskbar, read
// from CTaskListWnd::_ComputeSingleButtonWidth (FindEpTouchWidthFlag); 0 when
// that variant has none.
std::atomic<ptrdiff_t> g_epTouchWidthFlag{0};
std::atomic<int> g_startMode{kStartModeTablet};
std::atomic<bool> g_showTrayIcon{false};
std::atomic<bool> g_showTaskbarMenuItem{false};
std::atomic<bool> g_publishTabletModeSignal{true};
std::atomic<bool> g_bypassAvailability{true};
std::atomic<DWORD> g_minimumExplorerAgeMs{10000};
std::atomic<DWORD> g_shellStableMs{1500};
std::atomic<DWORD> g_startupDelayMs{500};
std::atomic<int> g_modeTrigger{4};
std::atomic<bool> g_restoreOnUnload{true};
std::atomic<bool> g_forceExplorerTablet{true};
std::atomic<bool> g_forceExplorerImmersive{false};
std::atomic<bool> g_forceExplorerPatcherTablet{true};
std::atomic<bool> g_restoreStartAppSwitchBehavior{true};
std::atomic<bool> g_forceTouchFriendlyTaskButtons{true};
std::atomic<DWORD> g_epWaitMs{30000};
std::atomic<bool> g_refreshTaskbarAfterModeTransition{true};
std::atomic<DWORD> g_taskbarRefreshDelayMs{150};
std::atomic<bool> g_traceLegacyTabletWindowGestures{false};
std::atomic<bool> g_traceDesktopDragIdentity{false};
std::atomic<bool> g_restoreLegacyEdgeSwipeGate{true};
std::atomic<bool> g_forceTopEdgeListener{true};
std::atomic<bool> g_topEdgeDragStrip{false};
std::atomic<bool> g_relayMoveSizeThroughDwm{true};
std::atomic<bool> g_keepDragAfterQuickRelease{false};
std::atomic<bool> g_relayBackThroughSihost{true};
std::atomic<bool> g_hideTaskViewDesktopBar{true};
std::atomic<bool> g_restoreLegacyMouseDrag{false};
std::atomic<bool> g_bridgeLegacyMouseWin32Path{false};
std::atomic<bool> g_restoreLegacyTitlebarMouseInvocationGate{true};
std::atomic<bool> g_restoreTabletTitlebarOverlay{true};
std::atomic<bool> g_restoreLegacyWindowManagementProfile{false};
std::atomic<bool> g_tabletModeHandlesMoveSize{true};
std::atomic<bool> g_oneDisplayOnly{true};
std::atomic<bool> g_verbose{false};

std::atomic<bool> g_afterInit{false};
std::atomic<bool> g_unloading{false};
SRWLOCK g_postInitHookLock = SRWLOCK_INIT;

struct ScopedPostInitHookLock {
    ScopedPostInitHookLock() { AcquireSRWLockExclusive(&g_postInitHookLock); }
    ~ScopedPostInitHookLock() { ReleaseSRWLockExclusive(&g_postInitHookLock); }
    ScopedPostInitHookLock(const ScopedPostInitHookLock&) = delete;
    ScopedPostInitHookLock& operator=(const ScopedPostInitHookLock&) = delete;
};
std::atomic<bool> g_compatActive{false};
std::atomic<unsigned long> g_cTrayTabletCalls{0};
std::atomic<unsigned long> g_cTrayImmersiveCalls{0};
std::atomic<unsigned long> g_epTrayCalls{0};
std::atomic<unsigned long> g_epTaskBandCalls{0};
std::atomic<unsigned long> g_epButtonWidthCalls{0};
std::atomic<unsigned long> g_startSwitchWnfOverrideCount{0};
std::atomic<unsigned long> g_edgeSetVisibleWnfOverrideCount{0};
std::atomic<bool> g_wnfQueryHookQueued{false};
std::atomic<unsigned long> g_gesturePointerDownCalls{0};
std::atomic<unsigned long> g_gesturePointerUpdateCalls{0};
std::atomic<unsigned long> g_gesturePointerUpCalls{0};
std::atomic<unsigned long> g_gestureStartSwipeCalls{0};
std::atomic<unsigned long> g_gestureStartExtendedSwipeCalls{0};
std::atomic<unsigned long> g_gestureContinueSwipeCalls{0};
std::atomic<unsigned long> g_gestureCommitSwipeCalls{0};
std::atomic<unsigned long> g_gestureCancelSwipeCalls{0};
std::atomic<unsigned long> g_mouseStartDragCalls{0};
std::atomic<unsigned long> g_mouseContinueDragCalls{0};
std::atomic<unsigned long> g_mouseCommitDragCalls{0};
std::atomic<unsigned long> g_mouseCancelDragCalls{0};
std::atomic<unsigned long> g_mouseManagerDragStartCalls{0};
std::atomic<unsigned long> g_mouseAcquireInvokerCalls{0};
std::atomic<unsigned long> g_mouseIndexRemapCalls{0};
std::atomic<unsigned long> g_mouseObservedDownCalls{0};
std::atomic<unsigned long> g_mouseHandleObservedCalls{0};
std::atomic<unsigned long> g_mouseObservedMoveCalls{0};
std::atomic<unsigned long> g_edgeInvokerObservedDownCalls{0};
std::atomic<unsigned long> g_edgeInvokerObservedMoveCalls{0};
std::atomic<unsigned long> g_edgeInvokerStartDragCalls{0};
std::atomic<unsigned long> g_titleBarObservedDownCalls{0};
std::atomic<unsigned long> g_titleBarObservedMoveCalls{0};
std::atomic<unsigned long> g_titleBarStartDragCalls{0};
std::atomic<unsigned long> g_titleBarStartServiceQueryCalls{0};
thread_local bool g_inTitleBarStartDrag = false;
// v0.3.7: per-call state used only to classify CTitleBarInvoker::v_StartDrag's
// two immediate fallible substeps. This never changes the returned HRESULT.
thread_local bool g_titleBarStartQuerySeen = false;
thread_local HRESULT g_titleBarStartQueryHr = S_OK;
thread_local void* g_titleBarStartQueryService = nullptr;
thread_local void* g_titleBarStartSlot48 = nullptr;
thread_local unsigned long g_titleBarQueryDepth = 0;
std::atomic<unsigned long> g_titleBarContinueDragCalls{0};
std::atomic<unsigned long> g_titleBarCommitDragCalls{0};
std::atomic<unsigned long> g_titleBarCancelDragCalls{0};
std::atomic<unsigned long> g_taskbarObservedDownCalls{0};
std::atomic<unsigned long> g_taskbarObservedMoveCalls{0};
std::atomic<unsigned long> g_mouseOnDownCalls{0};
std::atomic<unsigned long> g_mouseOnUpCalls{0};
std::atomic<unsigned long> g_mouseWndProcCalls{0};
std::atomic<unsigned long> g_mouseIsMousePenCalls{0};
std::atomic<unsigned long> g_mouseOnMoveCalls{0};
std::atomic<unsigned long> g_mouseMoveToEdgeCalls{0};
std::atomic<unsigned long> g_mouseManagerHitCalls{0};
std::atomic<unsigned long> g_mouseInvokerHitCalls{0};
std::atomic<unsigned long> g_titleBarInvokeCalls{0};
std::atomic<unsigned long> g_mouseBridgeDownCalls{0};
std::atomic<unsigned long> g_mouseBridgeMoveCalls{0};
std::atomic<unsigned long> g_mouseBridgeUpCalls{0};
std::atomic<unsigned long> g_mouseTitlebarGatePatches{0};
std::atomic<unsigned long> g_mouseTopEdgeForces{0};
std::atomic<unsigned long> g_gestureShowAppResizeCalls{0};
std::atomic<unsigned long> g_gestureInputInitCalls{0};
std::atomic<unsigned long> g_gestureMoveSizeAttemptedCalls{0};
std::atomic<unsigned long> g_viewMediatorMoveCalls{0};
std::atomic<unsigned long> g_tabletPositionerManagerMoveCalls{0};
std::atomic<unsigned long> g_shellPositionerChangedCalls{0};
std::atomic<unsigned long> g_tabletPositionerChangedCalls{0};
std::atomic<unsigned long> g_desktopPositionerChangedCalls{0};
std::atomic<unsigned long> g_desktopChromeCalls{0};
std::atomic<unsigned long> g_tabletChromeCalls{0};
std::atomic<unsigned long> g_snapToLocationCalls{0};
std::atomic<unsigned long> g_handleTabletSnappingCalls{0};
std::atomic<unsigned long> g_handleDesktopSnappingCalls{0};
std::atomic<unsigned long> g_showSnapAssistCalls{0};
std::atomic<unsigned long> g_createArrangementDragCalls{0};
std::atomic<unsigned long> g_swapPositionersForViewsCalls{0};
std::atomic<unsigned long> g_changePositionerForViewCalls{0};
std::atomic<unsigned long> g_positionerHandoffCalls{0};
std::atomic<unsigned long> g_positionerHandoffArrayCalls{0};
std::atomic<unsigned long> g_positionerHandoffAppCalls{0};
std::atomic<unsigned long> g_edgeLayoutCalls{0};
std::atomic<unsigned long> g_edgeDelayedInitCalls{0};
std::atomic<unsigned long> g_edgeObserveStartCalls{0};
std::atomic<unsigned long> g_edgeSetVisibleCalls{0};
std::atomic<unsigned long> g_edgeRegisterRawInputCalls{0};
std::atomic<unsigned long> g_edgePointerDownCalls{0};
std::atomic<unsigned long> g_edgePointerUpdateCalls{0};
std::atomic<unsigned long> g_edgePointerUpCalls{0};
std::atomic<unsigned long> g_edgeTabletGateForcedCalls{0};
std::atomic<unsigned long> g_titlebarOverlayForcedCalls{0};
std::atomic<unsigned long> g_windowManagementProfileAdjustments{0};
std::atomic<unsigned long> g_perWindowInterceptApplyCalls{0};
std::atomic<unsigned long> g_perWindowInterceptRemoveCalls{0};
std::atomic<unsigned long> g_perWindowInterceptQueryFailures{0};
std::atomic<unsigned long> g_dragIdentityDownCalls{0};
std::atomic<unsigned long> g_dragIdentityUpCalls{0};
std::atomic<unsigned long> g_dragIdentityMoveSizeCalls{0};

// twinui.pcshell.dll can be absent when Windhawk injects into a freshly started
// Explorer. Track queued pcshell-dependent hooks so the post-init worker can
// install them when the module appears, before the real Tablet Mode transition
// whenever shell startup ordering permits.
std::atomic<bool> g_pcshellGestureHooksQueued{false};
std::atomic<bool> g_twinuiTitlebarHookQueued{false};
std::atomic<bool> g_pcshellTitlebarHookQueued{false};
std::atomic<bool> g_pcshellWindowManagementHookQueued{false};

std::atomic<HANDLE> g_stopEvent{nullptr};
HANDLE g_controllerThread = nullptr;
HANDLE g_epThread = nullptr;
HANDLE g_dragIdentityThread = nullptr;
HANDLE g_perWindowInterceptThread = nullptr;

HMODULE g_twinui = nullptr;
bool g_loadedTwinui = false;
bool g_controllerBuildSupported = false;
const ControllerPrivateLayout* g_controllerLayout = nullptr;
// The caller-RVA edge hooks were measured on one twinui.dll image only.
bool g_twinuiIsValidatedBuild = false;

std::atomic<int> g_originalMode{-1};
std::atomic<int> g_originalAvailability{-1};
std::atomic<bool> g_changedMode{false};
std::atomic<bool> g_leftAvailabilityForced{false};
// The one-display rule's state (controller thread only).
bool g_leftTabletModeForDisplays = false;
int g_displayCountSample = -1;

// While the mod has the controller's mode changed, this bookkeeping (the mode
// and availability to restore, and what the mod changed) is also kept in the
// mod's storage, and deleted once the mode is restored. A copy of the mod
// that loads into a running shell takes it from there instead of treating the
// mode it finds as the original: after a reload for new settings, or an
// unload that never restored (an early 0.5.14 build lost it on a settings
// reload, and every later copy took Tablet Mode for Windows' own mode and
// stopped leaving it on unload).
constexpr wchar_t kModeBookkeepingValue[] = L"modeBookkeeping";

int PackModeBookkeeping() {
    return ((g_originalMode.load() + 1) & 0x3) |
           (((g_originalAvailability.load() + 1) & 0x1FF) << 2) |
           (g_changedMode.load() ? 1 << 11 : 0) |
           (g_leftAvailabilityForced.load() ? 1 << 12 : 0) |
           (g_leftTabletModeForDisplays ? 1 << 13 : 0);
}

void UnpackModeBookkeeping(int state) {
    g_originalMode = (state & 0x3) - 1;
    g_originalAvailability = ((state >> 2) & 0x1FF) - 1;
    g_changedMode = (state & (1 << 11)) != 0;
    g_leftAvailabilityForced = (state & (1 << 12)) != 0;
    g_leftTabletModeForDisplays = (state & (1 << 13)) != 0;
}

// Only the Explorer that owns the shell changes the mode and calls this.
void SaveModeBookkeeping() {
    if (g_changedMode.load() || g_leftAvailabilityForced.load()) {
        Wh_SetIntValue(kModeBookkeepingValue, PackModeBookkeeping());
    } else {
        Wh_DeleteValue(kModeBookkeepingValue);
    }
}

// The mode the controller started in when the mod chose it inside the
// controller's own initialization, as Windows 10 did
// (ChooseControllerStartupMode); -1 when the controller had started before the
// mod's hook, or the build has no such choice, so the controller thread
// switches modes the usual way.
std::atomic<int> g_nativeStartupMode{-1};
// That choice left Tablet Mode for the one-display rule, with this many
// displays; the controller thread takes them over as its own state.
std::atomic<bool> g_nativeStartupLeftForDisplays{false};
std::atomic<int> g_nativeStartupDisplays{-1};
// twinui.pcshell.dll loaded by the mod for a shell that was about to start.
HMODULE g_pcshellLoadedForStartup = nullptr;
HMODULE g_loadedQueryServiceModule = nullptr;
HMODULE g_loadedServiceProviderModule = nullptr;
// Explorer's age when Wh_ModInit began and ended (~0 if unknown).
ULONGLONG g_modInitStartAgeMs = ~0ULL;
ULONGLONG g_modInitEndAgeMs = ~0ULL;
// How the last shell start went, kept in the mod's storage so it can be read
// after a sign-in, before any log viewer runs.
constexpr wchar_t kLastShellStartValue[] = L"lastShellStart";

// Toggle requests from the optional tray icon and taskbar menu item.
std::atomic<HANDLE> g_toggleEvent{nullptr};
HANDLE g_trayThread = nullptr;
std::atomic<bool> g_togglePending{false};
std::atomic<HWND> g_trayWindow{nullptr};
UINT g_taskbarCreatedMessage = 0;
// Touched only on the tray UI thread.
bool g_trayIconAdded = false;
unsigned g_trayAddFailures = 0;  // in a row
int g_trayNotifyVersion = 0;  // 4, 3, or 0 when the shell accepted neither
bool g_trayMenuOpen = false;
HICON g_trayGlyphOff = nullptr;
HICON g_trayGlyphOn = nullptr;
// True while the taskbar menu ExplorerPatcher built last carries this mod's
// item. 0x7E10 is claimed only then, so ExplorerPatcher keeps its own commands.
std::atomic<bool> g_taskbarMenuItemAppended{false};

using MemberBool_t = bool(__cdecl*)(void* pThis);
using StaticBool_t = bool(__cdecl*)();
using ComputeSingleButtonWidth_t =
    int(__cdecl*)(void* pThis, int groupType, void* taskBtnGroup,
                  int* constrainedWidth);

using WnfQueryCallback_t = LONG(NTAPI*)(
    unsigned long long stateName, ULONG changeStamp, void* typeId,
    void* callbackContext, const void* buffer, ULONG length);
using RtlQueryWnfStateData_t = LONG(NTAPI*)(
    ULONG* changeStamp, unsigned long long stateName, void* callback,
    void* callbackContext, const void* typeId);
using TrySwitchToAppIfTabletMode_t = bool (*)(const wchar_t* appId);
using TabletInputInit_t = HRESULT(__cdecl*)(void* pThis, int source, void* callback);
using TabletInputPointer_t = void(__cdecl*)(void* pThis, unsigned int pointerId, POINT point);
using TabletSwipe_t = HRESULT(__cdecl*)(void* pThis, unsigned int pointerId, POINT point);
using TabletExtendedSwipe_t = HRESULT(__cdecl*)(void* pThis, POINT point1, unsigned int pointerId, POINT point2);
using TabletCancelSwipe_t = HRESULT(__cdecl*)(void* pThis);
using TabletDrag_t = HRESULT(__cdecl*)(void* pThis, POINT point);
using TabletCancelDrag_t = HRESULT(__cdecl*)(void* pThis);
using EdgeUiMouseDragStart_t = HRESULT(__cdecl*)(void* pThis, void* edgeInput, void** mouseInvocation);
using EdgeUiIndexFromInput_t = int(__cdecl*)(void* pThis, void* edgeInput);
using EdgeUiAcquireMouseInvoker_t = HRESULT(__cdecl*)(void* pThis, int edgeIndex, void** mouseInvocation);
using EdgeUiObservedMouseButton_t = HRESULT(__cdecl*)(void* pThis, POINT point, int button);
using EdgeUiObservedMouseMove_t = HRESULT(__cdecl*)(void* pThis, POINT point, unsigned short flags, POINT anchorPoint);
using EdgeInvokerPoint_t = HRESULT(__cdecl*)(void* pThis, POINT point);
using EdgeInvokerMove_t = HRESULT(__cdecl*)(void* pThis, POINT point, POINT anchorPoint);
using DerivedInvokerObserve_t = void(__cdecl*)(void* pThis, POINT point);
using DerivedInvokerDrag_t = HRESULT(__cdecl*)(void* pThis, POINT point);
using DerivedInvokerCancel_t = HRESULT(__cdecl*)(void* pThis);
using EdgeUiHandleObservedMouseInput_t = void(__cdecl*)(void* pThis, bool buttonDown, POINT point, POINT anchorPoint);
using EdgeUiOnMouseDown_t = void(__cdecl*)(void* pThis, POINT point, bool fromRawInput);
using EdgeUiOnMouseUp_t = void(__cdecl*)(void* pThis, POINT point);
using EdgeUiWndProc_t = LRESULT(__cdecl*)(void* pThis, unsigned int msg, UINT_PTR wParam, LONG_PTR lParam, bool forwarded);
using EdgeUiIsMousePen_t = int(__cdecl*)(void* pThis);
using EdgeUiIsTopEdge_t = bool(__cdecl*)(void* pThis);
using EdgeUiOnMouseMove_t = void(__cdecl*)(void* pThis, POINT point, bool a, bool b);
using EdgeUiMoveToCornerOrEdge_t = HRESULT(__cdecl*)(void* pThis, int cornerOrEdge, POINT point, bool a, bool b, bool c);
using EdgeUiMouseHitCornerOrEdge_t = HRESULT(__cdecl*)(void* pThis, void* edgeInput, bool a, bool b, POINT point, bool* outHit, void** outInvoker);
using EdgeInvokerHitCornerOrEdge_t = HRESULT(__cdecl*)(void* pThis, int cornerOrEdge, POINT point, int* notification, int arg);
using DerivedInvokerInvoke_t = HRESULT(__cdecl*)(void* pThis, bool a, POINT point, int rawType);
using TabletShowAppResize_t = HRESULT(__cdecl*)(void* pThis, void* applicationView, int moveSizeType, POINT point);
using TabletMoveSizeAttempted_t = HRESULT(__cdecl*)(void* pThis, void* applicationView, int moveSizeType);
using SnapToLocation_t = HRESULT(__cdecl*)(void* pThis, void* applicationView,
                                              int snapLocation, int flags, RECT* snapRect);
using HandleTabletModeSnapping_t = HRESULT(__cdecl*)(void* pThis, void* applicationView,
                                                      int snapLocation, RECT* snapRect);
using HandleDesktopModeSnapping_t = HRESULT(__cdecl*)(void* pThis, void* applicationView,
                                                       int snapLocation, int flags, RECT* snapRect);
using ShowSnapAssist_t = HRESULT(__cdecl*)(void* pThis);
using CreateWindowArrangementViewForDrag_t = HRESULT(__cdecl*)(
    void* pThis, void* applicationView, void** unknownOut);
using UpstreamMoveSizeAttempted_t = void(__cdecl*)(void* pThis, HWND hwnd, void* applicationView, ULONG arg1, ULONG arg2);
using PositionerTabletModeChanged_t = HRESULT(__cdecl*)(void* pThis, int state);
using GetChromeConfigurationForView_t = HRESULT(__cdecl*)(void* pThis, void* applicationView, int* chromeOptions, void** titlebarConfiguration);
using SwapPositionersForViews_t = HRESULT(__cdecl*)(void* pThis, int fromType, int toType);
using ChangePositionerForView_t = HRESULT(__cdecl*)(void* pThis, void* applicationView, int positionerType, bool force);
using PerformPositionerHandoffView_t = HRESULT(__cdecl*)(void* pThis, void* applicationView, int fromType, int toType);
using PerformPositionerHandoffArray_t = HRESULT(__cdecl*)(
    void* pThis, void* objectArray, void* sourceMonitor, void* targetMonitor,
    void* presentationArgs, int fromType, int toType);
using PerformPositionerHandoffApp_t = HRESULT(__cdecl*)(
    void* pThis, void* applicationView, void* sourceMonitor, void* targetMonitor,
    void* presentationArgs, int fromType, int toType);
using EdgeUiLayout_t = HRESULT(__cdecl*)(void* pThis, int reason);
using EdgeUiSimple_t = HRESULT(__cdecl*)(void* pThis);
using EdgeUiInputObserveStart_t = HRESULT(__cdecl*)(void* pThis, void* edgeInput);
using EdgeUiSetVisible_t = HRESULT(__cdecl*)(void* pThis, bool visible);
using EdgeUiGetAssignedEdge_t = HRESULT(__cdecl*)(void* pThis, int* edge);
using EdgeUiPosition_t = HRESULT(__cdecl*)(void* pThis, const RECT* monitor,
                                           int reason, bool flag);
using EdgeUiGetListenerHwnd_t = HWND(__cdecl*)(void* pThis);
using EdgeUiRegisterRawInput_t = void(__cdecl*)(void* pThis, bool enable);
using EdgeUiPointerDown_t = void(__cdecl*)(void* pThis, unsigned int pointerId, POINT point, bool isPrimary);
using EdgeUiPointer_t = void(__cdecl*)(void* pThis, unsigned int pointerId, POINT point);
using IUnknown_QueryService_t = HRESULT(WINAPI*)(IUnknown* punk, REFGUID guidService, REFIID riid, void** ppvOut);

MemberBool_t CTray_IsTabletModeEnabled_Original = nullptr;
MemberBool_t CTray_IsModeImmersive_Original = nullptr;
MemberBool_t EP_TrayUI_IsTabletModeEnabled_Original = nullptr;
MemberBool_t EP_CTaskBand_IsTabletModeEnabled_Original = nullptr;
ComputeSingleButtonWidth_t EP_ComputeSingleButtonWidth_Original = nullptr;
using BuildContextMenu_t = HMENU(__cdecl*)(void* pThis, int flags);
using ContextMenuInvoke_t = void(__cdecl*)(void* pThis, int command,
                                           const RECT* rect);
BuildContextMenu_t EP_TrayUI_BuildContextMenu_Original = nullptr;
ContextMenuInvoke_t EP_TrayUI_ContextMenuInvoke_Original = nullptr;
RtlQueryWnfStateData_t RtlQueryWnfStateData_Original = nullptr;
TrySwitchToAppIfTabletMode_t TrySwitchToAppIfTabletMode_Original = nullptr;
IUnknown_QueryService_t IUnknown_QueryService_Original = nullptr;
TabletInputInit_t TabletModeInputHandler_RuntimeClassInitialize_Original = nullptr;
TabletInputPointer_t TabletModeInputHandler_PointerDown_Original = nullptr;
TabletInputPointer_t TabletModeInputHandler_PointerUpdate_Original = nullptr;
TabletInputPointer_t TabletModeInputHandler_PointerUp_Original = nullptr;
TabletSwipe_t TabletModeViewManager_StartSwipe_Original = nullptr;
TabletExtendedSwipe_t TabletModeViewManager_StartExtendedSwipe_Original = nullptr;
TabletSwipe_t TabletModeViewManager_ContinueSwipe_Original = nullptr;
TabletSwipe_t TabletModeViewManager_CommitSwipe_Original = nullptr;
TabletCancelSwipe_t TabletModeViewManager_CancelSwipe_Original = nullptr;
TabletDrag_t TabletModeViewManager_StartDrag_Original = nullptr;
TabletDrag_t TabletModeViewManager_ContinueDrag_Original = nullptr;
TabletDrag_t TabletModeViewManager_CommitDrag_Original = nullptr;
TabletCancelDrag_t TabletModeViewManager_CancelDrag_Original = nullptr;
TabletShowAppResize_t TabletModeViewManager_ShowAppResizeView_Original = nullptr;
TabletMoveSizeAttempted_t TabletModeViewManager_MoveSizeAttempted_Original = nullptr;
SnapToLocation_t SnapServiceProvider_SnapToLocation_Original = nullptr;
HandleTabletModeSnapping_t SnapServiceProvider_HandleTabletModeSnapping_Original = nullptr;
HandleDesktopModeSnapping_t SnapServiceProvider_HandleDesktopModeSnapping_Original = nullptr;
ShowSnapAssist_t TabletModePositioner_ShowSnapAssist_Original = nullptr;
CreateWindowArrangementViewForDrag_t TabletModeViewManager_CreateWindowArrangementViewForDrag_Original = nullptr;
UpstreamMoveSizeAttempted_t ViewPresentationMediator_OnMoveSizeAttempted_Original = nullptr;
UpstreamMoveSizeAttempted_t TabletModePositionerManager_OnMoveSizeAttempted_Original = nullptr;
PositionerTabletModeChanged_t ShellPositionerManager_TabletModeChanged_Original = nullptr;
PositionerTabletModeChanged_t TabletModePositioner_TabletModeChanged_Original = nullptr;
PositionerTabletModeChanged_t CDesktopPositioner_TabletModeChanged_Original = nullptr;
GetChromeConfigurationForView_t CDesktopPositioner_GetChromeConfigurationForView_Original = nullptr;
GetChromeConfigurationForView_t TabletModePositioner_GetChromeConfigurationForView_Original = nullptr;
SwapPositionersForViews_t ShellPositionerManager_SwapPositionersForViews_Original = nullptr;
ChangePositionerForView_t ShellPositionerManager_ChangePositionerForView_Original = nullptr;
PerformPositionerHandoffView_t ShellPositionerManager_PerformPositionerHandoffView_Original = nullptr;
PerformPositionerHandoffArray_t ShellPositionerManager_PerformPositionerHandoffArray_Original = nullptr;
PerformPositionerHandoffApp_t ShellPositionerManager_PerformPositionerHandoffApp_Original = nullptr;
EdgeUiLayout_t CEdgeUiManager_LayoutEdgeUiInputs_Original = nullptr;
EdgeUiSimple_t CEdgeUiManager_PerformDelayedInitialization_Original = nullptr;
EdgeUiInputObserveStart_t CEdgeUiManager_InputObserveStart_Original = nullptr;
EdgeUiSetVisible_t CEdgeUiInput_SetVisible_Original = nullptr;
EdgeUiGetAssignedEdge_t CEdgeUiInput_GetAssignedEdge = nullptr;
EdgeUiPosition_t CEdgeUiInput_Position_Original = nullptr;
EdgeUiGetListenerHwnd_t CEdgeUiInput_GetListenerHwnd = nullptr;
EdgeUiRegisterRawInput_t CEdgeUiInput_RegisterRawInput_Original = nullptr;
EdgeUiPointerDown_t CEdgeUiInput_OnPointerDown_Original = nullptr;
EdgeUiPointer_t CEdgeUiInput_OnPointerUpdate_Original = nullptr;
EdgeUiPointer_t CEdgeUiInput_OnPointerUp_Original = nullptr;
EdgeUiMouseDragStart_t CEdgeUiManager_MouseDragStart_Original = nullptr;
EdgeUiIndexFromInput_t CEdgeUiManager_IndexFromEdgeInput_Original = nullptr;
EdgeUiAcquireMouseInvoker_t CEdgeUiManager_AcquireMouseInvokerForEdge_Original = nullptr;
EdgeUiObservedMouseButton_t CEdgeUiInput_ObservedMouseButtonDown_Original = nullptr;
EdgeUiObservedMouseMove_t CEdgeUiInput_ObservedMouseMove_Original = nullptr;
EdgeInvokerPoint_t CEdgeInvoker_ObservedMouseButtonDown_Original = nullptr;
EdgeInvokerMove_t CEdgeInvoker_ObservedMouseMove_Original = nullptr;
EdgeInvokerPoint_t CEdgeInvoker_StartDrag_Original = nullptr;
DerivedInvokerObserve_t CTitleBarInvoker_v_ObservedMouseButtonDown_Original = nullptr;
DerivedInvokerObserve_t CTitleBarInvoker_v_ObservedMouseMove_Original = nullptr;
DerivedInvokerDrag_t CTitleBarInvoker_v_StartDrag_Original = nullptr;
DerivedInvokerDrag_t CTitleBarInvoker_v_ContinueDrag_Original = nullptr;
DerivedInvokerDrag_t CTitleBarInvoker_v_CommitDrag_Original = nullptr;
DerivedInvokerCancel_t CTitleBarInvoker_v_CancelDrag_Original = nullptr;
DerivedInvokerObserve_t CTaskbarInvoker_v_ObservedMouseButtonDown_Original = nullptr;
DerivedInvokerObserve_t CTaskbarInvoker_v_ObservedMouseMove_Original = nullptr;
EdgeUiHandleObservedMouseInput_t CEdgeUiInput_HandleObservedMouseInput_Original = nullptr;
EdgeUiOnMouseDown_t CEdgeUiInput_OnMouseDown_Original = nullptr;
EdgeUiOnMouseUp_t CEdgeUiInput_OnMouseUp_Original = nullptr;
EdgeUiWndProc_t CEdgeUiInput_WndProc_Original = nullptr;
EdgeUiIsMousePen_t CEdgeUiInput_IsCurrentInputFromMouseOrPen_Original = nullptr;
EdgeUiIsTopEdge_t CEdgeUiInput_IsTopEdge_Original = nullptr;
EdgeUiOnMouseMove_t CEdgeUiInput_OnMouseMove_Original = nullptr;
EdgeUiMoveToCornerOrEdge_t CEdgeUiInput_MouseMoveToCornerOrEdge_Original = nullptr;
EdgeUiMouseHitCornerOrEdge_t CEdgeUiManager_MouseHitCornerOrEdge_Original = nullptr;
EdgeInvokerHitCornerOrEdge_t CEdgeInvoker_HitCornerOrEdge_Original = nullptr;
DerivedInvokerInvoke_t CTitleBarInvoker_v_Invoke_Original = nullptr;
StaticBool_t Twinui_TabletModeHelpers_IsTabletMode_Original = nullptr;
StaticBool_t Twinui_TitlebarOverlayHelpers_OverlayTitlebarsInTabletMode_Original = nullptr;
StaticBool_t Pcshell_TitlebarOverlayHelpers_OverlayTitlebarsInTabletMode_Original = nullptr;

// Machine ABI verified from the exact 25H2 disassembly: the static function takes
// WINDOW_MANAGEMENT_BEHAVIOR_SCENARIO in ECX and returns the 8-byte
// BehaviorMaskAndFeatures value in RAX, low dword=mask and high dword=features.
using ComputeMaskAndFeatures_t = uint64_t (__cdecl*)(unsigned int scenario);
ComputeMaskAndFeatures_t ViewPresentationMediator_ComputeMaskAndFeatures_Original = nullptr;

volatile bool* g_disableTitlebarInvocationFlag = nullptr;
volatile bool* g_disableTopLeftFlag = nullptr;
volatile bool* g_disableTopRightFlag = nullptr;
bool g_disableTitlebarInvocationOriginal = false;
bool g_disableTitlebarInvocationCaptured = false;

thread_local bool t_forceTabletWnfForTrySwitch = false;
thread_local bool t_forceTabletWnfForEdgeSetVisible = false;

// On the tested Win10 and Win11 twinui builds the IEdgeUiInput subobject used
// by CEdgeUiManager is +0x18 from the concrete CEdgeUiInput object.
constexpr ptrdiff_t kEdgeUiInputInterfaceOffset = 0x18;

void ApplyLegacyTitlebarMouseInvocationGate(bool active) {
    if (!g_disableTitlebarInvocationFlag ||
        !g_restoreLegacyTitlebarMouseInvocationGate.load(std::memory_order_relaxed)) {
        return;
    }

    if (active) {
        if (!g_disableTitlebarInvocationCaptured) {
            g_disableTitlebarInvocationOriginal = *g_disableTitlebarInvocationFlag;
            g_disableTitlebarInvocationCaptured = true;
        }

        const bool before = *g_disableTitlebarInvocationFlag;
        if (before) {
            *g_disableTitlebarInvocationFlag = false;
            MemoryBarrier();
            const auto n = g_mouseTitlebarGatePatches.fetch_add(1, std::memory_order_relaxed) + 1;
            Wh_Log(L"[tablet-mouse-gate] patch #%lu s_fDisableTitlebarInvocation 1 -> 0 at %p",
                   n, const_cast<bool*>(g_disableTitlebarInvocationFlag));
        } else {
            Wh_Log(L"[tablet-mouse-gate] s_fDisableTitlebarInvocation already 0 at %p",
                   const_cast<bool*>(g_disableTitlebarInvocationFlag));
        }
    } else if (g_disableTitlebarInvocationCaptured) {
        const bool before = *g_disableTitlebarInvocationFlag;
        *g_disableTitlebarInvocationFlag = g_disableTitlebarInvocationOriginal;
        MemoryBarrier();
        Wh_Log(L"[tablet-mouse-gate] restore s_fDisableTitlebarInvocation %d -> %d at %p",
               before ? 1 : 0, g_disableTitlebarInvocationOriginal ? 1 : 0,
               const_cast<bool*>(g_disableTitlebarInvocationFlag));
        g_disableTitlebarInvocationCaptured = false;
    }
}

// On the tested Win10 and Win11 twinui builds the
// IImmersiveRawInputMouseNotification subobject used by ObservedMouse* is +0x30
// from the CEdgeUiInput object consumed by _OnMouseDown/_OnMouseMove/_OnMouseUp.
constexpr ptrdiff_t kObservedMouseInterfaceOffset = 0x30;
constexpr LONG kLegacyMouseBridgeTopEdgePixels = 32;
thread_local bool t_legacyMouseBridgeActive = false;
thread_local void* t_legacyMouseBridgeInput = nullptr;
thread_local POINT t_legacyMouseBridgeLastPoint{};
thread_local void* t_lastObservedConcreteInput = nullptr;
thread_local void* t_lastObservedEdgeInput = nullptr;
thread_local void* t_lastObservedInvoker = nullptr;
thread_local bool t_legacyMouseBridgeFromInvoker = false;
thread_local bool t_mouseHitScopeActive = false;
thread_local bool t_mouseHitScopePhysicalTop = false;
thread_local void* t_mouseHitScopeEdgeInput = nullptr;

bool IsPointAtMonitorTopEdge(POINT point) {
    HMONITOR monitor = MonitorFromPoint(point, MONITOR_DEFAULTTONEAREST);
    if (!monitor) return false;

    MONITORINFO info{};
    info.cbSize = sizeof(info);
    if (!GetMonitorInfoW(monitor, &info)) return false;

    return point.x >= info.rcMonitor.left &&
           point.x < info.rcMonitor.right &&
           point.y >= info.rcMonitor.top - 1 &&
           point.y <= info.rcMonitor.top + kLegacyMouseBridgeTopEdgePixels;
}

void FinishLegacyMouseBridge(POINT point, PCWSTR reason) {
    if (!t_legacyMouseBridgeActive) return;

    void* input = t_legacyMouseBridgeInput;
    t_legacyMouseBridgeActive = false;
    t_legacyMouseBridgeInput = nullptr;
    t_legacyMouseBridgeFromInvoker = false;
    t_legacyMouseBridgeLastPoint = point;

    const auto n = g_mouseBridgeUpCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    Wh_Log(L"[tablet-mouse-bridge] finish #%lu input=%p pt=(%ld,%ld) reason=%s tid=%lu",
           n, input, point.x, point.y, reason ? reason : L"(none)",
           GetCurrentThreadId());

    if (input && CEdgeUiInput_OnMouseUp_Original) {
        CEdgeUiInput_OnMouseUp_Original(input, point);
    }
}

bool ArmLegacyMouseBridgeFromInvoker(void* invoker, POINT point, PCWSTR reason) {
    if (!g_bridgeLegacyMouseWin32Path.load(std::memory_order_relaxed) ||
        !g_restoreLegacyMouseDrag.load(std::memory_order_relaxed) ||
        !g_compatActive.load(std::memory_order_acquire) ||
        !t_lastObservedConcreteInput || !t_lastObservedInvoker ||
        invoker != t_lastObservedInvoker ||
        !IsPointAtMonitorTopEdge(point) ||
        (GetAsyncKeyState(VK_LBUTTON) & 0x8000) == 0 ||
        !CEdgeUiInput_OnMouseDown_Original ||
        !CEdgeUiInput_OnMouseMove_Original ||
        !CEdgeUiInput_OnMouseUp_Original) {
        return false;
    }

    if (t_legacyMouseBridgeActive) {
        return t_legacyMouseBridgeInput == t_lastObservedConcreteInput;
    }

    t_legacyMouseBridgeActive = true;
    t_legacyMouseBridgeFromInvoker = true;
    t_legacyMouseBridgeInput = t_lastObservedConcreteInput;
    t_legacyMouseBridgeLastPoint = point;

    const auto n =
        g_mouseBridgeDownCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    Wh_Log(L"[tablet-mouse-bridge2] arm-from-invoker #%lu invoker=%p edgeInput=%p input=%p pt=(%ld,%ld) reason=%s -> _OnMouseDown(raw=0) tid=%lu",
           n, invoker, t_lastObservedEdgeInput, t_legacyMouseBridgeInput,
           point.x, point.y, reason ? reason : L"(none)", GetCurrentThreadId());

    CEdgeUiInput_OnMouseDown_Original(t_legacyMouseBridgeInput, point, false);
    return true;
}

void LoadSettings() {
    PCWSTR startMode = Wh_GetStringSetting(L"startMode");
    if (startMode && wcscmp(startMode, L"desktop") == 0) {
        g_startMode = kStartModeDesktop;
    } else if (startMode && wcscmp(startMode, L"last") == 0) {
        g_startMode = kStartModeLast;
    } else {
        g_startMode = kStartModeTablet;
    }
    if (startMode) Wh_FreeStringSetting(startMode);
    g_showTrayIcon = Wh_GetIntSetting(L"showTrayIcon") != 0;
    g_showTaskbarMenuItem = Wh_GetIntSetting(L"showTaskbarMenuItem") != 0;
    g_publishTabletModeSignal =
        Wh_GetIntSetting(L"publishTabletModeSignal") != 0;
    g_bypassAvailability = Wh_GetIntSetting(L"bypassAvailabilityGate") != 0;
    g_oneDisplayOnly = Wh_GetIntSetting(L"oneDisplayOnly") != 0;

    int minAge = Wh_GetIntSetting(L"minimumExplorerAgeMs");
    if (minAge < 0) minAge = 0;
    if (minAge > 120000) minAge = 120000;
    g_minimumExplorerAgeMs = static_cast<DWORD>(minAge);

    int stable = Wh_GetIntSetting(L"shellStableMs");
    if (stable < 0) stable = 0;
    if (stable > 30000) stable = 30000;
    g_shellStableMs = static_cast<DWORD>(stable);

    int delay = Wh_GetIntSetting(L"startupDelayMs");
    if (delay < 0) delay = 0;
    if (delay > 30000) delay = 30000;
    g_startupDelayMs = static_cast<DWORD>(delay);

    int trigger = Wh_GetIntSetting(L"modeTrigger");
    if (trigger < 0) trigger = 4;
    g_modeTrigger = trigger;

    g_restoreOnUnload = Wh_GetIntSetting(L"restoreOnUnload") != 0;
    g_forceExplorerTablet = Wh_GetIntSetting(L"forceExplorerTabletMode") != 0;
    g_forceExplorerImmersive = Wh_GetIntSetting(L"forceExplorerImmersiveMode") != 0;
    g_forceExplorerPatcherTablet =
        Wh_GetIntSetting(L"forceExplorerPatcherTabletMode") != 0;
    g_restoreStartAppSwitchBehavior =
        Wh_GetIntSetting(L"restoreStartAppSwitchBehavior") != 0;
    g_forceTouchFriendlyTaskButtons =
        Wh_GetIntSetting(L"forceTouchFriendlyTaskButtons") != 0;

    int epWait = Wh_GetIntSetting(L"explorerPatcherWaitMs");
    if (epWait < 1000) epWait = 1000;
    if (epWait > 120000) epWait = 120000;
    g_epWaitMs = static_cast<DWORD>(epWait);

    g_refreshTaskbarAfterModeTransition =
        Wh_GetIntSetting(L"refreshTaskbarAfterModeTransition") != 0;
    int refreshDelay = Wh_GetIntSetting(L"taskbarRefreshDelayMs");
    if (refreshDelay < 0) refreshDelay = 0;
    if (refreshDelay > 2000) refreshDelay = 2000;
    g_taskbarRefreshDelayMs = static_cast<DWORD>(refreshDelay);
    g_traceLegacyTabletWindowGestures =
        Wh_GetIntSetting(L"traceLegacyTabletWindowGestures") != 0;
    g_traceDesktopDragIdentity =
        Wh_GetIntSetting(L"traceDesktopDragIdentity") != 0;
    g_restoreLegacyEdgeSwipeGate =
        Wh_GetIntSetting(L"restoreLegacyEdgeSwipeGate") != 0;
    g_forceTopEdgeListener = Wh_GetIntSetting(L"forceTopEdgeListener") != 0;
    g_topEdgeDragStrip = Wh_GetIntSetting(L"topEdgeDragStrip") != 0;
    g_relayMoveSizeThroughDwm =
        Wh_GetIntSetting(L"relayMoveSizeThroughDwm") != 0;
    g_keepDragAfterQuickRelease =
        Wh_GetIntSetting(L"keepDragAfterQuickRelease") != 0;
    g_relayBackThroughSihost = Wh_GetIntSetting(L"relayBackThroughSihost") != 0;
    g_hideTaskViewDesktopBar = Wh_GetIntSetting(L"hideTaskViewDesktopBar") != 0;
    g_restoreLegacyMouseDrag =
        Wh_GetIntSetting(L"restoreLegacyMouseDrag") != 0;
    g_bridgeLegacyMouseWin32Path =
        Wh_GetIntSetting(L"bridgeLegacyMouseWin32Path") != 0;
    g_restoreLegacyTitlebarMouseInvocationGate =
        Wh_GetIntSetting(L"restoreLegacyTitlebarMouseInvocationGate") != 0;
    g_restoreTabletTitlebarOverlay =
        Wh_GetIntSetting(L"restoreTabletTitlebarOverlay") != 0;
    g_restoreLegacyWindowManagementProfile =
        Wh_GetIntSetting(L"restoreLegacyWindowManagementProfile") != 0;

    g_tabletModeHandlesMoveSize =
        Wh_GetIntSetting(L"tabletModeHandlesMoveSize") != 0;

    g_verbose = Wh_GetIntSetting(L"verbose") != 0;
}

void LogDesktopWindowIdentity(const wchar_t* reason, HWND hwnd, POINT cursor) {
    HWND hit = hwnd;
    HWND root = hit ? GetAncestor(hit, GA_ROOT) : nullptr;
    if (!root) root = hit;

    wchar_t className[128] = L"<none>";
    wchar_t title[256] = L"";
    DWORD pid = 0;
    DWORD tid = 0;
    RECT rect = {};
    WINDOWPLACEMENT wp = {};
    wp.length = sizeof(wp);

    if (root && IsWindow(root)) {
        if (!GetClassNameW(root, className, ARRAYSIZE(className))) {
            wcscpy_s(className, ARRAYSIZE(className), L"<unknown>");
        }
        GetWindowTextW(root, title, ARRAYSIZE(title));
        tid = GetWindowThreadProcessId(root, &pid);
        GetWindowRect(root, &rect);
        if (!GetWindowPlacement(root, &wp)) {
            ZeroMemory(&wp, sizeof(wp));
            wp.length = sizeof(wp);
        }
    }

    wchar_t imagePath[512] = L"<unavailable>";
    if (pid) {
        HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (process) {
            DWORD cch = ARRAYSIZE(imagePath);
            if (!QueryFullProcessImageNameW(process, 0, imagePath, &cch)) {
                wcscpy_s(imagePath, ARRAYSIZE(imagePath), L"<unavailable>");
            }
            CloseHandle(process);
        }
    }
    const wchar_t* imageName = wcsrchr(imagePath, L'\\');
    imageName = imageName ? imageName + 1 : imagePath;

    Wh_Log(L"[tablet-dragid] %s cursor=(%ld,%ld) hit=%p root=%p class='%s' image='%s' title='%s' pid=%lu tid=%lu rect=(%ld,%ld)-(%ld,%ld) showCmd=%u maximized=%d",
           reason, cursor.x, cursor.y, hit, root, className, imageName, title,
           pid, tid, rect.left, rect.top, rect.right, rect.bottom,
           wp.showCmd, root && IsZoomed(root) ? 1 : 0);
}

DWORD WINAPI DesktopDragIdentityThreadProc(void*) {
    bool previousDown = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
    HWND downRoot = nullptr;
    DWORD downThreadId = 0;
    HWND lastMoveSize = nullptr;

    Wh_Log(L"[tablet-dragid] read-only drag identity observer started");

    while (WaitForSingleObject(g_stopEvent, 10) == WAIT_TIMEOUT) {
        const bool down = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;

        if (down && !previousDown) {
            POINT cursor = {};
            GetCursorPos(&cursor);
            HWND hit = WindowFromPoint(cursor);
            downRoot = hit ? GetAncestor(hit, GA_ROOT) : nullptr;
            if (!downRoot) downRoot = hit;
            downThreadId = downRoot ? GetWindowThreadProcessId(downRoot, nullptr) : 0;
            lastMoveSize = nullptr;
            g_dragIdentityDownCalls.fetch_add(1, std::memory_order_relaxed);
            LogDesktopWindowIdentity(L"LBUTTON_DOWN", hit, cursor);
        }

        if (down && downThreadId) {
            GUITHREADINFO gti = {};
            gti.cbSize = sizeof(gti);
            if (GetGUIThreadInfo(downThreadId, &gti) &&
                gti.hwndMoveSize && gti.hwndMoveSize != lastMoveSize) {
                lastMoveSize = gti.hwndMoveSize;
                POINT cursor = {};
                GetCursorPos(&cursor);
                const auto n = g_dragIdentityMoveSizeCalls.fetch_add(
                                   1, std::memory_order_relaxed) + 1;
                Wh_Log(L"[tablet-dragid] native USER move-size observed #%lu capture=%p focus=%p active=%p menuOwner=%p",
                       n, gti.hwndCapture, gti.hwndFocus, gti.hwndActive,
                       gti.hwndMenuOwner);
                LogDesktopWindowIdentity(L"HWND_MOVESIZE", gti.hwndMoveSize,
                                         cursor);
            }
        }

        if (!down && previousDown) {
            POINT cursor = {};
            GetCursorPos(&cursor);
            g_dragIdentityUpCalls.fetch_add(1, std::memory_order_relaxed);
            LogDesktopWindowIdentity(L"LBUTTON_UP_ORIGINAL_TARGET", downRoot,
                                     cursor);
            HWND currentHit = WindowFromPoint(cursor);
            HWND currentRoot = currentHit ? GetAncestor(currentHit, GA_ROOT) : nullptr;
            if (!currentRoot) currentRoot = currentHit;
            if (currentRoot != downRoot) {
                LogDesktopWindowIdentity(L"LBUTTON_UP_UNDER_CURSOR", currentHit,
                                         cursor);
            }
            downRoot = nullptr;
            downThreadId = 0;
            lastMoveSize = nullptr;
        }

        previousDown = down;
    }

    Wh_Log(L"[tablet-dragid] read-only drag identity observer stopped");
    return 0;
}

bool CurrentProcessOwnsShell(bool logFailure) {
    HWND shellWindow = GetShellWindow();
    if (!shellWindow) {
        if (logFailure) {
            Wh_Log(L"[tablet] GetShellWindow returned null; shell is not ready");
        }
        return false;
    }

    DWORD shellPid = 0;
    GetWindowThreadProcessId(shellWindow, &shellPid);
    if (shellPid != GetCurrentProcessId()) {
        if (logFailure) {
            Wh_Log(L"[tablet] shell belongs to explorer PID=%lu; this PID=%lu",
                   shellPid, GetCurrentProcessId());
        }
        return false;
    }

    return true;
}

ULONGLONG GetCurrentProcessAgeMs() {
    FILETIME creation{}, exitTime{}, kernel{}, user{}, now{};
    if (!GetProcessTimes(GetCurrentProcess(), &creation, &exitTime, &kernel, &user)) {
        return ~0ULL;
    }

    GetSystemTimeAsFileTime(&now);
    ULARGE_INTEGER created{};
    created.LowPart = creation.dwLowDateTime;
    created.HighPart = creation.dwHighDateTime;
    ULARGE_INTEGER current{};
    current.LowPart = now.dwLowDateTime;
    current.HighPart = now.dwHighDateTime;

    if (current.QuadPart < created.QuadPart) return ~0ULL;
    return (current.QuadPart - created.QuadPart) / 10000ULL;
}

void RecordShellStart(PCWSTR what) {
    SYSTEMTIME now{};
    GetLocalTime(&now);
    wchar_t text[600];
    if (swprintf_s(text, ARRAYSIZE(text),
                   L"%04u-%02u-%02u %02u:%02u:%02u explorer.exe PID %lu, mod init at age %I64u-%I64u ms: %s",
                   now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute,
                   now.wSecond, GetCurrentProcessId(),
                   static_cast<unsigned long long>(g_modInitStartAgeMs),
                   static_cast<unsigned long long>(g_modInitEndAgeMs),
                   what) > 0) {
        Wh_SetStringValue(kLastShellStartValue, text);
    }
}

bool ShellInitializationLooksReady() {
    HWND shellWindow = GetShellWindow();
    HWND trayWindow = FindWindowW(L"Shell_TrayWnd", nullptr);
    if (!shellWindow || !trayWindow || !GetModuleHandleW(L"twinui.pcshell.dll")) {
        return false;
    }

    DWORD shellPid = 0;
    DWORD trayPid = 0;
    GetWindowThreadProcessId(shellWindow, &shellPid);
    GetWindowThreadProcessId(trayWindow, &trayPid);
    DWORD thisPid = GetCurrentProcessId();
    return shellPid == thisPid && trayPid == thisPid;
}

// A mode switch in a fresh Explorer waits until it is this old, so the switch's
// broadcast does not reach twinui.pcshell listeners that are still being built.
bool WaitForMinimumExplorerAge() {
    const DWORD minAge = g_minimumExplorerAgeMs.load();
    const ULONGLONG age = GetCurrentProcessAgeMs();
    if (age == ~0ULL || age >= minAge) return true;
    const DWORD waitMs = static_cast<DWORD>(minAge - age);
    Wh_Log(L"[tablet] fresh Explorer detected (age=%I64u ms); deferring real Tablet Mode for %lu ms",
           static_cast<unsigned long long>(age), waitMs);
    return WaitForSingleObject(g_stopEvent, waitMs) == WAIT_TIMEOUT;
}

bool WaitForSafeShellInitialization() {
    // When the controller starts in its mode itself (ChooseControllerStartupMode,
    // usually within Explorer's first second), nothing switches, so the
    // fresh-Explorer delay ends there.
    const DWORD minAge = g_minimumExplorerAgeMs.load();
    ULONGLONG age = GetCurrentProcessAgeMs();
    if (age != ~0ULL && age < minAge &&
        g_nativeStartupMode.load(std::memory_order_acquire) < 0) {
        Wh_Log(L"[tablet] fresh Explorer detected (age=%I64u ms); deferring real Tablet Mode for %lu ms unless the controller starts in the mode itself",
               static_cast<unsigned long long>(age),
               static_cast<DWORD>(minAge - age));
        while (age != ~0ULL && age < minAge &&
               g_nativeStartupMode.load(std::memory_order_acquire) < 0) {
            if (WaitForSingleObject(g_stopEvent, 50) != WAIT_TIMEOUT) {
                return false;
            }
            age = GetCurrentProcessAgeMs();
        }
    }
    if (g_nativeStartupMode.load(std::memory_order_acquire) >= 0) {
        Wh_Log(L"[tablet] the controller started in its mode; no switch to wait for (Explorer age=%I64u ms)",
               static_cast<unsigned long long>(GetCurrentProcessAgeMs()));
    }

    constexpr DWORD kPollMs = 100;
    const DWORD stableTarget = g_shellStableMs.load();
    DWORD stableMs = 0;

    for (;;) {
        if (WaitForSingleObject(g_stopEvent, 0) != WAIT_TIMEOUT) return false;

        HWND shellOwnerWindow = GetShellWindow();
        if (shellOwnerWindow) {
            DWORD shellOwnerPid = 0;
            GetWindowThreadProcessId(shellOwnerWindow, &shellOwnerPid);
            if (shellOwnerPid && shellOwnerPid != GetCurrentProcessId()) {
                Wh_Log(L"[tablet] shell belongs to another explorer.exe (PID=%lu); controller worker stopping",
                       shellOwnerPid);
                return false;
            }
        }

        if (ShellInitializationLooksReady()) {
            if (stableTarget == 0) {
                Wh_Log(L"[tablet] shell startup safety gate passed (Explorer age=%I64u ms)",
                       static_cast<unsigned long long>(GetCurrentProcessAgeMs()));
                return true;
            }

            stableMs += kPollMs;
            if (stableMs >= stableTarget) {
                Wh_Log(L"[tablet] shell startup safety gate passed (Explorer age=%I64u ms, shell stable=%lu ms)",
                       static_cast<unsigned long long>(GetCurrentProcessAgeMs()),
                       stableMs);
                return true;
            }
        } else {
            stableMs = 0;
        }

        if (WaitForSingleObject(g_stopEvent, kPollMs) != WAIT_TIMEOUT) return false;
    }
}

HRESULT GetTabletModeController(ITabletModeController** controller) {
    if (!controller) return E_POINTER;
    *controller = nullptr;

    IServiceProvider* serviceProvider = nullptr;
    HRESULT hr = CoCreateInstance(kClsidImmersiveShell, nullptr,
                                  CLSCTX_LOCAL_SERVER,
                                  kIidServiceProvider,
                                  reinterpret_cast<void**>(&serviceProvider));
    if (FAILED(hr)) return hr;

    hr = serviceProvider->QueryService(
        kIidTabletModeController,
        kIidTabletModeController,
        reinterpret_cast<void**>(controller));
    serviceProvider->Release();
    return hr;
}

// [controller-resolver begin] (the offline check compiles this part by itself)
// ---------------------------------------------------------------------------
// The controller's layout on images the table above does not list, read from
// the controller's own code. Every Tablet Mode controller, Windows 10 1809 to
// Windows 11, has the same three functions:
//   SetMode:         lea rcx,[interface-0x68] / call SetModeInternal
//   SetModeInternal: cmp byte ptr [rcx+availability],0 / jne / ... 8007139Fh
//   GetMode:         mov eax,[interface+mode]
// with SetMode and GetMode in slots 4 and 3 of one vtable. Only a unique match
// of the whole chain is used; anything else leaves the availability alone.
struct ControllerCode {
    uintptr_t getModeRva;
    uintptr_t setModeRva;
    ptrdiff_t interfaceOffset;     // of ITabletModeController in the object
    ptrdiff_t modeOffset;          // in the object
    ptrdiff_t availabilityOffset;  // in the object
};

struct CodeImage {
    const BYTE* base = nullptr;
    DWORD size = 0;
    const IMAGE_SECTION_HEADER* sections = nullptr;
    WORD sectionCount = 0;
    const RUNTIME_FUNCTION* functions = nullptr;
    size_t functionCount = 0;
};

bool OpenCodeImage(const IMAGE_NT_HEADERS* nt, const BYTE* base, CodeImage* image) {
    if (nt->OptionalHeader.NumberOfRvaAndSizes <=
        IMAGE_DIRECTORY_ENTRY_EXCEPTION) {
        return false;
    }
    const IMAGE_SECTION_HEADER* sections = IMAGE_FIRST_SECTION(nt);
    const size_t secOffset =
        static_cast<size_t>(reinterpret_cast<const BYTE*>(sections) - base);
    const size_t secBytes =
        static_cast<size_t>(nt->FileHeader.NumberOfSections) *
        sizeof(IMAGE_SECTION_HEADER);
    if (secOffset > nt->OptionalHeader.SizeOfImage ||
        secBytes > nt->OptionalHeader.SizeOfImage - secOffset) {
        return false;
    }
    const IMAGE_DATA_DIRECTORY& pdata =
        nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION];
    if (!pdata.VirtualAddress || pdata.Size < sizeof(RUNTIME_FUNCTION) ||
        pdata.VirtualAddress >= nt->OptionalHeader.SizeOfImage ||
        pdata.Size > nt->OptionalHeader.SizeOfImage - pdata.VirtualAddress) {
        return false;
    }
    image->base = base;
    image->size = nt->OptionalHeader.SizeOfImage;
    image->sections = sections;
    image->sectionCount = nt->FileHeader.NumberOfSections;
    image->functions =
        reinterpret_cast<const RUNTIME_FUNCTION*>(base + pdata.VirtualAddress);
    image->functionCount = pdata.Size / sizeof(RUNTIME_FUNCTION);
    return true;
}

// The mapped bytes of a section, clipped to the image.
DWORD SectionSize(const CodeImage& image, const IMAGE_SECTION_HEADER& section) {
    if (section.VirtualAddress >= image.size) return 0;
    const DWORD size = section.Misc.VirtualSize ? section.Misc.VirtualSize
                                                : section.SizeOfRawData;
    return std::min(size, image.size - section.VirtualAddress);
}

bool IsCodeRva(const CodeImage& image, uintptr_t rva) {
    for (WORD i = 0; i < image.sectionCount; ++i) {
        const IMAGE_SECTION_HEADER& section = image.sections[i];
        if ((section.Characteristics & IMAGE_SCN_MEM_EXECUTE) &&
            rva >= section.VirtualAddress &&
            rva - section.VirtualAddress < SectionSize(image, section)) {
            return true;
        }
    }
    return false;
}

// The .pdata entry covering an address (the table is sorted by address).
const RUNTIME_FUNCTION* FunctionAtRva(const CodeImage& image, uintptr_t rva) {
#if defined(_M_AMD64) || defined(__x86_64__)
    size_t low = 0;
    size_t high = image.functionCount;
    while (low < high) {
        const size_t middle = low + (high - low) / 2;
        if (image.functions[middle].BeginAddress <= rva) {
            low = middle + 1;
        } else {
            high = middle;
        }
    }
    if (!low) return nullptr;
    const RUNTIME_FUNCTION& function = image.functions[low - 1];
    return rva < function.EndAddress && function.EndAddress <= image.size ? &function
                                                                          : nullptr;
#else
    (void)image;
    (void)rva;
    return nullptr;
#endif
}

LONG ReadCodeLong(const BYTE* code) {
    LONG value;
    std::memcpy(&value, code, sizeof(value));
    return value;
}

// mov r32, 8007139Fh (ERROR_INVALID_STATE) within `reach` bytes of `rva`.
bool LoadsInvalidStateNear(const CodeImage& image, uintptr_t rva, size_t reach) {
    for (size_t i = 0; i < reach; ++i) {
        if (!IsCodeRva(image, rva + i) || !IsCodeRva(image, rva + i + 4)) return false;
        const BYTE* code = image.base + rva + i;
        if ((code[0] & 0xF8) == 0xB8 &&
            static_cast<DWORD>(ReadCodeLong(code + 1)) == 0x8007139FUL) {
            return true;
        }
    }
    return false;
}

// cmp byte ptr [reg+disp32],0 and a conditional jump, with the refusal on
// either side of it (builds laid out from profiles move it away).
bool IsAvailabilityCheck(const CodeImage& image, uintptr_t rva, LONG* displacement) {
    if (!IsCodeRva(image, rva) || !IsCodeRva(image, rva + 12)) return false;
    const BYTE* code = image.base + rva;
    if (code[0] != 0x80 || (code[1] & 0xF8) != 0xB8 || (code[1] & 7) == 4 ||
        code[6] != 0) {
        return false;
    }
    const LONG value = ReadCodeLong(code + 2);
    if (value < 0x100 || value > 0x1000) return false;
    uintptr_t next;
    uintptr_t target;
    if (code[7] == 0x75 || code[7] == 0x74) {
        next = rva + 9;
        target = next + static_cast<signed char>(code[8]);
    } else if (code[7] == 0x0F && (code[8] == 0x85 || code[8] == 0x84)) {
        next = rva + 13;
        target = next + ReadCodeLong(code + 9);
    } else {
        return false;
    }
    const bool refusesWhenEqual = code[7] == 0x75 || (code[7] == 0x0F && code[8] == 0x85);
    if (!LoadsInvalidStateNear(image, refusesWhenEqual ? next : target, 0x30)) return false;
    *displacement = value;
    return true;
}

// GetMode's first 32-bit load from [reg+disp8], the mode.
bool ReadModeDisplacement(const CodeImage& image, uintptr_t getModeRva, LONG* displacement) {
#if defined(_M_AMD64) || defined(__x86_64__)
    const RUNTIME_FUNCTION* function = FunctionAtRva(image, getModeRva);
    const uintptr_t end = function ? function->EndAddress : getModeRva + 0x20;
    for (uintptr_t rva = getModeRva; rva + 3 <= end && IsCodeRva(image, rva + 2); ++rva) {
        const BYTE* code = image.base + rva;
        if (!function && code[0] == 0xC3) return false;
        if (code[0] != 0x8B || (code[1] & 0xF8) != 0x40 || (code[1] & 7) == 4) continue;
        if (rva > getModeRva && (code[-1] & 0xF8) == 0x48) continue;  // 64-bit load
        *displacement = static_cast<signed char>(code[2]);
        return *displacement > 0;
    }
    return false;
#else
    (void)image;
    (void)getModeRva;
    (void)displacement;
    return false;
#endif
}

// The controller's SetMode passes the object (the interface minus this
// offset) to SetModeInternal.
bool ReadInterfaceOffset(const CodeImage& image, uintptr_t callRva, uintptr_t functionRva,
                         LONG* offset) {
    const uintptr_t first = callRva - functionRva > 0x20 ? callRva - 0x20 : functionRva;
    for (uintptr_t rva = callRva; rva-- > first;) {
        const BYTE* code = image.base + rva;
        const bool rex = code[0] == 0x48 || code[0] == 0x49;
        // lea rcx,[reg-disp8], or sub rcx,imm8
        if (rex && code[1] == 0x8D && (code[2] & 0xF8) == 0x48 && (code[2] & 7) != 4) {
            *offset = -static_cast<signed char>(code[3]);
            return *offset > 0;
        }
        if (code[0] == 0x48 && code[1] == 0x83 && code[2] == 0xE9) {
            *offset = static_cast<signed char>(code[3]);
            return *offset > 0;
        }
    }
    return false;
}

// Returns how many different controllers the image's code describes; the first
// is stored in *result.
size_t ResolveControllerCode(const CodeImage& image, ControllerCode* result) {
    struct Check {
        uintptr_t functionRva;
        LONG displacement;
    };
    std::vector<Check> checks;
    for (WORD s = 0; s < image.sectionCount; ++s) {
        const IMAGE_SECTION_HEADER& section = image.sections[s];
        if (!(section.Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
        const DWORD size = SectionSize(image, section);
        const BYTE* bytes = image.base + section.VirtualAddress;
        for (DWORD i = 0; i + 13 <= size; ++i) {
            if (bytes[i] != 0x80 || (bytes[i + 1] & 0xF8) != 0xB8) continue;
            LONG displacement = 0;
            const uintptr_t rva = section.VirtualAddress + i;
            if (!IsAvailabilityCheck(image, rva, &displacement)) continue;
            const RUNTIME_FUNCTION* function = FunctionAtRva(image, rva);
            if (function && rva - function->BeginAddress < 0x60) {
                checks.push_back({function->BeginAddress, displacement});
            }
        }
    }
    if (checks.empty()) return 0;

    struct Setter {
        uintptr_t functionRva;
        LONG interfaceOffset;
        LONG displacement;
    };
    std::vector<Setter> setters;
    for (WORD s = 0; s < image.sectionCount; ++s) {
        const IMAGE_SECTION_HEADER& section = image.sections[s];
        if (!(section.Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
        const DWORD size = SectionSize(image, section);
        const BYTE* bytes = image.base + section.VirtualAddress;
        for (DWORD i = 0; i + 5 <= size; ++i) {
            if (bytes[i] != 0xE8) continue;
            const uintptr_t rva = section.VirtualAddress + i;
            const uintptr_t target = rva + 5 + ReadCodeLong(bytes + i + 1);
            for (const Check& check : checks) {
                if (check.functionRva != target) continue;
                const RUNTIME_FUNCTION* function = FunctionAtRva(image, rva);
                LONG offset = 0;
                if (function &&
                    ReadInterfaceOffset(image, rva, function->BeginAddress, &offset)) {
                    setters.push_back({function->BeginAddress, offset, check.displacement});
                }
            }
        }
    }

    size_t found = 0;
    for (WORD s = 0; s < image.sectionCount && !setters.empty(); ++s) {
        const IMAGE_SECTION_HEADER& section = image.sections[s];
        if (section.Characteristics & (IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_MEM_WRITE)) continue;
        const DWORD size = SectionSize(image, section);
        for (DWORD i = 4 * sizeof(ULONG_PTR); i + sizeof(ULONG_PTR) <= size;
             i += sizeof(ULONG_PTR)) {
            const ULONG_PTR* slot =
                reinterpret_cast<const ULONG_PTR*>(image.base + section.VirtualAddress + i);
            const ULONG_PTR value = *slot - reinterpret_cast<ULONG_PTR>(image.base);
            if (value >= image.size) continue;
            for (const Setter& setter : setters) {
                if (setter.functionRva != value) continue;
                const ULONG_PTR getMode =
                    slot[-1] - reinterpret_cast<ULONG_PTR>(image.base);
                LONG mode = 0;
                if (getMode >= image.size || !IsCodeRva(image, getMode) ||
                    !ReadModeDisplacement(image, getMode, &mode)) {
                    continue;
                }
                const ControllerCode code{getMode, setter.functionRva, setter.interfaceOffset,
                                          setter.interfaceOffset + mode,
                                          setter.displacement};
                if (found && code.getModeRva == result->getModeRva &&
                    code.setModeRva == result->setModeRva &&
                    code.interfaceOffset == result->interfaceOffset &&
                    code.availabilityOffset == result->availabilityOffset) {
                    continue;
                }
                if (!found) *result = code;
                ++found;
            }
        }
    }
    return found;
}
// [controller-resolver end]

// [pcshell-resolver begin] (the offline check compiles this part by itself)
// ---------------------------------------------------------------------------
// What the mod knows about twinui.pcshell.dll's objects, read from the code of
// the functions it hooks anyway (found by symbol), so that it holds on every
// build whose code still has the same shape. A part that does not match stays
// 0, and what needs it stays off.
struct PcshellSymbols {  // RVAs; 0 when the image has no such symbol
    uintptr_t moveSizeAttempted = 0;     // TabletModeViewManager
    uintptr_t startDrag = 0;             // TabletModeViewManager
    uintptr_t showStartView = 0;         // XamlLauncher
    uintptr_t foregroundOnLockBand = 0;  // ImmersiveMonitorHelper
    uintptr_t snapHostDismiss = 0;       // XamlSnapAssistViewHost::v_DismissView
    uintptr_t guidedDataInitialize = 0;  // GuidedSnapAssistData::Initialize
    uintptr_t uwpTryBack = 0;            // UwpWindowWrapper::v_TryBack
    uintptr_t createDesktop = 0;         // VirtualDesktopController::CreateDesktopW
    uintptr_t arrangementEnable = 0;     // CPrivilegedArrangementOperations
    uintptr_t initAppResizeData = 0;     // AppResizeView
};

struct PcshellLayout {
    // TabletModeViewManager's interfaces with MoveSizeAttempted (slot 3) and
    // StartDrag (slot 9): the vtables' RVAs and the interfaces' offsets.
    uintptr_t moveSizeVtable = 0;
    ptrdiff_t moveSizeInterface = 0;
    uintptr_t dragVtable = 0;
    ptrdiff_t dragInterface = 0;
    // The object ShowStartView asks about the lock band without a null check.
    ptrdiff_t launcherLockBandHelper = 0;
    // XamlSnapAssistViewHost's SnapAssistState.
    ptrdiff_t snapHostState = 0;
    // GuidedSnapAssistData: the foreground window, and whether it overlaps
    // the empty side.
    ptrdiff_t guidedForeground = 0;
    ptrdiff_t guidedSideTaken = 0;
    // UwpWindowWrapper's view id (the app's CoreWindow).
    ptrdiff_t uwpWrapperView = 0;
    // VirtualDesktopController: the desktop manager (slot 6 is the current
    // desktop) and the object whose slot 3 wraps one for Task View.
    ptrdiff_t desktopManager = 0;
    ptrdiff_t desktopAdapter = 0;
    // CPrivilegedArrangementOperations::EnableShellWindowManagementBehavior,
    // slot 8 of the service the move/size marks go through.
    uintptr_t arrangementEnable = 0;
    // AppResizeView's resize data (TM40).
    ptrdiff_t appResizeData = 0;
    // Up to early 22H2 each display has its own desktops, and creating,
    // moving and asking for one takes the monitor.
    bool desktopsPerMonitor = false;
};

struct CodeSpan {
    const BYTE* bytes = nullptr;
    size_t size = 0;
};

// The bytes of the .pdata entry starting at a function's address.
CodeSpan FunctionCode(const CodeImage& image, uintptr_t rva) {
#if defined(_M_AMD64) || defined(__x86_64__)
    const RUNTIME_FUNCTION* function = rva ? FunctionAtRva(image, rva) : nullptr;
    if (!function || function->BeginAddress != rva || !IsCodeRva(image, rva)) return {};
    return {image.base + rva, function->EndAddress - function->BeginAddress};
#else
    (void)image;
    (void)rva;
    return {};
#endif
}

// All of a function's code: its own .pdata entry and the parts that builds
// laid out from profiles moved elsewhere, whose unwind data chains to it.
std::vector<CodeSpan> FunctionParts(const CodeImage& image, uintptr_t rva) {
#if defined(_M_AMD64) || defined(__x86_64__)
    std::vector<CodeSpan> parts;
    const CodeSpan main = FunctionCode(image, rva);
    if (!main.bytes) return parts;
    parts.push_back(main);
    for (size_t i = 0; i < image.functionCount; ++i) {
        const RUNTIME_FUNCTION* entry = &image.functions[i];
        if (entry->EndAddress > image.size || entry->BeginAddress >= entry->EndAddress ||
            entry->BeginAddress == rva) {
            continue;
        }
        const RUNTIME_FUNCTION* owner = entry;
        for (int depth = 0; depth < 4; ++depth) {
            const uintptr_t unwind = owner->UnwindData;
            if ((unwind & 1) || unwind + 4 > image.size) break;
            const BYTE* info = image.base + unwind;
            const size_t chained = unwind + 4 + ((info[2] + 1) & ~size_t{1}) * 2;
            if (!((info[0] >> 3) & UNW_FLAG_CHAININFO) ||
                chained + sizeof(RUNTIME_FUNCTION) > image.size) {
                break;
            }
            owner = reinterpret_cast<const RUNTIME_FUNCTION*>(image.base + chained);
        }
        if (owner != entry && owner->BeginAddress == rva) {
            parts.push_back({image.base + entry->BeginAddress,
                             entry->EndAddress - entry->BeginAddress});
        }
    }
    return parts;
#else
    (void)image;
    (void)rva;
    return {};
#endif
}

// The one vtable whose `slot` is `functionRva`. Its interface's offset in the
// object comes from the thunk in slot 0 (QueryInterface): sub rcx, offset / jmp.
bool FindInterfaceVtable(const CodeImage& image, uintptr_t functionRva, int slot,
                         uintptr_t* vtableRva, ptrdiff_t* interfaceOffset) {
    if (!functionRva) return false;
    const ULONG_PTR base = reinterpret_cast<ULONG_PTR>(image.base);
    size_t found = 0;
    for (WORD s = 0; s < image.sectionCount; ++s) {
        const IMAGE_SECTION_HEADER& section = image.sections[s];
        if (section.Characteristics & (IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_MEM_WRITE)) continue;
        const DWORD size = SectionSize(image, section);
        for (DWORD i = static_cast<DWORD>(slot * sizeof(ULONG_PTR));
             i + sizeof(ULONG_PTR) <= size; i += sizeof(ULONG_PTR)) {
            const ULONG_PTR* entry =
                reinterpret_cast<const ULONG_PTR*>(image.base + section.VirtualAddress + i);
            if (*entry - base != functionRva) continue;
            const ULONG_PTR first = entry[-slot] - base;
            if (first >= image.size || !IsCodeRva(image, first) ||
                !IsCodeRva(image, first + 8)) {
                continue;
            }
            const BYTE* thunk = image.base + first;
            ptrdiff_t offset = 0;
            if (thunk[0] == 0x48 && thunk[1] == 0x83 && thunk[2] == 0xE9 &&
                (thunk[4] == 0xE9 || thunk[4] == 0xEB)) {
                offset = static_cast<signed char>(thunk[3]);
            } else if (thunk[0] == 0x48 && thunk[1] == 0x81 && thunk[2] == 0xE9 &&
                       (thunk[7] == 0xE9 || thunk[7] == 0xEB)) {
                offset = ReadCodeLong(thunk + 3);
            }
            if (offset <= 0) continue;
            ++found;
            *vtableRva = section.VirtualAddress + i - slot * sizeof(ULONG_PTR);
            *interfaceOffset = offset;
        }
    }
    return found == 1;
}

// mov rcx,[this+offset] / mov rax,[rcx] / mov rax,[rax+38h] / call: the object
// asked for the lock band check, which launcher flag 8 skips. (22H2 and 23H2
// load a type hash into r10 in between, and inline the check itself.) The
// launcher's own object, the one the function tests for null first, is not it.
ptrdiff_t ReadLauncherLockBandHelper(const CodeImage& image, const PcshellSymbols& symbols) {
    const std::vector<CodeSpan> parts = FunctionParts(image, symbols.showStartView);
    if (parts.empty()) return 0;
    bool testsFlag8 = false;
    LONG launcher = 0;
    for (size_t i = 0; i + 8 <= parts[0].size; ++i) {
        const BYTE* b = parts[0].bytes + i;
        if (b[0] == 0xF6 && (b[1] & 0xF8) == 0xC0 && b[2] == 8) testsFlag8 = true;
        if (!launcher && b[0] == 0x48 && b[1] == 0x83 && b[2] == 0xB9 && b[7] == 0) {
            launcher = ReadCodeLong(b + 3);
        }
    }
    if (!testsFlag8) return 0;
    LONG helper = 0;
    for (const CodeSpan& code : parts) {
        for (size_t i = 0; i + 30 <= code.size; ++i) {
            const BYTE* b = code.bytes + i;
            if ((b[0] & 0xFE) != 0x48 || b[1] != 0x8B || (b[2] & 0xF8) != 0x88 ||
                (b[2] & 7) == 4 || b[7] != 0x48 || b[8] != 0x8B || b[9] != 0x01) {
                continue;
            }
            size_t next = i + 10;
            if (code.bytes[next] == 0x49 && code.bytes[next + 1] == 0xBA) next += 10;
            const BYTE* slot = code.bytes + next;
            if (slot[0] != 0x48 || slot[1] != 0x8B || slot[2] != 0x40 ||
                (slot[4] != 0xE8 && !(slot[4] == 0xFF && slot[5] == 0x15))) {
                continue;
            }
            const LONG offset = ReadCodeLong(b + 3);
            if (offset == launcher) continue;
            if (helper && helper != offset) return 0;
            helper = offset;
        }
    }
    return helper;
}
// mov this,rcx ... mov reg,[this+offset] / mov reg2,[reg+8]: the state the
// second dismissal finds freed.
ptrdiff_t ReadSnapHostState(const CodeImage& image, const PcshellSymbols& symbols) {
    const CodeSpan code = FunctionCode(image, symbols.snapHostDismiss);
    if (!code.bytes) return 0;
    const size_t size = std::min<size_t>(code.size, 0x80);
    int self = -1;
    for (size_t i = 0; i + 7 <= size; ++i) {
        const BYTE* b = code.bytes + i;
        if ((b[0] & 0xF8) != 0x48 || b[1] != 0x8B) continue;
        const int reg = ((b[2] >> 3) & 7) | ((b[0] & 4) ? 8 : 0);
        const int rm = (b[2] & 7) | ((b[0] & 1) ? 8 : 0);
        if (self < 0 && (b[2] & 0xC0) == 0xC0 && rm == 1) {
            self = reg;
        } else if (self >= 0 && (b[2] & 0xC0) == 0x80 && rm == self && (rm & 7) != 4) {
            const LONG offset = ReadCodeLong(b + 3);
            return offset > 0x100 && offset < 0x800 ? offset : 0;
        }
    }
    return 0;
}

// call [GetForegroundWindow] / mov [this+offset],rax, and later
// setne al / mov [this+offset+8],al.
bool ReadGuidedDataFields(const CodeImage& image, const PcshellSymbols& symbols,
                          ptrdiff_t* foreground, ptrdiff_t* sideTaken) {
    const CodeSpan code = FunctionCode(image, symbols.guidedDataInitialize);
    if (!code.bytes) return false;
    for (size_t i = 0; i + 16 <= code.size; ++i) {
        const BYTE* b = code.bytes + i;
        size_t next = 0;
        if (b[0] == 0x48 && b[1] == 0xFF && b[2] == 0x15) {
            next = 7;
        } else if (b[0] == 0xFF && b[1] == 0x15) {
            next = 6;
        } else {
            continue;
        }
        if (b[next] == 0x0F && b[next + 1] == 0x1F && b[next + 2] == 0x44) next += 5;
        const BYTE* store = b + next;
        if (i + next + 4 > code.size || (store[0] & 0xFE) != 0x48 || store[1] != 0x89 ||
            (store[2] & 0xF8) != 0x40 || (store[2] & 7) == 4) {
            continue;
        }
        const int base = store[2] & 7;
        const signed char offset = static_cast<signed char>(store[3]);
        if (offset <= 0 || (offset & 7)) continue;
        for (size_t j = i + next + 4; j + 6 <= code.size; ++j) {
            const BYTE* set = code.bytes + j;
            if (set[0] == 0x0F && set[1] == 0x95 && set[2] == 0xC0 &&
                set[3] == 0x88 && (set[4] & 0xF8) == 0x40 && (set[4] & 7) == base &&
                set[5] == offset + 8) {
                *foreground = offset;
                *sideTaken = offset + 8;
                return true;
            }
        }
    }
    return false;
}

// mov edx,[this+offset]: the view passed to SystemKeyPressedAsync.
ptrdiff_t ReadUwpWrapperView(const CodeImage& image, const PcshellSymbols& symbols) {
    const CodeSpan code = FunctionCode(image, symbols.uwpTryBack);
    LONG offset = 0;
    size_t found = 0;
    for (size_t i = 0; i + 6 <= code.size; ++i) {
        const BYTE* b = code.bytes + i;
        if (b[0] != 0x8B || (b[1] & 0xF8) != 0x90 || (b[1] & 7) == 4) continue;
        if (i && (code.bytes[i - 1] & 0xF8) == 0x48) continue;  // a pointer
        offset = ReadCodeLong(b + 2);
        ++found;
    }
    return found == 1 && offset > 0x40 && offset < 0x400 ? offset : 0;
}

// mov manager,[this+a] / test manager,manager; mov reg,[rax+50h or 58h] (the
// slot that creates a desktop); mov rcx,[this+b] / mov rax,[rcx] ...
// mov rax,[rax+18h] (slot 3).
bool ReadDesktopController(const CodeImage& image, const PcshellSymbols& symbols,
                           ptrdiff_t* manager, ptrdiff_t* adapter) {
    const CodeSpan code = FunctionCode(image, symbols.createDesktop);
    ptrdiff_t first = 0;
    bool createSlot = false;
    for (size_t i = 0; i + 7 <= code.size; ++i) {
        const BYTE* b = code.bytes + i;
        if ((b[0] & 0xF8) != 0x48 || b[1] != 0x8B || (b[2] & 0xC0) != 0x40 ||
            (b[2] & 7) == 4) {
            continue;
        }
        const signed char offset = static_cast<signed char>(b[3]);
        const int reg = ((b[2] >> 3) & 7) | ((b[0] & 4) ? 8 : 0);
        const int base = (b[2] & 7) | ((b[0] & 1) ? 8 : 0);
        if (!first) {
            const BYTE rex = static_cast<BYTE>(0x48 | (reg & 8 ? 5 : 0));
            const BYTE modrm = static_cast<BYTE>(0xC0 | (reg & 7) << 3 | (reg & 7));
            if (b[4] == rex && b[5] == 0x85 && b[6] == modrm) first = offset;
        } else if (!createSlot) {
            if (base == 0 && (offset == 0x50 || offset == 0x58)) createSlot = true;
        } else if (reg == 1 && b[4] == 0x48 && b[5] == 0x8B && b[6] == 0x01) {
            for (size_t j = i + 7; j + 4 <= code.size && j < i + 0x28; ++j) {
                const BYTE* slot = code.bytes + j;
                if (slot[0] == 0x48 && slot[1] == 0x8B && slot[2] == 0x40 && slot[3] == 0x18) {
                    *manager = first;
                    *adapter = offset;
                    return first > 0 && offset > 0;
                }
            }
        }
    }
    return false;
}

// lea slot,[this+offset] ... mov rcx,[this+layout] / mov r8,slot / call
// AppResizeData_CreateInstance: where AppResizeView keeps its resize data.
ptrdiff_t ReadAppResizeData(const CodeImage& image, const PcshellSymbols& symbols) {
    const CodeSpan code = FunctionCode(image, symbols.initAppResizeData);
    LONG found = 0;
    for (size_t i = 0; i + 8 <= code.size; ++i) {
        const BYTE* b = code.bytes + i;
        if ((b[0] & 0xFE) != 0x48 || b[1] != 0x8B || (b[2] & 0xF8) != 0x48 ||
            (b[2] & 7) == 4 || (b[4] & 0xFE) != 0x4C || b[5] != 0x8B ||
            (b[6] & 0xF8) != 0xC0 || b[7] != 0xE8) {
            continue;
        }
        const int self = (b[2] & 7) | (b[0] & 1) << 3;
        const int slot = (b[6] & 7) | (b[4] & 1) << 3;
        for (size_t j = 0; j + 4 <= i; ++j) {
            const BYTE* lea = code.bytes + j;
            if ((lea[0] & 0xF8) != 0x48 || lea[1] != 0x8D || (lea[2] & 0xC0) != 0x40 ||
                (lea[2] & 7) == 4) {
                continue;
            }
            const int reg = ((lea[2] >> 3) & 7) | (lea[0] & 4) << 1;
            const int base = (lea[2] & 7) | (lea[0] & 1) << 3;
            if (reg != slot || base != self) continue;
            const LONG offset = static_cast<signed char>(lea[3]);
            if (offset <= 0 || (offset & 7) || (found && found != offset)) return 0;
            found = offset;
        }
    }
    return found;
}

void ReadPcshellLayout(const CodeImage& image, const PcshellSymbols& symbols,
                       PcshellLayout* layout) {
    if (!FindInterfaceVtable(image, symbols.moveSizeAttempted, 3, &layout->moveSizeVtable,
                             &layout->moveSizeInterface) ||
        !FindInterfaceVtable(image, symbols.startDrag, 9, &layout->dragVtable,
                             &layout->dragInterface)) {
        layout->moveSizeVtable = layout->dragVtable = 0;
    }
    // Early 24H2 images have a stub there (no .pdata entry), which marks nothing.
    layout->arrangementEnable =
        FunctionCode(image, symbols.arrangementEnable).bytes ? symbols.arrangementEnable : 0;
    layout->launcherLockBandHelper = ReadLauncherLockBandHelper(image, symbols);
    layout->snapHostState = ReadSnapHostState(image, symbols);
    if (!ReadGuidedDataFields(image, symbols, &layout->guidedForeground,
                              &layout->guidedSideTaken)) {
        layout->guidedForeground = layout->guidedSideTaken = 0;
    }
    layout->uwpWrapperView = ReadUwpWrapperView(image, symbols);
    if (!ReadDesktopController(image, symbols, &layout->desktopManager,
                               &layout->desktopAdapter)) {
        layout->desktopManager = layout->desktopAdapter = 0;
    }
    layout->appResizeData = ReadAppResizeData(image, symbols);
}
// [pcshell-resolver end]

// [trayicons-resolver begin] (the offline check compiles this part by itself)
// ---------------------------------------------------------------------------
// Windows 10's Tablet Mode notification area in ExplorerPatcher's taskbar, which
// has no symbols for it. TabletModeNotificationArea knows its icons by their
// GUIDs: GetButtonMemberForGuid returns the address of the member that belongs
// to one, IsTabletModeItem tells whether there is one, and Notify, slot 3 of the
// vtable, asks it about every icon.
struct TrayIconsCode {  // RVAs
    uintptr_t notify = 0;           // Notify, slot 3 of the vtable
    uintptr_t getButtonMember = 0;  // GetButtonMemberForGuid(GUID)
    uintptr_t vtable = 0;
    uintptr_t layoutButtons = 0;  // LayoutButtons(); 0 if it was not found
    uintptr_t cycleHotItem = 0;   // CycleHotItem(HWND, int); likewise
};

// The system icons it can show are {7820AExx-23E3-4229-82C1-E41CB67D5B9C}.
constexpr BYTE kSystemIconIds[] = {0x73, 0x74, 0x75, 0x77, 0x82, 0x83};

// The function an address belongs to, also when it is in a part that builds laid
// out from profiles moved elsewhere.
uintptr_t OwningFunction(const CodeImage& image, uintptr_t rva) {
#if defined(_M_AMD64) || defined(__x86_64__)
    const RUNTIME_FUNCTION* entry = FunctionAtRva(image, rva);
    for (int depth = 0; entry && depth < 4; ++depth) {
        const uintptr_t unwind = entry->UnwindData;
        if ((unwind & 1) || unwind + 4 > image.size) break;
        const BYTE* info = image.base + unwind;
        const size_t chained = unwind + 4 + ((info[2] + 1) & ~size_t{1}) * 2;
        if (!((info[0] >> 3) & UNW_FLAG_CHAININFO) ||
            chained + sizeof(RUNTIME_FUNCTION) > image.size) {
            break;
        }
        entry = reinterpret_cast<const RUNTIME_FUNCTION*>(image.base + chained);
    }
    return entry && IsCodeRva(image, entry->BeginAddress) ? entry->BeginAddress : 0;
#else
    (void)image;
    (void)rva;
    return 0;
#endif
}

// LayoutButtons goes through all six members, asks BeginDeferWindowPos for the
// number of windows at +0x78, and is called by functions that look a member up
// too (the ones that add and remove a button). A button's v_CycleHotItem passes
// its window and the direction on to the CycleHotItem of its area.
void FindTrayIconsOrder(const CodeImage& image, TrayIconsCode* result) {
    std::vector<uintptr_t> candidates;
    std::vector<uintptr_t> lookups;
    size_t cycles = 0;
    for (WORD s = 0; s < image.sectionCount; ++s) {
        const IMAGE_SECTION_HEADER& section = image.sections[s];
        if (!(section.Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
        const DWORD size = SectionSize(image, section);
        const BYTE* bytes = image.base + section.VirtualAddress;
        for (DWORD i = 0; i + 23 <= size; ++i) {
            const BYTE* b = bytes + i;
            const uintptr_t rva = section.VirtualAddress + i;
            if (b[0] == 0xE8 && rva + 5 + ReadCodeLong(b + 1) == result->getButtonMember) {
                lookups.push_back(OwningFunction(image, rva));
            }
            // mov ecx,[this+78h] / call [BeginDeferWindowPos]
            if (b[0] == 0x8B && (b[1] & 0xF8) == 0x48 && b[2] == 0x78 && b[3] == 0xFF &&
                b[4] == 0x15) {
                const uintptr_t function = OwningFunction(image, rva);
                unsigned members = 0;
                for (const CodeSpan& code : FunctionParts(image, function)) {
                    for (size_t j = 0; j + 4 <= code.size; ++j) {
                        const BYTE* c = code.bytes + j;
                        if ((c[0] & 0xF8) == 0x48 && c[1] == 0x8B && (c[2] & 0xC0) == 0x40 &&
                            (c[2] & 7) != 4 && c[3] >= 0x40 && c[3] <= 0x68 && !(c[3] & 7)) {
                            members |= 1u << ((c[3] - 0x40) / 8);
                        }
                    }
                }
                if (members == 0x3F) candidates.push_back(function);
            }
            // sub rsp,28h / mov r8d,edx / mov rdx,[rcx+8] / mov rcx,[rcx+area] / call
            static constexpr BYTE kCycle[] = {0x48, 0x83, 0xEC, 0x28, 0x44, 0x8B, 0xC2,
                                              0x48, 0x8B, 0x51, 0x08, 0x48, 0x8B, 0x89};
            if (std::memcmp(b, kCycle, sizeof(kCycle)) == 0 && b[18] == 0xE8) {
                const uintptr_t target = rva + 23 + ReadCodeLong(b + 19);
                if (OwningFunction(image, target) == target) {
                    result->cycleHotItem = target;
                    ++cycles;
                }
            }
        }
    }
    bool ambiguous = false;
    for (const uintptr_t caller : lookups) {
        for (const CodeSpan& code : FunctionParts(image, caller)) {
            const uintptr_t start = code.bytes - image.base;
            for (size_t i = 0; i + 5 <= code.size; ++i) {
                if (code.bytes[i] != 0xE8) continue;
                const uintptr_t target = start + i + 5 + ReadCodeLong(code.bytes + i + 1);
                if (std::find(candidates.begin(), candidates.end(), target) == candidates.end()) {
                    continue;
                }
                ambiguous |= result->layoutButtons && result->layoutButtons != target;
                result->layoutButtons = target;
            }
        }
    }
    if (ambiguous) result->layoutButtons = 0;
    if (cycles != 1) result->cycleHotItem = 0;
}
bool FindTrayIconsCode(const CodeImage& image, TrayIconsCode* result) {
    static constexpr BYTE kTail[] = {0xAE, 0x20, 0x78, 0xE3, 0x23, 0x29, 0x42, 0x82,
                                     0xC1, 0xE4, 0x1C, 0xB6, 0x7D, 0x5B, 0x9C};
    std::vector<std::pair<uintptr_t, unsigned>> constants;
    for (WORD s = 0; s < image.sectionCount; ++s) {
        const IMAGE_SECTION_HEADER& section = image.sections[s];
        if (section.Characteristics & IMAGE_SCN_MEM_EXECUTE) continue;
        const DWORD size = SectionSize(image, section);
        for (DWORD i = 0; i + 16 <= size; i += 4) {
            const BYTE* guid = image.base + section.VirtualAddress + i;
            if (std::memcmp(guid + 1, kTail, sizeof(kTail)) != 0) continue;
            for (unsigned id = 0; id < ARRAYSIZE(kSystemIconIds); ++id) {
                if (guid[0] == kSystemIconIds[id]) {
                    constants.push_back({section.VirtualAddress + i, 1u << id});
                }
            }
        }
    }
    if (constants.empty()) return false;

    struct User {
        uintptr_t function;
        unsigned ids;
    };
    std::vector<User> users;
    for (WORD s = 0; s < image.sectionCount; ++s) {
        const IMAGE_SECTION_HEADER& section = image.sections[s];
        if (!(section.Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
        const DWORD size = SectionSize(image, section);
        const BYTE* bytes = image.base + section.VirtualAddress;
        for (DWORD i = 2; i + 5 <= size; ++i) {
            if ((bytes[i] & 0xC7) != 0x05) continue;  // [rip+disp32]
            const uintptr_t rva = section.VirtualAddress + i;
            const uintptr_t target = rva + 5 + ReadCodeLong(bytes + i + 1);
            for (const auto& constant : constants) {
                if (constant.first != target) continue;
                const uintptr_t function = OwningFunction(image, rva);
                if (!function) break;
                auto it = std::find_if(users.begin(), users.end(), [&](const User& user) {
                    return user.function == function;
                });
                if (it == users.end()) {
                    users.push_back({function, constant.second});
                } else {
                    it->ids |= constant.second;
                }
                break;
            }
        }
    }

    // GetButtonMemberForGuid returns the address of a member for each id.
    size_t members = 0;
    for (const User& user : users) {
        unsigned offsets = 0;
        for (const CodeSpan& code : FunctionParts(image, user.function)) {
            for (size_t i = 0; i + 4 <= code.size; ++i) {
                const BYTE* b = code.bytes + i;
                if ((b[0] & 0xF8) == 0x48 && b[1] == 0x8D && (b[2] & 0xC0) == 0x40 &&
                    (b[2] & 7) != 4 && b[3] >= 0x40 && b[3] <= 0x68 && !(b[3] & 7)) {
                    offsets |= 1u << ((b[3] - 0x40) / 8);
                }
            }
        }
        const int ids = __builtin_popcount(user.ids);
        if (ids < 4 || __builtin_popcount(offsets) < ids) continue;
        result->getButtonMember = user.function;
        ++members;
    }
    if (members != 1) return false;

    // Notify compares the icon's state with 0 and asks IsTabletModeItem.
    size_t found = 0;
    const ULONG_PTR base = reinterpret_cast<ULONG_PTR>(image.base);
    for (const User& item : users) {
        if (__builtin_popcount(item.ids) < 4 || item.function == result->getButtonMember) continue;
        for (WORD s = 0; s < image.sectionCount; ++s) {
            const IMAGE_SECTION_HEADER& section = image.sections[s];
            if (!(section.Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
            const DWORD size = SectionSize(image, section);
            const BYTE* bytes = image.base + section.VirtualAddress;
            for (DWORD i = 0; i + 5 <= size; ++i) {
                if (bytes[i] != 0xE8) continue;
                const uintptr_t rva = section.VirtualAddress + i;
                if (rva + 5 + ReadCodeLong(bytes + i + 1) != item.function) continue;
                const uintptr_t caller = OwningFunction(image, rva);
                bool state = false;
                for (const CodeSpan& code : FunctionParts(image, caller)) {
                    for (size_t j = 0; j + 4 <= code.size; ++j) {
                        const BYTE* b = code.bytes + j;
                        state |= b[0] == 0x83 && (b[1] & 0xF8) == 0x78 && b[2] == 0x3C && b[3] == 0;
                    }
                }
                if (!state) continue;
                for (WORD d = 0; d < image.sectionCount; ++d) {
                    const IMAGE_SECTION_HEADER& data = image.sections[d];
                    if (data.Characteristics & (IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_MEM_WRITE)) continue;
                    const DWORD dataSize = SectionSize(image, data);
                    for (DWORD k = 3 * sizeof(ULONG_PTR); k + sizeof(ULONG_PTR) <= dataSize;
                         k += sizeof(ULONG_PTR)) {
                        const ULONG_PTR* slot = reinterpret_cast<const ULONG_PTR*>(
                            image.base + data.VirtualAddress + k);
                        if (*slot - base != caller) continue;
                        bool code = true;
                        for (int back = 1; back <= 3; ++back) {
                            code &= slot[-back] - base < image.size && IsCodeRva(image, slot[-back] - base);
                        }
                        if (!code) continue;
                        result->notify = caller;

                        result->vtable = data.VirtualAddress + k - 3 * sizeof(ULONG_PTR);
                        ++found;
                    }
                }
            }
        }
    }
    if (found != 1) return false;
    FindTrayIconsOrder(image, result);
    return true;
}
// [trayicons-resolver end]

// The layout of the loaded twinui.pcshell.dll, read once (EnsurePcshellLayout)
// before any hook that uses it is installed.
PcshellLayout g_pcshellLayout;
std::atomic<bool> g_pcshellLayoutRead{false};

// The layout of 26200.6584's image, checked by hand; the one above is read
// from the code and comes to the same on that image.
constexpr PcshellLayout kValidatedPcshellLayout = {
    0x7277A0, 0x58, 0x727718, 0x68, 0xA0, 0x2C0, 0x28, 0x30, 0x128, 0x58, 0x68, 0x3E9C70,
    0x40};

// The drag bridge and everything that belongs to it. Up to 23H2 win32k hands a
// Tablet Mode move or resize to the shell itself, as Windows 10 did; from 24H2
// on it tells only DWM (TM19).
bool DragBridgeLayoutKnown() {
    return g_pcshellLayoutRead.load(std::memory_order_acquire) && OsBuild() >= 26100 &&
           g_pcshellLayout.moveSizeVtable && g_pcshellLayout.dragVtable &&
           g_pcshellLayout.arrangementEnable;
}

// Waits for the layout on a worker thread; false when the mod is unloading or
// the DLL never loaded.
bool WaitForPcshellLayout() {
    for (int i = 0; i < 300; ++i) {
        if (g_pcshellLayoutRead.load(std::memory_order_acquire)) return true;
        if (WaitForSingleObject(g_stopEvent, 100) != WAIT_TIMEOUT) return false;
    }
    return false;
}

bool IsValidated25H2PcshellLoaded() {

    HMODULE module = GetModuleHandleW(L"twinui.pcshell.dll");
    if (!module) return false;

    auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(module);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE ||
        dos->e_lfanew <= 0 || dos->e_lfanew >= 0x10000000) return false;
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(
        reinterpret_cast<BYTE*>(module) + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return false;

    return nt->FileHeader.TimeDateStamp == kExpectedPcshellTimestamp &&
           nt->OptionalHeader.SizeOfImage == kExpectedPcshellSizeOfImage;
}

HRESULT GetPrivilegedArrangementOperations(IUnknown** operations) {
    if (!operations) return E_POINTER;
    *operations = nullptr;

    IServiceProvider* serviceProvider = nullptr;
    HRESULT hr = CoCreateInstance(kClsidImmersiveShell, nullptr,
                                  CLSCTX_LOCAL_SERVER,
                                  kIidServiceProvider,
                                  reinterpret_cast<void**>(&serviceProvider));
    if (FAILED(hr)) return hr;

    // Exact 25H2 GamingPosturePositioner::subscribe_to_services pattern:
    // QueryService uses this same GUID as both SID and IID. The resulting
    // interface is the real IPrivilegedArrangementOperations service object.
    hr = serviceProvider->QueryService(
        kIidPrivilegedArrangementOperations,
        kIidPrivilegedArrangementOperations,
        reinterpret_cast<void**>(operations));
    serviceProvider->Release();
    return hr;
}

// Windows 10 Tablet Mode hands a title-bar drag or border resize to the shell
// instead of running USER's own move/size loop: xxxSysCommand calls
// DelegateMoveSizeToShell, and TabletModeViewManager::MoveSizeAttempted starts
// the shrink-and-drag or the split-view resize. Windows 11 26200 keeps that
// chain, but its DelegateMoveSizeToShell checks only the per-window behaviour
// bits at tagWND+0x184 (0x2 move, 0x4 size), and only GamingPosturePositioner
// sets them. Windows 10 checked desktop-wide bits (4 move, 8 size) for every
// eligible window instead.
constexpr unsigned int kInterceptMoveAndSizeMask = 0x6;
constexpr wchar_t kMoveSizeInterceptDirtyValue[] = L"moveSizeInterceptApplied";

// IPrivilegedArrangementOperations slot 8 is
// CPrivilegedArrangementOperations::EnableShellWindowManagementBehavior on the
// validated build (vtable checked against the PDB). It grants the calling
// thread IAM access around user32!EnableWindowShellWindowManagementBehavior and
// returns that BOOL unchanged, not an HRESULT.
using EnableWindowShellBehavior_t =
    BOOL(STDMETHODCALLTYPE*)(IUnknown* operations, HWND hwnd,
                             unsigned int mask, unsigned int features);

bool AddressInModule(HMODULE module, const void* address) {
    if (!module || !address) return false;
    auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(module);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE ||
        dos->e_lfanew <= 0 || dos->e_lfanew >= 0x10000000) return false;
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(
        reinterpret_cast<BYTE*>(module) + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return false;
    const auto start = reinterpret_cast<ULONG_PTR>(module);
    const auto value = reinterpret_cast<ULONG_PTR>(address);
    return value >= start && value < start + nt->OptionalHeader.SizeOfImage;
}

bool IsInProcessArrangementOperations(IUnknown* operations) {
    if (!operations) return false;
    HMODULE pcshell = GetModuleHandleW(L"twinui.pcshell.dll");
    void** vtable = *reinterpret_cast<void***>(operations);
    return vtable && AddressInModule(pcshell, vtable) && g_pcshellLayout.arrangementEnable &&
           vtable[8] == reinterpret_cast<BYTE*>(pcshell) + g_pcshellLayout.arrangementEnable;
}

bool SetMoveSizeIntercept(IUnknown* operations, HWND hwnd, bool enable,
                          DWORD* error) {
    if (error) *error = 0;
    if (!operations || !hwnd || !IsWindow(hwnd)) {
        if (error) *error = ERROR_INVALID_WINDOW_HANDLE;
        return false;
    }

    auto enableBehavior = reinterpret_cast<EnableWindowShellBehavior_t>(
        (*reinterpret_cast<void***>(operations))[8]);
    SetLastError(0);
    const BOOL ok = enableBehavior(operations, hwnd, kInterceptMoveAndSizeMask,
                                   enable ? kInterceptMoveAndSizeMask : 0u);
    if (!ok && error) *error = GetLastError();
    return ok != FALSE;
}

// A UWP app's frame (ApplicationFrameHost's, or one the shell hosts).
bool IsUwpFrameWindow(HWND hwnd) {
    wchar_t cls[64] = L"";
    return hwnd && GetClassNameW(hwnd, cls, ARRAYSIZE(cls)) &&
           wcscmp(cls, L"ApplicationFrameWindow") == 0;
}

// A window's z-order band (ZBID). user32 exports the function, but the headers
// lack it. 1, the desktop's band, if it cannot be read.
DWORD WindowBand(HWND hwnd) {
    using GetWindowBand_t = BOOL(WINAPI*)(HWND hwnd, DWORD* band);
    static const auto getWindowBand = reinterpret_cast<GetWindowBand_t>(
        GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetWindowBand"));
    DWORD band = 1;
    return getWindowBand && getWindowBand(hwnd, &band) ? band : 1;
}

// The windows Windows 10 arranges in Tablet Mode (full screen or snapped) and
// hands the drags of to the shell: resizable, unowned top-level app windows.
// Dialogs and other owned or fixed-size windows keep floating and keep USER's
// own move loop. Its kernel asks for a taskbar window with a maximize box in
// the desktop's band (1) or an app band (8-11, 13) (win32kfull's
// EligibleWindow, 19041), its shell for WS_THICKFRAME, WS_MAXIMIZEBOX and not
// the UIAccess or system tools' band (2, 16)
// (TabletModePositionerHelpers::IsOperableWindow, 26200 too). Task Manager's
// "Always on top" moves its window to band 16, so it floats there and moves as
// on the desktop. The marks bypass that test in 26200's kernel, so it is made
// here.
bool IsTabletArrangedWindow(HWND hwnd) {
    if (!hwnd || !IsWindow(hwnd) || !IsWindowVisible(hwnd) || IsIconic(hwnd)) {
        return false;
    }
    if (GetAncestor(hwnd, GA_ROOT) != hwnd || GetWindow(hwnd, GW_OWNER)) {
        return false;
    }

    const LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_STYLE);
    const LONG_PTR exStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    if ((style & WS_CHILD) || (exStyle & WS_EX_TOOLWINDOW)) return false;
    if ((exStyle & WS_EX_NOACTIVATE) && !(exStyle & WS_EX_APPWINDOW)) return false;
    // A UWP app in full screen (Win+Shift+Enter, or its own full-screen mode)
    // loses its frame's sizing border (CApplicationFrame::_UpdateWindowStyles
    // replaces the WS_OVERLAPPEDWINDOW bits), but Tablet Mode still arranges
    // it: a drag of its revealed title bar is Tablet Mode's drag, not USER's
    // desktop move.
    constexpr LONG_PTR kArrangedStyles = WS_THICKFRAME | WS_MAXIMIZEBOX;
    if ((style & kArrangedStyles) != kArrangedStyles && !IsUwpFrameWindow(hwnd)) {
        return false;
    }
    const DWORD band = WindowBand(hwnd);
    if (band != 1 && !(band >= 8 && band <= 11) && band != 13) return false;

    // The shell's own surfaces (cover window, drag visuals, desktop) are not
    // app windows; File Explorer folder windows can share the shell process.
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid == GetCurrentProcessId()) {
        wchar_t cls[64] = L"";
        GetClassNameW(hwnd, cls, ARRAYSIZE(cls));
        if (wcscmp(cls, L"CabinetWClass") != 0) return false;
    }
    return true;
}

BOOL CALLBACK CollectTopLevelWindow(HWND hwnd, LPARAM param) {
    reinterpret_cast<std::vector<HWND>*>(param)->push_back(hwnd);
    return TRUE;
}

bool ContainsWindow(const std::vector<HWND>& windows, HWND hwnd) {
    return std::find(windows.begin(), windows.end(), hwnd) != windows.end();
}

void LogMoveSizeInterceptTarget(const wchar_t* action, HWND hwnd, bool ok,
                                DWORD error) {
    static std::atomic<unsigned long> logged{0};
    if (logged.fetch_add(1, std::memory_order_relaxed) >= 200 &&
        !g_verbose.load(std::memory_order_relaxed)) {
        return;
    }

    DWORD pid = 0;
    wchar_t cls[128] = L"";
    wchar_t title[128] = L"";
    if (hwnd && IsWindow(hwnd)) {
        GetWindowThreadProcessId(hwnd, &pid);
        GetClassNameW(hwnd, cls, ARRAYSIZE(cls));
        GetWindowTextW(hwnd, title, ARRAYSIZE(title));
    }
    Wh_Log(L"[tablet-movesize] %s hwnd=%p pid=%lu class='%s' title='%s' zoomed=%d ok=%d error=%lu",
           action, hwnd, pid, cls, title, hwnd && IsZoomed(hwnd) ? 1 : 0,
           ok ? 1 : 0, error);
}

// Marks the windows Tablet Mode arranges while it is on, and clears the marks
// when it ends or the mod unloads. The marks live in win32k, so a local-storage
// flag records that some are set: a later Explorer clears them if this one
// ended without doing so, because a marked window cannot be dragged in desktop
// mode (only the Tablet Mode positioner handles a delegated move).
DWORD WINAPI TabletMoveSizeThreadProc(void*) {
    const HRESULT coHr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const bool shouldUninitialize = SUCCEEDED(coHr);
    if (FAILED(coHr) && coHr != RPC_E_CHANGED_MODE) {
        Wh_Log(L"[tablet-movesize] CoInitializeEx failed: 0x%08X",
               static_cast<unsigned>(coHr));
        return 0;
    }

    IUnknown* operations = nullptr;
    auto finish = [&](const wchar_t* reason) {
        if (operations) operations->Release();
        operations = nullptr;
        if (shouldUninitialize) CoUninitialize();
        Wh_Log(L"[tablet-movesize] worker stopped (%s) apply=%lu remove=%lu queryFailures=%lu",
               reason,
               g_perWindowInterceptApplyCalls.load(std::memory_order_relaxed),
               g_perWindowInterceptRemoveCalls.load(std::memory_order_relaxed),
               g_perWindowInterceptQueryFailures.load(std::memory_order_relaxed));
        return 0;
    };

    // Only the Explorer that owns the shell hosts the arrangement service.
    for (;;) {
        if (WaitForSingleObject(g_stopEvent, 250) != WAIT_TIMEOUT) {
            return finish(L"unloading");
        }
        if (ShellInitializationLooksReady()) break;
        if (GetShellWindow() && !CurrentProcessOwnsShell(false)) {
            return finish(L"not the shell's Explorer");
        }
    }

    if (!WaitForPcshellLayout() || !DragBridgeLayoutKnown()) {
        Wh_Log(L"[tablet-movesize] dragging and resizing stay native on this build (%lu; layout read %d)",
               OsBuild(), g_pcshellLayoutRead.load() ? 1 : 0);
        return finish(L"native on this build");
    }

    while (!operations) {
        const HRESULT hr = GetPrivilegedArrangementOperations(&operations);
        if (SUCCEEDED(hr) && operations &&
            !IsInProcessArrangementOperations(operations)) {
            Wh_Log(L"[tablet-movesize] arrangement service %p isn't twinui.pcshell's in-process object; not used",
                   operations);
            operations->Release();
            operations = nullptr;
            return finish(L"service not in process");
        }
        if (FAILED(hr) || !operations) {
            operations = nullptr;
            const auto n = g_perWindowInterceptQueryFailures.fetch_add(
                               1, std::memory_order_relaxed) + 1;
            if (n <= 10) {
                Wh_Log(L"[tablet-movesize] QueryService(IPrivilegedArrangementOperations) failed #%lu hr=0x%08X",
                       n, static_cast<unsigned>(hr));
            }
            if (WaitForSingleObject(g_stopEvent, 1000) != WAIT_TIMEOUT) {
                return finish(L"unloading");
            }
        }
    }
    Wh_Log(L"[tablet-movesize] using the shell's arrangement service %p", operations);

    std::vector<HWND> applied;
    std::vector<HWND> failed;
    std::vector<HWND> topLevel;
    std::vector<HWND> eligible;

    bool dirty = Wh_GetIntValue(kMoveSizeInterceptDirtyValue, 0) != 0;
    if (dirty) {
        EnumWindows(CollectTopLevelWindow, reinterpret_cast<LPARAM>(&topLevel));
        unsigned cleared = 0;
        for (HWND hwnd : topLevel) {
            if (SetMoveSizeIntercept(operations, hwnd, false, nullptr)) ++cleared;
        }
        Wh_Log(L"[tablet-movesize] cleared marks a previous Explorer left: %u of %Iu windows",
               cleared, topLevel.size());
        Wh_SetIntValue(kMoveSizeInterceptDirtyValue, 0);
        dirty = false;
    }

    while (WaitForSingleObject(g_stopEvent, 100) == WAIT_TIMEOUT) {
        const bool active =
            g_compatActive.load(std::memory_order_acquire) &&
            g_tabletModeHandlesMoveSize.load(std::memory_order_relaxed);

        eligible.clear();
        if (active) {
            topLevel.clear();
            EnumWindows(CollectTopLevelWindow, reinterpret_cast<LPARAM>(&topLevel));
            for (HWND hwnd : topLevel) {
                if (IsTabletArrangedWindow(hwnd)) eligible.push_back(hwnd);
            }
        } else {
            failed.clear();
        }

        for (auto it = applied.begin(); it != applied.end();) {
            if (ContainsWindow(eligible, *it)) {
                ++it;
                continue;
            }
            if (IsWindow(*it)) {
                DWORD error = 0;
                const bool ok = SetMoveSizeIntercept(operations, *it, false, &error);
                g_perWindowInterceptRemoveCalls.fetch_add(1, std::memory_order_relaxed);
                LogMoveSizeInterceptTarget(L"REMOVE", *it, ok, error);
            }
            it = applied.erase(it);
        }

        for (HWND hwnd : eligible) {
            if (ContainsWindow(applied, hwnd) || ContainsWindow(failed, hwnd)) continue;
            if (!dirty) {
                Wh_SetIntValue(kMoveSizeInterceptDirtyValue, 1);
                dirty = true;
            }
            DWORD error = 0;
            const bool ok = SetMoveSizeIntercept(operations, hwnd, true, &error);
            g_perWindowInterceptApplyCalls.fetch_add(1, std::memory_order_relaxed);
            LogMoveSizeInterceptTarget(L"APPLY", hwnd, ok, error);
            if (ok) {
                applied.push_back(hwnd);
            } else {
                failed.push_back(hwnd);
            }
        }

        if (dirty && applied.empty()) {
            Wh_SetIntValue(kMoveSizeInterceptDirtyValue, 0);
            dirty = false;
        }
    }

    for (HWND hwnd : applied) {
        if (!IsWindow(hwnd)) continue;
        DWORD error = 0;
        const bool ok = SetMoveSizeIntercept(operations, hwnd, false, &error);
        g_perWindowInterceptRemoveCalls.fetch_add(1, std::memory_order_relaxed);
        LogMoveSizeInterceptTarget(L"REMOVE-UNLOAD", hwnd, ok, error);
    }
    applied.clear();
    Wh_SetIntValue(kMoveSizeInterceptDirtyValue, 0);
    return finish(L"unloading");
}

// ---------------------------------------------------------------------------
// Tablet Mode drag bridge (validated 26200 twinui.pcshell only).
//
// Windows 10 delivered a delegated move or resize to the shell, and
// TabletModePositionerManager turned win32k's type into MOVE_SIZE_TYPE
// (MoveSizeTypeFromArrangementMessage: move 2, left 3, right 4, top 5,
// top-left 6, top-right 7, bottom edges 8-10) for
// TabletModeViewManager::MoveSizeAttempted. On 26200 win32k reports the
// delegation to DWM only, and TabletModeViewManagerProxy::MoveSizeAttempted
// returns E_NOTIMPL, so a marked window just stays put. For a mouse drag that
// starts on the caption or an edge of a marked window, the mod starts the
// Tablet Mode drag itself on the view manager's thread. Touch drags keep
// Windows' own top-edge path.
//
// Moves (caption, top edge, top corners: types 2, 5, 6, 7) go through
// TabletModeViewManager::StartDrag(POINT), the call the working top-edge
// mouse drag makes (CTitleBarInvoker::v_StartDrag, slot 9 of the interface at
// object + 0x68). It picks the app under the point (PtInRect against the app
// layout) and creates a TabletModeInputHandler with mouse source 1 that
// follows the mouse itself. MoveSizeAttempted(view, 2), used in 0.4.5, opens
// the same arrangement view without that handler, because Windows 10 also
// moved the mouse input to Explorer; on 26200 nothing appeared. Side edges
// (types 3 and 4) still call MoveSizeAttempted.
// ---------------------------------------------------------------------------
constexpr int kTabletViewManagerMoveSizeSlot = 3;
constexpr int kTabletViewManagerStartDragSlot = 9;
constexpr int kApplicationViewCollectionGetViewForHwndSlot = 6;
const GUID kIidApplicationViewCollection = {
    0x1841C6D7, 0x4F9D, 0x42C0,
    {0xAF, 0x41, 0x87, 0x47, 0x53, 0x8F, 0x10, 0xE5}};
constexpr UINT kDragBridgeEvaluatePress = WM_APP + 0x41;
constexpr UINT kDragBridgeStartDrag = WM_APP + 0x42;
constexpr ULONG_PTR kPenOrTouchSignatureMask = 0xFFFFFF00;
constexpr ULONG_PTR kPenOrTouchSignature = 0xFF515700;

std::atomic<void*> g_tabletViewManager{nullptr};
std::atomic<DWORD> g_tabletViewManagerThread{0};
// Set only when the destructor hook is in place, which clears the pointer.
std::atomic<bool> g_dragBridgeLifetimeHooked{false};
UINT g_dragBridgeMessage = 0;
HHOOK g_dragBridgeMessageHook = nullptr;
DWORD g_dragBridgeMessageHookThread = 0;
HANDLE g_dragBridgeThread = nullptr;
// The relayed kernel hand-off's input catcher (see ArmDragCatcher). A drag
// request posted from it carries kDragRequestFromRelay; the view manager's
// thread answers with kDragCatcherHide (wParam 1 if the drag started).
std::atomic<HWND> g_dragCatcherWindow{nullptr};
constexpr UINT kDragCatcherHide = WM_APP + 0x44;
constexpr LPARAM kDragRequestTypeMask = 0xFF;
constexpr LPARAM kDragRequestFromRelay = 0x100;
// The dragged app runs at a higher integrity level (elevated): Explorer can
// neither share its input nor take the foreground from it (26200's
// CanForceForeground wants a key or button event, and the press went to the
// app), so the drag catcher routes the drag's input instead.
constexpr LPARAM kDragRequestElevated = 0x200;
// Not a drag: the held TabletModePositioner::ShowSnapAssist (TM28).
constexpr LPARAM kRequestShowSnapAssist = 0x400;
// The view manager thread starting such a drag; TakeForeground may fail there.
std::atomic<DWORD> g_dragWithoutForegroundThread{0};

// ---------------------------------------------------------------------------
// Snap Assist after a drop in Tablet Mode (TM28). The view manager calls
// TabletModePositioner::ShowSnapAssist while it commits a drop on a side or a
// divider release. 26200 passes the empty side to Windows 11's Snap Assist
// (CSnapAssistControllerBase::TriggerSnapAssistFromAppLayout ->
// _SnapAssistTriggered -> GuidedSnapAssistControl::Show), which opens before
// the drop has settled, and the drop then closes it: the dropped app's
// activation light-dismisses it (GuidedSnapAssistViewController::
// HostWindowActivationChanged -> DismissViewAnimated), and the layout change
// the snap reports afterwards cancels it (AppLayoutChanged ->
// QueueSnapAssistDismissal -> GuidedSnapAssistControl::CancelIfActive).
// Windows 10's Snap Assist controller (the {caeccf9d-...} service its
// positioner asked for), which neither closed, is not in 26200, so the mod
// makes 26200's own call once the drop has settled: kSnapAssistSettleMs after
// the request and kSnapAssistLayoutSettleMs after the last layout change, on
// the view manager's thread.
// ---------------------------------------------------------------------------
constexpr ULONGLONG kSnapAssistSettleMs = 450;
constexpr ULONGLONG kSnapAssistLayoutSettleMs = 250;
using ShowSnapAssistDeferred_t = HRESULT(__cdecl*)(void*);
SRWLOCK g_pendingSnapAssistLock = SRWLOCK_INIT;
void* g_pendingSnapAssist = nullptr;  // TabletModePositioner, AddRef'd
ULONGLONG g_pendingSnapAssistDue = 0;
bool g_pendingSnapAssistPosted = false;

void* TakePendingSnapAssist() {
    AcquireSRWLockExclusive(&g_pendingSnapAssistLock);
    void* positioner = g_pendingSnapAssist;
    g_pendingSnapAssist = nullptr;
    g_pendingSnapAssistPosted = false;
    ReleaseSRWLockExclusive(&g_pendingSnapAssistLock);
    return positioner;
}

// Set while the mod's own TabletModePositioner::ShowSnapAssist call runs on
// this thread.
thread_local bool t_inTabletShowSnapAssist = false;

// Windows 11's Snap Assist ends at once, without showing, when the foreground
// window overlaps the empty side: the user has put an app there
// (GuidedSnapAssistData::Initialize records GetForegroundWindow at +0x28 and
// the overlap at +0x30; CSnapAssistControllerBase::_SnapAssistTriggered then
// calls EndGuidedSnapAssist). When Back takes an app off one side, Windows
// leaves that app as the foreground window, cloaked by the shell but still
// over the side it left, so every request for that side ended, and the
// taskbar kept showing the app as active. A cloaked, hidden or minimized
// window fills nothing; Windows 10 opened Snap Assist there. The offsets are
// from the validated build.

bool IsWindowGoneFromLayout(HWND hwnd) {
    if (!IsWindow(hwnd) || !IsWindowVisible(hwnd) || IsIconic(hwnd)) return true;
    DWORD cloaked = 0;
    return SUCCEEDED(DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &cloaked,
                                           sizeof(cloaked))) &&
           cloaked != 0;
}

using GuidedSnapAssistDataInitialize_t = void(__cdecl*)(void* pThis, void* windows,
                                                        void* sessionRects,
                                                        void* region, int index);
GuidedSnapAssistDataInitialize_t GuidedSnapAssistData_Initialize_Original = nullptr;

void __cdecl GuidedSnapAssistData_Initialize_Hook(void* pThis, void* windows,
                                                  void* sessionRects, void* region,
                                                  int index) {
    ActiveHookGuard hookGuard;
    GuidedSnapAssistData_Initialize_Original(pThis, windows, sessionRects, region, index);
    if (!t_inTabletShowSnapAssist || !pThis) return;
    BYTE* data = static_cast<BYTE*>(pThis);
    const HWND foreground =
        *reinterpret_cast<HWND*>(data + g_pcshellLayout.guidedForeground);
    if (!data[g_pcshellLayout.guidedSideTaken] || !foreground ||
        !IsWindowGoneFromLayout(foreground)) {
        return;
    }
    data[g_pcshellLayout.guidedSideTaken] = 0;
    Wh_Log(L"[tablet-snap] foreground window %p over the empty side is cloaked, hidden or minimized (an app taken off that side); it doesn't fill it",
           foreground);
}

// Diagnostics for TM28. Snap Assist must take the foreground, and Windows
// lets a process do that only in some cases, one of which is being debugged,
// so a debugger attached to Explorer hides these failures; the log shows
// them instead.
bool IsHigherIntegrityWindow(HWND hwnd);

unsigned long long PcshellRva(void* address) {
    const auto pcshell =
        reinterpret_cast<ULONG_PTR>(GetModuleHandleW(L"twinui.pcshell.dll"));
    const auto value = reinterpret_cast<ULONG_PTR>(address);
    return pcshell && value >= pcshell ? value - pcshell : 0;
}

void DescribeForeground(wchar_t* text, size_t size) {
    const HWND foreground = GetForegroundWindow();
    DWORD pid = 0;
    wchar_t className[64] = L"";
    if (foreground) {
        GetWindowThreadProcessId(foreground, &pid);
        GetClassNameW(foreground, className, ARRAYSIZE(className));
    }
    const bool elevated = foreground && pid != GetCurrentProcessId() &&
                          IsHigherIntegrityWindow(foreground);
    swprintf_s(text, size, L"foreground %p '%s' pid %lu%s", foreground, className, pid,
               elevated ? L" (elevated)" : L"");
}

// Failures twinui.pcshell reports through wil while the mod's own Snap
// Assist request runs on this thread (file, line, result, and the call site).
void LogSnapAssistRequestFailure(const wchar_t* how, void* callSite, unsigned line,
                                 const char* file, HRESULT hr) {
    if (!t_inTabletShowSnapAssist) return;
    const char* name = file ? strrchr(file, '\\') : nullptr;
    Wh_Log(L"[tablet-snap] during the Snap Assist request: %s at %S(%u) -> 0x%08X, call site twinui.pcshell+0x%I64X",
           how, name ? name + 1 : (file ? file : "?"), line, static_cast<unsigned>(hr),
           PcshellRva(callSite));
}

using WilReturnHr_t = void(__cdecl*)(void* callSite, unsigned line, const char* file,
                                     HRESULT hr);
WilReturnHr_t Pcshell_WilReturnHr_Original = nullptr;
void __cdecl Pcshell_WilReturnHr_Hook(void* callSite, unsigned line, const char* file,
                                      HRESULT hr) {
    ActiveHookGuard hookGuard;
    LogSnapAssistRequestFailure(L"Return_Hr", callSite, line, file, hr);
    Pcshell_WilReturnHr_Original(callSite, line, file, hr);
}

using WilReturnGetLastError_t = HRESULT(__cdecl*)(void* callSite, unsigned line,
                                                  const char* file);
WilReturnGetLastError_t Pcshell_WilReturnGetLastError_Original = nullptr;
HRESULT __cdecl Pcshell_WilReturnGetLastError_Hook(void* callSite, unsigned line,
                                                   const char* file) {
    ActiveHookGuard hookGuard;
    const HRESULT hr = Pcshell_WilReturnGetLastError_Original(callSite, line, file);
    LogSnapAssistRequestFailure(L"Return_GetLastError", callSite, line, file, hr);
    return hr;
}

using WilReturnWin32_t = HRESULT(__cdecl*)(void* callSite, unsigned line,
                                           const char* file, DWORD error);
WilReturnWin32_t Pcshell_WilReturnWin32_Original = nullptr;
HRESULT __cdecl Pcshell_WilReturnWin32_Hook(void* callSite, unsigned line,
                                            const char* file, DWORD error) {
    ActiveHookGuard hookGuard;
    const HRESULT hr = Pcshell_WilReturnWin32_Original(callSite, line, file, error);
    LogSnapAssistRequestFailure(L"Return_Win32", callSite, line, file, hr);
    return hr;
}

WilReturnGetLastError_t Pcshell_WilReturnCaughtException_Original = nullptr;
HRESULT __cdecl Pcshell_WilReturnCaughtException_Hook(void* callSite, unsigned line,
                                                      const char* file) {
    ActiveHookGuard hookGuard;
    const HRESULT hr = Pcshell_WilReturnCaughtException_Original(callSite, line, file);
    LogSnapAssistRequestFailure(L"Return_CaughtException", callSite, line, file, hr);
    return hr;
}

// Snap Assist next to an elevated app or a UWP app. Before a multitasking view
// task is queued, CMultitaskingViewServiceProvider::_EnsureForegroundRight
// moves the foreground to Explorer's ForegroundStaging window with
// SetForegroundWindow, and Windows refuses that when the dragged app's drag
// ran without the foreground: an elevated app's, and a UWP app's, whose frame
// thread in ApplicationFrameHost refuses to share its input
// (AttachThreadInput, ERROR_ACCESS_DENIED). Snap Assist then never opened
// (E_ACCESSDENIED; for Calculator at 04:52:37 on 2026-11-30). Windows 10 had
// the shell receive the dragged window's input, which gave it the foreground.
// During the mod's own request, with another process's window in front, the
// refusal is let through: Snap Assist opens and works by touch and mouse, and
// the keyboard stays with the app.
using EnsureForegroundRight_t = HRESULT(__cdecl*)(void* pThis, bool force);
EnsureForegroundRight_t MultitaskingViewServiceProvider_EnsureForegroundRight_Original =
    nullptr;
// Until when the Snap Assist window, once loaded, skips activating itself
// (set below; see XamlSnapAssistViewHost_TryActivate_Hook).
std::atomic<ULONGLONG> g_snapAssistWithoutForegroundUntil{0};
constexpr ULONGLONG kSnapAssistWithoutForegroundMs = 3000;

// The foreground window when another process owns it.
HWND ForeignForegroundWindow() {
    const HWND foreground = GetForegroundWindow();
    DWORD pid = 0;
    if (foreground) GetWindowThreadProcessId(foreground, &pid);
    return foreground && pid && pid != GetCurrentProcessId() ? foreground : nullptr;
}

HRESULT __cdecl MultitaskingViewServiceProvider_EnsureForegroundRight_Hook(void* pThis,
                                                                           bool force) {
    ActiveHookGuard hookGuard;
    const HRESULT hr =
        MultitaskingViewServiceProvider_EnsureForegroundRight_Original(pThis, force);
    if (hr != E_ACCESSDENIED || !t_inTabletShowSnapAssist) return hr;
    const HWND foreground = ForeignForegroundWindow();
    if (!foreground) return hr;
    g_snapAssistWithoutForegroundUntil.store(
        GetTickCount64() + kSnapAssistWithoutForegroundMs, std::memory_order_release);
    wchar_t className[64] = {};
    GetClassNameW(foreground, className, ARRAYSIZE(className));
    Wh_Log(L"[tablet-snap] Windows won't let Explorer take the foreground from %p '%s'%s; Snap Assist opens without it",
           foreground, className,
           IsHigherIntegrityWindow(foreground) ? L" (elevated)" : L"");
    return S_OK;
}

// Once its view has loaded, the Snap Assist window activates itself
// (XamlSnapAssistViewHost::ViewLoaded -> TryActivate, which only calls the
// host window's TryActivate), and closes when that fails. Right after the
// request above, with the app still in front, it is not asked to: it stays
// on the empty side, unfocused, until an app is tapped in it, which
// activates it as any click does.
using SnapAssistHostTryActivate_t = bool(__cdecl*)(void* pThis);
SnapAssistHostTryActivate_t XamlSnapAssistViewHost_TryActivate_Original = nullptr;

bool __cdecl XamlSnapAssistViewHost_TryActivate_Hook(void* pThis) {
    ActiveHookGuard hookGuard;
    const ULONGLONG until =
        g_snapAssistWithoutForegroundUntil.load(std::memory_order_acquire);
    if (until && GetTickCount64() <= until) {
        if (const HWND foreground = ForeignForegroundWindow()) {
            g_snapAssistWithoutForegroundUntil.store(0, std::memory_order_release);
            Wh_Log(L"[tablet-snap] Snap Assist stays open without the foreground (%p has it)",
                   foreground);
            return true;
        }
    }
    return XamlSnapAssistViewHost_TryActivate_Original(pThis);
}

// The Snap Assist window itself, and Windows 11's animated close of it.
using SnapAssistHostShow_t = HRESULT(__cdecl*)(void* pThis, RECT* rect, int flags);
SnapAssistHostShow_t XamlSnapAssistViewHost_Show_Original = nullptr;
HRESULT __cdecl XamlSnapAssistViewHost_Show_Hook(void* pThis, RECT* rect, int flags) {
    ActiveHookGuard hookGuard;
    const HRESULT hr = XamlSnapAssistViewHost_Show_Original(pThis, rect, flags);
    wchar_t foreground[200];
    DescribeForeground(foreground, ARRAYSIZE(foreground));
    const RECT shown = rect ? *rect : RECT{};
    Wh_Log(L"[tablet-snap] Snap Assist window shown at (%ld,%ld)-(%ld,%ld) flags=0x%X -> 0x%08X; %s (tid=%lu)",
           shown.left, shown.top, shown.right, shown.bottom, flags,
           static_cast<unsigned>(hr), foreground, GetCurrentThreadId());
    return hr;
}

using GuidedDismissViewAnimated_t = void(__cdecl*)(void* pThis, int options);
GuidedDismissViewAnimated_t GuidedSnapAssistViewController_DismissViewAnimated_Original =
    nullptr;
void __cdecl GuidedSnapAssistViewController_DismissViewAnimated_Hook(void* pThis,
                                                                     int options) {
    ActiveHookGuard hookGuard;
    wchar_t foreground[200];
    DescribeForeground(foreground, ARRAYSIZE(foreground));
    Wh_Log(L"[tablet-snap] Snap Assist closing (animated, options=%d) from twinui.pcshell+0x%I64X; %s",
           options, PcshellRva(__builtin_return_address(0)), foreground);
    GuidedSnapAssistViewController_DismissViewAnimated_Original(pThis, options);
}

HRESULT CallTabletShowSnapAssist(ShowSnapAssistDeferred_t show, void* positioner) {
    wchar_t foreground[200];
    DescribeForeground(foreground, ARRAYSIZE(foreground));
    Wh_Log(L"[tablet-snap] asking for Snap Assist; %s", foreground);
    t_inTabletShowSnapAssist = true;
    const HRESULT hr = show(positioner);
    t_inTabletShowSnapAssist = false;
    return hr;
}

// View manager thread (DragBridgeGetMessageProc).
void RunDeferredSnapAssist(ShowSnapAssistDeferred_t show) {
    void* positioner = TakePendingSnapAssist();
    if (!positioner) return;
    if (show && g_compatActive.load(std::memory_order_acquire)) {
        const HRESULT hr = CallTabletShowSnapAssist(show, positioner);
        Wh_Log(L"[tablet-snap] Snap Assist asked for once the drop settled -> 0x%08X",
               static_cast<unsigned>(hr));
    }
    reinterpret_cast<IUnknown*>(positioner)->Release();
}

struct DragBridgePress {
    bool active = false;
    bool evaluated = false;
    bool moved = false;
    bool started = false;
    POINT point{};
    HWND root = nullptr;
    int type = 0;
};
DragBridgePress g_dragBridgePress;  // Bridge thread only.

// The drag's window (TabletModeInputHandler's message-only window, which
// holds mouse capture) while the button of a drag the bridge started is down.
// Set on the view manager's thread, read by the mouse hook.
std::atomic<HWND> g_bridgeDragWindow{nullptr};
std::atomic<HWND> g_lastBridgedDragWindow{nullptr};
// Set by the window procedure hook when a drag window gets its own button-up
// or loses capture.
std::atomic<HWND> g_dragWindowFinished{nullptr};
std::atomic<bool> g_dragWindowProcHooked{false};
std::atomic<unsigned long> g_forwardedDragMoves{0};
constexpr ULONGLONG kForwardedMoveIntervalMs = 8;
// A second button-up for a drag window is ignored (see the window procedure
// hook), so the fallback can come soon after the real one would have.
constexpr ULONGLONG kDragReleaseGraceMs = 100;
struct PendingDragRelease {
    HWND window = nullptr;
    POINT point{};
    ULONGLONG due = 0;
};
PendingDragRelease g_pendingDragRelease;   // Bridge thread only.
ULONGLONG g_lastForwardedMoveTick = 0;     // Bridge thread only.

// Releases of the primary button the bridge thread has seen (its mouse hook,
// and the drag catcher, which also sees them while an elevated app is in
// front), and where the last one was. A drag request records the count it
// was made at, so the view manager's thread learns of a release that came
// before its drag's window held the capture.
std::atomic<unsigned long> g_dragButtonUps{0};
std::atomic<ULONG64> g_lastDragButtonUp{0};
std::atomic<unsigned long> g_dragRequestButtonUps{0};

void NoteDragButtonUp(POINT screen) {
    g_lastDragButtonUp.store(
        (static_cast<ULONG64>(static_cast<ULONG>(screen.x)) << 32) |
            static_cast<ULONG>(screen.y),
        std::memory_order_relaxed);
    g_dragButtonUps.fetch_add(1);
}

POINT LastDragButtonUp() {
    const ULONG64 packed = g_lastDragButtonUp.load(std::memory_order_relaxed);
    return POINT{static_cast<LONG>(static_cast<ULONG>(packed >> 32)),
                 static_cast<LONG>(static_cast<ULONG>(packed))};
}

POINT ClipToCursorArea(POINT point);

// Input sharing for a bridged StartDrag, limited to the drag input handler's
// RuntimeClassInitialize (TakeForeground and SetCapture). Sharing for all of
// StartDrag also shared the cursor, so the shell's waits inside it showed
// their wait cursor over the app. Set and read on the view manager's thread.
std::atomic<DWORD> g_bridgeShareInputOwner{0};
std::atomic<DWORD> g_bridgeShareInputThread{0};
std::atomic<bool> g_bridgeSharedInputUsed{false};
std::atomic<HWND> g_bridgeDragWindowFromInit{nullptr};

// A click on a caption button under the top-edge listener (see
// DeliverTopEdgeCaptionClick). Bridge thread only.
struct TopEdgeClick {
    bool down = false;
    bool up = false;
    POINT downPoint{};
    POINT upPoint{};
};
TopEdgeClick g_topEdgeClick;
constexpr UINT kDragBridgeTopEdgeRelease = WM_APP + 0x43;

using TabletViewManagerCtor_t = void*(__cdecl*)(void* pThis);
using TabletViewManagerDtor_t = void(__cdecl*)(void* pThis);
TabletViewManagerCtor_t TabletModeViewManager_Ctor_Original = nullptr;
TabletViewManagerDtor_t TabletModeViewManager_Dtor_Original = nullptr;

bool IsTabletViewManagerObject(void* primary) {
    HMODULE pcshell = GetModuleHandleW(L"twinui.pcshell.dll");
    if (!primary || !pcshell) return false;
    void* vtable = *reinterpret_cast<void**>(
        static_cast<BYTE*>(primary) + g_pcshellLayout.moveSizeInterface);
    return vtable == reinterpret_cast<BYTE*>(pcshell) +
                         g_pcshellLayout.moveSizeVtable;
}

void NoteTabletViewManager(void* primary, const wchar_t* source,
                           bool onViewManagerThread = true) {
    if (!g_dragBridgeLifetimeHooked.load(std::memory_order_acquire) ||
        !IsTabletViewManagerObject(primary)) {
        return;
    }
    void* previous = g_tabletViewManager.exchange(primary);
    if (onViewManagerThread) g_tabletViewManagerThread.store(GetCurrentThreadId());
    if (previous != primary) {
        Wh_Log(L"[tablet-dragbridge] view manager %p from %s, thread %lu",
               primary, source, GetCurrentThreadId());
    }
}

// Called by the ShowAppResizeView trace hook: that method shares the
// MoveSizeAttempted interface, so its this is the object + 0x58.
void NoteTabletViewManagerInterface(void* moveSizeInterface) {
    if (!moveSizeInterface) return;
    NoteTabletViewManager(static_cast<BYTE*>(moveSizeInterface) -
                              g_pcshellLayout.moveSizeInterface,
                          L"ShowAppResizeView");
}

void* __cdecl TabletModeViewManager_Ctor_Hook(void* pThis) {
    ActiveHookGuard hookGuard;
    void* result = TabletModeViewManager_Ctor_Original(pThis);
    NoteTabletViewManager(pThis, L"constructor");
    return result;
}

void __cdecl TabletModeViewManager_Dtor_Hook(void* pThis) {
    ActiveHookGuard hookGuard;
    void* expected = pThis;
    if (g_tabletViewManager.compare_exchange_strong(expected, nullptr)) {
        Wh_Log(L"[tablet-dragbridge] view manager %p destroyed", pThis);
    }
    TabletModeViewManager_Dtor_Original(pThis);
}

void LogDragBridge(const wchar_t* format, ...) {
    static std::atomic<unsigned long> logged{0};
    if (logged.fetch_add(1, std::memory_order_relaxed) >= 300 &&
        !g_verbose.load(std::memory_order_relaxed)) {
        return;
    }
    wchar_t text[512];
    va_list args;
    va_start(args, format);
    _vsnwprintf_s(text, ARRAYSIZE(text), _TRUNCATE, format, args);
    va_end(args);
    Wh_Log(L"[tablet-dragbridge] %s", text);
}

// TabletModeViewManager::MoveSizeAttempted: 2, 5, 6 and 7 (title bar, top
// border, top corners) drag the window; 3 and 4 (side borders) resize split
// view through ShowAppResizeView; the bottom border and corners do nothing.
bool IsTabletMoveType(int type) {
    return type == 2 || type == 5 || type == 6 || type == 7;
}

bool IsTabletResizeType(int type) {
    return type == 3 || type == 4;
}

// The input handler the shell creates for a drag or a resize view
// (TabletModeInputHandler, source 1) takes the foreground and the mouse
// capture in its RuntimeClassInitialize. Windows 10 moved the pressed app's
// input to the shell for a delegated move or size
// (AdjustPwndPtiPqForDelegation); here the foreground thread's input queue is
// shared for that call (see TabletModeInputHandler_RuntimeClassInitialize_Hook).
// An elevated app shares nothing and goes without the foreground; Explorer's
// drag catcher routes its input. Returns false when the foreground window is
// hung, so it cannot block this thread. View manager thread.
bool BeginBridgedInput(bool shareInput, bool elevated) {
    const DWORD self = GetCurrentThreadId();
    const HWND foreground = GetForegroundWindow();
    const DWORD foregroundThread =
        foreground ? GetWindowThreadProcessId(foreground, nullptr) : 0;
    if (shareInput && foregroundThread && foregroundThread != self &&
        IsHungAppWindow(foreground)) {
        LogDragBridge(L"foreground %p is not responding; drag not started",
                      foreground);
        return false;
    }
    g_bridgeSharedInputUsed.store(false);
    g_bridgeDragWindowFromInit.store(nullptr);
    g_bridgeShareInputThread.store(
        shareInput && foregroundThread != self ? foregroundThread : 0);
    g_bridgeShareInputOwner.store(self);
    if (elevated) g_dragWithoutForegroundThread.store(self);
    return true;
}

// Ends BeginBridgedInput. Returns the window holding the capture for the drag
// or resize the shell started (its input handler's), or nullptr.
HWND EndBridgedInput(HRESULT hr, bool* sharedInput) {
    g_dragWithoutForegroundThread.store(0);
    g_bridgeShareInputOwner.store(0);
    g_bridgeShareInputThread.store(0);
    if (sharedInput) *sharedInput = g_bridgeSharedInputUsed.load();
    const HWND dragWindow = SUCCEEDED(hr) ? g_bridgeDragWindowFromInit.load() : nullptr;
    if (dragWindow) {
        g_dragWindowFinished.store(nullptr, std::memory_order_release);
        g_lastBridgedDragWindow.store(dragWindow, std::memory_order_release);
        g_bridgeDragWindow.store(dragWindow, std::memory_order_release);
    }
    return dragWindow;
}

// Runs on the view manager's thread. Starts the drag the top-edge mouse drag
// starts, at the cursor, while the button that began it is still down.
//
// StartDrag's mouse input handler takes the foreground and mouse capture
// (TabletModeInputHandler::TakeForeground is SetForegroundWindow). From the
// top edge Explorer received the press, so win32k's CanForceForeground lets
// it; from an app's title bar the app did, and the handler failed with
// E_UNEXPECTED. Windows 10 moved the dragged window's input to the shell for
// a delegated move (AdjustPwndPtiPqForDelegation). The equivalent here is to
// share the foreground thread's input queue for the length of StartDrag.
// A hung foreground window is left alone, so it cannot block this thread.
// A drag of an elevated app shares nothing and goes without the foreground;
// Explorer's drag catcher routes its input (and USER hides the async button
// state from Explorer while the elevated app is in front, so the catcher,
// which saw the button in its mouse messages, has checked it instead).
// The button can go up while StartDrag runs, before the drag's window holds
// the capture. That window then never saw a release, and the app stayed on
// the pointer until the next click. Windows 10's shell had the press from the
// start, so letting go always dropped the app. View manager thread.
void DropDragReleasedWhileStarting(HWND dragWindow, HWND target,
                                   unsigned long upsAtRequest) {
    // Pairs with the mouse hook and the catcher, which count a release
    // before they look for the drag's window (stored by EndBridgedInput).
    std::atomic_thread_fence(std::memory_order_seq_cst);
    if (g_dragButtonUps.load() == upsAtRequest) return;
    if (g_keepDragAfterQuickRelease.load(std::memory_order_relaxed)) {
        LogDragBridge(L"button went up while the drag of hwnd=%p started; it stays on the pointer until the next click (setting)",
                      target);
        return;
    }
    const POINT point = ClipToCursorArea(LastDragButtonUp());
    PostMessageW(dragWindow, WM_LBUTTONUP, 0, MAKELPARAM(point.x, point.y));
    LogDragBridge(L"button went up while the drag of hwnd=%p started; dropped it at (%ld,%ld)",
                  target, point.x, point.y);
}

bool StartTabletMoveDrag(void* primary, HWND hwnd, int type, bool shareInput,
                         bool elevated) {
    const int button = GetSystemMetrics(SM_SWAPBUTTON) ? VK_RBUTTON : VK_LBUTTON;
    // The catcher's count also covers an elevated app, whose button state
    // USER hides from Explorer.
    const unsigned long upsAtRequest = g_dragRequestButtonUps.load();
    if ((!elevated && !(GetAsyncKeyState(button) & 0x8000)) ||
        g_dragButtonUps.load() != upsAtRequest) {
        LogDragBridge(L"button released before the drag from hwnd=%p started", hwnd);
        return false;
    }
    HMODULE pcshell = GetModuleHandleW(L"twinui.pcshell.dll");
    void* dragInterface =
        static_cast<BYTE*>(primary) + g_pcshellLayout.dragInterface;
    if (!pcshell || *reinterpret_cast<void**>(dragInterface) !=
                        reinterpret_cast<BYTE*>(pcshell) +
                            g_pcshellLayout.dragVtable) {
        LogDragBridge(L"drag interface vtable mismatch at %p; drag not started",
                      dragInterface);
        return false;
    }
    POINT point{};
    GetCursorPos(&point);

    if (!BeginBridgedInput(shareInput, elevated)) return false;
    using StartDrag_t = HRESULT(__cdecl*)(void*, POINT);
    auto startDrag = reinterpret_cast<StartDrag_t>(
        (*reinterpret_cast<void***>(dragInterface))[kTabletViewManagerStartDragSlot]);
    const HRESULT hr = startDrag(dragInterface, point);
    bool attached = false;
    const HWND dragWindow = EndBridgedInput(hr, &attached);
    const HWND foregroundAfter = GetForegroundWindow();
    LogDragBridge(L"StartDrag hwnd=%p type=%d at (%ld,%ld) %s shared input=%d -> hr=0x%08X; drag window %p, capture after %p, foreground %p thread %lu",
                  hwnd, type, point.x, point.y,
                  elevated ? L"elevated" : L"shared", attached ? 1 : 0,
                  static_cast<unsigned>(hr), dragWindow, GetCapture(),
                  foregroundAfter,
                  foregroundAfter ? GetWindowThreadProcessId(foregroundAfter, nullptr) : 0);
    if (dragWindow) DropDragReleasedWhileStarting(dragWindow, hwnd, upsAtRequest);
    return dragWindow != nullptr;
}

// TabletModeInputHandler::v_WndProc, shared by identical-code folding with
// DragInputHandler::v_WndProc: the mouse drag follows WM_MOUSEMOVE and drops
// on WM_LBUTTONUP sent to its capture window. Records how each drag ended,
// and how long the window went without a move, for the drag bridge.
using DragInputHandlerWndProc_t = LRESULT(__cdecl*)(void* pThis, HWND hwnd,
                                                    UINT message, WPARAM wParam,
                                                    LPARAM lParam);
DragInputHandlerWndProc_t TabletModeInputHandler_WndProc_Original = nullptr;
struct DragWindowStats {
    HWND window = nullptr;
    unsigned moves = 0;
    ULONGLONG lastMove = 0;
    ULONGLONG longestGap = 0;
    unsigned gapsLogged = 0;
    bool ended = false;
    bool buttonUpSeen = false;
};
DragWindowStats g_dragWindowStats;  // View manager thread only.

LRESULT __cdecl TabletModeInputHandler_WndProc_Hook(void* pThis, HWND hwnd,
                                                    UINT message, WPARAM wParam,
                                                    LPARAM lParam) {
    ActiveHookGuard hookGuard;
    if (message == WM_MOUSEMOVE || message == WM_LBUTTONUP ||
        message == WM_CAPTURECHANGED) {
        DragWindowStats& stats = g_dragWindowStats;
        if (stats.window != hwnd) {
            stats = DragWindowStats{};
            stats.window = hwnd;
        }
        const ULONGLONG now = GetTickCount64();
        if (message == WM_LBUTTONUP && stats.buttonUpSeen) {
            // The real button-up and the bridge's fallback can both arrive;
            // the drag has dropped on the first.
            LogDragBridge(L"drag window %p: second button-up ignored", hwnd);
            return 0;
        }
        if (message == WM_LBUTTONUP) stats.buttonUpSeen = true;
        if (message == WM_MOUSEMOVE && !stats.ended) {
            if (stats.moves) {
                const ULONGLONG gap = now - stats.lastMove;
                if (gap > stats.longestGap) stats.longestGap = gap;
                if (gap >= 150 && stats.gapsLogged < 10) {
                    ++stats.gapsLogged;
                    LogDragBridge(L"drag window %p: no mouse move for %I64u ms before move %u",
                                  hwnd, gap, stats.moves + 1);
                }
            }
            ++stats.moves;
            stats.lastMove = now;
        } else if (message != WM_MOUSEMOVE && !stats.ended) {
            stats.ended = true;
            g_dragWindowFinished.store(hwnd, std::memory_order_release);
            // The bridge's drag is over too. The mouse hook clears it at the
            // button-up it sees, but it sees none while an elevated app is in
            // front, and every later drag of that app was refused (TM25).
            HWND expected = hwnd;
            g_bridgeDragWindow.compare_exchange_strong(expected, nullptr,
                                                       std::memory_order_acq_rel);
            LogDragBridge(L"drag window %p %s at (%d,%d) after %u moves, longest gap %I64u ms, bridged=%d, forwarded moves so far %lu",
                          hwnd,
                          message == WM_LBUTTONUP ? L"got the button-up"
                                                  : L"lost capture",
                          static_cast<int>(static_cast<short>(LOWORD(lParam))),
                          static_cast<int>(static_cast<short>(HIWORD(lParam))),
                          stats.moves, stats.longestGap,
                          g_lastBridgedDragWindow.load() == hwnd ? 1 : 0,
                          g_forwardedDragMoves.load());
        }
    }
    return TabletModeInputHandler_WndProc_Original(pThis, hwnd, message, wParam,
                                                   lParam);
}

// Diagnostics for the wait cursor. twinui.dll and twinui.pcshell.dll each
// carry SHProcessMessagesUntilEventsEx, which their synchronous waits
// (COperationWaiter::Wait, WaitForCompletion on IAsyncAction and
// IAsyncOperation) pump messages through; it is the only code in either DLL
// that sets IDC_WAIT, which it does over the waiting thread's windows. Long
// waits are logged with the shell frames that called them.
using ShellWait_t = DWORD(__cdecl*)(HWND hwnd, HANDLE* handles, DWORD count,
                                    DWORD timeout, DWORD wakeMask, DWORD flags);
ShellWait_t Pcshell_SHProcessMessagesUntilEventsEx_Original = nullptr;
ShellWait_t Twinui_SHProcessMessagesUntilEventsEx_Original = nullptr;
std::atomic<unsigned long> g_longShellWaits{0};
constexpr ULONGLONG kLongShellWaitMs = 30;

void LogLongShellWait(PCWSTR module, ULONGLONG elapsed, DWORD count,
                      DWORD timeout) {
    const auto n = g_longShellWaits.fetch_add(1, std::memory_order_relaxed) + 1;
    if (n > 200 && !g_verbose.load(std::memory_order_relaxed)) return;
    void* frames[10] = {};
    const USHORT captured =
        RtlCaptureStackBackTrace(1, ARRAYSIZE(frames), frames, nullptr);
    HMODULE pcshell = GetModuleHandleW(L"twinui.pcshell.dll");
    HMODULE twinui = GetModuleHandleW(L"twinui.dll");
    wchar_t stack[400] = L"";
    size_t used = 0;
    for (USHORT i = 0; i < captured && used + 32 < ARRAYSIZE(stack); ++i) {
        const void* frame = frames[i];
        int written = 0;
        if (AddressInModule(pcshell, frame)) {
            written = swprintf_s(stack + used, ARRAYSIZE(stack) - used, L" P+%I64X",
                                 static_cast<unsigned long long>(
                                     static_cast<const BYTE*>(frame) -
                                     reinterpret_cast<const BYTE*>(pcshell)));
        } else if (AddressInModule(twinui, frame)) {
            written = swprintf_s(stack + used, ARRAYSIZE(stack) - used, L" T+%I64X",
                                 static_cast<unsigned long long>(
                                     static_cast<const BYTE*>(frame) -
                                     reinterpret_cast<const BYTE*>(twinui)));
        } else {
            written = swprintf_s(stack + used, ARRAYSIZE(stack) - used, L" %p", frame);
        }
        if (written <= 0) break;
        used += static_cast<size_t>(written);
    }
    Wh_Log(L"[tablet-wait] %s SHProcessMessagesUntilEventsEx waited %I64u ms (handles %lu, timeout %lu) tid=%lu stack:%s",
           module, elapsed, count, timeout, GetCurrentThreadId(), stack);
}

DWORD __cdecl Pcshell_SHProcessMessagesUntilEventsEx_Hook(
    HWND hwnd, HANDLE* handles, DWORD count, DWORD timeout, DWORD wakeMask,
    DWORD flags) {
    ActiveHookGuard hookGuard;
    const ULONGLONG start = GetTickCount64();
    const DWORD result = Pcshell_SHProcessMessagesUntilEventsEx_Original(
        hwnd, handles, count, timeout, wakeMask, flags);
    const ULONGLONG elapsed = GetTickCount64() - start;
    if (elapsed >= kLongShellWaitMs) {
        LogLongShellWait(L"twinui.pcshell", elapsed, count, timeout);
    }
    return result;
}

DWORD __cdecl Twinui_SHProcessMessagesUntilEventsEx_Hook(
    HWND hwnd, HANDLE* handles, DWORD count, DWORD timeout, DWORD wakeMask,
    DWORD flags) {
    ActiveHookGuard hookGuard;
    const ULONGLONG start = GetTickCount64();
    const DWORD result = Twinui_SHProcessMessagesUntilEventsEx_Original(
        hwnd, handles, count, timeout, wakeMask, flags);
    const ULONGLONG elapsed = GetTickCount64() - start;
    if (elapsed >= kLongShellWaitMs) {
        LogLongShellWait(L"twinui", elapsed, count, timeout);
    }
    return result;
}


// Runs on the view manager's thread. Returns whether a drag or a resize
// started.
bool StartTabletDragOnViewManagerThread(HWND hwnd, int type, bool shareInput,
                                        bool elevated) {
    void* primary = g_tabletViewManager.load();
    if (!primary || !IsTabletViewManagerObject(primary) || !IsWindow(hwnd)) {
        LogDragBridge(L"no view manager or window for hwnd=%p type=%d", hwnd, type);
        return false;
    }

    if (IsTabletMoveType(type)) {
        return StartTabletMoveDrag(primary, hwnd, type, shareInput, elevated);
    }

    IServiceProvider* serviceProvider = nullptr;
    HRESULT hr = CoCreateInstance(kClsidImmersiveShell, nullptr, CLSCTX_LOCAL_SERVER,
                                  kIidServiceProvider,
                                  reinterpret_cast<void**>(&serviceProvider));
    IUnknown* collection = nullptr;
    if (SUCCEEDED(hr)) {
        hr = serviceProvider->QueryService(kIidApplicationViewCollection,
                                           kIidApplicationViewCollection,
                                           reinterpret_cast<void**>(&collection));
        serviceProvider->Release();
    }
    if (FAILED(hr) || !collection) {
        LogDragBridge(L"IApplicationViewCollection unavailable hr=0x%08X",
                      static_cast<unsigned>(hr));
        return false;
    }

    using GetViewForHwnd_t =
        HRESULT(STDMETHODCALLTYPE*)(IUnknown*, HWND, IUnknown**);
    auto getViewForHwnd = reinterpret_cast<GetViewForHwnd_t>(
        (*reinterpret_cast<void***>(collection))[kApplicationViewCollectionGetViewForHwndSlot]);
    IUnknown* view = nullptr;
    hr = getViewForHwnd(collection, hwnd, &view);
    collection->Release();
    if (FAILED(hr) || !view) {
        LogDragBridge(L"no application view for hwnd=%p hr=0x%08X", hwnd,
                      static_cast<unsigned>(hr));
        return false;
    }

    void* moveSizeInterface =
        static_cast<BYTE*>(primary) + g_pcshellLayout.moveSizeInterface;
    using MoveSizeAttempted_t = HRESULT(__cdecl*)(void*, void*, int);
    auto moveSizeAttempted = reinterpret_cast<MoveSizeAttempted_t>(
        (*reinterpret_cast<void***>(moveSizeInterface))[kTabletViewManagerMoveSizeSlot]);
    if (!IsTabletResizeType(type)) {
        hr = moveSizeAttempted(moveSizeInterface, view, type);
        LogDragBridge(L"MoveSizeAttempted hwnd=%p view=%p type=%d -> hr=0x%08X", hwnd,
                      view, type, static_cast<unsigned>(hr));
        view->Release();
        return false;
    }

    // A side border. MoveSizeAttempted shows the resize view at the cursor
    // (ShowAppResizeView, which refuses a border with no app beside it), and
    // that view takes the input with its own handler, as on 22631, where the
    // kernel's hand-off starts it.
    const int button = GetSystemMetrics(SM_SWAPBUTTON) ? VK_RBUTTON : VK_LBUTTON;
    if (!elevated && !(GetAsyncKeyState(button) & 0x8000)) {
        LogDragBridge(L"button released before the resize of hwnd=%p started", hwnd);
        view->Release();
        return false;
    }
    if (!BeginBridgedInput(shareInput, elevated)) {
        view->Release();
        return false;
    }
    hr = moveSizeAttempted(moveSizeInterface, view, type);
    bool attached = false;
    const HWND resizeWindow = EndBridgedInput(hr, &attached);
    LogDragBridge(L"resize hwnd=%p view=%p type=%d %s shared input=%d -> MoveSizeAttempted hr=0x%08X; resize window %p, capture after %p",
                  hwnd, view, type, elevated ? L"elevated" : L"shared", attached ? 1 : 0,
                  static_cast<unsigned>(hr), resizeWindow, GetCapture());
    view->Release();
    return resizeWindow != nullptr;
}

std::atomic<int> g_dragBridgeMessageHookInFlight{0};

LRESULT CALLBACK DragBridgeGetMessageProc(int code, WPARAM wParam, LPARAM lParam) {
    struct InFlightGuard {
        InFlightGuard() {
            g_dragBridgeMessageHookInFlight.fetch_add(1, std::memory_order_acq_rel);
        }
        ~InFlightGuard() {
            g_dragBridgeMessageHookInFlight.fetch_sub(1, std::memory_order_acq_rel);
        }
    } inFlightGuard;
    if (code == HC_ACTION && wParam == PM_REMOVE && g_dragBridgeMessage) {
        MSG* msg = reinterpret_cast<MSG*>(lParam);
        if (msg && !msg->hwnd && msg->message == g_dragBridgeMessage &&
            (msg->lParam & kRequestShowSnapAssist)) {
            msg->message = WM_NULL;
            RunDeferredSnapAssist(TabletModePositioner_ShowSnapAssist_Original);
        } else if (msg && !msg->hwnd && msg->message == g_dragBridgeMessage) {
            const HWND target = reinterpret_cast<HWND>(msg->wParam);
            const int type = static_cast<int>(msg->lParam & kDragRequestTypeMask);
            const bool fromRelay = (msg->lParam & kDragRequestFromRelay) != 0;
            const bool elevated = (msg->lParam & kDragRequestElevated) != 0;
            msg->message = WM_NULL;
            const bool started =
                StartTabletDragOnViewManagerThread(target, type, !elevated, elevated);
            if (fromRelay) {
                if (HWND catcher = g_dragCatcherWindow.load()) {
                    PostMessageW(catcher, kDragCatcherHide, started ? 1 : 0, 0);
                }
            }
        }
    }
    return CallNextHookEx(nullptr, code, wParam, lParam);
}

HMODULE GetThisModule() {
    HMODULE module = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                           GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCWSTR>(&DragBridgeGetMessageProc),
                       &module);
    return module;
}

// The view manager's methods run on the thread that owns Explorer's
// TabletModeCoverWindow (the gesture traces show the same thread).
DWORD FindTabletViewManagerUiThread() {
    for (HWND cover = FindWindowExW(nullptr, nullptr, L"TabletModeCoverWindow", nullptr);
         cover;
         cover = FindWindowExW(nullptr, cover, L"TabletModeCoverWindow", nullptr)) {
        DWORD pid = 0;
        const DWORD thread = GetWindowThreadProcessId(cover, &pid);
        if (pid == GetCurrentProcessId() && thread) return thread;
    }
    return g_tabletViewManagerThread.load();
}

bool EnsureViewManagerThreadHook() {
    const DWORD thread = FindTabletViewManagerUiThread();
    if (!thread) return false;
    if (g_dragBridgeMessageHook && g_dragBridgeMessageHookThread == thread) return true;
    if (g_dragBridgeMessageHook) {
        UnhookWindowsHookEx(g_dragBridgeMessageHook);
        g_dragBridgeMessageHook = nullptr;
    }
    g_dragBridgeMessageHook = SetWindowsHookExW(WH_GETMESSAGE, DragBridgeGetMessageProc,
                                                GetThisModule(), thread);
    g_dragBridgeMessageHookThread = g_dragBridgeMessageHook ? thread : 0;
    if (!g_dragBridgeMessageHook) {
        LogDragBridge(L"SetWindowsHookEx(WH_GETMESSAGE, thread %lu) failed: %lu", thread,
                      GetLastError());
    }
    return g_dragBridgeMessageHook != nullptr;
}

// Windows 10's map from the hit-test area that started the drag to
// MOVE_SIZE_TYPE. Bottom edges map to types MoveSizeAttempted ignores.
int MoveSizeTypeFromHitTest(LRESULT hit) {
    switch (hit) {
        case HTCAPTION: return 2;
        case HTLEFT: return 3;
        case HTRIGHT: return 4;
        case HTTOP: return 5;
        case HTTOPLEFT: return 6;
        case HTTOPRIGHT: return 7;
        default: return 0;
    }
}

// ---------------------------------------------------------------------------
// Title-bar and top-border drags through the kernel's own hand-off.
//
// The mod marks the windows Tablet Mode arranges, so 26200's win32k
// intercepts their move/size in xxxSysCommand (DelegateMoveSizeToShell) for
// every app, elevated ones included, and the dwm.exe half relays it here.
// Windows 10's win32k then forced the mouse capture to the shell; 26200's
// only drops the app's capture and posts it a button-up, while the button is
// still held. A window of Explorer's own, invisible and under the cursor,
// takes the next mouse move instead: win32k's CanForceForeground lets a
// process that received the last input take the foreground
// (TestLastWokenThread checks the process), so StartDrag's input handler can
// take the foreground and capture without sharing the app's input. That is
// what elevated apps need: integrity levels stop Explorer's mouse hook from
// seeing their input and stop it attaching to their threads, but not this.
// ---------------------------------------------------------------------------
constexpr UINT_PTR kDragCatcherTimer = 1;
constexpr UINT_PTR kDragCatcherPollTimer = 2;
constexpr wchar_t kDragCatcherClass[] = L"WindhawkTabletModeDragCatcher";
// The drag's picture (ImmersiveDragVisual) is in this band (ZBID_IMMERSIVE_
// EDGY, as are the shell's edge listeners) and is hit-tested, so the catcher
// goes there too, above it.
constexpr DWORD kDragCatcherBand = 7;

UINT g_moveSizeRelayMessage = 0;
UINT g_moveSizeRelayHello = 0;
HWND g_moveSizeRelayWindow = nullptr;  // Bridge thread.
std::atomic<DWORD> g_dwmRelayPid{0};

struct DragCatcher {
    bool armed = false;
    bool requested = false;
    bool elevated = false;
    bool dragStarted = false;
    HWND target = nullptr;
    HWND dragWindow = nullptr;
    int type = 0;
    POINT press{};
    POINT lastForwarded{};
    ULONGLONG armedTick = 0;
    ULONGLONG requestedTick = 0;
    ULONGLONG lastMoveTick = 0;
};
DragCatcher g_dragCatcher;  // Bridge thread only.

DWORD TokenIntegrity(HANDLE token) {
    BYTE buffer[sizeof(TOKEN_MANDATORY_LABEL) + SECURITY_MAX_SID_SIZE] = {};
    DWORD length = 0;
    if (!GetTokenInformation(token, TokenIntegrityLevel, buffer, sizeof(buffer), &length)) {
        return 0;
    }
    auto* label = reinterpret_cast<TOKEN_MANDATORY_LABEL*>(buffer);
    const UCHAR count = *GetSidSubAuthorityCount(label->Label.Sid);
    return count ? *GetSidSubAuthority(label->Label.Sid, count - 1) : 0;
}

// Whether the window's process runs at a higher integrity level than
// Explorer (an elevated app). If its token can't be read, it is treated as
// one.
bool IsHigherIntegrityWindow(HWND hwnd) {
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (!pid) return false;
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process) return true;
    bool higher = true;
    HANDLE token = nullptr;
    HANDLE ownToken = nullptr;
    if (OpenProcessToken(process, TOKEN_QUERY, &token) &&
        OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &ownToken)) {
        const DWORD theirs = TokenIntegrity(token);
        const DWORD ours = TokenIntegrity(ownToken);
        higher = theirs == 0 || ours == 0 || theirs > ours;
    }
    if (ownToken) CloseHandle(ownToken);
    if (token) CloseHandle(token);
    CloseHandle(process);
    return higher;
}

// Windows 10's MoveSizeTypeFromArrangementMessage: win32k's move/size type
// (WMSZ_LEFT..WMSZ_BOTTOMRIGHT = 1..8, 9 = move) to MOVE_SIZE_TYPE.
int TabletTypeFromWin32kMoveSize(UINT type) {
    if (type == 9) return 2;
    if (type >= 1 && type <= 8) return static_cast<int>(type) + 2;
    return 0;
}

int PrimaryMouseButton() {
    return GetSystemMetrics(SM_SWAPBUTTON) ? VK_RBUTTON : VK_LBUTTON;
}

// dwm.exe's marker (kMoveSizeRelayPresenceName). Access denied also means it
// exists: it belongs to dwm.exe's account.
bool DwmRelayMarkerPresent() {
    HANDLE marker = OpenMutexW(SYNCHRONIZE, FALSE, kMoveSizeRelayPresenceName);
    if (marker) {
        CloseHandle(marker);
        return true;
    }
    return GetLastError() == ERROR_ACCESS_DENIED;
}

// Whether a dwm.exe relays the kernel's hand-off. Without it the mouse hook
// path below starts the drags, for apps it can reach.
bool DwmRelayAlive() {
    if (!g_relayMoveSizeThroughDwm.load(std::memory_order_relaxed)) return false;
    DWORD pid = g_dwmRelayPid.load();
    if (pid) {
        HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, pid);
        if (!process) {
            if (GetLastError() == ERROR_ACCESS_DENIED) return true;
            g_dwmRelayPid.compare_exchange_strong(pid, 0);
        } else {
            const bool alive = WaitForSingleObject(process, 0) == WAIT_TIMEOUT;
            CloseHandle(process);
            if (alive) return true;
            g_dwmRelayPid.compare_exchange_strong(pid, 0);
        }
    }
    // A dwm.exe that began relaying before this Explorer's relay window
    // existed (a mod reload, an Explorer restart) sends its hello only with
    // its next hand-off. Until then the mouse hook path started drags of its
    // own, also in Windows Terminal's text (see EvaluateBridgePress).
    return DwmRelayMarkerPresent();
}

void HideDragCatcher(const wchar_t* reason) {
    HWND catcher = g_dragCatcherWindow.load();
    DragCatcher& state = g_dragCatcher;
    if (!state.armed) return;
    if (catcher) {
        KillTimer(catcher, kDragCatcherTimer);
        KillTimer(catcher, kDragCatcherPollTimer);
        ShowWindow(catcher, SW_HIDE);
    }
    LogDragBridge(L"drag catcher for hwnd=%p put away (%s) after %I64u ms", state.target,
                  reason, GetTickCount64() - state.armedTick);
    state = DragCatcher{};
}

void ArmDragCatcher(HWND target, int type, POINT press, bool elevated) {
    HWND catcher = g_dragCatcherWindow.load();
    if (!catcher) return;
    POINT cursor{};
    GetCursorPos(&cursor);
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    if (!GetMonitorInfoW(MonitorFromPoint(cursor, MONITOR_DEFAULTTONEAREST), &info)) {
        return;
    }
    DragCatcher& state = g_dragCatcher;
    state = DragCatcher{};
    state.armed = true;
    state.elevated = elevated;
    state.target = target;
    state.type = type;
    state.press = press;
    state.armedTick = GetTickCount64();
    // One pixel short of the monitor, so nothing takes it for a full-screen
    // window.
    const RECT& rect = info.rcMonitor;
    SetWindowPos(catcher, HWND_TOPMOST, rect.left, rect.top, rect.right - rect.left,
                 rect.bottom - rect.top - 1, SWP_NOACTIVATE | SWP_SHOWWINDOW);
    SetTimer(catcher, kDragCatcherTimer, 30, nullptr);
    LogDragBridge(L"drag catcher armed for %s hwnd=%p type=%d pressed at (%ld,%ld), cursor (%ld,%ld)",
                  elevated ? L"elevated" : L"normal", target, type, press.x, press.y,
                  cursor.x, cursor.y);
}

// Asks the view manager's thread to start the armed catcher's drag or resize.
void RequestCatcherDrag(POINT screen) {
    DragCatcher& state = g_dragCatcher;
    if (!g_dragBridgeMessage || !EnsureViewManagerThreadHook()) {
        HideDragCatcher(L"view manager thread unavailable");
        return;
    }
    state.requested = true;
    state.requestedTick = GetTickCount64();
    g_dragRequestButtonUps.store(g_dragButtonUps.load());
    // The catcher stays up, and keeps getting the moves, until the drag has
    // the capture; for an elevated app, until the button goes up.
    PostThreadMessageW(g_dragBridgeMessageHookThread, g_dragBridgeMessage,
                       reinterpret_cast<WPARAM>(state.target),
                       state.type | kDragRequestFromRelay |
                           (state.elevated ? kDragRequestElevated : 0));
    LogDragBridge(L"relayed %s from %s hwnd=%p type=%d at (%ld,%ld) sent to thread %lu",
                  IsTabletResizeType(state.type) ? L"resize" : L"drag",
                  state.elevated ? L"elevated" : L"normal", state.target, state.type,
                  screen.x, screen.y, g_dragBridgeMessageHookThread);
}

void OnRelayedMoveSizeIntercept(HWND hwnd, UINT win32kType, POINT point) {
    static std::atomic<unsigned long> relayed{0};
    const auto n = relayed.fetch_add(1, std::memory_order_relaxed) + 1;
    const int type = TabletTypeFromWin32kMoveSize(win32kType);
    HWND root = hwnd ? GetAncestor(hwnd, GA_ROOT) : nullptr;
    const bool ready = g_relayMoveSizeThroughDwm.load(std::memory_order_relaxed) &&
                       g_compatActive.load(std::memory_order_acquire) &&
                       g_tabletModeHandlesMoveSize.load(std::memory_order_relaxed) &&
                       g_tabletViewManager.load() != nullptr;
    if (n <= 40 || g_verbose.load(std::memory_order_relaxed)) {
        LogDragBridge(L"kernel move/size hand-off #%lu from dwm.exe: hwnd=%p type=%u (%d) at (%ld,%ld) ready=%d",
                      n, hwnd, win32kType, type, point.x, point.y, ready ? 1 : 0);
    }
    if (!ready || !root || !IsTabletArrangedWindow(root)) return;
    // A drag whose window has ended or gone is over, whether or not the mouse
    // hook saw its button-up.
    if (HWND dragWindow = g_bridgeDragWindow.load(std::memory_order_acquire)) {
        if (!IsWindow(dragWindow) ||
            g_dragWindowFinished.load(std::memory_order_acquire) == dragWindow) {
            g_bridgeDragWindow.compare_exchange_strong(dragWindow, nullptr,
                                                       std::memory_order_acq_rel);
        }
    }
    // The mouse hook path may already have asked for this press's drag (before
    // dwm.exe first announced itself); both run on this thread.
    if (g_dragBridgePress.started || g_dragCatcher.armed ||
        g_bridgeDragWindow.load(std::memory_order_acquire)) {
        LogDragBridge(L"hand-off for hwnd=%p ignored: a drag is in progress (press %d, catcher %d, drag window %p)",
                      root, g_dragBridgePress.started ? 1 : 0, g_dragCatcher.armed ? 1 : 0,
                      g_bridgeDragWindow.load(std::memory_order_acquire));
        return;
    }
    const bool resize = IsTabletResizeType(type);
    if (!IsTabletMoveType(type) && !resize) {
        // The bottom border and corners: MoveSizeAttempted ignores them.
        return;
    }
    // USER hides the async button state from Explorer while an elevated app
    // is in front; for those the catcher reads it from its mouse messages.
    const bool elevated = IsHigherIntegrityWindow(root);
    if (!elevated && !(GetAsyncKeyState(PrimaryMouseButton()) & 0x8000)) return;
    g_dragBridgePress = DragBridgePress{};
    ArmDragCatcher(root, type, point, elevated);
    // A side border shows the resize view at the press, as 22631's shell does
    // when the kernel hands the size over; a drag waits for the cursor to move.
    if (resize && g_dragCatcher.armed) RequestCatcherDrag(point);
}

// The drag of an elevated app goes without the foreground and so without an
// effective capture; the catcher, under the cursor, hands it every move and
// the release (a second button-up is ignored by the window procedure hook).
void ForwardToElevatedDrag(UINT message, POINT screen) {
    DragCatcher& state = g_dragCatcher;
    HWND dragWindow = state.dragWindow;
    if (!dragWindow) return;
    if (message == WM_MOUSEMOVE) {
        if (screen.x == state.lastForwarded.x && screen.y == state.lastForwarded.y) return;
        state.lastForwarded = screen;
    }
    PostMessageW(dragWindow, message, message == WM_MOUSEMOVE ? MK_LBUTTON : 0,
                 MAKELPARAM(screen.x, screen.y));
}

void OnDragCatcherMouse(UINT message, WPARAM keys) {
    DragCatcher& state = g_dragCatcher;
    if (!state.armed) return;
    const DWORD position = GetMessagePos();
    const POINT screen{static_cast<short>(LOWORD(position)),
                       static_cast<short>(HIWORD(position))};
    const WPARAM buttonFlag = GetSystemMetrics(SM_SWAPBUTTON) ? MK_RBUTTON : MK_LBUTTON;
    if (message != WM_MOUSEMOVE || !(keys & buttonFlag)) {
        NoteDragButtonUp(screen);
        if (state.elevated && state.dragStarted) {
            ForwardToElevatedDrag(WM_LBUTTONUP, screen);
        } else if (state.requested &&
                   !g_keepDragAfterQuickRelease.load(std::memory_order_relaxed)) {
            // Released after the view manager's thread checked for a release
            // (DropDragReleasedWhileStarting) but before the catcher heard
            // that the drag started: its window takes the release here.
            if (HWND dragWindow = g_bridgeDragWindow.load()) {
                const POINT point = ClipToCursorArea(screen);
                PostMessageW(dragWindow, WM_LBUTTONUP, 0, MAKELPARAM(point.x, point.y));
                LogDragBridge(L"button went up as the drag of hwnd=%p started; dropped it at (%ld,%ld)",
                              state.target, point.x, point.y);
            }
        }
        HideDragCatcher(L"button released");
        return;
    }
    if ((static_cast<ULONG_PTR>(GetMessageExtraInfo()) & kPenOrTouchSignatureMask) ==
        kPenOrTouchSignature) {
        HideDragCatcher(L"pen or touch");
        return;
    }
    if (state.requested) {
        if (state.elevated && state.dragStarted) {
            state.lastMoveTick = GetTickCount64();
            ForwardToElevatedDrag(WM_MOUSEMOVE, screen);
        }
        return;
    }
    if (abs(screen.x - state.press.x) <= GetSystemMetrics(SM_CXDRAG) &&
        abs(screen.y - state.press.y) <= GetSystemMetrics(SM_CYDRAG)) {
        return;
    }
    RequestCatcherDrag(screen);
}

LRESULT CALLBACK DragCatcherWndProc(HWND hwnd, UINT message, WPARAM wParam,
                                    LPARAM lParam) {
    switch (message) {
        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;
        case WM_SETCURSOR:
            SetCursor(LoadCursorW(nullptr, IDC_ARROW));
            return TRUE;
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
            ValidateRect(hwnd, nullptr);
            return 0;
        case WM_MOUSEMOVE:
        case WM_LBUTTONUP:
        case WM_RBUTTONUP:
        case WM_LBUTTONDOWN:
        case WM_RBUTTONDOWN:
        case WM_MBUTTONDOWN:
            OnDragCatcherMouse(message, wParam);
            return 0;
        case WM_CANCELMODE:
            HideDragCatcher(L"cancelled");
            return 0;
        case WM_TIMER:
            if (wParam == kDragCatcherPollTimer) {
                // An elevated app's drag: whatever covers the catcher (the
                // drag's own picture), the drag gets the cursor's moves.
                DragCatcher& state = g_dragCatcher;
                if (!state.armed || !state.dragStarted) {
                    KillTimer(hwnd, kDragCatcherPollTimer);
                } else if (!IsWindow(state.dragWindow) ||
                           g_dragWindowFinished.load() == state.dragWindow) {
                    HideDragCatcher(L"drag finished");
                } else if (GetTickCount64() - state.lastMoveTick >= 12) {
                    POINT cursor{};
                    if (GetCursorPos(&cursor)) ForwardToElevatedDrag(WM_MOUSEMOVE, cursor);
                }
                return 0;
            }
            if (wParam == kDragCatcherTimer) {
                const DragCatcher& state = g_dragCatcher;
                const ULONGLONG now = GetTickCount64();
                if (!state.armed) {
                    KillTimer(hwnd, kDragCatcherTimer);
                } else if (state.dragStarted &&
                           (!IsWindow(state.dragWindow) ||
                            g_dragWindowFinished.load() == state.dragWindow)) {
                    HideDragCatcher(L"drag finished");
                } else if (!state.elevated &&
                           !(GetAsyncKeyState(PrimaryMouseButton()) & 0x8000)) {
                    // (Hidden from Explorer while an elevated app is in front;
                    // those catchers learn of the release from their messages.)
                    HideDragCatcher(L"button released");
                } else if (state.dragStarted ? now - state.requestedTick > 60000
                           : state.requested ? now - state.requestedTick > 1500
                                             : now - state.armedTick > 4000) {
                    HideDragCatcher(L"timed out");
                }
            }
            return 0;
        default:
            if (message == kDragCatcherHide) {
                DragCatcher& state = g_dragCatcher;
                if (wParam && state.armed && state.elevated) {
                    // Stays under the cursor, above the drag's picture, and
                    // routes the drag's input.
                    state.dragStarted = true;
                    state.dragWindow = g_lastBridgedDragWindow.load();
                    state.lastMoveTick = GetTickCount64();
                    GetCursorPos(&state.lastForwarded);
                    SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0,
                                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
                    SetTimer(hwnd, kDragCatcherPollTimer, 10, nullptr);
                    LogDragBridge(L"drag of elevated hwnd=%p started (drag window %p); the catcher routes its input",
                                  state.target, state.dragWindow);
                } else {
                    HideDragCatcher(wParam ? L"drag started" : L"drag not started");
                }
                return 0;
            }
            break;
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

LRESULT CALLBACK MoveSizeRelayWndProc(HWND hwnd, UINT message, WPARAM wParam,
                                      LPARAM lParam) {
    if (g_moveSizeRelayHello && message == g_moveSizeRelayHello) {
        const DWORD pid = static_cast<DWORD>(wParam);
        if (g_dwmRelayPid.exchange(pid) != pid) {
            LogDragBridge(pid ? L"dwm.exe %lu relays the kernel's move/size hand-off"
                              : L"dwm.exe stopped relaying the kernel's move/size hand-off",
                          pid);
        }
        return 0;
    }
    if (g_moveSizeRelayMessage && message == g_moveSizeRelayMessage) {
        UINT type = 0;
        POINT point{};
        UnpackMoveSizeIntercept(lParam, &type, &point);
        OnRelayedMoveSizeIntercept(reinterpret_cast<HWND>(wParam), type, point);
        return 0;
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

// Bridge thread.
void CreateMoveSizeRelayWindows() {
    if (!g_relayMoveSizeThroughDwm.load(std::memory_order_relaxed)) return;
    g_moveSizeRelayMessage = RegisterWindowMessageW(kMoveSizeRelayMessageName);
    g_moveSizeRelayHello = RegisterWindowMessageW(kMoveSizeRelayHelloName);
    HINSTANCE instance = GetThisModule();

    WNDCLASSEXW relayClass{};
    relayClass.cbSize = sizeof(relayClass);
    relayClass.lpfnWndProc = MoveSizeRelayWndProc;
    relayClass.hInstance = instance;
    relayClass.lpszClassName = kMoveSizeRelayWindowClass;
    RegisterClassExW(&relayClass);
    g_moveSizeRelayWindow = CreateWindowExW(0, kMoveSizeRelayWindowClass, nullptr, 0, 0, 0,
                                            0, 0, HWND_MESSAGE, nullptr, instance, nullptr);

    // The same kind of window as the shell's own edge listeners: no
    // redirection bitmap, so it shows nothing, but it is hit-tested; and in
    // their band, as the shell creates them (CreateWindowInBand).
    WNDCLASSEXW catcherClass{};
    catcherClass.cbSize = sizeof(catcherClass);
    catcherClass.lpfnWndProc = DragCatcherWndProc;
    catcherClass.hInstance = instance;
    catcherClass.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    catcherClass.lpszClassName = kDragCatcherClass;
    RegisterClassExW(&catcherClass);
    constexpr DWORD exStyle =
        WS_EX_NOACTIVATE | WS_EX_NOREDIRECTIONBITMAP | WS_EX_TOOLWINDOW | WS_EX_TOPMOST;
    using CreateWindowInBand_t =
        HWND(WINAPI*)(DWORD, LPCWSTR, LPCWSTR, DWORD, int, int, int, int, HWND, HMENU,
                      HINSTANCE, LPVOID, DWORD);
    auto createWindowInBand = reinterpret_cast<CreateWindowInBand_t>(
        GetProcAddress(GetModuleHandleW(L"user32.dll"), "CreateWindowInBand"));
    HWND catcher = nullptr;
    DWORD bandError = 0;
    if (createWindowInBand) {
        catcher = createWindowInBand(exStyle, kDragCatcherClass, nullptr, WS_POPUP, 0, 0, 0,
                                     0, nullptr, nullptr, instance, nullptr,
                                     kDragCatcherBand);
        if (!catcher) bandError = GetLastError();
    }
    const bool banded = catcher != nullptr;
    if (!catcher) {
        catcher = CreateWindowExW(exStyle, kDragCatcherClass, nullptr, WS_POPUP, 0, 0, 0, 0,
                                  nullptr, nullptr, instance, nullptr);
    }
    g_dragCatcherWindow.store(catcher);

    // Messages from dwm.exe come from a higher integrity level, which UIPI
    // allows; nothing else needs letting through.
    Wh_Log(L"[tablet-dragbridge] move/size relay window %p, drag catcher %p (%s); dwm.exe relay %s",
           g_moveSizeRelayWindow, catcher,
           banded ? L"edge band" : (bandError ? L"topmost; band refused" : L"topmost"),
           DwmRelayMarkerPresent() ? L"running" : L"not running yet");
    if (bandError) {
        Wh_Log(L"[tablet-dragbridge] CreateWindowInBand(%lu) failed: %lu", kDragCatcherBand,
               bandError);
    }
}

void DestroyMoveSizeRelayWindows() {
    if (HWND catcher = g_dragCatcherWindow.exchange(nullptr)) DestroyWindow(catcher);
    if (g_moveSizeRelayWindow) {
        DestroyWindow(g_moveSizeRelayWindow);
        g_moveSizeRelayWindow = nullptr;
    }
    HINSTANCE instance = GetThisModule();
    UnregisterClassW(kDragCatcherClass, instance);
    UnregisterClassW(kMoveSizeRelayWindowClass, instance);
}

void TryStartBridgedDrag() {
    DragBridgePress& press = g_dragBridgePress;
    if (!press.active || !press.evaluated || !press.moved || press.started ||
        !press.type) {
        return;
    }
    press.started = true;
    // The kernel's hand-off, relayed by dwm.exe, starts the drag instead.
    if (DwmRelayAlive()) return;
    if (!EnsureViewManagerThreadHook()) return;
    g_dragRequestButtonUps.store(g_dragButtonUps.load());
    PostThreadMessageW(g_dragBridgeMessageHookThread, g_dragBridgeMessage,
                       reinterpret_cast<WPARAM>(press.root), press.type);
    LogDragBridge(L"drag from hwnd=%p type=%d at (%ld,%ld) sent to thread %lu",
                  press.root, press.type, press.point.x, press.point.y,
                  g_dragBridgeMessageHookThread);
}

void EvaluateBridgePress() {
    DragBridgePress& press = g_dragBridgePress;
    if (!press.active || press.evaluated) return;
    press.evaluated = true;
    if (DwmRelayAlive()) {
        press.active = false;
        return;
    }

    HWND deepest = WindowFromPoint(press.point);
    HWND root = deepest ? GetAncestor(deepest, GA_ROOT) : nullptr;
    if (!root || !IsTabletArrangedWindow(root)) {
        press.active = false;
        return;
    }

    // XAML island apps take mouse input in their content through an input
    // site, without asking the top-level window. Windows Terminal's
    // WindowFromPoint is its top-level window, which answers HTCAPTION for
    // any client point when asked, while the island's own window
    // (Windows.UI.Composition.DesktopWindowContentBridge) answers HTCLIENT.
    // A child window there that answers HTCLIENT means the app's content.
    if (deepest == root) {
        POINT client = press.point;
        ScreenToClient(root, &client);
        HWND child = ChildWindowFromPointEx(root, client, CWP_SKIPINVISIBLE);
        DWORD_PTR result = 0;
        if (child && child != root &&
            SendMessageTimeoutW(child, WM_NCHITTEST, 0,
                                MAKELPARAM(press.point.x, press.point.y),
                                SMTO_NORMAL | SMTO_ABORTIFHUNG, 200, &result) &&
            static_cast<LONG>(result) == HTCLIENT) {
            press.active = false;
            return;
        }
    }

    LRESULT hit = HTNOWHERE;
    for (HWND probe = deepest; probe;) {
        DWORD_PTR result = 0;
        if (!SendMessageTimeoutW(probe, WM_NCHITTEST, 0,
                                 MAKELPARAM(press.point.x, press.point.y),
                                 SMTO_NORMAL | SMTO_ABORTIFHUNG, 200, &result)) {
            break;
        }
        hit = static_cast<LRESULT>(static_cast<LONG>(result));
        if (hit != HTTRANSPARENT || probe == root) break;
        probe = GetAncestor(probe, GA_PARENT);
    }

    press.root = root;
    press.type = MoveSizeTypeFromHitTest(hit);
    if (!press.type) {
        press.active = false;
        return;
    }
    TryStartBridgedDrag();
}

// A low-level mouse hook sees where a move would take the cursor before USER
// clips it: pushing against the bottom of a 1080-pixel screen reports y=1080
// and beyond. The cursor itself, and every mouse message Windows 10 delivered
// to the shell's drag, stays on a monitor and inside the cursor clip, so a
// forwarded move is clipped the same way. (A move past the bottom used to
// send the drag picture back up, while the real release still closed the
// app.)
POINT ClipToCursorArea(POINT point) {
    RECT clip{};
    if (GetClipCursor(&clip) && !IsRectEmpty(&clip)) {
        point.x = std::clamp(point.x, clip.left, clip.right - 1);
        point.y = std::clamp(point.y, clip.top, clip.bottom - 1);
    }
    MONITORINFO monitor{};
    monitor.cbSize = sizeof(monitor);
    if (GetMonitorInfoW(MonitorFromPoint(point, MONITOR_DEFAULTTONEAREST),
                        &monitor)) {
        point.x = std::clamp(point.x, monitor.rcMonitor.left,
                             monitor.rcMonitor.right - 1);
        point.y = std::clamp(point.y, monitor.rcMonitor.top,
                             monitor.rcMonitor.bottom - 1);
    }
    return point;
}

// ---------------------------------------------------------------------------
// The top-edge strip over UWP apps. Since 0.5.0 the top-edge listeners
// (edges 2 and 8) get Windows 10's empty rectangle, so a click on a desktop
// app's caption buttons at the top pixel rows reaches the app (TM18). On 26200
// that strip is also the only way the shell's title-bar invoker
// (CTitleBarInvoker) gets the mouse. Without it, hovering at the top of a UWP
// app no longer slid its title bar down and a drag from the top no longer
// started Tablet Mode's drag. A full-screen UWP app's own title bar took the
// press instead and moved the window as on the desktop. Windows 10 had no
// strip and fed the invoker some other way, not found yet. So while the
// cursor is at the top of a monitor over a UWP frame (ApplicationFrameWindow),
// that monitor's listeners get back the strip 26200's CEdgeUiInput::Position
// gave them; elsewhere they keep the empty rectangle.
//
// Once the invoker has slid the title bar down, the strip steps aside again:
// a press on it then went to CTitleBarInvoker::v_ContinueDrag with no drag
// started (E_FAIL) and nothing moved, while a press on the title bar itself is
// ApplicationFrame's own drag (CTitleBar::_TryToDragFrameWindow, SC_MOVE),
// which the kernel hands to the shell as for any arranged window, as Windows
// 10's empty listener let it. (A press on the strip before the title bar is
// down starts the shell's own top-edge drag, except over a full-screen UWP
// app, where CEdgeUiManager::MouseDragStart refuses it with E_INVALIDARG.)
// ---------------------------------------------------------------------------
struct TopEdgeStrip {
    HWND listener = nullptr;
    int edge = -1;
    RECT strip{};
};
SRWLOCK g_topEdgeStripLock = SRWLOCK_INIT;
TopEdgeStrip g_topEdgeStrips[8];
std::atomic<size_t> g_topEdgeStripCount{0};  // Written under the lock.
// The monitor whose listeners show their strip, or null.
std::atomic<HMONITOR> g_topStripMonitor{nullptr};
constexpr UINT kDragBridgeTopStrip = WM_APP + 0x45;
bool g_cursorOverTopStrip = false;  // Bridge thread only.
// A UWP title bar the shell has slid down, from CTitleBarInvoker::v_Invoke
// until it is dismissed or the top edge stops observing the mouse.
std::atomic<bool> g_uwpTitleBarShown{false};

// Listener thread (the title-bar invoker runs there): the title bar is down,
// so the strip goes before the press that follows reaches it.
void EmptyTopEdgeStripsNow() {
    TopEdgeStrip strips[ARRAYSIZE(g_topEdgeStrips)];
    AcquireSRWLockShared(&g_topEdgeStripLock);
    const size_t count = g_topEdgeStripCount;
    std::copy(g_topEdgeStrips, g_topEdgeStrips + count, strips);
    ReleaseSRWLockShared(&g_topEdgeStripLock);
    g_topStripMonitor.store(nullptr);
    for (size_t i = 0; i < count; ++i) {
        RECT now{};
        if (!IsWindow(strips[i].listener) ||
            !GetWindowRect(strips[i].listener, &now) || IsRectEmpty(&now)) {
            continue;
        }
        SetWindowPos(strips[i].listener, nullptr, 0, 0, 0, 0,
                     SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_NOACTIVATE);
    }
}

void NoteUwpTitleBarShown(bool shown, const wchar_t* from) {
    const bool was = g_uwpTitleBarShown.exchange(shown);
    if (shown && !g_topEdgeDragStrip.load(std::memory_order_relaxed)) {
        EmptyTopEdgeStripsNow();
    }
    if (was != shown) {
        Wh_Log(L"[tablet-edge] UWP title bar %s (%s)%s", shown ? L"shown" : L"gone",
               from, shown ? L"; the top-edge strip steps aside" : L"");
    }
}

// Listener thread (Position and SetVisible run there).
void RememberTopEdgeStrip(HWND listener, int edge, const RECT& strip) {
    AcquireSRWLockExclusive(&g_topEdgeStripLock);
    size_t slot = g_topEdgeStripCount;
    for (size_t i = 0; i < g_topEdgeStripCount; ++i) {
        if (g_topEdgeStrips[i].listener == listener) {
            slot = i;
            break;
        }
    }
    if (slot == g_topEdgeStripCount) {
        if (g_topEdgeStripCount < ARRAYSIZE(g_topEdgeStrips)) {
            ++g_topEdgeStripCount;
        } else {
            slot = 0;  // A destroyed listener's entry, else the first.
            for (size_t i = 0; i < g_topEdgeStripCount; ++i) {
                if (!IsWindow(g_topEdgeStrips[i].listener)) {
                    slot = i;
                    break;
                }
            }
        }
    }
    g_topEdgeStrips[slot] = {listener, edge, strip};
    ReleaseSRWLockExclusive(&g_topEdgeStripLock);
}

bool UwpTopEdgeStripActive() {
    return !g_topEdgeDragStrip.load(std::memory_order_relaxed) &&
           g_compatActive.load(std::memory_order_acquire);
}

// Bridge thread: from its poll, and when the mouse hook sees the cursor reach
// or leave a strip.
void UpdateUwpTopEdgeStrip() {
    if (!UwpTopEdgeStripActive()) {
        g_topStripMonitor.store(nullptr);
        g_uwpTitleBarShown.store(false);
        return;
    }
    // Nothing changes while a button is held: a drag that began on the strip,
    // or anything else the press began, keeps what it started with.
    if (GetAsyncKeyState(PrimaryMouseButton()) & 0x8000) return;

    TopEdgeStrip strips[ARRAYSIZE(g_topEdgeStrips)];
    AcquireSRWLockShared(&g_topEdgeStripLock);
    const size_t count = g_topEdgeStripCount;
    std::copy(g_topEdgeStrips, g_topEdgeStrips + count, strips);
    ReleaseSRWLockShared(&g_topEdgeStripLock);
    if (!count) return;

    POINT cursor{};
    if (!GetCursorPos(&cursor)) return;
    HMONITOR wanted = nullptr;
    // While the title bar is down, presses belong to it.
    for (size_t i = 0; i < count && !wanted && !g_uwpTitleBarShown.load(); ++i) {
        const RECT& strip = strips[i].strip;
        if (!PtInRect(&strip, cursor)) continue;
        // The app just below the strip, in the cursor's column.
        const POINT below{cursor.x, strip.bottom};
        HWND deepest = WindowFromPoint(below);
        HWND root = deepest ? GetAncestor(deepest, GA_ROOT) : nullptr;
        if (IsUwpFrameWindow(root)) {
            wanted = MonitorFromRect(&strip, MONITOR_DEFAULTTONEAREST);
        }
    }

    const HMONITOR previous = g_topStripMonitor.exchange(wanted);
    for (size_t i = 0; i < count; ++i) {
        const TopEdgeStrip& entry = strips[i];
        if (!IsWindow(entry.listener)) continue;
        const bool show =
            wanted &&
            MonitorFromRect(&entry.strip, MONITOR_DEFAULTTONEAREST) == wanted;
        const RECT target = show ? entry.strip : RECT{};
        RECT now{};
        if (GetWindowRect(entry.listener, &now) && EqualRect(&now, &target)) {
            continue;
        }
        SetWindowPos(entry.listener, nullptr, target.left, target.top,
                     target.right - target.left, target.bottom - target.top,
                     SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_NOACTIVATE |
                         SWP_ASYNCWINDOWPOS);
    }
    if (previous != wanted) {
        Wh_Log(L"[tablet-edge] top-edge strip %s at (%ld,%ld)",
               wanted ? L"shown over a UWP app" : L"emptied again", cursor.x,
               cursor.y);
    }
}

// Bridge thread (the mouse hook runs there).
void NoteTopEdgeStripMove(POINT point) {
    if (!UwpTopEdgeStripActive()) return;
    point = ClipToCursorArea(point);
    bool over = false;
    AcquireSRWLockShared(&g_topEdgeStripLock);
    for (size_t i = 0; i < g_topEdgeStripCount && !over; ++i) {
        over = PtInRect(&g_topEdgeStrips[i].strip, point) != FALSE;
    }
    ReleaseSRWLockShared(&g_topEdgeStripLock);
    if (over != g_cursorOverTopStrip) {
        g_cursorOverTopStrip = over;
        PostThreadMessageW(GetCurrentThreadId(), kDragBridgeTopStrip, 0, 0);
    }
}

LRESULT CALLBACK DragBridgeMouseProc(int code, WPARAM wParam, LPARAM lParam) {
    if (code == HC_ACTION) {
        const auto* info = reinterpret_cast<const MSLLHOOKSTRUCT*>(lParam);
        const bool fromPenOrTouch =
            (info->dwExtraInfo & kPenOrTouchSignatureMask) == kPenOrTouchSignature;
        DragBridgePress& press = g_dragBridgePress;
        switch (wParam) {
            case WM_LBUTTONDOWN:
                press = DragBridgePress{};
                g_topEdgeClick = TopEdgeClick{};
                if (!fromPenOrTouch) {
                    press.active = true;
                    press.point = info->pt;
                    g_topEdgeClick.down = true;
                    g_topEdgeClick.downPoint = info->pt;
                    PostThreadMessageW(GetCurrentThreadId(), kDragBridgeEvaluatePress, 0, 0);
                }
                break;
            case WM_MOUSEMOVE:
                if (!fromPenOrTouch) NoteTopEdgeStripMove(info->pt);
                // Windows 10 delivered the dragged window's mouse input to the
                // shell for the whole move. Hand each move to the drag's
                // window too, in case capture does not route it there.
                if (HWND dragWindow =
                        g_bridgeDragWindow.load(std::memory_order_acquire)) {
                    const ULONGLONG now = GetTickCount64();
                    if (now - g_lastForwardedMoveTick >= kForwardedMoveIntervalMs) {
                        g_lastForwardedMoveTick = now;
                        const POINT cursor = ClipToCursorArea(info->pt);
                        if (PostMessageW(dragWindow, WM_MOUSEMOVE, MK_LBUTTON,
                                         MAKELPARAM(cursor.x, cursor.y))) {
                            g_forwardedDragMoves.fetch_add(1, std::memory_order_relaxed);
                        }
                    }
                }
                if (press.active && !press.moved &&
                    (abs(info->pt.x - press.point.x) > GetSystemMetrics(SM_CXDRAG) ||
                     abs(info->pt.y - press.point.y) > GetSystemMetrics(SM_CYDRAG))) {
                    press.moved = true;
                    PostThreadMessageW(GetCurrentThreadId(), kDragBridgeStartDrag, 0, 0);
                }
                break;
            case WM_LBUTTONUP:
                press.active = false;
                // Counted before the drag's window is looked for below (see
                // DropDragReleasedWhileStarting).
                if (!fromPenOrTouch) NoteDragButtonUp(info->pt);
                // The strip waits for the button (see UpdateUwpTopEdgeStrip).
                if (UwpTopEdgeStripActive()) {
                    PostThreadMessageW(GetCurrentThreadId(), kDragBridgeTopStrip, 0, 0);
                }
                if (g_topEdgeClick.down && !fromPenOrTouch) {
                    g_topEdgeClick.up = true;
                    g_topEdgeClick.upPoint = info->pt;
                    PostThreadMessageW(GetCurrentThreadId(), kDragBridgeTopEdgeRelease, 0, 0);
                }
                if (HWND dragWindow = g_bridgeDragWindow.exchange(nullptr)) {
                    g_pendingDragRelease.window = dragWindow;
                    g_pendingDragRelease.point = ClipToCursorArea(info->pt);
                    g_pendingDragRelease.due = GetTickCount64() + kDragReleaseGraceMs;
                }
                break;
        }
    }
    return CallNextHookEx(nullptr, code, wParam, lParam);
}

// Bridge thread. Tablet Mode's top-edge listener (EdgeUiInputTopWndClass, a
// strip 4 px tall across the top of the screen, which forceTopEdgeListener
// keeps shown) covers the caption buttons of a maximized window, so a click
// on the top pixel rows went to the listener and the button did nothing. A
// click that starts and ends on the same caption button under the listener is
// given to that window as the button's command.
bool IsOwnTopEdgeListener(HWND hwnd) {
    if (!hwnd) return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid != GetCurrentProcessId()) return false;
    wchar_t className[64] = L"";
    GetClassNameW(hwnd, className, ARRAYSIZE(className));
    return wcscmp(className, L"EdgeUiInputTopWndClass") == 0;
}

// The app under the strip: the window just below it at the same x (caption
// buttons are taller than the strip).
HWND ArrangedWindowBelowStrip(HWND listener, POINT point) {
    RECT strip{};
    if (!GetWindowRect(listener, &strip)) return nullptr;
    const POINT below{point.x, strip.bottom};
    HWND deepest = WindowFromPoint(below);
    HWND root = deepest ? GetAncestor(deepest, GA_ROOT) : nullptr;
    return root && IsTabletArrangedWindow(root) ? root : nullptr;
}

LRESULT NcHitTestUnder(HWND root, POINT point) {
    HWND deepest = root;
    for (int depth = 0; depth < 16; ++depth) {
        POINT client = point;
        ScreenToClient(deepest, &client);
        HWND child = ChildWindowFromPointEx(
            deepest, client, CWP_SKIPINVISIBLE | CWP_SKIPDISABLED | CWP_SKIPTRANSPARENT);
        if (!child || child == deepest) break;
        deepest = child;
    }
    LRESULT hit = HTNOWHERE;
    for (HWND probe = deepest; probe;) {
        DWORD_PTR result = 0;
        if (!SendMessageTimeoutW(probe, WM_NCHITTEST, 0, MAKELPARAM(point.x, point.y),
                                 SMTO_NORMAL | SMTO_ABORTIFHUNG, 200, &result)) {
            break;
        }
        hit = static_cast<LRESULT>(static_cast<LONG>(result));
        if (hit != HTTRANSPARENT || probe == root) break;
        probe = GetAncestor(probe, GA_PARENT);
    }
    return hit;
}

void DeliverTopEdgeCaptionClick() {
    const TopEdgeClick click = g_topEdgeClick;
    g_topEdgeClick = TopEdgeClick{};
    if (!click.down || !click.up) return;
    if (abs(click.upPoint.x - click.downPoint.x) > GetSystemMetrics(SM_CXDRAG) ||
        abs(click.upPoint.y - click.downPoint.y) > GetSystemMetrics(SM_CYDRAG)) {
        return;
    }
    const HWND listener = WindowFromPoint(click.downPoint);
    if (!IsOwnTopEdgeListener(listener)) return;
    const HWND target = ArrangedWindowBelowStrip(listener, click.downPoint);
    if (!target) {
        LogDragBridge(L"click at (%ld,%ld) on the top-edge strip: no arranged window below",
                      click.downPoint.x, click.downPoint.y);
        return;
    }
    const LRESULT hit = NcHitTestUnder(target, click.downPoint);
    if (hit != NcHitTestUnder(target, click.upPoint)) return;
    WPARAM command = 0;
    switch (hit) {
        case HTCLOSE: command = SC_CLOSE; break;
        case HTMINBUTTON: command = SC_MINIMIZE; break;
        case HTMAXBUTTON: command = IsZoomed(target) ? SC_RESTORE : SC_MAXIMIZE; break;
        default: return;
    }
    PostMessageW(target, WM_SYSCOMMAND, command,
                 MAKELPARAM(click.upPoint.x, click.upPoint.y));
    LogDragBridge(L"click on caption button %ld of %p under the top-edge listener; sent WM_SYSCOMMAND 0x%04X",
                  static_cast<long>(hit), target, static_cast<unsigned>(command));
}

// Bridge thread. If the drag's window never saw the button-up, deliver it at
// the point where the button went up, so the drop happens there.
void DeliverPendingDragRelease() {
    PendingDragRelease& pending = g_pendingDragRelease;
    if (!pending.window || GetTickCount64() < pending.due) return;
    const PendingDragRelease release = pending;
    pending = PendingDragRelease{};
    if (!g_dragWindowProcHooked.load(std::memory_order_acquire) ||
        !IsWindow(release.window) ||
        g_dragWindowFinished.load(std::memory_order_acquire) == release.window) {
        return;
    }
    PostMessageW(release.window, WM_LBUTTONUP, 0,
                 MAKELPARAM(release.point.x, release.point.y));
    LogDragBridge(L"drag window %p missed the button-up; delivered it at (%ld,%ld)",
                  release.window, release.point.x, release.point.y);
}

// Explorer creates its one TabletModeViewManager right after loading
// twinui.pcshell.dll, before the deferred hooks apply, and keeps it for its
// lifetime; after a mod reload it already exists too. Find it by the vtable
// pointers its constructor stores for its two drag interfaces.
// ReadProcessMemory on this process fails instead of faulting on pages that
// go away during the scan.
DWORD GetPcshellImageSize(HMODULE pcshell) {
    if (!pcshell) return 0;
    auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(pcshell);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE ||
        dos->e_lfanew <= 0 || dos->e_lfanew >= 0x10000000) return 0;
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(
        reinterpret_cast<BYTE*>(pcshell) + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return 0;
    return nt->OptionalHeader.SizeOfImage;
}

void* FindTabletViewManagerInMemory() {
    HMODULE pcshell = GetModuleHandleW(L"twinui.pcshell.dll");
    if (!pcshell) return nullptr;
    const auto base = reinterpret_cast<ULONG_PTR>(pcshell);
    const ULONG_PTR moveSizeVtable = base + g_pcshellLayout.moveSizeVtable;
    const ULONG_PTR dragVtable = base + g_pcshellLayout.dragVtable;
    const SIZE_T moveSizeIndex = g_pcshellLayout.moveSizeInterface / sizeof(ULONG_PTR);
    const SIZE_T dragIndex = g_pcshellLayout.dragInterface / sizeof(ULONG_PTR);
    // The object's first vtable is in the same image's read-only data.
    const ULONG_PTR imageEnd = base + GetPcshellImageSize(pcshell);

    constexpr SIZE_T kChunk = 0x10000;
    const SIZE_T kSpanQwords = std::max(moveSizeIndex, dragIndex) + 1;
    const SIZE_T kStep = kChunk - kSpanQwords * sizeof(ULONG_PTR);
    std::vector<ULONG_PTR> buffer(kChunk / sizeof(ULONG_PTR));

    SYSTEM_INFO info{};
    GetSystemInfo(&info);
    BYTE* address = static_cast<BYTE*>(info.lpMinimumApplicationAddress);
    BYTE* const limit = static_cast<BYTE*>(info.lpMaximumApplicationAddress);
    void* found = nullptr;
    unsigned matches = 0;
    SIZE_T scanned = 0;
    MEMORY_BASIC_INFORMATION mbi{};
    while (address < limit && VirtualQuery(address, &mbi, sizeof(mbi)) == sizeof(mbi)) {
        BYTE* const regionEnd = static_cast<BYTE*>(mbi.BaseAddress) + mbi.RegionSize;
        if (mbi.State == MEM_COMMIT && mbi.Type == MEM_PRIVATE &&
            mbi.Protect == PAGE_READWRITE) {
            for (BYTE* chunk = static_cast<BYTE*>(mbi.BaseAddress); chunk < regionEnd;
                 chunk += kStep) {
                const SIZE_T want =
                    std::min<SIZE_T>(kChunk, static_cast<SIZE_T>(regionEnd - chunk));
                SIZE_T read = 0;
                if (!ReadProcessMemory(GetCurrentProcess(), chunk, buffer.data(), want,
                                       &read)) {
                    continue;
                }
                scanned += read;
                const SIZE_T qwords = read / sizeof(ULONG_PTR);
                for (SIZE_T i = 0; i + kSpanQwords <= qwords &&
                                   i * sizeof(ULONG_PTR) < kStep;
                     ++i) {
                    if (buffer[i + moveSizeIndex] == moveSizeVtable &&
                        buffer[i + dragIndex] == dragVtable && buffer[i] > base &&
                        buffer[i] < imageEnd) {
                        found = chunk + i * sizeof(ULONG_PTR);
                        ++matches;
                    }
                }
            }
        }
        address = regionEnd;
    }
    Wh_Log(L"[tablet-dragbridge] memory scan: %u match(es) in %Iu MB", matches,
           scanned >> 20);
    return matches == 1 ? found : nullptr;
}

// ---------------------------------------------------------------------------
// Task View's virtual desktop bar.
//
// Windows 10 and 11 both merge every window onto the current desktop in
// Tablet Mode and suspend desktop changes. Windows 10's Task View showed no
// desktops there: XamlAllUpViewHost::CreateFrameForMonitor passed null for the
// controller's IVirtualDesktopDataSource and IVirtualDesktopController when
// TabletModeHelpers::IsTabletMode. Windows 11's Task View
// (WindowsInternal.ComposableShell.Experiences.Switcher.dll, no public
// symbols) loads its desktop bar only while virtual desktops are enabled
// (ShouldLoadVirtualDesktopBar, set at RVA 0x5D494) and asks once per process,
// into a function-local static, whether they are (RVA 0x18EB40: the
// licensing policy Shell-VirtualDesktop-Enabled, as on editions without
// virtual desktops). While Tablet Mode is on the mod answers no, and keeps
// the cached answer in step with the mode; the real answer is put back when
// Tablet Mode ends or the mod unloads. (The RVAs are 10.0.26100.5074's; the
// mod finds both places in the code, by the policy's name.)
// ---------------------------------------------------------------------------
constexpr wchar_t kSwitcherModule[] =
    L"WindowsInternal.ComposableShell.Experiences.Switcher.dll";

// [switcher-resolver begin] (the offline check compiles this part by itself)
struct SwitcherCode {  // RVAs
    uintptr_t desktopsEnabled = 0;
    uintptr_t cache = 0;  // the function-local static, a bool
    uintptr_t guard = 0;  // and its MSVC initialization guard, an int
};

// Finds the licensing check by the policy's name, and the one place that keeps
// its answer: cmp [guard],-1 / jne / call check / mov [cache],al and lea
// rcx,[guard] in either order. 23H2 asks every time and keeps nothing (cache
// and guard 0). Returns false for anything else.
bool FindSwitcherCode(const CodeImage& image, SwitcherCode* result) {
    static constexpr wchar_t kPolicy[] = L"Shell-VirtualDesktop-Enabled";
    std::vector<uintptr_t> names;
    for (WORD s = 0; s < image.sectionCount; ++s) {
        const IMAGE_SECTION_HEADER& section = image.sections[s];
        if (section.Characteristics & (IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_MEM_WRITE)) continue;
        const DWORD size = SectionSize(image, section);
        const BYTE* bytes = image.base + section.VirtualAddress;
        for (DWORD i = 0; i + sizeof(kPolicy) <= size; i += sizeof(wchar_t)) {
            if (bytes[i] == 'S' && std::memcmp(bytes + i, kPolicy, sizeof(kPolicy)) == 0) {
                names.push_back(section.VirtualAddress + i);
            }
        }
    }
    if (names.empty()) return false;

    // The one function that takes the policy name's address.
    uintptr_t check = 0;
    for (WORD s = 0; s < image.sectionCount; ++s) {
        const IMAGE_SECTION_HEADER& section = image.sections[s];
        if (!(section.Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
        const DWORD size = SectionSize(image, section);
        const BYTE* bytes = image.base + section.VirtualAddress;
        for (DWORD i = 0; i + 7 <= size; ++i) {
            // lea reg,[rip+name]
            if ((bytes[i] & 0xFB) != 0x48 || bytes[i + 1] != 0x8D ||
                (bytes[i + 2] & 0xC7) != 0x05) {
                continue;
            }
            const uintptr_t rva = section.VirtualAddress + i;
            const uintptr_t target = rva + 7 + ReadCodeLong(bytes + i + 3);
            if (std::find(names.begin(), names.end(), target) == names.end()) continue;
            const RUNTIME_FUNCTION* function = FunctionAtRva(image, rva);
            if (!function || (check && check != function->BeginAddress)) return false;
            check = function->BeginAddress;
        }
    }
    if (!check) return false;

    size_t calls = 0;
    size_t kept = 0;
    *result = {check, 0, 0};
    for (WORD s = 0; s < image.sectionCount; ++s) {
        const IMAGE_SECTION_HEADER& section = image.sections[s];
        if (!(section.Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
        const DWORD size = SectionSize(image, section);
        const BYTE* bytes = image.base + section.VirtualAddress;
        for (DWORD i = 9; i + 0x20 <= size; ++i) {
            const uintptr_t rva = section.VirtualAddress + i;
            if (bytes[i] != 0xE8 || rva + 5 + ReadCodeLong(bytes + i + 1) != check) continue;
            ++calls;
            const BYTE* before = bytes + i - 9;  // cmp [guard],-1 / jne
            const BYTE* after = bytes + i + 5;
            const bool guarded = before[0] == 0x83 && before[1] == 0x3D &&
                                 before[6] == 0xFF && before[7] == 0x75;
            // mov [cache],al / lea rcx,[guard], or the other way round
            const BYTE* store = nullptr;
            const BYTE* lea = nullptr;
            if (after[0] == 0x88 && after[1] == 0x05) {
                store = after;
                lea = after + 6;
            } else if (after[7] == 0x88 && after[8] == 0x05) {
                lea = after;
                store = after + 7;
            }
            if (guarded && store && lea[0] == 0x48 && lea[1] == 0x8D && lea[2] == 0x0D) {
                const uintptr_t storeRva = rva + 5 + (store - after);
                const uintptr_t leaRva = rva + 5 + (lea - after);
                const uintptr_t guard = rva - 2 + ReadCodeLong(before + 2);
                const uintptr_t cache = storeRva + 6 + ReadCodeLong(store + 2);
                if (guard != leaRva + 7 + ReadCodeLong(lea + 3) || guard + 4 > image.size ||
                    cache >= image.size) {
                    return false;
                }
                ++kept;
                result->cache = cache;
                result->guard = guard;
                continue;
            }
            // An answer kept some other way is not one the mod could change.
            for (int j = 0; j < 0x1A; ++j) {
                if (after[j] == 0x88 && after[j + 1] == 0x05) return false;
            }
        }
    }
    return calls && kept <= 1 && (kept == 0 || calls == kept);
}
// [switcher-resolver end]

using SwitcherDesktopsEnabled_t = bool(__cdecl*)();
SwitcherDesktopsEnabled_t Switcher_DesktopsEnabled_Original = nullptr;
std::atomic<int> g_switcherRealDesktopsEnabled{-1};  // -1: not known yet
volatile bool* g_switcherDesktopsEnabledCache = nullptr;
volatile LONG* g_switcherDesktopsEnabledGuard = nullptr;
std::atomic<bool> g_switcherHooked{false};

bool __cdecl Switcher_DesktopsEnabled_Hook() {
    ActiveHookGuard hookGuard;
    const bool real = Switcher_DesktopsEnabled_Original();
    g_switcherRealDesktopsEnabled.store(real ? 1 : 0);
    const bool tablet = g_compatActive.load(std::memory_order_acquire);
    Wh_Log(L"[tablet-taskview] Task View asked whether virtual desktops are enabled: %d%s",
           real ? 1 : 0, real && tablet ? L", answered 0 (Tablet Mode)" : L"");
    return real && !tablet;
}

// Bridge thread. Once Task View has asked (its static's guard is set), keeps
// the cached answer at "no desktops" while Tablet Mode is on.
void SyncTaskViewDesktopBar(bool restoreReal) {
    if (!g_switcherHooked.load() || !g_switcherDesktopsEnabledCache ||
        !g_switcherDesktopsEnabledGuard) {
        return;
    }
    // MSVC thread-safe statics: 0 not initialised, -1 being initialised.
    const LONG guard = *g_switcherDesktopsEnabledGuard;
    if (guard == 0 || guard == -1) return;
    int real = g_switcherRealDesktopsEnabled.load();
    if (real < 0) {
        // Task View asked before the hook was in place: the cache holds the
        // real answer, untouched so far.
        real = *g_switcherDesktopsEnabledCache ? 1 : 0;
        g_switcherRealDesktopsEnabled.store(real);
    }
    const bool want = real && (restoreReal || !g_compatActive.load(std::memory_order_acquire));
    if (*g_switcherDesktopsEnabledCache != want) {
        *g_switcherDesktopsEnabledCache = want;
        Wh_Log(L"[tablet-taskview] Task View's desktop bar %s",
               want ? L"back (virtual desktops enabled)" : L"hidden for Tablet Mode, as in Windows 10");
    }
}

// Bridge thread. True once there is nothing more to do (hooked, or not this
// build); false while Task View's DLL is not loaded yet.
bool InstallTaskViewDesktopBarHook() {
    if (!g_hideTaskViewDesktopBar.load()) return true;
    HMODULE switcher = GetModuleHandleW(kSwitcherModule);
    if (!switcher) return false;
    auto* base = reinterpret_cast<BYTE*>(switcher);
    auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(base);
    const IMAGE_NT_HEADERS* nt =
        (dos->e_magic == IMAGE_DOS_SIGNATURE && dos->e_lfanew > 0 &&
         dos->e_lfanew <= 0x100000)
            ? reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew)
            : nullptr;
    CodeImage image;
    SwitcherCode code;
    if (!nt || nt->Signature != IMAGE_NT_SIGNATURE ||
        !OpenCodeImage(nt, base, &image) || !FindSwitcherCode(image, &code)) {
        Wh_Log(L"[tablet-taskview] Task View's desktops check was not found on this build; its desktop bar stays");
        return true;
    }
    g_switcherDesktopsEnabledCache =
        code.cache ? reinterpret_cast<volatile bool*>(base + code.cache) : nullptr;
    g_switcherDesktopsEnabledGuard =
        code.guard ? reinterpret_cast<volatile LONG*>(base + code.guard) : nullptr;
    {
        ScopedPostInitHookLock hookLock;
        if (g_unloading.load(std::memory_order_acquire)) return true;
        if (!Wh_SetFunctionHook(base + code.desktopsEnabled,
                                reinterpret_cast<void*>(&Switcher_DesktopsEnabled_Hook),
                                reinterpret_cast<void**>(&Switcher_DesktopsEnabled_Original))) {
            Wh_Log(L"[tablet-taskview] hooking Task View's desktops check failed");
            return true;
        }
        if (!Wh_ApplyHookOperations()) {
            Wh_RemoveFunctionHook(base + code.desktopsEnabled);
            Wh_Log(L"[tablet-taskview] Wh_ApplyHookOperations failed for Task View's desktops check");
            return true;
        }
    }
    g_switcherHooked.store(true);
    Wh_Log(L"[tablet-taskview] Task View's desktop bar follows Tablet Mode (check %p, cache %p)",
           base + code.desktopsEnabled, base + code.cache);
    SyncTaskViewDesktopBar(false);
    return true;
}

// Bridge thread. Drops a held Snap Assist request.
void DropPendingSnapAssist(const wchar_t* why) {
    if (void* positioner = TakePendingSnapAssist()) {
        reinterpret_cast<IUnknown*>(positioner)->Release();
        Wh_Log(L"[tablet-snap] held Snap Assist dropped (%s)", why);
    }
}

// Bridge thread. Posts the held ShowSnapAssist to the view manager's thread
// once it is due and no button is held (another drag, the divider); returns
// how long to wait before looking again.
DWORD ServicePendingSnapAssist() {
    AcquireSRWLockExclusive(&g_pendingSnapAssistLock);
    const bool pending = g_pendingSnapAssist && !g_pendingSnapAssistPosted;
    const ULONGLONG due = g_pendingSnapAssistDue;
    ReleaseSRWLockExclusive(&g_pendingSnapAssistLock);
    if (!pending) return INFINITE;
    const ULONGLONG now = GetTickCount64();
    if (now < due) return static_cast<DWORD>(due - now);
    if (GetAsyncKeyState(PrimaryMouseButton()) & 0x8000) return 50;
    if (!g_dragBridgeMessage || !EnsureViewManagerThreadHook()) {
        DropPendingSnapAssist(L"view manager thread unavailable");
        return INFINITE;
    }
    AcquireSRWLockExclusive(&g_pendingSnapAssistLock);
    g_pendingSnapAssistPosted = true;
    ReleaseSRWLockExclusive(&g_pendingSnapAssistLock);
    if (!PostThreadMessageW(g_dragBridgeMessageHookThread, g_dragBridgeMessage, 0,
                            kRequestShowSnapAssist)) {
        DropPendingSnapAssist(L"post failed");
    }
    return INFINITE;
}

DWORD WINAPI TabletDragBridgeThreadProc(void*) {
    while (!g_afterInit.load(std::memory_order_acquire)) {
        if (g_unloading.load(std::memory_order_acquire) ||
            WaitForSingleObject(g_stopEvent, 20) != WAIT_TIMEOUT) {
            return 0;
        }
    }
    if (g_unloading.load(std::memory_order_acquire)) return 0;

    // Only the shell's Explorer on the validated build has the view manager.
    for (;;) {
        if (WaitForSingleObject(g_stopEvent, 250) != WAIT_TIMEOUT) return 0;
        if (ShellInitializationLooksReady()) break;
        if (GetShellWindow() && !CurrentProcessOwnsShell(false)) return 0;
    }
    if (!WaitForPcshellLayout() || !DragBridgeLayoutKnown()) {
        Wh_Log(L"[tablet-dragbridge] not needed or not known on this build (%lu; layout read %d); bridge off",
               OsBuild(), g_pcshellLayoutRead.load() ? 1 : 0);
        // Task View's desktop bar does not depend on the bridge.
        bool hooked = false;
        while (WaitForSingleObject(g_stopEvent, 1000) == WAIT_TIMEOUT) {
            if (!hooked) hooked = InstallTaskViewDesktopBarHook();
            SyncTaskViewDesktopBar(false);
        }
        SyncTaskViewDesktopBar(true);
        return 0;
    }

    g_dragBridgeMessage = RegisterWindowMessageW(L"WindhawkTabletModeDragBridge");
    MSG msg;
    PeekMessageW(&msg, nullptr, WM_USER, WM_USER, PM_NOREMOVE);  // Create the queue.
    CreateMoveSizeRelayWindows();

    HHOOK mouseHook = nullptr;
    bool missingViewManagerLogged = false;
    ULONGLONG nextScanTick = 0;
    for (;;) {
        // The UWP top-edge strip is also polled, for when the mouse hook is
        // not installed yet (it waits for the view manager).
        DWORD timeout = UwpTopEdgeStripActive() && g_topEdgeStripCount ? 50 : 200;
        if (g_pendingDragRelease.window) {
            const ULONGLONG now = GetTickCount64();
            const ULONGLONG due = g_pendingDragRelease.due;
            timeout = due > now ? static_cast<DWORD>(std::min<ULONGLONG>(timeout, due - now))
                                : 0;
        }
        timeout = std::min(timeout, ServicePendingSnapAssist());
        const HANDLE stopEvent = g_stopEvent.load(std::memory_order_acquire);
        if (!stopEvent) break;
        const DWORD wait = MsgWaitForMultipleObjects(1, &stopEvent, FALSE, timeout,
                                                     QS_ALLINPUT);
        if (wait == WAIT_OBJECT_0 || wait == WAIT_FAILED) break;

        const bool want =
            g_compatActive.load(std::memory_order_acquire) &&
            g_tabletModeHandlesMoveSize.load(std::memory_order_relaxed) &&
            g_tabletViewManager.load() != nullptr;
        if (want && !mouseHook) {
            mouseHook = SetWindowsHookExW(WH_MOUSE_LL, DragBridgeMouseProc,
                                          GetThisModule(), 0);
            Wh_Log(L"[tablet-dragbridge] mouse hook %s (%lu)",
                   mouseHook ? L"installed" : L"failed", mouseHook ? 0 : GetLastError());
        } else if (!want && mouseHook) {
            UnhookWindowsHookEx(mouseHook);
            mouseHook = nullptr;
            g_dragBridgePress = DragBridgePress{};
            g_bridgeDragWindow.store(nullptr, std::memory_order_release);
            g_pendingDragRelease = PendingDragRelease{};
            Wh_Log(L"[tablet-dragbridge] mouse hook removed");
        }
        SyncTaskViewDesktopBar(false);

        if (!g_tabletViewManager.load() && g_compatActive.load() &&
            g_dragBridgeLifetimeHooked.load() && GetTickCount64() >= nextScanTick) {
            nextScanTick = GetTickCount64() + 60000;
            if (void* found = FindTabletViewManagerInMemory()) {
                NoteTabletViewManager(found, L"memory scan", false);
            } else if (!missingViewManagerLogged) {
                missingViewManagerLogged = true;
                Wh_Log(L"[tablet-dragbridge] TabletModeViewManager not found yet; dragging a split-view divider once also finds it");
            }
        }

        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (!msg.hwnd && msg.message == kDragBridgeEvaluatePress) {
                EvaluateBridgePress();
            } else if (!msg.hwnd && msg.message == kDragBridgeStartDrag) {
                TryStartBridgedDrag();
            } else if (!msg.hwnd && msg.message == kDragBridgeTopEdgeRelease) {
                DeliverTopEdgeCaptionClick();
            } else if (!msg.hwnd && msg.message == kDragBridgeTopStrip) {
                UpdateUwpTopEdgeStrip();
            } else {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
        DeliverPendingDragRelease();
        UpdateUwpTopEdgeStrip();
    }

    if (mouseHook) UnhookWindowsHookEx(mouseHook);
    HideDragCatcher(L"bridge stopping");
    DropPendingSnapAssist(L"bridge stopping");
    DestroyMoveSizeRelayWindows();
    SyncTaskViewDesktopBar(true);  // Put Task View's real answer back.
    if (g_dragBridgeMessageHook) {
        UnhookWindowsHookEx(g_dragBridgeMessageHook);
        g_dragBridgeMessageHook = nullptr;
        for (int i = 0; i < 200 && g_dragBridgeMessageHookInFlight.load(std::memory_order_acquire) > 0; ++i) {
            Sleep(5);
        }
        if (g_dragBridgeMessageHookInFlight.load(std::memory_order_acquire) > 0) {
            HMODULE pinnedModule = nullptr;
            static int s_dragBridgePinAnchor = 0;
            GetModuleHandleExW(
                GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                    GET_MODULE_HANDLE_EX_FLAG_PIN,
                reinterpret_cast<LPCWSTR>(&s_dragBridgePinAnchor),
                &pinnedModule);
            Wh_Log(L"[tablet-dragbridge] message hook still in flight (%d) after drain timeout; pinning module",
                   g_dragBridgeMessageHookInFlight.load(std::memory_order_relaxed));
        }
    }
    return 0;
}

IMAGE_NT_HEADERS* GetImageNtHeaders(HMODULE module) {
    if (!module) return nullptr;

    auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(module);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0 ||
        dos->e_lfanew > 0x100000) {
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

    if (nt->OptionalHeader.NumberOfRvaAndSizes <= IMAGE_DIRECTORY_ENTRY_DEBUG) {
        return false;
    }
    const IMAGE_DATA_DIRECTORY& directory =
        nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_DEBUG];
    if (!directory.VirtualAddress ||
        directory.Size < sizeof(IMAGE_DEBUG_DIRECTORY) ||
        directory.VirtualAddress >= nt->OptionalHeader.SizeOfImage ||
        directory.Size >
            nt->OptionalHeader.SizeOfImage - directory.VirtualAddress) {
        return false;
    }

    auto* records = reinterpret_cast<IMAGE_DEBUG_DIRECTORY*>(
        reinterpret_cast<BYTE*>(module) + directory.VirtualAddress);
    const size_t count = directory.Size / sizeof(IMAGE_DEBUG_DIRECTORY);
    for (size_t i = 0; i < count; ++i) {
        if (records[i].Type != IMAGE_DEBUG_TYPE_CODEVIEW ||
            records[i].SizeOfData < 24 ||
            records[i].AddressOfRawData >= nt->OptionalHeader.SizeOfImage ||
            records[i].SizeOfData >
                nt->OptionalHeader.SizeOfImage - records[i].AddressOfRawData) {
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

const ControllerPrivateLayout* FindControllerPrivateLayout(HMODULE module) {
    IMAGE_NT_HEADERS* nt = GetImageNtHeaders(module);
    if (!nt) return nullptr;

    GUID guid{};
    DWORD age = 0;
    if (!ReadCodeViewIdentity(module, &guid, &age)) return nullptr;

    for (const ControllerPrivateLayout& layout : kControllerLayouts) {
        if (nt->FileHeader.TimeDateStamp == layout.timestamp &&
            nt->OptionalHeader.SizeOfImage == layout.imageSize &&
            IsEqualGUID(guid, layout.pdbGuid) && age == layout.pdbAge &&
            layout.getModeRva < layout.imageSize &&
            layout.setModeRva < layout.imageSize) {
            return &layout;
        }
    }

    return nullptr;
}

ControllerPrivateLayout g_resolvedControllerLayout{};

const ControllerPrivateLayout* ResolveControllerPrivateLayout(HMODULE module) {
    IMAGE_NT_HEADERS* nt = GetImageNtHeaders(module);
    CodeImage image;
    if (!nt || !OpenCodeImage(nt, reinterpret_cast<const BYTE*>(module), &image)) {
        return nullptr;
    }
    const ULONGLONG start = GetTickCount64();
    ControllerCode code{};
    const size_t found = ResolveControllerCode(image, &code);
    Wh_Log(L"[tablet] controller code: %Iu match(es) in %I64u ms; GetMode +0x%I64X, SetMode +0x%I64X, interface +0x%I64X, mode +0x%I64X, availability +0x%I64X",
           found, static_cast<unsigned long long>(GetTickCount64() - start),
           static_cast<unsigned long long>(code.getModeRva),
           static_cast<unsigned long long>(code.setModeRva),
           static_cast<unsigned long long>(code.interfaceOffset),
           static_cast<unsigned long long>(code.modeOffset),
           static_cast<unsigned long long>(code.availabilityOffset));
    if (found != 1) return nullptr;

    ControllerPrivateLayout& layout = g_resolvedControllerLayout;
    layout.timestamp = nt->FileHeader.TimeDateStamp;
    layout.imageSize = nt->OptionalHeader.SizeOfImage;
    ReadCodeViewIdentity(module, &layout.pdbGuid, &layout.pdbAge);
    layout.getModeRva = code.getModeRva;
    layout.setModeRva = code.setModeRva;
    layout.availabilityOffset = code.availabilityOffset - code.interfaceOffset;
    layout.description = L"read from the controller's code";
    // Windows 10's own controller chooses the mode it starts in.
    layout.nativeStartup = OsBuild() >= 22000 &&
                           code.interfaceOffset == kControllerInterfaceOffset &&
                           code.modeOffset == kControllerModeOffset;
    return &layout;
}

// Loads twinui.dll and recognizes its private controller layout. Mode changes
// through the public controller interface work on any image; only the private
// availability write needs a recognized layout.
bool PrepareAndVerifyTwinui() {
    g_twinui = GetModuleHandleW(L"twinui.dll");
    if (!g_twinui) {
        g_twinui = LoadLibraryExW(L"twinui.dll", nullptr,
                                  LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (g_twinui) g_loadedTwinui = true;
    }

    if (!g_twinui) {
        Wh_Log(L"[tablet] couldn't load twinui.dll: %lu", GetLastError());
        return false;
    }

    IMAGE_NT_HEADERS* nt = GetImageNtHeaders(g_twinui);
    if (!nt) return false;

    Wh_Log(L"[tablet] twinui image=%p timestamp=0x%08X size=0x%08X",
           g_twinui, nt->FileHeader.TimeDateStamp,
           nt->OptionalHeader.SizeOfImage);

    g_twinuiIsValidatedBuild =
        nt->FileHeader.TimeDateStamp == kExpectedTwinuiTimestamp &&
        nt->OptionalHeader.SizeOfImage == kExpectedTwinuiSizeOfImage;

    g_controllerLayout = FindControllerPrivateLayout(g_twinui);
    if (!g_controllerLayout) {
        g_controllerLayout = ResolveControllerPrivateLayout(g_twinui);
    }
    if (g_controllerLayout) {
        Wh_Log(L"[tablet] controller layout recognized: %s, availability +0x%I64X",
               g_controllerLayout->description,
               static_cast<unsigned long long>(
                   g_controllerLayout->availabilityOffset));
    } else {
        Wh_Log(L"[tablet] unknown twinui.dll layout; modes still switch through the controller interface, without the private availability write");
    }

    return true;
}

bool IsExecutableImageAddress(const void* address, HMODULE image) {
    IMAGE_NT_HEADERS* nt = GetImageNtHeaders(image);
    if (!nt || !address) return false;

    const uintptr_t base = reinterpret_cast<uintptr_t>(image);
    const uintptr_t value = reinterpret_cast<uintptr_t>(address);
    if (value < base || value - base >= nt->OptionalHeader.SizeOfImage) {
        return false;
    }

    const uintptr_t rva = value - base;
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

// The private byte is touched only when COM returned the in-process controller
// of the recognized image: a marshalled proxy has other memory at that offset.
bool CanReadAndWriteAvailability(ITabletModeController* controller) {
    if (!controller || !g_twinui || !g_controllerLayout) return false;

    IMAGE_NT_HEADERS* nt = GetImageNtHeaders(g_twinui);
    if (!nt) return false;

    void*** object = reinterpret_cast<void***>(controller);
    const uintptr_t base = reinterpret_cast<uintptr_t>(g_twinui);
    const uintptr_t vtable = object ? reinterpret_cast<uintptr_t>(*object) : 0;
    if (!vtable || vtable < base ||
        vtable - base >= nt->OptionalHeader.SizeOfImage ||
        !IsExecutableImageAddress((*object)[3], g_twinui) ||
        !IsExecutableImageAddress((*object)[4], g_twinui) ||
        !IsExecutableImageAddress(
            reinterpret_cast<void*>(base + g_controllerLayout->getModeRva),
            g_twinui) ||
        !IsExecutableImageAddress(
            reinterpret_cast<void*>(base + g_controllerLayout->setModeRva),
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

// Callers check CanReadAndWriteAvailability first.
volatile BYTE* AvailabilityByte(ITabletModeController* controller) {
    return reinterpret_cast<volatile BYTE*>(
        reinterpret_cast<BYTE*>(controller) +
        g_controllerLayout->availabilityOffset);
}

BYTE ReadAvailability(ITabletModeController* controller) {
    return *AvailabilityByte(controller);
}

void WriteAvailability(ITabletModeController* controller, BYTE value) {
    *AvailabilityByte(controller) = value;
    MemoryBarrier();
}

using RtlPublishWnfStateData_t = LONG(NTAPI*)(
    unsigned long long stateName, const void* typeId, const void* buffer,
    ULONG length, const void* explicitScope);

// Only the Explorer that owns the shell publishes, so a folder-window process
// loading or unloading this mod never overwrites the shell's state.
//
// Windows 10's controller also announced every transition system-wide through
// WNF_TMCN_ISTABLETMODE, which UIViewSettings.UserInteractionMode follows, and
// a "UserInteractionMode" settings broadcast that tells running apps to ask
// again. Windows 11's controller still changes mode but publishes neither;
// measured on 26200: with the controller in Tablet Mode the state stayed 0 and
// an app window was told Mouse, and publishing 1 turned that into Touch.
// Without the broadcast for the controller's own initialization, which runs on
// a thread that may already own windows: SendNotifyMessage calls their window
// procedures right away. The controller thread broadcasts once the shell is up.
void PublishTabletModeState(bool active, bool broadcast) {
    Wh_SetIntValue(kPublishedTabletModeValue, active ? 1 : 0);
    if (!g_publishTabletModeSignal.load(std::memory_order_relaxed)) return;

    static const auto publish = reinterpret_cast<RtlPublishWnfStateData_t>(
        GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlPublishWnfStateData"));
    const DWORD value = active ? 1 : 0;
    const LONG status =
        publish ? publish(kWnfTmcnIsTabletMode, nullptr, &value, sizeof(value),
                          nullptr)
                : -1;
    if (!broadcast) {
        Wh_Log(L"[tablet-signal] published WNF_TMCN_ISTABLETMODE=%lu status=0x%08lX (no broadcast yet)",
               value, static_cast<unsigned long>(status));
        return;
    }
    DWORD_PTR broadcastResult = 0;
    const BOOL sent =
        SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0,
                            reinterpret_cast<LPARAM>(L"UserInteractionMode"),
                            SMTO_ABORTIFHUNG, 1000, &broadcastResult) != 0;
    Wh_Log(L"[tablet-signal] published WNF_TMCN_ISTABLETMODE=%lu status=0x%08lX, UserInteractionMode broadcast=%d",
           value, static_cast<unsigned long>(status), sent ? 1 : 0);
}

void PublishTabletMode(bool active) {
    PublishTabletModeState(active, true);
}

// Start's half checks the published mode every 250 ms on Start's UI thread,
// where its WM_TIMER waits behind every other message, so Start followed a
// switch up to half a second after the taskbar (0.51 s measured on 26200).
// Windows 10's shell told Start during the switch itself
// (IStartExperience::ShellModeChanged). Called once SetMode has returned, so
// the shell has finished its part before Start lays itself out again.
void TellStartTheModeChanged() {
    if (HWND window = FindWindowExW(HWND_MESSAGE, nullptr, kStartModeSyncClass, nullptr)) {
        PostMessageW(window, kStartModeSyncNow, 1, 0);
    }
}

void SetCompatActive(bool active, PCWSTR reason);
void RefreshTaskbarLayoutAfterModeTransition(PCWSTR reason);

HRESULT ApplyControllerMode(int targetMode, bool rememberOriginal,
                            bool allowAvailabilityBypass) {
    HRESULT coHr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    bool shouldUninitialize = SUCCEEDED(coHr);
    if (coHr == RPC_E_CHANGED_MODE) coHr = S_OK;
    if (FAILED(coHr)) return coHr;

    ITabletModeController* controller = nullptr;
    HRESULT hr = GetTabletModeController(&controller);
    if (FAILED(hr) || !controller) {
        Wh_Log(L"[tablet] QueryService(ITabletModeController) failed: 0x%08X",
               static_cast<unsigned>(hr));
        if (shouldUninitialize) CoUninitialize();
        return hr;
    }

    int before = -1;
    HRESULT getBeforeHr = controller->GetMode(&before);
    const bool privateAvailability = CanReadAndWriteAvailability(controller);
    BYTE availabilityBefore =
        privateAvailability ? ReadAvailability(controller) : 0xFF;

    Wh_Log(L"[tablet] controller=%p GetMode before: hr=0x%08X mode=%d cachedAvailability=%d",
           controller, static_cast<unsigned>(getBeforeHr), before,
           privateAvailability ? static_cast<int>(availabilityBefore) : -1);

    const int savedBookkeeping =
        SUCCEEDED(getBeforeHr) && rememberOriginal && g_originalMode.load() < 0
            ? Wh_GetIntValue(kModeBookkeepingValue, -1)
            : -1;
    if (savedBookkeeping >= 0) {
        UnpackModeBookkeeping(savedBookkeeping);
        Wh_Log(L"[tablet] an earlier copy of the mod left the mode changed; restoring returns to mode %d (availability %d)",
               g_originalMode.load(), g_originalAvailability.load());
    } else if (SUCCEEDED(getBeforeHr) && rememberOriginal && g_originalMode.load() < 0) {
        g_originalMode = before;
        g_originalAvailability =
            privateAvailability ? static_cast<int>(availabilityBefore) : -1;
    }

    if (FAILED(getBeforeHr)) {
        controller->Release();
        if (shouldUninitialize) CoUninitialize();
        return getBeforeHr;
    }

    if (before == targetMode) {
        SetCompatActive(targetMode == 1,
                        L"controller already in requested mode");
        PublishTabletMode(targetMode == 1);
        Wh_Log(L"[tablet] controller is already in requested mode %d; compatibility layer=%d",
               targetMode, g_compatActive.load() ? 1 : 0);
        controller->Release();
        if (shouldUninitialize) CoUninitialize();
        return S_OK;
    }

    bool availabilityWasPatched = false;
    if (targetMode == 1 && allowAvailabilityBypass && privateAvailability &&
        g_bypassAvailability.load() && availabilityBefore == 0) {
        WriteAvailability(controller, 1);
        availabilityWasPatched = true;
        Wh_Log(L"[tablet] patched cached Tablet Mode availability 0 -> 1 at interface +0x%I64X",
               static_cast<unsigned long long>(
                   g_controllerLayout->availabilityOffset));
    }

    int trigger = g_modeTrigger.load();

    // IMPORTANT: SetMode broadcasts the real shell-mode transition before it
    // returns. CTray and ExplorerPatcher can query Tablet Mode from inside
    // those callbacks. Pre-arm the compatibility layer so the transition is
    // observed consistently instead of letting the shell cache Desktop mode
    // and only notice our hooks after a later taskbar resize.
    const bool compatBefore =
        g_compatActive.load(std::memory_order_acquire);
    if (targetMode == 1) {
        SetCompatActive(true, L"pre-armed for real SetMode transition");
    } else {
        SetCompatActive(false, L"pre-armed for leaving Tablet Mode");
    }
    // StartMenuExperienceHost reads this while it handles the transition.
    PublishTabletMode(targetMode == 1);

    Wh_Log(L"[tablet] calling real SetMode(%d, trigger=%d)", targetMode, trigger);
    hr = controller->SetMode(targetMode, trigger);
    Wh_Log(L"[tablet] SetMode returned 0x%08X", static_cast<unsigned>(hr));

    int after = -1;
    HRESULT getAfterHr = controller->GetMode(&after);
    Wh_Log(L"[tablet] GetMode after: hr=0x%08X mode=%d cachedAvailability=%d",
           static_cast<unsigned>(getAfterHr), after,
           privateAvailability ? static_cast<int>(ReadAvailability(controller))
                               : -1);

    bool succeeded = SUCCEEDED(hr) && SUCCEEDED(getAfterHr) &&
                     after == targetMode;

    if (succeeded) {
        // Already pre-armed before SetMode so the transition callbacks saw the
        // intended state. Keep that state now that the controller confirms it.
        SetCompatActive(targetMode == 1,
                        L"real controller transition confirmed");
        Wh_SetIntValue(kLastModeValue, targetMode);

        if (rememberOriginal && before != targetMode) {
            g_changedMode = true;
            if (availabilityWasPatched) {
                g_leftAvailabilityForced = true;
            }
            SaveModeBookkeeping();
        }

        Wh_Log(L"[tablet] real Tablet Mode transition succeeded; compatibility layer=%d",
               g_compatActive.load() ? 1 : 0);
        TellStartTheModeChanged();
        RefreshTaskbarLayoutAfterModeTransition(
            targetMode == 1 ? L"after entering Tablet Mode"
                            : L"after leaving Tablet Mode");
    } else {
        SetCompatActive(compatBefore,
                        L"real SetMode failed; rolled compatibility state back");
        PublishTabletMode(compatBefore);
        TellStartTheModeChanged();

        if (availabilityWasPatched) {
            WriteAvailability(controller, availabilityBefore);
            Wh_Log(L"[tablet] transition failed; restored cached availability to %u",
                   static_cast<unsigned>(availabilityBefore));
        }
    }

    controller->Release();
    if (shouldUninitialize) CoUninitialize();
    return hr;
}

// Implemented below with the pcshell-dependent hook installers.
bool NeedDeferredPcshellHooks();
bool InstallDeferredPcshellHooksIfReady();

// ---------------------------------------------------------------------------
// Optional, non-native toggles (from the toggle mod): a notification-area icon
// and an item in ExplorerPatcher's taskbar menu. Both only queue a request; the
// controller thread performs every transition.

void NotifyTrayModeChanged() {
    HWND hwnd = g_trayWindow.load(std::memory_order_acquire);
    if (hwnd) PostMessageW(hwnd, kTrayModeChangedMessage, 0, 0);
}

bool QueueToggleRequest() {
    if (!g_toggleEvent ||
        g_togglePending.exchange(true, std::memory_order_acq_rel)) {
        return false;
    }

    if (SetEvent(g_toggleEvent)) {
        NotifyTrayModeChanged();
        return true;
    }

    g_togglePending.store(false, std::memory_order_release);
    NotifyTrayModeChanged();
    Wh_Log(L"[tablet-toggle] couldn't queue a mode change: %lu", GetLastError());
    return false;
}

bool TabletModeShownAsOn() {
    return g_compatActive.load(std::memory_order_acquire);
}

PCWSTR GetCurrentTrayTooltip() {
    if (g_togglePending.load(std::memory_order_acquire)) {
        return L"Tablet mode: switching";
    }
    return TabletModeShownAsOn() ? L"Tablet mode: on" : L"Tablet mode: off";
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

// Renders the Tablet Mode glyph into a small alpha icon in the taskbar's
// foreground tone, dimmed while Tablet Mode is off. Returns null when the font
// or GDI is unavailable; the caller then uses a stock icon.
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
        HGDIOBJ oldBitmap = SelectObject(dc, mask);
        PatBlt(dc, 0, 0, size, size, BLACKNESS);
        SelectObject(dc, color);
        HGDIOBJ oldFont = SelectObject(dc, font);

        // GDI substitutes a missing face silently and would draw another glyph.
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

            // Greyscale antialiasing leaves coverage in the colour channels;
            // turn it into premultiplied alpha in the taskbar's tone.
            const int tone = TaskbarUsesLightTheme() ? 0 : 255;
            const int strength = tabletOn ? 255 : 140;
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
    const bool on = TabletModeShownAsOn();
    HICON& glyph = on ? g_trayGlyphOn : g_trayGlyphOff;
    if (!glyph) glyph = CreateTabletGlyphIcon(on);
    return glyph ? glyph : LoadIconW(nullptr, IDI_APPLICATION);
}

void UpdateTrayIcon() {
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

    // Windows also announces the taskbar (TaskbarCreated) with its icons still
    // there, for example when the display's scale changes, and refuses to add
    // an icon it has. A change to the icon then tells whether it is there.
    bool stillThere = false;
    if (!nid.hIcon || !Shell_NotifyIconW(NIM_ADD, &nid)) {
        const DWORD error = GetLastError();
        stillThere = nid.hIcon && Shell_NotifyIconW(NIM_MODIFY, &nid);
        if (!stillThere) {
            if (++g_trayAddFailures == 1) {
                Wh_Log(L"[tablet-toggle] couldn't add the notification-area icon: %lu; trying again every two seconds for a minute, then once a minute",
                       error);
            }
            return false;
        }
    }

    g_trayAddFailures = 0;
    g_trayIconAdded = true;
    // The callback layout depends on the accepted version; remember it.
    g_trayNotifyVersion = 0;
    nid.uVersion = NOTIFYICON_VERSION_4;
    if (Shell_NotifyIconW(NIM_SETVERSION, &nid)) {
        g_trayNotifyVersion = 4;
    } else {
        nid.uVersion = NOTIFYICON_VERSION;
        if (Shell_NotifyIconW(NIM_SETVERSION, &nid)) g_trayNotifyVersion = 3;
    }
    Wh_Log(L"[tablet-toggle] notification-area icon %s (callback version %d)",
           stillThere ? L"was still there" : L"added", g_trayNotifyVersion);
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

    // The menu loop dispatches more callback messages to this window, and one
    // click can produce several of them, so never nest a second menu.
    if (g_trayMenuOpen) return;
    struct MenuOpenScope {
        MenuOpenScope() { g_trayMenuOpen = true; }
        ~MenuOpenScope() { g_trayMenuOpen = false; }
    } menuOpenScope;

    HMENU menu = CreatePopupMenu();
    if (!menu) return;

    UINT flags = MF_STRING;
    if (TabletModeShownAsOn()) flags |= MF_CHECKED;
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

    if (command == kTabletModeMenuCommand) QueueToggleRequest();
}

LRESULT CALLBACK TabletModeTrayWindowProc(HWND hwnd, UINT message,
                                           WPARAM wParam, LPARAM lParam) {
    if (g_taskbarCreatedMessage && message == g_taskbarCreatedMessage) {
        g_trayIconAdded = false;
        g_trayAddFailures = 0;
        if (AddTrayIcon(hwnd)) {
            KillTimer(hwnd, 1);
        } else {
            SetTimer(hwnd, 1, 2000, nullptr);
        }
        return 0;
    }

    if (message == kTrayModeChangedMessage) {
        UpdateTrayIcon();
        return 0;
    }

    // The menu item's command posted by a script: a switch without the click
    // on the icon, which would close an open Start first.
    if (message == WM_COMMAND &&
        LOWORD(wParam) == static_cast<WORD>(kTabletModeMenuCommand)) {
        QueueToggleRequest();
        return 0;
    }

    if (message == WM_TIMER && wParam == 1) {
        if (AddTrayIcon(hwnd)) {
            KillTimer(hwnd, 1);
        } else if (g_trayAddFailures == 30) {
            SetTimer(hwnd, 1, 60000, nullptr);
        }
        return 0;
    }

    if (message == WM_SETTINGCHANGE && lParam &&
        lstrcmpiW(reinterpret_cast<PCWSTR>(lParam), L"ImmersiveColorSet") ==
            0) {
        // Light/dark taskbar switch: redraw the glyph in the new tone.
        DestroyTrayGlyphIcons();
        UpdateTrayIcon();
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

        // Versions 3 and 4 report activation as NIN_SELECT/NIN_KEYSELECT and
        // a right click as WM_CONTEXTMENU after the raw button messages;
        // reacting to both would open the menu twice.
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

// Waits until this Explorer owns both the shell and the taskbar.
bool WaitForTrayHost() {
    for (int i = 0; i < 1200; ++i) {
        if (WaitForSingleObject(g_stopEvent, 0) != WAIT_TIMEOUT) return false;

        HWND shell = GetShellWindow();
        if (shell) {
            DWORD shellPid = 0;
            GetWindowThreadProcessId(shell, &shellPid);
            if (shellPid != GetCurrentProcessId()) return false;

            HWND tray = FindWindowW(L"Shell_TrayWnd", nullptr);
            DWORD trayPid = 0;
            if (tray) GetWindowThreadProcessId(tray, &trayPid);
            if (trayPid == GetCurrentProcessId()) return true;
        }

        if (WaitForSingleObject(g_stopEvent, 100) != WAIT_TIMEOUT) return false;
    }
    return false;
}

DWORD WINAPI TrayUiThreadProc(void*) {
    if (!WaitForTrayHost()) return 0;

    HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSEXW windowClass{};
    windowClass.cbSize = sizeof(windowClass);
    windowClass.lpfnWndProc = TabletModeTrayWindowProc;
    windowClass.hInstance = instance;
    windowClass.lpszClassName = kTrayWindowClassName;

    if (!RegisterClassExW(&windowClass)) {
        // An instance that did not unload cleanly leaves a class whose window
        // procedure is gone. Replace it; this fails safely if a window of that
        // class still exists.
        if (GetLastError() != ERROR_CLASS_ALREADY_EXISTS ||
            !UnregisterClassW(kTrayWindowClassName, instance) ||
            !RegisterClassExW(&windowClass)) {
            Wh_Log(L"[tablet-toggle] RegisterClassExW for the tray window failed: %lu",
                   GetLastError());
            return 0;
        }
    }

    g_taskbarCreatedMessage = RegisterWindowMessageW(L"TaskbarCreated");
    HWND hwnd = CreateWindowExW(
        WS_EX_TOOLWINDOW, kTrayWindowClassName, L"Tablet mode",
        WS_POPUP, -32000, -32000, 0, 0, nullptr, nullptr, instance, nullptr);
    if (!hwnd) {
        Wh_Log(L"[tablet-toggle] CreateWindowExW for the tray window failed: %lu",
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

bool g_trayThreadTimedOut = false;

void StopTrayUiThread() {
    if (!g_trayThread) return;

    HWND hwnd = g_trayWindow.load(std::memory_order_acquire);
    if (hwnd) {
        PostMessageW(hwnd, WM_CANCELMODE, 0, 0);
        PostMessageW(hwnd, WM_CLOSE, 0, 0);
    }
    const DWORD threadId = GetThreadId(g_trayThread);
    if (threadId) PostThreadMessageW(threadId, WM_QUIT, 0, 0);
    const DWORD waitResult = WaitForSingleObject(g_trayThread, 5000);
    if (waitResult == WAIT_OBJECT_0) {
        CloseHandle(g_trayThread);
        g_trayThread = nullptr;
    } else {
        g_trayThreadTimedOut = true;
        HMODULE pinnedModule = nullptr;
        static int s_trayPinAnchor = 0;
        GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                GET_MODULE_HANDLE_EX_FLAG_PIN,
            reinterpret_cast<LPCWSTR>(&s_trayPinAnchor),
            &pinnedModule);
        Wh_Log(L"[tablet-explorer] trayThread did not exit in time (wait=%lu); pinning module",
               waitResult);
        CloseHandle(g_trayThread);
        g_trayThread = nullptr;
    }
    g_trayWindow.store(nullptr, std::memory_order_release);
}

int ReadControllerMode() {
    HRESULT coHr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const bool shouldUninitialize = SUCCEEDED(coHr);
    if (coHr == RPC_E_CHANGED_MODE) coHr = S_OK;
    if (FAILED(coHr)) return -1;

    int mode = -1;
    ITabletModeController* controller = nullptr;
    if (SUCCEEDED(GetTabletModeController(&controller)) && controller) {
        if (FAILED(controller->GetMode(&mode))) mode = -1;
        controller->Release();
    }

    if (shouldUninitialize) CoUninitialize();
    return mode;
}

// ---------------------------------------------------------------------------
// Windows 10's one-display rule (TabletModeController, 22H2). Tablet Mode was
// available only when GetConnectedMonitorCount() == 1, which counts the
// EnumDisplayDevices entries attached to the desktop that are not mirroring
// drivers (two displays in Extend count as two, Duplicate as one).
// MonitorAdded and DisplaySettingsChange recomputed it, and
// OnTabletModeAvailabiltyUpdated switched to desktop mode when it became
// unavailable (ForceDesktopMode, reason 5, with a toast) and back to Tablet
// Mode when it returned and the last change had been that one. On 26200 both
// notifications are a `return 0` stub. The controller thread polls instead;
// every function here runs on it. The toast is not reproduced.
constexpr DWORD kDisplayPollMs = 750;
// g_leftTabletModeForDisplays and g_displayCountSample are declared with the
// controller's bookkeeping.
int g_displayCountFailed = -1;

int CountDesktopDisplays() {
    int count = 0;
    DISPLAY_DEVICEW device{};
    device.cb = sizeof(device);
    for (DWORD index = 0; EnumDisplayDevicesW(nullptr, index, &device, 0); ++index) {
        if ((device.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP) &&
            !(device.StateFlags & DISPLAY_DEVICE_MIRRORING_DRIVER)) {
            ++count;
        }
        device = DISPLAY_DEVICEW{};
        device.cb = sizeof(device);
    }
    return count;
}

// Windows 10's notification for the rule (TabletModeToast::
// ShowTabletModeAvailabilityToast, 22H2): a ToastText02 toast from the app
// "Windows.System.Continuum" (still registered on Windows 11, named by
// twinui.dll string 12301) with twinui strings 12310 ("You've exited tablet
// mode") and 12311 ("Tablet mode isn't available while your device is
// connected to multiple displays."). Its task removed any earlier one first
// and showed it while the per-user AvailabilityToastCount was 5 or less,
// counting each one; OnTabletModeAvailabiltyUpdated removed it when Tablet
// Mode came back. Windows 11 keeps the strings and the app registration but
// not the code that showed it.
constexpr wchar_t kContinuumAppId[] = L"Windows.System.Continuum";
constexpr wchar_t kContinuumKey[] =
    L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Continuum";
constexpr wchar_t kAvailabilityToastCountValue[] = L"AvailabilityToastCount";
constexpr UINT kExitedTabletModeTitleId = 12310;
constexpr UINT kMultipleDisplaysBodyId = 12311;
constexpr DWORD kMaxAvailabilityToastCount = 5;

namespace toast_abi = ABI::Windows::UI::Notifications;
namespace xml_abi = ABI::Windows::Data::Xml::Dom;

class HStringReference {
public:
    explicit HStringReference(PCWSTR text) {
        if (FAILED(WindowsCreateStringReference(
                text, static_cast<UINT32>(wcslen(text)), &header_, &value_))) {
            value_ = nullptr;
        }
    }
    operator HSTRING() const { return value_; }

private:
    HSTRING_HEADER header_{};
    HSTRING value_ = nullptr;
};

template <typename T>
void ReleaseAndClear(T*& pointer) {
    if (pointer) {
        pointer->Release();
        pointer = nullptr;
    }
}

std::wstring LoadTwinuiString(UINT id) {
    HMODULE twinui = g_twinui ? g_twinui : GetModuleHandleW(L"twinui.dll");
    wchar_t buffer[512];
    const int length = twinui ? LoadStringW(twinui, id, buffer, ARRAYSIZE(buffer)) : 0;
    return length > 0 ? std::wstring(buffer, static_cast<size_t>(length)) : std::wstring();
}

void AppendXmlEscaped(std::wstring& out, const std::wstring& text) {
    for (wchar_t ch : text) {
        switch (ch) {
            case L'&': out += L"&amp;"; break;
            case L'<': out += L"&lt;"; break;
            case L'>': out += L"&gt;"; break;
            case L'"': out += L"&quot;"; break;
            default: out += ch; break;
        }
    }
}

HRESULT GetToastManager(toast_abi::IToastNotificationManagerStatics** manager) {
    return RoGetActivationFactory(
        HStringReference(RuntimeClass_Windows_UI_Notifications_ToastNotificationManager),
        __uuidof(toast_abi::IToastNotificationManagerStatics),
        reinterpret_cast<void**>(manager));
}

void RemoveContinuumToasts() {
    toast_abi::IToastNotificationManagerStatics* manager = nullptr;
    toast_abi::IToastNotificationManagerStatics2* manager2 = nullptr;
    toast_abi::IToastNotificationHistory* history = nullptr;
    if (SUCCEEDED(GetToastManager(&manager)) &&
        SUCCEEDED(manager->QueryInterface(
            __uuidof(toast_abi::IToastNotificationManagerStatics2),
            reinterpret_cast<void**>(&manager2))) &&
        SUCCEEDED(manager2->get_History(&history))) {
        history->ClearWithId(HStringReference(kContinuumAppId));
    }
    ReleaseAndClear(history);
    ReleaseAndClear(manager2);
    ReleaseAndClear(manager);
}

HRESULT ShowContinuumToast(const std::wstring& title, const std::wstring& body) {
    std::wstring xml =
        L"<toast><visual><binding template=\"ToastText02\"><text id=\"1\">";
    AppendXmlEscaped(xml, title);
    xml += L"</text><text id=\"2\">";
    AppendXmlEscaped(xml, body);
    xml += L"</text></binding></visual></toast>";

    IInspectable* instance = nullptr;
    xml_abi::IXmlDocument* document = nullptr;
    xml_abi::IXmlDocumentIO* documentIo = nullptr;
    toast_abi::IToastNotificationFactory* factory = nullptr;
    toast_abi::IToastNotification* notification = nullptr;
    toast_abi::IToastNotificationManagerStatics* manager = nullptr;
    toast_abi::IToastNotifier* notifier = nullptr;

    HRESULT hr = RoActivateInstance(
        HStringReference(RuntimeClass_Windows_Data_Xml_Dom_XmlDocument), &instance);
    if (SUCCEEDED(hr)) {
        hr = instance->QueryInterface(__uuidof(xml_abi::IXmlDocument),
                                      reinterpret_cast<void**>(&document));
    }
    if (SUCCEEDED(hr)) {
        hr = instance->QueryInterface(__uuidof(xml_abi::IXmlDocumentIO),
                                      reinterpret_cast<void**>(&documentIo));
    }
    if (SUCCEEDED(hr)) hr = documentIo->LoadXml(HStringReference(xml.c_str()));
    if (SUCCEEDED(hr)) {
        hr = RoGetActivationFactory(
            HStringReference(RuntimeClass_Windows_UI_Notifications_ToastNotification),
            __uuidof(toast_abi::IToastNotificationFactory),
            reinterpret_cast<void**>(&factory));
    }
    if (SUCCEEDED(hr)) hr = factory->CreateToastNotification(document, &notification);
    if (SUCCEEDED(hr)) hr = GetToastManager(&manager);
    if (SUCCEEDED(hr)) {
        hr = manager->CreateToastNotifierWithId(HStringReference(kContinuumAppId),
                                                &notifier);
    }
    if (SUCCEEDED(hr)) hr = notifier->Show(notification);

    ReleaseAndClear(notifier);
    ReleaseAndClear(manager);
    ReleaseAndClear(notification);
    ReleaseAndClear(factory);
    ReleaseAndClear(documentIo);
    ReleaseAndClear(document);
    ReleaseAndClear(instance);
    return hr;
}

void ShowDisplayRuleToast() {
    const HRESULT coHr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    RemoveContinuumToasts();
    DWORD count = 0;
    DWORD size = sizeof(count);
    if (RegGetValueW(HKEY_CURRENT_USER, kContinuumKey, kAvailabilityToastCountValue,
                     RRF_RT_REG_DWORD, nullptr, &count, &size) != ERROR_SUCCESS) {
        count = 0;
    }
    if (count > kMaxAvailabilityToastCount) {
        Wh_Log(L"[tablet-display] notification already shown %lu times; not shown again, as in Windows 10",
               count);
    } else {
        const std::wstring title = LoadTwinuiString(kExitedTabletModeTitleId);
        const std::wstring body = LoadTwinuiString(kMultipleDisplaysBodyId);
        HRESULT hr = E_FAIL;
        if (!title.empty() && !body.empty()) hr = ShowContinuumToast(title, body);
        if (SUCCEEDED(hr)) {
            const DWORD next = count + 1;
            RegSetKeyValueW(HKEY_CURRENT_USER, kContinuumKey, kAvailabilityToastCountValue,
                            REG_DWORD, &next, sizeof(next));
        }
        Wh_Log(L"[tablet-display] notification \"%s\" -> 0x%08X (shown %lu before)",
               title.c_str(), static_cast<unsigned>(hr), count);
    }
    if (SUCCEEDED(coHr)) CoUninitialize();
}

void RemoveDisplayRuleToast() {
    const HRESULT coHr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    RemoveContinuumToasts();
    if (SUCCEEDED(coHr)) CoUninitialize();
}

// A switch made for the rule keeps the mode remembered for "Use the mode from
// last time", which is the user's choice.
HRESULT ApplyModeKeepingLastMode(int mode) {
    const int last = Wh_GetIntValue(kLastModeValue, -1);
    const HRESULT hr = ApplyControllerMode(mode, true, true);
    if (last == 0 || last == 1) {
        Wh_SetIntValue(kLastModeValue, last);
    } else {
        Wh_DeleteValue(kLastModeValue);
    }
    NotifyTrayModeChanged();
    return hr;
}

void CheckDisplayRule() {
    if (!g_oneDisplayOnly.load(std::memory_order_relaxed)) {
        g_leftTabletModeForDisplays = false;
        return;
    }
    const int count = CountDesktopDisplays();
    // Act on two equal readings, so a display that re-enumerates while it is
    // being connected does not switch twice.
    if (count != g_displayCountSample) {
        g_displayCountSample = count;
        g_displayCountFailed = -1;
        return;
    }
    if (count == g_displayCountFailed) return;

    if (count != 1) {
        if (!TabletModeShownAsOn()) return;
        Wh_Log(L"[tablet-display] %d displays attached to the desktop; leaving Tablet Mode, as Windows 10 did",
               count);
        const HRESULT hr = ApplyModeKeepingLastMode(0);
        if (SUCCEEDED(hr)) {
            g_leftTabletModeForDisplays = true;
            ShowDisplayRuleToast();
        } else {
            g_displayCountFailed = count;
            Wh_Log(L"[tablet-display] leaving Tablet Mode failed: 0x%08X",
                   static_cast<unsigned>(hr));
        }
    } else if (g_leftTabletModeForDisplays) {
        Wh_Log(L"[tablet-display] one display again; returning to Tablet Mode");
        g_leftTabletModeForDisplays = false;
        RemoveDisplayRuleToast();
        const HRESULT hr = ApplyModeKeepingLastMode(1);
        if (FAILED(hr)) {
            g_displayCountFailed = count;
            Wh_Log(L"[tablet-display] returning to Tablet Mode failed: 0x%08X",
                   static_cast<unsigned>(hr));
        }
    }
}

void ProcessToggleRequest() {
    const int target = TabletModeShownAsOn() ? 0 : 1;
    if (target == 1 && g_oneDisplayOnly.load(std::memory_order_relaxed)) {
        const int displays = CountDesktopDisplays();
        if (displays != 1) {
            // Windows 10 made Tablet Mode unavailable with more than one
            // display; its Action Center button could not turn it on.
            Wh_Log(L"[tablet-toggle] Tablet Mode is not available with %d displays (setting \"Leave Tablet Mode while more than one display is connected\")",
                   displays);
            g_togglePending.store(false, std::memory_order_release);
            NotifyTrayModeChanged();
            return;
        }
    }
    // A switch the user asks for replaces one the display rule made.
    g_leftTabletModeForDisplays = false;
    Wh_Log(L"[tablet-toggle] switching to %s",
           target == 1 ? L"Tablet Mode" : L"desktop mode");
    const HRESULT hr = ApplyControllerMode(target, true, true);
    if (FAILED(hr)) {
        Wh_Log(L"[tablet-toggle] the switch failed: 0x%08X",
               static_cast<unsigned>(hr));
    }
    g_togglePending.store(false, std::memory_order_release);
    NotifyTrayModeChanged();
}

// ---------------------------------------------------------------------------
// The startup mode, chosen where Windows 10 chose it.
//
// Windows 10's TabletModeController::RuntimeClassInitialize (19041) set the mode
// Explorer starts in before any shell component existed. The first Explorer of
// a sign-in (CreateShellSessionSubKey created the volatile key
// "TabletModeControllerInitialized" under the session's SessionInfo key) used
// the "When I sign in" preference (GetShellModePreference, value SignInMode),
// gated by the cached availability (+0x2A8); a restarted Explorer kept the mode
// it had (TabletModeHelpers::QueryTabletMode reads WNF_TMCN_ISTABLETMODE). It
// published that mode and returned, and every component read the mode as it
// initialized, so the shell came up in Tablet Mode with no transition.
// Windows 11 (22000-26200) keeps that code but sets desktop mode at every
// sign-in, and PerformDelayedInitialization (ShouldForceDesktopMode) forces
// desktop mode while the availability byte is 0; on 26200 only the constructor
// writes that byte. The mod makes Windows 10's choice at the same point, as the
// original returns, before SubscribeToServices or any listener: the setting
// stands in for SignInMode at a sign-in, and a restart keeps the mode the mod
// last switched to (the published state, also when the signal is off).
using CreateShellSessionSubKey_t = HRESULT(__cdecl*)(PCWSTR subKey,
                                                      DWORD options,
                                                      bool* created,
                                                      HKEY* key);
CreateShellSessionSubKey_t CreateShellSessionSubKey_Original = nullptr;
CreateShellSessionSubKey_t CreateShellSessionSubKeyPublic_Original = nullptr;
using TabletModeController_RuntimeClassInitialize_t =
    HRESULT(__cdecl*)(void* self);
TabletModeController_RuntimeClassInitialize_t
    TabletModeController_RuntimeClassInitialize_Original = nullptr;

thread_local bool t_inControllerInitialize = false;
// 1: the session key was created (a sign-in); 0: it was there (an Explorer
// restart); -1: not asked, which the controller treats as a sign-in (it asks
// only when its WNF query succeeded).
thread_local int t_controllerSessionKeyCreated = -1;

HRESULT CreateShellSessionSubKeyCommon(CreateShellSessionSubKey_t original,
                                       PCWSTR subKey, DWORD options,
                                       bool* created, HKEY* key) {
    const HRESULT hr = original(subKey, options, created, key);
    if (t_inControllerInitialize && SUCCEEDED(hr) && created && subKey &&
        _wcsicmp(subKey, L"TabletModeControllerInitialized") == 0) {
        t_controllerSessionKeyCreated = *created ? 1 : 0;
    }
    return hr;
}

// 26100 and later name it with its C++ signature, 22000-22631 without.
HRESULT __cdecl CreateShellSessionSubKey_Hook(PCWSTR subKey, DWORD options,
                                              bool* created, HKEY* key) {
    ActiveHookGuard hookGuard;
    return CreateShellSessionSubKeyCommon(CreateShellSessionSubKey_Original,
                                          subKey, options, created, key);
}

HRESULT __cdecl CreateShellSessionSubKeyPublic_Hook(PCWSTR subKey,
                                                    DWORD options,
                                                    bool* created, HKEY* key) {
    ActiveHookGuard hookGuard;
    return CreateShellSessionSubKeyCommon(
        CreateShellSessionSubKeyPublic_Original, subKey, options, created, key);
}

// The fields are written directly only on the controller object of a layout
// whose ITabletModeController slots are the known GetMode and SetMode.
bool IsKnownControllerObject(void* self) {
    const ControllerPrivateLayout* layout = g_controllerLayout;
    if (!self || !g_twinui || !layout || !layout->nativeStartup) return false;
    auto* controller = reinterpret_cast<ITabletModeController*>(
        static_cast<BYTE*>(self) + kControllerInterfaceOffset);
    if (!CanReadAndWriteAvailability(controller)) return false;
    void** vtable = *reinterpret_cast<void***>(controller);
    const uintptr_t base = reinterpret_cast<uintptr_t>(g_twinui);
    return reinterpret_cast<uintptr_t>(vtable[3]) == base + layout->getModeRva &&
           reinterpret_cast<uintptr_t>(vtable[4]) == base + layout->setModeRva;
}

void ChooseControllerStartupMode(void* self, int sessionKeyCreated) {
    if (g_nativeStartupMode.load(std::memory_order_acquire) >= 0) return;
    if (!IsKnownControllerObject(self)) {
        Wh_Log(L"[tablet-start] controller %p is not the recognized layout; the mode is switched once the shell is up",
               self);
        return;
    }

    auto* controller = reinterpret_cast<ITabletModeController*>(
        static_cast<BYTE*>(self) + kControllerInterfaceOffset);
    auto* modeField = reinterpret_cast<volatile LONG*>(
        static_cast<BYTE*>(self) + kControllerModeOffset);
    const LONG windowsMode = *modeField;
    if (windowsMode != 0 && windowsMode != 1) {
        Wh_Log(L"[tablet-start] controller %p holds mode %ld; left as it is",
               self, windowsMode);
        return;
    }

    const bool signIn = sessionKeyCreated != 0;
    const int last = Wh_GetIntValue(kLastModeValue, -1);
    const int remembered = (last == 0 || last == 1) ? last : windowsMode;
    int requested = remembered;
    PCWSTR source = L"the mode before Explorer restarted";
    if (signIn) {
        switch (g_startMode.load()) {
            case kStartModeTablet:
                requested = 1;
                source = L"the sign-in setting";
                break;
            case kStartModeDesktop:
                requested = 0;
                source = L"the sign-in setting";
                break;
            default:
                source = L"the mode from last time";
                break;
        }
    }

    int target = requested;
    int displays = -1;
    bool leftForDisplays = false;
    if (target == 1 && g_oneDisplayOnly.load(std::memory_order_relaxed)) {
        displays = CountDesktopDisplays();
        if (displays != 1) {
            target = 0;
            leftForDisplays = true;
        }
    }

    const BYTE availabilityBefore = ReadAvailability(controller);
    if (target == 1 && availabilityBefore == 0 &&
        !g_bypassAvailability.load()) {
        Wh_Log(L"[tablet-start] the controller reports Tablet Mode unavailable and \"Enable the controller's cached Tablet Mode availability\" is off");
        target = 0;
    }

    bool patched = false;
    if (target == 1 && availabilityBefore == 0) {
        WriteAvailability(controller, 1);
        patched = true;
    }
    if (windowsMode != target) {
        *modeField = target;
        MemoryBarrier();
    }

    // Unloading the mod returns to what Windows 11 has without it: desktop
    // mode while the controller reports Tablet Mode unavailable.
    const int withoutMod = availabilityBefore ? static_cast<int>(windowsMode) : 0;
    g_originalMode = withoutMod;
    g_originalAvailability = availabilityBefore;
    g_changedMode = target != withoutMod;
    g_leftAvailabilityForced = patched;
    SaveModeBookkeeping();

    SetCompatActive(target == 1, target == 1
                                     ? L"controller starts in Tablet Mode"
                                     : L"controller starts in desktop mode");
    PublishTabletModeState(target == 1, false);
    if (target == requested) Wh_SetIntValue(kLastModeValue, target);

    g_nativeStartupDisplays = displays;
    g_nativeStartupLeftForDisplays = leftForDisplays;
    g_nativeStartupMode.store(target, std::memory_order_release);

    wchar_t summary[400];
    swprintf_s(summary, ARRAYSIZE(summary),
               L"%s: the controller started in %s at Explorer age %I64u ms (%s: %d; Windows chose %ld; availability %u -> %u%s)",
               signIn ? L"sign-in" : L"Explorer restart",
               target == 1 ? L"Tablet Mode" : L"desktop mode",
               static_cast<unsigned long long>(GetCurrentProcessAgeMs()),
               source, requested, windowsMode,
               static_cast<unsigned>(availabilityBefore),
               static_cast<unsigned>(ReadAvailability(controller)),
               leftForDisplays ? L"; more than one display, as Windows 10 required one"
                               : L"");
    Wh_Log(L"[tablet-start] %s", summary);
    RecordShellStart(summary);
}

HRESULT __cdecl TabletModeController_RuntimeClassInitialize_Hook(void* self) {
    ActiveHookGuard hookGuard;
    t_inControllerInitialize = true;
    t_controllerSessionKeyCreated = -1;
    const HRESULT hr = TabletModeController_RuntimeClassInitialize_Original(self);
    t_inControllerInitialize = false;
    const int sessionKeyCreated = t_controllerSessionKeyCreated;
    Wh_Log(L"[tablet-start] TabletModeController::RuntimeClassInitialize(%p) returned 0x%08X; session key %s (Explorer age %I64u ms)",
           self, static_cast<unsigned>(hr),
           sessionKeyCreated == 1   ? L"created: a sign-in"
           : sessionKeyCreated == 0 ? L"already there: an Explorer restart"
                                    : L"not asked",
           static_cast<unsigned long long>(GetCurrentProcessAgeMs()));
    if (SUCCEEDED(hr)) ChooseControllerStartupMode(self, sessionKeyCreated);
    if (g_nativeStartupMode.load(std::memory_order_acquire) < 0) {
        RecordShellStart(L"the controller initialized, but its startup mode was not chosen (see the log)");
    }
    return hr;
}

// The controller started in `mode` (ChooseControllerStartupMode); nothing
// switches, so the fresh-Explorer delay does not apply. Once the shell is up
// this sends the broadcast the startup choice left out, aligns the
// compatibility layer and lays the taskbar out for the mode.
bool RunStartupTransition(int targetMode);

bool FinishNativeStartup(int mode) {
    g_displayCountSample = g_nativeStartupDisplays.load();
    if (g_nativeStartupLeftForDisplays.load()) g_leftTabletModeForDisplays = true;

    constexpr int kRetries = 12;
    for (int attempt = 1; attempt <= kRetries; ++attempt) {
        if (WaitForSingleObject(g_stopEvent, 0) != WAIT_TIMEOUT) return false;

        if (!CurrentProcessOwnsShell(false)) {
            HWND shell = GetShellWindow();
            DWORD shellPid = 0;
            if (shell) GetWindowThreadProcessId(shell, &shellPid);
            if (shellPid && shellPid != GetCurrentProcessId()) {
                Wh_Log(L"[tablet] this explorer.exe does not own the shell; controller worker stopping");
                return false;
            }
        } else {
            const int current = ReadControllerMode();
            if (current == mode) {
                ApplyControllerMode(mode, false, false);
                if (mode == 1) {
                    RefreshTaskbarLayoutAfterModeTransition(
                        L"after the shell started in Tablet Mode");
                }
                return true;
            }
            if (current == 0 || current == 1) {
                Wh_Log(L"[tablet-start] the controller is in mode %d, not its startup mode %d; switching the usual way",
                       current, mode);
                if (!WaitForMinimumExplorerAge()) return false;
                return RunStartupTransition(mode);
            }
        }

        if (attempt != kRetries &&
            WaitForSingleObject(g_stopEvent, 500) != WAIT_TIMEOUT) {
            return false;
        }
    }

    Wh_Log(L"[tablet] controller worker could not reach the controller after startup");
    return true;
}

bool IsStartupTransientHr(HRESULT hr) {
    return hr == REGDB_E_CLASSNOTREG ||
           hr == CO_E_SERVER_EXEC_FAILURE ||
           hr == RPC_S_SERVER_UNAVAILABLE ||
           hr == HRESULT_FROM_WIN32(RPC_S_SERVER_UNAVAILABLE);
}

// Applies the startup mode. Returns false when the worker should stop (unload
// or another Explorer owns the shell); true otherwise, even after a failed
// transition, so later switch requests are still served.
bool RunStartupTransition(int targetMode) {
    constexpr int kRetries = 12;
    for (int attempt = 1; attempt <= kRetries; ++attempt) {
        if (WaitForSingleObject(g_stopEvent, 0) != WAIT_TIMEOUT) return false;

        if (!CurrentProcessOwnsShell(false)) {
            HWND shell = GetShellWindow();
            if (shell) {
                DWORD shellPid = 0;
                GetWindowThreadProcessId(shell, &shellPid);
                if (shellPid && shellPid != GetCurrentProcessId()) {
                    Wh_Log(L"[tablet] this explorer.exe does not own the shell; controller worker stopping");
                    return false;
                }
            }
        } else {
            // "Use the mode from last time" with no record keeps the current
            // mode and only aligns the compatibility layer with it.
            int target = targetMode;
            if (target < 0) {
                target = ReadControllerMode();
                if (target != 0 && target != 1) target = 0;
            }
            // Windows 10 started in desktop mode while more than one display
            // was connected, and switched to Tablet Mode when one was left.
            bool startedForDisplays = false;
            if (target == 1 && g_oneDisplayOnly.load(std::memory_order_relaxed)) {
                const int displays = CountDesktopDisplays();
                g_displayCountSample = displays;
                if (displays != 1) {
                    Wh_Log(L"[tablet-display] %d displays attached to the desktop at startup; starting in desktop mode, as Windows 10 did",
                           displays);
                    target = 0;
                    startedForDisplays = true;
                    g_leftTabletModeForDisplays = true;
                }
            }

            // A fresh Explorer can receive the Windhawk mod before
            // twinui.pcshell.dll is loaded. Give the serialized post-init
            // worker a short opportunity to queue/apply its pcshell hooks
            // before SetMode(1), so the initial positioner handoff sees the
            // same titlebar/trace hooks as a hot-reload on an existing shell.
            if (NeedDeferredPcshellHooks()) {
                const ULONGLONG pcshellDeadline = GetTickCount64() + 2000;
                while (NeedDeferredPcshellHooks() &&
                       GetTickCount64() < pcshellDeadline) {
                    if (WaitForSingleObject(g_stopEvent, 50) != WAIT_TIMEOUT) {
                        return false;
                    }
                }
                Wh_Log(L"[tablet-pcshell] before SetMode deferredReady=%d pcshellLoaded=%d",
                       NeedDeferredPcshellHooks() ? 0 : 1,
                       GetModuleHandleW(L"twinui.pcshell.dll") ? 1 : 0);
            }

            HRESULT hr = startedForDisplays ? ApplyModeKeepingLastMode(target)
                                            : ApplyControllerMode(target, true, true);
            if (SUCCEEDED(hr)) return true;
            if (!IsStartupTransientHr(hr)) {
                Wh_Log(L"[tablet] SetMode failed with non-transient HRESULT 0x%08X; not retrying",
                       static_cast<unsigned>(hr));
                return true;
            }
        }

        if (attempt != kRetries &&
            WaitForSingleObject(g_stopEvent, 500) != WAIT_TIMEOUT) {
            return false;
        }
    }

    Wh_Log(L"[tablet] controller worker gave up after startup retries");
    return true;
}

// Windhawk applies changed settings by unloading the mod and loading it
// again, which the Explorer half asks for (Wh_ModSettingsChanged). The unload
// left Tablet Mode and the new copy entered it again after its start-up gate,
// so every Save Changes switched the mode twice, about three seconds apart;
// Windows 10 had no such step. A reload for settings now keeps the mode: the
// unloading copy leaves its bookkeeping in the mod's storage instead of
// restoring the mode, and the next copy in the same Explorer takes it over,
// skips the start-up gate (the shell is up) and only re-arms the
// compatibility layer for the mode the controller is in.
constexpr wchar_t kReloadPidValue[] = L"settingsReloadPid";
constexpr wchar_t kReloadTickValue[] = L"settingsReloadTick";
constexpr DWORD kReloadHandoffMaxAgeMs = 60000;
std::atomic<bool> g_settingsReloadPending{false};

// Wh_ModBeforeUninit, after the controller thread has stopped. Returns
// whether the mode was left for the next copy.
bool LeaveModeForSettingsReload() {
    if (!g_controllerBuildSupported || !CurrentProcessOwnsShell(false)) return false;
    const int mode = ReadControllerMode();
    if (mode != 0 && mode != 1) return false;
    SaveModeBookkeeping();
    Wh_SetIntValue(kReloadTickValue, static_cast<int>(GetTickCount()));
    // Written last: the next copy reads nothing until it matches.
    Wh_SetIntValue(kReloadPidValue, static_cast<int>(GetCurrentProcessId()));
    Wh_Log(L"[tablet] reloading for new settings: mode %d stays for the next copy (original mode %d, changed=%d)",
           mode, g_originalMode.load(), g_changedMode.load() ? 1 : 0);
    return true;
}

// The controller thread of the next copy, first thing. Returns whether it
// took the mode over.
bool TakeOverFromSettingsReload() {
    const int pid = Wh_GetIntValue(kReloadPidValue, 0);
    if (!pid) return false;
    const DWORD age =
        GetTickCount() - static_cast<DWORD>(Wh_GetIntValue(kReloadTickValue, 0));
    // Every explorer.exe with the mod reloads; only the shell's leaves a
    // record, and only that process takes it, or drops it once it is stale.
    if (static_cast<DWORD>(pid) != GetCurrentProcessId() &&
        age <= kReloadHandoffMaxAgeMs) {
        return false;
    }
    Wh_DeleteValue(kReloadPidValue);
    Wh_DeleteValue(kReloadTickValue);
    if (static_cast<DWORD>(pid) != GetCurrentProcessId() ||
        age > kReloadHandoffMaxAgeMs || !CurrentProcessOwnsShell(false)) {
        Wh_Log(L"[tablet] dropped a settings reload left by PID %d %lu ms ago",
               pid, static_cast<unsigned long>(age));
        return false;
    }
    const int mode = ReadControllerMode();
    if (mode != 0 && mode != 1) return false;

    // No saved bookkeeping: the previous copy had changed nothing, so the
    // mode it left is the one to keep on unload too.
    const int state = Wh_GetIntValue(kModeBookkeepingValue, -1);
    if (state >= 0) {
        UnpackModeBookkeeping(state);
    } else {
        g_originalMode = mode;
    }
    if (g_oneDisplayOnly.load(std::memory_order_relaxed)) {
        g_displayCountSample = CountDesktopDisplays();
    }

    // The hooks are applied once Wh_ModInit has returned.
    while (!g_afterInit.load(std::memory_order_acquire)) {
        if (WaitForSingleObject(g_stopEvent, 20) != WAIT_TIMEOUT) return true;
    }
    ApplyControllerMode(mode, false, false);
    Wh_Log(L"[tablet] took over after the reload for new settings: mode %d kept (original mode %d, changed=%d)",
           mode, g_originalMode.load(), g_changedMode.load() ? 1 : 0);
    return true;
}

bool RunControllerStartup();
void ServeControllerRequests();
void ForgetRemovedTabletModeAttempt();

DWORD WINAPI ControllerThreadProc(void*) {
    if (TakeOverFromSettingsReload()) {
        NotifyTrayModeChanged();
    } else {
        if (WaitForSingleObject(g_stopEvent, g_startupDelayMs.load()) != WAIT_TIMEOUT) {
            return 0;
        }
        if (!WaitForSafeShellInitialization()) return 0;
        ForgetRemovedTabletModeAttempt();
        if (!RunControllerStartup()) return 0;
    }
    ServeControllerRequests();
    return 0;
}

// The usual start: the shell's own startup mode, or the mod's start mode.
bool RunControllerStartup() {
    const int nativeMode = g_nativeStartupMode.load(std::memory_order_acquire);
    if (nativeMode >= 0) {
        if (!FinishNativeStartup(nativeMode)) return false;
    } else {
        // The controller had started before the mod's hook (the mod was
        // enabled or updated in a running Explorer, or loaded late), so the
        // mode is switched now.
        const ULONGLONG age = GetCurrentProcessAgeMs();
        if (age != ~0ULL && age < 60000) {
            wchar_t what[200];
            swprintf_s(what, ARRAYSIZE(what),
                       L"the controller had started before the mod's hook; switching the mode at Explorer age %I64u ms",
                       static_cast<unsigned long long>(age));
            RecordShellStart(what);
        }
        int target = -1;
        switch (g_startMode.load()) {
            case kStartModeTablet:
                target = 1;
                break;
            case kStartModeDesktop:
                target = 0;
                break;
            default: {
                const int last = Wh_GetIntValue(kLastModeValue, -1);
                target = (last == 0 || last == 1) ? last : -1;
                break;
            }
        }

        if (!RunStartupTransition(target)) return false;
    }
    NotifyTrayModeChanged();
    return true;
}

// Serves switch requests from the optional tray icon and taskbar menu item,
// and applies the one-display rule, until the mod unloads. All transitions
// run on this one thread.
void ServeControllerRequests() {
    HANDLE waits[] = {g_stopEvent.load(std::memory_order_acquire),
                      g_toggleEvent.load(std::memory_order_acquire)};
    if (!waits[0] || !waits[1]) return;
    bool taskViewHookDone = false;
    ULONGLONG nextTaskViewCheck = 0;
    for (;;) {
        const ULONGLONG now = GetTickCount64();
        if (!taskViewHookDone && now >= nextTaskViewCheck) {
            nextTaskViewCheck = now + 1000;
            taskViewHookDone = InstallTaskViewDesktopBarHook();
        }
        SyncTaskViewDesktopBar(false);

        DWORD timeout =
            g_oneDisplayOnly.load(std::memory_order_relaxed) ? kDisplayPollMs
                                                             : INFINITE;
        if (!taskViewHookDone) {
            timeout = std::min<DWORD>(timeout, 1000u);
        }
        const DWORD wait =
            WaitForMultipleObjects(ARRAYSIZE(waits), waits, FALSE, timeout);
        if (wait == WAIT_TIMEOUT) {
            if (g_oneDisplayOnly.load(std::memory_order_relaxed)) {
                CheckDisplayRule();
            }
            continue;
        }
        if (wait != WAIT_OBJECT_0 + 1 ||
            g_unloading.load(std::memory_order_acquire)) {
            SyncTaskViewDesktopBar(true);
            return;
        }
        ProcessToggleRequest();
    }
}


enum class TrayDockEdge {
    Unknown,
    Left,
    Top,
    Right,
    Bottom,
};

PCWSTR TrayDockEdgeName(TrayDockEdge edge) {
    switch (edge) {
        case TrayDockEdge::Left: return L"left";
        case TrayDockEdge::Top: return L"top";
        case TrayDockEdge::Right: return L"right";
        case TrayDockEdge::Bottom: return L"bottom";
        default: return L"unknown";
    }
}

TrayDockEdge DetectTrayDockEdge(HWND tray, const RECT& trayRect) {
    HMONITOR monitor = MonitorFromWindow(tray, MONITOR_DEFAULTTONEAREST);
    if (!monitor) return TrayDockEdge::Unknown;

    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(monitor, &mi)) return TrayDockEdge::Unknown;

    const auto absLong = [](LONG value) -> LONG {
        return value < 0 ? -value : value;
    };
    const LONG dLeft = absLong(trayRect.left - mi.rcMonitor.left);
    const LONG dTop = absLong(trayRect.top - mi.rcMonitor.top);
    const LONG dRight = absLong(mi.rcMonitor.right - trayRect.right);
    const LONG dBottom = absLong(mi.rcMonitor.bottom - trayRect.bottom);

    const LONG width = trayRect.right - trayRect.left;
    const LONG height = trayRect.bottom - trayRect.top;

    // A docked taskbar normally touches two or three monitor edges, so choosing
    // the globally nearest edge is ambiguous (for example a right-docked tray
    // also touches the monitor's top and bottom edges). Determine orientation
    // first, then compare only the two meaningful docking edges.
    if (height > width) {
        return dRight <= dLeft ? TrayDockEdge::Right : TrayDockEdge::Left;
    }
    if (width > height) {
        return dBottom <= dTop ? TrayDockEdge::Bottom : TrayDockEdge::Top;
    }

    // Degenerate/square geometry: fall back to the nearest monitor edge.
    LONG best = dLeft;
    TrayDockEdge edge = TrayDockEdge::Left;
    if (dTop < best) {
        best = dTop;
        edge = TrayDockEdge::Top;
    }
    if (dRight < best) {
        best = dRight;
        edge = TrayDockEdge::Right;
    }
    if (dBottom < best) {
        edge = TrayDockEdge::Bottom;
    }
    return edge;
}

void RefreshTaskbarLayoutAfterModeTransition(PCWSTR reason) {
    if (!g_refreshTaskbarAfterModeTransition.load(std::memory_order_relaxed)) {
        return;
    }

    HWND tray = FindWindowW(L"Shell_TrayWnd", nullptr);
    if (!tray) {
        Wh_Log(L"[tablet-refresh] Shell_TrayWnd not found (%s)",
               reason ? reason : L"no reason");
        return;
    }

    DWORD trayPid = 0;
    GetWindowThreadProcessId(tray, &trayPid);
    if (trayPid != GetCurrentProcessId()) {
        Wh_Log(L"[tablet-refresh] Shell_TrayWnd belongs to PID=%lu; current PID=%lu; skipping (%s)",
               trayPid, GetCurrentProcessId(),
               reason ? reason : L"no reason");
        return;
    }

    const DWORD delay =
        g_taskbarRefreshDelayMs.load(std::memory_order_relaxed);
    if (delay) Sleep(delay);

    RECT windowRect{};
    RECT clientRect{};
    if (!GetWindowRect(tray, &windowRect) || !GetClientRect(tray, &clientRect)) {
        Wh_Log(L"[tablet-refresh] couldn't read Shell_TrayWnd geometry (%s) err=%lu",
               reason ? reason : L"no reason", GetLastError());
        return;
    }

    const int windowWidth = windowRect.right - windowRect.left;
    const int windowHeight = windowRect.bottom - windowRect.top;
    const int clientWidth = clientRect.right - clientRect.left;
    const int clientHeight = clientRect.bottom - clientRect.top;
    const TrayDockEdge edge = DetectTrayDockEdge(tray, windowRect);

    // v0.1.1 sent a same-size WM_SIZE/FRAMECHANGED pass. The tray accepted all
    // messages, but the Back/Search/Task View geometry stayed cached until the
    // user physically resized the taskbar. Reproduce that proven trigger with
    // a one-pixel *real* geometry pulse and immediately restore the exact rect.
    int pulseX = windowRect.left;
    int pulseY = windowRect.top;
    int pulseWidth = windowWidth;
    int pulseHeight = windowHeight;

    switch (edge) {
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
            if (windowHeight > windowWidth) {
                ++pulseWidth;
            } else {
                ++pulseHeight;
            }
            break;
    }

    // ExplorerPatcher's own UI refresh path broadcasts "TraySettings". Do it
    // before the physical size pulse so tray children invalidate their cached
    // settings before Windows delivers the real WM_SIZE/WM_WINDOWPOSCHANGED.
    // Not when Tablet Mode has come on with its signal published: the taskbar
    // then gets Windows' own notice (TrayUI::OnShellModeChanged), which lays
    // it out and hides the Show Desktop button as Windows 10 did, and
    // ExplorerPatcher shows that button again on this broadcast, whatever the
    // mode (TM13).
    const bool sendTraySettings =
        !(g_compatActive.load(std::memory_order_acquire) &&
          g_publishTabletModeSignal.load(std::memory_order_relaxed));
    DWORD_PTR traySettingsResult = 0;
    const BOOL traySettingsOk =
        sendTraySettings &&
        (SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0,
                             reinterpret_cast<LPARAM>(L"TraySettings"),
                             SMTO_ABORTIFHUNG, 1000,
                             &traySettingsResult) != 0);

    const BOOL pulseOk = SetWindowPos(
        tray, nullptr, pulseX, pulseY, pulseWidth, pulseHeight,
        SWP_NOZORDER | SWP_NOACTIVATE);

    if (pulseOk) Sleep(30);

    const BOOL restoreOk = SetWindowPos(
        tray, nullptr, windowRect.left, windowRect.top,
        windowWidth, windowHeight,
        SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);

    // ExplorerPatcher itself posts WM_DWMCOMPOSITIONCHANGED to Shell_TrayWnd in
    // its taskbar fix-up code. This is the targeted composition/backdrop refresh
    // missing in v0.1.1, where opening Start later happened to refresh the
    // Desktop-mode taskbar backdrop.
    DWORD_PTR compositionResult = 0;
    const LRESULT compositionOk = SendMessageTimeoutW(
        tray, WM_DWMCOMPOSITIONCHANGED, 0, 0,
        SMTO_ABORTIFHUNG | SMTO_BLOCK, 1000, &compositionResult);

    const BOOL redrawOk = RedrawWindow(
        tray, nullptr, nullptr,
        RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN |
            RDW_UPDATENOW);

    Wh_Log(L"[tablet-refresh] %s tray=%p edge=%s window=%dx%d client=%dx%d pulse=%d restore=%d traySettings=%d composition=%I64d redraw=%d",
           reason ? reason : L"refresh", tray, TrayDockEdgeName(edge),
           windowWidth, windowHeight, clientWidth, clientHeight,
           pulseOk ? 1 : 0, restoreOk ? 1 : 0,
           sendTraySettings ? (traySettingsOk ? 1 : 0) : -1,
           static_cast<long long>(compositionOk), redrawOk ? 1 : 0);
}

void RestoreControllerState() {
    if (!g_controllerBuildSupported || !CurrentProcessOwnsShell(false)) return;

    HRESULT coHr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    bool shouldUninitialize = SUCCEEDED(coHr);
    if (coHr == RPC_E_CHANGED_MODE) coHr = S_OK;
    if (FAILED(coHr)) return;

    ITabletModeController* controller = nullptr;
    HRESULT hr = GetTabletModeController(&controller);
    if (FAILED(hr) || !controller) {
        if (shouldUninitialize) CoUninitialize();
        return;
    }

    int originalMode = g_originalMode.load();
    int originalAvailability = g_originalAvailability.load();
    const bool privateAvailability = CanReadAndWriteAvailability(controller);

    if (privateAvailability && g_leftAvailabilityForced.load() &&
        ReadAvailability(controller) == 0) {
        WriteAvailability(controller, 1);
    }

    bool restoredMode = false;
    if (g_changedMode.load() && originalMode >= 0) {
        int current = -1;
        if (SUCCEEDED(controller->GetMode(&current)) && current != originalMode) {
            Wh_Log(L"[tablet] restoring original controller mode %d", originalMode);
            // As ApplyControllerMode does: StartMenuExperienceHost and the
            // taskbar read the published state while they handle the
            // transition SetMode broadcasts. Published only afterwards, Start
            // still read Tablet Mode, kept its full-screen layout, and lost
            // its hooks before any later change could correct it.
            SetCompatActive(originalMode == 1, L"pre-armed for restoring on unload");
            PublishTabletMode(originalMode == 1);
            HRESULT setHr =
                controller->SetMode(originalMode, g_modeTrigger.load());
            Wh_Log(L"[tablet] restore SetMode returned 0x%08X",
                   static_cast<unsigned>(setHr));
            restoredMode = SUCCEEDED(setHr);
        }
    }

    if (restoredMode) {
        TellStartTheModeChanged();
        RefreshTaskbarLayoutAfterModeTransition(
            originalMode == 1 ? L"after restoring Tablet Mode on unload"
                              : L"after restoring Desktop mode on unload");
    }

    if (privateAvailability && g_leftAvailabilityForced.load() &&
        originalAvailability >= 0) {
        WriteAvailability(controller, static_cast<BYTE>(originalAvailability));
        Wh_Log(L"[tablet] restored cached Tablet Mode availability to %d",
               originalAvailability);
    }

    int finalMode = -1;
    if (SUCCEEDED(controller->GetMode(&finalMode))) {
        PublishTabletMode(finalMode == 1);
    }
    // Restored: nothing for a later copy to undo.
    if (finalMode == originalMode || originalMode < 0) {
        Wh_DeleteValue(kModeBookkeepingValue);
    }

    controller->Release();
    if (shouldUninitialize) CoUninitialize();
}

void SetCompatActive(bool active, PCWSTR reason) {
    const bool old =
        g_compatActive.exchange(active, std::memory_order_acq_rel);

    if (active && !old) {
        // Startup burns through many compatibility queries before the real
        // controller transition. Reset counters here so calls made by the
        // transition itself remain visible in the diagnostic log.
        g_cTrayTabletCalls.store(0, std::memory_order_relaxed);
        g_cTrayImmersiveCalls.store(0, std::memory_order_relaxed);
        g_epTrayCalls.store(0, std::memory_order_relaxed);
        g_epTaskBandCalls.store(0, std::memory_order_relaxed);
        g_epButtonWidthCalls.store(0, std::memory_order_relaxed);
        g_startSwitchWnfOverrideCount.store(0, std::memory_order_relaxed);
        g_edgeSetVisibleWnfOverrideCount.store(0, std::memory_order_relaxed);
    }

    ApplyLegacyTitlebarMouseInvocationGate(active);

    if (old != active || g_verbose.load(std::memory_order_relaxed)) {
        Wh_Log(L"[tablet-compat] compatibility layer %s (%s)",
               active ? L"ACTIVE" : L"transparent",
               reason ? reason : L"no reason");
    }
}

void LogCompatGetter(PCWSTR name, unsigned long callNo, bool real, bool out) {
    if (!g_verbose.load(std::memory_order_relaxed) || callNo > 40) return;
    Wh_Log(L"[tablet-compat] %s call=%lu real=%d returned=%d active=%d",
           name, callNo, real ? 1 : 0, out ? 1 : 0,
           g_compatActive.load(std::memory_order_relaxed) ? 1 : 0);
}

bool __cdecl CTray_IsTabletModeEnabled_Hook(void* pThis) {
    ActiveHookGuard hookGuard;
    bool real = CTray_IsTabletModeEnabled_Original(pThis);
    bool force = g_compatActive.load(std::memory_order_relaxed) &&
                 g_forceExplorerTablet.load(std::memory_order_relaxed);
    bool out = force ? true : real;
    auto n = g_cTrayTabletCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    LogCompatGetter(L"explorer!CTray::IsTabletModeEnabled", n, real, out);
    return out;
}

bool __cdecl CTray_IsModeImmersive_Hook(void* pThis) {
    ActiveHookGuard hookGuard;
    bool real = CTray_IsModeImmersive_Original(pThis);
    bool force = g_compatActive.load(std::memory_order_relaxed) &&
                 g_forceExplorerImmersive.load(std::memory_order_relaxed);
    bool out = force ? true : real;
    auto n = g_cTrayImmersiveCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    LogCompatGetter(L"explorer!CTray::IsModeImmersive", n, real, out);
    return out;
}

bool __cdecl EP_TrayUI_IsTabletModeEnabled_Hook(void* pThis) {
    ActiveHookGuard hookGuard;
    bool real = EP_TrayUI_IsTabletModeEnabled_Original(pThis);
    bool force = g_compatActive.load(std::memory_order_relaxed) &&
                 g_forceExplorerPatcherTablet.load(std::memory_order_relaxed);
    bool out = force ? true : real;
    auto n = g_epTrayCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    LogCompatGetter(L"EP TrayUI::IsTabletModeEnabled", n, real, out);
    return out;
}

bool __cdecl EP_CTaskBand_IsTabletModeEnabled_Hook(void* pThis) {
    ActiveHookGuard hookGuard;
    bool real = EP_CTaskBand_IsTabletModeEnabled_Original(pThis);
    bool force = g_compatActive.load(std::memory_order_relaxed) &&
                 g_forceExplorerPatcherTablet.load(std::memory_order_relaxed);
    bool out = force ? true : real;
    auto n = g_epTaskBandCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    LogCompatGetter(L"EP CTaskBand::IsTabletModeEnabled", n, real, out);
    return out;
}


// Non-native, optional: a checkable "Tablet mode" item at the end of
// ExplorerPatcher's taskbar menu.
HMENU __cdecl EP_TrayUI_BuildContextMenu_Hook(void* pThis, int flags) {
    ActiveHookGuard hookGuard;
    HMENU menu = EP_TrayUI_BuildContextMenu_Original
                     ? EP_TrayUI_BuildContextMenu_Original(pThis, flags)
                     : nullptr;
    g_taskbarMenuItemAppended.store(false, std::memory_order_release);
    if (!menu || !g_showTaskbarMenuItem.load(std::memory_order_relaxed)) {
        return menu;
    }

    if (GetMenuState(menu, static_cast<UINT>(kTabletModeMenuCommand),
                     MF_BYCOMMAND) != static_cast<UINT>(-1)) {
        Wh_Log(L"[tablet-toggle] the taskbar menu already uses command 0x%X; leaving it to ExplorerPatcher",
               static_cast<unsigned>(kTabletModeMenuCommand));
        return menu;
    }

    UINT itemFlags = MF_STRING;
    if (g_compatActive.load(std::memory_order_acquire)) itemFlags |= MF_CHECKED;
    if (g_togglePending.load(std::memory_order_acquire)) itemFlags |= MF_GRAYED;

    if (AppendMenuW(menu, MF_SEPARATOR, 0, nullptr) &&
        AppendMenuW(menu, itemFlags, kTabletModeMenuCommand, L"Tablet mode")) {
        g_taskbarMenuItemAppended.store(true, std::memory_order_release);
    }

    return menu;
}

// "Show all notification icons", in the taskbar's menu while Tablet Mode is on.
// Windows 10 kept only the system icons in the notification area there until
// it was chosen. ExplorerPatcher's taskbar has Windows 10's code and toggles
// the setting when WM_COMMAND brings the item to the taskbar window
// (TrayUI::_ModSubclassProc), but its menu calls ITrayUIHost's
// CTray::Command instead. 22631's taskbar interface still has a method for it
// (ITrayUI::ToggleNotificationIcons); 26200's does not, and its CTray::Command
// has no case for the item and returns, so nothing happened.
constexpr int kShowAllNotificationIconsCommand = 0x1B9;

// 0 shows all icons, anything else or no value only the system ones.
int ReadNotificationIconsSetting() {
    DWORD value = 0;
    DWORD size = sizeof(value);
    return RegGetValueW(HKEY_CURRENT_USER,
                        L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced",
                        L"UseTabletModeNotificationIcons", RRF_RT_REG_DWORD, nullptr,
                        &value, &size) == ERROR_SUCCESS
               ? (value ? 1 : 0)
               : -1;
}

// Taskbar thread. Passes the item on only if choosing it changed nothing, so a
// build whose own code handles it is not toggled twice.
void PassOnNotificationIconsCommand(int settingBefore) {
    if (ReadNotificationIconsSetting() != settingBefore) return;
    HWND tray = FindWindowW(L"Shell_TrayWnd", nullptr);
    DWORD pid = 0;
    if (tray) GetWindowThreadProcessId(tray, &pid);
    if (pid != GetCurrentProcessId()) return;
    SendMessageW(tray, WM_COMMAND, kShowAllNotificationIconsCommand, 0);
    Wh_Log(L"[tablet-tray] \"Show all notification icons\" had no effect on this build; sent it to the taskbar (setting %d -> %d)",
           settingBefore, ReadNotificationIconsSetting());
}

void __cdecl EP_TrayUI_ContextMenuInvoke_Hook(void* pThis, int command,
                                              const RECT* rect) {
    ActiveHookGuard hookGuard;
    if (static_cast<UINT_PTR>(command) == kTabletModeMenuCommand &&
        g_taskbarMenuItemAppended.exchange(false, std::memory_order_acq_rel)) {
        Wh_Log(L"[tablet-toggle] taskbar menu item chosen");
        QueueToggleRequest();
        return;
    }

    const bool notificationIcons = command == kShowAllNotificationIconsCommand &&
                                   g_compatActive.load(std::memory_order_acquire);
    const int setting = notificationIcons ? ReadNotificationIconsSetting() : 0;
    if (EP_TrayUI_ContextMenuInvoke_Original) {
        EP_TrayUI_ContextMenuInvoke_Original(pThis, command, rect);
    }
    if (notificationIcons) PassOnNotificationIconsCommand(setting);
}

// cmp byte ptr [this+flag],0 / je ... mov r8d,96 / lea ecx,[r8-80] /
// call MulDiv: the 16 pixels at 96 DPI that the flag adds to a button. The
// co, ni and ge variants (21H2 to 26H1) have it; fe and rs2 do not.
bool FindEpTouchWidthFlag(HMODULE ep) {
    const auto* function = reinterpret_cast<const BYTE*>(GetProcAddress(
        ep,
        "?_ComputeSingleButtonWidth@CTaskListWnd@@IEAAHW4eTBGROUPTYPE@@PEAUITaskBtnGroup@@PEAH@Z"));
    ptrdiff_t flag = 0;
    for (size_t i = 0; function && i < 0x400; ++i) {
        const BYTE* b = function + i;
        if (!AddressInModule(ep, b + 0x40)) break;
        if (b[0] != 0x80 || (b[1] & 0xF8) != 0xB8 || (b[1] & 7) == 4 || b[6] != 0 ||
            b[7] != 0x74) {
            continue;
        }
        LONG offset;
        std::memcpy(&offset, b + 2, sizeof(offset));
        static constexpr BYTE kSixteen[] = {0x41, 0xB8, 0x60, 0x00, 0x00, 0x00,
                                            0x41, 0x8D, 0x48, 0xB0};
        bool adds = false;
        for (size_t j = 9; j < 0x30 && !adds; ++j) {
            adds = std::memcmp(b + j, kSixteen, sizeof(kSixteen)) == 0;
        }
        if (!adds || offset <= 0x100 || offset > 0x1000) continue;
        if (flag && flag != offset) {
            flag = 0;
            break;
        }
        flag = offset;
    }
    g_epTouchWidthFlag.store(flag);
    Wh_Log(L"[tablet-touch] ExplorerPatcher's touch-width flag: %s+0x%I64X",
           flag ? L"" : L"none, ", static_cast<unsigned long long>(flag));
    return flag != 0;
}
int __cdecl EP_ComputeSingleButtonWidth_Hook(void* pThis, int groupType,
                                             void* taskBtnGroup,
                                             int* constrainedWidth) {
    ActiveHookGuard hookGuard;
    const bool force =
        g_compatActive.load(std::memory_order_relaxed) &&
        g_forceTouchFriendlyTaskButtons.load(std::memory_order_relaxed);

    BYTE* touchFlag = nullptr;
    BYTE oldFlag = 0;

    if (force && pThis) {
        touchFlag = reinterpret_cast<BYTE*>(pThis) + g_epTouchWidthFlag.load();
        oldFlag = *touchFlag;

        // EP's own implementation checks this flag and, when true, adds
        // MulDiv(16, DPI, 96) to the button width (subject to its normal
        // taskbar/layout conditions). Temporarily force the flag for this
        // computation so all of EP's original scaling logic remains intact.
        if (!oldFlag) {
            *touchFlag = 1;
            MemoryBarrier();
        }
    }

    const int width = EP_ComputeSingleButtonWidth_Original(
        pThis, groupType, taskBtnGroup, constrainedWidth);

    if (touchFlag && !oldFlag) {
        MemoryBarrier();
        *touchFlag = oldFlag;
    }

    const auto n =
        g_epButtonWidthCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    if (g_verbose.load(std::memory_order_relaxed) && force && n <= 30) {
        Wh_Log(L"[tablet-touch] CTaskListWnd::_ComputeSingleButtonWidth call=%lu groupType=%d originalTouchFlag=%u width=%d",
               n, groupType, static_cast<unsigned>(oldFlag), width);
    }

    return width;
}

struct WnfRawContext {
    bool called = false;
    DWORD raw = 0;
};

LONG NTAPI CaptureRawWnfCallback(
    unsigned long long /*stateName*/, ULONG /*changeStamp*/, void* /*typeId*/,
    void* callbackContext, const void* buffer, ULONG length) {
    auto* ctx = static_cast<WnfRawContext*>(callbackContext);
    if (!ctx) return 0;

    ctx->called = true;
    if (buffer && length == sizeof(DWORD)) {
        ctx->raw = *static_cast<const DWORD*>(buffer);
    }
    return 0;
}

bool QueryTabletWnfRaw(DWORD* rawOut, ULONG* stampOut = nullptr) {
    if (rawOut) *rawOut = 0;
    if (stampOut) *stampOut = 0;
    if (!RtlQueryWnfStateData_Original) return false;

    WnfRawContext ctx{};
    ULONG stamp = 0;
    LONG status = RtlQueryWnfStateData_Original(
        &stamp, kWnfTmcnIsTabletMode,
        reinterpret_cast<void*>(&CaptureRawWnfCallback), &ctx, nullptr);

    if (stampOut) *stampOut = stamp;
    if (rawOut) *rawOut = ctx.raw;
    return status >= 0 && ctx.called;
}

LONG NTAPI RtlQueryWnfStateData_Hook(
    ULONG* changeStamp, unsigned long long stateName, void* callback,
    void* callbackContext, const void* typeId) {
    ActiveHookGuard hookGuard;
    LONG status = RtlQueryWnfStateData_Original
                      ? RtlQueryWnfStateData_Original(
                            changeStamp, stateName, callback, callbackContext,
                            typeId)
                      : static_cast<LONG>(0xC0000002);  // STATUS_NOT_IMPLEMENTED

    const bool forceTrySwitch = t_forceTabletWnfForTrySwitch;
    const bool forceEdgeSetVisible = t_forceTabletWnfForEdgeSetVisible;
    if ((!forceTrySwitch && !forceEdgeSetVisible) ||
        stateName != kWnfTmcnIsTabletMode || status < 0 || !callback) {
        return status;
    }

    // Preserve the real Windows query, then replay only its callback with the
    // missing legacy Tablet Mode value. The persistent WNF state is untouched.
    // This hook is used by two independent, thread-local scopes:
    //  1) Start app reuse (TrySwitchToAppIfTabletMode)
    //  2) native CEdgeUiInput::SetVisible(true) for legacy EDGEUI_INDEX 2.
    DWORD one = 1;
    ULONG stamp = changeStamp ? *changeStamp : 0;
    auto cb = reinterpret_cast<WnfQueryCallback_t>(callback);
    cb(stateName, stamp, const_cast<void*>(typeId), callbackContext, &one,
       sizeof(one));

    if (forceTrySwitch) {
        const auto count =
            g_startSwitchWnfOverrideCount.fetch_add(
                1, std::memory_order_relaxed) + 1;
        if (g_verbose.load(std::memory_order_relaxed) && count <= 50) {
            Wh_Log(L"[tablet-start-switch] WNF override #%lu state=0x%016I64X stamp=%lu raw=>1",
                   count, stateName, stamp);
        }
    }

    if (forceEdgeSetVisible) {
        const auto count =
            g_edgeSetVisibleWnfOverrideCount.fetch_add(
                1, std::memory_order_relaxed) + 1;
        if (count <= 40 || g_verbose.load(std::memory_order_relaxed)) {
            Wh_Log(L"[tablet-mouse-gate] edge-2 SetVisible WNF override #%lu state=0x%016I64X stamp=%lu raw=>1 tid=%lu",
                   count, stateName, stamp, GetCurrentThreadId());
        }
    }

    return status;
}

bool EnsureTabletWnfQueryHook() {
    if (g_wnfQueryHookQueued.load(std::memory_order_acquire)) {
        return RtlQueryWnfStateData_Original != nullptr;
    }

    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    void* rtlQuery = ntdll ? reinterpret_cast<void*>(
                                GetProcAddress(ntdll, "RtlQueryWnfStateData"))
                           : nullptr;
    if (!rtlQuery) {
        Wh_Log(L"[tablet-wnf] RtlQueryWnfStateData export not found");
        return false;
    }

    if (!Wh_SetFunctionHook(
            rtlQuery, reinterpret_cast<void*>(&RtlQueryWnfStateData_Hook),
            reinterpret_cast<void**>(&RtlQueryWnfStateData_Original))) {
        Wh_Log(L"[tablet-wnf] failed to hook RtlQueryWnfStateData");
        return false;
    }

    g_wnfQueryHookQueued.store(true, std::memory_order_release);
    Wh_Log(L"[tablet-wnf] queued shared RtlQueryWnfStateData hook at %p",
           rtlQuery);
    return true;
}

bool TrySwitchToAppIfTabletMode_Hook(const wchar_t* appId) {
    ActiveHookGuard hookGuard;
    if (!TrySwitchToAppIfTabletMode_Original) return false;

    DWORD raw = 0;
    ULONG stamp = 0;
    const bool haveWnf = QueryTabletWnfRaw(&raw, &stamp);
    const bool useShim =
        g_restoreStartAppSwitchBehavior.load(std::memory_order_relaxed) &&
        g_compatActive.load(std::memory_order_acquire) && haveWnf && raw == 0;

    if (g_verbose.load(std::memory_order_relaxed)) {
        Wh_Log(L"[tablet-start-switch] ENTER appId='%s' compatActive=%d WNFok=%d raw=%lu stamp=%lu shim=%d",
               appId ? appId : L"<null>",
               g_compatActive.load(std::memory_order_relaxed) ? 1 : 0,
               haveWnf ? 1 : 0, raw, stamp, useShim ? 1 : 0);
    }

    const bool previous = t_forceTabletWnfForTrySwitch;
    if (useShim) t_forceTabletWnfForTrySwitch = true;
    const bool result = TrySwitchToAppIfTabletMode_Original(appId);
    t_forceTabletWnfForTrySwitch = previous;

    if (g_verbose.load(std::memory_order_relaxed) || useShim) {
        Wh_Log(L"[tablet-start-switch] EXIT appId='%s' result=%d shim=%d",
               appId ? appId : L"<null>", result ? 1 : 0,
               useShim ? 1 : 0);
    }
    return result;
}

bool ShouldLogGestureCall(unsigned long n, bool noisy) {
    if (!noisy) return true;
    return n <= 80 || (n % 50) == 0;
}

void LogGesturePoint(PCWSTR name, unsigned long n, unsigned int pointerId,
                     POINT point, bool noisy) {
    if (!ShouldLogGestureCall(n, noisy)) return;
    Wh_Log(L"[tablet-gesture] %s #%lu pointer=%u pt=(%ld,%ld) compat=%d tid=%lu",
           name, n, pointerId, point.x, point.y,
           g_compatActive.load(std::memory_order_acquire) ? 1 : 0,
           GetCurrentThreadId());
}

HRESULT TabletModeInputHandler_RuntimeClassInitialize_Hook(
    void* pThis, int source, void* callback) {
    ActiveHookGuard hookGuard;
    const auto n = g_gestureInputInitCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    Wh_Log(L"[tablet-gesture] InputHandler::RuntimeClassInitialize #%lu source=%d callback=%p compat=%d tid=%lu",
           n, source, callback,
           g_compatActive.load(std::memory_order_acquire) ? 1 : 0,
           GetCurrentThreadId());
    // A drag the bridge starts: TakeForeground (SetForegroundWindow) and
    // SetCapture need the input of the app that got the press, as Windows 10's
    // delegated move gave the shell. Share it for this call only.
    const DWORD self = GetCurrentThreadId();
    const bool bridged = g_bridgeShareInputOwner.load() == self;
    const DWORD shareWith = bridged ? g_bridgeShareInputThread.load() : 0;
    bool attached = false;
    if (shareWith) {
        attached = AttachThreadInput(self, shareWith, TRUE) != FALSE;
        if (!attached) {
            // ApplicationFrameHost's frame threads (UWP apps) refuse to share
            // their input (ERROR_ACCESS_DENIED), as elevated apps' threads are
            // out of reach. The drag then starts without the foreground, as an
            // elevated app's does; the mouse hook hands it the moves and the
            // release (EndBridgedInput clears this again).
            const DWORD error = GetLastError();
            g_dragWithoutForegroundThread.store(self);
            LogDragBridge(L"AttachThreadInput(%lu) failed: %lu; the drag starts without the foreground",
                          shareWith, error);
        }
        g_bridgeSharedInputUsed.store(attached);
    }
    HRESULT hr = TabletModeInputHandler_RuntimeClassInitialize_Original(
        pThis, source, callback);
    if (bridged && SUCCEEDED(hr)) {
        HWND capture = GetCapture();
        if (capture && GetWindowThreadProcessId(capture, nullptr) == self) {
            g_bridgeDragWindowFromInit.store(capture);
        }
    }
    if (attached) {
        AttachThreadInput(self, shareWith, FALSE);
        // Detaching gives this thread a new input queue, and USER starts every
        // new queue with the wait cursor (measured on 26200). The drag window
        // holds the capture, so no WM_SETCURSOR replaces it and the busy
        // cursor showed for the whole drag. The top-edge drag, which shares
        // no input, shows the arrow; set the same here.
        SetCursor(LoadCursorW(nullptr, IDC_ARROW));
    }
    Wh_Log(L"[tablet-gesture] InputHandler::RuntimeClassInitialize #%lu -> hr=0x%08X",
           n, static_cast<unsigned>(hr));
    return hr;
}

// TakeForeground is SetForegroundWindow on the handler's own window. For a
// drag of an elevated app Windows refuses it (see kDragRequestElevated); the
// drag catcher routes the input instead, so the refusal is not a failure. The
// same holds for an app whose thread refuses to share its input (UWP frames);
// there the mouse hook hands the drag its input.
using TabletInputTakeForeground_t = HRESULT(__cdecl*)(void* pThis);
TabletInputTakeForeground_t TabletModeInputHandler_TakeForeground_Original = nullptr;

HRESULT TabletModeInputHandler_TakeForeground_Hook(void* pThis) {
    ActiveHookGuard hookGuard;
    const HRESULT hr = TabletModeInputHandler_TakeForeground_Original(pThis);
    if (FAILED(hr) && g_dragWithoutForegroundThread.load() == GetCurrentThreadId()) {
        LogDragBridge(L"TakeForeground refused (0x%08X); the drag goes on without the foreground",
                      static_cast<unsigned>(hr));
        return S_OK;
    }
    return hr;
}

void TabletModeInputHandler_PointerDown_Hook(void* pThis,
                                             unsigned int pointerId,
                                             POINT point) {
    ActiveHookGuard hookGuard;
    const auto n = g_gesturePointerDownCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    LogGesturePoint(L"InputHandler::PointerDown", n, pointerId, point, false);
    TabletModeInputHandler_PointerDown_Original(pThis, pointerId, point);
}

void TabletModeInputHandler_PointerUpdate_Hook(void* pThis,
                                               unsigned int pointerId,
                                               POINT point) {
    ActiveHookGuard hookGuard;
    const auto n = g_gesturePointerUpdateCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    LogGesturePoint(L"InputHandler::PointerUpdate", n, pointerId, point, true);
    TabletModeInputHandler_PointerUpdate_Original(pThis, pointerId, point);
}

void TabletModeInputHandler_PointerUp_Hook(void* pThis,
                                           unsigned int pointerId,
                                           POINT point) {
    ActiveHookGuard hookGuard;
    const auto n = g_gesturePointerUpCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    LogGesturePoint(L"InputHandler::PointerUp", n, pointerId, point, false);
    TabletModeInputHandler_PointerUp_Original(pThis, pointerId, point);
}

HRESULT TabletModeViewManager_StartSwipe_Hook(void* pThis,
                                              unsigned int pointerId,
                                              POINT point) {
    ActiveHookGuard hookGuard;
    const auto n = g_gestureStartSwipeCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    LogGesturePoint(L"ViewManager::StartSwipe", n, pointerId, point, false);
    HRESULT hr = TabletModeViewManager_StartSwipe_Original(pThis, pointerId, point);
    Wh_Log(L"[tablet-gesture] ViewManager::StartSwipe #%lu -> hr=0x%08X",
           n, static_cast<unsigned>(hr));
    return hr;
}

HRESULT TabletModeViewManager_StartExtendedSwipe_Hook(
    void* pThis, POINT point1, unsigned int pointerId, POINT point2) {
    ActiveHookGuard hookGuard;
    const auto n = g_gestureStartExtendedSwipeCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    Wh_Log(L"[tablet-gesture] ViewManager::StartExtendedSwipe #%lu pointer=%u p1=(%ld,%ld) p2=(%ld,%ld) compat=%d tid=%lu",
           n, pointerId, point1.x, point1.y, point2.x, point2.y,
           g_compatActive.load(std::memory_order_acquire) ? 1 : 0,
           GetCurrentThreadId());
    HRESULT hr = TabletModeViewManager_StartExtendedSwipe_Original(
        pThis, point1, pointerId, point2);
    Wh_Log(L"[tablet-gesture] ViewManager::StartExtendedSwipe #%lu -> hr=0x%08X",
           n, static_cast<unsigned>(hr));
    return hr;
}

HRESULT TabletModeViewManager_ContinueSwipe_Hook(void* pThis,
                                                 unsigned int pointerId,
                                                 POINT point) {
    ActiveHookGuard hookGuard;
    const auto n = g_gestureContinueSwipeCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    LogGesturePoint(L"ViewManager::ContinueSwipe", n, pointerId, point, true);
    return TabletModeViewManager_ContinueSwipe_Original(pThis, pointerId, point);
}

HRESULT TabletModeViewManager_CommitSwipe_Hook(void* pThis,
                                               unsigned int pointerId,
                                               POINT point) {
    ActiveHookGuard hookGuard;
    const auto n = g_gestureCommitSwipeCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    LogGesturePoint(L"ViewManager::CommitSwipe", n, pointerId, point, false);
    HRESULT hr = TabletModeViewManager_CommitSwipe_Original(pThis, pointerId, point);
    Wh_Log(L"[tablet-gesture] ViewManager::CommitSwipe #%lu -> hr=0x%08X",
           n, static_cast<unsigned>(hr));
    return hr;
}

HRESULT TabletModeViewManager_CancelSwipe_Hook(void* pThis) {
    ActiveHookGuard hookGuard;
    const auto n = g_gestureCancelSwipeCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    Wh_Log(L"[tablet-gesture] ViewManager::CancelSwipe #%lu compat=%d tid=%lu",
           n, g_compatActive.load(std::memory_order_acquire) ? 1 : 0,
           GetCurrentThreadId());
    HRESULT hr = TabletModeViewManager_CancelSwipe_Original(pThis);
    Wh_Log(L"[tablet-gesture] ViewManager::CancelSwipe #%lu -> hr=0x%08X",
           n, static_cast<unsigned>(hr));
    return hr;
}

HRESULT TabletModeViewManager_StartDrag_Hook(void* pThis, POINT point) {
    ActiveHookGuard hookGuard;
    const auto n = g_mouseStartDragCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    Wh_Log(L"[tablet-mouse] ViewManager::StartDrag #%lu pt=(%ld,%ld) compat=%d tid=%lu ENTER",
           n, point.x, point.y,
           g_compatActive.load(std::memory_order_acquire) ? 1 : 0,
           GetCurrentThreadId());
    const HRESULT hr = TabletModeViewManager_StartDrag_Original(pThis, point);
    Wh_Log(L"[tablet-mouse] ViewManager::StartDrag #%lu EXIT hr=0x%08X",
           n, static_cast<unsigned>(hr));
    return hr;
}

HRESULT TabletModeViewManager_ContinueDrag_Hook(void* pThis, POINT point) {
    ActiveHookGuard hookGuard;
    const auto n = g_mouseContinueDragCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    if (n <= 40 || (n % 50) == 0) {
        Wh_Log(L"[tablet-mouse] ViewManager::ContinueDrag #%lu pt=(%ld,%ld) compat=%d tid=%lu",
               n, point.x, point.y,
               g_compatActive.load(std::memory_order_acquire) ? 1 : 0,
               GetCurrentThreadId());
    }
    return TabletModeViewManager_ContinueDrag_Original(pThis, point);
}

HRESULT TabletModeViewManager_CommitDrag_Hook(void* pThis, POINT point) {
    ActiveHookGuard hookGuard;
    const auto n = g_mouseCommitDragCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    Wh_Log(L"[tablet-mouse] ViewManager::CommitDrag #%lu pt=(%ld,%ld) compat=%d tid=%lu ENTER",
           n, point.x, point.y,
           g_compatActive.load(std::memory_order_acquire) ? 1 : 0,
           GetCurrentThreadId());
    const HRESULT hr = TabletModeViewManager_CommitDrag_Original(pThis, point);
    Wh_Log(L"[tablet-mouse] ViewManager::CommitDrag #%lu EXIT hr=0x%08X",
           n, static_cast<unsigned>(hr));
    return hr;
}

HRESULT TabletModeViewManager_CancelDrag_Hook(void* pThis) {
    ActiveHookGuard hookGuard;
    const auto n = g_mouseCancelDragCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    Wh_Log(L"[tablet-mouse] ViewManager::CancelDrag #%lu compat=%d tid=%lu ENTER",
           n, g_compatActive.load(std::memory_order_acquire) ? 1 : 0,
           GetCurrentThreadId());
    const HRESULT hr = TabletModeViewManager_CancelDrag_Original(pThis);
    Wh_Log(L"[tablet-mouse] ViewManager::CancelDrag #%lu EXIT hr=0x%08X",
           n, static_cast<unsigned>(hr));
    return hr;
}

HRESULT TabletModeViewManager_ShowAppResizeView_Hook(
    void* pThis, void* applicationView, int moveSizeType, POINT point) {
    ActiveHookGuard hookGuard;
    if (DragBridgeLayoutKnown()) NoteTabletViewManagerInterface(pThis);
    const auto n = g_gestureShowAppResizeCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    Wh_Log(L"[tablet-gesture] ViewManager::ShowAppResizeView #%lu appView=%p moveSizeType=%d pt=(%ld,%ld) compat=%d tid=%lu",
           n, applicationView, moveSizeType, point.x, point.y,
           g_compatActive.load(std::memory_order_acquire) ? 1 : 0,
           GetCurrentThreadId());
    HRESULT hr = TabletModeViewManager_ShowAppResizeView_Original(
        pThis, applicationView, moveSizeType, point);
    Wh_Log(L"[tablet-gesture] ViewManager::ShowAppResizeView #%lu -> hr=0x%08X",
           n, static_cast<unsigned>(hr));
    return hr;
}

HRESULT TabletModeViewManager_MoveSizeAttempted_Hook(
    void* pThis, void* applicationView, int moveSizeType) {
    ActiveHookGuard hookGuard;
    const auto n = g_gestureMoveSizeAttemptedCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    Wh_Log(L"[tablet-gesture] ViewManager::MoveSizeAttempted #%lu appView=%p moveSizeType=%d compat=%d tid=%lu",
           n, applicationView, moveSizeType,
           g_compatActive.load(std::memory_order_acquire) ? 1 : 0,
           GetCurrentThreadId());
    const HRESULT hr = TabletModeViewManager_MoveSizeAttempted_Original(
        pThis, applicationView, moveSizeType);
    Wh_Log(L"[tablet-gesture] ViewManager::MoveSizeAttempted #%lu -> hr=0x%08X",
           n, static_cast<unsigned>(hr));
    return hr;
}


HRESULT SnapServiceProvider_SnapToLocation_Hook(
    void* pThis, void* applicationView, int snapLocation, int flags, RECT* snapRect) {
    ActiveHookGuard hookGuard;
    const auto n = g_snapToLocationCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    Wh_Log(L"[tablet-snap] SnapServiceProvider::SnapToLocation #%lu appView=%p location=%d flags=0x%X rect=%p compat=%d ENTER tid=%lu",
           n, applicationView, snapLocation, static_cast<unsigned>(flags), snapRect,
           g_compatActive.load(std::memory_order_acquire) ? 1 : 0, GetCurrentThreadId());
    const HRESULT hr = SnapServiceProvider_SnapToLocation_Original(
        pThis, applicationView, snapLocation, flags, snapRect);
    Wh_Log(L"[tablet-snap] SnapServiceProvider::SnapToLocation #%lu EXIT hr=0x%08X",
           n, static_cast<unsigned>(hr));
    return hr;
}

HRESULT SnapServiceProvider_HandleTabletModeSnapping_Hook(
    void* pThis, void* applicationView, int snapLocation, RECT* snapRect) {
    ActiveHookGuard hookGuard;
    const auto n = g_handleTabletSnappingCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    Wh_Log(L"[tablet-snap] SnapServiceProvider::HandleTabletModeSnapping #%lu appView=%p location=%d rect=%p compat=%d ENTER tid=%lu",
           n, applicationView, snapLocation, snapRect,
           g_compatActive.load(std::memory_order_acquire) ? 1 : 0, GetCurrentThreadId());
    const HRESULT hr = SnapServiceProvider_HandleTabletModeSnapping_Original(
        pThis, applicationView, snapLocation, snapRect);
    Wh_Log(L"[tablet-snap] SnapServiceProvider::HandleTabletModeSnapping #%lu EXIT hr=0x%08X",
           n, static_cast<unsigned>(hr));
    return hr;
}

HRESULT SnapServiceProvider_HandleDesktopModeSnapping_Hook(
    void* pThis, void* applicationView, int snapLocation, int flags, RECT* snapRect) {
    ActiveHookGuard hookGuard;
    const auto n = g_handleDesktopSnappingCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    Wh_Log(L"[tablet-snap] SnapServiceProvider::HandleDesktopModeSnapping #%lu appView=%p location=%d flags=0x%X rect=%p compat=%d ENTER tid=%lu",
           n, applicationView, snapLocation, static_cast<unsigned>(flags), snapRect,
           g_compatActive.load(std::memory_order_acquire) ? 1 : 0, GetCurrentThreadId());
    const HRESULT hr = SnapServiceProvider_HandleDesktopModeSnapping_Original(
        pThis, applicationView, snapLocation, flags, snapRect);
    Wh_Log(L"[tablet-snap] SnapServiceProvider::HandleDesktopModeSnapping #%lu EXIT hr=0x%08X",
           n, static_cast<unsigned>(hr));
    return hr;
}

HRESULT TabletModePositioner_ShowSnapAssist_Hook(void* pThis) {
    ActiveHookGuard hookGuard;
    const auto n = g_showSnapAssistCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    // Held until the drop settles (see kSnapAssistSettleMs); the bridge
    // thread makes the call on this thread.
    if (pThis && g_compatActive.load(std::memory_order_acquire) && g_dragBridgeThread &&
        g_dragBridgeMessage && DragBridgeLayoutKnown()) {
        reinterpret_cast<IUnknown*>(pThis)->AddRef();
        AcquireSRWLockExclusive(&g_pendingSnapAssistLock);
        void* previous = g_pendingSnapAssist;
        g_pendingSnapAssist = pThis;
        g_pendingSnapAssistDue = GetTickCount64() + kSnapAssistSettleMs;
        g_pendingSnapAssistPosted = false;
        ReleaseSRWLockExclusive(&g_pendingSnapAssistLock);
        if (previous) reinterpret_cast<IUnknown*>(previous)->Release();
        Wh_Log(L"[tablet-snap] TabletModePositioner::ShowSnapAssist #%lu held until the drop settles (tid=%lu)",
               n, GetCurrentThreadId());
        return S_OK;
    }
    Wh_Log(L"[tablet-snap] TabletModePositioner::ShowSnapAssist #%lu compat=%d ENTER tid=%lu",
           n, g_compatActive.load(std::memory_order_acquire) ? 1 : 0, GetCurrentThreadId());
    const HRESULT hr =
        CallTabletShowSnapAssist(TabletModePositioner_ShowSnapAssist_Original, pThis);
    Wh_Log(L"[tablet-snap] TabletModePositioner::ShowSnapAssist #%lu EXIT hr=0x%08X",
           n, static_cast<unsigned>(hr));
    return hr;
}

// A layout change while Snap Assist is held pushes it back: the change that
// follows a snap would otherwise cancel it (QueueSnapAssistDismissal).
using SnapAssistAppLayoutChanged_t = HRESULT(__cdecl*)(void* pThis, void* monitor,
                                                       void* operation);
SnapAssistAppLayoutChanged_t CSnapAssistControllerBase_AppLayoutChanged_Original = nullptr;

// The rule the original applies: Snap Assist stays only while the new layout
// has exactly one hole (IAppLayoutOperation::GetNewAppLayout, slot 6, then
// IAppLayout::GetItemCountOfType(4), slot 10, as on the validated build).
// Logged for TM28; the same two calls the original makes next.
void LogSnapAssistLayoutRule(void* operation) {
    static std::atomic<unsigned long> logged{0};
    if (!operation || logged.fetch_add(1, std::memory_order_relaxed) >= 400) return;
    using GetNewAppLayout_t = HRESULT(__cdecl*)(void*, IUnknown**);
    using GetItemCountOfType_t = int(__cdecl*)(void*, int);
    IUnknown* layout = nullptr;
    const auto getNewAppLayout = reinterpret_cast<GetNewAppLayout_t>(
        (*reinterpret_cast<void***>(operation))[6]);
    if (FAILED(getNewAppLayout(operation, &layout)) || !layout) return;
    const auto getItemCountOfType = reinterpret_cast<GetItemCountOfType_t>(
        (*reinterpret_cast<void***>(layout))[10]);
    const int holes = getItemCountOfType(layout, 4);
    layout->Release();
    Wh_Log(L"[tablet-snap] app layout changed: %d hole(s), so Snap Assist %s (tid=%lu)",
           holes, holes == 1 ? L"may stay" : L"is cancelled if open",
           GetCurrentThreadId());
}

HRESULT __cdecl CSnapAssistControllerBase_AppLayoutChanged_Hook(void* pThis, void* monitor,
                                                                void* operation) {
    ActiveHookGuard hookGuard;
    AcquireSRWLockExclusive(&g_pendingSnapAssistLock);
    if (g_pendingSnapAssist && !g_pendingSnapAssistPosted) {
        g_pendingSnapAssistDue = std::max(g_pendingSnapAssistDue,
                                          GetTickCount64() + kSnapAssistLayoutSettleMs);
    }
    ReleaseSRWLockExclusive(&g_pendingSnapAssistLock);
    LogSnapAssistLayoutRule(operation);
    return CSnapAssistControllerBase_AppLayoutChanged_Original(pThis, monitor, operation);
}

// A second dismissal of Windows 11's Snap Assist host (TM28). Its controller
// cancels from a work thread: GuidedSnapAssistControl::CancelIfActive queues a
// task that asks the host IsViewVisible and then calls DismissView, each
// marshaled to the host's thread, and the animated dismissal can finish in
// between. XamlSnapAssistViewHost::v_DismissView then reads the SnapAssistState
// the first dismissal freed, without a null check: Explorer crashed that way
// when Back was pressed with Snap Assist open (explorer.exe.6220.dmp). A host
// that is already dismissed now ignores the second call. The offsets and the
// vtable are from the validated build.
constexpr size_t kSnapAssistHostVisibleOffset = 0x70;  // IsViewVisible's byte
constexpr size_t kXamlSnapAssistViewHostVtableRva = 0x892930;
std::atomic<void*> g_xamlSnapAssistViewHostVtable{nullptr};

using SnapAssistViewHostDismissView_t = HRESULT(__cdecl*)(void* pThis);
SnapAssistViewHostDismissView_t SnapAssistViewHost_DismissView_Original = nullptr;
using XamlSnapAssistViewHostTeardown_t = void(__cdecl*)(void* pThis);
XamlSnapAssistViewHostTeardown_t XamlSnapAssistViewHost_v_DismissView_Original = nullptr;

bool SnapAssistHostStateFreed(void* host) {
    return *reinterpret_cast<void**>(static_cast<BYTE*>(host) +
                                     g_pcshellLayout.snapHostState) == nullptr;
}

// The linker shares this function with another host type; only the Snap
// Assist host is checked.
HRESULT __cdecl SnapAssistViewHost_DismissView_Hook(void* pThis) {
    ActiveHookGuard hookGuard;
    void* vtable = g_xamlSnapAssistViewHostVtable.load(std::memory_order_acquire);
    if (pThis && vtable && *static_cast<void**>(pThis) == vtable) {
        if (!static_cast<BYTE*>(pThis)[kSnapAssistHostVisibleOffset] &&
            SnapAssistHostStateFreed(pThis)) {
            Wh_Log(L"[tablet-snap] Snap Assist was already dismissed; ignored a second DismissView (tid=%lu)",
                   GetCurrentThreadId());
            return S_OK;
        }
        Wh_Log(L"[tablet-snap] Snap Assist window dismissed (visible=%d) from twinui.pcshell+0x%I64X (tid=%lu)",
               static_cast<BYTE*>(pThis)[kSnapAssistHostVisibleOffset],
               PcshellRva(__builtin_return_address(0)), GetCurrentThreadId());
    }
    return SnapAssistViewHost_DismissView_Original(pThis);
}

// Backstop for a host that still reads visible with nothing left to free.
void __cdecl XamlSnapAssistViewHost_v_DismissView_Hook(void* pThis) {
    ActiveHookGuard hookGuard;
    if (pThis && SnapAssistHostStateFreed(pThis)) {
        Wh_Log(L"[tablet-snap] Snap Assist host had nothing left to tear down; skipped (tid=%lu)",
               GetCurrentThreadId());
        return;
    }
    XamlSnapAssistViewHost_v_DismissView_Original(pThis);
}

HRESULT TabletModeViewManager_CreateWindowArrangementViewForDrag_Hook(
    void* pThis, void* applicationView, void** unknownOut) {
    ActiveHookGuard hookGuard;
    const auto n = g_createArrangementDragCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    Wh_Log(L"[tablet-snap] TabletModeViewManager::CreateWindowArrangementViewForDrag #%lu appView=%p out=%p compat=%d ENTER tid=%lu",
           n, applicationView, unknownOut,
           g_compatActive.load(std::memory_order_acquire) ? 1 : 0, GetCurrentThreadId());
    const HRESULT hr = TabletModeViewManager_CreateWindowArrangementViewForDrag_Original(
        pThis, applicationView, unknownOut);
    Wh_Log(L"[tablet-snap] TabletModeViewManager::CreateWindowArrangementViewForDrag #%lu EXIT hr=0x%08X outValue=%p",
           n, static_cast<unsigned>(hr), unknownOut ? *unknownOut : nullptr);
    return hr;
}


void LogUpstreamMove(const wchar_t* name, std::atomic<unsigned long>& counter,
                     void* pThis, HWND hwnd, void* applicationView,
                     ULONG arg1, ULONG arg2) {
    const auto n = counter.fetch_add(1, std::memory_order_relaxed) + 1;
    if (n <= 50 || g_verbose.load(std::memory_order_relaxed)) {
        Wh_Log(L"[tablet-route] %s #%lu this=%p hwnd=%p appView=%p arg1=%lu arg2=%lu compat=%d tid=%lu",
               name, n, pThis, hwnd, applicationView, arg1, arg2,
               g_compatActive.load(std::memory_order_acquire) ? 1 : 0,
               GetCurrentThreadId());
        if (hwnd && IsWindow(hwnd)) {
            POINT cursor = {};
            GetCursorPos(&cursor);
            LogDesktopWindowIdentity(name, hwnd, cursor);
        }
    }
}

void ViewPresentationMediator_OnMoveSizeAttempted_Hook(
    void* pThis, HWND hwnd, void* applicationView, ULONG arg1, ULONG arg2) {
    ActiveHookGuard hookGuard;
    LogUpstreamMove(L"ViewPresentationMediator::OnMoveSizeAttempted",
                    g_viewMediatorMoveCalls, pThis, hwnd, applicationView, arg1, arg2);
    ViewPresentationMediator_OnMoveSizeAttempted_Original(
        pThis, hwnd, applicationView, arg1, arg2);
}

void TabletModePositionerManager_OnMoveSizeAttempted_Hook(
    void* pThis, HWND hwnd, void* applicationView, ULONG arg1, ULONG arg2) {
    ActiveHookGuard hookGuard;
    LogUpstreamMove(L"TabletModePositionerManager::OnMoveSizeAttempted",
                    g_tabletPositionerManagerMoveCalls, pThis, hwnd, applicationView, arg1, arg2);
    TabletModePositionerManager_OnMoveSizeAttempted_Original(
        pThis, hwnd, applicationView, arg1, arg2);
}

HRESULT LogPositionerTransition(const wchar_t* name,
                                std::atomic<unsigned long>& counter,
                                PositionerTabletModeChanged_t original,
                                void* pThis, int state) {
    const auto n = counter.fetch_add(1, std::memory_order_relaxed) + 1;
    Wh_Log(L"[tablet-route] %s #%lu state=%d compat=%d ENTER tid=%lu",
           name, n, state,
           g_compatActive.load(std::memory_order_acquire) ? 1 : 0,
           GetCurrentThreadId());
    const HRESULT hr = original(pThis, state);
    Wh_Log(L"[tablet-route] %s #%lu EXIT hr=0x%08X",
           name, n, static_cast<unsigned>(hr));
    return hr;
}

HRESULT ShellPositionerManager_TabletModeChanged_Hook(void* pThis, int state) {
    ActiveHookGuard hookGuard;
    return LogPositionerTransition(L"ShellPositionerManager::TabletModeChanged",
        g_shellPositionerChangedCalls, ShellPositionerManager_TabletModeChanged_Original,
        pThis, state);
}
HRESULT TabletModePositioner_TabletModeChanged_Hook(void* pThis, int state) {
    ActiveHookGuard hookGuard;
    return LogPositionerTransition(L"TabletModePositioner::TabletModeChanged",
        g_tabletPositionerChangedCalls, TabletModePositioner_TabletModeChanged_Original,
        pThis, state);
}
HRESULT CDesktopPositioner_TabletModeChanged_Hook(void* pThis, int state) {
    ActiveHookGuard hookGuard;
    return LogPositionerTransition(L"CDesktopPositioner::TabletModeChanged",
        g_desktopPositionerChangedCalls, CDesktopPositioner_TabletModeChanged_Original,
        pThis, state);
}

HRESULT LogChromeConfiguration(const wchar_t* name,
                               std::atomic<unsigned long>& counter,
                               GetChromeConfigurationForView_t original,
                               void* pThis, void* applicationView,
                               int* chromeOptions, void** titlebarConfiguration) {
    const auto n = counter.fetch_add(1, std::memory_order_relaxed) + 1;
    const HRESULT hr = original(pThis, applicationView, chromeOptions, titlebarConfiguration);
    if (n <= 50 || g_verbose.load(std::memory_order_relaxed)) {
        Wh_Log(L"[tablet-chrome] %s #%lu appView=%p hr=0x%08X chrome=%d titlebar=%p compat=%d tid=%lu",
               name, n, applicationView, static_cast<unsigned>(hr),
               chromeOptions ? *chromeOptions : -1,
               titlebarConfiguration ? *titlebarConfiguration : nullptr,
               g_compatActive.load(std::memory_order_acquire) ? 1 : 0,
               GetCurrentThreadId());
    }
    return hr;
}
HRESULT CDesktopPositioner_GetChromeConfigurationForView_Hook(
    void* pThis, void* applicationView, int* chromeOptions, void** titlebarConfiguration) {
    ActiveHookGuard hookGuard;
    return LogChromeConfiguration(L"CDesktopPositioner::GetChromeConfigurationForView",
        g_desktopChromeCalls, CDesktopPositioner_GetChromeConfigurationForView_Original,
        pThis, applicationView, chromeOptions, titlebarConfiguration);
}
HRESULT TabletModePositioner_GetChromeConfigurationForView_Hook(
    void* pThis, void* applicationView, int* chromeOptions, void** titlebarConfiguration) {
    ActiveHookGuard hookGuard;
    return LogChromeConfiguration(L"TabletModePositioner::GetChromeConfigurationForView",
        g_tabletChromeCalls, TabletModePositioner_GetChromeConfigurationForView_Original,
        pThis, applicationView, chromeOptions, titlebarConfiguration);
}


HRESULT ShellPositionerManager_SwapPositionersForViews_Hook(
    void* pThis, int fromType, int toType) {
    ActiveHookGuard hookGuard;
    const auto n =
        g_swapPositionersForViewsCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    Wh_Log(L"[tablet-select] SwapPositionersForViews #%lu from=%d to=%d compat=%d ENTER tid=%lu",
           n, fromType, toType,
           g_compatActive.load(std::memory_order_acquire) ? 1 : 0,
           GetCurrentThreadId());
    const HRESULT hr =
        ShellPositionerManager_SwapPositionersForViews_Original(
            pThis, fromType, toType);
    Wh_Log(L"[tablet-select] SwapPositionersForViews #%lu EXIT hr=0x%08X",
           n, static_cast<unsigned>(hr));
    return hr;
}

HRESULT ShellPositionerManager_ChangePositionerForView_Hook(
    void* pThis, void* applicationView, int positionerType, bool force) {
    ActiveHookGuard hookGuard;
    const auto n =
        g_changePositionerForViewCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    if (n <= 40 || g_verbose.load(std::memory_order_relaxed)) {
        Wh_Log(L"[tablet-select] ChangePositionerForView #%lu appView=%p type=%d force=%d compat=%d ENTER tid=%lu",
               n, applicationView, positionerType, force ? 1 : 0,
               g_compatActive.load(std::memory_order_acquire) ? 1 : 0,
               GetCurrentThreadId());
    }
    const HRESULT hr =
        ShellPositionerManager_ChangePositionerForView_Original(
            pThis, applicationView, positionerType, force);
    if (n <= 40 || g_verbose.load(std::memory_order_relaxed)) {
        Wh_Log(L"[tablet-select] ChangePositionerForView #%lu EXIT hr=0x%08X",
               n, static_cast<unsigned>(hr));
    }
    return hr;
}

HRESULT ShellPositionerManager_PerformPositionerHandoffView_Hook(
    void* pThis, void* applicationView, int fromType, int toType) {
    ActiveHookGuard hookGuard;
    const auto n =
        g_positionerHandoffCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    if (n <= 40 || g_verbose.load(std::memory_order_relaxed)) {
        Wh_Log(L"[tablet-select] PerformPositionerHandoff(view) #%lu appView=%p from=%d to=%d compat=%d ENTER tid=%lu",
               n, applicationView, fromType, toType,
               g_compatActive.load(std::memory_order_acquire) ? 1 : 0,
               GetCurrentThreadId());
    }
    const HRESULT hr =
        ShellPositionerManager_PerformPositionerHandoffView_Original(
            pThis, applicationView, fromType, toType);
    if (n <= 40 || g_verbose.load(std::memory_order_relaxed)) {
        Wh_Log(L"[tablet-select] PerformPositionerHandoff(view) #%lu EXIT hr=0x%08X",
               n, static_cast<unsigned>(hr));
    }
    return hr;
}


static unsigned int TryGetObjectArrayCount(void* objectArray) {
    if (!objectArray) return 0xFFFFFFFFu;
    auto** vtable = *reinterpret_cast<void***>(objectArray);
    if (!vtable || !vtable[3]) return 0xFFFFFFFFu;
    using GetCount_t = HRESULT(__cdecl*)(void*, unsigned int*);
    unsigned int count = 0xFFFFFFFFu;
    const HRESULT hr =
        reinterpret_cast<GetCount_t>(vtable[3])(objectArray, &count);
    return SUCCEEDED(hr) ? count : 0xFFFFFFFFu;
}

HRESULT ShellPositionerManager_PerformPositionerHandoffArray_Hook(
    void* pThis, void* objectArray, void* sourceMonitor, void* targetMonitor,
    void* presentationArgs, int fromType, int toType) {
    ActiveHookGuard hookGuard;
    const auto n =
        g_positionerHandoffArrayCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    const unsigned int count = TryGetObjectArrayCount(objectArray);
    Wh_Log(L"[tablet-select] PerformPositionerHandoff(array) #%lu views=%u array=%p srcMon=%p dstMon=%p args=%p from=%d to=%d compat=%d ENTER tid=%lu",
           n, count, objectArray, sourceMonitor, targetMonitor, presentationArgs,
           fromType, toType,
           g_compatActive.load(std::memory_order_acquire) ? 1 : 0,
           GetCurrentThreadId());
    const HRESULT hr =
        ShellPositionerManager_PerformPositionerHandoffArray_Original(
            pThis, objectArray, sourceMonitor, targetMonitor, presentationArgs,
            fromType, toType);
    Wh_Log(L"[tablet-select] PerformPositionerHandoff(array) #%lu EXIT hr=0x%08X",
           n, static_cast<unsigned>(hr));
    return hr;
}

HRESULT ShellPositionerManager_PerformPositionerHandoffApp_Hook(
    void* pThis, void* applicationView, void* sourceMonitor, void* targetMonitor,
    void* presentationArgs, int fromType, int toType) {
    ActiveHookGuard hookGuard;
    const auto n =
        g_positionerHandoffAppCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    if (n <= 80 || g_verbose.load(std::memory_order_relaxed)) {
        Wh_Log(L"[tablet-select] PerformPositionerHandoff(app) #%lu appView=%p srcMon=%p dstMon=%p args=%p from=%d to=%d compat=%d ENTER tid=%lu",
               n, applicationView, sourceMonitor, targetMonitor, presentationArgs,
               fromType, toType,
               g_compatActive.load(std::memory_order_acquire) ? 1 : 0,
               GetCurrentThreadId());
    }
    const HRESULT hr =
        ShellPositionerManager_PerformPositionerHandoffApp_Original(
            pThis, applicationView, sourceMonitor, targetMonitor,
            presentationArgs, fromType, toType);
    if (n <= 80 || g_verbose.load(std::memory_order_relaxed)) {
        Wh_Log(L"[tablet-select] PerformPositionerHandoff(app) #%lu EXIT hr=0x%08X",
               n, static_cast<unsigned>(hr));
    }
    return hr;
}

HRESULT CEdgeUiManager_PerformDelayedInitialization_Hook(void* pThis) {
    ActiveHookGuard hookGuard;
    const auto n =
        g_edgeDelayedInitCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    Wh_Log(L"[tablet-edge] CEdgeUiManager::PerformDelayedInitialization #%lu compat=%d ENTER tid=%lu",
           n, g_compatActive.load(std::memory_order_acquire) ? 1 : 0,
           GetCurrentThreadId());
    const HRESULT hr = CEdgeUiManager_PerformDelayedInitialization_Original(pThis);
    Wh_Log(L"[tablet-edge] CEdgeUiManager::PerformDelayedInitialization #%lu EXIT hr=0x%08X",
           n, static_cast<unsigned>(hr));
    return hr;
}

HRESULT CEdgeUiManager_InputObserveStart_Hook(void* pThis, void* edgeInput) {
    ActiveHookGuard hookGuard;
    const auto n =
        g_edgeObserveStartCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    Wh_Log(L"[tablet-edge] CEdgeUiManager::InputObserveStart #%lu edgeInput=%p compat=%d ENTER tid=%lu",
           n, edgeInput,
           g_compatActive.load(std::memory_order_acquire) ? 1 : 0,
           GetCurrentThreadId());

    if (edgeInput && g_compatActive.load(std::memory_order_acquire)) {
        t_lastObservedEdgeInput = edgeInput;
        t_lastObservedConcreteInput = reinterpret_cast<void*>(
            reinterpret_cast<BYTE*>(edgeInput) - kEdgeUiInputInterfaceOffset);
        Wh_Log(L"[tablet-mouse-bridge2] observe-source edgeInput=%p input=%p tid=%lu",
               t_lastObservedEdgeInput, t_lastObservedConcreteInput, GetCurrentThreadId());
    }

    const HRESULT hr = CEdgeUiManager_InputObserveStart_Original(pThis, edgeInput);
    Wh_Log(L"[tablet-edge] CEdgeUiManager::InputObserveStart #%lu EXIT hr=0x%08X",
           n, static_cast<unsigned>(hr));
    return hr;
}

void EmptyTopEdgeListener(void* edgeInput, const wchar_t* from);

HRESULT CEdgeUiInput_SetVisible_Hook(void* pThis, bool visible) {
    ActiveHookGuard hookGuard;
    const auto n =
        g_edgeSetVisibleCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    const bool compat =
        g_compatActive.load(std::memory_order_acquire);
    Wh_Log(L"[tablet-edge] CEdgeUiInput::SetVisible #%lu this=%p visible=%d compat=%d ENTER tid=%lu",
           n, pThis, visible ? 1 : 0, compat ? 1 : 0,
           GetCurrentThreadId());

    // Win10 keeps WNF_TMCN_ISTABLETMODE=1 while real Tablet Mode is active.
    // On the validated Win11 25H2 build the surviving TabletModeController can
    // enter mode 1 while this legacy WNF state remains 0. Native
    // CEdgeUiInput::SetVisible checks that WNF state specifically for legacy
    // EDGEUI_INDEX 2 before showing the uncloaked titlebar listener.
    //
    // Do not show the HWND ourselves. Instead, for exactly one native
    // SetVisible(true) call on an object that reports edge 2, scope the shared
    // WNF callback shim so native twinui makes its own normal decision and, if
    // appropriate, calls ShowWindow(SW_SHOWNOACTIVATE).
    int assignedEdge = -1;
    HRESULT edgeHr = E_NOTIMPL;
    if (pThis && CEdgeUiInput_GetAssignedEdge) {
        edgeHr = CEdgeUiInput_GetAssignedEdge(pThis, &assignedEdge);
    }

    // Windows 10's layout shows the legacy top-edge listener (edge 2) in
    // Tablet Mode; it is where the swipe-down / drag-from-top gesture starts.
    // Measured on 26200 with Tablet Mode on and TabletModeHelpers::IsTabletMode
    // answering 1: every _LayoutEdgeUiInputs pass still hid all nine edges and
    // no gesture reached TabletModeInputHandler. Keep edge 2 shown instead.
    if (!visible && compat && SUCCEEDED(edgeHr) && assignedEdge == 2 &&
        g_forceTopEdgeListener.load(std::memory_order_relaxed)) {
        visible = true;
        Wh_Log(L"[tablet-edge] keeping the top-edge listener (edge 2) shown #%lu this=%p",
               n, pThis);
    }

    DWORD wnfRaw = 0;
    ULONG wnfStamp = 0;
    bool haveWnf = false;
    const bool edge2Candidate =
        visible && compat &&
        g_restoreLegacyTitlebarMouseInvocationGate.load(
            std::memory_order_relaxed) &&
        SUCCEEDED(edgeHr) && assignedEdge == 2;

    bool useWnfShim = false;
    if (edge2Candidate) {
        haveWnf = QueryTabletWnfRaw(&wnfRaw, &wnfStamp);
        useWnfShim = haveWnf && wnfRaw == 0 &&
                     RtlQueryWnfStateData_Original != nullptr;
        Wh_Log(L"[tablet-mouse-gate] SetVisible edge-2 candidate #%lu this=%p edgeHr=0x%08X WNFok=%d raw=%lu stamp=%lu shim=%d",
               n, pThis, static_cast<unsigned>(edgeHr),
               haveWnf ? 1 : 0, wnfRaw, wnfStamp, useWnfShim ? 1 : 0);
    }

    const bool previousWnfScope = t_forceTabletWnfForEdgeSetVisible;
    if (useWnfShim) {
        t_forceTabletWnfForEdgeSetVisible = true;
    }
    const HRESULT hr = CEdgeUiInput_SetVisible_Original(pThis, visible);
    t_forceTabletWnfForEdgeSetVisible = previousWnfScope;
    if (visible) EmptyTopEdgeListener(pThis, L"SetVisible");

    Wh_Log(L"[tablet-edge] CEdgeUiInput::SetVisible #%lu EXIT hr=0x%08X edge=%d edgeHr=0x%08X shim=%d",
           n, static_cast<unsigned>(hr), assignedEdge,
           static_cast<unsigned>(edgeHr), useWnfShim ? 1 : 0);
    return hr;
}

// Windows 10's CEdgeUiInput::Position gives the title-bar edge (2) and its
// sibling top edge (8) an empty rectangle (SetRectEmpty; edge 2 only records
// a third of the monitor height as its drag distance). The listener is
// shown in Tablet Mode but covers nothing, so a click on the top pixel row
// reaches the app's caption, and a drag from there is the app's own title-bar
// drag. 26200's Position gives both a 4-pixel strip across the top of the
// monitor instead, which caught those clicks once the listener was shown.
std::atomic<unsigned long> g_edgePositionEmptied{0};

// On the listener's own thread (Position and SetVisible run there).
void EmptyTopEdgeListener(void* edgeInput, const wchar_t* from) {
    if (!edgeInput || !CEdgeUiInput_GetAssignedEdge || !CEdgeUiInput_GetListenerHwnd ||
        g_topEdgeDragStrip.load(std::memory_order_relaxed) ||
        !g_compatActive.load(std::memory_order_acquire)) {
        return;
    }
    int edge = -1;
    if (FAILED(CEdgeUiInput_GetAssignedEdge(edgeInput, &edge)) ||
        (edge != 2 && edge != 8)) {
        return;
    }
    HWND listener = CEdgeUiInput_GetListenerHwnd(edgeInput);
    RECT rect{};
    if (!listener || !GetWindowRect(listener, &rect) || IsRectEmpty(&rect)) return;
    // 26200's strip, kept for UWP apps (see UpdateUwpTopEdgeStrip), and left
    // in place while the cursor is on it over one.
    RememberTopEdgeStrip(listener, edge, rect);
    const HMONITOR stripMonitor = g_topStripMonitor.load();
    if (stripMonitor &&
        MonitorFromRect(&rect, MONITOR_DEFAULTTONEAREST) == stripMonitor) {
        return;
    }
    SetWindowPos(listener, nullptr, 0, 0, 0, 0,
                 SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_NOACTIVATE);
    const auto n = g_edgePositionEmptied.fetch_add(1, std::memory_order_relaxed) + 1;
    if (n <= 20 || g_verbose.load(std::memory_order_relaxed)) {
        Wh_Log(L"[tablet-edge] edge %d listener %p (%ld,%ld)-(%ld,%ld) given Windows 10's empty rectangle after %s #%lu",
               edge, listener, rect.left, rect.top, rect.right, rect.bottom, from, n);
    }
}

HRESULT CEdgeUiInput_Position_Hook(void* pThis, const RECT* monitor, int reason,
                                   bool flag) {
    ActiveHookGuard hookGuard;
    const HRESULT hr = CEdgeUiInput_Position_Original(pThis, monitor, reason, flag);
    EmptyTopEdgeListener(pThis, L"Position");
    return hr;
}

void CEdgeUiInput_RegisterRawInput_Hook(void* pThis, bool enable) {
    ActiveHookGuard hookGuard;
    const auto n =
        g_edgeRegisterRawInputCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    Wh_Log(L"[tablet-edge] CEdgeUiInput::_RegisterRawInput #%lu this=%p enable=%d compat=%d tid=%lu",
           n, pThis, enable ? 1 : 0,
           g_compatActive.load(std::memory_order_acquire) ? 1 : 0,
           GetCurrentThreadId());
    CEdgeUiInput_RegisterRawInput_Original(pThis, enable);

    // The top edge observes the mouse exactly while a title bar it slid down
    // is showing; when the observation ends, the title bar is gone.
    int edge = -1;
    if (pThis && CEdgeUiInput_GetAssignedEdge && UwpTopEdgeStripActive() &&
        SUCCEEDED(CEdgeUiInput_GetAssignedEdge(
            static_cast<BYTE*>(pThis) + kEdgeUiInputInterfaceOffset, &edge)) &&
        (edge == 2 || edge == 8)) {
        NoteUwpTitleBarShown(enable, enable ? L"top edge observing"
                                            : L"top edge stopped observing");
    }
}

int CEdgeUiManager_IndexFromEdgeInput_Hook(void* pThis, void* edgeInput) {
    ActiveHookGuard hookGuard;
    const int real = CEdgeUiManager_IndexFromEdgeInput_Original(pThis, edgeInput);
    if (!g_restoreLegacyMouseDrag.load(std::memory_order_relaxed) ||
        !g_compatActive.load(std::memory_order_acquire) || !g_twinui ||
        real != 3 || !edgeInput) {
        return real;
    }

    const auto caller = reinterpret_cast<uintptr_t>(__builtin_return_address(0));
    const auto base = reinterpret_cast<uintptr_t>(g_twinui);
    const uintptr_t rva = caller - base;
    const uintptr_t function = FunctionStartOf(__builtin_return_address(0));
    const bool mouseHit = function && function == g_twinuiCallers.mouseHit;
    const bool mouseDragStart = function && function == g_twinuiCallers.mouseDragStart;
    if (!mouseHit && !mouseDragStart) return real;

    bool allow = false;
    if (mouseHit) {
        // MouseHitCornerOrEdge has the physical cursor point, unlike
        // _IndexFromEdgeInput itself. Only translate this exact edge input while
        // the enclosing hit-test is at the physical top of a monitor.
        allow = t_mouseHitScopeActive &&
                t_mouseHitScopePhysicalTop &&
                t_mouseHitScopeEdgeInput == edgeInput;
    } else {
        // Once _OnMouseDown has armed the Win10 mouse state, MouseDragStart no
        // longer carries the physical point. Restrict the translation to the
        // exact CEdgeUiInput object whose top-edge raw press armed our bridge.
        void* bridgeEdgeInput = t_legacyMouseBridgeInput
            ? reinterpret_cast<void*>(
                  reinterpret_cast<BYTE*>(t_legacyMouseBridgeInput) +
                  kEdgeUiInputInterfaceOffset)
            : nullptr;
        allow = t_legacyMouseBridgeActive && bridgeEdgeInput == edgeInput;
    }

    if (!allow) return real;

    const auto n =
        g_mouseIndexRemapCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    Wh_Log(L"[tablet-mouse-fix] _IndexFromEdgeInput #%lu caller=%s rva=0x%I64X real=%d -> legacy=2 edgeInput=%p scopeTop=%d bridge=%d tid=%lu",
           n, mouseHit ? L"MouseHitCornerOrEdge" : L"MouseDragStart",
           static_cast<unsigned long long>(rva), real, edgeInput,
           t_mouseHitScopePhysicalTop ? 1 : 0,
           t_legacyMouseBridgeActive ? 1 : 0,
           GetCurrentThreadId());
    return 2;
}

HRESULT CEdgeUiManager_MouseDragStart_Hook(void* pThis, void* edgeInput,
                                                void** mouseInvocation) {
    ActiveHookGuard hookGuard;
    const auto n = g_mouseManagerDragStartCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    Wh_Log(L"[tablet-mouse] CEdgeUiManager::MouseDragStart #%lu edgeInput=%p compat=%d ENTER tid=%lu",
           n, edgeInput, g_compatActive.load(std::memory_order_acquire) ? 1 : 0,
           GetCurrentThreadId());
    const HRESULT hr = CEdgeUiManager_MouseDragStart_Original(pThis, edgeInput, mouseInvocation);
    Wh_Log(L"[tablet-mouse] CEdgeUiManager::MouseDragStart #%lu EXIT hr=0x%08X invoker=%p",
           n, static_cast<unsigned>(hr), mouseInvocation ? *mouseInvocation : nullptr);
    return hr;
}

HRESULT CEdgeUiManager_AcquireMouseInvokerForEdge_Hook(void* pThis, int edgeIndex,
                                                        void** mouseInvocation) {
    ActiveHookGuard hookGuard;
    const auto n = g_mouseAcquireInvokerCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    const HRESULT hr = CEdgeUiManager_AcquireMouseInvokerForEdge_Original(pThis, edgeIndex, mouseInvocation);
    if (SUCCEEDED(hr) && mouseInvocation && *mouseInvocation &&
        g_compatActive.load(std::memory_order_acquire)) {
        t_lastObservedInvoker = *mouseInvocation;
    }
    Wh_Log(L"[tablet-mouse] CEdgeUiManager::_AcquireMouseInvokerForEdge #%lu edge=%d compat=%d hr=0x%08X invoker=%p tid=%lu",
           n, edgeIndex, g_compatActive.load(std::memory_order_acquire) ? 1 : 0,
           static_cast<unsigned>(hr), mouseInvocation ? *mouseInvocation : nullptr,
           GetCurrentThreadId());
    return hr;
}

HRESULT CEdgeUiInput_ObservedMouseButtonDown_Hook(void* pThis, POINT point, int button) {
    ActiveHookGuard hookGuard;
    const auto n = g_mouseObservedDownCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    Wh_Log(L"[tablet-mouse] CEdgeUiInput::ObservedMouseButtonDown #%lu this=%p button=%d pt=(%ld,%ld) compat=%d tid=%lu",
           n, pThis, button, point.x, point.y,
           g_compatActive.load(std::memory_order_acquire) ? 1 : 0, GetCurrentThreadId());

    const bool bridge =
        g_bridgeLegacyMouseWin32Path.load(std::memory_order_relaxed) &&
        g_restoreLegacyMouseDrag.load(std::memory_order_relaxed) &&
        g_compatActive.load(std::memory_order_acquire) &&
        button == 0 &&
        IsPointAtMonitorTopEdge(point) &&
        CEdgeUiInput_OnMouseDown_Original &&
        CEdgeUiInput_OnMouseMove_Original &&
        CEdgeUiInput_OnMouseUp_Original;

    if (bridge) {
        // If a previous experiment was left armed because the button was released
        // without another raw-motion packet, close it before starting a new one.
        if (t_legacyMouseBridgeActive) {
            FinishLegacyMouseBridge(t_legacyMouseBridgeLastPoint,
                                    L"new top-edge button down");
        }

        auto* input = reinterpret_cast<void*>(
            reinterpret_cast<BYTE*>(pThis) - kObservedMouseInterfaceOffset);
        t_legacyMouseBridgeActive = true;
        t_legacyMouseBridgeFromInvoker = false;
        t_legacyMouseBridgeInput = input;
        t_legacyMouseBridgeLastPoint = point;

        const auto bridgeN =
            g_mouseBridgeDownCalls.fetch_add(1, std::memory_order_relaxed) + 1;
        Wh_Log(L"[tablet-mouse-bridge] down #%lu rawThis=%p input=%p pt=(%ld,%ld) -> _OnMouseDown(raw=0); raw observer down suppressed tid=%lu",
               bridgeN, pThis, input, point.x, point.y, GetCurrentThreadId());

        // Win10 baseline: WM_LBUTTONDOWN invokes _OnMouseDown(point, false).
        // Suppress the parallel raw-observer down path for this one gesture so it
        // can't immediately execute v_ObservedMouseButtonDown/v_Invoke(reason=6)
        // and tear down observation before the legacy Win32 drag state is armed.
        CEdgeUiInput_OnMouseDown_Original(input, point, false);
        return S_OK;
    }

    return CEdgeUiInput_ObservedMouseButtonDown_Original(pThis, point, button);
}

HRESULT CEdgeUiInput_ObservedMouseMove_Hook(void* pThis, POINT point, unsigned short flags,
                                                POINT anchorPoint) {
    ActiveHookGuard hookGuard;
    const auto n = g_mouseObservedMoveCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    if (n <= 80 || (n % 100) == 0) {
        Wh_Log(L"[tablet-mouse] CEdgeUiInput::ObservedMouseMove #%lu this=%p pt=(%ld,%ld) flags=0x%04X anchor=(%ld,%ld) compat=%d tid=%lu",
               n, pThis, point.x, point.y, static_cast<unsigned>(flags),
               anchorPoint.x, anchorPoint.y,
               g_compatActive.load(std::memory_order_acquire) ? 1 : 0, GetCurrentThreadId());
    }

    if (t_legacyMouseBridgeActive &&
        g_bridgeLegacyMouseWin32Path.load(std::memory_order_relaxed) &&
        g_compatActive.load(std::memory_order_acquire)) {
        void* expectedRawThis = reinterpret_cast<void*>(
            reinterpret_cast<BYTE*>(t_legacyMouseBridgeInput) +
            kObservedMouseInterfaceOffset);
        if (pThis == expectedRawThis) {
            t_legacyMouseBridgeLastPoint = point;

            if ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0) {
                const auto bridgeN =
                    g_mouseBridgeMoveCalls.fetch_add(1, std::memory_order_relaxed) + 1;
                if (bridgeN <= 80 || (bridgeN % 100) == 0) {
                    Wh_Log(L"[tablet-mouse-bridge] move #%lu rawThis=%p input=%p pt=(%ld,%ld) -> _OnMouseMove(a=1,b=0) tid=%lu",
                           bridgeN, pThis, t_legacyMouseBridgeInput,
                           point.x, point.y, GetCurrentThreadId());
                }

                // Win10 baseline: held WM_MOUSEMOVE invokes
                // _OnMouseMove(point, true, false), which is the direct caller
                // of CEdgeUiManager::MouseDragStart once drag slop is crossed.
                CEdgeUiInput_OnMouseMove_Original(
                    t_legacyMouseBridgeInput, point, true, false);
                return S_OK;
            }

            FinishLegacyMouseBridge(point, L"left button released");
            return S_OK;
        }
    } else if (t_legacyMouseBridgeActive) {
        // Compatibility was turned off mid-gesture. Don't leave the private
        // CEdgeUiInput mouse state armed.
        FinishLegacyMouseBridge(point, L"bridge disabled or Tablet Mode left");
        return S_OK;
    }

    return CEdgeUiInput_ObservedMouseMove_Original(pThis, point, flags, anchorPoint);
}

HRESULT CEdgeInvoker_ObservedMouseButtonDown_Hook(void* pThis, POINT point) {
    ActiveHookGuard hookGuard;
    const auto n = g_edgeInvokerObservedDownCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    Wh_Log(L"[tablet-mouse] CEdgeInvoker::ObservedMouseButtonDown #%lu this=%p pt=(%ld,%ld) compat=%d tid=%lu ENTER",
           n, pThis, point.x, point.y,
           g_compatActive.load(std::memory_order_acquire) ? 1 : 0, GetCurrentThreadId());

    if (ArmLegacyMouseBridgeFromInvoker(pThis, point, L"ObservedMouseButtonDown")) {
        Wh_Log(L"[tablet-mouse-bridge2] suppress native invoker button-down #%lu this=%p",
               n, pThis);
        return S_OK;
    }

    const HRESULT hr = CEdgeInvoker_ObservedMouseButtonDown_Original(pThis, point);
    Wh_Log(L"[tablet-mouse] CEdgeInvoker::ObservedMouseButtonDown #%lu EXIT hr=0x%08X",
           n, static_cast<unsigned>(hr));
    return hr;
}

HRESULT CEdgeInvoker_ObservedMouseMove_Hook(void* pThis, POINT point, POINT anchorPoint) {
    ActiveHookGuard hookGuard;
    const auto n = g_edgeInvokerObservedMoveCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    if (n <= 80 || (n % 100) == 0) {
        Wh_Log(L"[tablet-mouse] CEdgeInvoker::ObservedMouseMove #%lu this=%p pt=(%ld,%ld) anchor=(%ld,%ld) compat=%d tid=%lu",
               n, pThis, point.x, point.y, anchorPoint.x, anchorPoint.y,
               g_compatActive.load(std::memory_order_acquire) ? 1 : 0, GetCurrentThreadId());
    }

    // 25H2 sometimes bypasses the CEdgeUiInput ObservedMouse* callbacks entirely
    // and sends raw motion straight to the active invoker. Use that surviving
    // transport as a fallback, but only for the exact InputObserveStart source
    // and exact invoker acquired for it.
    if (!t_legacyMouseBridgeActive) {
        ArmLegacyMouseBridgeFromInvoker(pThis, point, L"ObservedMouseMove+LBUTTON");
    }

    if (t_legacyMouseBridgeActive && t_legacyMouseBridgeFromInvoker &&
        pThis == t_lastObservedInvoker &&
        g_bridgeLegacyMouseWin32Path.load(std::memory_order_relaxed) &&
        g_compatActive.load(std::memory_order_acquire)) {
        t_legacyMouseBridgeLastPoint = point;

        if ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0) {
            const auto bridgeN =
                g_mouseBridgeMoveCalls.fetch_add(1, std::memory_order_relaxed) + 1;
            if (bridgeN <= 80 || (bridgeN % 100) == 0) {
                Wh_Log(L"[tablet-mouse-bridge2] move-from-invoker #%lu invoker=%p input=%p pt=(%ld,%ld) -> _OnMouseMove(a=1,b=0) tid=%lu",
                       bridgeN, pThis, t_legacyMouseBridgeInput, point.x, point.y,
                       GetCurrentThreadId());
            }
            CEdgeUiInput_OnMouseMove_Original(
                t_legacyMouseBridgeInput, point, true, false);
            return S_OK;
        }

        FinishLegacyMouseBridge(point, L"left button released (invoker transport)");
        return S_OK;
    }

    return CEdgeInvoker_ObservedMouseMove_Original(pThis, point, anchorPoint);
}

HRESULT CEdgeInvoker_StartDrag_Hook(void* pThis, POINT point) {
    ActiveHookGuard hookGuard;
    const auto n = g_edgeInvokerStartDragCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    Wh_Log(L"[tablet-mouse] CEdgeInvoker::StartDrag #%lu this=%p pt=(%ld,%ld) compat=%d tid=%lu ENTER",
           n, pThis, point.x, point.y,
           g_compatActive.load(std::memory_order_acquire) ? 1 : 0, GetCurrentThreadId());
    const HRESULT hr = CEdgeInvoker_StartDrag_Original(pThis, point);
    Wh_Log(L"[tablet-mouse] CEdgeInvoker::StartDrag #%lu EXIT hr=0x%08X",
           n, static_cast<unsigned>(hr));
    return hr;
}

void CTitleBarInvoker_v_ObservedMouseButtonDown_Hook(void* pThis, POINT point) {
    ActiveHookGuard hookGuard;
    const auto n = g_titleBarObservedDownCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    Wh_Log(L"[tablet-mouse-derived] CTitleBarInvoker::v_ObservedMouseButtonDown #%lu this=%p pt=(%ld,%ld) compat=%d tid=%lu ENTER",
           n, pThis, point.x, point.y,
           g_compatActive.load(std::memory_order_acquire) ? 1 : 0, GetCurrentThreadId());
    CTitleBarInvoker_v_ObservedMouseButtonDown_Original(pThis, point);
    Wh_Log(L"[tablet-mouse-derived] CTitleBarInvoker::v_ObservedMouseButtonDown #%lu EXIT", n);
}

void CTitleBarInvoker_v_ObservedMouseMove_Hook(void* pThis, POINT point) {
    ActiveHookGuard hookGuard;
    const auto n = g_titleBarObservedMoveCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    if (n <= 80 || (n % 100) == 0) {
        Wh_Log(L"[tablet-mouse-derived] CTitleBarInvoker::v_ObservedMouseMove #%lu this=%p pt=(%ld,%ld) compat=%d tid=%lu",
               n, pThis, point.x, point.y,
               g_compatActive.load(std::memory_order_acquire) ? 1 : 0, GetCurrentThreadId());
    }
    CTitleBarInvoker_v_ObservedMouseMove_Original(pThis, point);
}

static const GUID kTitleBarDragServiceSid =
    {0x373E56CF, 0x0A1B, 0x4B4A, {0xA1, 0xA4, 0xA4, 0x6B, 0x25, 0xFF, 0xD7, 0xE3}};
static const GUID kTitleBarDragServiceIid =
    {0xAE50431B, 0xF86A, 0x4C3C, {0xB1, 0x1D, 0x29, 0x10, 0xD9, 0x40, 0x76, 0x13}};

HRESULT WINAPI IUnknown_QueryService_TitleBarTrace_Hook(
    IUnknown* punk, REFGUID guidService, REFIID riid, void** ppvOut) {
    ActiveHookGuard hookGuard;
    const bool scoped =
        g_inTitleBarStartDrag &&
        IsEqualGUID(guidService, kTitleBarDragServiceSid) &&
        IsEqualGUID(riid, kTitleBarDragServiceIid);

    unsigned long depth = 0;
    void** providerVtable = nullptr;
    void* providerQi = nullptr;
    HMODULE providerModule = nullptr;
    wchar_t providerModuleName[MAX_PATH] = L"<none>";
    unsigned long long providerQiRva = 0;

    if (scoped) {
        depth = ++g_titleBarQueryDepth;
        providerVtable = punk ? *reinterpret_cast<void***>(punk) : nullptr;
        providerQi = providerVtable ? providerVtable[0] : nullptr;
        if (providerQi &&
            GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                                   GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               reinterpret_cast<LPCWSTR>(providerQi), &providerModule) &&
            providerModule) {
            GetModuleFileNameW(providerModule, providerModuleName,
                               ARRAYSIZE(providerModuleName));
            providerQiRva = static_cast<unsigned long long>(
                reinterpret_cast<uintptr_t>(providerQi) -
                reinterpret_cast<uintptr_t>(providerModule));
        }

        Wh_Log(L"[tablet-mouse-startsvc] QueryService ENTER depth=%lu provider=%p pvtable=%p qi=%p qiModule=%s qiRva=0x%I64X tid=%lu",
               depth, punk, providerVtable, providerQi, providerModuleName,
               providerQiRva, GetCurrentThreadId());
    }

    const HRESULT hr = IUnknown_QueryService_Original(
        punk, guidService, riid, ppvOut);

    if (scoped) {
        const auto n = g_titleBarStartServiceQueryCalls.fetch_add(
                           1, std::memory_order_relaxed) +
                       1;
        void* service = (SUCCEEDED(hr) && ppvOut) ? *ppvOut : nullptr;
        void** vtable = service ? *reinterpret_cast<void***>(service) : nullptr;
        void* slot48 = vtable ? vtable[0x48 / sizeof(void*)] : nullptr;

        g_titleBarStartQuerySeen = true;
        g_titleBarStartQueryHr = hr;
        g_titleBarStartQueryService = service;
        g_titleBarStartSlot48 = slot48;

        HMODULE slotModule = nullptr;
        wchar_t moduleName[MAX_PATH] = L"<none>";
        unsigned long long slotRva = 0;
        if (slot48 &&
            GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                                   GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               reinterpret_cast<LPCWSTR>(slot48), &slotModule) &&
            slotModule) {
            GetModuleFileNameW(slotModule, moduleName, ARRAYSIZE(moduleName));
            slotRva = static_cast<unsigned long long>(
                reinterpret_cast<uintptr_t>(slot48) -
                reinterpret_cast<uintptr_t>(slotModule));
        }

        Wh_Log(L"[tablet-mouse-startsvc] QueryService EXIT #%lu depth=%lu provider=%p pvtable=%p qi=%p qiModule=%s qiRva=0x%I64X hr=0x%08X service=%p vtable=%p slot+0x48=%p module=%s rva=0x%I64X tid=%lu",
               n, depth, punk, providerVtable, providerQi, providerModuleName,
               providerQiRva, static_cast<unsigned>(hr), service, vtable, slot48,
               moduleName, slotRva, GetCurrentThreadId());
        --g_titleBarQueryDepth;
    }

    return hr;
}

HRESULT CTitleBarInvoker_v_StartDrag_Hook(void* pThis, POINT point) {
    ActiveHookGuard hookGuard;
    const auto n = g_titleBarStartDragCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    void* serviceProvider = pThis
                                ? *reinterpret_cast<void**>(
                                      reinterpret_cast<unsigned char*>(pThis) + 0x10)
                                : nullptr;
    Wh_Log(L"[tablet-mouse-derived] CTitleBarInvoker::v_StartDrag #%lu this=%p pt=(%ld,%ld) compat=%d provider=%p tid=%lu ENTER",
           n, pThis, point.x, point.y,
           g_compatActive.load(std::memory_order_acquire) ? 1 : 0,
           serviceProvider, GetCurrentThreadId());
    if (g_traceDesktopDragIdentity.load(std::memory_order_relaxed)) {
        POINT cursor = {};
        GetCursorPos(&cursor);
        LogDesktopWindowIdentity(L"CTitleBarInvoker::v_StartDrag",
                                 WindowFromPoint(cursor), cursor);
    }
    const bool wasInStartDrag = g_inTitleBarStartDrag;
    const bool savedQuerySeen = g_titleBarStartQuerySeen;
    const HRESULT savedQueryHr = g_titleBarStartQueryHr;
    void* const savedQueryService = g_titleBarStartQueryService;
    void* const savedSlot48 = g_titleBarStartSlot48;

    g_inTitleBarStartDrag = true;
    g_titleBarStartQuerySeen = false;
    g_titleBarStartQueryHr = S_OK;
    g_titleBarStartQueryService = nullptr;
    g_titleBarStartSlot48 = nullptr;

    const HRESULT hr = CTitleBarInvoker_v_StartDrag_Original(pThis, point);

    const bool querySeen = g_titleBarStartQuerySeen;
    const HRESULT queryHr = g_titleBarStartQueryHr;
    void* const queryService = g_titleBarStartQueryService;
    void* const slot48 = g_titleBarStartSlot48;

    g_inTitleBarStartDrag = wasInStartDrag;
    g_titleBarStartQuerySeen = savedQuerySeen;
    g_titleBarStartQueryHr = savedQueryHr;
    g_titleBarStartQueryService = savedQueryService;
    g_titleBarStartSlot48 = savedSlot48;

    const wchar_t* stage = L"QUERY-NOT-OBSERVED";
    if (querySeen) {
        stage = FAILED(queryHr) ? L"QUERY-SERVICE" : L"POST-QUERY-SLOT+0x48";
    }

    Wh_Log(L"[tablet-mouse-startsvc] CLASSIFY StartDrag #%lu final=0x%08X stage=%s querySeen=%d queryHr=0x%08X service=%p slot+0x48=%p",
           n, static_cast<unsigned>(hr), stage, querySeen ? 1 : 0,
           static_cast<unsigned>(queryHr), queryService, slot48);
    Wh_Log(L"[tablet-mouse-derived] CTitleBarInvoker::v_StartDrag #%lu EXIT hr=0x%08X serviceQueries=%lu",
           n, static_cast<unsigned>(hr),
           g_titleBarStartServiceQueryCalls.load(std::memory_order_relaxed));
    return hr;
}

HRESULT CTitleBarInvoker_v_ContinueDrag_Hook(void* pThis, POINT point) {
    ActiveHookGuard hookGuard;
    const auto n = g_titleBarContinueDragCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    if (n <= 80 || (n % 100) == 0) {
        Wh_Log(L"[tablet-mouse-derived] CTitleBarInvoker::v_ContinueDrag #%lu this=%p pt=(%ld,%ld) compat=%d tid=%lu ENTER",
               n, pThis, point.x, point.y,
               g_compatActive.load(std::memory_order_acquire) ? 1 : 0, GetCurrentThreadId());
    }
    const HRESULT hr = CTitleBarInvoker_v_ContinueDrag_Original(pThis, point);
    if (n <= 80 || (n % 100) == 0) {
        Wh_Log(L"[tablet-mouse-derived] CTitleBarInvoker::v_ContinueDrag #%lu EXIT hr=0x%08X",
               n, static_cast<unsigned>(hr));
    }
    return hr;
}

HRESULT CTitleBarInvoker_v_CommitDrag_Hook(void* pThis, POINT point) {
    ActiveHookGuard hookGuard;
    const auto n = g_titleBarCommitDragCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    Wh_Log(L"[tablet-mouse-derived] CTitleBarInvoker::v_CommitDrag #%lu this=%p pt=(%ld,%ld) compat=%d tid=%lu ENTER",
           n, pThis, point.x, point.y,
           g_compatActive.load(std::memory_order_acquire) ? 1 : 0, GetCurrentThreadId());
    const HRESULT hr = CTitleBarInvoker_v_CommitDrag_Original(pThis, point);
    Wh_Log(L"[tablet-mouse-derived] CTitleBarInvoker::v_CommitDrag #%lu EXIT hr=0x%08X",
           n, static_cast<unsigned>(hr));
    return hr;
}

HRESULT CTitleBarInvoker_v_CancelDrag_Hook(void* pThis) {
    ActiveHookGuard hookGuard;
    const auto n = g_titleBarCancelDragCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    Wh_Log(L"[tablet-mouse-derived] CTitleBarInvoker::v_CancelDrag #%lu this=%p compat=%d tid=%lu ENTER",
           n, pThis, g_compatActive.load(std::memory_order_acquire) ? 1 : 0,
           GetCurrentThreadId());
    const HRESULT hr = CTitleBarInvoker_v_CancelDrag_Original(pThis);
    Wh_Log(L"[tablet-mouse-derived] CTitleBarInvoker::v_CancelDrag #%lu EXIT hr=0x%08X",
           n, static_cast<unsigned>(hr));
    return hr;
}

void CTaskbarInvoker_v_ObservedMouseButtonDown_Hook(void* pThis, POINT point) {
    ActiveHookGuard hookGuard;
    const auto n = g_taskbarObservedDownCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    Wh_Log(L"[tablet-mouse-derived] CTaskbarInvoker::v_ObservedMouseButtonDown #%lu this=%p pt=(%ld,%ld) compat=%d tid=%lu ENTER",
           n, pThis, point.x, point.y,
           g_compatActive.load(std::memory_order_acquire) ? 1 : 0, GetCurrentThreadId());
    CTaskbarInvoker_v_ObservedMouseButtonDown_Original(pThis, point);
    Wh_Log(L"[tablet-mouse-derived] CTaskbarInvoker::v_ObservedMouseButtonDown #%lu EXIT", n);
}

void CTaskbarInvoker_v_ObservedMouseMove_Hook(void* pThis, POINT point) {
    ActiveHookGuard hookGuard;
    const auto n = g_taskbarObservedMoveCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    if (n <= 40 || (n % 100) == 0) {
        Wh_Log(L"[tablet-mouse-derived] CTaskbarInvoker::v_ObservedMouseMove #%lu this=%p pt=(%ld,%ld) compat=%d tid=%lu",
               n, pThis, point.x, point.y,
               g_compatActive.load(std::memory_order_acquire) ? 1 : 0, GetCurrentThreadId());
    }
    CTaskbarInvoker_v_ObservedMouseMove_Original(pThis, point);
}

void CEdgeUiInput_HandleObservedMouseInput_Hook(void* pThis, bool buttonDown,
                                                POINT point, POINT anchorPoint) {
    ActiveHookGuard hookGuard;
    const auto n = g_mouseHandleObservedCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    if (n <= 40 || (n % 50) == 0) {
        Wh_Log(L"[tablet-mouse] CEdgeUiInput::_HandleObservedMouseInput #%lu this=%p down=%d pt=(%ld,%ld) anchor=(%ld,%ld) compat=%d tid=%lu",
               n, pThis, buttonDown ? 1 : 0, point.x, point.y, anchorPoint.x, anchorPoint.y,
               g_compatActive.load(std::memory_order_acquire) ? 1 : 0, GetCurrentThreadId());
    }
    CEdgeUiInput_HandleObservedMouseInput_Original(pThis, buttonDown, point, anchorPoint);
}

LRESULT CEdgeUiInput_WndProc_Hook(void* pThis, unsigned int msg, UINT_PTR wParam,
                                      LONG_PTR lParam, bool forwarded) {
    ActiveHookGuard hookGuard;
    const bool interesting = (msg >= WM_MOUSEFIRST && msg <= WM_MOUSELAST) ||
                             msg == WM_NCMOUSEMOVE || msg == WM_NCLBUTTONDOWN ||
                             msg == WM_NCLBUTTONUP;
    if (interesting) {
        const auto n = g_mouseWndProcCalls.fetch_add(1, std::memory_order_relaxed) + 1;
        if (n <= 160 || (n % 100) == 0) {
            POINT p{static_cast<short>(LOWORD(static_cast<DWORD_PTR>(lParam))),
                    static_cast<short>(HIWORD(static_cast<DWORD_PTR>(lParam)))};
            Wh_Log(L"[tablet-mouse-winmsg] CEdgeUiInput::_WndProc #%lu this=%p msg=0x%04X wParam=0x%I64X pt=(%ld,%ld) forwarded=%d compat=%d tid=%lu",
                   n, pThis, msg, static_cast<unsigned long long>(wParam), p.x, p.y,
                   forwarded ? 1 : 0,
                   g_compatActive.load(std::memory_order_acquire) ? 1 : 0,
                   GetCurrentThreadId());
        }
    }
    return CEdgeUiInput_WndProc_Original(pThis, msg, wParam, lParam, forwarded);
}

bool CEdgeUiInput_IsTopEdge_Hook(void* pThis) {
    ActiveHookGuard hookGuard;
    const bool real = CEdgeUiInput_IsTopEdge_Original(pThis);
    if (real) return true;

    // Win10 and this Win11 build both implement _IsTopEdge as exactly
    // "edge index == 2 || edge index == 8". The physical top-edge object on
    // Win11 now carries index 3, so _OnMouseDown refuses to arm its private
    // mouse-drag state (byte +0x98) and immediately falls back to _OnMouseMove.
    // Emulate the Win10 result only for the exact object already proven to come
    // from a physical top-edge left-button press.
    if (g_restoreLegacyMouseDrag.load(std::memory_order_relaxed) &&
        g_bridgeLegacyMouseWin32Path.load(std::memory_order_relaxed) &&
        g_compatActive.load(std::memory_order_acquire) &&
        t_legacyMouseBridgeActive &&
        pThis == t_legacyMouseBridgeInput) {
        const auto n =
            g_mouseTopEdgeForces.fetch_add(1, std::memory_order_relaxed) + 1;
        if (n <= 40 || (n % 100) == 0) {
            Wh_Log(L"[tablet-mouse-topedge] force CEdgeUiInput::_IsTopEdge=1 #%lu this=%p bridgePt=(%ld,%ld) tid=%lu",
                   n, pThis, t_legacyMouseBridgeLastPoint.x,
                   t_legacyMouseBridgeLastPoint.y, GetCurrentThreadId());
        }
        return true;
    }

    return false;
}

int CEdgeUiInput_IsCurrentInputFromMouseOrPen_Hook(void* pThis) {
    ActiveHookGuard hookGuard;
    const int result = CEdgeUiInput_IsCurrentInputFromMouseOrPen_Original(pThis);
    const auto n = g_mouseIsMousePenCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    if (n <= 80 || (n % 100) == 0) {
        Wh_Log(L"[tablet-mouse-winmsg] CEdgeUiInput::_IsCurrentInputFromMouseOrPen #%lu this=%p -> %d compat=%d tid=%lu",
               n, pThis, result,
               g_compatActive.load(std::memory_order_acquire) ? 1 : 0,
               GetCurrentThreadId());
    }
    return result;
}

void CEdgeUiInput_OnMouseMove_Hook(void* pThis, POINT point, bool a, bool b) {
    ActiveHookGuard hookGuard;
    const auto n = g_mouseOnMoveCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    if (n <= 160 || (n % 100) == 0) {
        Wh_Log(L"[tablet-mouse-winmsg] CEdgeUiInput::_OnMouseMove #%lu this=%p pt=(%ld,%ld) a=%d b=%d compat=%d tid=%lu",
               n, pThis, point.x, point.y, a ? 1 : 0, b ? 1 : 0,
               g_compatActive.load(std::memory_order_acquire) ? 1 : 0,
               GetCurrentThreadId());
    }
    CEdgeUiInput_OnMouseMove_Original(pThis, point, a, b);
}

HRESULT CEdgeUiInput_MouseMoveToCornerOrEdge_Hook(void* pThis, int cornerOrEdge,
                                                   POINT point, bool a, bool b, bool c) {
    ActiveHookGuard hookGuard;
    const auto n = g_mouseMoveToEdgeCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    Wh_Log(L"[tablet-mouse-winmsg] CEdgeUiInput::_MouseMoveToCornerOrEdge #%lu this=%p edge=%d pt=(%ld,%ld) a=%d b=%d c=%d compat=%d ENTER tid=%lu",
           n, pThis, cornerOrEdge, point.x, point.y, a ? 1 : 0, b ? 1 : 0, c ? 1 : 0,
           g_compatActive.load(std::memory_order_acquire) ? 1 : 0, GetCurrentThreadId());
    const HRESULT hr = CEdgeUiInput_MouseMoveToCornerOrEdge_Original(pThis, cornerOrEdge,
                                                                     point, a, b, c);
    Wh_Log(L"[tablet-mouse-winmsg] CEdgeUiInput::_MouseMoveToCornerOrEdge #%lu EXIT hr=0x%08X",
           n, static_cast<unsigned>(hr));
    return hr;
}

HRESULT CEdgeUiManager_MouseHitCornerOrEdge_Hook(void* pThis, void* edgeInput,
                                                  bool a, bool b, POINT point,
                                                  bool* outHit, void** outInvoker) {
    ActiveHookGuard hookGuard;
    const auto n = g_mouseManagerHitCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    Wh_Log(L"[tablet-mouse-winmsg] CEdgeUiManager::MouseHitCornerOrEdge #%lu edgeInput=%p a=%d b=%d pt=(%ld,%ld) compat=%d ENTER tid=%lu",
           n, edgeInput, a ? 1 : 0, b ? 1 : 0, point.x, point.y,
           g_compatActive.load(std::memory_order_acquire) ? 1 : 0, GetCurrentThreadId());

    const bool oldScopeActive = t_mouseHitScopeActive;
    const bool oldScopePhysicalTop = t_mouseHitScopePhysicalTop;
    void* const oldScopeEdgeInput = t_mouseHitScopeEdgeInput;

    t_mouseHitScopeActive = true;
    t_mouseHitScopePhysicalTop = IsPointAtMonitorTopEdge(point);
    t_mouseHitScopeEdgeInput = edgeInput;

    const HRESULT hr = CEdgeUiManager_MouseHitCornerOrEdge_Original(
        pThis, edgeInput, a, b, point, outHit, outInvoker);

    t_mouseHitScopeActive = oldScopeActive;
    t_mouseHitScopePhysicalTop = oldScopePhysicalTop;
    t_mouseHitScopeEdgeInput = oldScopeEdgeInput;

    Wh_Log(L"[tablet-mouse-winmsg] CEdgeUiManager::MouseHitCornerOrEdge #%lu EXIT hr=0x%08X hit=%d invoker=%p physicalTop=%d",
           n, static_cast<unsigned>(hr), outHit ? (*outHit ? 1 : 0) : -1,
           outInvoker ? *outInvoker : nullptr,
           IsPointAtMonitorTopEdge(point) ? 1 : 0);
    return hr;
}

HRESULT CEdgeInvoker_HitCornerOrEdge_Hook(void* pThis, int cornerOrEdge, POINT point,
                                           int* notification, int arg) {
    ActiveHookGuard hookGuard;
    const auto n = g_mouseInvokerHitCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    Wh_Log(L"[tablet-mouse-winmsg] CEdgeInvoker::HitCornerOrEdge #%lu this=%p edge=%d pt=(%ld,%ld) arg=%d compat=%d ENTER tid=%lu",
           n, pThis, cornerOrEdge, point.x, point.y, arg,
           g_compatActive.load(std::memory_order_acquire) ? 1 : 0, GetCurrentThreadId());
    const HRESULT hr = CEdgeInvoker_HitCornerOrEdge_Original(pThis, cornerOrEdge,
                                                             point, notification, arg);
    Wh_Log(L"[tablet-mouse-winmsg] CEdgeInvoker::HitCornerOrEdge #%lu EXIT hr=0x%08X notification=%d",
           n, static_cast<unsigned>(hr), notification ? *notification : -1);
    return hr;
}

HRESULT CTitleBarInvoker_v_Invoke_Hook(void* pThis, bool a, POINT point, int rawType) {
    ActiveHookGuard hookGuard;
    const auto n = g_titleBarInvokeCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    Wh_Log(L"[tablet-mouse-winmsg] CTitleBarInvoker::v_Invoke #%lu this=%p a=%d pt=(%ld,%ld) rawType=%d compat=%d ENTER tid=%lu",
           n, pThis, a ? 1 : 0, point.x, point.y, rawType,
           g_compatActive.load(std::memory_order_acquire) ? 1 : 0, GetCurrentThreadId());
    const HRESULT hr = CTitleBarInvoker_v_Invoke_Original(pThis, a, point, rawType);
    Wh_Log(L"[tablet-mouse-winmsg] CTitleBarInvoker::v_Invoke #%lu EXIT hr=0x%08X",
           n, static_cast<unsigned>(hr));
    // a: 1 slides the title bar down, 0 dismisses it.
    if (SUCCEEDED(hr) && UwpTopEdgeStripActive()) {
        NoteUwpTitleBarShown(a, a ? L"invoked" : L"dismissed");
    }
    return hr;
}

void CEdgeUiInput_OnMouseDown_Hook(void* pThis, POINT point, bool fromRawInput) {
    ActiveHookGuard hookGuard;
    const auto n = g_mouseOnDownCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    Wh_Log(L"[tablet-mouse] CEdgeUiInput::_OnMouseDown #%lu this=%p pt=(%ld,%ld) raw=%d compat=%d tid=%lu",
           n, pThis, point.x, point.y, fromRawInput ? 1 : 0,
           g_compatActive.load(std::memory_order_acquire) ? 1 : 0, GetCurrentThreadId());
    CEdgeUiInput_OnMouseDown_Original(pThis, point, fromRawInput);
}

void CEdgeUiInput_OnMouseUp_Hook(void* pThis, POINT point) {
    ActiveHookGuard hookGuard;
    const auto n = g_mouseOnUpCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    Wh_Log(L"[tablet-mouse] CEdgeUiInput::_OnMouseUp #%lu this=%p pt=(%ld,%ld) compat=%d tid=%lu",
           n, pThis, point.x, point.y,
           g_compatActive.load(std::memory_order_acquire) ? 1 : 0, GetCurrentThreadId());

    if (t_legacyMouseBridgeActive && pThis == t_legacyMouseBridgeInput) {
        t_legacyMouseBridgeActive = false;
        t_legacyMouseBridgeInput = nullptr;
        t_legacyMouseBridgeLastPoint = point;
        Wh_Log(L"[tablet-mouse-bridge] native _OnMouseUp observed; bridge state cleared tid=%lu",
               GetCurrentThreadId());
    }

    CEdgeUiInput_OnMouseUp_Original(pThis, point);
}

bool __cdecl Twinui_TabletModeHelpers_IsTabletMode_EdgeScoped_Hook() {
    ActiveHookGuard hookGuard;
    const bool real = Twinui_TabletModeHelpers_IsTabletMode_Original();
    if (!g_restoreLegacyEdgeSwipeGate.load(std::memory_order_relaxed) ||
        !g_compatActive.load(std::memory_order_acquire) || !g_twinui) {
        return real;
    }

    const auto caller = reinterpret_cast<uintptr_t>(__builtin_return_address(0));
    const auto base = reinterpret_cast<uintptr_t>(g_twinui);
    const uintptr_t rva = caller - base;
    const uintptr_t function = FunctionStartOf(__builtin_return_address(0));
    const bool edgeLayout = function && function == g_twinuiCallers.layoutEdgeUiInputs;
    const bool edgeUpdate = function && function == g_twinuiCallers.edgePointerUpdate;
    if (!edgeLayout && !edgeUpdate) return real;

    const auto n = g_edgeTabletGateForcedCalls.fetch_add(
                       1, std::memory_order_relaxed) + 1;
    if (n <= 40 || g_verbose.load(std::memory_order_relaxed)) {
        Wh_Log(L"[tablet-edge-gate] force TabletModeHelpers::IsTabletMode=1 #%lu caller=%s rva=0x%I64X real=%d tid=%lu",
               n, edgeLayout ? L"CEdgeUiManager::_LayoutEdgeUiInputs"
                             : L"CEdgeUiInput::_OnPointerUpdate",
               static_cast<unsigned long long>(rva), real ? 1 : 0,
               GetCurrentThreadId());
    }
    return true;
}

bool TitlebarOverlay_ShouldForce() {
    return g_restoreTabletTitlebarOverlay.load(std::memory_order_relaxed) &&
           g_compatActive.load(std::memory_order_acquire);
}

bool __cdecl Twinui_TitlebarOverlayHelpers_OverlayTitlebarsInTabletMode_Hook() {
    ActiveHookGuard hookGuard;
    const bool real =
        Twinui_TitlebarOverlayHelpers_OverlayTitlebarsInTabletMode_Original();
    if (!TitlebarOverlay_ShouldForce()) {
        return real;
    }

    const auto n = g_titlebarOverlayForcedCalls.fetch_add(
                       1, std::memory_order_relaxed) + 1;
    if (n <= 20 || g_verbose.load(std::memory_order_relaxed)) {
        Wh_Log(L"[tablet-titlebar] twinui OverlayTitlebarsInTabletMode -> 1 #%lu real=%d tid=%lu",
               n, real ? 1 : 0, GetCurrentThreadId());
    }
    return true;
}

bool __cdecl Pcshell_TitlebarOverlayHelpers_OverlayTitlebarsInTabletMode_Hook() {
    ActiveHookGuard hookGuard;
    const bool real =
        Pcshell_TitlebarOverlayHelpers_OverlayTitlebarsInTabletMode_Original();
    if (!TitlebarOverlay_ShouldForce()) {
        return real;
    }

    const auto n = g_titlebarOverlayForcedCalls.fetch_add(
                       1, std::memory_order_relaxed) + 1;
    if (n <= 20 || g_verbose.load(std::memory_order_relaxed)) {
        Wh_Log(L"[tablet-titlebar] pcshell OverlayTitlebarsInTabletMode -> 1 #%lu real=%d tid=%lu",
               n, real ? 1 : 0, GetCurrentThreadId());
    }
    return true;
}

uint64_t __cdecl ViewPresentationMediator_ComputeMaskAndFeatures_Hook(
    unsigned int scenario) {
    ActiveHookGuard hookGuard;
    uint64_t packed =
        ViewPresentationMediator_ComputeMaskAndFeatures_Original(scenario);

    const uint32_t nativeMask = static_cast<uint32_t>(packed);
    const uint32_t nativeFeatures = static_cast<uint32_t>(packed >> 32);
    uint32_t features = nativeFeatures;

    if (g_restoreLegacyWindowManagementProfile.load(std::memory_order_relaxed) &&
        g_compatActive.load(std::memory_order_acquire) &&
        (scenario & 0x1u) != 0) {
        // Later Win10 Tablet scenario 1 uses low byte 0xBF:
        // feature 0x80 ON, feature 0x40 OFF. Preserve every other native bit.
        features = (features | 0x80u) & ~0x40u;

        if (features != nativeFeatures) {
            const auto n = g_windowManagementProfileAdjustments.fetch_add(
                               1, std::memory_order_relaxed) + 1;
            if (n <= 40 || g_verbose.load(std::memory_order_relaxed)) {
                Wh_Log(L"[tablet-window-profile] #%lu scenario=0x%X mask=0x%08X features native=0x%08X -> 0x%08X compat=1 tid=%lu",
                       n, scenario, nativeMask, nativeFeatures, features,
                       GetCurrentThreadId());
            }
        }
    }

    return static_cast<uint64_t>(nativeMask) |
           (static_cast<uint64_t>(features) << 32);
}

HRESULT CEdgeUiManager_LayoutEdgeUiInputs_Hook(void* pThis, int reason) {
    ActiveHookGuard hookGuard;
    const auto n = g_edgeLayoutCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    if (n <= 30 || g_verbose.load(std::memory_order_relaxed)) {
        Wh_Log(L"[tablet-edge] CEdgeUiManager::_LayoutEdgeUiInputs #%lu reason=%d compat=%d ENTER tid=%lu",
               n, reason,
               g_compatActive.load(std::memory_order_acquire) ? 1 : 0,
               GetCurrentThreadId());
    }
    const HRESULT hr = CEdgeUiManager_LayoutEdgeUiInputs_Original(pThis, reason);
    if (n <= 30 || g_verbose.load(std::memory_order_relaxed)) {
        Wh_Log(L"[tablet-edge] CEdgeUiManager::_LayoutEdgeUiInputs #%lu EXIT hr=0x%08X",
               n, static_cast<unsigned>(hr));
    }
    return hr;
}

void CEdgeUiInput_OnPointerDown_Hook(
    void* pThis, unsigned int pointerId, POINT point, bool isPrimary) {
    ActiveHookGuard hookGuard;
    const auto n = g_edgePointerDownCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    Wh_Log(L"[tablet-edge] CEdgeUiInput::_OnPointerDown #%lu this=%p id=%u pt=(%ld,%ld) primary=%d compat=%d tid=%lu",
           n, pThis, pointerId, point.x, point.y, isPrimary ? 1 : 0,
           g_compatActive.load(std::memory_order_acquire) ? 1 : 0,
           GetCurrentThreadId());
    CEdgeUiInput_OnPointerDown_Original(
        pThis, pointerId, point, isPrimary);
}

void CEdgeUiInput_OnPointerUpdate_Hook(
    void* pThis, unsigned int pointerId, POINT point) {
    ActiveHookGuard hookGuard;
    const auto n =
        g_edgePointerUpdateCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    if (n <= 50 || g_verbose.load(std::memory_order_relaxed)) {
        Wh_Log(L"[tablet-edge] CEdgeUiInput::_OnPointerUpdate #%lu this=%p id=%u pt=(%ld,%ld) compat=%d tid=%lu",
               n, pThis, pointerId, point.x, point.y,
               g_compatActive.load(std::memory_order_acquire) ? 1 : 0,
               GetCurrentThreadId());
    }
    CEdgeUiInput_OnPointerUpdate_Original(pThis, pointerId, point);
}

void CEdgeUiInput_OnPointerUp_Hook(
    void* pThis, unsigned int pointerId, POINT point) {
    ActiveHookGuard hookGuard;
    const auto n = g_edgePointerUpCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    Wh_Log(L"[tablet-edge] CEdgeUiInput::_OnPointerUp #%lu this=%p id=%u pt=(%ld,%ld) compat=%d tid=%lu",
           n, pThis, pointerId, point.x, point.y,
           g_compatActive.load(std::memory_order_acquire) ? 1 : 0,
           GetCurrentThreadId());
    CEdgeUiInput_OnPointerUp_Original(pThis, pointerId, point);
}

struct ExactHook {
    PCWSTR decoratedName;
    void* hook;
    void** original;
    PCWSTR shortName;
    bool installed;
};

// While a SymbolCacheScope is open, the first pass over a DLL keeps every
// symbol's name hash and address, and later passes look names up there
// instead of walking all of the DLL's symbols again. Each walk takes 0.3-0.6 s
// on 26200, and mod init in a starting shell made about eight of them (TM13).
// The cache is freed when the outermost scope closes.
struct CachedSymbol {
    uint64_t hash;
    size_t length;
    void* address;
};

struct ModuleSymbolCache {
    HMODULE module;
    // Sorted by hash and length; symbols with the same name keep walk order.
    std::vector<CachedSymbol> symbols;
};

SRWLOCK g_symbolCacheLock = SRWLOCK_INIT;
int g_symbolCacheScopes = 0;
std::vector<ModuleSymbolCache> g_symbolCaches;

uint64_t HashSymbolName(PCWSTR name) {
    uint64_t hash = 14695981039346656037ULL;  // FNV-1a
    for (; *name; ++name) {
        hash ^= static_cast<uint16_t>(*name);
        hash *= 1099511628211ULL;
    }
    return hash;
}

bool CachedSymbolLess(const CachedSymbol& a, const CachedSymbol& b) {
    return a.hash != b.hash ? a.hash < b.hash : a.length < b.length;
}

class SymbolCacheScope {
public:
    SymbolCacheScope() {
        AcquireSRWLockExclusive(&g_symbolCacheLock);
        ++g_symbolCacheScopes;
        ReleaseSRWLockExclusive(&g_symbolCacheLock);
    }
    ~SymbolCacheScope() {
        AcquireSRWLockExclusive(&g_symbolCacheLock);
        if (--g_symbolCacheScopes == 0) {
            std::vector<ModuleSymbolCache>().swap(g_symbolCaches);
        }
        ReleaseSRWLockExclusive(&g_symbolCacheLock);
    }
    SymbolCacheScope(const SymbolCacheScope&) = delete;
    SymbolCacheScope& operator=(const SymbolCacheScope&) = delete;
};

// Called with g_symbolCacheLock held.
const ModuleSymbolCache* GetModuleSymbolCache(HMODULE module,
                                              PCWSTR moduleName) {
    for (const ModuleSymbolCache& cache : g_symbolCaches) {
        if (cache.module == module) return &cache;
    }

    WH_FIND_SYMBOL_OPTIONS options{};
    options.optionsSize = sizeof(options);
    options.noUndecoratedSymbols = TRUE;
    WH_FIND_SYMBOL symbol{};
    HANDLE search = Wh_FindFirstSymbol(module, &options, &symbol);
    if (!search) return nullptr;

    ModuleSymbolCache cache{module, {}};
    do {
        PCWSTR decorated = symbol.symbolDecorated;
        if (!decorated || !*decorated) decorated = symbol.symbol;
        if (!decorated || !*decorated) continue;
        cache.symbols.push_back(
            {HashSymbolName(decorated), wcslen(decorated), symbol.address});
    } while (Wh_FindNextSymbol(search, &symbol));
    Wh_FindCloseSymbol(search);

    std::stable_sort(cache.symbols.begin(), cache.symbols.end(),
                     CachedSymbolLess);
    Wh_Log(L"[tablet-compat] read %Iu symbols of %s once for this and later passes",
           cache.symbols.size(), moduleName);
    g_symbolCaches.push_back(std::move(cache));
    return &g_symbolCaches.back();
}

// Returns true when it installed a hook. An entry without a hook only records
// the symbol's address (a lookup made in the same pass).
bool InstallOneExactHook(ExactHook& h, void* address) {
    if (!h.hook) {
        *h.original = address;
        h.installed = true;
        return false;
    }
    if (Wh_SetFunctionHook(address, h.hook, h.original)) {
        h.installed = true;
        Wh_Log(L"[tablet-compat] hooked %s at %p", h.shortName, address);
        return true;
    }
    Wh_Log(L"[tablet-compat] found %s but hook installation failed",
           h.shortName);
    return false;
}

size_t InstallExactHooks(HMODULE module, ExactHook* hooks, size_t hookCount,
                         PCWSTR moduleName) {
    if (!module) return 0;

    AcquireSRWLockExclusive(&g_symbolCacheLock);
    const ModuleSymbolCache* cache =
        g_symbolCacheScopes > 0 ? GetModuleSymbolCache(module, moduleName)
                                : nullptr;
    if (cache) {
        size_t installed = 0;
        for (size_t i = 0; i < hookCount; ++i) {
            ExactHook& h = hooks[i];
            if (h.installed || !h.decoratedName) continue;

            // The n-th entry naming a symbol takes the n-th symbol of that
            // name, as the walk did.
            size_t occurrence = 0;
            for (size_t j = 0; j < i; ++j) {
                if (hooks[j].decoratedName &&
                    wcscmp(hooks[j].decoratedName, h.decoratedName) == 0) {
                    ++occurrence;
                }
            }
            const CachedSymbol key{HashSymbolName(h.decoratedName),
                                   wcslen(h.decoratedName), nullptr};
            void* address = nullptr;
            for (auto it = std::lower_bound(cache->symbols.begin(),
                                            cache->symbols.end(), key,
                                            CachedSymbolLess);
                 it != cache->symbols.end() && it->hash == key.hash &&
                 it->length == key.length;
                 ++it) {
                if (occurrence-- == 0) {
                    address = it->address;
                    break;
                }
            }
            if (address && InstallOneExactHook(h, address)) ++installed;
        }
        ReleaseSRWLockExclusive(&g_symbolCacheLock);
        return installed;
    }
    ReleaseSRWLockExclusive(&g_symbolCacheLock);

    WH_FIND_SYMBOL_OPTIONS options{};
    options.optionsSize = sizeof(options);
    options.noUndecoratedSymbols = TRUE;

    WH_FIND_SYMBOL symbol{};
    HANDLE search = Wh_FindFirstSymbol(module, &options, &symbol);
    if (!search) {
        Wh_Log(L"[tablet-compat] symbol enumeration failed for %s", moduleName);
        return 0;
    }

    size_t installed = 0;
    do {
        PCWSTR decorated = symbol.symbolDecorated;
        if (!decorated || !*decorated) decorated = symbol.symbol;
        if (!decorated || !*decorated) continue;

        for (size_t i = 0; i < hookCount; ++i) {
            auto& h = hooks[i];
            if (h.installed || wcscmp(decorated, h.decoratedName) != 0) continue;
            if (InstallOneExactHook(h, symbol.address)) ++installed;
            break;
        }
    } while (Wh_FindNextSymbol(search, &symbol));

    Wh_FindCloseSymbol(search);
    return installed;
}

// Reads the layout of the loaded twinui.pcshell.dll, once. Called before the
// hooks that use it are installed.
void EnsurePcshellLayout() {
    static std::atomic<bool> started{false};
    if (g_pcshellLayoutRead.load(std::memory_order_acquire)) return;
    HMODULE pcshell = GetModuleHandleW(L"twinui.pcshell.dll");
    IMAGE_NT_HEADERS* nt = GetImageNtHeaders(pcshell);
    if (!nt || started.exchange(true)) return;

    if (IsValidated25H2PcshellLoaded()) {
        g_pcshellLayout = kValidatedPcshellLayout;
        g_pcshellLayoutRead.store(true, std::memory_order_release);
        return;
    }

    void* found[11] = {};
    ExactHook lookups[] = {
        {L"?MoveSizeAttempted@TabletModeViewManager@@UEAAJPEAUIApplicationView@@W4MOVE_SIZE_TYPE@@@Z",
         nullptr, &found[0], L"", false},
        {L"?StartDrag@TabletModeViewManager@@UEAAJUtagPOINT@@@Z", nullptr, &found[1], L"",
         false},
        {L"?ShowStartView@XamlLauncher@@UEAAJW4IMMERSIVELAUNCHERSHOWMETHOD@@W4IMMERSIVELAUNCHERSHOWFLAGS@@@Z",
         nullptr, &found[2], L"", false},
        {L"?IsForegroundOnLockZBand@ImmersiveMonitorHelper@@QEBA_NXZ", nullptr, &found[3],
         L"", false},
        {L"?v_DismissView@XamlSnapAssistViewHost@@MEAAXXZ", nullptr, &found[4], L"", false},
        {L"?Initialize@GuidedSnapAssistData@@AEAAXAEBV?$vector@V?$ComPtr@UISnappedWindow@@@WRL@Microsoft@@V?$allocator@V?$ComPtr@UISnappedWindow@@@WRL@Microsoft@@@std@@@std@@AEBV?$deque@UtagRECT@@V?$allocator@UtagRECT@@@std@@@3@AEBUCRect@Geometry@@H@Z",
         nullptr, &found[5], L"", false},
        {L"?v_TryBack@UwpWindowWrapper@@EEAAXPEAPEAU?$IAsyncOperation@_N@Foundation@Windows@@@Z",
         nullptr, &found[6], L"", false},
        {L"?CreateDesktopW@VirtualDesktopController@@UEAAJPEAPEAUIVirtualDesktop@Multitasking@ComposableShell@Internal@Windows@@@Z",
         nullptr, &found[7], L"", false},
        {L"?EnableShellWindowManagementBehavior@CPrivilegedArrangementOperations@@EEAAHPEAUHWND__@@W4__MIDL___MIDL_itf_privilegedoperations_0000_0004_0001@@1@Z",
         nullptr, &found[8], L"", false},
        {L"?CreateDesktopW@VirtualDesktopController@@UEAAJ_KPEAPEAUIVirtualDesktop@Multitasking@ComposableShell@Internal@Windows@@@Z",
         nullptr, &found[9], L"", false},
        {L"?InitAppResizeData@AppResizeView@@AEAAJAEBUCPoint@Geometry@@@Z", nullptr,
         &found[10], L"", false},
    };
    InstallExactHooks(pcshell, lookups, ARRAYSIZE(lookups), L"twinui.pcshell.dll");
    g_pcshellLayout.desktopsPerMonitor = !found[7] && found[9];
    const auto rva = [&](int i) -> uintptr_t {
        return found[i] ? reinterpret_cast<uintptr_t>(found[i]) -
                              reinterpret_cast<uintptr_t>(pcshell)
                        : 0;
    };
    const PcshellSymbols symbols{rva(0), rva(1), rva(2), rva(3), rva(4),
                                 rva(5), rva(6), found[7] ? rva(7) : rva(9), rva(8),
                                 rva(10)};
    CodeImage image;
    if (OpenCodeImage(nt, reinterpret_cast<const BYTE*>(pcshell), &image)) {
        ReadPcshellLayout(image, symbols, &g_pcshellLayout);
    }
    const PcshellLayout& layout = g_pcshellLayout;
    Wh_Log(L"[tablet-pcshell] layout read from the code: move/size vtable +0x%I64X@%I64X, drag vtable +0x%I64X@%I64X, lock band helper %I64X, Snap Assist state %I64X, guided data %I64X/%I64X, Back view %I64X, desktops %I64X/%I64X, marks +0x%I64X, resize data %I64X",
           static_cast<unsigned long long>(layout.moveSizeVtable),
           static_cast<unsigned long long>(layout.moveSizeInterface),
           static_cast<unsigned long long>(layout.dragVtable),
           static_cast<unsigned long long>(layout.dragInterface),
           static_cast<unsigned long long>(layout.launcherLockBandHelper),
           static_cast<unsigned long long>(layout.snapHostState),
           static_cast<unsigned long long>(layout.guidedForeground),
           static_cast<unsigned long long>(layout.guidedSideTaken),
           static_cast<unsigned long long>(layout.uwpWrapperView),
           static_cast<unsigned long long>(layout.desktopManager),
           static_cast<unsigned long long>(layout.desktopAdapter),
           static_cast<unsigned long long>(layout.arrangementEnable),
           static_cast<unsigned long long>(layout.appResizeData));
    g_pcshellLayoutRead.store(true, std::memory_order_release);
}

bool InstallTabletWindowGestureTraceHooks() {
    if (!g_traceLegacyTabletWindowGestures.load(std::memory_order_relaxed)) {
        Wh_Log(L"[tablet-gesture] tracer disabled by setting");
        return true;
    }

    HMODULE pcshell = GetModuleHandleW(L"twinui.pcshell.dll");
    if (!pcshell) {
        Wh_Log(L"[tablet-gesture] twinui.pcshell.dll isn't loaded yet; tracer not installed");
        return false;
    }

    ExactHook hooks[] = {
        {L"?RuntimeClassInitialize@TabletModeInputHandler@@QEAAJW4SHOW_WINDOW_ARRANGEMENT_VIEW_SOURCE@@PEAUITabletModeInputCallback@@@Z",
         reinterpret_cast<void*>(&TabletModeInputHandler_RuntimeClassInitialize_Hook),
         reinterpret_cast<void**>(&TabletModeInputHandler_RuntimeClassInitialize_Original),
         L"TabletModeInputHandler::RuntimeClassInitialize", false},
        {L"?PointerDown@TabletModeInputHandler@@UEAAXIUtagPOINT@@@Z",
         reinterpret_cast<void*>(&TabletModeInputHandler_PointerDown_Hook),
         reinterpret_cast<void**>(&TabletModeInputHandler_PointerDown_Original),
         L"TabletModeInputHandler::PointerDown", false},
        {L"?PointerUpdate@TabletModeInputHandler@@UEAAXIUtagPOINT@@@Z",
         reinterpret_cast<void*>(&TabletModeInputHandler_PointerUpdate_Hook),
         reinterpret_cast<void**>(&TabletModeInputHandler_PointerUpdate_Original),
         L"TabletModeInputHandler::PointerUpdate", false},
        {L"?PointerUp@TabletModeInputHandler@@UEAAXIUtagPOINT@@@Z",
         reinterpret_cast<void*>(&TabletModeInputHandler_PointerUp_Hook),
         reinterpret_cast<void**>(&TabletModeInputHandler_PointerUp_Original),
         L"TabletModeInputHandler::PointerUp", false},
        {L"?StartSwipe@TabletModeViewManager@@UEAAJIUtagPOINT@@@Z",
         reinterpret_cast<void*>(&TabletModeViewManager_StartSwipe_Hook),
         reinterpret_cast<void**>(&TabletModeViewManager_StartSwipe_Original),
         L"TabletModeViewManager::StartSwipe", false},
        {L"?StartExtendedSwipe@TabletModeViewManager@@UEAAJUtagPOINT@@I0@Z",
         reinterpret_cast<void*>(&TabletModeViewManager_StartExtendedSwipe_Hook),
         reinterpret_cast<void**>(&TabletModeViewManager_StartExtendedSwipe_Original),
         L"TabletModeViewManager::StartExtendedSwipe", false},
        {L"?ContinueSwipe@TabletModeViewManager@@UEAAJIUtagPOINT@@@Z",
         reinterpret_cast<void*>(&TabletModeViewManager_ContinueSwipe_Hook),
         reinterpret_cast<void**>(&TabletModeViewManager_ContinueSwipe_Original),
         L"TabletModeViewManager::ContinueSwipe", false},
        {L"?CommitSwipe@TabletModeViewManager@@UEAAJIUtagPOINT@@@Z",
         reinterpret_cast<void*>(&TabletModeViewManager_CommitSwipe_Hook),
         reinterpret_cast<void**>(&TabletModeViewManager_CommitSwipe_Original),
         L"TabletModeViewManager::CommitSwipe", false},
        {L"?CancelSwipe@TabletModeViewManager@@UEAAJXZ",
         reinterpret_cast<void*>(&TabletModeViewManager_CancelSwipe_Hook),
         reinterpret_cast<void**>(&TabletModeViewManager_CancelSwipe_Original),
         L"TabletModeViewManager::CancelSwipe", false},
        {L"?StartDrag@TabletModeViewManager@@UEAAJUtagPOINT@@@Z",
         reinterpret_cast<void*>(&TabletModeViewManager_StartDrag_Hook),
         reinterpret_cast<void**>(&TabletModeViewManager_StartDrag_Original),
         L"TabletModeViewManager::StartDrag", false},
        {L"?ContinueDrag@TabletModeViewManager@@UEAAJUtagPOINT@@@Z",
         reinterpret_cast<void*>(&TabletModeViewManager_ContinueDrag_Hook),
         reinterpret_cast<void**>(&TabletModeViewManager_ContinueDrag_Original),
         L"TabletModeViewManager::ContinueDrag", false},
        {L"?CommitDrag@TabletModeViewManager@@UEAAJUtagPOINT@@@Z",
         reinterpret_cast<void*>(&TabletModeViewManager_CommitDrag_Hook),
         reinterpret_cast<void**>(&TabletModeViewManager_CommitDrag_Original),
         L"TabletModeViewManager::CommitDrag", false},
        {L"?CancelDrag@TabletModeViewManager@@UEAAJXZ",
         reinterpret_cast<void*>(&TabletModeViewManager_CancelDrag_Hook),
         reinterpret_cast<void**>(&TabletModeViewManager_CancelDrag_Original),
         L"TabletModeViewManager::CancelDrag", false},
        {L"?ShowAppResizeView@TabletModeViewManager@@UEAAJPEAUIApplicationView@@W4MOVE_SIZE_TYPE@@UtagPOINT@@@Z",
         reinterpret_cast<void*>(&TabletModeViewManager_ShowAppResizeView_Hook),
         reinterpret_cast<void**>(&TabletModeViewManager_ShowAppResizeView_Original),
         L"TabletModeViewManager::ShowAppResizeView", false},
        {L"?MoveSizeAttempted@TabletModeViewManager@@UEAAJPEAUIApplicationView@@W4MOVE_SIZE_TYPE@@@Z",
         reinterpret_cast<void*>(&TabletModeViewManager_MoveSizeAttempted_Hook),
         reinterpret_cast<void**>(&TabletModeViewManager_MoveSizeAttempted_Original),
         L"TabletModeViewManager::MoveSizeAttempted", false},
        {L"?SnapToLocation@SnapServiceProvider@@UEAAJPEAUIApplicationView@@W4SNAP_LOCATION@@W4SNAP_TO_LOCATION_FLAGS@@PEAUtagRECT@@@Z",
         reinterpret_cast<void*>(&SnapServiceProvider_SnapToLocation_Hook),
         reinterpret_cast<void**>(&SnapServiceProvider_SnapToLocation_Original),
         L"SnapServiceProvider::SnapToLocation", false},
        {L"?HandleTabletModeSnapping@SnapServiceProvider@@AEAAJPEAUIApplicationView@@W4SNAP_LOCATION@@PEAUtagRECT@@@Z",
         reinterpret_cast<void*>(&SnapServiceProvider_HandleTabletModeSnapping_Hook),
         reinterpret_cast<void**>(&SnapServiceProvider_HandleTabletModeSnapping_Original),
         L"SnapServiceProvider::HandleTabletModeSnapping", false},
        {L"?HandleDesktopModeSnapping@SnapServiceProvider@@AEAAJPEAUIApplicationView@@W4SNAP_LOCATION@@W4SNAP_TO_LOCATION_FLAGS@@PEAUtagRECT@@@Z",
         reinterpret_cast<void*>(&SnapServiceProvider_HandleDesktopModeSnapping_Hook),
         reinterpret_cast<void**>(&SnapServiceProvider_HandleDesktopModeSnapping_Original),
         L"SnapServiceProvider::HandleDesktopModeSnapping", false},
        {L"?ShowSnapAssist@TabletModePositioner@@AEAAJXZ",
         reinterpret_cast<void*>(&TabletModePositioner_ShowSnapAssist_Hook),
         reinterpret_cast<void**>(&TabletModePositioner_ShowSnapAssist_Original),
         L"TabletModePositioner::ShowSnapAssist", false},
        {L"?CreateWindowArrangementViewForDrag@TabletModeViewManager@@UEAAJPEAUIApplicationView@@PEAPEAUIUnknown@@@Z",
         reinterpret_cast<void*>(&TabletModeViewManager_CreateWindowArrangementViewForDrag_Hook),
         reinterpret_cast<void**>(&TabletModeViewManager_CreateWindowArrangementViewForDrag_Original),
         L"TabletModeViewManager::CreateWindowArrangementViewForDrag", false},
        {L"?OnMoveSizeAttempted@ViewPresentationMediator@@UEAAXPEAUHWND__@@PEAUIApplicationView@@KK@Z",
         reinterpret_cast<void*>(&ViewPresentationMediator_OnMoveSizeAttempted_Hook),
         reinterpret_cast<void**>(&ViewPresentationMediator_OnMoveSizeAttempted_Original),
         L"ViewPresentationMediator::OnMoveSizeAttempted", false},
        {L"?OnMoveSizeAttempted@TabletModePositionerManager@@UEAAXPEAUHWND__@@PEAUIApplicationView@@KK@Z",
         reinterpret_cast<void*>(&TabletModePositionerManager_OnMoveSizeAttempted_Hook),
         reinterpret_cast<void**>(&TabletModePositionerManager_OnMoveSizeAttempted_Original),
         L"TabletModePositionerManager::OnMoveSizeAttempted", false},
        {L"?TabletModeChanged@ShellPositionerManager@@UEAAJW4_TABLETMODESTATE@@@Z",
         reinterpret_cast<void*>(&ShellPositionerManager_TabletModeChanged_Hook),
         reinterpret_cast<void**>(&ShellPositionerManager_TabletModeChanged_Original),
         L"ShellPositionerManager::TabletModeChanged", false},
        {L"?TabletModeChanged@TabletModePositioner@@UEAAJW4_TABLETMODESTATE@@@Z",
         reinterpret_cast<void*>(&TabletModePositioner_TabletModeChanged_Hook),
         reinterpret_cast<void**>(&TabletModePositioner_TabletModeChanged_Original),
         L"TabletModePositioner::TabletModeChanged", false},
        {L"?TabletModeChanged@CDesktopPositioner@@UEAAJW4_TABLETMODESTATE@@@Z",
         reinterpret_cast<void*>(&CDesktopPositioner_TabletModeChanged_Hook),
         reinterpret_cast<void**>(&CDesktopPositioner_TabletModeChanged_Original),
         L"CDesktopPositioner::TabletModeChanged", false},
        {L"?SwapPositionersForViews@ShellPositionerManager@@UEAAJW4SHELL_POSITIONER_TYPE@@0@Z",
         reinterpret_cast<void*>(&ShellPositionerManager_SwapPositionersForViews_Hook),
         reinterpret_cast<void**>(&ShellPositionerManager_SwapPositionersForViews_Original),
         L"ShellPositionerManager::SwapPositionersForViews", false},
        {L"?ChangePositionerForView@ShellPositionerManager@@AEAAJPEAUIApplicationView@@W4SHELL_POSITIONER_TYPE@@_N@Z",
         reinterpret_cast<void*>(&ShellPositionerManager_ChangePositionerForView_Hook),
         reinterpret_cast<void**>(&ShellPositionerManager_ChangePositionerForView_Original),
         L"ShellPositionerManager::ChangePositionerForView", false},
        {L"?PerformPositionerHandoff@ShellPositionerManager@@AEAAJPEAUIApplicationView@@W4SHELL_POSITIONER_TYPE@@1@Z",
         reinterpret_cast<void*>(&ShellPositionerManager_PerformPositionerHandoffView_Hook),
         reinterpret_cast<void**>(&ShellPositionerManager_PerformPositionerHandoffView_Original),
         L"ShellPositionerManager::PerformPositionerHandoff(view)", false},
        {L"?PerformPositionerHandoff@ShellPositionerManager@@AEAAJPEAUIObjectArray@@PEAUIImmersiveMonitor@@1PEAUIPresentationRequestedArgs@@W4SHELL_POSITIONER_TYPE@@3@Z",
         reinterpret_cast<void*>(&ShellPositionerManager_PerformPositionerHandoffArray_Hook),
         reinterpret_cast<void**>(&ShellPositionerManager_PerformPositionerHandoffArray_Original),
         L"ShellPositionerManager::PerformPositionerHandoff(array)", false},
        {L"?PerformPositionerHandoff@ShellPositionerManager@@AEAAJPEAUIApplicationView@@PEAUIImmersiveMonitor@@1PEAUIPresentationRequestedArgs@@W4SHELL_POSITIONER_TYPE@@3@Z",
         reinterpret_cast<void*>(&ShellPositionerManager_PerformPositionerHandoffApp_Hook),
         reinterpret_cast<void**>(&ShellPositionerManager_PerformPositionerHandoffApp_Original),
         L"ShellPositionerManager::PerformPositionerHandoff(app)", false},
        {L"?GetChromeConfigurationForView@CDesktopPositioner@@UEAAJPEAUIApplicationView@@PEAHPEAPEAUIApplicationViewTitlebarConfiguration@@@Z",
         reinterpret_cast<void*>(&CDesktopPositioner_GetChromeConfigurationForView_Hook),
         reinterpret_cast<void**>(&CDesktopPositioner_GetChromeConfigurationForView_Original),
         L"CDesktopPositioner::GetChromeConfigurationForView", false},
        {L"?GetChromeConfigurationForView@TabletModePositioner@@UEAAJPEAUIApplicationView@@PEAHPEAPEAUIApplicationViewTitlebarConfiguration@@@Z",
         reinterpret_cast<void*>(&TabletModePositioner_GetChromeConfigurationForView_Hook),
         reinterpret_cast<void**>(&TabletModePositioner_GetChromeConfigurationForView_Original),
         L"TabletModePositioner::GetChromeConfigurationForView", false},
    };

    const size_t installed = InstallExactHooks(
        pcshell, hooks, ARRAYSIZE(hooks), L"twinui.pcshell.dll");
    if (installed != 0) {
        // Don't retry a partially queued set; retrying could double-hook the
        // symbols that were already queued successfully.
        g_pcshellGestureHooksQueued.store(true, std::memory_order_release);
    }
    Wh_Log(L"[tablet-gesture] installed %I64u/%I64u read-only routing/chrome/gesture trace hooks; no legacy TabletModeHelpers forcing",
           static_cast<unsigned long long>(installed),
           static_cast<unsigned long long>(ARRAYSIZE(hooks)));
    return installed == ARRAYSIZE(hooks);
}


bool InstallTabletTitlebarOverlayHooks() {
    if (!g_restoreTabletTitlebarOverlay.load(std::memory_order_relaxed)) {
        Wh_Log(L"[tablet-titlebar] overlay restoration disabled by setting");
        return true;
    }

    if (!g_twinuiTitlebarHookQueued.load(std::memory_order_acquire)) {
        HMODULE twinui = g_twinui ? g_twinui : GetModuleHandleW(L"twinui.dll");
        if (twinui) {
            ExactHook hooks[] = {
                {L"?OverlayTitlebarsInTabletMode@TitlebarOverlayHelpers@@YA_NXZ",
                 reinterpret_cast<void*>(&Twinui_TitlebarOverlayHelpers_OverlayTitlebarsInTabletMode_Hook),
                 reinterpret_cast<void**>(&Twinui_TitlebarOverlayHelpers_OverlayTitlebarsInTabletMode_Original),
                 L"twinui!TitlebarOverlayHelpers::OverlayTitlebarsInTabletMode", false},
            };
            const size_t installed =
                InstallExactHooks(twinui, hooks, ARRAYSIZE(hooks), L"twinui.dll");
            if (installed == 1) {
                g_twinuiTitlebarHookQueued.store(true, std::memory_order_release);
            }
        } else {
            Wh_Log(L"[tablet-titlebar] twinui.dll isn't loaded; twinui titlebar hook skipped");
        }
    }

    if (!g_pcshellTitlebarHookQueued.load(std::memory_order_acquire)) {
        HMODULE pcshell = GetModuleHandleW(L"twinui.pcshell.dll");
        if (pcshell) {
            ExactHook hooks[] = {
                {L"?OverlayTitlebarsInTabletMode@TitlebarOverlayHelpers@@YA_NXZ",
                 reinterpret_cast<void*>(&Pcshell_TitlebarOverlayHelpers_OverlayTitlebarsInTabletMode_Hook),
                 reinterpret_cast<void**>(&Pcshell_TitlebarOverlayHelpers_OverlayTitlebarsInTabletMode_Original),
                 L"twinui.pcshell!TitlebarOverlayHelpers::OverlayTitlebarsInTabletMode", false},
            };
            const size_t installed =
                InstallExactHooks(pcshell, hooks, ARRAYSIZE(hooks), L"twinui.pcshell.dll");
            if (installed == 1) {
                g_pcshellTitlebarHookQueued.store(true, std::memory_order_release);
            }
        } else {
            Wh_Log(L"[tablet-titlebar] twinui.pcshell.dll isn't loaded; pcshell titlebar hook deferred");
        }
    }

    const unsigned ready =
        (g_twinuiTitlebarHookQueued.load(std::memory_order_acquire) ? 1u : 0u) +
        (g_pcshellTitlebarHookQueued.load(std::memory_order_acquire) ? 1u : 0u);
    Wh_Log(L"[tablet-titlebar] ready %u/2 scoped titlebar overlay hooks; snap TabletModeHelpers gates untouched",
           ready);
    return ready == 2;
}

bool InstallShellWindowManagementProfileHook() {
    if (!g_restoreLegacyWindowManagementProfile.load(std::memory_order_relaxed)) {
        Wh_Log(L"[tablet-window-profile] compatibility experiment disabled by setting");
        return true;
    }

    if (g_pcshellWindowManagementHookQueued.load(std::memory_order_acquire)) {
        return true;
    }

    HMODULE pcshell = GetModuleHandleW(L"twinui.pcshell.dll");
    if (!pcshell) {
        Wh_Log(L"[tablet-window-profile] twinui.pcshell.dll isn't loaded; hook deferred");
        return false;
    }

    ExactHook hooks[] = {
        {L"?ComputeMaskAndFeaturesForScenarios@ViewPresentationMediator@@CA?AUBehaviorMaskAndFeatures@1@W4WINDOW_MANAGEMENT_BEHAVIOR_SCENARIO@@@Z",
         reinterpret_cast<void*>(&ViewPresentationMediator_ComputeMaskAndFeatures_Hook),
         reinterpret_cast<void**>(&ViewPresentationMediator_ComputeMaskAndFeatures_Original),
         L"ViewPresentationMediator::ComputeMaskAndFeaturesForScenarios", false},
    };

    const size_t installed =
        InstallExactHooks(pcshell, hooks, ARRAYSIZE(hooks), L"twinui.pcshell.dll");
    if (installed == 1) {
        g_pcshellWindowManagementHookQueued.store(true, std::memory_order_release);
        Wh_Log(L"[tablet-window-profile] exact 25H2 scenario-profile hook queued; Tablet scenario restores 0x80=1 / 0x40=0 only");
        return true;
    }

    Wh_Log(L"[tablet-window-profile] exact scenario-profile symbol wasn't hooked; no behavior change will occur");
    return false;
}

// ---------------------------------------------------------------------------
// XamlLauncher::ShowStartView crash guard (exact 25H2 twinui.pcshell build).
//
// Without launcher flag 8, ShowStartView first dismisses popup menus and then
// asks the object at this+0xA0 whether the foreground is on the lock band.
// Windows 11's own callers do not reach that branch with the object missing,
// but the Windows 10 Tablet Mode callers the published signal revives do (an
// app dismissed from split view, the last app closing): measured on 26200,
// Explorer crashed with an access violation at ShowStartView+0xC2, reading
// the null pointer at this+0xA0. With the object missing, take Windows 11's
// flag-8 path, which opens Start without that pre-check.
using ShowStartView_t = HRESULT(__cdecl*)(void* pThis, int method, int flags);
ShowStartView_t XamlLauncher_ShowStartView_Original = nullptr;
std::atomic<bool> g_startViewGuardQueued{false};
std::atomic<unsigned long> g_startViewGuardHits{0};
constexpr int kLauncherShowFlagSkipForegroundCheck = 0x8;

HRESULT __cdecl XamlLauncher_ShowStartView_Hook(void* pThis, int method,
                                                int flags) {
    ActiveHookGuard hookGuard;
    if (pThis && (flags & kLauncherShowFlagSkipForegroundCheck) == 0) {
        void* helper = *reinterpret_cast<void* const*>(
            static_cast<BYTE*>(pThis) + g_pcshellLayout.launcherLockBandHelper);
        if (!helper) {
            flags |= kLauncherShowFlagSkipForegroundCheck;
            const auto n =
                g_startViewGuardHits.fetch_add(1, std::memory_order_relaxed) + 1;
            if (n <= 20) {
                Wh_Log(L"[tablet-start] ShowStartView(method=%d) would read a null helper at +0xA0; using flag 8 #%lu",
                       method, n);
            }
        }
    }
    return XamlLauncher_ShowStartView_Original(pThis, method, flags);
}

// twinui.dll's copy of the wait helper (wait-cursor diagnostics, see
// LogLongShellWait). The pcshell copy is hooked with the drag bridge.
std::atomic<bool> g_twinuiShellWaitHookQueued{false};

void InstallTwinuiShellWaitTraceHook() {
    if (g_twinuiShellWaitHookQueued.exchange(true)) return;
    HMODULE twinui = g_twinui ? g_twinui : GetModuleHandleW(L"twinui.dll");
    if (!twinui) return;
    ExactHook hooks[] = {
        {L"?SHProcessMessagesUntilEventsEx@@YAKPEAUHWND__@@PEAPEAXKKKK@Z",
         reinterpret_cast<void*>(&Twinui_SHProcessMessagesUntilEventsEx_Hook),
         reinterpret_cast<void**>(&Twinui_SHProcessMessagesUntilEventsEx_Original),
         L"twinui!SHProcessMessagesUntilEventsEx (wait-cursor trace)", false},
    };
    InstallExactHooks(twinui, hooks, ARRAYSIZE(hooks), L"twinui.dll");
}

// ---------------------------------------------------------------------------
// Builds that remove Tablet Mode. From 26100.8524, 26300 and 28000.2340 on,
// twinui.dll, twinui.pcshell.dll and explorer.exe carry a feature named RLTM.
// While Windows has it enabled, the shell does not create the Tablet Mode
// controller (pcshell's IsTabletModeControllerEnabled); the controller, its
// positioners and its view manager fail fast if they are initialized anyway;
// and TabletModeHelpers::IsTabletMode answers no. All of that code is still
// there, behind FeatureImpl<RLTM>::__private_IsEnabled, one function per DLL
// that every check calls. A shell that starts with the mod loaded is told the
// feature is off, so it starts as earlier builds do. A shell that is already
// running has no controller to switch, so it is left alone until Explorer
// restarts.
//
// No machine where Windows enables the feature was at hand, so a start that
// uses this is recorded until the shell is up. If that record is still there
// at the next start, the shell did not come up, and this is left off until
// Windows' twinui.dll changes or the mod's settings are saved.
constexpr wchar_t kLegacyShellAttemptValue[] = L"removedTabletModeAttempt";
constexpr wchar_t kLegacyShellBlockedValue[] = L"removedTabletModeBlocked";
std::atomic<bool> g_keepRemovedTabletMode{false};
std::atomic<bool> g_removedTabletModeUsed{false};
std::atomic<int> g_removedTabletModeImage{0};

using FeatureIsEnabled_t = bool(__cdecl*)(void* feature);
enum RltmModule { kRltmExplorer, kRltmTwinui, kRltmPcshell, kRltmModuleCount };
FeatureIsEnabled_t g_rltmIsEnabledOriginal[kRltmModuleCount] = {};
std::atomic<bool> g_rltmQueued[kRltmModuleCount] = {};

bool RltmIsEnabled(RltmModule module, void* feature) {
    const bool enabled = g_rltmIsEnabledOriginal[module](feature);
    if (!enabled || !g_keepRemovedTabletMode.load(std::memory_order_acquire)) {
        return enabled;
    }
    if (!g_removedTabletModeUsed.exchange(true)) {
        Wh_SetIntValue(kLegacyShellAttemptValue, g_removedTabletModeImage.load());
        Wh_Log(L"[tablet-removed] Windows has removed Tablet Mode on this build (feature RLTM); this shell starts with it");
    }
    return false;
}

bool __cdecl ExplorerRltmIsEnabled_Hook(void* feature) {
    ActiveHookGuard hookGuard;
    return RltmIsEnabled(kRltmExplorer, feature);
}
bool __cdecl TwinuiRltmIsEnabled_Hook(void* feature) {
    ActiveHookGuard hookGuard;
    return RltmIsEnabled(kRltmTwinui, feature);
}
bool __cdecl PcshellRltmIsEnabled_Hook(void* feature) {
    ActiveHookGuard hookGuard;
    return RltmIsEnabled(kRltmPcshell, feature);
}

// Wh_ModInit, before the shell of this Explorer exists.
void DecideRemovedTabletMode() {
    IMAGE_NT_HEADERS* nt = GetImageNtHeaders(g_twinui);
    if (!nt) return;
    // 0 stands for "no record".
    const int image = static_cast<int>(nt->FileHeader.TimeDateStamp | 1);
    g_removedTabletModeImage = image;
    if (GetShellWindow()) return;
    if (Wh_GetIntValue(kLegacyShellAttemptValue, 0) == image) {
        Wh_SetIntValue(kLegacyShellBlockedValue, image);
        Wh_DeleteValue(kLegacyShellAttemptValue);
    }
    if (Wh_GetIntValue(kLegacyShellBlockedValue, 0) == image) {
        Wh_Log(L"[tablet-removed] the last shell that kept Tablet Mode on this build did not come up; left to Windows (saving the mod's settings tries again)");
        return;
    }
    g_keepRemovedTabletMode.store(true, std::memory_order_release);
}

// The shell is up (or this copy of the mod goes away): the start worked.
void ForgetRemovedTabletModeAttempt() {
    if (g_removedTabletModeUsed.load() &&
        Wh_GetIntValue(kLegacyShellAttemptValue, 0) == g_removedTabletModeImage.load()) {
        Wh_DeleteValue(kLegacyShellAttemptValue);
        Wh_Log(L"[tablet-removed] the shell came up with Tablet Mode kept");
    }
}

bool InstallRemovedTabletModeHook(RltmModule module) {
    static constexpr PCWSTR kModuleNames[] = {L"explorer.exe", L"twinui.dll",
                                              L"twinui.pcshell.dll"};
    static void* const kHooks[] = {
        reinterpret_cast<void*>(&ExplorerRltmIsEnabled_Hook),
        reinterpret_cast<void*>(&TwinuiRltmIsEnabled_Hook),
        reinterpret_cast<void*>(&PcshellRltmIsEnabled_Hook)};
    if (!g_keepRemovedTabletMode.load(std::memory_order_acquire) ||
        g_rltmQueued[module].load(std::memory_order_acquire)) {
        return true;
    }
    HMODULE image = module == kRltmExplorer ? GetModuleHandleW(nullptr)
                                            : GetModuleHandleW(kModuleNames[module]);
    if (!image) return false;
    g_rltmQueued[module].store(true, std::memory_order_release);
    ExactHook hooks[] = {
        {L"?__private_IsEnabled@?$FeatureImpl@U__WilFeatureTraits_Feature_RLTM@@@details@wil@@QEAA_NXZ",
         kHooks[module], reinterpret_cast<void**>(&g_rltmIsEnabledOriginal[module]),
         L"Feature_RLTM (Tablet Mode removal)", false},
    };
    InstallExactHooks(image, hooks, ARRAYSIZE(hooks), kModuleNames[module]);
    return true;
}

// twinui.dll and twinui.pcshell.dll have to agree; if only one has the
// feature's check under a known name, Windows' own answer stands in both.
void CheckRemovedTabletModeHooks() {
    const bool twinui = g_rltmIsEnabledOriginal[kRltmTwinui] != nullptr;
    const bool pcshell = g_rltmIsEnabledOriginal[kRltmPcshell] != nullptr;
    if (twinui == pcshell) return;
    g_keepRemovedTabletMode.store(false, std::memory_order_release);
    Wh_Log(L"[tablet-removed] Feature_RLTM found in %s only; left to Windows",
           twinui ? L"twinui.dll" : L"twinui.pcshell.dll");
}

// The controller's initialization (ChooseControllerStartupMode). The hooks act
// only on a controller created after the mod loaded: an Explorer that
// Windhawk loads the mod into as it starts.
bool InstallControllerStartupHooks() {
    if (!g_twinui || !g_controllerLayout || !g_controllerLayout->nativeStartup) {
        Wh_Log(L"[tablet-start] the startup mode is not chosen at initialization on this twinui.dll build; it is switched once the shell is up");
        return false;
    }

    ExactHook hooks[] = {
        {L"?RuntimeClassInitialize@TabletModeController@@QEAAJXZ",
         reinterpret_cast<void*>(&TabletModeController_RuntimeClassInitialize_Hook),
         reinterpret_cast<void**>(&TabletModeController_RuntimeClassInitialize_Original),
         L"TabletModeController::RuntimeClassInitialize", false},
        {L"?CreateShellSessionSubKey@@YAJPEBGKPEA_NPEAPEAUHKEY__@@@Z",
         reinterpret_cast<void*>(&CreateShellSessionSubKey_Hook),
         reinterpret_cast<void**>(&CreateShellSessionSubKey_Original),
         L"CreateShellSessionSubKey", false},
        {L"CreateShellSessionSubKey",
         reinterpret_cast<void*>(&CreateShellSessionSubKeyPublic_Hook),
         reinterpret_cast<void**>(&CreateShellSessionSubKeyPublic_Original),
         L"CreateShellSessionSubKey (undecorated)", false},
    };
    InstallExactHooks(g_twinui, hooks, ARRAYSIZE(hooks), L"twinui.dll");
    const bool sessionKey = hooks[1].installed || hooks[2].installed;
    Wh_Log(L"[tablet-start] controller startup hooks: initialization=%d session key=%d%s",
           hooks[0].installed ? 1 : 0, sessionKey ? 1 : 0,
           hooks[0].installed && !sessionKey
               ? L" (every start then counts as a sign-in)"
               : L"");
    return hooks[0].installed;
}

// Starting in Tablet Mode runs twinui.pcshell's startup code in Tablet Mode,
// as on Windows 10 (TabletModePositioner::InitializeAppLayoutForStartup shows
// Start), and the TM6 ShowStartView crash is on that path. Hooked when the DLL
// appears, the guards arrived about 250 ms after it loaded (26200, November
// 22), so an Explorer that is about to become the shell loads it now and its
// hooks go in with the others, before Explorer runs.
void LoadPcshellForShellStartup() {
    if (!g_controllerLayout || !g_controllerLayout->nativeStartup ||
        GetShellWindow() || GetModuleHandleW(L"twinui.pcshell.dll")) {
        return;
    }
    g_pcshellLoadedForStartup = LoadLibraryExW(
        L"twinui.pcshell.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (g_pcshellLoadedForStartup) {
        Wh_Log(L"[tablet-start] no shell yet; loaded twinui.pcshell.dll at %p so its hooks are in place before the shell starts",
               g_pcshellLoadedForStartup);
    } else {
        Wh_Log(L"[tablet-start] couldn't load twinui.pcshell.dll: %lu; its hooks wait for the shell to load it",
               GetLastError());
    }
}

bool InstallStartViewGuardHook() {
    if (g_startViewGuardQueued.load(std::memory_order_acquire)) return true;

    HMODULE pcshell = GetModuleHandleW(L"twinui.pcshell.dll");
    if (!pcshell) return false;

    EnsurePcshellLayout();
    if (!g_pcshellLayout.launcherLockBandHelper) {
        // 21H2 has no flag 8: every caller, Windows' own included, reads the
        // object, so it is never missing there.
        Wh_Log(L"[tablet-start] ShowStartView guard not installed: this build's ShowStartView has no lock band check to skip");
        g_startViewGuardQueued.store(true, std::memory_order_release);
        return true;
    }

    ExactHook hooks[] = {
        {L"?ShowStartView@XamlLauncher@@UEAAJW4IMMERSIVELAUNCHERSHOWMETHOD@@W4IMMERSIVELAUNCHERSHOWFLAGS@@@Z",
         reinterpret_cast<void*>(&XamlLauncher_ShowStartView_Hook),
         reinterpret_cast<void**>(&XamlLauncher_ShowStartView_Original),
         L"XamlLauncher::ShowStartView (crash guard)", false},
    };
    const size_t installed =
        InstallExactHooks(pcshell, hooks, ARRAYSIZE(hooks), L"twinui.pcshell.dll");
    if (installed) g_startViewGuardQueued.store(true, std::memory_order_release);
    return installed == ARRAYSIZE(hooks);
}

// ---------------------------------------------------------------------------
// Snap-group re-entrancy guard (exact 25H2 twinui.pcshell build).
//
// Windows 11's snap groups (TaskGroupManager in Windows.Internal.ShellCommon)
// update the Alt+Tab and Task View data while TaskGroupManager::
// OnTaskGroupUpdated holds the manager's lock (+0x18) exclusively. That update
// resolves an agile delegate from another apartment, and the COM wait
// dispatches sent messages, so the next window-arrangement notification
// re-enters TaskGroupsComponent on the same thread and waits on the same lock
// for ever. Measured on 26200 with a dump of the hung Explorer (split view, the
// "choose a side" prompt): the shell components thread waited in
// RtlAcquireSRWLockShared under TaskGroupManager::EvaluateWindowForGrouping,
// nested inside its own OnTaskGroupUpdated. Tablet Mode's split-view flows send
// these notifications back to back. An event that arrives while another one is
// being handled on the same thread is queued and delivered, in order, when
// that one returns, so none is lost and none runs under the lock. Windows 10
// had no snap groups; outside Tablet Mode this only changes the order of such
// nested events, which is what avoids the same hang there.
//
// Every TaskGroupsComponent method that raises a snap-group event is guarded:
// window arrangement, split-view joint resize, Snap Assist completion, monitor
// migration, and application-view and virtual-desktop changes. Any of them can
// be the outer event whose COM wait lets the next one in.
using TaskGroupsRefEvent_t = void(__cdecl*)(void* pThis, const void* first,
                                            const void* args);
using TaskGroupsViewChanged_t = HRESULT(__cdecl*)(void* pThis, IUnknown* view,
                                                  int change, IUnknown* extra);
using TaskGroupsViewEvent_t = HRESULT(__cdecl*)(void* pThis, IUnknown* view);
TaskGroupsRefEvent_t TaskGroupsComponent_OnWindowArrangementEvent_Original = nullptr;
TaskGroupsRefEvent_t TaskGroupsComponent_OnArrangedWindowJointResizeCompleted_Original = nullptr;
TaskGroupsRefEvent_t TaskGroupsComponent_OnGuidedSnapAssistCompletedEvent_Original = nullptr;
TaskGroupsRefEvent_t TaskGroupsComponent_OnWindowMigrationEvent_Original = nullptr;
TaskGroupsViewChanged_t TaskGroupsComponent_OnApplicationViewChanged_Original = nullptr;
TaskGroupsViewEvent_t TaskGroupsComponent_ViewVirtualDesktopChanged_Original = nullptr;
std::atomic<bool> g_taskGroupsGuardQueued{false};
std::atomic<DWORD> g_taskGroupsEventThread{0};
std::atomic<unsigned long> g_taskGroupsQueued{0};
std::atomic<unsigned long> g_taskGroupsDropped{0};
// On the validated build the handlers read the dwords at +0x0, +0x8, +0xC and
// +0x10 of WindowArrangementEventArgs and the dword at +0x0 of
// ArrangedWindowJointResizeCompletedEventArgs; none of them reads its sender
// or controller argument.
// Other builds' structs may be larger: there the queue copies kMaxArgsBytes,
// all of it on the caller's stack, where these arguments are passed from.
constexpr size_t kWindowArrangementArgsBytes = 0x14;
constexpr size_t kJointResizeArgsBytes = 0x4;
constexpr size_t kMaxArgsBytes = 0x40;

// How much of an event's argument to copy: never past the thread's stack, and
// only the known size when the argument is somewhere else.
size_t TaskGroupsArgsBytes(const void* args, size_t known) {
    if (IsValidated25H2PcshellLoaded()) return known;
    ULONG_PTR low = 0;
    ULONG_PTR high = 0;
    GetCurrentThreadStackLimits(&low, &high);
    const ULONG_PTR address = reinterpret_cast<ULONG_PTR>(args);
    if (address < low || address >= high) return known;
    return static_cast<size_t>(std::min<ULONG_PTR>(kMaxArgsBytes, high - address));
}
constexpr size_t kMaxQueuedTaskGroupsEvents = 512;
void* g_nullTaskGroupsSender = nullptr;

enum class TaskGroupsEventKind {
    WindowArrangement,
    JointResizeCompleted,
    GuidedSnapAssistCompleted,
    WindowMigration,
    ApplicationViewChanged,
    ViewVirtualDesktopChanged,
};

struct QueuedTaskGroupsEvent {
    TaskGroupsEventKind kind;
    void* component;
    BYTE args[kMaxArgsBytes];  // copied event-args struct
    IUnknown* object;  // view or event-args object, AddRef'd while queued
    IUnknown* extra;   // OnApplicationViewChanged's last argument, AddRef'd
    int change;
};
// Touched only by the thread recorded in g_taskGroupsEventThread.
std::vector<QueuedTaskGroupsEvent> g_queuedTaskGroupsEvents;

enum class TaskGroupsEntry { Outermost, Nested, OtherThread };

TaskGroupsEntry EnterTaskGroupsEvent() {
    const DWORD self = GetCurrentThreadId();
    DWORD owner = g_taskGroupsEventThread.load(std::memory_order_acquire);
    if (owner == self) return TaskGroupsEntry::Nested;
    if (owner == 0 &&
        g_taskGroupsEventThread.compare_exchange_strong(
            owner, self, std::memory_order_acq_rel)) {
        return TaskGroupsEntry::Outermost;
    }
    return TaskGroupsEntry::OtherThread;
}

void ReleaseQueuedTaskGroupsEvent(const QueuedTaskGroupsEvent& event) {
    if (event.object) event.object->Release();
    if (event.extra) event.extra->Release();
}

struct TaskGroupsOwnerScope {
    ~TaskGroupsOwnerScope() {
        // Normally empty here. If an exception left events queued, release
        // them on this thread rather than let another thread deliver them.
        if (!g_queuedTaskGroupsEvents.empty()) {
            Wh_Log(L"[tablet-taskgroups] discarding %Iu queued snap-group event(s) after an exception",
                   g_queuedTaskGroupsEvents.size());
            for (const auto& event : g_queuedTaskGroupsEvents) {
                ReleaseQueuedTaskGroupsEvent(event);
            }
            g_queuedTaskGroupsEvents.clear();
        }
        g_taskGroupsEventThread.store(0, std::memory_order_release);
    }
};

PCWSTR TaskGroupsEventName(TaskGroupsEventKind kind) {
    switch (kind) {
        case TaskGroupsEventKind::WindowArrangement:
            return L"OnWindowArrangementEvent";
        case TaskGroupsEventKind::JointResizeCompleted:
            return L"OnArrangedWindowJointResizeCompleted";
        case TaskGroupsEventKind::GuidedSnapAssistCompleted:
            return L"OnGuidedSnapAssistCompletedEvent";
        case TaskGroupsEventKind::WindowMigration:
            return L"OnWindowMigrationEvent";
        case TaskGroupsEventKind::ApplicationViewChanged:
            return L"OnApplicationViewChanged";
        case TaskGroupsEventKind::ViewVirtualDesktopChanged:
            return L"ViewVirtualDesktopChanged";
    }
    return L"?";
}

QueuedTaskGroupsEvent MakeTaskGroupsEvent(TaskGroupsEventKind kind,
                                          void* component) {
    QueuedTaskGroupsEvent event{};
    event.kind = kind;
    event.component = component;
    return event;
}

// Queues an event that arrived inside another one on the owning thread. The
// references it holds are AddRef'd here and released after delivery.
void QueueTaskGroupsEvent(const QueuedTaskGroupsEvent& event,
                          unsigned long detail) {
    PCWSTR name = TaskGroupsEventName(event.kind);
    if (g_queuedTaskGroupsEvents.size() >= kMaxQueuedTaskGroupsEvents) {
        const auto dropped =
            g_taskGroupsDropped.fetch_add(1, std::memory_order_relaxed) + 1;
        if (dropped <= 20) {
            Wh_Log(L"[tablet-taskgroups] %s dropped: %Iu events already queued #%lu",
                   name, g_queuedTaskGroupsEvents.size(), dropped);
        }
        return;
    }
    if (event.object) event.object->AddRef();
    if (event.extra) event.extra->AddRef();
    g_queuedTaskGroupsEvents.push_back(event);
    const auto n = g_taskGroupsQueued.fetch_add(1, std::memory_order_relaxed) + 1;
    if (n <= 50 || n % 100 == 0) {
        Wh_Log(L"[tablet-taskgroups] %s(%lu) arrived inside another snap-group event; queued #%lu",
               name, detail, n);
    }
}

void DeliverTaskGroupsEvent(QueuedTaskGroupsEvent& event) {
    switch (event.kind) {
        case TaskGroupsEventKind::WindowArrangement:
            TaskGroupsComponent_OnWindowArrangementEvent_Original(
                event.component, &g_nullTaskGroupsSender, event.args);
            break;
        case TaskGroupsEventKind::JointResizeCompleted:
            TaskGroupsComponent_OnArrangedWindowJointResizeCompleted_Original(
                event.component, &g_nullTaskGroupsSender, event.args);
            break;
        case TaskGroupsEventKind::GuidedSnapAssistCompleted:
            // A projected event-args object is one interface pointer.
            TaskGroupsComponent_OnGuidedSnapAssistCompletedEvent_Original(
                event.component, &g_nullTaskGroupsSender, &event.object);
            break;
        case TaskGroupsEventKind::WindowMigration:
            TaskGroupsComponent_OnWindowMigrationEvent_Original(
                event.component, &g_nullTaskGroupsSender, &event.object);
            break;
        case TaskGroupsEventKind::ApplicationViewChanged:
            TaskGroupsComponent_OnApplicationViewChanged_Original(
                event.component, event.object, event.change, event.extra);
            break;
        case TaskGroupsEventKind::ViewVirtualDesktopChanged:
            TaskGroupsComponent_ViewVirtualDesktopChanged_Original(
                event.component, event.object);
            break;
    }
    ReleaseQueuedTaskGroupsEvent(event);
}

void DeliverQueuedTaskGroupsEvents() {
    size_t delivered = 0;
    while (!g_queuedTaskGroupsEvents.empty()) {
        QueuedTaskGroupsEvent event = g_queuedTaskGroupsEvents.front();
        g_queuedTaskGroupsEvents.erase(g_queuedTaskGroupsEvents.begin());
        DeliverTaskGroupsEvent(event);
        ++delivered;
    }
    if (delivered && g_taskGroupsQueued.load(std::memory_order_relaxed) <= 200) {
        Wh_Log(L"[tablet-taskgroups] delivered %Iu queued snap-group event(s)",
               delivered);
    }
}

template <typename Run>
void RunTaskGroupsEventAsOwner(Run&& run) {
    TaskGroupsOwnerScope owner;
    run();
    DeliverQueuedTaskGroupsEvents();
}

unsigned long TaskGroupsArgsDword(const void* args, size_t offset) {
    if (!args) return 0;
    return *reinterpret_cast<const DWORD*>(static_cast<const BYTE*>(args) +
                                           offset);
}

IUnknown* TaskGroupsProjectedObject(const void* ref) {
    return ref ? *static_cast<IUnknown* const*>(ref) : nullptr;
}

void __cdecl TaskGroupsComponent_OnWindowArrangementEvent_Hook(
    void* pThis, const void* sender, const void* args) {
    ActiveHookGuard hookGuard;
    const TaskGroupsEntry entry = EnterTaskGroupsEvent();
    if (entry == TaskGroupsEntry::Nested) {
        auto event =
            MakeTaskGroupsEvent(TaskGroupsEventKind::WindowArrangement, pThis);
        if (args) memcpy(event.args, args, TaskGroupsArgsBytes(args, kWindowArrangementArgsBytes));
        QueueTaskGroupsEvent(event, TaskGroupsArgsDword(args, 8));
        return;
    }
    if (entry == TaskGroupsEntry::OtherThread) {
        TaskGroupsComponent_OnWindowArrangementEvent_Original(pThis, sender, args);
        return;
    }
    RunTaskGroupsEventAsOwner([&] {
        TaskGroupsComponent_OnWindowArrangementEvent_Original(pThis, sender, args);
    });
}

void __cdecl TaskGroupsComponent_OnArrangedWindowJointResizeCompleted_Hook(
    void* pThis, const void* sender, const void* args) {
    ActiveHookGuard hookGuard;
    const TaskGroupsEntry entry = EnterTaskGroupsEvent();
    if (entry == TaskGroupsEntry::Nested) {
        auto event =
            MakeTaskGroupsEvent(TaskGroupsEventKind::JointResizeCompleted, pThis);
        if (args) memcpy(event.args, args, TaskGroupsArgsBytes(args, kJointResizeArgsBytes));
        QueueTaskGroupsEvent(event, TaskGroupsArgsDword(args, 0));
        return;
    }
    if (entry == TaskGroupsEntry::OtherThread) {
        TaskGroupsComponent_OnArrangedWindowJointResizeCompleted_Original(
            pThis, sender, args);
        return;
    }
    RunTaskGroupsEventAsOwner([&] {
        TaskGroupsComponent_OnArrangedWindowJointResizeCompleted_Original(
            pThis, sender, args);
    });
}

void __cdecl TaskGroupsComponent_OnGuidedSnapAssistCompletedEvent_Hook(
    void* pThis, const void* controller, const void* args) {
    ActiveHookGuard hookGuard;
    const TaskGroupsEntry entry = EnterTaskGroupsEvent();
    if (entry == TaskGroupsEntry::Nested) {
        auto event = MakeTaskGroupsEvent(
            TaskGroupsEventKind::GuidedSnapAssistCompleted, pThis);
        event.object = TaskGroupsProjectedObject(args);
        QueueTaskGroupsEvent(event, 0);
        return;
    }
    if (entry == TaskGroupsEntry::OtherThread) {
        TaskGroupsComponent_OnGuidedSnapAssistCompletedEvent_Original(
            pThis, controller, args);
        return;
    }
    RunTaskGroupsEventAsOwner([&] {
        TaskGroupsComponent_OnGuidedSnapAssistCompletedEvent_Original(
            pThis, controller, args);
    });
}

void __cdecl TaskGroupsComponent_OnWindowMigrationEvent_Hook(
    void* pThis, const void* sender, const void* args) {
    ActiveHookGuard hookGuard;
    const TaskGroupsEntry entry = EnterTaskGroupsEvent();
    if (entry == TaskGroupsEntry::Nested) {
        auto event =
            MakeTaskGroupsEvent(TaskGroupsEventKind::WindowMigration, pThis);
        event.object = TaskGroupsProjectedObject(args);
        QueueTaskGroupsEvent(event, 0);
        return;
    }
    if (entry == TaskGroupsEntry::OtherThread) {
        TaskGroupsComponent_OnWindowMigrationEvent_Original(pThis, sender, args);
        return;
    }
    RunTaskGroupsEventAsOwner([&] {
        TaskGroupsComponent_OnWindowMigrationEvent_Original(pThis, sender, args);
    });
}

HRESULT __cdecl TaskGroupsComponent_OnApplicationViewChanged_Hook(
    void* pThis, IUnknown* view, int change, IUnknown* extra) {
    ActiveHookGuard hookGuard;
    const TaskGroupsEntry entry = EnterTaskGroupsEvent();
    if (entry == TaskGroupsEntry::Nested) {
        auto event = MakeTaskGroupsEvent(
            TaskGroupsEventKind::ApplicationViewChanged, pThis);
        event.object = view;
        event.extra = extra;
        event.change = change;
        QueueTaskGroupsEvent(event, static_cast<unsigned long>(change));
        return S_OK;
    }
    if (entry == TaskGroupsEntry::OtherThread) {
        return TaskGroupsComponent_OnApplicationViewChanged_Original(
            pThis, view, change, extra);
    }
    HRESULT hr = S_OK;
    RunTaskGroupsEventAsOwner([&] {
        hr = TaskGroupsComponent_OnApplicationViewChanged_Original(pThis, view,
                                                                   change, extra);
    });
    return hr;
}

HRESULT __cdecl TaskGroupsComponent_ViewVirtualDesktopChanged_Hook(
    void* pThis, IUnknown* view) {
    ActiveHookGuard hookGuard;
    const TaskGroupsEntry entry = EnterTaskGroupsEvent();
    if (entry == TaskGroupsEntry::Nested) {
        auto event = MakeTaskGroupsEvent(
            TaskGroupsEventKind::ViewVirtualDesktopChanged, pThis);
        event.object = view;
        QueueTaskGroupsEvent(event, 0);
        return S_OK;
    }
    if (entry == TaskGroupsEntry::OtherThread) {
        return TaskGroupsComponent_ViewVirtualDesktopChanged_Original(pThis, view);
    }
    HRESULT hr = S_OK;
    RunTaskGroupsEventAsOwner([&] {
        hr = TaskGroupsComponent_ViewVirtualDesktopChanged_Original(pThis, view);
    });
    return hr;
}

// ---------------------------------------------------------------------------
// Task View desktop changes in Tablet Mode (exact 25H2 twinui.pcshell build).
//
// Windows 10 and 11 both suspend virtual desktop changes in Tablet Mode:
// VirtualDesktopTabletModePolicy::TabletModeChanged moves every window to the
// current desktop and raises the suspension count (AdjustSuspensionCount), and
// CVirtualDesktopManager::CreateDesktopInternal then refuses with
// ERROR_INVALID_STATE. Windows 10's Task View offered no desktop changes in
// Tablet Mode. Windows 11's Task View still shows its desktop bar and throws
// on the refusal: New desktop ended Explorer (XAML fail-fast through
// WindowsInternal.ComposableShell.Experiences.Switcher, measured 20:38).
// While Tablet Mode is on, a refused change becomes a no-op; New desktop
// hands back the current desktop, which Task View then shows.
constexpr HRESULT kDesktopChangesSuspended = HRESULT_FROM_WIN32(ERROR_INVALID_STATE);
// VirtualDesktopController (validated build): +0x58 is the
// IVirtualDesktopManagerInternal it creates desktops with (slot 6
// GetCurrentDesktop, slot 11 CreateDesktopW), +0x68 the object whose slot 3
// wraps an internal desktop for Task View.
constexpr int kManagerGetCurrentDesktopSlot = 6;
constexpr int kAdapterWrapDesktopSlot = 3;
using VdcCreateDesktop_t = HRESULT(__cdecl*)(void* pThis, IUnknown** desktop);
using VdcTwoPointers_t = HRESULT(__cdecl*)(void* pThis, void* first, void* second);
using VdcMoveDesktop_t = HRESULT(__cdecl*)(void* pThis, void* desktop, UINT index);
VdcCreateDesktop_t VirtualDesktopController_CreateDesktop_Original = nullptr;
VdcTwoPointers_t VirtualDesktopController_RemoveDesktop_Original = nullptr;
VdcMoveDesktop_t VirtualDesktopController_MoveDesktop_Original = nullptr;
VdcTwoPointers_t VirtualDesktopController_MoveSwitchItemToDesktop_Original = nullptr;
using VdcCreateDesktopOnMonitor_t = HRESULT(__cdecl*)(void* pThis, ULONG_PTR monitor,
                                                      IUnknown** desktop);
using VdcMoveDesktopOnMonitor_t = HRESULT(__cdecl*)(void* pThis, void* desktop,
                                                    ULONG_PTR monitor, UINT index);
VdcCreateDesktopOnMonitor_t VirtualDesktopController_CreateDesktopOnMonitor_Original =
    nullptr;
VdcMoveDesktopOnMonitor_t VirtualDesktopController_MoveDesktopOnMonitor_Original = nullptr;
std::atomic<unsigned long> g_taskViewRefusals{0};

bool IsTabletModeDesktopRefusal(HRESULT hr, PCWSTR action) {
    if (hr != kDesktopChangesSuspended || !TabletModeShownAsOn()) return false;
    const auto n = g_taskViewRefusals.fetch_add(1, std::memory_order_relaxed) + 1;
    if (n <= 20) {
        Wh_Log(L"[tablet-taskview] %s refused: desktop changes are suspended in Tablet Mode, as in Windows 10; ignored",
               action);
    }
    return true;
}

HRESULT __cdecl VirtualDesktopController_CreateDesktop_Hook(void* pThis,
                                                          IUnknown** desktop) {
    ActiveHookGuard hookGuard;
    const HRESULT hr = VirtualDesktopController_CreateDesktop_Original(pThis, desktop);
    if (!desktop || !IsTabletModeDesktopRefusal(hr, L"New desktop")) return hr;
    void* manager = *reinterpret_cast<void**>(static_cast<BYTE*>(pThis) +
                                              g_pcshellLayout.desktopManager);
    void* adapter = *reinterpret_cast<void**>(static_cast<BYTE*>(pThis) +
                                              g_pcshellLayout.desktopAdapter);
    if (!manager || !adapter) return hr;
    using GetCurrentDesktop_t = HRESULT(__cdecl*)(void*, IUnknown**);
    using WrapDesktop_t = HRESULT(__cdecl*)(void*, IUnknown*, IUnknown**);
    auto getCurrentDesktop = reinterpret_cast<GetCurrentDesktop_t>(
        (*reinterpret_cast<void***>(manager))[kManagerGetCurrentDesktopSlot]);
    auto wrapDesktop = reinterpret_cast<WrapDesktop_t>(
        (*reinterpret_cast<void***>(adapter))[kAdapterWrapDesktopSlot]);
    IUnknown* current = nullptr;
    if (FAILED(getCurrentDesktop(manager, &current)) || !current) return hr;
    const HRESULT wrapHr = wrapDesktop(adapter, current, desktop);
    current->Release();
    return SUCCEEDED(wrapHr) && *desktop ? S_OK : hr;
}

// 21H2 and early 22H2: the same, for one display's desktops.
HRESULT __cdecl VirtualDesktopController_CreateDesktopOnMonitor_Hook(
    void* pThis, ULONG_PTR monitor, IUnknown** desktop) {
    ActiveHookGuard hookGuard;
    const HRESULT hr =
        VirtualDesktopController_CreateDesktopOnMonitor_Original(pThis, monitor, desktop);
    if (!desktop || !IsTabletModeDesktopRefusal(hr, L"New desktop")) return hr;
    void* manager = *reinterpret_cast<void**>(static_cast<BYTE*>(pThis) +
                                              g_pcshellLayout.desktopManager);
    void* adapter = *reinterpret_cast<void**>(static_cast<BYTE*>(pThis) +
                                              g_pcshellLayout.desktopAdapter);
    if (!manager || !adapter) return hr;
    using GetCurrentDesktop_t = HRESULT(__cdecl*)(void*, ULONG_PTR, IUnknown**);
    using WrapDesktop_t = HRESULT(__cdecl*)(void*, IUnknown*, IUnknown**);
    auto getCurrentDesktop = reinterpret_cast<GetCurrentDesktop_t>(
        (*reinterpret_cast<void***>(manager))[kManagerGetCurrentDesktopSlot]);
    auto wrapDesktop = reinterpret_cast<WrapDesktop_t>(
        (*reinterpret_cast<void***>(adapter))[kAdapterWrapDesktopSlot]);
    IUnknown* current = nullptr;
    if (FAILED(getCurrentDesktop(manager, monitor, &current)) || !current) return hr;
    const HRESULT wrapHr = wrapDesktop(adapter, current, desktop);
    current->Release();
    return SUCCEEDED(wrapHr) && *desktop ? S_OK : hr;
}

HRESULT __cdecl VirtualDesktopController_MoveDesktopOnMonitor_Hook(void* pThis,
                                                                   void* desktop,
                                                                   ULONG_PTR monitor,
                                                                   UINT index) {
    ActiveHookGuard hookGuard;
    const HRESULT hr = VirtualDesktopController_MoveDesktopOnMonitor_Original(
        pThis, desktop, monitor, index);
    return IsTabletModeDesktopRefusal(hr, L"Reorder desktops") ? S_OK : hr;
}

HRESULT __cdecl VirtualDesktopController_RemoveDesktop_Hook(void* pThis,
                                                          void* desktop,
                                                          void* fallback) {
    ActiveHookGuard hookGuard;
    const HRESULT hr =
        VirtualDesktopController_RemoveDesktop_Original(pThis, desktop, fallback);
    return IsTabletModeDesktopRefusal(hr, L"Close desktop") ? S_OK : hr;
}

HRESULT __cdecl VirtualDesktopController_MoveDesktop_Hook(void* pThis,
                                                        void* desktop,
                                                        UINT index) {
    ActiveHookGuard hookGuard;
    const HRESULT hr =
        VirtualDesktopController_MoveDesktop_Original(pThis, desktop, index);
    return IsTabletModeDesktopRefusal(hr, L"Reorder desktops") ? S_OK : hr;
}

HRESULT __cdecl VirtualDesktopController_MoveSwitchItemToDesktop_Hook(
    void* pThis, void* item, void* desktop) {
    ActiveHookGuard hookGuard;
    const HRESULT hr =
        VirtualDesktopController_MoveSwitchItemToDesktop_Original(pThis, item, desktop);
    return IsTabletModeDesktopRefusal(hr, L"Move a window to another desktop") ? S_OK
                                                                              : hr;
}

bool InstallTaskGroupsReentrancyGuardHooks() {
    if (g_taskGroupsGuardQueued.load(std::memory_order_acquire)) return true;

    HMODULE pcshell = GetModuleHandleW(L"twinui.pcshell.dll");
    if (!pcshell) return false;

    EnsurePcshellLayout();
    g_queuedTaskGroupsEvents.reserve(64);
    ExactHook hooks[] = {
        {L"?OnWindowArrangementEvent@TaskGroupsComponent@implementation@TaskGroups@Shell@Internal@Windows@winrt@@AEAAXAEBUIWindowManagementEvents2@WindowManagementEvents@4567@AEBUWindowArrangementEventArgs@94567@@Z",
         reinterpret_cast<void*>(&TaskGroupsComponent_OnWindowArrangementEvent_Hook),
         reinterpret_cast<void**>(&TaskGroupsComponent_OnWindowArrangementEvent_Original),
         L"TaskGroupsComponent::OnWindowArrangementEvent (re-entrancy guard)", false},
        {L"?OnApplicationViewChanged@TaskGroupsComponent@implementation@TaskGroups@Shell@Internal@Windows@winrt@@UEAAJPEAUIApplicationView@@W4APPLICATION_VIEW_CHANGE@@PEAUIUnknown@@@Z",
         reinterpret_cast<void*>(&TaskGroupsComponent_OnApplicationViewChanged_Hook),
         reinterpret_cast<void**>(&TaskGroupsComponent_OnApplicationViewChanged_Original),
         L"TaskGroupsComponent::OnApplicationViewChanged (re-entrancy guard)", false},
        {L"?OnArrangedWindowJointResizeCompleted@TaskGroupsComponent@implementation@TaskGroups@Shell@Internal@Windows@winrt@@AEAAXAEBUIWindowManagementEvents2@WindowManagementEvents@4567@AEBUArrangedWindowJointResizeCompletedEventArgs@94567@@Z",
         reinterpret_cast<void*>(&TaskGroupsComponent_OnArrangedWindowJointResizeCompleted_Hook),
         reinterpret_cast<void**>(&TaskGroupsComponent_OnArrangedWindowJointResizeCompleted_Original),
         L"TaskGroupsComponent::OnArrangedWindowJointResizeCompleted (re-entrancy guard)", false},
        {L"?OnGuidedSnapAssistCompletedEvent@TaskGroupsComponent@implementation@TaskGroups@Shell@Internal@Windows@winrt@@AEAAXAEBUIGuidedSnapAssistController@WindowSnapping@4567@AEBUGuidedSnapAssistCompletedArgs@94567@@Z",
         reinterpret_cast<void*>(&TaskGroupsComponent_OnGuidedSnapAssistCompletedEvent_Hook),
         reinterpret_cast<void**>(&TaskGroupsComponent_OnGuidedSnapAssistCompletedEvent_Original),
         L"TaskGroupsComponent::OnGuidedSnapAssistCompletedEvent (re-entrancy guard)", false},
        {L"?OnWindowMigrationEvent@TaskGroupsComponent@implementation@TaskGroups@Shell@Internal@Windows@winrt@@AEAAXAEBUIWindowManagementEvents2@WindowManagementEvents@4567@AEBUWindowMigrationEventArgs@94567@@Z",
         reinterpret_cast<void*>(&TaskGroupsComponent_OnWindowMigrationEvent_Hook),
         reinterpret_cast<void**>(&TaskGroupsComponent_OnWindowMigrationEvent_Original),
         L"TaskGroupsComponent::OnWindowMigrationEvent (re-entrancy guard)", false},
        {L"?ViewVirtualDesktopChanged@TaskGroupsComponent@implementation@TaskGroups@Shell@Internal@Windows@winrt@@UEAAJPEAUIApplicationView@@@Z",
         reinterpret_cast<void*>(&TaskGroupsComponent_ViewVirtualDesktopChanged_Hook),
         reinterpret_cast<void**>(&TaskGroupsComponent_ViewVirtualDesktopChanged_Original),
         L"TaskGroupsComponent::ViewVirtualDesktopChanged (re-entrancy guard)", false},
        // Task View desktop changes in Tablet Mode (see above).
        {g_pcshellLayout.desktopManager && g_pcshellLayout.desktopsPerMonitor
             ? L"?CreateDesktopW@VirtualDesktopController@@UEAAJ_KPEAPEAUIVirtualDesktop@Multitasking@ComposableShell@Internal@Windows@@@Z"
             : L"(other builds)",
         reinterpret_cast<void*>(&VirtualDesktopController_CreateDesktopOnMonitor_Hook),
         reinterpret_cast<void**>(&VirtualDesktopController_CreateDesktopOnMonitor_Original),
         L"VirtualDesktopController::CreateDesktopW (Tablet Mode, per display)", false},
        {L"?MoveDesktop@VirtualDesktopController@@UEAAJPEAUIVirtualDesktop@Multitasking@ComposableShell@Internal@Windows@@_KI@Z",
         reinterpret_cast<void*>(&VirtualDesktopController_MoveDesktopOnMonitor_Hook),
         reinterpret_cast<void**>(&VirtualDesktopController_MoveDesktopOnMonitor_Original),
         L"VirtualDesktopController::MoveDesktop (Tablet Mode, per display)", false},
        {g_pcshellLayout.desktopManager && !g_pcshellLayout.desktopsPerMonitor
             ? L"?CreateDesktopW@VirtualDesktopController@@UEAAJPEAPEAUIVirtualDesktop@Multitasking@ComposableShell@Internal@Windows@@@Z"
             : L"(no known layout)",
         reinterpret_cast<void*>(&VirtualDesktopController_CreateDesktop_Hook),
         reinterpret_cast<void**>(&VirtualDesktopController_CreateDesktop_Original),
         L"VirtualDesktopController::CreateDesktopW (Tablet Mode)", false},
        {L"?RemoveDesktop@VirtualDesktopController@@UEAAJPEAUIVirtualDesktop@Multitasking@ComposableShell@Internal@Windows@@0@Z",
         reinterpret_cast<void*>(&VirtualDesktopController_RemoveDesktop_Hook),
         reinterpret_cast<void**>(&VirtualDesktopController_RemoveDesktop_Original),
         L"VirtualDesktopController::RemoveDesktop (Tablet Mode)", false},
        {L"?MoveDesktop@VirtualDesktopController@@UEAAJPEAUIVirtualDesktop@Multitasking@ComposableShell@Internal@Windows@@I@Z",
         reinterpret_cast<void*>(&VirtualDesktopController_MoveDesktop_Hook),
         reinterpret_cast<void**>(&VirtualDesktopController_MoveDesktop_Original),
         L"VirtualDesktopController::MoveDesktop (Tablet Mode)", false},
        {L"?MoveSwitchItemToDesktop@VirtualDesktopController@@UEAAJPEAUISwitchItem@Multitasking@ComposableShell@Internal@Windows@@PEAUIVirtualDesktop@3456@@Z",
         reinterpret_cast<void*>(&VirtualDesktopController_MoveSwitchItemToDesktop_Hook),
         reinterpret_cast<void**>(&VirtualDesktopController_MoveSwitchItemToDesktop_Original),
         L"VirtualDesktopController::MoveSwitchItemToDesktop (Tablet Mode)", false},
    };
    const size_t installed =
        InstallExactHooks(pcshell, hooks, ARRAYSIZE(hooks), L"twinui.pcshell.dll");
    // The hooks are independent; don't retry a partial set.
    g_taskGroupsGuardQueued.store(true, std::memory_order_release);
    if (installed != ARRAYSIZE(hooks)) {
        Wh_Log(L"[tablet-taskgroups] re-entrancy guard hooks installed: %Iu of %Iu",
               installed, ARRAYSIZE(hooks));
    }
    return installed == ARRAYSIZE(hooks);
}

// The Snap Assist double-dismissal guard (TM28). Installed whatever the
// settings: it only changes a call that would otherwise crash Explorer.
std::atomic<bool> g_snapAssistDismissGuardQueued{false};

bool InstallSnapAssistDismissGuardHooks() {
    if (g_snapAssistDismissGuardQueued.load(std::memory_order_acquire)) return true;

    HMODULE pcshell = GetModuleHandleW(L"twinui.pcshell.dll");
    if (!pcshell) return false;

    // One attempt per load, as with the other guards.
    g_snapAssistDismissGuardQueued.store(true, std::memory_order_release);
    EnsurePcshellLayout();
    if (!g_pcshellLayout.snapHostState) {
        Wh_Log(L"[tablet-snap] Snap Assist dismissal guard not installed: this build's host has no state the second dismissal would read");
        return true;
    }

    // DismissView's own check needs a byte read off the validated build; the
    // check in v_DismissView, which every build gets, is what prevents the
    // crash.
    const bool validated = IsValidated25H2PcshellLoaded();
    if (validated) {
        g_xamlSnapAssistViewHostVtable.store(
            reinterpret_cast<BYTE*>(pcshell) + kXamlSnapAssistViewHostVtableRva,
            std::memory_order_release);
    }
    ExactHook hooks[] = {
        {validated ? L"?DismissView@?$CMultitaskingViewHostBase@UISnapAssistViewHost@@@@UEAAJXZ"
                   : L"(validated build only)",
         reinterpret_cast<void*>(&SnapAssistViewHost_DismissView_Hook),
         reinterpret_cast<void**>(&SnapAssistViewHost_DismissView_Original),
         L"CMultitaskingViewHostBase<ISnapAssistViewHost>::DismissView (Snap Assist dismissal guard)", false},
        {L"?v_DismissView@XamlSnapAssistViewHost@@MEAAXXZ",
         reinterpret_cast<void*>(&XamlSnapAssistViewHost_v_DismissView_Hook),
         reinterpret_cast<void**>(&XamlSnapAssistViewHost_v_DismissView_Original),
         L"XamlSnapAssistViewHost::v_DismissView (Snap Assist dismissal guard)", false},
    };
    const size_t installed =
        InstallExactHooks(pcshell, hooks, ARRAYSIZE(hooks), L"twinui.pcshell.dll");
    if (installed != ARRAYSIZE(hooks)) {
        Wh_Log(L"[tablet-snap] Snap Assist dismissal guard hooks installed: %Iu of %Iu",
               installed, ARRAYSIZE(hooks));
    }
    return installed == ARRAYSIZE(hooks);
}

// ---------------------------------------------------------------------------
// The split divider's crash guard (TM40). AppResizeView, the view behind a
// divider drag, keeps the resize data (AppResizeData) it finds the drop in, and
// the app layout, which UpdateDropFeedback replaces at every move with the one
// a drop would give. When the drag starts, the shell asks every app in the
// split for its size limits (UpdateLayoutItemsSizeConstraints). An answer that
// changes them raises APPLICATION_VIEW_CHANGE 15 (SizeConstraintsQueried), and
// the view then computes its drop targets again and makes new resize data from
// that layout. With the divider at the screen's edge that is a layout with one
// app, for which ComputeRightMinWidthMagnetRect fails (E_INVALIDARG): no data
// was left, and the next mouse move read it. Two Explorer dumps of December 1,
// 2026 (26200) are in UpdateAppResizeData+0x11A that way. Windows 10 has the
// same code (1809 and 22H2 checked). The data that was about to be replaced has
// the new limits by then, so it stays.
using AppResizeView_InitAppResizeData_t = HRESULT(__cdecl*)(void* pThis,
                                                            const POINT* point);
AppResizeView_InitAppResizeData_t AppResizeView_InitAppResizeData_Original = nullptr;
std::atomic<bool> g_appResizeGuardQueued{false};
std::atomic<unsigned long> g_appResizeGuardHits{0};

HRESULT __cdecl AppResizeView_InitAppResizeData_Hook(void* pThis, const POINT* point) {
    ActiveHookGuard hookGuard;
    IUnknown** const data = reinterpret_cast<IUnknown**>(
        static_cast<BYTE*>(pThis) + g_pcshellLayout.appResizeData);
    IUnknown* const previous = *data;
    if (previous) previous->AddRef();
    const HRESULT hr = AppResizeView_InitAppResizeData_Original(pThis, point);
    if (!previous) return hr;
    if (FAILED(hr) && !*data) {
        *data = previous;
        const auto n = g_appResizeGuardHits.fetch_add(1, std::memory_order_relaxed) + 1;
        if (n <= 20) {
            Wh_Log(L"[tablet-divider] Windows could not make new resize data (0x%08X) while the divider was dragged; it keeps the data it had #%lu",
                   static_cast<unsigned>(hr), n);
        }
    } else {
        previous->Release();
    }
    return hr;
}

// Installed whatever the settings, as the other crash guards are.
bool InstallAppResizeGuardHook() {
    if (g_appResizeGuardQueued.load(std::memory_order_acquire)) return true;

    HMODULE pcshell = GetModuleHandleW(L"twinui.pcshell.dll");
    if (!pcshell) return false;

    // One attempt per load, as with the other guards.
    g_appResizeGuardQueued.store(true, std::memory_order_release);
    EnsurePcshellLayout();
    if (!g_pcshellLayout.appResizeData) {
        Wh_Log(L"[tablet-divider] divider crash guard not installed: this build's resize view was not recognized");
        return true;
    }
    ExactHook hooks[] = {
        {L"?InitAppResizeData@AppResizeView@@AEAAJAEBUCPoint@Geometry@@@Z",
         reinterpret_cast<void*>(&AppResizeView_InitAppResizeData_Hook),
         reinterpret_cast<void**>(&AppResizeView_InitAppResizeData_Original),
         L"AppResizeView::InitAppResizeData (divider crash guard)", false},
    };
    return InstallExactHooks(pcshell, hooks, ARRAYSIZE(hooks), L"twinui.pcshell.dll") ==
           ARRAYSIZE(hooks);
}

// Captures the live TabletModeViewManager for the drag bridge.
std::atomic<bool> g_dragBridgeHooksQueued{false};

bool InstallTabletDragBridgeHooks() {
    if (g_dragBridgeHooksQueued.load(std::memory_order_acquire)) return true;

    HMODULE pcshell = GetModuleHandleW(L"twinui.pcshell.dll");
    if (!pcshell) return false;

    EnsurePcshellLayout();
    if (!g_tabletModeHandlesMoveSize.load(std::memory_order_relaxed) ||
        !DragBridgeLayoutKnown()) {
        g_dragBridgeHooksQueued.store(true, std::memory_order_release);
        return true;
    }

    ExactHook hooks[] = {
        {L"??0TabletModeViewManager@@QEAA@XZ",
         reinterpret_cast<void*>(&TabletModeViewManager_Ctor_Hook),
         reinterpret_cast<void**>(&TabletModeViewManager_Ctor_Original),
         L"TabletModeViewManager::TabletModeViewManager (drag bridge)", false},
        {L"??1TabletModeViewManager@@UEAA@XZ",
         reinterpret_cast<void*>(&TabletModeViewManager_Dtor_Hook),
         reinterpret_cast<void**>(&TabletModeViewManager_Dtor_Original),
         L"TabletModeViewManager::~TabletModeViewManager (drag bridge)", false},
        {L"?v_WndProc@TabletModeInputHandler@@EEAA_JPEAUHWND__@@I_K_J@Z",
         reinterpret_cast<void*>(&TabletModeInputHandler_WndProc_Hook),
         reinterpret_cast<void**>(&TabletModeInputHandler_WndProc_Original),
         L"TabletModeInputHandler::v_WndProc (drag bridge)", false},
        {L"?SHProcessMessagesUntilEventsEx@@YAKPEAUHWND__@@PEAPEAXKKKK@Z",
         reinterpret_cast<void*>(&Pcshell_SHProcessMessagesUntilEventsEx_Hook),
         reinterpret_cast<void**>(&Pcshell_SHProcessMessagesUntilEventsEx_Original),
         L"twinui.pcshell!SHProcessMessagesUntilEventsEx (wait-cursor trace)", false},
        // The gesture tracer hooks this too; take it here only when the
        // tracer is off, so it is hooked once.
        {g_traceLegacyTabletWindowGestures.load(std::memory_order_relaxed)
             ? L"(installed by the gesture tracer)"
             : L"?RuntimeClassInitialize@TabletModeInputHandler@@QEAAJW4SHOW_WINDOW_ARRANGEMENT_VIEW_SOURCE@@PEAUITabletModeInputCallback@@@Z",
         reinterpret_cast<void*>(&TabletModeInputHandler_RuntimeClassInitialize_Hook),
         reinterpret_cast<void**>(&TabletModeInputHandler_RuntimeClassInitialize_Original),
         L"TabletModeInputHandler::RuntimeClassInitialize (drag bridge)", false},
        {L"?TakeForeground@TabletModeInputHandler@@UEAAJXZ",
         reinterpret_cast<void*>(&TabletModeInputHandler_TakeForeground_Hook),
         reinterpret_cast<void**>(&TabletModeInputHandler_TakeForeground_Original),
         L"TabletModeInputHandler::TakeForeground (elevated-app drags)", false},
        // Snap Assist after a drop (TM28). The gesture tracer hooks
        // ShowSnapAssist too; take it here only when the tracer is off.
        {g_traceLegacyTabletWindowGestures.load(std::memory_order_relaxed)
             ? L"(installed by the gesture tracer)"
             : L"?ShowSnapAssist@TabletModePositioner@@AEAAJXZ",
         reinterpret_cast<void*>(&TabletModePositioner_ShowSnapAssist_Hook),
         reinterpret_cast<void**>(&TabletModePositioner_ShowSnapAssist_Original),
         L"TabletModePositioner::ShowSnapAssist (Snap Assist)", false},
        {L"?AppLayoutChanged@CSnapAssistControllerBase@@UEAAJPEAUIImmersiveMonitor@@PEAUIAppLayoutOperation@@@Z",
         reinterpret_cast<void*>(&CSnapAssistControllerBase_AppLayoutChanged_Hook),
         reinterpret_cast<void**>(&CSnapAssistControllerBase_AppLayoutChanged_Original),
         L"CSnapAssistControllerBase::AppLayoutChanged (Snap Assist)", false},
        {!g_pcshellLayout.guidedForeground
             ? L"(no known layout)"
             : L"?Initialize@GuidedSnapAssistData@@AEAAXAEBV?$vector@V?$ComPtr@UISnappedWindow@@@WRL@Microsoft@@V?$allocator@V?$ComPtr@UISnappedWindow@@@WRL@Microsoft@@@std@@@std@@AEBV?$deque@UtagRECT@@V?$allocator@UtagRECT@@@std@@@3@AEBUCRect@Geometry@@H@Z",
         reinterpret_cast<void*>(&GuidedSnapAssistData_Initialize_Hook),
         reinterpret_cast<void**>(&GuidedSnapAssistData_Initialize_Original),
         L"GuidedSnapAssistData::Initialize (Snap Assist)", false},
        {L"?_EnsureForegroundRight@CMultitaskingViewServiceProvider@@AEAAJ_N@Z",
         reinterpret_cast<void*>(&MultitaskingViewServiceProvider_EnsureForegroundRight_Hook),
         reinterpret_cast<void**>(&MultitaskingViewServiceProvider_EnsureForegroundRight_Original),
         L"CMultitaskingViewServiceProvider::_EnsureForegroundRight (Snap Assist)", false},
        {L"?TryActivate@XamlSnapAssistViewHost@@AEAA_NXZ",
         reinterpret_cast<void*>(&XamlSnapAssistViewHost_TryActivate_Hook),
         reinterpret_cast<void**>(&XamlSnapAssistViewHost_TryActivate_Original),
         L"XamlSnapAssistViewHost::TryActivate (Snap Assist)", false},
        // TM28 diagnostics: the Snap Assist window, its animated close, and
        // the failures pcshell reports during the mod's own request.
        {L"?Show@XamlSnapAssistViewHost@@UEAAJPEAUtagRECT@@W4SNAP_ASSIST_VIEW_FLAGS@@@Z",
         reinterpret_cast<void*>(&XamlSnapAssistViewHost_Show_Hook),
         reinterpret_cast<void**>(&XamlSnapAssistViewHost_Show_Original),
         L"XamlSnapAssistViewHost::Show (Snap Assist trace)", false},
        {L"?DismissViewAnimated@GuidedSnapAssistViewController@@QE$AAAXW4DismissOptions@@@Z",
         reinterpret_cast<void*>(&GuidedSnapAssistViewController_DismissViewAnimated_Hook),
         reinterpret_cast<void**>(&GuidedSnapAssistViewController_DismissViewAnimated_Original),
         L"GuidedSnapAssistViewController::DismissViewAnimated (Snap Assist trace)", false},
        {L"?Return_Hr@in1diag3@details@wil@@YAXPEAXIPEBDJ@Z",
         reinterpret_cast<void*>(&Pcshell_WilReturnHr_Hook),
         reinterpret_cast<void**>(&Pcshell_WilReturnHr_Original),
         L"twinui.pcshell wil Return_Hr (Snap Assist trace)", false},
        {L"?Return_GetLastError@in1diag3@details@wil@@YAJPEAXIPEBD@Z",
         reinterpret_cast<void*>(&Pcshell_WilReturnGetLastError_Hook),
         reinterpret_cast<void**>(&Pcshell_WilReturnGetLastError_Original),
         L"twinui.pcshell wil Return_GetLastError (Snap Assist trace)", false},
        {L"?Return_Win32@in1diag3@details@wil@@YAJPEAXIPEBDK@Z",
         reinterpret_cast<void*>(&Pcshell_WilReturnWin32_Hook),
         reinterpret_cast<void**>(&Pcshell_WilReturnWin32_Original),
         L"twinui.pcshell wil Return_Win32 (Snap Assist trace)", false},
        {L"?Return_CaughtException@in1diag3@details@wil@@YAJPEAXIPEBD@Z",
         reinterpret_cast<void*>(&Pcshell_WilReturnCaughtException_Hook),
         reinterpret_cast<void**>(&Pcshell_WilReturnCaughtException_Original),
         L"twinui.pcshell wil Return_CaughtException (Snap Assist trace)", false},
    };
    InstallExactHooks(pcshell, hooks, ARRAYSIZE(hooks), L"twinui.pcshell.dll");
    g_dragWindowProcHooked.store(hooks[2].installed, std::memory_order_release);
    g_dragBridgeHooksQueued.store(true, std::memory_order_release);
    // Both or neither: the destructor hook is what keeps the pointer safe.
    if (hooks[0].installed && hooks[1].installed) {
        g_dragBridgeLifetimeHooked.store(true, std::memory_order_release);
        return true;
    }
    Wh_Log(L"[tablet-dragbridge] view manager hooks not installed (constructor %d, destructor %d)",
           hooks[0].installed ? 1 : 0, hooks[1].installed ? 1 : 0);
    return false;
}

bool NeedDeferredPcshellHooks() {
    const bool needDragBridge =
        g_tabletModeHandlesMoveSize.load(std::memory_order_relaxed) &&
        !g_dragBridgeHooksQueued.load(std::memory_order_acquire);
    const bool needStartGuard =
        !g_startViewGuardQueued.load(std::memory_order_acquire);
    const bool needTaskGroupsGuard =
        !g_taskGroupsGuardQueued.load(std::memory_order_acquire);
    const bool needSnapAssistGuard =
        !g_snapAssistDismissGuardQueued.load(std::memory_order_acquire);
    const bool needAppResizeGuard =
        !g_appResizeGuardQueued.load(std::memory_order_acquire);
    const bool needGesture =
        g_traceLegacyTabletWindowGestures.load(std::memory_order_relaxed) &&
        !g_pcshellGestureHooksQueued.load(std::memory_order_acquire);
    const bool needTitlebar =
        g_restoreTabletTitlebarOverlay.load(std::memory_order_relaxed) &&
        !g_pcshellTitlebarHookQueued.load(std::memory_order_acquire);
    const bool needWindowProfile =
        g_restoreLegacyWindowManagementProfile.load(std::memory_order_relaxed) &&
        !g_pcshellWindowManagementHookQueued.load(std::memory_order_acquire);
    return needDragBridge || needStartGuard || needTaskGroupsGuard ||
           needSnapAssistGuard || needAppResizeGuard || needGesture || needTitlebar ||
           needWindowProfile;
}

bool InstallDeferredPcshellHooksIfReady() {
    if (!NeedDeferredPcshellHooks()) return true;

    HMODULE pcshell = GetModuleHandleW(L"twinui.pcshell.dll");
    if (!pcshell) return false;

    Wh_Log(L"[tablet-pcshell] twinui.pcshell.dll appeared at %p; installing deferred hooks",
           pcshell);
    SymbolCacheScope symbolCache;

    if (!g_startViewGuardQueued.load(std::memory_order_acquire)) {
        InstallStartViewGuardHook();
    }

    if (!g_taskGroupsGuardQueued.load(std::memory_order_acquire)) {
        InstallTaskGroupsReentrancyGuardHooks();
    }

    if (!g_snapAssistDismissGuardQueued.load(std::memory_order_acquire)) {
        InstallSnapAssistDismissGuardHooks();
    }

    if (!g_appResizeGuardQueued.load(std::memory_order_acquire)) {
        InstallAppResizeGuardHook();
    }

    if (!g_dragBridgeHooksQueued.load(std::memory_order_acquire)) {
        InstallTabletDragBridgeHooks();
    }

    if (g_traceLegacyTabletWindowGestures.load(std::memory_order_relaxed) &&
        !g_pcshellGestureHooksQueued.load(std::memory_order_acquire)) {
        InstallTabletWindowGestureTraceHooks();
    }

    if (g_restoreTabletTitlebarOverlay.load(std::memory_order_relaxed) &&
        !g_pcshellTitlebarHookQueued.load(std::memory_order_acquire)) {
        InstallTabletTitlebarOverlayHooks();
    }

    if (g_restoreLegacyWindowManagementProfile.load(std::memory_order_relaxed) &&
        !g_pcshellWindowManagementHookQueued.load(std::memory_order_acquire)) {
        InstallShellWindowManagementProfileHook();
    }

    if (!Wh_ApplyHookOperations()) {
        Wh_Log(L"[tablet-pcshell] Wh_ApplyHookOperations failed for deferred pcshell hooks");
        return false;
    }

    const bool ready = !NeedDeferredPcshellHooks();
    Wh_Log(L"[tablet-pcshell] deferred hook application complete; gesture=%d titlebar=%d windowProfile=%d ready=%d",
           g_pcshellGestureHooksQueued.load(std::memory_order_acquire) ? 1 : 0,
           g_pcshellTitlebarHookQueued.load(std::memory_order_acquire) ? 1 : 0,
           g_pcshellWindowManagementHookQueued.load(std::memory_order_acquire) ? 1 : 0,
           ready ? 1 : 0);
    return ready;
}

bool InstallTitleBarStartDragServiceTraceHook() {
    // CTitleBarInvoker::v_StartDrag imports IUnknown_QueryService through the exact
    // api-ms-win-shcore-comhelpers-l1-1-0 contract on both supplied twinui builds.
    // Resolve that contract first so the hook lands on the same SHCore host target
    // used by twinui's delay-IAT. shlwapi is retained only as a compatibility fallback.
    const wchar_t* moduleCandidates[] = {
        L"api-ms-win-shcore-comhelpers-l1-1-0.dll",
        L"SHCore.dll",
        L"shlwapi.dll",
    };

    FARPROC proc = nullptr;
    HMODULE resolvedFrom = nullptr;
    const wchar_t* resolvedName = L"<none>";

    for (const wchar_t* candidate : moduleCandidates) {
        HMODULE module = GetModuleHandleW(candidate);
        bool loadedHere = false;
        if (!module) {
            module = LoadLibraryExW(candidate, nullptr,
                                    LOAD_LIBRARY_SEARCH_SYSTEM32);
            loadedHere = (module != nullptr);
        }
        if (!module) {
            continue;
        }

        FARPROC candidateProc = GetProcAddress(module, "IUnknown_QueryService");
        if (candidateProc) {
            proc = candidateProc;
            resolvedFrom = module;
            resolvedName = candidate;
            if (loadedHere) {
                if (g_loadedQueryServiceModule) {
                    FreeLibrary(g_loadedQueryServiceModule);
                }
                g_loadedQueryServiceModule = module;
            }
            break;
        }
        if (loadedHere) {
            FreeLibrary(module);
        }
    }

    if (!proc) {
        Wh_Log(L"[tablet-mouse-startsvc] could not resolve api-ms-win-shcore-comhelpers-l1-1-0!IUnknown_QueryService (or fallbacks): %lu",
               GetLastError());
        return false;
    }

    HMODULE targetModule = nullptr;
    wchar_t targetModuleName[MAX_PATH] = L"<unknown>";
    unsigned long long targetRva = 0;
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                               GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCWSTR>(proc), &targetModule) &&
        targetModule) {
        GetModuleFileNameW(targetModule, targetModuleName, ARRAYSIZE(targetModuleName));
        targetRva = static_cast<unsigned long long>(
            reinterpret_cast<uintptr_t>(proc) -
            reinterpret_cast<uintptr_t>(targetModule));
    }

    if (!Wh_SetFunctionHook(
            reinterpret_cast<void*>(proc),
            reinterpret_cast<void*>(&IUnknown_QueryService_TitleBarTrace_Hook),
            reinterpret_cast<void**>(&IUnknown_QueryService_Original))) {
        Wh_Log(L"[tablet-mouse-startsvc] failed to hook %s!IUnknown_QueryService at %p",
               resolvedName, reinterpret_cast<void*>(proc));
        return false;
    }

    Wh_Log(L"[tablet-mouse-startsvc] queued exact comhelpers IUnknown_QueryService trace resolvedFrom=%s handle=%p target=%p module=%s rva=0x%I64X; no COM vtable patches",
           resolvedName, resolvedFrom, reinterpret_cast<void*>(proc),
           targetModuleName, targetRva);
    return true;
}

// ---------------------------------------------------------------------------
// The taskbar's Back button. twinui's BackTracker::InvokeBack first offers
// Back to a UWP app (its own back, such as going back a page); a desktop app
// goes straight to InvokeSystemBack, the switch to the previous app or to
// Start. The app's answer arrives as an HRESULT
// (WinRTInAppBackHandler::AsyncCallResult::Invoke: S_OK -> response 0,
// "handled"; E_NOTIMPL -> 1; other failures -> 2), and
// BackTracker::InAppBackResult runs the system back only for a nonzero
// response while its state (object+0x218: 1 not set up, 2 Tablet Mode, 3
// desktop, from TabletModeController's TabletModeChanged notification) says
// Tablet Mode. These four hooks only log; the UWP answer itself is fixed
// below (TM24).
// ---------------------------------------------------------------------------
using BackTrackerTabletModeChanged_t = HRESULT(__cdecl*)(void* listener, int state);
using BackTrackerInvokeBack_t = HRESULT(__cdecl*)(void* service, int flags);
using BackTrackerInAppBackResult_t = HRESULT(__cdecl*)(void* notifications,
                                                       void* view, int response);
using BackTrackerInvokeSystemBack_t = HRESULT(__cdecl*)(void* object);
BackTrackerTabletModeChanged_t BackTracker_TabletModeChanged_Original = nullptr;
BackTrackerInvokeBack_t BackTracker_InvokeBack_Original = nullptr;
BackTrackerInAppBackResult_t BackTracker_InAppBackResult_Original = nullptr;
BackTrackerInvokeSystemBack_t BackTracker_InvokeSystemBack_Original = nullptr;

// twinui 26200's BackTracker: IBackComponentService at +0x58,
// IInAppBackHandlerNotifications at +0x60, ITabletModeChangeListener at +0x68
// (each method's this adjustment), the state at +0x218.
constexpr ptrdiff_t kBackTrackerServiceOffset = 0x58;
constexpr ptrdiff_t kBackTrackerNotificationsOffset = 0x60;
constexpr ptrdiff_t kBackTrackerListenerOffset = 0x68;
constexpr ptrdiff_t kBackTrackerStateOffset = 0x218;

// The offsets come from 26200's twinui. These hooks only log, so other builds
// do without them.
bool BackTrackerLayoutKnown() {
    return g_twinuiIsValidatedBuild;
}

int ReadBackTrackerState(void* object) {
    if (!object || !BackTrackerLayoutKnown()) return -1;
    return *reinterpret_cast<volatile int*>(static_cast<BYTE*>(object) +
                                            kBackTrackerStateOffset);
}

HRESULT __cdecl BackTracker_TabletModeChanged_Hook(void* listener, int state) {
    ActiveHookGuard hookGuard;
    void* object =
        listener ? static_cast<BYTE*>(listener) - kBackTrackerListenerOffset : nullptr;
    const int before = ReadBackTrackerState(object);
    const HRESULT hr = BackTracker_TabletModeChanged_Original(listener, state);
    Wh_Log(L"[tablet-back] BackTracker::TabletModeChanged(%d) state %d -> %d hr=0x%08X",
           state, before, ReadBackTrackerState(object), static_cast<unsigned>(hr));
    return hr;
}

HRESULT __cdecl BackTracker_InvokeBack_Hook(void* service, int flags) {
    ActiveHookGuard hookGuard;
    void* object =
        service ? static_cast<BYTE*>(service) - kBackTrackerServiceOffset : nullptr;
    const int state = ReadBackTrackerState(object);
    const HRESULT hr = BackTracker_InvokeBack_Original(service, flags);
    Wh_Log(L"[tablet-back] BackTracker::InvokeBack(flags=0x%X) state=%d (Tablet Mode %d) -> 0x%08X",
           flags, state, g_compatActive.load(std::memory_order_acquire) ? 1 : 0,
           static_cast<unsigned>(hr));
    return hr;
}

HRESULT __cdecl BackTracker_InAppBackResult_Hook(void* notifications, void* view,
                                                 int response) {
    ActiveHookGuard hookGuard;
    void* object = notifications
                       ? static_cast<BYTE*>(notifications) - kBackTrackerNotificationsOffset
                       : nullptr;
    const int state = ReadBackTrackerState(object);
    const HRESULT hr =
        BackTracker_InAppBackResult_Original(notifications, view, response);
    Wh_Log(L"[tablet-back] BackTracker::InAppBackResult(view=%p, response=%d) state=%d -> 0x%08X",
           view, response, state, static_cast<unsigned>(hr));
    return hr;
}

HRESULT __cdecl BackTracker_InvokeSystemBack_Hook(void* object) {
    ActiveHookGuard hookGuard;
    const HRESULT hr = BackTracker_InvokeSystemBack_Original(object);
    Wh_Log(L"[tablet-back] BackTracker::InvokeSystemBack -> 0x%08X",
           static_cast<unsigned>(hr));
    return hr;
}

// TM24: a UWP app's Back, finished with the app's answer as on Windows 10.
// pcshell's UwpWindowWrapperBase::TryBack (the same on Windows 10 apart from
// offsets) runs a lambda on the MTA that refuses a second Back while one is
// pending (+0xB8, E_PENDING), calls v_TryBack for an IAsyncOperation<bool>,
// marks the Back pending, keeps the caller's handler as an agile reference
// (+0xC0) and completes it from the operation's Completed handler:
// OnBackComplete(handled) clears the mark under the wrapper's lock and
// invokes the handler, which ends in BackTracker::InAppBackResult. Windows
// 10's v_TryBack got an operation that completed when the app answered.
// 26200's (UwpWindowWrapper::v_TryBack: [this+0x118] -> slot 19 -> slot 5 ->
// UniversalAppModelInProcStatics::SystemKeyPressedAsync(view [this+0x128],
// Back)) gets one that windowmanagementapi completes with true right after a
// one-way send, so OnBackComplete(true) runs before the app is even asked.
// While sihost.exe relays the answers (kBackRelayWindowClass), the mod holds
// that OnBackComplete and makes the call with the app's answer instead; with
// no answer within kUwpBackAnswerTimeoutMs it makes the held call as 26200
// did. Validated 26200 pcshell only.
using UwpWindowWrapperVTryBack_t = void(__cdecl*)(void* pThis, void** operation);
using WrapperOnBackComplete_t = void(__cdecl*)(void* pThis, bool handled);
UwpWindowWrapperVTryBack_t UwpWindowWrapper_v_TryBack_Original = nullptr;
WrapperOnBackComplete_t UwpWindowWrapperBase_OnBackComplete_Original = nullptr;

constexpr ULONGLONG kUwpBackAnswerTimeoutMs = 3000;
// Posted to the relay window when a Back starts waiting, so that its thread
// recomputes the next deadline.
constexpr UINT kBackRelayRecheck = WM_APP + 0x24;
// Posted to the relay window when an OnBackComplete whose app had already
// answered was held: the relay thread makes the call (see the hook).
constexpr UINT kBackRelayCompleteAnswered = WM_APP + 0x25;

struct PendingUwpBack {
    BYTE* wrapper;    // UwpWindowWrapperBase, also its IUnknown
    UINT view;        // [wrapper+0x128], the app's CoreWindow
    ULONGLONG since;  // when v_TryBack was called
    bool held;        // OnBackComplete held back; the wrapper is AddRef'd
    bool answered;    // the app answered before OnBackComplete ran
    bool handled;     // that answer
};

SRWLOCK g_uwpBackLock = SRWLOCK_INIT;
std::vector<PendingUwpBack> g_uwpBacks;  // g_uwpBackLock
bool g_uwpBackRelayActive = false;       // g_uwpBackLock
std::atomic<HWND> g_uwpBackRelayWindow{nullptr};
HANDLE g_uwpBackRelayThread = nullptr;
UINT g_uwpBackAnswerMessage = 0;

bool SihostBackRelayPresent() {
    HANDLE presence = OpenMutexW(SYNCHRONIZE, FALSE, kBackRelayPresenceName);
    if (!presence) return false;
    CloseHandle(presence);
    return true;
}

void __cdecl UwpWindowWrapper_v_TryBack_Hook(void* pThis, void** operation) {
    ActiveHookGuard hookGuard;
    auto* wrapper = static_cast<BYTE*>(pThis);
    const UINT view = *reinterpret_cast<const UINT*>(wrapper + g_pcshellLayout.uwpWrapperView);
    // Noted before the request goes out, so that even an answer arriving at
    // once finds it.
    const bool relay = SihostBackRelayPresent();
    bool waiting = false;
    if (relay) {
        AcquireSRWLockExclusive(&g_uwpBackLock);
        if (g_uwpBackRelayActive) {
            // TryBack refuses a second Back while one is pending, so an older
            // entry for this wrapper never reached OnBackComplete.
            g_uwpBacks.erase(std::remove_if(g_uwpBacks.begin(), g_uwpBacks.end(),
                                            [wrapper](const PendingUwpBack& pending) {
                                                return pending.wrapper == wrapper &&
                                                       !pending.held;
                                            }),
                             g_uwpBacks.end());
            g_uwpBacks.push_back({wrapper, view, GetTickCount64(), false, false, false});
            waiting = true;
        }
        ReleaseSRWLockExclusive(&g_uwpBackLock);
    }
    UwpWindowWrapper_v_TryBack_Original(pThis, operation);
    if (waiting) {
        if (HWND window = g_uwpBackRelayWindow.load(std::memory_order_acquire)) {
            PostMessageW(window, kBackRelayRecheck, 0, 0);
        }
    }
    Wh_Log(L"[tablet-back] UwpWindowWrapper::v_TryBack view=0x%X operation=%p; %s", view,
           operation ? *operation : nullptr,
           waiting ? L"waiting for the app's answer from sihost.exe"
                   : (relay ? L"Explorer's relay window is not ready"
                            : L"no answer relay (the sihost.exe part is not running)"));
}

void __cdecl UwpWindowWrapperBase_OnBackComplete_Hook(void* pThis, bool handled) {
    ActiveHookGuard hookGuard;
    auto* wrapper = static_cast<BYTE*>(pThis);
    bool hold = false;
    bool answered = false;
    bool answer = false;
    UINT view = 0;
    AcquireSRWLockExclusive(&g_uwpBackLock);
    if (g_uwpBackRelayActive) {
        for (auto it = g_uwpBacks.begin(); it != g_uwpBacks.end(); ++it) {
            if (it->wrapper != wrapper || it->held) continue;
            view = it->view;
            // Held even when the app has answered already: the call is made
            // from the relay thread. This one can run inline in
            // CImmersiveApp::TryInvokeBack, which holds the shell's window
            // lock (CIAMGlobals) meanwhile, and a Back the app didn't handle
            // goes on to cloak the app on the view manager's thread, which
            // waits for that lock while this thread waits for it: Explorer
            // and its taskbar hung (TM29).
            answered = it->answered;
            answer = it->handled;
            // Keeps the wrapper alive until the held call is made.
            reinterpret_cast<IUnknown*>(wrapper)->AddRef();
            it->held = true;
            hold = true;
            break;
        }
    }
    ReleaseSRWLockExclusive(&g_uwpBackLock);
    if (hold && answered) {
        Wh_Log(L"[tablet-back] OnBackComplete for view 0x%X: the app already answered handled=%d (the operation said %d); completing it from the relay thread",
               view, answer ? 1 : 0, handled ? 1 : 0);
        // If the post fails, ExpireUwpBacks makes the call with the answer.
        if (HWND window = g_uwpBackRelayWindow.load(std::memory_order_acquire)) {
            PostMessageW(window, kBackRelayCompleteAnswered, 0, 0);
        }
        return;
    }
    if (hold) {
        Wh_Log(L"[tablet-back] OnBackComplete(handled=%d) for view 0x%X held until the app answers",
               handled ? 1 : 0, view);
        return;
    }
    Wh_Log(L"[tablet-back] UwpWindowWrapperBase::OnBackComplete(handled=%d)",
           handled ? 1 : 0);
    UwpWindowWrapperBase_OnBackComplete_Original(pThis, handled);
}

// Relay thread (MTA): the held call, as the operation's handler would have
// made it.
void CompleteHeldUwpBack(BYTE* wrapper, bool handled) {
    UwpWindowWrapperBase_OnBackComplete_Original(wrapper, handled);
    reinterpret_cast<IUnknown*>(wrapper)->Release();
}

// Relay thread.
void OnUwpBackAnswer(UINT view, bool handled) {
    BYTE* held = nullptr;
    bool found = false;
    ULONGLONG waited = 0;
    AcquireSRWLockExclusive(&g_uwpBackLock);
    for (auto it = g_uwpBacks.begin(); it != g_uwpBacks.end(); ++it) {
        if (it->view != view || it->answered) continue;
        found = true;
        waited = GetTickCount64() - it->since;
        if (it->held) {
            held = it->wrapper;
            g_uwpBacks.erase(it);
        } else {
            it->answered = true;
            it->handled = handled;
        }
        break;
    }
    ReleaseSRWLockExclusive(&g_uwpBackLock);
    Wh_Log(L"[tablet-back] sihost.exe: view 0x%X answered Back handled=%d after %I64u ms; %s",
           view, handled ? 1 : 0, static_cast<unsigned long long>(waited),
           held ? L"completing the held Back"
                : (found ? L"before OnBackComplete" : L"no Back is waiting for it"));
    if (held) CompleteHeldUwpBack(held, handled);
}

// Relay thread: the held calls whose app had answered first.
void CompleteAnsweredUwpBacks() {
    std::vector<std::pair<BYTE*, bool>> ready;
    AcquireSRWLockExclusive(&g_uwpBackLock);
    for (auto it = g_uwpBacks.begin(); it != g_uwpBacks.end();) {
        if (it->held && it->answered) {
            ready.emplace_back(it->wrapper, it->handled);
            it = g_uwpBacks.erase(it);
        } else {
            ++it;
        }
    }
    ReleaseSRWLockExclusive(&g_uwpBackLock);
    for (const auto& [wrapper, handled] : ready) CompleteHeldUwpBack(wrapper, handled);
}

// Relay thread. Returns the time until the next deadline.
DWORD ExpireUwpBacks() {
    std::vector<std::pair<BYTE*, bool>> expired;
    DWORD next = INFINITE;
    const ULONGLONG now = GetTickCount64();
    AcquireSRWLockExclusive(&g_uwpBackLock);
    for (auto it = g_uwpBacks.begin(); it != g_uwpBacks.end();) {
        const ULONGLONG age = now - it->since;
        if (age >= kUwpBackAnswerTimeoutMs) {
            if (it->held) {
                expired.emplace_back(it->wrapper, it->answered ? it->handled : true);
            }
            it = g_uwpBacks.erase(it);
            continue;
        }
        next = std::min<DWORD>(next, static_cast<DWORD>(kUwpBackAnswerTimeoutMs - age));
        ++it;
    }
    ReleaseSRWLockExclusive(&g_uwpBackLock);
    for (const auto& [wrapper, handled] : expired) {
        Wh_Log(L"[tablet-back] held Back still waiting after %I64u ms; completing it as handled=%d",
               static_cast<unsigned long long>(kUwpBackAnswerTimeoutMs), handled ? 1 : 0);
        CompleteHeldUwpBack(wrapper, handled);
    }
    return next;
}

// Relay thread, stopping: no Back waits any more.
void FlushUwpBacks() {
    std::vector<PendingUwpBack> pending;
    AcquireSRWLockExclusive(&g_uwpBackLock);
    g_uwpBackRelayActive = false;
    pending.swap(g_uwpBacks);
    ReleaseSRWLockExclusive(&g_uwpBackLock);
    for (const PendingUwpBack& entry : pending) {
        if (!entry.held) continue;
        Wh_Log(L"[tablet-back] completing the held Back for view 0x%X as handled (relay stopping)",
               entry.view);
        CompleteHeldUwpBack(entry.wrapper, true);
    }
}

LRESULT CALLBACK UwpBackRelayWndProc(HWND hwnd, UINT message, WPARAM wParam,
                                     LPARAM lParam) {
    if (g_uwpBackAnswerMessage && message == g_uwpBackAnswerMessage) {
        OnUwpBackAnswer(static_cast<UINT>(wParam), lParam != 0);
        return 0;
    }
    if (message == kBackRelayRecheck) return 0;  // The loop recomputes its wait.
    if (message == kBackRelayCompleteAnswered) {
        CompleteAnsweredUwpBacks();
        return 0;
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

DWORD WINAPI UwpBackRelayThreadProc(void*) {
    // Only the shell's Explorer gets the answers.
    for (;;) {
        if (WaitForSingleObject(g_stopEvent, 250) != WAIT_TIMEOUT) return 0;
        if (ShellInitializationLooksReady()) break;
        if (GetShellWindow() && !CurrentProcessOwnsShell(false)) return 0;
    }
    // The held OnBackComplete resolves an agile reference and calls into
    // BackTracker; natively it runs on the MTA too.
    const HRESULT coInit = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    g_uwpBackAnswerMessage = RegisterWindowMessageW(kBackRelayMessageName);
    HINSTANCE instance = GetThisModule();
    WNDCLASSEXW relayClass{};
    relayClass.cbSize = sizeof(relayClass);
    relayClass.lpfnWndProc = UwpBackRelayWndProc;
    relayClass.hInstance = instance;
    relayClass.lpszClassName = kBackRelayWindowClass;
    RegisterClassExW(&relayClass);
    HWND window = g_uwpBackAnswerMessage
                      ? CreateWindowExW(0, kBackRelayWindowClass, nullptr, 0, 0, 0, 0, 0,
                                        HWND_MESSAGE, nullptr, instance, nullptr)
                      : nullptr;
    if (!window) {
        Wh_Log(L"[tablet-back] the Back answer relay window failed: %lu", GetLastError());
    } else {
        g_uwpBackRelayWindow.store(window, std::memory_order_release);
        AcquireSRWLockExclusive(&g_uwpBackLock);
        g_uwpBackRelayActive = true;
        ReleaseSRWLockExclusive(&g_uwpBackLock);
        Wh_Log(L"[tablet-back] UWP apps' Back answers from sihost.exe arrive at window %p (sihost.exe part %s)",
               window, SihostBackRelayPresent() ? L"running" : L"not running yet");
        DWORD timeout = INFINITE;
        for (;;) {
            const HANDLE stopEvent = g_stopEvent.load(std::memory_order_acquire);
            if (!stopEvent) break;
            const DWORD wait = MsgWaitForMultipleObjectsEx(1, &stopEvent, timeout,
                                                           QS_ALLINPUT, MWMO_INPUTAVAILABLE);
            if (wait == WAIT_OBJECT_0 || wait == WAIT_FAILED) break;
            MSG msg;
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
                DispatchMessageW(&msg);
            }
            timeout = ExpireUwpBacks();
        }
        FlushUwpBacks();
        g_uwpBackRelayWindow.store(nullptr, std::memory_order_release);
        DestroyWindow(window);
    }
    UnregisterClassW(kBackRelayWindowClass, instance);
    if (SUCCEEDED(coInit)) CoUninitialize();
    return 0;
}

bool InstallUwpBackHooks() {
    HMODULE pcshell = GetModuleHandleW(L"twinui.pcshell.dll");
    if (pcshell) EnsurePcshellLayout();
    // Up to 23H2 the app's answer still reaches Explorer, as on Windows 10.
    if (!pcshell || OsBuild() < 26100 || !g_pcshellLayout.uwpWrapperView) {
        Wh_Log(L"[tablet-back] UWP Back hooks not installed (pcshell %p, build %lu, view id at +0x%I64X)",
               pcshell, OsBuild(),
               static_cast<unsigned long long>(g_pcshellLayout.uwpWrapperView));
        return false;
    }
    ExactHook hooks[] = {
        {L"?OnBackComplete@UwpWindowWrapperBase@@AEAAX_N@Z",
         reinterpret_cast<void*>(&UwpWindowWrapperBase_OnBackComplete_Hook),
         reinterpret_cast<void**>(&UwpWindowWrapperBase_OnBackComplete_Original),
         L"UwpWindowWrapperBase::OnBackComplete", false},
        {L"?v_TryBack@UwpWindowWrapper@@EEAAXPEAPEAU?$IAsyncOperation@_N@Foundation@Windows@@@Z",
         reinterpret_cast<void*>(&UwpWindowWrapper_v_TryBack_Hook),
         reinterpret_cast<void**>(&UwpWindowWrapper_v_TryBack_Original),
         L"UwpWindowWrapper::v_TryBack", false},
    };
    const size_t installed =
        InstallExactHooks(pcshell, hooks, ARRAYSIZE(hooks), L"twinui.pcshell.dll");
    Wh_Log(L"[tablet-back] installed %Iu/%Iu UWP Back hooks", installed, ARRAYSIZE(hooks));
    return installed == ARRAYSIZE(hooks);
}

bool InstallBackTrackerHooks() {
    HMODULE twinui = g_twinui ? g_twinui : GetModuleHandleW(L"twinui.dll");
    if (!twinui || !BackTrackerLayoutKnown()) {
        Wh_Log(L"[tablet-back] BackTracker hooks not installed (twinui %p, layout %s)",
               twinui, BackTrackerLayoutKnown() ? L"known" : L"not the 26200 one");
        return false;
    }
    ExactHook hooks[] = {
        {L"?TabletModeChanged@BackTracker@@UEAAJW4_TABLETMODESTATE@@@Z",
         reinterpret_cast<void*>(&BackTracker_TabletModeChanged_Hook),
         reinterpret_cast<void**>(&BackTracker_TabletModeChanged_Original),
         L"BackTracker::TabletModeChanged", false},
        {L"?InvokeBack@BackTracker@@UEAAJW4BACK_INVOKE_FLAGS@@@Z",
         reinterpret_cast<void*>(&BackTracker_InvokeBack_Hook),
         reinterpret_cast<void**>(&BackTracker_InvokeBack_Original),
         L"BackTracker::InvokeBack", false},
        {L"?InAppBackResult@BackTracker@@UEAAJPEAUIApplicationView@@W4InAppBackResponse@@@Z",
         reinterpret_cast<void*>(&BackTracker_InAppBackResult_Hook),
         reinterpret_cast<void**>(&BackTracker_InAppBackResult_Original),
         L"BackTracker::InAppBackResult", false},
        {L"?InvokeSystemBack@BackTracker@@AEAAJXZ",
         reinterpret_cast<void*>(&BackTracker_InvokeSystemBack_Hook),
         reinterpret_cast<void**>(&BackTracker_InvokeSystemBack_Original),
         L"BackTracker::InvokeSystemBack", false},
    };
    const size_t installed =
        InstallExactHooks(twinui, hooks, ARRAYSIZE(hooks), L"twinui.dll");
    Wh_Log(L"[tablet-back] installed %Iu/%Iu BackTracker hooks", installed,
           ARRAYSIZE(hooks));
    return installed == ARRAYSIZE(hooks);
}

bool InstallTwinuiEdgeInputTraceHooks() {
    const bool trace = g_traceLegacyTabletWindowGestures.load(std::memory_order_relaxed);
    const bool gate = g_restoreLegacyEdgeSwipeGate.load(std::memory_order_relaxed);
    const bool mouseFix = g_restoreLegacyMouseDrag.load(std::memory_order_relaxed);
    const bool mouseGate =
        g_restoreLegacyTitlebarMouseInvocationGate.load(std::memory_order_relaxed);
    if (!trace && !gate && !mouseFix && !mouseGate) {
        return true;
    }

    HMODULE twinui = g_twinui ? g_twinui : GetModuleHandleW(L"twinui.dll");
    if (twinui) {
        void* callers[4] = {};
        ExactHook lookups[] = {
            {L"?_LayoutEdgeUiInputs@CEdgeUiManager@@AEAAJW4EDGEUI_LAYOUT_REASON@@@Z", nullptr,
             &callers[0], L"", false},
            {L"?_OnPointerUpdate@CEdgeUiInput@@AEAAXIUtagPOINT@@@Z", nullptr, &callers[1],
             L"", false},
            {L"?MouseHitCornerOrEdge@CEdgeUiManager@@UEAAJPEAUIEdgeUiInput@@_N1UtagPOINT@@PEA_NPEAPEAUIEdgeUiMouseInvocation@@@Z",
             nullptr, &callers[2], L"", false},
            {L"?MouseDragStart@CEdgeUiManager@@UEAAJPEAUIEdgeUiInput@@PEAPEAUIEdgeUiMouseInvocation@@@Z",
             nullptr, &callers[3], L"", false},

        };
        InstallExactHooks(twinui, lookups, ARRAYSIZE(lookups), L"twinui.dll");
        g_twinuiCallers.layoutEdgeUiInputs = reinterpret_cast<uintptr_t>(callers[0]);
        g_twinuiCallers.edgePointerUpdate = reinterpret_cast<uintptr_t>(callers[1]);
        g_twinuiCallers.mouseHit = reinterpret_cast<uintptr_t>(callers[2]);
        g_twinuiCallers.mouseDragStart = reinterpret_cast<uintptr_t>(callers[3]);
    }
    if (!twinui) {
        Wh_Log(L"[tablet-edge] twinui.dll isn't loaded; edge-input tracer not installed");
        return false;
    }

    // Looked up in the same pass over twinui's symbols as the hooks.
    void* disableTitlebarFlag = nullptr;
    void* disableTopLeftFlag = nullptr;
    void* disableTopRightFlag = nullptr;
    void* getAssignedEdge = nullptr;
    void* getListenerHwnd = nullptr;

    ExactHook hooks[] = {
        {L"?s_fDisableTitlebarInvocation@CEdgeUiInput@@0_NA", nullptr,
         &disableTitlebarFlag, L"CEdgeUiInput::s_fDisableTitlebarInvocation", false},
        {L"?s_fDisableTopLeft@CEdgeUiInput@@0_NA", nullptr, &disableTopLeftFlag,
         L"CEdgeUiInput::s_fDisableTopLeft", false},
        {L"?s_fDisableTopRight@CEdgeUiInput@@0_NA", nullptr, &disableTopRightFlag,
         L"CEdgeUiInput::s_fDisableTopRight", false},
        {L"?GetAssignedEdge@CEdgeUiInput@@UEAAJPEAW4EDGEUI_INDEX@@@Z", nullptr,
         &getAssignedEdge, L"CEdgeUiInput::GetAssignedEdge", false},
        {L"?GetListenerHwnd@CEdgeUiInput@@UEAAPEAUHWND__@@XZ", nullptr,
         &getListenerHwnd, L"CEdgeUiInput::GetListenerHwnd", false},
        {L"?IsTabletMode@TabletModeHelpers@@YA_NXZ",
         reinterpret_cast<void*>(&Twinui_TabletModeHelpers_IsTabletMode_EdgeScoped_Hook),
         reinterpret_cast<void**>(&Twinui_TabletModeHelpers_IsTabletMode_Original),
         L"twinui!TabletModeHelpers::IsTabletMode (edge-scoped)", false},
        {L"?_LayoutEdgeUiInputs@CEdgeUiManager@@AEAAJW4EDGEUI_LAYOUT_REASON@@@Z",
         reinterpret_cast<void*>(&CEdgeUiManager_LayoutEdgeUiInputs_Hook),
         reinterpret_cast<void**>(&CEdgeUiManager_LayoutEdgeUiInputs_Original),
         L"CEdgeUiManager::_LayoutEdgeUiInputs", false},
        {L"?PerformDelayedInitialization@CEdgeUiManager@@UEAAJXZ",
         reinterpret_cast<void*>(&CEdgeUiManager_PerformDelayedInitialization_Hook),
         reinterpret_cast<void**>(&CEdgeUiManager_PerformDelayedInitialization_Original),
         L"CEdgeUiManager::PerformDelayedInitialization", false},
        {L"?InputObserveStart@CEdgeUiManager@@UEAAJPEAUIEdgeUiInput@@@Z",
         reinterpret_cast<void*>(&CEdgeUiManager_InputObserveStart_Hook),
         reinterpret_cast<void**>(&CEdgeUiManager_InputObserveStart_Original),
         L"CEdgeUiManager::InputObserveStart", false},
        {L"?SetVisible@CEdgeUiInput@@UEAAJ_N@Z",
         reinterpret_cast<void*>(&CEdgeUiInput_SetVisible_Hook),
         reinterpret_cast<void**>(&CEdgeUiInput_SetVisible_Original),
         L"CEdgeUiInput::SetVisible", false},
        {L"?Position@CEdgeUiInput@@UEAAJPEBUtagRECT@@W4EDGEUI_LAYOUT_REASON@@_N@Z",
         reinterpret_cast<void*>(&CEdgeUiInput_Position_Hook),
         reinterpret_cast<void**>(&CEdgeUiInput_Position_Original),
         L"CEdgeUiInput::Position (Windows 10's empty top listener)", false},
        {L"?_RegisterRawInput@CEdgeUiInput@@AEAAX_N@Z",
         reinterpret_cast<void*>(&CEdgeUiInput_RegisterRawInput_Hook),
         reinterpret_cast<void**>(&CEdgeUiInput_RegisterRawInput_Original),
         L"CEdgeUiInput::_RegisterRawInput", false},
        {L"?_IndexFromEdgeInput@CEdgeUiManager@@AEAA?AW4EDGEUI_INDEX@@PEAUIEdgeUiInput@@@Z",
         reinterpret_cast<void*>(&CEdgeUiManager_IndexFromEdgeInput_Hook),
         reinterpret_cast<void**>(&CEdgeUiManager_IndexFromEdgeInput_Original),
         L"CEdgeUiManager::_IndexFromEdgeInput (mouse-scoped)", false},
        {L"?MouseDragStart@CEdgeUiManager@@UEAAJPEAUIEdgeUiInput@@PEAPEAUIEdgeUiMouseInvocation@@@Z",
         reinterpret_cast<void*>(&CEdgeUiManager_MouseDragStart_Hook),
         reinterpret_cast<void**>(&CEdgeUiManager_MouseDragStart_Original),
         L"CEdgeUiManager::MouseDragStart", false},
        {L"?_AcquireMouseInvokerForEdge@CEdgeUiManager@@AEAAJW4EDGEUI_INDEX@@PEAPEAUIEdgeUiMouseInvocation@@@Z",
         reinterpret_cast<void*>(&CEdgeUiManager_AcquireMouseInvokerForEdge_Hook),
         reinterpret_cast<void**>(&CEdgeUiManager_AcquireMouseInvokerForEdge_Original),
         L"CEdgeUiManager::_AcquireMouseInvokerForEdge", false},
        {L"?ObservedMouseButtonDown@CEdgeUiInput@@UEAAJUtagPOINT@@W4RAW_INPUT_MOUSE_BUTTON@@@Z",
         reinterpret_cast<void*>(&CEdgeUiInput_ObservedMouseButtonDown_Hook),
         reinterpret_cast<void**>(&CEdgeUiInput_ObservedMouseButtonDown_Original),
         L"CEdgeUiInput::ObservedMouseButtonDown", false},
        {L"?ObservedMouseMove@CEdgeUiInput@@UEAAJUtagPOINT@@G0@Z",
         reinterpret_cast<void*>(&CEdgeUiInput_ObservedMouseMove_Hook),
         reinterpret_cast<void**>(&CEdgeUiInput_ObservedMouseMove_Original),
         L"CEdgeUiInput::ObservedMouseMove", false},
        {L"?ObservedMouseButtonDown@CEdgeInvoker@@UEAAJUtagPOINT@@@Z",
         reinterpret_cast<void*>(&CEdgeInvoker_ObservedMouseButtonDown_Hook),
         reinterpret_cast<void**>(&CEdgeInvoker_ObservedMouseButtonDown_Original),
         L"CEdgeInvoker::ObservedMouseButtonDown", false},
        {L"?ObservedMouseMove@CEdgeInvoker@@UEAAJUtagPOINT@@0@Z",
         reinterpret_cast<void*>(&CEdgeInvoker_ObservedMouseMove_Hook),
         reinterpret_cast<void**>(&CEdgeInvoker_ObservedMouseMove_Original),
         L"CEdgeInvoker::ObservedMouseMove", false},
        {L"?StartDrag@CEdgeInvoker@@UEAAJUtagPOINT@@@Z",
         reinterpret_cast<void*>(&CEdgeInvoker_StartDrag_Hook),
         reinterpret_cast<void**>(&CEdgeInvoker_StartDrag_Original),
         L"CEdgeInvoker::StartDrag", false},
        {L"?v_ObservedMouseButtonDown@CTitleBarInvoker@@MEAAXUtagPOINT@@@Z",
         reinterpret_cast<void*>(&CTitleBarInvoker_v_ObservedMouseButtonDown_Hook),
         reinterpret_cast<void**>(&CTitleBarInvoker_v_ObservedMouseButtonDown_Original),
         L"CTitleBarInvoker::v_ObservedMouseButtonDown", false},
        {L"?v_ObservedMouseMove@CTitleBarInvoker@@MEAAXUtagPOINT@@@Z",
         reinterpret_cast<void*>(&CTitleBarInvoker_v_ObservedMouseMove_Hook),
         reinterpret_cast<void**>(&CTitleBarInvoker_v_ObservedMouseMove_Original),
         L"CTitleBarInvoker::v_ObservedMouseMove", false},
        {L"?v_StartDrag@CTitleBarInvoker@@MEAAJUtagPOINT@@@Z",
         reinterpret_cast<void*>(&CTitleBarInvoker_v_StartDrag_Hook),
         reinterpret_cast<void**>(&CTitleBarInvoker_v_StartDrag_Original),
         L"CTitleBarInvoker::v_StartDrag", false},
        {L"?v_ContinueDrag@CTitleBarInvoker@@MEAAJUtagPOINT@@@Z",
         reinterpret_cast<void*>(&CTitleBarInvoker_v_ContinueDrag_Hook),
         reinterpret_cast<void**>(&CTitleBarInvoker_v_ContinueDrag_Original),
         L"CTitleBarInvoker::v_ContinueDrag", false},
        {L"?v_CommitDrag@CTitleBarInvoker@@MEAAJUtagPOINT@@@Z",
         reinterpret_cast<void*>(&CTitleBarInvoker_v_CommitDrag_Hook),
         reinterpret_cast<void**>(&CTitleBarInvoker_v_CommitDrag_Original),
         L"CTitleBarInvoker::v_CommitDrag", false},
        {L"?v_CancelDrag@CTitleBarInvoker@@MEAAJXZ",
         reinterpret_cast<void*>(&CTitleBarInvoker_v_CancelDrag_Hook),
         reinterpret_cast<void**>(&CTitleBarInvoker_v_CancelDrag_Original),
         L"CTitleBarInvoker::v_CancelDrag", false},
        {L"?v_ObservedMouseButtonDown@CTaskbarInvoker@@MEAAXUtagPOINT@@@Z",
         reinterpret_cast<void*>(&CTaskbarInvoker_v_ObservedMouseButtonDown_Hook),
         reinterpret_cast<void**>(&CTaskbarInvoker_v_ObservedMouseButtonDown_Original),
         L"CTaskbarInvoker::v_ObservedMouseButtonDown", false},
        {L"?v_ObservedMouseMove@CTaskbarInvoker@@MEAAXUtagPOINT@@@Z",
         reinterpret_cast<void*>(&CTaskbarInvoker_v_ObservedMouseMove_Hook),
         reinterpret_cast<void**>(&CTaskbarInvoker_v_ObservedMouseMove_Original),
         L"CTaskbarInvoker::v_ObservedMouseMove", false},
        {L"?_HandleObservedMouseInput@CEdgeUiInput@@AEAAX_NUtagPOINT@@1@Z",
         reinterpret_cast<void*>(&CEdgeUiInput_HandleObservedMouseInput_Hook),
         reinterpret_cast<void**>(&CEdgeUiInput_HandleObservedMouseInput_Original),
         L"CEdgeUiInput::_HandleObservedMouseInput", false},
        {L"?_WndProc@CEdgeUiInput@@AEAA_JI_K_J_N@Z",
         reinterpret_cast<void*>(&CEdgeUiInput_WndProc_Hook),
         reinterpret_cast<void**>(&CEdgeUiInput_WndProc_Original),
         L"CEdgeUiInput::_WndProc (mouse trace)", false},
        {L"?_IsTopEdge@CEdgeUiInput@@AEAA_NXZ",
         reinterpret_cast<void*>(&CEdgeUiInput_IsTopEdge_Hook),
         reinterpret_cast<void**>(&CEdgeUiInput_IsTopEdge_Original),
         L"CEdgeUiInput::_IsTopEdge (mouse-scoped)", false},
        {L"?_IsCurrentInputFromMouseOrPen@CEdgeUiInput@@AEAAHXZ",
         reinterpret_cast<void*>(&CEdgeUiInput_IsCurrentInputFromMouseOrPen_Hook),
         reinterpret_cast<void**>(&CEdgeUiInput_IsCurrentInputFromMouseOrPen_Original),
         L"CEdgeUiInput::_IsCurrentInputFromMouseOrPen", false},
        {L"?_OnMouseMove@CEdgeUiInput@@AEAAXUtagPOINT@@_N1@Z",
         reinterpret_cast<void*>(&CEdgeUiInput_OnMouseMove_Hook),
         reinterpret_cast<void**>(&CEdgeUiInput_OnMouseMove_Original),
         L"CEdgeUiInput::_OnMouseMove", false},
        {L"?_MouseMoveToCornerOrEdge@CEdgeUiInput@@AEAAJW4EDGEUI_CORNEROREDGE@@UtagPOINT@@_N22@Z",
         reinterpret_cast<void*>(&CEdgeUiInput_MouseMoveToCornerOrEdge_Hook),
         reinterpret_cast<void**>(&CEdgeUiInput_MouseMoveToCornerOrEdge_Original),
         L"CEdgeUiInput::_MouseMoveToCornerOrEdge", false},
        {L"?MouseHitCornerOrEdge@CEdgeUiManager@@UEAAJPEAUIEdgeUiInput@@_N1UtagPOINT@@PEA_NPEAPEAUIEdgeUiMouseInvocation@@@Z",
         reinterpret_cast<void*>(&CEdgeUiManager_MouseHitCornerOrEdge_Hook),
         reinterpret_cast<void**>(&CEdgeUiManager_MouseHitCornerOrEdge_Original),
         L"CEdgeUiManager::MouseHitCornerOrEdge", false},
        {L"?HitCornerOrEdge@CEdgeInvoker@@UEAAJW4EDGEUI_CORNEROREDGE@@UtagPOINT@@PEAW4EDGEUI_INPUTNOTIFICATION@@H@Z",
         reinterpret_cast<void*>(&CEdgeInvoker_HitCornerOrEdge_Hook),
         reinterpret_cast<void**>(&CEdgeInvoker_HitCornerOrEdge_Original),
         L"CEdgeInvoker::HitCornerOrEdge", false},
        {L"?v_Invoke@CTitleBarInvoker@@MEAAJ_NUtagPOINT@@W4RAW_INPUT_TYPE@@@Z",
         reinterpret_cast<void*>(&CTitleBarInvoker_v_Invoke_Hook),
         reinterpret_cast<void**>(&CTitleBarInvoker_v_Invoke_Original),
         L"CTitleBarInvoker::v_Invoke", false},
        {L"?_OnMouseDown@CEdgeUiInput@@AEAAXUtagPOINT@@_N@Z",
         reinterpret_cast<void*>(&CEdgeUiInput_OnMouseDown_Hook),
         reinterpret_cast<void**>(&CEdgeUiInput_OnMouseDown_Original),
         L"CEdgeUiInput::_OnMouseDown", false},
        {L"?_OnMouseUp@CEdgeUiInput@@AEAAXUtagPOINT@@@Z",
         reinterpret_cast<void*>(&CEdgeUiInput_OnMouseUp_Hook),
         reinterpret_cast<void**>(&CEdgeUiInput_OnMouseUp_Original),
         L"CEdgeUiInput::_OnMouseUp", false},
        {L"?_OnPointerDown@CEdgeUiInput@@AEAAXIUtagPOINT@@_N@Z",
         reinterpret_cast<void*>(&CEdgeUiInput_OnPointerDown_Hook),
         reinterpret_cast<void**>(&CEdgeUiInput_OnPointerDown_Original),
         L"CEdgeUiInput::_OnPointerDown", false},
        {L"?_OnPointerUpdate@CEdgeUiInput@@AEAAXIUtagPOINT@@@Z",
         reinterpret_cast<void*>(&CEdgeUiInput_OnPointerUpdate_Hook),
         reinterpret_cast<void**>(&CEdgeUiInput_OnPointerUpdate_Original),
         L"CEdgeUiInput::_OnPointerUpdate", false},
        {L"?_OnPointerUp@CEdgeUiInput@@AEAAXIUtagPOINT@@@Z",
         reinterpret_cast<void*>(&CEdgeUiInput_OnPointerUp_Hook),
         reinterpret_cast<void**>(&CEdgeUiInput_OnPointerUp_Original),
         L"CEdgeUiInput::_OnPointerUp", false},
    };

    const size_t installed =
        InstallExactHooks(twinui, hooks, ARRAYSIZE(hooks), L"twinui.dll");

    g_disableTitlebarInvocationFlag = static_cast<volatile bool*>(disableTitlebarFlag);
    g_disableTopLeftFlag = static_cast<volatile bool*>(disableTopLeftFlag);
    g_disableTopRightFlag = static_cast<volatile bool*>(disableTopRightFlag);
    CEdgeUiInput_GetAssignedEdge =
        reinterpret_cast<EdgeUiGetAssignedEdge_t>(getAssignedEdge);
    CEdgeUiInput_GetListenerHwnd =
        reinterpret_cast<EdgeUiGetListenerHwnd_t>(getListenerHwnd);

    if (g_restoreLegacyTitlebarMouseInvocationGate.load(
            std::memory_order_relaxed)) {
        EnsureTabletWnfQueryHook();
    }

    Wh_Log(L"[tablet-mouse-gate] resolved _IsTopEdge=%p GetAssignedEdge=%p disableTitlebar=%p value=%d disableTopLeft=%p value=%d disableTopRight=%p value=%d",
           reinterpret_cast<void*>(CEdgeUiInput_IsTopEdge_Original),
           reinterpret_cast<void*>(CEdgeUiInput_GetAssignedEdge),
           const_cast<bool*>(g_disableTitlebarInvocationFlag),
           g_disableTitlebarInvocationFlag ? (*g_disableTitlebarInvocationFlag ? 1 : 0) : -1,
           const_cast<bool*>(g_disableTopLeftFlag),
           g_disableTopLeftFlag ? (*g_disableTopLeftFlag ? 1 : 0) : -1,
           const_cast<bool*>(g_disableTopRightFlag),
           g_disableTopRightFlag ? (*g_disableTopRightFlag ? 1 : 0) : -1);

    ApplyLegacyTitlebarMouseInvocationGate(
        g_compatActive.load(std::memory_order_acquire));

    Wh_Log(L"[tablet-edge] installed %I64u/%I64u twinui edge/mouse-route/Win32-message/derived-invoker hooks; scopedEdgeGate=%d mouseIndexFix=%d titlebarMouseGate=%d listenerHwnd=%p (pcshell/snap gates untouched)",
           static_cast<unsigned long long>(installed),
           static_cast<unsigned long long>(ARRAYSIZE(hooks) - 5),
           gate ? 1 : 0, mouseFix ? 1 : 0, mouseGate ? 1 : 0, getListenerHwnd);
    return installed != 0;
}

bool InstallStartAppSwitchCompatibilityHooks() {
    if (!g_restoreStartAppSwitchBehavior.load(std::memory_order_relaxed)) {
        Wh_Log(L"[tablet-start-switch] compatibility disabled by setting");
        return true;
    }

    HMODULE serviceProvider =
        GetModuleHandleW(L"windows.immersiveshell.serviceprovider.dll");
    if (!serviceProvider) {
        serviceProvider = LoadLibraryExW(
            L"windows.immersiveshell.serviceprovider.dll", nullptr,
            LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (serviceProvider) {
            if (g_loadedServiceProviderModule) {
                FreeLibrary(g_loadedServiceProviderModule);
            }
            g_loadedServiceProviderModule = serviceProvider;
        }
    }
    if (!serviceProvider) {
        Wh_Log(L"[tablet-start-switch] couldn't load windows.immersiveshell.serviceprovider.dll: %lu",
               GetLastError());
        return false;
    }

    ExactHook trySwitchHook[] = {
        {L"?TrySwitchToAppIfTabletMode@ApplicationTileActivationBroker@@CA_NPEBG@Z",
         reinterpret_cast<void*>(&TrySwitchToAppIfTabletMode_Hook),
         reinterpret_cast<void**>(&TrySwitchToAppIfTabletMode_Original),
         L"ApplicationTileActivationBroker::TrySwitchToAppIfTabletMode",
         false},
    };

    const size_t found = InstallExactHooks(
        serviceProvider, trySwitchHook, ARRAYSIZE(trySwitchHook),
        L"windows.immersiveshell.serviceprovider.dll");
    if (found != 1) {
        Wh_Log(L"[tablet-start-switch] TrySwitchToAppIfTabletMode symbol/hook unavailable; compatibility disabled");
        return false;
    }

    if (!EnsureTabletWnfQueryHook()) {
        Wh_Log(L"[tablet-start-switch] shared WNF query hook unavailable");
        return false;
    }

    if (!Wh_ApplyHookOperations()) {
        Wh_Log(L"[tablet-start-switch] Wh_ApplyHookOperations failed");
        return false;
    }

    DWORD raw = 0;
    ULONG stamp = 0;
    const bool haveWnf = QueryTabletWnfRaw(&raw, &stamp);
    Wh_Log(L"[tablet-start-switch] hooks installed; shared WNF hook active; global WNF unchanged; current WNFok=%d raw=%lu stamp=%lu",
           haveWnf ? 1 : 0, raw, stamp);
    return true;
}

bool InstallExplorerCompatibilityHooks() {
    HMODULE explorer = GetModuleHandleW(nullptr);
    ExactHook hooks[] = {
        {L"?IsTabletModeEnabled@CTray@@UEBA_NXZ",
         reinterpret_cast<void*>(&CTray_IsTabletModeEnabled_Hook),
         reinterpret_cast<void**>(&CTray_IsTabletModeEnabled_Original),
         L"CTray::IsTabletModeEnabled", false},
        {L"?IsModeImmersive@CTray@@UEBA_NXZ",
         reinterpret_cast<void*>(&CTray_IsModeImmersive_Hook),
         reinterpret_cast<void**>(&CTray_IsModeImmersive_Original),
         L"CTray::IsModeImmersive", false},
    };

    size_t installed =
        InstallExactHooks(explorer, hooks, ARRAYSIZE(hooks), L"explorer.exe");
    Wh_Log(L"[tablet-compat] installed %I64u/2 Explorer compatibility hooks",
           static_cast<unsigned long long>(installed));
    return installed != 0;
}

// ---------------------------------------------------------------------------
// More notification icons in Tablet Mode, and their order (optional,
// non-native; TM43).
//
// While "Show all notification icons" is off, Windows 10's taskbar replaces the
// notification area in Tablet Mode with TabletModeNotificationArea: up to six
// touch-sized buttons, one for each system icon it knows by its GUID, always in
// the same order. The taskbar tells it about every icon through its
// INotificationCB::Notify. A listed program's icon is passed on with the GUID of
// a system icon whose place is not in use, and so gets that place's button. When
// the system icon appears, the button moves to another place, or goes if none is
// left. The button keeps a copy of the icon's identity for clicks
// (CTrayItemIdentity), which gets the icon's own GUID back. Such a button passes
// on clicks, right-clicks and tooltips, not the mouse's movements, and
// Shell_NotifyIconGetRect finds only Windows' own icons there.
// The order is that of the area's members, for the layout, the Tab key
// (LayoutButtons) and the arrow keys (CycleHotItem). While one of these runs,
// the members hold the buttons in the list's order.
// The functions that look a member up are not hooked: explorer.exe calls them
// with registers it expects them to leave alone, which a hook would not. These
// three are virtual or lead into other DLLs, where it cannot expect that.
struct TabletIconPlace {
    BYTE id;  // {7820AExx-23E3-4229-82C1-E41CB67D5B9C}
    PCWSTR name;
    PCWSTR otherName;
};
// From the left. Not every build has all six.
constexpr TabletIconPlace kTabletIconPlaces[] = {
    {0x83, L"meetnow", L"Meet Now"}, {0x77, L"location", L""},
    {0x75, L"battery", L"power"},    {0x74, L"network", L""},
    {0x73, L"volume", L""},          {0x82, L"microphone", L""},
};
constexpr int kTabletIconPlaceCount = static_cast<int>(ARRAYSIZE(kTabletIconPlaces));

// An entry of the list: one of Windows' icons, a program's file name, or the
// GUID of a program's icon.
struct TabletIconRule {
    int systemPlace = -1;
    std::wstring program;
    GUID guid{};
};

// A listed icon that has a place.
struct TabletIconGuest {
    int rule = -1;  // its entry of the list; -1 when the place has no listed icon
    HWND hwnd = nullptr;
    UINT id = 0;
    GUID guid{};
    UINT version = 0;  // the callback version its button was made with
};

// The start of tagNOTIFYITEM (Windows 8 to 11).
struct NotifyItem {
    PCWSTR exeName;
    PCWSTR tip;
    HICON icon;
    HWND hwnd;
    DWORD preference;
    UINT id;
    GUID guid;
    DWORD unknown;
    int index;  // Notify ignores an icon with a negative one
    UINT callbackMessage;
    UINT version;
};
static_assert(offsetof(NotifyItem, hwnd) == 0x18 && offsetof(NotifyItem, id) == 0x24 &&
              offsetof(NotifyItem, guid) == 0x28 && offsetof(NotifyItem, index) == 0x3C &&
              offsetof(NotifyItem, version) == 0x44);

using TabletIconsNotify_t = HRESULT(__cdecl*)(void* area, DWORD message, NotifyItem* item);
using TabletIconsLayout_t = void(__cdecl*)(void* area);
using TabletIconsCycle_t = void(__cdecl*)(void* area, HWND from, int direction);
// GetButtonMemberForGuid: only called, see above.
using TabletIconsMember_t = void**(__cdecl*)(void* area, const GUID* id);

struct TabletIconsTarget {
    TabletIconsNotify_t notify = nullptr;
    TabletIconsLayout_t layout = nullptr;
    TabletIconsCycle_t cycle = nullptr;
    TabletIconsMember_t member = nullptr;
    HMODULE module = nullptr;
    void* vtable = nullptr;
};
enum TabletIconsModule {
    kTabletIconsExplorer,
    kTabletIconsExplorerPatcher,
    kTabletIconsModuleCount
};
TabletIconsTarget g_tabletIconsTargets[kTabletIconsModuleCount];

// Set before the hooks are, and not changed after that.
std::vector<TabletIconRule> g_tabletIconRules;
std::atomic<bool> g_tabletIconsActive{false};
std::atomic<HANDLE> g_tabletIconsEvent{nullptr};  // asks for the icons to be listed again
HANDLE g_tabletIconsThread = nullptr;
// Taskbar thread only.
void* g_tabletIconsArea = nullptr;
TabletIconGuest g_tabletIconGuests[kTabletIconPlaceCount];
bool g_tabletIconsListing = false;   // the icons are being listed again
bool g_tabletIconsWaiting = false;   // a listed icon has no place
bool g_tabletIconsOrdering = false;  // the members are in the list's order
unsigned g_tabletIconsLogged = 0;

GUID TabletIconPlaceGuid(int place) {
    return {0x7820AE00UL | kTabletIconPlaces[place].id, 0x23E3, 0x4229,
            {0x82, 0xC1, 0xE4, 0x1C, 0xB6, 0x7D, 0x5B, 0x9C}};
}

bool SameGuid(const GUID& a, const GUID& b) {
    return std::memcmp(&a, &b, sizeof(GUID)) == 0;
}

int TabletIconSystemPlace(const GUID& guid) {
    for (int i = 0; i < kTabletIconPlaceCount; ++i) {
        if (SameGuid(guid, TabletIconPlaceGuid(i))) return i;
    }
    return -1;
}

void AddTabletIconRule(std::wstring entry) {
    const size_t first = entry.find_first_not_of(L" \t\"");
    if (first == std::wstring::npos) return;
    entry = entry.substr(first, entry.find_last_not_of(L" \t\"") - first + 1);
    TabletIconRule rule;
    for (int place = 0; place < kTabletIconPlaceCount; ++place) {
        if (_wcsicmp(entry.c_str(), kTabletIconPlaces[place].name) == 0 ||
            _wcsicmp(entry.c_str(), kTabletIconPlaces[place].otherName) == 0) {
            rule.systemPlace = place;
        }
    }
    if (rule.systemPlace < 0 && entry[0] == L'{') {
        if (FAILED(CLSIDFromString(entry.c_str(), &rule.guid))) {
            Wh_Log(L"[tablet-icons] '%s' is not a GUID; ignored", entry.c_str());
            return;
        }
        rule.systemPlace = TabletIconSystemPlace(rule.guid);
    } else if (rule.systemPlace < 0) {
        const size_t slash = entry.find_last_of(L"\\/");
        rule.program = slash == std::wstring::npos ? entry : entry.substr(slash + 1);
    }
    g_tabletIconRules.push_back(rule);
    Wh_Log(L"[tablet-icons] entry %d: %s%s", static_cast<int>(g_tabletIconRules.size()),
           rule.systemPlace >= 0 ? L"Windows' " : L"the icon of ",
           rule.systemPlace >= 0 ? kTabletIconPlaces[rule.systemPlace].name : entry.c_str());
}

void LoadTabletIconSettings() {
    for (int i = 0;; ++i) {
        PCWSTR setting = Wh_GetStringSetting(L"tabletModeIcons[%d]", i);
        const std::wstring item = setting ? setting : L"";
        if (setting) Wh_FreeStringSetting(setting);
        if (item.empty()) break;
        for (size_t start = 0; start < item.size();) {
            const size_t end = std::min(item.find_first_of(L",;", start), item.size());
            AddTabletIconRule(item.substr(start, end - start));
            start = end + 1;
        }
    }
    g_tabletIconsActive.store(!g_tabletIconRules.empty(), std::memory_order_release);
}
void ListTabletIconsAgain() {
    if (g_tabletIconsEvent) SetEvent(g_tabletIconsEvent);
}

// The member that holds a place's button; null if this build has no such place.
void** TabletIconButton(const TabletIconsTarget& target, void* area, int place) {
    const GUID guid = TabletIconPlaceGuid(place);
    return target.member(area, &guid);
}

void RemoveTabletIcon(const TabletIconsTarget& target, void* area, int place) {
    alignas(16) BYTE empty[0x80] = {};
    NotifyItem* item = reinterpret_cast<NotifyItem*>(empty);
    item->guid = TabletIconPlaceGuid(place);
    target.notify(area, NIM_DELETE, item);
    g_tabletIconGuests[place] = TabletIconGuest{};
}

// Gives the listed programs' icons, in the list's order, the places that none of
// Windows' icons is in, from the left. reserved is the place of a Windows icon
// that is about to appear, and newRule the entry of one that is about to get its
// button (-1: none). Returns the new icon's place, or -1. The caller lets
// Windows lay the buttons out.
int ArrangeTabletIcons(const TabletIconsTarget& target, void* area, int reserved, int newRule) {
    struct Entry {
        TabletIconGuest guest;
        int place;
        void* button;
    };
    std::vector<Entry> entries;
    std::vector<int> places;
    for (int place = 0; place < kTabletIconPlaceCount; ++place) {
        void** const button = TabletIconButton(target, area, place);
        if (!button) continue;
        const bool guest = g_tabletIconGuests[place].rule >= 0;
        if (guest) entries.push_back({g_tabletIconGuests[place], place, *button});
        if (place != reserved && (guest || !*button)) places.push_back(place);
    }
    if (newRule >= 0) {
        TabletIconGuest guest;
        guest.rule = newRule;
        entries.push_back({guest, -1, nullptr});
    }
    std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) {
        return a.guest.rule < b.guest.rule;
    });
    while (entries.size() > places.size()) {
        if (entries.back().button) RemoveTabletIcon(target, area, entries.back().place);
        entries.pop_back();
        g_tabletIconsWaiting = true;
    }

    for (const Entry& entry : entries) {
        if (!entry.button) continue;
        *TabletIconButton(target, area, entry.place) = nullptr;
        g_tabletIconGuests[entry.place] = TabletIconGuest{};
    }
    int newPlace = -1;
    for (size_t i = 0; i < entries.size(); ++i) {
        if (entries[i].button) {
            *TabletIconButton(target, area, places[i]) = entries[i].button;
            g_tabletIconGuests[places[i]] = entries[i].guest;
        } else {
            newPlace = places[i];
        }
    }
    return newPlace;
}

// Has the buttons in their members in the list's order, from the left, while
// Windows goes through them: the listed ones, and then Windows' other icons.
class TabletIconOrder {
public:
    TabletIconOrder(const TabletIconsTarget& target, void* area) {
        if (g_tabletIconsOrdering || !g_tabletIconsActive.load(std::memory_order_acquire)) return;
        std::vector<std::pair<int, void*>> order;
        for (int place = 0; place < kTabletIconPlaceCount; ++place) {
            void** const member = TabletIconButton(target, area, place);
            if (!member || !*member) continue;
            const int rule = area == g_tabletIconsArea ? g_tabletIconGuests[place].rule : -1;
            order.push_back({rule >= 0 ? rule : SystemIconOrder(place), *member});
            m_members.push_back({member, *member});
        }
        std::sort(order.begin(), order.end());
        for (size_t i = 0; i < order.size(); ++i) *m_members[i].first = order[i].second;
        g_tabletIconsOrdering = true;
        m_ordering = true;
    }
    ~TabletIconOrder() {
        if (!m_ordering) return;
        for (const auto& [member, button] : m_members) *member = button;
        g_tabletIconsOrdering = false;
    }
    TabletIconOrder(const TabletIconOrder&) = delete;
    TabletIconOrder& operator=(const TabletIconOrder&) = delete;

private:
    static int SystemIconOrder(int place) {
        const int count = static_cast<int>(g_tabletIconRules.size());
        for (int i = 0; i < count; ++i) {
            if (g_tabletIconRules[i].systemPlace == place) return i;
        }
        return count + place;
    }

    std::vector<std::pair<void**, void*>> m_members;
    bool m_ordering = false;
};

bool TabletIconMatches(const TabletIconRule& rule, const NotifyItem& item) {
    if (rule.systemPlace >= 0) return false;
    if (rule.program.empty()) return SameGuid(rule.guid, item.guid);
    if (!item.exeName) return false;
    const wchar_t* name = wcsrchr(item.exeName, L'\\');
    return _wcsicmp(name ? name + 1 : item.exeName, rule.program.c_str()) == 0;
}

// The first entry that fits the icon and has no other one. An icon whose window
// is gone, which the taskbar drops only later, does not count.
int FindTabletIconRule(const TabletIconsTarget& target, void* area, const NotifyItem& item) {
    for (size_t i = 0; i < g_tabletIconRules.size(); ++i) {
        if (!TabletIconMatches(g_tabletIconRules[i], item)) continue;
        const int rule = static_cast<int>(i);
        int taken = -1;
        for (int place = 0; place < kTabletIconPlaceCount; ++place) {
            if (g_tabletIconGuests[place].rule == rule) taken = place;
        }
        if (taken < 0) return rule;
        if (!IsWindow(g_tabletIconGuests[taken].hwnd)) {
            RemoveTabletIcon(target, area, taken);
            return rule;
        }
    }
    return -1;
}

void LogTabletIcon(const NotifyItem& item, PCWSTR what, PCWSTR place) {
    if (g_tabletIconsLogged >= 200) return;
    ++g_tabletIconsLogged;
    wchar_t guid[64] = L"no GUID";
    if (!SameGuid(item.guid, GUID{})) StringFromGUID2(item.guid, guid, ARRAYSIZE(guid));
    const wchar_t* name = item.exeName ? wcsrchr(item.exeName, L'\\') : nullptr;
    Wh_Log(L"[tablet-icons] icon of %s, %s, '%s': %s%s",
           name ? name + 1 : (item.exeName ? item.exeName : L"(unknown)"), guid,
           item.tip ? item.tip : L"", what, place);
}

// The button's copy of the icon's identity starts with the GUID and the window
// (at +0x88 up to 1607, at +0x90 from 1703 to 23H2 and in every ExplorerPatcher
// variant; the button has at least 0x4F0 bytes).
void RestoreTabletIconIdentity(void* button, const GUID& placeGuid, const NotifyItem& item) {
    BYTE* bytes = static_cast<BYTE*>(button);
    for (size_t offset = 0x60; offset <= 0x140; offset += 8) {
        if (std::memcmp(bytes + offset, &placeGuid, sizeof(GUID)) == 0 &&
            std::memcmp(bytes + offset + sizeof(GUID), &item.hwnd, sizeof(HWND)) == 0) {
            std::memcpy(bytes + offset, &item.guid, sizeof(GUID));
            return;
        }
    }
    static bool warned = false;
    if (!warned) {
        warned = true;
        Wh_Log(L"[tablet-icons] the button's copy of the icon's GUID was not found");
    }
}

HRESULT TabletIconsNotify(TabletIconsModule module, void* area, DWORD message,
                          NotifyItem* item) {
    const TabletIconsTarget& target = g_tabletIconsTargets[module];
    if (!g_tabletIconsActive.load(std::memory_order_acquire) || !area || !item ||
        message > NIM_DELETE) {
        return target.notify(area, message, item);
    }
    if (g_tabletIconsOrdering) {  // not expected: the members are out of place
        ListTabletIconsAgain();
        return S_OK;
    }

    // Buttons of an area that is gone.
    for (int place = 0; place < kTabletIconPlaceCount; ++place) {
        if (g_tabletIconGuests[place].rule < 0) continue;
        void** const button =
            area == g_tabletIconsArea ? TabletIconButton(target, area, place) : nullptr;
        if (!button || !*button) g_tabletIconGuests[place] = TabletIconGuest{};
    }
    g_tabletIconsArea = area;

    const int system = TabletIconSystemPlace(item->guid);
    if (system >= 0) {
        if (message == NIM_ADD) {
            LogTabletIcon(*item, L"Windows' own, ", kTabletIconPlaces[system].name);
        }
        if (g_tabletIconGuests[system].rule >= 0) {
            if (message == NIM_DELETE || item->index < 0) return S_OK;
            ArrangeTabletIcons(target, area, system, -1);
        }
        const HRESULT hr = target.notify(area, message, item);
        if (message == NIM_DELETE && g_tabletIconsWaiting) ListTabletIconsAgain();
        return hr;
    }

    int place = -1;
    for (int i = 0; i < kTabletIconPlaceCount && place < 0; ++i) {
        const TabletIconGuest& guest = g_tabletIconGuests[i];
        if (guest.rule >= 0 && guest.hwnd == item->hwnd && guest.id == item->id &&
            SameGuid(guest.guid, item->guid)) {
            place = i;
        }
    }
    if (place < 0) {
        const int rule = message == NIM_DELETE || item->index < 0
                             ? -1
                             : FindTabletIconRule(target, area, *item);
        if (rule >= 0) place = ArrangeTabletIcons(target, area, -1, rule);
        if (message == NIM_ADD) {
            LogTabletIcon(*item,
                          rule < 0    ? L"not listed"
                          : place < 0 ? L"listed, but no place is left"
                                      : L"stays, in the place of ",
                          place < 0 ? L"" : kTabletIconPlaces[place].name);
        }
        if (place < 0) return S_OK;
        g_tabletIconGuests[place] = {rule, item->hwnd, item->id, item->guid, item->version};
    }

    TabletIconGuest& guest = g_tabletIconGuests[place];
    const GUID ownGuid = item->guid;
    const GUID placeGuid = TabletIconPlaceGuid(place);
    void** const button = TabletIconButton(target, area, place);
    void* const before = *button;
    item->guid = placeGuid;
    const HRESULT hr = target.notify(area, message, item);
    item->guid = ownGuid;
    if (!*button) {
        guest = TabletIconGuest{};
        if (message == NIM_DELETE && g_tabletIconsWaiting) ListTabletIconsAgain();
    } else if (*button != before) {
        guest.version = item->version;
        RestoreTabletIconIdentity(*button, placeGuid, *item);
        // The button keeps the callback version the icon has when it is made.
        // Programs set theirs right after adding the icon, and the area is not
        // told about that.
        if (!g_tabletIconsListing && item->version < NOTIFYICON_VERSION_4) ListTabletIconsAgain();
    } else if (guest.version != item->version) {
        ListTabletIconsAgain();
    }
    return hr;
}

template <TabletIconsModule module>
HRESULT __cdecl TabletIconsNotify_Hook(void* area, DWORD message, NotifyItem* item) {
    ActiveHookGuard hookGuard;
    return TabletIconsNotify(module, area, message, item);
}

template <TabletIconsModule module>
void __cdecl TabletIconsLayout_Hook(void* area) {
    ActiveHookGuard hookGuard;
    const TabletIconsTarget& target = g_tabletIconsTargets[module];
    const TabletIconOrder order(target, area);
    target.layout(area);
}

template <TabletIconsModule module>
void __cdecl TabletIconsCycle_Hook(void* area, HWND from, int direction) {
    ActiveHookGuard hookGuard;
    const TabletIconsTarget& target = g_tabletIconsTargets[module];
    const TabletIconOrder order(target, area);
    target.cycle(area, from, direction);
}

// The caller applies the hooks. Without the last two, the icons have Windows'
// order.
template <TabletIconsModule module>
bool HookTabletIcons(void* notify, void* layout, void* cycle, PCWSTR name) {
    TabletIconsTarget& target = g_tabletIconsTargets[module];
    if (!Wh_SetFunctionHook(notify, reinterpret_cast<void*>(&TabletIconsNotify_Hook<module>),
                            reinterpret_cast<void**>(&target.notify))) {
        Wh_Log(L"[tablet-icons] %s's Tablet Mode icons could not be hooked", name);
        return false;
    }
    const bool order =
        layout && Wh_SetFunctionHook(layout, reinterpret_cast<void*>(&TabletIconsLayout_Hook<module>),
                                     reinterpret_cast<void**>(&target.layout));
    const bool keys =
        order && cycle &&
        Wh_SetFunctionHook(cycle, reinterpret_cast<void*>(&TabletIconsCycle_Hook<module>),
                           reinterpret_cast<void**>(&target.cycle));
    Wh_Log(L"[tablet-icons] %s's Tablet Mode icons hooked; the list %s", name,
           keys    ? L"sets their order"
           : order ? L"sets their order, except for the arrow keys"
                   : L"cannot set their order on this build");
    return true;
}

// Windows' own taskbar from Windows 10: explorer.exe up to Windows 11 23H2.
void InstallTabletIconsExplorerHook() {
    if (!g_tabletIconsActive.load(std::memory_order_acquire)) return;
    HMODULE explorer = GetModuleHandleW(nullptr);
    TabletIconsTarget& target = g_tabletIconsTargets[kTabletIconsExplorer];
    void* notify = nullptr;
    void* layout = nullptr;
    void* cycle = nullptr;
    ExactHook lookups[] = {
        {L"?Notify@TabletModeNotificationArea@@UEAAJKPEAUtagNOTIFYITEM@@@Z", nullptr,
         &notify, L"", false},
        {L"?GetButtonMemberForGuid@TabletModeNotificationArea@@AEAAPEAV?$unique_ptr@VTrayNotifyButton@@U?$default_delete@VTrayNotifyButton@@@wistd@@@wistd@@U_GUID@@@Z",
         nullptr, reinterpret_cast<void**>(&target.member), L"", false},
        {L"??_7TabletModeNotificationArea@@6B@", nullptr, &target.vtable, L"", false},
        {L"?LayoutButtons@TabletModeNotificationArea@@AEAAXXZ", nullptr, &layout, L"", false},
        {L"?CycleHotItem@TabletModeNotificationArea@@QEAAXPEAUHWND__@@H@Z", nullptr, &cycle,
         L"", false},
    };
    InstallExactHooks(explorer, lookups, ARRAYSIZE(lookups), L"explorer.exe");
    if (!notify || !target.member || !target.vtable) return;
    target.module = explorer;
    HookTabletIcons<kTabletIconsExplorer>(notify, layout, cycle, L"explorer.exe");
}

// The caller applies the hook.
bool InstallTabletIconsExplorerPatcherHook(HMODULE ep) {
    if (!g_tabletIconsActive.load(std::memory_order_acquire)) return false;
    TabletIconsTarget& target = g_tabletIconsTargets[kTabletIconsExplorerPatcher];
    IMAGE_NT_HEADERS* nt = GetImageNtHeaders(ep);
    BYTE* base = reinterpret_cast<BYTE*>(ep);
    CodeImage image;
    TrayIconsCode code;
    if (!nt || !OpenCodeImage(nt, base, &image) || !FindTrayIconsCode(image, &code)) {
        Wh_Log(L"[tablet-icons] this ExplorerPatcher taskbar's Tablet Mode icons were not recognized; they stay Windows 10's");
        return false;
    }
    target.member = reinterpret_cast<TabletIconsMember_t>(base + code.getButtonMember);
    target.vtable = base + code.vtable;
    target.module = ep;
    return HookTabletIcons<kTabletIconsExplorerPatcher>(
        base + code.notify, code.layoutButtons ? base + code.layoutButtons : nullptr,
        code.cycleHotItem ? base + code.cycleHotItem : nullptr, L"ExplorerPatcher");
}

bool IsReadableMemory(const void* address, size_t size) {
    MEMORY_BASIC_INFORMATION info{};
    const BYTE* first = static_cast<const BYTE*>(address);
    return address && VirtualQuery(address, &info, sizeof(info)) == sizeof(info) &&
           info.State == MEM_COMMIT && !(info.Protect & (PAGE_NOACCESS | PAGE_GUARD)) &&
           first + size <= static_cast<const BYTE*>(info.BaseAddress) + info.RegionSize;
}

HWND OwnTaskbar() {
    HWND tray = FindWindowW(L"Shell_TrayWnd", nullptr);
    DWORD pid = 0;
    if (tray) GetWindowThreadProcessId(tray, &pid);
    return pid == GetCurrentProcessId() ? tray : nullptr;
}

// CTrayNotify, kept in its window's extra bytes, owns the area.
void* FindTabletIconsArea(const TabletIconsTarget& target) {
    HWND tray = OwnTaskbar();
    HWND notify = tray ? FindWindowExW(tray, nullptr, L"TrayNotifyWnd", nullptr) : nullptr;
    if (!notify) return nullptr;
    BYTE* owner = reinterpret_cast<BYTE*>(GetWindowLongPtrW(notify, 0));
    constexpr size_t kFirst = 0x100;
    constexpr size_t kLast = 0x400;
    if (!IsReadableMemory(owner, kLast)) return nullptr;
    for (size_t offset = kFirst; offset < kLast; offset += sizeof(void*)) {
        void* candidate = *reinterpret_cast<void**>(owner + offset);
        if ((reinterpret_cast<ULONG_PTR>(candidate) & 7) == 0 &&
            IsReadableMemory(candidate, 0x78) &&
            *reinterpret_cast<void**>(candidate) == target.vtable) {
            return candidate;
        }
    }
    return nullptr;
}

// The area's registration with the taskbar: the cookie and the ITrayNotify it
// gave its callback to (Initialize and the destructor, the same from 1507 to
// 23H2 and in every ExplorerPatcher variant).
constexpr ptrdiff_t kTabletIconsCookie = 0x8;
constexpr ptrdiff_t kTabletIconsTrayNotify = 0x10;
constexpr int kTrayNotifyRegisterSlot = 3;
constexpr int kTrayNotifyUnregisterSlot = 4;

// Taskbar thread. Removes the buttons the area has and registers it again: the
// taskbar then tells it about every icon, as when it is made.
void RefreshTabletIcons() {
    if (g_tabletIconsOrdering) return;
    for (const TabletIconsTarget& target : g_tabletIconsTargets) {
        if (!target.notify || !target.member) continue;
        BYTE* area = static_cast<BYTE*>(FindTabletIconsArea(target));
        if (!area) continue;
        IUnknown* tray = *reinterpret_cast<IUnknown**>(area + kTabletIconsTrayNotify);
        DWORD* cookie = reinterpret_cast<DWORD*>(area + kTabletIconsCookie);
        if (!IsReadableMemory(tray, sizeof(void*)) || !*cookie ||
            !AddressInModule(target.module, *reinterpret_cast<void**>(tray))) {
            Wh_Log(L"[tablet-icons] the Tablet Mode icons are not registered with the taskbar; they change when Explorer restarts");
            continue;
        }
        for (int place = 0; place < kTabletIconPlaceCount; ++place) {
            void** const button = TabletIconButton(target, area, place);
            if (button && *button) RemoveTabletIcon(target, area, place);
        }
        g_tabletIconsWaiting = false;
        using Register_t = HRESULT(__cdecl*)(void* tray, void* callback, DWORD* cookie);
        using Unregister_t = HRESULT(__cdecl*)(void* tray, DWORD cookie);
        void** vtable = *reinterpret_cast<void***>(tray);
        g_tabletIconsListing = true;
        const HRESULT removed =
            reinterpret_cast<Unregister_t>(vtable[kTrayNotifyUnregisterSlot])(tray, *cookie);
        const HRESULT added = reinterpret_cast<Register_t>(vtable[kTrayNotifyRegisterSlot])(
            tray, area, cookie);
        g_tabletIconsListing = false;
        Wh_Log(L"[tablet-icons] Tablet Mode's icons listed again: 0x%08X, 0x%08X",
               static_cast<unsigned>(removed), static_cast<unsigned>(added));
    }
}

// Taskbar thread. Windows 10's own icons come back.
void EndTabletIcons() {
    g_tabletIconsActive.store(false, std::memory_order_release);
    RefreshTabletIcons();
}

using TaskbarCall_t = void (*)();
std::atomic<TaskbarCall_t> g_taskbarCall{nullptr};
UINT g_taskbarCallMessage = 0;

LRESULT CALLBACK TaskbarCallProc(int code, WPARAM wParam, LPARAM lParam) {
    if (code == HC_ACTION) {
        const CWPSTRUCT* call = reinterpret_cast<const CWPSTRUCT*>(lParam);
        if (call && call->message == g_taskbarCallMessage) {
            if (TaskbarCall_t function = g_taskbarCall.exchange(nullptr)) function();
        }
    }
    return CallNextHookEx(nullptr, code, wParam, lParam);
}

// Runs a function on the taskbar's thread. Waits for it, but not for a taskbar
// that hangs. One caller at a time: the thread below, and the unload after it
// has ended.
void RunOnTaskbarThread(TaskbarCall_t function) {
    HWND tray = OwnTaskbar();
    if (!tray) return;
    g_taskbarCallMessage = RegisterWindowMessageW(L"WindhawkTabletModeTaskbarCall");
    HHOOK hook = SetWindowsHookExW(WH_CALLWNDPROC, TaskbarCallProc, GetThisModule(),
                                   GetWindowThreadProcessId(tray, nullptr));
    if (!hook) return;
    g_taskbarCall.store(function);
    DWORD_PTR result = 0;
    SendMessageTimeoutW(tray, g_taskbarCallMessage, 0, 0, SMTO_ABORTIFHUNG, 5000, &result);
    UnhookWindowsHookEx(hook);
    if (g_taskbarCall.exchange(nullptr)) {
        Wh_Log(L"[tablet-icons] the taskbar did not answer; its Tablet Mode icons change when Explorer restarts");
    }
}

// Lists the icons again a second after the last time that was asked for.
DWORD WINAPI TabletIconsThreadProc(void*) {
    const HANDLE events[] = {g_stopEvent.load(std::memory_order_acquire),
                             g_tabletIconsEvent.load(std::memory_order_acquire)};
    if (!events[0] || !events[1]) return 0;
    DWORD wait = INFINITE;
    for (;;) {
        const DWORD result = WaitForMultipleObjects(ARRAYSIZE(events), events, FALSE, wait);
        if (result == WAIT_OBJECT_0 + 1) {
            wait = 1000;
        } else if (result == WAIT_TIMEOUT) {
            wait = INFINITE;
            RunOnTaskbarThread(&RefreshTabletIcons);
        } else {
            return 0;
        }
    }
}

void StartTabletIcons() {
    LoadTabletIconSettings();
    if (!g_tabletIconsActive.load(std::memory_order_acquire)) return;
    g_tabletIconsEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (g_tabletIconsEvent) {
        g_tabletIconsThread = CreateThread(nullptr, 0, TabletIconsThreadProc, nullptr, 0, nullptr);
    }
    if (!g_tabletIconsThread) {
        Wh_Log(L"[tablet-icons] thread creation failed: %lu", GetLastError());
    }
}

bool g_tabletIconsTimedOut = false;

// While the hooks are still in place.
void StopTabletIcons() {
    if (g_tabletIconsThread) {
        const DWORD waitResult = WaitForSingleObject(g_tabletIconsThread, 10000);
        if (waitResult == WAIT_OBJECT_0) {
            CloseHandle(g_tabletIconsThread);
            g_tabletIconsThread = nullptr;
        } else {
            g_tabletIconsTimedOut = true;
            HMODULE pinnedModule = nullptr;
            static int s_tabletIconsPinAnchor = 0;
            GetModuleHandleExW(
                GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                    GET_MODULE_HANDLE_EX_FLAG_PIN,
                reinterpret_cast<LPCWSTR>(&s_tabletIconsPinAnchor),
                &pinnedModule);
            Wh_Log(L"[tablet-icons] tabletIconsThread did not exit in time (wait=%lu); pinning module",
                   waitResult);
            CloseHandle(g_tabletIconsThread);
            g_tabletIconsThread = nullptr;
        }
    }
    if (g_tabletIconsActive.load(std::memory_order_acquire)) RunOnTaskbarThread(&EndTabletIcons);
    g_tabletIconsActive.store(false, std::memory_order_release);
}

template <typename T>
bool QueueEPExportHook(HMODULE module, PCSTR exportName, void* hook,
                       T* original, PCWSTR shortName) {
    FARPROC proc = GetProcAddress(module, exportName);
    if (!proc) {
        Wh_Log(L"[tablet-compat] ExplorerPatcher export not found: %s",
               shortName);
        return false;
    }

    if (!Wh_SetFunctionHook(reinterpret_cast<void*>(proc), hook,
                            reinterpret_cast<void**>(original))) {
        Wh_Log(L"[tablet-compat] ExplorerPatcher hook failed: %s", shortName);
        return false;
    }

    Wh_Log(L"[tablet-compat] queued ExplorerPatcher hook %s at %p",
           shortName, reinterpret_cast<void*>(proc));
    return true;
}

bool InstallExplorerPatcherHooks(HMODULE ep) {
    size_t installed = 0;
    size_t expected = 2;

    installed += QueueEPExportHook(
        ep, "?IsTabletModeEnabled@TrayUI@@UEBA_NXZ",
        reinterpret_cast<void*>(&EP_TrayUI_IsTabletModeEnabled_Hook),
        &EP_TrayUI_IsTabletModeEnabled_Original,
        L"TrayUI::IsTabletModeEnabled");
    installed += QueueEPExportHook(
        ep, "?IsTabletModeEnabled@CTaskBand@@UEAA_NXZ",
        reinterpret_cast<void*>(&EP_CTaskBand_IsTabletModeEnabled_Hook),
        &EP_CTaskBand_IsTabletModeEnabled_Original,
        L"CTaskBand::IsTabletModeEnabled");

    if (FindEpTouchWidthFlag(ep)) {
        ++expected;
        installed += QueueEPExportHook(
            ep,
            "?_ComputeSingleButtonWidth@CTaskListWnd@@IEAAHW4eTBGROUPTYPE@@PEAUITaskBtnGroup@@PEAH@Z",
            reinterpret_cast<void*>(&EP_ComputeSingleButtonWidth_Hook),
            &EP_ComputeSingleButtonWidth_Original,
            L"CTaskListWnd::_ComputeSingleButtonWidth");
    }

    // Windows 10's "Show all notification icons" (see
    // kShowAllNotificationIconsCommand).
    const bool hasInvoke =
        GetProcAddress(ep, "?ContextMenuInvoke@TrayUI@@UEAAXHPEBUtagRECT@@@Z") != nullptr;
    if (hasInvoke) {
        ++expected;
        installed += QueueEPExportHook(
            ep, "?ContextMenuInvoke@TrayUI@@UEAAXHPEBUtagRECT@@@Z",
            reinterpret_cast<void*>(&EP_TrayUI_ContextMenuInvoke_Hook),
            &EP_TrayUI_ContextMenuInvoke_Original, L"TrayUI::ContextMenuInvoke");
    }

    // The optional menu item needs both menu methods or neither.
    if (g_showTaskbarMenuItem.load(std::memory_order_relaxed)) {
        FARPROC build = GetProcAddress(
            ep,
            "?BuildContextMenu@TrayUI@@UEAAPEAUHMENU__@@W4TrayContextMenuItemFlags@TrayCommon@@@Z");
        if (build && hasInvoke) {
            ++expected;
            installed += QueueEPExportHook(
                ep,
                "?BuildContextMenu@TrayUI@@UEAAPEAUHMENU__@@W4TrayContextMenuItemFlags@TrayCommon@@@Z",
                reinterpret_cast<void*>(&EP_TrayUI_BuildContextMenu_Hook),
                &EP_TrayUI_BuildContextMenu_Original,
                L"TrayUI::BuildContextMenu");
        } else {
            Wh_Log(L"[tablet-toggle] this ExplorerPatcher taskbar lacks the menu methods; no taskbar menu item");
        }
    }

    const bool tabletIcons = InstallTabletIconsExplorerPatcherHook(ep);

    if (!installed && !tabletIcons) return false;

    if (!Wh_ApplyHookOperations()) {
        Wh_Log(L"[tablet-compat] Wh_ApplyHookOperations failed for ExplorerPatcher hooks");
        return false;
    }
    if (tabletIcons) ListTabletIconsAgain();

    Wh_Log(L"[tablet-compat] installed %I64u/%I64u ExplorerPatcher compatibility hooks",
           static_cast<unsigned long long>(installed),
           static_cast<unsigned long long>(expected));
    return true;
}

// Any loaded ep_taskbar.<variant>.dll (.rs2, .co, .fe, .ni, .ge, ...). The hooks
// above resolve exports by their decorated names, so only a variant that
// exports them is hooked.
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
            if (_wcsnicmp(entry.szModule, L"ep_taskbar.", 11) == 0 &&
                nameLength >= 4 &&
                _wcsicmp(entry.szModule + nameLength - 4, L".dll") == 0) {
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
        if (WaitForSingleObject(g_stopEvent, 20) != WAIT_TIMEOUT) return 0;
    }

    bool startSwitchHooksAttempted = false;
    bool epHooksAttempted = false;
    ULONGLONG deadline = GetTickCount64() + g_epWaitMs.load();

    while (!g_unloading.load(std::memory_order_relaxed)) {
        if (WaitForSingleObject(g_stopEvent, 0) != WAIT_TIMEOUT) return 0;

        if (!CurrentProcessOwnsShell(false)) {
            if (GetShellWindow()) return 0;
        } else {
            // Serialize all post-init hook application in this one worker.
            // This avoids racing Wh_ApplyHookOperations across Start-switch,
            // ExplorerPatcher, and delayed twinui.pcshell hook installation.
            if (!startSwitchHooksAttempted) {
                startSwitchHooksAttempted = true;
                ScopedPostInitHookLock hookLock;
                if (!g_unloading.load(std::memory_order_acquire)) {
                    InstallStartAppSwitchCompatibilityHooks();
                }
            }

            if (NeedDeferredPcshellHooks()) {
                ScopedPostInitHookLock hookLock;
                if (!g_unloading.load(std::memory_order_acquire)) {
                    InstallDeferredPcshellHooksIfReady();
                }
            }

            if (!epHooksAttempted) {
                HMODULE ep = FindExplorerPatcherTaskbarModule();
                if (ep) {
                    epHooksAttempted = true;
                    wchar_t name[MAX_PATH] = L"";
                    GetModuleFileNameW(ep, name, ARRAYSIZE(name));
                    Wh_Log(L"[tablet-compat] ExplorerPatcher taskbar %s appeared at %p",
                           name, ep);
                    ScopedPostInitHookLock hookLock;
                    if (!g_unloading.load(std::memory_order_acquire)) {
                        InstallExplorerPatcherHooks(ep);
                    }
                }
            }

            if (epHooksAttempted && !NeedDeferredPcshellHooks()) {
                return 0;
            }
        }

        if (GetTickCount64() >= deadline) {
            if (!startSwitchHooksAttempted) {
                Wh_Log(L"[tablet-start-switch] shell never became ready before compatibility timeout");
            }
            if (!epHooksAttempted) {
                Wh_Log(L"[tablet-compat] ExplorerPatcher DLL not found before timeout; continuing without EP hooks");
            }
            if (NeedDeferredPcshellHooks()) {
                Wh_Log(L"[tablet-pcshell] twinui.pcshell.dll/deferred hooks not ready before timeout; continuing without the missing pcshell hooks");
            }
            return 0;
        }

        if (WaitForSingleObject(g_stopEvent, 50) != WAIT_TIMEOUT) return 0;
    }

    return 0;
}

// Windows 10 has Tablet Mode itself. There the mod only guards the divider
// (TM40) and offers the settings for the notification icons; everything else
// belongs to Windows 11.
DWORD WINAPI Windows10ThreadProc(void*) {
    while (!g_afterInit.load(std::memory_order_acquire)) {
        if (WaitForSingleObject(g_stopEvent, 20) != WAIT_TIMEOUT) return 0;
    }
    bool epTried = !g_tabletIconsActive.load(std::memory_order_acquire);
    const ULONGLONG deadline = GetTickCount64() + g_epWaitMs.load();
    while (GetTickCount64() < deadline) {
        if (CurrentProcessOwnsShell(false)) {
            if (!g_appResizeGuardQueued.load(std::memory_order_acquire)) {
                SymbolCacheScope symbolCache;
                {
                    ScopedPostInitHookLock hookLock;
                    if (!g_unloading.load(std::memory_order_acquire) &&
                        InstallAppResizeGuardHook() &&
                        !Wh_ApplyHookOperations()) {
                        Wh_Log(L"[tablet-divider] Wh_ApplyHookOperations failed for divider crash guard");
                    }
                }
            }
            HMODULE ep = epTried ? nullptr : FindExplorerPatcherTaskbarModule();
            if (ep) {
                epTried = true;
                bool epApplied = false;
                {
                    ScopedPostInitHookLock hookLock;
                    if (!g_unloading.load(std::memory_order_acquire) &&
                        InstallTabletIconsExplorerPatcherHook(ep) &&
                        Wh_ApplyHookOperations()) {
                        epApplied = true;
                    }
                }
                if (epApplied) {
                    ListTabletIconsAgain();
                }
            }
            if (epTried && g_appResizeGuardQueued.load(std::memory_order_acquire)) return 0;
        } else if (GetShellWindow()) {
            return 0;  // another Explorer is the shell
        }
        if (WaitForSingleObject(g_stopEvent, 200) != WAIT_TIMEOUT) return 0;
    }
    return 0;
}

BOOL InitOnWindows10() {
    Wh_Log(L"[tablet] Windows 10 (build %lu): only the divider guard and the settings for the notification icons are used",
           OsBuild());
    InstallAppResizeGuardHook();
    InstallTabletIconsExplorerHook();
    g_epThread = CreateThread(nullptr, 0, Windows10ThreadProc, nullptr, 0, nullptr);
    if (!g_epThread) Wh_Log(L"[tablet] CreateThread(Windows 10) failed: %lu", GetLastError());
    return TRUE;
}

}  // namespace

BOOL Wh_ModInit() {
    g_modInitStartAgeMs = GetCurrentProcessAgeMs();
    Wh_Log(L"Loading merged Explorer Tablet Mode subsystem version %s",
           WH_MOD_VERSION);
    SymbolCacheScope symbolCache;
    LoadSettings();

    g_stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!g_stopEvent) {
        Wh_Log(L"[tablet] CreateEvent failed: %lu", GetLastError());
        return FALSE;
    }

    StartTabletIcons();
    if (OsBuild() < kFirstWindows11Build) return InitOnWindows10();

    InstallExplorerCompatibilityHooks();
    InstallTabletIconsExplorerHook();

    g_controllerBuildSupported = PrepareAndVerifyTwinui();
    DecideRemovedTabletMode();
    InstallControllerStartupHooks();
    LoadPcshellForShellStartup();
    InstallRemovedTabletModeHook(kRltmExplorer);
    InstallRemovedTabletModeHook(kRltmTwinui);
    InstallRemovedTabletModeHook(kRltmPcshell);
    CheckRemovedTabletModeHooks();

    InstallStartViewGuardHook();
    InstallTaskGroupsReentrancyGuardHooks();
    InstallSnapAssistDismissGuardHooks();
    InstallAppResizeGuardHook();
    InstallTabletDragBridgeHooks();
    InstallTabletWindowGestureTraceHooks();

    InstallTwinuiEdgeInputTraceHooks();
    InstallBackTrackerHooks();
    if (!g_relayBackThroughSihost.load(std::memory_order_relaxed)) {
        Wh_Log(L"[tablet-back] Back answers from sihost.exe off by setting");
    } else if (InstallUwpBackHooks()) {
        g_uwpBackRelayThread =
            CreateThread(nullptr, 0, UwpBackRelayThreadProc, nullptr, 0, nullptr);
        if (!g_uwpBackRelayThread) {
            Wh_Log(L"[tablet-back] CreateThread(Back relay) failed: %lu", GetLastError());
        }
    }
    InstallTwinuiShellWaitTraceHook();
    InstallTitleBarStartDragServiceTraceHook();
    InstallTabletTitlebarOverlayHooks();
    InstallShellWindowManagementProfileHook();

    if (g_traceDesktopDragIdentity.load(std::memory_order_relaxed)) {
        g_dragIdentityThread =
            CreateThread(nullptr, 0, DesktopDragIdentityThreadProc, nullptr, 0, nullptr);
        if (!g_dragIdentityThread) {
            Wh_Log(L"[tablet-dragid] CreateThread failed: %lu", GetLastError());
        }
    } else {
        Wh_Log(L"[tablet-dragid] desktop drag identity observer disabled by setting");
    }

    // The worker also runs with the setting off, so that it clears marks a
    // previous Explorer left; it then marks nothing.
    g_perWindowInterceptThread = CreateThread(
        nullptr, 0, TabletMoveSizeThreadProc, nullptr, 0, nullptr);
    if (!g_perWindowInterceptThread) {
        Wh_Log(L"[tablet-movesize] CreateThread failed: %lu", GetLastError());
    }
    if (g_tabletModeHandlesMoveSize.load(std::memory_order_relaxed)) {
        g_dragBridgeThread =
            CreateThread(nullptr, 0, TabletDragBridgeThreadProc, nullptr, 0, nullptr);
        if (!g_dragBridgeThread) {
            Wh_Log(L"[tablet-dragbridge] CreateThread failed: %lu", GetLastError());
        }
    }

    Wh_Log(L"[tablet] public system metrics: SM_TABLETPC=%d SM_CONVERTIBLESLATEMODE=%d SM_SYSTEMDOCKED=%d",
           GetSystemMetrics(SM_TABLETPC),
           GetSystemMetrics(SM_CONVERTIBLESLATEMODE),
           GetSystemMetrics(SM_SYSTEMDOCKED));

    g_toggleEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!g_toggleEvent) {
        Wh_Log(L"[tablet-toggle] CreateEvent failed: %lu", GetLastError());
    }

    if (g_controllerBuildSupported) {
        g_controllerThread =
            CreateThread(nullptr, 0, ControllerThreadProc, nullptr, 0, nullptr);
        if (!g_controllerThread) {
            Wh_Log(L"[tablet] CreateThread(controller) failed: %lu",
                   GetLastError());
        }
    } else {
        Wh_Log(L"[tablet] twinui.dll is unavailable; Tablet Mode cannot be switched");
    }

    if (g_showTrayIcon.load() && g_controllerThread && g_toggleEvent) {
        g_trayThread =
            CreateThread(nullptr, 0, TrayUiThreadProc, nullptr, 0, nullptr);
        if (!g_trayThread) {
            Wh_Log(L"[tablet-toggle] CreateThread(tray) failed: %lu",
                   GetLastError());
        }
    }

    g_epThread =
        CreateThread(nullptr, 0, ExplorerPatcherThreadProc, nullptr, 0, nullptr);
    if (!g_epThread) {
        Wh_Log(L"[tablet-compat] CreateThread(ExplorerPatcher) failed: %lu",
               GetLastError());
    }

    g_modInitEndAgeMs = GetCurrentProcessAgeMs();
    Wh_Log(L"[tablet-start] mod init ran from Explorer age %I64u to %I64u ms",
           static_cast<unsigned long long>(g_modInitStartAgeMs),
           static_cast<unsigned long long>(g_modInitEndAgeMs));
    return TRUE;
}

void Wh_ModAfterInit() {
    g_afterInit.store(true, std::memory_order_release);
    if (g_tabletIconsTargets[kTabletIconsExplorer].notify) ListTabletIconsAgain();
}

BOOL Wh_ModSettingsChanged(BOOL* bReload) {
    LoadSettings();
    if (bReload) *bReload = TRUE;
    Wh_DeleteValue(kLegacyShellBlockedValue);
    // The reload keeps the mode (see LeaveModeForSettingsReload).
    g_settingsReloadPending.store(true, std::memory_order_release);
    return TRUE;
}

bool g_anyExplorerWorkerTimedOut = false;

void Wh_ModBeforeUninit() {
    // A reload for new settings keeps the mode, so the compatibility layer
    // keeps answering for it until the threads have stopped.
    const bool settingsReload =
        g_settingsReloadPending.load(std::memory_order_acquire);
    if (!settingsReload) SetCompatActive(false, L"mod unloading");
    ForgetRemovedTabletModeAttempt();
    g_unloading = true;

    if (HANDLE stopEvent = g_stopEvent.load(std::memory_order_acquire)) {
        SetEvent(stopEvent);
    }

    StopTrayUiThread();

    auto joinWorker = [](HANDLE& thread, DWORD timeoutMs, const wchar_t* name,
                         bool& timedOut) {
        if (!thread) return;
        const DWORD waitResult = WaitForSingleObject(thread, timeoutMs);
        if (waitResult != WAIT_OBJECT_0) {
            timedOut = true;
            HMODULE pinnedModule = nullptr;
            static int s_explorerPinAnchor = 0;
            GetModuleHandleExW(
                GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                    GET_MODULE_HANDLE_EX_FLAG_PIN,
                reinterpret_cast<LPCWSTR>(&s_explorerPinAnchor),
                &pinnedModule);
            Wh_Log(L"[tablet-explorer] %s did not exit in time (wait=%lu); pinning module",
                   name, waitResult);
        }
        CloseHandle(thread);
        thread = nullptr;
    };

    bool anyWorkerTimedOut = false;

    // Makes any Back still waiting for an app's answer while the hooks and
    // their trampolines are in place.
    joinWorker(g_uwpBackRelayThread, 10000, L"uwpBackRelayThread", anyWorkerTimedOut);
    joinWorker(g_dragIdentityThread, 2000, L"dragIdentityThread", anyWorkerTimedOut);
    joinWorker(g_perWindowInterceptThread, 3000, L"perWindowInterceptThread", anyWorkerTimedOut);
    joinWorker(g_dragBridgeThread, 3000, L"dragBridgeThread", anyWorkerTimedOut);
    joinWorker(g_controllerThread, 5000, L"controllerThread", anyWorkerTimedOut);
    joinWorker(g_epThread, 5000, L"epThread", anyWorkerTimedOut);

    StopTabletIcons();

    const bool anyTimedOut =
        anyWorkerTimedOut || g_tabletIconsTimedOut || g_trayThreadTimedOut;
    g_anyExplorerWorkerTimedOut = anyTimedOut;

    if (anyWorkerTimedOut || g_tabletIconsTimedOut) {
        // Keep the underlying stop event valid for any still-running worker thread.
        g_stopEvent.store(nullptr, std::memory_order_release);
    }
    if (anyWorkerTimedOut || g_trayThreadTimedOut) {
        // Keep the underlying toggle event valid for a still-running controller/tray thread.
        g_toggleEvent.store(nullptr, std::memory_order_release);
    }
    if (g_tabletIconsTimedOut) {
        // Keep the underlying tablet-icons event valid for a still-running tablet-icons thread.
        g_tabletIconsEvent.store(nullptr, std::memory_order_release);
    }

    if (settingsReload && LeaveModeForSettingsReload()) {
        // The next copy takes the mode over.
        SetCompatActive(false, L"mod reloading for new settings");
    } else {
        if (settingsReload) SetCompatActive(false, L"mod unloading");
        if (g_restoreOnUnload.load() &&
            (g_changedMode.load() || g_leftAvailabilityForced.load())) {
            RestoreControllerState();
        }
    }

}

void Wh_ModUninit() {
    if (!DrainActiveHookCalls(L"[tablet-explorer] Wh_ModUninit")) {
        g_anyExplorerWorkerTimedOut = true;
    }

    if (HANDLE stopEvent = g_stopEvent.exchange(nullptr, std::memory_order_acq_rel)) {
        CloseHandle(stopEvent);
    }

    if (HANDLE toggleEvent = g_toggleEvent.exchange(nullptr, std::memory_order_acq_rel)) {
        CloseHandle(toggleEvent);
    }

    if (HANDLE tabletIconsEvent =
            g_tabletIconsEvent.exchange(nullptr, std::memory_order_acq_rel)) {
        CloseHandle(tabletIconsEvent);
    }

    if (!g_anyExplorerWorkerTimedOut) {
        if (g_loadedTwinui && g_twinui) {
            FreeLibrary(g_twinui);
        }
        g_twinui = nullptr;
        g_loadedTwinui = false;

        if (g_pcshellLoadedForStartup) {
            FreeLibrary(g_pcshellLoadedForStartup);
            g_pcshellLoadedForStartup = nullptr;
        }

        if (g_loadedQueryServiceModule) {
            FreeLibrary(g_loadedQueryServiceModule);
            g_loadedQueryServiceModule = nullptr;
        }

        if (g_loadedServiceProviderModule) {
            FreeLibrary(g_loadedServiceProviderModule);
            g_loadedServiceProviderModule = nullptr;
        }
    }

    Wh_Log(L"[tablet-movesize] totals apply=%lu remove=%lu queryFailures=%lu",
           g_perWindowInterceptApplyCalls.load(std::memory_order_relaxed),
           g_perWindowInterceptRemoveCalls.load(std::memory_order_relaxed),
           g_perWindowInterceptQueryFailures.load(std::memory_order_relaxed));

    Wh_Log(L"[tablet-gesture] totals init=%lu down=%lu update=%lu up=%lu start=%lu extended=%lu continue=%lu commit=%lu cancel=%lu resize=%lu moveSize=%lu mediatorMove=%lu tabletMgrMove=%lu shellChanged=%lu tabletChanged=%lu desktopChanged=%lu desktopChrome=%lu tabletChrome=%lu",
           g_gestureInputInitCalls.load(std::memory_order_relaxed),
           g_gesturePointerDownCalls.load(std::memory_order_relaxed),
           g_gesturePointerUpdateCalls.load(std::memory_order_relaxed),
           g_gesturePointerUpCalls.load(std::memory_order_relaxed),
           g_gestureStartSwipeCalls.load(std::memory_order_relaxed),
           g_gestureStartExtendedSwipeCalls.load(std::memory_order_relaxed),
           g_gestureContinueSwipeCalls.load(std::memory_order_relaxed),
           g_gestureCommitSwipeCalls.load(std::memory_order_relaxed),
           g_gestureCancelSwipeCalls.load(std::memory_order_relaxed),
           g_gestureShowAppResizeCalls.load(std::memory_order_relaxed),
           g_gestureMoveSizeAttemptedCalls.load(std::memory_order_relaxed),
           g_viewMediatorMoveCalls.load(std::memory_order_relaxed),
           g_tabletPositionerManagerMoveCalls.load(std::memory_order_relaxed),
           g_shellPositionerChangedCalls.load(std::memory_order_relaxed),
           g_tabletPositionerChangedCalls.load(std::memory_order_relaxed),
           g_desktopPositionerChangedCalls.load(std::memory_order_relaxed),
           g_desktopChromeCalls.load(std::memory_order_relaxed),
           g_tabletChromeCalls.load(std::memory_order_relaxed));
    Wh_Log(L"[tablet-snap] totals snapToLocation=%lu tabletHandle=%lu desktopHandle=%lu showSnapAssist=%lu createArrangementDrag=%lu",
           g_snapToLocationCalls.load(std::memory_order_relaxed),
           g_handleTabletSnappingCalls.load(std::memory_order_relaxed),
           g_handleDesktopSnappingCalls.load(std::memory_order_relaxed),
           g_showSnapAssistCalls.load(std::memory_order_relaxed),
           g_createArrangementDragCalls.load(std::memory_order_relaxed));
    Wh_Log(L"[tablet-select] totals swapViews=%lu changeView=%lu handoffView=%lu handoffArray=%lu handoffApp=%lu; [tablet-edge] layout=%lu delayedInit=%lu observeStart=%lu setVisible=%lu rawInput=%lu down=%lu update=%lu up=%lu forcedGate=%lu",
           g_swapPositionersForViewsCalls.load(std::memory_order_relaxed),
           g_changePositionerForViewCalls.load(std::memory_order_relaxed),
           g_positionerHandoffCalls.load(std::memory_order_relaxed),
           g_positionerHandoffArrayCalls.load(std::memory_order_relaxed),
           g_positionerHandoffAppCalls.load(std::memory_order_relaxed),
           g_edgeLayoutCalls.load(std::memory_order_relaxed),
           g_edgeDelayedInitCalls.load(std::memory_order_relaxed),
           g_edgeObserveStartCalls.load(std::memory_order_relaxed),
           g_edgeSetVisibleCalls.load(std::memory_order_relaxed),
           g_edgeRegisterRawInputCalls.load(std::memory_order_relaxed),
           g_edgePointerDownCalls.load(std::memory_order_relaxed),
           g_edgePointerUpdateCalls.load(std::memory_order_relaxed),
           g_edgePointerUpCalls.load(std::memory_order_relaxed),
           g_edgeTabletGateForcedCalls.load(std::memory_order_relaxed));
    Wh_Log(L"[tablet-mouse-fix] total top-edge caller-scoped edge-index remaps=%lu",
           g_mouseIndexRemapCalls.load(std::memory_order_relaxed));
    Wh_Log(L"[tablet-mouse-gate] total titlebar-disable-byte patches=%lu edge-2-WNF-overrides=%lu",
           g_mouseTitlebarGatePatches.load(std::memory_order_relaxed),
           g_edgeSetVisibleWnfOverrideCount.load(std::memory_order_relaxed));
    Wh_Log(L"[tablet-titlebar] total forced overlay queries=%lu",
           g_titlebarOverlayForcedCalls.load(std::memory_order_relaxed));
    Wh_Log(L"[tablet-start-switch] total scoped WNF overrides=%lu",
           g_startSwitchWnfOverrideCount.load(std::memory_order_relaxed));
    Wh_Log(L"[tablet-dragid] totals down=%lu up=%lu nativeMoveSize=%lu",
           g_dragIdentityDownCalls.load(std::memory_order_relaxed),
           g_dragIdentityUpCalls.load(std::memory_order_relaxed),
           g_dragIdentityMoveSizeCalls.load(std::memory_order_relaxed));
    Wh_Log(L"Unloading merged Explorer Tablet Mode subsystem");
}
}  // namespace ExplorerHost

namespace StartHost {
namespace {

#if defined(__clang__) && defined(__x86_64__)
#define WH_PRESERVE_ALL __attribute__((preserve_all))
#else
#define WH_PRESERVE_ALL
#endif

std::atomic<bool> g_forceStartPropertiesTabletMode{true};
std::atomic<bool> g_forceShellModeEventTabletMode{true};
std::atomic<bool> g_traceVerbPipeline{false};
std::atomic<bool> g_mapOpenNewWindowToTabletMode{true};
// Mirrors the Explorer half's publishTabletModeSignal setting.
std::atomic<bool> g_tabletSignalPublished{true};
std::atomic<bool> g_mapOpenVerbFallbackToTabletMode{false};
std::atomic<bool> g_disableDirectLaunchForWin32Tiles{false};
std::atomic<bool> g_restoreTabletOpenNewWindowIcon{true};
std::atomic<bool> g_traceTileActivation{false};
std::atomic<bool> g_forceWin10InvocationSurface{true};
std::atomic<bool> g_forceProvideStartWindowIdOnTileActivation{false};
std::atomic<bool> g_focusExistingDesktopAppOnTileClick{false};
std::atomic<bool> g_verbose{false};
std::atomic<DWORD> g_waitTimeoutMs{30000};
std::atomic<bool> g_afterInit{false};
std::atomic<bool> g_unloading{false};

std::atomic<unsigned long> g_tabletCalls{0};
std::atomic<unsigned long> g_fullScreenCalls{0};
std::atomic<unsigned long> g_combinedCalls{0};
std::atomic<unsigned long> g_shellEventCalls{0};
std::atomic<unsigned long> g_setTabletCalls{0};
std::atomic<unsigned long> g_contextMenuCalls{0};
std::atomic<unsigned long> g_providerAggregationCalls{0};
std::atomic<unsigned long> g_createVerbCalls{0};
std::atomic<unsigned long> g_lookupMetadataCalls{0};
std::atomic<unsigned long> g_lookupMetadataByNameCalls{0};
std::atomic<unsigned long> g_producerCalls{0};
std::atomic<unsigned long> g_payloadGetCommandCalls{0};
std::atomic<unsigned long> g_payloadGetCommandsCalls{0};
std::atomic<unsigned long> g_getVerbTypeCalls{0};
std::atomic<unsigned long> g_payloadCtorCalls{0};
std::atomic<unsigned long> g_tileOnActivatedCalls{0};
std::atomic<unsigned long> g_tileDataActivateCalls{0};
std::atomic<unsigned long> g_tileAppStateCalls{0};
std::atomic<unsigned long> g_iconGlyphGetCalls{0};
std::atomic<unsigned long> g_iconGlyphSetCalls{0};
std::atomic<unsigned long> g_focusAttempts{0};
std::atomic<unsigned long> g_perFrameDataProvideWindowIdCalls{0};
std::atomic<unsigned long> g_directLaunchCalls{0};

thread_local int g_providerAggregationDepth = 0;
thread_local int g_contextMenuDepth = 0;
thread_local PCWSTR g_currentVerbProducer = L"<none>";

constexpr int kTabletModeOpenNewWindowCommandId = 0x1C;

HANDLE g_stopEvent = nullptr;
HANDLE g_workerThread = nullptr;

using BoolThis_t = bool(__cdecl*)(void*);
using SetBoolThis_t = void(__cdecl*)(void*, bool);
using ShowContextMenu_t = void(__cdecl*)(void*, unsigned int);
using OnVerbAggregation_t = void(__cdecl*)(void*, void*);
using VerbProducer_t = void(__cdecl*)(void*, void*);
using CreateVerbDelegateCommand_t = void*(__cdecl*)(void*, int, void*);
using LookupVerbMetadata_t = const void*(__cdecl*)(int, unsigned int*);
using LookupVerbMetadataByName_t =
    const void*(__cdecl*)(const wchar_t*, unsigned int*);
using PayloadGetVerbCommand_t = void*(__cdecl*)(void*, int);
using PayloadGetVerbCommands_t = void*(__cdecl*)(void*);
using VerbGetType_t = int(__cdecl*)(void*);
using PayloadCtor1_t = void*(__cdecl*)(void*, void*);
using PayloadCtor2_t = void*(__cdecl*)(void*, void*, int);
using TileOnActivated_t = void(__cdecl*)(void*, void*);
using TileDataActivate_t = void(__cdecl*)(void*, int, int, void*);
using TileAppState_t = int(__cdecl*)(void*);
using GetPtrThis_t = void*(__cdecl*)(void*);
using SetPtrThis_t = void(__cdecl*)(void*, void*);
using TileDataGetStringAbi_t = HRESULT(__cdecl*)(void*, void**);
using WindowsGetStringRawBuffer_t = PCWSTR(WINAPI*)(void*, UINT32*);
using WindowsCreateString_t = HRESULT(WINAPI*)(PCWSTR, UINT32, void**);
using WindowsDeleteString_t = HRESULT(WINAPI*)(void*);
using DirectLaunchTryActivate_t = bool(__cdecl*)(void*, const void*);

BoolThis_t StartProperties_IsTabletMode_Original = nullptr;
BoolThis_t StartProperties_IsFullScreen_Original = nullptr;
BoolThis_t StartProperties_IsFullScreenOrTabletMode_Original = nullptr;
BoolThis_t ShellModeChangedEventArgs_IsTabletMode_Original = nullptr;
SetBoolThis_t StartProperties_SetIsTabletMode_Original = nullptr;
ShowContextMenu_t ContextMenuBehavior_ShowContextMenu_Original = nullptr;
OnVerbAggregation_t SystemListVerbProvider_OnVerbAggregation_Original = nullptr;
VerbProducer_t CommandingVerbProvider_OnVerbAggregationEvent_Original = nullptr;
VerbProducer_t TileViewModel_OnVerbAggregationEvent_Original = nullptr;
VerbProducer_t AllAppsExpandingGroupViewModel_OnVerbAggregationEvent_Original = nullptr;
VerbProducer_t TileGroupViewModel_OnVerbAggregationEvent_Original = nullptr;
VerbProducer_t TileFolderRegionViewModel_OnVerbAggregationEvent_Original = nullptr;
VerbProducer_t PlacesUtmViewModel_OnVerbAggregationEvent_Original = nullptr;
CreateVerbDelegateCommand_t CreateVerbDelegateCommand_Original = nullptr;
LookupVerbMetadata_t LookupVerbMetadata_Original = nullptr;
LookupVerbMetadataByName_t LookupVerbMetadataByName_Original = nullptr;
PayloadGetVerbCommand_t VerbAggregationEventPayload_GetVerbCommand_Original = nullptr;
PayloadGetVerbCommands_t VerbAggregationEventPayload_GetVerbCommands_Original = nullptr;
VerbGetType_t VerbDelegateCommand_GetVerbType_Original = nullptr;
PayloadCtor1_t VerbDelegateCommandPayload_Ctor1_Original = nullptr;
PayloadCtor2_t VerbDelegateCommandPayload_Ctor2_Original = nullptr;
TileOnActivated_t TileViewModel_OnActivated_Original = nullptr;
TileDataActivate_t TileData_Activate_Original = nullptr;
TileAppState_t TileData_GetAppState_Original = nullptr;
GetPtrThis_t VerbDelegateCommand_GetIconGlyph_Original = nullptr;
SetPtrThis_t VerbDelegateCommand_SetIconGlyph_Original = nullptr;
BoolThis_t PerFrameData_ProvideStartWindowId_Original = nullptr;
TileDataGetStringAbi_t TileData_GetDesktopAppExeName_Abi = nullptr;
WindowsGetStringRawBuffer_t WindowsGetStringRawBuffer_Dynamic = nullptr;
WindowsCreateString_t WindowsCreateString_Dynamic = nullptr;
WindowsDeleteString_t WindowsDeleteString_Dynamic = nullptr;
HMODULE g_loadedCombaseModule = nullptr;
DirectLaunchTryActivate_t DirectLaunchTryActivate_Original = nullptr;

void LoadSettings() {
    g_forceStartPropertiesTabletMode =
        Wh_GetIntSetting(L"forceStartPropertiesTabletMode") != 0;
    g_forceShellModeEventTabletMode =
        Wh_GetIntSetting(L"forceShellModeEventTabletMode") != 0;
    g_traceVerbPipeline = Wh_GetIntSetting(L"traceVerbPipeline") != 0;
    g_mapOpenNewWindowToTabletMode =
        Wh_GetIntSetting(L"mapOpenNewWindowToTabletMode") != 0;
    g_tabletSignalPublished =
        Wh_GetIntSetting(L"publishTabletModeSignal") != 0;
    g_mapOpenVerbFallbackToTabletMode =
        Wh_GetIntSetting(L"mapOpenVerbFallbackToTabletMode") != 0;
    g_disableDirectLaunchForWin32Tiles =
        Wh_GetIntSetting(L"disableDirectLaunchForWin32Tiles") != 0;
    g_restoreTabletOpenNewWindowIcon =
        Wh_GetIntSetting(L"restoreTabletOpenNewWindowIcon") != 0;
    g_traceTileActivation =
        Wh_GetIntSetting(L"traceTileActivation") != 0;
    g_forceWin10InvocationSurface =
        Wh_GetIntSetting(L"forceWin10InvocationSurface") != 0;
    g_forceProvideStartWindowIdOnTileActivation =
        Wh_GetIntSetting(L"forceProvideStartWindowIdOnTileActivation") != 0;
    g_focusExistingDesktopAppOnTileClick =
        Wh_GetIntSetting(L"focusExistingDesktopAppOnTileClick") != 0;
    g_verbose = Wh_GetIntSetting(L"verbose") != 0;

    int timeout = Wh_GetIntSetting(L"waitTimeoutMs");
    if (timeout < 1000) timeout = 1000;
    if (timeout > 120000) timeout = 120000;
    g_waitTimeoutMs = static_cast<DWORD>(timeout);
}

void DescribeCaller(void* caller, wchar_t* moduleName, size_t moduleNameCount,
                    uintptr_t* offset) {
    if (!moduleName || !moduleNameCount || !offset) return;

    lstrcpynW(moduleName, L"<unknown>", static_cast<int>(moduleNameCount));
    *offset = 0;

    if (!caller) return;

    HMODULE callerModule = nullptr;
    if (!GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<PCWSTR>(caller), &callerModule)) {
        return;
    }

    wchar_t path[MAX_PATH] = {};
    if (GetModuleFileNameW(callerModule, path, ARRAYSIZE(path))) {
        const wchar_t* base = wcsrchr(path, L'\\');
        lstrcpynW(moduleName, base ? base + 1 : path,
                  static_cast<int>(moduleNameCount));
    }

    *offset = reinterpret_cast<uintptr_t>(caller) -
              reinterpret_cast<uintptr_t>(callerModule);
}

void LogBoolQuery(PCWSTR name, unsigned long callNo, bool realValue,
                  bool returnedValue, void* caller) {
    if (!g_verbose.load(std::memory_order_relaxed) || callNo > 80) return;

    wchar_t moduleName[MAX_PATH] = {};
    uintptr_t offset = 0;
    DescribeCaller(caller, moduleName, ARRAYSIZE(moduleName), &offset);

    Wh_Log(L"[start-tablet] %s call=%lu real=%d returned=%d caller=%s+0x%I64X tid=%lu",
           name, callNo, realValue ? 1 : 0, returnedValue ? 1 : 0,
           moduleName, static_cast<unsigned long long>(offset),
           GetCurrentThreadId());
}

// Explorer's half publishes the real controller mode (0 or 1). When the value
// cannot be read (-1: never written, or storage unreachable from this
// process), keep the pre-0.4.0 behaviour of drawing Start in Tablet Mode.
bool StartTabletModeOn() {
    return Wh_GetIntValue(kPublishedTabletModeValue, -1) != 0;
}

// ---------------------------------------------------------------------------
// Start's own switch between the menu and full-screen Start (TM27). Windows
// 10's shell told Start about Tablet Mode through IStartExperience::
// ShellModeChanged: SplitViewFrame::OnShellModeChanged queued, onto Start's
// UI thread, the inlined StartProperties::IsTabletMode setter, which stores
// the new value (+0x51) and, only if it changed, calls FireModeChangeEvents.
// Its ModeChanged event makes the navigation pane, the sizing frame, the tile
// list and the rest lay themselves out again. Windows 11's shell raises no
// ShellModeChanged for this Start (none arrived across a switch on 26200),
// so the mod makes that same setter call whenever the mode Explorer
// publishes changes, from a message-only window on Start's UI thread, and
// puts desktop mode back when it unloads. Until 0.5.8 the getters below
// wrote +0x51 themselves, so the setter never saw a change and ModeChanged
// never fired: Start kept its old layout after a switch, and entering Tablet
// Mode with "Use Start full screen" off measured full-screen tiles with the
// menu's metrics and crashed (TileListView::MeasureOverride, E_FAIL).
// ---------------------------------------------------------------------------
constexpr ptrdiff_t kStartPropertiesTabletOffset = 0x51;  // +0x50 IsFullScreen
// kStartModeSyncClass and kStartModeSyncNow are shared with Explorer's half.
constexpr UINT kStartModeRestore = WM_APP + 0x32;
constexpr UINT_PTR kStartModeSyncTimer = 1;
constexpr UINT kStartModeSyncIntervalMs = 250;

using StartPropertiesDtor_t = void(__cdecl*)(void*);
StartPropertiesDtor_t StartProperties_Dtor_Original = nullptr;

std::atomic<void*> g_startProperties{nullptr};
std::atomic<HWND> g_startModeSyncWindow{nullptr};
std::atomic<bool> g_startModeSyncTried{false};
std::atomic<bool> g_startModeSyncPaused{false};  // While the mod unloads.

// After a switch Start lays itself out again, and the tile grid reaches its
// final height only over several layout passes, each stored by
// FrameMetrics::TileGridHeight::set, which tells nobody. The tile groups'
// positions are computed when ModeChanged fires and when the frame's metrics
// change, and full-screen Start centres the grid vertically
// (FrameMetrics::GetTotalFullScreenTopMargin: the larger of 5% of the height
// and 45% of the height minus half the grid's). Positions computed while the
// grid still had the menu's height (780 at 1040) left the tiles 26 px lower,
// with a gap above them, until StartMenuExperienceHost restarted. Once the
// grid height has stopped changing after a switch, ModeChanged fires once
// more (StartProperties::FireModeChangeEvents, the switch's own call).
constexpr UINT_PTR kStartLayoutSettleTimer = 2;
constexpr UINT kStartLayoutSettleMs = 200;
constexpr ptrdiff_t kFrameMetricsTileGridHeightOffset = 0x38;
using StartPropertiesFire_t = void(__cdecl*)(void* pThis);
StartPropertiesFire_t StartProperties_FireModeChangeEvents = nullptr;
using FrameMetricsSetDouble_t = void(__cdecl*)(void* pThis, double value);
FrameMetricsSetDouble_t FrameMetrics_SetTileGridHeight_Original = nullptr;
std::atomic<bool> g_startLayoutSettlePending{false};

void ArmStartLayoutSettle() {
    if (HWND window = g_startModeSyncWindow.load(std::memory_order_acquire)) {
        SetTimer(window, kStartLayoutSettleTimer, kStartLayoutSettleMs, nullptr);
    }
}

// Start's UI thread, during layout.
void __cdecl FrameMetrics_SetTileGridHeight_Hook(void* pThis, double value) {
    ActiveHookGuard hookGuard;
    if (!pThis) {
        FrameMetrics_SetTileGridHeight_Original(pThis, value);
        return;
    }
    const double before = *reinterpret_cast<const double*>(
        static_cast<const BYTE*>(pThis) + kFrameMetricsTileGridHeightOffset);
    FrameMetrics_SetTileGridHeight_Original(pThis, value);
    if (value != before &&
        g_startLayoutSettlePending.load(std::memory_order_acquire)) {
        ArmStartLayoutSettle();
    }
}

// Whether this thread runs a CoreWindow (Start's XAML UI thread).
bool CurrentThreadHasCoreWindow() {
    thread_local int known = -1;
    if (known >= 0) return known == 1;
    known = 0;
    HSTRING className = nullptr;
    static constexpr wchar_t kCoreWindow[] = L"Windows.UI.Core.CoreWindow";
    if (FAILED(WindowsCreateString(kCoreWindow, ARRAYSIZE(kCoreWindow) - 1,
                                   &className))) {
        return false;
    }
    ABI::Windows::UI::Core::ICoreWindowStatic* statics = nullptr;
    const HRESULT hr = RoGetActivationFactory(
        className, __uuidof(ABI::Windows::UI::Core::ICoreWindowStatic),
        reinterpret_cast<void**>(&statics));
    WindowsDeleteString(className);
    if (SUCCEEDED(hr) && statics) {
        ABI::Windows::UI::Core::ICoreWindow* window = nullptr;
        if (SUCCEEDED(statics->GetForCurrentThread(&window)) && window) {
            known = 1;
            window->Release();
        }
        statics->Release();
    }
    return known == 1;
}

bool StartPropertiesTabletByte(void* props) {
    return *reinterpret_cast<volatile unsigned char*>(
               static_cast<BYTE*>(props) + kStartPropertiesTabletOffset) != 0;
}

// Start's UI thread. The setter StartUI's own ShellModeChanged handler runs.
void ApplyStartTabletMode(bool tablet, const wchar_t* why) {
    void* props = g_startProperties.load(std::memory_order_acquire);
    if (!props || !StartProperties_SetIsTabletMode_Original) return;
    const bool before = StartPropertiesTabletByte(props);
    if (before == tablet) return;
    Wh_Log(L"[start-tablet] Start switches to %s (%s): StartProperties::IsTabletMode %d -> %d, ModeChanged fires",
           tablet ? L"Tablet Mode" : L"desktop mode", why, before ? 1 : 0, tablet ? 1 : 0);
    StartProperties_SetIsTabletMode_Original(props, tablet);
    // The next change of the grid height arms the settle timer, whenever
    // Start lays itself out (at once, or when it next opens).
    if (StartProperties_FireModeChangeEvents && FrameMetrics_SetTileGridHeight_Original) {
        g_startLayoutSettlePending.store(true, std::memory_order_release);
    }
}

LRESULT CALLBACK StartModeSyncWndProc(HWND hwnd, UINT message, WPARAM wParam,
                                      LPARAM lParam) {
    switch (message) {
        case WM_TIMER:
            if (wParam == kStartLayoutSettleTimer) {
                KillTimer(hwnd, kStartLayoutSettleTimer);
                void* props = g_startProperties.load(std::memory_order_acquire);
                if (props && StartProperties_FireModeChangeEvents &&
                    !g_startModeSyncPaused.load(std::memory_order_acquire) &&
                    g_startLayoutSettlePending.exchange(false, std::memory_order_acq_rel)) {
                    Wh_Log(L"[start-tablet] Start's layout settled after the switch; ModeChanged fires again for the final grid height");
                    StartProperties_FireModeChangeEvents(props);
                }
                return 0;
            }
            if (wParam != kStartModeSyncTimer) break;
            [[fallthrough]];
        case kStartModeSyncNow:
            // wParam 1: Explorer's half posted it after a switch.
            if (!g_startModeSyncPaused.load(std::memory_order_acquire) &&
                g_forceStartPropertiesTabletMode.load(std::memory_order_relaxed)) {
                ApplyStartTabletMode(StartTabletModeOn(),
                                     message == WM_TIMER ? L"mode changed"
                                     : wParam        ? L"the shell switched"
                                                     : L"Start found");
            }
            return 0;
        case kStartModeRestore:
            KillTimer(hwnd, kStartModeSyncTimer);
            // Windows 11 itself has no Tablet Mode Start.
            ApplyStartTabletMode(false, L"mod unloading");
            DestroyWindow(hwnd);
            return 0;
        default:
            break;
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

// A copy of the mod loaded into a running Start (turned off and on again,
// updated or recompiled) found Start only when Start next laid itself out and
// called one of the getters below. Until then Start kept the layout the
// previous copy left, desktop mode from that copy's unload, while the shell
// was in Tablet Mode: an open Start stayed a menu (TM32). The copy that finds
// Start leaves a record on Start's CoreWindow, which outlives the mod: a weak
// reference to StartProperties (a C++/CX object, so an IWeakReferenceSource)
// and the pointer StartUI's getters receive, which is that object's
// __IStartPropertiesPublicNonVirtuals interface (its ABI getters pass their
// own pointer on). The next copy resolves the reference on Start's UI thread;
// a StartProperties that has gone resolves to nothing, and Start is then
// found at its next layout as before.
constexpr wchar_t kStartReattachProp[] = L"WindhawkTabletModeStartReattach";

const GUID kIidUnknownForStart = {
    0x00000000, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
const GUID kIidInspectableForStart = {
    0xAF86E2E0, 0xB12D, 0x4C6A, {0x9C, 0x5A, 0xD7, 0xAA, 0x65, 0x10, 0x1E, 0x90}};
const GUID kIidWeakReferenceSource = {
    0x00000038, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};

struct WeakReferenceAbi : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Resolve(const GUID& riid,
                                              IInspectable** object) = 0;
};

struct WeakReferenceSourceAbi : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetWeakReference(WeakReferenceAbi** weak) = 0;
};

struct StartReattachRecord {
    WeakReferenceAbi* weak;  // Owned by the record.
    void* identity;          // StartProperties' IUnknown, only compared.
    void* props;             // What StartUI's getters receive.
};

std::atomic<HWND> g_startCoreWindow{nullptr};
std::atomic<HHOOK> g_startReattachHook{nullptr};

HWND FindCoreWindowOfThread(DWORD threadId) {
    HWND found = nullptr;
    EnumThreadWindows(
        threadId,
        [](HWND hwnd, LPARAM lParam) -> BOOL {
            wchar_t className[32] = {};
            if (GetClassNameW(hwnd, className, ARRAYSIZE(className)) &&
                wcscmp(className, L"Windows.UI.Core.CoreWindow") == 0) {
                *reinterpret_cast<HWND*>(lParam) = hwnd;
                return FALSE;
            }
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&found));
    return found;
}

void* ComIdentity(IUnknown* object) {
    IUnknown* identity = nullptr;
    if (FAILED(object->QueryInterface(kIidUnknownForStart,
                                      reinterpret_cast<void**>(&identity))) ||
        !identity) {
        return nullptr;
    }
    identity->Release();
    return identity;
}

// Start's UI thread, while props is alive (inside one of its getters).
void LeaveStartForNextCopy(HWND coreWindow, void* props) {
    auto* existing =
        static_cast<StartReattachRecord*>(GetPropW(coreWindow, kStartReattachProp));
    if (existing && existing->props == props && existing->weak) {
        IInspectable* object = nullptr;
        if (SUCCEEDED(existing->weak->Resolve(kIidInspectableForStart, &object)) &&
            object) {
            const bool same = ComIdentity(object) == existing->identity;
            object->Release();
            if (same) return;
        }
    }

    auto* unknown = static_cast<IUnknown*>(props);
    WeakReferenceSourceAbi* source = nullptr;
    if (FAILED(unknown->QueryInterface(kIidWeakReferenceSource,
                                       reinterpret_cast<void**>(&source))) ||
        !source) {
        Wh_Log(L"[start-tablet] StartProperties gives no weak reference; a later copy of the mod finds Start at its next layout");
        return;
    }
    WeakReferenceAbi* weak = nullptr;
    const HRESULT hr = source->GetWeakReference(&weak);
    source->Release();
    if (FAILED(hr) || !weak) return;

    auto* record = static_cast<StartReattachRecord*>(
        HeapAlloc(GetProcessHeap(), 0, sizeof(StartReattachRecord)));
    if (!record) {
        weak->Release();
        return;
    }
    record->weak = weak;
    record->identity = ComIdentity(unknown);
    record->props = props;
    if (!SetPropW(coreWindow, kStartReattachProp, record)) {
        weak->Release();
        HeapFree(GetProcessHeap(), 0, record);
        return;
    }
    if (existing) {
        if (existing->weak) existing->weak->Release();
        HeapFree(GetProcessHeap(), 0, existing);
    }
}

// Getter hooks run on Start's UI thread during layout: the first one there
// creates the sync window and asks for a sync right after this dispatch.
void NoteStartProperties(void* props, PCWSTR how = L"Start laid itself out") {
    if (!props || g_startModeSyncPaused.load(std::memory_order_relaxed)) return;
    if (g_startModeSyncWindow.load(std::memory_order_acquire)) return;
    if (g_startModeSyncTried.load(std::memory_order_relaxed) ||
        !CurrentThreadHasCoreWindow() ||
        g_startModeSyncTried.exchange(true, std::memory_order_acq_rel)) {
        return;
    }
    g_startProperties.store(props, std::memory_order_release);
    HINSTANCE instance = GetModuleHandleW(nullptr);
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                           GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCWSTR>(&StartModeSyncWndProc), &instance);
    WNDCLASSEXW syncClass{};
    syncClass.cbSize = sizeof(syncClass);
    syncClass.lpfnWndProc = StartModeSyncWndProc;
    syncClass.hInstance = instance;
    syncClass.lpszClassName = kStartModeSyncClass;
    RegisterClassExW(&syncClass);
    HWND window = CreateWindowExW(0, kStartModeSyncClass, nullptr, 0, 0, 0, 0, 0,
                                  HWND_MESSAGE, nullptr, instance, nullptr);
    if (!window) {
        Wh_Log(L"[start-tablet] Start's mode sync window failed: %lu; Start keeps the layout it has",
               GetLastError());
        return;
    }
    SetTimer(window, kStartModeSyncTimer, kStartModeSyncIntervalMs, nullptr);
    g_startModeSyncWindow.store(window, std::memory_order_release);
    PostMessageW(window, kStartModeSyncNow, 0, 0);
    HWND coreWindow = FindCoreWindowOfThread(GetCurrentThreadId());
    if (coreWindow) {
        g_startCoreWindow.store(coreWindow, std::memory_order_release);
        LeaveStartForNextCopy(coreWindow, props);
    }
    Wh_Log(L"[start-tablet] Start's mode follows Tablet Mode from window %p on thread %lu (StartProperties %p, CoreWindow %p; %s)",
           window, GetCurrentThreadId(), props, coreWindow, how);
}

SRWLOCK g_startReattachLock = SRWLOCK_INIT;

// Start's UI thread, on the first message it takes after the hook went in.
LRESULT CALLBACK StartReattachHookProc(int code, WPARAM wParam, LPARAM lParam) {
    ActiveHookGuard hookGuard;
    if (code >= 0) {
        AcquireSRWLockExclusive(&g_startReattachLock);
        HHOOK hook = g_startReattachHook.exchange(nullptr, std::memory_order_acq_rel);
        ReleaseSRWLockExclusive(&g_startReattachLock);
        if (hook) {
            UnhookWindowsHookEx(hook);
            HWND coreWindow = g_startCoreWindow.load(std::memory_order_acquire);
            auto* record = coreWindow ? static_cast<StartReattachRecord*>(
                                            GetPropW(coreWindow, kStartReattachProp))
                                      : nullptr;
            IInspectable* object = nullptr;
            if (record && record->weak &&
                !g_unloading.load(std::memory_order_acquire) &&
                !g_startModeSyncPaused.load(std::memory_order_acquire) &&
                SUCCEEDED(record->weak->Resolve(kIidInspectableForStart, &object)) &&
                object) {
                // Held while Start's mode is first synced.
                if (ComIdentity(object) == record->identity) {
                    NoteStartProperties(record->props,
                                        L"left by the previous copy of the mod");
                }
                object->Release();
            } else if (record && !g_unloading.load(std::memory_order_acquire) &&
                       !g_startModeSyncPaused.load(std::memory_order_acquire)) {
                Wh_Log(L"[start-tablet] the StartProperties the previous copy of the mod used is gone; Start is found at its next layout");
            }
        }
    }
    return CallNextHookEx(nullptr, code, wParam, lParam);
}

// Worker thread, once the hooks are in.
void ReattachStartFromEarlierCopy() {
    if (g_unloading.load(std::memory_order_acquire) ||
        g_startModeSyncPaused.load(std::memory_order_acquire) ||
        g_startModeSyncWindow.load(std::memory_order_acquire)) {
        return;
    }
    HWND coreWindow = nullptr;
    EnumWindows(
        [](HWND hwnd, LPARAM lParam) -> BOOL {
            DWORD processId = 0;
            GetWindowThreadProcessId(hwnd, &processId);
            if (processId == GetCurrentProcessId() &&
                GetPropW(hwnd, kStartReattachProp)) {
                *reinterpret_cast<HWND*>(lParam) = hwnd;
                return FALSE;
            }
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&coreWindow));
    if (!coreWindow) return;

    HINSTANCE module = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                           GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCWSTR>(&StartReattachHookProc), &module);
    const DWORD thread = GetWindowThreadProcessId(coreWindow, nullptr);
    g_startCoreWindow.store(coreWindow, std::memory_order_release);

    HHOOK hook = nullptr;
    AcquireSRWLockExclusive(&g_startReattachLock);
    if (!g_unloading.load(std::memory_order_acquire) &&
        !g_startModeSyncPaused.load(std::memory_order_acquire)) {
        hook = SetWindowsHookExW(WH_GETMESSAGE, StartReattachHookProc, module, thread);
        if (hook) {
            g_startReattachHook.store(hook, std::memory_order_release);
        }
    }
    ReleaseSRWLockExclusive(&g_startReattachLock);

    if (!hook) {
        if (!g_unloading.load(std::memory_order_acquire) &&
            !g_startModeSyncPaused.load(std::memory_order_acquire)) {
            Wh_Log(L"[start-tablet] could not reach Start's UI thread %lu (%lu); Start is found at its next layout",
                   thread, GetLastError());
        }
        return;
    }
    PostMessageW(coreWindow, WM_NULL, 0, 0);
    Wh_Log(L"[start-tablet] the previous copy of the mod left Start's StartProperties on window %p; resolving it on thread %lu",
           coreWindow, thread);
}

void __cdecl StartProperties_Dtor_Hook(void* pThis) {
    ActiveHookGuard hookGuard;
    void* expected = pThis;
    g_startProperties.compare_exchange_strong(expected, nullptr,
                                              std::memory_order_acq_rel);
    StartProperties_Dtor_Original(pThis);
}

// Before the hooks go: desktop mode back on Start's UI thread, window gone.
// The record on Start's CoreWindow stays for the next copy of the mod.
void StopStartModeSync() {
    g_startModeSyncPaused.store(true, std::memory_order_release);
    AcquireSRWLockExclusive(&g_startReattachLock);
    HHOOK hook = g_startReattachHook.exchange(nullptr, std::memory_order_acq_rel);
    ReleaseSRWLockExclusive(&g_startReattachLock);
    if (hook) {
        UnhookWindowsHookEx(hook);
    }
    // Whatever this copy already runs on Start's UI thread (a reattach, a
    // getter's first sync) finishes before the sync window is looked at.
    if (HWND coreWindow = g_startCoreWindow.load(std::memory_order_acquire)) {
        DWORD_PTR ignored = 0;
        SendMessageTimeoutW(coreWindow, WM_NULL, 0, 0,
                            SMTO_NORMAL | SMTO_ABORTIFHUNG, 1000, &ignored);
    }
    HWND window = g_startModeSyncWindow.exchange(nullptr, std::memory_order_acq_rel);
    if (!window) return;
    DWORD_PTR result = 0;
    if (!SendMessageTimeoutW(window, kStartModeRestore, 0, 0,
                             SMTO_NORMAL | SMTO_ABORTIFHUNG, 3000, &result)) {
        // Start's UI thread is not answering: leave the window without any
        // code of this mod behind it and pin the DLL so an in-flight WndProc
        // call cannot return into unmapped memory.
        HMODULE pinnedModule = nullptr;
        static int s_startPinAnchor = 0;
        GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                GET_MODULE_HANDLE_EX_FLAG_PIN,
            reinterpret_cast<LPCWSTR>(&s_startPinAnchor),
            &pinnedModule);
        SetWindowLongPtrW(window, GWLP_WNDPROC,
                          reinterpret_cast<LONG_PTR>(&DefWindowProcW));
        Wh_Log(L"[start-tablet] Start did not answer the restore (%lu); pinning module and leaving its layout",
               GetLastError());
        return;
    }
    HINSTANCE instance = nullptr;
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                               GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCWSTR>(&StartModeSyncWndProc), &instance)) {
        UnregisterClassW(kStartModeSyncClass, instance);
    }
}

WH_PRESERVE_ALL bool StartProperties_IsTabletMode_Hook(void* pThis) {
    ActiveHookGuard hookGuard;
    NoteStartProperties(pThis);
    const bool realValue = StartProperties_IsTabletMode_Original(pThis);
    const auto n =
        g_tabletCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    LogBoolQuery(L"StartProperties::IsTabletMode", n, realValue, realValue,
                 __builtin_return_address(0));
    return realValue;
}

WH_PRESERVE_ALL bool StartProperties_IsFullScreen_Hook(void* pThis) {
    ActiveHookGuard hookGuard;
    const bool realValue = StartProperties_IsFullScreen_Original(pThis);
    const auto n =
        g_fullScreenCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    LogBoolQuery(L"StartProperties::IsFullScreen", n, realValue, realValue,
                 __builtin_return_address(0));
    return realValue;
}

// StartUI's own value: it changes only with the ModeChanged that relays
// Start out (see ApplyStartTabletMode).
WH_PRESERVE_ALL bool
StartProperties_IsFullScreenOrTabletMode_Hook(void* pThis) {
    ActiveHookGuard hookGuard;
    NoteStartProperties(pThis);
    const bool realValue =
        StartProperties_IsFullScreenOrTabletMode_Original(pThis);
    const auto n =
        g_combinedCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    LogBoolQuery(L"StartProperties::IsFullScreenOrTabletMode", n, realValue,
                 realValue, __builtin_return_address(0));
    return realValue;
}

bool __cdecl ShellModeChangedEventArgs_IsTabletMode_Hook(void* pThis) {
    ActiveHookGuard hookGuard;
    const bool realValue =
        ShellModeChangedEventArgs_IsTabletMode_Original(pThis);
    const bool returnedValue =
        g_forceShellModeEventTabletMode.load(std::memory_order_relaxed)
            ? StartTabletModeOn()
            : realValue;

    const auto n =
        g_shellEventCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    LogBoolQuery(L"ShellModeChangedEventArgs::IsTabletMode", n, realValue,
                 returnedValue, __builtin_return_address(0));
    return returnedValue;
}

WH_PRESERVE_ALL void
StartProperties_SetIsTabletMode_Hook(void* pThis, bool value) {
    ActiveHookGuard hookGuard;
    const bool force =
        g_forceStartPropertiesTabletMode.load(std::memory_order_relaxed);
    const bool valueToStore = force ? StartTabletModeOn() : value;

    const auto n =
        g_setTabletCalls.fetch_add(1, std::memory_order_relaxed) + 1;

    if (g_verbose.load(std::memory_order_relaxed) && n <= 80) {
        wchar_t moduleName[MAX_PATH] = {};
        uintptr_t offset = 0;
        DescribeCaller(__builtin_return_address(0), moduleName,
                       ARRAYSIZE(moduleName), &offset);
        Wh_Log(L"[start-tablet] StartProperties::IsTabletMode SET call=%lu requested=%d stored=%d force=%d caller=%s+0x%I64X tid=%lu",
               n, value ? 1 : 0, valueToStore ? 1 : 0, force ? 1 : 0,
               moduleName, static_cast<unsigned long long>(offset),
               GetCurrentThreadId());
    }

    // This is the important v0.1.2 change: force the real StartProperties
    // backing state, not only its getter. Some StartUI paths may read/copy the
    // property internally without going through the public getter hook.
    StartProperties_SetIsTabletMode_Original(pThis, valueToStore);
}

void __cdecl ContextMenuBehavior_ShowContextMenu_Hook(void* pThis,
                                                       unsigned int flags) {
    ActiveHookGuard hookGuard;
    const auto n =
        g_contextMenuCalls.fetch_add(1, std::memory_order_relaxed) + 1;

    if (g_verbose.load(std::memory_order_relaxed) && n <= 40) {
        Wh_Log(L"[start-tablet] ContextMenuBehavior::ShowContextMenu ENTER call=%lu flags=%u forceStartTablet=%d forceShellEvent=%d tid=%lu",
               n, flags,
               g_forceStartPropertiesTabletMode.load() ? 1 : 0,
               g_forceShellModeEventTabletMode.load() ? 1 : 0,
               GetCurrentThreadId());
    }

    ++g_contextMenuDepth;
    ContextMenuBehavior_ShowContextMenu_Original(pThis, flags);
    --g_contextMenuDepth;

    if (g_verbose.load(std::memory_order_relaxed) && n <= 40) {
        Wh_Log(L"[start-tablet] ContextMenuBehavior::ShowContextMenu EXIT call=%lu tid=%lu",
               n, GetCurrentThreadId());
    }
}


PCWSTR VerbCommandName(int commandId) {
    switch (commandId) {
        case 0x09: return L"Uninstall";
        case 0x0A: return L"RunAs";
        case 0x0B: return L"OpenFileLocation";
        case 0x0C: return L"RunAsUser";
        case 0x0D: return L"Manage";
        case 0x0E: return L"ItemProperties";
        case 0x12: return L"TaskbarPin";
        case 0x13: return L"TaskbarUnpin";
        case 0x14: return L"TurnLiveTileOff";
        case 0x15: return L"TurnLiveTileOn";
        case 0x16: return L"Review";
        case 0x17: return L"Share";
        case 0x18: return L"RemoveFromList";
        case 0x19: return L"BlockFromList";
        case 0x1A: return L"BlockFromSuggestedApps";
        case 0x1B: return L"TurnOffSuggestedApps";
        case 0x1C: return L"TabletMode_OpenNewWindow";
        case 0x1D: return L"ClearList";
        case 0x1E: return L"PersonalizeList";
        case 0x1F: return L"Settings";
        default: return L"<other>";
    }
}

bool ShouldLogVerb(int commandId) {
    if (!g_traceVerbPipeline.load(std::memory_order_relaxed)) return false;
    return commandId == kTabletModeOpenNewWindowCommandId ||
           g_providerAggregationDepth > 0 || g_contextMenuDepth > 0;
}

WH_PRESERVE_ALL void
SystemListVerbProvider_OnVerbAggregation_Hook(void* pThis, void* payload) {
    ActiveHookGuard hookGuard;
    const auto n =
        g_providerAggregationCalls.fetch_add(1, std::memory_order_relaxed) + 1;

    if (g_traceVerbPipeline.load(std::memory_order_relaxed)) {
        Wh_Log(L"[start-verb] SystemListVerbProvider::OnVerbAggregation ENTER call=%lu payload=%p tabletRealGetterForce=%d shellEventForce=%d tid=%lu",
               n, payload,
               g_forceStartPropertiesTabletMode.load() ? 1 : 0,
               g_forceShellModeEventTabletMode.load() ? 1 : 0,
               GetCurrentThreadId());
    }

    ++g_providerAggregationDepth;
    SystemListVerbProvider_OnVerbAggregation_Original(pThis, payload);
    --g_providerAggregationDepth;

    if (g_traceVerbPipeline.load(std::memory_order_relaxed)) {
        Wh_Log(L"[start-verb] SystemListVerbProvider::OnVerbAggregation EXIT call=%lu tid=%lu",
               n, GetCurrentThreadId());
    }
}


void RunVerbProducer(PCWSTR name, VerbProducer_t original,
                     void* pThis, void* payload) {
    const auto n =
        g_producerCalls.fetch_add(1, std::memory_order_relaxed) + 1;
    PCWSTR previous = g_currentVerbProducer;
    g_currentVerbProducer = name;

    if (g_traceVerbPipeline.load(std::memory_order_relaxed)) {
        Wh_Log(L"[start-verb] producer ENTER #%lu %s this=%p payload=%p tid=%lu",
               n, name, pThis, payload, GetCurrentThreadId());
    }

    original(pThis, payload);

    if (g_traceVerbPipeline.load(std::memory_order_relaxed)) {
        Wh_Log(L"[start-verb] producer EXIT  #%lu %s tid=%lu",
               n, name, GetCurrentThreadId());
    }

    g_currentVerbProducer = previous;
}

WH_PRESERVE_ALL void
CommandingVerbProvider_OnVerbAggregationEvent_Hook(void* pThis, void* payload) {
    ActiveHookGuard hookGuard;
    RunVerbProducer(L"CommandingVerbProvider", 
                    CommandingVerbProvider_OnVerbAggregationEvent_Original,
                    pThis, payload);
}

WH_PRESERVE_ALL void
TileViewModel_OnVerbAggregationEvent_Hook(void* pThis, void* payload) {
    ActiveHookGuard hookGuard;
    RunVerbProducer(L"TileViewModel",
                    TileViewModel_OnVerbAggregationEvent_Original,
                    pThis, payload);
}

WH_PRESERVE_ALL void
AllAppsExpandingGroupViewModel_OnVerbAggregationEvent_Hook(
    void* pThis, void* payload) {
    ActiveHookGuard hookGuard;
    RunVerbProducer(L"AllAppsExpandingGroupViewModel",
                    AllAppsExpandingGroupViewModel_OnVerbAggregationEvent_Original,
                    pThis, payload);
}

WH_PRESERVE_ALL void
TileGroupViewModel_OnVerbAggregationEvent_Hook(void* pThis, void* payload) {
    ActiveHookGuard hookGuard;
    RunVerbProducer(L"TileGroupViewModel",
                    TileGroupViewModel_OnVerbAggregationEvent_Original,
                    pThis, payload);
}

WH_PRESERVE_ALL void
TileFolderRegionViewModel_OnVerbAggregationEvent_Hook(
    void* pThis, void* payload) {
    ActiveHookGuard hookGuard;
    RunVerbProducer(L"TileFolderRegionViewModel",
                    TileFolderRegionViewModel_OnVerbAggregationEvent_Original,
                    pThis, payload);
}

WH_PRESERVE_ALL void
PlacesUtmViewModel_OnVerbAggregationEvent_Hook(void* pThis, void* payload) {
    ActiveHookGuard hookGuard;
    RunVerbProducer(L"PlacesUtmViewModel",
                    PlacesUtmViewModel_OnVerbAggregationEvent_Original,
                    pThis, payload);
}

WH_PRESERVE_ALL void*
CreateVerbDelegateCommand_Hook(void* executeDelegate, int commandId,
                               void* resourceLoader) {
    ActiveHookGuard hookGuard;
    const auto n =
        g_createVerbCalls.fetch_add(1, std::memory_order_relaxed) + 1;

    const bool logThis =
        ShouldLogVerb(commandId) ||
        (g_traceVerbPipeline.load(std::memory_order_relaxed) && n <= 200);
    if (logThis) {
        Wh_Log(L"[start-verb] CreateVerbDelegateCommand ENTER call=%lu command=0x%X (%s) producer=%s providerDepth=%d contextMenuDepth=%d tid=%lu",
               n, commandId, VerbCommandName(commandId), g_currentVerbProducer,
               g_providerAggregationDepth, g_contextMenuDepth,
               GetCurrentThreadId());
    }

    void* result = CreateVerbDelegateCommand_Original(
        executeDelegate, commandId, resourceLoader);

    if (logThis) {
        Wh_Log(L"[start-verb] CreateVerbDelegateCommand EXIT call=%lu command=0x%X (%s) result=%p",
               n, commandId, VerbCommandName(commandId), result);
    }

    return result;
}

WH_PRESERVE_ALL const void*
LookupVerbMetadata_Hook(int commandId, unsigned int* index) {
    ActiveHookGuard hookGuard;
    const auto n =
        g_lookupMetadataCalls.fetch_add(1, std::memory_order_relaxed) + 1;

    const void* result = LookupVerbMetadata_Original(commandId, index);

    const bool logThis =
        ShouldLogVerb(commandId) ||
        (g_traceVerbPipeline.load(std::memory_order_relaxed) && n <= 300);
    if (logThis) {
        Wh_Log(L"[start-verb] LookupVerbMetadata call=%lu command=0x%X (%s) result=%p index=%u producer=%s providerDepth=%d contextMenuDepth=%d",
               n, commandId, VerbCommandName(commandId), result,
               index ? *index : 0xFFFFFFFFu, g_currentVerbProducer,
               g_providerAggregationDepth, g_contextMenuDepth);
    }

    return result;
}


WH_PRESERVE_ALL const void*
LookupVerbMetadataByName_Hook(const wchar_t* canonicalName,
                              unsigned int* index) {
    ActiveHookGuard hookGuard;
    const auto n =
        g_lookupMetadataByNameCalls.fetch_add(
            1, std::memory_order_relaxed) + 1;

    const void* result =
        LookupVerbMetadataByName_Original(canonicalName, index);

    if (g_traceVerbPipeline.load(std::memory_order_relaxed) && n <= 300) {
        Wh_Log(L"[start-canonical] LookupVerbMetadata(name) call=%lu name=\"%s\" result=%p index=%u producer=%s tid=%lu",
               n,
               canonicalName ? canonicalName : L"<null>",
               result,
               index ? *index : 0xFFFFFFFFu,
               g_currentVerbProducer,
               GetCurrentThreadId());
    }

    if (canonicalName &&
        _wcsicmp(canonicalName, L"OpenNewWindow") == 0) {
        // The shell is supplying "OpenNewWindow", while this restored StartUI
        // binary contains metadata for "TabletMode_OpenNewWindow". Probe that
        // entry directly. The lookup is read-only; mapping is separately
        // controlled by a setting.
        unsigned int tabletIndex = 0xFFFFFFFFu;
        const void* tabletResult =
            LookupVerbMetadataByName_Original(
                L"TabletMode_OpenNewWindow", &tabletIndex);

        Wh_Log(L"[start-canonical] OpenNewWindow tablet candidate: normal=%p tablet=%p tabletIndex=%u mapEnabled=%d producer=%s",
               result, tabletResult, tabletIndex,
               g_mapOpenNewWindowToTabletMode.load(
                   std::memory_order_relaxed) ? 1 : 0,
               g_currentVerbProducer);

        // With the system-wide Tablet Mode signal published, StartUI adds
        // its own TabletMode_OpenNewWindow verb; mapping this one as well
        // showed "Open new window" twice. The mapping only stands in for the
        // native verb when the signal is not published.
        if (!result && tabletResult &&
            g_mapOpenNewWindowToTabletMode.load(
                std::memory_order_relaxed) &&
            !g_tabletSignalPublished.load(std::memory_order_relaxed)) {
            if (index) {
                *index = tabletIndex;
            }

            Wh_Log(L"[start-canonical] *** MAPPING OpenNewWindow -> TabletMode_OpenNewWindow metadata=%p index=%u ***",
                   tabletResult, tabletIndex);
            return tabletResult;
        }
    }

    if (canonicalName &&
        _wcsicmp(canonicalName, L"Open") == 0 &&
        !result &&
        g_forceStartPropertiesTabletMode.load(std::memory_order_relaxed) &&
        g_mapOpenVerbFallbackToTabletMode.load(std::memory_order_relaxed) &&
        g_currentVerbProducer &&
        wcscmp(g_currentVerbProducer, L"CommandingVerbProvider") == 0) {
        unsigned int tabletIndex = 0xFFFFFFFFu;
        const void* tabletResult =
            LookupVerbMetadataByName_Original(
                L"TabletMode_OpenNewWindow", &tabletIndex);

        Wh_Log(L"[start-canonical] Open fallback candidate: normal=%p tablet=%p tabletIndex=%u fallbackEnabled=1 producer=%s",
               result, tabletResult, tabletIndex, g_currentVerbProducer);

        if (tabletResult) {
            if (index) {
                *index = tabletIndex;
            }

            Wh_Log(L"[start-canonical] *** MAPPING Open -> TabletMode_OpenNewWindow metadata=%p index=%u ***",
                   tabletResult, tabletIndex);
            return tabletResult;
        }
    }

    if (canonicalName &&
        _wcsicmp(canonicalName, L"TabletMode_OpenNewWindow") == 0) {
        Wh_Log(L"[start-canonical] *** TabletMode_OpenNewWindow reached StartUI metadata lookup: result=%p index=%u producer=%s ***",
               result,
               index ? *index : 0xFFFFFFFFu,
               g_currentVerbProducer);
    }

    return result;
}


WH_PRESERVE_ALL void*
VerbAggregationEventPayload_GetVerbCommand_Hook(void* pThis, int commandId) {
    ActiveHookGuard hookGuard;
    void* result =
        VerbAggregationEventPayload_GetVerbCommand_Original(pThis, commandId);

    const auto n =
        g_payloadGetCommandCalls.fetch_add(1, std::memory_order_relaxed) + 1;

    if (g_traceVerbPipeline.load(std::memory_order_relaxed) &&
        (commandId == kTabletModeOpenNewWindowCommandId || n <= 200)) {
        Wh_Log(L"[start-payload] GetVerbCommand call=%lu payload=%p command=0x%X (%s) result=%p producer=%s tid=%lu",
               n, pThis, commandId, VerbCommandName(commandId), result,
               g_currentVerbProducer, GetCurrentThreadId());
    }

    return result;
}

WH_PRESERVE_ALL void*
VerbAggregationEventPayload_GetVerbCommands_Hook(void* pThis) {
    ActiveHookGuard hookGuard;
    void* result =
        VerbAggregationEventPayload_GetVerbCommands_Original(pThis);

    const auto n =
        g_payloadGetCommandsCalls.fetch_add(1, std::memory_order_relaxed) + 1;

    if (g_traceVerbPipeline.load(std::memory_order_relaxed) && n <= 120) {
        Wh_Log(L"[start-payload] get_VerbCommands call=%lu payload=%p vector=%p producer=%s providerDepth=%d contextMenuDepth=%d tid=%lu",
               n, pThis, result, g_currentVerbProducer,
               g_providerAggregationDepth, g_contextMenuDepth,
               GetCurrentThreadId());
    }

    return result;
}

WH_PRESERVE_ALL int
VerbDelegateCommand_GetVerbType_Hook(void* pThis) {
    ActiveHookGuard hookGuard;
    const int commandId = VerbDelegateCommand_GetVerbType_Original(pThis);

    const auto n =
        g_getVerbTypeCalls.fetch_add(1, std::memory_order_relaxed) + 1;

    if (g_traceVerbPipeline.load(std::memory_order_relaxed) &&
        (commandId == kTabletModeOpenNewWindowCommandId || n <= 250)) {
        Wh_Log(L"[start-payload] VerbDelegateCommand::VerbType call=%lu commandObj=%p command=0x%X (%s) producer=%s tid=%lu",
               n, pThis, commandId, VerbCommandName(commandId),
               g_currentVerbProducer, GetCurrentThreadId());
    }

    return commandId;
}

WH_PRESERVE_ALL void*
VerbDelegateCommandPayload_Ctor1_Hook(void* pThis, void* command) {
    ActiveHookGuard hookGuard;
    void* result = VerbDelegateCommandPayload_Ctor1_Original(pThis, command);

    int commandId = -1;
    if (command && VerbDelegateCommand_GetVerbType_Original) {
        commandId = VerbDelegateCommand_GetVerbType_Original(command);
    }

    const auto n =
        g_payloadCtorCalls.fetch_add(1, std::memory_order_relaxed) + 1;

    if (g_traceVerbPipeline.load(std::memory_order_relaxed) &&
        (commandId == kTabletModeOpenNewWindowCommandId || n <= 200)) {
        Wh_Log(L"[start-payload] VerbDelegateCommandPayload ctor(1) call=%lu payloadObj=%p commandObj=%p command=0x%X (%s) producer=%s tid=%lu",
               n, pThis, command, commandId, VerbCommandName(commandId),
               g_currentVerbProducer, GetCurrentThreadId());
    }

    return result;
}

WH_PRESERVE_ALL void*
VerbDelegateCommandPayload_Ctor2_Hook(void* pThis, void* command, int flags) {
    ActiveHookGuard hookGuard;
    void* result =
        VerbDelegateCommandPayload_Ctor2_Original(pThis, command, flags);

    int commandId = -1;
    if (command && VerbDelegateCommand_GetVerbType_Original) {
        commandId = VerbDelegateCommand_GetVerbType_Original(command);
    }

    const auto n =
        g_payloadCtorCalls.fetch_add(1, std::memory_order_relaxed) + 1;

    if (g_traceVerbPipeline.load(std::memory_order_relaxed) &&
        (commandId == kTabletModeOpenNewWindowCommandId || n <= 200)) {
        Wh_Log(L"[start-payload] VerbDelegateCommandPayload ctor(2) call=%lu payloadObj=%p commandObj=%p flags=0x%X command=0x%X (%s) producer=%s tid=%lu",
               n, pThis, command, flags, commandId, VerbCommandName(commandId),
               g_currentVerbProducer, GetCurrentThreadId());
    }

    return result;
}



void* FindExactSymbolAddress(HMODULE module, PCWSTR decoratedName) {
    WH_FIND_SYMBOL_OPTIONS options{};
    options.optionsSize = sizeof(options);
    options.noUndecoratedSymbols = TRUE;

    WH_FIND_SYMBOL symbol{};
    HANDLE search = Wh_FindFirstSymbol(module, &options, &symbol);
    if (!search) {
        return nullptr;
    }

    void* result = nullptr;
    do {
        PCWSTR decorated = symbol.symbolDecorated;
        if (!decorated || !*decorated) decorated = symbol.symbol;
        if (decorated && wcscmp(decorated, decoratedName) == 0) {
            result = symbol.address;
            break;
        }
    } while (Wh_FindNextSymbol(search, &symbol));

    Wh_FindCloseSymbol(search);
    return result;
}

PCWSTR PathBaseName(PCWSTR path) {
    if (!path) return L"";
    PCWSTR slash = wcsrchr(path, L'\\');
    PCWSTR slash2 = wcsrchr(path, L'/');
    if (!slash || (slash2 && slash2 > slash)) slash = slash2;
    return slash ? slash + 1 : path;
}

bool GetTileDesktopAppExeName(void* tileData, std::wstring* value) {
    value->clear();

    if (!TileData_GetDesktopAppExeName_Abi ||
        !WindowsGetStringRawBuffer_Dynamic ||
        !WindowsDeleteString_Dynamic) {
        return false;
    }

    void* hstring = nullptr;
    HRESULT hr = TileData_GetDesktopAppExeName_Abi(tileData, &hstring);
    if (FAILED(hr) || !hstring) {
        return false;
    }

    UINT32 length = 0;
    PCWSTR raw = WindowsGetStringRawBuffer_Dynamic(hstring, &length);
    if (raw && length) {
        value->assign(raw, length);
    }

    WindowsDeleteString_Dynamic(hstring);
    return !value->empty();
}

struct ExistingDesktopWindowSearch {
    PCWSTR exeName;
    HWND hwnd;
    DWORD pid;
};

BOOL CALLBACK FindExistingDesktopWindowProc(HWND hwnd, LPARAM lParam) {
    auto* search =
        reinterpret_cast<ExistingDesktopWindowSearch*>(lParam);

    if (!IsWindowVisible(hwnd) || GetAncestor(hwnd, GA_ROOT) != hwnd) {
        return TRUE;
    }

    LONG_PTR exStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    if (exStyle & WS_EX_TOOLWINDOW) {
        return TRUE;
    }

    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (!pid || pid == GetCurrentProcessId()) {
        return TRUE;
    }

    HANDLE process =
        OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process) {
        return TRUE;
    }

    wchar_t imagePath[32768] = {};
    DWORD imagePathLength = ARRAYSIZE(imagePath);
    bool match = false;
    if (QueryFullProcessImageNameW(
            process, 0, imagePath, &imagePathLength)) {
        PCWSTR actualExe = PathBaseName(imagePath);
        PCWSTR requestedExe = PathBaseName(search->exeName);
        match = _wcsicmp(actualExe, requestedExe) == 0;
    }

    CloseHandle(process);

    if (!match) {
        return TRUE;
    }

    // Avoid selecting owned popup windows when an application's main
    // top-level window is also available.
    if (GetWindow(hwnd, GW_OWNER) != nullptr &&
        !(exStyle & WS_EX_APPWINDOW)) {
        return TRUE;
    }

    search->hwnd = hwnd;
    search->pid = pid;
    return FALSE;
}

bool FocusExistingDesktopAppWindow(
    PCWSTR exeName, HWND* focusedWindow, DWORD* focusedPid) {
    *focusedWindow = nullptr;
    *focusedPid = 0;

    ExistingDesktopWindowSearch search{
        exeName,
        nullptr,
        0,
    };

    EnumWindows(FindExistingDesktopWindowProc,
                reinterpret_cast<LPARAM>(&search));
    if (!search.hwnd) {
        return false;
    }

    if (IsIconic(search.hwnd)) {
        ShowWindowAsync(search.hwnd, SW_RESTORE);
    }

    BringWindowToTop(search.hwnd);
    SetForegroundWindow(search.hwnd);

    *focusedWindow = search.hwnd;
    *focusedPid = search.pid;
    return true;
}

void __cdecl TileViewModel_OnActivated_Hook(void* pThis, void* parameter) {
    ActiveHookGuard hookGuard;
    const auto n =
        g_tileOnActivatedCalls.fetch_add(1, std::memory_order_relaxed) + 1;

    if (g_traceTileActivation.load(std::memory_order_relaxed)) {
        Wh_Log(L"[start-activate] TileViewModel::OnActivated ENTER call=%lu this=%p parameter=%p tablet=%d tid=%lu",
               n, pThis, parameter,
               g_forceStartPropertiesTabletMode.load() ? 1 : 0,
               GetCurrentThreadId());
    }

    TileViewModel_OnActivated_Original(pThis, parameter);

    if (g_traceTileActivation.load(std::memory_order_relaxed)) {
        Wh_Log(L"[start-activate] TileViewModel::OnActivated EXIT call=%lu tid=%lu",
               n, GetCurrentThreadId());
    }
}

void __cdecl TileData_Activate_Hook(void* pThis, int activationState,
                                    int invocationSurface, void* coreWindow) {
    ActiveHookGuard hookGuard;
    const auto n =
        g_tileDataActivateCalls.fetch_add(1, std::memory_order_relaxed) + 1;

    int appState = -1;
    if (TileData_GetAppState_Original) {
        appState = TileData_GetAppState_Original(pThis);
    }

    int invocationSurfaceToUse = invocationSurface;
    const bool forceWin10Surface =
        g_forceWin10InvocationSurface.load(std::memory_order_relaxed) &&
        g_forceStartPropertiesTabletMode.load(std::memory_order_relaxed) &&
        activationState == 0 && invocationSurface == 1;

    if (forceWin10Surface) {
        invocationSurfaceToUse = 0;
    }

    if (g_traceTileActivation.load(std::memory_order_relaxed)) {
        Wh_Log(L"[start-activate] TileData::Activate ENTER call=%lu this=%p activationState=%d invocationSurface=%d useSurface=%d appState=%d coreWindow=%p tablet=%d forceWin10Surface=%d focusExisting=%d tid=%lu",
               n, pThis, activationState, invocationSurface,
               invocationSurfaceToUse, appState, coreWindow,
               g_forceStartPropertiesTabletMode.load() ? 1 : 0,
               forceWin10Surface ? 1 : 0,
               g_focusExistingDesktopAppOnTileClick.load() ? 1 : 0,
               GetCurrentThreadId());
    }

    if (forceWin10Surface) {
        Wh_Log(L"[start-activate] forcing InvocationSurface2 1 -> 0 to match genuine Windows 10 StartUI normal tile activation");
    }

    // Keep the older window-enumeration experiment separate. The explicit
    // "Open in new window" context-menu verb is a different execution path.
    if (g_focusExistingDesktopAppOnTileClick.load(
            std::memory_order_relaxed) &&
        g_forceStartPropertiesTabletMode.load(
            std::memory_order_relaxed) &&
        activationState == 0 && invocationSurfaceToUse == 0) {
        const auto focusAttempt =
            g_focusAttempts.fetch_add(
                1, std::memory_order_relaxed) + 1;

        std::wstring desktopExe;
        if (GetTileDesktopAppExeName(pThis, &desktopExe)) {
            HWND existingWindow = nullptr;
            DWORD existingPid = 0;
            const bool found = FocusExistingDesktopAppWindow(
                desktopExe.c_str(), &existingWindow, &existingPid);

            Wh_Log(L"[start-focus] attempt=%lu exe=\"%s\" existing=%d hwnd=%p pid=%lu",
                   focusAttempt, desktopExe.c_str(), found ? 1 : 0,
                   existingWindow, existingPid);

            if (found) {
                Wh_Log(L"[start-focus] suppressing normal tile launch; focused existing desktop window");
                return;
            }
        } else {
            Wh_Log(L"[start-focus] attempt=%lu no DesktopAppExeName; using original activation",
                   focusAttempt);
        }
    }

    TileData_Activate_Original(
        pThis, activationState, invocationSurfaceToUse, coreWindow);

    int appStateAfter = -1;
    if (TileData_GetAppState_Original) {
        appStateAfter = TileData_GetAppState_Original(pThis);
    }

    if (g_traceTileActivation.load(std::memory_order_relaxed)) {
        Wh_Log(L"[start-activate] TileData::Activate EXIT call=%lu appStateAfter=%d tid=%lu",
               n, appStateAfter, GetCurrentThreadId());
    }
}

WH_PRESERVE_ALL int TileData_GetAppState_Hook(void* pThis) {
    ActiveHookGuard hookGuard;
    const int result = TileData_GetAppState_Original(pThis);
    const auto n =
        g_tileAppStateCalls.fetch_add(1, std::memory_order_relaxed) + 1;

    if (g_traceTileActivation.load(std::memory_order_relaxed) && n <= 120) {
        Wh_Log(L"[start-activate] TileData::AppState call=%lu this=%p result=%d tid=%lu",
               n, pThis, result, GetCurrentThreadId());
    }

    return result;
}

WH_PRESERVE_ALL void* VerbDelegateCommand_GetIconGlyph_Hook(void* pThis) {
    ActiveHookGuard hookGuard;
    void* result = VerbDelegateCommand_GetIconGlyph_Original(pThis);
    const auto n =
        g_iconGlyphGetCalls.fetch_add(1, std::memory_order_relaxed) + 1;

    int commandId = -1;
    if (VerbDelegateCommand_GetVerbType_Original) {
        commandId = VerbDelegateCommand_GetVerbType_Original(pThis);
    }

    if (g_traceTileActivation.load(std::memory_order_relaxed) &&
        (commandId == kTabletModeOpenNewWindowCommandId || n <= 80)) {
        Wh_Log(L"[start-icon] VerbDelegateCommand::IconGlyph GET call=%lu commandObj=%p command=0x%X (%s) glyph=%p tid=%lu",
               n, pThis, commandId, VerbCommandName(commandId), result,
               GetCurrentThreadId());
    }

    return result;
}

WH_PRESERVE_ALL void VerbDelegateCommand_SetIconGlyph_Hook(
    void* pThis, void* glyph) {
    ActiveHookGuard hookGuard;
    const auto n =
        g_iconGlyphSetCalls.fetch_add(1, std::memory_order_relaxed) + 1;

    int commandId = -1;
    if (VerbDelegateCommand_GetVerbType_Original) {
        commandId = VerbDelegateCommand_GetVerbType_Original(pThis);
    }

    void* replacementGlyph = nullptr;
    void* glyphToUse = glyph;

    if (commandId == kTabletModeOpenNewWindowCommandId &&
        g_restoreTabletOpenNewWindowIcon.load(std::memory_order_relaxed) &&
        WindowsCreateString_Dynamic) {
        static const wchar_t kWin10OpenNewWindowGlyph[] = {0xE8A7, 0};

        if (SUCCEEDED(WindowsCreateString_Dynamic(
                kWin10OpenNewWindowGlyph, 1, &replacementGlyph)) &&
            replacementGlyph) {
            glyphToUse = replacementGlyph;
            Wh_Log(L"[start-icon] restoring genuine Win10 TabletMode_OpenNewWindow glyph U+E8A7");
        }
    }

    if (g_traceTileActivation.load(std::memory_order_relaxed) &&
        (commandId == kTabletModeOpenNewWindowCommandId || n <= 80)) {
        Wh_Log(L"[start-icon] VerbDelegateCommand::IconGlyph SET call=%lu commandObj=%p command=0x%X (%s) glyph=%p useGlyph=%p tid=%lu",
               n, pThis, commandId, VerbCommandName(commandId), glyph,
               glyphToUse, GetCurrentThreadId());
    }

    VerbDelegateCommand_SetIconGlyph_Original(pThis, glyphToUse);

    if (replacementGlyph && WindowsDeleteString_Dynamic) {
        WindowsDeleteString_Dynamic(replacementGlyph);
    }
}


WH_PRESERVE_ALL bool
PerFrameData_ProvideStartWindowId_Hook(void* pThis) {
    ActiveHookGuard hookGuard;
    const bool real = PerFrameData_ProvideStartWindowId_Original(pThis);
    const bool force =
        g_forceProvideStartWindowIdOnTileActivation.load(
            std::memory_order_relaxed) &&
        g_forceStartPropertiesTabletMode.load(std::memory_order_relaxed);
    const bool result = force ? true : real;

    const auto n =
        g_perFrameDataProvideWindowIdCalls.fetch_add(
            1, std::memory_order_relaxed) + 1;
    if (g_traceTileActivation.load(std::memory_order_relaxed) && n <= 120) {
        Wh_Log(L"[start-frame] PerFrameData::ProvideStartWindowIdOnTileActivation call=%lu real=%d returned=%d force=%d tid=%lu",
               n, real ? 1 : 0, result ? 1 : 0, force ? 1 : 0,
               GetCurrentThreadId());
    }

    return result;
}


bool __cdecl DirectLaunchTryActivate_Hook(void* pThis, const void* zstringView) {
    ActiveHookGuard hookGuard;
    const auto n =
        g_directLaunchCalls.fetch_add(1, std::memory_order_relaxed) + 1;

    const bool suppress =
        g_disableDirectLaunchForWin32Tiles.load(std::memory_order_relaxed) &&
        g_forceStartPropertiesTabletMode.load(std::memory_order_relaxed);

    if (suppress) {
        Wh_Log(L"[start-directlaunch] call=%lu suppressing StartTileData DirectLaunchHelper::TryActivateUsingDirectLaunch this=%p view=%p -> false",
               n, pThis, zstringView);
        return false;
    }

    const bool result =
        DirectLaunchTryActivate_Original
            ? DirectLaunchTryActivate_Original(pThis, zstringView)
            : false;

    Wh_Log(L"[start-directlaunch] call=%lu passthrough this=%p view=%p -> %d",
           n, pThis, zstringView, result ? 1 : 0);
    return result;
}

bool IsKnownStartTileDataBuild(HMODULE module) {
    if (!module) return false;

    auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(module);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0 ||
        dos->e_lfanew > 0x100000) {
        return false;
    }

    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(
        reinterpret_cast<unsigned char*>(module) + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) return false;

    const DWORD timestamp = nt->FileHeader.TimeDateStamp;
    const DWORD size = nt->OptionalHeader.SizeOfImage;

    Wh_Log(L"[start-directlaunch] StartTileData.dll=%p timestamp/hash=0x%08X size=0x%08X",
           module, timestamp, size);

    // Exact Windows 11 25H2 reference binary supplied for this experiment.
    if (timestamp == 0xB0A6CD40 && size == 0x0055A000) {
        return true;
    }

    Wh_Log(L"[start-directlaunch] unsupported StartTileData.dll build; not installing direct-launch suppression hook");
    return false;
}

struct ExactHook {
    PCWSTR decoratedName;
    void* hook;
    void** original;
    PCWSTR shortName;
    bool installed;
};

size_t InstallExactHooks(HMODULE module, ExactHook* hooks, size_t hookCount) {
    WH_FIND_SYMBOL_OPTIONS options{};
    options.optionsSize = sizeof(options);
    options.noUndecoratedSymbols = TRUE;

    WH_FIND_SYMBOL symbol{};
    HANDLE search = Wh_FindFirstSymbol(module, &options, &symbol);
    if (!search) {
        Wh_Log(L"[start-tablet] couldn't enumerate symbols for module=%p", module);
        return 0;
    }

    size_t installed = 0;

    do {
        PCWSTR decorated = symbol.symbolDecorated;
        if (!decorated || !*decorated) decorated = symbol.symbol;
        if (!decorated || !*decorated) continue;

        for (size_t i = 0; i < hookCount; ++i) {
            auto& item = hooks[i];
            if (item.installed ||
                wcscmp(decorated, item.decoratedName) != 0) {
                continue;
            }

            if (!item.hook) {
                // An entry without a hook only records the address.
                *item.original = symbol.address;
                item.installed = true;
                ++installed;
                Wh_Log(L"[start-tablet] found %s at %p", item.shortName,
                       symbol.address);
            } else if (Wh_SetFunctionHook(symbol.address, item.hook, item.original)) {
                item.installed = true;
                ++installed;
                Wh_Log(L"[start-tablet] queued %s at %p",
                       item.shortName, symbol.address);
            } else {
                Wh_Log(L"[start-tablet] hook failed for %s at %p",
                       item.shortName, symbol.address);
            }
            break;
        }
    } while (Wh_FindNextSymbol(search, &symbol));

    Wh_FindCloseSymbol(search);
    return installed;
}


bool InstallStartTileDataHooks(HMODULE startTileData) {
    if (!IsKnownStartTileDataBuild(startTileData)) {
        return false;
    }

    ExactHook hooks[] = {
        {
            L"?TryActivateUsingDirectLaunch@DirectLaunchHelper@@QEAA_NV?$basic_zstring_view@G@wil@@@Z",
            reinterpret_cast<void*>(&DirectLaunchTryActivate_Hook),
            reinterpret_cast<void**>(&DirectLaunchTryActivate_Original),
            L"DirectLaunchHelper::TryActivateUsingDirectLaunch",
            false,
        },
    };

    const size_t installed =
        InstallExactHooks(startTileData, hooks, ARRAYSIZE(hooks));

    if (installed != ARRAYSIZE(hooks)) {
        Wh_Log(L"[start-directlaunch] queued %I64u/%I64u StartTileData hooks; expected exact match",
               static_cast<unsigned long long>(installed),
               static_cast<unsigned long long>(ARRAYSIZE(hooks)));
        return false;
    }

    if (!Wh_ApplyHookOperations()) {
        Wh_Log(L"[start-directlaunch] Wh_ApplyHookOperations failed");
        return false;
    }

    Wh_Log(L"[start-directlaunch] installed DirectLaunch suppression hook; enabled=%d",
           g_disableDirectLaunchForWin32Tiles.load() ? 1 : 0);
    return true;
}

bool InstallHooks(HMODULE startUi) {
    TileData_GetDesktopAppExeName_Abi =
        reinterpret_cast<TileDataGetStringAbi_t>(
            FindExactSymbolAddress(
                startUi,
                L"?__abi_StartUI_ITileDataAppIdentity____abi_get_DesktopAppExeName@?QITileDataAppIdentity@StartUI@@TileData@2@UE$AAAJPEAPE$AAVString@Platform@@@Z"));

    HMODULE combase = GetModuleHandleW(L"combase.dll");
    if (!combase) {
        combase = LoadLibraryExW(L"combase.dll", nullptr,
                                 LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (combase) {
            if (g_loadedCombaseModule) {
                FreeLibrary(g_loadedCombaseModule);
            }
            g_loadedCombaseModule = combase;
        }
    }
    if (combase) {
        WindowsGetStringRawBuffer_Dynamic =
            reinterpret_cast<WindowsGetStringRawBuffer_t>(
                GetProcAddress(combase, "WindowsGetStringRawBuffer"));
        WindowsCreateString_Dynamic =
            reinterpret_cast<WindowsCreateString_t>(
                GetProcAddress(combase, "WindowsCreateString"));
        WindowsDeleteString_Dynamic =
            reinterpret_cast<WindowsDeleteString_t>(
                GetProcAddress(combase, "WindowsDeleteString"));
    }

    Wh_Log(L"[start-focus] DesktopAppExeName getter=%p WindowsGetStringRawBuffer=%p WindowsCreateString=%p WindowsDeleteString=%p",
           reinterpret_cast<void*>(TileData_GetDesktopAppExeName_Abi),
           reinterpret_cast<void*>(WindowsGetStringRawBuffer_Dynamic),
           reinterpret_cast<void*>(WindowsCreateString_Dynamic),
           reinterpret_cast<void*>(WindowsDeleteString_Dynamic));

    ExactHook hooks[] = {
        {
            L"?get@?QIsTabletMode@__IStartPropertiesPublicNonVirtuals@StartUI@@1StartProperties@3@UE$AAA_NXZ",
            reinterpret_cast<void*>(&StartProperties_IsTabletMode_Hook),
            reinterpret_cast<void**>(&StartProperties_IsTabletMode_Original),
            L"StartProperties::IsTabletMode",
            false,
        },
        {
            L"?get@?QIsFullScreen@__IStartPropertiesPublicNonVirtuals@StartUI@@1StartProperties@3@UE$AAA_NXZ",
            reinterpret_cast<void*>(&StartProperties_IsFullScreen_Hook),
            reinterpret_cast<void**>(&StartProperties_IsFullScreen_Original),
            L"StartProperties::IsFullScreen",
            false,
        },
        {
            L"?get@?QIsFullScreenOrTabletMode@__IStartPropertiesPublicNonVirtuals@StartUI@@1StartProperties@3@UE$AAA_NXZ",
            reinterpret_cast<void*>(
                &StartProperties_IsFullScreenOrTabletMode_Hook),
            reinterpret_cast<void**>(
                &StartProperties_IsFullScreenOrTabletMode_Original),
            L"StartProperties::IsFullScreenOrTabletMode",
            false,
        },
        {
            L"?set@?QIsTabletMode@__IStartPropertiesPublicNonVirtuals@StartUI@@1StartProperties@3@UE$AAAX_N@Z",
            reinterpret_cast<void*>(&StartProperties_SetIsTabletMode_Hook),
            reinterpret_cast<void**>(&StartProperties_SetIsTabletMode_Original),
            L"StartProperties::set_IsTabletMode",
            false,
        },
        {
            L"?get@IsTabletMode@IShellModeChangedEventArgs@StartUI@Shell@Internal@Windows@@UE$AAA_NXZ",
            reinterpret_cast<void*>(&ShellModeChangedEventArgs_IsTabletMode_Hook),
            reinterpret_cast<void**>(
                &ShellModeChangedEventArgs_IsTabletMode_Original),
            L"ShellModeChangedEventArgs::IsTabletMode",
            false,
        },
        {
            L"??1StartProperties@StartUI@@AE$AAA@XZ",
            reinterpret_cast<void*>(&StartProperties_Dtor_Hook),
            reinterpret_cast<void**>(&StartProperties_Dtor_Original),
            L"StartProperties::~StartProperties",
            false,
        },
        {
            L"?set@?QTileGridHeight@__IFrameMetricsPublicNonVirtuals@StartUI@@1FrameMetrics@3@UE$AAAXN@Z",
            reinterpret_cast<void*>(&FrameMetrics_SetTileGridHeight_Hook),
            reinterpret_cast<void**>(&FrameMetrics_SetTileGridHeight_Original),
            L"FrameMetrics::set_TileGridHeight",
            false,
        },
        {
            L"?FireModeChangeEvents@StartProperties@StartUI@@AE$AAAXXZ",
            nullptr,
            reinterpret_cast<void**>(&StartProperties_FireModeChangeEvents),
            L"StartProperties::FireModeChangeEvents (called, not hooked)",
            false,
        },
        {
            L"?GetVerbCommand@?Q__IVerbAggregationEventPayloadPublicNonVirtuals@StartUI@@VerbAggregationEventPayload@2@UE$AAAPE$AAVVerbDelegateCommand@2@W4VerbCommandId@2@@Z",
            reinterpret_cast<void*>(
                &VerbAggregationEventPayload_GetVerbCommand_Hook),
            reinterpret_cast<void**>(
                &VerbAggregationEventPayload_GetVerbCommand_Original),
            L"VerbAggregationEventPayload::GetVerbCommand",
            false,
        },
        {
            L"?get@?QVerbCommands@__IVerbAggregationEventPayloadPublicNonVirtuals@StartUI@@1VerbAggregationEventPayload@3@UE$AAAPE$AAU?$IVector@PE$AAUVerbDelegateCommandPayload@StartUI@@@Collections@Foundation@Windows@@XZ",
            reinterpret_cast<void*>(
                &VerbAggregationEventPayload_GetVerbCommands_Hook),
            reinterpret_cast<void**>(
                &VerbAggregationEventPayload_GetVerbCommands_Original),
            L"VerbAggregationEventPayload::get_VerbCommands",
            false,
        },
        {
            L"?get@?QVerbType@__IVerbDelegateCommandPublicNonVirtuals@StartUI@@1VerbDelegateCommand@3@UE$AAA?AW4VerbCommandId@3@XZ",
            reinterpret_cast<void*>(
                &VerbDelegateCommand_GetVerbType_Hook),
            reinterpret_cast<void**>(
                &VerbDelegateCommand_GetVerbType_Original),
            L"VerbDelegateCommand::get_VerbType",
            false,
        },
        {
            L"??0VerbDelegateCommandPayload@StartUI@@QE$AAA@PE$AAVVerbDelegateCommand@1@@Z",
            reinterpret_cast<void*>(
                &VerbDelegateCommandPayload_Ctor1_Hook),
            reinterpret_cast<void**>(
                &VerbDelegateCommandPayload_Ctor1_Original),
            L"VerbDelegateCommandPayload::ctor(command)",
            false,
        },
        {
            L"??0VerbDelegateCommandPayload@StartUI@@QE$AAA@PE$AAVVerbDelegateCommand@1@W4VerbDelegateFlags@1@@Z",
            reinterpret_cast<void*>(
                &VerbDelegateCommandPayload_Ctor2_Hook),
            reinterpret_cast<void**>(
                &VerbDelegateCommandPayload_Ctor2_Original),
            L"VerbDelegateCommandPayload::ctor(command,flags)",
            false,
        },
        {
            L"?OnActivated@TileViewModel@StartUI@@AE$AAAXPE$AAVObject@Platform@@@Z",
            reinterpret_cast<void*>(&TileViewModel_OnActivated_Hook),
            reinterpret_cast<void**>(&TileViewModel_OnActivated_Original),
            L"TileViewModel::OnActivated",
            false,
        },
        {
            L"?Activate@?QITileActivatable@StartUI@@TileData@2@UE$AAAXW4ActivationState2@2@W4InvocationSurface2@2@PE$AAVCoreWindow@Core@UI@Windows@@@Z",
            reinterpret_cast<void*>(&TileData_Activate_Hook),
            reinterpret_cast<void**>(&TileData_Activate_Original),
            L"TileData::Activate",
            false,
        },
        {
            L"?get@?QITileDataAppData@StartUI@@AppState@TileData@2@UE$AAA?AW4TileAppState2@2@XZ",
            reinterpret_cast<void*>(&TileData_GetAppState_Hook),
            reinterpret_cast<void**>(&TileData_GetAppState_Original),
            L"TileData::get_AppState",
            false,
        },
        {
            L"?get@?QIconGlyph@__IVerbDelegateCommandPublicNonVirtuals@StartUI@@1VerbDelegateCommand@3@UE$AAAPE$AAVString@Platform@@XZ",
            reinterpret_cast<void*>(&VerbDelegateCommand_GetIconGlyph_Hook),
            reinterpret_cast<void**>(&VerbDelegateCommand_GetIconGlyph_Original),
            L"VerbDelegateCommand::get_IconGlyph",
            false,
        },
        {
            L"?set@?QIconGlyph@__IVerbDelegateCommandPublicNonVirtuals@StartUI@@1VerbDelegateCommand@3@UE$AAAXPE$AAVString@Platform@@@Z",
            reinterpret_cast<void*>(&VerbDelegateCommand_SetIconGlyph_Hook),
            reinterpret_cast<void**>(&VerbDelegateCommand_SetIconGlyph_Original),
            L"VerbDelegateCommand::set_IconGlyph",
            false,
        },
        {
            L"?get@?QIPerFrameMetrics@StartUI@@ProvideStartWindowIdOnTileActivation@PerFrameData@2@UE$AAA_NXZ",
            reinterpret_cast<void*>(
                &PerFrameData_ProvideStartWindowId_Hook),
            reinterpret_cast<void**>(
                &PerFrameData_ProvideStartWindowId_Original),
            L"PerFrameData::ProvideStartWindowIdOnTileActivation",
            false,
        },
        {
            L"?ShowContextMenu@ContextMenuBehavior@StartUI@@AE$AAAXI@Z",
            reinterpret_cast<void*>(&ContextMenuBehavior_ShowContextMenu_Hook),
            reinterpret_cast<void**>(
                &ContextMenuBehavior_ShowContextMenu_Original),
            L"ContextMenuBehavior::ShowContextMenu",
            false,
        },
        {
            L"?OnVerbAggregation@SystemListVerbProvider@StartUI@@AE$AAAXPE$AAUBaseEventPayload@2@@Z",
            reinterpret_cast<void*>(
                &SystemListVerbProvider_OnVerbAggregation_Hook),
            reinterpret_cast<void**>(
                &SystemListVerbProvider_OnVerbAggregation_Original),
            L"SystemListVerbProvider::OnVerbAggregation",
            false,
        },
        {
            L"?OnVerbAggregationEvent@?QICommandingVerbProvider@StartUI@@CommandingVerbProvider@2@UE$AAAXPE$AAUBaseEventPayload@2@@Z",
            reinterpret_cast<void*>(
                &CommandingVerbProvider_OnVerbAggregationEvent_Hook),
            reinterpret_cast<void**>(
                &CommandingVerbProvider_OnVerbAggregationEvent_Original),
            L"CommandingVerbProvider::OnVerbAggregationEvent",
            false,
        },
        {
            L"?OnVerbAggregationEvent@TileViewModel@StartUI@@AE$AAAXPE$AAUBaseEventPayload@2@@Z",
            reinterpret_cast<void*>(
                &TileViewModel_OnVerbAggregationEvent_Hook),
            reinterpret_cast<void**>(
                &TileViewModel_OnVerbAggregationEvent_Original),
            L"TileViewModel::OnVerbAggregationEvent",
            false,
        },
        {
            L"?OnVerbAggregationEvent@AllAppsExpandingGroupViewModel@StartUI@@AE$AAAXPE$AAUBaseEventPayload@2@@Z",
            reinterpret_cast<void*>(
                &AllAppsExpandingGroupViewModel_OnVerbAggregationEvent_Hook),
            reinterpret_cast<void**>(
                &AllAppsExpandingGroupViewModel_OnVerbAggregationEvent_Original),
            L"AllAppsExpandingGroupViewModel::OnVerbAggregationEvent",
            false,
        },
        {
            L"?_OnVerbAggregationEvent@TileGroupViewModel@StartUI@@AE$AAAXPE$AAUBaseEventPayload@2@@Z",
            reinterpret_cast<void*>(
                &TileGroupViewModel_OnVerbAggregationEvent_Hook),
            reinterpret_cast<void**>(
                &TileGroupViewModel_OnVerbAggregationEvent_Original),
            L"TileGroupViewModel::_OnVerbAggregationEvent",
            false,
        },
        {
            L"?_OnVerbAggregationEvent@TileFolderRegionViewModel@StartUI@@AE$AAAXPE$AAUBaseEventPayload@2@@Z",
            reinterpret_cast<void*>(
                &TileFolderRegionViewModel_OnVerbAggregationEvent_Hook),
            reinterpret_cast<void**>(
                &TileFolderRegionViewModel_OnVerbAggregationEvent_Original),
            L"TileFolderRegionViewModel::_OnVerbAggregationEvent",
            false,
        },
        {
            L"?OnVerbAggregationEvent@PlacesUtmViewModel@StartUI@@AE$AAAXPE$AAUBaseEventPayload@2@@Z",
            reinterpret_cast<void*>(
                &PlacesUtmViewModel_OnVerbAggregationEvent_Hook),
            reinterpret_cast<void**>(
                &PlacesUtmViewModel_OnVerbAggregationEvent_Original),
            L"PlacesUtmViewModel::OnVerbAggregationEvent",
            false,
        },
        {
            L"?CreateVerbDelegateCommand@StartUI@@YAPE$AAVVerbDelegateCommand@1@PE$AAVExecuteDelegate@1@W4VerbCommandId@1@PE$AAUIResourceLoaderInternal@SharedUtilities@@@Z",
            reinterpret_cast<void*>(&CreateVerbDelegateCommand_Hook),
            reinterpret_cast<void**>(&CreateVerbDelegateCommand_Original),
            L"CreateVerbDelegateCommand",
            false,
        },
        {
            L"?LookupVerbMetadata@StartUI@@YAPEBUVerbMetadata@1@W4VerbCommandId@1@PEAI@Z",
            reinterpret_cast<void*>(&LookupVerbMetadata_Hook),
            reinterpret_cast<void**>(&LookupVerbMetadata_Original),
            L"LookupVerbMetadata",
            false,
        },
        {
            L"?LookupVerbMetadata@StartUI@@YAPEBUVerbMetadata@1@PEB_WPEAI@Z",
            reinterpret_cast<void*>(&LookupVerbMetadataByName_Hook),
            reinterpret_cast<void**>(&LookupVerbMetadataByName_Original),
            L"LookupVerbMetadata(canonical name)",
            false,
        },
    };

    const size_t installed =
        InstallExactHooks(startUi, hooks, ARRAYSIZE(hooks));

    if (!installed) {
        Wh_Log(L"[start-tablet] no StartUI hooks were queued");
        return false;
    }

    if (!Wh_ApplyHookOperations()) {
        Wh_Log(L"[start-tablet] Wh_ApplyHookOperations failed");
        return false;
    }

    Wh_Log(L"[start-tablet] installed %I64u/%I64u hooks; forceStartTablet=%d forceShellEvent=%d traceVerb=%d mapOpenNewWindow=%d mapOpenFallback=%d restoreIcon=%d disableDirectLaunch=%d traceTileActivation=%d forceWin10Surface=%d forceStartWindowId=%d focusExistingDesktop=%d",
           static_cast<unsigned long long>(installed),
           static_cast<unsigned long long>(ARRAYSIZE(hooks)),
           g_forceStartPropertiesTabletMode.load() ? 1 : 0,
           g_forceShellModeEventTabletMode.load() ? 1 : 0,
           g_traceVerbPipeline.load() ? 1 : 0,
           g_mapOpenNewWindowToTabletMode.load() ? 1 : 0,
           g_mapOpenVerbFallbackToTabletMode.load() ? 1 : 0,
           g_restoreTabletOpenNewWindowIcon.load() ? 1 : 0,
           g_disableDirectLaunchForWin32Tiles.load() ? 1 : 0,
           g_traceTileActivation.load() ? 1 : 0,
           g_forceWin10InvocationSurface.load() ? 1 : 0,
           g_forceProvideStartWindowIdOnTileActivation.load() ? 1 : 0,
           g_focusExistingDesktopAppOnTileClick.load() ? 1 : 0);
    return true;
}

DWORD WINAPI WorkerThreadProc(void*) {
    while (!g_afterInit.load(std::memory_order_acquire)) {
        if (WaitForSingleObject(g_stopEvent, 20) != WAIT_TIMEOUT) return 0;
    }

    const ULONGLONG deadline =
        GetTickCount64() + g_waitTimeoutMs.load(std::memory_order_relaxed);

    bool startUiInstalled = false;
    bool startTileDataInstalled =
        !g_disableDirectLaunchForWin32Tiles.load(std::memory_order_relaxed);

    if (startTileDataInstalled) {
        Wh_Log(L"[start-directlaunch] direct-launch experiment disabled; StartTileData hook will not be installed");
    }

    while (!g_unloading.load(std::memory_order_relaxed)) {
        if (WaitForSingleObject(g_stopEvent, 0) != WAIT_TIMEOUT) return 0;

        if (!startUiInstalled) {
            HMODULE startUi = GetModuleHandleW(L"StartUI_.dll");
            PCWSTR moduleName = L"StartUI_.dll";
            if (!startUi) {
                startUi = GetModuleHandleW(L"StartUI.dll");
                moduleName = L"StartUI.dll";
            }

            if (startUi) {
                Wh_Log(L"[start-tablet] %s loaded at %p; resolving matching StartUI.pdb symbols",
                       moduleName, startUi);
                startUiInstalled = InstallHooks(startUi);
                if (startUiInstalled) ReattachStartFromEarlierCopy();
            }
        }

        if (!startTileDataInstalled) {
            HMODULE startTileData = GetModuleHandleW(L"StartTileData.dll");
            if (startTileData) {
                Wh_Log(L"[start-directlaunch] StartTileData.dll loaded at %p; resolving matching PDB symbol",
                       startTileData);
                startTileDataInstalled =
                    InstallStartTileDataHooks(startTileData);
            }
        }

        if (startUiInstalled && startTileDataInstalled) {
            return 0;
        }

        if (GetTickCount64() >= deadline) {
            if (!startUiInstalled) {
                Wh_Log(L"[start-tablet] timed out waiting for/installing StartUI_.dll/StartUI.dll");
            }
            if (!startTileDataInstalled) {
                Wh_Log(L"[start-directlaunch] timed out waiting for/installing StartTileData.dll");
            }
            return 0;
        }

        if (WaitForSingleObject(g_stopEvent, 50) != WAIT_TIMEOUT) return 0;
    }

    return 0;
}

}  // namespace

BOOL Wh_ModInit() {
    Wh_Log(L"Loading merged StartUI Tablet Mode restoration subsystem version %s",
           WH_MOD_VERSION);
    LoadSettings();

    g_stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!g_stopEvent) return FALSE;

    g_workerThread =
        CreateThread(nullptr, 0, WorkerThreadProc, nullptr, 0, nullptr);
    if (!g_workerThread) {
        CloseHandle(g_stopEvent);
        g_stopEvent = nullptr;
        return FALSE;
    }

    return TRUE;
}

void Wh_ModAfterInit() {
    g_afterInit.store(true, std::memory_order_release);
}

BOOL Wh_ModSettingsChanged(BOOL* bReload) {
    LoadSettings();
    if (bReload) *bReload = FALSE;

    Wh_Log(L"[start-tablet] settings changed: forceStartTablet=%d forceShellEvent=%d traceVerb=%d mapOpenNewWindow=%d mapOpenFallback=%d restoreIcon=%d disableDirectLaunch=%d traceTileActivation=%d forceWin10Surface=%d forceStartWindowId=%d focusExistingDesktop=%d verbose=%d",
           g_forceStartPropertiesTabletMode.load() ? 1 : 0,
           g_forceShellModeEventTabletMode.load() ? 1 : 0,
           g_traceVerbPipeline.load() ? 1 : 0,
           g_mapOpenNewWindowToTabletMode.load() ? 1 : 0,
           g_mapOpenVerbFallbackToTabletMode.load() ? 1 : 0,
           g_restoreTabletOpenNewWindowIcon.load() ? 1 : 0,
           g_disableDirectLaunchForWin32Tiles.load() ? 1 : 0,
           g_traceTileActivation.load() ? 1 : 0,
           g_forceWin10InvocationSurface.load() ? 1 : 0,
           g_forceProvideStartWindowIdOnTileActivation.load() ? 1 : 0,
           g_focusExistingDesktopAppOnTileClick.load() ? 1 : 0,
           g_verbose.load() ? 1 : 0);
    return TRUE;
}

bool g_workerTimedOut = false;

void Wh_ModBeforeUninit() {
    g_unloading.store(true, std::memory_order_release);
    if (g_stopEvent) SetEvent(g_stopEvent);
    if (g_workerThread) {
        const DWORD waitResult = WaitForSingleObject(g_workerThread, 3000);
        if (waitResult != WAIT_OBJECT_0) {
            g_workerTimedOut = true;
            HMODULE pinnedModule = nullptr;
            static int s_startPinAnchor = 0;
            GetModuleHandleExW(
                GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                    GET_MODULE_HANDLE_EX_FLAG_PIN,
                reinterpret_cast<LPCWSTR>(&s_startPinAnchor),
                &pinnedModule);
            Wh_Log(L"[tablet-start] workerThread did not exit in time (wait=%lu); pinning module",
                   waitResult);
        }
        CloseHandle(g_workerThread);
        g_workerThread = nullptr;
    }
    // While the hooks and the setter's trampoline are still in place.
    if (!g_workerTimedOut) {
        StopStartModeSync();
    }
}

void Wh_ModUninit() {
    if (!DrainActiveHookCalls(L"[tablet-start] Wh_ModUninit")) {
        g_workerTimedOut = true;
    }

    if (g_workerThread) {
        CloseHandle(g_workerThread);
        g_workerThread = nullptr;
    }

    if (!g_workerTimedOut) {
        if (g_stopEvent) {
            CloseHandle(g_stopEvent);
            g_stopEvent = nullptr;
        }

        if (g_loadedCombaseModule) {
            FreeLibrary(g_loadedCombaseModule);
            g_loadedCombaseModule = nullptr;
        }
    }

    Wh_Log(L"Unloading merged StartUI Tablet Mode restoration subsystem");
}
}  // namespace StartHost

// ---------------------------------------------------------------------------
// dwm.exe: relays win32k's move/size hand-off to the shell's Explorer (see
// kMoveSizeRelayWindowClass). One hook, on the dwmredir.dll build it was
// checked against, after its bytes match; it keeps DWM's own handling and
// only posts a message. Nothing else of this mod runs in dwm.exe.
// ---------------------------------------------------------------------------
namespace DwmHost {
namespace {

// CWindowManager::NotifyMoveSizeIntercept(HWND, unsigned int, POINT), called
// by CWindowManager::ProcessKernelOnlyAsyncLpc for the kernel's message 0x79.
// It came with 24H2: no earlier dwmredir.dll has it. Addresses harvested from
// Winbindex's x64 images (24H2 to 26H1) and their public PDBs; a newer image
// is looked up by symbol. Its code is checked either way.
constexpr HarvestedFunction kNotifyMoveSizeIntercept[] = {
    {0x02518F19, 0x00042000, 0x00026784},
    {0x08C085F7, 0x00043000, 0x00027244},
    {0x0FA512D5, 0x0003B000, 0x0001F340},
    {0x1218177C, 0x00038000, 0x0001CF44},
    {0x13E19517, 0x0003A000, 0x0001D844},
    {0x191115C7, 0x00042000, 0x00026364},
    {0x1BB25471, 0x00037000, 0x0001C5C4},
    {0x215016C7, 0x00040000, 0x00024A64},
    {0x22D12370, 0x00042000, 0x00026384},
    {0x24FBF2D8, 0x0003F000, 0x000201B4},
    {0x2D0F7590, 0x00040000, 0x000249E4},
    {0x30D54A0E, 0x0003B000, 0x0001E464},
    {0x359788E4, 0x0003B000, 0x0001F150},
    {0x3C39C06A, 0x0003A000, 0x0001E0C4},
    {0x400B3D13, 0x0003E000, 0x00021854},
    {0x47BA0BBD, 0x00045000, 0x000289D4},
    {0x51F61F78, 0x0003E000, 0x00021944},
    {0x55831A8B, 0x0003B000, 0x0001F150},
    {0x6E1275D9, 0x0003F000, 0x0001F5F4},
    {0x7232053B, 0x00040000, 0x000248C4},
    {0x75C40C36, 0x0003A000, 0x0001E0A4},
    {0x784673FB, 0x0003F000, 0x000205F4},
    {0x7DB786F0, 0x0003A000, 0x0001E4D0},
    {0x8F81A450, 0x00043000, 0x00027354},
    {0x924C6FDC, 0x0003B000, 0x0001EA90},
    {0x981A2820, 0x0003A000, 0x0001EFD4},
    {0x98B1CA28, 0x0003F000, 0x000218D4},
    {0xA43D1D83, 0x00043000, 0x000270E4},
    {0xB68AF28F, 0x00035000, 0x0001B324},
    {0xB85B8BBA, 0x0003B000, 0x0001F320},
    {0xBA9C9FDA, 0x0003F000, 0x00021DE4},
    {0xC9FDAAE5, 0x00043000, 0x000272D4},
    {0xCA1BB64E, 0x0003F000, 0x00020884},
    {0xCCDB4A50, 0x0003D000, 0x000215D4},
    {0xD2F688E4, 0x0003D000, 0x000207C4},
    {0xD3079AE7, 0x0003F000, 0x0001F5F4},
    {0xDD54E852, 0x00042000, 0x00026744},
    {0xDE87331D, 0x00043000, 0x00027364},
    {0xDFB6495E, 0x00043000, 0x00027184},
    {0xE7112B34, 0x00041000, 0x00025D24},
    {0xEDC89A13, 0x0003D000, 0x0001F374},
    {0xF0FEE21D, 0x0003D000, 0x00021AB4},
    {0xFC74B90F, 0x0003C000, 0x0001EE54},
    {0xFF6DD0DA, 0x0003F000, 0x000205E4},
};
constexpr wchar_t kNotifyMoveSizeInterceptSymbol[] =
    L"?NotifyMoveSizeIntercept@CWindowManager@@QEAAXPEAUHWND__@@IUtagPOINT@@@Z";

bool IsReadableExecutableRange(const BYTE* code, size_t byteCount) {
    if (!code || byteCount == 0) return false;
    MEMORY_BASIC_INFORMATION mbi{};
    const BYTE* cur = code;
    const BYTE* end = code + byteCount;
    while (cur < end) {
        if (VirtualQuery(cur, &mbi, sizeof(mbi)) != sizeof(mbi)) return false;
        if (mbi.State != MEM_COMMIT) return false;
        const DWORD prot = mbi.Protect & 0xFF;
        if (prot == PAGE_NOACCESS || (mbi.Protect & PAGE_GUARD)) return false;
        if (prot != PAGE_EXECUTE_READ && prot != PAGE_EXECUTE_READWRITE &&
            prot != PAGE_EXECUTE_WRITECOPY && prot != PAGE_READONLY &&
            prot != PAGE_READWRITE && prot != PAGE_WRITECOPY) {
            return false;
        }
        const BYTE* regionEnd =
            static_cast<const BYTE*>(mbi.BaseAddress) + mbi.RegionSize;
        if (regionEnd <= cur) return false;
        cur = regionEnd;
    }
    return true;
}

// sub rsp,28h / mov rcx,[the move/size sink] / test rcx,rcx / je /
// call OnMoveSizeIntercept / add rsp,28h / ret
bool IsNotifyMoveSizeInterceptCode(const BYTE* code) {
    static constexpr int kCode[] = {0x48, 0x83, 0xEC, 0x28, 0x48, 0x8B, 0x0D, -1, -1,
                                    -1,   -1,   0x48, 0x85, 0xC9, 0x74, 0x05, 0xE8, -1,
                                    -1,   -1,   -1,   0x48, 0x83, 0xC4, 0x28, 0xC3};
    if (!IsReadableExecutableRange(code, ARRAYSIZE(kCode))) return false;
    for (size_t i = 0; i < ARRAYSIZE(kCode); ++i) {
        if (kCode[i] >= 0 && code[i] != kCode[i]) return false;
    }
    return true;
}

using NotifyMoveSizeIntercept_t = void(__cdecl*)(void* self, HWND hwnd, UINT type,
                                                 POINT point);
NotifyMoveSizeIntercept_t NotifyMoveSizeIntercept_Original = nullptr;

std::atomic<bool> g_afterInit{false};
std::atomic<bool> g_unloading{false};
SRWLOCK g_hookLock = SRWLOCK_INIT;
std::atomic<bool> g_relayEnabled{false};
std::atomic<bool> g_hookSet{false};
bool g_hookedInInit = false;
std::atomic<HWND> g_relayWindow{nullptr};
std::atomic<unsigned long> g_relayed{0};
UINT g_relayMessage = 0;
UINT g_helloMessage = 0;
std::atomic<HANDLE> g_stopEvent{nullptr};
HANDLE g_waitThread = nullptr;
SRWLOCK g_presenceLock = SRWLOCK_INIT;
HANDLE g_presence = nullptr;  // g_presenceLock

HWND RelayWindow(bool* found) {
    HWND window = g_relayWindow.load(std::memory_order_acquire);
    if (window && IsWindow(window)) return window;
    window = FindWindowExW(HWND_MESSAGE, nullptr, kMoveSizeRelayWindowClass, nullptr);
    g_relayWindow.store(window, std::memory_order_release);
    if (found) *found = window != nullptr;
    return window;
}

// The marker Explorer checks (kMoveSizeRelayPresenceName). Explorer runs
// under another account, so the marker lets everyone wait on it, nothing
// more.
void SetPresence(bool relaying) {
    AcquireSRWLockExclusive(&g_presenceLock);
    if (relaying && !g_presence) {
        PSECURITY_DESCRIPTOR descriptor = nullptr;
        SECURITY_ATTRIBUTES attributes{};
        attributes.nLength = sizeof(attributes);
        if (ConvertStringSecurityDescriptorToSecurityDescriptorW(
                L"D:(A;;0x00100000;;;WD)", SDDL_REVISION_1, &descriptor, nullptr)) {
            attributes.lpSecurityDescriptor = descriptor;
        }
        g_presence = CreateMutexW(descriptor ? &attributes : nullptr, FALSE,
                                  kMoveSizeRelayPresenceName);
        const DWORD error = g_presence ? 0 : GetLastError();
        if (descriptor) LocalFree(descriptor);
        if (!g_presence) {
            Wh_Log(L"[tablet-dwm] CreateMutex(%s) failed: %lu; Explorer learns of the relay at its next hand-off",
                   kMoveSizeRelayPresenceName, error);
        }
    } else if (!relaying && g_presence) {
        CloseHandle(g_presence);
        g_presence = nullptr;
    }
    ReleaseSRWLockExclusive(&g_presenceLock);
}

void Announce(bool relaying) {
    SetPresence(relaying);
    bool found = false;
    if (HWND relay = RelayWindow(&found)) {
        PostMessageW(relay, g_helloMessage, relaying ? GetCurrentProcessId() : 0, 0);
    }
}

void __cdecl NotifyMoveSizeIntercept_Hook(void* self, HWND hwnd, UINT type,
                                          POINT point) {
    ActiveHookGuard hookGuard;
    NotifyMoveSizeIntercept_Original(self, hwnd, type, point);
    if (!g_relayEnabled.load(std::memory_order_relaxed)) return;
    bool found = false;
    HWND relay = RelayWindow(&found);
    if (!relay) return;
    if (found) PostMessageW(relay, g_helloMessage, GetCurrentProcessId(), 0);
    PostMessageW(relay, g_relayMessage, reinterpret_cast<WPARAM>(hwnd),
                 PackMoveSizeIntercept(type, point));
    const auto n = g_relayed.fetch_add(1, std::memory_order_relaxed) + 1;
    if (n <= 10) {
        Wh_Log(L"[tablet-dwm] relayed move/size hand-off #%lu hwnd=%p type=%u at (%ld,%ld)",
               n, hwnd, type, point.x, point.y);
    }
}

// Returns false while dwmredir.dll is not loaded yet, or (in Wh_ModInit) while
// its function still has to be looked up by symbol, which may download them.
bool SetRelayHook(bool apply) {
    if (OsBuild() < 26100) {
        Wh_Log(L"[tablet-dwm] win32k hands moves to the shell itself on build %lu; no relay needed",
               OsBuild());
        return true;
    }
    HMODULE module = GetModuleHandleW(L"dwmredir.dll");
    if (!module) return false;
    BYTE* target = nullptr;
    if (const DWORD rva = HarvestedRva(module, kNotifyMoveSizeIntercept)) {
        target = reinterpret_cast<BYTE*>(module) + rva;
    } else if (!apply) {
        return false;
    } else {
        target = static_cast<BYTE*>(FindFunctionSymbol(module, kNotifyMoveSizeInterceptSymbol));
        Wh_Log(L"[tablet-dwm] dwmredir.dll is a newer image; NotifyMoveSizeIntercept by symbol: %p",
               target);
    }
    if (!target || !IsNotifyMoveSizeInterceptCode(target)) {
        Wh_Log(L"[tablet-dwm] NotifyMoveSizeIntercept %s; relay off",
               target ? L"has other code on this build" : L"was not found");
        return true;
    }
    if (apply) {
        AcquireSRWLockExclusive(&g_hookLock);
        const HANDLE stopEvent = g_stopEvent.load(std::memory_order_acquire);
        if (!g_afterInit.load(std::memory_order_acquire) ||
            g_unloading.load(std::memory_order_acquire) ||
            (stopEvent && WaitForSingleObject(stopEvent, 0) != WAIT_TIMEOUT)) {
            ReleaseSRWLockExclusive(&g_hookLock);
            return true;
        }
        if (!Wh_SetFunctionHook(target, reinterpret_cast<void*>(&NotifyMoveSizeIntercept_Hook),
                                reinterpret_cast<void**>(&NotifyMoveSizeIntercept_Original))) {
            ReleaseSRWLockExclusive(&g_hookLock);
            Wh_Log(L"[tablet-dwm] hooking NotifyMoveSizeIntercept failed; relay off");
            return true;
        }
        ReleaseSRWLockExclusive(&g_hookLock);
        if (!Wh_ApplyHookOperations()) {
            Wh_RemoveFunctionHook(target);
            Wh_Log(L"[tablet-dwm] Wh_ApplyHookOperations failed for NotifyMoveSizeIntercept; relay off");
            return true;
        }
        g_hookSet.store(true, std::memory_order_release);
    } else {
        if (!Wh_SetFunctionHook(target, reinterpret_cast<void*>(&NotifyMoveSizeIntercept_Hook),
                                reinterpret_cast<void**>(&NotifyMoveSizeIntercept_Original))) {
            Wh_Log(L"[tablet-dwm] hooking NotifyMoveSizeIntercept failed; relay off");
            return true;
        }
        g_hookSet.store(true, std::memory_order_release);
    }
    Wh_Log(L"[tablet-dwm] relaying win32k's move/size hand-off from dwmredir!CWindowManager::NotifyMoveSizeIntercept (%p)",
           target);
    if (apply) {
        if (!g_unloading.load(std::memory_order_acquire)) {
            Announce(true);
        }
    } else {
        g_hookedInInit = true;
    }
    return true;
}

// dwmredir.dll may load after Windhawk injects this mod into a starting DWM.
DWORD WINAPI WaitForDwmredirThreadProc(void* param) {
    HANDLE stopEvent = static_cast<HANDLE>(param);
    while (!g_afterInit.load(std::memory_order_acquire)) {
        if (g_unloading.load(std::memory_order_acquire) ||
            (stopEvent && WaitForSingleObject(stopEvent, 20) != WAIT_TIMEOUT)) {
            return 0;
        }
    }
    for (int i = 0; i < 600; ++i) {
        if (g_unloading.load(std::memory_order_acquire) ||
            (stopEvent && WaitForSingleObject(stopEvent, 200) != WAIT_TIMEOUT)) {
            return 0;
        }
        if (SetRelayHook(true)) return 0;
    }
    Wh_Log(L"[tablet-dwm] dwmredir.dll did not load within 2 minutes; relay off");
    return 0;
}

}  // namespace

BOOL Wh_ModInit() {
    g_afterInit.store(false, std::memory_order_release);
    g_unloading.store(false, std::memory_order_release);
    if (OsBuild() < 26100) {
        Wh_Log(L"[tablet-dwm] win32k hands moves to the shell itself on build %lu; no relay needed",
               OsBuild());
        return FALSE;
    }
    g_relayEnabled = Wh_GetIntSetting(L"relayMoveSizeThroughDwm") != 0;
    if (!g_relayEnabled) {
        Wh_Log(L"[tablet-dwm] relay off by setting");
        return TRUE;
    }
    g_relayMessage = RegisterWindowMessageW(kMoveSizeRelayMessageName);
    g_helloMessage = RegisterWindowMessageW(kMoveSizeRelayHelloName);
    if (!g_relayMessage || !g_helloMessage) return TRUE;
    if (!SetRelayHook(false)) {
        HANDLE stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (stopEvent) {
            g_stopEvent.store(stopEvent, std::memory_order_release);
            g_waitThread =
                CreateThread(nullptr, 0, WaitForDwmredirThreadProc, stopEvent, 0, nullptr);
            if (!g_waitThread) {
                g_stopEvent.store(nullptr, std::memory_order_release);
                CloseHandle(stopEvent);
            }
        }
    }
    return TRUE;
}

BOOL Wh_ModSettingsChanged(BOOL* bReload) {
    const bool enabled = Wh_GetIntSetting(L"relayMoveSizeThroughDwm") != 0;
    if (enabled && !g_hookSet.load()) {
        if (bReload) *bReload = TRUE;
        return TRUE;
    }
    if (bReload) *bReload = FALSE;
    if (enabled != g_relayEnabled.exchange(enabled) && g_helloMessage) Announce(enabled);
    return TRUE;
}

void StopWaitThreadAndPinIfTimedOut() {
    if (HANDLE stopEvent = g_stopEvent.load(std::memory_order_acquire)) {
        SetEvent(stopEvent);
    }
    bool timedOut = false;
    if (g_waitThread) {
        const DWORD waitResult = WaitForSingleObject(g_waitThread, 5000);
        if (waitResult != WAIT_OBJECT_0) {
            timedOut = true;
            HMODULE pinnedModule = nullptr;
            static int s_dwmPinAnchor = 0;
            GetModuleHandleExW(
                GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                    GET_MODULE_HANDLE_EX_FLAG_PIN,
                reinterpret_cast<LPCWSTR>(&s_dwmPinAnchor),
                &pinnedModule);
            Wh_Log(L"[tablet-dwm] wait thread did not exit in time (wait=%lu); pinning module",
                   waitResult);
        }
        CloseHandle(g_waitThread);
        g_waitThread = nullptr;
    }
    if (timedOut) {
        // Keep the underlying stop event valid for the still-running wait thread.
        g_stopEvent.store(nullptr, std::memory_order_release);
    }
}

void Wh_ModAfterInit() {
    g_afterInit.store(true, std::memory_order_release);
    if (g_hookedInInit && g_relayEnabled.load(std::memory_order_acquire) && g_helloMessage) {
        Announce(true);
    }
}

void Wh_ModBeforeUninit() {
    AcquireSRWLockExclusive(&g_hookLock);
    g_unloading.store(true, std::memory_order_release);
    ReleaseSRWLockExclusive(&g_hookLock);
    g_relayEnabled.store(false, std::memory_order_release);
    StopWaitThreadAndPinIfTimedOut();
    if (g_helloMessage) Announce(false);
}

void Wh_ModUninit() {
    AcquireSRWLockExclusive(&g_hookLock);
    g_unloading.store(true, std::memory_order_release);
    ReleaseSRWLockExclusive(&g_hookLock);
    StopWaitThreadAndPinIfTimedOut();
    const bool hooksDrained = DrainActiveHookCalls(L"[tablet-dwm] Wh_ModUninit");
    if (hooksDrained) {
        if (HANDLE stopEvent = g_stopEvent.exchange(nullptr, std::memory_order_acq_rel)) {
            CloseHandle(stopEvent);
        }
    }
    g_relayEnabled.store(false, std::memory_order_release);
    if (g_helloMessage) Announce(false);
}

}  // namespace DwmHost

// ---------------------------------------------------------------------------
// sihost.exe: passes UWP apps' answers to the taskbar's Back to the shell's
// Explorer (see kBackRelayWindowClass). One hook, on the windowmanagement.dll
// build it was checked against, after its bytes match; it keeps sihost's own
// handling and only posts a message. Nothing else of this mod runs in
// sihost.exe.
// ---------------------------------------------------------------------------
namespace SihostHost {
namespace {

// ViewManagerBridge::OnSystemKeyPressedComplete(unsigned int view,
// Navigation::SystemKey key, bool handled). CoreUI's navigation server calls
// it with the app's answer (the app replies through
// ClientRemoteTask::SystemKeyHandled); it passes the answer to the view's
// AppView, where 26200 keeps it. Windows 10 had this bridge in Explorer.
// Addresses harvested from Winbindex's x64 windowmanagement.dll images (24H2
// to 26H1) and their public PDBs; a newer image is looked up by symbol.
constexpr HarvestedFunction kOnSystemKeyPressedComplete[] = {
    {0x0127C0CE, 0x0026D000, 0x0016ED00},
    {0x0A8026DA, 0x0026B000, 0x0016F240},
    {0x0D2D345A, 0x00268000, 0x0016D080},
    {0x0E2AABA1, 0x00268000, 0x0016D0E0},
    {0x15815C4F, 0x0026E000, 0x00171430},
    {0x1E1C3D4B, 0x00268000, 0x0016D0E0},
    {0x1F2F0E60, 0x00268000, 0x0016D080},
    {0x20D64347, 0x00268000, 0x0016D140},
    {0x2983E512, 0x0026A000, 0x0016DB90},
    {0x2C3BBA23, 0x00261000, 0x00183E50},
    {0x39AAB409, 0x0026A000, 0x0016DB80},
    {0x421ABA0E, 0x0026D000, 0x00170000},
    {0x4293CD6B, 0x0026B000, 0x0016F230},
    {0x4A81B645, 0x00268000, 0x0016D140},
    {0x51AC7655, 0x0026A000, 0x0016DB90},
    {0x63C0BDD7, 0x0026B000, 0x0016F2F0},
    {0x65594506, 0x0026D000, 0x00170520},
    {0x743C1357, 0x0026B000, 0x0016F260},
    {0x765BDC27, 0x0026B000, 0x0016ED00},
    {0x7BBEFEDC, 0x0026A000, 0x0016E4B0},
    {0x7D41E198, 0x00268000, 0x0016D080},
    {0x8DEE7C99, 0x00273000, 0x00175000},
    {0x9689E30B, 0x00268000, 0x0016D0E0},
    {0x9B6822DC, 0x0026B000, 0x0016F260},
    {0xA7A3D240, 0x00260000, 0x001838A0},
    {0xADE89284, 0x00268000, 0x0016D0E0},
    {0xB77407BB, 0x0026A000, 0x0016DB80},
    {0xBB55FDD1, 0x00273000, 0x00175490},
    {0xBF0551C9, 0x0026A000, 0x0016DB80},
    {0xC2043BEC, 0x0026C000, 0x00170520},
    {0xE8C7FF5E, 0x0026C000, 0x0016FC90},
    {0xECFC8204, 0x00268000, 0x0016D080},
    {0xF01A4038, 0x0026C000, 0x0016FBF0},
    {0xF301E6C2, 0x0026A000, 0x0016E590},
};
constexpr wchar_t kOnSystemKeyPressedCompleteSymbol[] =
    L"?OnSystemKeyPressedComplete@ViewManagerBridge@WindowManagement@ApplicationModel@Internal@Windows@@UEAAJIW4SystemKey@Navigation@@_N@Z";

bool IsReadableExecutableRange(const BYTE* code, size_t byteCount) {
    if (!code || byteCount == 0) return false;
    MEMORY_BASIC_INFORMATION mbi{};
    const BYTE* cur = code;
    const BYTE* end = code + byteCount;
    while (cur < end) {
        if (VirtualQuery(cur, &mbi, sizeof(mbi)) != sizeof(mbi)) return false;
        if (mbi.State != MEM_COMMIT) return false;
        const DWORD prot = mbi.Protect & 0xFF;
        if (prot == PAGE_NOACCESS || (mbi.Protect & PAGE_GUARD)) return false;
        if (prot != PAGE_EXECUTE_READ && prot != PAGE_EXECUTE_READWRITE &&
            prot != PAGE_EXECUTE_WRITECOPY && prot != PAGE_READONLY &&
            prot != PAGE_READWRITE && prot != PAGE_WRITECOPY) {
            return false;
        }
        const BYTE* regionEnd =
            static_cast<const BYTE*>(mbi.BaseAddress) + mbi.RegionSize;
        if (regionEnd <= cur) return false;
        cur = regionEnd;
    }
    return true;
}

// Its prologue keeps the four arguments, in registers that differ from build
// to build: a byte from r9, 32 bits from r8 and rdx, the object from rcx.
bool IsOnSystemKeyPressedCompleteCode(const BYTE* code) {
    if (!IsReadableExecutableRange(code, 0x28)) return false;
    bool handled = false, key = false, view = false, self = false;
    for (size_t i = 0; i + 3 <= 0x28; ++i) {
        const BYTE* b = code + i;
        if ((b[0] & 0xFB) == 0x41 && b[1] == 0x8A && (b[2] & 0xC7) == 0xC1) handled = true;
        if ((b[0] & 0xFB) == 0x41 && b[1] == 0x8B && (b[2] & 0xC7) == 0xC0) key = true;
        if (b[0] == 0x8B && (b[1] & 0xC7) == 0xC2) view = true;
        if ((b[0] & 0xFB) == 0x48 && b[1] == 0x8B && (b[2] & 0xC7) == 0xC1) self = true;
    }
    return handled && key && view && self;
}
// CoreUI's Navigation::SystemKey::Back. ViewManagerAdapter::
// OnSystemKeyPressedComplete passes only key 1 on, as windowmanagement's own
// SystemKey 0 (Back), to AppView::SystemKeyPressedComplete.
constexpr int kSystemKeyBack = 1;

using OnSystemKeyPressedComplete_t = HRESULT(__cdecl*)(void* self, UINT view, int key,
                                                       bool handled);
OnSystemKeyPressedComplete_t OnSystemKeyPressedComplete_Original = nullptr;

std::atomic<bool> g_afterInit{false};
std::atomic<bool> g_unloading{false};
SRWLOCK g_hookLock = SRWLOCK_INIT;
std::atomic<bool> g_relaySettingEnabled{false};
std::atomic<bool> g_hookSet{false};
bool g_hookedInInit = false;
std::atomic<HWND> g_relayWindow{nullptr};
std::atomic<unsigned long> g_relayed{0};
UINT g_answerMessage = 0;
SRWLOCK g_presenceLock = SRWLOCK_INIT;
HANDLE g_presence = nullptr;  // g_presenceLock
std::atomic<HANDLE> g_stopEvent{nullptr};
HANDLE g_waitThread = nullptr;

HWND RelayWindow() {
    HWND window = g_relayWindow.load(std::memory_order_acquire);
    if (window && IsWindow(window)) return window;
    window = FindWindowExW(HWND_MESSAGE, nullptr, kBackRelayWindowClass, nullptr);
    g_relayWindow.store(window, std::memory_order_release);
    return window;
}

HRESULT __cdecl OnSystemKeyPressedComplete_Hook(void* self, UINT view, int key,
                                                bool handled) {
    ActiveHookGuard hookGuard;
    const HRESULT hr = OnSystemKeyPressedComplete_Original(self, view, key, handled);
    if (g_unloading.load(std::memory_order_acquire) || key != kSystemKeyBack) {
        return hr;
    }
    HWND relay = RelayWindow();
    const bool posted =
        relay && PostMessageW(relay, g_answerMessage, view, handled ? 1 : 0);
    const auto n = g_relayed.fetch_add(1, std::memory_order_relaxed) + 1;
    if (n <= 20) {
        Wh_Log(L"[tablet-sihost] Back answer #%lu view=0x%X handled=%d %s", n, view,
               handled ? 1 : 0,
               posted ? L"passed to Explorer" : L"not passed (no Explorer relay window)");
    }
    return hr;
}

// Tells Explorer that answers will come.
void Announce() {
    AcquireSRWLockExclusive(&g_presenceLock);
    if (!g_presence) {
        g_presence = CreateMutexW(nullptr, FALSE, kBackRelayPresenceName);
        if (!g_presence) {
            Wh_Log(L"[tablet-sihost] CreateMutex(%s) failed: %lu", kBackRelayPresenceName,
                   GetLastError());
        }
    }
    ReleaseSRWLockExclusive(&g_presenceLock);
}

// Returns false while windowmanagement.dll is not loaded yet, or (in
// Wh_ModInit) while its function still has to be looked up by symbol.
bool SetRelayHook(bool apply) {
    if (OsBuild() < 26100) {
        Wh_Log(L"[tablet-sihost] no relay on build %lu", OsBuild());
        return true;
    }
    HMODULE module = GetModuleHandleW(L"windowmanagement.dll");
    if (!module) return false;
    BYTE* target = nullptr;
    if (const DWORD rva = HarvestedRva(module, kOnSystemKeyPressedComplete)) {
        target = reinterpret_cast<BYTE*>(module) + rva;
    } else if (!apply) {
        return false;
    } else {
        target =
            static_cast<BYTE*>(FindFunctionSymbol(module, kOnSystemKeyPressedCompleteSymbol));
        Wh_Log(L"[tablet-sihost] windowmanagement.dll is a newer image; OnSystemKeyPressedComplete by symbol: %p",
               target);
    }
    if (!target || !IsOnSystemKeyPressedCompleteCode(target)) {
        Wh_Log(L"[tablet-sihost] OnSystemKeyPressedComplete %s; relay off",
               target ? L"has other code on this build" : L"was not found");
        return true;
    }
    if (apply) {
        AcquireSRWLockExclusive(&g_hookLock);
        const HANDLE stopEvent = g_stopEvent.load(std::memory_order_acquire);
        if (!g_afterInit.load(std::memory_order_acquire) ||
            g_unloading.load(std::memory_order_acquire) ||
            (stopEvent && WaitForSingleObject(stopEvent, 0) != WAIT_TIMEOUT)) {
            ReleaseSRWLockExclusive(&g_hookLock);
            return true;
        }
        if (!Wh_SetFunctionHook(target, reinterpret_cast<void*>(&OnSystemKeyPressedComplete_Hook),
                                reinterpret_cast<void**>(&OnSystemKeyPressedComplete_Original))) {
            ReleaseSRWLockExclusive(&g_hookLock);
            Wh_Log(L"[tablet-sihost] hooking OnSystemKeyPressedComplete failed; relay off");
            return true;
        }
        ReleaseSRWLockExclusive(&g_hookLock);
        if (!Wh_ApplyHookOperations()) {
            Wh_RemoveFunctionHook(target);
            Wh_Log(L"[tablet-sihost] Wh_ApplyHookOperations failed for OnSystemKeyPressedComplete; relay off");
            return true;
        }
        g_hookSet.store(true, std::memory_order_release);
    } else {
        if (!Wh_SetFunctionHook(target, reinterpret_cast<void*>(&OnSystemKeyPressedComplete_Hook),
                                reinterpret_cast<void**>(&OnSystemKeyPressedComplete_Original))) {
            Wh_Log(L"[tablet-sihost] hooking OnSystemKeyPressedComplete failed; relay off");
            return true;
        }
        g_hookSet.store(true, std::memory_order_release);
    }
    Wh_Log(L"[tablet-sihost] passing UWP apps' Back answers on from windowmanagement!ViewManagerBridge::OnSystemKeyPressedComplete (%p)",
           target);
    if (apply && !g_unloading.load(std::memory_order_acquire)) Announce();
    return true;
}

// windowmanagement.dll may load after Windhawk injects this mod into a
// starting sihost.exe.
DWORD WINAPI WaitForWindowManagementThreadProc(void* param) {
    HANDLE stopEvent = static_cast<HANDLE>(param);
    while (!g_afterInit.load(std::memory_order_acquire)) {
        if (g_unloading.load(std::memory_order_acquire) ||
            (stopEvent && WaitForSingleObject(stopEvent, 20) != WAIT_TIMEOUT)) {
            return 0;
        }
    }
    for (int i = 0; i < 600; ++i) {
        if (g_unloading.load(std::memory_order_acquire) ||
            (stopEvent && WaitForSingleObject(stopEvent, 200) != WAIT_TIMEOUT)) {
            return 0;
        }
        if (SetRelayHook(true)) return 0;
    }
    Wh_Log(L"[tablet-sihost] windowmanagement.dll did not load within 2 minutes; relay off");
    return 0;
}

}  // namespace

BOOL Wh_ModInit() {
    g_afterInit.store(false, std::memory_order_release);
    g_unloading.store(false, std::memory_order_release);
    if (OsBuild() < 26100) {
        Wh_Log(L"[tablet-sihost] no relay on build %lu", OsBuild());
        return FALSE;
    }
    const bool enabled = Wh_GetIntSetting(L"relayBackThroughSihost") != 0;
    g_relaySettingEnabled.store(enabled, std::memory_order_release);
    if (!enabled) {
        Wh_Log(L"[tablet-sihost] relay off by setting");
        return TRUE;
    }
    g_answerMessage = RegisterWindowMessageW(kBackRelayMessageName);
    if (!g_answerMessage) return TRUE;
    if (SetRelayHook(false)) {
        g_hookedInInit = g_hookSet.load();
    } else {
        HANDLE stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (stopEvent) {
            g_stopEvent.store(stopEvent, std::memory_order_release);
            g_waitThread = CreateThread(nullptr, 0, WaitForWindowManagementThreadProc,
                                        stopEvent, 0, nullptr);
            if (!g_waitThread) {
                g_stopEvent.store(nullptr, std::memory_order_release);
                CloseHandle(stopEvent);
            }
        }
    }
    return TRUE;
}

// The hook set in Wh_ModInit is in place now.
void Wh_ModAfterInit() {
    g_afterInit.store(true, std::memory_order_release);
    if (g_hookedInInit) Announce();
}

BOOL Wh_ModSettingsChanged(BOOL* bReload) {
    const bool enabled = Wh_GetIntSetting(L"relayBackThroughSihost") != 0;
    const bool changed = (enabled != g_relaySettingEnabled.load(std::memory_order_acquire));
    if (bReload) *bReload = changed ? TRUE : FALSE;
    return TRUE;
}

bool g_waitThreadTimedOut = false;

// Explorer stops waiting for answers before the hook goes.
void Wh_ModBeforeUninit() {
    AcquireSRWLockExclusive(&g_hookLock);
    g_unloading.store(true, std::memory_order_release);
    ReleaseSRWLockExclusive(&g_hookLock);
    if (HANDLE stopEvent = g_stopEvent.load(std::memory_order_acquire)) {
        SetEvent(stopEvent);
    }
    if (g_waitThread) {
        const DWORD waitResult = WaitForSingleObject(g_waitThread, 5000);
        if (waitResult == WAIT_OBJECT_0) {
            CloseHandle(g_waitThread);
            g_waitThread = nullptr;
        } else {
            g_waitThreadTimedOut = true;
            HMODULE pinnedModule = nullptr;
            static int s_sihostPinAnchor = 0;
            GetModuleHandleExW(
                GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                    GET_MODULE_HANDLE_EX_FLAG_PIN,
                reinterpret_cast<LPCWSTR>(&s_sihostPinAnchor),
                &pinnedModule);
            Wh_Log(L"[tablet-sihost] waitThread did not exit in time (wait=%lu); pinning module",
                   waitResult);
            CloseHandle(g_waitThread);
            g_waitThread = nullptr;
            g_stopEvent.store(nullptr, std::memory_order_release);
        }
    }
    AcquireSRWLockExclusive(&g_presenceLock);
    if (g_presence) {
        CloseHandle(g_presence);
        g_presence = nullptr;
    }
    ReleaseSRWLockExclusive(&g_presenceLock);
}

void Wh_ModUninit() {
    AcquireSRWLockExclusive(&g_hookLock);
    g_unloading.store(true, std::memory_order_release);
    ReleaseSRWLockExclusive(&g_hookLock);
    if (!DrainActiveHookCalls(L"[tablet-sihost] Wh_ModUninit")) {
        g_waitThreadTimedOut = true;
    }
    if (!g_waitThreadTimedOut) {
        if (HANDLE stopEvent = g_stopEvent.exchange(nullptr, std::memory_order_acq_rel)) {
            CloseHandle(stopEvent);
        }
    }
}

}  // namespace SihostHost


namespace {

enum class HostProcess {
    Explorer,
    StartMenuExperienceHost,
    Dwm,
    Sihost,
    Unsupported,
};

HostProcess DetectHostProcess() {
    wchar_t path[MAX_PATH] = {};
    DWORD len = GetModuleFileNameW(nullptr, path, ARRAYSIZE(path));
    if (!len || len >= ARRAYSIZE(path)) {
        return HostProcess::Unsupported;
    }

    const wchar_t* base = wcsrchr(path, L'\\');
    base = base ? base + 1 : path;

    if (_wcsicmp(base, L"explorer.exe") == 0) {
        return HostProcess::Explorer;
    }
    if (_wcsicmp(base, L"StartMenuExperienceHost.exe") == 0) {
        return HostProcess::StartMenuExperienceHost;
    }
    if (_wcsicmp(base, L"dwm.exe") == 0) {
        return HostProcess::Dwm;
    }
    if (_wcsicmp(base, L"sihost.exe") == 0) {
        return HostProcess::Sihost;
    }
    return HostProcess::Unsupported;
}

HostProcess g_hostProcess = HostProcess::Unsupported;

}  // namespace

BOOL Wh_ModInit() {
    g_hostProcess = DetectHostProcess();
    if (OsBuild() < kFirstWindows11Build && g_hostProcess != HostProcess::Explorer) {
        Wh_Log(L"[tablet-merged] nothing to do in this process on Windows 10");
        return FALSE;
    }
    switch (g_hostProcess) {
        case HostProcess::Explorer:
            Wh_Log(L"[tablet-merged] initializing Explorer/controller subsystem");
            return ExplorerHost::Wh_ModInit();
        case HostProcess::StartMenuExperienceHost:
            Wh_Log(L"[tablet-merged] initializing StartUI subsystem");
            return StartHost::Wh_ModInit();
        case HostProcess::Dwm:
            Wh_Log(L"[tablet-merged] initializing the dwm.exe move/size relay");
            return DwmHost::Wh_ModInit();
        case HostProcess::Sihost:
            Wh_Log(L"[tablet-merged] initializing the sihost.exe Back answer relay");
            return SihostHost::Wh_ModInit();
        default:
            Wh_Log(L"[tablet-merged] unsupported host process");
            return FALSE;
    }
}

void Wh_ModAfterInit() {
    switch (g_hostProcess) {
        case HostProcess::Explorer:
            ExplorerHost::Wh_ModAfterInit();
            break;
        case HostProcess::StartMenuExperienceHost:
            StartHost::Wh_ModAfterInit();
            break;
        case HostProcess::Dwm:
            DwmHost::Wh_ModAfterInit();
            break;
        case HostProcess::Sihost:
            SihostHost::Wh_ModAfterInit();
            break;
        default:
            break;
    }
}

BOOL Wh_ModSettingsChanged(BOOL* bReload) {
    switch (g_hostProcess) {
        case HostProcess::Explorer:
            return ExplorerHost::Wh_ModSettingsChanged(bReload);
        case HostProcess::StartMenuExperienceHost:
            return StartHost::Wh_ModSettingsChanged(bReload);
        case HostProcess::Dwm:
            return DwmHost::Wh_ModSettingsChanged(bReload);
        case HostProcess::Sihost:
            return SihostHost::Wh_ModSettingsChanged(bReload);
        default:
            if (bReload) *bReload = FALSE;
            return TRUE;
    }
}

void Wh_ModBeforeUninit() {
    switch (g_hostProcess) {
        case HostProcess::Explorer:
            ExplorerHost::Wh_ModBeforeUninit();
            break;
        case HostProcess::StartMenuExperienceHost:
            StartHost::Wh_ModBeforeUninit();
            break;
        case HostProcess::Dwm:
            DwmHost::Wh_ModBeforeUninit();
            break;
        case HostProcess::Sihost:
            SihostHost::Wh_ModBeforeUninit();
            break;
        default:
            break;
    }
}

void Wh_ModUninit() {
    switch (g_hostProcess) {
        case HostProcess::Explorer:
            ExplorerHost::Wh_ModUninit();
            break;
        case HostProcess::StartMenuExperienceHost:
            StartHost::Wh_ModUninit();
            break;
        case HostProcess::Dwm:
            DwmHost::Wh_ModUninit();
            break;
        case HostProcess::Sihost:
            SihostHost::Wh_ModUninit();
            break;
        default:
            break;
    }
}
