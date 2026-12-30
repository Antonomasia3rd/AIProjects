// ==WindhawkMod==
// @id              audio-session-mute-observer
// @name            Audio Session Mute Observer / Multi-Session Probe
// @description     Experimental restoration of simultaneous desktop audio across Windows session handoffs
// @version         0.6.1
// @author          Antonomasia
// @github          https://github.com/Antonomasia3rd
// @include         svchost.exe
// @architecture    x86-64
// @compilerOptions -std=c++20
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
0.6.1 RESEARCH PROTOTYPE. Tested functions/entry bytes target only the
user-provided Windows 11 x64 AudioSrvPolicyManager.dll with timestamp
0x0B3A0BD5 and SizeOfImage 0x70000 (file version 26100.5074).
It is NOT a portable solution for Windows 8/8.1 or other Windows 11 DLLs.

Restores the v0.5 experimentally successful behavior without hardcoding
console session ID 1. Bounded tracking retains outgoing session IDs across
multiple Fast User Switching / RDP transitions.

suppressionMode:
- passive: passive observation only (default; no override)
- skipMute: bypass outgoing desktop-application mute during valid handoff
- extraUnmute: skipMute, then call original desktop unmute for outgoing session
- overrideIsMuted: extraUnmute, plus return false from TsSessionIdIsMuted queries
  for session IDs previously observed outgoing in a valid handoff (only if
  original returned true).
(Legacy integer values 0..3 are still accepted by the parser.)

A valid handoff has two DISTINCT session IDs, neither 0 nor 0xFFFFFFFF.
A tracked session can still be marked internally muted by Windows; mode 3
alters only the query return value, not the underlying TSSession field.
Do NOT assume that a session is permanently alive or that its numeric ID
can't be reused following logoff. This version does not track logon identity.
Turning the mode OFF and ON clears its tracked-ID set. Do that after signing
out users (and start a new controlled test); don't use continuously.

WARNING: Non-passive modes change Audiosrv's private policies and can affect new
streams, other users, or power transitions. Avoid standby, shutdown tests,
production use, and audio-critical applications; disable immediately if
unstable. Notification audio is not hooked explicitly. No PDB needed to
run once the exact binary is verified. No files are written by default; opt-in
file logging is available via diagnostics.fileLogging and
diagnostics.fileLogPath.
Only one copy of this mod must run at a time.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- suppressionMode: passive
  $name: Experimental session audio restoration
  $description: Controls how outgoing app session audio is handled during handoffs. Use for controlled testing only; changing the mode resets tracked IDs.
  $options:
  - passive: Passive observation only (no override)
  - skipMute: Skip outgoing app mute
  - extraUnmute: Skip mute and send extra unmute
  - overrideIsMuted: Also override IsMuted for observed outgoing sessions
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
#include <cstdint>
#include <cstring>

