// ==WindhawkMod==
// @id              touchpad-enhancements
// @name            Touchpad Enhancements
// @description     Brings Windows 11 2026 Precision Touchpad enhancements (single-finger edge scroll, auto-scroll, scroll/zoom speed & acceleration, right-click zone sizing) plus 3-/4-finger touchscreen animations to older builds
// @version         0.5.2
// @author          Antonomasia
// @github          https://github.com/Antonomasia3rd
// @include         ctfmon.exe
// @include         explorer.exe
// @architecture    x86-64
// @compilerOptions -luser32 -lhid -ladvapi32 -lwtsapi32
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# Touchpad Enhancements

Extends Precision Touchpad support on older Windows 11 builds by combining:

1. **3- and 4-finger touchscreen animations** — Bridges 3- and 4-finger
   Precision Touchpad swipes to synthetic touchscreen contacts (`PT_TOUCH`),
   triggering Windows 11's native follow-the-finger animations for switching
   apps, switching virtual desktops, Task View, and Show Desktop.
2. **Windows 11 2026 Touchpad Enhancements (opt-in)** — Recreates the 2026
   Precision Touchpad additions using native Windows pointer injection rather
   than synthetic mouse-wheel physics:
   - **Single-finger edge scrolling** (left or right edge strip).
   - **Automatic scrolling at edge** (and optional **pressure-triggered**
     auto-scroll on force-reporting touchpads).
   - **Two-finger scroll speed, accelerated scrolling, and zoom speed**
     (requires disabling native two-finger scroll/zoom in Windows Settings on
     pre-update builds so native and injected gestures do not double-fire).
   - **Resizable right-click zone** via the native `SPI_SETTOUCHPADPARAMETERS`
     (`TOUCHPAD_PARAMETERS_V1`) API, restored automatically on unload.

## How Native Injection Works

- **`ctfmon.exe` (`UIAccess=1` worker):** Reads Raw Input Precision Touchpad
  HID reports (`HID_USAGE_PAGE_DIGITIZER` / `HID_USAGE_DIGITIZER_TOUCH_PAD`)
  and injects native pointer frames so gestures work over elevated
  (Administrator) windows. `explorer.exe` acts as an automatic fallback worker.
- **Two-tier scroll/zoom backend:**
  - On Windows 11 24H2/25H2 (`26100.1+`), uses `CreateSyntheticPointerDevice2`
    with `PT_TOUCHPAD` and `SDCO_PHYSICAL_SIZE | SDCO_TOUCHPAD_GESTURE_ONLY`
    so Windows' own Precision Touchpad engine and DirectManipulation handle
    scrolling, inertia, and pinch-to-zoom natively.
  - On older builds (`22621.x` and earlier) without `CreateSyntheticPointerDevice2`,
    automatically falls back to `PT_TOUCH` anchored at the cursor position so
    DirectManipulation still provides native inertia and smooth pinch-to-zoom.
- **`explorer.exe` (`twinui.dll` suppressor):** Hooks
  `TouchpadSettingsManager::GetGestureTarget` in `twinui.dll` to suppress
  built-in 3- and 4-finger swipes while leaving taps untouched.

## Requirements

- A **Precision Touchpad**.
- For 3- and 4-finger touchscreen animations:
  `HKCU\Control Panel\Desktop\TouchGestureSetting` (`REG_DWORD`) must be `1`
  (or turn on the opt-in **Auto-enable TouchGestureSetting** option).
- Do not run simultaneously with `touchpad-touch-gestures`.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- enableThreeFinger: true
  $name: Enable 3-finger touchscreen animations
  $description: Bridge 3-finger Precision Touchpad touches/swipes to native 3-finger touchscreen animations (app switching, Task View, show desktop).
- enableFourFinger: true
  $name: Enable 4-finger touchscreen animations
  $description: Bridge 4-finger Precision Touchpad touches/swipes to native 4-finger touchscreen animations (virtual desktop switching, Task View, show desktop).
- suppressNativeSwipes: true
  $name: Suppress built-in Windows touchpad swipes
  $description: Hooks twinui.dll in explorer.exe to block Windows' default 3- and 4-finger touchpad swipe actions automatically (leaves taps untouched) so you don't need to set Swipes to Nothing in Settings.
- triggerMode: drag
  $name: 3-/4-finger activation trigger
  $description: Drag waits for finger movement past the deadzone so quick 3- and 4-finger taps remain untouched. Immediate (non-native) triggers as soon as 3 or 4 fingers touch the touchpad and overrides multi-finger taps.
  $options:
  - drag: On swipe/drag only (preserve quick taps)
  - immediate: Immediate on touch (non-native; overrides multi-finger taps)
- sensitivity: 100
  $name: 3-/4-finger swipe sensitivity (%)
  $description: Controls how far synthetic touch contacts travel across the screen relative to touchpad width (25 to 400).
- verticalSensitivity: 100
  $name: 3-/4-finger vertical sensitivity multiplier (%, opt-in)
  $description: Multiplier for vertical swipe travel relative to horizontal sensitivity (50 to 400; default 100 = 1:1 native aspect ratio).
- swipeDeadzoneTenthsPct: 12
  $name: 3-/4-finger swipe deadzone (0.1% of touchpad width)
  $description: Used in Drag mode only. Minimum finger travel before injecting touch contacts (0 to 100; default 12 = 1.2%).
- fourFingerSettleMs: 24
  $name: 4-finger landing coalesce window (ms)
  $description: When both 3- and 4-finger gestures are enabled, briefly waits for a 4th finger before committing a 3-finger touch (0 to 80 ms).
- invertHorizontal: false
  $name: Invert 3-/4-finger horizontal swipe direction
  $description: Reverses left/right 3- and 4-finger swipe direction.
- invertVertical: false
  $name: Invert 3-/4-finger vertical swipe direction
  $description: Reverses up/down 3- and 4-finger swipe direction.
- palmRejection: false
  $name: Filter low-confidence HID contacts (non-native, opt-in)
  $description: Not Windows behaviour. Ignores touchpad contacts flagged as low-confidence/palm by the driver (HID Confidence usage 0x47).
- disableInFullscreen: false
  $name: Disable over fullscreen apps and games (non-native, opt-in)
  $description: Not Windows behaviour. Skips synthetic gesture injection while a fullscreen D3D app, game, or presentation is active.
- injectionBackend: synthetic
  $name: 3-/4-finger touch injection backend
  $description: Synthetic uses CreateSyntheticPointerDevice (cleanly destroyed on unload, with automatic fallback to legacy). Legacy uses InitializeTouchInjection + InjectTouchInput.
  $options:
  - synthetic: Synthetic pointer device (recommended)
  - legacy: Legacy touch injection (InjectTouchInput)
- autoEnableTouchGestures: false
  $name: Auto-enable TouchGestureSetting (non-native, opt-in)
  $description: Not Windows behaviour. If enabled, sets HKCU\Control Panel\Desktop\TouchGestureSetting = 1 on startup so Windows 11 enables 3- and 4-finger touch animations even on laptops without a physical touchscreen.
- scrollZoomBackend: auto
  $name: Scroll & zoom injection backend
  $description: Auto uses native PT_TOUCHPAD via CreateSyntheticPointerDevice2 when supported by the OS, and falls back to high-resolution precision wheel input (never steals window focus or stutters at monitor edges).
  $options:
  - auto: Auto (PT_TOUCHPAD when available, high-res wheel fallback)
  - touchpad: Native PT_TOUCHPAD only (requires CreateSyntheticPointerDevice2)
  - wheel: High-resolution precision wheel (no focus steal, no edge stutter)
  - touch: PT_TOUCH at cursor (focuses window under cursor; touch inertia)
- singleFingerScroll:
  - mode: off
    $name: Single-finger scrolling side
    $description: Scroll vertically with a single finger starting from the left or right edge of the touchpad.
    $options:
    - off: Off
    - right: Right edge
    - left: Left edge
  - edgeWidthPct: 15
    $name: Edge strip width (% of touchpad width)
    $description: Width of the active left/right single-finger scrolling strip (5 to 35; default 15).
  - speedPct: 100
    $name: Single-finger scroll speed (%)
    $description: Baseline scroll speed multiplier for single-finger edge scrolling (25 to 400; default 100).
  - invertDirection: false
    $name: Invert single-finger scroll direction
    $description: Reverses vertical direction for single-finger edge scrolling.
  $name: Single-finger edge scrolling (2026 Touchpad Enhancements)
- autoScroll:
  - enableEdge: false
    $name: Automatic scrolling at edge
    $description: Keeps scrolling continuously without lifting your fingers when two fingers reach the top or bottom edge of the touchpad.
  - edgeMarginPct: 12
    $name: Edge activation margin (% of touchpad height)
    $description: Distance from the top or bottom touchpad border that activates automatic edge scrolling (5 to 25; default 12).
  - enablePressure: false
    $name: Automatic scrolling with pressure (requires force-reporting hardware)
    $description: Keeps scrolling when two fingers stay still and press harder (requires a touchpad that reports HID Tip Pressure 0x30).
  - pressureThresholdPct: 65
    $name: Pressure activation threshold (%)
    $description: Percentage of the touchpad's HID Tip Pressure range required to trigger pressure auto-scroll (20 to 95; default 65).
  - speedMode: sync
    $name: Automatic scrolling speed mode
    $description: Sync follows your active scroll speed setting; Custom uses the percentage below.
    $options:
    - sync: Sync with scroll speed
    - custom: Custom speed below
  - speedPct: 100
    $name: Custom automatic scrolling speed (%)
    $description: Used when speed mode is Custom (25 to 400; default 100; baseline matches continuous drag-scroll speed).
  $name: Automatic scrolling (2026 Touchpad Enhancements)
- twoFingerEnhancements:
  - enableCustomScroll: false
    $name: Enable custom two-finger scroll speed & acceleration
    $description: Re-routes two-finger scrolling through the mod's native pointer injector to apply custom speed and accelerated scrolling on older builds. Turn OFF "Drag two fingers to scroll" in Windows Touchpad Settings to avoid double-scrolling.
  - scrollSpeedPct: 100
    $name: Scroll speed (%)
    $description: Baseline two-finger scroll speed multiplier (25 to 400; default 100).
  - enableAcceleratedScrolling: false
    $name: Accelerated scrolling
    $description: Repeatedly scrolling in the same direction increases speed for traversing long documents (emulates BoostedPanningEnabled).
  - acceleratedMaxBoostPct: 250
    $name: Maximum acceleration boost (%)
    $description: Upper speed multiplier reached during rapid consecutive scroll swipes (125 to 400; default 250).
  - enableCustomZoom: false
    $name: Enable custom pinch-to-zoom speed
    $description: Re-routes two-finger pinch-to-zoom through the mod's native pointer injector to apply custom zoom speed. Turn OFF "Pinch to zoom" in Windows Touchpad Settings to avoid double-zooming.
  - zoomSpeedPct: 100
    $name: Zoom speed (%)
    $description: Baseline pinch-to-zoom speed multiplier (25 to 400; default 100).
  $name: Two-finger scroll & zoom speed (2026 Touchpad Enhancements)
- rightClickZone:
  - preset: unchanged
    $name: Right-click zone size (native API)
    $description: Applies Precision Touchpad right-click zone sizing via SystemParametersInfo(SPI_SETTOUCHPADPARAMETERS). Original values are restored automatically when unloaded or set to Unchanged.
    $options:
    - unchanged: Unchanged (do not modify)
    - default: Device default (0%)
    - small: Small (25% x 25%)
    - medium: Medium (40% x 33%)
    - large: Large (50% x 50%)
    - custom: Custom percentages below
  - customWidthPct: 40
    $name: Custom right-click zone width (%)
    $description: Used when preset is Custom (10 to 80; default 40).
  - customHeightPct: 33
    $name: Custom right-click zone height (%)
    $description: Used when preset is Custom (10 to 80; default 33).
  $name: Right-click zone size (2026 Touchpad Enhancements)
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

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif

// @include-dep "dependencies/WindhawkCommon/wh_hook_drain.h"
// @include-dep "dependencies/WindhawkCommon/wh_file_log.h"

static wh_common::FileLogger g_fileLogger;

static void LoadFileLoggerSettings() {
    wh_common::LoadWindhawkFileLoggerSettings(g_fileLogger);
}

#define ModLog(...)                                                              \
    do {                                                                         \
        Wh_Log(__VA_ARGS__);                                                     \
        if (g_fileLogger.IsEnabled()) {                                          \
            g_fileLogger.Logf(__LINE__, __func__, __VA_ARGS__);                  \
        }                                                                        \
    } while (0)

#include <hidusage.h>
#include <hidpi.h>
#include <wtsapi32.h>
#include <windhawk_utils.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cwchar>
#include <cwctype>
#include <map>
#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {

// ---------------------------------------------------------------------------
// Constants & Cross-Process Coordination
// ---------------------------------------------------------------------------

constexpr UINT WM_APP_SETTINGS = WM_APP + 1;
constexpr UINT WM_APP_AFTER_INIT = WM_APP + 2;

constexpr UINT_PTR kTimerKeepAlive = 1;
constexpr UINT_PTR kTimerSettle = 2;
constexpr UINT_PTR kTimerExplorerSync = 3;
constexpr UINT_PTR kTimerAutoScroll = 4;

constexpr UINT kKeepAliveMs = 16;
constexpr UINT kAutoScrollTickMs = 8;
constexpr UINT kExplorerSyncMs = 1500;

constexpr PCWSTR kCtfmonActiveEventName =
    L"Local\\WindhawkTouchpadEnhancementsCtfmonActive";

constexpr USAGE kPageGeneric = 0x01;
constexpr USAGE kUsageX = 0x30;
constexpr USAGE kUsageY = 0x31;
constexpr USAGE kPageDigitizer = 0x0D;
constexpr USAGE kUsageTouchPad = 0x05;
constexpr USAGE kUsageTipPressure = 0x30;
constexpr USAGE kUsageTipSwitch = 0x42;
constexpr USAGE kUsageConfidence = 0x47;
constexpr USAGE kUsageContactId = 0x51;
constexpr USAGE kUsageContactCount = 0x54;

constexpr UINT32 kMaxInjectedContacts = 4;
constexpr float kBaseScreenSpanFraction = 0.65f;
constexpr float kFallbackAspectRatioYOverX = 0.62f;
constexpr int kEdgeSafetyMarginPx = 32;

// Synthetic PT_TOUCHPAD virtual dimensions in himetric (1/100th of a mm).
constexpr ULONG kDefaultSynthPadWidthHimetric = 10000;  // 100 mm
constexpr ULONG kDefaultSynthPadHeightHimetric = 6500;  // 65 mm
constexpr LONG kSynthPadEdgeMarginHimetric = 400;       // 4 mm

// ABI-compatible definitions for CreateSyntheticPointerDevice,
// CreateSyntheticPointerDevice2 (Windows 11 24H2 / 26100.1+ user32.dll),
// and TOUCHPAD_PARAMETERS_V1 (SPI_GET/SETTOUCHPADPARAMETERS).
DECLARE_HANDLE(HSYNTHETICPOINTERDEVICE_LOCAL);

constexpr POINTER_INPUT_TYPE kPtTouchpad = static_cast<POINTER_INPUT_TYPE>(5);
constexpr DWORD kPointerFeedbackNone = 3;

[[maybe_unused]] constexpr DWORD kSdcoNone = 0x0;
constexpr DWORD kSdcoPhysicalSize = 0x1;
constexpr DWORD kSdcoTouchpadGestureOnly = 0x2;

constexpr UINT kSpiGetTouchpadParameters = 0x00AE;
constexpr UINT kSpiSetTouchpadParameters = 0x00AF;
constexpr UINT kTouchpadParametersVersion1 = 1;

struct SyntheticDeviceCreationParamsLocal {
    POINTER_INPUT_TYPE pointerType;
    ULONG maxCount;
    DWORD feedbackMode;
    HMONITOR hMonitor;
    ULONG deviceWidth;
    ULONG deviceHeight;
    DWORD options;
};

struct SyntheticPointerTypeInfo {
    POINTER_INPUT_TYPE type;
    union {
        POINTER_TOUCH_INFO touchInfo;
        POINTER_PEN_INFO penInfo;
    };
};

struct TouchpadParametersV1Local {
    UINT versionNumber;
    UINT maxSupportedContacts;
    UINT legacyTouchpadFeatures;
    BOOL touchpadPresent : 1;
    BOOL legacyTouchpadPresent : 1;
    BOOL externalMousePresent : 1;
    BOOL touchpadEnabled : 1;
    BOOL touchpadActive : 1;
    BOOL feedbackSupported : 1;
    BOOL clickForceSupported : 1;
    BOOL reserved1 : 25;
    BOOL allowActiveWhenMousePresent : 1;
    BOOL feedbackEnabled : 1;
    BOOL tapEnabled : 1;
    BOOL tapAndDragEnabled : 1;
    BOOL twoFingerTapEnabled : 1;
    BOOL rightClickZoneEnabled : 1;
    BOOL mouseAccelSettingHonored : 1;
    BOOL panEnabled : 1;
    BOOL zoomEnabled : 1;
    BOOL scrollDirectionReversed : 1;
    BOOL reserved2 : 22;
    UINT sensitivityLevel;
    UINT cursorSpeed;
    UINT feedbackIntensity;
    UINT clickForceSensitivity;
    UINT rightClickZoneWidth;
    UINT rightClickZoneHeight;
};

using PfnCreateSyntheticPointerDevice = HSYNTHETICPOINTERDEVICE_LOCAL(WINAPI*)(
    POINTER_INPUT_TYPE pointerType,
    ULONG maxCount,
    DWORD mode);
using PfnCreateSyntheticPointerDevice2 = HSYNTHETICPOINTERDEVICE_LOCAL(WINAPI*)(
    SyntheticDeviceCreationParamsLocal* pParams);
using PfnInjectSyntheticPointerInput = BOOL(WINAPI*)(
    HSYNTHETICPOINTERDEVICE_LOCAL device,
    const SyntheticPointerTypeInfo* pointerInfo,
    UINT32 count);
using PfnDestroySyntheticPointerDevice = VOID(WINAPI*)(
    HSYNTHETICPOINTERDEVICE_LOCAL device);

struct SyntheticPointerApi {
    PfnCreateSyntheticPointerDevice create = nullptr;
    PfnCreateSyntheticPointerDevice2 create2 = nullptr;
    PfnInjectSyntheticPointerInput inject = nullptr;
    PfnDestroySyntheticPointerDevice destroy = nullptr;
    bool loaded = false;

