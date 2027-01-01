// ==WindhawkMod==
// @id              asus-tweaks
// @name            ASUS Tweaks
// @description     Native ASUS Optimization bridge (Battery Care, Instant Full-Charge, Fan Mode, Backlight, Fn-Lock), Fn-key remapping, RDP-safe hotkeys, and Windows Power Mode sync
// @version         0.4.0
// @author          Antonomasia
// @github          https://github.com/Antonomasia3rd
// @include         winlogon.exe
// @include         AsusOptimization.exe
// @architecture    x86-64
// @compilerOptions -luser32 -lwtsapi32 -lpowrprof -lgdi32 -lole32 -ladvapi32 -std=c++17
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# ASUS Tweaks

Integrates directly with **ASUS System Control Interface v3** (`AsusOptimization.exe`)
and **Winlogon** (`winlogon.exe`) so native ASUS laptop hardware controls work over
Remote Desktop (RDP), any hardware `Fn+*` key can be intercepted and remapped, and
ASUS performance modes stay 100% synchronized with MyASUS, `AsusOSD.exe`, and
Windows Power Mode.

## How it works

Instead of writing raw `\\.\ATKACPI` IOCTLs behind MyASUS's back or polling firmware
endpoints, **ASUS Tweaks** uses two lightweight roles:

1. **`AsusOptimization.exe` bridge & `CheckNotification` hook** — resolves ASUS's
   native `CheckNotification` dispatcher via symbol-free offline PE structural
   resolution (zero PDBs, survives driver updates), hooks it to intercept and remap
   any hardware `Fn+*` ACPI notify code (including unmapped/unused keys like `Fn+F10`
   and built-in keys like `Fn+F`), and exposes a local `SYSTEM`/Admin-only named pipe
   (`\\.\pipe\AsusTweaks_OptBridge`). This invokes ASUS's real handlers for `Fn+F`
   (`0x9D`), keyboard backlight (`0xC7`), and Fn-Lock (`0x4E`) directly—bypassing
   ASUS's `ActiveConsoleId` check so hotkeys and sync work identically over **RDP**
   and the physical console, with full MyASUS + registry + native OSD sync.
2. **`winlogon.exe` controller** — registers standard RDP-safe hotkeys on
   `WinSta0\Default`, executes remapped `sendHotkey` (`SendInput`) and `launchCommand`
   (as the logged-in user via `CreateProcessAsUserW`) actions for the active Console
   or RDP session, watches `HKLM\SOFTWARE\ASUS\ASUS System Control Interface\AsusOptimization\ASUS Keyboard Hotkeys`
   via `RegNotifyChangeKeyValue` (zero polling), and registers
   `PowerRegisterForEffectivePowerModeNotifications` (using Windows 11's per-AC/DC
   `PowerGetUserConfigured{AC,DC}PowerMode` / `PowerSetUserConfigured{AC,DC}PowerMode`
   APIs with legacy overlay fallback) for instant bidirectional sync:
   - **Best power efficiency** ↔ **Whisper** (`QuietFan = 1`)
   - **Balanced** ↔ **Standard** (`QuietFan = 0`)
   - **Best performance** ↔ **Performance** (`QuietFan = 2`)

## Features

- **Remap Any ASUS `Fn+*` Hardware Key**:
  - Intercept any `CheckNotification` notify code (even keys with no built-in action
    on your model, like `Fn+F10`, or built-in keys like `Fn+F`).
  - Remap each code to **Pass through**, **Disable (swallow)**, **Another ASUS
    function** (`0x9D`, `0xC7`, `0x4E`, etc., with optional `:param`), **Send a
    Windows keyboard shortcut** (`Ctrl+Shift+M`, `Win+Shift+S`, `MediaPlayPause`,
    `F13`, etc.), or **Launch a program/command** as the logged-in user.
  - Enable **Log incoming ASUS Fn-key notify codes** in Settings to discover the exact
    hex code of any `Fn+*` key on your laptop in Windhawk's mod log (or file log under Diagnostics).
- **Native Battery Care Mode & Instant Full-Charge Mode** (100% MyASUS-synced):
  - Invokes `AsusOptimization.exe`'s native `GetBatteryHealthMode` / `SetBatteryHealth`
    handlers (`DEVS 0x00120057`) and UI/service sync helpers so the EC charge limit,
    MyASUS toggles, and the native 24-hour Instant Full-Charge auto-revert timer all
    stay in sync.
  - Available both as RDP-safe hotkeys and as first-class actions in **Remap ASUS
    Fn-Key Functions** (e.g. bind `Fn+1` to Battery Care Mode and `Fn+2` to Instant
    Full-Charge Mode).
- **Bidirectional Windows Power Mode ↔ ASUS Fan Mode Sync** (event-driven, instant)
- **RDP-Safe Standard Hotkeys** (customizable in Settings; defaults avoid Windows
  built-in conflicts):
  - `Win+Shift+F` — Cycle Performance / Fan Mode (with native OSD + MyASUS + Windows sync)
  - `Win+Shift+K` — Cycle Keyboard Backlight (`Off → Low → Medium → High → Off`, synced with MyASUS)
  - `Win+Shift+Esc` — Toggle Fn-Lock (`FnSwitch` + `DEVS 0x100023` + MyASUS + OSD)
  - Optional hotkeys for **Toggle Battery Care Mode (80% / 100%)** and **Toggle Instant Full-Charge Mode (100% for 24h)**

## Common ASUS Notify Codes (Aliases)

| Alias | Hex | Function |
|---|---|---|
| `Fn+F10` / `FnF10` / `CustomF10` | `0x19` | Custom F10 key (also `Fn+F1`..`Fn+F12` = `0x10`..`0x1B`) |
| `Fn+1`..`Fn+4` / `Fn1`..`Fn4` | `0x61`..`0x64` | Customizable Function Keys 1–4 (`Custom1`..`Custom4`) |
| `FanMode` / `FnF` | `0x9D` | Cycle / set Performance (Fan) Mode (`:0x200` Standard, `:0x201` Whisper, `:0x202` Performance) |
| `KbBacklight` | `0xC7` | Cycle / set Keyboard Backlight |
| `KbBacklightUp` / `KbBacklightDown` | `0xC4` / `0xC5` | Keyboard Backlight Up / Down |
| `FnLock` | `0x4E` | Toggle Fn-Lock (`:0` with OSD, `:1` silent) |
| `MicMute` | `0x7C` | Microphone Mute toggle |
| `Camera` | `0x85` | Camera toggle |
| `Touchpad` | `0x6B` | Touchpad toggle |
| `MyAsus` | `0x86` | Launch MyASUS |
| `Bluetooth` | `0x89` | Open Windows Bluetooth Settings |
| `Calculator` / `Calc` | `0xB5` | Launch Calculator |
| `AiNoiseOut` / `AiNoiseIn` | `0xCA` / `0xCB` | AI Noise Reduction (Playback / Recording) |
| `SnippingTool` / `Emoji` | `0x2A` / `0x7E` | Snipping Tool / Emoji Panel |
| `ScreenOff` / `ScreenPad` / `ScreenXpert` | `0x35` / `0x6A` / `0x5F` | Display off / ScreenPad toggle / ScreenXpert |
| `ArrowSwitch` / `SysInfo` / `Gemini` | `0x4B` / `0x8F` / `0x4C` | Switch arrow keys / MyASUS System Info / Gemini |
| `Splendid` / `Airplane` | `0xBA` / `0x88` | Cycle ASUS Splendid / Airplane mode toggle |

## Notes

- After installing or updating, restart the **ASUSOptimization** service once
  (`Restart-Service ASUSOptimization`) or reboot so the bridge and hook load into
  `AsusOptimization.exe`.
- Changing remap rules in Windhawk Settings takes effect immediately without
  restarting `ASUSOptimization`.
- On console sessions, if the `AsusOptimization.exe` bridge isn't loaded yet, the mod
  automatically falls back to ASUS's `HCONTROL` `ACPI Simulation` window message.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- syncPowerMode: true
  $name: Sync ASUS Performance Mode with Windows Power Mode
  $description: >-
    Bidirectionally syncs ASUS Fan/Performance Mode (Whisper / Standard / Performance)
    with Windows Power Mode (Best power efficiency / Balanced / Best performance)
    using instant registry and power notifications.
- showOsdOnPowerSync: true
  $name: Show ASUS OSD when Windows Power Mode changes
  $description: >-
    Display ASUS's native on-screen overlay when a Windows Power Mode change updates
    the ASUS fan profile.
- showOsdOnHotkeys: true
  $name: Show ASUS OSD on mod hotkeys
  $description: >-
    Display ASUS's native on-screen overlay when toggling Performance Mode, Keyboard
    Backlight, or Fn-Lock via hotkeys.
- hotkeys:
  - cyclePerfMode: "Win+Shift+F"
    $name: Cycle Performance Mode hotkey
    $description: Standard hotkey (works over RDP). Leave empty to disable.
  - cycleKbBacklight: "Win+Shift+K"
    $name: Cycle Keyboard Backlight hotkey
    $description: Cycles Off -> Low -> Medium -> High -> Off in sync with MyASUS. Leave empty to disable.
  - toggleFnLock: "Win+Shift+Esc"
    $name: Toggle Fn-Lock hotkey
    $description: Toggles Fn-Lock in sync with MyASUS and hardware. Leave empty to disable.
  - toggleBatteryCare: ""
    $name: Toggle Battery Care Mode hotkey (80% / 100%)
    $description: >-
      Toggles ASUS Battery Care Mode (80% charge cap vs. 100% full capacity) in sync
      with MyASUS (e.g. Win+Shift+B). Leave empty to disable.
  - toggleInstantFullCharge: ""
    $name: Toggle Instant Full-Charge Mode hotkey (100% for 24h)
    $description: >-
      Toggles ASUS Instant Full-Charge Mode (temporarily charges to 100% and
      re-enables Battery Care Mode after 24 hours) in sync with MyASUS (e.g.
      Win+Shift+C). Leave empty to disable.
  $name: Hotkeys
- remaps:
  - - sourceCode: "Fn+F10"
      $name: Source ASUS notify code (hex or alias)
      $description: >-
        Hex notify code (e.g. 0x19, 0x61, 0x9D) or alias: Fn+F10 (0x19),
        Fn+1..Fn+4 (0x61..0x64), FanMode / FnF (0x9D), KbBacklight (0xC7),
        KbBacklightUp (0xC4), KbBacklightDown (0xC5), FnLock (0x4E),
        MicMute (0x7C), Camera (0x85), Touchpad (0x6B), MyAsus (0x86),
        Bluetooth (0x89), Calculator (0xB5), AiNoiseOut (0xCA), AiNoiseIn (0xCB),
        SnippingTool (0x2A), Emoji (0x7E), ScreenOff (0x35), ScreenPad (0x6A),
        ScreenXpert (0x5F), ArrowSwitch (0x4B), SysInfo (0x8F), Gemini (0x4C),
        Splendid (0xBA), Airplane (0x88).
    - action: passThrough
      $name: Remapped action
      $options:
        - passThrough: Pass through (native ASUS behavior)
        - disable: Disable (swallow key)
        - asusNotify: Trigger another ASUS function (notify code)
        - sendHotkey: Send Windows keyboard shortcut
        - launchCommand: Launch program or command
        - toggleBatteryCare: Toggle Battery Care Mode (80% / 100%)
        - toggleInstantFullCharge: Toggle Instant Full-Charge Mode (100% for 24h)
    - target: ""
      $name: Target value
      $description: >-
        For 'asusNotify': hex code or alias, optionally with ':param' (e.g. 'Bluetooth', 'Calculator', 'AiNoiseIn', '0x9D:0x202', 'FnLock:1').
        For 'sendHotkey': shortcut like 'Ctrl+Shift+M', 'Win+Shift+S', 'MediaPlayPause', 'VolumeMute', 'F13'.
        For 'launchCommand': executable/command line run as the logged-in user (e.g. 'wt.exe' or 'notepad.exe').
  - - sourceCode: "Fn+1"
    - action: passThrough
    - target: ""
  - - sourceCode: "Fn+2"
    - action: passThrough
    - target: ""
  - - sourceCode: "Fn+3"
    - action: passThrough
    - target: ""
  - - sourceCode: "Fn+4"
    - action: passThrough
    - target: ""
  $name: Remap ASUS Fn-Key Functions
  $description: >-
    Intercept and remap any ASUS hardware Fn-key notify code inside AsusOptimization.exe
    (including unmapped keys like Fn+F10 or built-in keys like Fn+F).
- diagnostics:
  - fileLogging: false
    $name: Enable persistent file logging
    $description: Write timestamped log lines to the configured log file path.
  - fileLogPath: ""
    $name: Log file path
    $description: Path to the log file when file logging is enabled (supports %ProgramData%, %TEMP%, etc.).
  - logIncomingNotifyCodes: false
    $name: Log incoming ASUS Fn-key notify codes
    $description: >-
      Logs every hardware CheckNotification(code, param, fromBios) received by
      AsusOptimization.exe so you can discover the exact hex code of any Fn key
      (e.g. Fn+F10, Fn+F) before adding a remap rule.
  $name: Diagnostics
*/
// ==/WindhawkModSettings==

// @include-dep "dependencies/WindhawkCommon/wh_hook_drain.h"
// @include-dep "dependencies/WindhawkCommon/wh_file_log.h"
// @include-dep "dependencies/WindhawkCommon/wh_hotkey_parse.h"
// @include-dep "dependencies/WindhawkCommon/wh_pe_resolve.h"

#include <windows.h>
#include <objbase.h>
#include <powrprof.h>
#include <sddl.h>
#include <wtsapi32.h>

#include <atomic>
#include <cctype>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwctype>
#include <string>
#include <vector>

