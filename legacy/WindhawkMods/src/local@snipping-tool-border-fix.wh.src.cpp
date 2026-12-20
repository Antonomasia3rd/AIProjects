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

// ==WindhawkModReadme==
/*
# Snipping Tool Border Fix

Disables `DWMWA_EXTENDED_FRAME_BOUNDS` queries inside `SnippingTool.exe` to prevent the Smart Crop border offset issue.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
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

// ---------------------------------------------------------------------------
// Windhawk Lifecycle
// ---------------------------------------------------------------------------

BOOL Wh_ModInit() {
    LoadFileLoggerSettings();
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModInit: file logging active");
    g_hookDrain.Reset();
    ModLog(L"Snipping Fix: Searching for DWM API...");

    HMODULE hDwmapi = GetModuleHandleW(L"dwmapi.dll");
    if (!hDwmapi) {
        hDwmapi = LoadLibraryExW(L"dwmapi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        g_hLoadedDwmapi = hDwmapi;
    }
    if (!hDwmapi) {
        ModLog(L"Snipping Fix: dwmapi.dll is unavailable.");
        return FALSE;
    }

    FARPROC pFunc = GetProcAddress(hDwmapi, "DwmGetWindowAttribute");
    if (!pFunc) {
        ModLog(L"Snipping Fix: DwmGetWindowAttribute is unavailable.");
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
        ModLog(L"Snipping Fix: Wh_SetFunctionHook failed.");
        if (g_hLoadedDwmapi) {
            FreeLibrary(g_hLoadedDwmapi);
            g_hLoadedDwmapi = nullptr;
        }
        return FALSE;
    }
    ModLog(L"Snipping Fix: Hooked successfully!");
    return TRUE;
}

void Wh_ModBeforeUninit() {
    g_hookDrain.BeginUnloading();
    g_hookDrain.DrainAndPin(L"Wh_ModBeforeUninit", 2000, reinterpret_cast<const void*>(&Wh_ModBeforeUninit));
}

void Wh_ModSettingsChanged() {
    LoadFileLoggerSettings();
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModSettingsChanged: reloaded file logger settings");
}

void Wh_ModUninit() {
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModUninit");
    g_hookDrain.BeginUnloading();
    g_hookDrain.DrainAndPin(L"Wh_ModUninit", 2000, reinterpret_cast<const void*>(&Wh_ModUninit));
    if (g_hLoadedDwmapi && !g_hookDrain.IsModulePinned()) {
        FreeLibrary(g_hLoadedDwmapi);
        g_hLoadedDwmapi = nullptr;
    }
}