namespace {
constexpr DWORD kInvalidSession = 0xFFFFFFFFu;
// Use zero as an empty slot. Session 0 is intentionally never protected.
constexpr unsigned kMaxTrackedSessions = 128;

#if defined(_M_AMD64) || defined(__x86_64__)
constexpr DWORD kExpectedTimestamp = 0x0B3A0BD5;
constexpr DWORD kExpectedImageSize = 0x00070000;
constexpr uintptr_t kRvaQueue = 0x00040E4C;
constexpr uintptr_t kRvaApply = 0x0003929C;
constexpr uintptr_t kRvaMute = 0x0003A68C;
constexpr uintptr_t kRvaUnmute = 0x0003C014;
constexpr uintptr_t kRvaIsMuted = 0x0000CA20;

const unsigned char kQueueBytes[] = {0x4C, 0x8B, 0xDC, 0x53, 0x48, 0x83, 0xEC, 0x60};
const unsigned char kApplyBytes[] = {0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x10};
const unsigned char kMuteBytes[] = {0x48, 0x89, 0x5C, 0x24, 0x10, 0x57, 0x48, 0x83};
const unsigned char kUnmuteBytes[] = {0x48, 0x89, 0x5C, 0x24, 0x10, 0x57, 0x48, 0x83};
const unsigned char kIsMutedBytes[] = {0x40, 0x53, 0x56, 0x57, 0x48, 0x83, 0xEC, 0x20};
#endif

using QueueFn = HRESULT(WINAPI*)(DWORD oldId, DWORD newId);
using ApplyFn = HRESULT(WINAPI*)(void* job, DWORD newId, DWORD oldId);
using SessionFn = void(WINAPI*)(void* appManager, DWORD sessionId);
using IsMutedFn = bool(WINAPI*)(DWORD sessionId);

QueueFn g_queueOriginal = nullptr;
ApplyFn g_applyOriginal = nullptr;
SessionFn g_muteOriginal = nullptr;
SessionFn g_unmuteOriginal = nullptr;
IsMutedFn g_isMutedOriginal = nullptr;

std::atomic<int> g_mode{0};
std::atomic<bool> g_hooksReady{false};
std::atomic<bool> g_targetProcess{false};
wh_common::HookDrainState g_hookDrain;
std::atomic<DWORD> g_monitoredOld{kInvalidSession};
std::atomic<DWORD> g_monitoredNew{kInvalidSession};
std::atomic<unsigned> g_queryLogs{0};
std::atomic<unsigned> g_overrideLogs{0};

// Never hold this lock while invoking an original Windows function or Wh_Log.
// Tracked IDs are a deliberately bounded test-scoped set; not logon identities.
SRWLOCK g_trackLock = SRWLOCK_INIT;
DWORD g_trackedIds[kMaxTrackedSessions] = {};

enum class TrackResult { Already, Added, Full, Invalid };

bool IsValidHandoff(DWORD oldId, DWORD newId) {
    return oldId != 0 && newId != 0 &&
           oldId != kInvalidSession && newId != kInvalidSession &&
           oldId != newId;
}

TrackResult TrackOutgoingSession(DWORD oldId, DWORD newId) {
    if (!IsValidHandoff(oldId, newId)) return TrackResult::Invalid;
    TrackResult result = TrackResult::Full;
    AcquireSRWLockExclusive(&g_trackLock);
    for (DWORD id : g_trackedIds) {
        if (id == oldId) {
            result = TrackResult::Already;
            break;
        }
    }
    if (result != TrackResult::Already) {
        for (DWORD& id : g_trackedIds) {
            if (id == 0) {
                id = oldId;
                result = TrackResult::Added;
                break;
            }
        }
    }
    ReleaseSRWLockExclusive(&g_trackLock);
    return result;
}

bool IsTracked(DWORD sessionId) {
    if (sessionId == 0 || sessionId == kInvalidSession) return false;
    bool found = false;
    AcquireSRWLockShared(&g_trackLock);
    for (DWORD id : g_trackedIds) {
        if (id == sessionId) {
            found = true;
            break;
        }
    }
    ReleaseSRWLockShared(&g_trackLock);
    return found;
}

void ClearTracked() {
    AcquireSRWLockExclusive(&g_trackLock);
    std::memset(g_trackedIds, 0, sizeof(g_trackedIds));
    ReleaseSRWLockExclusive(&g_trackLock);
    g_queryLogs.store(0, std::memory_order_relaxed);
    g_overrideLogs.store(0, std::memory_order_relaxed);
    g_monitoredOld.store(kInvalidSession, std::memory_order_relaxed);
    g_monitoredNew.store(kInvalidSession, std::memory_order_relaxed);
}

void ObserveHandoff(DWORD oldId, DWORD newId, const wchar_t* source) {
    if (g_mode.load(std::memory_order_acquire) == 0 ||
        !g_hooksReady.load(std::memory_order_acquire)) return;
    const TrackResult result = TrackOutgoingSession(oldId, newId);
    if (result == TrackResult::Added) {
        ModLog(L"[AudioSession] TRACK outgoing=%lu incoming=%lu from=%ls (protected until mode reset)",
               oldId, newId, source);
    } else if (result == TrackResult::Full) {
        ModLog(L"[AudioSession] TRACK CAPACITY reached; session=%lu NOT protected", oldId);
    }
}

struct ApplyContext {
    bool active = false;
    DWORD oldId = kInvalidSession;
    DWORD newId = kInvalidSession;
};
thread_local ApplyContext t_apply;
struct ScopedApplyContext {
    ApplyContext previous;
    ScopedApplyContext(DWORD oldId, DWORD newId) : previous(t_apply) {
        t_apply = {true, oldId, newId};
    }
    ~ScopedApplyContext() { t_apply = previous; }
    ScopedApplyContext(const ScopedApplyContext&) = delete;
    ScopedApplyContext& operator=(const ScopedApplyContext&) = delete;
};

bool CanBypass(DWORD oldId, DWORD newId, int mode) {
    return mode >= 1 && g_hooksReady.load(std::memory_order_acquire) &&
           IsValidHandoff(oldId, newId) && IsTracked(oldId);
}

int ParseSuppressionMode(PCWSTR raw) {
    if (!raw || !*raw) return 0;
    if (_wcsicmp(raw, L"passive") == 0 || wcscmp(raw, L"0") == 0) return 0;
    if (_wcsicmp(raw, L"skipMute") == 0 || wcscmp(raw, L"1") == 0) return 1;
    if (_wcsicmp(raw, L"extraUnmute") == 0 || wcscmp(raw, L"2") == 0) return 2;
    if (_wcsicmp(raw, L"overrideIsMuted") == 0 || wcscmp(raw, L"3") == 0) return 3;
    return 0;
}

void LoadSettings() {
    auto modeStr = WindhawkUtils::StringSetting::make(L"suppressionMode");
    int mode = ParseSuppressionMode(modeStr.get());
    if (mode == 0 && (!modeStr.get() || !*modeStr.get())) {
        int legacyInt = Wh_GetIntSetting(L"suppressionMode");
        if (legacyInt >= 1 && legacyInt <= 3) mode = legacyInt;
    }
    const int previous = g_mode.exchange(mode, std::memory_order_acq_rel);
    if (mode != previous) {
        ClearTracked();
        ModLog(L"[AudioSession] v0.6 mode changed %d -> %d; tracked IDs reset", previous, mode);
    }
    ModLog(L"[AudioSession] v0.6 setting suppressionMode=%d pid=%lu",
           mode, GetCurrentProcessId());
}

HRESULT WINAPI QueueHook(DWORD oldId, DWORD newId) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    if (g_hookDrain.IsUnloading()) {
        return g_queueOriginal(oldId, newId);
    }
    g_monitoredOld.store(oldId, std::memory_order_relaxed);
    g_monitoredNew.store(newId, std::memory_order_relaxed);
    g_queryLogs.store(0, std::memory_order_relaxed);
    g_overrideLogs.store(0, std::memory_order_relaxed);
    ObserveHandoff(oldId, newId, L"QUEUE");
    ModLog(L"[AudioSession] QUEUE old=%lu new=%lu tid=%lu",
           oldId, newId, GetCurrentThreadId());
    return g_queueOriginal(oldId, newId);
}

