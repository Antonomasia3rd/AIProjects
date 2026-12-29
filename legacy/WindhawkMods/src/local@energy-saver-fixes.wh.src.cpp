// ==WindhawkMod==
// @id              energy-saver-fixes
// @name            Energy Saver Fixes
// @description     Restores legacy Battery Saver signals and fixes Energy Saver power-setting lag on Windows 11 24H2+
// @version         3.0.0
// @author          Antonomasia
// @github          https://github.com/Antonomasia3rd
// @include         svchost.exe
// @architecture    x86-64
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# Energy Saver Fixes

Fixes two Windows 11 24H2+ **Energy Saver** regressions from a single process (`svchost.exe` hosting the `Power` service / `umpo.dll`), **100% symbol-free** (no PDB downloads, no hardcoded build offsets):

## 1. Restore Legacy Battery Saver Signal

Starting in Windows 11 24H2, Microsoft replaced Battery Saver with **Energy Saver**, which uses a three-state model (`Off`, `Standard` when battery > 20% or on AC, and `HighSavings` when battery ≤ 20%).

In `ntoskrnl!PopEsEvaluateNextStateV2`, the 20% threshold is hardcoded (`cmp eax, 0x14`), and `ntoskrnl!PopEsPublishStateV2` only sets the legacy Battery Saver outputs (`WNF_PO_ENERGY_SAVER_STATE` bit 1 and `GUID_POWER_SAVING_STATUS = 1`) when `PopEsState == 0xF0` (`HighSavings`). As a result, third-party apps (Google Chrome, OneDrive, Battery Mode, Electron apps, and WinRT `PowerManager.EnergySaverStatus` callers) see Battery Saver as **Off** whenever Energy Saver is active above 20%.

Because `ntoskrnl!PopCreateNotificationName` grants `NT AUTHORITY\SYSTEM` full read/write (`0x1F0003`) on `GUID_POWER_SAVING_STATUS`'s WNF state—and `WNF_PO_ENERGY_SAVER_STATE` also grants `SYSTEM` write access—this fix does **not** inject into third-party apps:

1. Activates **only** inside the single `svchost.exe` instance hosting the `Power` service (`umpo.dll` / `-k DcomLaunch`, running as `NT AUTHORITY\SYSTEM`), and immediately unloads from all other `svchost.exe` processes.
2. Subscribes to `GUID_ENERGY_SAVER_STATUS`, `GUID_POWER_SAVING_STATUS`, and `GUID_ACDC_POWER_SOURCE` via `powrprof.dll!PowerSettingRegisterNotification`.
3. Whenever Energy Saver is active (`Standard` / `0x80`), republishes:
   - `WNF_PO_ENERGY_SAVER_STATE` (`0x41C6013DA3BC2075`) with bit 1 (`0x02`) set, fixing `GetSystemPowerStatus` and WinRT `PowerManager.EnergySaverStatus` / `EnergySaverStatusChanged`.
   - `GUID_POWER_SAVING_STATUS`'s WNF state (obtained via `NtPowerInformation(PowerSettingNotificationName)`) with `{changeStamp | 0x80000000, 4, 1}`, fixing `RegisterPowerSettingNotification` and `PowerSettingRegisterNotification` for all apps—including already-running ones, without restarting them.

## 2. Eliminate Energy Saver Power-Setting & Brightness Lag (`umpo.dll`)

On Windows 11 24H2/25H2, whenever Energy Saver is active (`UmpoOverlaySchemeSuspendMask != 0`), every `PowerApplySettingChanges`, `PowerSetActiveScheme`, and `PowerGetEffectiveOverlayScheme` call into `umpo.dll` invokes `UmpoInternalGetPowerModeSchema()` **without caching**.

`UmpoInternalGetPowerModeSchema()` calls `UmpoInternalGetOverlaySchemes()`, which performs a triple-nested registry enumeration across every overlay scheme × every power setting subgroup × every individual power setting in Windows (thousands of registry reads) just to compute a static 1-byte boolean (`GUID_POWER_MODE_PERFORMANCE` present or not). This stalls every power-setting update from **~0.3 ms** to **~100–270 ms** (200–575× slower). When adjusting screen brightness rapidly, `DisplayEnhancementService` receives its own `GUID_VIDEO_BRIGHTNESS` echo 280–1,500+ ms late—after its single-value echo cache has already advanced—causing Action Center, Fn keys, and third-party brightness tools to snap backward or oscillate.

This mod locates `umpo.dll!UmpoInternalGetPowerModeSchema` **symbol-free** via PE exception-table unwinding from its unique RIP-relative loads of `GUID_POWER_MODE_PERFORMANCE`, hooks it with `Wh_SetFunctionHook`, and caches its 1-byte boolean result (default 30-second TTL), dropping power-setting latency under Energy Saver back to **< 1 ms**.

## Notes

- On Windows 10 or Windows 11 23H2 and earlier (where `WNF_PO_ENERGY_SAVER_STATE_V2` does not exist), the mod detects this automatically and exits cleanly.
- On desktop PCs without a battery (`BatteryPresent == 0`), `kernel32!GetSystemPowerStatus` skips reading `WNF_PO_ENERGY_SAVER_STATE`, though `GUID_POWER_SAVING_STATUS` notifications and the `umpo.dll` cache fix still work.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- restoreLegacySignal: true
  $name: Restore legacy Battery Saver signal
  $description: Republishes legacy Battery Saver WNF state and GUID_POWER_SAVING_STATUS notifications whenever Energy Saver is active so third-party apps detect Energy Saver above 20% battery.