    bool EnsureLoaded() {
        if (!loaded) {
            loaded = true;
            HMODULE user32 = GetModuleHandleW(L"user32.dll");
            if (user32) {
                create = reinterpret_cast<PfnCreateSyntheticPointerDevice>(
                    reinterpret_cast<void*>(
                        GetProcAddress(user32, "CreateSyntheticPointerDevice")));
                create2 = reinterpret_cast<PfnCreateSyntheticPointerDevice2>(
                    reinterpret_cast<void*>(
                        GetProcAddress(user32, "CreateSyntheticPointerDevice2")));
                inject = reinterpret_cast<PfnInjectSyntheticPointerInput>(
                    reinterpret_cast<void*>(
                        GetProcAddress(user32, "InjectSyntheticPointerInput")));
                destroy = reinterpret_cast<PfnDestroySyntheticPointerDevice>(
                    reinterpret_cast<void*>(
                        GetProcAddress(user32, "DestroySyntheticPointerDevice")));
            }
        }
        return create != nullptr && inject != nullptr && destroy != nullptr;
    }

    bool HasTouchpadDevice2() {
        EnsureLoaded();
        return create2 != nullptr && inject != nullptr && destroy != nullptr;
    }
};

// ---------------------------------------------------------------------------
// Settings & State
// ---------------------------------------------------------------------------

enum class ProcessRole {
    Unknown,
    Ctfmon,
    Explorer,
};

enum class InjectionBackend {
    Synthetic,
    Legacy,
};

enum class ScrollZoomBackendMode {
    Auto,
    TouchpadOnly,
    Wheel,
    TouchAtCursor,
};

enum class TriggerMode {
    Immediate,
    Swipe,
};

enum class SingleFingerMode {
    Off,
    Right,
    Left,
};

enum class RightClickZonePreset {
    Unchanged,
    Default,
    Small,
    Medium,
    Large,
    Custom,
};

struct ModSettings {
    // 3-/4-finger touchscreen gestures
    bool enableThreeFinger = true;
    bool enableFourFinger = true;
    bool suppressNativeSwipes = true;
    TriggerMode triggerMode = TriggerMode::Swipe;
    int sensitivity = 100;
    int verticalSensitivity = 100;
    int swipeDeadzoneTenthsPct = 12;
    int fourFingerSettleMs = 24;
    bool invertHorizontal = false;
    bool invertVertical = false;
    bool palmRejection = false;
    bool disableInFullscreen = false;
    InjectionBackend backend = InjectionBackend::Synthetic;
    bool autoEnableTouchGestures = false;

    // 2026 Touchpad Enhancements
    ScrollZoomBackendMode scrollZoomBackend = ScrollZoomBackendMode::Auto;

    SingleFingerMode singleFingerMode = SingleFingerMode::Off;
    int singleFingerEdgeWidthPct = 15;
    int singleFingerSpeedPct = 100;
    bool singleFingerInvert = false;

    bool enableEdgeAutoScroll = false;
    int autoScrollEdgeMarginPct = 12;
    bool enablePressureAutoScroll = false;
    int autoScrollPressureThresholdPct = 65;
    bool autoScrollSyncSpeed = true;
    int autoScrollSpeedPct = 100;

    bool enableCustomTwoFingerScroll = false;
    int scrollSpeedPct = 100;
    bool enableAcceleratedScrolling = false;
    int acceleratedMaxBoostPct = 250;
    bool enableCustomZoom = false;
    int zoomSpeedPct = 100;

    RightClickZonePreset rczPreset = RightClickZonePreset::Unchanged;
    int rczCustomWidthPct = 40;
    int rczCustomHeightPct = 33;
};

struct TouchpadDevice {
    HANDLE hDevice = nullptr;
    bool valid = false;
    ULONGLONG retryAfterTick = 0;
    bool hasContactCount = false;
    bool hasConfidence = false;
    bool hasPressure = false;
    USHORT contactCountCollection = 0;
    std::vector<BYTE> preparsed;
    std::vector<USHORT> fingerCollections;
    double minX = 0.0;
    double minY = 0.0;
    double rangeX = 0.0;
    double rangeY = 0.0;
    double physX = 0.0;
    double physY = 0.0;
    double minPressure = 0.0;
    double rangePressure = 0.0;
    bool signedX = false;
    bool signedY = false;
    USHORT bitSizeX = 0;
    USHORT bitSizeY = 0;
};

struct RawContact {
    ULONG id = 0;
    LONG x = 0;
    LONG y = 0;
    LONG pressure = 0;
    bool tip = false;
    bool confidence = true;
};

struct PendingGesture {
    bool active = false;
    UINT32 fingerCount = 0;
    ULONGLONG startTickMs = 0;
    double downCentroidX = 0.0;
    double downCentroidY = 0.0;
    double lastCentroidX = 0.0;
    double lastCentroidY = 0.0;
    HANDLE hDevice = nullptr;
    const TouchpadDevice* device = nullptr;
};

struct ActiveTouchGesture {
    bool active = false;
    UINT32 contactCount = 0;  // 3 or 4
    double startCentroidX = 0.0;
    double startCentroidY = 0.0;
    double rangeX = 1.0;
    double rangeY = 1.0;
    float aspectYOverX = kFallbackAspectRatioYOverX;
    float dpiScale = 1.0f;
    RECT monitorRect = {};
    int anchorX = 0;
    int anchorY = 0;
    std::array<POINT, kMaxInjectedContacts> baseOffsets = {};
    std::array<POINTER_TOUCH_INFO, kMaxInjectedContacts> lastContacts = {};
};

enum class ScrollZoomKind {
    None,
    SingleFingerEdge,
    TwoFingerPan,
    TwoFingerZoom,
    AutoScroll,
};

struct ActiveScrollZoom {
    ScrollZoomKind kind = ScrollZoomKind::None;
    bool usingTouchpadDevice = false;
    bool usingWheelFallback = false;
    bool wheelScrollReversed = false;
    bool hasSentDown = false;
    double lastRawX = 0.0;
    double lastRawY = 0.0;
    double lastPinchDist = 0.0;
    double accumDx = 0.0;
    double accumDy = 0.0;
    double accumPinch = 0.0;
    double boostMultiplier = 1.0;
    int autoScrollDirY = 0;  // -1 up, +1 down
    RECT monitorRect = {};
    int cursorAnchorX = 0;
    int cursorAnchorY = 0;
    LONG synthCenterX = 0;
    LONG synthCenterY = 0;
    LONG synthSpan = 1200;
    std::array<POINTER_TOUCH_INFO, 2> lastContacts = {};
};

struct SingleFingerPendingState {
    bool active = false;
    double downX = 0.0;
    double downY = 0.0;
    HANDLE hDevice = nullptr;
};

struct TwoFingerTrackState {
    bool active = false;
    bool hasMovedForScroll = false;
    double downCx = 0.0;
    double downCy = 0.0;
    double downDist = 0.0;
    double lastCx = 0.0;
    double lastCy = 0.0;
    double lastDist = 0.0;
    int lastScrollDirY = 0;
    ULONGLONG lastMoveTickMs = 0;
    ULONGLONG stillStartTickMs = 0;
    HANDLE hDevice = nullptr;
};

struct RepeatScrollBoostState {
    ULONGLONG lastEndTickMs = 0;
    int lastDirY = 0;
    int streak = 0;
};

struct RightClickZoneSnapshot {
    bool captured = false;
    bool modified = false;
    UINT originalWidth = 0;
    UINT originalHeight = 0;
};

ProcessRole g_role = ProcessRole::Unknown;

// Atomic mirrors for the twinui.dll hook and WH_MOUSE_LL cursor suppressor.
std::atomic<bool> g_hookEnableThreeFinger{true};
std::atomic<bool> g_hookEnableFourFinger{true};
std::atomic<bool> g_hookSuppressNativeSwipes{true};
std::atomic<bool> g_explorerHasRawListener{false};
std::atomic<bool> g_suppressMouseMove{false};
std::atomic<bool> g_shuttingDown{false};
std::atomic<bool> g_afterInitDone{false};

// Dedicated worker thread state.
ModSettings g_settings;
SyntheticPointerApi g_synthApi;
HSYNTHETICPOINTERDEVICE_LOCAL g_synthDevice = nullptr;          // PT_TOUCH (3-/4-finger & fallback)
HSYNTHETICPOINTERDEVICE_LOCAL g_synthTouchpadDevice = nullptr;  // PT_TOUCHPAD (24H2+ scroll/zoom)
ULONG g_synthPadWidth = kDefaultSynthPadWidthHimetric;
ULONG g_synthPadHeight = kDefaultSynthPadHeightHimetric;
ULONG g_synthPadCreatedWidth = 0;
ULONG g_synthPadCreatedHeight = 0;
bool g_touchpadDevice2Failed = false;
bool g_legacyTouchInitialized = false;
bool g_usingLegacyFallback = false;

HHOOK g_mouseHook = nullptr;
std::mutex g_mouseHookMtx;
HANDLE g_mouseHookThread = nullptr;
std::atomic<DWORD> g_mouseHookThreadId{0};
HANDLE g_mouseHookReadyEvent = nullptr;
std::atomic<bool> g_mouseHookThreadTimedOut{false};

HANDLE g_readyEvent = nullptr;
std::atomic<bool> g_msgWindowReady{false};
HANDLE g_thread = nullptr;
std::atomic<DWORD> g_threadId{0};
wh_common::HookDrainState g_hookDrain;
std::atomic<bool> g_threadTimedOut{false};
HWND g_msgWindow = nullptr;
std::atomic<HWND> g_msgWindowAtomic{nullptr};
HANDLE g_ctfmonActiveEvent = nullptr;
bool g_wtsRegistered = false;
bool g_rawInputRegistered = false;

struct PendingHidFrame {
    std::vector<RawContact> contacts;
    ULONG expected = 0;
    ULONGLONG lastReportTickMs = 0;
};

std::map<HANDLE, TouchpadDevice> g_devices;
std::unordered_map<HANDLE, PendingHidFrame> g_pendingFrames;

PendingGesture g_pending;
ActiveTouchGesture g_gesture;
bool g_waitForAllReleased = false;

SingleFingerPendingState g_sfPending;
TwoFingerTrackState g_tfTrack;
ActiveScrollZoom g_scrollZoom;
RepeatScrollBoostState g_repeatBoost;
RightClickZoneSnapshot g_rczSnapshot;

// twinui.dll suppression hook state (explorer.exe only).
using PfnGetGestureTarget = HRESULT(__cdecl*)(void* pThis, int type, int direction, void** target);
PfnGetGestureTarget g_getGestureTargetOriginal = nullptr;
SRWLOCK g_twinuiHookLock = SRWLOCK_INIT;
bool g_twinuiHookQueued = false;
bool g_twinuiHookInstalled = false;
bool g_twinuiHookGaveUp = false;
int g_twinuiHookAttempts = 0;
std::atomic<LONG> g_activeHookApplies{0};
std::mutex g_twinuiThreadMtx;
HANDLE g_twinuiHookThread = nullptr;
HANDLE g_twinuiStopEvent = nullptr;
std::atomic<bool> g_twinuiThreadTimedOut{false};

using PfnQueryUserNotificationState = HRESULT(WINAPI*)(int* state);
using PfnGetDpiForMonitor = HRESULT(WINAPI*)(HMONITOR, int, UINT*, UINT*);
HMODULE g_shell32Mod = nullptr;
PfnQueryUserNotificationState g_pQueryUserNotificationState = nullptr;
bool g_shell32InitTried = false;
HMODULE g_shcoreMod = nullptr;
PfnGetDpiForMonitor g_pGetDpiForMonitor = nullptr;
bool g_shcoreInitTried = false;

// ---------------------------------------------------------------------------
// Process & Environment Helpers
// ---------------------------------------------------------------------------

int ClampInt(int value, int lo, int hi) {
    return (std::max)(lo, (std::min)(value, hi));
}

LONG ClampLong(LONG value, LONG lo, LONG hi) {
    return (std::max)(lo, (std::min)(value, hi));
}

int SettingInt(PCWSTR name, int lo, int hi) {
    return ClampInt(Wh_GetIntSetting(name), lo, hi);
}

ProcessRole DetectProcessRole() {
    WCHAR path[MAX_PATH] = {};
    const DWORD len = GetModuleFileNameW(nullptr, path, ARRAYSIZE(path));
    if (len == 0 || len >= ARRAYSIZE(path)) {
        return ProcessRole::Unknown;
    }
    const WCHAR* name = wcsrchr(path, L'\\');
    name = name ? (name + 1) : path;
    if (_wcsicmp(name, L"ctfmon.exe") == 0) {
        return ProcessRole::Ctfmon;
    }
    if (_wcsicmp(name, L"explorer.exe") == 0) {
        return ProcessRole::Explorer;
    }
    return ProcessRole::Unknown;
}

bool CurrentProcessHasUIAccess() {
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) {
        return false;
    }
    DWORD uiAccess = 0;
    DWORD returned = 0;
    const BOOL ok = GetTokenInformation(
        token, TokenUIAccess, &uiAccess, sizeof(uiAccess), &returned);
    CloseHandle(token);
    return ok && uiAccess != 0;
}

bool IsCtfmonWorkerActive() {
    HANDLE ev = OpenEventW(SYNCHRONIZE, FALSE, kCtfmonActiveEventName);
    if (!ev) {
        return false;
    }
    const bool signaled = (WaitForSingleObject(ev, 0) == WAIT_OBJECT_0);
    CloseHandle(ev);
    return signaled;
}

bool IsFullscreenOrBusyActive() {
    if (!g_shell32InitTried) {
        g_shell32InitTried = true;
        g_shell32Mod = LoadLibraryExW(
            L"shell32.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (g_shell32Mod) {
            g_pQueryUserNotificationState =
                reinterpret_cast<PfnQueryUserNotificationState>(
                    reinterpret_cast<void*>(
                        GetProcAddress(g_shell32Mod, "SHQueryUserNotificationState")));
        }
    }

    if (!g_pQueryUserNotificationState) {
        return false;
    }
    int state = 0;
    if (FAILED(g_pQueryUserNotificationState(&state))) {
        return false;
    }
    // QUNS_BUSY (2), QUNS_RUNNING_D3D_FULL_SCREEN (3), QUNS_PRESENTATION_MODE (4)
    return state == 2 || state == 3 || state == 4;
}

int ShellWindowOwner() {
    HWND shell = GetShellWindow();
    if (!shell) {
        return 0;
    }
    DWORD pid = 0;
    GetWindowThreadProcessId(shell, &pid);
    return pid == GetCurrentProcessId() ? 1 : -1;
}

bool IsSecondaryExplorerCommandLine() {
    std::wstring cmd = GetCommandLineW();
    for (auto& ch : cmd) {
        ch = static_cast<wchar_t>(towlower(ch));
    }
    return cmd.find(L"/factory") != std::wstring::npos ||
           cmd.find(L"-embedding") != std::wstring::npos ||
           cmd.find(L"/separate") != std::wstring::npos;
}

UINT GetMonitorDpiSafe(HMONITOR mon) {
    if (!g_shcoreInitTried) {
        g_shcoreInitTried = true;
        g_shcoreMod = LoadLibraryExW(
            L"shcore.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (g_shcoreMod) {
            g_pGetDpiForMonitor = reinterpret_cast<PfnGetDpiForMonitor>(
                reinterpret_cast<void*>(
                    GetProcAddress(g_shcoreMod, "GetDpiForMonitor")));
        }
    }
    UINT dx = 96;
    UINT dy = 96;
    if (!g_pGetDpiForMonitor || !mon ||
        FAILED(g_pGetDpiForMonitor(mon, 0, &dx, &dy)) || dx < 96) {
        return 96;
    }
    return dx;
}

double LogicalRange(const HIDP_VALUE_CAPS& caps) {
    const LONGLONG range =
        static_cast<LONGLONG>(caps.LogicalMax) - static_cast<LONGLONG>(caps.LogicalMin);
    return range > 0 ? static_cast<double>(range) : 0.0;
}

double PhysicalRange(const HIDP_VALUE_CAPS& caps) {
    const LONGLONG range =
        static_cast<LONGLONG>(caps.PhysicalMax) - static_cast<LONGLONG>(caps.PhysicalMin);
    return range > 0 ? static_cast<double>(range) : 0.0;
}

void CheckTouchGestureSetting() {
    HKEY key = nullptr;
    const LSTATUS openRes = RegOpenKeyExW(
        HKEY_CURRENT_USER,
        L"Control Panel\\Desktop",
        0,
        KEY_QUERY_VALUE | (g_settings.autoEnableTouchGestures ? KEY_SET_VALUE : 0),
        &key);
    if (openRes != ERROR_SUCCESS) {
        return;
    }

    DWORD value = 0;
    DWORD type = 0;
    DWORD size = sizeof(value);
    const LSTATUS queryRes = RegQueryValueExW(
        key, L"TouchGestureSetting", nullptr, &type,
        reinterpret_cast<BYTE*>(&value), &size);
    const bool enabled =
        (queryRes == ERROR_SUCCESS && type == REG_DWORD && value != 0);

    if (!enabled) {
        if (g_settings.autoEnableTouchGestures) {
            const DWORD one = 1;
            const LSTATUS setRes = RegSetValueExW(
                key, L"TouchGestureSetting", 0, REG_DWORD,
                reinterpret_cast<const BYTE*>(&one), sizeof(one));
            if (setRes == ERROR_SUCCESS) {
                ModLog(L"Enabled HKCU\\Control Panel\\Desktop\\TouchGestureSetting = 1 (opt-in).");
                DWORD_PTR result = 0;
                SendMessageTimeoutW(
                    HWND_BROADCAST, WM_SETTINGCHANGE, 0,
                    reinterpret_cast<LPARAM>(L"Control Panel\\Desktop"),
                    SMTO_ABORTIFHUNG, 1000, &result);
            } else {
                ModLog(L"Failed to set TouchGestureSetting = 1 (error=%ld).", setRes);
            }
        } else {
            ModLog(
                L"Note: HKCU\\Control Panel\\Desktop\\TouchGestureSetting is not 1. "
                L"Windows 11 3-/4-finger touchscreen animations require it to be 1.");
        }
    }
    RegCloseKey(key);
}

// ---------------------------------------------------------------------------
// Native Right-Click Zone Sizing (SPI_GET/SETTOUCHPADPARAMETERS)
// ---------------------------------------------------------------------------