bool WINAPI IsMutedHook(DWORD sessionId) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    const bool actual = g_isMutedOriginal(sessionId);
    if (g_hookDrain.IsUnloading()) {
        return actual;
    }
    const bool tracked = IsTracked(sessionId);
    const int mode = g_mode.load(std::memory_order_acquire);
    const bool overrideNow = actual && tracked && mode == 3 &&
                             g_hooksReady.load(std::memory_order_acquire);
    const DWORD oldId = g_monitoredOld.load(std::memory_order_relaxed);
    const DWORD newId = g_monitoredNew.load(std::memory_order_relaxed);
    if (tracked || sessionId == oldId || sessionId == newId) {
        if (g_queryLogs.fetch_add(1, std::memory_order_relaxed) < 24) {
            ModLog(L"[AudioSession] ISMUTED QUERY session=%lu actual=%d tracked=%d tid=%lu",
                   sessionId, int(actual), int(tracked), GetCurrentThreadId());
        }
    }
    if (overrideNow) {
        if (g_overrideLogs.fetch_add(1, std::memory_order_relaxed) < 24) {
            ModLog(L"[AudioSession] OVERRIDE ISMUTED session=%lu actual=1 effective=0 tid=%lu",
                   sessionId, GetCurrentThreadId());
        }
        return false;
    }
    return actual;
}

