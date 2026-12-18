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

// @include-dep "dependencies/WindhawkCommon/wh_hook_drain.h"

#include <dwmapi.h>

// Define the original function structure
typedef HRESULT (WINAPI *DwmGetWindowAttribute_t)(HWND, DWORD, PVOID, DWORD);
DwmGetWindowAttribute_t DwmGetWindowAttribute_Original;
static HMODULE g_hLoadedDwmapi = nullptr;
static wh_common::HookDrainState g_hookDrain;

// The Hijack logic
HRESULT WINAPI DwmGetWindowAttribute_Hook(HWND hwnd, DWORD dwAttribute, PVOID pvAttribute, DWORD cbAttribute) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    if (!activeGuard.IsUnloading() &&
        dwAttribute == DWMWA_EXTENDED_FRAME_BOUNDS) {
        // Force the app to think the "Smart Crop" failed
        return E_NOTIMPL;
    }
    return DwmGetWindowAttribute_Original(hwnd, dwAttribute, pvAttribute, cbAttribute);
}

BOOL Wh_ModInit() {
    g_hookDrain.Reset();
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
    g_hookDrain.BeginUnloading();
    g_hookDrain.DrainAndPin(L"Wh_ModBeforeUninit", 2000, reinterpret_cast<const void*>(&Wh_ModBeforeUninit));
}

void Wh_ModUninit() {
    g_hookDrain.BeginUnloading();
    g_hookDrain.DrainAndPin(L"Wh_ModUninit", 2000, reinterpret_cast<const void*>(&Wh_ModUninit));
    if (g_hLoadedDwmapi && !g_hookDrain.IsModulePinned()) {
        FreeLibrary(g_hLoadedDwmapi);
        g_hLoadedDwmapi = nullptr;
    }
}