void ApplyRightClickZoneSetting(bool restoringOnUnload) {
    if (g_role != ProcessRole::Explorer) {
        return;
    }

    if (!g_rczSnapshot.captured && Wh_GetIntValue(L"rczOrigSaved", 0) != 0) {
        g_rczSnapshot.captured = true;
        g_rczSnapshot.modified = true;
        g_rczSnapshot.originalWidth = static_cast<UINT>(Wh_GetIntValue(L"rczOrigWidth", 0));
        g_rczSnapshot.originalHeight = static_cast<UINT>(Wh_GetIntValue(L"rczOrigHeight", 0));
    }

    if (restoringOnUnload || g_settings.rczPreset == RightClickZonePreset::Unchanged) {
        if (g_rczSnapshot.captured && g_rczSnapshot.modified) {
            TouchpadParametersV1Local params = {};
            params.versionNumber = kTouchpadParametersVersion1;
            if (SystemParametersInfoW(
                    kSpiGetTouchpadParameters, sizeof(params), &params, 0)) {
                params.rightClickZoneWidth = g_rczSnapshot.originalWidth;
                params.rightClickZoneHeight = g_rczSnapshot.originalHeight;
                if (SystemParametersInfoW(
                        kSpiSetTouchpadParameters, sizeof(params), &params,
                        SPIF_UPDATEINIFILE | SPIF_SENDCHANGE)) {
                    ModLog(L"Restored right-click zone to original %u%% x %u%%.",
                           g_rczSnapshot.originalWidth,
                           g_rczSnapshot.originalHeight);
                    g_rczSnapshot.modified = false;
                    g_rczSnapshot.captured = false;
                    Wh_SetIntValue(L"rczOrigSaved", 0);
                }
            }
        }
        return;
    }

    UINT targetW = 0;
    UINT targetH = 0;
    switch (g_settings.rczPreset) {
        case RightClickZonePreset::Default:
            targetW = 0;
            targetH = 0;
            break;
        case RightClickZonePreset::Small:
            targetW = 25;
            targetH = 25;
            break;
        case RightClickZonePreset::Medium:
            targetW = 40;
            targetH = 33;
            break;
        case RightClickZonePreset::Large:
            targetW = 50;
            targetH = 50;
            break;
        case RightClickZonePreset::Custom:
            targetW = static_cast<UINT>(g_settings.rczCustomWidthPct);
            targetH = static_cast<UINT>(g_settings.rczCustomHeightPct);
            break;
        case RightClickZonePreset::Unchanged:
            return;
    }

    TouchpadParametersV1Local params = {};
    params.versionNumber = kTouchpadParametersVersion1;
    if (!SystemParametersInfoW(
            kSpiGetTouchpadParameters, sizeof(params), &params, 0)) {
        ModLog(L"SPI_GETTOUCHPADPARAMETERS unavailable on this OS build (error=%lu).",
               GetLastError());
        return;
    }

    if (!g_rczSnapshot.captured) {
        g_rczSnapshot.captured = true;
        g_rczSnapshot.originalWidth = params.rightClickZoneWidth;
        g_rczSnapshot.originalHeight = params.rightClickZoneHeight;
        Wh_SetIntValue(L"rczOrigWidth", static_cast<int>(g_rczSnapshot.originalWidth));
        Wh_SetIntValue(L"rczOrigHeight", static_cast<int>(g_rczSnapshot.originalHeight));
        Wh_SetIntValue(L"rczOrigSaved", 1);
    }

    if (params.rightClickZoneWidth == targetW &&
        params.rightClickZoneHeight == targetH) {
        return;
    }

    params.rightClickZoneWidth = targetW;
    params.rightClickZoneHeight = targetH;
    if (SystemParametersInfoW(
            kSpiSetTouchpadParameters, sizeof(params), &params,
            SPIF_UPDATEINIFILE | SPIF_SENDCHANGE)) {
        g_rczSnapshot.modified = true;
        ModLog(L"Applied native right-click zone %u%% x %u%% via SPI_SETTOUCHPADPARAMETERS.",
               targetW, targetH);
    } else {
        ModLog(L"SPI_SETTOUCHPADPARAMETERS failed (error=%lu).", GetLastError());
    }
}

// ---------------------------------------------------------------------------
// Lightweight WH_MOUSE_LL Suppressor (Dedicated Zero-Blocking Thread)
// ---------------------------------------------------------------------------

LRESULT CALLBACK LowLevelMouseProc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode == HC_ACTION &&
        wParam == WM_MOUSEMOVE &&
        g_suppressMouseMove.load(std::memory_order_acquire) &&
        !g_shuttingDown.load(std::memory_order_acquire)) {
        const auto* info = reinterpret_cast<const MSLLHOOKSTRUCT*>(lParam);
        // Only swallow real hardware pointer moves (never injected ones).
        if (info && (info->flags & LLMHF_INJECTED) == 0) {
            return 1;
        }
    }
    return CallNextHookEx(g_mouseHook, nCode, wParam, lParam);
}

DWORD WINAPI MouseHookThreadProc(LPVOID) {
    MSG msg{};
    PeekMessageW(&msg, nullptr, WM_USER, WM_USER, PM_NOREMOVE);

    HHOOK hook = SetWindowsHookExW(WH_MOUSE_LL, LowLevelMouseProc, nullptr, 0);
    g_mouseHook = hook;
    if (g_mouseHookReadyEvent) {
        SetEvent(g_mouseHookReadyEvent);
    }
    if (!hook) {
        ModLog(L"SetWindowsHookExW(WH_MOUSE_LL) failed (error=%lu).", GetLastError());
        return 0;
    }
    ModLog(L"Installed WH_MOUSE_LL cursor suppressor on dedicated message thread.");

    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    g_suppressMouseMove.store(false, std::memory_order_release);
    UnhookWindowsHookEx(hook);
    g_mouseHook = nullptr;
    ModLog(L"Removed WH_MOUSE_LL cursor suppressor.");
    return 0;
}

void StartMouseHookThread() {
    std::lock_guard<std::mutex> lk(g_mouseHookMtx);
    if (g_mouseHookThread || g_shuttingDown.load(std::memory_order_acquire)) {
        return;
    }
    if (!g_mouseHookReadyEvent) {
        g_mouseHookReadyEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    } else {
        ResetEvent(g_mouseHookReadyEvent);
    }
    DWORD tid = 0;
    g_mouseHookThread = CreateThread(nullptr, 0, MouseHookThreadProc, nullptr, 0, &tid);
    if (!g_mouseHookThread) {
        ModLog(L"CreateThread(MouseHook) failed (error=%lu).", GetLastError());
        return;
    }
    g_mouseHookThreadId.store(tid, std::memory_order_release);
    if (g_mouseHookReadyEvent) {
        HANDLE waits[2] = {g_mouseHookReadyEvent, g_mouseHookThread};
        WaitForMultipleObjects(2, waits, FALSE, 1000);
    }
}

void StopMouseHookThread() {
    HANDLE threadToJoin = nullptr;
    DWORD tid = 0;
    {
        std::lock_guard<std::mutex> lk(g_mouseHookMtx);
        g_suppressMouseMove.store(false, std::memory_order_release);
        threadToJoin = g_mouseHookThread;
        g_mouseHookThread = nullptr;
        tid = g_mouseHookThreadId.exchange(0, std::memory_order_acq_rel);
    }
    if (!threadToJoin) {
        return;
    }
    if (tid) {
        for (int attempt = 0; attempt < 20; ++attempt) {
            if (PostThreadMessageW(tid, WM_QUIT, 0, 0)) {
                break;
            }
            if (GetLastError() != ERROR_INVALID_THREAD_ID) {
                break;
            }
            if (WaitForSingleObject(threadToJoin, 10) == WAIT_OBJECT_0) {
                break;
            }
        }
    }
    if (!g_hookDrain.WaitWorkerOrPin(
            threadToJoin, 2000, L"MouseHook thread",
            reinterpret_cast<const void*>(&StopMouseHookThread))) {
        g_mouseHookThreadTimedOut.store(true, std::memory_order_release);
    }
    CloseHandle(threadToJoin);
}

void UpdateMouseHookState() {
    const bool needHook =
        !g_shuttingDown.load(std::memory_order_acquire) &&
        g_rawInputRegistered &&
        g_settings.singleFingerMode != SingleFingerMode::Off;
    if (needHook) {
        StartMouseHookThread();
    } else {
        StopMouseHookThread();
    }
}

// ---------------------------------------------------------------------------
// Native Windows Precision Touchpad Swipe Suppression (explorer.exe / twinui.dll)
// ---------------------------------------------------------------------------

HRESULT __cdecl GetGestureTarget_Hook(
    void* pThis,
    int type,
    int direction,
    void** target) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    if (g_shuttingDown.load(std::memory_order_acquire)) {
        return g_getGestureTargetOriginal(pThis, type, direction, target);
    }
    if (!g_shuttingDown.load(std::memory_order_acquire) &&
        g_hookSuppressNativeSwipes.load(std::memory_order_acquire) &&
        target != nullptr &&
        direction >= 1 && direction <= 4) {
        const bool suppressThree =
            (type == 1 && g_hookEnableThreeFinger.load(std::memory_order_acquire));
        const bool suppressFour =
            (type == 2 && g_hookEnableFourFinger.load(std::memory_order_acquire));

        if (suppressThree || suppressFour) {
            const bool workerReady =
                g_explorerHasRawListener.load(std::memory_order_acquire) ||
                IsCtfmonWorkerActive();
            if (workerReady) {
                *target = nullptr;
                return S_OK;
            }
        }
    }

    return g_getGestureTargetOriginal(pThis, type, direction, target);
}

void TryInstallTwinuiSuppressionHook() {
    if (g_shuttingDown.load(std::memory_order_acquire)) {
        return;
    }

    bool needLookup = false;
    AcquireSRWLockExclusive(&g_twinuiHookLock);
    if (g_twinuiHookInstalled || g_twinuiHookGaveUp ||
        g_shuttingDown.load(std::memory_order_acquire)) {
        ReleaseSRWLockExclusive(&g_twinuiHookLock);
        return;
    }
    needLookup = !g_twinuiHookQueued;
    ReleaseSRWLockExclusive(&g_twinuiHookLock);

    void* targetAddr = nullptr;
    bool lookupOk = false;
    if (needLookup) {
        HMODULE twinui = nullptr;
        if (!GetModuleHandleExW(
                GET_MODULE_HANDLE_EX_FLAG_PIN, L"twinui.dll", &twinui) ||
            !twinui) {
            return;
        }

        WindhawkUtils::SYMBOL_HOOK hooks[] = {
            {
                {LR"(public: virtual long __cdecl TouchpadSettingsManager::GetGestureTarget(enum TOUCHPAD_GESTURE_TYPE,enum TOUCHPAD_GESTURE_DIRECTION,struct ITouchpadGesture * *))"},
                &targetAddr,
                nullptr,
                true,
            },
        };

        lookupOk = WindhawkUtils::HookSymbols(twinui, hooks, ARRAYSIZE(hooks));
    }

    AcquireSRWLockExclusive(&g_twinuiHookLock);
    if (g_twinuiHookInstalled || g_twinuiHookGaveUp ||
        g_shuttingDown.load(std::memory_order_acquire)) {
        ReleaseSRWLockExclusive(&g_twinuiHookLock);
        return;
    }

    if (!g_twinuiHookQueued) {
        if (lookupOk && !targetAddr) {
            g_twinuiHookGaveUp = true;
            ReleaseSRWLockExclusive(&g_twinuiHookLock);
            ModLog(L"TouchpadSettingsManager::GetGestureTarget not found in twinui.dll.");
            return;
        }
        if (!targetAddr) {
            ++g_twinuiHookAttempts;
            const bool gaveUp = g_twinuiHookAttempts >= 20;
            if (gaveUp) {
                g_twinuiHookGaveUp = true;
            }
            ReleaseSRWLockExclusive(&g_twinuiHookLock);
            if (gaveUp) {
                ModLog(L"Failed to resolve twinui.dll symbols after retries.");
            }
            return;
        }

        if (!WindhawkUtils::SetFunctionHook(
                reinterpret_cast<PfnGetGestureTarget>(targetAddr),
                GetGestureTarget_Hook,
                &g_getGestureTargetOriginal)) {
            ++g_twinuiHookAttempts;
            const bool gaveUp = g_twinuiHookAttempts >= 20;
            if (gaveUp) {
                g_twinuiHookGaveUp = true;
            }
            ReleaseSRWLockExclusive(&g_twinuiHookLock);
            return;
        }
        g_twinuiHookQueued = true;
    }

    if (g_shuttingDown.load(std::memory_order_acquire)) {
        ReleaseSRWLockExclusive(&g_twinuiHookLock);
        return;
    }
    g_activeHookApplies.fetch_add(1, std::memory_order_acq_rel);
    ReleaseSRWLockExclusive(&g_twinuiHookLock);

    struct HookApplyGuard {
        ~HookApplyGuard() {
            g_activeHookApplies.fetch_sub(1, std::memory_order_acq_rel);
        }
    } hookApplyGuard;

    const bool applied =
        !g_shuttingDown.load(std::memory_order_acquire) &&
        Wh_ApplyHookOperations();

    AcquireSRWLockExclusive(&g_twinuiHookLock);
    if (applied) {
        g_twinuiHookInstalled = true;
        ReleaseSRWLockExclusive(&g_twinuiHookLock);
        ModLog(L"Hooked twinui.dll!TouchpadSettingsManager::GetGestureTarget.");
    } else {
        if (!g_shuttingDown.load(std::memory_order_acquire)) {
            ++g_twinuiHookAttempts;
            if (g_twinuiHookAttempts >= 20) {
                g_twinuiHookGaveUp = true;
            }
        }
        ReleaseSRWLockExclusive(&g_twinuiHookLock);
    }
}

DWORD WINAPI TwinuiHookThreadProc(LPVOID) {
    while (!g_shuttingDown.load(std::memory_order_acquire)) {
        if (!g_hookSuppressNativeSwipes.load(std::memory_order_acquire)) {
            break;
        }
        TryInstallTwinuiSuppressionHook();
        bool done = false;
        AcquireSRWLockShared(&g_twinuiHookLock);
        done = g_twinuiHookInstalled || g_twinuiHookGaveUp;
        ReleaseSRWLockShared(&g_twinuiHookLock);
        if (done) {
            break;
        }
        if (g_twinuiStopEvent &&
            WaitForSingleObject(g_twinuiStopEvent, kExplorerSyncMs) == WAIT_OBJECT_0) {
            break;
        }
    }
    return 0;
}

void StartTwinuiHookThreadIfNeeded() {
    if (g_role != ProcessRole::Explorer ||
        g_shuttingDown.load(std::memory_order_acquire) ||
        !g_settings.suppressNativeSwipes) {
        return;
    }
    {
        AcquireSRWLockShared(&g_twinuiHookLock);
        const bool done = g_twinuiHookInstalled || g_twinuiHookGaveUp;
        ReleaseSRWLockShared(&g_twinuiHookLock);
        if (done) {
            return;
        }
    }
    std::lock_guard<std::mutex> lk(g_twinuiThreadMtx);
    if (g_twinuiHookThread) {
        if (WaitForSingleObject(g_twinuiHookThread, 0) != WAIT_OBJECT_0) {
            return;
        }
        CloseHandle(g_twinuiHookThread);
        g_twinuiHookThread = nullptr;
    }
    if (!g_twinuiStopEvent) {
        g_twinuiStopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    }
    if (!g_twinuiStopEvent) {
        return;
    }
    ResetEvent(g_twinuiStopEvent);
    g_twinuiHookThread = CreateThread(nullptr, 0, TwinuiHookThreadProc, nullptr, 0, nullptr);
}

void SignalTwinuiHookThreadStop() {
    std::lock_guard<std::mutex> lk(g_twinuiThreadMtx);
    if (g_twinuiStopEvent) {
        SetEvent(g_twinuiStopEvent);
    }
}

void JoinTwinuiHookThreadBounded(DWORD timeoutMs) {
    HANDLE threadToJoin = nullptr;
    {
        std::lock_guard<std::mutex> lk(g_twinuiThreadMtx);
        if (g_twinuiStopEvent) {
            SetEvent(g_twinuiStopEvent);
        }
        threadToJoin = g_twinuiHookThread;
        g_twinuiHookThread = nullptr;
    }
    if (!threadToJoin) {
        return;
    }
    if (!g_hookDrain.WaitWorkerOrPin(
            threadToJoin, timeoutMs, L"TwinuiHook thread",
            reinterpret_cast<const void*>(&JoinTwinuiHookThreadBounded))) {
        g_twinuiThreadTimedOut.store(true, std::memory_order_release);
    }
    CloseHandle(threadToJoin);
}

// ---------------------------------------------------------------------------
// Synthetic Pointer Backends (PT_TOUCH + PT_TOUCHPAD via Device2)
// ---------------------------------------------------------------------------

void ShutdownTouchBackends() {
    if (g_synthTouchpadDevice && g_synthApi.destroy) {
        g_synthApi.destroy(g_synthTouchpadDevice);
        g_synthTouchpadDevice = nullptr;
    }
    g_synthPadCreatedWidth = 0;
    g_synthPadCreatedHeight = 0;
    if (g_synthDevice && g_synthApi.destroy) {
        g_synthApi.destroy(g_synthDevice);
        g_synthDevice = nullptr;
    }
    g_usingLegacyFallback = false;
    g_touchpadDevice2Failed = false;
}

bool EnsureTouchBackendReady() {
    if (g_settings.backend == InjectionBackend::Synthetic && !g_usingLegacyFallback) {
        if (g_synthDevice) {
            return true;
        }
        if (g_synthApi.EnsureLoaded()) {
            g_synthDevice = g_synthApi.create(
                PT_TOUCH, kMaxInjectedContacts, kPointerFeedbackNone);
            if (g_synthDevice) {
                ModLog(L"Created synthetic PT_TOUCH pointer device.");
                return true;
            }
            ModLog(
                L"CreateSyntheticPointerDevice(PT_TOUCH) failed (error=%lu); falling back to InjectTouchInput.",
                GetLastError());
        } else {
            ModLog(L"CreateSyntheticPointerDevice unavailable; falling back to InjectTouchInput.");
        }
        g_usingLegacyFallback = true;
    }

    if (!g_legacyTouchInitialized) {
        if (!InitializeTouchInjection(kMaxInjectedContacts, TOUCH_FEEDBACK_NONE)) {
            ModLog(L"InitializeTouchInjection failed (error=%lu).", GetLastError());
            return false;
        }
        g_legacyTouchInitialized = true;
        ModLog(L"Initialized legacy touch injection.");
    }
    return true;
}