- onlyOnBattery: false
  $name: Only report Battery Saver on battery power (DC)
  $description: When disabled (default), any active Energy Saver state reports legacy Battery Saver as ON even while plugged in. When enabled, legacy Battery Saver is only reported when Energy Saver is active AND the device is running on battery (matching pre-24H2 DC-only Battery Saver behavior).
- cachePowerModeSchema: true
  $name: Fix Energy Saver power-setting & brightness lag
  $description: Caches the 1-byte result of umpo.dll!UmpoInternalGetPowerModeSchema to eliminate the 100-270 ms registry-scan stall on every power-setting and brightness update while Energy Saver is active.
- schemaCacheTtlSeconds: 30
  $name: Power mode schema cache TTL (seconds)
  $description: How long to reuse the cached UmpoInternalGetPowerModeSchema result before refreshing from the registry. Set to 0 to cache until settings change or the Power service restarts.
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
// @include-dep "dependencies/WindhawkCommon/wh_pe_resolve.h"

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

#include <powrprof.h>

#include <atomic>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <cwctype>

namespace {

#ifndef DEVICE_NOTIFY_CALLBACK
#define DEVICE_NOTIFY_CALLBACK 2
#endif

#ifndef PBT_POWERSETTINGCHANGE
#define PBT_POWERSETTINGCHANGE 0x8013
#endif

// {E00958C0-C213-4ACE-AC77-FECCED2EEEA5}
constexpr GUID kGuidPowerSavingStatus = {
    0xE00958C0, 0xC213, 0x4ACE, {0xAC, 0x77, 0xFE, 0xCC, 0xED, 0x2E, 0xEE, 0xA5}};

// {550E8400-E29B-41D4-A716-446655440000}
constexpr GUID kGuidEnergySaverStatus = {
    0x550E8400, 0xE29B, 0x41D4, {0xA7, 0x16, 0x44, 0x66, 0x55, 0x44, 0x00, 0x00}};

// {5D3E9A59-E9D5-4B00-A6BD-FF34FF516548}
constexpr GUID kGuidAcDcPowerSource = {
    0x5D3E9A59, 0xE9D5, 0x4B00, {0xA6, 0xBD, 0xFF, 0x34, 0xFF, 0x51, 0x65, 0x48}};

#if defined(_M_AMD64) || defined(__x86_64__)
// {3AF9B8D9-7C97-431D-AD78-34A8BFEA439F} (GUID_POWER_MODE_PERFORMANCE in umpo.dll)
constexpr uint8_t kGuidPowerModePerformanceBytes[16] = {
    0xD9, 0xB8, 0xF9, 0x3A, 0x97, 0x7C, 0x1D, 0x43,
    0xAD, 0x78, 0x34, 0xA8, 0xBF, 0xEA, 0x43, 0x9F};
#endif

// Verified from Windows 11 24H2/25H2 kernel32.dll & ntoskrnl.exe:
// WNF_PO_ENERGY_SAVER_STATE:    8-byte payload, dword[0] bit 1 (0x02) = legacy Battery Saver on
// WNF_PO_ENERGY_SAVER_STATE_V2: 4-byte payload, 0x00 = Off, 0x80 = Standard, 0xF0 = HighSavings
constexpr uint64_t kWnfPoEnergySaverState = 0x41C6013DA3BC2075ULL;
constexpr uint64_t kWnfPoEnergySaverStateV2 = 0x41C6013DA3BDC875ULL;

constexpr DWORD kEnergySaverV1EngagedBit = 0x02;
constexpr ULONG kSystemBatteryStateInfoLevel = 5;
constexpr ULONG kPowerSettingNotificationNameInfoLevel = 0x3A;
constexpr LONG kStatusUnsuccessful = static_cast<LONG>(0xC0000001L);
constexpr LONG kStatusBufferTooSmall = static_cast<LONG>(0xC0000023L);
constexpr int kMaxWnfCasAttempts = 4;

constexpr bool NtSuccess(LONG status) {
    return status >= 0;
}

using DeviceNotifyCallbackRoutine_t = ULONG(CALLBACK*)(PVOID context, ULONG type, PVOID setting);

struct DeviceNotifySubscribeParameters {
    DeviceNotifyCallbackRoutine_t Callback;
    PVOID Context;
};

struct PowerSettingNotificationNameInput {
    GUID settingGuid;
    ULONG sessionId;
};
static_assert(sizeof(PowerSettingNotificationNameInput) == 0x14,
              "PowerSettingNotificationNameInput must be 20 bytes");

struct PowerSettingWnfPayload {
    DWORD changeStamp;
    DWORD dataLength;
    DWORD data;
};
static_assert(sizeof(PowerSettingWnfPayload) == 12,
              "PowerSettingWnfPayload must be 12 bytes");

using NtQueryWnfStateData_t = LONG(NTAPI*)(
    const uint64_t* stateName,
    const void* typeId,
    const void* explicitScope,
    ULONG* changeStamp,
    PVOID buffer,
    ULONG* bufferSize);

using NtUpdateWnfStateData_t = LONG(NTAPI*)(
    const uint64_t* stateName,
    const void* buffer,
    ULONG length,
    const void* typeId,
    const void* explicitScope,
    ULONG matchingChangeStamp,
    ULONG checkStamp);

using NtPowerInformation_t = LONG(NTAPI*)(
    ULONG informationLevel,
    PVOID inputBuffer,
    ULONG inputBufferLength,
    PVOID outputBuffer,
    ULONG outputBufferLength);

using PowerSettingRegisterNotification_t = DWORD(WINAPI*)(
    LPCGUID settingGuid,
    DWORD flags,
    HANDLE recipient,
    PHPOWERNOTIFY registrationHandle);

using PowerSettingUnregisterNotification_t = DWORD(WINAPI*)(HPOWERNOTIFY registrationHandle);

using UmpoInternalGetPowerModeSchema_t = DWORD(WINAPI*)(BYTE* outIsNewSchema);

NtQueryWnfStateData_t g_ntQueryWnfStateData = nullptr;
NtUpdateWnfStateData_t g_ntUpdateWnfStateData = nullptr;
NtPowerInformation_t g_ntPowerInformation = nullptr;
PowerSettingRegisterNotification_t g_powerSettingRegister = nullptr;
PowerSettingUnregisterNotification_t g_powerSettingUnregister = nullptr;

HMODULE g_powrprofModule = nullptr;
bool g_powrprofOwned = false;

uint64_t g_powerSavingWnfName = 0;
HPOWERNOTIFY g_energySaverNotify = nullptr;
HPOWERNOTIFY g_powerSavingNotify = nullptr;
HPOWERNOTIFY g_acDcNotify = nullptr;

SRWLOCK g_syncLock = SRWLOCK_INIT;
std::atomic<bool> g_restoreLegacySignal{true};
std::atomic<bool> g_onlyOnBattery{false};
std::atomic<bool> g_cachePowerModeSchema{true};
std::atomic<ULONGLONG> g_schemaCacheTtlMs{30000ULL};
wh_common::HookDrainState g_hookDrain;
std::atomic<uint32_t> g_syntheticStampCounter{0};

UmpoInternalGetPowerModeSchema_t g_origUmpoInternalGetPowerModeSchema = nullptr;
SRWLOCK g_schemaCacheLock = SRWLOCK_INIT;
bool g_schemaCacheValid = false;
BYTE g_schemaCacheValue = 0;
ULONGLONG g_schemaCacheTickMs = 0;

bool ContainsCaseInsensitive(const wchar_t* haystack, const wchar_t* needle) {
    if (!haystack || !needle || !*needle) {
        return false;
    }
    for (const wchar_t* p = haystack; *p; ++p) {
        const wchar_t* a = p;
        const wchar_t* b = needle;
        while (*a && *b && std::towlower(*a) == std::towlower(*b)) {
            ++a;
            ++b;
        }
        if (!*b) {
            return true;
        }
    }
    return false;
}

bool HasServiceSwitch(const wchar_t* cmdLine, const wchar_t* expectedService) {
    if (!cmdLine) {
        return false;
    }
    const wchar_t* p = cmdLine;
    while (*p) {
        while (*p && std::iswspace(*p)) {
            ++p;
        }
        if (!*p) {
            break;
        }
        const wchar_t* tokStart = p;
        while (*p && !std::iswspace(*p)) {
            ++p;
        }
        const size_t tokLen = static_cast<size_t>(p - tokStart);
        if (tokLen == 2 && (tokStart[0] == L'-' || tokStart[0] == L'/') &&
            std::towlower(tokStart[1]) == L's') {
            if (!expectedService) {
                return true;
            }
            while (*p && std::iswspace(*p)) {
                ++p;
            }
            const wchar_t* argStart = p;
            while (*p && !std::iswspace(*p)) {
                ++p;
            }
            const wchar_t* argEnd = p;
            if (argEnd - argStart >= 2 && argStart[0] == L'"' && argEnd[-1] == L'"') {
                ++argStart;
                --argEnd;
            }
            const size_t argLen = static_cast<size_t>(argEnd - argStart);
            const size_t expLen = wcslen(expectedService);
            if (argLen == expLen) {
                bool match = true;
                for (size_t i = 0; i < expLen; ++i) {
                    if (std::towlower(argStart[i]) != std::towlower(expectedService[i])) {
                        match = false;
                        break;
                    }
                }
                if (match) {
                    return true;
                }
            }
        }
    }
    return false;
}

bool IsTargetPowerServiceHost() {
    if (GetModuleHandleW(L"umpo.dll") != nullptr) {
        return true;
    }
    const wchar_t* cmdLine = GetCommandLineW();
    if (!cmdLine) {
        return false;
    }
    if (HasServiceSwitch(cmdLine, nullptr)) {
        return HasServiceSwitch(cmdLine, L"Power");
    }
    return ContainsCaseInsensitive(cmdLine, L"DcomLaunch");
}

// ---------------------------------------------------------------------------
// Symbol-Free PE Resolution for umpo.dll!UmpoInternalGetPowerModeSchema
// ---------------------------------------------------------------------------

#if defined(_M_AMD64) || defined(__x86_64__)
bool HasRipRelMovLoadToTarget(
    const wh_common::pe::PeImageView& pe,
    uint32_t rangeStartRva,
    uint32_t rangeEndRva,
    uint32_t targetRva) noexcept {
    if (rangeEndRva <= rangeStartRva ||
        rangeEndRva - rangeStartRva < 7 ||
        !pe.IsRvaInBounds(rangeStartRva, rangeEndRva - rangeStartRva)) {
        return false;
    }
    const uint8_t* code = pe.base + rangeStartRva;
    const uint32_t len = rangeEndRva - rangeStartRva;
    for (uint32_t i = 0; i + 7 <= len; ++i) {
        // 64-bit MOV r64, qword ptr [rip + disp32]:
        // REX.W (0x48 or 0x4C), opcode 0x8B, ModRM with mod=00 rm=101 ((modrm & 0xC7) == 0x05).
        const uint8_t rex = code[i];
        if ((rex & 0xFB) != 0x48 || code[i + 1] != 0x8B || (code[i + 2] & 0xC7) != 0x05) {
            continue;
        }
        int32_t disp = 0;
        std::memcpy(&disp, code + i + 3, sizeof(disp));
        const int64_t resolved =
            static_cast<int64_t>(rangeStartRva + i + 7) + static_cast<int64_t>(disp);
        if (resolved == static_cast<int64_t>(targetRva)) {
            return true;
        }
    }
    return false;
}

void* ResolveUmpoInternalGetPowerModeSchema(HMODULE hUmpo, uint32_t* outRva) noexcept {
    if (outRva) {
        *outRva = 0;
    }
    if (!hUmpo) {
        return nullptr;
    }

    wh_common::pe::PeImageView pe;
    if (!pe.Init(hUmpo)) {
        return nullptr;
    }

    uint32_t textRva = 0;
    uint32_t textSize = 0;
    if (!pe.FindSection(".text", textRva, textSize) || textSize < 16) {
        return nullptr;
    }

    // Locate GUID_POWER_MODE_PERFORMANCE in read-only data (.rdata) or fallback to full image.
    uint32_t searchRva = 0;
    uint32_t searchSize = 0;
    if (!pe.FindSection(".rdata", searchRva, searchSize)) {
        searchRva = 0;
        searchSize = static_cast<uint32_t>(pe.imageSize);
    }

    uint32_t matchedFuncRva = 0;
    int matchCount = 0;

    if (searchSize >= sizeof(kGuidPowerModePerformanceBytes) &&
        pe.IsRvaInBounds(searchRva, searchSize)) {
        const uint8_t* searchBase = pe.base + searchRva;
        const uint32_t maxOffset =
            searchSize - static_cast<uint32_t>(sizeof(kGuidPowerModePerformanceBytes));
        for (uint32_t off = 0; off <= maxOffset; off += 4) {
            if (std::memcmp(searchBase + off, kGuidPowerModePerformanceBytes,
                            sizeof(kGuidPowerModePerformanceBytes)) != 0) {
                continue;
            }
            const uint32_t guidRva = searchRva + off;
            const uint8_t* textBase = pe.base + textRva;
            for (uint32_t i = 0; i + 7 <= textSize; ++i) {
                const uint8_t rex = textBase[i];
                if ((rex & 0xFB) != 0x48 || textBase[i + 1] != 0x8B ||
                    (textBase[i + 2] & 0xC7) != 0x05) {
                    continue;
                }
                int32_t disp = 0;
                std::memcpy(&disp, textBase + i + 3, sizeof(disp));
                const int64_t target =
                    static_cast<int64_t>(textRva + i + 7) + static_cast<int64_t>(disp);
                if (target != static_cast<int64_t>(guidRva)) {
                    continue;
                }

                const uint32_t hitRva = textRva + i;
                const uint32_t funcRva = pe.ResolveChainedRootFunctionRva(hitRva);
                if (funcRva == 0) {
                    continue;
                }
                if (matchCount > 0 && funcRva == matchedFuncRva) {
                    continue;
                }

                const RUNTIME_FUNCTION* rf = pe.FindRuntimeFunction(funcRva);
                if (!rf || rf->EndAddress <= rf->BeginAddress) {
                    continue;
                }
                const uint32_t funcSize = rf->EndAddress - rf->BeginAddress;
                if (funcSize < 0x40 || funcSize > 0x240) {
                    continue;
                }

                // UmpoInternalGetPowerModeSchema loads both 8-byte halves of
                // GUID_POWER_MODE_PERFORMANCE (guidRva and guidRva + 8) via MOV r64, [rip+disp32].
                if (!HasRipRelMovLoadToTarget(pe, rf->BeginAddress, rf->EndAddress, guidRva + 8)) {
                    continue;
                }

                matchedFuncRva = funcRva;
                ++matchCount;
                if (matchCount > 1) {
                    return nullptr;
                }
            }
        }
    }

    if (matchCount != 1 || matchedFuncRva == 0) {
        return nullptr;
    }

    if (outRva) {
        *outRva = matchedFuncRva;
    }
    return const_cast<uint8_t*>(pe.base + matchedFuncRva);
}
#else
void* ResolveUmpoInternalGetPowerModeSchema(HMODULE hUmpo, uint32_t* outRva) noexcept {
    if (outRva) {
        *outRva = 0;
    }
    if (!hUmpo) {
        return nullptr;
    }
    WH_FIND_SYMBOL sym{};
    HANDLE find = Wh_FindFirstSymbol(hUmpo, nullptr, &sym);
    if (!find) {
        return nullptr;
    }
    void* matched = nullptr;
    do {
        const PCWSTR name = (sym.symbol && *sym.symbol) ? sym.symbol : sym.symbolDecorated;
        if (name && wcscmp(name, L"UmpoInternalGetPowerModeSchema") == 0) {
            matched = sym.address;
            break;
        }
    } while (Wh_FindNextSymbol(find, &sym));
    Wh_FindCloseSymbol(find);
    if (matched && outRva) {
        const auto base = reinterpret_cast<uintptr_t>(hUmpo);
        const auto addr = reinterpret_cast<uintptr_t>(matched);
        if (addr >= base) {
            *outRva = static_cast<uint32_t>(addr - base);
        }
    }
    return matched;
}
#endif

void InvalidatePowerModeSchemaCache() {
    AcquireSRWLockExclusive(&g_schemaCacheLock);
    g_schemaCacheValid = false;
    g_schemaCacheValue = 0;
    g_schemaCacheTickMs = 0;
    ReleaseSRWLockExclusive(&g_schemaCacheLock);
}

DWORD WINAPI UmpoInternalGetPowerModeSchemaHook(BYTE* outIsNewSchema) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    if (guard.IsUnloading() ||
        !g_origUmpoInternalGetPowerModeSchema ||
        !outIsNewSchema ||
        !g_cachePowerModeSchema.load(std::memory_order_relaxed)) {
        return g_origUmpoInternalGetPowerModeSchema
                   ? g_origUmpoInternalGetPowerModeSchema(outIsNewSchema)
                   : ERROR_INVALID_FUNCTION;
    }

