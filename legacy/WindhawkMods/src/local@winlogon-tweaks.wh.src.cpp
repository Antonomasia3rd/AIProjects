// ==WindhawkMod==
// @id              winlogon-tweaks
// @name            Winlogon Tweaks
// @description     Winlogon hotkeys, power-button actions, DWM rotation, screen-off, soft lock, key remaps, and secure-desktop auto-launch
// @version         0.6.0
// @author          Antonomasia
// @github          https://github.com/Antonomasia3rd
// @include         winlogon.exe
// @include         svchost.exe
// @include         dwm.exe
// @architecture    x86-64
// @compilerOptions -luser32 -lwtsapi32 -lpowrprof -ladvapi32 -lgdi32 -std=c++17
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# Winlogon Tweaks

Centralizes native `winlogon.exe` power, display, lockscreen, and
Keyboard-Manager-style key remapping hotkeys into a single Windhawk 1.7+ /
2.0-compatible mod—no `explorer.exe` injection, no Registry/power-plan writes,
and **symbol-free offline PE structural resolution** (with PDB fallback only if
a future Windows build cannot be structurally confirmed).

## Included Features (all configured in one centralized Hotkeys section)

1. **Screen Off (default `Win+*` on Numpad, plus optional lid-close trigger)**:
   - **Native Idle Without Sleep (`nativeIdleNoSleep`, default)**: Sends
     `UMPO_MSG` (`Type = 4` -> `ntoskrnl!PopSetNewPolicyValue`) over `umpo.dll`'s
     live `\PowerPort` ALPC channel to temporarily set `VIDEOIDLE` (configurable
     seconds, default `1s`) purely in kernel RAM—landing on
     `MonitorRequestReasonIdleTimeout` (`intent = 2`, keeping audio, downloads,
     and mobile hotspot alive on Modern Standby S0ix).
   - **PowerToys Awake / `ES_DISPLAY_REQUIRED` Override**: Temporarily sets
     `GUID_ALLOW_DISPLAY_REQUIRED = 0` in kernel RAM over the same ALPC channel
     (`umpo!UmpoNotificationHandler` -> `UmpoApplyAllPowerRequestOverride` ->
     `ALPC Type = 8`), suppressing active display-required holds until the screen
     wakes, then seamlessly restoring them without killing or restarting apps.
   - **Native Instant Screen Off (`nativeScreenOff`)**: Calls
     `ntdll!NtPowerInformation(ScreenOff = 73)` directly for instant hardware
     screen-off (enters Modern Standby Sleep on S0ix, or plain monitor-off on
     S3 systems).
2. **Genuine Soft Lockscreen (default `Win+Delete`)**:
   - Directly invokes `winlogon!WlStateMachineSetSignal(<Wl_DisplayOff>)` with a
     one-shot `WlLockGetDelayLockInterval`/`WlLockGetDelayLockSettings` hook so
     Windows enters its genuine Modern Standby soft lockscreen (`LogonUI.exe` /
     `LockApp.exe` `*NoPassword`) without turning off the display or modifying
     the Registry—working with Windows Hello, `"Require sign-in: Never/Every
     time"`, and non-Modern-Standby PCs.
3. **Native Slide to Shutdown (default `Win+/` on Numpad)**:
   - Directly invokes `winlogon!WlAccessibilityOnWin32KMessage(&xGlobalContext,
     -7)`—the exact native `winlogon.exe` code path triggered by long-pressing a
     GPIO power button or pressing `Win+F16` (`Winsrv_AccessNotify` ->
     `WlAccessibilityStartShortcutTool` -> `WlAccessibilityOnSlideToShutDown`).
4. **Winlogon-Level Keyboard Manager (Media & Custom Remaps)**:
   - Built-in media key remaps enabled by default for laptops without dedicated
     media keys:
     - `Win+VolumeMute` -> `MediaPlayPause`
     - `Win+VolumeDown` -> `MediaPrevTrack`
     - `Win+VolumeUp` -> `MediaNextTrack`
   - Plus an extensible **Custom Key Remaps** list (`Shortcut` -> `Target key /
     shortcut`) running at `LocalSystem` on `WinSta0\Default` via `RegisterHotKey`
     + `SendInput` (zero global `WH_KEYBOARD_LL` latency, survives `explorer.exe`
     restarts, and standalone media/volume targets fire immediately so you can
     hold `Win` and tap `Volume Up`/`Down` repeatedly).

## Windhawk prerequisite

Make sure Windhawk is allowed to inject into **`winlogon.exe`**, **`svchost.exe`**
(for **Native Idle Without Sleep**), and **`dwm.exe`** (for **Native Screen
Rotation Animation**) in Windhawk: **Settings -> Advanced settings -> More
advanced settings -> Process inclusion list**. Every non-Power `svchost.exe`
instance exits immediately with `return FALSE`. If `dwm.exe` is not included,
screen rotation hotkeys still rotate the primary display directly without the
DWM animation.

If you enable **Turn off display on lid close**, set Windows' native lid-close
action to **Do nothing** (`0`) so Windows does not enter sleep first:
```cmd
powercfg /setacvalueindex SCHEME_CURRENT SUB_BUTTONS LIDACTION 0
powercfg /setdcvalueindex SCHEME_CURRENT SUB_BUTTONS LIDACTION 0
powercfg /setactive SCHEME_CURRENT
```

5. **ACPI Power Button Multi-Tap Actions (opt-in, symbol-free ETW)**:
   - Subscribes in real time to `Microsoft-Windows-Kernel-Acpi` ETW Event ID 24
     (`ACPI_ETW_EVENT_BUTTON_NOTIFICATION`, `{c514638f-7723-485b-bcfc-96565d735d4a}`)
     directly from `winlogon.exe` (`LocalSystem`), catching every Control Method
     (`PNP0C0C`) power button press (filtering out `SYS_BUTTON_WAKE` events).
   - Maps **single**, **double**, and **triple** presses within a configurable
     tap window to Screen Off, Soft Lockscreen, Native Slide to Shutdown, Sleep,
     Hibernate, Graceful Shutdown, or Manual BSoD (`0xDEADDEAD`).
   - Set Windows' native power-button action to **Do nothing** (`0`) first:
```cmd
powercfg /setacvalueindex SCHEME_CURRENT SUB_BUTTONS PBUTTONACTION 0
powercfg /setdcvalueindex SCHEME_CURRENT SUB_BUTTONS PBUTTONACTION 0
powercfg /setactive SCHEME_CURRENT
```

6. **Native Screen Rotation Hotkeys (with genuine DWM animation)**:
   - Default Intel-style hotkeys: `Ctrl+Alt+Up` (Landscape 0°),
     `Ctrl+Alt+Left` (Portrait 90°), `Ctrl+Alt+Down` (Landscape Flipped 180°),
     and `Ctrl+Alt+Right` (Portrait Flipped 270°) — all customizable or
     disableable by clearing the key.
   - Runs inside `winlogon.exe` (`LocalSystem`) so hotkeys survive
     `explorer.exe` crashes and restarts.
   - Brackets `ChangeDisplaySettingsExW` with `dwm.exe`'s native
     `MILCMD_DWM_REDIRECTION_NOTIFYROTATIONMODECHANGE` (`0x40000038`) via
     `uDWM!CWindowList::ProcessAsyncDwmMessage` (symbol-free offline PE
     structural resolution verified across Windows 8.0 9200, 8.1 9600,
     10 10240–19045, and 11 22000–28000, with PDB fallback).
   - Matches native Windows auto-rotation rules: DWM animates when a single
     display is active (`CDWMDisplaySet::IsEquivalentRotated`); multi-monitor
     Extend setups still rotate cleanly without animation.

7. **Secure Desktop Auto-Launch (opt-in, replaces `SecureDesktopLauncher` service)**:
   - Off by default. Automatically launches configured programs on
     `WinSta0\Winlogon` (or another desktop) directly from `winlogon.exe`
     (`LocalSystem`) on mod startup, session logon, lock, unlock, console
     connect, or RDP connect—no separate Windows service required.
   - Supports `{ProgramName}`, `{SessionId}`, `{UserName}`, `{Domain}`, and
     `{Account}` argument tokens, `IncludeUsers` / `ExcludeUsers` wildcard
     filters, duplicate-instance prevention, launch spacing, optional trusted
     location path hardening, and `KILL_ON_JOB_CLOSE` cleanup on mod unload.
   - Pairs with `customLaunchers` in **LogonUI Tweaks** for interactive
     on-demand buttons on the sign-in screen.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- hotkeys:
  - screenOff:
    - win: true
      $name: Win
    - ctrl: false
      $name: Ctrl
    - alt: false
      $name: Alt
    - shift: false
      $name: Shift
    - key: "*"
      $name: Key
      $description: >-
        Key name (e.g. "*", Delete, "/", "+", "=", VolumeMute, F12, A, 0xB3).
        Leave empty to disable.
    $name: Screen Off
    $description: >-
      Global shortcut to turn off the display using the configured Screen Off
      method (default: Win + Numpad *).
  - softLock:
    - win: true
      $name: Win
    - ctrl: false
      $name: Ctrl
    - alt: false
      $name: Alt
    - shift: false
      $name: Shift
    - key: Delete
      $name: Key
      $description: >-
        Key name (e.g. Delete, L, Pause). Leave empty to disable.
    $name: Soft Lockscreen
    $description: >-
      Global shortcut to trigger Windows' genuine Modern Standby soft lockscreen
      without turning off the display (default: Win + Delete).
  - slideToShutdown:
    - win: true
      $name: Win
    - ctrl: false
      $name: Ctrl
    - alt: false
      $name: Alt
    - shift: false
      $name: Shift
    - key: "/"
      $name: Key
      $description: >-
        Key name (e.g. "/" for Numpad divide, "OEM/" for main slash). Leave
        empty to disable.
    $name: Slide to Shutdown
    $description: >-
      Global shortcut to trigger Winlogon's native Slide to Shutdown UI
      (default: Win + Numpad /).
  - mediaPlayPause:
    - win: true
      $name: Win
    - ctrl: false
      $name: Ctrl
    - alt: false
      $name: Alt
    - shift: false
      $name: Shift
    - key: VolumeMute
      $name: Key
      $description: >-
        Key name (e.g. VolumeMute, Mute, F8). Leave empty to disable.
    $name: Media Play/Pause (remap)
    $description: >-
      Winlogon-level shortcut that sends Media Play/Pause (default: Win +
      VolumeMute).
  - mediaPrevTrack:
    - win: true
      $name: Win
    - ctrl: false
      $name: Ctrl
    - alt: false
      $name: Alt
    - shift: false
      $name: Shift
    - key: VolumeDown
      $name: Key
      $description: >-
        Key name (e.g. VolumeDown, VolDown, F7). Leave empty to disable.
    $name: Media Previous Track (remap)
    $description: >-
      Winlogon-level shortcut that sends Media Previous Track (default: Win +
      VolumeDown).
  - mediaNextTrack:
    - win: true
      $name: Win
    - ctrl: false
      $name: Ctrl
    - alt: false
      $name: Alt
    - shift: false
      $name: Shift
    - key: VolumeUp
      $name: Key
      $description: >-
        Key name (e.g. VolumeUp, VolUp, F9). Leave empty to disable.
    $name: Media Next Track (remap)
    $description: >-
      Winlogon-level shortcut that sends Media Next Track (default: Win +
      VolumeUp).
  - rotateLandscape:
    - win: false
      $name: Win
    - ctrl: true
      $name: Ctrl
    - alt: true
      $name: Alt
    - shift: false
      $name: Shift
    - key: Up
      $name: Key
      $description: >-
        Key name (e.g. Up, F1). Leave empty to disable.
    $name: Rotate Screen - Landscape (0 deg)
    $description: >-
      Rotate primary display to Landscape (0 deg, DMDO_DEFAULT) with Windows'
      native DWM rotation animation (default: Ctrl + Alt + Up).
  - rotatePortrait:
    - win: false
      $name: Win
    - ctrl: true
      $name: Ctrl
    - alt: true
      $name: Alt
    - shift: false
      $name: Shift
    - key: Left
      $name: Key
      $description: >-
        Key name (e.g. Left, F2). Leave empty to disable.
    $name: Rotate Screen - Portrait (90 deg)
    $description: >-
      Rotate primary display to Portrait (90 deg, DMDO_90) with Windows'
      native DWM rotation animation (default: Ctrl + Alt + Left).
  - rotateLandscapeFlipped:
    - win: false
      $name: Win
    - ctrl: true
      $name: Ctrl
    - alt: true
      $name: Alt
    - shift: false
      $name: Shift
    - key: Down
      $name: Key
      $description: >-
        Key name (e.g. Down, F3). Leave empty to disable.
    $name: Rotate Screen - Landscape Flipped (180 deg)
    $description: >-
      Rotate primary display to Landscape Flipped (180 deg, DMDO_180) with
      Windows' native DWM rotation animation (default: Ctrl + Alt + Down).
  - rotatePortraitFlipped:
    - win: false
      $name: Win
    - ctrl: true
      $name: Ctrl
    - alt: true
      $name: Alt
    - shift: false
      $name: Shift
    - key: Right
      $name: Key
      $description: >-
        Key name (e.g. Right, F4). Leave empty to disable.
    $name: Rotate Screen - Portrait Flipped (270 deg)
    $description: >-
      Rotate primary display to Portrait Flipped (270 deg, DMDO_270) with
      Windows' native DWM rotation animation (default: Ctrl + Alt + Right).
  - customRemaps:
    - - shortcut:
        - win: false
          $name: Win
        - ctrl: false
          $name: Ctrl
        - alt: false
          $name: Alt
        - shift: false
          $name: Shift
        - key: ""
          $name: Key
          $description: >-
            Trigger key (e.g. "+", "=", "-", VolumeMute, F1, Space, 0xB3).
        $name: Trigger Shortcut
      - target:
        - win: false
          $name: Win
        - ctrl: false
          $name: Ctrl
        - alt: false
          $name: Alt
        - shift: false
          $name: Shift
        - key: ""
          $name: Key
          $description: >-
            Key to send (e.g. MediaPlayPause, MediaPrevTrack, MediaNextTrack,
            MediaStop, VolumeMute, Esc, F5, "+").
        $name: Target Key / Shortcut
    $name: Custom Key Remaps (Keyboard Manager)
    $description: >-
      Additional Winlogon-level shortcut-to-key remappings (click + to add
      more). Works on Desktop, Lock Screen, Soft Lockscreen, Sign-in, and UAC.
  $name: Hotkeys & Key Remapping
  $description: >-
    Centralized Winlogon-level hotkeys and Keyboard Manager remaps using
    explicit modifier toggles and key names (no "+" delimiter ambiguity).
- screenOff:
  - method: nativeIdleNoSleep
    $name: Screen Off method
    $description: >-
      Choose how Screen Off powers down the display. "Native Idle Without Sleep"
      uses umpo.dll in-memory VIDEOIDLE so Modern Standby keeps audio/downloads
      alive; "Native Instant Screen Off" calls NtPowerInformation(ScreenOff)
      directly.
    $options:
    - nativeIdleNoSleep: Native Idle Without Sleep (umpo ALPC, no Sleep)
    - nativeScreenOff: Native Instant Screen Off (NtPowerInformation ScreenOff)
  - idleSeconds: 1
    $name: Temporary VIDEOIDLE timeout (seconds)
    $description: >-
      In-memory VIDEOIDLE value (1 to 60 seconds) used when "Native Idle Without
      Sleep" is selected. Restored automatically as soon as the panel turns off.
  - overrideDisplayRequests: false
    $name: Override display keep-awake requests (non-native, e.g. PowerToys Awake)
    $description: >-
      Temporarily suppress active ES_DISPLAY_REQUIRED holds in kernel RAM via
      GUID_ALLOW_DISPLAY_REQUIRED=0 during "Native Idle Without Sleep", then
      restore them automatically when the display wakes.
  - lockOnScreenOff: false
    $name: Lock workstation after display turns off
    $description: >-
      Silently lock the workstation in the dark once the display powers off
      (requiring PIN/Windows Hello on wake).
  - handleLidClose: false
    $name: Turn off display on lid close
    $description: >-
      Trigger Screen Off using the selected method when the laptop lid closes.
      Requires Windows' native lid-close action to be set to "Do nothing".
  - instantBlackout: false
    $name: Instant blackout overlay (non-native)
    $description: >-
      Show a temporary pitch-black topmost overlay during the idle handoff in
      "Native Idle Without Sleep" mode until the panel hardware powers off.
  $name: Screen Off Options
- softLock:
  - signInAfterSeconds: "300"
    $name: Soft-lock duration before real lock
    $description: >-
      How long Windows keeps the soft lockscreen dismissible without signing in
      before escalating to a real lock.
    $options:
    - "60": 1 minute
    - "180": 3 minutes
    - "300": 5 minutes
    - "900": 15 minutes
    - "indefinite": Indefinite (never escalate to real lock)
  - applyToAllDisplayOff: false
    $name: Apply duration to all display-off / idle soft-locks
    $description: >-
      When disabled (default), the duration above applies only to the Soft
      Lockscreen hotkey. When enabled, it overrides Windows' DelayLock interval
      for natural display-off timeouts, Screen Off, and lid close too.
  - secureDesktopFallback: "off"
    $name: Use LogonUI secure desktop for Lock Screen (Windows 10/11, non-native)
    $description: >-
      Non-native override (default: off). On Windows 10/11, Soft Lockscreen
      normally launches LockApp.exe and escalates to a real lock if explorer.exe
      is not running or LockApp is removed. Fallback switches to LogonUI's
      built-in secure-desktop DelayLock (no password) when LockApp/explorer is
      unavailable or when LogonUI Tweaks has LogonUI's own lock screen enabled;
      Always forces Windows 8-style LogonUI soft lock; Always (soft + real
      locks) also routes Win+L / hard locks straight to LogonUI's secure
      desktop.
    $options:
    - "off": Stock Windows behavior (LockApp only, default)
    - fallback: Non-native automatic fallback (LockApp/explorer missing or LogonUI lock screen enabled)
    - always: Non-native always use LogonUI's own lock screen for Soft Lockscreen (Windows 8 style)
    - alwaysAllLocks: Non-native always use LogonUI's own lock screen for soft and real locks
  $name: Soft Lockscreen Options
- powerButton:
  - enable: false
    $name: Enable ACPI power button multi-tap actions
    $description: >-
      Listen to Microsoft-Windows-Kernel-Acpi ETW (Event ID 24) for Control
      Method (PNP0C0C) power button presses and map single/double/triple taps
      to custom actions. Requires Windows' native power-button action to be set
      to "Do nothing" (PBUTTONACTION = 0).
  - tapWindowMs: 600
    $name: Multi-tap window (milliseconds)
    $description: >-
      Maximum interval (200 to 2500 ms) between consecutive power button presses
      to count as a double or triple press.
  - singlePress: screenOff
    $name: Single press action
    $options:
    - none: Do nothing
    - screenOff: Screen Off
    - turnOffDisplay: Turn off the display
    - softLock: Soft Lockscreen
    - slideToShutdown: Slide to Shutdown
    - sleep: Sleep
    - hibernate: Hibernate
    - shutdown: Shut down
    - bsod: Manual BSoD (0xDEADDEAD)
  - doublePress: slideToShutdown
    $name: Double press action
    $options:
    - none: Do nothing
    - screenOff: Screen Off
    - turnOffDisplay: Turn off the display
    - softLock: Soft Lockscreen
    - slideToShutdown: Slide to Shutdown
    - sleep: Sleep
    - hibernate: Hibernate
    - shutdown: Shut down
    - bsod: Manual BSoD (0xDEADDEAD)
  - triplePress: none
    $name: Triple press action
    $options:
    - none: Do nothing
    - screenOff: Screen Off
    - turnOffDisplay: Turn off the display
    - softLock: Soft Lockscreen
    - slideToShutdown: Slide to Shutdown
    - sleep: Sleep
    - hibernate: Hibernate
    - shutdown: Shut down
    - bsod: Manual BSoD (0xDEADDEAD)
  - chordEnable: false
    $name: Enable power button chording (leader key)
    $description: >-
      Ideal for laptops whose firmware requires a long-press for the power
      button (e.g. Lenovo IdeaPad). Tap #1 arms the chord keys immediately while
      still allowing double/triple presses during the multi-tap window (if
      multi-tap is enabled). After the multi-tap window expires (or immediately
      when double/triple press are None), pressing the power button again or
      Escape cancels the chord; letting the window expire runs the Single press
      action.
  - chordWindowMs: 3000
    $name: Chord window (milliseconds)
    $description: >-
      How long (500 to 15000 ms, default 3000 ms) to wait for a chord key after
      the power button press is detected.
  - chordShowNotification: true
    $name: Show on-screen notification during chord window
    $description: >-
      Display a compact non-activating OSD banner in the bottom-right corner
      while the chord window is active so you know immediately when to press a
      chord key.
  - chords:
    - - key: "*"
        $name: Chord Key
        $description: >-
          Key or combo to press during the chord window (e.g. "*", Delete, "/",
          Up, Left, Down, Right, L, S, Space, VolumeUp, F1, Ctrl+L).
      - action: screenOff
        $name: Action
        $options:
        - none: Do nothing
        - cancel: Cancel chord window
        - screenOff: Screen Off
        - turnOffDisplay: Turn off the display
        - softLock: Soft Lockscreen
        - slideToShutdown: Slide to Shutdown
        - sleep: Sleep
        - hibernate: Hibernate
        - shutdown: Shut down
        - bsod: Manual BSoD (0xDEADDEAD)
        - rotateLandscape: Rotate Landscape (0 deg)
        - rotatePortrait: Rotate Portrait (90 deg)
        - rotateLandscapeFlipped: Rotate Landscape Flipped (180 deg)
        - rotatePortraitFlipped: Rotate Portrait Flipped (270 deg)
    - - key: Delete
        $name: Chord Key
      - action: softLock
        $name: Action
        $options:
        - none: Do nothing
        - cancel: Cancel chord window
        - screenOff: Screen Off
        - turnOffDisplay: Turn off the display
        - softLock: Soft Lockscreen
        - slideToShutdown: Slide to Shutdown
        - sleep: Sleep
        - hibernate: Hibernate
        - shutdown: Shut down
        - bsod: Manual BSoD (0xDEADDEAD)
        - rotateLandscape: Rotate Landscape (0 deg)
        - rotatePortrait: Rotate Portrait (90 deg)
        - rotateLandscapeFlipped: Rotate Landscape Flipped (180 deg)
        - rotatePortraitFlipped: Rotate Portrait Flipped (270 deg)
    - - key: "/"
        $name: Chord Key
      - action: slideToShutdown
        $name: Action
        $options:
        - none: Do nothing
        - cancel: Cancel chord window
        - screenOff: Screen Off
        - turnOffDisplay: Turn off the display
        - softLock: Soft Lockscreen
        - slideToShutdown: Slide to Shutdown
        - sleep: Sleep
        - hibernate: Hibernate
        - shutdown: Shut down
        - bsod: Manual BSoD (0xDEADDEAD)
        - rotateLandscape: Rotate Landscape (0 deg)
        - rotatePortrait: Rotate Portrait (90 deg)
        - rotateLandscapeFlipped: Rotate Landscape Flipped (180 deg)
        - rotatePortraitFlipped: Rotate Portrait Flipped (270 deg)
    - - key: Up
        $name: Chord Key
      - action: rotateLandscape
        $name: Action
        $options:
        - none: Do nothing
        - cancel: Cancel chord window
        - screenOff: Screen Off
        - turnOffDisplay: Turn off the display
        - softLock: Soft Lockscreen
        - slideToShutdown: Slide to Shutdown
        - sleep: Sleep
        - hibernate: Hibernate
        - shutdown: Shut down
        - bsod: Manual BSoD (0xDEADDEAD)
        - rotateLandscape: Rotate Landscape (0 deg)
        - rotatePortrait: Rotate Portrait (90 deg)
        - rotateLandscapeFlipped: Rotate Landscape Flipped (180 deg)
        - rotatePortraitFlipped: Rotate Portrait Flipped (270 deg)
    - - key: Left
        $name: Chord Key
      - action: rotatePortrait
        $name: Action
        $options:
        - none: Do nothing
        - cancel: Cancel chord window
        - screenOff: Screen Off
        - turnOffDisplay: Turn off the display
        - softLock: Soft Lockscreen
        - slideToShutdown: Slide to Shutdown
        - sleep: Sleep
        - hibernate: Hibernate
        - shutdown: Shut down
        - bsod: Manual BSoD (0xDEADDEAD)
        - rotateLandscape: Rotate Landscape (0 deg)
        - rotatePortrait: Rotate Portrait (90 deg)
        - rotateLandscapeFlipped: Rotate Landscape Flipped (180 deg)
        - rotatePortraitFlipped: Rotate Portrait Flipped (270 deg)
    - - key: Down
        $name: Chord Key
      - action: rotateLandscapeFlipped
        $name: Action
        $options:
        - none: Do nothing
        - cancel: Cancel chord window
        - screenOff: Screen Off
        - turnOffDisplay: Turn off the display
        - softLock: Soft Lockscreen
        - slideToShutdown: Slide to Shutdown
        - sleep: Sleep
        - hibernate: Hibernate
        - shutdown: Shut down
        - bsod: Manual BSoD (0xDEADDEAD)
        - rotateLandscape: Rotate Landscape (0 deg)
        - rotatePortrait: Rotate Portrait (90 deg)
        - rotateLandscapeFlipped: Rotate Landscape Flipped (180 deg)
        - rotatePortraitFlipped: Rotate Portrait Flipped (270 deg)
    - - key: Right
        $name: Chord Key
      - action: rotatePortraitFlipped
        $name: Action
        $options:
        - none: Do nothing
        - cancel: Cancel chord window
        - screenOff: Screen Off
        - turnOffDisplay: Turn off the display
        - softLock: Soft Lockscreen
        - slideToShutdown: Slide to Shutdown
        - sleep: Sleep
        - hibernate: Hibernate
        - shutdown: Shut down
        - bsod: Manual BSoD (0xDEADDEAD)
        - rotateLandscape: Rotate Landscape (0 deg)
        - rotatePortrait: Rotate Portrait (90 deg)
        - rotateLandscapeFlipped: Rotate Landscape Flipped (180 deg)
        - rotatePortraitFlipped: Rotate Portrait Flipped (270 deg)
    $name: Power Button Chords
    $description: >-
      Key-to-action mappings active during the power button chord window
      (defaults mirror the main hotkeys: * Screen Off, Delete Soft Lock, / Slide
      to Shutdown, Arrow keys Rotate). Escape or a second power button press
      after the multi-tap window cancels.
  $name: Power Button Multi-Tap & Chording (ACPI ETW)
- screenRotation:
  - animate: true
    $name: Native DWM rotation animation
    $description: >-
      Trigger dwm.exe's native sensor-rotation transition around
      ChangeDisplaySettingsExW (requires dwm.exe in Windhawk's Process
      inclusion list). Disable to rotate immediately without animation.
  - persistToRegistry: false
    $name: Save orientation permanently (CDS_UPDATEREGISTRY)
    $description: >-
      Off by default so a reboot always restores your saved orientation if
      you rotate accidentally. Enable to persist across reboots.
  - skipIfAlreadyOriented: true
    $name: Skip if already in target orientation
    $description: >-
      Ignore the hotkey when the primary display is already at the requested
      orientation.
  $name: Screen Rotation (DWM)
