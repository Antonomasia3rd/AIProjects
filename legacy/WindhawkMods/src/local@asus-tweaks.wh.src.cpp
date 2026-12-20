// ==WindhawkMod==
// @id              asus-tweaks
// @name            ASUS Tweaks
// @description     Native ASUS Optimization bridge + RDP-safe hotkeys + event-driven Windows Power Mode sync (Performance Mode, Keyboard Backlight, Fn-Lock, Mic Mute LED & Pulse)
// @version         0.2.0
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
and **Winlogon** (`winlogon.exe`) so ASUS laptop hardware controls work over Remote
Desktop (RDP) and stay 100% synchronized with MyASUS, `AsusOSD.exe`, and Windows
Power Mode.

## How it works

Instead of writing raw `\\.\ATKACPI` IOCTLs behind MyASUS's back or polling broken
`DSTS` endpoints, **ASUS Tweaks** uses two lightweight roles:

1. **`AsusOptimization.exe` bridge** — resolves ASUS's native `CheckNotification`
   dispatcher via symbol-free offline PE structural resolution (zero PDBs, survives
   driver updates) and exposes a local `SYSTEM`/Admin-only named pipe
   (`\\.\pipe\AsusTweaks_OptBridge`). This invokes ASUS's real handlers for `Fn+F`
   (`0x9D`), keyboard backlight (`0xC7`), and Fn-Lock (`0x4E`) directly—bypassing
   ASUS's `ActiveConsoleId` check so hotkeys and sync work identically over **RDP**
   and the physical console, with full MyASUS + registry + native OSD sync.
2. **`winlogon.exe` controller** — registers standard RDP-safe hotkeys on
   `WinSta0\Default`, watches `HKLM\SOFTWARE\ASUS\ASUS System Control Interface\AsusOptimization\ASUS Keyboard Hotkeys`
   via `RegNotifyChangeKeyValue` (zero polling), and registers
   `PowerRegisterForEffectivePowerModeNotifications` for instant bidirectional
   Windows Power Mode ↔ ASUS Fan Mode sync:
   - **Best power efficiency** ↔ **Whisper** (`QuietFan = 1`)
   - **Balanced** ↔ **Standard** (`QuietFan = 0`)
   - **Best performance** ↔ **Performance** (`QuietFan = 2`)

## Features

- **Bidirectional Windows Power Mode ↔ ASUS Fan Mode Sync** (event-driven, instant)
- **RDP-Safe Standard Hotkeys** (customizable in Settings):
  - `Win+Shift+F` — Cycle Performance / Fan Mode (with native OSD + MyASUS + Windows sync)
  - `Win+Shift+K` — Cycle Keyboard Backlight (`Off → Low → Medium → High → Off`, synced with MyASUS)
  - `Win+Shift+Esc` — Toggle Fn-Lock (`FnSwitch` + `DEVS 0x100023` + MyASUS + OSD)
  - `Win+Shift+F9` — Toggle Mic Mute LED independently (`\\.\ATKACPI` `DEVS 0x00040017`)
  - `Win+Shift+P` — Pulse Mic Mute LED / Keyboard Backlight (visual alert, restores prior state)
- **Optional Battery Charge Limit** (off by default so MyASUS Battery Health Charging stays in control unless enabled)

## Notes

- After installing or updating, restart the **ASUSOptimization** service once
  (`Restart-Service ASUSOptimization`) or reboot so the bridge loads into
  `AsusOptimization.exe`.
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
    with Windows Power Mode overlay (Best power efficiency / Balanced / Best performance)
    using instant registry and power notifications.
- showOsdOnPowerSync: false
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
  - toggleMicMuteLed: "Win+Shift+F9"
    $name: Toggle Mic Mute LED hotkey
    $description: Directly toggles the microphone mute indicator LED without changing audio mute state. Leave empty to disable.
  - pulseIndicators: "Win+Shift+P"
    $name: Pulse LED / Backlight hotkey
    $description: Pulses the configured hardware indicator(s) and restores previous state. Leave empty to disable.
  $name: Hotkeys
- pulse:
  - pulseMicLed: true
    $name: Pulse Mic Mute LED
    $description: Blink the microphone mute LED when the pulse hotkey is pressed.
  - pulseKbBacklight: false
    $name: Pulse Keyboard Backlight
    $description: Blink the keyboard backlight and restore its previous MyASUS level when the pulse hotkey is pressed.
  - pulseCount: 3
    $name: Pulse count
    $description: Number of blinks per pulse trigger (1 to 10).
  - pulseIntervalMs: 140
    $name: Pulse interval (ms)
    $description: Duration of each on/off step in milliseconds (50 to 1000).
  $name: Hardware Indicator Pulse
- battery:
  - applyChargeLimitOnStartup: false
    $name: Apply battery charge limit on startup
    $description: Off by default so MyASUS Battery Health Charging remains in control.
  - chargeLimitPercent: 80
    $name: Battery charge limit (%)
    $description: Maximum charge threshold (40 to 100) when startup charge limit is enabled.
  $name: Battery Charge Limit (Optional)