namespace {

// ============================================================================
// Constants & Shared Protocol
// ============================================================================

constexpr wchar_t kModTag[] = L"[asus-tweaks]";
constexpr wchar_t kBridgePipeName[] = L"\\\\.\\pipe\\AsusTweaks_OptBridge";
constexpr wchar_t kActionPipePrefix[] = L"\\\\.\\pipe\\AsusTweaks_Session_";
constexpr wchar_t kPowerSyncMutexName[] = L"Global\\AsusTweaks_PowerSyncOwner";
constexpr wchar_t kAsusHotkeyRegSubkey[] =
    L"SOFTWARE\\ASUS\\ASUS System Control Interface\\AsusOptimization\\ASUS Keyboard Hotkeys";
constexpr wchar_t kAcpiSimMsgName[] =
    L"ACPI Simulation through ATKHotkey from Application";
constexpr wchar_t kHControlClassName[] = L"HCONTROL";
constexpr wchar_t kControlWndClass[] = L"AsusTweaksControlWindowClass";

constexpr uint32_t kBridgeMagic = 0x41535555;  // 'ASUU' (v0.4.0 with op field)

// Bridge operations (Winlogon -> AsusOptimization)
constexpr uint32_t kBridgeOpNotify = 0;
constexpr uint32_t kBridgeOpToggleBatteryCare = 1;
constexpr uint32_t kBridgeOpToggleInstantFullCharge = 2;
constexpr uint32_t kBridgeOpSetBatteryHealth = 3;

// Verified ASUS SetBatteryHealthInternal mode constants (AsusOptimization.exe 2.1.78.0):
constexpr DWORD kBatteryHealthCareOn80 = 0x50;          // 80% cap (Battery Care ON, Instant Full-Charge OFF)
constexpr DWORD kBatteryHealthCareOff100 = 0x64;        // 100% full capacity (Battery Care OFF)
constexpr DWORD kBatteryHealthInstantFullCharge = 0x80; // Instant Full-Charge ON (100% for 24h auto-revert)
constexpr uint32_t kActionMagic = 0x41535541;  // 'ASUA'

// Verified ASUS CheckNotification notify codes (from AsusOptimization.exe 2.1.78.0):
constexpr uint32_t kNotifyFanMode = 0x9D;      // 0=cycle+OSD, 0x80+m=set silent, 0x200+m=set+OSD
constexpr uint32_t kNotifyKbBacklight = 0xC7;  // 0=cycle+OSD, 0x80+lvl=set silent, 0x100+lvl=set+OSD
constexpr uint32_t kNotifyFnLock = 0x4E;       // 0=toggle+OSD, 1=toggle silent

// Verified ASUS VivoBook fan mode values (QuietFan / QuietFanDC registry & DEVS 0x00110019):
constexpr int kAsusModeStandard = 0;
constexpr int kAsusModeWhisper = 1;
constexpr int kAsusModePerformance = 2;
constexpr int kAsusModeFullSpeed = 3;

// Windows Power Mode overlay GUIDs:
// Best power efficiency: {961cc777-2547-4f9d-8174-7d86181b8a7a}
constexpr GUID kOverlayBetterBattery = {
    0x961cc777, 0x2547, 0x4f9d, {0x81, 0x74, 0x7d, 0x86, 0x18, 0x1b, 0x8a, 0x7a}};
// Balanced: {00000000-0000-0000-0000-000000000000}
constexpr GUID kOverlayBalanced = {
    0x00000000, 0x0000, 0x0000, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}};
// Best performance: {ded574b5-45a0-4f42-8737-46345c09c238}
constexpr GUID kOverlayBestPerformance = {
    0xded574b5, 0x45a0, 0x4f42, {0x87, 0x37, 0x46, 0x34, 0x5c, 0x09, 0xc2, 0x38}};
// Sentinel GUID for undocumented PowerGetUserConfigured{AC,DC}PowerMode outputs:
constexpr GUID kGuidSentinel = {
    0xffffffff, 0xffff, 0xffff, {0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff}};

// Hotkey IDs (Winlogon worker thread)
constexpr int kHotkeyIdCyclePerf = 0x5A00;
constexpr int kHotkeyIdCycleKb = 0x5A01;
constexpr int kHotkeyIdToggleFnLock = 0x5A02;
constexpr int kHotkeyIdToggleBatteryCare = 0x5A03;
constexpr int kHotkeyIdToggleInstantFullCharge = 0x5A04;

// Custom worker messages
constexpr UINT kMsgReloadSettings = WM_APP + 1;
constexpr UINT kMsgPowerOverlayChanged = WM_APP + 2;
constexpr UINT kMsgAsusRegChanged = WM_APP + 3;
constexpr UINT kMsgExecuteRemapAction = WM_APP + 4;

enum class ProcessRole {
    Unknown,
    Winlogon,
    AsusOptimization,
};

enum class RemapActionType : uint32_t {
    PassThrough = 0,
    Disable = 1,
    AsusNotify = 2,
    SendHotkey = 3,
    LaunchCommand = 4,
    ToggleBatteryCare = 5,
    ToggleInstantFullCharge = 6,
};

struct BridgeRequest {
    uint32_t magic;
    uint32_t op;
    uint32_t notifyCode;
    uint32_t param;
};

struct BridgeResponse {
    uint32_t status;  // 1 = dispatched, 0 = failed
};

struct WinlogonActionRequest {
    uint32_t magic;
    uint32_t actionType;  // RemapActionType::SendHotkey or LaunchCommand
    wchar_t target[512];
};

struct WinlogonActionResponse {
    uint32_t status;  // 1 = accepted/executed, 0 = failed
};

struct HotkeySpec {
    UINT modifiers = 0;
    UINT vk = 0;
    bool valid = false;
    std::wstring text;
};

struct RemapRule {
    uint32_t sourceCode = 0;
    RemapActionType action = RemapActionType::PassThrough;
    uint32_t targetNotifyCode = 0;
    uint32_t targetNotifyParam = 0;
    std::wstring targetText;
};

struct ModSettings {
    bool syncPowerMode = true;
    bool showOsdOnPowerSync = true;
    bool showOsdOnHotkeys = true;

    std::wstring cyclePerfModeHotkey = L"Win+Shift+F";
    std::wstring cycleKbBacklightHotkey = L"Win+Shift+K";
    std::wstring toggleFnLockHotkey = L"Win+Shift+Esc";
    std::wstring toggleBatteryCareHotkey;
    std::wstring toggleInstantFullChargeHotkey;

    bool logIncomingNotifyCodes = false;
    std::vector<RemapRule> remaps;
};

// ============================================================================
// Global State
// ============================================================================

ProcessRole g_role = ProcessRole::Unknown;
CRITICAL_SECTION g_settingsLock;
bool g_settingsLockInit = false;
ModSettings g_settings;
wh_common::HookDrainState g_hookDrain;
wh_common::FileLogger g_fileLogger;

std::atomic<bool> g_stopping{false};

// AsusOptimization.exe bridge & hook state
using CheckNotificationFn = void(__fastcall*)(DWORD dwNotifyCode, DWORD dwParam, DWORD dwFromBios);
CheckNotificationFn g_pCheckNotification = nullptr;
CheckNotificationFn g_origCheckNotification = nullptr;
bool g_checkNotificationHooked = false;

using GetBatteryHealthModeFn = int(__fastcall*)(char* outStatusStr);
using SetBatteryHealthFn = BOOL(__fastcall*)(DWORD mode, DWORD fromApp);
using NotifyBatteryHealthFn = void(__fastcall*)();
GetBatteryHealthModeFn g_pGetBatteryHealthMode = nullptr;
SetBatteryHealthFn g_pSetBatteryHealth = nullptr;
NotifyBatteryHealthFn g_pNotifyBatteryHealth1 = nullptr;
NotifyBatteryHealthFn g_pNotifyBatteryHealth2 = nullptr;
HANDLE g_bridgeThread = nullptr;
HANDLE g_bridgeStopEvent = nullptr;

// Winlogon.exe worker & action-pipe state
HANDLE g_workerThread = nullptr;
DWORD g_workerThreadId = 0;
HANDLE g_actionPipeThread = nullptr;
HANDLE g_actionPipeStopEvent = nullptr;
HANDLE g_regWatchThread = nullptr;
HANDLE g_regWatchStopEvent = nullptr;
std::atomic<HWND> g_controlHwnd{nullptr};
HANDLE g_powerSyncMutex = nullptr;
bool g_ownsPowerSync = false;
PVOID g_effectivePowerReg = nullptr;

// Anti-loop sync state (guarded on worker thread + atomic timestamps)
std::atomic<ULONGLONG> g_suppressWinToAsusUntil{0};
std::atomic<ULONGLONG> g_suppressAsusToWinUntil{0};
std::atomic<int> g_lastSyncedAsusMode{-1};

// ============================================================================
// Logging
// ============================================================================

void ModLog(const wchar_t* fmt, ...) {
    wchar_t body[1024];
    va_list args;
    va_start(args, fmt);
    _vsnwprintf_s(body, _countof(body), _TRUNCATE, fmt, args);
    va_end(args);

    Wh_Log(L"%ls %ls", kModTag, body);
    if (g_fileLogger.IsEnabled()) {
        g_fileLogger.WriteMessage(__LINE__, __func__, body);
    }
}

// ============================================================================
// String & Code Parsing Helpers
// ============================================================================

std::wstring TrimWide(const std::wstring& s) {
    size_t start = 0;
    while (start < s.size() && iswspace(s[start])) ++start;
    size_t end = s.size();
    while (end > start && iswspace(s[end - 1])) --end;
    return s.substr(start, end - start);
}

std::wstring ToUpperWide(const std::wstring& s) {
    std::wstring out = s;
    for (wchar_t& ch : out) {
        ch = static_cast<wchar_t>(towupper(ch));
    }
    return out;
}

bool ParseHexOrDecUint32(const std::wstring& raw, uint32_t* outVal, bool defaultHex) {
    if (!outVal) return false;
    std::wstring s = TrimWide(raw);
    if (s.empty()) return false;

    int base = defaultHex ? 16 : 10;
    if (s.size() > 2 && s[0] == L'0' && (s[1] == L'x' || s[1] == L'X')) {
        base = 16;
        s = s.substr(2);
    }
    if (s.empty()) return false;

    wchar_t* endPtr = nullptr;
    unsigned long val = wcstoul(s.c_str(), &endPtr, base);
    if (!endPtr || *endPtr != L'\0') {
        return false;
    }
    *outVal = static_cast<uint32_t>(val);
    return true;
}

bool ParseAsusNotifyCode(const std::wstring& raw, uint32_t* outCode) {
    if (!outCode) return false;
    std::wstring tok = ToUpperWide(TrimWide(raw));
    if (tok.empty()) return false;

    if (tok == L"FANMODE" || tok == L"FNF" || tok == L"FN+F" || tok == L"PERFMODE" || tok == L"PERFORMANCE") {
        *outCode = 0x9D;
        return true;
    }
    if (tok == L"KBBACKLIGHT" || tok == L"KEYBDBACKLIGHT" || tok == L"KBLIGHT") {
        *outCode = 0xC7;
        return true;
    }
    if (tok == L"KBBACKLIGHTUP" || tok == L"KBLIGHTUP") {
        *outCode = 0xC4;
        return true;
    }
    if (tok == L"KBBACKLIGHTDOWN" || tok == L"KBLIGHTDOWN") {
        *outCode = 0xC5;
        return true;
    }
    if (tok == L"FNLOCK" || tok == L"FN+ESC" || tok == L"FNSWITCH") {
        *outCode = 0x4E;
        return true;
    }
    if (tok == L"MICMUTE" || tok == L"MIC") {
        *outCode = 0x7C;
        return true;
    }
    if (tok == L"CAMERA" || tok == L"WEBCAM") {
        *outCode = 0x85;
        return true;
    }
    if (tok == L"TOUCHPAD" || tok == L"TP") {
        *outCode = 0x6B;
        return true;
    }
    if (tok == L"MYASUS") {
        *outCode = 0x86;
        return true;
    }
    if (tok == L"SPLENDID") {
        *outCode = 0xBA;
        return true;
    }
    if (tok == L"AIRPLANE") {
        *outCode = 0x88;
        return true;
    }
    if (tok == L"SCREENOFF" || tok == L"DISPLAYOFF") {
        *outCode = 0x35;
        return true;
    }
    if (tok == L"SCREENPAD") {
        *outCode = 0x6A;
        return true;
    }
    if (tok == L"SCREENXPERT") {
        *outCode = 0x5F;
        return true;
    }
    if (tok == L"SLEEP") {
        *outCode = 0x6C;
        return true;
    }
    if (tok == L"BLUETOOTH" || tok == L"BT") {
        *outCode = 0x89;
        return true;
    }
    if (tok == L"CALCULATOR" || tok == L"CALC") {
        *outCode = 0xB5;
        return true;
    }
    if (tok == L"AINOISEOUT" || tok == L"NOISECANCELPLAYBACK" || tok == L"AINOISEPLAYBACK") {
        *outCode = 0xCA;
        return true;
    }
    if (tok == L"AINOISEIN" || tok == L"NOISECANCELMIC" || tok == L"AINOISERECORDING") {
        *outCode = 0xCB;
        return true;
    }
    if (tok == L"SNIPPINGTOOL" || tok == L"SNIP") {
        *outCode = 0x2A;
        return true;
    }
    if (tok == L"EMOJI") {
        *outCode = 0x7E;
        return true;
    }
    if (tok == L"ARROWSWITCH") {
        *outCode = 0x4B;
        return true;
    }
    if (tok == L"SYSINFO" || tok == L"SYSTEMINFO") {
        *outCode = 0x8F;
        return true;
    }
    if (tok == L"GEMINI" || tok == L"INTELLIGENTPOWER") {
        *outCode = 0x4C;
        return true;
    }
    if (tok == L"FN1" || tok == L"FN+1" || tok == L"CUSTOM1") {
        *outCode = 0x61;
        return true;
    }
    if (tok == L"FN2" || tok == L"FN+2" || tok == L"CUSTOM2") {
        *outCode = 0x62;
        return true;
    }
    if (tok == L"FN3" || tok == L"FN+3" || tok == L"CUSTOM3") {
        *outCode = 0x63;
        return true;
    }
    if (tok == L"FN4" || tok == L"FN+4" || tok == L"CUSTOM4") {
        *outCode = 0x64;
        return true;
    }

    // Custom F1..F12 keys: FnF1..FnF12, Fn+F1..Fn+F12, CustomF1..CustomF12 -> 0x10..0x1B
    {
        std::wstring fNum;
        if (tok.rfind(L"FN+F", 0) == 0) {
            fNum = tok.substr(4);
        } else if (tok.rfind(L"FNF", 0) == 0 && tok.size() > 3) {
            fNum = tok.substr(3);
        } else if (tok.rfind(L"CUSTOMF", 0) == 0) {
            fNum = tok.substr(7);
        }
        if (!fNum.empty()) {
            uint32_t n = 0;
            if (ParseHexOrDecUint32(fNum, &n, false) && n >= 1 && n <= 12) {
                *outCode = 0x10u + (n - 1u);
                return true;
            }
        }
    }

    return ParseHexOrDecUint32(tok, outCode, true);
}