HRESULT WINAPI ApplyHook(void* job, DWORD newId, DWORD oldId) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    if (g_hookDrain.IsUnloading()) {
        return g_applyOriginal(job, newId, oldId);
    }
    ObserveHandoff(oldId, newId, L"APPLY");
    ModLog(L"[AudioSession] APPLY enter old=%lu new=%lu job=%p tid=%lu",
           oldId, newId, job, GetCurrentThreadId());
    ScopedApplyContext context(oldId, newId);
    const HRESULT hr = g_applyOriginal(job, newId, oldId);
    if (g_hookDrain.IsUnloading()) {
        return hr;
    }
    ModLog(L"[AudioSession] APPLY leave old=%lu new=%lu hr=0x%08lX tid=%lu",
           oldId, newId, static_cast<DWORD>(hr), GetCurrentThreadId());
    // Read-only diagnostic queries using the original trampoline.
    if (g_isMutedOriginal && IsValidHandoff(oldId, newId)) {
        const bool oldMuted = g_isMutedOriginal(oldId);
        const bool newMuted = g_isMutedOriginal(newId);
        ModLog(L"[AudioSession] STATE after APPLY old=%lu muted=%d new=%lu muted=%d oldTracked=%d mode=%d",
               oldId, int(oldMuted), newId, int(newMuted), int(IsTracked(oldId)),
               g_mode.load(std::memory_order_acquire));
    }
    return hr;
}

void WINAPI MuteHook(void* appManager, DWORD sessionId) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    if (g_hookDrain.IsUnloading()) {
        g_muteOriginal(appManager, sessionId);
        return;
    }
    const ApplyContext ctx = t_apply;
    const int mode = g_mode.load(std::memory_order_acquire);
    if (ctx.active && sessionId == ctx.oldId &&
        CanBypass(ctx.oldId, ctx.newId, mode)) {
        ModLog(L"[AudioSession] SUPPRESS outgoing MUTE session=%lu incoming=%lu mode=%d tid=%lu",
               sessionId, ctx.newId, mode, GetCurrentThreadId());
        return;
    }
    ModLog(L"[AudioSession] PASS MUTE enter session=%lu tid=%lu",
           sessionId, GetCurrentThreadId());
    g_muteOriginal(appManager, sessionId);
    ModLog(L"[AudioSession] PASS MUTE leave session=%lu tid=%lu",
           sessionId, GetCurrentThreadId());
}

void WINAPI UnmuteHook(void* appManager, DWORD sessionId) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    if (g_hookDrain.IsUnloading()) {
        g_unmuteOriginal(appManager, sessionId);
        return;
    }
    ModLog(L"[AudioSession] UNMUTE enter session=%lu tid=%lu",
           sessionId, GetCurrentThreadId());
    g_unmuteOriginal(appManager, sessionId);
    if (g_hookDrain.IsUnloading()) {
        return;
    }
    ModLog(L"[AudioSession] UNMUTE leave session=%lu tid=%lu",
           sessionId, GetCurrentThreadId());
    const ApplyContext ctx = t_apply;
    const int mode = g_mode.load(std::memory_order_acquire);
    if (ctx.active && sessionId == ctx.newId && mode >= 2 &&
        CanBypass(ctx.oldId, ctx.newId, mode)) {
        ModLog(L"[AudioSession] EXTRA UNMUTE begin outgoing=%lu incoming=%lu mode=%d tid=%lu",
               ctx.oldId, ctx.newId, mode, GetCurrentThreadId());
        // Call original trampoline to avoid a recursive hook. The pointer is
        // the same manager supplied by the original APPLY operation.
        g_unmuteOriginal(appManager, ctx.oldId);
        ModLog(L"[AudioSession] EXTRA UNMUTE end outgoing=%lu tid=%lu",
               ctx.oldId, GetCurrentThreadId());
    }
}