- diagnostics:
  - debugLogging: true
    $name: Enable Windhawk debug logging
    $description: Log bridge, hotkey, and power-sync events via Wh_Log.
  - fileLogging: false
    $name: Enable persistent file logging
    $description: Write timestamped log lines to the configured log file path.
  - fileLogPath: ""
    $name: Log file path
    $description: Path to the log file when file logging is enabled (supports %ProgramData%, %TEMP%, etc.).
  $name: Diagnostics
*/
// ==/WindhawkModSettings==

// @include-dep "dependencies/WindhawkCommon/wh_hook_drain.h"
// @include-dep "dependencies/WindhawkCommon/wh_file_log.h"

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
constexpr wchar_t kPowerSyncMutexName[] = L"Global\\AsusTweaks_PowerSyncOwner";
constexpr wchar_t kAsusHotkeyRegSubkey[] =
    L"SOFTWARE\\ASUS\\ASUS System Control Interface\\AsusOptimization\\ASUS Keyboard Hotkeys";
constexpr wchar_t kAcpiSimMsgName[] =
    L"ACPI Simulation through ATKHotkey from Application";
constexpr wchar_t kHControlClassName[] = L"HCONTROL";
constexpr wchar_t kControlWndClass[] = L"AsusTweaksControlWindowClass";

constexpr uint32_t kBridgeMagic = 0x41535554;  // 'ASUT'

// Verified ASUS CheckNotification notify codes (from AsusOptimization.exe 2.1.78.0):
constexpr uint32_t kNotifyFanMode = 0x9D;      // 0=cycle+OSD, 0x80+m=set silent, 0x200+m=set+OSD
constexpr uint32_t kNotifyKbBacklight = 0xC7;  // 0=cycle+OSD, 0x80+lvl=set silent, 0x100+lvl=set+OSD
constexpr uint32_t kNotifyFnLock = 0x4E;       // 0=toggle+OSD, 1=toggle silent

// Verified ASUS VivoBook fan mode values (QuietFan / QuietFanDC registry & DEVS 0x00110019):
constexpr int kAsusModeStandard = 0;
constexpr int kAsusModeWhisper = 1;
constexpr int kAsusModePerformance = 2;
constexpr int kAsusModeFullSpeed = 3;

// Direct ATKACPI constants (used only for independent Mic Mute LED / pulse / optional battery limit):
constexpr DWORD kIoctlAtkAcpi = 0x0022240C;
constexpr uint32_t kAcpiMethodDevs = 0x53564544;  // 'DEVS'
constexpr uint32_t kDevMicMuteLed = 0x00040017;
constexpr uint32_t kDevKbBrightness = 0x00050021;
constexpr uint32_t kDevBatteryLimit = 0x00120057;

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

// Hotkey IDs (Winlogon worker thread)
constexpr int kHotkeyIdCyclePerf = 0x5A00;
constexpr int kHotkeyIdCycleKb = 0x5A01;
constexpr int kHotkeyIdToggleFnLock = 0x5A02;
constexpr int kHotkeyIdToggleMicLed = 0x5A03;
constexpr int kHotkeyIdPulseIndicators = 0x5A04;

// Custom worker messages
constexpr UINT kMsgReloadSettings = WM_APP + 1;
constexpr UINT kMsgPowerOverlayChanged = WM_APP + 2;
constexpr UINT kMsgAsusRegChanged = WM_APP + 3;

enum class ProcessRole {
    Unknown,
    Winlogon,
    AsusOptimization,
};

struct BridgeRequest {
    uint32_t magic;
    uint32_t notifyCode;
    uint32_t param;
};

struct BridgeResponse {
    uint32_t status;  // 1 = dispatched, 0 = failed
};

struct HotkeySpec {
    UINT modifiers = 0;
    UINT vk = 0;
    bool valid = false;
    std::wstring text;
};

struct ModSettings {
    bool syncPowerMode = true;
    bool showOsdOnPowerSync = false;
    bool showOsdOnHotkeys = true;

    std::wstring cyclePerfModeHotkey = L"Win+Shift+F";
    std::wstring cycleKbBacklightHotkey = L"Win+Shift+K";
    std::wstring toggleFnLockHotkey = L"Win+Shift+Esc";
    std::wstring toggleMicMuteLedHotkey = L"Win+Shift+F9";
    std::wstring pulseIndicatorsHotkey = L"Win+Shift+P";

    bool pulseMicLed = true;
    bool pulseKbBacklight = false;
    int pulseCount = 3;
    int pulseIntervalMs = 140;

    bool applyChargeLimitOnStartup = false;
    int chargeLimitPercent = 80;