- secureDesktopAutoLaunch:
  - enabled: false
    $name: Enable Secure Desktop auto-launch
    $description: >-
      Automatically launches configured programs on WinSta0\Winlogon (or another
      desktop) in response to session events directly from winlogon.exe—replaces
      the standalone SecureDesktopLauncher service. Off by default.
  - desktop: 'WinSta0\Winlogon'
    $name: Default target desktop
    $description: >-
      Desktop name passed to STARTUPINFO.lpDesktop when a program row leaves
      Target desktop override empty (default: WinSta0\Winlogon).
  - launchSpacingMs: 3000
    $name: Launch cooldown (milliseconds)
    $description: >-
      Minimum interval between consecutive auto-launches of the same program
      (0 to 60000 ms). Prevents duplicate bursts across back-to-back events.
  - startOnInit: true
    $name: Launch on Winlogon / mod startup
  - startOnLogon: true
    $name: Launch on session logon
  - startOnLock: true
    $name: Launch on session lock
  - startOnUnlock: false
    $name: Launch on session unlock
  - startOnConsoleConnect: false
    $name: Launch on console connect
  - startOnRemoteConnect: false
    $name: Launch on remote (RDP) connect
  - includeUsers: ""
    $name: Include users (optional filter)
    $description: >-
      Comma- or semicolon-separated list of allowed usernames or DOMAIN\User
      patterns (* and ? wildcards supported). Leave empty to match all users.
  - excludeUsers: ""
    $name: Exclude users (optional filter)
    $description: >-
      Comma- or semicolon-separated list of excluded usernames or DOMAIN\User
      patterns (* and ? wildcards supported).
  - restrictToTrustedLocations: false
    $name: Restrict targets to Windows / Program Files (opt-in hardening)
    $description: >-
      Opt-in path check: refuses executables or working directories outside
      %SystemRoot%, %ProgramFiles%, or %ProgramFiles(x86)%, or paths with
      reparse points or alternate data streams. Off by default.
  - terminateOnUnload: true
    $name: Terminate launched processes when mod unloads
    $description: >-
      Assigns launched processes to a KILL_ON_JOB_CLOSE Job object so they
      cleanly stop when Winlogon Tweaks unloads or restarts.
  - programs:
    - - enabled: false
        $name: Enabled
        $description: Toggle this program on or off without deleting it.
      - name: Example
        $name: Program name
        $description: Identifier used in logs and the {ProgramName} argument token.
      - path: ""
        $name: Executable path
        $description: >-
          Full path to the executable (supports %ENVIRONMENT_VARIABLES%, e.g.
          %SystemRoot%\System32\cmd.exe). Empty rows are ignored.
      - arguments: ""
        $name: Arguments
        $description: >-
          Optional command-line arguments. Supports {ProgramName}, {SessionId},
          {UserName}, {Domain}, and {Account} tokens.
      - workingDirectory: ""
        $name: Working directory
        $description: Optional working directory (defaults to the executable's folder).
      - desktop: ""
        $name: Target desktop override
        $description: Optional desktop override (leave empty to inherit Default target desktop).
      - preventDuplicate: true
        $name: Prevent duplicate instance
        $description: Skips launching if a previous instance started by this row is still running.
      - showWindow: noActivate
        $name: Window state
        $options:
        - noActivate: Normal (no activate)
        - normal: Normal
        - minimized: Minimized
        - maximized: Maximized
        - hidden: Hidden
    $name: Auto-launch programs
    $description: >-
      Programs launched as LocalSystem from winlogon.exe on matching session
      events. Only list trusted executables.
  $name: Secure Desktop Auto-Launch (not Windows behaviour)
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

#include <evntrace.h>
#include <evntcons.h>
#include <powrprof.h>
#include <sddl.h>
#include <wtsapi32.h>

#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <cwctype>
#include <string>
#include <vector>

namespace {

// ---------------------------------------------------------------------------
// Power GUIDs (local constants; no extra UUID lib required)
// ---------------------------------------------------------------------------

// {7516b95f-f776-4464-8c53-06167f40cc99} — GUID_VIDEO_SUBGROUP
constexpr GUID kGuidVideoSubgroup = {
    0x7516b95f, 0xf776, 0x4464,
    {0x8c, 0x53, 0x06, 0x16, 0x7f, 0x40, 0xcc, 0x99}};

// {3c0bc021-c8a8-4e07-a973-6b14cbcb2b7e} — GUID_VIDEO_POWERDOWN_TIMEOUT
constexpr GUID kGuidVideoPowerdownTimeout = {
    0x3c0bc021, 0xc8a8, 0x4e07,
    {0xa9, 0x73, 0x6b, 0x14, 0xcb, 0xcb, 0x2b, 0x7e}};

// {238c9fa8-0aad-41ed-83f4-97be242c8f20} — GUID_SLEEP_SUBGROUP
constexpr GUID kGuidSleepSubgroup = {
    0x238c9fa8, 0x0aad, 0x41ed,
    {0x83, 0xf4, 0x97, 0xbe, 0x24, 0x2c, 0x8f, 0x20}};

// {a9ceb8da-cd46-44fb-a98b-02af69de4623} — GUID_ALLOW_DISPLAY_REQUIRED
constexpr GUID kGuidAllowDisplayRequired = {
    0xa9ceb8da, 0xcd46, 0x44fb,
    {0xa9, 0x8b, 0x02, 0xaf, 0x69, 0xde, 0x46, 0x23}};

// {6fe69556-704a-47a0-8f24-c28d936fda47} — GUID_CONSOLE_DISPLAY_STATE
constexpr GUID kGuidConsoleDisplayState = {
    0x6fe69556, 0x704a, 0x47a0,
    {0x8f, 0x24, 0xc2, 0x8d, 0x93, 0x6f, 0xda, 0x47}};

// {ba3e0f4d-b817-4094-a2d1-d56379e6a0f3} — GUID_LIDSWITCH_STATE_CHANGE
constexpr GUID kGuidLidSwitchStateChange = {
    0xba3e0f4d, 0xb817, 0x4094,
    {0xa2, 0xd1, 0xd5, 0x63, 0x79, 0xe6, 0xa0, 0xf3}};

// {c514638f-7723-485b-bcfc-96565d735d4a} — Microsoft-Windows-Kernel-Acpi
constexpr GUID kGuidKernelAcpiProvider = {
    0xc514638f, 0x7723, 0x485b,
    {0xbc, 0xfc, 0x96, 0x56, 0x5d, 0x73, 0x5d, 0x4a}};

constexpr GUID kGuidPowerModeNone = {0, 0, 0, {0, 0, 0, 0, 0, 0, 0, 0}};

// ---------------------------------------------------------------------------
// Constants, IPC & Centralized Hotkey Types
// ---------------------------------------------------------------------------

constexpr wchar_t kPipeName[] = L"\\\\.\\pipe\\WinlogonTweaksUmpoPipe";
constexpr wchar_t kPipeSddl[] = L"D:(A;;GA;;;SY)";  // LocalSystem only
constexpr wchar_t kDwmPipePrefix[] = L"\\\\.\\pipe\\WinlogonTweaksDwmPipe_";
constexpr wchar_t kDwmPipeSddl[] = L"D:(A;;GA;;;SY)(A;;GA;;;OW)";  // LocalSystem + DWM owner
constexpr UINT32 kMilCmdNotifyRotationModeChange = 0x40000038u;
constexpr UINT32 kMilCmdNotifyRotationModeChangeWin8 = 0x4000003Eu;
constexpr ULONGLONG kDwmRotationFailsafeMs = 5000ULL;

constexpr wchar_t kControlWindowClass[] = L"WinlogonTweaks.ControlWindow";
constexpr wchar_t kBlackoutWindowClass[] = L"WinlogonTweaks.BlackoutWindow";
constexpr wchar_t kChordOsdWindowClass[] = L"WinlogonTweaks.ChordOsdWindow";
constexpr wchar_t kExternalTriggerMsgName[] =
    L"WindhawkScreenOffNoSleep_Trigger";

constexpr int kHotkeyIdBase = 0x5700;
constexpr int kChordHotkeyIdBase = 0x5800;
constexpr int kChordCancelHotkeyId = 0x587F;
constexpr UINT kMsgReloadSettings = WM_APP + 1;
constexpr UINT kMsgLockscreenHotkey = WM_APP + 2;
constexpr UINT kMsgSoftLockState = WM_APP + 3;
constexpr UINT kMsgPowerButtonTap = WM_APP + 4;
constexpr UINT_PTR kTimerWaitKeyRelease = 1;
constexpr UINT_PTR kTimerWatchdog = 2;
constexpr UINT_PTR kTimerPowerButtonTap = 3;
constexpr UINT_PTR kTimerPowerButtonFlushGrace = 4;
constexpr UINT_PTR kTimerPowerButtonChord = 5;
constexpr DWORD kPowerBtnFlushGraceMs = 50;

constexpr USHORT kAcpiEventButtonNotification = 24;
constexpr ULONGLONG kAcpiButtonKeyword = 0x8000000000000001ULL;
constexpr DWORD kSysButtonPowerFlag = 0x00000001u;
constexpr DWORD kSysButtonWakeFlag = 0x80000000u;
constexpr ULONGLONG kPowerBtnDebounceMs = 80;

constexpr DWORD kKeyReleasePollMs = 40;
constexpr DWORD kMaxKeyReleaseWaitMs = 1000;
constexpr DWORD kDisplayReqSettleMs = 40;
constexpr ULONGLONG kWakeGuardMs = 1500;
constexpr DWORD kDesktopRetryMs = 500;

constexpr DWORD kFallbackDisplayOffSignal = 0x22;
constexpr DWORD kMaxSignalTableScan = 64;
constexpr DWORD kOverrideExpiryMs = 5000;
constexpr DWORD kIndefiniteDelaySeconds = 2147483;
constexpr DWORD kAccessNotifySlideToShutdown = static_cast<DWORD>(-7);

constexpr ULONG kPowerInfoScreenOff = 73;
constexpr ULONG_PTR kInjectedKeyExtraInfo = 0x574C544B;  // 'WLTK'

enum class Role {
    None,
    UmpoHost,
    Winlogon,
    Dwm,
};

enum class ScreenOffMethod : uint32_t {
    NativeIdleNoSleep = 0,
    NativeScreenOff = 1,
};

enum class PipeCmd : uint32_t {
    Trigger = 1,
    RestoreTimeout = 2,
    RestoreAll = 3,
};

enum class DwmPipeCmd : uint32_t {
    EnterRotation = 1,
    ExitRotation = 2,
};

enum class HotkeyAction {
    ScreenOff,
    SoftLock,
    SlideToShutdown,
    SendKey,
    RotateLandscape,
    RotatePortrait,
    RotateLandscapeFlipped,
    RotatePortraitFlipped,
};

enum class PowerButtonAction : uint32_t {
    None = 0,
    ScreenOff = 1,
    SoftLock = 2,
    SlideToShutdown = 3,
    Sleep = 4,
    Hibernate = 5,
    Shutdown = 6,
    Bsod = 7,
    TurnOffDisplay = 8,
    Cancel = 9,
    RotateLandscape = 10,
    RotatePortrait = 11,
    RotateLandscapeFlipped = 12,
    RotatePortraitFlipped = 13,
};

struct PowerButtonChord {
    int id = 0;
    UINT mods = 0;
    UINT vk = 0;
    std::wstring keyLabel;
    PowerButtonAction action = PowerButtonAction::None;
};

struct RegisteredHotkey {
    int id = 0;
    std::wstring label;
    std::wstring spec;
    UINT mods = 0;
    UINT vk = 0;
    HotkeyAction action = HotkeyAction::ScreenOff;
    UINT targetMods = 0;
    UINT targetVk = 0;
    bool waitForRelease = true;
};

#pragma pack(push, 1)
struct PipeRequest {
    uint32_t cmd;
    DWORD targetIdleSeconds;
    DWORD origAcTimeout;
    DWORD origDcTimeout;
    DWORD origAllowDisplayAc;
    DWORD origAllowDisplayDc;
    uint32_t overrideDisplayReq;
};

struct PipeReply {
    uint32_t ok;
    LONG ntStatus;
};

struct DwmPipeRequest {
    uint32_t cmd;
};

struct DwmPipeReply {
    uint32_t ok;
    LONG hr;
};

struct MilCmdNotifyRotationModeChange {
    UINT32 type;       // 0x40000038 (MILCMD_DWM_REDIRECTION_NOTIFYROTATIONMODECHANGE)
    UINT32 fEntering;  // 1 = capture/PreTransition, 0 = Start/PostTransition
};

// Exact x64 PORT_MESSAGE (0x28) + UMPO_POLICY_MSG (0x4A + 4 = 0x4E) layout
// verified on Windows 10 19041, Windows 11 22621, and Windows 11 26100/26200.
struct UmpoPolicyAlpcMessage {
    USHORT dataLength;        // 0x00: 0x4E
    USHORT totalLength;       // 0x02: 0x76
    USHORT type;              // 0x04: 0
    USHORT dataInfoOffset;    // 0x06: 0
    ULONGLONG clientId[2];    // 0x08..0x17
    ULONG messageId;          // 0x18
    ULONG pad0;               // 0x1C
    ULONGLONG clientViewSize; // 0x20
    // Payload at +0x28:
    ULONG msgType;            // +0x00: 4 (UMPO_MSG_POLICY_CHANGE)
    ULONG pad1;               // +0x04: 0
    ULONG version;            // +0x08: 1
    GUID powerModeGuid;       // +0x0C: GUID_POWER_MODE_NONE
    GUID settingGuid;         // +0x1C: setting GUID
    GUID subgroupGuid;        // +0x2C: subgroup GUID
    ULONG acDc;               // +0x3C: 0 = AC, 1 = DC
    ULONG dataSize;           // +0x40: 4
    ULONG data;               // +0x44: DWORD value
    BYTE trailingPad[6];      // +0x48..0x4D (total payload = 0x4E)
};
#pragma pack(pop)

static_assert(offsetof(UmpoPolicyAlpcMessage, msgType) == 0x28,
              "PORT_MESSAGE header must be 0x28 bytes on x64");
static_assert(offsetof(UmpoPolicyAlpcMessage, data) == 0x28 + 0x44,
              "UMPO_POLICY_MSG data offset must be +0x44");
static_assert(sizeof(UmpoPolicyAlpcMessage) == 0x28 + 0x4E,
              "UmpoPolicyAlpcMessage total size must be 0x76");

// Exact x64 Windows 8.0/8.1 UMPO_MSG policy payload passed to exported
// UmpoAlpcSendPowerMessage(const void* payload, ULONG payloadSize), verified
// from Windows 8.0 umpo.dll (0x180004660, 0x180004e73..0x180004fbc).
// UmpoAlpcSendPowerMessage wraps this payload in a 0x28-byte PORT_MESSAGE
// (DataLength = 0x3E, TotalLength = 0x66) and sends it over UMPO's ALPC port.
#pragma pack(push, 1)
struct UmpoWin8PolicyPayload {
    ULONG msgType;        // +0x00: 4 (UMPO_MSG_POLICY_CHANGE)
    ULONG pad1;           // +0x04: 0
    ULONG version;        // +0x08: 1
    GUID settingGuid;     // +0x0C: setting GUID
    ULONG acDc;           // +0x1C: 0 = AC, 1 = DC
    ULONG dataSize;       // +0x20: 4
    ULONG data;           // +0x24: DWORD value
    BYTE trailingPad[22]; // +0x28..0x3D (total payload = 0x3E)
};
#pragma pack(pop)

static_assert(offsetof(UmpoWin8PolicyPayload, settingGuid) == 0x0C,
              "UmpoWin8PolicyPayload settingGuid offset must be +0x0C");
static_assert(offsetof(UmpoWin8PolicyPayload, acDc) == 0x1C,
              "UmpoWin8PolicyPayload acDc offset must be +0x1C");
static_assert(offsetof(UmpoWin8PolicyPayload, data) == 0x24,
              "UmpoWin8PolicyPayload data offset must be +0x24");
static_assert(sizeof(UmpoWin8PolicyPayload) == 0x3E,
              "UmpoWin8PolicyPayload total size must be 0x3E");

using UmpoAlpcSendPortMessage_t = LONG(NTAPI*)(void* portMessage);
using UmpoAlpcSendPowerMessage_t = LONG(NTAPI*)(const void* payload,
                                                ULONG payloadSize);
using NtPowerInformation_t = LONG(NTAPI*)(ULONG informationLevel,
                                          PVOID inputBuffer,
                                          ULONG inputBufferLength,
                                          PVOID outputBuffer,
                                          ULONG outputBufferLength);
using WlStateMachineSetSignal_t = DWORD(WINAPI*)(DWORD signalId,
                                                 void* signalData);
using WlLockGetDelayLock_t = void(WINAPI*)(void* globalContext,
                                           DWORD* outInterval);
using WlAccessibilityOnWin32KMessage_t = BOOL(WINAPI*)(void* globalContext,
                                                       DWORD messageCode);
using WLGeneric_DelayLock_Execute_t = DWORD(WINAPI*)(void* callContext);
using WLGeneric_DelayLock_Exit_t = void(WINAPI*)(void* callContext);
using GetLockScreenDesktop_t = DWORD(WINAPI*)(void* sessionThis,
                                              void* globalContext);
using UdwmProcessAsyncDwmMessage_t = HRESULT(WINAPI*)(void* pThis,
                                                      UINT32 dwmCmd,
                                                      const void* pvData,
                                                      UINT32 cbData,
                                                      bool bFlag);

enum class SoftLockSecureDesktopMode : uint32_t {
    Fallback = 0,
    Always = 1,
    AlwaysAllLocks = 2,
    Off = 3,
};

// ---------------------------------------------------------------------------
// Shared Globals
// ---------------------------------------------------------------------------

Role g_role = Role::None;
std::atomic<uint32_t> g_screenOffMethod{
    static_cast<uint32_t>(ScreenOffMethod::NativeIdleNoSleep)};
std::atomic<DWORD> g_screenOffIdleSeconds{1};
std::atomic<bool> g_overrideDisplayRequests{false};
std::atomic<bool> g_lockOnScreenOff{false};
std::atomic<bool> g_handleLidClose{false};
std::atomic<bool> g_powerButtonEnable{false};
std::atomic<DWORD> g_powerButtonTapWindowMs{600};
std::atomic<uint32_t> g_powerButtonSingleAction{
    static_cast<uint32_t>(PowerButtonAction::ScreenOff)};
std::atomic<uint32_t> g_powerButtonDoubleAction{
    static_cast<uint32_t>(PowerButtonAction::SlideToShutdown)};
std::atomic<uint32_t> g_powerButtonTripleAction{
    static_cast<uint32_t>(PowerButtonAction::None)};
std::atomic<bool> g_powerButtonChordEnable{false};
std::atomic<DWORD> g_powerButtonChordWindowMs{3000};
std::atomic<bool> g_powerButtonChordOsd{true};
std::vector<PowerButtonChord> g_powerButtonChords;
std::vector<int> g_activeChordHotkeyIds;
bool g_powerChordActive = false;
bool g_powerChordInTapPhase = false;
HWND g_chordOsdHwnd = nullptr;
std::wstring g_chordOsdTitle;
std::wstring g_chordOsdHint;
std::atomic<bool> g_instantBlackout{false};
std::atomic<DWORD> g_softLockDelaySeconds{300};
std::atomic<bool> g_softLockApplyAll{false};
std::atomic<uint32_t> g_softLockSecureDesktopMode{
    static_cast<uint32_t>(SoftLockSecureDesktopMode::Off)};
std::atomic<bool> g_rotateAnimate{true};
std::atomic<bool> g_rotatePersist{false};
std::atomic<bool> g_rotateSkipIfSame{true};
std::atomic<bool> g_rotationInProgress{false};

wh_common::HookDrainState g_hookDrain;
std::atomic<bool> g_unhooking{false};
std::atomic<bool> g_workerThreadTimedOut{false};
std::atomic<bool> g_inFlightDrainTimedOut{false};

HINSTANCE GetModInstance() {
    HMODULE mod = nullptr;
    GetModuleHandleExW(
        GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
            GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(&GetModInstance), &mod);
    return mod ? mod : GetModuleHandleW(nullptr);
}

ATOM RegisterModWindowClass(const WNDCLASSEXW& wc) {
    ATOM atom = RegisterClassExW(&wc);
    if (!atom && GetLastError() == ERROR_CLASS_ALREADY_EXISTS) {
        UnregisterClassW(wc.lpszClassName, wc.hInstance);
        atom = RegisterClassExW(&wc);
    }
    return atom;
}
HANDLE g_stopEvent = nullptr;
HANDLE g_workerThread = nullptr;

// dwm.exe (uDWM.dll) state
UdwmProcessAsyncDwmMessage_t g_pUdwmProcessAsyncOriginal = nullptr;
std::atomic<void*> g_pDwmWindowList{nullptr};
std::atomic<DWORD> g_dwmMessageThreadId{0};
std::atomic<int> g_dwmHooksInFlight{0};
SRWLOCK g_dwmMarshalLock = SRWLOCK_INIT;
struct DwmRotationMarshalState {
    bool pending = false;
    bool entering = false;
    HRESULT hr = E_PENDING;
    HANDLE doneEvent = nullptr;
    uint64_t requestId = 0;
    uint64_t nextRequestId = 0;
};
DwmRotationMarshalState g_dwmRotationMarshal{};
std::atomic<bool> g_dwmRotationPending{false};
std::atomic<uint64_t> g_dwmAsyncMsgCount{0};

// svchost (umpo.dll) state
UmpoAlpcSendPortMessage_t g_pUmpoAlpcSendPortMessage = nullptr;
UmpoAlpcSendPowerMessage_t g_pUmpoAlpcSendPowerMessage = nullptr;

// winlogon native targets
WlStateMachineSetSignal_t g_pWlStateMachineSetSignal = nullptr;
WlLockGetDelayLock_t g_pWlLockGetDelayLockOriginal = nullptr;
DWORD g_displayOffSignalId = kFallbackDisplayOffSignal;
bool g_softLockReady = false;

WlAccessibilityOnWin32KMessage_t g_pWlAccessibilityOnWin32KMessage = nullptr;
void* g_pWlGlobalContext = nullptr;
bool g_slideToShutdownReady = false;

WLGeneric_DelayLock_Execute_t g_pWlDelayLockExecuteOriginal = nullptr;
WLGeneric_DelayLock_Exit_t g_pWlDelayLockExitOriginal = nullptr;
std::atomic<bool> g_delayLockStateHooked{false};
std::atomic<bool> g_win8DelayLockSlateGate{false};
GetLockScreenDesktop_t g_pGetLockScreenDesktopOriginal = nullptr;

std::atomic<DWORD> g_pendingDelayOverrideSeconds{0};
std::atomic<ULONGLONG> g_pendingDelayOverrideExpiryTick{0};
std::atomic<ULONGLONG> g_pendingWin8SlateBypassExpiryTick{0};

// winlogon UI & centralized hotkey registry (worker thread only)
std::atomic<HWND> g_controlHwnd{nullptr};
HWND g_blackoutHwnd = nullptr;
HPOWERNOTIFY g_displayNotify = nullptr;
HPOWERNOTIFY g_lidNotify = nullptr;
UINT g_externalTriggerMsg = 0;

SRWLOCK g_hotkeysLock = SRWLOCK_INIT;
std::vector<RegisteredHotkey> g_registeredHotkeys;
bool g_hasPendingHotkey = false;
RegisteredHotkey g_pendingHotkey{};
ULONGLONG g_keyReleaseDeadline = 0;

std::atomic<bool> g_sessionLocked{false};
bool g_hardLocked = false;
bool g_softLockActive = false;
HHOOK g_defaultLlHook = nullptr;
constexpr DWORD kWinlogonHookTidNotReady = 0;
constexpr DWORD kWinlogonHookTidStopRequested = 0xFFFFFFFFu;
HANDLE g_winlogonHookThread = nullptr;
std::atomic<DWORD> g_winlogonHookTid{kWinlogonHookTidNotReady};
std::atomic<bool> g_swallowedKey[256]{};

void StartLockscreenHooks(const wchar_t* reason);
void StopLockscreenHooks();

bool g_wtsRegistered = false;
bool g_reattachDesktop = false;

bool g_flowActive = false;
bool g_displayReqOverridden = false;
bool g_displayOn = true;
ULONGLONG g_lastDisplayOnTick = 0;
bool g_lidStateInitialized = false;
bool g_lidClosed = false;

// ACPI ETW power button listener state
SRWLOCK g_acpiTraceLock = SRWLOCK_INIT;
HANDLE g_acpiTraceThread = nullptr;
constexpr TRACEHANDLE kInvalidTraceHandle = ~TRACEHANDLE{0};
std::atomic<TRACEHANDLE> g_acpiTraceHandle{kInvalidTraceHandle};
std::atomic<bool> g_acpiTraceStopping{false};
std::atomic<ULONGLONG> g_lastAcpiPowerBtnEventMs{0};
int g_powerBtnTapCount = 0;
ULONGLONG g_powerBtnLastTapEventMs = 0;
std::wstring g_acpiTraceSessionName;

// ---------------------------------------------------------------------------
// Logging & Common Settings
// ---------------------------------------------------------------------------

void LogInfo(const wchar_t* fmt, ...) {
    wchar_t buf[1024];
    va_list args;
    va_start(args, fmt);
    _vsnwprintf(buf, ARRAYSIZE(buf) - 1, fmt, args);
    va_end(args);
    buf[ARRAYSIZE(buf) - 1] = L'\0';
    ModLog(L"%s", buf);
}

void LogAlways(const wchar_t* fmt, ...) {
    wchar_t buf[1024];
    va_list args;
    va_start(args, fmt);
    _vsnwprintf(buf, ARRAYSIZE(buf) - 1, fmt, args);
    va_end(args);
    buf[ARRAYSIZE(buf) - 1] = L'\0';
    ModLog(L"%s", buf);
}

void LoadCommonSettings() {
    g_overrideDisplayRequests.store(
        Wh_GetIntSetting(L"screenOff.overrideDisplayRequests") != 0,
        std::memory_order_relaxed);
    g_lockOnScreenOff.store(Wh_GetIntSetting(L"screenOff.lockOnScreenOff") != 0,
                            std::memory_order_relaxed);
    g_handleLidClose.store(Wh_GetIntSetting(L"screenOff.handleLidClose") != 0,
                           std::memory_order_relaxed);
    g_powerButtonEnable.store(Wh_GetIntSetting(L"powerButton.enable") != 0,
                              std::memory_order_relaxed);

    int tapWindowMs = Wh_GetIntSetting(L"powerButton.tapWindowMs");
    if (tapWindowMs < 200) {
        tapWindowMs = 200;
    } else if (tapWindowMs > 2500) {
        tapWindowMs = 2500;
    }
    g_powerButtonTapWindowMs.store(static_cast<DWORD>(tapWindowMs),
                                   std::memory_order_relaxed);

    auto parsePbAction = [](PCWSTR key, PowerButtonAction fallback) {
        PCWSTR val = Wh_GetStringSetting(key);
        PowerButtonAction act = fallback;
        if (val) {
            if (_wcsicmp(val, L"none") == 0) {
                act = PowerButtonAction::None;
            } else if (_wcsicmp(val, L"screenOff") == 0) {
                act = PowerButtonAction::ScreenOff;
            } else if (_wcsicmp(val, L"turnOffDisplay") == 0) {
                act = PowerButtonAction::TurnOffDisplay;
            } else if (_wcsicmp(val, L"softLock") == 0) {
                act = PowerButtonAction::SoftLock;
            } else if (_wcsicmp(val, L"slideToShutdown") == 0) {
                act = PowerButtonAction::SlideToShutdown;
            } else if (_wcsicmp(val, L"sleep") == 0) {
                act = PowerButtonAction::Sleep;
            } else if (_wcsicmp(val, L"hibernate") == 0) {
                act = PowerButtonAction::Hibernate;
            } else if (_wcsicmp(val, L"shutdown") == 0) {
                act = PowerButtonAction::Shutdown;
            } else if (_wcsicmp(val, L"bsod") == 0) {
                act = PowerButtonAction::Bsod;
            }
            Wh_FreeStringSetting(val);
        }
        return static_cast<uint32_t>(act);
    };
    g_powerButtonSingleAction.store(
        parsePbAction(L"powerButton.singlePress", PowerButtonAction::ScreenOff),
        std::memory_order_relaxed);
    g_powerButtonDoubleAction.store(
        parsePbAction(L"powerButton.doublePress",
                      PowerButtonAction::SlideToShutdown),
        std::memory_order_relaxed);
    g_powerButtonTripleAction.store(
        parsePbAction(L"powerButton.triplePress", PowerButtonAction::None),
        std::memory_order_relaxed);
    g_powerButtonChordEnable.store(
        Wh_GetIntSetting(L"powerButton.chordEnable") != 0,
        std::memory_order_relaxed);
    int chordWindowMs = Wh_GetIntSetting(L"powerButton.chordWindowMs");
    if (chordWindowMs < 500) {
        chordWindowMs = 500;
    } else if (chordWindowMs > 15000) {
        chordWindowMs = 15000;
    }
    g_powerButtonChordWindowMs.store(static_cast<DWORD>(chordWindowMs),
                                     std::memory_order_relaxed);
    g_powerButtonChordOsd.store(
        Wh_GetIntSetting(L"powerButton.chordShowNotification") != 0,
        std::memory_order_relaxed);
    g_instantBlackout.store(Wh_GetIntSetting(L"screenOff.instantBlackout") != 0,
                            std::memory_order_relaxed);

    int idleSec = Wh_GetIntSetting(L"screenOff.idleSeconds");
    if (idleSec < 1) {
        idleSec = 1;
    } else if (idleSec > 60) {
        idleSec = 60;
    }
    g_screenOffIdleSeconds.store(static_cast<DWORD>(idleSec),
                                 std::memory_order_relaxed);

    PCWSTR methodStr = Wh_GetStringSetting(L"screenOff.method");
    ScreenOffMethod method = ScreenOffMethod::NativeIdleNoSleep;
    if (methodStr && _wcsicmp(methodStr, L"nativeScreenOff") == 0) {
        method = ScreenOffMethod::NativeScreenOff;
    }
    if (methodStr) {
        Wh_FreeStringSetting(methodStr);
    }
    g_screenOffMethod.store(static_cast<uint32_t>(method),
                            std::memory_order_relaxed);

    DWORD delaySec = 300;
    PCWSTR delayStr = Wh_GetStringSetting(L"softLock.signInAfterSeconds");
    if (delayStr) {
        if (_wcsicmp(delayStr, L"indefinite") == 0) {
            delaySec = kIndefiniteDelaySeconds;
        } else {
            wchar_t* endPtr = nullptr;
            unsigned long parsed = wcstoul(delayStr, &endPtr, 10);
            if (endPtr != delayStr && parsed > 0 &&
                parsed <= kIndefiniteDelaySeconds) {
                delaySec = static_cast<DWORD>(parsed);
            }
        }
        Wh_FreeStringSetting(delayStr);
    }
    g_softLockDelaySeconds.store(delaySec, std::memory_order_relaxed);
    g_softLockApplyAll.store(
        Wh_GetIntSetting(L"softLock.applyToAllDisplayOff") != 0,
        std::memory_order_relaxed);
    SoftLockSecureDesktopMode secureMode = SoftLockSecureDesktopMode::Off;
    if (PCWSTR modeStr = Wh_GetStringSetting(L"softLock.secureDesktopFallback")) {
        if (_wcsicmp(modeStr, L"fallback") == 0) {
            secureMode = SoftLockSecureDesktopMode::Fallback;
        } else if (_wcsicmp(modeStr, L"always") == 0) {
            secureMode = SoftLockSecureDesktopMode::Always;
        } else if (_wcsicmp(modeStr, L"alwaysAllLocks") == 0) {
            secureMode = SoftLockSecureDesktopMode::AlwaysAllLocks;
        } else if (_wcsicmp(modeStr, L"off") == 0) {
            secureMode = SoftLockSecureDesktopMode::Off;
        }
        Wh_FreeStringSetting(modeStr);
    }
    g_softLockSecureDesktopMode.store(static_cast<uint32_t>(secureMode),
                                      std::memory_order_relaxed);
    g_rotateAnimate.store(Wh_GetIntSetting(L"screenRotation.animate") != 0,
                          std::memory_order_relaxed);
    g_rotatePersist.store(
        Wh_GetIntSetting(L"screenRotation.persistToRegistry") != 0,
        std::memory_order_relaxed);
    g_rotateSkipIfSame.store(
        Wh_GetIntSetting(L"screenRotation.skipIfAlreadyOriented") != 0,
        std::memory_order_relaxed);
}

bool GuidEqual(const GUID& a, const GUID& b) {
    return memcmp(&a, &b, sizeof(GUID)) == 0;
}

bool IsCurrentProcessName(const wchar_t* expectedExe) {
    wchar_t path[MAX_PATH]{};
    DWORD len = GetModuleFileNameW(nullptr, path, ARRAYSIZE(path));
    if (len == 0 || len >= ARRAYSIZE(path)) {
        return false;
    }
    const wchar_t* base = wcsrchr(path, L'\\');
    base = base ? (base + 1) : path;
    return _wcsicmp(base, expectedExe) == 0;
}

// ---------------------------------------------------------------------------
// Shared Symbol-Free Offline PE Structural Image Helpers (x64)
// ---------------------------------------------------------------------------

struct ImageSection {
    DWORD rva;
    DWORD size;
    DWORD characteristics;
};

struct RuntimeFuncEntry {
    DWORD beginRva;
    DWORD endRva;
};

struct LoadedImageInfo {
    const BYTE* base = nullptr;
    DWORD sizeOfImage = 0;
    const IMAGE_NT_HEADERS64* nt = nullptr;
    std::vector<ImageSection> sections;
    std::vector<RuntimeFuncEntry> pdata;
};

bool IsRvaRangeInImage(const LoadedImageInfo& img, DWORD rva, DWORD size) {
    return rva <= img.sizeOfImage && size <= img.sizeOfImage - rva;
}

bool ParseLoadedImage(HMODULE module, LoadedImageInfo& out) {
    if (!module) {
        return false;
    }
    const auto* base = reinterpret_cast<const BYTE*>(module);
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0 ||
        dos->e_lfanew > 0x100000) {
        return false;
    }
    const auto* nt =
        reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE ||
        nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC) {
        return false;
    }

    out.base = base;
    out.sizeOfImage = nt->OptionalHeader.SizeOfImage;
    out.nt = nt;
    out.sections.clear();
    out.pdata.clear();

    const IMAGE_SECTION_HEADER* sec = IMAGE_FIRST_SECTION(nt);
    const size_t secOffset =
        static_cast<size_t>(reinterpret_cast<const BYTE*>(sec) - base);
    const size_t secBytes =
        static_cast<size_t>(nt->FileHeader.NumberOfSections) *
        sizeof(IMAGE_SECTION_HEADER);
    if (secOffset > out.sizeOfImage || secBytes > out.sizeOfImage - secOffset) {
        return false;
    }

    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i) {
        DWORD sz = sec[i].Misc.VirtualSize ? sec[i].Misc.VirtualSize
                                           : sec[i].SizeOfRawData;
        if (sz == 0 || sec[i].VirtualAddress >= out.sizeOfImage) {
            continue;
        }
        if (sz > out.sizeOfImage - sec[i].VirtualAddress) {
            sz = out.sizeOfImage - sec[i].VirtualAddress;
        }
        out.sections.push_back(
            {sec[i].VirtualAddress, sz, sec[i].Characteristics});
    }

#if defined(_M_AMD64) || defined(__x86_64__)
    if (nt->OptionalHeader.NumberOfRvaAndSizes >
        IMAGE_DIRECTORY_ENTRY_EXCEPTION) {
        const IMAGE_DATA_DIRECTORY& excDir =
            nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION];
        if (excDir.VirtualAddress != 0 &&
            excDir.Size >= sizeof(RUNTIME_FUNCTION) &&
            IsRvaRangeInImage(out, excDir.VirtualAddress, excDir.Size)) {
            const auto* rf = reinterpret_cast<const RUNTIME_FUNCTION*>(
                base + excDir.VirtualAddress);
            const size_t count = excDir.Size / sizeof(RUNTIME_FUNCTION);
            out.pdata.reserve(count);
            for (size_t i = 0; i < count; ++i) {
                if (rf[i].BeginAddress < rf[i].EndAddress &&
                    IsRvaRangeInImage(out, rf[i].BeginAddress,
                                      rf[i].EndAddress - rf[i].BeginAddress)) {
                    out.pdata.push_back({rf[i].BeginAddress, rf[i].EndAddress});
                }
            }
        }
    }
#endif

    return !out.sections.empty() && !out.pdata.empty();
}

bool FindFunctionRange(const LoadedImageInfo& img,
                       DWORD rva,
                       RuntimeFuncEntry& out) {
    for (const auto& fn : img.pdata) {
        if (rva >= fn.beginRva && rva < fn.endRva) {
            out = fn;
            return true;
        }
    }
    return false;
}

bool FindUniqueWideStringRva(const LoadedImageInfo& img,
                             const wchar_t* str,
                             DWORD& outRva) {
    const size_t byteLen = (wcslen(str) + 1) * sizeof(wchar_t);
    const auto* needle = reinterpret_cast<const BYTE*>(str);
    DWORD found = 0;
    size_t hits = 0;

    for (const auto& sec : img.sections) {
        if ((sec.characteristics & IMAGE_SCN_MEM_READ) == 0 ||
            (sec.characteristics & IMAGE_SCN_MEM_DISCARDABLE) != 0 ||
            sec.size < byteLen) {
            continue;
        }
        const BYTE* p = img.base + sec.rva;
        const size_t limit = sec.size - byteLen;
        for (size_t i = 0; i <= limit; i += 2) {
            if (memcmp(p + i, needle, byteLen) == 0) {
                found = sec.rva + static_cast<DWORD>(i);
                ++hits;
                if (hits > 1) {
                    return false;
                }
            }
        }
    }

    if (hits == 1) {
        outRva = found;
        return true;
    }
    return false;
}

std::vector<DWORD> FindLeaXrefs(const LoadedImageInfo& img, DWORD targetRva) {
    std::vector<DWORD> hits;
    for (const auto& sec : img.sections) {
        if ((sec.characteristics & IMAGE_SCN_MEM_EXECUTE) == 0 ||
            sec.size < 7) {
            continue;
        }
        const BYTE* code = img.base + sec.rva;
        const size_t limit = sec.size - 7;
        for (size_t i = 0; i <= limit; ++i) {
            if ((code[i] == 0x48 || code[i] == 0x4C) && code[i + 1] == 0x8D &&
                (code[i + 2] & 0xC7) == 0x05) {
                INT32 disp = 0;
                memcpy(&disp, code + i + 3, sizeof(disp));
                const INT64 rip = static_cast<INT64>(sec.rva + i + 7);
                if (rip + disp == static_cast<INT64>(targetRva)) {
                    hits.push_back(sec.rva + static_cast<DWORD>(i));
                }
            }
        }
    }
    return hits;
}

std::vector<DWORD> FindDirectCallXrefs(const LoadedImageInfo& img,
                                       DWORD targetRva) {
    std::vector<DWORD> hits;
    for (const auto& sec : img.sections) {
        if ((sec.characteristics & IMAGE_SCN_MEM_EXECUTE) == 0 ||
            sec.size < 5) {
            continue;
        }
        const BYTE* code = img.base + sec.rva;
        const size_t limit = sec.size - 5;
        for (size_t i = 0; i <= limit; ++i) {
            if (code[i] == 0xE8) {
                INT32 disp = 0;
                memcpy(&disp, code + i + 1, sizeof(disp));
                const INT64 rip = static_cast<INT64>(sec.rva + i + 5);
                if (rip + disp == static_cast<INT64>(targetRva)) {
                    hits.push_back(sec.rva + static_cast<DWORD>(i));
                }
            }
        }
    }
    return hits;
}

std::vector<DWORD> FindAlignedPtrSlots(const LoadedImageInfo& img,
                                       ULONG_PTR targetVa) {
    std::vector<DWORD> slots;
    for (const auto& sec : img.sections) {
        if ((sec.characteristics & IMAGE_SCN_MEM_READ) == 0 ||
            (sec.characteristics & IMAGE_SCN_MEM_EXECUTE) != 0 ||
            (sec.characteristics & IMAGE_SCN_MEM_DISCARDABLE) != 0 ||
            sec.size < sizeof(ULONG_PTR)) {
            continue;
        }
        const DWORD startOff = (sec.rva % 8 == 0) ? 0 : (8 - (sec.rva % 8));
        for (DWORD off = startOff; off + sizeof(ULONG_PTR) <= sec.size;
             off += 8) {
            ULONG_PTR val = 0;
            memcpy(&val, img.base + sec.rva + off, sizeof(val));
            if (val == targetVa) {
                slots.push_back(sec.rva + off);
            }
        }
    }
    return slots;
}

bool FindIatSlotRva(const LoadedImageInfo& img,
                    const char* targetDll,
                    const char* targetFunc,
                    DWORD& outSlotRva) {
    const auto& dir =
        img.nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (dir.VirtualAddress == 0 || dir.Size < sizeof(IMAGE_IMPORT_DESCRIPTOR) ||
        !IsRvaRangeInImage(img, dir.VirtualAddress, dir.Size)) {
        return false;
    }

    const DWORD maxDescCount = dir.Size / sizeof(IMAGE_IMPORT_DESCRIPTOR);
    for (DWORD d = 0; d < maxDescCount; ++d) {
        const DWORD descRva =
            dir.VirtualAddress + d * sizeof(IMAGE_IMPORT_DESCRIPTOR);
        if (!IsRvaRangeInImage(img, descRva, sizeof(IMAGE_IMPORT_DESCRIPTOR))) {
            break;
        }
        const auto* desc = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR*>(
            img.base + descRva);
        if (desc->Name == 0) {
            break;
        }
        if (!IsRvaRangeInImage(img, desc->Name, 1)) {
            continue;
        }
        const char* dllName =
            reinterpret_cast<const char*>(img.base + desc->Name);
        if (_stricmp(dllName, targetDll) != 0) {
            continue;
        }

        const DWORD origThunkRva =
            desc->OriginalFirstThunk ? desc->OriginalFirstThunk
                                     : desc->FirstThunk;
        const DWORD iatRva = desc->FirstThunk;
        if (!IsRvaRangeInImage(img, origThunkRva, sizeof(IMAGE_THUNK_DATA64)) ||
            !IsRvaRangeInImage(img, iatRva, sizeof(IMAGE_THUNK_DATA64))) {
            continue;
        }

        const auto* origThunk = reinterpret_cast<const IMAGE_THUNK_DATA64*>(
            img.base + origThunkRva);
        for (DWORD idx = 0;; ++idx) {
            const DWORD entryOffset = idx * sizeof(IMAGE_THUNK_DATA64);
            if (!IsRvaRangeInImage(img, origThunkRva + entryOffset,
                                   sizeof(IMAGE_THUNK_DATA64)) ||
                !IsRvaRangeInImage(img, iatRva + entryOffset,
                                   sizeof(IMAGE_THUNK_DATA64))) {
                break;
            }
            const ULONGLONG val = origThunk[idx].u1.AddressOfData;
            if (val == 0) {
                break;
            }
            if ((val & IMAGE_ORDINAL_FLAG64) != 0) {
                continue;
            }
            const DWORD ibnRva = static_cast<DWORD>(val);
            if (!IsRvaRangeInImage(img, ibnRva,
                                   sizeof(WORD) + strlen(targetFunc) + 1)) {
                continue;
            }
            const auto* ibn =
                reinterpret_cast<const IMAGE_IMPORT_BY_NAME*>(img.base + ibnRva);
            if (strcmp(ibn->Name, targetFunc) == 0) {
                outSlotRva = iatRva + entryOffset;
                return true;
            }
        }
    }
    return false;
}

bool MatchesSymbol(const wchar_t* dec,
                   const wchar_t* undec,
                   const wchar_t* decPrefix,
                   const wchar_t* undecPrefix,
                   const wchar_t* undecExact) {
    return wcsstr(dec, decPrefix) != nullptr ||
           wcsstr(undec, undecPrefix) != nullptr ||
           wcscmp(undec, undecExact) == 0;
}

// ---------------------------------------------------------------------------
// svchost.exe (umpo.dll) Resolver, ALPC Sender & Pipe Server
// ---------------------------------------------------------------------------

bool ResolveUmpoAlpcSendPortMessageStructural(HMODULE umpoModule,
                                              void*& outAddr) {
    LoadedImageInfo img{};
    if (!ParseLoadedImage(umpoModule, img)) {
        return false;
    }

    DWORD iatSlotRva = 0;
    if (!FindIatSlotRva(img, "ntdll.dll", "NtAlpcSendWaitReceivePort",
                        iatSlotRva)) {
        LogAlways(
            L"[umpo] Failed to locate NtAlpcSendWaitReceivePort IAT slot");
        return false;
    }

    std::vector<DWORD> candidates;
    for (const auto& fn : img.pdata) {
        const DWORD len = fn.endRva - fn.beginRva;
        if (len < 16 || len > 0x400) {
            continue;
        }
        const BYTE* code = img.base + fn.beginRva;
        for (DWORD off = 0; off + 6 <= len; ++off) {
            if (code[off] != 0xFF || code[off + 1] != 0x15) {
                continue;
            }
            int32_t disp = 0;
            memcpy(&disp, code + off + 2, sizeof(disp));
            const int64_t target =
                static_cast<int64_t>(fn.beginRva + off + 6) + disp;
            if (target != static_cast<int64_t>(iatSlotRva)) {
                continue;
            }

            const DWORD startLook = (off > 48) ? (off - 48) : 0;
            bool hasSyncFlag = false;
            for (DWORD j = startLook; j + 5 <= off; ++j) {
                if (code[j] == 0xBA && code[j + 1] == 0x00 &&
                    code[j + 2] == 0x00 && code[j + 3] == 0x01 &&
                    code[j + 4] == 0x00) {
                    hasSyncFlag = true;
                    break;
                }
            }
            if (hasSyncFlag) {
                bool dup = false;
                for (DWORD existing : candidates) {
                    if (existing == fn.beginRva) {
                        dup = true;
                        break;
                    }
                }
                if (!dup) {
                    candidates.push_back(fn.beginRva);
                }
            }
        }
    }

    if (candidates.size() != 1) {
        LogAlways(
            L"[umpo] Structural resolver found %lu candidates for UmpoAlpcSendPortMessage",
            static_cast<unsigned long>(candidates.size()));
        return false;
    }

    outAddr = const_cast<BYTE*>(img.base + candidates[0]);
    LogInfo(
        L"[umpo] Resolved UmpoAlpcSendPortMessage offline at RVA 0x%08lX",
        candidates[0]);
    return true;
}

bool ResolveUmpoAlpcSendPortMessageFallbackPdb(HMODULE umpoModule,
                                               void*& outAddr) {
    WH_FIND_SYMBOL sym{};
    HANDLE findHandle = Wh_FindFirstSymbol(umpoModule, nullptr, &sym);
    if (!findHandle) {
        return false;
    }
    bool found = false;
    do {
        if (sym.symbol &&
            wcscmp(sym.symbol, L"UmpoAlpcSendPortMessage") == 0) {
            outAddr = sym.address;
            found = true;
            break;
        }
    } while (Wh_FindNextSymbol(findHandle, &sym));
    Wh_FindCloseSymbol(findHandle);

    if (found) {
        LogInfo(L"[umpo] Resolved UmpoAlpcSendPortMessage via PDB fallback");
    }
    return found;
}

bool IsWindows8FamilyOs() {
    using RtlGetVersion_t = LONG(NTAPI*)(OSVERSIONINFOW*);
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    if (!ntdll) {
        return false;
    }
    auto pRtlGetVersion = reinterpret_cast<RtlGetVersion_t>(
        GetProcAddress(ntdll, "RtlGetVersion"));
    if (!pRtlGetVersion) {
        return false;
    }
    OSVERSIONINFOW vi{};
    vi.dwOSVersionInfoSize = sizeof(vi);
    if (pRtlGetVersion(&vi) != 0) {
        return false;
    }
    return vi.dwMajorVersion == 6 &&
           (vi.dwMinorVersion == 2 || vi.dwMinorVersion == 3);
}

