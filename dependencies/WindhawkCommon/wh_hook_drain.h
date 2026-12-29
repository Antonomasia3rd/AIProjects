#pragma once

// Shared Windhawk hook drain & module-pinning unload guard.
// Self-contained header-only helper for single-file .wh.cpp bundling.
// Strictly MSVCRT-safe (no %zu/%zd/%ll* format specifiers) and architecture-neutral
// (x86, x86-64, arm64).

#include <windows.h>

#include <atomic>

namespace wh_common {

namespace detail {

inline void HookDrainLog(const wchar_t* phase, LONG remaining,
                         bool pinned) noexcept {
#ifdef WH_MOD
    if (pinned) {
        Wh_Log(L"%ls: %ld active hook call(s) still running; pinning module",
               phase ? phase : L"uninit", remaining);
    } else {
        Wh_Log(L"%ls: %ld active hook call(s) still running; WARNING: failed to pin module",
               phase ? phase : L"uninit", remaining);
    }
#else
    (void)phase;
    (void)remaining;
    (void)pinned;
#endif
}

inline void WorkerDrainLog(const wchar_t* workerName, DWORD timeoutMs,
                           DWORD waitResult, bool pinned) noexcept {
#ifdef WH_MOD
    if (pinned) {
        Wh_Log(L"%ls did not exit within %lu ms (wait=%lu); pinning module",
               workerName ? workerName : L"worker",
               static_cast<unsigned long>(timeoutMs),
               static_cast<unsigned long>(waitResult));
    } else {
        Wh_Log(L"%ls did not exit within %lu ms (wait=%lu); WARNING: failed to pin module",
               workerName ? workerName : L"worker",
               static_cast<unsigned long>(timeoutMs),
               static_cast<unsigned long>(waitResult));
    }
#else
    (void)workerName;
    (void)timeoutMs;
    (void)waitResult;
    (void)pinned;
#endif
}

}  // namespace detail

struct HookDrainState {
    std::atomic<LONG> activeCalls{0};
    std::atomic<bool> unloading{false};
    std::atomic<bool> modulePinned{false};
    SRWLOCK pinLock = SRWLOCK_INIT;

    void Reset() noexcept {
        unloading.store(false, std::memory_order_release);
    }

    void BeginUnloading() noexcept {
        unloading.store(true, std::memory_order_release);
    }

    bool IsUnloading() const noexcept {
        return unloading.load(std::memory_order_acquire);
    }

    LONG ActiveCalls() const noexcept {
        return activeCalls.load(std::memory_order_acquire);
    }

    // Manually increments/decrements the active-call counter when handing
    // ownership across an asynchronous boundary (such as QueueUserWorkItem).
    void AcquireActiveCall() noexcept {
        activeCalls.fetch_add(1, std::memory_order_acq_rel);
    }

    void ReleaseActiveCall() noexcept {
        activeCalls.fetch_sub(1, std::memory_order_acq_rel);
    }

    bool IsModulePinned() const noexcept {
        return modulePinned.load(std::memory_order_acquire);
    }

    // Pins the current DLL in memory once so Windhawk cannot unmap code while
    // a hook callback or worker thread is still executing inside this module.
    bool PinCurrentModule(const void* addressInModule = nullptr) noexcept {
        if (modulePinned.load(std::memory_order_acquire)) {
            return true;
        }
        AcquireSRWLockExclusive(&pinLock);
        if (modulePinned.load(std::memory_order_relaxed)) {
            ReleaseSRWLockExclusive(&pinLock);
            return true;
        }
        const void* targetAddr =
            addressInModule
                ? addressInModule
                : reinterpret_cast<const void*>(&detail::HookDrainLog);
        HMODULE pinned = nullptr;
        const bool ok =
            GetModuleHandleExW(
                GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                    GET_MODULE_HANDLE_EX_FLAG_PIN,
                reinterpret_cast<LPCWSTR>(targetAddr),
                &pinned) != FALSE;
        if (ok) {
            modulePinned.store(true, std::memory_order_release);
        }
        ReleaseSRWLockExclusive(&pinLock);
        return ok;
    }

    // Waits up to timeoutMs for all ActiveHookGuard instances to exit.
    // Returns true if drained cleanly to zero; otherwise pins the module and
    // returns false.
    bool DrainAndPin(const wchar_t* phase = L"Wh_ModUninit",
                     DWORD timeoutMs = 2000,
                     const void* addressInModule = nullptr) noexcept {
        const ULONGLONG startTick = GetTickCount64();
        while (activeCalls.load(std::memory_order_acquire) > 0 &&
               (GetTickCount64() - startTick) <
                   static_cast<ULONGLONG>(timeoutMs)) {
            Sleep(1);
        }
        const LONG remaining = activeCalls.load(std::memory_order_acquire);
        if (remaining > 0) {
            const bool pinned = PinCurrentModule(addressInModule);
            detail::HookDrainLog(phase, remaining, pinned);
            return false;
        }
        return true;
    }

    // Waits for a worker thread handle to exit; pins the current module if the
    // wait times out so the thread cannot return into unmapped code.
    // Returns true if the thread exited cleanly (WAIT_OBJECT_0).
    bool WaitWorkerOrPin(HANDLE threadHandle,
                         DWORD timeoutMs = 5000,
                         const wchar_t* workerName = L"worker",
                         const void* addressInModule = nullptr) noexcept {
        if (!threadHandle) {
            return true;
        }
        const DWORD waitResult = WaitForSingleObject(threadHandle, timeoutMs);
        if (waitResult != WAIT_OBJECT_0) {
            const bool pinned = PinCurrentModule(addressInModule);
            detail::WorkerDrainLog(workerName, timeoutMs, waitResult, pinned);
            return false;
        }
        return true;
    }
};

struct AdoptActiveCallTag {};
inline constexpr AdoptActiveCallTag kAdoptActiveCall{};

class ActiveHookGuard {
public:
    explicit ActiveHookGuard(HookDrainState& state) noexcept : m_state(state) {
        m_state.activeCalls.fetch_add(1, std::memory_order_acq_rel);
    }

    // Adopts an active-call reference already acquired via AcquireActiveCall().
    ActiveHookGuard(HookDrainState& state, AdoptActiveCallTag) noexcept
        : m_state(state) {}

    ~ActiveHookGuard() noexcept {
        m_state.activeCalls.fetch_sub(1, std::memory_order_acq_rel);
    }

    ActiveHookGuard(const ActiveHookGuard&) = delete;
    ActiveHookGuard& operator=(const ActiveHookGuard&) = delete;
    ActiveHookGuard(ActiveHookGuard&&) = delete;
    ActiveHookGuard& operator=(ActiveHookGuard&&) = delete;

    bool IsUnloading() const noexcept {
        return m_state.IsUnloading();
    }

private:
    HookDrainState& m_state;
};

}  // namespace wh_common