    bool debugLogging = true;
    bool enableFileLogging = false;
    std::wstring logFilePath;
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

// AsusOptimization.exe bridge state
using CheckNotificationFn = void(__fastcall*)(DWORD dwNotifyCode, DWORD dwParam, DWORD dwFromBios);
CheckNotificationFn g_pCheckNotification = nullptr;
HANDLE g_bridgeThread = nullptr;
HANDLE g_bridgeStopEvent = nullptr;

// Winlogon.exe worker state
HANDLE g_workerThread = nullptr;
DWORD g_workerThreadId = 0;
HANDLE g_regWatchThread = nullptr;
HANDLE g_regWatchStopEvent = nullptr;
HWND g_controlHwnd = nullptr;
HANDLE g_powerSyncMutex = nullptr;
bool g_ownsPowerSync = false;
PVOID g_effectivePowerReg = nullptr;

// Anti-loop sync state (guarded on worker thread + atomic timestamps)
std::atomic<ULONGLONG> g_suppressWinToAsusUntil{0};
std::atomic<ULONGLONG> g_suppressAsusToWinUntil{0};
std::atomic<int> g_lastSyncedAsusMode{-1};
std::atomic<int> g_micLedState{0};
std::atomic<bool> g_pulseActive{false};

// ============================================================================
// Logging
// ============================================================================

void ModLog(const wchar_t* fmt, ...) {
    bool dbg = true;
    bool fileLog = false;
    if (g_settingsLockInit) {
        EnterCriticalSection(&g_settingsLock);
        dbg = g_settings.debugLogging;
        fileLog = g_settings.enableFileLogging;
        LeaveCriticalSection(&g_settingsLock);
    }
    if (!dbg && !fileLog) {
        return;
    }

    wchar_t body[1024];
    va_list args;
    va_start(args, fmt);
    _vsnwprintf_s(body, _countof(body), _TRUNCATE, fmt, args);
    va_end(args);

    if (dbg) {
        Wh_Log(L"%ls %ls", kModTag, body);
    }
    if (fileLog) {
        g_fileLogger.WriteMessage(__LINE__, __func__, body);
    }
}

// ============================================================================
// Settings Helpers
// ============================================================================

std::wstring ReadStringSetting(const wchar_t* name, const wchar_t* fallback) {
    PCWSTR val = Wh_GetStringSetting(name);
    std::wstring result = (val && val[0] != L'\0') ? std::wstring(val) : std::wstring(fallback ? fallback : L"");
    if (val) {
        Wh_FreeStringSetting(val);
    }
    return result;
}

std::wstring ReadRawStringSetting(const wchar_t* name) {
    PCWSTR val = Wh_GetStringSetting(name);
    std::wstring result = val ? std::wstring(val) : std::wstring();
    if (val) {
        Wh_FreeStringSetting(val);
    }
    return result;
}

int ClampInt(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

void LoadSettings() {
    ModSettings s;
    s.syncPowerMode = Wh_GetIntSetting(L"syncPowerMode") != 0;
    s.showOsdOnPowerSync = Wh_GetIntSetting(L"showOsdOnPowerSync") != 0;
    s.showOsdOnHotkeys = Wh_GetIntSetting(L"showOsdOnHotkeys") != 0;

    s.cyclePerfModeHotkey = ReadRawStringSetting(L"hotkeys.cyclePerfMode");
    s.cycleKbBacklightHotkey = ReadRawStringSetting(L"hotkeys.cycleKbBacklight");
    s.toggleFnLockHotkey = ReadRawStringSetting(L"hotkeys.toggleFnLock");
    s.toggleMicMuteLedHotkey = ReadRawStringSetting(L"hotkeys.toggleMicMuteLed");
    s.pulseIndicatorsHotkey = ReadRawStringSetting(L"hotkeys.pulseIndicators");

    s.pulseMicLed = Wh_GetIntSetting(L"pulse.pulseMicLed") != 0;
    s.pulseKbBacklight = Wh_GetIntSetting(L"pulse.pulseKbBacklight") != 0;
    s.pulseCount = ClampInt(Wh_GetIntSetting(L"pulse.pulseCount"), 1, 10);
    s.pulseIntervalMs = ClampInt(Wh_GetIntSetting(L"pulse.pulseIntervalMs"), 50, 1000);

    s.applyChargeLimitOnStartup = Wh_GetIntSetting(L"battery.applyChargeLimitOnStartup") != 0;
    s.chargeLimitPercent = ClampInt(Wh_GetIntSetting(L"battery.chargeLimitPercent"), 40, 100);

    s.debugLogging = Wh_GetIntSetting(L"diagnostics.debugLogging") != 0;
    s.enableFileLogging = Wh_GetIntSetting(L"diagnostics.fileLogging") != 0;
    s.logFilePath = ReadStringSetting(L"diagnostics.fileLogPath", L"");

    EnterCriticalSection(&g_settingsLock);
    g_settings = s;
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
// Role 1: AsusOptimization.exe — Symbol-Free PE Resolution & Bridge Pipe
// ============================================================================

struct UnwindInfoHeader {
    BYTE versionAndFlags;
    BYTE sizeOfProlog;
    BYTE countOfCodes;
    BYTE frameRegisterAndOffset;
};

constexpr BYTE kUnwFlagChainInfo = 0x04;

// Walks chained x64 RUNTIME_FUNCTION entries back to the root function start.
void* ResolveRootFunctionStart(void* codeAddr) {
    ULONG64 imageBase = 0;
    PRUNTIME_FUNCTION rf = RtlLookupFunctionEntry(reinterpret_cast<ULONG64>(codeAddr), &imageBase, nullptr);
    if (!rf || !imageBase) {
        return nullptr;
    }

    int guard = 0;
    while (rf && guard < 16) {
        ++guard;
        const auto* unwind = reinterpret_cast<const UnwindInfoHeader*>(imageBase + rf->UnwindData);
        BYTE flags = static_cast<BYTE>(unwind->versionAndFlags >> 3);
        if ((flags & kUnwFlagChainInfo) == 0) {
            return reinterpret_cast<void*>(imageBase + rf->BeginAddress);
        }
        // Chained RUNTIME_FUNCTION follows the unwind code array (padded to even count)
        size_t alignedCodes = (static_cast<size_t>(unwind->countOfCodes) + 1u) & ~static_cast<size_t>(1u);
        const auto* chained = reinterpret_cast<const RUNTIME_FUNCTION*>(
            reinterpret_cast<const BYTE*>(unwind) + sizeof(UnwindInfoHeader) + alignedCodes * 2u);
        rf = const_cast<PRUNTIME_FUNCTION>(chained);
    }
    return nullptr;
}

CheckNotificationFn ResolveAsusCheckNotification() {
    HMODULE hMod = GetModuleHandleW(nullptr);
    if (!hMod) {
        return nullptr;
    }

    const auto* base = reinterpret_cast<const BYTE*>(hMod);
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE) {
        return nullptr;
    }
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE) {
        return nullptr;
    }

    const IMAGE_SECTION_HEADER* sections = IMAGE_FIRST_SECTION(nt);
    const WORD numSections = nt->FileHeader.NumberOfSections;

    const char kAnchor[] = "CheckNotification, dwNotifyCode = 0x%x, dwParam = 0x%x";
    const size_t kAnchorLen = sizeof(kAnchor);  // includes NUL terminator

    const BYTE* anchorAddr = nullptr;
    const IMAGE_SECTION_HEADER* textSec = nullptr;

    for (WORD i = 0; i < numSections; ++i) {
        const IMAGE_SECTION_HEADER& sec = sections[i];
        const BYTE* secStart = base + sec.VirtualAddress;
        const size_t secSize = sec.Misc.VirtualSize;

        if ((sec.Characteristics & IMAGE_SCN_MEM_EXECUTE) != 0 && !textSec) {
            textSec = &sec;
        }
        if ((sec.Characteristics & IMAGE_SCN_MEM_READ) != 0 &&
            (sec.Characteristics & IMAGE_SCN_MEM_EXECUTE) == 0 &&
            !anchorAddr && secSize >= kAnchorLen) {
            for (size_t off = 0; off + kAnchorLen <= secSize; ++off) {
                if (std::memcmp(secStart + off, kAnchor, kAnchorLen) == 0) {
                    anchorAddr = secStart + off;
                    break;
                }
            }
        }
    }

    if (!anchorAddr || !textSec) {
        ModLog(L"PE resolve failed: anchor=%p textSec=%p", anchorAddr, textSec);
        return nullptr;
    }

    // Scan .text for RIP-relative LEA reg, [rip + disp32] targeting anchorAddr
    const BYTE* textStart = base + textSec->VirtualAddress;
    const size_t textSize = textSec->Misc.VirtualSize;
    const BYTE* xrefAddr = nullptr;

    for (size_t i = 0; i + 7 <= textSize; ++i) {
        BYTE rex = textStart[i];
        if ((rex == 0x48 || rex == 0x4C) &&
            textStart[i + 1] == 0x8D &&
            (textStart[i + 2] & 0xC7) == 0x05) {
            int32_t disp = 0;
            std::memcpy(&disp, textStart + i + 3, sizeof(disp));
            const BYTE* target = textStart + i + 7 + disp;
            if (target == anchorAddr) {
                xrefAddr = textStart + i;
                break;
            }
        }
    }

    if (!xrefAddr) {
        ModLog(L"PE resolve failed: no RIP-relative xref to CheckNotification anchor");
        return nullptr;
    }

    void* fnStart = ResolveRootFunctionStart(const_cast<BYTE*>(xrefAddr));
    if (!fnStart) {
        ModLog(L"PE resolve failed: RtlLookupFunctionEntry/CHAININFO walk returned null");
        return nullptr;
    }

    ModLog(L"Resolved AsusOptimization!CheckNotification at RVA 0x%08lX",
           static_cast<unsigned long>(reinterpret_cast<const BYTE*>(fnStart) - base));
    return reinterpret_cast<CheckNotificationFn>(fnStart);
}

DWORD WINAPI AsusBridgeThreadProc(LPVOID) {
    // Allow SYSTEM and Built-in Administrators to connect to the bridge pipe.
    PSECURITY_DESCRIPTOR pSd = nullptr;
    SECURITY_ATTRIBUTES sa = {};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = FALSE;
    if (ConvertStringSecurityDescriptorToSecurityDescriptorW(
            L"D:(A;;GA;;;SY)(A;;GA;;;BA)", SDDL_REVISION_1, &pSd, nullptr)) {
        sa.lpSecurityDescriptor = pSd;
    }

    HANDLE hConnectEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!hConnectEvent) {
        if (pSd) LocalFree(pSd);
        return 0;
    }