bool IsWindows81OrNewerOs() {
    using RtlGetVersion_t = LONG(NTAPI*)(OSVERSIONINFOW*);
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    if (!ntdll) {
        return false;
    }
    auto pRtlGetVersion = reinterpret_cast<RtlGetVersion_t>(
        GetProcAddress(ntdll, "RtlGetVersion"));
    if (!pRtlGetVersion) {
        return false;
    }
    OSVERSIONINFOW vi{};
    vi.dwOSVersionInfoSize = sizeof(vi);
    if (pRtlGetVersion(&vi) != 0) {
        return false;
    }
    return vi.dwMajorVersion > 6 ||
           (vi.dwMajorVersion == 6 && vi.dwMinorVersion >= 3);
}

bool IsWindows10OrNewerOs() {
    using RtlGetVersion_t = LONG(NTAPI*)(OSVERSIONINFOW*);
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    if (!ntdll) {
        return false;
    }
    auto pRtlGetVersion = reinterpret_cast<RtlGetVersion_t>(
        GetProcAddress(ntdll, "RtlGetVersion"));
    if (!pRtlGetVersion) {
        return false;
    }
    OSVERSIONINFOW vi{};
    vi.dwOSVersionInfoSize = sizeof(vi);
    if (pRtlGetVersion(&vi) != 0) {
        return false;
    }
    return vi.dwMajorVersion >= 10;
}

LONG SendKernelPolicyDword(const GUID& subgroupGuid,
                           const GUID& settingGuid,
                           const wchar_t* label,
                           DWORD acValue,
                           DWORD dcValue) {
    if (!g_pUmpoAlpcSendPortMessage && !g_pUmpoAlpcSendPowerMessage) {
        return static_cast<LONG>(0xC0000001L);
    }

    auto sendOne = [&](ULONG acDc, DWORD val) -> LONG {
        if (g_pUmpoAlpcSendPortMessage) {
            UmpoPolicyAlpcMessage msg{};
            msg.dataLength = 0x4E;
            msg.totalLength = 0x76;
            msg.msgType = 4;  // UMPO_MSG_POLICY_CHANGE -> PopSetNewPolicyValue
            msg.version = 1;
            msg.powerModeGuid = kGuidPowerModeNone;
            msg.settingGuid = settingGuid;
            msg.subgroupGuid = subgroupGuid;
            msg.acDc = acDc;
            msg.dataSize = sizeof(ULONG);
            msg.data = val;
            return g_pUmpoAlpcSendPortMessage(&msg);
        }
        UmpoWin8PolicyPayload payload{};
        payload.msgType = 4;  // UMPO_MSG_POLICY_CHANGE -> PopSetNewPolicyValue
        payload.version = 1;
        payload.settingGuid = settingGuid;
        payload.acDc = acDc;
        payload.dataSize = sizeof(ULONG);
        payload.data = val;
        return g_pUmpoAlpcSendPowerMessage(&payload, sizeof(payload));
    };

    const LONG stAc = sendOne(0, acValue);
    const LONG stDc = sendOne(1, dcValue);
    LogInfo(
        L"[umpo] ALPC PopSetNewPolicyValue(%s AC=%lu DC=%lu) -> AC=0x%08lX DC=0x%08lX",
        label, acValue, dcValue, static_cast<unsigned long>(stAc),
        static_cast<unsigned long>(stDc));
    return (stAc < 0) ? stAc : stDc;
}

// ---------------------------------------------------------------------------
// DWM Side (dwm.exe / uDWM.dll): Native Screen Rotation Transition Host
// ---------------------------------------------------------------------------

bool BuildSessionDwmPipeName(wchar_t* outBuf, size_t outCch) {
    DWORD sessionId = 0;
    if (!ProcessIdToSessionId(GetCurrentProcessId(), &sessionId)) {
        return false;
    }
    return swprintf_s(outBuf, outCch, L"%s%lu", kDwmPipePrefix,
                      static_cast<unsigned long>(sessionId)) > 0;
}

bool ResolveUdwmProcessAsyncDwmMessageStructural(HMODULE udwmModule,
                                                 void*& outAddr) {
    LoadedImageInfo img{};
    if (!ParseLoadedImage(udwmModule, img)) {
        return false;
    }

    // Collect sorted executable function begin RVAs from .pdata.
    std::vector<RuntimeFuncEntry> sortedPdata = img.pdata;
    std::sort(sortedPdata.begin(), sortedPdata.end(),
              [](const RuntimeFuncEntry& a, const RuntimeFuncEntry& b) {
                  return a.beginRva < b.beginRva;
              });

    auto findFuncByBeginRva = [&](DWORD rva) -> const RuntimeFuncEntry* {
        auto it = std::lower_bound(
            sortedPdata.begin(), sortedPdata.end(), rva,
            [](const RuntimeFuncEntry& entry, DWORD key) {
                return entry.beginRva < key;
            });
        if (it != sortedPdata.end() && it->beginRva == rva) {
            return &(*it);
        }
        return nullptr;
    };

    auto isExecutableRva = [&](DWORD rva) -> bool {
        for (const auto& sec : img.sections) {
            if ((sec.characteristics & IMAGE_SCN_MEM_EXECUTE) != 0 &&
                rva >= sec.rva && rva < sec.rva + sec.size) {
                return true;
            }
        }
        return false;
    };

    // Map vtable target beginRva -> list of vtable slot RVAs in non-writable
    // sections (handles both Win8/8.1 .text vtables and Win10/11 .rdata vtables).
    struct VtableCandidate {
        DWORD beginRva = 0;
        std::vector<DWORD> slots;
    };
    std::vector<VtableCandidate> candidates;

    const uintptr_t baseAddr = reinterpret_cast<uintptr_t>(img.base);
    const uintptr_t endAddr = baseAddr + static_cast<uintptr_t>(img.sizeOfImage);

    for (const auto& sec : img.sections) {
        if ((sec.characteristics & IMAGE_SCN_MEM_READ) == 0 ||
            (sec.characteristics & IMAGE_SCN_MEM_WRITE) != 0 ||
            (sec.characteristics & IMAGE_SCN_MEM_DISCARDABLE) != 0 ||
            sec.size < sizeof(uintptr_t)) {
            continue;
        }
        const DWORD limit = sec.size - static_cast<DWORD>(sizeof(uintptr_t));
        for (DWORD off = 0; off <= limit; off += static_cast<DWORD>(sizeof(uintptr_t))) {
            uintptr_t ptr = 0;
            memcpy(&ptr, img.base + sec.rva + off, sizeof(ptr));
            if (ptr < baseAddr || ptr >= endAddr) {
                continue;
            }
            const DWORD targetRva = static_cast<DWORD>(ptr - baseAddr);
            if (!isExecutableRva(targetRva)) {
                continue;
            }
            const RuntimeFuncEntry* fn = findFuncByBeginRva(targetRva);
            if (!fn) {
                continue;
            }
            const DWORD scanLen =
                ((fn->endRva - fn->beginRva) < 0x300u)
                    ? (fn->endRva - fn->beginRva)
                    : 0x300u;
            if (scanLen < 8 || !IsRvaRangeInImage(img, fn->beginRva, scanLen)) {
                continue;
            }

            // Structural invariant verified across Win 8.0 (9200), 8.1 (9600),
            // 10 (10240..19045), and 11 (22000..28000):
            // CWindowList::ProcessAsyncDwmMessage is a virtual method whose
            // opening chunk initializes hr = E_NOTIMPL (0x80004001) and tests a
            // DWMCMD immediate in [0x40000001..0x40000080].
            const BYTE* code = img.base + fn->beginRva;
            bool hasNotImpl = false;
            bool hasDwmCmd = false;
            for (DWORD i = 0; i + 4 <= scanLen; ++i) {
                UINT32 imm = 0;
                memcpy(&imm, code + i, sizeof(imm));
                if (imm == 0x80004001u) {
                    hasNotImpl = true;
                } else if (imm >= 0x40000001u && imm <= 0x40000080u) {
                    hasDwmCmd = true;
                }
                if (hasNotImpl && hasDwmCmd) {
                    break;
                }
            }
            if (!hasNotImpl || !hasDwmCmd) {
                continue;
            }

            const DWORD slotRva = sec.rva + off;
            bool foundExisting = false;
            for (auto& c : candidates) {
                if (c.beginRva == targetRva) {
                    c.slots.push_back(slotRva);
                    foundExisting = true;
                    break;
                }
            }
            if (!foundExisting) {
                VtableCandidate vc{};
                vc.beginRva = targetRva;
                vc.slots.push_back(slotRva);
                candidates.push_back(std::move(vc));
            }
        }
    }

    DWORD resolvedRva = 0;
    if (candidates.size() == 1) {
        resolvedRva = candidates[0].beginRva;
    } else if (candidates.size() >= 2) {
        // When both ProcessAsyncDwmMessage and ProcessSyncDwmMessage match,
        // ProcessAsyncDwmMessage always occupies the slot immediately preceding
        // ProcessSyncDwmMessage (slot and slot + 8) in CWindowList's vtable.
        size_t pairCount = 0;
        for (const auto& c1 : candidates) {
            for (DWORD s1 : c1.slots) {
                for (const auto& c2 : candidates) {
                    if (c2.beginRva == c1.beginRva) {
                        continue;
                    }
                    for (DWORD s2 : c2.slots) {
                        if (s2 == s1 + 8u) {
                            resolvedRva = c1.beginRva;
                            ++pairCount;
                        }
                    }
                }
            }
        }
        if (pairCount != 1) {
            resolvedRva = 0;
        }
    }

    if (resolvedRva == 0) {
        return false;
    }

    outAddr = const_cast<BYTE*>(img.base + resolvedRva);
    LogInfo(
        L"[dwm] Structurally resolved uDWM!CWindowList::ProcessAsyncDwmMessage at RVA 0x%06lX (candidates=%lu)",
        static_cast<unsigned long>(resolvedRva),
        static_cast<unsigned long>(candidates.size()));
    return true;
}

bool ResolveUdwmProcessAsyncDwmMessageFallbackPdb(HMODULE udwmModule,
                                                  void*& outAddr) {
    WH_FIND_SYMBOL sym{};
    HANDLE findHandle = Wh_FindFirstSymbol(udwmModule, nullptr, &sym);
    if (!findHandle) {
        return false;
    }
    bool found = false;
    do {
        const wchar_t* undec = sym.symbol ? sym.symbol : L"";
        const wchar_t* dec = sym.symbolDecorated ? sym.symbolDecorated : L"";
        if (wcscmp(dec,
                   L"?ProcessAsyncDwmMessage@CWindowList@@UEAAJW4DWMCMD@@PEBXI_N@Z") ==
                0 ||
            wcsstr(undec, L"CWindowList::ProcessAsyncDwmMessage") != nullptr) {
            outAddr = sym.address;
            found = true;
            break;
        }
    } while (Wh_FindNextSymbol(findHandle, &sym));
    Wh_FindCloseSymbol(findHandle);

    if (found) {
        LogInfo(
            L"[dwm] Resolved uDWM!CWindowList::ProcessAsyncDwmMessage via PDB fallback");
    }
    return found;
}

UINT32 ResolveMilCmdNotifyRotationModeChange() {
    static const UINT32 cmdId = []() -> UINT32 {
        // Verified from both Windows 8.0 (9200) and Windows 8.1 (9600)
        // uDWM!CWindowList::ProcessAsyncDwmMessage switch tables:
        // 0x4000003E (cbData == 8) -> CWindowList::RotationModeChange.
        if (IsWindows8FamilyOs()) {
            return kMilCmdNotifyRotationModeChangeWin8;
        }
        return kMilCmdNotifyRotationModeChange;
    }();
    return cmdId;
}

HRESULT DispatchDwmRotationModeChangeOnDwmThread(void* pWindowList,
                                                 bool entering) {
    const UINT32 cmdId = ResolveMilCmdNotifyRotationModeChange();
    MilCmdNotifyRotationModeChange msg{};
    msg.type = cmdId;
    msg.fEntering = entering ? 1u : 0u;
    // 5th arg (bFlag / fKernel) MUST be true: kernel-originated DWMCMDs like
    // MILCMD_DWM_REDIRECTION_NOTIFYROTATIONMODECHANGE are only dispatched on
    // the trusted kernel branch; false returns E_NOTIMPL.
    return g_pUdwmProcessAsyncOriginal(
        pWindowList, cmdId, &msg, static_cast<UINT32>(sizeof(msg)), true);
}

void TryRunPendingDwmRotationOnDwmThread(void* fallbackWindowList) {
    thread_local bool t_inDispatch = false;
    if (t_inDispatch || g_unhooking.load(std::memory_order_acquire)) {
        return;
    }
    bool shouldRun = false;
    bool entering = false;
    uint64_t dispatchedRequestId = 0;
    AcquireSRWLockExclusive(&g_dwmMarshalLock);
    if (g_dwmRotationMarshal.pending) {
        g_dwmRotationMarshal.pending = false;
        g_dwmRotationPending.store(false, std::memory_order_release);
        entering = g_dwmRotationMarshal.entering;
        dispatchedRequestId = g_dwmRotationMarshal.requestId;
        shouldRun = true;
    }
    ReleaseSRWLockExclusive(&g_dwmMarshalLock);

    if (!shouldRun) {
        return;
    }

    t_inDispatch = true;
    void* pWindowList =
        fallbackWindowList ? fallbackWindowList
                           : g_pDwmWindowList.load(std::memory_order_acquire);
    HRESULT hr = E_PENDING;
    if (pWindowList && g_pUdwmProcessAsyncOriginal) {
        hr = DispatchDwmRotationModeChangeOnDwmThread(pWindowList, entering);
    }
    t_inDispatch = false;

    AcquireSRWLockExclusive(&g_dwmMarshalLock);
    if (g_dwmRotationMarshal.requestId == dispatchedRequestId) {
        g_dwmRotationMarshal.hr = hr;
        if (g_dwmRotationMarshal.doneEvent) {
            SetEvent(g_dwmRotationMarshal.doneEvent);
        }
    }
    ReleaseSRWLockExclusive(&g_dwmMarshalLock);
}

HRESULT WINAPI UdwmProcessAsyncDwmMessage_Hook(void* pThis,
                                               UINT32 dwmCmd,
                                               const void* pvData,
                                               UINT32 cbData,
                                               bool bFlag) {
    g_dwmHooksInFlight.fetch_add(1, std::memory_order_acq_rel);
    if (g_unhooking.load(std::memory_order_acquire)) {
        const HRESULT hr =
            g_pUdwmProcessAsyncOriginal(pThis, dwmCmd, pvData, cbData, bFlag);
        g_dwmHooksInFlight.fetch_sub(1, std::memory_order_acq_rel);
        return hr;
    }
    g_dwmAsyncMsgCount.fetch_add(1, std::memory_order_relaxed);
    if (pThis) {
        g_pDwmWindowList.store(pThis, std::memory_order_release);
        g_dwmMessageThreadId.store(GetCurrentThreadId(),
                                   std::memory_order_release);
    }
    const HRESULT hr =
        g_pUdwmProcessAsyncOriginal(pThis, dwmCmd, pvData, cbData, bFlag);
    if (!g_unhooking.load(std::memory_order_acquire) &&
        g_dwmRotationPending.load(std::memory_order_acquire)) {
        TryRunPendingDwmRotationOnDwmThread(pThis);
    }
    g_dwmHooksInFlight.fetch_sub(1, std::memory_order_acq_rel);
    return hr;
}

// Secondary wake-up path via WH_GETMESSAGE; primary marshalling drains inside
// UdwmProcessAsyncDwmMessage_Hook directly on uDWM's MIL/ALPC channel thread.
LRESULT CALLBACK DwmRotationGetMsgProc(int code, WPARAM wParam, LPARAM lParam) {
    if (code >= 0) {
        g_dwmHooksInFlight.fetch_add(1, std::memory_order_acq_rel);
        TryRunPendingDwmRotationOnDwmThread(nullptr);
        g_dwmHooksInFlight.fetch_sub(1, std::memory_order_acq_rel);
    }
    return CallNextHookEx(nullptr, code, wParam, lParam);
}

HRESULT InvokeDwmRotationModeChange(bool entering,
                                    bool allowDuringUnload = false) {
    const auto isBlocked = [&]() {
        return g_unhooking.load(std::memory_order_acquire) ||
               (!allowDuringUnload &&
                g_hookDrain.IsUnloading());
    };
    if (isBlocked()) {
        return E_ABORT;
    }
    g_dwmHooksInFlight.fetch_add(1, std::memory_order_acq_rel);
    if (isBlocked()) {
        g_dwmHooksInFlight.fetch_sub(1, std::memory_order_acq_rel);
        return E_ABORT;
    }
    void* pWindowList = g_pDwmWindowList.load(std::memory_order_acquire);
    const DWORD dwmTid =
        g_dwmMessageThreadId.load(std::memory_order_acquire);
    if (!pWindowList || !g_pUdwmProcessAsyncOriginal || dwmTid == 0) {
        g_dwmHooksInFlight.fetch_sub(1, std::memory_order_acq_rel);
        return E_PENDING;
    }

    HRESULT hr = E_PENDING;
    if (GetCurrentThreadId() == dwmTid) {
        hr = DispatchDwmRotationModeChangeOnDwmThread(pWindowList, entering);
    } else {
        const uint64_t msgsBefore =
            g_dwmAsyncMsgCount.load(std::memory_order_relaxed);
        HANDLE doneEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (!doneEvent) {
            const DWORD err = GetLastError();
            g_dwmHooksInFlight.fetch_sub(1, std::memory_order_acq_rel);
            return HRESULT_FROM_WIN32(err);
        }
        AcquireSRWLockExclusive(&g_dwmMarshalLock);
        const uint64_t requestId = ++g_dwmRotationMarshal.nextRequestId;
        g_dwmRotationMarshal.requestId = requestId;
        g_dwmRotationMarshal.pending = true;
        g_dwmRotationMarshal.entering = entering;
        g_dwmRotationMarshal.hr = E_PENDING;
        g_dwmRotationMarshal.doneEvent = doneEvent;
        g_dwmRotationPending.store(true, std::memory_order_release);
        ReleaseSRWLockExclusive(&g_dwmMarshalLock);

        // Best-effort WH_GETMESSAGE fallback; uDWM's channel thread usually
        // waits on MIL/ALPC events and drains via UdwmProcessAsyncDwmMessage_Hook.
        HHOOK hook = SetWindowsHookExW(WH_GETMESSAGE,
                                       DwmRotationGetMsgProc, nullptr,
                                       dwmTid);
        if (hook) {
            EnumThreadWindows(
                dwmTid,
                [](HWND hwnd, LPARAM) -> BOOL {
                    PostMessageW(hwnd, WM_NULL, 0, 0);
                    return FALSE;
                },
                0);
            PostThreadMessageW(dwmTid, WM_NULL, 0, 0);
        }

        DWORD waitResult = WAIT_TIMEOUT;
        if (!allowDuringUnload && g_stopEvent) {
            HANDLE waits[2] = {g_stopEvent, doneEvent};
            const DWORD wr = WaitForMultipleObjects(2, waits, FALSE, 1500);
            if (wr == WAIT_OBJECT_0 + 1) {
                waitResult = WAIT_OBJECT_0;
            } else if (wr == WAIT_OBJECT_0) {
                waitResult = WAIT_ABANDONED;
            }
        } else {
            waitResult = WaitForSingleObject(doneEvent, 1500);
        }

        if (hook) {
            UnhookWindowsHookEx(hook);
        }

        AcquireSRWLockExclusive(&g_dwmMarshalLock);
        const bool stillOwner = (g_dwmRotationMarshal.requestId == requestId);
        if (stillOwner) {
            g_dwmRotationMarshal.pending = false;
            g_dwmRotationPending.store(false, std::memory_order_release);
        }
        if (waitResult == WAIT_OBJECT_0 && stillOwner) {
            hr = g_dwmRotationMarshal.hr;
        } else if (waitResult == WAIT_ABANDONED) {
            hr = E_ABORT;
        } else {
            hr = HRESULT_FROM_WIN32(ERROR_TIMEOUT);
        }
        if (stillOwner) {
            g_dwmRotationMarshal.doneEvent = nullptr;
        }
        ReleaseSRWLockExclusive(&g_dwmMarshalLock);

        if (hr == HRESULT_FROM_WIN32(ERROR_TIMEOUT)) {
            const uint64_t msgsAfter =
                g_dwmAsyncMsgCount.load(std::memory_order_relaxed);
            LogInfo(
                L"[dwm] RotationModeChange timeout diagnostics (dwmTid=%lu hook=%d msgs=%I64u->%I64u)",
                static_cast<unsigned long>(dwmTid), hook ? 1 : 0,
                static_cast<unsigned long long>(msgsBefore),
                static_cast<unsigned long long>(msgsAfter));
        }

        CloseHandle(doneEvent);
    }
    g_dwmHooksInFlight.fetch_sub(1, std::memory_order_acq_rel);
    LogInfo(L"[dwm] RotationModeChange(entering=%d) -> 0x%08lX",
            entering ? 1 : 0, static_cast<unsigned long>(hr));
    return hr;
}

DWORD WINAPI DwmPipeServerThread(void*) {
    wchar_t pipeName[128]{};
    if (!BuildSessionDwmPipeName(pipeName, ARRAYSIZE(pipeName))) {
        LogAlways(L"[dwm] Failed to build session DWM pipe name (err=%lu)",
                  GetLastError());
        return 1;
    }

    PSECURITY_DESCRIPTOR sd = nullptr;
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(
            kDwmPipeSddl, SDDL_REVISION_1, &sd, nullptr)) {
        LogAlways(L"[dwm] ConvertStringSecurityDescriptor failed: %lu",
                  GetLastError());
        return 1;
    }

    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.lpSecurityDescriptor = sd;
    sa.bInheritHandle = FALSE;

    HANDLE pipe = CreateNamedPipeW(
        pipeName,
        PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED | FILE_FLAG_FIRST_PIPE_INSTANCE,
        PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT,
        1,
        sizeof(DwmPipeReply),
        sizeof(DwmPipeRequest),
        0,
        &sa);
    LocalFree(sd);

    if (pipe == INVALID_HANDLE_VALUE) {
        LogAlways(L"[dwm] CreateNamedPipeW(%s) failed: %lu", pipeName,
                  GetLastError());
        return 1;
    }

    HANDLE ioEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!ioEvent) {
        CloseHandle(pipe);
        return 1;
    }

    bool rotationModeActive = false;
    ULONGLONG failsafeDeadline = 0;

    LogInfo(L"[dwm] Pipe server listening on %s", pipeName);

    while (WaitForSingleObject(g_stopEvent, 0) != WAIT_OBJECT_0) {
        ResetEvent(ioEvent);
        OVERLAPPED ov{};
        ov.hEvent = ioEvent;

        BOOL connected = ConnectNamedPipe(pipe, &ov);
        if (!connected) {
            DWORD err = GetLastError();
            if (err == ERROR_IO_PENDING) {
                HANDLE waits[2] = {g_stopEvent, ioEvent};
                DWORD waitMs = INFINITE;
                if (rotationModeActive) {
                    const ULONGLONG now = GetTickCount64();
                    waitMs = (now >= failsafeDeadline)
                                 ? 0u
                                 : static_cast<DWORD>(failsafeDeadline - now);
                }
                DWORD wr = WaitForMultipleObjects(2, waits, FALSE, waitMs);
                if (wr == WAIT_OBJECT_0) {
                    CancelIoEx(pipe, &ov);
                    DWORD dummy = 0;
                    if (GetOverlappedResult(pipe, &ov, &dummy, TRUE)) {
                        DisconnectNamedPipe(pipe);
                    }
                    break;
                }
                if (wr == WAIT_TIMEOUT) {
                    CancelIoEx(pipe, &ov);
                    DWORD dummy = 0;
                    const BOOL lateConnected =
                        GetOverlappedResult(pipe, &ov, &dummy, TRUE);
                    if (rotationModeActive &&
                        GetTickCount64() >= failsafeDeadline) {
                        rotationModeActive = false;
                        LogAlways(
                            L"[dwm] Rotation mode failsafe timeout; forcing ExitRotation");
                        InvokeDwmRotationModeChange(false);
                    }
                    if (!lateConnected) {
                        continue;
                    }
                } else if (wr != WAIT_OBJECT_0 + 1) {
                    CancelIoEx(pipe, &ov);
                    DWORD dummy = 0;
                    if (GetOverlappedResult(pipe, &ov, &dummy, TRUE)) {
                        DisconnectNamedPipe(pipe);
                    }
                    continue;
                } else {
                    DWORD dummy = 0;
                    if (!GetOverlappedResult(pipe, &ov, &dummy, FALSE)) {
                        continue;
                    }
                }
            } else if (err != ERROR_PIPE_CONNECTED) {
                if (WaitForSingleObject(g_stopEvent, 100) == WAIT_OBJECT_0) {
                    break;
                }
                continue;
            }
        }

        DwmPipeRequest req{};
        ResetEvent(ioEvent);
        OVERLAPPED readOv{};
        readOv.hEvent = ioEvent;
        DWORD bytesRead = 0;
        BOOL readOk = ReadFile(pipe, &req, sizeof(req), &bytesRead, &readOv);
        if (!readOk && GetLastError() == ERROR_IO_PENDING) {
            HANDLE waits[2] = {g_stopEvent, ioEvent};
            DWORD wr = WaitForMultipleObjects(2, waits, FALSE, 1000);
            if (wr == WAIT_OBJECT_0 + 1) {
                readOk = GetOverlappedResult(pipe, &readOv, &bytesRead, FALSE);
            } else {
                CancelIoEx(pipe, &readOv);
                DWORD dummy = 0;
                GetOverlappedResult(pipe, &readOv, &dummy, TRUE);
                readOk = FALSE;
            }
        }

        if (readOk && bytesRead == sizeof(DwmPipeRequest)) {
            DwmPipeReply reply{0, E_INVALIDARG};
            if (req.cmd == static_cast<uint32_t>(DwmPipeCmd::EnterRotation)) {
                const HRESULT hr = InvokeDwmRotationModeChange(true);
                reply.hr = static_cast<LONG>(hr);
                reply.ok = SUCCEEDED(hr) ? 1u : 0u;
                if (SUCCEEDED(hr)) {
                    rotationModeActive = true;
                    failsafeDeadline = GetTickCount64() + kDwmRotationFailsafeMs;
                }
            } else if (req.cmd ==
                       static_cast<uint32_t>(DwmPipeCmd::ExitRotation)) {
                rotationModeActive = false;
                failsafeDeadline = 0;
                const HRESULT hr = InvokeDwmRotationModeChange(false);
                reply.hr = static_cast<LONG>(hr);
                reply.ok = SUCCEEDED(hr) ? 1u : 0u;
            }

            ResetEvent(ioEvent);
            OVERLAPPED writeOv{};
            writeOv.hEvent = ioEvent;
            DWORD bytesWritten = 0;
            BOOL writeOk =
                WriteFile(pipe, &reply, sizeof(reply), &bytesWritten, &writeOv);
            if (!writeOk && GetLastError() == ERROR_IO_PENDING) {
                HANDLE waits[2] = {g_stopEvent, ioEvent};
                if (WaitForMultipleObjects(2, waits, FALSE, 1000) ==
                    WAIT_OBJECT_0 + 1) {
                    GetOverlappedResult(pipe, &writeOv, &bytesWritten, FALSE);
                } else {
                    CancelIoEx(pipe, &writeOv);
                    DWORD dummy = 0;
                    GetOverlappedResult(pipe, &writeOv, &dummy, TRUE);
                }
            }
            FlushFileBuffers(pipe);
        }

        DisconnectNamedPipe(pipe);
    }

    if (rotationModeActive) {
        InvokeDwmRotationModeChange(false, true);
    }

    CloseHandle(ioEvent);
    CloseHandle(pipe);
    LogInfo(L"[dwm] Pipe server stopped");
    return 0;
}

DWORD WINAPI UmpoPipeServerThread(void*) {
    PSECURITY_DESCRIPTOR sd = nullptr;
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(
            kPipeSddl, SDDL_REVISION_1, &sd, nullptr)) {
        LogAlways(L"[umpo] ConvertStringSecurityDescriptor failed: %lu",
                  GetLastError());
        return 1;
    }

    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.lpSecurityDescriptor = sd;
    sa.bInheritHandle = FALSE;

    HANDLE pipe = CreateNamedPipeW(
        kPipeName,
        PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED | FILE_FLAG_FIRST_PIPE_INSTANCE,
        PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT,
        1,
        sizeof(PipeReply),
        sizeof(PipeRequest),
        0,
        &sa);
    LocalFree(sd);

    if (pipe == INVALID_HANDLE_VALUE) {
        LogAlways(L"[umpo] CreateNamedPipeW failed: %lu", GetLastError());
        return 1;
    }

    HANDLE ioEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!ioEvent) {
        CloseHandle(pipe);
        return 1;
    }

    bool timeoutOverrideActive = false;
    DWORD savedAcTimeout = 0;
    DWORD savedDcTimeout = 0;
    constexpr ULONGLONG kDisplayReqFailsafeMs = 10ULL * 60ULL * 1000ULL;
    ULONGLONG timeoutFailsafeDeadline = 0;
    ULONGLONG displayReqFailsafeDeadline = 0;

    bool displayReqOverrideActive = false;
    DWORD savedAllowDisplayAc = 1;
    DWORD savedAllowDisplayDc = 1;

    auto restoreTimeoutIfActive = [&](const wchar_t* reason) -> LONG {
        if (!timeoutOverrideActive) {
            return 0;
        }
        timeoutOverrideActive = false;
        timeoutFailsafeDeadline = 0;
        LogInfo(L"[umpo] Restoring in-memory VIDEOIDLE (%s): AC=%lus DC=%lus",
                reason, savedAcTimeout, savedDcTimeout);
        return SendKernelPolicyDword(kGuidVideoSubgroup,
                                     kGuidVideoPowerdownTimeout, L"VIDEOIDLE",
                                     savedAcTimeout, savedDcTimeout);
    };

    auto restoreDisplayReqIfActive = [&](const wchar_t* reason) -> LONG {
        if (!displayReqOverrideActive) {
            return 0;
        }
        displayReqOverrideActive = false;
        displayReqFailsafeDeadline = 0;
        LogInfo(
            L"[umpo] Restoring in-memory ALLOW_DISPLAY_REQUIRED (%s): AC=%lu DC=%lu",
            reason, savedAllowDisplayAc, savedAllowDisplayDc);
        return SendKernelPolicyDword(kGuidSleepSubgroup,
                                     kGuidAllowDisplayRequired,
                                     L"ALLOW_DISPLAY_REQUIRED",
                                     savedAllowDisplayAc, savedAllowDisplayDc);
    };

    LogInfo(L"[umpo] Pipe server listening on %s", kPipeName);

    while (WaitForSingleObject(g_stopEvent, 0) != WAIT_OBJECT_0) {
        ResetEvent(ioEvent);
        OVERLAPPED ov{};
        ov.hEvent = ioEvent;

        BOOL connected = ConnectNamedPipe(pipe, &ov);
        if (!connected) {
            DWORD err = GetLastError();
            if (err == ERROR_IO_PENDING) {
                HANDLE waits[2] = {g_stopEvent, ioEvent};
                DWORD waitMs = INFINITE;
                if (timeoutOverrideActive || displayReqOverrideActive) {
                    const ULONGLONG now = GetTickCount64();
                    ULONGLONG nextDeadline = 0;
                    if (timeoutOverrideActive && displayReqOverrideActive) {
                        nextDeadline =
                            (timeoutFailsafeDeadline < displayReqFailsafeDeadline)
                                ? timeoutFailsafeDeadline
                                : displayReqFailsafeDeadline;
                    } else if (timeoutOverrideActive) {
                        nextDeadline = timeoutFailsafeDeadline;
                    } else {
                        nextDeadline = displayReqFailsafeDeadline;
                    }
                    if (now >= nextDeadline) {
                        waitMs = 0;
                    } else {
                        const ULONGLONG rem = nextDeadline - now;
                        waitMs = (rem > 0xFFFFFFFEULL)
                                     ? 0xFFFFFFFEu
                                     : static_cast<DWORD>(rem);
                    }
                }
                DWORD wr = WaitForMultipleObjects(2, waits, FALSE, waitMs);
                if (wr == WAIT_OBJECT_0) {
                    CancelIoEx(pipe, &ov);
                    DWORD dummy = 0;
                    if (GetOverlappedResult(pipe, &ov, &dummy, TRUE)) {
                        DisconnectNamedPipe(pipe);
                    }
                    break;
                }
                if (wr == WAIT_TIMEOUT) {
                    CancelIoEx(pipe, &ov);
                    DWORD dummy = 0;
                    const BOOL lateConnected =
                        GetOverlappedResult(pipe, &ov, &dummy, TRUE);
                    const ULONGLONG now = GetTickCount64();
                    if (timeoutOverrideActive &&
                        now >= timeoutFailsafeDeadline) {
                        restoreTimeoutIfActive(L"server failsafe timeout");
                        restoreDisplayReqIfActive(L"server failsafe timeout");
                    } else if (displayReqOverrideActive &&
                               now >= displayReqFailsafeDeadline) {
                        restoreDisplayReqIfActive(
                            L"display-req failsafe timeout");
                    }
                    if (!lateConnected) {
                        continue;
                    }
                } else if (wr != WAIT_OBJECT_0 + 1) {
                    CancelIoEx(pipe, &ov);
                    DWORD dummy = 0;
                    if (GetOverlappedResult(pipe, &ov, &dummy, TRUE)) {
                        DisconnectNamedPipe(pipe);
                    }
                    continue;
                } else {
                    DWORD dummy = 0;
                    if (!GetOverlappedResult(pipe, &ov, &dummy, FALSE)) {
                        continue;
                    }
                }
            } else if (err != ERROR_PIPE_CONNECTED) {
                if (WaitForSingleObject(g_stopEvent, 100) == WAIT_OBJECT_0) {
                    break;
                }
                continue;
            }
        }

        PipeRequest req{};
        ResetEvent(ioEvent);
        OVERLAPPED readOv{};
        readOv.hEvent = ioEvent;
        DWORD bytesRead = 0;
        BOOL readOk = ReadFile(pipe, &req, sizeof(req), &bytesRead, &readOv);
        if (!readOk && GetLastError() == ERROR_IO_PENDING) {
            HANDLE waits[2] = {g_stopEvent, ioEvent};
            DWORD wr = WaitForMultipleObjects(2, waits, FALSE, 1000);
            if (wr == WAIT_OBJECT_0 + 1) {
                readOk = GetOverlappedResult(pipe, &readOv, &bytesRead, FALSE);
            } else {
                CancelIoEx(pipe, &readOv);
                DWORD dummy = 0;
                GetOverlappedResult(pipe, &readOv, &dummy, TRUE);
                readOk = FALSE;
            }
        }

        if (readOk && bytesRead == sizeof(PipeRequest)) {
            PipeReply reply{0, 0};
            if (req.cmd == static_cast<uint32_t>(PipeCmd::Trigger)) {
                const DWORD targetSec =
                    (req.targetIdleSeconds >= 1 && req.targetIdleSeconds <= 60)
                        ? req.targetIdleSeconds
                        : 1;
                if (!timeoutOverrideActive) {
                    savedAcTimeout = req.origAcTimeout;
                    savedDcTimeout = req.origDcTimeout;
                }
                if (req.overrideDisplayReq != 0) {
                    if (!displayReqOverrideActive) {
                        savedAllowDisplayAc = req.origAllowDisplayAc;
                        savedAllowDisplayDc = req.origAllowDisplayDc;
                    }
                    const LONG stAllow = SendKernelPolicyDword(
                        kGuidSleepSubgroup, kGuidAllowDisplayRequired,
                        L"ALLOW_DISPLAY_REQUIRED", 0, 0);
                    if (stAllow >= 0) {
                        displayReqOverrideActive = true;
                        displayReqFailsafeDeadline =
                            GetTickCount64() + kDisplayReqFailsafeMs;
                        Sleep(kDisplayReqSettleMs);
                    }
                }

                reply.ntStatus = SendKernelPolicyDword(
                    kGuidVideoSubgroup, kGuidVideoPowerdownTimeout,
                    L"VIDEOIDLE", targetSec, targetSec);
                if (reply.ntStatus >= 0) {
                    timeoutOverrideActive = true;
                    timeoutFailsafeDeadline =
                        GetTickCount64() +
                        static_cast<ULONGLONG>(targetSec) * 1000ULL + 4000ULL;
                    reply.ok = 1;
                } else {
                    restoreDisplayReqIfActive(L"trigger failed");
                }
            } else if (req.cmd ==
                       static_cast<uint32_t>(PipeCmd::RestoreTimeout)) {
                reply.ntStatus = restoreTimeoutIfActive(L"display off");
                if (displayReqOverrideActive) {
                    displayReqFailsafeDeadline =
                        GetTickCount64() + kDisplayReqFailsafeMs;
                }
                reply.ok = (reply.ntStatus >= 0) ? 1 : 0;
            } else if (req.cmd == static_cast<uint32_t>(PipeCmd::RestoreAll)) {
                const LONG st1 = restoreTimeoutIfActive(L"restore all");
                const LONG st2 = restoreDisplayReqIfActive(L"restore all");
                reply.ntStatus = (st1 < 0) ? st1 : st2;
                reply.ok = (reply.ntStatus >= 0) ? 1 : 0;
            }

            ResetEvent(ioEvent);
            OVERLAPPED writeOv{};
            writeOv.hEvent = ioEvent;
            DWORD bytesWritten = 0;
            BOOL writeOk =
                WriteFile(pipe, &reply, sizeof(reply), &bytesWritten, &writeOv);
            if (!writeOk && GetLastError() == ERROR_IO_PENDING) {
                HANDLE waits[2] = {g_stopEvent, ioEvent};
                if (WaitForMultipleObjects(2, waits, FALSE, 1000) ==
                    WAIT_OBJECT_0 + 1) {
                    GetOverlappedResult(pipe, &writeOv, &bytesWritten, FALSE);
                } else {
                    CancelIoEx(pipe, &writeOv);
                    DWORD dummy = 0;
                    GetOverlappedResult(pipe, &writeOv, &dummy, TRUE);
                }
            }
        }

        DisconnectNamedPipe(pipe);
    }

    restoreTimeoutIfActive(L"mod uninit");
    restoreDisplayReqIfActive(L"mod uninit");
    CloseHandle(ioEvent);
    CloseHandle(pipe);
    LogInfo(L"[umpo] Pipe server stopped");
    return 0;
}