    const ULONGLONG ttlMs = g_schemaCacheTtlMs.load(std::memory_order_relaxed);
    const ULONGLONG nowMs = GetTickCount64();

    AcquireSRWLockShared(&g_schemaCacheLock);
    if (g_schemaCacheValid &&
        (ttlMs == 0 || (nowMs - g_schemaCacheTickMs) < ttlMs)) {
        *outIsNewSchema = g_schemaCacheValue;
        ReleaseSRWLockShared(&g_schemaCacheLock);
        return ERROR_SUCCESS;
    }
    ReleaseSRWLockShared(&g_schemaCacheLock);

    // Invoke the original function without holding g_schemaCacheLock so
    // concurrent callers and settings invalidations are not blocked during a
    // slow 100-270 ms registry scan, and reentrant calls cannot deadlock.
    BYTE freshValue = 0;
    const DWORD result = g_origUmpoInternalGetPowerModeSchema(&freshValue);
    if (result == ERROR_SUCCESS) {
        AcquireSRWLockExclusive(&g_schemaCacheLock);
        g_schemaCacheValue = freshValue;
        g_schemaCacheTickMs = GetTickCount64();
        g_schemaCacheValid = true;
        ReleaseSRWLockExclusive(&g_schemaCacheLock);
        *outIsNewSchema = freshValue;
    }
    return result;
}