const wchar_t* DescribeAsusNotifyCode(uint32_t code) {
    switch (code) {
        case 0x10: return L"Fn+F1 / CustomF1";
        case 0x11: return L"Fn+F2 / CustomF2";
        case 0x12: return L"Fn+F3 / CustomF3";
        case 0x13: return L"Fn+F4 / CustomF4";
        case 0x14: return L"Fn+F5 / CustomF5";
        case 0x15: return L"Fn+F6 / CustomF6";
        case 0x16: return L"Fn+F7 / CustomF7";
        case 0x17: return L"Fn+F8 / CustomF8";
        case 0x18: return L"Fn+F9 / CustomF9";
        case 0x19: return L"Fn+F10 / CustomF10";
        case 0x1A: return L"Fn+F11 / CustomF11";
        case 0x1B: return L"Fn+F12 / CustomF12";
        case 0x2A: return L"SnippingTool";
        case 0x35: return L"ScreenOff";
        case 0x4B: return L"ArrowSwitch";
        case 0x4C: return L"Gemini / IntelligentPower";
        case 0x4E: return L"FnLock / Fn+Esc";
        case 0x5F: return L"ScreenXpert";
        case 0x61: return L"Fn+1 / Custom1";
        case 0x62: return L"Fn+2 / Custom2";
        case 0x63: return L"Fn+3 / Custom3";
        case 0x64: return L"Fn+4 / Custom4";
        case 0x6A: return L"ScreenPad";
        case 0x6B: return L"Touchpad";
        case 0x6C: return L"Sleep";
        case 0x7C: return L"MicMute";
        case 0x7E: return L"Emoji";
        case 0x85: return L"Camera";
        case 0x86: return L"MyAsus";
        case 0x88: return L"Airplane";
        case 0x89: return L"Bluetooth";
        case 0x8F: return L"SysInfo";
        case 0x9D: return L"FanMode / Fn+F";
        case 0xB5: return L"Calculator";
        case 0xBA: return L"Splendid";
        case 0xC4: return L"KbBacklightUp";
        case 0xC5: return L"KbBacklightDown";
        case 0xC7: return L"KbBacklight";
        case 0xCA: return L"AiNoiseOut";
        case 0xCB: return L"AiNoiseIn";
        default:   return nullptr;
    }
}

bool ParseAsusNotifyTarget(const std::wstring& raw, uint32_t* outCode, uint32_t* outParam) {
    if (!outCode || !outParam) return false;
    std::wstring s = TrimWide(raw);
    if (s.empty()) return false;

    size_t colon = s.find(L':');
    std::wstring codePart = (colon == std::wstring::npos) ? s : s.substr(0, colon);
    std::wstring paramPart = (colon == std::wstring::npos) ? L"" : s.substr(colon + 1);

    if (!ParseAsusNotifyCode(codePart, outCode)) {
        return false;
    }
    *outParam = 0;
    if (!TrimWide(paramPart).empty()) {
        if (!ParseHexOrDecUint32(paramPart, outParam, true)) {
            return false;
        }
    }
    return true;
}

RemapActionType ParseRemapActionType(const std::wstring& raw) {
    std::wstring tok = ToUpperWide(TrimWide(raw));
    if (tok == L"DISABLE" || tok == L"SWALLOW" || tok == L"NONE") {
        return RemapActionType::Disable;
    }
    if (tok == L"ASUSNOTIFY" || tok == L"ASUS") {
        return RemapActionType::AsusNotify;
    }
    if (tok == L"SENDHOTKEY" || tok == L"HOTKEY") {
        return RemapActionType::SendHotkey;
    }
    if (tok == L"LAUNCHCOMMAND" || tok == L"LAUNCH" || tok == L"COMMAND") {
        return RemapActionType::LaunchCommand;
    }
    if (tok == L"TOGGLEBATTERYCARE" || tok == L"BATTERYCARE") {
        return RemapActionType::ToggleBatteryCare;
    }
    if (tok == L"TOGGLEINSTANTFULLCHARGE" || tok == L"INSTANTFULLCHARGE" || tok == L"FULLCHARGE") {
        return RemapActionType::ToggleInstantFullCharge;
    }
    return RemapActionType::PassThrough;
}

// ============================================================================
// Settings Helpers
// ============================================================================

std::wstring ReadRawStringSetting(const wchar_t* name) {
    PCWSTR val = Wh_GetStringSetting(name);
    std::wstring result = val ? std::wstring(val) : std::wstring();
    if (val) {
        Wh_FreeStringSetting(val);
    }
    return result;
}

std::wstring ReadIndexedStringSetting(const wchar_t* fmt, int index) {
    PCWSTR val = Wh_GetStringSetting(fmt, index);
    std::wstring result = val ? std::wstring(val) : std::wstring();
    if (val) {
        Wh_FreeStringSetting(val);
    }
    return result;
}

void LoadSettings() {
    ModSettings s;
    s.syncPowerMode = Wh_GetIntSetting(L"syncPowerMode") != 0;
    s.showOsdOnPowerSync = Wh_GetIntSetting(L"showOsdOnPowerSync") != 0;
    s.showOsdOnHotkeys = Wh_GetIntSetting(L"showOsdOnHotkeys") != 0;

    s.cyclePerfModeHotkey = ReadRawStringSetting(L"hotkeys.cyclePerfMode");
    s.cycleKbBacklightHotkey = ReadRawStringSetting(L"hotkeys.cycleKbBacklight");
    s.toggleFnLockHotkey = ReadRawStringSetting(L"hotkeys.toggleFnLock");
    s.toggleBatteryCareHotkey = ReadRawStringSetting(L"hotkeys.toggleBatteryCare");
    s.toggleInstantFullChargeHotkey = ReadRawStringSetting(L"hotkeys.toggleInstantFullCharge");

    s.logIncomingNotifyCodes = Wh_GetIntSetting(L"diagnostics.logIncomingNotifyCodes") != 0;

    for (int i = 0; i < 64; ++i) {
        std::wstring actionStr = ReadIndexedStringSetting(L"remaps[%d].action", i);
        std::wstring srcStr = ReadIndexedStringSetting(L"remaps[%d].sourceCode", i);
        std::wstring tgtStr = ReadIndexedStringSetting(L"remaps[%d].target", i);
        if (actionStr.empty() && srcStr.empty() && tgtStr.empty()) {
            break;
        }
        uint32_t srcCode = 0;
        if (!ParseAsusNotifyCode(srcStr, &srcCode)) {
            continue;
        }
        RemapRule rule;
        rule.sourceCode = srcCode;
        rule.action = ParseRemapActionType(actionStr);
        rule.targetText = TrimWide(tgtStr);

        if (rule.action == RemapActionType::AsusNotify) {
            if (!ParseAsusNotifyTarget(rule.targetText, &rule.targetNotifyCode, &rule.targetNotifyParam)) {
                ModLog(L"Ignoring invalid asusNotify remap target '%ls' for source 0x%02lX",
                       rule.targetText.c_str(), static_cast<unsigned long>(srcCode));
                continue;
            }
        } else if ((rule.action == RemapActionType::SendHotkey ||
                    rule.action == RemapActionType::LaunchCommand) &&
                   rule.targetText.empty()) {
            continue;
        }
        s.remaps.push_back(std::move(rule));
    }

    EnterCriticalSection(&g_settingsLock);
    g_settings = std::move(s);
    LeaveCriticalSection(&g_settingsLock);

    wh_common::LoadWindhawkFileLoggerSettings(g_fileLogger);
}

ModSettings GetSettingsCopy() {
    EnterCriticalSection(&g_settingsLock);
    ModSettings copy = g_settings;
    LeaveCriticalSection(&g_settingsLock);
    return copy;
}

ProcessRole DetectProcessRole() {
    wchar_t path[MAX_PATH] = {};
    DWORD len = GetModuleFileNameW(nullptr, path, _countof(path));
    if (len == 0 || len >= _countof(path)) {
        return ProcessRole::Unknown;
    }
    const wchar_t* base = wcsrchr(path, L'\\');
    base = base ? (base + 1) : path;
    if (_wcsicmp(base, L"winlogon.exe") == 0) {
        return ProcessRole::Winlogon;
    }
    if (_wcsicmp(base, L"AsusOptimization.exe") == 0) {
        return ProcessRole::AsusOptimization;
    }
    return ProcessRole::Unknown;
}

// ============================================================================
// Role 1: AsusOptimization.exe — PE Resolution, CheckNotification Hook & Bridge
// ============================================================================

#if defined(_M_AMD64) || defined(__x86_64__)
void* ResolveFunctionByAsciiAnchor(const char* anchor, const wchar_t* label) {
    HMODULE hMod = GetModuleHandleW(nullptr);
    if (!hMod || !anchor || !*anchor) {
        return nullptr;
    }

    wh_common::pe::PeImageView pe;
    if (!pe.Init(hMod) ||
        pe.nt->FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64) {
        return nullptr;
    }

    const size_t anchorLen = std::strlen(anchor) + 1;  // includes NUL terminator

    const uint8_t* anchorAddr = nullptr;
    for (WORD i = 0; i < pe.numSections && !anchorAddr; ++i) {
        const IMAGE_SECTION_HEADER& sec = pe.sections[i];
        if ((sec.Characteristics & IMAGE_SCN_MEM_READ) == 0 ||
            (sec.Characteristics & IMAGE_SCN_MEM_EXECUTE) != 0) {
            continue;
        }
        const uint32_t secRva = sec.VirtualAddress;
        size_t secSize = sec.Misc.VirtualSize ? sec.Misc.VirtualSize : sec.SizeOfRawData;
        if (!pe.IsRvaInBounds(secRva, 1)) {
            continue;
        }
        if (secSize > pe.imageSize - static_cast<size_t>(secRva)) {
            secSize = pe.imageSize - static_cast<size_t>(secRva);
        }
        if (secSize < anchorLen) {
            continue;
        }
        const uint8_t* secStart = pe.base + secRva;
        for (size_t off = 0; off + anchorLen <= secSize; ++off) {
            if (std::memcmp(secStart + off, anchor, anchorLen) == 0) {
                anchorAddr = secStart + off;
                break;
            }
        }
    }

    if (!anchorAddr) {
        ModLog(L"PE resolve failed for %ls: anchor string not found", label);
        return nullptr;
    }

    // Scan all executable sections for RIP-relative LEA reg, [rip + disp32] targeting anchorAddr
    uint32_t xrefRva = 0;
    for (WORD i = 0; i < pe.numSections && xrefRva == 0; ++i) {
        const IMAGE_SECTION_HEADER& sec = pe.sections[i];
        if ((sec.Characteristics & IMAGE_SCN_MEM_EXECUTE) == 0) {
            continue;
        }
        const uint32_t secRva = sec.VirtualAddress;
        size_t secSize = sec.Misc.VirtualSize ? sec.Misc.VirtualSize : sec.SizeOfRawData;
        if (!pe.IsRvaInBounds(secRva, 7)) {
            continue;
        }
        if (secSize > pe.imageSize - static_cast<size_t>(secRva)) {
            secSize = pe.imageSize - static_cast<size_t>(secRva);
        }
        const uint8_t* codeStart = pe.base + secRva;
        for (size_t off = 0; off + 7 <= secSize; ++off) {
            const uint8_t rex = codeStart[off];
            if ((rex == 0x48 || rex == 0x4C) &&
                codeStart[off + 1] == 0x8D &&
                (codeStart[off + 2] & 0xC7) == 0x05) {
                int32_t disp = 0;
                std::memcpy(&disp, codeStart + off + 3, sizeof(disp));
                const uint8_t* target = codeStart + off + 7 + disp;
                if (target == anchorAddr) {
                    xrefRva = secRva + static_cast<uint32_t>(off);
                    break;
                }
            }
        }
    }

    if (xrefRva == 0) {
        ModLog(L"PE resolve failed for %ls: no RIP-relative xref", label);
        return nullptr;
    }

    const uint32_t fnRva = pe.ResolveChainedRootFunctionRva(xrefRva, 16);
    if (fnRva == 0 || !pe.IsRvaInBounds(fnRva, 1)) {
        ModLog(L"PE resolve failed for %ls: chained unwind root lookup returned 0", label);
        return nullptr;
    }

    ModLog(L"Resolved AsusOptimization!%ls at RVA 0x%08lX",
           label,
           static_cast<unsigned long>(fnRva));
    return const_cast<uint8_t*>(pe.base + fnRva);
}

CheckNotificationFn ResolveAsusCheckNotification() {
    return reinterpret_cast<CheckNotificationFn>(
        ResolveFunctionByAsciiAnchor(
            "CheckNotification, dwNotifyCode = 0x%x, dwParam = 0x%x",
            L"CheckNotification"));
}