    ModLog(L"AsusOptimization bridge pipe listening on %ls", kBridgePipeName);

    while (!g_stopping.load(std::memory_order_acquire)) {
        HANDLE hPipe = CreateNamedPipeW(
            kBridgePipeName,
            PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED,
            PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT,
            PIPE_UNLIMITED_INSTANCES,
            sizeof(BridgeResponse),
            sizeof(BridgeRequest),
            2000,
            pSd ? &sa : nullptr);

        if (hPipe == INVALID_HANDLE_VALUE) {
            ModLog(L"CreateNamedPipeW failed (err=%lu)", static_cast<unsigned long>(GetLastError()));
            if (WaitForSingleObject(g_bridgeStopEvent, 1000) == WAIT_OBJECT_0) {
                break;
            }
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
                    CancelIoEx(hPipe, &ov);
                    CloseHandle(hPipe);
                    break;
                }
                DWORD dummy = 0;
                connected = GetOverlappedResult(hPipe, &ov, &dummy, FALSE);
            } else if (err == ERROR_PIPE_CONNECTED) {
                connected = TRUE;
            }
        }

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
                    CancelIoEx(hPipe, &readOv);
                    ok = FALSE;
                }
            }

            BridgeResponse resp = {0};
            if (ok && bytesRead == sizeof(req) && req.magic == kBridgeMagic && g_pCheckNotification) {
                ModLog(L"Bridge dispatch CheckNotification(0x%02lX, 0x%lX, 0)",
                       static_cast<unsigned long>(req.notifyCode),
                       static_cast<unsigned long>(req.param));
                HRESULT hrCo = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
                g_pCheckNotification(req.notifyCode, req.param, 0);
                if (SUCCEEDED(hrCo)) {
                    CoUninitialize();
                }
                resp.status = 1;
            }

            DWORD bytesWritten = 0;
            OVERLAPPED writeOv = {};
            writeOv.hEvent = hConnectEvent;
            ResetEvent(hConnectEvent);
            if (!WriteFile(hPipe, &resp, sizeof(resp), &bytesWritten, &writeOv) &&
                GetLastError() == ERROR_IO_PENDING) {
                WaitForSingleObject(hConnectEvent, 1000);
                GetOverlappedResult(hPipe, &writeOv, &bytesWritten, FALSE);
            }
            FlushFileBuffers(hPipe);
            DisconnectNamedPipe(hPipe);
        }

        CloseHandle(hPipe);
    }

    CloseHandle(hConnectEvent);
    if (pSd) {
        LocalFree(pSd);
    }
    return 0;
}