// ---------------------------------------------------------------------------
// winlogon.exe Native Resolvers (Soft Lockscreen + Slide to Shutdown)
// ---------------------------------------------------------------------------

bool StructuralFindSetSignal(const LoadedImageInfo& img, void*& outAddr) {
    static constexpr BYTE kCore[] = {0x4C, 0x8B, 0x41, 0x20, 0x48, 0x8B,
                                     0x09, 0x4D, 0x8B, 0x04, 0xD0};
    static constexpr BYTE kMovR9Rdx[] = {0x4C, 0x8B, 0xCA};

    DWORD matchedEntryRva = 0;
    size_t hits = 0;

    for (const auto& sec : img.sections) {
        if ((sec.characteristics & IMAGE_SCN_MEM_EXECUTE) == 0 ||
            sec.size < sizeof(kCore) + 1) {
            continue;
        }
        const BYTE* code = img.base + sec.rva;
        const size_t limit = sec.size - sizeof(kCore) - 1;
        for (size_t i = 0; i <= limit; ++i) {
            if (memcmp(code + i, kCore, sizeof(kCore)) != 0) {
                continue;
            }
            const BYTE nextOp = code[i + sizeof(kCore)];
            if (nextOp != 0xE8 && nextOp != 0xE9) {
                continue;
            }
            const DWORD hitRva = sec.rva + static_cast<DWORD>(i);
            DWORD entryRva = 0;
            RuntimeFuncEntry fn{};
            if (FindFunctionRange(img, hitRva, fn)) {
                entryRva = fn.beginRva;
            } else {
                const size_t scanStart = (i > 32) ? (i - 32) : 0;
                for (size_t j = i; j >= scanStart + sizeof(kMovR9Rdx); --j) {
                    const size_t cand = j - sizeof(kMovR9Rdx);
                    if (memcmp(code + cand, kMovR9Rdx, sizeof(kMovR9Rdx)) ==
                        0) {
                        entryRva = sec.rva + static_cast<DWORD>(cand);
                        break;
                    }
                    if (cand == 0) {
                        break;
                    }
                }
            }
            if (entryRva != 0) {
                if (hits == 0 || matchedEntryRva != entryRva) {
                    matchedEntryRva = entryRva;
                    ++hits;
                }
            }
        }
    }

    if (hits == 1) {
        outAddr = const_cast<BYTE*>(img.base + matchedEntryRva);
        return true;
    }
    return false;
}

bool StructuralFindDelayLock(const LoadedImageInfo& img, void*& outAddr) {
    DWORD strRva = 0;
    if (!FindUniqueWideStringRva(img, L"DelayLockInterval", strRva)) {
        return false;
    }
    const auto xrefs = FindLeaXrefs(img, strRva);
    if (xrefs.size() != 1) {
        return false;
    }

    RuntimeFuncEntry settingsFn{};
    if (!FindFunctionRange(img, xrefs[0], settingsFn)) {
        return false;
    }

    const auto callerXrefs = FindDirectCallXrefs(img, settingsFn.beginRva);
    std::vector<DWORD> uniqueCallers;
    for (DWORD cx : callerXrefs) {
        RuntimeFuncEntry cfn{};
        if (FindFunctionRange(img, cx, cfn)) {
            bool exists = false;
            for (DWORD existing : uniqueCallers) {
                if (existing == cfn.beginRva) {
                    exists = true;
                    break;
                }
            }
            if (!exists) {
                uniqueCallers.push_back(cfn.beginRva);
            }
        }
    }

    DWORD targetRva = settingsFn.beginRva;
    if (uniqueCallers.size() == 1 &&
        !FindDirectCallXrefs(img, uniqueCallers[0]).empty()) {
        targetRva = uniqueCallers[0];
    }

    outAddr = const_cast<BYTE*>(img.base + targetRva);
    return true;
}

bool StructuralFindDisplayOffSignalId(const LoadedImageInfo& img,
                                      DWORD& outSignalId) {
    DWORD actionSucceededStrRva = 0;
    DWORD displayOffStrRva = 0;
    if (!FindUniqueWideStringRva(img, L"Action_Succeeded",
                                 actionSucceededStrRva) ||
        !FindUniqueWideStringRva(img, L"Wl_DisplayOff", displayOffStrRva)) {
        return false;
    }

    const auto baseVa = reinterpret_cast<ULONG_PTR>(img.base);
    const auto sig0Candidates =
        FindAlignedPtrSlots(img, baseVa + actionSucceededStrRva);
    const auto dispCandidates =
        FindAlignedPtrSlots(img, baseVa + displayOffStrRva);
    if (sig0Candidates.empty() || dispCandidates.empty()) {
        return false;
    }

    DWORD matchedId = 0;
    size_t matchCount = 0;
    for (DWORD sig0Rva : sig0Candidates) {
        const auto tableStartSlots = FindAlignedPtrSlots(img, baseVa + sig0Rva);
        for (DWORD tblRva : tableStartSlots) {
            for (DWORD dispRva : dispCandidates) {
                const ULONG_PTR dispVa = baseVa + dispRva;
                for (DWORD k = 1; k < kMaxSignalTableScan; ++k) {
                    const DWORD slotRva = tblRva + k * 8;
                    if (slotRva + sizeof(ULONG_PTR) > img.sizeOfImage) {
                        break;
                    }
                    ULONG_PTR entry = 0;
                    memcpy(&entry, img.base + slotRva, sizeof(entry));
                    if (entry == dispVa) {
                        if (matchCount == 0 || matchedId != k) {
                            matchedId = k;
                            ++matchCount;
                        }
                    }
                }
            }
        }
    }

    if (matchCount == 1) {
        outSignalId = matchedId;
        return true;
    }
    return false;
}

bool StructuralFindSlideToShutdown(const LoadedImageInfo& img,
                                   void* setSignalAddr,
                                   void*& outAccOnWin32K,
                                   void*& outGlobalContext) {
    if (!setSignalAddr) {
        return false;
    }
    const DWORD setSigRva = static_cast<DWORD>(
        reinterpret_cast<const BYTE*>(setSignalAddr) - img.base);

    std::vector<DWORD> accCands;
    for (const auto& fn : img.pdata) {
        const DWORD len = fn.endRva - fn.beginRva;
        if (len < 32 || len > 0x400) {
            continue;
        }
        const BYTE* code = img.base + fn.beginRva;
        bool hasCmpMinus7 = false;
        for (DWORD i = 0; i + 3 <= len; ++i) {
            if (code[i] == 0x83 && code[i + 1] == 0xFA && code[i + 2] == 0xF9) {
                hasCmpMinus7 = true;
                break;
            }
        }
        if (!hasCmpMinus7) {
            continue;
        }

        bool callsSetSig = false;
        for (DWORD i = 0; i + 5 <= len; ++i) {
            if (code[i] == 0xE8 || code[i] == 0xE9) {
                int32_t rel = 0;
                memcpy(&rel, code + i + 1, sizeof(rel));
                const int64_t target =
                    static_cast<int64_t>(fn.beginRva + i + 5) + rel;
                if (target == static_cast<int64_t>(setSigRva)) {
                    callsSetSig = true;
                    break;
                }
            }
        }
        if (callsSetSig) {
            accCands.push_back(fn.beginRva);
        }
    }

    if (accCands.size() != 1) {
        return false;
    }
    const DWORD accRva = accCands[0];

    std::vector<DWORD> ctxCands;
    const auto callSites = FindDirectCallXrefs(img, accRva);
    for (DWORD callRva : callSites) {
        DWORD sectionStart = 0;
        for (const auto& sec : img.sections) {
            if (callRva >= sec.rva && callRva < sec.rva + sec.size) {
                sectionStart = sec.rva;
                break;
            }
        }
        const DWORD scanStart =
            (callRva >= sectionStart + 24) ? (callRva - 24) : sectionStart;
        for (DWORD pos = scanStart; pos + 7 <= callRva; ++pos) {
            const BYTE* p = img.base + pos;
            if (p[0] == 0x48 && p[1] == 0x8D && p[2] == 0x0D) {
                int32_t disp = 0;
                memcpy(&disp, p + 3, sizeof(disp));
                const int64_t ctxRva = static_cast<int64_t>(pos + 7) + disp;
                if (ctxRva > 0 &&
                    ctxRva < static_cast<int64_t>(img.sizeOfImage)) {
                    const DWORD r = static_cast<DWORD>(ctxRva);
                    bool dup = false;
                    for (DWORD existing : ctxCands) {
                        if (existing == r) {
                            dup = true;
                            break;
                        }
                    }
                    if (!dup) {
                        ctxCands.push_back(r);
                    }
                }
            }
        }
    }

    if (ctxCands.size() != 1) {
        return false;
    }

    outAccOnWin32K = const_cast<BYTE*>(img.base + accRva);
    outGlobalContext = const_cast<BYTE*>(img.base + ctxCands[0]);
    return true;
}

std::atomic<int> g_winlogonHooksInFlight{0};

struct ScopedInFlightGuard {
    std::atomic<int>& counter;
    explicit ScopedInFlightGuard(std::atomic<int>& c) : counter(c) {
        counter.fetch_add(1, std::memory_order_acq_rel);
    }
    ~ScopedInFlightGuard() {
        counter.fetch_sub(1, std::memory_order_acq_rel);
    }
};

void WINAPI WlLockGetDelayLock_Hook(void* globalContext, DWORD* outInterval) {
    ScopedInFlightGuard inFlight(g_winlogonHooksInFlight);
    DWORD overrideSec =
        g_pendingDelayOverrideSeconds.load(std::memory_order_acquire);
    if (overrideSec != 0) {
        overrideSec =
            g_pendingDelayOverrideSeconds.exchange(0, std::memory_order_acq_rel);
        const ULONGLONG expiry =
            g_pendingDelayOverrideExpiryTick.load(std::memory_order_acquire);
        if (overrideSec != 0 && GetTickCount64() <= expiry) {
            g_pendingWin8SlateBypassExpiryTick.store(
                expiry, std::memory_order_release);
            if (outInterval) {
                *outInterval = overrideSec;
            }
            LogInfo(L"[winlogon] DelayLock interval overridden (hotkey) -> %lu s",
                    overrideSec);
            return;
        }
    }
    if (g_softLockApplyAll.load(std::memory_order_relaxed)) {
        const DWORD globalSec =
            g_softLockDelaySeconds.load(std::memory_order_relaxed);
        if (outInterval) {
            *outInterval = globalSec;
        }
        LogInfo(L"[winlogon] DelayLock interval overridden (global) -> %lu s",
                globalSec);
        return;
    }
    g_pWlLockGetDelayLockOriginal(globalContext, outInterval);
}

bool IsCodeRva(const LoadedImageInfo& img, DWORD rva) {
    for (const auto& sec : img.sections) {
        if ((sec.characteristics & IMAGE_SCN_MEM_EXECUTE) != 0 &&
            rva >= sec.rva && rva < sec.rva + sec.size) {
            return true;
        }
    }
    return false;
}

bool StructuralFindDelayLockState(const LoadedImageInfo& img,
                                  void*& outExecute,
                                  void*& outExit) {
    // Exact wide string L"DelayLock" referenced by
    // g_xWLGeneric_DelayLock_State: { L"DelayLock", NULL, Execute, Exit, ... }
    // (Note: on Windows 8.0, the string may be preceded by 0x90 padding rather than NUL.)
    constexpr wchar_t kName[] = L"DelayLock";
    constexpr size_t kByteLen = sizeof(kName);
    const auto* needle = reinterpret_cast<const BYTE*>(kName);
    const auto baseVa = reinterpret_cast<ULONG_PTR>(img.base);

    void* foundExec = nullptr;
    void* foundExit = nullptr;
    size_t hits = 0;

    for (const auto& sec : img.sections) {
        if ((sec.characteristics & IMAGE_SCN_MEM_READ) == 0 ||
            (sec.characteristics & IMAGE_SCN_MEM_DISCARDABLE) != 0 ||
            sec.size < kByteLen) {
            continue;
        }
        const BYTE* p = img.base + sec.rva;
        const size_t limit = sec.size - kByteLen;
        for (size_t i = 0; i <= limit; i += 2) {
            if (memcmp(p + i, needle, kByteLen) != 0) {
                continue;
            }
            const DWORD strRva = sec.rva + static_cast<DWORD>(i);
            const auto slots = FindAlignedPtrSlots(img, baseVa + strRva);
            for (DWORD slotRva : slots) {
                if (slotRva + 0x20 > img.sizeOfImage) {
                    continue;
                }
                ULONG_PTR enterVa = 0;
                ULONG_PTR execVa = 0;
                ULONG_PTR exitVa = 0;
                memcpy(&enterVa, img.base + slotRva + 0x08, sizeof(enterVa));
                memcpy(&execVa, img.base + slotRva + 0x10, sizeof(execVa));
                memcpy(&exitVa, img.base + slotRva + 0x18, sizeof(exitVa));
                if (enterVa != 0 || execVa <= baseVa || exitVa <= baseVa) {
                    continue;
                }
                const ULONG_PTR execRva = execVa - baseVa;
                const ULONG_PTR exitRva = exitVa - baseVa;
                if (execRva < img.sizeOfImage && exitRva < img.sizeOfImage &&
                    IsCodeRva(img, static_cast<DWORD>(execRva)) &&
                    IsCodeRva(img, static_cast<DWORD>(exitRva))) {
                    foundExec = reinterpret_cast<void*>(execVa);
                    foundExit = reinterpret_cast<void*>(exitVa);
                    ++hits;
                }
            }
        }
    }

    if (hits == 1) {
        outExecute = foundExec;
        outExit = foundExit;
        return true;
    }
    return false;
}

// Windows 8.0 WLGeneric_DelayLock_Execute gates WluiDelayLocked(0) on
// PlatformRole == PlatformRoleSlate (8), loaded from *(*(callContext+0x8)+0x10)+0x110.
bool HasWin8DelayLockSlateGate(const LoadedImageInfo& img, void* executeAddr) {
    if (!executeAddr || !img.base) {
        return false;
    }
    const auto baseVa = reinterpret_cast<ULONG_PTR>(img.base);
    const auto execVa = reinterpret_cast<ULONG_PTR>(executeAddr);
    if (execVa < baseVa || execVa >= baseVa + img.sizeOfImage) {
        return false;
    }
    const DWORD execRva = static_cast<DWORD>(execVa - baseVa);
    DWORD fnBegin = 0;
    DWORD fnEnd = 0;
    bool foundFn = false;
    for (const auto& fn : img.pdata) {
        if (fn.beginRva == execRva && fn.endRva > fn.beginRva &&
            fn.endRva <= img.sizeOfImage) {
            fnBegin = fn.beginRva;
            fnEnd = fn.endRva;
            foundFn = true;
            break;
        }
    }
    if (!foundFn) {
        return false;
    }
    const BYTE* code = img.base + fnBegin;
    const DWORD len = fnEnd - fnBegin;
    bool hasRoleLoad = false;  // mov eax, [rax+0x110] (8B 80 10 01 00 00)
    bool hasRoleSlot = false;
    BYTE roleSlot = 0x58;      // mov [rsp+disp8], eax (89 44 24 disp8): 0x54 on 9200, 0x58 on 8.0 servicing, 0x68 on 9600
    bool hasSlateCmp = false;  // cmp dword ptr [rsp+disp8], 8 (83 7C 24 disp8 08)
    for (DWORD i = 0; i + 6 <= len; ++i) {
        if (code[i] == 0x8B && code[i + 1] == 0x80 && code[i + 2] == 0x10 &&
            code[i + 3] == 0x01 && code[i + 4] == 0x00 &&
            code[i + 5] == 0x00) {
            hasRoleLoad = true;
            if (i + 10 <= len && code[i + 6] == 0x89 && code[i + 7] == 0x44 &&
                code[i + 8] == 0x24) {
                roleSlot = code[i + 9];
                hasRoleSlot = true;
            }
            break;
        }
    }
    for (DWORD i = 0; i + 5 <= len; ++i) {
        if (code[i] == 0x83 && code[i + 1] == 0x7C && code[i + 2] == 0x24 &&
            code[i + 4] == 0x08 &&
            (hasRoleSlot ? code[i + 3] == roleSlot
                         : (code[i + 3] == 0x54 || code[i + 3] == 0x58 ||
                            code[i + 3] == 0x68))) {
            hasSlateCmp = true;
            break;
        }
    }
    return hasRoleLoad && hasSlateCmp;
}

SRWLOCK g_win8SlateRoleLock = SRWLOCK_INIT;
volatile LONG* g_win8SlateRoleField = nullptr;
LONG g_win8SlateRoleSaved = 0;
int g_win8SlateRoleRefCount = 0;

bool IsWin8SlateMemoryAccessible(const void* ptr, size_t size, bool requireWrite) {
    if (!ptr || size == 0) {
        return false;
    }
    const uintptr_t addr = reinterpret_cast<uintptr_t>(ptr);
    if (addr < 0x10000) {
        return false;
    }
    MEMORY_BASIC_INFORMATION mbi{};
    if (VirtualQuery(ptr, &mbi, sizeof(mbi)) != sizeof(mbi)) {
        return false;
    }
    if (mbi.State != MEM_COMMIT || (mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS))) {
        return false;
    }
    const DWORD protect = mbi.Protect & 0xFF;
    const bool allowed = requireWrite
        ? (protect == PAGE_READWRITE || protect == PAGE_WRITECOPY ||
           protect == PAGE_EXECUTE_READWRITE || protect == PAGE_EXECUTE_WRITECOPY)
        : (protect == PAGE_READONLY || protect == PAGE_READWRITE ||
           protect == PAGE_WRITECOPY || protect == PAGE_EXECUTE_READ ||
           protect == PAGE_EXECUTE_READWRITE || protect == PAGE_EXECUTE_WRITECOPY);
    if (!allowed) {
        return false;
    }
    const uintptr_t regionEnd =
        reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
    return addr <= regionEnd && (regionEnd - addr) >= size;
}

struct ScopedWin8SlateRoleOverride {
    bool active = false;
    explicit ScopedWin8SlateRoleOverride(void* callContext, bool enable) {
        if (!enable || !callContext) {
            return;
        }
        const BYTE* globalCtxSlot = static_cast<const BYTE*>(callContext) + 0x08;
        if (!IsWin8SlateMemoryAccessible(globalCtxSlot, sizeof(BYTE*), false)) {
            return;
        }
        auto* globalCtx = *reinterpret_cast<BYTE* const*>(globalCtxSlot);
        if (!globalCtx ||
            !IsWin8SlateMemoryAccessible(globalCtx + 0x10, sizeof(BYTE*), false)) {
            return;
        }
        auto* subCtx = *reinterpret_cast<BYTE* const*>(globalCtx + 0x10);
        if (!subCtx ||
            !IsWin8SlateMemoryAccessible(subCtx + 0x110, sizeof(LONG), true) ||
            (reinterpret_cast<uintptr_t>(subCtx + 0x110) & (alignof(LONG) - 1)) != 0) {
            return;
        }
        auto* field = reinterpret_cast<volatile LONG*>(subCtx + 0x110);
        bool logged = false;
        LONG savedForLog = 0;
        AcquireSRWLockExclusive(&g_win8SlateRoleLock);
        if (g_win8SlateRoleRefCount == 0) {
            const LONG prev = InterlockedExchange(field, 8);
            if (prev != 8) {
                g_win8SlateRoleField = field;
                g_win8SlateRoleSaved = prev;
                g_win8SlateRoleRefCount = 1;
                active = true;
                logged = true;
                savedForLog = prev;
            }
        } else if (g_win8SlateRoleField == field) {
            ++g_win8SlateRoleRefCount;
            active = true;
        }
        ReleaseSRWLockExclusive(&g_win8SlateRoleLock);
        if (logged) {
            LogInfo(
                L"[winlogon] Win8 DelayLock Slate-role override active (saved=%lu -> 8)",
                static_cast<unsigned long>(savedForLog));
        }
    }
    ~ScopedWin8SlateRoleOverride() {
        if (!active) {
            return;
        }
        AcquireSRWLockExclusive(&g_win8SlateRoleLock);
        if (g_win8SlateRoleRefCount > 0) {
            --g_win8SlateRoleRefCount;
            if (g_win8SlateRoleRefCount == 0 && g_win8SlateRoleField) {
                InterlockedExchange(g_win8SlateRoleField, g_win8SlateRoleSaved);
                g_win8SlateRoleField = nullptr;
                g_win8SlateRoleSaved = 0;
            }
        }
        ReleaseSRWLockExclusive(&g_win8SlateRoleLock);
    }
};

bool StructuralFindGetLockScreenDesktop(const LoadedImageInfo& img,
                                        void*& outAddr) {
    // Windows 10/11 CSession::GetLockScreenDesktop references both
    // L"DisableLockScreenAppNotifications" and L"EnableLostMode".
    DWORD strRva1 = 0;
    DWORD strRva2 = 0;
    if (!FindUniqueWideStringRva(img, L"DisableLockScreenAppNotifications",
                                 strRva1) ||
        !FindUniqueWideStringRva(img, L"EnableLostMode", strRva2)) {
        return false;
    }
    const auto xrefs1 = FindLeaXrefs(img, strRva1);
    const auto xrefs2 = FindLeaXrefs(img, strRva2);
    DWORD matchedBeginRva = 0;
    size_t hits = 0;
    for (DWORD xr1 : xrefs1) {
        RuntimeFuncEntry fn1{};
        if (!FindFunctionRange(img, xr1, fn1)) {
            continue;
        }
        bool hasSecond = false;
        for (DWORD xr2 : xrefs2) {
            RuntimeFuncEntry fn2{};
            if (FindFunctionRange(img, xr2, fn2) &&
                fn2.beginRva == fn1.beginRva) {
                hasSecond = true;
                break;
            }
        }
        if (hasSecond && (hits == 0 || matchedBeginRva != fn1.beginRva)) {
            matchedBeginRva = fn1.beginRva;
            ++hits;
        }
    }
    if (hits == 1) {
        outAddr = const_cast<BYTE*>(img.base + matchedBeginRva);
        return true;
    }
    return false;
}

bool IsLockAppLikelyAvailable() {
    wchar_t lockAppPath[MAX_PATH]{};
    const DWORD n = ExpandEnvironmentStringsW(
        L"%SystemRoot%\\SystemApps\\Microsoft.LockApp_cw5n1h2txyewy\\LockApp.exe",
        lockAppPath, ARRAYSIZE(lockAppPath));
    if (n == 0 || n >= ARRAYSIZE(lockAppPath)) {
        return false;
    }
    const DWORD attrs = GetFileAttributesW(lockAppPath);
    if (attrs == INVALID_FILE_ATTRIBUTES ||
        (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0) {
        return false;
    }

    DWORD mySessionId = 0;
    if (!ProcessIdToSessionId(GetCurrentProcessId(), &mySessionId)) {
        return true;
    }
    PWTS_PROCESS_INFOW procs = nullptr;
    DWORD procCount = 0;
    if (!WTSEnumerateProcessesW(WTS_CURRENT_SERVER_HANDLE, 0, 1, &procs,
                                &procCount)) {
        return true;
    }
    bool explorerFound = false;
    for (DWORD i = 0; i < procCount; ++i) {
        if (procs[i].SessionId == mySessionId && procs[i].pProcessName &&
            _wcsicmp(procs[i].pProcessName, L"explorer.exe") == 0) {
            explorerFound = true;
            break;
        }
    }
    WTSFreeMemory(procs);
    return explorerFound;
}

thread_local int g_delayLockExecuteDepth = 0;

struct ScopedThreadDepth {
    int& depth;
    explicit ScopedThreadDepth(int& d) : depth(d) { ++depth; }
    ~ScopedThreadDepth() { --depth; }
};

bool IsLogonUiTweaksUsingLogonUiLockScreen() {
    static constexpr const wchar_t* kModIds[] = {
        L"local@logonui-tweaks",
        L"logonui-tweaks",
    };
    for (const wchar_t* modId : kModIds) {
        std::wstring modKeyPath =
            L"SOFTWARE\\Windhawk\\Engine\\Mods\\";
        modKeyPath += modId;

        HKEY hModKey = nullptr;
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, modKeyPath.c_str(), 0,
                          KEY_READ | KEY_WOW64_64KEY, &hModKey) !=
            ERROR_SUCCESS) {
            continue;
        }
        DWORD disabled = 0;
        DWORD disabledSize = sizeof(disabled);
        DWORD disabledType = 0;
        const bool isDisabled =
            RegQueryValueExW(hModKey, L"Disabled", nullptr, &disabledType,
                             reinterpret_cast<BYTE*>(&disabled),
                             &disabledSize) == ERROR_SUCCESS &&
            disabledType == REG_DWORD && disabled != 0;
        if (isDisabled) {
            RegCloseKey(hModKey);
            continue;
        }

        HKEY hSettingsKey = nullptr;
        bool useLogonUi = false;
        if (RegOpenKeyExW(hModKey, L"Settings", 0, KEY_READ | KEY_WOW64_64KEY,
                          &hSettingsKey) == ERROR_SUCCESS) {
            DWORD val = 0;
            DWORD valSize = sizeof(val);
            DWORD valType = 0;
            if (RegQueryValueExW(hSettingsKey, L"lockScreen.useLogonUi",
                                 nullptr, &valType,
                                 reinterpret_cast<BYTE*>(&val),
                                 &valSize) == ERROR_SUCCESS &&
                valType == REG_DWORD && val != 0) {
                useLogonUi = true;
            }
            RegCloseKey(hSettingsKey);
        }
        RegCloseKey(hModKey);
        if (useLogonUi) {
            return true;
        }
    }

    // Portable Windhawk fallback: settings are stored in Engine\Mods\<modId>.ini.
    HMODULE selfMod = nullptr;
    if (GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&IsLogonUiTweaksUsingLogonUiLockScreen),
            &selfMod)) {
        wchar_t dllPath[MAX_PATH]{};
        const DWORD len = GetModuleFileNameW(selfMod, dllPath, ARRAYSIZE(dllPath));
        if (len > 0 && len < ARRAYSIZE(dllPath)) {
            std::wstring dir(dllPath, len);
            for (int up = 0; up < 3; ++up) {
                const size_t slash = dir.find_last_of(L"\\/");
                if (slash == std::wstring::npos) {
                    break;
                }
                dir.resize(slash);
                for (const wchar_t* modId : kModIds) {
                    std::wstring iniPath = dir + L"\\" + modId + L".ini";
                    const DWORD attrs = GetFileAttributesW(iniPath.c_str());
                    if (attrs == INVALID_FILE_ATTRIBUTES ||
                        (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0) {
                        continue;
                    }
                    if (GetPrivateProfileIntW(L"Mod", L"Disabled", 0,
                                              iniPath.c_str()) != 0) {
                        continue;
                    }
                    if (GetPrivateProfileIntW(L"Settings",
                                              L"lockScreen.useLogonUi", 0,
                                              iniPath.c_str()) != 0) {
                        return true;
                    }
                }
            }
        }
    }
    return false;
}

DWORD WINAPI GetLockScreenDesktop_Hook(void* sessionThis, void* globalContext) {
    ScopedInFlightGuard inFlight(g_winlogonHooksInFlight);
    const auto mode = static_cast<SoftLockSecureDesktopMode>(
        g_softLockSecureDesktopMode.load(std::memory_order_relaxed));
    if (mode == SoftLockSecureDesktopMode::AlwaysAllLocks) {
        LogInfo(
            L"[winlogon] Lock screen using secure desktop LogonUI (alwaysAllLocks)");
        return 0;
    }
    if (g_delayLockExecuteDepth > 0) {
        if (mode == SoftLockSecureDesktopMode::Always) {
            LogInfo(
                L"[winlogon] DelayLock using secure desktop LogonUI (always)");
            return 0;
        }
        if (mode == SoftLockSecureDesktopMode::Fallback) {
            if (!IsLockAppLikelyAvailable()) {
                LogInfo(
                    L"[winlogon] LockApp/explorer unavailable; falling back to secure desktop LogonUI for DelayLock");
                return 0;
            }
            if (IsLogonUiTweaksUsingLogonUiLockScreen()) {
                LogInfo(
                    L"[winlogon] LogonUI Tweaks lockScreen.useLogonUi enabled; using secure desktop LogonUI for DelayLock");
                return 0;
            }
        }
    }
    return g_pGetLockScreenDesktopOriginal(sessionThis, globalContext);
}

DWORD WINAPI WLGeneric_DelayLock_Execute_Hook(void* callContext) {
    ScopedInFlightGuard inFlight(g_winlogonHooksInFlight);
    ScopedThreadDepth delayLockDepth(g_delayLockExecuteDepth);
    if (g_delayLockStateHooked.load(std::memory_order_acquire)) {
        HWND hwnd = g_controlHwnd.load(std::memory_order_acquire);
        if (hwnd) {
            PostMessageW(hwnd, kMsgSoftLockState, 1, 0);
        }
    }
    bool hotkeyBypassWin8Slate = false;
    const bool hasWin8SlateGate =
        g_win8DelayLockSlateGate.load(std::memory_order_acquire);
    if (hasWin8SlateGate) {
        const ULONGLONG nowTick = GetTickCount64();
        const ULONGLONG slateBypassExpiry =
            g_pendingWin8SlateBypassExpiryTick.exchange(
                0, std::memory_order_acq_rel);
        if (slateBypassExpiry != 0 && nowTick <= slateBypassExpiry) {
            hotkeyBypassWin8Slate = true;
        } else if (g_pendingDelayOverrideSeconds.load(
                       std::memory_order_acquire) != 0 &&
                   nowTick <= g_pendingDelayOverrideExpiryTick.load(
                                  std::memory_order_acquire)) {
            hotkeyBypassWin8Slate = true;
        }
    }
    const bool shouldBypassWin8Slate =
        hasWin8SlateGate &&
        (g_softLockApplyAll.load(std::memory_order_relaxed) ||
         hotkeyBypassWin8Slate);
    ScopedWin8SlateRoleOverride slateOverride(callContext,
                                              shouldBypassWin8Slate);
    return g_pWlDelayLockExecuteOriginal(callContext);
}

void WINAPI WLGeneric_DelayLock_Exit_Hook(void* callContext) {
    ScopedInFlightGuard inFlight(g_winlogonHooksInFlight);
    g_pWlDelayLockExitOriginal(callContext);
    if (g_delayLockStateHooked.load(std::memory_order_acquire)) {
        HWND hwnd = g_controlHwnd.load(std::memory_order_acquire);
        if (hwnd) {
            PostMessageW(hwnd, kMsgSoftLockState, 0, 0);
        }
    }
}

void ResolveAllWinlogonTargets(void*& outSetSignal,
                               void*& outDelayLock,
                               DWORD& outDisplayOffSignalId,
                               void*& outAccOnWin32K,
                               void*& outGlobalContext,
                               void*& outDelayLockExecute,
                               void*& outDelayLockExit,
                               void*& outGetLockScreenDesktop) {
    outSetSignal = nullptr;
    outDelayLock = nullptr;
    outDisplayOffSignalId = kFallbackDisplayOffSignal;
    outAccOnWin32K = nullptr;
    outGlobalContext = nullptr;
    outDelayLockExecute = nullptr;
    outDelayLockExit = nullptr;
    outGetLockScreenDesktop = nullptr;

    LoadedImageInfo img{};
    bool okSet = false;
    bool okDelay = false;
    bool okDispId = false;
    bool okSlide = false;
    bool okDelayState = false;
    bool okGetLockDesk = false;

    if (ParseLoadedImage(GetModuleHandleW(nullptr), img)) {
        okSet = StructuralFindSetSignal(img, outSetSignal);
        okDelay = StructuralFindDelayLock(img, outDelayLock);
        okDispId = StructuralFindDisplayOffSignalId(img, outDisplayOffSignalId);
        okSlide = StructuralFindSlideToShutdown(img, outSetSignal,
                                                outAccOnWin32K,
                                                outGlobalContext);
        okDelayState = StructuralFindDelayLockState(img, outDelayLockExecute,
                                                    outDelayLockExit);
        okGetLockDesk =
            StructuralFindGetLockScreenDesktop(img, outGetLockScreenDesktop);
    }

    if (okSet) {
        LogInfo(L"[winlogon] Offline resolve WlStateMachineSetSignal -> %p",
                outSetSignal);
    }
    if (okDelay) {
        LogInfo(L"[winlogon] Offline resolve DelayLock -> %p", outDelayLock);
    }
    if (okDispId) {
        LogInfo(L"[winlogon] Offline resolve DisplayOff signal ID -> 0x%lX",
                outDisplayOffSignalId);
    }
    if (okSlide) {
        LogInfo(
            L"[winlogon] Offline resolve SlideToShutDown -> fn=%p ctx=%p",
            outAccOnWin32K, outGlobalContext);
    }
    if (okDelayState) {
        LogInfo(
            L"[winlogon] Offline resolve DelayLock state -> exec=%p exit=%p",
            outDelayLockExecute, outDelayLockExit);
    }
    if (okGetLockDesk) {
        LogInfo(
            L"[winlogon] Offline resolve CSession::GetLockScreenDesktop -> %p",
            outGetLockScreenDesktop);
    }

    const bool needSlide = IsWindows81OrNewerOs();
    const bool needGetLockDesk = IsWindows10OrNewerOs();
    if (okSet && okDelay && okDispId && (!needSlide || okSlide) &&
        okDelayState && (!needGetLockDesk || okGetLockDesk)) {
        return;
    }

    LogInfo(
        L"[winlogon] Some targets unresolved offline; checking winlogon.pdb");
    HMODULE wlMod = GetModuleHandleW(nullptr);
    WH_FIND_SYMBOL sym{};
    HANDLE search = wlMod ? Wh_FindFirstSymbol(wlMod, nullptr, &sym) : nullptr;
    if (!search) {
        return;
    }

    void* delayIntervalAddr = nullptr;
    void* delaySettingsAddr = nullptr;
    const void* const* signalsTable = nullptr;
    const void* displayOffSignalPtr = nullptr;

    do {
        const wchar_t* undec = sym.symbol ? sym.symbol : L"";
        const wchar_t* dec = sym.symbolDecorated ? sym.symbolDecorated : L"";

        if (!outSetSignal &&
            MatchesSymbol(dec, undec, L"?WlStateMachineSetSignal@@",
                          L"WlStateMachineSetSignal(",
                          L"WlStateMachineSetSignal")) {
            outSetSignal = sym.address;
        } else if (!outDelayLock && !delayIntervalAddr &&
                   MatchesSymbol(dec, undec, L"?WlLockGetDelayLockInterval@@",
                                 L"WlLockGetDelayLockInterval(",
                                 L"WlLockGetDelayLockInterval")) {
            delayIntervalAddr = sym.address;
        } else if (!outDelayLock && !delaySettingsAddr &&
                   MatchesSymbol(dec, undec, L"?WlLockGetDelayLockSettings@@",
                                 L"WlLockGetDelayLockSettings(",
                                 L"WlLockGetDelayLockSettings")) {
            delaySettingsAddr = sym.address;
        } else if (!okDispId && !signalsTable &&
                   MatchesSymbol(dec, undec, L"?g_rpWLGeneric_Signals@@",
                                 L"g_rpWLGeneric_Signals",
                                 L"g_rpWLGeneric_Signals")) {
            signalsTable = reinterpret_cast<const void* const*>(sym.address);
        } else if (!okDispId && !displayOffSignalPtr &&
                   MatchesSymbol(dec, undec, L"?g_xWl_DisplayOff_Signal@@",
                                 L"g_xWl_DisplayOff_Signal",
                                 L"g_xWl_DisplayOff_Signal")) {
            displayOffSignalPtr = sym.address;
        } else if (!outGetLockScreenDesktop &&
                   MatchesSymbol(dec, undec,
                                 L"?GetLockScreenDesktop@CSession@@",
                                 L"CSession::GetLockScreenDesktop(",
                                 L"CSession::GetLockScreenDesktop")) {
            outGetLockScreenDesktop = sym.address;
        } else if (!outAccOnWin32K &&
                   MatchesSymbol(dec, undec,
                                 L"?WlAccessibilityOnWin32KMessage@@",
                                 L"WlAccessibilityOnWin32KMessage(",
                                 L"WlAccessibilityOnWin32KMessage")) {
            outAccOnWin32K = sym.address;
        } else if (!outGlobalContext &&
                   MatchesSymbol(dec, undec, L"?xGlobalContext@@",
                                 L"xGlobalContext", L"xGlobalContext")) {
            outGlobalContext = sym.address;
        } else if (!outDelayLockExecute &&
                   MatchesSymbol(dec, undec, L"?WLGeneric_DelayLock_Execute@@",
                                 L"WLGeneric_DelayLock_Execute(",
                                 L"WLGeneric_DelayLock_Execute")) {
            outDelayLockExecute = sym.address;
        } else if (!outDelayLockExit &&
                   MatchesSymbol(dec, undec, L"?WLGeneric_DelayLock_Exit@@",
                                 L"WLGeneric_DelayLock_Exit(",
                                 L"WLGeneric_DelayLock_Exit")) {
            outDelayLockExit = sym.address;
        }
    } while (Wh_FindNextSymbol(search, &sym));
    Wh_FindCloseSymbol(search);

    if (!outDelayLock) {
        outDelayLock =
            delayIntervalAddr ? delayIntervalAddr : delaySettingsAddr;
    }
    if (!okDispId && signalsTable && displayOffSignalPtr) {
        for (DWORD i = 0; i < kMaxSignalTableScan; ++i) {
            if (signalsTable[i] == displayOffSignalPtr) {
                outDisplayOffSignalId = i;
                break;
            }
        }
    }
}

