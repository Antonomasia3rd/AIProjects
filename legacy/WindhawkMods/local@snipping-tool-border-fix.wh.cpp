// ==WindhawkMod==
// @id              snipping-tool-border-fix
// @name            Snipping Tool Border Fix
// @description     Disables extended-frame-bound queries in Snipping Tool to fix the Smart Crop border issue
// @version         1.0
// @author          Antonomasia
// @github          https://github.com/Antonomasia3rd
// @include         SnippingTool.exe
// @architecture    x86-64
// ==/WindhawkMod==

#include <dwmapi.h>
#include <atomic>

// Define the original function structure
typedef HRESULT (WINAPI *DwmGetWindowAttribute_t)(HWND, DWORD, PVOID, DWORD);
DwmGetWindowAttribute_t DwmGetWindowAttribute_Original;
static HMODULE g_hLoadedDwmapi = nullptr;
static std::atomic<int> g_activeHookCalls{0};
static std::atomic<bool> g_unloading{false};
static std::atomic<bool> g_modulePinned{false};

struct ActiveHookGuard {
    ActiveHookGuard() {
        g_activeHookCalls.fetch_add(1, std::memory_order_acq_rel);
    }
    ~ActiveHookGuard() {
        g_activeHookCalls.fetch_sub(1, std::memory_order_acq_rel);
    }
};

// The Hijack logic
HRESULT WINAPI DwmGetWindowAttribute_Hook(HWND hwnd, DWORD dwAttribute, PVOID pvAttribute, DWORD cbAttribute) {
    ActiveHookGuard activeGuard;
    if (!g_unloading.load(std::memory_order_acquire) &&
        dwAttribute == DWMWA_EXTENDED_FRAME_BOUNDS) {
        // Force the app to think the "Smart Crop" failed
        return E_NOTIMPL;
    }
    return DwmGetWindowAttribute_Original(hwnd, dwAttribute, pvAttribute, cbAttribute);
}

static void DrainActiveHookCalls(const wchar_t* phase) {
    const ULONGLONG deadline = GetTickCount64() + 2000;
    while (g_activeHookCalls.load(std::memory_order_acquire) > 0 &&
           GetTickCount64() < deadline) {
        Sleep(1);
    }
    const int remaining = g_activeHookCalls.load(std::memory_order_acquire);
    if (remaining > 0) {
        g_modulePinned.store(true, std::memory_order_release);
        HMODULE pinned = nullptr;
        GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                GET_MODULE_HANDLE_EX_FLAG_PIN,
            reinterpret_cast<LPCWSTR>(&DrainActiveHookCalls), &pinned);
        Wh_Log(L"Snipping Fix: %s timed out waiting for %d active hook call(s); pinning module.",
               phase, remaining);
    }
}

BOOL Wh_ModInit() {
    g_unloading.store(false, std::memory_order_release);
    Wh_Log(L"Snipping Fix: Searching for DWM API...");

    HMODULE hDwmapi = GetModuleHandleW(L"dwmapi.dll");
    if (!hDwmapi) {
        hDwmapi = LoadLibraryExW(L"dwmapi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        g_hLoadedDwmapi = hDwmapi;
    }
    if (!hDwmapi) {
        Wh_Log(L"Snipping Fix: dwmapi.dll is unavailable.");
        return FALSE;
    }

    FARPROC pFunc = GetProcAddress(hDwmapi, "DwmGetWindowAttribute");
    if (!pFunc) {
        Wh_Log(L"Snipping Fix: DwmGetWindowAttribute is unavailable.");
        if (g_hLoadedDwmapi) {
            FreeLibrary(g_hLoadedDwmapi);
            g_hLoadedDwmapi = nullptr;
        }
        return FALSE;
    }
    if (!Wh_SetFunctionHook(
            (void*)pFunc,
            (void*)DwmGetWindowAttribute_Hook,
            (void**)&DwmGetWindowAttribute_Original)) {
        Wh_Log(L"Snipping Fix: Wh_SetFunctionHook failed.");
        if (g_hLoadedDwmapi) {
            FreeLibrary(g_hLoadedDwmapi);
            g_hLoadedDwmapi = nullptr;
        }
        return FALSE;
    }
    Wh_Log(L"Snipping Fix: Hooked successfully!");
    return TRUE;
}

void Wh_ModBeforeUninit() {
    g_unloading.store(true, std::memory_order_release);
    DrainActiveHookCalls(L"Wh_ModBeforeUninit");
}

void Wh_ModUninit() {
    g_unloading.store(true, std::memory_order_release);
    DrainActiveHookCalls(L"Wh_ModUninit");
    if (g_hLoadedDwmapi && !g_modulePinned.load(std::memory_order_acquire)) {
        FreeLibrary(g_hLoadedDwmapi);
        g_hLoadedDwmapi = nullptr;
    }
}