// ============================================================================
// Role 2: Winlogon.exe — Bridge Client, Registry State, ATKACPI LED, Power Sync
// ============================================================================

bool SendAsusNotifyViaBridge(uint32_t notifyCode, uint32_t param) {
    HANDLE hPipe = INVALID_HANDLE_VALUE;
    for (int attempt = 0; attempt < 3; ++attempt) {
        hPipe = CreateFileW(
            kBridgePipeName,
            GENERIC_READ | GENERIC_WRITE,
            0,
            nullptr,
            OPEN_EXISTING,
            0,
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

    DWORD mode = PIPE_READMODE_MESSAGE;
    SetNamedPipeHandleState(hPipe, &mode, nullptr, nullptr);

    BridgeRequest req = {kBridgeMagic, notifyCode, param};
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

// Direct ATKACPI DEVS write (for independent Mic Mute LED toggle/pulse and optional battery limit)
bool AtkAcpiDevs(uint32_t deviceId, uint32_t state) {
    HANDLE hDev = CreateFileW(
        L"\\\\.\\ATKACPI",
        GENERIC_READ | GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        nullptr);
    if (hDev == INVALID_HANDLE_VALUE) {
        return false;
    }

    uint32_t inBuf[4] = {kAcpiMethodDevs, 8u, deviceId, state};
    uint8_t outBuf[16] = {};
    DWORD returned = 0;
    BOOL ok = DeviceIoControl(
        hDev,
        kIoctlAtkAcpi,
        inBuf,
        sizeof(inBuf),
        outBuf,
        sizeof(outBuf),
        &returned,
        nullptr);
    CloseHandle(hDev);
    return ok != FALSE;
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
constexpr ULONG kEffectivePowerModeV2 = 2;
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
    PowerRegisterForEffectivePowerModeNotificationsFn regNotify = nullptr;
    PowerUnregisterFromEffectivePowerModeNotificationsFn unregNotify = nullptr;
};

PowrProfApi g_powr;

void InitPowrProfApi() {
    g_powr.hMod = LoadLibraryW(L"powrprof.dll");
    if (!g_powr.hMod) {
        return;
    }
    g_powr.getActual = reinterpret_cast<PowerGetActualOverlaySchemeFn>(
        GetProcAddress(g_powr.hMod, "PowerGetActualOverlayScheme"));
    g_powr.getEffective = reinterpret_cast<PowerGetEffectiveOverlaySchemeFn>(
        GetProcAddress(g_powr.hMod, "PowerGetEffectiveOverlayScheme"));
    g_powr.setActive = reinterpret_cast<PowerSetActiveOverlaySchemeFn>(
        GetProcAddress(g_powr.hMod, "PowerSetActiveOverlayScheme"));
    g_powr.regNotify = reinterpret_cast<PowerRegisterForEffectivePowerModeNotificationsFn>(
        GetProcAddress(g_powr.hMod, "PowerRegisterForEffectivePowerModeNotifications"));
    g_powr.unregNotify = reinterpret_cast<PowerUnregisterFromEffectivePowerModeNotificationsFn>(
        GetProcAddress(g_powr.hMod, "PowerUnregisterFromEffectivePowerModeNotifications"));
}

// Maps Windows overlay GUID -> ASUS mode (0=Standard, 1=Whisper, 2=Performance, -1=unknown)
int GetWindowsPowerOverlayAsAsusMode() {
    GUID guid = {};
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

bool SetWindowsPowerOverlayForAsusMode(int asusMode) {
    if (!g_powr.setActive) {
        return false;
    }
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
    DWORD res = g_powr.setActive(target);
    return res == ERROR_SUCCESS;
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

// Called on worker thread when Windows Power Mode overlay changes
void HandleWindowsPowerOverlaySync() {
    ModSettings s = GetSettingsCopy();
    if (!s.syncPowerMode || !g_ownsPowerSync) {
        return;
    }
    if (GetTickCount64() < g_suppressWinToAsusUntil.load(std::memory_order_acquire)) {
        return;
    }

    int winMode = GetWindowsPowerOverlayAsAsusMode();
    if (winMode < 0) {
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
    ModLog(L"Windows -> ASUS Fan Mode sync: %ls (param=0x%lX, ok=%d)",
           AsusModeName(winMode), static_cast<unsigned long>(param), ok ? 1 : 0);
}

VOID CALLBACK EffectivePowerModeCallback(ULONG /*Mode*/, VOID* /*Context*/) {
    if (g_stopping.load(std::memory_order_acquire)) {
        return;
    }
    HWND hwnd = g_controlHwnd;
    if (hwnd) {
        PostMessageW(hwnd, kMsgPowerOverlayChanged, 0, 0);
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
                HWND hwnd = g_controlHwnd;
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

// Hardware indicator pulse worker (runs asynchronously so hotkeys never block)
DWORD WINAPI PulseIndicatorsThreadProc(LPVOID) {
    ModSettings s = GetSettingsCopy();
    int prevKbLevel = ReadCurrentKbBacklightLevel();
    int prevMicState = g_micLedState.load(std::memory_order_acquire);

    for (int i = 0; i < s.pulseCount && !g_stopping.load(std::memory_order_acquire); ++i) {
        if (s.pulseMicLed) {
            AtkAcpiDevs(kDevMicMuteLed, 1u);
        }
        if (s.pulseKbBacklight) {
            AtkAcpiDevs(kDevKbBrightness, 0x83u);
        }
        Sleep(static_cast<DWORD>(s.pulseIntervalMs));
        if (g_stopping.load(std::memory_order_acquire)) {
            break;
        }
        if (s.pulseMicLed) {
            AtkAcpiDevs(kDevMicMuteLed, 0u);
        }
        if (s.pulseKbBacklight) {
            AtkAcpiDevs(kDevKbBrightness, 0x80u);
        }
        Sleep(static_cast<DWORD>(s.pulseIntervalMs));
    }

    // Restore prior states cleanly
    if (s.pulseMicLed) {
        AtkAcpiDevs(kDevMicMuteLed, prevMicState ? 1u : 0u);
    }
    if (s.pulseKbBacklight && prevKbLevel >= 0) {
        SendAsusNotify(kNotifyKbBacklight, 0x80u + static_cast<uint32_t>(prevKbLevel));
    }

    g_pulseActive.store(false, std::memory_order_release);
    return 0;
}

// ============================================================================
// Hotkey Parsing & Registration (Winlogon WinSta0\Default pattern)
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

UINT ParseVirtualKeyToken(const std::wstring& tok) {
    if (tok.size() == 1) {
        wchar_t c = tok[0];
        if ((c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9')) {
            return static_cast<UINT>(c);
        }
    }
    if (tok.size() >= 2 && tok[0] == L'F') {
        int n = _wtoi(tok.c_str() + 1);
        if (n >= 1 && n <= 24) {
            return static_cast<UINT>(VK_F1 + (n - 1));
        }
    }
    if (tok == L"SPACE") return VK_SPACE;
    if (tok == L"TAB") return VK_TAB;
    if (tok == L"ENTER" || tok == L"RETURN") return VK_RETURN;
    if (tok == L"ESC" || tok == L"ESCAPE") return VK_ESCAPE;
    if (tok == L"PAUSE") return VK_PAUSE;
    if (tok == L"INSERT" || tok == L"INS") return VK_INSERT;
    if (tok == L"DELETE" || tok == L"DEL") return VK_DELETE;
    if (tok == L"HOME") return VK_HOME;
    if (tok == L"END") return VK_END;
    if (tok == L"PGUP" || tok == L"PAGEUP") return VK_PRIOR;
    if (tok == L"PGDN" || tok == L"PAGEDOWN") return VK_NEXT;
    if (tok == L"UP") return VK_UP;
    if (tok == L"DOWN") return VK_DOWN;
    if (tok == L"LEFT") return VK_LEFT;
    if (tok == L"RIGHT") return VK_RIGHT;
    if (tok == L"PRINTSCREEN" || tok == L"PRTSC") return VK_SNAPSHOT;
    if (tok == L"OEM_3" || tok == L"`" || tok == L"~") return VK_OEM_3;
    if (tok == L"-") return VK_OEM_MINUS;
    if (tok == L"=") return VK_OEM_PLUS;
    if (tok == L"[") return VK_OEM_4;
    if (tok == L"]") return VK_OEM_6;
    if (tok == L";") return VK_OEM_1;
    if (tok == L"'") return VK_OEM_7;
    if (tok == L",") return VK_OEM_COMMA;
    if (tok == L".") return VK_OEM_PERIOD;
    if (tok == L"/") return VK_OEM_2;
    if (tok == L"\\") return VK_OEM_5;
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
        std::wstring tok = ToUpperWide(TrimWide(part));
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

void UnregisterAllHotkeys(HWND hwnd) {
    UnregisterHotKey(hwnd, kHotkeyIdCyclePerf);
    UnregisterHotKey(hwnd, kHotkeyIdCycleKb);
    UnregisterHotKey(hwnd, kHotkeyIdToggleFnLock);
    UnregisterHotKey(hwnd, kHotkeyIdToggleMicLed);
    UnregisterHotKey(hwnd, kHotkeyIdPulseIndicators);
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
    RegisterSingleHotkey(hwnd, kHotkeyIdToggleMicLed, L"Toggle Mic Mute LED", s.toggleMicMuteLedHotkey);
    RegisterSingleHotkey(hwnd, kHotkeyIdPulseIndicators, L"Pulse Indicators", s.pulseIndicatorsHotkey);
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
        case kHotkeyIdToggleMicLed: {
            int next = g_micLedState.load(std::memory_order_acquire) ? 0 : 1;
            bool ok = AtkAcpiDevs(kDevMicMuteLed, static_cast<uint32_t>(next));
            if (ok) {
                g_micLedState.store(next, std::memory_order_release);
            }
            ModLog(L"Hotkey Mic Mute LED -> %d (ok=%d)", next, ok ? 1 : 0);
            break;
        }
        case kHotkeyIdPulseIndicators: {
            bool expected = false;
            if (g_pulseActive.compare_exchange_strong(expected, true, std::memory_order_acq_rel)) {
                HANDLE hThread = CreateThread(nullptr, 0, PulseIndicatorsThreadProc, nullptr, 0, nullptr);
                if (hThread) {
                    CloseHandle(hThread);
                    ModLog(L"Hotkey Pulse Indicators started (mic=%d, kb=%d, count=%d)",
                           s.pulseMicLed ? 1 : 0, s.pulseKbBacklight ? 1 : 0, s.pulseCount);
                } else {
                    g_pulseActive.store(false, std::memory_order_release);
                }
            }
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
            HandleWindowsPowerOverlaySync();
            return 0;
        case kMsgAsusRegChanged:
            HandleAsusRegistrySync();
            return 0;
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
    // Attach to interactive user desktop (WinSta0\Default) so RegisterHotKey works on Console + RDP
    HDESK hOrigDesk = GetThreadDesktop(GetCurrentThreadId());
    HDESK hDefaultDesk = OpenDesktopW(L"Default", 0, FALSE,
                                      DESKTOP_READOBJECTS | DESKTOP_WRITEOBJECTS |
                                      DESKTOP_CREATEWINDOW | DESKTOP_HOOKCONTROL);
    if (hDefaultDesk) {
        SetThreadDesktop(hDefaultDesk);
    }

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = ControlWndProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = kControlWndClass;
    RegisterClassExW(&wc);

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
        if (hDefaultDesk) {
            if (hOrigDesk) SetThreadDesktop(hOrigDesk);
            CloseDesktop(hDefaultDesk);
        }
        return 0;
    }

    g_controlHwnd = hwnd;
    RegisterAllHotkeys(hwnd);
    AcquirePowerSyncOwnershipIfAvailable();

    if (g_ownsPowerSync) {
        if (g_powr.regNotify) {
            HRESULT hr = g_powr.regNotify(
                kEffectivePowerModeV2,
                EffectivePowerModeCallback,
                nullptr,
                &g_effectivePowerReg);
            if (FAILED(hr)) {
                ModLog(L"PowerRegisterForEffectivePowerModeNotifications failed (hr=0x%08lX)",
                       static_cast<unsigned long>(hr));
            }
        }

        g_regWatchStopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (g_regWatchStopEvent) {
            g_regWatchThread = CreateThread(nullptr, 0, AsusRegWatchThreadProc, nullptr, 0, nullptr);
        }

        // Initial one-shot sync: align Windows Power Mode to current ASUS Fan Mode on startup
        HandleAsusRegistrySync();

        // Optional startup battery charge limit
        ModSettings s = GetSettingsCopy();
        if (s.applyChargeLimitOnStartup) {
            bool ok = AtkAcpiDevs(kDevBatteryLimit, static_cast<uint32_t>(s.chargeLimitPercent));
            ModLog(L"Startup battery charge limit -> %d%% (ok=%d)", s.chargeLimitPercent, ok ? 1 : 0);
        }
    }

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (g_regWatchStopEvent) {
        SetEvent(g_regWatchStopEvent);
    }
    if (g_regWatchThread) {
        WaitForSingleObject(g_regWatchThread, 2000);
        CloseHandle(g_regWatchThread);
        g_regWatchThread = nullptr;
    }
    if (g_regWatchStopEvent) {
        CloseHandle(g_regWatchStopEvent);
        g_regWatchStopEvent = nullptr;
    }

    if (g_effectivePowerReg && g_powr.unregNotify) {
        g_powr.unregNotify(g_effectivePowerReg);
        g_effectivePowerReg = nullptr;
    }

    ReleasePowerSyncOwnership();
    UnregisterAllHotkeys(hwnd);
    DestroyWindow(hwnd);
    g_controlHwnd = nullptr;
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

BOOL Wh_ModInit() {
    InitializeCriticalSection(&g_settingsLock);
    g_settingsLockInit = true;
    LoadSettings();
    g_stopping.store(false, std::memory_order_release);
    g_role = DetectProcessRole();

    if (g_role == ProcessRole::AsusOptimization) {
        ModLog(L"ASUS Tweaks v0.2.0 initializing in AsusOptimization.exe");
        g_pCheckNotification = ResolveAsusCheckNotification();
        if (!g_pCheckNotification) {
            ModLog(L"Could not resolve CheckNotification; bridge disabled");
            return FALSE;
        }
        g_bridgeStopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (!g_bridgeStopEvent) {
            return FALSE;
        }
        g_bridgeThread = CreateThread(nullptr, 0, AsusBridgeThreadProc, nullptr, 0, nullptr);
        if (!g_bridgeThread) {
            CloseHandle(g_bridgeStopEvent);
            g_bridgeStopEvent = nullptr;
            return FALSE;
        }
        return TRUE;
    }

    if (g_role == ProcessRole::Winlogon) {
        ModLog(L"ASUS Tweaks v0.2.0 initializing in winlogon.exe");
        InitPowrProfApi();
        g_workerThread = CreateThread(nullptr, 0, WinlogonWorkerThreadProc, nullptr, 0, &g_workerThreadId);
        if (!g_workerThread) {
            ModLog(L"Failed to start Winlogon worker thread (err=%lu)",
                   static_cast<unsigned long>(GetLastError()));
            return FALSE;
        }
        return TRUE;
    }

    return FALSE;
}

void Wh_ModSettingsChanged() {
    LoadSettings();
    if (g_role == ProcessRole::Winlogon && g_controlHwnd) {
        PostMessageW(g_controlHwnd, kMsgReloadSettings, 0, 0);
    }
}

void Wh_ModUninit() {
    g_stopping.store(true, std::memory_order_release);

    if (g_role == ProcessRole::AsusOptimization) {
        if (g_bridgeStopEvent) {
            SetEvent(g_bridgeStopEvent);
        }
        if (g_bridgeThread) {
            g_hookDrain.WaitWorkerOrPin(g_bridgeThread, 3000, L"AsusBridgeThread", reinterpret_cast<const void*>(&Wh_ModUninit));
            CloseHandle(g_bridgeThread);
            g_bridgeThread = nullptr;
        }
        if (g_bridgeStopEvent) {
            CloseHandle(g_bridgeStopEvent);
            g_bridgeStopEvent = nullptr;
        }
    } else if (g_role == ProcessRole::Winlogon) {
        if (g_workerThreadId != 0) {
            PostThreadMessageW(g_workerThreadId, WM_QUIT, 0, 0);
        }
        if (g_workerThread) {
            g_hookDrain.WaitWorkerOrPin(g_workerThread, 3000, L"WinlogonWorkerThread", reinterpret_cast<const void*>(&Wh_ModUninit));
            CloseHandle(g_workerThread);
            g_workerThread = nullptr;
        }
        g_workerThreadId = 0;
        if (g_powr.hMod) {
            FreeLibrary(g_powr.hMod);
            g_powr.hMod = nullptr;
        }
    }

    ModLog(L"ASUS Tweaks uninitialized");
    g_fileLogger.SetEnabled(false);
    g_fileLogger.ClearPath();
    if (g_settingsLockInit) {
        DeleteCriticalSection(&g_settingsLock);
        g_settingsLockInit = false;
    }
}