// ---------------------------------------------------------------------------
// Legacy Battery Saver WNF / Notification Restoration
// ---------------------------------------------------------------------------

bool QueryEnergySaverV2(DWORD* outState) {
    if (!g_ntQueryWnfStateData || !outState) {
        return false;
    }
    DWORD state = 0;
    ULONG size = sizeof(state);
    ULONG stamp = 0;
    LONG status = g_ntQueryWnfStateData(
        &kWnfPoEnergySaverStateV2, nullptr, nullptr, &stamp, &state, &size);
    if (!NtSuccess(status) || size != sizeof(state)) {
        return false;
    }
    *outState = state;
    return true;
}

bool IsOnBatteryPower() {
    if (!g_ntPowerInformation) {
        return false;
    }
    SYSTEM_BATTERY_STATE sbs{};
    LONG status = g_ntPowerInformation(
        kSystemBatteryStateInfoLevel, nullptr, 0, &sbs, sizeof(sbs));
    if (!NtSuccess(status)) {
        return false;
    }
    return sbs.BatteryPresent && !sbs.AcOnLine;
}

bool QueryPowerSavingWnfName(uint64_t* outWnfName) {
    if (!g_ntPowerInformation || !outWnfName) {
        return false;
    }
    PowerSettingNotificationNameInput input{};
    input.settingGuid = kGuidPowerSavingStatus;
    input.sessionId = static_cast<ULONG>(-1);

    uint64_t wnfName = 0;
    LONG status = g_ntPowerInformation(
        kPowerSettingNotificationNameInfoLevel,
        &input,
        sizeof(input),
        &wnfName,
        sizeof(wnfName));
    if (!NtSuccess(status) || wnfName == 0) {
        return false;
    }
    *outWnfName = wnfName;
    return true;
}