#if defined(_M_AMD64) || defined(__x86_64__)
bool EntryMatches(const unsigned char* base, uintptr_t rva,
                  const unsigned char* expected, size_t size) {
    return std::memcmp(base + rva, expected, size) == 0;
}

bool ModuleMatches(HMODULE module) {
    const auto* base = reinterpret_cast<const unsigned char*>(module);
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE ||
        dos->e_lfanew <= 0 || dos->e_lfanew > 0x1000) return false;
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE ||
        nt->FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 ||
        nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC) return false;
    if (nt->FileHeader.TimeDateStamp != kExpectedTimestamp ||
        nt->OptionalHeader.SizeOfImage != kExpectedImageSize) {
        ModLog(L"[AudioSession] DLL mismatch stamp=%08lX size=%08lX; no hooks",
               nt->FileHeader.TimeDateStamp, nt->OptionalHeader.SizeOfImage);
        return false;
    }
    const bool valid =
        EntryMatches(base, kRvaQueue, kQueueBytes, sizeof(kQueueBytes)) &&
        EntryMatches(base, kRvaApply, kApplyBytes, sizeof(kApplyBytes)) &&
        EntryMatches(base, kRvaMute, kMuteBytes, sizeof(kMuteBytes)) &&
        EntryMatches(base, kRvaUnmute, kUnmuteBytes, sizeof(kUnmuteBytes)) &&
        EntryMatches(base, kRvaIsMuted, kIsMutedBytes, sizeof(kIsMutedBytes));
    if (!valid) ModLog(L"[AudioSession] Hook prologue mismatch; no hooks");
    return valid;
}
#endif

bool HookBySymbolsFallback(HMODULE dll) {
    const WindhawkUtils::SYMBOL_HOOK hooks[] = {
        {
            {
                LR"(long __cdecl TsSessionNewPrimaryConsoleAudioSession(unsigned long,unsigned long))",
            },
            &g_queueOriginal,
            QueueHook,
            false,
        },
        {
            {
                LR"(public: long __cdecl CSessionStateJob::ApplyNewPrimaryConsoleSession(unsigned long,unsigned long))",
                LR"(private: long __cdecl CSessionStateJob::ApplyNewPrimaryConsoleSession(unsigned long,unsigned long))",
            },
            &g_applyOriginal,
            ApplyHook,
            false,
        },
        {
            {
                LR"(public: void __cdecl CApplicationManager::MuteAllAppsInSession(unsigned long))",
                LR"(private: void __cdecl CApplicationManager::MuteAllAppsInSession(unsigned long))",
            },
            &g_muteOriginal,
            MuteHook,
            false,
        },
        {
            {
                LR"(public: void __cdecl CApplicationManager::UnmuteAllAppsInSession(unsigned long))",
                LR"(private: void __cdecl CApplicationManager::UnmuteAllAppsInSession(unsigned long))",
            },
            &g_unmuteOriginal,
            UnmuteHook,
            false,
        },
        {
            {
                LR"(bool __cdecl TsSessionIdIsMuted(unsigned long))",
            },
            &g_isMutedOriginal,
            IsMutedHook,
            false,
        },
    };
    return WindhawkUtils::HookSymbols(dll, hooks, ARRAYSIZE(hooks));
}
} // namespace

// ---------------------------------------------------------------------------
// Windhawk Lifecycle
// ---------------------------------------------------------------------------