bool EnsureTouchpadBackendReady() {
    if (g_settings.scrollZoomBackend == ScrollZoomBackendMode::TouchAtCursor ||
        g_settings.scrollZoomBackend == ScrollZoomBackendMode::Wheel) {
        return false;
    }
    if (g_synthTouchpadDevice) {
        if (g_synthPadCreatedWidth == g_synthPadWidth &&
            g_synthPadCreatedHeight == g_synthPadHeight) {
            return true;
        }
        if (g_synthApi.destroy) {
            g_synthApi.destroy(g_synthTouchpadDevice);
        }
        g_synthTouchpadDevice = nullptr;
        g_synthPadCreatedWidth = 0;
        g_synthPadCreatedHeight = 0;
    }
    if (g_touchpadDevice2Failed) {
        return false;
    }
    const wchar_t* fallbackLabel =
        (g_settings.scrollZoomBackend == ScrollZoomBackendMode::TouchpadOnly)
            ? L"none (PT_TOUCHPAD-only mode)"
            : L"high-res wheel";

    if (!g_synthApi.HasTouchpadDevice2()) {
        g_touchpadDevice2Failed = true;
        ModLog(L"CreateSyntheticPointerDevice2 unavailable on this build; fallback=%ls.",
               fallbackLabel);
        return false;
    }

    SyntheticDeviceCreationParamsLocal params = {};
    params.pointerType = kPtTouchpad;
    params.maxCount = 2;
    params.feedbackMode = kPointerFeedbackNone;
    params.hMonitor = nullptr;
    params.deviceWidth = g_synthPadWidth;
    params.deviceHeight = g_synthPadHeight;
    params.options = kSdcoPhysicalSize | kSdcoTouchpadGestureOnly;

    g_synthTouchpadDevice = g_synthApi.create2(&params);
    if (g_synthTouchpadDevice) {
        g_synthPadCreatedWidth = g_synthPadWidth;
        g_synthPadCreatedHeight = g_synthPadHeight;
        ModLog(L"Created native PT_TOUCHPAD synthetic device (%lux%lu himetric, gesture-only).",
               g_synthPadWidth, g_synthPadHeight);
        return true;
    }

    const DWORD lastErr = GetLastError();
    g_touchpadDevice2Failed = true;
    ModLog(L"CreateSyntheticPointerDevice2(PT_TOUCHPAD) failed (error=%lu%ls); fallback=%ls.",
           lastErr,
           lastErr == ERROR_NOT_SUPPORTED ? L", ERROR_NOT_SUPPORTED" : L"",
           fallbackLabel);
    return false;
}

bool InjectTouchFrame(const POINTER_TOUCH_INFO* contacts, UINT32 count) {
    if (!EnsureTouchBackendReady()) {
        return false;
    }

    if (g_settings.backend == InjectionBackend::Synthetic &&
        !g_usingLegacyFallback && g_synthDevice) {
        std::array<SyntheticPointerTypeInfo, kMaxInjectedContacts> items = {};
        for (UINT32 i = 0; i < count; ++i) {
            items[i].type = PT_TOUCH;
            items[i].touchInfo = contacts[i];
        }
        if (!g_synthApi.inject(g_synthDevice, items.data(), count)) {
            ModLog(L"InjectSyntheticPointerInput(PT_TOUCH) failed (error=%lu).", GetLastError());
            return false;
        }
        return true;
    }

    if (!InjectTouchInput(count, contacts)) {
        ModLog(L"InjectTouchInput failed (error=%lu).", GetLastError());
        return false;
    }
    return true;
}