DWORD NextSyntheticChangeStamp(DWORD observedStamp = 0) {
    // High bit set (0x80000001..0xFFFFFFFF) so our stamp never collides with
    // ntoskrnl!PopPowerSettingChangeStamp (1..0x7FFFFFFF).
    if (observedStamp >= 0x80000001U) {
        const uint32_t observedSeq = observedStamp & 0x7FFFFFFFU;
        uint32_t cur = g_syntheticStampCounter.load(std::memory_order_relaxed);
        while (cur < observedSeq &&
               !g_syntheticStampCounter.compare_exchange_weak(
                   cur, observedSeq, std::memory_order_relaxed)) {
        }
    }
    while (true) {
        uint32_t cur = g_syntheticStampCounter.load(std::memory_order_relaxed);
        uint32_t next = (cur >= 0x7FFFFFFFU) ? 1U : (cur + 1U);
        if (g_syntheticStampCounter.compare_exchange_weak(
                cur, next, std::memory_order_relaxed)) {
            return 0x80000000U | next;
        }
    }
}

void PublishLegacyWnfEnergySaverBit(bool engaged) {
    for (int attempt = 0; attempt < kMaxWnfCasAttempts; ++attempt) {
        DWORD payload[2] = {1, 0xFFFFFFFFU};
        ULONG size = sizeof(payload);
        ULONG stamp = 0;
        LONG qStatus = g_ntQueryWnfStateData(
            &kWnfPoEnergySaverState, nullptr, nullptr, &stamp, payload, &size);
        if (qStatus == kStatusBufferTooSmall) {
            ModLog(L"NtQueryWnfStateData(WNF_PO_ENERGY_SAVER_STATE) returned STATUS_BUFFER_TOO_SMALL (need=%lu); aborting write",
                   size);
            return;
        }
        const bool querySucceeded = NtSuccess(qStatus);
        if (!querySucceeded || size < sizeof(DWORD)) {
            payload[0] = 1;
            payload[1] = 0xFFFFFFFFU;
            size = sizeof(payload);
        }

        const bool currentlyEngaged = (payload[0] & kEnergySaverV1EngagedBit) != 0;
        if (currentlyEngaged == engaged) {
            return;
        }

        if (engaged) {
            payload[0] |= kEnergySaverV1EngagedBit;
        } else {
            payload[0] &= ~kEnergySaverV1EngagedBit;
        }

        const ULONG checkStamp = querySucceeded ? 1U : 0U;
        LONG uStatus = g_ntUpdateWnfStateData(
            &kWnfPoEnergySaverState,
            payload,
            size,
            nullptr,
            nullptr,
            stamp,
            checkStamp);
        if (NtSuccess(uStatus)) {
            return;
        }
        if (uStatus == kStatusUnsuccessful && checkStamp != 0 &&
            attempt + 1 < kMaxWnfCasAttempts) {
            continue;
        }
        ModLog(L"NtUpdateWnfStateData(WNF_PO_ENERGY_SAVER_STATE) failed: 0x%08X",
               static_cast<unsigned int>(uStatus));
        return;
    }
}