// ---------------------------------------------------------------------------
// winlogon.exe Actions: Screen Off, Soft Lockscreen, Slide to Shutdown, Remap
// ---------------------------------------------------------------------------

struct PowerDefaults {
    DWORD videoAc = 0;
    DWORD videoDc = 0;
    DWORD allowDisplayAc = 1;
    DWORD allowDisplayDc = 1;
};

bool ReadCurrentPowerDefaultsReadOnly(PowerDefaults& out) {
    GUID* active = nullptr;
    DWORD err = PowerGetActiveScheme(nullptr, &active);
    if (err != ERROR_SUCCESS || !active) {
        LogAlways(L"[winlogon] PowerGetActiveScheme failed: %lu", err);
        return false;
    }

    DWORD ac = 0;
    DWORD dc = 0;
    DWORD acErr = PowerReadACValueIndex(
        nullptr, active, &kGuidVideoSubgroup, &kGuidVideoPowerdownTimeout, &ac);
    DWORD dcErr = PowerReadDCValueIndex(
        nullptr, active, &kGuidVideoSubgroup, &kGuidVideoPowerdownTimeout, &dc);

    DWORD allowAc = 1;
    DWORD allowDc = 1;
    if (PowerReadACValueIndex(nullptr, active, &kGuidSleepSubgroup,
                              &kGuidAllowDisplayRequired,
                              &allowAc) != ERROR_SUCCESS) {
        allowAc = 1;
    }
    if (PowerReadDCValueIndex(nullptr, active, &kGuidSleepSubgroup,
                              &kGuidAllowDisplayRequired,
                              &allowDc) != ERROR_SUCCESS) {
        allowDc = 1;
    }

    LocalFree(active);

    if (acErr != ERROR_SUCCESS || dcErr != ERROR_SUCCESS) {
        LogAlways(
            L"[winlogon] Failed to read VIDEOIDLE (AC err=%lu, DC err=%lu)",
            acErr, dcErr);
        return false;
    }

    out.videoAc = ac;
    out.videoDc = dc;
    out.allowDisplayAc = allowAc;
    out.allowDisplayDc = allowDc;
    return true;
}

bool SendPipeCommand(PipeCmd cmd,
                     DWORD targetIdleSeconds = 1,
                     const PowerDefaults& defaults = {},
                     bool overrideDisplayReq = false) {
    PipeRequest req{};
    req.cmd = static_cast<uint32_t>(cmd);
    req.targetIdleSeconds = targetIdleSeconds;
    req.origAcTimeout = defaults.videoAc;
    req.origDcTimeout = defaults.videoDc;
    req.origAllowDisplayAc = defaults.allowDisplayAc;
    req.origAllowDisplayDc = defaults.allowDisplayDc;
    req.overrideDisplayReq = overrideDisplayReq ? 1u : 0u;

    PipeReply reply{};
    DWORD bytesRead = 0;
    if (!CallNamedPipeW(kPipeName, &req, sizeof(req), &reply, sizeof(reply),
                        &bytesRead, 1500)) {
        DWORD err = GetLastError();
        LogAlways(
            L"[winlogon] CallNamedPipeW(%s) failed (err=%lu). Ensure svchost.exe is in Windhawk's Process inclusion list.",
            kPipeName, err);
        return false;
    }
    if (bytesRead != sizeof(reply) || !reply.ok) {
        LogAlways(L"[winlogon] umpo pipe returned failure (ntStatus=0x%08lX)",
                  static_cast<unsigned long>(reply.ntStatus));
        return false;
    }
    return true;
}