void ResolveAsusBatteryHealthFunctions() {
    g_pGetBatteryHealthMode = reinterpret_cast<GetBatteryHealthModeFn>(
        ResolveFunctionByAsciiAnchor("1_%d_%d_%d", L"GetBatteryHealthMode"));
    g_pSetBatteryHealth = reinterpret_cast<SetBatteryHealthFn>(
        ResolveFunctionByAsciiAnchor("DeferredLimit from SetInternal", L"SetBatteryHealthInternal"));

    if (!g_pSetBatteryHealth) {
        return;
    }

    // Resolve the two post-set sync helpers (StartupTask/OSD & MyASUS UI) called right after
    // `call SetBatteryHealthInternal; test eax, eax; je ...; call Notify1; call Notify2`.
    HMODULE hMod = GetModuleHandleW(nullptr);
    if (!hMod) {
        return;
    }
    wh_common::pe::PeImageView pe;
    if (!pe.Init(hMod) ||
        pe.nt->FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64) {
        return;
    }

    const uint8_t* setFn = reinterpret_cast<const uint8_t*>(g_pSetBatteryHealth);
    for (WORD i = 0; i < pe.numSections; ++i) {
        const IMAGE_SECTION_HEADER& sec = pe.sections[i];
        if ((sec.Characteristics & IMAGE_SCN_MEM_EXECUTE) == 0) {
            continue;
        }
        const uint32_t secRva = sec.VirtualAddress;
        size_t secSize = sec.Misc.VirtualSize ? sec.Misc.VirtualSize : sec.SizeOfRawData;
        if (!pe.IsRvaInBounds(secRva, 20)) {
            continue;
        }
        if (secSize > pe.imageSize - static_cast<size_t>(secRva)) {
            secSize = pe.imageSize - static_cast<size_t>(secRva);
        }
        const uint8_t* textStart = pe.base + secRva;
        const uint8_t* textEnd = textStart + secSize;

        for (size_t off = 0; off + 20 <= secSize; ++off) {
            if (textStart[off] != 0xE8) {
                continue;
            }
            int32_t disp = 0;
            std::memcpy(&disp, textStart + off + 1, sizeof(disp));
            if (textStart + off + 5 + disp != setFn) {
                continue;
            }
            if (textStart[off + 5] == 0x85 && textStart[off + 6] == 0xC0 &&
                textStart[off + 7] == 0x74 && textStart[off + 9] == 0xE8 &&
                textStart[off + 14] == 0xE8) {
                int32_t d1 = 0, d2 = 0;
                std::memcpy(&d1, textStart + off + 10, sizeof(d1));
                std::memcpy(&d2, textStart + off + 15, sizeof(d2));
                const uint8_t* t1 = textStart + off + 14 + d1;
                const uint8_t* t2 = textStart + off + 19 + d2;
                if (t1 >= textStart && t1 < textEnd && t2 >= textStart && t2 < textEnd && t1 != t2) {
                    g_pNotifyBatteryHealth1 = reinterpret_cast<NotifyBatteryHealthFn>(const_cast<uint8_t*>(t1));
                    g_pNotifyBatteryHealth2 = reinterpret_cast<NotifyBatteryHealthFn>(const_cast<uint8_t*>(t2));
                    ModLog(L"Resolved BatteryHealth sync helpers at RVAs 0x%08lX, 0x%08lX",
                           static_cast<unsigned long>(t1 - pe.base),
                           static_cast<unsigned long>(t2 - pe.base));
                    return;
                }
            }
        }
    }
}
#else
CheckNotificationFn ResolveAsusCheckNotification() {
    ModLog(L"PE resolve skipped: offline x64 scanner is not supported on this architecture");
    return nullptr;
}
void ResolveAsusBatteryHealthFunctions() {}
#endif

bool ExecuteBatteryCareOperation(uint32_t op, uint32_t explicitMode) {
    if (!g_pGetBatteryHealthMode || !g_pSetBatteryHealth) {
        ModLog(L"Battery Care operation skipped: native BatteryHealth functions unavailable");
        return false;
    }

    char statusBuf[260] = {};
    int curLimit = g_pGetBatteryHealthMode(statusBuf);
    if (curLimit < 0) {
        ModLog(L"GetBatteryHealthMode returned unsupported (%d)", curLimit);
        return false;
    }

    int deferredActive = 0;
    int smartTier = 0;
    int smartActive = 0;
    bool hasDeferredFormat =
        (std::sscanf(statusBuf, "1_%d_%d_%d", &deferredActive, &smartTier, &smartActive) == 3);

    BOOL ok = FALSE;
    if (op == kBridgeOpToggleBatteryCare) {
        DWORD nextMode = (curLimit >= 100) ? kBatteryHealthCareOn80 : kBatteryHealthCareOff100;
        ok = g_pSetBatteryHealth(nextMode, 1);
        ModLog(L"Battery Care Mode -> %ls (prevLimit=%d, status='%hs', ok=%d)",
               (nextMode == kBatteryHealthCareOn80) ? L"ON (80%)" : L"OFF (100%)",
               curLimit, statusBuf, ok ? 1 : 0);
    } else if (op == kBridgeOpToggleInstantFullCharge) {
        if (hasDeferredFormat && deferredActive != 0) {
            ok = g_pSetBatteryHealth(kBatteryHealthCareOn80, 1);
            ModLog(L"Instant Full-Charge Mode -> OFF (restored 80%% cap, ok=%d)", ok ? 1 : 0);
        } else {
            if (curLimit >= 100) {
                g_pSetBatteryHealth(kBatteryHealthCareOn80, 1);
            }
            ok = g_pSetBatteryHealth(kBatteryHealthInstantFullCharge, 1);
            ModLog(L"Instant Full-Charge Mode -> ON (100%% for 24h, prevLimit=%d, status='%hs', ok=%d)",
                   curLimit, statusBuf, ok ? 1 : 0);
        }
    } else if (op == kBridgeOpSetBatteryHealth) {
        ok = g_pSetBatteryHealth(explicitMode, 1);
        ModLog(L"SetBatteryHealth(0x%lX) (prevLimit=%d, ok=%d)",
               static_cast<unsigned long>(explicitMode), curLimit, ok ? 1 : 0);
    } else {
        return false;
    }

    if (ok) {
        if (g_pNotifyBatteryHealth1) {
            g_pNotifyBatteryHealth1();
        }
        if (g_pNotifyBatteryHealth2) {
            g_pNotifyBatteryHealth2();
        }
    }
    return ok != FALSE;
}

bool IsPipeServerLocalSystem(HANDLE hPipe) {
    using GetNamedPipeServerProcessId_t = BOOL(WINAPI*)(HANDLE, PULONG);
    static auto pGetServerPid = reinterpret_cast<GetNamedPipeServerProcessId_t>(
        GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "GetNamedPipeServerProcessId"));
    if (!pGetServerPid) {
        return false;
    }
    ULONG serverPid = 0;
    if (!pGetServerPid(hPipe, &serverPid) || serverPid == 0) {
        return false;
    }
    HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, serverPid);
    if (!hProc) {
        return false;
    }
    HANDLE hToken = nullptr;
    BOOL opened = OpenProcessToken(hProc, TOKEN_QUERY, &hToken);
    CloseHandle(hProc);
    if (!opened || !hToken) {
        return false;
    }
    DWORD needed = 0;
    GetTokenInformation(hToken, TokenUser, nullptr, 0, &needed);
    bool isSystem = false;
    if (needed > 0 && needed <= 4096) {
        std::vector<BYTE> buf(needed);
        if (GetTokenInformation(hToken, TokenUser, buf.data(), needed, &needed)) {
            const auto* user = reinterpret_cast<const TOKEN_USER*>(buf.data());
            if (user && user->User.Sid) {
                isSystem = IsWellKnownSid(user->User.Sid, WinLocalSystemSid) != FALSE;
            }
        }
    }
    CloseHandle(hToken);
    return isSystem;
}

void CancelAndDrainOverlapped(HANDLE hPipe, OVERLAPPED* ov) {
    CancelIoEx(hPipe, ov);
    DWORD dummy = 0;
    GetOverlappedResult(hPipe, ov, &dummy, TRUE);
}

void InvokeOriginalCheckNotification(DWORD dwNotifyCode, DWORD dwParam, DWORD dwFromBios) {
    CheckNotificationFn fn = g_origCheckNotification ? g_origCheckNotification : g_pCheckNotification;
    if (fn) {
        fn(dwNotifyCode, dwParam, dwFromBios);
    }
}

// Finds the currently active interactive session ID (works for both Console and RDP).
DWORD GetActiveInteractiveSessionId() {
    WTS_SESSION_INFOW* sessions = nullptr;
    DWORD count = 0;
    if (WTSEnumerateSessionsW(WTS_CURRENT_SERVER_HANDLE, 0, 1, &sessions, &count) && sessions) {
        DWORD activeSid = 0xFFFFFFFFu;
        for (DWORD i = 0; i < count; ++i) {
            if (sessions[i].State == WTSActive && sessions[i].SessionId != 0) {
                activeSid = sessions[i].SessionId;
                break;
            }
        }
        WTSFreeMemory(sessions);
        if (activeSid != 0xFFFFFFFFu) {
            return activeSid;
        }
    }
    return WTSGetActiveConsoleSessionId();
}

bool SendWinlogonAction(RemapActionType actionType, const std::wstring& target) {
    DWORD sid = GetActiveInteractiveSessionId();
    if (sid == 0xFFFFFFFFu || sid == 0) {
        ModLog(L"Cannot dispatch remapped action: no active interactive session");
        return false;
    }

    wchar_t pipeName[128] = {};
    _snwprintf_s(pipeName, _countof(pipeName), _TRUNCATE, L"%ls%lu",
                 kActionPipePrefix, static_cast<unsigned long>(sid));

    HANDLE hPipe = INVALID_HANDLE_VALUE;
    for (int attempt = 0; attempt < 2; ++attempt) {
        hPipe = CreateFileW(
            pipeName,
            GENERIC_READ | GENERIC_WRITE,
            0,
            nullptr,
            OPEN_EXISTING,
            SECURITY_SQOS_PRESENT | SECURITY_ANONYMOUS,
            nullptr);
        if (hPipe != INVALID_HANDLE_VALUE) {
            break;
        }
        if (GetLastError() == ERROR_PIPE_BUSY) {
            WaitNamedPipeW(pipeName, 250);
        } else {
            break;
        }
    }

    if (hPipe == INVALID_HANDLE_VALUE) {
        ModLog(L"Failed to connect to Winlogon action pipe '%ls' (err=%lu)",
               pipeName, static_cast<unsigned long>(GetLastError()));
        return false;
    }

    if (!IsPipeServerLocalSystem(hPipe)) {
        ModLog(L"Refusing Winlogon action pipe '%ls': server process is not LocalSystem", pipeName);
        CloseHandle(hPipe);
        return false;
    }

    DWORD mode = PIPE_READMODE_MESSAGE;
    SetNamedPipeHandleState(hPipe, &mode, nullptr, nullptr);

    WinlogonActionRequest req = {};
    req.magic = kActionMagic;
    req.actionType = static_cast<uint32_t>(actionType);
    wcsncpy_s(req.target, _countof(req.target), target.c_str(), _TRUNCATE);

    WinlogonActionResponse resp = {0};
    DWORD bytesRead = 0;
    BOOL ok = TransactNamedPipe(
        hPipe,
        &req,
        sizeof(req),
        &resp,
        sizeof(resp),
        &bytesRead,
        nullptr);
    CloseHandle(hPipe);

    return ok && bytesRead == sizeof(resp) && resp.status == 1;
}

void __fastcall HookedCheckNotification(DWORD dwNotifyCode, DWORD dwParam, DWORD dwFromBios) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    if (guard.IsUnloading() || g_stopping.load(std::memory_order_acquire)) {
        InvokeOriginalCheckNotification(dwNotifyCode, dwParam, dwFromBios);
        return;
    }

    bool logIncoming = false;
    bool hasRule = false;
    RemapRule matched;

    if (g_settingsLockInit) {
        EnterCriticalSection(&g_settingsLock);
        logIncoming = g_settings.logIncomingNotifyCodes;
        if (dwFromBios != 0) {
            for (const auto& rule : g_settings.remaps) {
                if (rule.sourceCode == dwNotifyCode) {
                    matched = rule;
                    hasRule = true;
                    break;
                }
            }
        }
        LeaveCriticalSection(&g_settingsLock);
    }

    if (logIncoming) {
        const wchar_t* label = DescribeAsusNotifyCode(dwNotifyCode);
        if (label) {
            ModLog(L"Incoming CheckNotification(code=0x%02lX [%ls], param=0x%lX, fromBios=%lu)",
                   static_cast<unsigned long>(dwNotifyCode),
                   label,
                   static_cast<unsigned long>(dwParam),
                   static_cast<unsigned long>(dwFromBios));
        } else {
            ModLog(L"Incoming CheckNotification(code=0x%02lX, param=0x%lX, fromBios=%lu)",
                   static_cast<unsigned long>(dwNotifyCode),
                   static_cast<unsigned long>(dwParam),
                   static_cast<unsigned long>(dwFromBios));
        }
    }

    if (!hasRule || matched.action == RemapActionType::PassThrough) {
        InvokeOriginalCheckNotification(dwNotifyCode, dwParam, dwFromBios);
        return;
    }

    switch (matched.action) {
        case RemapActionType::Disable:
            ModLog(L"Remap 0x%02lX -> Disable (swallowed)",
                   static_cast<unsigned long>(dwNotifyCode));
            return;

        case RemapActionType::AsusNotify:
            ModLog(L"Remap 0x%02lX -> AsusNotify(0x%02lX, 0x%lX)",
                   static_cast<unsigned long>(dwNotifyCode),
                   static_cast<unsigned long>(matched.targetNotifyCode),
                   static_cast<unsigned long>(matched.targetNotifyParam));
            InvokeOriginalCheckNotification(matched.targetNotifyCode, matched.targetNotifyParam, dwFromBios);
            return;

        case RemapActionType::SendHotkey: {
            bool ok = SendWinlogonAction(RemapActionType::SendHotkey, matched.targetText);
            ModLog(L"Remap 0x%02lX -> SendHotkey '%ls' (ok=%d)",
                   static_cast<unsigned long>(dwNotifyCode),
                   matched.targetText.c_str(),
                   ok ? 1 : 0);
            return;
        }

        case RemapActionType::LaunchCommand: {
            bool ok = SendWinlogonAction(RemapActionType::LaunchCommand, matched.targetText);
            ModLog(L"Remap 0x%02lX -> LaunchCommand '%ls' (ok=%d)",
                   static_cast<unsigned long>(dwNotifyCode),
                   matched.targetText.c_str(),
                   ok ? 1 : 0);
            return;
        }

        case RemapActionType::ToggleBatteryCare: {
            bool ok = ExecuteBatteryCareOperation(kBridgeOpToggleBatteryCare, 0);
            ModLog(L"Remap 0x%02lX -> ToggleBatteryCare (ok=%d)",
                   static_cast<unsigned long>(dwNotifyCode),
                   ok ? 1 : 0);
            return;
        }

        case RemapActionType::ToggleInstantFullCharge: {
            bool ok = ExecuteBatteryCareOperation(kBridgeOpToggleInstantFullCharge, 0);
            ModLog(L"Remap 0x%02lX -> ToggleInstantFullCharge (ok=%d)",
                   static_cast<unsigned long>(dwNotifyCode),
                   ok ? 1 : 0);
            return;
        }

        default:
            InvokeOriginalCheckNotification(dwNotifyCode, dwParam, dwFromBios);
            return;
    }
}

