// ==WindhawkMod==
// @id              restore-legacy-battery-saver-signal
// @name            Restore Legacy Battery Saver Signal
// @description     Restores legacy Battery Saver status and notifications on Windows 11 24H2+ when Energy Saver is active
// @version         2.0.0
// @author          Antonomasia
// @github          https://github.com/Antonomasia3rd
// @include         svchost.exe
// @architecture    x86-64
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# Restore Legacy Battery Saver Signal

Starting in Windows 11 24H2, Microsoft replaced Battery Saver with **Energy Saver**, which uses a three-state model (`Off`, `Standard` when battery > 20% or on AC, and `HighSavings` when battery ≤ 20%).

In `ntoskrnl!PopEsEvaluateNextStateV2`, the 20% threshold is hardcoded (`cmp eax, 0x14`), and `ntoskrnl!PopEsPublishStateV2` only sets the legacy Battery Saver outputs (`WNF_PO_ENERGY_SAVER_STATE` bit 1 and `GUID_POWER_SAVING_STATUS = 1`) when `PopEsState == 0xF0` (`HighSavings`). As a result, third-party apps (Google Chrome, OneDrive, Battery Mode, Electron apps, and WinRT `PowerManager.EnergySaverStatus` callers) see Battery Saver as **Off** whenever Energy Saver is active above 20%.

## How it works (single-process, zero hooks, 100% symbol-free)

Because `ntoskrnl!PopCreateNotificationName` grants `NT AUTHORITY\SYSTEM` full read/write (`0x1F0003`) on `GUID_POWER_SAVING_STATUS`'s WNF state—and `WNF_PO_ENERGY_SAVER_STATE` also grants `SYSTEM` write access—this mod does **not** inject into third-party apps or hook any functions:

1. Activates **only** inside the single `svchost.exe` instance hosting the `Power` service (`umpo.dll` / `-k DcomLaunch`, running as `NT AUTHORITY\SYSTEM`), and immediately unloads from all other `svchost.exe` processes.
2. Subscribes to `GUID_ENERGY_SAVER_STATUS`, `GUID_POWER_SAVING_STATUS`, and `GUID_ACDC_POWER_SOURCE` via `powrprof.dll!PowerSettingRegisterNotification`.
3. Whenever Energy Saver is active (`Standard` / `0x80`), republishes:
   - `WNF_PO_ENERGY_SAVER_STATE` (`0x41C6013DA3BC2075`) with bit 1 (`0x02`) set, fixing `GetSystemPowerStatus` and WinRT `PowerManager.EnergySaverStatus` / `EnergySaverStatusChanged`.
   - `GUID_POWER_SAVING_STATUS`'s WNF state (obtained via `NtPowerInformation(PowerSettingNotificationName)`) with `{changeStamp | 0x80000000, 4, 1}`, fixing `RegisterPowerSettingNotification` and `PowerSettingRegisterNotification` for all apps—including already-running ones, without restarting them.

## Notes

- On Windows 10 or Windows 11 23H2 and earlier (where `WNF_PO_ENERGY_SAVER_STATE_V2` does not exist), the mod detects this automatically and exits cleanly.
- On desktop PCs without a battery (`BatteryPresent == 0`), `kernel32!GetSystemPowerStatus` skips reading `WNF_PO_ENERGY_SAVER_STATE`, though `GUID_POWER_SAVING_STATUS` notifications still work. On laptops with a battery, both work.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- onlyOnBattery: false
  $name: Only report Battery Saver on battery power (DC)
  $description: When disabled (default), any active Energy Saver state reports legacy Battery Saver as ON even while plugged in. When enabled, legacy Battery Saver is only reported when Energy Saver is active AND the device is running on battery (matching pre-24H2 DC-only Battery Saver behavior).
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

#include <powrprof.h>

#include <atomic>
#include <cwchar>
#include <cstdint>
#include <cstring>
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
std::atomic<bool> g_onlyOnBattery{false};
wh_common::HookDrainState g_hookDrain;
std::atomic<uint32_t> g_syntheticStampCounter{0};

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
        bool desiredLegacyOn = false;
        if (restoringStockOnUnload) {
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
    g_onlyOnBattery.store(
        Wh_GetIntSetting(L"onlyOnBattery") != 0, std::memory_order_relaxed);
}

}  // namespace

// ---------------------------------------------------------------------------
// Windhawk Lifecycle
// ---------------------------------------------------------------------------

BOOL Wh_ModInit() {
    g_hookDrain.Reset();
    g_notificationsUnregistered.store(false, std::memory_order_release);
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

    HMODULE hPowrprof = GetModuleHandleW(L"powrprof.dll");
    if (!hPowrprof) {
        hPowrprof = LoadLibraryExW(L"powrprof.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (hPowrprof) {
            g_powrprofOwned = true;
        }
    }
    if (!hPowrprof) {
        return FALSE;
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
        return FALSE;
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
        return FALSE;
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

    ModLog(L"Initialized in Power service host (WNF=0x%016I64X, stateV2=0x%lX).",
           static_cast<ULONGLONG>(g_powerSavingWnfName),
           probeState);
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
        L"PowerSettingCallback", 2000,
        reinterpret_cast<const void*>(&PowerSettingCallback));

    // Restore stock Windows 11 24H2 legacy state on unload.
    SyncLegacyBatterySaverState(/*restoringStockOnUnload=*/true);

    if (!drained) {
        return;
    }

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
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModSettingsChanged: reloaded file logger settings");
    if (g_hookDrain.IsUnloading()) {
        return;
    }
    LoadSettings();
    SyncLegacyBatterySaverState();
}