LRESULT CALLBACK BlackoutWndProc(HWND hwnd,
                                 UINT msg,
                                 WPARAM wParam,
                                 LPARAM lParam) {
    switch (msg) {
        case WM_SETCURSOR:
            SetCursor(nullptr);
            return TRUE;
        case WM_ERASEBKGND:
            return TRUE;
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd, &ps);
            FillRect(hdc, &ps.rcPaint,
                     static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;
        case WM_NCHITTEST:
            return HTCLIENT;
        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

void ShowBlackoutOverlay() {
    if (!g_instantBlackout.load(std::memory_order_relaxed) || g_blackoutHwnd) {
        return;
    }
    const int x = GetSystemMetrics(SM_XVIRTUALSCREEN);
    const int y = GetSystemMetrics(SM_YVIRTUALSCREEN);
    const int cx = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    const int cy = GetSystemMetrics(SM_CYVIRTUALSCREEN);

    g_blackoutHwnd = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        kBlackoutWindowClass, L"", WS_POPUP, x, y, cx, cy, nullptr, nullptr,
        GetModInstance(), nullptr);
    if (g_blackoutHwnd) {
        SetWindowPos(g_blackoutHwnd, HWND_TOPMOST, x, y, cx, cy,
                     SWP_SHOWWINDOW | SWP_NOACTIVATE);
        UpdateWindow(g_blackoutHwnd);
    }
}

void DestroyBlackoutOverlay() {
    if (g_blackoutHwnd) {
        DestroyWindow(g_blackoutHwnd);
        g_blackoutHwnd = nullptr;
    }
}

bool IsWakeGuardActive() {
    if (!g_displayOn) {
        return true;
    }
    return g_lastDisplayOnTick != 0 &&
           (GetTickCount64() - g_lastDisplayOnTick) < kWakeGuardMs;
}

bool IsActiveConsoleSession() {
    DWORD currentSessionId = 0;
    return ProcessIdToSessionId(GetCurrentProcessId(), &currentSessionId) &&
           currentSessionId == WTSGetActiveConsoleSessionId();
}

void FinishFlowRestoreTimeoutOnly(HWND hwnd, const wchar_t* reason) {
    KillTimer(hwnd, kTimerWatchdog);
    if (g_flowActive) {
        g_flowActive = false;
        LogInfo(L"[winlogon] Restoring kernel VIDEOIDLE (%s)", reason);
        SendPipeCommand(PipeCmd::RestoreTimeout);
    }
    DestroyBlackoutOverlay();
}

void FinishFlowRestoreAll(HWND hwnd, const wchar_t* reason) {
    KillTimer(hwnd, kTimerWatchdog);
    if (g_flowActive || g_displayReqOverridden) {
        g_flowActive = false;
        g_displayReqOverridden = false;
        LogInfo(
            L"[winlogon] Restoring kernel VIDEOIDLE & ALLOW_DISPLAY_REQUIRED (%s)",
            reason);
        SendPipeCommand(PipeCmd::RestoreAll);
    }
    DestroyBlackoutOverlay();
}

void TriggerNativeInstantScreenOff(const wchar_t* source) {
    static NtPowerInformation_t pNtPowerInformation =
        reinterpret_cast<NtPowerInformation_t>(
            GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtPowerInformation"));
    if (!pNtPowerInformation) {
        LogAlways(L"[winlogon] NtPowerInformation not found in ntdll.dll");
        return;
    }
    if (g_lockOnScreenOff.load(std::memory_order_relaxed)) {
        LockWorkStation();
    }
    const LONG st =
        pNtPowerInformation(kPowerInfoScreenOff, nullptr, 0, nullptr, 0);
    LogInfo(
        L"[winlogon] Native NtPowerInformation(ScreenOff) via %s -> 0x%08lX",
        source, static_cast<unsigned long>(st));
}

void TriggerScreenOff(HWND hwnd, const wchar_t* source) {
    if (!IsActiveConsoleSession()) {
        LogInfo(
            L"[winlogon] Screen Off (%s) ignored: not active console session",
            source);
        return;
    }

    const auto method = static_cast<ScreenOffMethod>(
        g_screenOffMethod.load(std::memory_order_relaxed));
    if (method == ScreenOffMethod::NativeScreenOff) {
        TriggerNativeInstantScreenOff(source);
        return;
    }

    if (g_flowActive) {
        LogInfo(L"[winlogon] Screen Off (%s) ignored: flow already active",
                source);
        return;
    }

    PowerDefaults defaults{};
    if (!ReadCurrentPowerDefaultsReadOnly(defaults)) {
        return;
    }

    const DWORD targetIdleSec =
        g_screenOffIdleSeconds.load(std::memory_order_relaxed);
    const bool overrideDispReq =
        g_overrideDisplayRequests.load(std::memory_order_relaxed);

    ShowBlackoutOverlay();

    if (!SendPipeCommand(PipeCmd::Trigger, targetIdleSec, defaults,
                         overrideDispReq)) {
        DestroyBlackoutOverlay();
        return;
    }

    g_flowActive = true;
    if (overrideDispReq) {
        g_displayReqOverridden = true;
    }
    const DWORD watchdogMs = targetIdleSec * 1000 + 3000;
    SetTimer(hwnd, kTimerWatchdog, watchdogMs, nullptr);
    LogInfo(
        L"[winlogon] Armed VIDEOIDLE=%lus%s via %s (orig AC=%lus DC=%lus)",
        targetIdleSec,
        overrideDispReq ? L" + ALLOW_DISPLAY_REQUIRED=0" : L"", source,
        defaults.videoAc, defaults.videoDc);
}

void TriggerSoftLockscreen(HWND hwnd) {
    if (!g_softLockReady || !g_pWlStateMachineSetSignal) {
        LogAlways(
            L"[winlogon] Soft Lockscreen unavailable (targets not resolved)");
        return;
    }
    if (!IsActiveConsoleSession()) {
        return;
    }

    const DWORD delaySec =
        g_softLockDelaySeconds.load(std::memory_order_relaxed);
    g_pendingDelayOverrideExpiryTick.store(GetTickCount64() + kOverrideExpiryMs,
                                           std::memory_order_release);
    g_pendingDelayOverrideSeconds.store(delaySec, std::memory_order_release);

    const DWORD rc = g_pWlStateMachineSetSignal(g_displayOffSignalId, nullptr);
    LogInfo(
        L"[winlogon] Soft Lockscreen WlStateMachineSetSignal(0x%lX) -> %lu (delay=%lus)",
        g_displayOffSignalId, rc, delaySec);
    if (rc != 0) {
        g_pendingDelayOverrideSeconds.store(0, std::memory_order_release);
        return;
    }

    (void)hwnd;
}

void TriggerSlideToShutdown() {
    if (!g_slideToShutdownReady || !g_pWlAccessibilityOnWin32KMessage ||
        !g_pWlGlobalContext) {
        LogAlways(
            L"[winlogon] Slide to Shutdown unavailable (targets not resolved)");
        return;
    }
    if (!IsActiveConsoleSession()) {
        return;
    }

    const BOOL ok = g_pWlAccessibilityOnWin32KMessage(
        g_pWlGlobalContext, kAccessNotifySlideToShutdown);
    LogInfo(
        L"[winlogon] Native Slide to Shutdown WlAccessibilityOnWin32KMessage(-7) -> %d",
        ok);
}

using RtlAdjustPrivilege_t = LONG(NTAPI*)(ULONG privilege,
                                          BOOLEAN enable,
                                          BOOLEAN currentThread,
                                          PBOOLEAN enabled);
using NtRaiseHardError_t = LONG(NTAPI*)(LONG errorStatus,
                                        ULONG numberOfParameters,
                                        ULONG unicodeStringParameterMask,
                                        PULONG_PTR parameters,
                                        ULONG validResponseOption,
                                        PULONG response);

void TriggerManualBsod() {
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    if (!ntdll) {
        return;
    }
    auto pRtlAdjustPrivilege = reinterpret_cast<RtlAdjustPrivilege_t>(
        GetProcAddress(ntdll, "RtlAdjustPrivilege"));
    auto pNtRaiseHardError = reinterpret_cast<NtRaiseHardError_t>(
        GetProcAddress(ntdll, "NtRaiseHardError"));
    if (!pRtlAdjustPrivilege || !pNtRaiseHardError) {
        LogAlways(L"[winlogon] Manual BSoD unavailable (ntdll exports missing)");
        return;
    }

    BOOLEAN prevEnabled = FALSE;
    // SeShutdownPrivilege = 19
    pRtlAdjustPrivilege(19, TRUE, FALSE, &prevEnabled);
    ULONG response = 0;
    // 0xDEADDEAD = MANUALLY_INITIATED_CRASH1, OptionShutdownSystem = 6
    const LONG st = pNtRaiseHardError(static_cast<LONG>(0xDEADDEADu), 0, 0,
                                      nullptr, 6, &response);
    LogAlways(L"[winlogon] NtRaiseHardError(0xDEADDEAD) returned 0x%08lX", st);
}

struct ScopedShutdownPrivilege {
    RtlAdjustPrivilege_t adjust = nullptr;
    BOOLEAN prevEnabled = FALSE;
    bool acquired = false;

    ScopedShutdownPrivilege() {
        HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
        if (!ntdll) return;
        adjust = reinterpret_cast<RtlAdjustPrivilege_t>(
            GetProcAddress(ntdll, "RtlAdjustPrivilege"));
        if (!adjust) return;
        const LONG st = adjust(19, TRUE, FALSE, &prevEnabled);
        if (st >= 0) {
            acquired = true;
        } else {
            LogAlways(L"[winlogon] RtlAdjustPrivilege(SeShutdown) failed: 0x%08lX", st);
        }
    }

    ~ScopedShutdownPrivilege() {
        if (acquired && !prevEnabled && adjust) {
            BOOLEAN ignored = FALSE;
            adjust(19, FALSE, FALSE, &ignored);
        }
    }
};

void TriggerGracefulShutdown() {
    ScopedShutdownPrivilege priv;
    if (!InitiateSystemShutdownExW(nullptr, nullptr, 0, FALSE, FALSE,
                                   SHTDN_REASON_MAJOR_OTHER |
                                       SHTDN_REASON_MINOR_OTHER |
                                       SHTDN_REASON_FLAG_PLANNED)) {
        LogAlways(L"[winlogon] InitiateSystemShutdownExW failed (%lu)", GetLastError());
    }
}

void TriggerSuspendState(BOOLEAN hibernate) {
    if (!hibernate) {
        SYSTEM_POWER_CAPABILITIES caps{};
        // MinGW-w64 winnt.h omits SYSTEM_POWER_CAPABILITIES::AoAc; S0 Modern
        // Standby and S1-S3 are mutually exclusive in ACPI.
        if (GetPwrCapabilities(&caps) && !caps.SystemS1 && !caps.SystemS2 &&
            !caps.SystemS3) {
            static NtPowerInformation_t pNtPowerInformation =
                reinterpret_cast<NtPowerInformation_t>(GetProcAddress(
                    GetModuleHandleW(L"ntdll.dll"), "NtPowerInformation"));
            if (pNtPowerInformation) {
                const LONG st = pNtPowerInformation(kPowerInfoScreenOff,
                                                    nullptr, 0, nullptr, 0);
                LogInfo(
                    L"[winlogon] Triggered Modern Standby Sleep via NtPowerInformation(ScreenOff) -> 0x%08lX",
                    static_cast<unsigned long>(st));
                return;
            }
        }
    }
    ScopedShutdownPrivilege priv;
    if (!SetSuspendState(hibernate, FALSE, FALSE)) {
        LogAlways(L"[winlogon] SetSuspendState(hibernate=%d) failed (%lu)",
                  hibernate ? 1 : 0, GetLastError());
    }
}

void TriggerScreenRotation(DWORD targetOrientation, const wchar_t* label);
void ArmPowerButtonChord(HWND hwnd);
void DisarmPowerButtonChord(HWND hwnd);
void DestroyChordOsd();
void LoadPowerButtonChordSettings();
bool HandlePowerButtonChordHotkey(HWND hwnd, int id);

void ExecutePowerButtonAction(HWND hwnd,
                              PowerButtonAction action,
                              const wchar_t* label) {
    if (action == PowerButtonAction::None) {
        return;
    }
    if (!IsActiveConsoleSession()) {
        return;
    }
    LogInfo(L"[winlogon] Power button %s -> action=%u", label,
            static_cast<unsigned>(action));
    switch (action) {
        case PowerButtonAction::ScreenOff:
            if (!IsWakeGuardActive()) {
                TriggerScreenOff(hwnd, label);
            }
            break;
        case PowerButtonAction::TurnOffDisplay:
            if (!IsWakeGuardActive()) {
                static NtPowerInformation_t pNtPowerInformation =
                    reinterpret_cast<NtPowerInformation_t>(GetProcAddress(
                        GetModuleHandleW(L"ntdll.dll"), "NtPowerInformation"));
                if (pNtPowerInformation) {
                    const LONG st = pNtPowerInformation(
                        kPowerInfoScreenOff, nullptr, 0, nullptr, 0);
                    LogInfo(
                        L"[winlogon] Native Turn off the display via %s -> 0x%08lX",
                        label, static_cast<unsigned long>(st));
                }
            }
            break;
        case PowerButtonAction::SoftLock:
            TriggerSoftLockscreen(hwnd);
            break;
        case PowerButtonAction::SlideToShutdown:
            TriggerSlideToShutdown();
            break;
        case PowerButtonAction::Sleep:
            TriggerSuspendState(FALSE);
            break;
        case PowerButtonAction::Hibernate:
            TriggerSuspendState(TRUE);
            break;
        case PowerButtonAction::Shutdown:
            TriggerGracefulShutdown();
            break;
        case PowerButtonAction::Bsod:
            TriggerManualBsod();
            break;
        case PowerButtonAction::RotateLandscape:
            TriggerScreenRotation(DMDO_DEFAULT, L"Landscape (0 deg)");
            break;
        case PowerButtonAction::RotatePortrait:
            TriggerScreenRotation(DMDO_90, L"Portrait (90 deg)");
            break;
        case PowerButtonAction::RotateLandscapeFlipped:
            TriggerScreenRotation(DMDO_180, L"Landscape Flipped (180 deg)");
            break;
        case PowerButtonAction::RotatePortraitFlipped:
            TriggerScreenRotation(DMDO_270, L"Portrait Flipped (270 deg)");
            break;
        case PowerButtonAction::Cancel:
        case PowerButtonAction::None:
        default:
            break;
    }
}

void FlushPowerButtonTaps(HWND hwnd) {
    KillTimer(hwnd, kTimerPowerButtonTap);
    KillTimer(hwnd, kTimerPowerButtonFlushGrace);
    const int count = g_powerBtnTapCount;
    g_powerBtnTapCount = 0;
    if (count <= 0) {
        return;
    }
    if (count == 1) {
        if (g_powerChordActive) {
            // Multi-tap window expired on a single press: transition to
            // chord-only phase until chordWindowMs expires (or a chord key /
            // cancel press arrives).
            g_powerChordInTapPhase = false;
            return;
        }
        ExecutePowerButtonAction(
            hwnd,
            static_cast<PowerButtonAction>(
                g_powerButtonSingleAction.load(std::memory_order_relaxed)),
            L"single press");
    } else if (count == 2) {
        ExecutePowerButtonAction(
            hwnd,
            static_cast<PowerButtonAction>(
                g_powerButtonDoubleAction.load(std::memory_order_relaxed)),
            L"double press");
    } else {
        ExecutePowerButtonAction(
            hwnd,
            static_cast<PowerButtonAction>(
                g_powerButtonTripleAction.load(std::memory_order_relaxed)),
            L"triple press");
    }
}

void HandlePowerButtonTap(HWND hwnd, ULONGLONG eventTimeMs) {
    const bool multiTapEnabled =
        g_powerButtonEnable.load(std::memory_order_relaxed);
    const bool chordEnabled =
        g_powerButtonChordEnable.load(std::memory_order_relaxed) &&
        !g_powerButtonChords.empty();
    if (!multiTapEnabled && !chordEnabled) {
        return;
    }

    const DWORD windowMs =
        g_powerButtonTapWindowMs.load(std::memory_order_relaxed);

    // If a chord window is currently open:
    //  - In the chord-only phase (after tapWindowMs or when no double/triple
    //    press is configured): pressing the power button cancels the chord
    //    window, just like Escape.
    //  - Still inside tapWindowMs: if the physical tap arrived after
    //    tapWindowMs, cancel the chord; otherwise disarm the chord + OSD and
    //    fall through to normal multi-tap counting (double / triple press).
    if (g_powerChordActive) {
        const bool tapWindowElapsed =
            !g_powerChordInTapPhase ||
            (eventTimeMs >= g_powerBtnLastTapEventMs &&
             (eventTimeMs - g_powerBtnLastTapEventMs) > windowMs);
        if (tapWindowElapsed) {
            KillTimer(hwnd, kTimerPowerButtonTap);
            KillTimer(hwnd, kTimerPowerButtonFlushGrace);
            g_powerBtnTapCount = 0;
            DisarmPowerButtonChord(hwnd);
            LogInfo(L"[winlogon] Power button chord cancelled (power button)");
            return;
        }
        DisarmPowerButtonChord(hwnd);
    }

    const auto singleAct = static_cast<PowerButtonAction>(
        g_powerButtonSingleAction.load(std::memory_order_relaxed));
    const auto doubleAct =
        multiTapEnabled
            ? static_cast<PowerButtonAction>(
                  g_powerButtonDoubleAction.load(std::memory_order_relaxed))
            : PowerButtonAction::None;
    const auto tripleAct =
        multiTapEnabled
            ? static_cast<PowerButtonAction>(
                  g_powerButtonTripleAction.load(std::memory_order_relaxed))
            : PowerButtonAction::None;

    const bool hasMultiTap =
        (doubleAct != PowerButtonAction::None ||
         tripleAct != PowerButtonAction::None);

    // Fresh tap #1 with chording enabled: arm chord keys + OSD immediately.
    if (chordEnabled && g_powerBtnTapCount == 0) {
        KillTimer(hwnd, kTimerPowerButtonTap);
        KillTimer(hwnd, kTimerPowerButtonFlushGrace);
        ArmPowerButtonChord(hwnd);
        g_powerBtnLastTapEventMs = eventTimeMs;
        if (hasMultiTap) {
            g_powerChordInTapPhase = true;
            g_powerBtnTapCount = 1;
            LogInfo(L"[winlogon] ACPI power button tap #1 (chord armed, ts=%I64u ms)",
                    eventTimeMs);
            SetTimer(hwnd, kTimerPowerButtonTap, windowMs, nullptr);
        } else {
            g_powerChordInTapPhase = false;
            g_powerBtnTapCount = 0;
        }
        return;
    }

    const int maxConfiguredTaps =
        (tripleAct != PowerButtonAction::None)
            ? 3
            : ((doubleAct != PowerButtonAction::None)
                   ? 2
                   : ((singleAct != PowerButtonAction::None) ? 1 : 0));
    if (maxConfiguredTaps == 0) {
        KillTimer(hwnd, kTimerPowerButtonTap);
        KillTimer(hwnd, kTimerPowerButtonFlushGrace);
        g_powerBtnTapCount = 0;
        return;
    }

    KillTimer(hwnd, kTimerPowerButtonFlushGrace);

    if (g_powerBtnTapCount > 0 && eventTimeMs >= g_powerBtnLastTapEventMs &&
        (eventTimeMs - g_powerBtnLastTapEventMs) > windowMs) {
        FlushPowerButtonTaps(hwnd);
    }

    g_powerBtnTapCount++;
    g_powerBtnLastTapEventMs = eventTimeMs;
    LogInfo(L"[winlogon] ACPI power button tap #%d (ts=%I64u ms)",
            g_powerBtnTapCount, eventTimeMs);

    if (g_powerBtnTapCount >= maxConfiguredTaps) {
        FlushPowerButtonTaps(hwnd);
    } else {
        // Respect tapWindowMs directly; when this timer fires we explicitly
        // flush the kernel ETW buffer (EVENT_TRACE_CONTROL_FLUSH) before
        // committing the tap count, avoiding the 1100 ms FlushTimer floor.
        SetTimer(hwnd, kTimerPowerButtonTap, windowMs, nullptr);
    }
}

VOID WINAPI AcpiButtonEventRecordCallback(PEVENT_RECORD eventRecord) {
    if (!eventRecord || g_acpiTraceStopping.load(std::memory_order_acquire)) {
        return;
    }
    if (!GuidEqual(eventRecord->EventHeader.ProviderId,
                   kGuidKernelAcpiProvider)) {
        return;
    }
    if (eventRecord->EventHeader.EventDescriptor.Id !=
        kAcpiEventButtonNotification) {
        return;
    }

    // Verified payload layout from acpi!AcpiDiagTraceButtonNotification:
    //   UINT16 NameLength (WCHAR count)
    //   WCHAR  Name[NameLength]
    //   UINT32 Capabilities (bit 0 = SYS_BUTTON_POWER)
    //   UINT32 Events       (bit 0 = SYS_BUTTON_POWER, bit 31 = SYS_BUTTON_WAKE)
    const auto* data = static_cast<const uint8_t*>(eventRecord->UserData);
    const USHORT len = eventRecord->UserDataLength;
    if (!data || len < sizeof(UINT16) + sizeof(UINT32) * 2) {
        return;
    }

    UINT16 nameChars = 0;
    std::memcpy(&nameChars, data, sizeof(nameChars));
    const size_t offset =
        sizeof(UINT16) + static_cast<size_t>(nameChars) * sizeof(WCHAR);
    if (offset + sizeof(UINT32) * 2 > len) {
        return;
    }

    UINT32 events = 0;
    std::memcpy(&events, data + offset + sizeof(UINT32), sizeof(events));

    if ((events & kSysButtonPowerFlag) == 0 ||
        (events & kSysButtonWakeFlag) != 0) {
        return;
    }

    // Without PROCESS_TRACE_MODE_RAW_TIMESTAMP, ETW delivers TimeStamp as
    // 100-ns FILETIME ticks (even when ClientContext = 1 / QPC is configured).
    ULONGLONG eventMs = GetTickCount64();
    const LONGLONG rawTs = eventRecord->EventHeader.TimeStamp.QuadPart;
    if (rawTs > 0) {
        eventMs = static_cast<ULONGLONG>(rawTs) / 10000ULL;
    }
    // Only advance debounce timestamp when an event is actually accepted.
    ULONGLONG prevMs = g_lastAcpiPowerBtnEventMs.load(std::memory_order_relaxed);
    for (;;) {
        if (prevMs != 0 && eventMs >= prevMs &&
            (eventMs - prevMs) < kPowerBtnDebounceMs) {
            return;
        }
        if (g_lastAcpiPowerBtnEventMs.compare_exchange_weak(
                prevMs, eventMs, std::memory_order_acq_rel,
                std::memory_order_relaxed)) {
            break;
        }
    }

    static_assert(sizeof(WPARAM) >= sizeof(ULONGLONG),
                  "x64 required for 64-bit timestamp WPARAM");
    HWND hwnd = g_controlHwnd.load(std::memory_order_acquire);
    if (hwnd) {
        PostMessageW(hwnd, kMsgPowerButtonTap, static_cast<WPARAM>(eventMs), 0);
    }
}

std::wstring BuildAcpiTraceSessionName() {
    DWORD sid = 0;
    ProcessIdToSessionId(GetCurrentProcessId(), &sid);
    wchar_t buf[96];
    _snwprintf(buf, ARRAYSIZE(buf) - 1, L"WinlogonTweaksAcpiBtn_S%lu", sid);
    buf[ARRAYSIZE(buf) - 1] = L'\0';
    return buf;
}

void StopAcpiTraceSessionByName(const std::wstring& sessionName) {
    if (sessionName.empty()) {
        return;
    }
    const size_t nameBytes = (sessionName.size() + 1) * sizeof(WCHAR);
    const size_t logFileBytes = (MAX_PATH + 1) * sizeof(WCHAR);
    const size_t totalBytes =
        sizeof(EVENT_TRACE_PROPERTIES) + nameBytes + logFileBytes;
    std::vector<uint8_t> buf(totalBytes, 0);
    auto* props = reinterpret_cast<EVENT_TRACE_PROPERTIES*>(buf.data());
    props->Wnode.BufferSize = static_cast<ULONG>(totalBytes);
    props->LoggerNameOffset = sizeof(EVENT_TRACE_PROPERTIES);
    ControlTraceW(0, sessionName.c_str(), props, EVENT_TRACE_CONTROL_STOP);
}

void FlushAcpiTraceSession() {
    AcquireSRWLockShared(&g_acpiTraceLock);
    const std::wstring sessionName = g_acpiTraceSessionName;
    ReleaseSRWLockShared(&g_acpiTraceLock);
    if (sessionName.empty()) {
        return;
    }
    const size_t nameBytes = (sessionName.size() + 1) * sizeof(WCHAR);
    const size_t logFileBytes = (MAX_PATH + 1) * sizeof(WCHAR);
    const size_t totalBytes =
        sizeof(EVENT_TRACE_PROPERTIES) + nameBytes + logFileBytes;
    std::vector<uint8_t> buf(totalBytes, 0);
    auto* props = reinterpret_cast<EVENT_TRACE_PROPERTIES*>(buf.data());
    props->Wnode.BufferSize = static_cast<ULONG>(totalBytes);
    props->LoggerNameOffset = sizeof(EVENT_TRACE_PROPERTIES);
    ControlTraceW(0, sessionName.c_str(), props, EVENT_TRACE_CONTROL_FLUSH);
}

DWORD WINAPI AcpiPowerButtonTraceThread(LPVOID) {
    std::wstring sessionName;
    AcquireSRWLockExclusive(&g_acpiTraceLock);
    if (g_acpiTraceStopping.load(std::memory_order_acquire)) {
        ReleaseSRWLockExclusive(&g_acpiTraceLock);
        return 0;
    }
    sessionName = g_acpiTraceSessionName;
    ReleaseSRWLockExclusive(&g_acpiTraceLock);

    StopAcpiTraceSessionByName(sessionName);
    if (g_acpiTraceStopping.load(std::memory_order_acquire)) {
        return 0;
    }

    const size_t nameBytes = (sessionName.size() + 1) * sizeof(WCHAR);
    const size_t totalBytes = sizeof(EVENT_TRACE_PROPERTIES) + nameBytes;
    std::vector<uint8_t> buf(totalBytes, 0);
    auto* props = reinterpret_cast<EVENT_TRACE_PROPERTIES*>(buf.data());
    props->Wnode.BufferSize = static_cast<ULONG>(totalBytes);
    props->Wnode.Flags = WNODE_FLAG_TRACED_GUID;
    props->Wnode.ClientContext = 1;  // QPC (monotonic)
    constexpr ULONG kEventTraceUseMsFlushTimer = 0x00000010u;
    constexpr ULONG kEventTraceNoPerProcessorBuffering = 0x10000000u;

    props->BufferSize = 16;          // 16 KB buffers
    props->MinimumBuffers = 4;
    props->MaximumBuffers = 16;
    props->FlushTimer = 50;          // 50 ms real-time flush (vs 1000-2200 ms default)
    props->LogFileMode = EVENT_TRACE_REAL_TIME_MODE |
                         kEventTraceUseMsFlushTimer |
                         kEventTraceNoPerProcessorBuffering;
    props->LoggerNameOffset = sizeof(EVENT_TRACE_PROPERTIES);

    TRACEHANDLE sessionHandle = 0;
    ULONG status = StartTraceW(&sessionHandle, sessionName.c_str(), props);
    if (status == ERROR_INVALID_PARAMETER) {
        // Fallback if EVENT_TRACE_USE_MS_FLUSH_TIMER is unsupported on this OS
        std::fill(buf.begin(), buf.end(), 0);
        props->Wnode.BufferSize = static_cast<ULONG>(totalBytes);
        props->Wnode.Flags = WNODE_FLAG_TRACED_GUID;
        props->Wnode.ClientContext = 1;
        props->BufferSize = 16;
        props->MinimumBuffers = 4;
        props->MaximumBuffers = 16;
        props->FlushTimer = 1;
        props->LogFileMode =
            EVENT_TRACE_REAL_TIME_MODE | kEventTraceNoPerProcessorBuffering;
        props->LoggerNameOffset = sizeof(EVENT_TRACE_PROPERTIES);
        status = StartTraceW(&sessionHandle, sessionName.c_str(), props);
        LogInfo(L"[winlogon] ETW ms-flush unsupported; fell back to 1s flush (status=%lu)",
                status);
    }
    if (status != ERROR_SUCCESS) {
        LogAlways(L"[winlogon] StartTraceW(%s) failed (%lu)",
                  sessionName.c_str(), status);
        return 0;
    }

    if (g_acpiTraceStopping.load(std::memory_order_acquire)) {
        StopAcpiTraceSessionByName(sessionName);
        return 0;
    }

    status = EnableTraceEx2(sessionHandle, &kGuidKernelAcpiProvider,
                            EVENT_CONTROL_CODE_ENABLE_PROVIDER,
                            TRACE_LEVEL_INFORMATION, kAcpiButtonKeyword, 0x1ULL, 0,
                            nullptr);
    if (status != ERROR_SUCCESS) {
        LogAlways(L"[winlogon] EnableTraceEx2(Kernel-Acpi) failed (%lu)",
                  status);
        StopAcpiTraceSessionByName(sessionName);
        return 0;
    }

    if (g_acpiTraceStopping.load(std::memory_order_acquire)) {
        StopAcpiTraceSessionByName(sessionName);
        return 0;
    }

    EVENT_TRACE_LOGFILEW logfile{};
    logfile.LoggerName = const_cast<LPWSTR>(sessionName.c_str());
    logfile.ProcessTraceMode =
        PROCESS_TRACE_MODE_REAL_TIME | PROCESS_TRACE_MODE_EVENT_RECORD;
    logfile.EventRecordCallback = AcpiButtonEventRecordCallback;

    TRACEHANDLE traceHandle = OpenTraceW(&logfile);
    if (traceHandle == INVALID_PROCESSTRACE_HANDLE) {
        LogAlways(L"[winlogon] OpenTraceW(%s) failed (%lu)",
                  sessionName.c_str(), GetLastError());
        StopAcpiTraceSessionByName(sessionName);
        return 0;
    }

    // Atomically publish traceHandle only if StopPowerButtonTrace has not run.
    bool shouldRun = false;
    AcquireSRWLockExclusive(&g_acpiTraceLock);
    if (!g_acpiTraceStopping.load(std::memory_order_acquire)) {
        g_acpiTraceHandle.store(traceHandle, std::memory_order_release);
        shouldRun = true;
    }
    ReleaseSRWLockExclusive(&g_acpiTraceLock);

    if (!shouldRun) {
        CloseTrace(traceHandle);
        StopAcpiTraceSessionByName(sessionName);
        return 0;
    }

    LogInfo(L"[winlogon] ACPI power button ETW listener started (%s)",
            sessionName.c_str());

    ProcessTrace(&traceHandle, 1, nullptr, nullptr);

    TRACEHANDLE toClose = g_acpiTraceHandle.exchange(
        kInvalidTraceHandle, std::memory_order_acq_rel);
    if (toClose != kInvalidTraceHandle) {
        CloseTrace(toClose);
    }
    StopAcpiTraceSessionByName(sessionName);
    LogInfo(L"[winlogon] ACPI power button ETW listener stopped");
    return 0;
}

void StopPowerButtonTrace() {
    AcquireSRWLockExclusive(&g_acpiTraceLock);
    g_acpiTraceStopping.store(true, std::memory_order_release);
    const std::wstring sessionName = g_acpiTraceSessionName;
    HANDLE thread = g_acpiTraceThread;
    g_acpiTraceThread = nullptr;
    TRACEHANDLE th = g_acpiTraceHandle.exchange(kInvalidTraceHandle,
                                                std::memory_order_acq_rel);
    ReleaseSRWLockExclusive(&g_acpiTraceLock);

    if (!sessionName.empty()) {
        StopAcpiTraceSessionByName(sessionName);
    }
    if (th != kInvalidTraceHandle) {
        CloseTrace(th);
    }
    if (thread) {
        if (!g_hookDrain.WaitWorkerOrPin(
                thread, 2500, L"[winlogon] ACPI trace thread",
                reinterpret_cast<const void*>(&StopPowerButtonTrace))) {
            LogAlways(
                L"[winlogon] ACPI trace thread did not exit in time; pinning");
        }
        CloseHandle(thread);
    }
}

void SyncPowerButtonTrace(HWND hwnd) {
    const bool unloading =
        g_stopEvent && WaitForSingleObject(g_stopEvent, 0) == WAIT_OBJECT_0;
    const bool wantEnabled =
        !unloading &&
        (g_powerButtonEnable.load(std::memory_order_relaxed) ||
         g_powerButtonChordEnable.load(std::memory_order_relaxed));
    if (!wantEnabled) {
        if (hwnd) {
            KillTimer(hwnd, kTimerPowerButtonTap);
            KillTimer(hwnd, kTimerPowerButtonFlushGrace);
            DisarmPowerButtonChord(hwnd);
        }
        g_powerBtnTapCount = 0;
        StopPowerButtonTrace();
        return;
    }
    AcquireSRWLockExclusive(&g_acpiTraceLock);
    const bool unloadingLocked =
        g_stopEvent && WaitForSingleObject(g_stopEvent, 0) == WAIT_OBJECT_0;
    if (g_acpiTraceThread &&
        WaitForSingleObject(g_acpiTraceThread, 0) == WAIT_OBJECT_0) {
        CloseHandle(g_acpiTraceThread);
        g_acpiTraceThread = nullptr;
    }
    if (!unloadingLocked && !g_acpiTraceThread) {
        g_acpiTraceStopping.store(false, std::memory_order_release);
        g_lastAcpiPowerBtnEventMs.store(0, std::memory_order_relaxed);
        g_acpiTraceSessionName = BuildAcpiTraceSessionName();
        g_acpiTraceThread = CreateThread(nullptr, 0, AcpiPowerButtonTraceThread,
                                         nullptr, 0, nullptr);
    }
    ReleaseSRWLockExclusive(&g_acpiTraceLock);
}


bool IsExtendedVk(UINT vk) {
    switch (vk) {
        case VK_INSERT:
        case VK_DELETE:
        case VK_HOME:
        case VK_END:
        case VK_PRIOR:
        case VK_NEXT:
        case VK_LEFT:
        case VK_RIGHT:
        case VK_UP:
        case VK_DOWN:
        case VK_DIVIDE:
        case VK_RCONTROL:
        case VK_RMENU:
        case VK_LWIN:
        case VK_RWIN:
        case VK_APPS:
        case VK_VOLUME_MUTE:
        case VK_VOLUME_DOWN:
        case VK_VOLUME_UP:
        case VK_MEDIA_NEXT_TRACK:
        case VK_MEDIA_PREV_TRACK:
        case VK_MEDIA_STOP:
        case VK_MEDIA_PLAY_PAUSE:
        case VK_BROWSER_BACK:
        case VK_BROWSER_FORWARD:
        case VK_BROWSER_REFRESH:
        case VK_BROWSER_STOP:
        case VK_BROWSER_SEARCH:
        case VK_BROWSER_FAVORITES:
        case VK_BROWSER_HOME:
        case VK_LAUNCH_MAIL:
        case VK_LAUNCH_MEDIA_SELECT:
        case VK_LAUNCH_APP1:
        case VK_LAUNCH_APP2:
            return true;
        default:
            return false;
    }
}

bool IsStandaloneMediaOrVolumeVk(UINT vk) {
    switch (vk) {
        case VK_MEDIA_PLAY_PAUSE:
        case VK_MEDIA_STOP:
        case VK_MEDIA_NEXT_TRACK:
        case VK_MEDIA_PREV_TRACK:
        case VK_VOLUME_MUTE:
        case VK_VOLUME_DOWN:
        case VK_VOLUME_UP:
            return true;
        default:
            return false;
    }
}

void AppendKeyInput(std::vector<INPUT>& inputs, UINT vk, bool keyUp) {
    INPUT in{};
    in.type = INPUT_KEYBOARD;
    in.ki.wVk = static_cast<WORD>(vk);
    in.ki.wScan = static_cast<WORD>(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC));
    in.ki.dwFlags = (IsExtendedVk(vk) ? KEYEVENTF_EXTENDEDKEY : 0) |
                    (keyUp ? KEYEVENTF_KEYUP : 0);
    in.ki.dwExtraInfo = kInjectedKeyExtraInfo;
    inputs.push_back(in);
}

std::atomic<int> g_sendInputThreadsInFlight{0};

struct ActiveDesktopSendInputCtx {
    std::vector<INPUT> inputs;
    UINT sent = 0;
    DWORD err = 0;
};

DWORD WINAPI SendInputOnActiveDesktopThread(void* param) {
    struct InFlightRelease {
        ~InFlightRelease() {
            g_sendInputThreadsInFlight.fetch_sub(1, std::memory_order_acq_rel);
        }
    } releaseGuard;
    std::unique_ptr<std::shared_ptr<ActiveDesktopSendInputCtx>> holder(
        static_cast<std::shared_ptr<ActiveDesktopSendInputCtx>*>(param));
    auto ctx = *holder;
    HDESK origDesk = GetThreadDesktop(GetCurrentThreadId());
    HDESK inputDesk = OpenInputDesktop(
        0, FALSE,
        DESKTOP_READOBJECTS | DESKTOP_WRITEOBJECTS | DESKTOP_JOURNALPLAYBACK);
    if (!inputDesk) {
        ctx->err = GetLastError();
        return 0;
    }
    if (!SetThreadDesktop(inputDesk)) {
        ctx->err = GetLastError();
        CloseDesktop(inputDesk);
        return 0;
    }
    SetLastError(0);
    const UINT count = static_cast<UINT>(ctx->inputs.size());
    ctx->sent = SendInput(count, ctx->inputs.data(), sizeof(INPUT));
    ctx->err = (ctx->sent == count) ? 0 : GetLastError();
    if (origDesk) {
        SetThreadDesktop(origDesk);
    }
    CloseDesktop(inputDesk);
    return 0;
}

UINT SendInputOnActiveInputDesktop(const std::vector<INPUT>& inputs,
                                   DWORD& outErr) {
    auto ctx = std::make_shared<ActiveDesktopSendInputCtx>();
    ctx->inputs = inputs;
    auto* threadParam = new std::shared_ptr<ActiveDesktopSendInputCtx>(ctx);
    g_sendInputThreadsInFlight.fetch_add(1, std::memory_order_acq_rel);
    HANDLE th = CreateThread(nullptr, 0, SendInputOnActiveDesktopThread,
                             threadParam, 0, nullptr);
    if (!th) {
        g_sendInputThreadsInFlight.fetch_sub(1, std::memory_order_acq_rel);
        delete threadParam;
        outErr = GetLastError();
        return 0;
    }
    const DWORD wr = WaitForSingleObject(th, 3000);
    CloseHandle(th);
    if (wr != WAIT_OBJECT_0) {
        outErr = (wr == WAIT_TIMEOUT) ? ERROR_TIMEOUT : GetLastError();
        return 0;
    }
    outErr = ctx->err;
    return ctx->sent;
}

WORD MapMediaVkToAppCommand(UINT vk) {
    switch (vk) {
        case VK_MEDIA_NEXT_TRACK:
            return APPCOMMAND_MEDIA_NEXTTRACK;
        case VK_MEDIA_PREV_TRACK:
            return APPCOMMAND_MEDIA_PREVIOUSTRACK;
        case VK_MEDIA_STOP:
            return APPCOMMAND_MEDIA_STOP;
        case VK_MEDIA_PLAY_PAUSE:
            return APPCOMMAND_MEDIA_PLAY_PAUSE;
        default:
            return 0;
    }
}

void TriggerSendKey(HWND hwnd, const RegisteredHotkey& hk) {
    if (!IsActiveConsoleSession() || hk.targetVk == 0) {
        return;
    }

    std::vector<INPUT> inputs;
    inputs.reserve(10);

    if (hk.targetMods & MOD_CONTROL) {
        AppendKeyInput(inputs, VK_LCONTROL, false);
    }
    if (hk.targetMods & MOD_ALT) {
        AppendKeyInput(inputs, VK_LMENU, false);
    }
    if (hk.targetMods & MOD_SHIFT) {
        AppendKeyInput(inputs, VK_LSHIFT, false);
    }
    if (hk.targetMods & MOD_WIN) {
        AppendKeyInput(inputs, VK_LWIN, false);
    }

    AppendKeyInput(inputs, hk.targetVk, false);
    AppendKeyInput(inputs, hk.targetVk, true);

    if (hk.targetMods & MOD_WIN) {
        AppendKeyInput(inputs, VK_LWIN, true);
    }
    if (hk.targetMods & MOD_SHIFT) {
        AppendKeyInput(inputs, VK_LSHIFT, true);
    }
    if (hk.targetMods & MOD_ALT) {
        AppendKeyInput(inputs, VK_LMENU, true);
    }
    if (hk.targetMods & MOD_CONTROL) {
        AppendKeyInput(inputs, VK_LCONTROL, true);
    }

    SetLastError(0);
    UINT sent =
        SendInput(static_cast<UINT>(inputs.size()), inputs.data(),
                  sizeof(INPUT));
    DWORD err = (sent == inputs.size()) ? 0 : GetLastError();
    bool usedActiveDesk = false;

    // When the lock screen, sign-in screen, or UAC secure desktop is active,
    // grpdeskRitInput switches to WinSta0\Winlogon so SendInput from our
    // Default-desktop thread fails with ERROR_ACCESS_DENIED (5). Retry via a
    // windowless helper thread attached to OpenInputDesktop() so the active
    // desktop receives a genuine VK_* keystroke (preserving the lock/sign-in
    // screen media OSD). Fall back to Default-desktop WM_APPCOMMAND only if
    // active-desktop SendInput itself fails.
    if (sent == 0 && err == ERROR_ACCESS_DENIED) {
        usedActiveDesk = true;
        sent = SendInputOnActiveInputDesktop(inputs, err);
        if (sent == 0 && hk.targetMods == 0 && hwnd != nullptr) {
            const WORD appCmd = MapMediaVkToAppCommand(hk.targetVk);
            if (appCmd != 0) {
                DefWindowProcW(hwnd, WM_APPCOMMAND,
                               reinterpret_cast<WPARAM>(hwnd),
                               MAKELPARAM(0, appCmd));
                LogInfo(
                    L"[winlogon] Key remap '%s' -> vk=0x%02X via Default-desktop WM_APPCOMMAND(%u) fallback",
                    hk.label.c_str(), hk.targetVk,
                    static_cast<unsigned>(appCmd));
                return;
            }
        }
    }

    if (err != 0) {
        LogAlways(
            L"[winlogon] Key remap '%s' -> vk=0x%02X mods=0x%X (SendInput=%u/%lu err=%lu%s)",
            hk.label.c_str(), hk.targetVk, hk.targetMods, sent,
            static_cast<unsigned long>(inputs.size()),
            err, usedActiveDesk ? L" via active desktop" : L"");
    } else {
        LogInfo(
            L"[winlogon] Key remap '%s' -> vk=0x%02X mods=0x%X (SendInput=%u/%lu%s)",
            hk.label.c_str(), hk.targetVk, hk.targetMods, sent,
            static_cast<unsigned long>(inputs.size()),
            usedActiveDesk ? L" via active desktop" : L"");
    }
}

HWND CreateDwmAsyncNudgeWindow() {
    // A 1x1 0-alpha layered WS_POPUP window shown with SW_SHOWNOACTIVATE forces
    // win32k to create a DWM redirection sprite and dispatch async MILCMD
    // messages to uDWM!CWindowList::ProcessAsyncDwmMessage with zero visual
    // flicker or focus change.
    HWND hwnd = CreateWindowExW(
        WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        L"Static", L"", WS_POPUP, -32000, -32000, 1, 1, nullptr, nullptr,
        nullptr, nullptr);
    if (hwnd) {
        SetLayeredWindowAttributes(hwnd, 0, 0, LWA_ALPHA);
        ShowWindow(hwnd, SW_SHOWNOACTIVATE);
    }
    return hwnd;
}

void NudgeDwmAsyncChannel(HWND nudgeHwnd, BOOL toggle) {
    if (!nudgeHwnd) {
        return;
    }
    SetWindowPos(nudgeHwnd, nullptr, toggle ? -32000 : -31999, -32000, 1, 1,
                 SWP_NOZORDER | SWP_NOACTIVATE);
}

bool SendDwmRotationPipe(DwmPipeCmd cmd, LONG& outHr) {
    outHr = E_FAIL;
    wchar_t pipeName[128]{};
    if (!BuildSessionDwmPipeName(pipeName, ARRAYSIZE(pipeName))) {
        return false;
    }

    HANDLE pipe = INVALID_HANDLE_VALUE;
    for (int attempt = 0; attempt < 2; ++attempt) {
        pipe = CreateFileW(pipeName, GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                           OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
        if (pipe != INVALID_HANDLE_VALUE) {
            break;
        }
        const DWORD err = GetLastError();
        if (err == ERROR_PIPE_BUSY && attempt == 0 &&
            WaitNamedPipeW(pipeName, 1000)) {
            continue;
        }
        LogInfo(
            L"[winlogon] CreateFileW(%s) failed (err=%lu). Add dwm.exe to Windhawk's Process inclusion list for native rotation animation.",
            pipeName, err);
        return false;
    }

    DWORD mode = PIPE_READMODE_MESSAGE;
    SetNamedPipeHandleState(pipe, &mode, nullptr, nullptr);

    HANDLE ioEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!ioEvent) {
        CloseHandle(pipe);
        return false;
    }

    DwmPipeRequest req{static_cast<uint32_t>(cmd)};
    OVERLAPPED writeOv{};
    writeOv.hEvent = ioEvent;
    DWORD bytesWritten = 0;
    BOOL writeOk =
        WriteFile(pipe, &req, sizeof(req), &bytesWritten, &writeOv);
    if (!writeOk && GetLastError() == ERROR_IO_PENDING) {
        if (WaitForSingleObject(ioEvent, 1000) == WAIT_OBJECT_0) {
            writeOk = GetOverlappedResult(pipe, &writeOv, &bytesWritten, FALSE);
        } else {
            CancelIoEx(pipe, &writeOv);
            DWORD dummy = 0;
            GetOverlappedResult(pipe, &writeOv, &dummy, TRUE);
            writeOk = FALSE;
        }
    }
    if (!writeOk || bytesWritten != sizeof(req)) {
        CloseHandle(ioEvent);
        CloseHandle(pipe);
        return false;
    }

    ResetEvent(ioEvent);
    DwmPipeReply reply{0, E_FAIL};
    OVERLAPPED readOv{};
    readOv.hEvent = ioEvent;
    DWORD bytesRead = 0;
    BOOL readOk = ReadFile(pipe, &reply, sizeof(reply), &bytesRead, &readOv);
    if (!readOk && GetLastError() == ERROR_IO_PENDING) {
        HWND nudgeHwnd = CreateDwmAsyncNudgeWindow();

        const ULONGLONG deadline = GetTickCount64() + 1800ULL;
        BOOL toggle = TRUE;
        DWORD wr = WaitForSingleObject(ioEvent, 10);
        while (wr == WAIT_TIMEOUT) {
            NudgeDwmAsyncChannel(nudgeHwnd, toggle);
            toggle = !toggle;
            const ULONGLONG now = GetTickCount64();
            if (now >= deadline) {
                break;
            }
            const DWORD slice =
                static_cast<DWORD>((deadline - now < 40ULL) ? (deadline - now) : 40ULL);
            wr = WaitForSingleObject(ioEvent, slice);
        }

        if (nudgeHwnd) {
            DestroyWindow(nudgeHwnd);
        }

        if (wr == WAIT_OBJECT_0) {
            readOk = GetOverlappedResult(pipe, &readOv, &bytesRead, FALSE);
        } else {
            CancelIoEx(pipe, &readOv);
            DWORD dummy = 0;
            GetOverlappedResult(pipe, &readOv, &dummy, TRUE);
            readOk = FALSE;
            outHr = HRESULT_FROM_WIN32(ERROR_TIMEOUT);
        }
    }

    CloseHandle(ioEvent);
    CloseHandle(pipe);

    if (!readOk || bytesRead != sizeof(DwmPipeReply)) {
        return false;
    }
    outHr = reply.hr;
    return reply.ok != 0;
}

std::atomic<int> g_rotationThreadsInFlight{0};

struct ScreenRotationTask {
    DWORD targetOrientation;
    const wchar_t* label;
};

void ExecuteScreenRotationSync(DWORD targetOrientation, const wchar_t* label) {
    // Attach this windowless worker thread to the active input desktop
    // (WinSta0\Default or WinSta0\Winlogon) so win32k permits
    // ChangeDisplaySettingsExW instead of failing with DISP_CHANGE_FAILED (-1).
    HDESK inputDesk = OpenInputDesktop(0, FALSE, MAXIMUM_ALLOWED);
    if (inputDesk) {
        if (!SetThreadDesktop(inputDesk)) {
            LogInfo(L"[winlogon] SetThreadDesktop(inputDesk) failed for %s (err=%lu)",
                    label, GetLastError());
        }
        CloseDesktop(inputDesk);
    }

    const wchar_t* deviceName = nullptr;
    DISPLAY_DEVICEW dd{};
    dd.cb = sizeof(dd);
    for (DWORD devIdx = 0; EnumDisplayDevicesW(nullptr, devIdx, &dd, 0); ++devIdx) {
        if ((dd.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE) != 0 &&
            (dd.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP) != 0) {
            deviceName = dd.DeviceName;
            break;
        }
        ZeroMemory(&dd, sizeof(dd));
        dd.cb = sizeof(dd);
    }

    DEVMODEW dm{};
    dm.dmSize = sizeof(dm);
    if (!EnumDisplaySettingsExW(deviceName, ENUM_CURRENT_SETTINGS, &dm, 0)) {
        LogAlways(
            L"[winlogon] EnumDisplaySettingsExW failed for %s (dev=%s err=%lu)",
            label, deviceName ? deviceName : L"<default>", GetLastError());
        return;
    }

    const DWORD currentOrientation = dm.dmDisplayOrientation;
    if (currentOrientation == targetOrientation &&
        g_rotateSkipIfSame.load(std::memory_order_relaxed)) {
        LogInfo(L"[winlogon] Display already at %s (DMDO=%lu); skipping",
                label, static_cast<unsigned long>(currentOrientation));
        return;
    }

    const bool oldPortrait =
        (currentOrientation == DMDO_90 || currentOrientation == DMDO_270);
    const bool newPortrait =
        (targetOrientation == DMDO_90 || targetOrientation == DMDO_270);
    if (oldPortrait != newPortrait) {
        std::swap(dm.dmPelsWidth, dm.dmPelsHeight);
    }

    dm.dmDisplayOrientation = targetOrientation;
    dm.dmFields = DM_DISPLAYORIENTATION | DM_PELSWIDTH | DM_PELSHEIGHT;

    const LONG testRes =
        ChangeDisplaySettingsExW(deviceName, &dm, nullptr, CDS_TEST, nullptr);
    if (testRes != DISP_CHANGE_SUCCESSFUL) {
        LogAlways(
            L"[winlogon] ChangeDisplaySettingsExW(CDS_TEST, %s, dev=%s, %lux%lu) failed: %ld",
            label, deviceName ? deviceName : L"<default>",
            static_cast<unsigned long>(dm.dmPelsWidth),
            static_cast<unsigned long>(dm.dmPelsHeight),
            static_cast<long>(testRes));
        return;
    }

    bool enteredDwm = false;
    if (g_rotateAnimate.load(std::memory_order_relaxed)) {
        LONG dwmHr = 0;
        enteredDwm = SendDwmRotationPipe(DwmPipeCmd::EnterRotation, dwmHr);
        if (!enteredDwm && dwmHr == E_PENDING) {
            // Fresh DWM injection before the first async DWM message arrived:
            // emit one invisible sprite nudge so uDWM captures CWindowList*, then retry.
            HWND primeHwnd = CreateDwmAsyncNudgeWindow();
            if (primeHwnd) {
                NudgeDwmAsyncChannel(primeHwnd, TRUE);
                Sleep(30);
                DestroyWindow(primeHwnd);
            }
            enteredDwm = SendDwmRotationPipe(DwmPipeCmd::EnterRotation, dwmHr);
        }
        if (!enteredDwm) {
            LogInfo(
                L"[winlogon] DWM EnterRotation unavailable (hr=0x%08lX); rotating without animation",
                static_cast<unsigned long>(dwmHr));
        }
    }

    const DWORD cdsFlags = g_rotatePersist.load(std::memory_order_relaxed)
                               ? CDS_UPDATEREGISTRY
                               : 0;
    const LONG applyRes =
        ChangeDisplaySettingsExW(deviceName, &dm, nullptr, cdsFlags, nullptr);

    if (enteredDwm) {
        LONG exitHr = 0;
        SendDwmRotationPipe(DwmPipeCmd::ExitRotation, exitHr);
    }

    if (applyRes == DISP_CHANGE_SUCCESSFUL) {
        LogInfo(
            L"[winlogon] Rotated primary display to %s (%lux%lu, animated=%d, persist=%d)",
            label, static_cast<unsigned long>(dm.dmPelsWidth),
            static_cast<unsigned long>(dm.dmPelsHeight), enteredDwm ? 1 : 0,
            (cdsFlags != 0) ? 1 : 0);
    } else {
        LogAlways(L"[winlogon] ChangeDisplaySettingsExW(%s) failed: %ld", label,
                  static_cast<long>(applyRes));
    }
}

DWORD WINAPI ScreenRotationWorkerThread(void* param) {
    struct RotationWorkerGuard {
        ~RotationWorkerGuard() {
            g_rotationInProgress.store(false, std::memory_order_release);
            g_rotationThreadsInFlight.fetch_sub(1, std::memory_order_acq_rel);
        }
    } guard;
    std::unique_ptr<ScreenRotationTask> task(
        static_cast<ScreenRotationTask*>(param));
    if (!task || g_hookDrain.IsUnloading()) {
        return 0;
    }
    ExecuteScreenRotationSync(task->targetOrientation, task->label);
    return 0;
}

void TriggerScreenRotation(DWORD targetOrientation, const wchar_t* label) {
    if (g_hookDrain.IsUnloading()) {
        return;
    }
    if (g_rotationInProgress.exchange(true, std::memory_order_acq_rel)) {
        LogInfo(L"[winlogon] Screen rotation (%s) ignored: rotation already in progress",
                label);
        return;
    }
    auto* task = new ScreenRotationTask{targetOrientation, label};
    g_rotationThreadsInFlight.fetch_add(1, std::memory_order_acq_rel);
    HANDLE th = CreateThread(nullptr, 0, ScreenRotationWorkerThread, task, 0,
                             nullptr);
    if (!th) {
        g_rotationThreadsInFlight.fetch_sub(1, std::memory_order_acq_rel);
        g_rotationInProgress.store(false, std::memory_order_release);
        delete task;
        LogAlways(L"[winlogon] Failed to spawn screen rotation thread (err=%lu)",
                  GetLastError());
        return;
    }
    CloseHandle(th);
}

void ExecuteHotkeyAction(HWND hwnd, const RegisteredHotkey& hk) {
    switch (hk.action) {
        case HotkeyAction::ScreenOff:
            TriggerScreenOff(hwnd, L"hotkey");
            break;
        case HotkeyAction::SoftLock:
            TriggerSoftLockscreen(hwnd);
            break;
        case HotkeyAction::SlideToShutdown:
            TriggerSlideToShutdown();
            break;
        case HotkeyAction::SendKey:
            TriggerSendKey(hwnd, hk);
            break;
        case HotkeyAction::RotateLandscape:
            TriggerScreenRotation(DMDO_DEFAULT, L"Landscape (0 deg)");
            break;
        case HotkeyAction::RotatePortrait:
            TriggerScreenRotation(DMDO_90, L"Portrait (90 deg)");
            break;
        case HotkeyAction::RotateLandscapeFlipped:
            TriggerScreenRotation(DMDO_180, L"Landscape Flipped (180 deg)");
            break;
        case HotkeyAction::RotatePortraitFlipped:
            TriggerScreenRotation(DMDO_270, L"Portrait Flipped (270 deg)");
            break;
    }
}

DWORD ReadPowerSettingDword(const POWERBROADCAST_SETTING* setting) {
    DWORD value = 0;
    DWORD bytes = setting->DataLength;
    if (bytes > sizeof(value)) {
        bytes = sizeof(value);
    }
    memcpy(&value, setting->Data, bytes);
    return value;
}

void HandleDisplayStateChange(HWND hwnd, DWORD state) {
    const bool wasOn = g_displayOn;
    g_displayOn = (state != 0);

    if (!wasOn && g_displayOn) {
        g_lastDisplayOnTick = GetTickCount64();
        DestroyBlackoutOverlay();
        LogInfo(L"[winlogon] Display powered ON");
        if (g_displayReqOverridden || g_flowActive) {
            FinishFlowRestoreAll(hwnd, L"display wake");
        }
        return;
    }

    if (state == 0 && g_flowActive) {
        LogInfo(L"[winlogon] Display powered OFF natively without Sleep");
        FinishFlowRestoreTimeoutOnly(hwnd, L"display off");
        if (g_lockOnScreenOff.load(std::memory_order_relaxed)) {
            LogInfo(L"[winlogon] Locking workstation silently in the dark");
            LockWorkStation();
        }
    }
}

void HandleLidStateChange(HWND hwnd, bool isClosed) {
    if (!g_lidStateInitialized) {
        g_lidClosed = isClosed;
        g_lidStateInitialized = true;
        return;
    }

    if (isClosed) {
        if (g_lidClosed) {
            return;
        }
        g_lidClosed = true;
        if (g_handleLidClose.load(std::memory_order_relaxed)) {
            TriggerScreenOff(hwnd, L"lid close");
        }
        return;
    }

    if (!g_lidClosed) {
        return;
    }
    g_lidClosed = false;
    if (g_flowActive || g_displayReqOverridden) {
        FinishFlowRestoreAll(hwnd, L"lid reopened");
    }
}

// ---------------------------------------------------------------------------
// Centralized Hotkey Parser, Registry & WinSta0\Default Worker Thread
// ---------------------------------------------------------------------------

std::wstring TrimUpper(const std::wstring& input) {
    size_t start = 0;
    while (start < input.size() && iswspace(input[start])) {
        ++start;
    }
    size_t end = input.size();
    while (end > start && iswspace(input[end - 1])) {
        --end;
    }
    std::wstring out;
    out.reserve(end - start);
    for (size_t i = start; i < end; ++i) {
        out.push_back(static_cast<wchar_t>(towupper(input[i])));
    }
    return out;
}

bool ParseKeyToken(const std::wstring& token, UINT& outVk) {
    if (token.size() == 1 && ((token[0] >= L'A' && token[0] <= L'Z') ||
                              (token[0] >= L'0' && token[0] <= L'9'))) {
        outVk = static_cast<UINT>(token[0]);
        return true;
    }
    if (token.size() >= 2 && token[0] == L'F') {
        wchar_t* endPtr = nullptr;
        unsigned long fNum = wcstoul(token.c_str() + 1, &endPtr, 10);
        if (endPtr && *endPtr == L'\0' && fNum >= 1 && fNum <= 24) {
            outVk = static_cast<UINT>(VK_F1 + (fNum - 1));
            return true;
        }
    }
    if (token.size() == 7 && token.rfind(L"NUMPAD", 0) == 0 &&
        token[6] >= L'0' && token[6] <= L'9') {
        outVk = static_cast<UINT>(VK_NUMPAD0 + (token[6] - L'0'));
        return true;
    }

    struct KeyAlias {
        const wchar_t* name;
        UINT vk;
    };
    static constexpr KeyAlias kAliases[] = {
        // Numpad & punctuation
        {L"*", VK_MULTIPLY},
        {L"MULTIPLY", VK_MULTIPLY},
        {L"NUM*", VK_MULTIPLY},
        {L"NUMPAD*", VK_MULTIPLY},
        {L"NUMPADMULTIPLY", VK_MULTIPLY},
        {L"/", VK_DIVIDE},
        {L"DIVIDE", VK_DIVIDE},
        {L"NUM/", VK_DIVIDE},
        {L"NUMPAD/", VK_DIVIDE},
        {L"NUMPADDIVIDE", VK_DIVIDE},
        {L"OEM/", VK_OEM_2},
        {L"SLASH", VK_OEM_2},
        {L"+", VK_OEM_PLUS},
        {L"=", VK_OEM_PLUS},
        {L"OEM+", VK_OEM_PLUS},
        {L"OEMPLUS", VK_OEM_PLUS},
        {L"EQUALS", VK_OEM_PLUS},
        {L"-", VK_OEM_MINUS},
        {L"OEM-", VK_OEM_MINUS},
        {L"OEMMINUS", VK_OEM_MINUS},
        {L"MINUS", VK_OEM_MINUS},
        {L"ADD", VK_ADD},
        {L"NUM+", VK_ADD},
        {L"NUMPAD+", VK_ADD},
        {L"NUMPADADD", VK_ADD},
        {L"PLUS", VK_ADD},
        {L"SUBTRACT", VK_SUBTRACT},
        {L"NUM-", VK_SUBTRACT},
        {L"NUMPAD-", VK_SUBTRACT},
        {L"NUMPADSUBTRACT", VK_SUBTRACT},
        {L"DECIMAL", VK_DECIMAL},
        {L"NUM.", VK_DECIMAL},
        {L"\\", VK_OEM_5},
        {L"BACKSLASH", VK_OEM_5},
        {L"[", VK_OEM_4},
        {L"]", VK_OEM_6},
        {L";", VK_OEM_1},
        {L"'", VK_OEM_7},
        {L",", VK_OEM_COMMA},
        {L".", VK_OEM_PERIOD},
        {L"`", VK_OEM_3},
        {L"TILDE", VK_OEM_3},
        // Volume & Media keys
        {L"VOLUMEMUTE", VK_VOLUME_MUTE},
        {L"VOLMUTE", VK_VOLUME_MUTE},
        {L"MUTE", VK_VOLUME_MUTE},
        {L"VOLUMEDOWN", VK_VOLUME_DOWN},
        {L"VOLDOWN", VK_VOLUME_DOWN},
        {L"VOLUMEUP", VK_VOLUME_UP},
        {L"VOLUP", VK_VOLUME_UP},
        {L"MEDIAPLAYPAUSE", VK_MEDIA_PLAY_PAUSE},
        {L"PLAYPAUSE", VK_MEDIA_PLAY_PAUSE},
        {L"PLAY", VK_MEDIA_PLAY_PAUSE},
        {L"MEDIAPREVTRACK", VK_MEDIA_PREV_TRACK},
        {L"MEDIAPREVIOUSTRACK", VK_MEDIA_PREV_TRACK},
        {L"PREVTRACK", VK_MEDIA_PREV_TRACK},
        {L"PREVIOUSTRACK", VK_MEDIA_PREV_TRACK},
        {L"MEDIANEXTTRACK", VK_MEDIA_NEXT_TRACK},
        {L"NEXTTRACK", VK_MEDIA_NEXT_TRACK},
        {L"MEDIASTOP", VK_MEDIA_STOP},
        {L"STOP", VK_MEDIA_STOP},
        // Browser & Launch keys
        {L"BROWSERBACK", VK_BROWSER_BACK},
        {L"BROWSERFORWARD", VK_BROWSER_FORWARD},
        {L"BROWSERREFRESH", VK_BROWSER_REFRESH},
        {L"BROWSERHOME", VK_BROWSER_HOME},
        {L"LAUNCHMAIL", VK_LAUNCH_MAIL},
        {L"LAUNCHMEDIA", VK_LAUNCH_MEDIA_SELECT},
        {L"LAUNCHAPP1", VK_LAUNCH_APP1},
        {L"LAUNCHAPP2", VK_LAUNCH_APP2},
        // Navigation, editing & system keys
        {L"PAUSE", VK_PAUSE},
        {L"SCROLL", VK_SCROLL},
        {L"SCROLLLOCK", VK_SCROLL},
        {L"PRINTSCREEN", VK_SNAPSHOT},
        {L"PRTSC", VK_SNAPSHOT},
        {L"INSERT", VK_INSERT},
        {L"INS", VK_INSERT},
        {L"DELETE", VK_DELETE},
        {L"DEL", VK_DELETE},
        {L"HOME", VK_HOME},
        {L"END", VK_END},
        {L"PAGEUP", VK_PRIOR},
        {L"PGUP", VK_PRIOR},
        {L"PAGEDOWN", VK_NEXT},
        {L"PGDN", VK_NEXT},
        {L"SPACE", VK_SPACE},
        {L"ESC", VK_ESCAPE},
        {L"ESCAPE", VK_ESCAPE},
        {L"TAB", VK_TAB},
        {L"ENTER", VK_RETURN},
        {L"RETURN", VK_RETURN},
        {L"BACKSPACE", VK_BACK},
        {L"BACK", VK_BACK},
        {L"UP", VK_UP},
        {L"DOWN", VK_DOWN},
        {L"LEFT", VK_LEFT},
        {L"RIGHT", VK_RIGHT},
        {L"CAPSLOCK", VK_CAPITAL},
        {L"APPS", VK_APPS},
        {L"MENU", VK_APPS},
        {L"SLEEP", VK_SLEEP},
    };

    for (const auto& alias : kAliases) {
        if (token == alias.name) {
            outVk = alias.vk;
            return true;
        }
    }

    // Optional raw hex virtual-key code (e.g. "0xB3" or "VK_0xB3")
    const wchar_t* hexStart = nullptr;
    if (token.size() >= 3 && token[0] == L'0' && token[1] == L'X') {
        hexStart = token.c_str() + 2;
    } else if (token.size() >= 6 && token[0] == L'V' && token[1] == L'K' &&
               token[2] == L'_' && token[3] == L'0' && token[4] == L'X') {
        hexStart = token.c_str() + 5;
    }
    if (hexStart) {
        wchar_t* endPtr = nullptr;
        unsigned long vkVal = wcstoul(hexStart, &endPtr, 16);
        if (endPtr && *endPtr == L'\0' && vkVal >= 1 && vkVal <= 0xFE) {
            outVk = static_cast<UINT>(vkVal);
            return true;
        }
    }

    return false;
}

std::wstring FormatHotkeySpec(UINT mods, const std::wstring& key) {
    std::wstring out;
    if (mods & MOD_CONTROL) {
        out += L"Ctrl+";
    }
    if (mods & MOD_ALT) {
        out += L"Alt+";
    }
    if (mods & MOD_SHIFT) {
        out += L"Shift+";
    }
    if (mods & MOD_WIN) {
        out += L"Win+";
    }
    out += key;
    return out;
}

bool AreHotkeyKeysPressed(const RegisteredHotkey& hk) {
    auto isDown = [](int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; };
    if ((hk.mods & MOD_SHIFT) &&
        (isDown(VK_LSHIFT) || isDown(VK_RSHIFT) || isDown(VK_SHIFT))) {
        return true;
    }
    if ((hk.mods & MOD_CONTROL) &&
        (isDown(VK_LCONTROL) || isDown(VK_RCONTROL) || isDown(VK_CONTROL))) {
        return true;
    }
    if ((hk.mods & MOD_ALT) &&
        (isDown(VK_LMENU) || isDown(VK_RMENU) || isDown(VK_MENU))) {
        return true;
    }
    if ((hk.mods & MOD_WIN) && (isDown(VK_LWIN) || isDown(VK_RWIN))) {
        return true;
    }
    if (hk.vk != 0 && isDown(static_cast<int>(hk.vk))) {
        return true;
    }
    return false;
}

void UnregisterAllHotkeys(HWND hwnd) {
    AcquireSRWLockExclusive(&g_hotkeysLock);
    for (const auto& hk : g_registeredHotkeys) {
        UnregisterHotKey(hwnd, hk.id);
    }
    g_registeredHotkeys.clear();
    ReleaseSRWLockExclusive(&g_hotkeysLock);
}

void RegisterSingleHotkey(HWND hwnd,
                          const std::wstring& label,
                          UINT mods,
                          const std::wstring& keyName,
                          HotkeyAction action,
                          UINT targetMods,
                          UINT targetVk,
                          bool waitForRelease) {
    const std::wstring trimmedKey = TrimUpper(keyName);
    if (trimmedKey.empty()) {
        LogInfo(L"[winlogon] %s hotkey disabled (empty key)", label.c_str());
        return;
    }

    UINT vk = 0;
    if (!ParseKeyToken(trimmedKey, vk)) {
        LogAlways(L"[winlogon] Invalid %s key name: '%s'", label.c_str(),
                  keyName.c_str());
        return;
    }

    const std::wstring spec = FormatHotkeySpec(mods, keyName);
    const int id = kHotkeyIdBase + static_cast<int>(g_registeredHotkeys.size());
    if (!RegisterHotKey(hwnd, id, mods | MOD_NOREPEAT, vk)) {
        LogAlways(
            L"[winlogon] RegisterHotKey(%s '%s') failed (err=%lu; likely already taken)",
            label.c_str(), spec.c_str(), GetLastError());
        return;
    }

    RegisteredHotkey entry{};
    entry.id = id;
    entry.label = label;
    entry.spec = spec;
    entry.mods = mods;
    entry.vk = vk;
    entry.action = action;
    entry.targetMods = targetMods;
    entry.targetVk = targetVk;
    entry.waitForRelease = waitForRelease;
    AcquireSRWLockExclusive(&g_hotkeysLock);
    g_registeredHotkeys.push_back(std::move(entry));
    ReleaseSRWLockExclusive(&g_hotkeysLock);

    LogInfo(L"[winlogon] Registered %s hotkey '%s' (id=0x%X)", label.c_str(),
            spec.c_str(), id);
}

void ReadStructuredHotkey(const wchar_t* prefix,
                          UINT& outMods,
                          std::wstring& outKey) {
    outMods = 0;
    if (Wh_GetIntSetting(L"%s.win", prefix) != 0) {
        outMods |= MOD_WIN;
    }
    if (Wh_GetIntSetting(L"%s.ctrl", prefix) != 0) {
        outMods |= MOD_CONTROL;
    }
    if (Wh_GetIntSetting(L"%s.alt", prefix) != 0) {
        outMods |= MOD_ALT;
    }
    if (Wh_GetIntSetting(L"%s.shift", prefix) != 0) {
        outMods |= MOD_SHIFT;
    }
    PCWSTR rawKey = Wh_GetStringSetting(L"%s.key", prefix);
    outKey = rawKey ? rawKey : L"";
    if (rawKey) {
        Wh_FreeStringSetting(rawKey);
    }
}

void ApplyAllHotkeySettings(HWND hwnd) {
    LoadCommonSettings();
    UnregisterAllHotkeys(hwnd);
    g_hasPendingHotkey = false;
    KillTimer(hwnd, kTimerWaitKeyRelease);

    auto registerBuiltIn = [&](const wchar_t* label, const wchar_t* prefix,
                               HotkeyAction action, UINT targetMods,
                               UINT targetVk, bool waitForRelease) {
        UINT mods = 0;
        std::wstring key;
        ReadStructuredHotkey(prefix, mods, key);
        RegisterSingleHotkey(hwnd, label, mods, key, action, targetMods,
                             targetVk, waitForRelease);
    };

    // 1. Built-in Winlogon actions
    registerBuiltIn(L"Screen Off", L"hotkeys.screenOff",
                    HotkeyAction::ScreenOff, 0, 0, true);
    registerBuiltIn(L"Soft Lockscreen", L"hotkeys.softLock",
                    HotkeyAction::SoftLock, 0, 0, true);
    registerBuiltIn(L"Slide to Shutdown", L"hotkeys.slideToShutdown",
                    HotkeyAction::SlideToShutdown, 0, 0, true);

    // 2. Built-in Media Key Remaps (fire immediately so holding Win + tapping
    //    Volume Up/Down repeats smoothly without releasing Win)
    registerBuiltIn(L"Media Play/Pause", L"hotkeys.mediaPlayPause",
                    HotkeyAction::SendKey, 0, VK_MEDIA_PLAY_PAUSE, false);
    registerBuiltIn(L"Media Previous Track", L"hotkeys.mediaPrevTrack",
                    HotkeyAction::SendKey, 0, VK_MEDIA_PREV_TRACK, false);
    registerBuiltIn(L"Media Next Track", L"hotkeys.mediaNextTrack",
                    HotkeyAction::SendKey, 0, VK_MEDIA_NEXT_TRACK, false);

    // 2b. Built-in Screen Rotation Hotkeys (fire immediately for snappy response)
    registerBuiltIn(L"Rotate Landscape (0 deg)", L"hotkeys.rotateLandscape",
                    HotkeyAction::RotateLandscape, 0, 0, false);
    registerBuiltIn(L"Rotate Portrait (90 deg)", L"hotkeys.rotatePortrait",
                    HotkeyAction::RotatePortrait, 0, 0, false);
    registerBuiltIn(L"Rotate Landscape Flipped (180 deg)",
                    L"hotkeys.rotateLandscapeFlipped",
                    HotkeyAction::RotateLandscapeFlipped, 0, 0, false);
    registerBuiltIn(L"Rotate Portrait Flipped (270 deg)",
                    L"hotkeys.rotatePortraitFlipped",
                    HotkeyAction::RotatePortraitFlipped, 0, 0, false);

    // 3. Extensible Custom Key Remaps (Keyboard Manager)
    for (int i = 0; i < 64; ++i) {
        wchar_t shortcutPrefix[64]{};
        wchar_t targetPrefix[64]{};
        swprintf_s(shortcutPrefix, L"hotkeys.customRemaps[%d].shortcut", i);
        swprintf_s(targetPrefix, L"hotkeys.customRemaps[%d].target", i);

        UINT scMods = 0;
        std::wstring scKey;
        ReadStructuredHotkey(shortcutPrefix, scMods, scKey);

        UINT tgtMods = 0;
        std::wstring tgtKey;
        ReadStructuredHotkey(targetPrefix, tgtMods, tgtKey);

        const std::wstring scTrim = TrimUpper(scKey);
        const std::wstring tgtTrim = TrimUpper(tgtKey);
        if (scTrim.empty() && tgtTrim.empty()) {
            continue;
        }
        if (scTrim.empty() || tgtTrim.empty()) {
            continue;
        }

        UINT targetVk = 0;
        if (!ParseKeyToken(tgtTrim, targetVk)) {
            LogAlways(L"[winlogon] Invalid custom remap[%d] target key: '%s'",
                      i, tgtKey.c_str());
            continue;
        }

        const bool immediate =
            (tgtMods == 0 && IsStandaloneMediaOrVolumeVk(targetVk));
        std::wstring label = L"Custom Remap (" +
                             FormatHotkeySpec(scMods, scKey) + L" -> " +
                             FormatHotkeySpec(tgtMods, tgtKey) + L")";
        RegisterSingleHotkey(hwnd, label, scMods, scKey, HotkeyAction::SendKey,
                             tgtMods, targetVk, !immediate);
    }

    DisarmPowerButtonChord(hwnd);
    LoadPowerButtonChordSettings();
}

const wchar_t* PowerButtonActionShortName(PowerButtonAction action) {
    switch (action) {
        case PowerButtonAction::ScreenOff:
            return L"Screen Off";
        case PowerButtonAction::TurnOffDisplay:
            return L"Display Off";
        case PowerButtonAction::SoftLock:
            return L"Soft Lock";
        case PowerButtonAction::SlideToShutdown:
            return L"Slide to Shutdown";
        case PowerButtonAction::Sleep:
            return L"Sleep";
        case PowerButtonAction::Hibernate:
            return L"Hibernate";
        case PowerButtonAction::Shutdown:
            return L"Shut Down";
        case PowerButtonAction::Bsod:
            return L"BSoD";
        case PowerButtonAction::RotateLandscape:
            return L"Rotate 0°";
        case PowerButtonAction::RotatePortrait:
            return L"Rotate 90°";
        case PowerButtonAction::RotateLandscapeFlipped:
            return L"Rotate 180°";
        case PowerButtonAction::RotatePortraitFlipped:
            return L"Rotate 270°";
        case PowerButtonAction::Cancel:
            return L"Cancel";
        case PowerButtonAction::None:
        default:
            return L"None";
    }
}

PowerButtonAction ParseChordActionString(PCWSTR val) {
    if (!val) {
        return PowerButtonAction::None;
    }
    if (_wcsicmp(val, L"cancel") == 0) {
        return PowerButtonAction::Cancel;
    }
    if (_wcsicmp(val, L"screenOff") == 0) {
        return PowerButtonAction::ScreenOff;
    }
    if (_wcsicmp(val, L"turnOffDisplay") == 0) {
        return PowerButtonAction::TurnOffDisplay;
    }
    if (_wcsicmp(val, L"softLock") == 0) {
        return PowerButtonAction::SoftLock;
    }
    if (_wcsicmp(val, L"slideToShutdown") == 0) {
        return PowerButtonAction::SlideToShutdown;
    }
    if (_wcsicmp(val, L"sleep") == 0) {
        return PowerButtonAction::Sleep;
    }
    if (_wcsicmp(val, L"hibernate") == 0) {
        return PowerButtonAction::Hibernate;
    }
    if (_wcsicmp(val, L"shutdown") == 0) {
        return PowerButtonAction::Shutdown;
    }
    if (_wcsicmp(val, L"bsod") == 0) {
        return PowerButtonAction::Bsod;
    }
    if (_wcsicmp(val, L"rotateLandscape") == 0) {
        return PowerButtonAction::RotateLandscape;
    }
    if (_wcsicmp(val, L"rotatePortrait") == 0) {
        return PowerButtonAction::RotatePortrait;
    }
    if (_wcsicmp(val, L"rotateLandscapeFlipped") == 0) {
        return PowerButtonAction::RotateLandscapeFlipped;
    }
    if (_wcsicmp(val, L"rotatePortraitFlipped") == 0) {
        return PowerButtonAction::RotatePortraitFlipped;
    }
    return PowerButtonAction::None;
}

bool ParseChordKeySpec(const std::wstring& raw,
                       UINT& outMods,
                       UINT& outVk,
                       std::wstring& outLabel) {
    outMods = 0;
    outVk = 0;
    outLabel.clear();

    const std::wstring trimmed = TrimUpper(raw);
    if (trimmed.empty()) {
        return false;
    }

    // Handle literal '+' key directly.
    if (trimmed == L"+") {
        if (!ParseKeyToken(L"+", outVk)) {
            return false;
        }
        outLabel = L"+";
        return true;
    }

    std::wstring keyPart;
    size_t start = 0;
    while (start <= trimmed.size()) {
        const size_t plus = trimmed.find(L'+', start);
        const std::wstring part = TrimUpper(
            plus == std::wstring::npos ? trimmed.substr(start)
                                       : trimmed.substr(start, plus - start));
        if (!part.empty()) {
            if (part == L"WIN" || part == L"LWIN" || part == L"RWIN") {
                outMods |= MOD_WIN;
            } else if (part == L"CTRL" || part == L"CONTROL") {
                outMods |= MOD_CONTROL;
            } else if (part == L"ALT") {
                outMods |= MOD_ALT;
            } else if (part == L"SHIFT") {
                outMods |= MOD_SHIFT;
            } else {
                keyPart = part;
            }
        }
        if (plus == std::wstring::npos) {
            break;
        }
        start = plus + 1;
    }

    if (keyPart.empty() || !ParseKeyToken(keyPart, outVk)) {
        return false;
    }
    outLabel = FormatHotkeySpec(outMods, keyPart);
    return true;
}

void LoadPowerButtonChordSettings() {
    g_powerButtonChords.clear();
    for (int i = 0; i < 64; ++i) {
        wchar_t keySetting[64]{};
        wchar_t actSetting[64]{};
        swprintf_s(keySetting, L"powerButton.chords[%d].key", i);
        swprintf_s(actSetting, L"powerButton.chords[%d].action", i);

        PCWSTR rawKey = Wh_GetStringSetting(keySetting);
        std::wstring keyStr = rawKey ? rawKey : L"";
        if (rawKey) {
            Wh_FreeStringSetting(rawKey);
        }
        PCWSTR rawAct = Wh_GetStringSetting(actSetting);
        PowerButtonAction act = ParseChordActionString(rawAct);
        if (rawAct) {
            Wh_FreeStringSetting(rawAct);
        }

        if (TrimUpper(keyStr).empty() || act == PowerButtonAction::None) {
            continue;
        }

        UINT mods = 0;
        UINT vk = 0;
        std::wstring label;
        if (!ParseChordKeySpec(keyStr, mods, vk, label)) {
            LogAlways(L"[winlogon] Invalid power button chord[%d] key: '%s'", i,
                      keyStr.c_str());
            continue;
        }

        PowerButtonChord chord{};
        chord.id = kChordHotkeyIdBase + static_cast<int>(g_powerButtonChords.size());
        chord.mods = mods;
        chord.vk = vk;
        chord.keyLabel = std::move(label);
        chord.action = act;
        g_powerButtonChords.push_back(std::move(chord));
    }
}

LRESULT CALLBACK ChordOsdWndProc(HWND hwnd,
                                 UINT msg,
                                 WPARAM wParam,
                                 LPARAM lParam) {
    if (msg == WM_ERASEBKGND) {
        return 1;
    }
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps{};
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc{};
        GetClientRect(hwnd, &rc);

        HBRUSH bgBrush = CreateSolidBrush(RGB(28, 28, 30));
        FillRect(hdc, &rc, bgBrush);
        DeleteObject(bgBrush);

        HBRUSH borderBrush = CreateSolidBrush(RGB(78, 78, 84));
        FrameRect(hdc, &rc, borderBrush);
        DeleteObject(borderBrush);

        SetBkMode(hdc, TRANSPARENT);

        HFONT titleFont = CreateFontW(
            -15, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
            DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
        HFONT hintFont = CreateFontW(
            -13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
            DEFAULT_PITCH | FF_SWISS, L"Segoe UI");

        RECT titleRc = rc;
        titleRc.left += 14;
        titleRc.right -= 14;
        titleRc.top += 10;
        titleRc.bottom = titleRc.top + 22;

        HGDIOBJ oldFont = SelectObject(hdc, titleFont);
        SetTextColor(hdc, RGB(245, 245, 247));
        DrawTextW(hdc, g_chordOsdTitle.c_str(), -1, &titleRc,
                  DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS |
                      DT_NOPREFIX);

        RECT hintRc = rc;
        hintRc.left += 14;
        hintRc.right -= 14;
        hintRc.top += 34;
        hintRc.bottom -= 10;

        SelectObject(hdc, hintFont);
        SetTextColor(hdc, RGB(196, 196, 204));
        DrawTextW(hdc, g_chordOsdHint.c_str(), -1, &hintRc,
                  DT_LEFT | DT_WORDBREAK | DT_END_ELLIPSIS | DT_NOPREFIX);

        SelectObject(hdc, oldFont);
        DeleteObject(titleFont);
        DeleteObject(hintFont);
        EndPaint(hwnd, &ps);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void DestroyChordOsd() {
    if (g_chordOsdHwnd) {
        DestroyWindow(g_chordOsdHwnd);
        g_chordOsdHwnd = nullptr;
    }
}

void ShowChordOsd(DWORD windowMs) {
    if (!g_powerButtonChordOsd.load(std::memory_order_relaxed)) {
        return;
    }
    DestroyChordOsd();

    wchar_t titleBuf[96]{};
    swprintf_s(titleBuf, L"Power Button Chord (%.1fs)",
               static_cast<double>(windowMs) / 1000.0);
    g_chordOsdTitle = titleBuf;

    g_chordOsdHint.clear();
    bool hasEsc = false;
    const size_t maxShown = 8;
    size_t shown = 0;
    for (const auto& c : g_powerButtonChords) {
        if (c.mods == 0 && c.vk == VK_ESCAPE) {
            hasEsc = true;
        }
        if (shown < maxShown) {
            if (!g_chordOsdHint.empty()) {
                g_chordOsdHint += L"  •  ";
            }
            g_chordOsdHint += c.keyLabel;
            g_chordOsdHint += L": ";
            g_chordOsdHint += PowerButtonActionShortName(c.action);
            ++shown;
        }
    }
    if (g_powerButtonChords.size() > maxShown) {
        g_chordOsdHint += L"  •  ...";
    }
    if (!hasEsc) {
        if (!g_chordOsdHint.empty()) {
            g_chordOsdHint += L"  •  ";
        }
        g_chordOsdHint += L"Esc / Power: Cancel";
    }

    RECT workArea{};
    if (!SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0)) {
        workArea.left = 0;
        workArea.top = 0;
        workArea.right = GetSystemMetrics(SM_CXSCREEN);
        workArea.bottom = GetSystemMetrics(SM_CYSCREEN);
    }

    int width = 260 + static_cast<int>(g_chordOsdHint.size()) * 6;
    if (width < 340) {
        width = 340;
    } else if (width > 560) {
        width = 560;
    }
    const int maxAvailWidth = (workArea.right - workArea.left) - 32;
    if (maxAvailWidth > 200 && width > maxAvailWidth) {
        width = maxAvailWidth;
    }
    const int height = (g_chordOsdHint.size() > 75) ? 84 : 66;
    const int x = workArea.right - width - 16;
    const int y = workArea.bottom - height - 16;

    g_chordOsdHwnd = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE |
            WS_EX_TRANSPARENT | WS_EX_LAYERED,
        kChordOsdWindowClass, L"", WS_POPUP, x, y, width, height, nullptr,
        nullptr, GetModInstance(), nullptr);
    if (!g_chordOsdHwnd) {
        LogAlways(L"[winlogon] ShowChordOsd CreateWindowExW failed: %lu",
                  GetLastError());
        return;
    }
    SetLayeredWindowAttributes(g_chordOsdHwnd, 0, 235, LWA_ALPHA);
    SetWindowPos(g_chordOsdHwnd, HWND_TOPMOST, x, y, width, height,
                 SWP_SHOWWINDOW | SWP_NOACTIVATE);
    UpdateWindow(g_chordOsdHwnd);
}

void DisarmPowerButtonChord(HWND hwnd) {
    KillTimer(hwnd, kTimerPowerButtonChord);
    for (int id : g_activeChordHotkeyIds) {
        UnregisterHotKey(hwnd, id);
    }
    g_activeChordHotkeyIds.clear();
    g_powerChordActive = false;
    g_powerChordInTapPhase = false;
    DestroyChordOsd();
}

void ArmPowerButtonChord(HWND hwnd) {
    DisarmPowerButtonChord(hwnd);

    bool hasExplicitEsc = false;
    for (const auto& c : g_powerButtonChords) {
        if (c.mods == 0 && c.vk == VK_ESCAPE) {
            hasExplicitEsc = true;
        }
        if (RegisterHotKey(hwnd, c.id, c.mods | MOD_NOREPEAT, c.vk)) {
            g_activeChordHotkeyIds.push_back(c.id);
        } else {
            LogAlways(
                L"[winlogon] Failed to arm power chord key '%s' (err=%lu)",
                c.keyLabel.c_str(), GetLastError());
        }
    }
    if (!hasExplicitEsc &&
        RegisterHotKey(hwnd, kChordCancelHotkeyId, MOD_NOREPEAT, VK_ESCAPE)) {
        g_activeChordHotkeyIds.push_back(kChordCancelHotkeyId);
    }

    const DWORD windowMs =
        g_powerButtonChordWindowMs.load(std::memory_order_relaxed);
    g_powerChordActive = true;
    SetTimer(hwnd, kTimerPowerButtonChord, windowMs, nullptr);
    ShowChordOsd(windowMs);
    LogInfo(L"[winlogon] Armed power button chord window (%lu ms, keys=%u)",
            static_cast<unsigned long>(windowMs),
            static_cast<unsigned>(g_activeChordHotkeyIds.size()));
}

bool HandlePowerButtonChordHotkey(HWND hwnd, int id) {
    if (!g_powerChordActive || id < kChordHotkeyIdBase ||
        id > kChordCancelHotkeyId) {
        return false;
    }

    PowerButtonAction action = PowerButtonAction::Cancel;
    std::wstring keyLabel = L"Escape";
    if (id != kChordCancelHotkeyId) {
        for (const auto& c : g_powerButtonChords) {
            if (c.id == id) {
                action = c.action;
                keyLabel = c.keyLabel;
                break;
            }
        }
    }

    KillTimer(hwnd, kTimerPowerButtonTap);
    KillTimer(hwnd, kTimerPowerButtonFlushGrace);
    g_powerBtnTapCount = 0;
    DisarmPowerButtonChord(hwnd);

    if (action == PowerButtonAction::Cancel ||
        action == PowerButtonAction::None) {
        LogInfo(L"[winlogon] Power button chord cancelled (%s)",
                keyLabel.c_str());
        return true;
    }

    std::wstring label = L"chord (" + keyLabel + L")";
    ExecutePowerButtonAction(hwnd, action, label.c_str());
    return true;
}

const RegisteredHotkey* FindRegisteredHotkeyById(int id) {
    for (const auto& hk : g_registeredHotkeys) {
        if (hk.id == id) {
            return &hk;
        }
    }
    return nullptr;
}

bool IsCurrentSessionLocked() {
    LPWSTR buf = nullptr;
    DWORD bytes = 0;
    if (!WTSQuerySessionInformationW(WTS_CURRENT_SERVER_HANDLE,
                                     WTS_CURRENT_SESSION, WTSSessionInfoEx,
                                     &buf, &bytes) ||
        !buf || bytes < sizeof(WTSINFOEXW)) {
        if (buf) {
            WTSFreeMemory(buf);
        }
        return false;
    }
    const auto* info = reinterpret_cast<const WTSINFOEXW*>(buf);
    const bool locked =
        (info->Level == 1 &&
         info->Data.WTSInfoExLevel1.SessionFlags == WTS_SESSIONSTATE_LOCK);
    WTSFreeMemory(buf);
    return locked;
}

LRESULT CALLBACK LowLevelKeyboardProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode == HC_ACTION && lParam != 0) {
        const auto* kb = reinterpret_cast<const KBDLLHOOKSTRUCT*>(lParam);
        if ((kb->flags & LLKHF_INJECTED) == 0 &&
            kb->dwExtraInfo != kInjectedKeyExtraInfo) {
            if (wParam == WM_KEYUP || wParam == WM_SYSKEYUP) {
                if (kb->vkCode < 256 &&
                    g_swallowedKey[kb->vkCode].exchange(
                        false, std::memory_order_acq_rel)) {
                    return 1;
                }
            } else if (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN) {
                auto isDown = [](int vk) {
                    return (GetAsyncKeyState(vk) & 0x8000) != 0;
                };
                UINT mods = 0;
                if (isDown(VK_LCONTROL) || isDown(VK_RCONTROL) ||
                    isDown(VK_CONTROL)) {
                    mods |= MOD_CONTROL;
                }
                if (isDown(VK_LMENU) || isDown(VK_RMENU) || isDown(VK_MENU)) {
                    mods |= MOD_ALT;
                }
                if (isDown(VK_LSHIFT) || isDown(VK_RSHIFT) ||
                    isDown(VK_SHIFT)) {
                    mods |= MOD_SHIFT;
                }
                if (isDown(VK_LWIN) || isDown(VK_RWIN)) {
                    mods |= MOD_WIN;
                }

                int matchedId = 0;
                AcquireSRWLockShared(&g_hotkeysLock);
                for (const auto& hk : g_registeredHotkeys) {
                    if (hk.vk == kb->vkCode && hk.mods == mods) {
                        matchedId = hk.id;
                        break;
                    }
                }
                ReleaseSRWLockShared(&g_hotkeysLock);

                if (matchedId != 0) {
                    if (kb->vkCode < 256) {
                        g_swallowedKey[kb->vkCode].store(
                            true, std::memory_order_release);
                    }
                    HWND hwnd = g_controlHwnd.load(std::memory_order_acquire);
                    if (hwnd) {
                        PostMessageW(hwnd, kMsgLockscreenHotkey,
                                     static_cast<WPARAM>(matchedId), 0);
                    }
                    return 1;
                }
            }
        }
    }
    return CallNextHookEx(nullptr, nCode, wParam, lParam);
}