DWORD WINAPI AsusBridgeThreadProc(LPVOID) {
    // Allow SYSTEM and Built-in Administrators to connect to the bridge pipe.
    PSECURITY_DESCRIPTOR pSd = nullptr;
    SECURITY_ATTRIBUTES sa = {};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = FALSE;
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(
            L"D:(A;;GA;;;SY)(A;;GA;;;BA)", SDDL_REVISION_1, &pSd, nullptr) ||
        !pSd) {
        ModLog(L"Bridge pipe SDDL creation failed (err=%lu); refusing to expose unsecured pipe",
               static_cast<unsigned long>(GetLastError()));
        return 0;
    }
    sa.lpSecurityDescriptor = pSd;

    HANDLE hConnectEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!hConnectEvent) {
        LocalFree(pSd);
        return 0;
    }

    auto createPipeInstance = [&](bool firstInstance) -> HANDLE {
        return CreateNamedPipeW(
            kBridgePipeName,
            PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED |
                (firstInstance ? FILE_FLAG_FIRST_PIPE_INSTANCE : 0),
            PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT,
            PIPE_UNLIMITED_INSTANCES,
            sizeof(BridgeResponse),
            sizeof(BridgeRequest),
            2000,
            &sa);
    };

    ModLog(L"AsusOptimization bridge pipe listening on %ls", kBridgePipeName);

    HANDLE hPipe = createPipeInstance(true);
    while (!g_stopping.load(std::memory_order_acquire)) {
        if (hPipe == INVALID_HANDLE_VALUE) {
            ModLog(L"CreateNamedPipeW failed (err=%lu)", static_cast<unsigned long>(GetLastError()));
            if (WaitForSingleObject(g_bridgeStopEvent, 1000) == WAIT_OBJECT_0) {
                break;
            }
            hPipe = createPipeInstance(true);
            continue;
        }

        ResetEvent(hConnectEvent);
        OVERLAPPED ov = {};
        ov.hEvent = hConnectEvent;

        BOOL connected = ConnectNamedPipe(hPipe, &ov);
        if (!connected) {
            DWORD err = GetLastError();
            if (err == ERROR_IO_PENDING) {
                HANDLE waits[2] = {g_bridgeStopEvent, hConnectEvent};
                DWORD waitRes = WaitForMultipleObjects(2, waits, FALSE, INFINITE);
                if (waitRes == WAIT_OBJECT_0) {
                    CancelAndDrainOverlapped(hPipe, &ov);
                    CloseHandle(hPipe);
                    hPipe = INVALID_HANDLE_VALUE;
                    break;
                }
                DWORD dummy = 0;
                connected = GetOverlappedResult(hPipe, &ov, &dummy, FALSE);
            } else if (err == ERROR_PIPE_CONNECTED) {
                connected = TRUE;
            }
        }

        // Pre-create next listening instance before closing the current one so
        // there is no gap where another process can squat the pipe name.
        HANDLE hNextPipe = g_stopping.load(std::memory_order_acquire)
                               ? INVALID_HANDLE_VALUE
                               : createPipeInstance(false);

        if (connected && !g_stopping.load(std::memory_order_acquire)) {
            BridgeRequest req = {};
            DWORD bytesRead = 0;
            OVERLAPPED readOv = {};
            readOv.hEvent = hConnectEvent;
            ResetEvent(hConnectEvent);

            BOOL ok = ReadFile(hPipe, &req, sizeof(req), &bytesRead, &readOv);
            if (!ok && GetLastError() == ERROR_IO_PENDING) {
                HANDLE waits[2] = {g_bridgeStopEvent, hConnectEvent};
                if (WaitForMultipleObjects(2, waits, FALSE, 2000) == WAIT_OBJECT_0 + 1) {
                    ok = GetOverlappedResult(hPipe, &readOv, &bytesRead, FALSE);
                } else {
                    CancelAndDrainOverlapped(hPipe, &readOv);
                    ok = FALSE;
                }
            }

            BridgeResponse resp = {0};
            if (ok && bytesRead == sizeof(req) && req.magic == kBridgeMagic) {
                HRESULT hrCo = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
                if (req.op == kBridgeOpNotify && g_pCheckNotification) {
                    ModLog(L"Bridge dispatch CheckNotification(0x%02lX, 0x%lX, 0)",
                           static_cast<unsigned long>(req.notifyCode),
                           static_cast<unsigned long>(req.param));
                    InvokeOriginalCheckNotification(req.notifyCode, req.param, 0);
                    resp.status = 1;
                } else if (req.op == kBridgeOpToggleBatteryCare ||
                           req.op == kBridgeOpToggleInstantFullCharge ||
                           req.op == kBridgeOpSetBatteryHealth) {
                    resp.status = ExecuteBatteryCareOperation(req.op, req.param) ? 1u : 0u;
                }
                if (SUCCEEDED(hrCo)) {
                    CoUninitialize();
                }
            }

            DWORD bytesWritten = 0;
            OVERLAPPED writeOv = {};
            writeOv.hEvent = hConnectEvent;
            ResetEvent(hConnectEvent);
            if (!WriteFile(hPipe, &resp, sizeof(resp), &bytesWritten, &writeOv) &&
                GetLastError() == ERROR_IO_PENDING) {
                HANDLE waits[2] = {g_bridgeStopEvent, hConnectEvent};
                if (WaitForMultipleObjects(2, waits, FALSE, 1000) == WAIT_OBJECT_0 + 1) {
                    GetOverlappedResult(hPipe, &writeOv, &bytesWritten, FALSE);
                } else {
                    CancelAndDrainOverlapped(hPipe, &writeOv);
                }
            }
            FlushFileBuffers(hPipe);
            DisconnectNamedPipe(hPipe);
        }

        CloseHandle(hPipe);
        hPipe = hNextPipe;
    }

    if (hPipe != INVALID_HANDLE_VALUE) {
        CloseHandle(hPipe);
    }
    CloseHandle(hConnectEvent);
    LocalFree(pSd);
    return 0;
}

// ============================================================================
// Role 2: Winlogon.exe — Bridge Client, Registry State, Power Sync & Actions
// ============================================================================

bool SendBridgeRequest(uint32_t op, uint32_t notifyCode, uint32_t param) {
    HANDLE hPipe = INVALID_HANDLE_VALUE;
    for (int attempt = 0; attempt < 3; ++attempt) {
        hPipe = CreateFileW(
            kBridgePipeName,
            GENERIC_READ | GENERIC_WRITE,
            0,
            nullptr,
            OPEN_EXISTING,
            SECURITY_SQOS_PRESENT | SECURITY_ANONYMOUS,
            nullptr);
        if (hPipe != INVALID_HANDLE_VALUE) {
            break;
        }
        if (GetLastError() == ERROR_PIPE_BUSY) {
            WaitNamedPipeW(kBridgePipeName, 500);
        } else {
            break;
        }
    }

    if (hPipe == INVALID_HANDLE_VALUE) {
        return false;
    }

    if (!IsPipeServerLocalSystem(hPipe)) {
        ModLog(L"Refusing ASUS bridge pipe: server process is not LocalSystem");
        CloseHandle(hPipe);
        return false;
    }

    DWORD mode = PIPE_READMODE_MESSAGE;
    SetNamedPipeHandleState(hPipe, &mode, nullptr, nullptr);

    BridgeRequest req = {kBridgeMagic, op, notifyCode, param};
    BridgeResponse resp = {0};
    DWORD bytesRead = 0;
    BOOL ok = TransactNamedPipe(
        hPipe,
        &req,
        sizeof(req),
        &resp,
        sizeof(resp),
        &bytesRead,
        nullptr);
    CloseHandle(hPipe);

    return ok && bytesRead == sizeof(resp) && resp.status == 1;
}

bool SendAsusNotifyViaBridge(uint32_t notifyCode, uint32_t param) {
    return SendBridgeRequest(kBridgeOpNotify, notifyCode, param);
}

bool SendBatteryCareViaBridge(uint32_t op, uint32_t param = 0) {
    return SendBridgeRequest(op, 0, param);
}

bool SendAsusNotifyViaHControlFallback(uint32_t notifyCode, uint32_t param) {
    HWND hwnd = FindWindowW(kHControlClassName, nullptr);
    if (!hwnd) {
        return false;
    }
    UINT msg = RegisterWindowMessageW(kAcpiSimMsgName);
    if (msg == 0) {
        return false;
    }
    return PostMessageW(hwnd, msg, static_cast<WPARAM>(notifyCode), static_cast<LPARAM>(param)) != FALSE;
}

bool SendAsusNotify(uint32_t notifyCode, uint32_t param) {
    if (SendAsusNotifyViaBridge(notifyCode, param)) {
        return true;
    }
    if (SendAsusNotifyViaHControlFallback(notifyCode, param)) {
        ModLog(L"Bridge unavailable; fell back to HCONTROL ACPI Simulation (0x%02lX, 0x%lX)",
               static_cast<unsigned long>(notifyCode),
               static_cast<unsigned long>(param));
        return true;
    }
    ModLog(L"Failed to dispatch ASUS notify 0x%02lX (param=0x%lX): bridge and HCONTROL both unavailable",
           static_cast<unsigned long>(notifyCode),
           static_cast<unsigned long>(param));
    return false;
}

// Authoritative ASUS registry state readers
bool ReadAsusDword(const wchar_t* valueName, DWORD* outVal) {
    if (!outVal) return false;
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, kAsusHotkeyRegSubkey, 0, KEY_READ, &hKey) != ERROR_SUCCESS) {
        return false;
    }
    DWORD type = 0;
    DWORD data = 0;
    DWORD size = sizeof(data);
    LONG res = RegQueryValueExW(hKey, valueName, nullptr, &type, reinterpret_cast<BYTE*>(&data), &size);
    RegCloseKey(hKey);
    if (res != ERROR_SUCCESS || type != REG_DWORD) {
        return false;
    }
    *outVal = data;
    return true;
}

bool IsOnBattery() {
    SYSTEM_POWER_STATUS sps = {};
    if (!GetSystemPowerStatus(&sps)) {
        return false;
    }
    return sps.ACLineStatus == 0;
}

// Returns 0=Standard, 1=Whisper, 2=Performance, 3=FullSpeed, or -1 if unreadable
int ReadCurrentAsusFanMode() {
    DWORD val = 0;
    if (IsOnBattery() && ReadAsusDword(L"QuietFanDC", &val) && val <= 3) {
        return static_cast<int>(val);
    }
    if (ReadAsusDword(L"QuietFan", &val) && val <= 3) {
        return static_cast<int>(val);
    }
    return -1;
}

int ReadCurrentKbBacklightLevel() {
    DWORD val = 0;
    if (ReadAsusDword(L"KeybdLightLevel", &val) && val <= 3) {
        return static_cast<int>(val);
    }
    return -1;
}

const wchar_t* AsusModeName(int mode) {
    switch (mode) {
        case kAsusModeStandard: return L"Standard (Balanced)";
        case kAsusModeWhisper: return L"Whisper (Silent)";
        case kAsusModePerformance: return L"Performance";
        case kAsusModeFullSpeed: return L"Full Speed";
        default: return L"Unknown";
    }
}

// Windows Power Mode overlay helpers (dynamically resolved from powrprof.dll)
using PowerGetActualOverlaySchemeFn = DWORD(WINAPI*)(GUID* ActualOverlayGuid);
using PowerGetEffectiveOverlaySchemeFn = DWORD(WINAPI*)(GUID* EffectiveOverlayGuid);
using PowerSetActiveOverlaySchemeFn = DWORD(WINAPI*)(const GUID* OverlaySchemeGuid);
using PowerGetUserConfiguredPowerModeFn = DWORD(WINAPI*)(GUID* PowerModeGuid);
using PowerSetUserConfiguredPowerModeFn = DWORD(WINAPI*)(const GUID* PowerModeGuid);

constexpr ULONG kEffectivePowerModeV1 = 1;
using EffectivePowerModeCallbackFn = VOID(CALLBACK*)(ULONG Mode, VOID* Context);
using PowerRegisterForEffectivePowerModeNotificationsFn = HRESULT(WINAPI*)(
    ULONG Version,
    EffectivePowerModeCallbackFn Callback,
    PVOID Context,
    PVOID* RegistrationHandle);
using PowerUnregisterFromEffectivePowerModeNotificationsFn = HRESULT(WINAPI*)(
    PVOID RegistrationHandle);

struct PowrProfApi {
    HMODULE hMod = nullptr;
    PowerGetActualOverlaySchemeFn getActual = nullptr;
    PowerGetEffectiveOverlaySchemeFn getEffective = nullptr;
    PowerSetActiveOverlaySchemeFn setActive = nullptr;
    PowerGetUserConfiguredPowerModeFn getUserAC = nullptr;
    PowerGetUserConfiguredPowerModeFn getUserDC = nullptr;
    PowerSetUserConfiguredPowerModeFn setUserAC = nullptr;
    PowerSetUserConfiguredPowerModeFn setUserDC = nullptr;
    PowerRegisterForEffectivePowerModeNotificationsFn regNotify = nullptr;
    PowerUnregisterFromEffectivePowerModeNotificationsFn unregNotify = nullptr;
};

PowrProfApi g_powr;

void InitPowrProfApi() {
    g_powr.hMod = LoadLibraryExW(L"powrprof.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!g_powr.hMod) {
        return;
    }
    g_powr.getActual = reinterpret_cast<PowerGetActualOverlaySchemeFn>(
        GetProcAddress(g_powr.hMod, "PowerGetActualOverlayScheme"));
    g_powr.getEffective = reinterpret_cast<PowerGetEffectiveOverlaySchemeFn>(
        GetProcAddress(g_powr.hMod, "PowerGetEffectiveOverlayScheme"));
    g_powr.setActive = reinterpret_cast<PowerSetActiveOverlaySchemeFn>(
        GetProcAddress(g_powr.hMod, "PowerSetActiveOverlayScheme"));
    g_powr.getUserAC = reinterpret_cast<PowerGetUserConfiguredPowerModeFn>(
        GetProcAddress(g_powr.hMod, "PowerGetUserConfiguredACPowerMode"));
    g_powr.getUserDC = reinterpret_cast<PowerGetUserConfiguredPowerModeFn>(
        GetProcAddress(g_powr.hMod, "PowerGetUserConfiguredDCPowerMode"));
    g_powr.setUserAC = reinterpret_cast<PowerSetUserConfiguredPowerModeFn>(
        GetProcAddress(g_powr.hMod, "PowerSetUserConfiguredACPowerMode"));
    g_powr.setUserDC = reinterpret_cast<PowerSetUserConfiguredPowerModeFn>(
        GetProcAddress(g_powr.hMod, "PowerSetUserConfiguredDCPowerMode"));
    g_powr.regNotify = reinterpret_cast<PowerRegisterForEffectivePowerModeNotificationsFn>(
        GetProcAddress(g_powr.hMod, "PowerRegisterForEffectivePowerModeNotifications"));
    g_powr.unregNotify = reinterpret_cast<PowerUnregisterFromEffectivePowerModeNotificationsFn>(
        GetProcAddress(g_powr.hMod, "PowerUnregisterFromEffectivePowerModeNotifications"));
}