void PublishLegacyPowerSavingSetting(bool engaged) {
    if (g_powerSavingWnfName == 0) {
        QueryPowerSavingWnfName(&g_powerSavingWnfName);
        if (g_powerSavingWnfName == 0) {
            return;
        }
    }

    constexpr size_t kMaxPowerSettingWnfEntries = 16;
    const DWORD desiredData = engaged ? 1U : 0U;
    for (int attempt = 0; attempt < kMaxWnfCasAttempts; ++attempt) {
        PowerSettingWnfPayload entries[kMaxPowerSettingWnfEntries]{};
        ULONG size = sizeof(entries);
        ULONG stamp = 0;
        LONG qStatus = g_ntQueryWnfStateData(
            &g_powerSavingWnfName, nullptr, nullptr, &stamp, entries, &size);
        if (qStatus == kStatusBufferTooSmall) {
            ModLog(L"NtQueryWnfStateData(GUID_POWER_SAVING_STATUS) returned STATUS_BUFFER_TOO_SMALL (need=%lu); aborting write",
                   size);
            return;
        }

        const bool querySucceeded = NtSuccess(qStatus);
        size_t entryCount = 1;
        DWORD observedStamp = 0;

        if (querySucceeded && size > 0) {
            if (size < sizeof(PowerSettingWnfPayload) ||
                (size % sizeof(PowerSettingWnfPayload)) != 0) {
                ModLog(L"Unexpected GUID_POWER_SAVING_STATUS WNF payload size (%lu bytes); aborting write",
                       size);
                return;
            }
            entryCount = size / sizeof(PowerSettingWnfPayload);
            bool allMatch = true;
            for (size_t i = 0; i < entryCount; ++i) {
                if (entries[i].dataLength != sizeof(DWORD)) {
                    ModLog(L"Unexpected GUID_POWER_SAVING_STATUS WNF entry[%lu] dataLength=%lu; aborting write",
                           static_cast<unsigned long>(i), entries[i].dataLength);
                    return;
                }
                if (entries[i].changeStamp > observedStamp) {
                    observedStamp = entries[i].changeStamp;
                }
                if (entries[i].data != desiredData) {
                    allMatch = false;
                }
            }
            if (allMatch) {
                return;
            }
        }

        const DWORD nextStamp = NextSyntheticChangeStamp(observedStamp);
        for (size_t i = 0; i < entryCount; ++i) {
            entries[i].changeStamp = nextStamp;
            entries[i].dataLength = sizeof(DWORD);
            entries[i].data = desiredData;
        }

        const ULONG checkStamp = querySucceeded ? 1U : 0U;
        const ULONG writeSize =
            static_cast<ULONG>(entryCount * sizeof(PowerSettingWnfPayload));
        LONG uStatus = g_ntUpdateWnfStateData(
            &g_powerSavingWnfName,
            entries,
            writeSize,
            nullptr,
            nullptr,
            stamp,
            checkStamp);
        if (NtSuccess(uStatus)) {
            return;
        }
        if (uStatus == kStatusUnsuccessful && checkStamp != 0 &&
            attempt + 1 < kMaxWnfCasAttempts) {
            continue;
        }
        ModLog(L"NtUpdateWnfStateData(GUID_POWER_SAVING_STATUS) failed: 0x%08X",
               static_cast<unsigned int>(uStatus));
        return;
    }
}

std::atomic<bool> g_notificationsUnregistered{false};
thread_local bool t_inSyncLegacyBatterySaver = false;

struct ScopedThreadBool {
    bool& flag;
    explicit ScopedThreadBool(bool& f) : flag(f) { flag = true; }
    ~ScopedThreadBool() { flag = false; }
    ScopedThreadBool(const ScopedThreadBool&) = delete;
    ScopedThreadBool& operator=(const ScopedThreadBool&) = delete;
};

void UnregisterPowerNotifications() {
    if (g_notificationsUnregistered.exchange(true, std::memory_order_acq_rel)) {
        return;
    }
    if (g_powerSettingUnregister) {
        if (g_energySaverNotify) {
            g_powerSettingUnregister(g_energySaverNotify);
            g_energySaverNotify = nullptr;
        }
        if (g_powerSavingNotify) {
            g_powerSettingUnregister(g_powerSavingNotify);
            g_powerSavingNotify = nullptr;
        }
        if (g_acDcNotify) {
            g_powerSettingUnregister(g_acDcNotify);
            g_acDcNotify = nullptr;
        }
    }
}