bool InjectTouchpadFrame(const POINTER_TOUCH_INFO* contacts, UINT32 count) {
    if (!g_synthTouchpadDevice || !g_synthApi.inject) {
        return false;
    }
    std::array<SyntheticPointerTypeInfo, 2> items = {};
    for (UINT32 i = 0; i < count && i < 2; ++i) {
        items[i].type = kPtTouchpad;
        items[i].touchInfo = contacts[i];
        items[i].touchInfo.pointerInfo.pointerType = kPtTouchpad;
    }
    if (!g_synthApi.inject(g_synthTouchpadDevice, items.data(), count)) {
        ModLog(L"InjectSyntheticPointerInput(PT_TOUCHPAD) failed (error=%lu).", GetLastError());
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------
// Native Scroll & Zoom Gesture Lifecycle (PT_TOUCHPAD + PT_TOUCH Fallback)
// ---------------------------------------------------------------------------

void StopAutoScrollTimer() {
    if (g_msgWindow) {
        KillTimer(g_msgWindow, kTimerAutoScroll);
    }
}

void BuildTouchpadTwoFingerContacts(
    LONG cx,
    LONG cy,
    LONG halfSpanX,
    POINTER_FLAGS flags,
    std::array<POINTER_TOUCH_INFO, 2>& outContacts) {
    const LONG minX = kSynthPadEdgeMarginHimetric + halfSpanX;
    const LONG maxX = static_cast<LONG>(g_synthPadWidth) - kSynthPadEdgeMarginHimetric - halfSpanX;
    const LONG minY = kSynthPadEdgeMarginHimetric;
    const LONG maxY = static_cast<LONG>(g_synthPadHeight) - kSynthPadEdgeMarginHimetric;

    const LONG clampedX = (minX <= maxX) ? ClampLong(cx, minX, maxX) : static_cast<LONG>(g_synthPadWidth / 2);
    const LONG clampedY = (minY <= maxY) ? ClampLong(cy, minY, maxY) : static_cast<LONG>(g_synthPadHeight / 2);

    for (UINT32 i = 0; i < 2; ++i) {
        auto& c = outContacts[i];
        c = {};
        const LONG x = clampedX + (i == 0 ? -halfSpanX : halfSpanX);
        const LONG y = clampedY;
        c.pointerInfo.pointerType = kPtTouchpad;
        c.pointerInfo.pointerId = i;
        c.pointerInfo.pointerFlags = flags;
        // Per Microsoft Learn for SDCO_PHYSICAL_SIZE, coordinates go in ptHimetricLocation.
        c.pointerInfo.ptHimetricLocation.x = x;
        c.pointerInfo.ptHimetricLocation.y = y;
        c.touchFlags = TOUCH_FLAG_NONE;
        c.touchMask = TOUCH_MASK_CONTACTAREA | TOUCH_MASK_PRESSURE;
        c.rcContact = {x - 50, y - 50, x + 50, y + 50};
        c.pressure = 32000;
    }
}

void BuildTouchScrollContacts(
    int cx,
    int cy,
    int halfSpanX,
    UINT32 count,
    POINTER_FLAGS flags,
    std::array<POINTER_TOUCH_INFO, 2>& outContacts) {
    const int minX = g_scrollZoom.monitorRect.left + kEdgeSafetyMarginPx + halfSpanX;
    const int maxX = g_scrollZoom.monitorRect.right - kEdgeSafetyMarginPx - halfSpanX;
    const int minY = g_scrollZoom.monitorRect.top + kEdgeSafetyMarginPx;
    const int maxY = g_scrollZoom.monitorRect.bottom - kEdgeSafetyMarginPx;

    const int clampedX = (minX <= maxX) ? ClampInt(cx, minX, maxX) : cx;
    const int clampedY = (minY <= maxY) ? ClampInt(cy, minY, maxY) : cy;

    for (UINT32 i = 0; i < count && i < 2; ++i) {
        auto& c = outContacts[i];
        c = {};
        const int x = (count == 2) ? (clampedX + (i == 0 ? -halfSpanX : halfSpanX)) : clampedX;
        const int y = clampedY;
        c.pointerInfo.pointerType = PT_TOUCH;
        c.pointerInfo.pointerId = i;
        c.pointerInfo.pointerFlags = flags;
        c.pointerInfo.ptPixelLocation.x = x;
        c.pointerInfo.ptPixelLocation.y = y;
        c.touchFlags = TOUCH_FLAG_NONE;
        c.touchMask = TOUCH_MASK_CONTACTAREA | TOUCH_MASK_ORIENTATION | TOUCH_MASK_PRESSURE;
        c.rcContact = {x - 3, y - 3, x + 3, y + 3};
        c.orientation = 90;
        c.pressure = 32000;
    }
}

void SendHighResWheel(int deltaX, int deltaY) {
    INPUT inputs[2] = {};
    UINT count = 0;
    if (deltaY != 0) {
        inputs[count].type = INPUT_MOUSE;
        inputs[count].mi.dwFlags = MOUSEEVENTF_WHEEL;
        inputs[count].mi.mouseData = static_cast<DWORD>(deltaY);
        ++count;
    }
    if (deltaX != 0) {
        inputs[count].type = INPUT_MOUSE;
        inputs[count].mi.dwFlags = MOUSEEVENTF_HWHEEL;
        inputs[count].mi.mouseData = static_cast<DWORD>(deltaX);
        ++count;
    }
    if (count > 0) {
        SendInput(count, inputs, sizeof(INPUT));
    }
}

void SendCtrlWheelZoom(int deltaY) {
    if (deltaY == 0) {
        return;
    }
    const bool ctrlAlreadyDown = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
    if (ctrlAlreadyDown) {
        INPUT wheel = {};
        wheel.type = INPUT_MOUSE;
        wheel.mi.dwFlags = MOUSEEVENTF_WHEEL;
        wheel.mi.mouseData = static_cast<DWORD>(deltaY);
        SendInput(1, &wheel, sizeof(INPUT));
        return;
    }
    INPUT inputs[3] = {};
    inputs[0].type = INPUT_KEYBOARD;
    inputs[0].ki.wVk = VK_CONTROL;
    inputs[1].type = INPUT_MOUSE;
    inputs[1].mi.dwFlags = MOUSEEVENTF_WHEEL;
    inputs[1].mi.mouseData = static_cast<DWORD>(deltaY);
    inputs[2].type = INPUT_KEYBOARD;
    inputs[2].ki.wVk = VK_CONTROL;
    inputs[2].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(3, inputs, sizeof(INPUT));
}

void EndScrollZoomGesture(bool canceled) {
    StopAutoScrollTimer();
    g_suppressMouseMove.store(false, std::memory_order_release);

    if (g_scrollZoom.kind == ScrollZoomKind::None) {
        return;
    }

    if (g_scrollZoom.kind == ScrollZoomKind::TwoFingerPan &&
        g_settings.enableAcceleratedScrolling &&
        !canceled) {
        g_repeatBoost.lastEndTickMs = GetTickCount64();
    }

    if (g_scrollZoom.hasSentDown && !g_scrollZoom.usingWheelFallback) {
        const POINTER_FLAGS upFlags =
            POINTER_FLAG_UP | (canceled ? POINTER_FLAG_CANCELED : 0);
        if (g_scrollZoom.usingTouchpadDevice) {
            g_scrollZoom.lastContacts[0].pointerInfo.pointerFlags = upFlags;
            g_scrollZoom.lastContacts[1].pointerInfo.pointerFlags = upFlags;
            InjectTouchpadFrame(g_scrollZoom.lastContacts.data(), 2);
        } else {
            const UINT32 cnt = (g_scrollZoom.kind == ScrollZoomKind::TwoFingerZoom) ? 2 : 1;
            for (UINT32 i = 0; i < cnt; ++i) {
                g_scrollZoom.lastContacts[i].pointerInfo.pointerFlags = upFlags;
            }
            InjectTouchFrame(g_scrollZoom.lastContacts.data(), cnt);
        }
    }

    g_scrollZoom = {};
}

bool StartScrollZoomGesture(ScrollZoomKind kind, double rawX, double rawY, double pinchDist) {
    if (g_scrollZoom.kind != ScrollZoomKind::None) {
        EndScrollZoomGesture(false);
    }
    if (g_settings.disableInFullscreen && IsFullscreenOrBusyActive()) {
        return false;
    }

    const bool useTouchpad = EnsureTouchpadBackendReady();
    if (!useTouchpad &&
        g_settings.scrollZoomBackend == ScrollZoomBackendMode::TouchpadOnly) {
        return false;
    }
    const bool useWheel = !useTouchpad &&
        (g_settings.scrollZoomBackend != ScrollZoomBackendMode::TouchAtCursor);

    POINT cursorPos = {};
    GetCursorPos(&cursorPos);
    HMONITOR mon = MonitorFromPoint(cursorPos, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi = {};
    mi.cbSize = sizeof(mi);
    if (!mon || !GetMonitorInfoW(mon, &mi)) {
        mi.rcMonitor = {0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
    }

    g_scrollZoom = {};
    g_scrollZoom.kind = kind;
    g_scrollZoom.usingTouchpadDevice = useTouchpad;
    g_scrollZoom.usingWheelFallback = useWheel;
    if (useWheel) {
        TouchpadParametersV1Local tp = {};
        tp.versionNumber = kTouchpadParametersVersion1;
        if (SystemParametersInfoW(kSpiGetTouchpadParameters, sizeof(tp), &tp, 0)) {
            g_scrollZoom.wheelScrollReversed = (tp.scrollDirectionReversed != 0);
        }
    }
    g_scrollZoom.lastRawX = rawX;
    g_scrollZoom.lastRawY = rawY;
    g_scrollZoom.lastPinchDist = pinchDist;
    g_scrollZoom.boostMultiplier = 1.0;
    g_scrollZoom.monitorRect = mi.rcMonitor;
    g_scrollZoom.cursorAnchorX = cursorPos.x;
    g_scrollZoom.cursorAnchorY = cursorPos.y;
    g_scrollZoom.synthCenterX = static_cast<LONG>(g_synthPadWidth / 2);
    g_scrollZoom.synthCenterY = static_cast<LONG>(g_synthPadHeight / 2);
    g_scrollZoom.synthSpan = 1200;

    if (kind == ScrollZoomKind::SingleFingerEdge) {
        g_suppressMouseMove.store(true, std::memory_order_release);
    }

    if (useWheel) {
        g_scrollZoom.hasSentDown = true;
        return true;
    }

    const POINTER_FLAGS downFlags =
        POINTER_FLAG_DOWN | POINTER_FLAG_INRANGE | POINTER_FLAG_INCONTACT;

    bool ok = false;
    if (useTouchpad) {
        BuildTouchpadTwoFingerContacts(
            g_scrollZoom.synthCenterX,
            g_scrollZoom.synthCenterY,
            g_scrollZoom.synthSpan,
            downFlags,
            g_scrollZoom.lastContacts);
        ok = InjectTouchpadFrame(g_scrollZoom.lastContacts.data(), 2);
    } else {
        const UINT32 cnt = (kind == ScrollZoomKind::TwoFingerZoom) ? 2 : 1;
        const int spanPx = (cnt == 2) ? 80 : 0;
        BuildTouchScrollContacts(
            g_scrollZoom.cursorAnchorX,
            g_scrollZoom.cursorAnchorY,
            spanPx,
            cnt,
            downFlags,
            g_scrollZoom.lastContacts);
        ok = InjectTouchFrame(g_scrollZoom.lastContacts.data(), cnt);
    }

    if (!ok) {
        g_suppressMouseMove.store(false, std::memory_order_release);
        g_scrollZoom = {};
        return false;
    }

    g_scrollZoom.hasSentDown = true;
    return true;
}

void StepScrollZoomPan(double normDx, double normDy) {
    if (g_scrollZoom.kind == ScrollZoomKind::None || !g_scrollZoom.hasSentDown) {
        return;
    }

    if (g_scrollZoom.usingWheelFallback) {
        // High-resolution precision wheel deltas (~1440 wheel units per full pad height at 100%).
        // Honor Windows's touchpad scrollDirectionReversed setting (except SingleFingerEdge,
        // which applies its own singleFingerInvert option).
        constexpr double kWheelUnitsPerPad = 1440.0;
        const double dirSign =
            (g_scrollZoom.kind != ScrollZoomKind::SingleFingerEdge &&
             g_scrollZoom.wheelScrollReversed)
                ? -1.0
                : 1.0;
        g_scrollZoom.accumDx += (-normDx) * dirSign * kWheelUnitsPerPad;
        g_scrollZoom.accumDy += normDy * dirSign * kWheelUnitsPerPad;
        const int sendX = static_cast<int>(std::trunc(g_scrollZoom.accumDx));
        const int sendY = static_cast<int>(std::trunc(g_scrollZoom.accumDy));
        if (sendX != 0 || sendY != 0) {
            g_scrollZoom.accumDx -= static_cast<double>(sendX);
            g_scrollZoom.accumDy -= static_cast<double>(sendY);
            SendHighResWheel(sendX, sendY);
        }
        return;
    }

    const POINTER_FLAGS updFlags =
        POINTER_FLAG_UPDATE | POINTER_FLAG_INRANGE | POINTER_FLAG_INCONTACT;

    if (g_scrollZoom.usingTouchpadDevice) {
        g_scrollZoom.accumDx += normDx * static_cast<double>(g_synthPadWidth);
        g_scrollZoom.accumDy += normDy * static_cast<double>(g_synthPadHeight);

        LONG targetX = g_scrollZoom.synthCenterX + static_cast<LONG>(std::lround(g_scrollZoom.accumDx));
        LONG targetY = g_scrollZoom.synthCenterY + static_cast<LONG>(std::lround(g_scrollZoom.accumDy));

        const LONG minX = kSynthPadEdgeMarginHimetric + g_scrollZoom.synthSpan;
        const LONG maxX = static_cast<LONG>(g_synthPadWidth) - kSynthPadEdgeMarginHimetric - g_scrollZoom.synthSpan;
        const LONG minY = kSynthPadEdgeMarginHimetric;
        const LONG maxY = static_cast<LONG>(g_synthPadHeight) - kSynthPadEdgeMarginHimetric;

        // Re-anchor cleanly near virtual pad boundaries during continuous auto-scroll.
        if (targetX <= minX || targetX >= maxX || targetY <= minY || targetY >= maxY) {
            g_scrollZoom.lastContacts[0].pointerInfo.pointerFlags = POINTER_FLAG_UP;
            g_scrollZoom.lastContacts[1].pointerInfo.pointerFlags = POINTER_FLAG_UP;
            InjectTouchpadFrame(g_scrollZoom.lastContacts.data(), 2);

            g_scrollZoom.accumDx = 0.0;
            g_scrollZoom.accumDy = 0.0;
            targetX = g_scrollZoom.synthCenterX;
            targetY = g_scrollZoom.synthCenterY;
            BuildTouchpadTwoFingerContacts(
                targetX, targetY, g_scrollZoom.synthSpan,
                POINTER_FLAG_DOWN | POINTER_FLAG_INRANGE | POINTER_FLAG_INCONTACT,
                g_scrollZoom.lastContacts);
            InjectTouchpadFrame(g_scrollZoom.lastContacts.data(), 2);
            return;
        }

        BuildTouchpadTwoFingerContacts(
            targetX, targetY, g_scrollZoom.synthSpan, updFlags, g_scrollZoom.lastContacts);
        InjectTouchpadFrame(g_scrollZoom.lastContacts.data(), 2);
    } else {
        const int monW = g_scrollZoom.monitorRect.right - g_scrollZoom.monitorRect.left;
        const int monH = g_scrollZoom.monitorRect.bottom - g_scrollZoom.monitorRect.top;
        g_scrollZoom.accumDx += normDx * static_cast<double>(monW) * 0.55;
        g_scrollZoom.accumDy += normDy * static_cast<double>(monH) * 0.55;

        int targetX = g_scrollZoom.cursorAnchorX + static_cast<int>(std::lround(g_scrollZoom.accumDx));
        int targetY = g_scrollZoom.cursorAnchorY + static_cast<int>(std::lround(g_scrollZoom.accumDy));

        const int minX = g_scrollZoom.monitorRect.left + kEdgeSafetyMarginPx;
        const int maxX = g_scrollZoom.monitorRect.right - kEdgeSafetyMarginPx;
        const int minY = g_scrollZoom.monitorRect.top + kEdgeSafetyMarginPx;
        const int maxY = g_scrollZoom.monitorRect.bottom - kEdgeSafetyMarginPx;
        if (targetX <= minX || targetX >= maxX || targetY <= minY || targetY >= maxY) {
            g_scrollZoom.lastContacts[0].pointerInfo.pointerFlags = POINTER_FLAG_UP;
            InjectTouchFrame(g_scrollZoom.lastContacts.data(), 1);
            g_scrollZoom.accumDx = 0.0;
            g_scrollZoom.accumDy = 0.0;
            targetX = g_scrollZoom.cursorAnchorX;
            targetY = g_scrollZoom.cursorAnchorY;
            BuildTouchScrollContacts(
                targetX, targetY, 0, 1,
                POINTER_FLAG_DOWN | POINTER_FLAG_INRANGE | POINTER_FLAG_INCONTACT,
                g_scrollZoom.lastContacts);
            InjectTouchFrame(g_scrollZoom.lastContacts.data(), 1);
            return;
        }

        BuildTouchScrollContacts(targetX, targetY, 0, 1, updFlags, g_scrollZoom.lastContacts);
        InjectTouchFrame(g_scrollZoom.lastContacts.data(), 1);
    }
}

void StepScrollZoomPinch(double normPinchDelta) {
    if (g_scrollZoom.kind != ScrollZoomKind::TwoFingerZoom || !g_scrollZoom.hasSentDown) {
        return;
    }

    if (g_scrollZoom.usingWheelFallback) {
        g_scrollZoom.accumPinch += normPinchDelta * 1200.0;
        if (std::fabs(g_scrollZoom.accumPinch) >= 30.0) {
            const int sendDelta = static_cast<int>(std::trunc(g_scrollZoom.accumPinch));
            g_scrollZoom.accumPinch -= static_cast<double>(sendDelta);
            SendCtrlWheelZoom(sendDelta);
        }
        return;
    }

    const POINTER_FLAGS updFlags =
        POINTER_FLAG_UPDATE | POINTER_FLAG_INRANGE | POINTER_FLAG_INCONTACT;

    if (g_scrollZoom.usingTouchpadDevice) {
        g_scrollZoom.accumPinch += normPinchDelta * static_cast<double>(g_synthPadWidth) * 0.5;
        const LONG halfSpan = ClampLong(
            g_scrollZoom.synthSpan + static_cast<LONG>(std::lround(g_scrollZoom.accumPinch)),
            300,
            static_cast<LONG>(g_synthPadWidth / 2) - kSynthPadEdgeMarginHimetric);
        BuildTouchpadTwoFingerContacts(
            g_scrollZoom.synthCenterX, g_scrollZoom.synthCenterY,
            halfSpan, updFlags, g_scrollZoom.lastContacts);
        InjectTouchpadFrame(g_scrollZoom.lastContacts.data(), 2);
    } else {
        const int monW = g_scrollZoom.monitorRect.right - g_scrollZoom.monitorRect.left;
        g_scrollZoom.accumPinch += normPinchDelta * static_cast<double>(monW) * 0.35;
        const int halfSpan = ClampInt(
            80 + static_cast<int>(std::lround(g_scrollZoom.accumPinch)),
            16,
            (std::max)(32, monW / 3));
        BuildTouchScrollContacts(
            g_scrollZoom.cursorAnchorX, g_scrollZoom.cursorAnchorY,
            halfSpan, 2, updFlags, g_scrollZoom.lastContacts);
        InjectTouchFrame(g_scrollZoom.lastContacts.data(), 2);
    }
}

int GetEffectiveAutoScrollSpeedPct() {
    if (!g_settings.autoScrollSyncSpeed) {
        return g_settings.autoScrollSpeedPct;
    }
    if (g_settings.enableCustomTwoFingerScroll) {
        return g_settings.scrollSpeedPct;
    }
    if (g_settings.singleFingerMode != SingleFingerMode::Off) {
        return g_settings.singleFingerSpeedPct;
    }
    return g_settings.autoScrollSpeedPct;
}

void OnAutoScrollTimerTick() {
    if (g_scrollZoom.kind != ScrollZoomKind::AutoScroll || g_scrollZoom.autoScrollDirY == 0) {
        StopAutoScrollTimer();
        return;
    }
    const double speedScale = static_cast<double>(GetEffectiveAutoScrollSpeedPct()) / 100.0;
    // Normalized step per 8ms tick (~0.8% per 8ms = 1.6% per 16ms at 100% speed, smooth 120Hz cadence).
    const double stepNormY = static_cast<double>(g_scrollZoom.autoScrollDirY) * 0.008 * speedScale;
    StepScrollZoomPan(0.0, stepNormY);
}

// ---------------------------------------------------------------------------
// 3-/4-Finger Synthetic Touch Gesture Lifecycle (Preserved)
// ---------------------------------------------------------------------------

void StopSettleTimer() {
    if (g_msgWindow) {
        KillTimer(g_msgWindow, kTimerSettle);
    }
}

void StopKeepAliveTimer() {
    if (g_msgWindow) {
        KillTimer(g_msgWindow, kTimerKeepAlive);
    }
}

void CancelPendingGesture() {
    StopSettleTimer();
    g_pending = {};
}

void ComputeScaledDelta(
    double deltaX,
    double deltaY,
    double rangeX,
    double rangeY,
    float aspectYOverX,
    int monitorWidth,
    int& outDxPx,
    int& outDyPx) {
    const float horizSpanPx =
        static_cast<float>(monitorWidth) * kBaseScreenSpanFraction *
        (static_cast<float>(g_settings.sensitivity) / 100.0f);
    const float vertScale =
        static_cast<float>(g_settings.verticalSensitivity) / 100.0f;

    float dx = static_cast<float>(deltaX / rangeX) * horizSpanPx;
    float dy = static_cast<float>(deltaY / rangeY) *
               horizSpanPx * aspectYOverX * vertScale;
    if (g_settings.invertHorizontal) {
        dx = -dx;
    }
    if (g_settings.invertVertical) {
        dy = -dy;
    }
    outDxPx = static_cast<int>(std::lround(dx));
    outDyPx = static_cast<int>(std::lround(dy));
}

void FillContactsAtOffset(
    int dxPx,
    int dyPx,
    POINTER_FLAGS flags,
    std::array<POINTER_TOUCH_INFO, kMaxInjectedContacts>& outContacts) {
    const UINT32 n = g_gesture.contactCount;

    int minBaseX = g_gesture.baseOffsets[0].x;
    int maxBaseX = g_gesture.baseOffsets[0].x;
    int minBaseY = g_gesture.baseOffsets[0].y;
    int maxBaseY = g_gesture.baseOffsets[0].y;
    for (UINT32 i = 1; i < n; ++i) {
        minBaseX = (std::min)(minBaseX, static_cast<int>(g_gesture.baseOffsets[i].x));
        maxBaseX = (std::max)(maxBaseX, static_cast<int>(g_gesture.baseOffsets[i].x));
        minBaseY = (std::min)(minBaseY, static_cast<int>(g_gesture.baseOffsets[i].y));
        maxBaseY = (std::max)(maxBaseY, static_cast<int>(g_gesture.baseOffsets[i].y));
    }

    const int margin = static_cast<int>(
        std::lround(static_cast<float>(kEdgeSafetyMarginPx) * g_gesture.dpiScale));
    const int minCenterX = g_gesture.monitorRect.left + margin - minBaseX;
    const int maxCenterX = g_gesture.monitorRect.right - margin - maxBaseX;
    const int minCenterY = g_gesture.monitorRect.top + margin - minBaseY;
    const int maxCenterY = g_gesture.monitorRect.bottom - margin - maxBaseY;

    int cx = g_gesture.anchorX + dxPx;
    int cy = g_gesture.anchorY + dyPx;
    if (minCenterX <= maxCenterX) {
        cx = ClampInt(cx, minCenterX, maxCenterX);
    }
    if (minCenterY <= maxCenterY) {
        cy = ClampInt(cy, minCenterY, maxCenterY);
    }

    for (UINT32 i = 0; i < n; ++i) {
        auto& c = outContacts[i];
        c = {};
        const int x = cx + g_gesture.baseOffsets[i].x;
        const int y = cy + g_gesture.baseOffsets[i].y;

        c.pointerInfo.pointerType = PT_TOUCH;
        c.pointerInfo.pointerId = i;
        c.pointerInfo.pointerFlags = flags;
        c.pointerInfo.ptPixelLocation.x = x;
        c.pointerInfo.ptPixelLocation.y = y;
        c.touchFlags = TOUCH_FLAG_NONE;
        c.touchMask =
            TOUCH_MASK_CONTACTAREA | TOUCH_MASK_ORIENTATION | TOUCH_MASK_PRESSURE;
        c.rcContact = {x - 3, y - 3, x + 3, y + 3};
        c.orientation = 90;
        c.pressure = 32000;
    }
}

void EndTouchGesture(bool latchUntilAllReleased) {
    CancelPendingGesture();
    StopKeepAliveTimer();

    if (!g_gesture.active) {
        return;
    }

    const UINT32 n = g_gesture.contactCount;
    for (UINT32 i = 0; i < n; ++i) {
        g_gesture.lastContacts[i].pointerInfo.pointerFlags = POINTER_FLAG_UP;
    }
    InjectTouchFrame(g_gesture.lastContacts.data(), n);

    g_gesture.active = false;
    g_gesture.contactCount = 0;

    if (latchUntilAllReleased) {
        g_waitForAllReleased = true;
    }
}

void StartTouchGesture(
    const TouchpadDevice& dev,
    UINT32 fingerCount,
    double startCx,
    double startCy,
    double currentCx,
    double currentCy) {
    CancelPendingGesture();
    EndScrollZoomGesture(false);
    if (g_gesture.active) {
        return;
    }
    if (fingerCount == 3 && !g_settings.enableThreeFinger) {
        return;
    }
    if (fingerCount == 4 && !g_settings.enableFourFinger) {
        return;
    }
    if (g_settings.disableInFullscreen && IsFullscreenOrBusyActive()) {
        g_waitForAllReleased = true;
        return;
    }

    POINT cursorPos = {};
    GetCursorPos(&cursorPos);
    HMONITOR mon = MonitorFromPoint(cursorPos, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi = {};
    mi.cbSize = sizeof(mi);
    if (!mon || !GetMonitorInfoW(mon, &mi)) {
        mi.rcMonitor = {0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
    }

    const int width = mi.rcMonitor.right - mi.rcMonitor.left;
    const int height = mi.rcMonitor.bottom - mi.rcMonitor.top;
    if (width < 400 || height < 200) {
        return;
    }

    const UINT dpi = GetMonitorDpiSafe(mon);
    const float dpiScale = static_cast<float>(dpi) / 96.0f;
    const int spacing = (std::min)(
        width / 10, static_cast<int>(std::lround(64.0f * dpiScale)));
    const int staggerY = static_cast<int>(std::lround(12.0f * dpiScale));

    float aspectYOverX = kFallbackAspectRatioYOverX;
    if (dev.physX > 0.0 && dev.physY > 0.0) {
        const float ratio = static_cast<float>(dev.physY / dev.physX);
        if (ratio >= 0.25f && ratio <= 2.5f) {
            aspectYOverX = ratio;
        }
    }

    g_gesture = {};
    g_gesture.contactCount = fingerCount;
    g_gesture.startCentroidX = startCx;
    g_gesture.startCentroidY = startCy;
    g_gesture.rangeX = dev.rangeX;
    g_gesture.rangeY = dev.rangeY;
    g_gesture.aspectYOverX = aspectYOverX;
    g_gesture.dpiScale = dpiScale;
    g_gesture.monitorRect = mi.rcMonitor;
    g_gesture.anchorX = (mi.rcMonitor.left + mi.rcMonitor.right) / 2;
    g_gesture.anchorY = (mi.rcMonitor.top + mi.rcMonitor.bottom) / 2;

    const int halfSpanTimes2 = static_cast<int>(fingerCount) - 1;
    for (UINT32 i = 0; i < fingerCount; ++i) {
        const int idxOffset = static_cast<int>(i) * 2 - halfSpanTimes2;
        g_gesture.baseOffsets[i].x = (idxOffset * spacing) / 2;
        g_gesture.baseOffsets[i].y = (i % 2 == 0) ? -staggerY : staggerY;
    }

    FillContactsAtOffset(
        0, 0,
        POINTER_FLAG_DOWN | POINTER_FLAG_INRANGE | POINTER_FLAG_INCONTACT,
        g_gesture.lastContacts);

    if (!InjectTouchFrame(g_gesture.lastContacts.data(), fingerCount)) {
        return;
    }

    g_gesture.active = true;
    if (g_msgWindow) {
        SetTimer(g_msgWindow, kTimerKeepAlive, kKeepAliveMs, nullptr);
    }

    if (currentCx != startCx || currentCy != startCy) {
        int dxPx = 0;
        int dyPx = 0;
        ComputeScaledDelta(
            currentCx - startCx, currentCy - startCy,
            dev.rangeX, dev.rangeY, aspectYOverX, width,
            dxPx, dyPx);
        FillContactsAtOffset(
            dxPx, dyPx,
            POINTER_FLAG_UPDATE | POINTER_FLAG_INRANGE | POINTER_FLAG_INCONTACT,
            g_gesture.lastContacts);
        InjectTouchFrame(g_gesture.lastContacts.data(), fingerCount);
    }
}

void UpdateTouchGesturePosition(double currentCx, double currentCy) {
    if (!g_gesture.active) {
        return;
    }

    const int width = g_gesture.monitorRect.right - g_gesture.monitorRect.left;
    int dxPx = 0;
    int dyPx = 0;
    ComputeScaledDelta(
        currentCx - g_gesture.startCentroidX,
        currentCy - g_gesture.startCentroidY,
        g_gesture.rangeX,
        g_gesture.rangeY,
        g_gesture.aspectYOverX,
        width,
        dxPx,
        dyPx);

    FillContactsAtOffset(
        dxPx, dyPx,
        POINTER_FLAG_UPDATE | POINTER_FLAG_INRANGE | POINTER_FLAG_INCONTACT,
        g_gesture.lastContacts);

    if (!InjectTouchFrame(g_gesture.lastContacts.data(), g_gesture.contactCount)) {
        EndTouchGesture(true);
    }
}

void SendKeepAliveFrame() {
    if (!g_gesture.active) {
        StopKeepAliveTimer();
        return;
    }

    for (UINT32 i = 0; i < g_gesture.contactCount; ++i) {
        g_gesture.lastContacts[i].pointerInfo.pointerFlags =
            POINTER_FLAG_UPDATE | POINTER_FLAG_INRANGE | POINTER_FLAG_INCONTACT;
    }
    if (!InjectTouchFrame(g_gesture.lastContacts.data(), g_gesture.contactCount)) {
        EndTouchGesture(true);
    }
}

// ---------------------------------------------------------------------------
// Raw Input HID Precision Touchpad Processing (1-, 2-, 3-, and 4-Finger)
// ---------------------------------------------------------------------------

void TryCommitPendingGesture(const TouchpadDevice& dev, bool fromTimer) {
    if (!g_pending.active || g_gesture.active) {
        return;
    }

    const ULONGLONG elapsed = GetTickCount64() - g_pending.startTickMs;
    if (!fromTimer && g_pending.fingerCount == 3 && g_settings.enableFourFinger &&
        elapsed < static_cast<ULONGLONG>(g_settings.fourFingerSettleMs)) {
        return;
    }

    if (g_settings.triggerMode == TriggerMode::Immediate) {
        const UINT32 cnt = g_pending.fingerCount;
        const double sx = g_pending.downCentroidX;
        const double sy = g_pending.downCentroidY;
        const double lx = g_pending.lastCentroidX;
        const double ly = g_pending.lastCentroidY;
        StartTouchGesture(dev, cnt, sx, sy, lx, ly);
        return;
    }

    const double aspect = (dev.physX > 0.0 && dev.physY > 0.0)
                              ? (dev.physY / dev.physX)
                              : static_cast<double>(kFallbackAspectRatioYOverX);
    const double normDx =
        (g_pending.lastCentroidX - g_pending.downCentroidX) / dev.rangeX;
    const double normDy =
        ((g_pending.lastCentroidY - g_pending.downCentroidY) / dev.rangeY) * aspect;
    const double travel = std::hypot(normDx, normDy);
    const double threshold =
        static_cast<double>(g_settings.swipeDeadzoneTenthsPct) / 1000.0;

    if (travel >= threshold) {
        const UINT32 cnt = g_pending.fingerCount;
        const double sx = g_pending.downCentroidX;
        const double sy = g_pending.downCentroidY;
        const double lx = g_pending.lastCentroidX;
        const double ly = g_pending.lastCentroidY;
        StartTouchGesture(dev, cnt, sx, sy, lx, ly);
    }
}

void HandleSingleFingerFrame(
    const TouchpadDevice& dev,
    const RawContact& contact) {
    if (g_settings.singleFingerMode == SingleFingerMode::Off) {
        g_sfPending = {};
        if (g_scrollZoom.kind == ScrollZoomKind::SingleFingerEdge) {
            EndScrollZoomGesture(false);
        }
        return;
    }

    const double normX = (static_cast<double>(contact.x) - dev.minX) / dev.rangeX;
    const double edgeFrac = static_cast<double>(g_settings.singleFingerEdgeWidthPct) / 100.0;
    const bool inEdgeStrip =
        (g_settings.singleFingerMode == SingleFingerMode::Right)
            ? (normX >= (1.0 - edgeFrac))
            : (normX <= edgeFrac);

    if (g_scrollZoom.kind == ScrollZoomKind::SingleFingerEdge) {
        const double dy = (static_cast<double>(contact.y) - g_scrollZoom.lastRawY) / dev.rangeY;
        g_scrollZoom.lastRawX = static_cast<double>(contact.x);
        g_scrollZoom.lastRawY = static_cast<double>(contact.y);
        const double speed = static_cast<double>(g_settings.singleFingerSpeedPct) / 100.0;
        const double dir = g_settings.singleFingerInvert ? -1.0 : 1.0;
        StepScrollZoomPan(0.0, dy * speed * dir);
        return;
    }

    if (!g_sfPending.active || g_sfPending.hDevice != dev.hDevice) {
        if (!inEdgeStrip) {
            return;
        }
        g_sfPending.active = true;
        g_sfPending.downX = static_cast<double>(contact.x);
        g_sfPending.downY = static_cast<double>(contact.y);
        g_sfPending.hDevice = dev.hDevice;
        return;
    }

    const double normDx = (static_cast<double>(contact.x) - g_sfPending.downX) / dev.rangeX;
    const double normDy = (static_cast<double>(contact.y) - g_sfPending.downY) / dev.rangeY;
    const double absDx = std::fabs(normDx);
    const double absDy = std::fabs(normDy);

    // Cancel pending edge scroll if the user moves horizontally into the main pad.
    if (absDx > 0.025 && absDx > absDy) {
        g_sfPending = {};
        return;
    }

    if (absDy >= 0.018 && absDy > absDx * 1.25) {
        g_sfPending = {};
        if (StartScrollZoomGesture(
                ScrollZoomKind::SingleFingerEdge,
                static_cast<double>(contact.x),
                static_cast<double>(contact.y),
                0.0)) {
            const double speed = static_cast<double>(g_settings.singleFingerSpeedPct) / 100.0;
            const double dir = g_settings.singleFingerInvert ? -1.0 : 1.0;
            StepScrollZoomPan(0.0, normDy * speed * dir);
        }
    }
}

void HandleTwoFingerFrame(
    const TouchpadDevice& dev,
    const RawContact& c0,
    const RawContact& c1) {
    g_sfPending = {};
    if (g_scrollZoom.kind == ScrollZoomKind::SingleFingerEdge) {
        EndScrollZoomGesture(false);
    }

    const bool anyTwoFingerEnabled =
        g_settings.enableCustomTwoFingerScroll ||
        g_settings.enableCustomZoom ||
        g_settings.enableEdgeAutoScroll ||
        g_settings.enablePressureAutoScroll;
    if (!anyTwoFingerEnabled) {
        return;
    }

    const double cx = 0.5 * (static_cast<double>(c0.x) + static_cast<double>(c1.x));
    const double cy = 0.5 * (static_cast<double>(c0.y) + static_cast<double>(c1.y));
    const double dist = std::hypot(
        static_cast<double>(c0.x - c1.x) / dev.rangeX,
        static_cast<double>(c0.y - c1.y) / dev.rangeY);
    const ULONGLONG now = GetTickCount64();

    if (!g_tfTrack.active || g_tfTrack.hDevice != dev.hDevice) {
        g_tfTrack = {};
        g_tfTrack.active = true;
        g_tfTrack.downCx = cx;
        g_tfTrack.downCy = cy;
        g_tfTrack.downDist = dist;
        g_tfTrack.lastCx = cx;
        g_tfTrack.lastCy = cy;
        g_tfTrack.lastDist = dist;
        g_tfTrack.lastMoveTickMs = now;
        g_tfTrack.stillStartTickMs = now;
        g_tfTrack.hDevice = dev.hDevice;
        return;
    }

    const double stepDx = (cx - g_tfTrack.lastCx) / dev.rangeX;
    const double stepDy = (cy - g_tfTrack.lastCy) / dev.rangeY;
    const double stepDist = dist - g_tfTrack.lastDist;
    const double stepMag = std::hypot(stepDx, stepDy);

    if (std::fabs(stepDy) > 0.002) {
        g_tfTrack.lastScrollDirY = (stepDy > 0.0) ? 1 : -1;
    }
    if (stepMag > 0.003) {
        g_tfTrack.lastMoveTickMs = now;
        g_tfTrack.stillStartTickMs = now;
    }

    g_tfTrack.lastCx = cx;
    g_tfTrack.lastCy = cy;
    g_tfTrack.lastDist = dist;

    const double totalDxFromDown = (cx - g_tfTrack.downCx) / dev.rangeX;
    const double totalDyFromDown = (cy - g_tfTrack.downCy) / dev.rangeY;
    if (!g_tfTrack.hasMovedForScroll &&
        std::hypot(totalDxFromDown, totalDyFromDown) >= 0.020) {
        g_tfTrack.hasMovedForScroll = true;
    }

    // 1. Check automatic scrolling triggers (only after actual scroll motion, so tapping in the edge never scrolls).
    const double normY0 = (static_cast<double>(c0.y) - dev.minY) / dev.rangeY;
    const double normY1 = (static_cast<double>(c1.y) - dev.minY) / dev.rangeY;
    const double edgeMargin = static_cast<double>(g_settings.autoScrollEdgeMarginPct) / 100.0;
    const bool rawTopEdge = g_settings.enableEdgeAutoScroll &&
        g_tfTrack.hasMovedForScroll &&
        (normY0 <= edgeMargin || normY1 <= edgeMargin);
    const bool rawBottomEdge = g_settings.enableEdgeAutoScroll &&
        g_tfTrack.hasMovedForScroll &&
        (normY0 >= (1.0 - edgeMargin) || normY1 >= (1.0 - edgeMargin));

    // Allow immediate pull-back / direction reversal without lifting fingers:
    // if the user drags away from the active edge, cancel auto-scroll and hand off seamlessly to live pan.
    const bool movingDown = (stepDy > 0.004);
    const bool movingUp = (stepDy < -0.004);
    bool inTopEdge = rawTopEdge && !movingDown &&
        (g_tfTrack.lastScrollDirY <= 0 || (now - g_tfTrack.stillStartTickMs) >= 80);
    bool inBottomEdge = rawBottomEdge && !movingUp &&
        (g_tfTrack.lastScrollDirY >= 0 || (now - g_tfTrack.stillStartTickMs) >= 80);

    if (inTopEdge && inBottomEdge) {
        if (g_tfTrack.lastScrollDirY < 0) {
            inBottomEdge = false;
        } else {
            inTopEdge = false;
        }
    }

    bool pressureTriggered = false;
    if (g_settings.enablePressureAutoScroll &&
        g_tfTrack.hasMovedForScroll &&
        dev.hasPressure && dev.rangePressure > 0.0 &&
        g_tfTrack.lastScrollDirY != 0 &&
        (now - g_tfTrack.stillStartTickMs) >= 180) {
        const double avgP = 0.5 * (static_cast<double>(c0.pressure) + static_cast<double>(c1.pressure));
        const double normP = (avgP - dev.minPressure) / dev.rangePressure;
        const double thresh = static_cast<double>(g_settings.autoScrollPressureThresholdPct) / 100.0;
        pressureTriggered = (normP >= thresh);
    }

    if (inTopEdge || inBottomEdge || pressureTriggered) {
        const int dirY = inTopEdge ? -1 : (inBottomEdge ? 1 : g_tfTrack.lastScrollDirY);
        if (dirY != 0) {
            if (g_scrollZoom.kind == ScrollZoomKind::TwoFingerPan && g_scrollZoom.hasSentDown) {
                // Seamlessly transition active live pan into auto-scroll without lifting the pointer.
                g_scrollZoom.kind = ScrollZoomKind::AutoScroll;
                g_scrollZoom.autoScrollDirY = dirY;
                if (g_msgWindow) {
                    SetTimer(g_msgWindow, kTimerAutoScroll, kAutoScrollTickMs, nullptr);
                }
            } else if (g_scrollZoom.kind != ScrollZoomKind::AutoScroll) {
                if (StartScrollZoomGesture(ScrollZoomKind::AutoScroll, cx, cy, dist)) {
                    g_scrollZoom.autoScrollDirY = dirY;
                    if (g_msgWindow) {
                        SetTimer(g_msgWindow, kTimerAutoScroll, kAutoScrollTickMs, nullptr);
                    }
                }
            } else {
                g_scrollZoom.autoScrollDirY = dirY;
            }
            return;
        }
    } else if (g_scrollZoom.kind == ScrollZoomKind::AutoScroll) {
        if (!g_settings.enableCustomTwoFingerScroll) {
            // Native Windows two-finger scrolling is still active; end synthetic
            // auto-scroll cleanly instead of double-scrolling via TwoFingerPan.
            EndScrollZoomGesture(false);
            return;
        }
        // Keep the synthetic pointer alive and transition into live two-finger pan so
        // swiping back/up without lifting fingers scrolls immediately instead of stalling.
        StopAutoScrollTimer();
        g_scrollZoom.autoScrollDirY = 0;
        g_scrollZoom.kind = ScrollZoomKind::TwoFingerPan;
        g_scrollZoom.boostMultiplier = 1.0;
        const double baseSpeed = static_cast<double>(GetEffectiveAutoScrollSpeedPct()) / 100.0;
        StepScrollZoomPan(stepDx * baseSpeed, stepDy * baseSpeed);
        return;
    }

    // 2. Custom two-finger scroll speed / accelerated scrolling / zoom speed (or seamless post-autoscroll pan).
    if (g_scrollZoom.kind == ScrollZoomKind::TwoFingerPan) {
        const double baseSpeed = static_cast<double>(
            g_settings.enableCustomTwoFingerScroll
                ? g_settings.scrollSpeedPct
                : GetEffectiveAutoScrollSpeedPct()) / 100.0;
        const double totalScale = baseSpeed * g_scrollZoom.boostMultiplier;
        StepScrollZoomPan(stepDx * totalScale, stepDy * totalScale);
        return;
    }
    if (g_scrollZoom.kind == ScrollZoomKind::TwoFingerZoom) {
        const double zoomSpeed = static_cast<double>(g_settings.zoomSpeedPct) / 100.0;
        StepScrollZoomPinch(stepDist * zoomSpeed);
        return;
    }

    const double totalDx = (cx - g_tfTrack.downCx) / dev.rangeX;
    const double totalDy = (cy - g_tfTrack.downCy) / dev.rangeY;
    const double totalPan = std::hypot(totalDx, totalDy);
    const double totalPinch = std::fabs(dist - g_tfTrack.downDist);

    if (g_settings.enableCustomZoom && totalPinch >= 0.025 && totalPinch > totalPan * 1.15) {
        if (StartScrollZoomGesture(ScrollZoomKind::TwoFingerZoom, cx, cy, dist)) {
            const double zoomSpeed = static_cast<double>(g_settings.zoomSpeedPct) / 100.0;
            StepScrollZoomPinch((dist - g_tfTrack.downDist) * zoomSpeed);
        }
        return;
    }

    if (g_settings.enableCustomTwoFingerScroll && totalPan >= 0.015) {
        if (StartScrollZoomGesture(ScrollZoomKind::TwoFingerPan, cx, cy, dist)) {
            const int curDirY = (totalDy >= 0.0) ? 1 : -1;
            double boost = 1.0;
            if (g_settings.enableAcceleratedScrolling) {
                if (g_repeatBoost.lastEndTickMs != 0 &&
                    (now - g_repeatBoost.lastEndTickMs) <= 450 &&
                    g_repeatBoost.lastDirY == curDirY) {
                    g_repeatBoost.streak = (std::min)(g_repeatBoost.streak + 1, 6);
                } else {
                    g_repeatBoost.streak = 0;
                }
                g_repeatBoost.lastDirY = curDirY;
                const double maxBoost = static_cast<double>(g_settings.acceleratedMaxBoostPct) / 100.0;
                boost = 1.0 + (maxBoost - 1.0) * (static_cast<double>(g_repeatBoost.streak) / 6.0);
            }
            g_scrollZoom.boostMultiplier = boost;
            const double baseSpeed = static_cast<double>(g_settings.scrollSpeedPct) / 100.0;
            StepScrollZoomPan(totalDx * baseSpeed * boost, totalDy * baseSpeed * boost);
        }
    }
}

void ProcessTouchpadFrame(
    const TouchpadDevice& dev,
    const std::vector<RawContact>& frame) {
    double sumX = 0.0;
    double sumY = 0.0;
    UINT32 tipCount = 0;
    UINT32 rawTipCount = 0;
    std::array<RawContact, 2> firstTwo = {};

    for (const auto& c : frame) {
        if (c.tip) {
            ++rawTipCount;
            if (g_settings.palmRejection && !c.confidence) {
                continue;
            }
            if (tipCount < 2) {
                firstTwo[tipCount] = c;
            }
            sumX += static_cast<double>(c.x);
            sumY += static_cast<double>(c.y);
            ++tipCount;
        }
    }

    if (rawTipCount == 0) {
        g_waitForAllReleased = false;
        g_sfPending = {};
        g_tfTrack = {};
        CancelPendingGesture();
        if (g_gesture.active) {
            EndTouchGesture(false);
        }
        if (g_scrollZoom.kind != ScrollZoomKind::None) {
            EndScrollZoomGesture(false);
        }
        return;
    }

    if (tipCount == 0) {
        g_sfPending = {};
        g_tfTrack = {};
        if (g_gesture.active) {
            EndTouchGesture(true);
        } else {
            CancelPendingGesture();
        }
        if (g_scrollZoom.kind != ScrollZoomKind::None) {
            EndScrollZoomGesture(true);
        }
        return;
    }

    if (g_waitForAllReleased) {
        return;
    }

    const double cx = sumX / static_cast<double>(tipCount);
    const double cy = sumY / static_cast<double>(tipCount);

    if (g_gesture.active) {
        if (tipCount < g_gesture.contactCount) {
            EndTouchGesture(true);
        } else {
            UpdateTouchGesturePosition(cx, cy);
        }
        return;
    }

    if (tipCount == 1) {
        CancelPendingGesture();
        g_tfTrack = {};
        if (g_scrollZoom.kind != ScrollZoomKind::None &&
            g_scrollZoom.kind != ScrollZoomKind::SingleFingerEdge) {
            EndScrollZoomGesture(false);
        }
        HandleSingleFingerFrame(dev, firstTwo[0]);
        return;
    }

    if (tipCount == 2) {
        CancelPendingGesture();
        HandleTwoFingerFrame(dev, firstTwo[0], firstTwo[1]);
        return;
    }

    // 3+ fingers: end any 1-/2-finger scroll/zoom cleanly and handle 3-/4-finger touch bridge.
    g_sfPending = {};
    g_tfTrack = {};
    if (g_scrollZoom.kind != ScrollZoomKind::None) {
        EndScrollZoomGesture(false);
    }

    const UINT32 desiredCount = (tipCount >= 4) ? 4 : 3;
    const bool desiredEnabled =
        (desiredCount == 4) ? g_settings.enableFourFinger : g_settings.enableThreeFinger;

    if (!desiredEnabled) {
        CancelPendingGesture();
        return;
    }

    const ULONGLONG now = GetTickCount64();
    if (!g_pending.active || g_pending.device != &dev) {
        g_pending.active = true;
        g_pending.fingerCount = desiredCount;
        g_pending.startTickMs = now;
        g_pending.downCentroidX = cx;
        g_pending.downCentroidY = cy;
        g_pending.lastCentroidX = cx;
        g_pending.lastCentroidY = cy;
        g_pending.hDevice = dev.hDevice;
        g_pending.device = &dev;

        const bool needSettle =
            (desiredCount == 3 && g_settings.enableFourFinger &&
             g_settings.fourFingerSettleMs > 0);
        if (needSettle && g_msgWindow) {
            SetTimer(
                g_msgWindow,
                kTimerSettle,
                static_cast<UINT>(g_settings.fourFingerSettleMs),
                nullptr);
            return;
        }

        TryCommitPendingGesture(dev, false);
        return;
    }

    if (desiredCount > g_pending.fingerCount) {
        StopSettleTimer();
        g_pending.fingerCount = desiredCount;
        g_pending.startTickMs = now;
        g_pending.downCentroidX = cx;
        g_pending.downCentroidY = cy;
    }

    g_pending.lastCentroidX = cx;
    g_pending.lastCentroidY = cy;

    TryCommitPendingGesture(dev, false);
}

const TouchpadDevice* GetOrInitDevice(HANDLE hDevice) {
    const ULONGLONG now = GetTickCount64();
    auto it = g_devices.find(hDevice);
    if (it != g_devices.end()) {
        if (it->second.valid) {
            return &it->second;
        }
        if (it->second.retryAfterTick == 0 || now < it->second.retryAfterTick) {
            return nullptr;
        }
    }

    TouchpadDevice candidate{};
    candidate.hDevice = hDevice;
    auto recordTransientFailure = [&]() -> const TouchpadDevice* {
        TouchpadDevice& slot = g_devices[hDevice];
        slot.hDevice = hDevice;
        slot.valid = false;
        slot.retryAfterTick = now + 2000;
        return nullptr;
    };

    UINT size = 0;
    if (GetRawInputDeviceInfoW(hDevice, RIDI_PREPARSEDDATA, nullptr, &size) != 0 || !size) {
        return recordTransientFailure();
    }

    candidate.preparsed.resize(size);
    if (GetRawInputDeviceInfoW(
            hDevice, RIDI_PREPARSEDDATA, candidate.preparsed.data(), &size) ==
        static_cast<UINT>(-1)) {
        return recordTransientFailure();
    }

    auto preparsed = reinterpret_cast<PHIDP_PREPARSED_DATA>(candidate.preparsed.data());
    HIDP_CAPS caps = {};
    if (HidP_GetCaps(preparsed, &caps) != HIDP_STATUS_SUCCESS) {
        return recordTransientFailure();
    }

    USHORT valueCapsCount = caps.NumberInputValueCaps;
    if (!valueCapsCount) {
        TouchpadDevice& slot = g_devices[hDevice];
        slot = std::move(candidate);
        slot.valid = false;
        slot.retryAfterTick = 0;
        return nullptr;
    }

    std::vector<HIDP_VALUE_CAPS> valueCaps(valueCapsCount);
    if (HidP_GetValueCaps(
            HidP_Input, valueCaps.data(), &valueCapsCount, preparsed) !=
        HIDP_STATUS_SUCCESS) {
        return recordTransientFailure();
    }

    TouchpadDevice& dev = g_devices[hDevice];
    dev = std::move(candidate);
    dev.retryAfterTick = 0;

    for (USHORT i = 0; i < valueCapsCount; ++i) {
        const HIDP_VALUE_CAPS& vc = valueCaps[i];
        const USAGE usageMin = vc.IsRange ? vc.Range.UsageMin : vc.NotRange.Usage;
        const USAGE usageMax = vc.IsRange ? vc.Range.UsageMax : vc.NotRange.Usage;
        if (usageMax < usageMin) {
            continue;
        }

        for (UINT32 u = usageMin; u <= usageMax; ++u) {
            const USAGE usage = static_cast<USAGE>(u);
            if (vc.UsagePage == kPageDigitizer && usage == kUsageContactCount) {
                dev.hasContactCount = true;
                dev.contactCountCollection = vc.LinkCollection;
            } else if (vc.UsagePage == kPageDigitizer && usage == kUsageTipPressure) {
                if (!dev.hasPressure && LogicalRange(vc) > 0.0) {
                    dev.hasPressure = true;
                    dev.minPressure = static_cast<double>(vc.LogicalMin);
                    dev.rangePressure = LogicalRange(vc);
                }
            } else if (vc.UsagePage == kPageGeneric && usage == kUsageX) {
                if (std::find(dev.fingerCollections.begin(),
                              dev.fingerCollections.end(),
                              vc.LinkCollection) == dev.fingerCollections.end()) {
                    dev.fingerCollections.push_back(vc.LinkCollection);
                }
                if (vc.LogicalMin < 0) {
                    dev.signedX = true;
                }
                if (dev.rangeX == 0.0) {
                    dev.minX = static_cast<double>(vc.LogicalMin);
                    dev.rangeX = LogicalRange(vc);
                    dev.physX = PhysicalRange(vc);
                    dev.bitSizeX = vc.BitSize;
                }
            } else if (vc.UsagePage == kPageGeneric && usage == kUsageY) {
                if (vc.LogicalMin < 0) {
                    dev.signedY = true;
                }
                if (dev.rangeY == 0.0) {
                    dev.minY = static_cast<double>(vc.LogicalMin);
                    dev.rangeY = LogicalRange(vc);
                    dev.physY = PhysicalRange(vc);
                    dev.bitSizeY = vc.BitSize;
                }
            }
        }
    }

    USHORT buttonCapsCount = caps.NumberInputButtonCaps;
    if (buttonCapsCount > 0) {
        std::vector<HIDP_BUTTON_CAPS> buttonCaps(buttonCapsCount);
        if (HidP_GetButtonCaps(
                HidP_Input, buttonCaps.data(), &buttonCapsCount, preparsed) ==
            HIDP_STATUS_SUCCESS) {
            for (USHORT i = 0; i < buttonCapsCount; ++i) {
                const HIDP_BUTTON_CAPS& bc = buttonCaps[i];
                if (bc.UsagePage != kPageDigitizer) {
                    continue;
                }
                const bool hasConf = bc.IsRange
                                         ? (kUsageConfidence >= bc.Range.UsageMin &&
                                            kUsageConfidence <= bc.Range.UsageMax)
                                         : (bc.NotRange.Usage == kUsageConfidence);
                if (hasConf) {
                    dev.hasConfidence = true;
                    break;
                }
            }
        }
    }

    dev.valid = !dev.fingerCollections.empty() && dev.rangeX > 0.0 && dev.rangeY > 0.0;
    if (dev.valid && dev.physX > 0.0 && dev.physY > 0.0) {
        const double ratio = dev.physY / dev.physX;
        if (ratio >= 0.25 && ratio <= 2.5) {
            g_synthPadWidth = kDefaultSynthPadWidthHimetric;
            g_synthPadHeight = static_cast<ULONG>(
                std::lround(static_cast<double>(g_synthPadWidth) * ratio));
        }
    }

    ModLog(L"Precision Touchpad %p: valid=%d, slots=%Iu, contactCount=%d, confidence=%d, pressure=%d, range=%.0fx%.0f",
           hDevice, dev.valid ? 1 : 0, dev.fingerCollections.size(),
           dev.hasContactCount ? 1 : 0, dev.hasConfidence ? 1 : 0,
           dev.hasPressure ? 1 : 0, dev.rangeX, dev.rangeY);
    return dev.valid ? &dev : nullptr;
}

LONG SignExtendHidLogical(ULONG raw, USHORT bitSize) {
    if (bitSize == 0 || bitSize >= 32) {
        return static_cast<LONG>(raw);
    }
    const ULONG signBit = 1UL << (bitSize - 1);
    const ULONG mask = (1UL << bitSize) - 1;
    raw &= mask;
    if (raw & signBit) {
        return static_cast<LONG>(raw | ~mask);
    }
    return static_cast<LONG>(raw);
}

void OnHidReport(const TouchpadDevice& dev, PCHAR report, ULONG length) {
    auto preparsed = reinterpret_cast<PHIDP_PREPARSED_DATA>(
        const_cast<BYTE*>(dev.preparsed.data()));
    PendingHidFrame& frame = g_pendingFrames[dev.hDevice];
    const ULONGLONG now = GetTickCount64();

    if (dev.hasContactCount) {
        if (frame.expected > 0 && frame.lastReportTickMs != 0 &&
            (now - frame.lastReportTickMs) >= 150) {
            frame.contacts.clear();
            frame.expected = 0;
        }
        ULONG count = 0;
        if (HidP_GetUsageValue(
                HidP_Input, kPageDigitizer, dev.contactCountCollection,
                kUsageContactCount, &count, preparsed, report, length) ==
            HIDP_STATUS_SUCCESS) {
            if (count > 0) {
                frame.contacts.clear();
                frame.expected = count;
                frame.lastReportTickMs = now;
            } else {
                frame.contacts.clear();
                frame.expected = 0;
                if (g_gesture.active || g_pending.active ||
                    g_scrollZoom.kind != ScrollZoomKind::None ||
                    g_sfPending.active || g_tfTrack.active ||
                    g_waitForAllReleased) {
                    ProcessTouchpadFrame(dev, frame.contacts);
                }
                return;
            }
        }

        if (frame.expected == 0) {
            return;
        }
    }

    for (USHORT collection : dev.fingerCollections) {
        if (dev.hasContactCount && frame.contacts.size() >= frame.expected) {
            break;
        }
        ULONG ux = 0;
        ULONG uy = 0;
        const bool xOk = (HidP_GetUsageValue(
                              HidP_Input, kPageGeneric, collection, kUsageX, &ux,
                              preparsed, report, length) == HIDP_STATUS_SUCCESS);
        const bool yOk = (HidP_GetUsageValue(
                              HidP_Input, kPageGeneric, collection, kUsageY, &uy,
                              preparsed, report, length) == HIDP_STATUS_SUCCESS);
        if (!xOk || !yOk) {
            continue;
        }
        const LONG xVal = dev.signedX ? SignExtendHidLogical(ux, dev.bitSizeX)
                                      : static_cast<LONG>(ux);
        const LONG yVal = dev.signedY ? SignExtendHidLogical(uy, dev.bitSizeY)
                                      : static_cast<LONG>(uy);

        ULONG id = collection;
        HidP_GetUsageValue(
            HidP_Input, kPageDigitizer, collection, kUsageContactId, &id,
            preparsed, report, length);

        LONG pressure = 0;
        if (dev.hasPressure) {
            ULONG up = 0;
            if (HidP_GetUsageValue(
                    HidP_Input, kPageDigitizer, collection, kUsageTipPressure,
                    &up, preparsed, report, length) == HIDP_STATUS_SUCCESS) {
                pressure = static_cast<LONG>(up);
            }
        }

        bool tip = false;
        bool confidence = true;
        USAGE usages[16] = {};
        ULONG usageCount = ARRAYSIZE(usages);
        if (HidP_GetUsages(
                HidP_Input, kPageDigitizer, collection, usages, &usageCount,
                preparsed, report, length) == HIDP_STATUS_SUCCESS) {
            tip = std::find(usages, usages + usageCount, kUsageTipSwitch) !=
                  usages + usageCount;
            if (dev.hasConfidence) {
                confidence = std::find(usages, usages + usageCount, kUsageConfidence) !=
                             usages + usageCount;
            }
        }

        frame.contacts.push_back({id, xVal, yVal, pressure, tip, confidence});
    }

    if (!dev.hasContactCount || frame.contacts.size() >= frame.expected) {
        ProcessTouchpadFrame(dev, frame.contacts);
        frame.contacts.clear();
        frame.expected = 0;
    }
}

void OnRawInput(HRAWINPUT hRawInput) {
    UINT size = 0;
    if (GetRawInputData(
            hRawInput, RID_INPUT, nullptr, &size, sizeof(RAWINPUTHEADER)) != 0 ||
        !size) {
        return;
    }

    static std::vector<BYTE> buffer;
    buffer.resize(size);
    if (GetRawInputData(
            hRawInput, RID_INPUT, buffer.data(), &size, sizeof(RAWINPUTHEADER)) ==
        static_cast<UINT>(-1)) {
        return;
    }

    if (size < sizeof(RAWINPUTHEADER)) {
        return;
    }

    const auto* raw = reinterpret_cast<const RAWINPUT*>(buffer.data());
    if (raw->header.dwType != RIM_TYPEHID) {
        return;
    }

    if (size < offsetof(RAWINPUT, data.hid.bRawData)) {
        return;
    }

    const TouchpadDevice* dev = GetOrInitDevice(raw->header.hDevice);
    if (!dev) {
        return;
    }

    const RAWHID& hid = raw->data.hid;
    const size_t rawDataBytes = size - offsetof(RAWINPUT, data.hid.bRawData);
    if (hid.dwSizeHid == 0 || hid.dwCount > rawDataBytes / hid.dwSizeHid) {
        return;
    }

    for (DWORD i = 0; i < hid.dwCount; ++i) {
        OnHidReport(
            *dev,
            const_cast<PCHAR>(reinterpret_cast<const CHAR*>(hid.bRawData) +
                              static_cast<size_t>(i) * hid.dwSizeHid),
            hid.dwSizeHid);
    }
}

void OnInputDeviceChange(WPARAM change, HANDLE hDevice) {
    if (g_pending.active && g_pending.hDevice == hDevice) {
        CancelPendingGesture();
    }
    if (g_sfPending.active && g_sfPending.hDevice == hDevice) {
        g_sfPending = {};
    }
    if (g_tfTrack.active && g_tfTrack.hDevice == hDevice) {
        g_tfTrack = {};
    }
    g_devices.erase(hDevice);
    g_pendingFrames.erase(hDevice);
    if (change == GIDC_REMOVAL) {
        EndTouchGesture(false);
        EndScrollZoomGesture(false);
        g_waitForAllReleased = false;
    }
}

// ---------------------------------------------------------------------------
// Settings & Raw Input Registration
// ---------------------------------------------------------------------------

void LoadSettings() {
    const InjectionBackend prevBackend = g_settings.backend;
    const ScrollZoomBackendMode prevSzBackend = g_settings.scrollZoomBackend;

    g_settings.enableThreeFinger = Wh_GetIntSetting(L"enableThreeFinger") != 0;
    g_settings.enableFourFinger = Wh_GetIntSetting(L"enableFourFinger") != 0;
    g_settings.suppressNativeSwipes = Wh_GetIntSetting(L"suppressNativeSwipes") != 0;
    g_settings.sensitivity = SettingInt(L"sensitivity", 25, 400);
    g_settings.verticalSensitivity = SettingInt(L"verticalSensitivity", 50, 400);
    g_settings.swipeDeadzoneTenthsPct = SettingInt(L"swipeDeadzoneTenthsPct", 0, 100);
    g_settings.fourFingerSettleMs = SettingInt(L"fourFingerSettleMs", 0, 80);
    g_settings.invertHorizontal = Wh_GetIntSetting(L"invertHorizontal") != 0;
    g_settings.invertVertical = Wh_GetIntSetting(L"invertVertical") != 0;
    g_settings.palmRejection = Wh_GetIntSetting(L"palmRejection") != 0;
    g_settings.disableInFullscreen = Wh_GetIntSetting(L"disableInFullscreen") != 0;
    g_settings.autoEnableTouchGestures =
        Wh_GetIntSetting(L"autoEnableTouchGestures") != 0;

    auto triggerStr = WindhawkUtils::StringSetting::make(L"triggerMode");
    g_settings.triggerMode = (wcscmp(triggerStr.get(), L"immediate") == 0)
                                 ? TriggerMode::Immediate
                                 : TriggerMode::Swipe;

    auto backendStr = WindhawkUtils::StringSetting::make(L"injectionBackend");
    g_settings.backend = (wcscmp(backendStr.get(), L"legacy") == 0)
                             ? InjectionBackend::Legacy
                             : InjectionBackend::Synthetic;

    auto szBackendStr = WindhawkUtils::StringSetting::make(L"scrollZoomBackend");
    if (wcscmp(szBackendStr.get(), L"touchpad") == 0) {
        g_settings.scrollZoomBackend = ScrollZoomBackendMode::TouchpadOnly;
    } else if (wcscmp(szBackendStr.get(), L"wheel") == 0) {
        g_settings.scrollZoomBackend = ScrollZoomBackendMode::Wheel;
    } else if (wcscmp(szBackendStr.get(), L"touch") == 0) {
        g_settings.scrollZoomBackend = ScrollZoomBackendMode::TouchAtCursor;
    } else {
        g_settings.scrollZoomBackend = ScrollZoomBackendMode::Auto;
    }

    auto sfModeStr = WindhawkUtils::StringSetting::make(L"singleFingerScroll.mode");
    if (wcscmp(sfModeStr.get(), L"right") == 0) {
        g_settings.singleFingerMode = SingleFingerMode::Right;
    } else if (wcscmp(sfModeStr.get(), L"left") == 0) {
        g_settings.singleFingerMode = SingleFingerMode::Left;
    } else {
        g_settings.singleFingerMode = SingleFingerMode::Off;
    }
    g_settings.singleFingerEdgeWidthPct = SettingInt(L"singleFingerScroll.edgeWidthPct", 5, 35);
    g_settings.singleFingerSpeedPct = SettingInt(L"singleFingerScroll.speedPct", 25, 400);
    g_settings.singleFingerInvert = Wh_GetIntSetting(L"singleFingerScroll.invertDirection") != 0;

    g_settings.enableEdgeAutoScroll = Wh_GetIntSetting(L"autoScroll.enableEdge") != 0;
    g_settings.autoScrollEdgeMarginPct = SettingInt(L"autoScroll.edgeMarginPct", 5, 25);
    g_settings.enablePressureAutoScroll = Wh_GetIntSetting(L"autoScroll.enablePressure") != 0;
    g_settings.autoScrollPressureThresholdPct = SettingInt(L"autoScroll.pressureThresholdPct", 20, 95);
    auto autoSpeedModeStr = WindhawkUtils::StringSetting::make(L"autoScroll.speedMode");
    g_settings.autoScrollSyncSpeed = (wcscmp(autoSpeedModeStr.get(), L"custom") != 0);
    g_settings.autoScrollSpeedPct = SettingInt(L"autoScroll.speedPct", 25, 400);

    g_settings.enableCustomTwoFingerScroll =
        Wh_GetIntSetting(L"twoFingerEnhancements.enableCustomScroll") != 0;
    g_settings.scrollSpeedPct = SettingInt(L"twoFingerEnhancements.scrollSpeedPct", 25, 400);
    g_settings.enableAcceleratedScrolling =
        Wh_GetIntSetting(L"twoFingerEnhancements.enableAcceleratedScrolling") != 0;
    g_settings.acceleratedMaxBoostPct =
        SettingInt(L"twoFingerEnhancements.acceleratedMaxBoostPct", 125, 400);
    g_settings.enableCustomZoom =
        Wh_GetIntSetting(L"twoFingerEnhancements.enableCustomZoom") != 0;
    g_settings.zoomSpeedPct = SettingInt(L"twoFingerEnhancements.zoomSpeedPct", 25, 400);

    auto rczStr = WindhawkUtils::StringSetting::make(L"rightClickZone.preset");
    if (wcscmp(rczStr.get(), L"default") == 0) {
        g_settings.rczPreset = RightClickZonePreset::Default;
    } else if (wcscmp(rczStr.get(), L"small") == 0) {
        g_settings.rczPreset = RightClickZonePreset::Small;
    } else if (wcscmp(rczStr.get(), L"medium") == 0) {
        g_settings.rczPreset = RightClickZonePreset::Medium;
    } else if (wcscmp(rczStr.get(), L"large") == 0) {
        g_settings.rczPreset = RightClickZonePreset::Large;
    } else if (wcscmp(rczStr.get(), L"custom") == 0) {
        g_settings.rczPreset = RightClickZonePreset::Custom;
    } else {
        g_settings.rczPreset = RightClickZonePreset::Unchanged;
    }
    g_settings.rczCustomWidthPct = SettingInt(L"rightClickZone.customWidthPct", 10, 80);
    g_settings.rczCustomHeightPct = SettingInt(L"rightClickZone.customHeightPct", 10, 80);

    g_hookEnableThreeFinger.store(g_settings.enableThreeFinger, std::memory_order_release);
    g_hookEnableFourFinger.store(g_settings.enableFourFinger, std::memory_order_release);
    g_hookSuppressNativeSwipes.store(g_settings.suppressNativeSwipes, std::memory_order_release);

    if (prevBackend != g_settings.backend || prevSzBackend != g_settings.scrollZoomBackend) {
        EndTouchGesture(false);
        EndScrollZoomGesture(false);
        ShutdownTouchBackends();
    }

    UpdateMouseHookState();
    ApplyRightClickZoneSetting(false);
}

bool SetTouchpadRawInputEnabled(HWND hwnd, bool enable) {
    if (enable == g_rawInputRegistered) {
        return true;
    }
    RAWINPUTDEVICE rid = {};
    rid.usUsagePage = kPageDigitizer;
    rid.usUsage = kUsageTouchPad;
    rid.dwFlags = enable ? (RIDEV_INPUTSINK | RIDEV_DEVNOTIFY) : RIDEV_REMOVE;
    rid.hwndTarget = enable ? hwnd : nullptr;
    if (!RegisterRawInputDevices(&rid, 1, sizeof(rid))) {
        ModLog(L"RegisterRawInputDevices(enable=%d) failed (error=%lu).",
               enable ? 1 : 0, GetLastError());
        return false;
    }
    g_rawInputRegistered = enable;
    if (g_role == ProcessRole::Explorer) {
        g_explorerHasRawListener.store(enable, std::memory_order_release);
    }
    if (!enable) {
        EndTouchGesture(false);
        EndScrollZoomGesture(false);
        g_pendingFrames.clear();
        g_sfPending = {};
        g_tfTrack = {};
        g_waitForAllReleased = false;
    }
    UpdateMouseHookState();
    return true;
}

void SyncExplorerRoleState() {
    if (g_role != ProcessRole::Explorer) {
        return;
    }

    if (g_settings.suppressNativeSwipes) {
        StartTwinuiHookThreadIfNeeded();
    }

    const bool ctfmonActive = IsCtfmonWorkerActive();
    if (ctfmonActive && g_rawInputRegistered) {
        ModLog(L"ctfmon.exe UIAccess worker detected; yielding Explorer fallback Raw HID listener.");
        SetTouchpadRawInputEnabled(g_msgWindow, false);
        ShutdownTouchBackends();
    } else if (!ctfmonActive && !g_rawInputRegistered && g_msgWindow) {
        if (SetTouchpadRawInputEnabled(g_msgWindow, true)) {
            ModLog(L"ctfmon.exe worker not active; Explorer fallback Raw HID listener enabled.");
        }
    }
}

// ---------------------------------------------------------------------------
// Message Window & Dedicated Worker Thread
// ---------------------------------------------------------------------------

void ResetGestureState() {
    EndTouchGesture(false);
    EndScrollZoomGesture(false);
    g_pendingFrames.clear();
    g_sfPending = {};
    g_tfTrack = {};
    g_waitForAllReleased = false;
}

LRESULT CALLBACK MsgWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_INPUT:
            OnRawInput(reinterpret_cast<HRAWINPUT>(lParam));
            return 0;

        case WM_INPUT_DEVICE_CHANGE:
            OnInputDeviceChange(wParam, reinterpret_cast<HANDLE>(lParam));
            return 0;

        case WM_TIMER:
            if (wParam == kTimerKeepAlive) {
                SendKeepAliveFrame();
                return 0;
            }
            if (wParam == kTimerAutoScroll) {
                OnAutoScrollTimerTick();
                return 0;
            }
            if (wParam == kTimerSettle) {
                StopSettleTimer();
                if (g_pending.active && !g_gesture.active && g_pending.device) {
                    TryCommitPendingGesture(*g_pending.device, true);
                }
                return 0;
            }
            if (wParam == kTimerExplorerSync) {
                SyncExplorerRoleState();
                return 0;
            }
            break;

        case WM_WTSSESSION_CHANGE:
            if (wParam == WTS_SESSION_LOCK || wParam == WTS_CONSOLE_DISCONNECT) {
                ResetGestureState();
            }
            return 0;

        case WM_POWERBROADCAST:
            if (wParam == PBT_APMSUSPEND || wParam == PBT_APMRESUMEAUTOMATIC) {
                ResetGestureState();
            }
            return TRUE;

        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

DWORD WINAPI TouchpadThreadProc(LPVOID) {
    MSG msg{};
    PeekMessageW(&msg, nullptr, WM_USER, WM_USER, PM_NOREMOVE);

    using PfnSetThreadDpi = HANDLE(WINAPI*)(HANDLE);
    auto setDpi = reinterpret_cast<PfnSetThreadDpi>(reinterpret_cast<void*>(
        GetProcAddress(GetModuleHandleW(L"user32.dll"),
                       "SetThreadDpiAwarenessContext")));
    if (setDpi) {
        setDpi(reinterpret_cast<HANDLE>(-4));  // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
    }

    HINSTANCE modInst = nullptr;
    GetModuleHandleExW(
        GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
            GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(&MsgWndProc),
        &modInst);

    constexpr LPCWSTR kMsgWndClassName = L"WindhawkTouchpadEnhancementsRawWnd";
    WNDCLASSW wc = {};
    wc.lpfnWndProc = MsgWndProc;
    wc.hInstance = modInst;
    wc.lpszClassName = kMsgWndClassName;
    const ATOM wndClassAtom = RegisterClassW(&wc);
    const bool classReady =
        (wndClassAtom != 0) || (GetLastError() == ERROR_CLASS_ALREADY_EXISTS);

    if (classReady) {
        g_msgWindow = CreateWindowExW(
            0,
            wndClassAtom
                ? reinterpret_cast<LPCWSTR>(static_cast<uintptr_t>(wndClassAtom))
                : kMsgWndClassName,
            L"",
            0,
            0, 0, 0, 0,
            HWND_MESSAGE,
            nullptr,
            modInst,
            nullptr);
    }

    if (!g_msgWindow) {
        ModLog(L"Failed to create message window (error=%lu).", GetLastError());
        if (wndClassAtom) {
            UnregisterClassW(
                reinterpret_cast<LPCWSTR>(static_cast<uintptr_t>(wndClassAtom)),
                modInst);
        }
        g_msgWindowReady.store(false, std::memory_order_release);
        SetEvent(g_readyEvent);
        return 0;
    }
    g_msgWindowAtomic.store(g_msgWindow, std::memory_order_release);
    g_msgWindowReady.store(true, std::memory_order_release);
    SetEvent(g_readyEvent);

    LoadSettings();
    g_wtsRegistered =
        WTSRegisterSessionNotification(g_msgWindow, NOTIFY_FOR_THIS_SESSION) != FALSE;

    if (g_role == ProcessRole::Ctfmon) {
        const bool hasUiAccess = CurrentProcessHasUIAccess();
        ModLog(L"Running in ctfmon.exe (UIAccess=%d, Device2=%d).",
               hasUiAccess ? 1 : 0,
               g_synthApi.HasTouchpadDevice2() ? 1 : 0);
        if (SetTouchpadRawInputEnabled(g_msgWindow, true)) {
            g_ctfmonActiveEvent = CreateEventW(
                nullptr, TRUE, TRUE, kCtfmonActiveEventName);
            if (g_ctfmonActiveEvent) {
                SetEvent(g_ctfmonActiveEvent);
            }
        }
    }

    bool explorerSyncStarted = false;
    auto startExplorerSyncIfReady = [&]() {
        if (g_role != ProcessRole::Explorer || explorerSyncStarted ||
            !g_afterInitDone.load(std::memory_order_acquire) ||
            g_shuttingDown.load(std::memory_order_acquire)) {
            return;
        }
        explorerSyncStarted = true;
        CheckTouchGestureSetting();
        SyncExplorerRoleState();
        SetTimer(g_msgWindow, kTimerExplorerSync, kExplorerSyncMs, nullptr);
    };

    if (g_role == ProcessRole::Explorer) {
        startExplorerSyncIfReady();
    }

    while (!g_shuttingDown.load(std::memory_order_acquire) &&
           GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if ((msg.hwnd == nullptr || msg.hwnd == g_msgWindow) &&
            msg.message == WM_APP_AFTER_INIT) {
            startExplorerSyncIfReady();
            continue;
        }
        if ((msg.hwnd == nullptr || msg.hwnd == g_msgWindow) &&
            msg.message == WM_APP_SETTINGS) {
            LoadSettings();
            if (g_role == ProcessRole::Explorer && explorerSyncStarted) {
                CheckTouchGestureSetting();
                SyncExplorerRoleState();
            }
            continue;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (g_ctfmonActiveEvent) {
        ResetEvent(g_ctfmonActiveEvent);
        CloseHandle(g_ctfmonActiveEvent);
        g_ctfmonActiveEvent = nullptr;
    }

    KillTimer(g_msgWindow, kTimerExplorerSync);
    ResetGestureState();
    ApplyRightClickZoneSetting(true);
    ShutdownTouchBackends();
    g_devices.clear();

    SetTouchpadRawInputEnabled(g_msgWindow, false);
    StopMouseHookThread();
    if (g_wtsRegistered) {
        WTSUnRegisterSessionNotification(g_msgWindow);
        g_wtsRegistered = false;
    }
    g_msgWindowAtomic.store(nullptr, std::memory_order_release);
    DestroyWindow(g_msgWindow);
    g_msgWindow = nullptr;

    if (wndClassAtom) {
        UnregisterClassW(
            reinterpret_cast<LPCWSTR>(static_cast<uintptr_t>(wndClassAtom)),
            modInst);
    }

    return 0;
}

}  // namespace

void StopWorkerThreadBounded(DWORD timeoutMs) {
    if (!g_thread) {
        return;
    }
    const DWORD threadId = g_threadId.load(std::memory_order_acquire);
    if (threadId) {
        for (int attempt = 0; attempt < 20; ++attempt) {
            if (PostThreadMessageW(threadId, WM_QUIT, 0, 0)) {
                break;
            }
            if (GetLastError() != ERROR_INVALID_THREAD_ID) {
                break;
            }
            if (WaitForSingleObject(g_thread, 10) == WAIT_OBJECT_0) {
                break;
            }
        }
    }
    if (!g_hookDrain.WaitWorkerOrPin(
            g_thread, timeoutMs, L"Worker thread",
            reinterpret_cast<const void*>(&StopWorkerThreadBounded))) {
        g_threadTimedOut.store(true, std::memory_order_release);
    }
    CloseHandle(g_thread);
    g_thread = nullptr;
    g_threadId.store(0, std::memory_order_release);
}

void DrainActiveGestureTargetCalls(const wchar_t* phase) {
    const ULONGLONG drainDeadline = GetTickCount64() + 2000;
    while ((g_hookDrain.ActiveCalls() > 0 ||
            g_activeHookApplies.load(std::memory_order_acquire) > 0) &&
           GetTickCount64() < drainDeadline) {
        Sleep(1);
    }

    const LONG remainingHooks = g_hookDrain.ActiveCalls();
    const LONG remainingApplies =
        g_activeHookApplies.load(std::memory_order_acquire);
    if (remainingHooks > 0 || remainingApplies > 0) {
        g_hookDrain.PinCurrentModule(
            reinterpret_cast<const void*>(&DrainActiveGestureTargetCalls));
        ModLog(L"%ls timed out waiting for %ld hook call(s) and %ld hook apply op(s); pinning module.",
               phase, remainingHooks, remainingApplies);
    }
}

// ---------------------------------------------------------------------------
// Windhawk Lifecycle
// ---------------------------------------------------------------------------

BOOL Wh_ModInit() {
    LoadFileLoggerSettings();
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModInit: file logging active");
    g_shuttingDown.store(false, std::memory_order_release);
    g_afterInitDone.store(false, std::memory_order_release);
    g_role = DetectProcessRole();

    if (g_role == ProcessRole::Unknown) {
        return FALSE;
    }

    ModLog(L"Touchpad Enhancements %s initializing in %s.",
           WH_MOD_VERSION,
           g_role == ProcessRole::Ctfmon ? L"ctfmon.exe" : L"explorer.exe");

    if (g_role == ProcessRole::Explorer) {
        const int shellOwner = ShellWindowOwner();
        if (shellOwner < 0 || (shellOwner == 0 && IsSecondaryExplorerCommandLine())) {
            ModLog(L"Skipping non-shell explorer.exe instance.");
            return FALSE;
        }
    }

    g_readyEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!g_readyEvent) {
        ModLog(L"CreateEventW failed (error=%lu).", GetLastError());
        return FALSE;
    }

    g_hookDrain.Reset();
    g_threadTimedOut.store(false, std::memory_order_release);
    g_mouseHookThreadTimedOut.store(false, std::memory_order_release);
    g_twinuiThreadTimedOut.store(false, std::memory_order_release);
    g_activeHookApplies.store(0, std::memory_order_release);
    g_msgWindowReady.store(false, std::memory_order_release);
    g_msgWindowAtomic.store(nullptr, std::memory_order_release);
    DWORD threadId = 0;
    g_thread = CreateThread(nullptr, 0, TouchpadThreadProc, nullptr, 0, &threadId);
    if (!g_thread) {
        ModLog(L"CreateThread failed (error=%lu).", GetLastError());
        CloseHandle(g_readyEvent);
        g_readyEvent = nullptr;
        return FALSE;
    }
    g_threadId.store(threadId, std::memory_order_release);

    HANDLE waits[2] = {g_readyEvent, g_thread};
    const DWORD waitRes = WaitForMultipleObjects(2, waits, FALSE, 5000);
    if (waitRes != WAIT_OBJECT_0 ||
        !g_msgWindowReady.load(std::memory_order_acquire)) {
        ModLog(L"Worker thread failed to initialize message window (wait=%lu, ready=%d).",
               waitRes, g_msgWindowReady.load(std::memory_order_acquire) ? 1 : 0);
        g_shuttingDown.store(true, std::memory_order_release);
        DWORD joinRes = WAIT_TIMEOUT;
        const ULONGLONG deadline = GetTickCount64() + 5000;
        for (;;) {
            PostThreadMessageW(threadId, WM_QUIT, 0, 0);
            const ULONGLONG now = GetTickCount64();
            const DWORD remaining =
                (now < deadline) ? static_cast<DWORD>(deadline - now) : 0;
            const DWORD slice = remaining < 50 ? remaining : 50;
            joinRes = WaitForSingleObject(g_thread, slice);
            if (joinRes == WAIT_OBJECT_0 || remaining == 0) {
                break;
            }
        }
        const bool timedOut = (joinRes != WAIT_OBJECT_0);
        if (timedOut) {
            g_threadTimedOut.store(true, std::memory_order_release);
            g_hookDrain.PinCurrentModule(
                reinterpret_cast<const void*>(&Wh_ModInit));
        }
        CloseHandle(g_thread);
        g_thread = nullptr;
        g_threadId.store(0, std::memory_order_release);
        if (!timedOut) {
            CloseHandle(g_readyEvent);
            g_readyEvent = nullptr;
        }
        return FALSE;
    }
    return TRUE;
}

void Wh_ModAfterInit() {
    g_afterInitDone.store(true, std::memory_order_release);
    if (g_shuttingDown.load(std::memory_order_acquire)) {
        return;
    }
    const HWND msgHwnd = g_msgWindowAtomic.load(std::memory_order_acquire);
    if (msgHwnd && PostMessageW(msgHwnd, WM_APP_AFTER_INIT, 0, 0)) {
        return;
    }
    const DWORD threadId = g_threadId.load(std::memory_order_acquire);
    if (threadId) {
        PostThreadMessageW(threadId, WM_APP_AFTER_INIT, 0, 0);
    }
}

void Wh_ModSettingsChanged() {
    LoadFileLoggerSettings();
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModSettingsChanged: reloaded file logger settings");
    if (g_shuttingDown.load(std::memory_order_acquire)) {
        return;
    }
    const HWND msgHwnd = g_msgWindowAtomic.load(std::memory_order_acquire);
    if (msgHwnd && PostMessageW(msgHwnd, WM_APP_SETTINGS, 0, 0)) {
        return;
    }
    const DWORD threadId = g_threadId.load(std::memory_order_acquire);
    if (!threadId || !PostThreadMessageW(threadId, WM_APP_SETTINGS, 0, 0)) {
        ModLog(L"Failed to post settings reload message (hwnd=%p, tid=%lu, error=%lu).",
               msgHwnd, threadId, GetLastError());
    }
}

void Wh_ModBeforeUninit() {
    ModLog(L"Touchpad Enhancements stopping worker thread before unhook.");
    AcquireSRWLockExclusive(&g_twinuiHookLock);
    g_shuttingDown.store(true, std::memory_order_release);
    ReleaseSRWLockExclusive(&g_twinuiHookLock);
    SignalTwinuiHookThreadStop();
    // Do NOT wait on g_twinuiHookThread or g_activeHookApplies here because
    // Windhawk holds its hook-operations lock during Wh_ModBeforeUninit,
    // which would AB-BA deadlock with Wh_ApplyHookOperations on TwinuiHookThread.
    StopWorkerThreadBounded(5000);
    StopMouseHookThread();
    g_hookDrain.DrainAndPin(
        L"Wh_ModBeforeUninit", 2000,
        reinterpret_cast<const void*>(&Wh_ModBeforeUninit));
}

void Wh_ModUninit() {
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModUninit");
    ModLog(L"Touchpad Enhancements shutting down.");
    g_shuttingDown.store(true, std::memory_order_release);
    SignalTwinuiHookThreadStop();
    StopWorkerThreadBounded(5000);
    StopMouseHookThread();
    JoinTwinuiHookThreadBounded(5000);
    DrainActiveGestureTargetCalls(L"Wh_ModUninit");

    if (!g_threadTimedOut.load(std::memory_order_acquire) &&
        !g_mouseHookThreadTimedOut.load(std::memory_order_acquire) &&
        !g_twinuiThreadTimedOut.load(std::memory_order_acquire) &&
        !g_hookDrain.IsModulePinned()) {
        if (g_readyEvent) {
            CloseHandle(g_readyEvent);
            g_readyEvent = nullptr;
        }
        if (g_mouseHookReadyEvent) {
            CloseHandle(g_mouseHookReadyEvent);
            g_mouseHookReadyEvent = nullptr;
        }
        if (g_twinuiStopEvent) {
            CloseHandle(g_twinuiStopEvent);
            g_twinuiStopEvent = nullptr;
        }
        g_pQueryUserNotificationState = nullptr;
        g_shell32InitTried = false;
        if (g_shell32Mod) {
            FreeLibrary(g_shell32Mod);
            g_shell32Mod = nullptr;
        }
        g_pGetDpiForMonitor = nullptr;
        g_shcoreInitTried = false;
        if (g_shcoreMod) {
            FreeLibrary(g_shcoreMod);
            g_shcoreMod = nullptr;
        }
    }
}