int OverlayGuidToAsusMode(const GUID& guid) {
    if (IsEqualGUID(guid, kGuidSentinel)) {
        return -1;
    }
    if (IsEqualGUID(guid, kOverlayBetterBattery)) {
        return kAsusModeWhisper;
    }
    if (IsEqualGUID(guid, kOverlayBestPerformance)) {
        return kAsusModePerformance;
    }
    if (IsEqualGUID(guid, kOverlayBalanced)) {
        return kAsusModeStandard;
    }
    return -1;
}

int EffectiveModeEnumToAsusMode(ULONG mode) {
    // EFFECTIVE_POWER_MODE:
    // 0 = BatterySaver, 1 = BetterBattery, 2 = Balanced, 3 = HighPerformance, 4 = MaxPerformance
    switch (mode) {
        case 0:
        case 1:
            return kAsusModeWhisper;
        case 2:
            return kAsusModeStandard;
        case 3:
        case 4:
            return kAsusModePerformance;
        default:
            return -1;
    }
}

// Maps Windows Power Mode -> ASUS mode (0=Standard, 1=Whisper, 2=Performance, -1=unknown).
// Prefers Windows 11's per-AC/DC PowerGetUserConfigured{AC,DC}PowerMode APIs (matching
// AsusOptimization.exe) and falls back to legacy PowerGetActualOverlayScheme / Effective.
int GetWindowsPowerOverlayAsAsusMode() {
    bool onBattery = IsOnBattery();
    PowerGetUserConfiguredPowerModeFn getUser = onBattery ? g_powr.getUserDC : g_powr.getUserAC;
    if (getUser) {
        GUID userGuid = kGuidSentinel;
        if (getUser(&userGuid) == ERROR_SUCCESS) {
            int mapped = OverlayGuidToAsusMode(userGuid);
            if (mapped >= 0) {
                return mapped;
            }
        }
    }

    GUID guid = kGuidSentinel;
    DWORD status = ERROR_CALL_NOT_IMPLEMENTED;
    if (g_powr.getActual) {
        status = g_powr.getActual(&guid);
    }
    if (status != ERROR_SUCCESS && g_powr.getEffective) {
        status = g_powr.getEffective(&guid);
    }
    if (status != ERROR_SUCCESS) {
        return -1;
    }
    return OverlayGuidToAsusMode(guid);
}

bool SetWindowsPowerOverlayForAsusMode(int asusMode) {
    const GUID* target = &kOverlayBalanced;
    if (asusMode == kAsusModeWhisper) {
        target = &kOverlayBetterBattery;
    } else if (asusMode == kAsusModePerformance || asusMode == kAsusModeFullSpeed) {
        target = &kOverlayBestPerformance;
    }

    int curWin = GetWindowsPowerOverlayAsAsusMode();
    int expectedWin = (asusMode == kAsusModeFullSpeed) ? kAsusModePerformance : asusMode;
    if (curWin == expectedWin) {
        return true;
    }

    g_suppressWinToAsusUntil.store(GetTickCount64() + 1500ULL, std::memory_order_release);

    bool anyOk = false;
    bool onBattery = IsOnBattery();
    PowerSetUserConfiguredPowerModeFn setUser = onBattery ? g_powr.setUserDC : g_powr.setUserAC;
    if (setUser) {
        if (setUser(target) == ERROR_SUCCESS) {
            anyOk = true;
        }
    }
    if (g_powr.setActive) {
        if (g_powr.setActive(target) == ERROR_SUCCESS) {
            anyOk = true;
        }
    }
    return anyOk;
}

// Called on worker thread when ASUS registry QuietFan/QuietFanDC changes
void HandleAsusRegistrySync() {
    ModSettings s = GetSettingsCopy();
    if (!s.syncPowerMode || !g_ownsPowerSync) {
        return;
    }
    int asusMode = ReadCurrentAsusFanMode();
    if (asusMode < 0) {
        return;
    }

    ULONGLONG now = GetTickCount64();
    if (now < g_suppressAsusToWinUntil.load(std::memory_order_acquire) &&
        asusMode == g_lastSyncedAsusMode.load(std::memory_order_acquire)) {
        return;
    }

    int curWin = GetWindowsPowerOverlayAsAsusMode();
    int desiredWin = (asusMode == kAsusModeFullSpeed) ? kAsusModePerformance : asusMode;
    g_lastSyncedAsusMode.store(asusMode, std::memory_order_release);

    if (curWin != desiredWin) {
        bool ok = SetWindowsPowerOverlayForAsusMode(asusMode);
        ModLog(L"ASUS -> Windows Power Mode sync: %ls (asus=%d, winSet=%d)",
               AsusModeName(asusMode), asusMode, ok ? 1 : 0);
    }
}

// Called on worker thread when Windows Power Mode changes
void HandleWindowsPowerOverlaySync(ULONG callbackMode, bool hasCallbackMode) {
    ModSettings s = GetSettingsCopy();
    if (!s.syncPowerMode || !g_ownsPowerSync) {
        return;
    }
    if (GetTickCount64() < g_suppressWinToAsusUntil.load(std::memory_order_acquire)) {
        return;
    }

    int winMode = hasCallbackMode ? EffectiveModeEnumToAsusMode(callbackMode) : -1;
    int queriedMode = GetWindowsPowerOverlayAsAsusMode();
    if (winMode < 0) {
        winMode = queriedMode;
    }
    if (winMode < 0) {
        ModLog(L"Windows Power Mode notification ignored (cbMode=%lu, queried=%d)",
               static_cast<unsigned long>(callbackMode), queriedMode);
        return;
    }

    int curAsus = ReadCurrentAsusFanMode();
    // Don't downgrade FullSpeed (3) to Performance (2) when Windows is already Best Performance
    if (curAsus == kAsusModeFullSpeed && winMode == kAsusModePerformance) {
        return;
    }
    if (curAsus == winMode) {
        g_lastSyncedAsusMode.store(curAsus, std::memory_order_release);
        return;
    }

    g_lastSyncedAsusMode.store(winMode, std::memory_order_release);
    g_suppressAsusToWinUntil.store(GetTickCount64() + 1500ULL, std::memory_order_release);

    uint32_t param = (s.showOsdOnPowerSync ? 0x200u : 0x80u) + static_cast<uint32_t>(winMode);
    bool ok = SendAsusNotify(kNotifyFanMode, param);
    ModLog(L"Windows -> ASUS Fan Mode sync: %ls (cbMode=%lu, param=0x%lX, ok=%d)",
           AsusModeName(winMode),
           static_cast<unsigned long>(callbackMode),
           static_cast<unsigned long>(param),
           ok ? 1 : 0);
}

VOID CALLBACK EffectivePowerModeCallback(ULONG Mode, VOID* /*Context*/) {
    if (g_stopping.load(std::memory_order_acquire)) {
        return;
    }
    HWND hwnd = g_controlHwnd.load(std::memory_order_acquire);
    if (hwnd) {
        PostMessageW(hwnd, kMsgPowerOverlayChanged, static_cast<WPARAM>(Mode), 1);
    }
}

// Dedicated zero-polling registry change watcher for ASUS Keyboard Hotkeys key
DWORD WINAPI AsusRegWatchThreadProc(LPVOID) {
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, kAsusHotkeyRegSubkey, 0, KEY_NOTIFY | KEY_READ, &hKey) != ERROR_SUCCESS) {
        ModLog(L"RegOpenKeyExW failed for ASUS Keyboard Hotkeys; ASUS->Windows sync inactive");
        return 0;
    }

    HANDLE hChangeEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!hChangeEvent) {
        RegCloseKey(hKey);
        return 0;
    }

    int lastMode = ReadCurrentAsusFanMode();
    g_lastSyncedAsusMode.store(lastMode, std::memory_order_release);

    while (!g_stopping.load(std::memory_order_acquire)) {
        LONG res = RegNotifyChangeKeyValue(
            hKey,
            FALSE,
            REG_NOTIFY_CHANGE_LAST_SET,
            hChangeEvent,
            TRUE);
        if (res != ERROR_SUCCESS) {
            if (WaitForSingleObject(g_regWatchStopEvent, 2000) == WAIT_OBJECT_0) {
                break;
            }
            continue;
        }

        HANDLE waits[2] = {g_regWatchStopEvent, hChangeEvent};
        DWORD w = WaitForMultipleObjects(2, waits, FALSE, INFINITE);
        if (w == WAIT_OBJECT_0) {
            break;
        }
        if (w == WAIT_OBJECT_0 + 1) {
            int newMode = ReadCurrentAsusFanMode();
            if (newMode >= 0 && newMode != lastMode) {
                lastMode = newMode;
                HWND hwnd = g_controlHwnd.load(std::memory_order_acquire);
                if (hwnd) {
                    PostMessageW(hwnd, kMsgAsusRegChanged, 0, 0);
                }
            }
        }
    }

    CloseHandle(hChangeEvent);
    RegCloseKey(hKey);
    return 0;
}

// ============================================================================
// Hotkey Parsing, Registration & Remapped Action Execution (Winlogon)
// ============================================================================

UINT ParseVirtualKeyToken(const std::wstring& tok) {
    UINT vk = 0;
    if (wh_common::ParseHotkeyKeyToken(tok, vk)) {
        return vk;
    }
    if (tok == L"BS") return VK_BACK;
    if (tok == L"OEM_3" || tok == L"~") return VK_OEM_3;
    if (tok == L"MEDIANEXT") return VK_MEDIA_NEXT_TRACK;
    if (tok == L"MEDIAPREV") return VK_MEDIA_PREV_TRACK;
    return 0;
}

HotkeySpec ParseHotkey(const std::wstring& raw) {
    HotkeySpec spec;
    spec.text = TrimWide(raw);
    if (spec.text.empty()) {
        return spec;
    }

    size_t pos = 0;
    while (pos <= spec.text.size()) {
        size_t plus = spec.text.find(L'+', pos);
        std::wstring part = (plus == std::wstring::npos)
                                ? spec.text.substr(pos)
                                : spec.text.substr(pos, plus - pos);
        std::wstring tok = wh_common::TrimUpperHotkeyToken(part);
        if (!tok.empty()) {
            if (tok == L"CTRL" || tok == L"CONTROL") {
                spec.modifiers |= MOD_CONTROL;
            } else if (tok == L"ALT") {
                spec.modifiers |= MOD_ALT;
            } else if (tok == L"SHIFT") {
                spec.modifiers |= MOD_SHIFT;
            } else if (tok == L"WIN" || tok == L"META" || tok == L"SUPER") {
                spec.modifiers |= MOD_WIN;
            } else {
                UINT vk = ParseVirtualKeyToken(tok);
                if (vk != 0) {
                    spec.vk = vk;
                }
            }
        }
        if (plus == std::wstring::npos) break;
        pos = plus + 1;
    }

    spec.valid = (spec.vk != 0);
    return spec;
}

bool IsExtendedVirtualKey(UINT vk) {
    switch (vk) {
        case VK_LWIN:
        case VK_RWIN:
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
        case VK_SNAPSHOT:
        case VK_MEDIA_PLAY_PAUSE:
        case VK_MEDIA_NEXT_TRACK:
        case VK_MEDIA_PREV_TRACK:
        case VK_MEDIA_STOP:
        case VK_VOLUME_MUTE:
        case VK_VOLUME_UP:
        case VK_VOLUME_DOWN:
        case VK_LAUNCH_MAIL:
        case VK_LAUNCH_APP1:
        case VK_LAUNCH_APP2:
        case VK_BROWSER_BACK:
        case VK_BROWSER_FORWARD:
        case VK_BROWSER_HOME:
            return true;
        default:
            return false;
    }
}

void AppendKeyInput(std::vector<INPUT>& inputs, UINT vk, bool keyUp) {
    INPUT in = {};
    in.type = INPUT_KEYBOARD;
    in.ki.wVk = static_cast<WORD>(vk);
    in.ki.wScan = static_cast<WORD>(MapVirtualKeyW(vk, MAPVK_VK_TO_VSC));
    in.ki.dwFlags = (keyUp ? KEYEVENTF_KEYUP : 0u) |
                    (IsExtendedVirtualKey(vk) ? KEYEVENTF_EXTENDEDKEY : 0u);
    inputs.push_back(in);
}

bool ExecuteSendHotkeyAction(const std::wstring& combo) {
    HotkeySpec spec = ParseHotkey(combo);
    if (!spec.valid) {
        ModLog(L"Remap SendHotkey failed: invalid combo '%ls'", combo.c_str());
        return false;
    }

    std::vector<UINT> mods;
    if (spec.modifiers & MOD_CONTROL) mods.push_back(VK_CONTROL);
    if (spec.modifiers & MOD_ALT) mods.push_back(VK_MENU);
    if (spec.modifiers & MOD_SHIFT) mods.push_back(VK_SHIFT);
    if (spec.modifiers & MOD_WIN) mods.push_back(VK_LWIN);

    std::vector<INPUT> inputs;
    inputs.reserve(mods.size() * 2 + 2);
    for (UINT m : mods) {
        AppendKeyInput(inputs, m, false);
    }
    AppendKeyInput(inputs, spec.vk, false);
    AppendKeyInput(inputs, spec.vk, true);
    for (auto it = mods.rbegin(); it != mods.rend(); ++it) {
        AppendKeyInput(inputs, *it, true);
    }

    UINT sent = SendInput(static_cast<UINT>(inputs.size()), inputs.data(), sizeof(INPUT));
    return sent == static_cast<UINT>(inputs.size());
}

using CreateEnvironmentBlockFn = BOOL(WINAPI*)(LPVOID* lpEnvironment, HANDLE hToken, BOOL bInherit);
using DestroyEnvironmentBlockFn = BOOL(WINAPI*)(LPVOID lpEnvironment);