DWORD WINAPI WinlogonDesktopHookThread(void*) {
    if (g_winlogonHookTid.load(std::memory_order_acquire) ==
        kWinlogonHookTidStopRequested) {
        return 0;
    }

    HDESK origDesk = GetThreadDesktop(GetCurrentThreadId());
    HDESK wlDesk = OpenDesktopW(
        L"Winlogon", 0, FALSE,
        DESKTOP_READOBJECTS | DESKTOP_WRITEOBJECTS | DESKTOP_HOOKCONTROL);
    if (!wlDesk || !SetThreadDesktop(wlDesk)) {
        LogAlways(
            L"[winlogon] WinlogonDesktopHookThread failed to attach (err=%lu)",
            GetLastError());
        if (wlDesk) {
            CloseDesktop(wlDesk);
        }
        return 0;
    }

    MSG msg{};
    PeekMessageW(&msg, nullptr, 0, 0, PM_NOREMOVE);

    DWORD expected = kWinlogonHookTidNotReady;
    const DWORD selfTid = GetCurrentThreadId();
    if (g_winlogonHookTid.compare_exchange_strong(
            expected, selfTid, std::memory_order_acq_rel,
            std::memory_order_acquire)) {
        HHOOK hook =
            SetWindowsHookExW(WH_KEYBOARD_LL, LowLevelKeyboardProc, nullptr, 0);
        if (!hook) {
            LogAlways(
                L"[winlogon] SetWindowsHookExW(Winlogon) failed (err=%lu)",
                GetLastError());
        } else {
            while (g_winlogonHookTid.load(std::memory_order_acquire) ==
                       selfTid &&
                   GetMessageW(&msg, nullptr, 0, 0) > 0) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
            UnhookWindowsHookEx(hook);
        }
        DWORD expectedSelf = selfTid;
        g_winlogonHookTid.compare_exchange_strong(
            expectedSelf, kWinlogonHookTidNotReady, std::memory_order_acq_rel,
            std::memory_order_relaxed);
    }

    if (origDesk) {
        SetThreadDesktop(origDesk);
    }
    CloseDesktop(wlDesk);
    return 0;
}

void StartLockscreenHooks(const wchar_t* reason) {
    g_sessionLocked.store(true, std::memory_order_release);
    if (g_winlogonHookThread &&
        WaitForSingleObject(g_winlogonHookThread, 0) == WAIT_OBJECT_0) {
        CloseHandle(g_winlogonHookThread);
        g_winlogonHookThread = nullptr;
        g_winlogonHookTid.store(kWinlogonHookTidNotReady,
                                std::memory_order_release);
    }
    const bool alreadyArmed =
        (g_defaultLlHook != nullptr && g_winlogonHookThread != nullptr);
    if (!g_defaultLlHook) {
        g_defaultLlHook =
            SetWindowsHookExW(WH_KEYBOARD_LL, LowLevelKeyboardProc, nullptr, 0);
    }
    if (!g_winlogonHookThread) {
        g_winlogonHookTid.store(kWinlogonHookTidNotReady,
                                std::memory_order_release);
        g_winlogonHookThread = CreateThread(
            nullptr, 0, WinlogonDesktopHookThread, nullptr, 0, nullptr);
    }
    if (!alreadyArmed) {
        LogInfo(
            L"[winlogon] Lockscreen keyboard hooks armed (%s: Default=%d Winlogon=%d)",
            reason, g_defaultLlHook ? 1 : 0, g_winlogonHookThread ? 1 : 0);
    }
}

void StopLockscreenHooks() {
    const bool wasActive =
        g_sessionLocked.exchange(false, std::memory_order_acq_rel) ||
        g_defaultLlHook != nullptr || g_winlogonHookThread != nullptr;
    for (auto& flag : g_swallowedKey) {
        flag.store(false, std::memory_order_release);
    }
    if (g_defaultLlHook) {
        UnhookWindowsHookEx(g_defaultLlHook);
        g_defaultLlHook = nullptr;
    }
    if (g_winlogonHookThread) {
        const DWORD prevTid = g_winlogonHookTid.exchange(
            kWinlogonHookTidStopRequested, std::memory_order_acq_rel);
        if (prevTid != kWinlogonHookTidNotReady &&
            prevTid != kWinlogonHookTidStopRequested) {
            PostThreadMessageW(prevTid, WM_QUIT, 0, 0);
        }
        const bool exited = g_hookDrain.WaitWorkerOrPin(
            g_winlogonHookThread, 1000, L"[winlogon] Lockscreen hook thread",
            reinterpret_cast<const void*>(&StopLockscreenHooks));
        if (!exited) {
            LogAlways(L"[winlogon] Lockscreen hook thread did not exit in time; pinning module");
        }
        CloseHandle(g_winlogonHookThread);
        g_winlogonHookThread = nullptr;
        if (exited) {
            g_winlogonHookTid.store(kWinlogonHookTidNotReady,
                                    std::memory_order_release);
        }
    }
    if (wasActive) {
        LogInfo(L"[winlogon] Lockscreen keyboard hooks disarmed");
    }
}

void HandleHotkeyTrigger(HWND hwnd, int hotkeyId, const wchar_t* source) {
    const RegisteredHotkey* hk = FindRegisteredHotkeyById(hotkeyId);
    if (!hk) {
        return;
    }
    if (hk->action == HotkeyAction::ScreenOff && IsWakeGuardActive()) {
        LogInfo(L"[winlogon] Screen Off hotkey ignored during wake guard");
        return;
    }

    if (!hk->waitForRelease) {
        ExecuteHotkeyAction(hwnd, *hk);
        return;
    }

    if (g_hasPendingHotkey) {
        return;
    }
    g_hasPendingHotkey = true;
    g_pendingHotkey = *hk;
    g_keyReleaseDeadline = GetTickCount64() + kMaxKeyReleaseWaitMs;
    SetTimer(hwnd, kTimerWaitKeyRelease, kKeyReleasePollMs, nullptr);
    LogInfo(L"[winlogon] %s hotkey pressed (%s); waiting for key release",
            hk->label.c_str(), source);
}

// ---------------------------------------------------------------------------
// Secure Desktop Auto-Launch (opt-in, replaces SecureDesktopLauncher service)
// ---------------------------------------------------------------------------

enum class SecureDesktopTrigger : uint32_t {
    Init = 0,
    Logon,
    Lock,
    Unlock,
    ConsoleConnect,
    RemoteConnect,
};

struct SecureDesktopProgramRule {
    std::wstring name;
    std::wstring path;
    std::wstring arguments;
    std::wstring workingDirectory;
    std::wstring desktop;
    bool preventDuplicate = true;
    WORD showWindow = SW_SHOWNOACTIVATE;
};

struct SecureDesktopAutoLaunchConfig {
    bool enabled = false;
    std::wstring defaultDesktop = L"WinSta0\\Winlogon";
    DWORD launchSpacingMs = 3000;
    bool startOnInit = true;
    bool startOnLogon = true;
    bool startOnLock = true;
    bool startOnUnlock = false;
    bool startOnConsoleConnect = false;
    bool startOnRemoteConnect = false;
    std::wstring includeUsers;
    std::wstring excludeUsers;
    bool restrictToTrustedLocations = false;
    bool terminateOnUnload = true;
    std::vector<SecureDesktopProgramRule> programs;
};

struct SecureDesktopTrackedProcess {
    std::wstring key;
    HANDLE hProcess = nullptr;
    ULONGLONG lastLaunchTick = 0;
};

SecureDesktopAutoLaunchConfig g_sdConfig;
std::vector<SecureDesktopTrackedProcess> g_sdTracked;
HANDLE g_sdJob = nullptr;
bool g_sdReattachAfterLogoff = false;

std::wstring SdTrimWhitespace(const std::wstring& s) {
    size_t start = 0;
    while (start < s.size() && iswspace(s[start])) {
        ++start;
    }
    size_t end = s.size();
    while (end > start && iswspace(s[end - 1])) {
        --end;
    }
    return s.substr(start, end - start);
}

std::wstring SdExpandEnv(const std::wstring& input) {
    if (input.empty()) {
        return {};
    }
    DWORD needed = ExpandEnvironmentStringsW(input.c_str(), nullptr, 0);
    if (needed == 0) {
        return input;
    }
    std::wstring out(needed, L'\0');
    DWORD written = ExpandEnvironmentStringsW(input.c_str(), &out[0], needed);
    if (written == 0 || written > needed) {
        return input;
    }
    if (!out.empty() && out.back() == L'\0') {
        out.pop_back();
    }
    return out;
}

std::wstring SdGetStringSetting(PCWSTR name) {
    PCWSTR raw = Wh_GetStringSetting(name);
    if (!raw) {
        return {};
    }
    std::wstring value(raw);
    Wh_FreeStringSetting(raw);
    return value;
}

std::wstring SdGetIndexedStringSetting(PCWSTR fmt, int index) {
    PCWSTR raw = Wh_GetStringSetting(fmt, index);
    if (!raw) {
        return {};
    }
    std::wstring value(raw);
    Wh_FreeStringSetting(raw);
    return value;
}

WORD SdParseShowWindow(const std::wstring& val) {
    if (_wcsicmp(val.c_str(), L"normal") == 0) {
        return SW_SHOWNORMAL;
    }
    if (_wcsicmp(val.c_str(), L"minimized") == 0) {
        return SW_SHOWMINNOACTIVE;
    }
    if (_wcsicmp(val.c_str(), L"maximized") == 0) {
        return SW_SHOWMAXIMIZED;
    }
    if (_wcsicmp(val.c_str(), L"hidden") == 0) {
        return SW_HIDE;
    }
    return SW_SHOWNOACTIVATE;
}

bool SdWildcardMatchInsensitive(const wchar_t* text, const wchar_t* pattern) {
    const wchar_t* s = text;
    const wchar_t* p = pattern;
    const wchar_t* star = nullptr;
    const wchar_t* match = nullptr;
    while (*s) {
        if (*p == L'*') {
            star = p++;
            match = s;
        } else if (*p == L'?' || towlower(*p) == towlower(*s)) {
            ++p;
            ++s;
        } else if (star) {
            p = star + 1;
            s = ++match;
        } else {
            return false;
        }
    }
    while (*p == L'*') {
        ++p;
    }
    return *p == L'\0';
}

bool SdMatchesPatternList(const std::wstring& csv,
                          const std::wstring& userName,
                          const std::wstring& account) {
    size_t pos = 0;
    while (pos < csv.size()) {
        size_t sep = csv.find_first_of(L",;", pos);
        if (sep == std::wstring::npos) {
            sep = csv.size();
        }
        std::wstring pat = SdTrimWhitespace(csv.substr(pos, sep - pos));
        if (!pat.empty()) {
            if (!userName.empty() &&
                SdWildcardMatchInsensitive(userName.c_str(), pat.c_str())) {
                return true;
            }
            if (!account.empty() &&
                SdWildcardMatchInsensitive(account.c_str(), pat.c_str())) {
                return true;
            }
        }
        pos = sep + 1;
    }
    return false;
}

void SdQuerySessionIdentity(DWORD& sessionId,
                            std::wstring& userName,
                            std::wstring& domain,
                            std::wstring& account) {
    sessionId = 0;
    ProcessIdToSessionId(GetCurrentProcessId(), &sessionId);
    userName.clear();
    domain.clear();
    account.clear();

    LPWSTR buf = nullptr;
    DWORD bytes = 0;
    if (WTSQuerySessionInformationW(WTS_CURRENT_SERVER_HANDLE,
                                    WTS_CURRENT_SESSION, WTSUserName, &buf,
                                    &bytes)) {
        if (buf && buf[0] != L'\0') {
            userName.assign(buf);
        }
        if (buf) {
            WTSFreeMemory(buf);
        }
    }

    buf = nullptr;
    bytes = 0;
    if (WTSQuerySessionInformationW(WTS_CURRENT_SERVER_HANDLE,
                                    WTS_CURRENT_SESSION, WTSDomainName, &buf,
                                    &bytes)) {
        if (buf && buf[0] != L'\0') {
            domain.assign(buf);
        }
        if (buf) {
            WTSFreeMemory(buf);
        }
    }

    if (!domain.empty() && !userName.empty()) {
        account = domain + L"\\" + userName;
    } else {
        account = userName;
    }
}

void SdReplaceAll(std::wstring& text,
                  const wchar_t* token,
                  const std::wstring& replacement) {
    const size_t tokenLen = wcslen(token);
    if (tokenLen == 0) {
        return;
    }
    size_t pos = 0;
    while ((pos = text.find(token, pos)) != std::wstring::npos) {
        text.replace(pos, tokenLen, replacement);
        pos += replacement.size();
    }
}

bool SdIsPathInTrustedLocation(const std::wstring& path, bool isDirectory) {
    if (path.size() < 3 || !iswalpha(path[0]) || path[1] != L':' ||
        (path[2] != L'\\' && path[2] != L'/')) {
        return false;
    }
    if (path.find(L':', 2) != std::wstring::npos) {
        return false;  // Alternate data stream
    }
    size_t segStart = 0;
    while (segStart <= path.size()) {
        const size_t sep = path.find_first_of(L"\\/", segStart);
        const size_t segEnd = (sep == std::wstring::npos) ? path.size() : sep;
        if (segEnd - segStart == 2 && path[segStart] == L'.' &&
            path[segStart + 1] == L'.') {
            return false;
        }
        if (sep == std::wstring::npos) {
            break;
        }
        segStart = sep + 1;
    }

    const DWORD attrs = GetFileAttributesW(path.c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES) {
        return false;
    }
    if (isDirectory && (attrs & FILE_ATTRIBUTE_DIRECTORY) == 0) {
        return false;
    }
    if (!isDirectory && (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0) {
        return false;
    }

    std::wstring probe = path;
    while (probe.size() > 3) {
        const DWORD probeAttrs = GetFileAttributesW(probe.c_str());
        if (probeAttrs == INVALID_FILE_ATTRIBUTES ||
            (probeAttrs & FILE_ATTRIBUTE_REPARSE_POINT) != 0) {
            return false;
        }
        const size_t slash = probe.find_last_of(L"\\/");
        if (slash == std::wstring::npos || slash <= 2) {
            break;
        }
        probe.resize(slash);
    }

    std::wstring normalized = path;
    for (wchar_t& ch : normalized) {
        if (ch == L'/') {
            ch = L'\\';
        }
    }
    if (isDirectory && normalized.back() != L'\\') {
        normalized.push_back(L'\\');
    }

    static constexpr const wchar_t* kTrustedRoots[] = {
        L"%SystemRoot%",
        L"%ProgramFiles%",
        L"%ProgramFiles(x86)%",
    };
    for (const wchar_t* envRoot : kTrustedRoots) {
        std::wstring expanded = SdExpandEnv(envRoot);
        if (expanded.empty() || expanded.find(L'%') != std::wstring::npos) {
            continue;
        }
        for (wchar_t& ch : expanded) {
            if (ch == L'/') {
                ch = L'\\';
            }
        }
        if (expanded.back() != L'\\') {
            expanded.push_back(L'\\');
        }
        if (normalized.size() >= expanded.size() &&
            _wcsnicmp(normalized.c_str(), expanded.c_str(), expanded.size()) ==
                0) {
            return true;
        }
    }
    return false;
}

HANDLE SdEnsureJobObject() {
    if (g_sdJob) {
        return g_sdJob;
    }
    HANDLE hJob = CreateJobObjectW(nullptr, nullptr);
    if (!hJob) {
        LogAlways(L"[winlogon] SecureDesktopAutoLaunch: CreateJobObjectW failed: %lu",
                  GetLastError());
        return nullptr;
    }
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION jeli{};
    jeli.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!SetInformationJobObject(hJob, JobObjectExtendedLimitInformation, &jeli,
                                 sizeof(jeli))) {
        LogAlways(
            L"[winlogon] SecureDesktopAutoLaunch: SetInformationJobObject failed: %lu",
            GetLastError());
        CloseHandle(hJob);
        return nullptr;
    }
    g_sdJob = hJob;
    return g_sdJob;
}

void ShutdownSecureDesktopAutoLaunch(bool terminateProcesses) {
    if (g_sdJob) {
        if (terminateProcesses) {
            CloseHandle(g_sdJob);
            g_sdJob = nullptr;
        } else {
            // Clear KILL_ON_JOB_CLOSE before closing the handle so children survive.
            JOBOBJECT_EXTENDED_LIMIT_INFORMATION jeli{};
            SetInformationJobObject(g_sdJob, JobObjectExtendedLimitInformation,
                                    &jeli, sizeof(jeli));
            CloseHandle(g_sdJob);
            g_sdJob = nullptr;
        }
    }
    for (auto& entry : g_sdTracked) {
        if (entry.hProcess) {
            CloseHandle(entry.hProcess);
            entry.hProcess = nullptr;
        }
    }
    g_sdTracked.clear();
}