void SyncLegacyBatterySaverState(bool restoringStockOnUnload = false) {
    if (t_inSyncLegacyBatterySaver) {
        return;
    }
    ScopedThreadBool reentrancyGuard(t_inSyncLegacyBatterySaver);
    AcquireSRWLockExclusive(&g_syncLock);

    DWORD stateV2 = 0;
    if (QueryEnergySaverV2(&stateV2)) {
        const bool restoreEnabled =
            !restoringStockOnUnload && g_restoreLegacySignal.load(std::memory_order_relaxed);
        bool desiredLegacyOn = false;
        if (!restoreEnabled) {
            // Stock 24H2 behavior: legacy Battery Saver is ON only when PopEsState == 0xF0.
            desiredLegacyOn = (stateV2 == 0xF0);
        } else if (stateV2 == 0xF0) {
            desiredLegacyOn = true;
        } else if (stateV2 != 0) {
            desiredLegacyOn = !g_onlyOnBattery.load(std::memory_order_relaxed) ||
                              IsOnBatteryPower();
        }

        PublishLegacyWnfEnergySaverBit(desiredLegacyOn);
        PublishLegacyPowerSavingSetting(desiredLegacyOn);
    }

    ReleaseSRWLockExclusive(&g_syncLock);
}

ULONG CALLBACK PowerSettingCallback(PVOID /*context*/, ULONG type, PVOID setting) {
    wh_common::ActiveHookGuard guard(g_hookDrain);

    if (guard.IsUnloading()) {
        return ERROR_SUCCESS;
    }
    if (type != PBT_POWERSETTINGCHANGE || !setting) {
        return ERROR_SUCCESS;
    }

    auto* pbs = static_cast<const POWERBROADCAST_SETTING*>(setting);
    if (IsEqualGUID(pbs->PowerSetting, kGuidEnergySaverStatus) ||
        IsEqualGUID(pbs->PowerSetting, kGuidPowerSavingStatus) ||
        (g_onlyOnBattery.load(std::memory_order_relaxed) &&
         IsEqualGUID(pbs->PowerSetting, kGuidAcDcPowerSource))) {
        SyncLegacyBatterySaverState();
    }

    return ERROR_SUCCESS;
}

void LoadSettings() {
    g_restoreLegacySignal.store(
        Wh_GetIntSetting(L"restoreLegacySignal") != 0, std::memory_order_relaxed);
    g_onlyOnBattery.store(
        Wh_GetIntSetting(L"onlyOnBattery") != 0, std::memory_order_relaxed);
    g_cachePowerModeSchema.store(
        Wh_GetIntSetting(L"cachePowerModeSchema") != 0, std::memory_order_relaxed);
    int ttlSec = Wh_GetIntSetting(L"schemaCacheTtlSeconds");
    if (ttlSec < 0) {
        ttlSec = 0;
    }
    g_schemaCacheTtlMs.store(
        static_cast<ULONGLONG>(ttlSec) * 1000ULL, std::memory_order_relaxed);
}

}  // namespace

// ---------------------------------------------------------------------------
// Windhawk Lifecycle
// ---------------------------------------------------------------------------