bool ExecuteLaunchCommandAction(const std::wstring& cmdLine) {
    DWORD mySessionId = 0;
    if (!ProcessIdToSessionId(GetCurrentProcessId(), &mySessionId) || mySessionId == 0) {
        return false;
    }

    HANDLE hUserToken = nullptr;
    if (!WTSQueryUserToken(mySessionId, &hUserToken)) {
        ModLog(L"WTSQueryUserToken(sid=%lu) failed (err=%lu)",
               static_cast<unsigned long>(mySessionId),
               static_cast<unsigned long>(GetLastError()));
        return false;
    }

    HANDLE hDupToken = nullptr;
    if (!DuplicateTokenEx(hUserToken, MAXIMUM_ALLOWED, nullptr,
                          SecurityIdentification, TokenPrimary, &hDupToken)) {
        CloseHandle(hUserToken);
        return false;
    }
    CloseHandle(hUserToken);

    LPVOID envBlock = nullptr;
    HMODULE hUserEnv = LoadLibraryExW(L"userenv.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    DestroyEnvironmentBlockFn pDestroyEnv = nullptr;
    if (hUserEnv) {
        auto pCreateEnv = reinterpret_cast<CreateEnvironmentBlockFn>(
            GetProcAddress(hUserEnv, "CreateEnvironmentBlock"));
        pDestroyEnv = reinterpret_cast<DestroyEnvironmentBlockFn>(
            GetProcAddress(hUserEnv, "DestroyEnvironmentBlock"));
        if (pCreateEnv) {
            pCreateEnv(&envBlock, hDupToken, FALSE);
        }
    }

    std::vector<wchar_t> mutableCmd(cmdLine.begin(), cmdLine.end());
    mutableCmd.push_back(L'\0');

    STARTUPINFOW si = {};
    si.cb = sizeof(si);
    wchar_t desktopName[] = L"winsta0\\default";
    si.lpDesktop = desktopName;

    PROCESS_INFORMATION pi = {};
    DWORD flags = CREATE_NEW_CONSOLE | (envBlock ? CREATE_UNICODE_ENVIRONMENT : 0u);
    BOOL ok = CreateProcessAsUserW(
        hDupToken,
        nullptr,
        mutableCmd.data(),
        nullptr,
        nullptr,
        FALSE,
        flags,
        envBlock,
        nullptr,
        &si,
        &pi);

    if (ok) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    } else {
        ModLog(L"CreateProcessAsUserW('%ls') failed (err=%lu)",
               cmdLine.c_str(), static_cast<unsigned long>(GetLastError()));
    }

    if (envBlock && pDestroyEnv) {
        pDestroyEnv(envBlock);
    }
    if (hUserEnv) {
        FreeLibrary(hUserEnv);
    }
    CloseHandle(hDupToken);
    return ok != FALSE;
}

DWORD WINAPI WinlogonActionPipeThreadProc(LPVOID) {
    DWORD mySessionId = 0;
    if (!ProcessIdToSessionId(GetCurrentProcessId(), &mySessionId) || mySessionId == 0) {
        return 0;
    }

    wchar_t pipeName[128] = {};
    _snwprintf_s(pipeName, _countof(pipeName), _TRUNCATE, L"%ls%lu",
                 kActionPipePrefix, static_cast<unsigned long>(mySessionId));

    PSECURITY_DESCRIPTOR pSd = nullptr;
    SECURITY_ATTRIBUTES sa = {};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = FALSE;
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(
            L"D:(A;;GA;;;SY)(A;;GA;;;BA)", SDDL_REVISION_1, &pSd, nullptr) ||
        !pSd) {
        ModLog(L"Action pipe SDDL creation failed (err=%lu); refusing to expose unsecured pipe",
               static_cast<unsigned long>(GetLastError()));
        return 0;
    }
    sa.lpSecurityDescriptor = pSd;

    HANDLE hConnectEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!hConnectEvent) {
        LocalFree(pSd);
        return 0;
    }

    auto createPipeInstance = [&](bool firstInstance) -> HANDLE {
        return CreateNamedPipeW(
            pipeName,
            PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED |
                (firstInstance ? FILE_FLAG_FIRST_PIPE_INSTANCE : 0),
            PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT,
            PIPE_UNLIMITED_INSTANCES,
            sizeof(WinlogonActionResponse),
            sizeof(WinlogonActionRequest),
            2000,
            &sa);
    };

    ModLog(L"Winlogon action pipe listening on %ls", pipeName);

    HANDLE hPipe = createPipeInstance(true);
    while (!g_stopping.load(std::memory_order_acquire)) {
        if (hPipe == INVALID_HANDLE_VALUE) {
            if (WaitForSingleObject(g_actionPipeStopEvent, 1000) == WAIT_OBJECT_0) {
                break;
            }
            hPipe = createPipeInstance(true);
            continue;
        }

        ResetEvent(hConnectEvent);
        OVERLAPPED ov = {};
        ov.hEvent = hConnectEvent;

        BOOL connected = ConnectNamedPipe(hPipe, &ov);
        if (!connected) {
            DWORD err = GetLastError();
            if (err == ERROR_IO_PENDING) {
                HANDLE waits[2] = {g_actionPipeStopEvent, hConnectEvent};
                DWORD waitRes = WaitForMultipleObjects(2, waits, FALSE, INFINITE);
                if (waitRes == WAIT_OBJECT_0) {
                    CancelAndDrainOverlapped(hPipe, &ov);
                    CloseHandle(hPipe);
                    hPipe = INVALID_HANDLE_VALUE;
                    break;
                }
                DWORD dummy = 0;
                connected = GetOverlappedResult(hPipe, &ov, &dummy, FALSE);
            } else if (err == ERROR_PIPE_CONNECTED) {
                connected = TRUE;
            }
        }

        HANDLE hNextPipe = g_stopping.load(std::memory_order_acquire)
                               ? INVALID_HANDLE_VALUE
                               : createPipeInstance(false);

        if (connected && !g_stopping.load(std::memory_order_acquire)) {
            WinlogonActionRequest req = {};
            DWORD bytesRead = 0;
            OVERLAPPED readOv = {};
            readOv.hEvent = hConnectEvent;
            ResetEvent(hConnectEvent);

            BOOL ok = ReadFile(hPipe, &req, sizeof(req), &bytesRead, &readOv);
            if (!ok && GetLastError() == ERROR_IO_PENDING) {
                HANDLE waits[2] = {g_actionPipeStopEvent, hConnectEvent};
                if (WaitForMultipleObjects(2, waits, FALSE, 2000) == WAIT_OBJECT_0 + 1) {
                    ok = GetOverlappedResult(hPipe, &readOv, &bytesRead, FALSE);
                } else {
                    CancelAndDrainOverlapped(hPipe, &readOv);
                    ok = FALSE;
                }
            }

            WinlogonActionResponse resp = {0};
            if (ok && bytesRead == sizeof(req) && req.magic == kActionMagic) {
                req.target[_countof(req.target) - 1] = L'\0';
                HWND hwnd = g_controlHwnd.load(std::memory_order_acquire);
                if (hwnd) {
                    auto* copy = new WinlogonActionRequest(req);
                    if (PostMessageW(hwnd, kMsgExecuteRemapAction, 0, reinterpret_cast<LPARAM>(copy))) {
                        resp.status = 1;
                    } else {
                        delete copy;
                    }
                }
            }

            DWORD bytesWritten = 0;
            OVERLAPPED writeOv = {};
            writeOv.hEvent = hConnectEvent;
            ResetEvent(hConnectEvent);
            if (!WriteFile(hPipe, &resp, sizeof(resp), &bytesWritten, &writeOv) &&
                GetLastError() == ERROR_IO_PENDING) {
                HANDLE waits[2] = {g_actionPipeStopEvent, hConnectEvent};
                if (WaitForMultipleObjects(2, waits, FALSE, 1000) == WAIT_OBJECT_0 + 1) {
                    GetOverlappedResult(hPipe, &writeOv, &bytesWritten, FALSE);
                } else {
                    CancelAndDrainOverlapped(hPipe, &writeOv);
                }
            }
            FlushFileBuffers(hPipe);
            DisconnectNamedPipe(hPipe);
        }

        CloseHandle(hPipe);
        hPipe = hNextPipe;
    }

    if (hPipe != INVALID_HANDLE_VALUE) {
        CloseHandle(hPipe);
    }
    CloseHandle(hConnectEvent);
    LocalFree(pSd);
    return 0;
}

void UnregisterAllHotkeys(HWND hwnd) {
    UnregisterHotKey(hwnd, kHotkeyIdCyclePerf);
    UnregisterHotKey(hwnd, kHotkeyIdCycleKb);
    UnregisterHotKey(hwnd, kHotkeyIdToggleFnLock);
    UnregisterHotKey(hwnd, kHotkeyIdToggleBatteryCare);
    UnregisterHotKey(hwnd, kHotkeyIdToggleInstantFullCharge);
}

void RegisterSingleHotkey(HWND hwnd, int id, const wchar_t* label, const std::wstring& text) {
    HotkeySpec spec = ParseHotkey(text);
    if (!spec.valid) {
        return;
    }
    if (RegisterHotKey(hwnd, id, spec.modifiers | MOD_NOREPEAT, spec.vk)) {
        ModLog(L"Registered %ls hotkey '%ls' (id=0x%04X)", label, spec.text.c_str(), id);
    } else {
        ModLog(L"Failed to register %ls hotkey '%ls' (err=%lu)",
               label, spec.text.c_str(), static_cast<unsigned long>(GetLastError()));
    }
}

void RegisterAllHotkeys(HWND hwnd) {
    UnregisterAllHotkeys(hwnd);
    ModSettings s = GetSettingsCopy();
    RegisterSingleHotkey(hwnd, kHotkeyIdCyclePerf, L"Cycle Performance Mode", s.cyclePerfModeHotkey);
    RegisterSingleHotkey(hwnd, kHotkeyIdCycleKb, L"Cycle Keyboard Backlight", s.cycleKbBacklightHotkey);
    RegisterSingleHotkey(hwnd, kHotkeyIdToggleFnLock, L"Toggle Fn-Lock", s.toggleFnLockHotkey);
    RegisterSingleHotkey(hwnd, kHotkeyIdToggleBatteryCare, L"Toggle Battery Care Mode", s.toggleBatteryCareHotkey);
    RegisterSingleHotkey(hwnd, kHotkeyIdToggleInstantFullCharge, L"Toggle Instant Full-Charge Mode", s.toggleInstantFullChargeHotkey);
}

void ExecuteHotkeyAction(int id) {
    ModSettings s = GetSettingsCopy();

    switch (id) {
        case kHotkeyIdCyclePerf: {
            // Native ASUS cycle (0x9D, param 0 shows OSD; or explicit next mode silently if OSD disabled)
            bool ok = false;
            if (s.showOsdOnHotkeys) {
                ok = SendAsusNotify(kNotifyFanMode, 0u);
            } else {
                int cur = ReadCurrentAsusFanMode();
                int next = (cur == kAsusModeStandard) ? kAsusModePerformance
                         : (cur == kAsusModePerformance || cur == kAsusModeFullSpeed) ? kAsusModeWhisper
                         : kAsusModeStandard;
                ok = SendAsusNotify(kNotifyFanMode, 0x80u + static_cast<uint32_t>(next));
            }
            ModLog(L"Hotkey Cycle Performance Mode dispatched (osd=%d, ok=%d)",
                   s.showOsdOnHotkeys ? 1 : 0, ok ? 1 : 0);
            break;
        }
        case kHotkeyIdCycleKb: {
            bool ok = false;
            if (s.showOsdOnHotkeys) {
                ok = SendAsusNotify(kNotifyKbBacklight, 0u);
            } else {
                int cur = ReadCurrentKbBacklightLevel();
                int next = (cur < 0) ? 1 : ((cur + 1) % 4);
                ok = SendAsusNotify(kNotifyKbBacklight, 0x80u + static_cast<uint32_t>(next));
            }
            ModLog(L"Hotkey Cycle Keyboard Backlight dispatched (osd=%d, ok=%d)",
                   s.showOsdOnHotkeys ? 1 : 0, ok ? 1 : 0);
            break;
        }
        case kHotkeyIdToggleFnLock: {
            uint32_t param = s.showOsdOnHotkeys ? 0u : 1u;
            bool ok = SendAsusNotify(kNotifyFnLock, param);
            ModLog(L"Hotkey Toggle Fn-Lock dispatched (osd=%d, ok=%d)",
                   s.showOsdOnHotkeys ? 1 : 0, ok ? 1 : 0);
            break;
        }
        case kHotkeyIdToggleBatteryCare: {
            bool ok = SendBatteryCareViaBridge(kBridgeOpToggleBatteryCare);
            ModLog(L"Hotkey Toggle Battery Care Mode dispatched (ok=%d)", ok ? 1 : 0);
            break;
        }
        case kHotkeyIdToggleInstantFullCharge: {
            bool ok = SendBatteryCareViaBridge(kBridgeOpToggleInstantFullCharge);
            ModLog(L"Hotkey Toggle Instant Full-Charge Mode dispatched (ok=%d)", ok ? 1 : 0);
            break;
        }
        default:
            break;
    }
}

void AcquirePowerSyncOwnershipIfAvailable() {
    if (g_ownsPowerSync) return;
    if (!g_powerSyncMutex) {
        g_powerSyncMutex = CreateMutexW(nullptr, FALSE, kPowerSyncMutexName);
    }
    if (!g_powerSyncMutex) return;
    DWORD w = WaitForSingleObject(g_powerSyncMutex, 0);
    if (w == WAIT_OBJECT_0 || w == WAIT_ABANDONED) {
        g_ownsPowerSync = true;
        ModLog(L"Acquired global power-sync ownership");
    }
}

void ReleasePowerSyncOwnership() {
    if (g_ownsPowerSync && g_powerSyncMutex) {
        ReleaseMutex(g_powerSyncMutex);
        g_ownsPowerSync = false;
    }
    if (g_powerSyncMutex) {
        CloseHandle(g_powerSyncMutex);
        g_powerSyncMutex = nullptr;
    }
}