void LoadSecureDesktopAutoLaunchSettings() {
    const bool wasEnabled = g_sdConfig.enabled;
    const bool prevTerminate = g_sdConfig.terminateOnUnload;

    SecureDesktopAutoLaunchConfig cfg;
    cfg.enabled = Wh_GetIntSetting(L"secureDesktopAutoLaunch.enabled") != 0;
    cfg.defaultDesktop =
        SdTrimWhitespace(SdGetStringSetting(L"secureDesktopAutoLaunch.desktop"));
    if (cfg.defaultDesktop.empty()) {
        cfg.defaultDesktop = L"WinSta0\\Winlogon";
    }
    int spacing = Wh_GetIntSetting(L"secureDesktopAutoLaunch.launchSpacingMs");
    if (spacing < 0) {
        spacing = 0;
    } else if (spacing > 60000) {
        spacing = 60000;
    }
    cfg.launchSpacingMs = static_cast<DWORD>(spacing);
    cfg.startOnInit =
        Wh_GetIntSetting(L"secureDesktopAutoLaunch.startOnInit") != 0;
    cfg.startOnLogon =
        Wh_GetIntSetting(L"secureDesktopAutoLaunch.startOnLogon") != 0;
    cfg.startOnLock =
        Wh_GetIntSetting(L"secureDesktopAutoLaunch.startOnLock") != 0;
    cfg.startOnUnlock =
        Wh_GetIntSetting(L"secureDesktopAutoLaunch.startOnUnlock") != 0;
    cfg.startOnConsoleConnect =
        Wh_GetIntSetting(L"secureDesktopAutoLaunch.startOnConsoleConnect") != 0;
    cfg.startOnRemoteConnect =
        Wh_GetIntSetting(L"secureDesktopAutoLaunch.startOnRemoteConnect") != 0;
    cfg.includeUsers = SdTrimWhitespace(
        SdGetStringSetting(L"secureDesktopAutoLaunch.includeUsers"));
    cfg.excludeUsers = SdTrimWhitespace(
        SdGetStringSetting(L"secureDesktopAutoLaunch.excludeUsers"));
    cfg.restrictToTrustedLocations =
        Wh_GetIntSetting(
            L"secureDesktopAutoLaunch.restrictToTrustedLocations") != 0;
    cfg.terminateOnUnload =
        Wh_GetIntSetting(L"secureDesktopAutoLaunch.terminateOnUnload") != 0;

    for (int i = 0; i < 32; ++i) {
        std::wstring rawPath = SdTrimWhitespace(SdGetIndexedStringSetting(
            L"secureDesktopAutoLaunch.programs[%d].path", i));
        std::wstring showStr = SdGetIndexedStringSetting(
            L"secureDesktopAutoLaunch.programs[%d].showWindow", i);
        if (rawPath.empty() && showStr.empty()) {
            break;
        }
        const bool rowEnabled =
            Wh_GetIntSetting(L"secureDesktopAutoLaunch.programs[%d].enabled",
                             i) != 0;
        if (!rowEnabled || rawPath.empty()) {
            continue;
        }

        SecureDesktopProgramRule rule;
        rule.name = SdTrimWhitespace(SdGetIndexedStringSetting(
            L"secureDesktopAutoLaunch.programs[%d].name", i));
        rule.path = std::move(rawPath);
        rule.arguments = SdGetIndexedStringSetting(
            L"secureDesktopAutoLaunch.programs[%d].arguments", i);
        rule.workingDirectory = SdTrimWhitespace(SdGetIndexedStringSetting(
            L"secureDesktopAutoLaunch.programs[%d].workingDirectory", i));
        rule.desktop = SdTrimWhitespace(SdGetIndexedStringSetting(
            L"secureDesktopAutoLaunch.programs[%d].desktop", i));
        rule.preventDuplicate =
            Wh_GetIntSetting(
                L"secureDesktopAutoLaunch.programs[%d].preventDuplicate", i) !=
            0;
        rule.showWindow = SdParseShowWindow(showStr);
        cfg.programs.push_back(std::move(rule));
    }

    g_sdConfig = std::move(cfg);

    if (wasEnabled && !g_sdConfig.enabled) {
        ShutdownSecureDesktopAutoLaunch(prevTerminate);
    }
}

bool SdTriggerMatchesConfig(SecureDesktopTrigger trigger) {
    switch (trigger) {
        case SecureDesktopTrigger::Init:
            return g_sdConfig.startOnInit;
        case SecureDesktopTrigger::Logon:
            return g_sdConfig.startOnLogon;
        case SecureDesktopTrigger::Lock:
            return g_sdConfig.startOnLock;
        case SecureDesktopTrigger::Unlock:
            return g_sdConfig.startOnUnlock;
        case SecureDesktopTrigger::ConsoleConnect:
            return g_sdConfig.startOnConsoleConnect;
        case SecureDesktopTrigger::RemoteConnect:
            return g_sdConfig.startOnRemoteConnect;
    }
    return false;
}

SecureDesktopTrackedProcess& SdFindOrCreateTracked(const std::wstring& key) {
    for (auto& entry : g_sdTracked) {
        if (_wcsicmp(entry.key.c_str(), key.c_str()) == 0) {
            return entry;
        }
    }
    SecureDesktopTrackedProcess created;
    created.key = key;
    g_sdTracked.push_back(std::move(created));
    return g_sdTracked.back();
}

void TriggerSecureDesktopAutoLaunch(SecureDesktopTrigger trigger,
                                    const wchar_t* reason) {
    if (!g_sdConfig.enabled || g_sdConfig.programs.empty() ||
        !SdTriggerMatchesConfig(trigger)) {
        return;
    }

    DWORD sessionId = 0;
    std::wstring userName;
    std::wstring domain;
    std::wstring account;
    SdQuerySessionIdentity(sessionId, userName, domain, account);

    if (!g_sdConfig.includeUsers.empty() &&
        !SdMatchesPatternList(g_sdConfig.includeUsers, userName, account)) {
        LogInfo(
            L"[winlogon] SecureDesktopAutoLaunch(%ls): skipped (user '%ls' not in includeUsers)",
            reason, account.c_str());
        return;
    }
    if (!g_sdConfig.excludeUsers.empty() &&
        SdMatchesPatternList(g_sdConfig.excludeUsers, userName, account)) {
        LogInfo(
            L"[winlogon] SecureDesktopAutoLaunch(%ls): skipped (user '%ls' in excludeUsers)",
            reason, account.c_str());
        return;
    }

    const ULONGLONG now = GetTickCount64();
    const std::wstring sessionIdStr = std::to_wstring(sessionId);

    for (const auto& prog : g_sdConfig.programs) {
        const std::wstring exePath = SdExpandEnv(prog.path);
        if (exePath.empty()) {
            continue;
        }

        std::wstring progName = prog.name;
        if (progName.empty()) {
            const size_t slash = exePath.find_last_of(L"\\/");
            progName = (slash == std::wstring::npos) ? exePath
                                                     : exePath.substr(slash + 1);
        }

        if (g_sdConfig.restrictToTrustedLocations &&
            !SdIsPathInTrustedLocation(exePath, false)) {
            LogAlways(
                L"[winlogon] SecureDesktopAutoLaunch(%ls): blocked untrusted executable '%ls'",
                reason, exePath.c_str());
            continue;
        }

        std::wstring workDir;
        if (!prog.workingDirectory.empty()) {
            workDir = SdExpandEnv(prog.workingDirectory);
            if (g_sdConfig.restrictToTrustedLocations &&
                !SdIsPathInTrustedLocation(workDir, true)) {
                LogAlways(
                    L"[winlogon] SecureDesktopAutoLaunch(%ls): blocked untrusted workingDirectory '%ls'",
                    reason, workDir.c_str());
                continue;
            }
        } else {
            const size_t slash = exePath.find_last_of(L"\\/");
            if (slash != std::wstring::npos && slash > 0) {
                workDir = exePath.substr(0, slash);
                if (workDir.size() == 2 && workDir[1] == L':') {
                    workDir.push_back(L'\\');
                }
            }
        }

        const std::wstring trackKey = progName + L"|" + exePath;
        auto& tracked = SdFindOrCreateTracked(trackKey);
        if (tracked.hProcess) {
            if (WaitForSingleObject(tracked.hProcess, 0) == WAIT_TIMEOUT) {
                if (prog.preventDuplicate) {
                    LogInfo(
                        L"[winlogon] SecureDesktopAutoLaunch(%ls): '%ls' already running; skipping duplicate",
                        reason, progName.c_str());
                    continue;
                }
            } else {
                CloseHandle(tracked.hProcess);
                tracked.hProcess = nullptr;
            }
        }

        if (g_sdConfig.launchSpacingMs > 0 && tracked.lastLaunchTick != 0 &&
            (now - tracked.lastLaunchTick) < g_sdConfig.launchSpacingMs) {
            LogInfo(
                L"[winlogon] SecureDesktopAutoLaunch(%ls): '%ls' within %lu ms cooldown; skipping",
                reason, progName.c_str(),
                static_cast<unsigned long>(g_sdConfig.launchSpacingMs));
            continue;
        }

        std::wstring args = SdExpandEnv(prog.arguments);
        SdReplaceAll(args, L"{ProgramName}", progName);
        SdReplaceAll(args, L"{SessionId}", sessionIdStr);
        SdReplaceAll(args, L"{UserName}", userName);
        SdReplaceAll(args, L"{Domain}", domain);
        SdReplaceAll(args, L"{Account}", account);

        std::wstring cmdLine = L"\"" + exePath + L"\"";
        if (!args.empty()) {
            cmdLine.push_back(L' ');
            cmdLine += args;
        }

        std::wstring desktopBuf =
            prog.desktop.empty() ? g_sdConfig.defaultDesktop : prog.desktop;
        STARTUPINFOW si{};
        si.cb = sizeof(si);
        si.lpDesktop = desktopBuf.empty() ? nullptr : &desktopBuf[0];
        si.dwFlags = STARTF_USESHOWWINDOW;
        si.wShowWindow = prog.showWindow;

        PROCESS_INFORMATION pi{};
        const bool useJob = g_sdConfig.terminateOnUnload;
        const DWORD creationFlags =
            CREATE_UNICODE_ENVIRONMENT | (useJob ? CREATE_SUSPENDED : 0);

        if (!CreateProcessW(exePath.c_str(), &cmdLine[0], nullptr, nullptr,
                            FALSE, creationFlags, nullptr,
                            workDir.empty() ? nullptr : workDir.c_str(), &si,
                            &pi)) {
            LogAlways(
                L"[winlogon] SecureDesktopAutoLaunch(%ls): CreateProcessW('%ls') failed: %lu",
                reason, exePath.c_str(), GetLastError());
            continue;
        }

        if (useJob) {
            HANDLE hJob = SdEnsureJobObject();
            if (hJob && !AssignProcessToJobObject(hJob, pi.hProcess)) {
                LogAlways(
                    L"[winlogon] SecureDesktopAutoLaunch(%ls): AssignProcessToJobObject('%ls') failed: %lu",
                    reason, progName.c_str(), GetLastError());
            }
            ResumeThread(pi.hThread);
        }

        CloseHandle(pi.hThread);
        if (tracked.hProcess) {
            CloseHandle(tracked.hProcess);
        }
        tracked.hProcess = pi.hProcess;
        tracked.lastLaunchTick = now;

        LogInfo(
            L"[winlogon] SecureDesktopAutoLaunch(%ls): launched '%ls' (pid=%lu) on '%ls'",
            reason, progName.c_str(), static_cast<unsigned long>(pi.dwProcessId),
            desktopBuf.c_str());
    }
}

LRESULT CALLBACK ControlWndProc(HWND hwnd,
                                UINT msg,
                                WPARAM wParam,
                                LPARAM lParam) {
    if (g_externalTriggerMsg != 0 && msg == g_externalTriggerMsg) {
        if (!IsWakeGuardActive()) {
            TriggerScreenOff(hwnd, L"external message");
        }
        return 0;
    }

    switch (msg) {
        case WM_CREATE:
            g_controlHwnd.store(hwnd, std::memory_order_release);
            g_wtsRegistered =
                WTSRegisterSessionNotification(hwnd, NOTIFY_FOR_THIS_SESSION) !=
                FALSE;
            g_externalTriggerMsg =
                RegisterWindowMessageW(kExternalTriggerMsgName);
            if (g_externalTriggerMsg) {
                ChangeWindowMessageFilterEx(hwnd, g_externalTriggerMsg,
                                            MSGFLT_ALLOW, nullptr);
            }
            g_displayNotify = RegisterPowerSettingNotification(
                hwnd, &kGuidConsoleDisplayState, DEVICE_NOTIFY_WINDOW_HANDLE);
            g_lidNotify = RegisterPowerSettingNotification(
                hwnd, &kGuidLidSwitchStateChange, DEVICE_NOTIFY_WINDOW_HANDLE);
            g_displayOn = true;
            g_lastDisplayOnTick = GetTickCount64();
            g_lidStateInitialized = false;
            g_lidClosed = false;
            ApplyAllHotkeySettings(hwnd);
            SyncPowerButtonTrace(hwnd);
            g_hardLocked = IsCurrentSessionLocked();
            g_softLockActive = false;
            if (g_hardLocked) {
                StartLockscreenHooks(L"already locked");
            }
            if (g_sdReattachAfterLogoff) {
                g_sdReattachAfterLogoff = false;
                TriggerSecureDesktopAutoLaunch(SecureDesktopTrigger::Logon,
                                               L"logon (desktop attach)");
            }
            return 0;

        case WM_WTSSESSION_CHANGE:
            if (wParam == WTS_SESSION_LOCK) {
                g_hardLocked = true;
                StartLockscreenHooks(L"session lock");
                TriggerSecureDesktopAutoLaunch(SecureDesktopTrigger::Lock,
                                               L"session lock");
            } else if (wParam == WTS_SESSION_UNLOCK) {
                g_hardLocked = false;
                if (!g_softLockActive) {
                    StopLockscreenHooks();
                }
                TriggerSecureDesktopAutoLaunch(SecureDesktopTrigger::Unlock,
                                               L"session unlock");
            } else if (wParam == WTS_SESSION_LOGON) {
                TriggerSecureDesktopAutoLaunch(SecureDesktopTrigger::Logon,
                                               L"session logon");
            } else if (wParam == WTS_CONSOLE_CONNECT) {
                TriggerSecureDesktopAutoLaunch(
                    SecureDesktopTrigger::ConsoleConnect, L"console connect");
            } else if (wParam == WTS_REMOTE_CONNECT) {
                TriggerSecureDesktopAutoLaunch(
                    SecureDesktopTrigger::RemoteConnect, L"remote connect");
            } else if (wParam == WTS_SESSION_LOGOFF) {
                LogInfo(
                    L"[winlogon] Session logoff detected; releasing Default desktop");
                g_hardLocked = false;
                g_softLockActive = false;
                StopLockscreenHooks();
                FinishFlowRestoreAll(hwnd, L"session logoff");
                g_sdReattachAfterLogoff = true;
                g_reattachDesktop = true;
                DestroyWindow(hwnd);
            }
            return 0;

        case WM_POWERBROADCAST:
            if (wParam == PBT_POWERSETTINGCHANGE && lParam != 0) {
                const auto* setting =
                    reinterpret_cast<const POWERBROADCAST_SETTING*>(lParam);
                if (GuidEqual(setting->PowerSetting,
                              kGuidConsoleDisplayState)) {
                    HandleDisplayStateChange(hwnd,
                                             ReadPowerSettingDword(setting));
                } else if (GuidEqual(setting->PowerSetting,
                                     kGuidLidSwitchStateChange)) {
                    HandleLidStateChange(hwnd,
                                         ReadPowerSettingDword(setting) == 0);
                }
                return TRUE;
            }
            if (wParam == PBT_APMRESUMEAUTOMATIC ||
                wParam == PBT_APMRESUMESUSPEND) {
                FinishFlowRestoreAll(hwnd, L"system resume");
                return TRUE;
            }
            break;

        case WM_HOTKEY:
            if (HandlePowerButtonChordHotkey(hwnd, static_cast<int>(wParam))) {
                return 0;
            }
            HandleHotkeyTrigger(hwnd, static_cast<int>(wParam), L"WM_HOTKEY");
            return 0;

        case kMsgLockscreenHotkey:
            HandleHotkeyTrigger(hwnd, static_cast<int>(wParam), L"lockscreen");
            return 0;

        case kMsgPowerButtonTap:
            HandlePowerButtonTap(hwnd, static_cast<ULONGLONG>(wParam));
            return 0;

        case kMsgSoftLockState:
            if (wParam != 0) {
                g_softLockActive = true;
                StartLockscreenHooks(L"DelayLock");
            } else {
                g_softLockActive = false;
                if (!g_hardLocked) {
                    StopLockscreenHooks();
                }
            }
            return 0;

        case WM_TIMER:
            if (wParam == kTimerWaitKeyRelease) {
                const bool done = !g_hasPendingHotkey ||
                                  !AreHotkeyKeysPressed(g_pendingHotkey) ||
                                  GetTickCount64() >= g_keyReleaseDeadline;
                if (done) {
                    KillTimer(hwnd, kTimerWaitKeyRelease);
                    if (g_hasPendingHotkey) {
                        RegisteredHotkey hk = g_pendingHotkey;
                        g_hasPendingHotkey = false;
                        ExecuteHotkeyAction(hwnd, hk);
                    }
                }
                return 0;
            }
            if (wParam == kTimerWatchdog) {
                LogInfo(
                    L"[winlogon] Watchdog expired (input detected or display-off blocked)");
                FinishFlowRestoreAll(hwnd, L"watchdog");
                return 0;
            }
            if (wParam == kTimerPowerButtonTap) {
                KillTimer(hwnd, kTimerPowerButtonTap);
                FlushAcpiTraceSession();
                SetTimer(hwnd, kTimerPowerButtonFlushGrace,
                         kPowerBtnFlushGraceMs, nullptr);
                return 0;
            }
            if (wParam == kTimerPowerButtonFlushGrace) {
                FlushPowerButtonTaps(hwnd);
                return 0;
            }
            if (wParam == kTimerPowerButtonChord) {
                KillTimer(hwnd, kTimerPowerButtonTap);
                KillTimer(hwnd, kTimerPowerButtonFlushGrace);
                g_powerBtnTapCount = 0;
                DisarmPowerButtonChord(hwnd);
                const auto singleAct = static_cast<PowerButtonAction>(
                    g_powerButtonSingleAction.load(std::memory_order_relaxed));
                ExecutePowerButtonAction(hwnd, singleAct, L"chord timeout");
                return 0;
            }

            break;

        case kMsgReloadSettings: {
            ApplyAllHotkeySettings(hwnd);
            SyncPowerButtonTrace(hwnd);
            const bool wasSdEnabled = g_sdConfig.enabled;
            LoadSecureDesktopAutoLaunchSettings();
            if (!wasSdEnabled && g_sdConfig.enabled) {
                TriggerSecureDesktopAutoLaunch(SecureDesktopTrigger::Init,
                                               L"settings enabled");
            }
            return 0;
        }

        case WM_CLOSE:
            FinishFlowRestoreAll(hwnd, L"window close");
            DestroyWindow(hwnd);
            return 0;

        case WM_DESTROY:
            g_hardLocked = false;
            g_softLockActive = false;
            StopLockscreenHooks();
            StopPowerButtonTrace();
            KillTimer(hwnd, kTimerWaitKeyRelease);
            KillTimer(hwnd, kTimerWatchdog);
            KillTimer(hwnd, kTimerPowerButtonTap);
            KillTimer(hwnd, kTimerPowerButtonFlushGrace);
            DisarmPowerButtonChord(hwnd);
            g_powerBtnTapCount = 0;
            g_hasPendingHotkey = false;
            DestroyBlackoutOverlay();
            if (g_displayNotify) {
                UnregisterPowerSettingNotification(g_displayNotify);
                g_displayNotify = nullptr;
            }
            if (g_lidNotify) {
                UnregisterPowerSettingNotification(g_lidNotify);
                g_lidNotify = nullptr;
            }
            if (g_wtsRegistered) {
                WTSUnRegisterSessionNotification(hwnd);
                g_wtsRegistered = false;
            }
            UnregisterAllHotkeys(hwnd);
            g_controlHwnd.store(nullptr, std::memory_order_release);
            PostQuitMessage(0);
            return 0;

        default:
            break;
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

bool IsSessionLoggedOn() {
    LPWSTR userName = nullptr;
    DWORD bytes = 0;
    if (!WTSQuerySessionInformationW(WTS_CURRENT_SERVER_HANDLE,
                                     WTS_CURRENT_SESSION, WTSUserName,
                                     &userName, &bytes)) {
        return true;
    }
    const bool loggedOn = (userName != nullptr && userName[0] != L'\0');
    if (userName) {
        WTSFreeMemory(userName);
    }
    return loggedOn;
}

DWORD WINAPI WinlogonWorkerThread(void*) {
    HDESK origDesktop = GetThreadDesktop(GetCurrentThreadId());
    LoadSecureDesktopAutoLaunchSettings();
    TriggerSecureDesktopAutoLaunch(SecureDesktopTrigger::Init, L"init");

    while (WaitForSingleObject(g_stopEvent, 0) != WAIT_OBJECT_0) {
        g_reattachDesktop = false;
        HDESK defaultDesktop = nullptr;

        for (;;) {
            if (IsSessionLoggedOn()) {
                defaultDesktop = OpenDesktopW(
                    L"Default", 0, FALSE,
                    DESKTOP_READOBJECTS | DESKTOP_WRITEOBJECTS |
                        DESKTOP_CREATEWINDOW | DESKTOP_HOOKCONTROL |
                        DESKTOP_JOURNALPLAYBACK);
                if (defaultDesktop) {
                    if (SetThreadDesktop(defaultDesktop)) {
                        break;
                    }
                    LogAlways(L"[winlogon] SetThreadDesktop(Default) failed: %lu",
                              GetLastError());
                    CloseDesktop(defaultDesktop);
                    defaultDesktop = nullptr;
                }
            }
            if (WaitForSingleObject(g_stopEvent, kDesktopRetryMs) ==
                WAIT_OBJECT_0) {
                ShutdownSecureDesktopAutoLaunch(g_sdConfig.terminateOnUnload);
                return 0;
            }
        }

        HINSTANCE hInst = GetModInstance();

        WNDCLASSEXW bwc{};
        bwc.cbSize = sizeof(bwc);
        bwc.lpfnWndProc = BlackoutWndProc;
        bwc.hInstance = hInst;
        bwc.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
        bwc.lpszClassName = kBlackoutWindowClass;
        ATOM blackoutAtom = RegisterModWindowClass(bwc);

        WNDCLASSEXW owc{};
        owc.cbSize = sizeof(owc);
        owc.lpfnWndProc = ChordOsdWndProc;
        owc.hInstance = hInst;
        owc.lpszClassName = kChordOsdWindowClass;
        ATOM osdAtom = RegisterModWindowClass(owc);

        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = ControlWndProc;
        wc.hInstance = hInst;
        wc.lpszClassName = kControlWindowClass;
        ATOM ctrlAtom = RegisterModWindowClass(wc);

        HWND hwnd = CreateWindowExW(
            0, kControlWindowClass, L"WinlogonTweaks", WS_OVERLAPPED, 0, 0, 0,
            0, nullptr, nullptr, hInst, nullptr);
        if (!hwnd) {
            LogAlways(L"[winlogon] CreateWindowExW failed: %lu",
                      GetLastError());
            if (ctrlAtom) {
                UnregisterClassW(kControlWindowClass, hInst);
            }
            if (osdAtom) {
                UnregisterClassW(kChordOsdWindowClass, hInst);
            }
            if (blackoutAtom) {
                UnregisterClassW(kBlackoutWindowClass, hInst);
            }
            if (origDesktop) {
                SetThreadDesktop(origDesktop);
            }
            CloseDesktop(defaultDesktop);
            if (WaitForSingleObject(g_stopEvent, kDesktopRetryMs) ==
                WAIT_OBJECT_0) {
                ShutdownSecureDesktopAutoLaunch(g_sdConfig.terminateOnUnload);
                return 0;
            }
            continue;
        }

        if (WaitForSingleObject(g_stopEvent, 0) == WAIT_OBJECT_0) {
            PostMessageW(hwnd, WM_CLOSE, 0, 0);
        }

        MSG msg{};
        while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }

        if (ctrlAtom) {
            UnregisterClassW(kControlWindowClass, hInst);
        }
        if (osdAtom) {
            UnregisterClassW(kChordOsdWindowClass, hInst);
        }
        if (blackoutAtom) {
            UnregisterClassW(kBlackoutWindowClass, hInst);
        }
        if (origDesktop) {
            SetThreadDesktop(origDesktop);
        }
        CloseDesktop(defaultDesktop);

        if (!g_reattachDesktop ||
            WaitForSingleObject(g_stopEvent, 0) == WAIT_OBJECT_0) {
            break;
        }

        const ULONGLONG logoffWaitDeadline = GetTickCount64() + 5000;
        while (IsSessionLoggedOn() && GetTickCount64() < logoffWaitDeadline) {
            if (WaitForSingleObject(g_stopEvent, kDesktopRetryMs) ==
                WAIT_OBJECT_0) {
                ShutdownSecureDesktopAutoLaunch(g_sdConfig.terminateOnUnload);
                return 0;
            }
        }
    }

    ShutdownSecureDesktopAutoLaunch(g_sdConfig.terminateOnUnload);
    LogInfo(L"[winlogon] Worker thread stopped");
    return 0;
}

}  // namespace

// ---------------------------------------------------------------------------
// Windhawk Entrypoints (1.7+ and 2.0 compatible)
// ---------------------------------------------------------------------------

BOOL Wh_ModInit() {
    if (IsCurrentProcessName(L"svchost.exe") && !GetModuleHandleW(L"umpo.dll")) {
        return FALSE;
    }
    LoadFileLoggerSettings();
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModInit: file logging active");
    g_hookDrain.Reset();
    g_inFlightDrainTimedOut.store(false, std::memory_order_release);
    if (IsCurrentProcessName(L"svchost.exe")) {
        HMODULE umpoModule = GetModuleHandleW(L"umpo.dll");
        if (!umpoModule) {
            return FALSE;
        }

        LoadCommonSettings();

        void* sendPortAddr = nullptr;
        if (IsWindows8FamilyOs()) {
            FARPROC win8Send =
                GetProcAddress(umpoModule, "UmpoAlpcSendPowerMessage");
            if (win8Send) {
                g_pUmpoAlpcSendPowerMessage =
                    reinterpret_cast<UmpoAlpcSendPowerMessage_t>(win8Send);
                LogInfo(
                    L"[umpo] Resolved exported UmpoAlpcSendPowerMessage (Windows 8/8.1)");
            }
        }
        if (!g_pUmpoAlpcSendPowerMessage &&
            ResolveUmpoAlpcSendPortMessageStructural(umpoModule,
                                                     sendPortAddr)) {
            g_pUmpoAlpcSendPortMessage =
                reinterpret_cast<UmpoAlpcSendPortMessage_t>(sendPortAddr);
        }

        if (!g_pUmpoAlpcSendPortMessage && !g_pUmpoAlpcSendPowerMessage) {
            if (ResolveUmpoAlpcSendPortMessageFallbackPdb(umpoModule,
                                                          sendPortAddr)) {
                g_pUmpoAlpcSendPortMessage =
                    reinterpret_cast<UmpoAlpcSendPortMessage_t>(sendPortAddr);
            } else {
                LogAlways(
                    L"[umpo] Failed to resolve UmpoAlpcSendPortMessage / UmpoAlpcSendPowerMessage");
                return FALSE;
            }
        }

        g_stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (!g_stopEvent) {
            return FALSE;
        }

        g_workerThread =
            CreateThread(nullptr, 0, UmpoPipeServerThread, nullptr, 0, nullptr);
        if (!g_workerThread) {
            CloseHandle(g_stopEvent);
            g_stopEvent = nullptr;
            return FALSE;
        }

        g_role = Role::UmpoHost;
        LogInfo(L"[umpo] Winlogon Tweaks v%s initialized", WH_MOD_VERSION);
        return TRUE;
    }

    if (IsCurrentProcessName(L"dwm.exe")) {
        HMODULE udwmModule = GetModuleHandleW(L"uDWM.dll");
        if (!udwmModule) {
            LogAlways(L"[dwm] uDWM.dll is not loaded");
            return FALSE;
        }

        LoadCommonSettings();

        void* processAsyncAddr = nullptr;
        if (!ResolveUdwmProcessAsyncDwmMessageStructural(udwmModule,
                                                         processAsyncAddr) &&
            !ResolveUdwmProcessAsyncDwmMessageFallbackPdb(udwmModule,
                                                         processAsyncAddr)) {
            LogAlways(
                L"[dwm] Failed to resolve uDWM!CWindowList::ProcessAsyncDwmMessage");
            return FALSE;
        }

        if (!Wh_SetFunctionHook(
                processAsyncAddr,
                reinterpret_cast<void*>(UdwmProcessAsyncDwmMessage_Hook),
                reinterpret_cast<void**>(&g_pUdwmProcessAsyncOriginal))) {
            LogAlways(
                L"[dwm] Failed to hook uDWM!CWindowList::ProcessAsyncDwmMessage");
            return FALSE;
        }

        g_stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (!g_stopEvent) {
            return FALSE;
        }

        g_workerThread =
            CreateThread(nullptr, 0, DwmPipeServerThread, nullptr, 0, nullptr);
        if (!g_workerThread) {
            CloseHandle(g_stopEvent);
            g_stopEvent = nullptr;
            return FALSE;
        }

        g_role = Role::Dwm;
        LogInfo(L"[dwm] Winlogon Tweaks v%s initialized (DWM rotation host)",
                WH_MOD_VERSION);
        return TRUE;
    }

    if (IsCurrentProcessName(L"winlogon.exe")) {
        LoadCommonSettings();

        void* setSignalAddr = nullptr;
        void* delayLockAddr = nullptr;
        void* accOnWin32KAddr = nullptr;
        void* globalContextAddr = nullptr;
        void* delayLockExecuteAddr = nullptr;
        void* delayLockExitAddr = nullptr;
        void* getLockScreenDesktopAddr = nullptr;
        ResolveAllWinlogonTargets(setSignalAddr, delayLockAddr,
                                  g_displayOffSignalId, accOnWin32KAddr,
                                  globalContextAddr, delayLockExecuteAddr,
                                  delayLockExitAddr, getLockScreenDesktopAddr);

        if (setSignalAddr && delayLockAddr) {
            g_pWlStateMachineSetSignal =
                reinterpret_cast<WlStateMachineSetSignal_t>(setSignalAddr);
            if (Wh_SetFunctionHook(
                    delayLockAddr,
                    reinterpret_cast<void*>(WlLockGetDelayLock_Hook),
                    reinterpret_cast<void**>(&g_pWlLockGetDelayLockOriginal))) {
                g_softLockReady = true;
            } else {
                LogAlways(L"[winlogon] Failed to hook DelayLock function");
            }
        }

        if (accOnWin32KAddr && globalContextAddr) {
            g_pWlAccessibilityOnWin32KMessage =
                reinterpret_cast<WlAccessibilityOnWin32KMessage_t>(
                    accOnWin32KAddr);
            g_pWlGlobalContext = globalContextAddr;
            g_slideToShutdownReady = true;
        }

        if (delayLockExecuteAddr && delayLockExitAddr) {
            LoadedImageInfo wlImg{};
            if (ParseLoadedImage(GetModuleHandleW(nullptr), wlImg) &&
                HasWin8DelayLockSlateGate(wlImg, delayLockExecuteAddr)) {
                g_win8DelayLockSlateGate.store(true, std::memory_order_release);
                LogInfo(
                    L"[winlogon] Detected Windows 8.0 DelayLock Slate-role gate; enabling bypass");
            }
            const bool okExec = Wh_SetFunctionHook(
                delayLockExecuteAddr,
                reinterpret_cast<void*>(WLGeneric_DelayLock_Execute_Hook),
                reinterpret_cast<void**>(&g_pWlDelayLockExecuteOriginal));
            const bool okExit = Wh_SetFunctionHook(
                delayLockExitAddr,
                reinterpret_cast<void*>(WLGeneric_DelayLock_Exit_Hook),
                reinterpret_cast<void**>(&g_pWlDelayLockExitOriginal));
            const bool bothHooked = (okExec && okExit);
            if (!bothHooked) {
                if (okExec) {
                    Wh_RemoveFunctionHook(delayLockExecuteAddr);
                }
                if (okExit) {
                    Wh_RemoveFunctionHook(delayLockExitAddr);
                }
                LogAlways(
                    L"[winlogon] Failed to hook WLGeneric_DelayLock state (exec=%d exit=%d)",
                    okExec ? 1 : 0, okExit ? 1 : 0);
            }
            g_delayLockStateHooked.store(bothHooked, std::memory_order_release);
        }

        if (getLockScreenDesktopAddr) {
            if (!Wh_SetFunctionHook(
                    getLockScreenDesktopAddr,
                    reinterpret_cast<void*>(GetLockScreenDesktop_Hook),
                    reinterpret_cast<void**>(&g_pGetLockScreenDesktopOriginal))) {
                LogAlways(
                    L"[winlogon] Failed to hook CSession::GetLockScreenDesktop");
            }
        }

        g_stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (!g_stopEvent) {
            return FALSE;
        }

        g_workerThread =
            CreateThread(nullptr, 0, WinlogonWorkerThread, nullptr, 0, nullptr);
        if (!g_workerThread) {
            CloseHandle(g_stopEvent);
            g_stopEvent = nullptr;
            return FALSE;
        }

        g_role = Role::Winlogon;
        LogInfo(
            L"[winlogon] Winlogon Tweaks v%s initialized (SoftLock=%d SlideToShutdown=%d)",
            WH_MOD_VERSION, g_softLockReady ? 1 : 0,
            g_slideToShutdownReady ? 1 : 0);
        return TRUE;
    }

    return FALSE;
}

void JoinWorkerThreadForUninit() {
    if (!g_workerThread) {
        return;
    }
    if (!g_hookDrain.WaitWorkerOrPin(g_workerThread, 5000, L"Worker thread")) {
        g_workerThreadTimedOut.store(true, std::memory_order_release);
        LogAlways(L"Worker thread did not exit in time; pinning");
    }
    CloseHandle(g_workerThread);
    g_workerThread = nullptr;
}

void DrainInFlightOperations(const wchar_t* phase,
                             int maxIterations,
                             bool pinOnTimeout) {
    for (int i = 0;
         i < maxIterations &&
         (g_winlogonHooksInFlight.load(std::memory_order_acquire) > 0 ||
          g_sendInputThreadsInFlight.load(std::memory_order_acquire) > 0 ||
          g_rotationThreadsInFlight.load(std::memory_order_acquire) > 0 ||
          g_dwmHooksInFlight.load(std::memory_order_acquire) > 0);
         ++i) {
        Sleep(10);
    }
    if (g_winlogonHooksInFlight.load(std::memory_order_acquire) > 0 ||
        g_sendInputThreadsInFlight.load(std::memory_order_acquire) > 0 ||
        g_rotationThreadsInFlight.load(std::memory_order_acquire) > 0 ||
        g_dwmHooksInFlight.load(std::memory_order_acquire) > 0) {
        g_inFlightDrainTimedOut.store(true, std::memory_order_release);
        if (pinOnTimeout) {
            g_hookDrain.PinCurrentModule(
                reinterpret_cast<const void*>(&DrainInFlightOperations));
            LogAlways(
                L"[winlogon] %s: work still in flight (hooks=%d sendInput=%d rotate=%d dwm=%d); pinning module",
                phase,
                g_winlogonHooksInFlight.load(std::memory_order_relaxed),
                g_sendInputThreadsInFlight.load(std::memory_order_relaxed),
                g_rotationThreadsInFlight.load(std::memory_order_relaxed),
                g_dwmHooksInFlight.load(std::memory_order_acquire));
        }
    }
}

void Wh_ModBeforeUninit() {
    g_hookDrain.BeginUnloading();
    if (g_stopEvent) {
        SetEvent(g_stopEvent);
    }

    if (g_role == Role::Winlogon) {
        StopPowerButtonTrace();
        HWND hwnd = g_controlHwnd.load(std::memory_order_acquire);
        if (hwnd) {
            PostMessageW(hwnd, WM_CLOSE, 0, 0);
        }
    }

    JoinWorkerThreadForUninit();
    g_unhooking.store(true, std::memory_order_release);
}

void Wh_ModUninit() {
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModUninit");
    g_hookDrain.BeginUnloading();
    if (g_stopEvent) {
        SetEvent(g_stopEvent);
    }

    if (g_role == Role::Winlogon) {
        StopPowerButtonTrace();
        HWND hwnd = g_controlHwnd.load(std::memory_order_acquire);
        if (hwnd) {
            PostMessageW(hwnd, WM_CLOSE, 0, 0);
        }
    }

    JoinWorkerThreadForUninit();
    g_unhooking.store(true, std::memory_order_release);
    DrainInFlightOperations(L"Wh_ModUninit", 100, true);

    if (!g_workerThreadTimedOut.load(std::memory_order_acquire) &&
        !g_inFlightDrainTimedOut.load(std::memory_order_acquire) &&
        g_stopEvent) {
        CloseHandle(g_stopEvent);
        g_stopEvent = nullptr;
    }

    g_softLockReady = false;
    g_slideToShutdownReady = false;
    g_role = Role::None;
}

void Wh_ModSettingsChanged() {
    LoadFileLoggerSettings();
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModSettingsChanged: reloaded file logger settings");
    if (g_hookDrain.IsUnloading()) {
        return;
    }
    LoadCommonSettings();
    if (g_hookDrain.IsUnloading()) {
        return;
    }
    if (g_role == Role::Winlogon) {
        HWND hwnd = g_controlHwnd.load(std::memory_order_acquire);
        if (hwnd) {
            PostMessageW(hwnd, kMsgReloadSettings, 0, 0);
        }
    }
}