BOOL Wh_ModInit() {
    g_hookDrain.Reset();
    g_notificationsUnregistered.store(false, std::memory_order_release);
    InvalidatePowerModeSchemaCache();

    if (!IsTargetPowerServiceHost()) {
        return FALSE;
    }
    LoadFileLoggerSettings();
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModInit: file logging active");

    LoadSettings();

    HMODULE hNtdll = GetModuleHandleW(L"ntdll.dll");
    if (!hNtdll) {
        return FALSE;
    }

    g_ntQueryWnfStateData = reinterpret_cast<NtQueryWnfStateData_t>(
        GetProcAddress(hNtdll, "NtQueryWnfStateData"));
    g_ntUpdateWnfStateData = reinterpret_cast<NtUpdateWnfStateData_t>(
        GetProcAddress(hNtdll, "NtUpdateWnfStateData"));
    g_ntPowerInformation = reinterpret_cast<NtPowerInformation_t>(
        GetProcAddress(hNtdll, "NtPowerInformation"));
    if (!g_ntQueryWnfStateData || !g_ntUpdateWnfStateData || !g_ntPowerInformation) {
        return FALSE;
    }

    // Verify Windows 11 24H2+ Energy Saver V2 is active on this OS.
    DWORD probeState = 0;
    if (!QueryEnergySaverV2(&probeState)) {
        ModLog(L"WNF_PO_ENERGY_SAVER_STATE_V2 unavailable (pre-24H2 OS); exiting.");
        return FALSE;
    }

    // Install symbol-free hook on umpo.dll!UmpoInternalGetPowerModeSchema.
    uint32_t schemaFuncRva = 0;
    bool schemaHookInstalled = false;
    HMODULE hUmpo = GetModuleHandleW(L"umpo.dll");
    if (hUmpo) {
        void* schemaTarget = ResolveUmpoInternalGetPowerModeSchema(hUmpo, &schemaFuncRva);
        if (schemaTarget) {
            if (Wh_SetFunctionHook(
                    schemaTarget,
                    reinterpret_cast<void*>(UmpoInternalGetPowerModeSchemaHook),
                    reinterpret_cast<void**>(&g_origUmpoInternalGetPowerModeSchema))) {
                schemaHookInstalled = true;
                ModLog(L"Hooked umpo.dll!UmpoInternalGetPowerModeSchema at RVA 0x%lX (cache=%d, ttlMs=%lu).",
                       static_cast<unsigned long>(schemaFuncRva),
                       g_cachePowerModeSchema.load(std::memory_order_relaxed) ? 1 : 0,
                       static_cast<unsigned long>(g_schemaCacheTtlMs.load(std::memory_order_relaxed)));
            } else {
                ModLog(L"Wh_SetFunctionHook failed for umpo.dll+0x%lX.",
                       static_cast<unsigned long>(schemaFuncRva));
            }
        } else {
            ModLog(L"Could not uniquely resolve umpo.dll!UmpoInternalGetPowerModeSchema; schema cache disabled.");
        }
    } else {
        ModLog(L"umpo.dll not loaded in host process; schema cache disabled.");
    }

    HMODULE hPowrprof = GetModuleHandleW(L"powrprof.dll");
    if (!hPowrprof) {
        hPowrprof = LoadLibraryExW(L"powrprof.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (hPowrprof) {
            g_powrprofOwned = true;
        }
    }
    if (!hPowrprof) {
        return schemaHookInstalled ? TRUE : FALSE;
    }
    g_powrprofModule = hPowrprof;

    auto releaseOwnedPowrprof = []() {
        g_powerSettingRegister = nullptr;
        g_powerSettingUnregister = nullptr;
        if (g_powrprofOwned && g_powrprofModule) {
            FreeLibrary(g_powrprofModule);
        }
        g_powrprofModule = nullptr;
        g_powrprofOwned = false;
    };

    g_powerSettingRegister = reinterpret_cast<PowerSettingRegisterNotification_t>(
        GetProcAddress(hPowrprof, "PowerSettingRegisterNotification"));
    g_powerSettingUnregister = reinterpret_cast<PowerSettingUnregisterNotification_t>(
        GetProcAddress(hPowrprof, "PowerSettingUnregisterNotification"));
    if (!g_powerSettingRegister || !g_powerSettingUnregister) {
        releaseOwnedPowrprof();
        return schemaHookInstalled ? TRUE : FALSE;
    }

    QueryPowerSavingWnfName(&g_powerSavingWnfName);

    DeviceNotifySubscribeParameters params{};
    params.Callback = PowerSettingCallback;
    params.Context = nullptr;

    DWORD err = g_powerSettingRegister(
        &kGuidEnergySaverStatus, DEVICE_NOTIFY_CALLBACK, &params, &g_energySaverNotify);
    if (err != ERROR_SUCCESS) {
        g_energySaverNotify = nullptr;
        ModLog(L"Failed to register GUID_ENERGY_SAVER_STATUS: %lu", err);
        releaseOwnedPowrprof();
        return schemaHookInstalled ? TRUE : FALSE;
    }

    // Also subscribe to GUID_POWER_SAVING_STATUS and GUID_ACDC_POWER_SOURCE so we
    // immediately re-sync if the kernel resets GUID_POWER_SAVING_STATUS or AC/DC changes.
    DWORD powerSavingErr = g_powerSettingRegister(
        &kGuidPowerSavingStatus, DEVICE_NOTIFY_CALLBACK, &params, &g_powerSavingNotify);
    if (powerSavingErr != ERROR_SUCCESS) {
        g_powerSavingNotify = nullptr;
        ModLog(L"Failed to register GUID_POWER_SAVING_STATUS: %lu", powerSavingErr);
    }
    DWORD acDcErr = g_powerSettingRegister(
        &kGuidAcDcPowerSource, DEVICE_NOTIFY_CALLBACK, &params, &g_acDcNotify);
    if (acDcErr != ERROR_SUCCESS) {
        g_acDcNotify = nullptr;
        ModLog(L"Failed to register GUID_ACDC_POWER_SOURCE: %lu", acDcErr);
    }

    // Sync once immediately in case Energy Saver is already ON.
    SyncLegacyBatterySaverState();

    ModLog(L"Initialized Energy Saver Fixes in Power service host (WNF=0x%016I64X, stateV2=0x%lX, schemaHook=%d).",
           static_cast<ULONGLONG>(g_powerSavingWnfName),
           probeState,
           schemaHookInstalled ? 1 : 0);
    return TRUE;
}

void Wh_ModBeforeUninit() {
    g_hookDrain.BeginUnloading();
    UnregisterPowerNotifications();
}

void Wh_ModUninit() {
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModUninit");
    g_hookDrain.BeginUnloading();
    UnregisterPowerNotifications();
    const bool drained = g_hookDrain.DrainAndPin(
        L"EnergySaverFixes", 2000,
        reinterpret_cast<const void*>(&PowerSettingCallback));

    if (!drained) {
        return;
    }

    // Restore stock Windows 11 24H2 legacy state on unload.
    SyncLegacyBatterySaverState(/*restoringStockOnUnload=*/true);
    InvalidatePowerModeSchemaCache();

    g_powerSettingRegister = nullptr;
    g_powerSettingUnregister = nullptr;
    if (g_powrprofOwned && g_powrprofModule) {
        FreeLibrary(g_powrprofModule);
    }
    g_powrprofModule = nullptr;
    g_powrprofOwned = false;
}

void Wh_ModSettingsChanged() {
    LoadFileLoggerSettings();
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModSettingsChanged: reloaded settings");
    if (g_hookDrain.IsUnloading()) {
        return;
    }
    LoadSettings();
    InvalidatePowerModeSchemaCache();
    SyncLegacyBatterySaverState();
}