LRESULT CALLBACK ControlWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_HOTKEY:
            ExecuteHotkeyAction(static_cast<int>(wParam));
            return 0;
        case kMsgReloadSettings:
            RegisterAllHotkeys(hwnd);
            return 0;
        case kMsgPowerOverlayChanged:
            HandleWindowsPowerOverlaySync(static_cast<ULONG>(wParam), lParam != 0);
            return 0;
        case kMsgAsusRegChanged:
            HandleAsusRegistrySync();
            return 0;
        case kMsgExecuteRemapAction: {
            auto* req = reinterpret_cast<WinlogonActionRequest*>(lParam);
            if (req) {
                auto type = static_cast<RemapActionType>(req->actionType);
                std::wstring target(req->target);
                delete req;
                if (type == RemapActionType::SendHotkey) {
                    bool ok = ExecuteSendHotkeyAction(target);
                    ModLog(L"Winlogon executed SendHotkey '%ls' (ok=%d)", target.c_str(), ok ? 1 : 0);
                } else if (type == RemapActionType::LaunchCommand) {
                    bool ok = ExecuteLaunchCommandAction(target);
                    ModLog(L"Winlogon executed LaunchCommand '%ls' (ok=%d)", target.c_str(), ok ? 1 : 0);
                }
            }
            return 0;
        }
        case WM_POWERBROADCAST:
            if (wParam == PBT_APMPOWERSTATUSCHANGE) {
                // AC/DC switch may switch between QuietFan and QuietFanDC
                HandleAsusRegistrySync();
            }
            return TRUE;
        default:
            return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

DWORD WINAPI WinlogonWorkerThreadProc(LPVOID) {
    if (g_stopping.load(std::memory_order_acquire)) {
        return 0;
    }

    // Attach to interactive user desktop (WinSta0\Default) so RegisterHotKey & SendInput work on Console + RDP
    HDESK hOrigDesk = GetThreadDesktop(GetCurrentThreadId());
    HDESK hDefaultDesk = OpenDesktopW(L"Default", 0, FALSE,
                                      DESKTOP_READOBJECTS | DESKTOP_WRITEOBJECTS |
                                      DESKTOP_CREATEWINDOW | DESKTOP_HOOKCONTROL);
    if (hDefaultDesk) {
        SetThreadDesktop(hDefaultDesk);
    }

    HMODULE mod = nullptr;
    GetModuleHandleExW(
        GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
            GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(&ControlWndProc), &mod);

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = ControlWndProc;
    wc.hInstance = mod ? mod : GetModuleHandleW(nullptr);
    wc.lpszClassName = kControlWndClass;
    const ATOM clsAtom = RegisterClassExW(&wc);
    if (!clsAtom && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        ModLog(L"RegisterClassExW failed (err=%lu)", static_cast<unsigned long>(GetLastError()));
        if (hDefaultDesk) {
            if (hOrigDesk) SetThreadDesktop(hOrigDesk);
            CloseDesktop(hDefaultDesk);
        }
        return 0;
    }

    HWND hwnd = CreateWindowExW(
        0,
        kControlWndClass,
        L"AsusTweaksControl",
        0,
        0, 0, 0, 0,
        nullptr,
        nullptr,
        wc.hInstance,
        nullptr);

    if (!hwnd) {
        ModLog(L"CreateWindowExW failed (err=%lu)", static_cast<unsigned long>(GetLastError()));
        UnregisterClassW(kControlWndClass, wc.hInstance);
        if (hDefaultDesk) {
            if (hOrigDesk) SetThreadDesktop(hOrigDesk);
            CloseDesktop(hDefaultDesk);
        }
        return 0;
    }

    g_controlHwnd.store(hwnd, std::memory_order_release);
    RegisterAllHotkeys(hwnd);
    AcquirePowerSyncOwnershipIfAvailable();

    if (g_ownsPowerSync) {
        // Suppress the immediate registration callback while startup aligns Windows to ASUS
        g_suppressWinToAsusUntil.store(GetTickCount64() + 1500ULL, std::memory_order_release);

        if (g_powr.regNotify) {
            HRESULT hr = g_powr.regNotify(
                kEffectivePowerModeV1,
                EffectivePowerModeCallback,
                nullptr,
                &g_effectivePowerReg);
            if (FAILED(hr)) {
                ModLog(L"PowerRegisterForEffectivePowerModeNotifications failed (hr=0x%08lX)",
                       static_cast<unsigned long>(hr));
            } else {
                ModLog(L"Registered PowerRegisterForEffectivePowerModeNotifications (userAC=%d, userDC=%d)",
                       g_powr.getUserAC ? 1 : 0, g_powr.getUserDC ? 1 : 0);
            }
        }

        g_regWatchStopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (g_regWatchStopEvent) {
            g_regWatchThread = CreateThread(nullptr, 0, AsusRegWatchThreadProc, nullptr, 0, nullptr);
        }

        // Initial one-shot sync: align Windows Power Mode to current ASUS Fan Mode on startup
        HandleAsusRegistrySync();
    }

    if (!g_stopping.load(std::memory_order_acquire)) {
        MSG msg;
        while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            if (g_stopping.load(std::memory_order_acquire)) {
                break;
            }
        }
    }

    if (g_regWatchStopEvent) {
        SetEvent(g_regWatchStopEvent);
    }
    bool regWatchExited = true;
    if (g_regWatchThread) {
        regWatchExited = g_hookDrain.WaitWorkerOrPin(
            g_regWatchThread,
            2000,
            L"AsusRegWatchThread",
            reinterpret_cast<const void*>(&WinlogonWorkerThreadProc));
        CloseHandle(g_regWatchThread);
        g_regWatchThread = nullptr;
    }
    if (regWatchExited && g_regWatchStopEvent) {
        CloseHandle(g_regWatchStopEvent);
        g_regWatchStopEvent = nullptr;
    }

    if (g_effectivePowerReg && g_powr.unregNotify) {
        g_powr.unregNotify(g_effectivePowerReg);
        g_effectivePowerReg = nullptr;
    }

    ReleasePowerSyncOwnership();
    UnregisterAllHotkeys(hwnd);
    g_controlHwnd.exchange(nullptr, std::memory_order_acq_rel);
    DestroyWindow(hwnd);
    UnregisterClassW(kControlWndClass, wc.hInstance);

    if (hDefaultDesk) {
        if (hOrigDesk) SetThreadDesktop(hOrigDesk);
        CloseDesktop(hDefaultDesk);
    }
    return 0;
}

}  // namespace

// ============================================================================
// Windhawk Lifecycle
// ============================================================================

namespace {

void CleanupInitFailure() {
    if (g_actionPipeStopEvent) {
        CloseHandle(g_actionPipeStopEvent);
        g_actionPipeStopEvent = nullptr;
    }
    if (g_bridgeStopEvent) {
        CloseHandle(g_bridgeStopEvent);
        g_bridgeStopEvent = nullptr;
    }
    if (g_powr.hMod) {
        FreeLibrary(g_powr.hMod);
        g_powr.hMod = nullptr;
    }
    g_fileLogger.SetEnabled(false);
    g_fileLogger.ClearPath();
    if (g_settingsLockInit) {
        DeleteCriticalSection(&g_settingsLock);
        g_settingsLockInit = false;
    }
}

void SignalStopAndWakeWorker() {
    g_stopping.store(true, std::memory_order_release);
    g_hookDrain.BeginUnloading();
    if (g_role == ProcessRole::AsusOptimization) {
        if (g_bridgeStopEvent) {
            SetEvent(g_bridgeStopEvent);
        }
    } else if (g_role == ProcessRole::Winlogon) {
        if (g_actionPipeStopEvent) {
            SetEvent(g_actionPipeStopEvent);
        }
        if (g_regWatchStopEvent) {
            SetEvent(g_regWatchStopEvent);
        }
        HWND hwnd = g_controlHwnd.load(std::memory_order_acquire);
        if (hwnd) {
            PostMessageW(hwnd, WM_QUIT, 0, 0);
        }
        if (g_workerThreadId != 0) {
            PostThreadMessageW(g_workerThreadId, WM_QUIT, 0, 0);
        }
    }
}

}  // namespace

BOOL Wh_ModInit() {
    g_hookDrain.Reset();
    InitializeCriticalSection(&g_settingsLock);
    g_settingsLockInit = true;
    LoadSettings();
    g_stopping.store(false, std::memory_order_release);
    g_role = DetectProcessRole();

    if (g_role == ProcessRole::AsusOptimization) {
        ModLog(L"ASUS Tweaks v0.4.0 initializing in AsusOptimization.exe");
        g_pCheckNotification = ResolveAsusCheckNotification();
        ResolveAsusBatteryHealthFunctions();
        if (!g_pCheckNotification) {
            ModLog(L"Could not resolve CheckNotification; bridge disabled");
            CleanupInitFailure();
            return FALSE;
        }
        if (Wh_SetFunctionHook(
                reinterpret_cast<void*>(g_pCheckNotification),
                reinterpret_cast<void*>(HookedCheckNotification),
                reinterpret_cast<void**>(&g_origCheckNotification))) {
            g_checkNotificationHooked = true;
            ModLog(L"Hooked AsusOptimization!CheckNotification for Fn-key remapping");
        } else {
            ModLog(L"Warning: Wh_SetFunctionHook(CheckNotification) failed; bridge still active");
        }

        g_bridgeStopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (!g_bridgeStopEvent) {
            CleanupInitFailure();
            return FALSE;
        }
        g_bridgeThread = CreateThread(nullptr, 0, AsusBridgeThreadProc, nullptr, 0, nullptr);
        if (!g_bridgeThread) {
            CleanupInitFailure();
            return FALSE;
        }
        return TRUE;
    }

    if (g_role == ProcessRole::Winlogon) {
        ModLog(L"ASUS Tweaks v0.4.0 initializing in winlogon.exe");
        InitPowrProfApi();
        g_actionPipeStopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (g_actionPipeStopEvent) {
            g_actionPipeThread = CreateThread(nullptr, 0, WinlogonActionPipeThreadProc, nullptr, 0, nullptr);
        }
        g_workerThread = CreateThread(nullptr, 0, WinlogonWorkerThreadProc, nullptr, 0, &g_workerThreadId);
        if (!g_workerThread) {
            ModLog(L"Failed to start Winlogon worker thread (err=%lu)",
                   static_cast<unsigned long>(GetLastError()));
            g_stopping.store(true, std::memory_order_release);
            if (g_actionPipeStopEvent) {
                SetEvent(g_actionPipeStopEvent);
            }
            bool actionPipeExited = true;
            if (g_actionPipeThread) {
                actionPipeExited = g_hookDrain.WaitWorkerOrPin(
                    g_actionPipeThread,
                    1500,
                    L"WinlogonActionPipeThread(init)",
                    reinterpret_cast<const void*>(&Wh_ModInit));
                CloseHandle(g_actionPipeThread);
                g_actionPipeThread = nullptr;
            }
            if (actionPipeExited) {
                CleanupInitFailure();
            } else {
                if (g_powr.hMod) {
                    FreeLibrary(g_powr.hMod);
                    g_powr.hMod = nullptr;
                }
            }
            return FALSE;
        }
        return TRUE;
    }

    CleanupInitFailure();
    return FALSE;
}

void Wh_ModSettingsChanged() {
    LoadSettings();
    HWND hwnd = g_controlHwnd.load(std::memory_order_acquire);
    if (g_role == ProcessRole::Winlogon && hwnd) {
        PostMessageW(hwnd, kMsgReloadSettings, 0, 0);
    }
}

void Wh_ModBeforeUninit() {
    g_hookDrain.BeginUnloading();
    SignalStopAndWakeWorker();
    if (g_role == ProcessRole::AsusOptimization && g_checkNotificationHooked) {
        g_hookDrain.DrainAndPin(
            L"Wh_ModBeforeUninit",
            2000,
            reinterpret_cast<const void*>(&Wh_ModBeforeUninit));
    }
}

void Wh_ModUninit() {
    SignalStopAndWakeWorker();
    bool workerExited = true;

    if (g_role == ProcessRole::AsusOptimization) {
        if (g_checkNotificationHooked) {
            if (!g_hookDrain.DrainAndPin(L"Wh_ModUninit", 2000, reinterpret_cast<const void*>(&Wh_ModUninit))) {
                workerExited = false;
            }
        }
        if (g_bridgeThread) {
            if (!g_hookDrain.WaitWorkerOrPin(
                    g_bridgeThread,
                    3000,
                    L"AsusBridgeThread",
                    reinterpret_cast<const void*>(&Wh_ModUninit))) {
                workerExited = false;
            }
            CloseHandle(g_bridgeThread);
            g_bridgeThread = nullptr;
        }
        if (workerExited && g_bridgeStopEvent) {
            CloseHandle(g_bridgeStopEvent);
            g_bridgeStopEvent = nullptr;
        }
    } else if (g_role == ProcessRole::Winlogon) {
        if (g_actionPipeThread) {
            if (!g_hookDrain.WaitWorkerOrPin(
                    g_actionPipeThread,
                    3000,
                    L"WinlogonActionPipeThread",
                    reinterpret_cast<const void*>(&Wh_ModUninit))) {
                workerExited = false;
            }
            CloseHandle(g_actionPipeThread);
            g_actionPipeThread = nullptr;
        }
        if (workerExited && g_actionPipeStopEvent) {
            CloseHandle(g_actionPipeStopEvent);
            g_actionPipeStopEvent = nullptr;
        }
        if (g_workerThread) {
            // Retry WM_QUIT once briefly in case the worker created its message queue right after SignalStopAndWakeWorker
            if (WaitForSingleObject(g_workerThread, 150) == WAIT_TIMEOUT) {
                SignalStopAndWakeWorker();
                if (!g_hookDrain.WaitWorkerOrPin(
                        g_workerThread,
                        3000,
                        L"WinlogonWorkerThread",
                        reinterpret_cast<const void*>(&Wh_ModUninit))) {
                    workerExited = false;
                }
            }
            CloseHandle(g_workerThread);
            g_workerThread = nullptr;
        }
        g_workerThreadId = 0;
        if (workerExited && g_powr.hMod) {
            FreeLibrary(g_powr.hMod);
            g_powr.hMod = nullptr;
        }
    }

    ModLog(L"ASUS Tweaks uninitialized (workerExited=%d)", workerExited ? 1 : 0);
    if (workerExited && !g_hookDrain.IsModulePinned()) {
        g_fileLogger.SetEnabled(false);
        g_fileLogger.ClearPath();
        if (g_settingsLockInit) {
            DeleteCriticalSection(&g_settingsLock);
            g_settingsLockInit = false;
        }
    }
}