BOOL Wh_ModInit() {
    g_hookDrain.Reset();
    HMODULE dll = GetModuleHandleW(L"AudioSrvPolicyManager.dll");
    if (!dll) return FALSE;
    LoadFileLoggerSettings();
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModInit: file logging active");
    ModLog(L"[AudioSession] Candidate AudioSrv host pid=%lu dll=%p",
           GetCurrentProcessId(), dll);
    LoadSettings();
    bool allHooked = false;
#if defined(_M_AMD64) || defined(__x86_64__)
    if (ModuleMatches(dll)) {
        const uintptr_t base = reinterpret_cast<uintptr_t>(dll);
        const bool queue = Wh_SetFunctionHook(reinterpret_cast<void*>(base + kRvaQueue),
                                              reinterpret_cast<void*>(QueueHook),
                                              reinterpret_cast<void**>(&g_queueOriginal));
        const bool apply = Wh_SetFunctionHook(reinterpret_cast<void*>(base + kRvaApply),
                                              reinterpret_cast<void*>(ApplyHook),
                                              reinterpret_cast<void**>(&g_applyOriginal));
        const bool mute = Wh_SetFunctionHook(reinterpret_cast<void*>(base + kRvaMute),
                                             reinterpret_cast<void*>(MuteHook),
                                             reinterpret_cast<void**>(&g_muteOriginal));
        const bool unmute = Wh_SetFunctionHook(reinterpret_cast<void*>(base + kRvaUnmute),
                                               reinterpret_cast<void*>(UnmuteHook),
                                               reinterpret_cast<void**>(&g_unmuteOriginal));
        const bool isMuted = Wh_SetFunctionHook(reinterpret_cast<void*>(base + kRvaIsMuted),
                                                reinterpret_cast<void*>(IsMutedHook),
                                                reinterpret_cast<void**>(&g_isMutedOriginal));
        allHooked = queue && apply && mute && unmute && isMuted;
        ModLog(L"[AudioSession] v0.6.1 QUEUE=%d APPLY=%d MUTE=%d UNMUTE=%d ISMUTED=%d bypassReady=%d",
               int(queue), int(apply), int(mute), int(unmute), int(isMuted),
               int(allHooked));
    } else {
        ModLog(L"[AudioSession] Falling back to WindhawkUtils::HookSymbols for AudioSrvPolicyManager.dll");
        allHooked = HookBySymbolsFallback(dll);
        ModLog(L"[AudioSession] Symbol fallback bypassReady=%d", int(allHooked));
    }
#else
    ModLog(L"[AudioSession] Using WindhawkUtils::HookSymbols for AudioSrvPolicyManager.dll");
    allHooked = HookBySymbolsFallback(dll);
    ModLog(L"[AudioSession] Symbol hook bypassReady=%d", int(allHooked));
#endif
    if (!allHooked) {
        g_hooksReady.store(false, std::memory_order_release);
        g_targetProcess.store(false, std::memory_order_release);
        ModLog(L"[AudioSession] Required hook registration failed; aborting init");
        return FALSE;
    }
    HMODULE pinnedTarget = nullptr;
    if (!GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
            reinterpret_cast<LPCWSTR>(dll), &pinnedTarget)) {
        g_hooksReady.store(false, std::memory_order_release);
        g_targetProcess.store(false, std::memory_order_release);
        ModLog(L"[AudioSession] Failed to pin AudioSrvPolicyManager.dll (err=%lu); aborting init",
               GetLastError());
        return FALSE;
    }
    g_targetProcess.store(true, std::memory_order_release);
    g_hooksReady.store(true, std::memory_order_release);
    return TRUE;
}

void Wh_ModSettingsChanged() {
    LoadFileLoggerSettings();
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModSettingsChanged: reloaded file logger settings");
    if (g_targetProcess.load(std::memory_order_acquire) &&
        !g_hookDrain.IsUnloading()) {
        LoadSettings();
    }
}

void Wh_ModBeforeUninit() {
    g_hookDrain.BeginUnloading();
    g_mode.store(0, std::memory_order_release);
    g_hooksReady.store(false, std::memory_order_release);
    g_hookDrain.DrainAndPin(L"Wh_ModBeforeUninit", 2000, reinterpret_cast<const void*>(&Wh_ModBeforeUninit));
}

void Wh_ModUninit() {
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModUninit");
    g_hookDrain.BeginUnloading();
    g_mode.store(0, std::memory_order_release);
    g_hooksReady.store(false, std::memory_order_release);
    // Re-drain after Windhawk has removed all hooks so any call that entered
    // between Wh_ModBeforeUninit returning and unhooking completing finishes safely.
    g_hookDrain.DrainAndPin(L"Wh_ModUninit", 2000, reinterpret_cast<const void*>(&Wh_ModUninit));
    ClearTracked();
    if (g_targetProcess.load(std::memory_order_acquire))
        ModLog(L"[AudioSession] v0.6 unloaded");
}
