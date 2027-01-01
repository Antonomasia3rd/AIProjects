// ==WindhawkMod==
// @id              classic-device-setup
// @name            Classic Device Setup Window
// @description     Restores the minimized-by-default Windows 8 / early Windows 10 "Device Setup" progress window by re-invoking Dsui.dll's native CDSUITask from DsmUserTask.exe.
// @version         0.1.0
// @author          Antonomasia
// @github          https://github.com/Antonomasia3rd
// @include         DsmUserTask.exe
// @compilerOptions -lole32
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# Classic Device Setup Window

Symbol-free Windhawk mod for `DsmUserTask.exe` that restores the native
minimized-by-default Windows 8 / early Windows 10 **Device Setup** window
(`Installing device...`) on modern Windows 10 and Windows 11.

## How it works
In Windows 8, 8.1, and Windows 10 1507 (`10240`), `DsmUserTask.exe` launched
`Dsui.dll`'s `CDSUITask` (`{A8159411-398E-4471-9521-A84B0BF2BE54}`) through
`xwizards.dll` (`CLSID_CXWizard`, `{777BA87C-2498-4875-933A-3067DE883070}`) when
a new device container started installing. Later Windows 10/11 builds removed
`RunDsui()` from `DsmUserTask.exe` and replaced it with `"Setting up a device"`
(`N{ContainerGUID}`) and `"Device is ready"` (`C{ContainerGUID}`) toasts—even
though `Dsui.dll`'s `CDSUITask` and `DsmSvc`'s live RPC progress notifications
(`CDevNotify::s_BroadcastProgress`) remain intact.

This mod hooks `LoadStringW` inside `DsmUserTask.exe` (no PDB symbols needed,
compatible with x86, x86-64, and ARM64):
- When `DsmUserTask.exe` is invoked with `N{ContainerGUID}` (device setup
  started), it runs the exact `10240` `RunDsui()` XWizard call against
  `Dsui.dll`'s native `CDSUITask` and optionally suppresses the modern
  `"Setting up a device"` toast (falling back to the toast if `RunWizard` fails).
- When `DsmUserTask.exe` is invoked with `C{ContainerGUID}` (setup complete),
  it optionally suppresses the modern `"Device is ready"` toast to match Windows
  8 / 10 1507 behavior.
- Policy-denied error toasts (`?...`) are left untouched.

## Testing manually
You can test the window without plugging in a new device by passing any valid
device container GUID (for example `{00000000-0000-0000-FFFF-FFFFFFFFFFFF}`):
```powershell
& "$env:SystemRoot\System32\DsmUserTask.exe" "N{00000000-0000-0000-FFFF-FFFFFFFFFFFF}"
```
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- suppressSettingUpToast: true
  $name: Suppress "Setting up a device" toast
  $description: Hide the modern Windows 10/11 setup-started toast when the classic Device Setup window launches successfully (native Windows 8 / 10 1507 behavior).
- suppressDeviceReadyToast: true
  $name: Suppress "Device is ready" toast
  $description: Hide the modern Windows 10/11 setup-complete toast (native Windows 8 / 10 1507 behavior).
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

#include <windows.h>
#include <objbase.h>

#include <atomic>
#include <string>

// @include-dep "dependencies/WindhawkCommon/wh_hook_drain.h"
// @include-dep "dependencies/WindhawkCommon/wh_file_log.h"

namespace {

wh_common::FileLogger g_fileLogger;
wh_common::HookDrainState g_hookDrain;

void LoadFileLoggerSettings() {
    wh_common::LoadWindhawkFileLoggerSettings(g_fileLogger);
}

#define ModLog(...)                                                    \
    do {                                                               \
        Wh_Log(__VA_ARGS__);                                           \
        if (g_fileLogger.IsEnabled()) {                                \
            g_fileLogger.Logf(__LINE__, __func__, __VA_ARGS__);        \
        }                                                              \
    } while (0)

struct Settings {
    std::atomic<bool> suppressSettingUpToast{true};
    std::atomic<bool> suppressDeviceReadyToast{true};
};

Settings g_settings;

// Verified against Windows 10 1507 (10.0.10240.16384) DsmUserTask.exe!RunDsui:
//   CLSID_CXWizard  = {777BA87C-2498-4875-933A-3067DE883070} (xwizards.dll)
//   IID_IXWizard    = {777BA87A-2498-4875-933A-3067DE883070}
//   CLSID_DSUITask  = {A8159411-398E-4471-9521-A84B0BF2BE54} (Dsui.dll)
constexpr GUID kClsidXWizard = {
    0x777BA87C, 0x2498, 0x4875,
    {0x93, 0x3A, 0x30, 0x67, 0xDE, 0x88, 0x30, 0x70}};

constexpr GUID kIidIXWizard = {
    0x777BA87A, 0x2498, 0x4875,
    {0x93, 0x3A, 0x30, 0x67, 0xDE, 0x88, 0x30, 0x70}};

constexpr GUID kClsidDsuiTask = {
    0xA8159411, 0x398E, 0x4471,
    {0x95, 0x21, 0xA8, 0x4B, 0x0B, 0xF2, 0xBE, 0x54}};

// Minimal IXWizard vtable up to slot 22 (0xB0 on 64-bit, 0x58 on 32-bit):
// IXWizard::RunWizard(hwndParent, pguidHost, pguidTask, eWizardType,
//                     dwFlags, pszCommandLine, pContextData, dwReserved).
struct IXWizardMinimal : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Reserved03() = 0;
    virtual HRESULT STDMETHODCALLTYPE Reserved04() = 0;
    virtual HRESULT STDMETHODCALLTYPE Reserved05() = 0;
    virtual HRESULT STDMETHODCALLTYPE Reserved06() = 0;
    virtual HRESULT STDMETHODCALLTYPE Reserved07() = 0;
    virtual HRESULT STDMETHODCALLTYPE Reserved08() = 0;
    virtual HRESULT STDMETHODCALLTYPE Reserved09() = 0;
    virtual HRESULT STDMETHODCALLTYPE Reserved10() = 0;
    virtual HRESULT STDMETHODCALLTYPE Reserved11() = 0;
    virtual HRESULT STDMETHODCALLTYPE Reserved12() = 0;
    virtual HRESULT STDMETHODCALLTYPE Reserved13() = 0;
    virtual HRESULT STDMETHODCALLTYPE Reserved14() = 0;
    virtual HRESULT STDMETHODCALLTYPE Reserved15() = 0;
    virtual HRESULT STDMETHODCALLTYPE Reserved16() = 0;
    virtual HRESULT STDMETHODCALLTYPE Reserved17() = 0;
    virtual HRESULT STDMETHODCALLTYPE Reserved18() = 0;
    virtual HRESULT STDMETHODCALLTYPE Reserved19() = 0;
    virtual HRESULT STDMETHODCALLTYPE Reserved20() = 0;
    virtual HRESULT STDMETHODCALLTYPE Reserved21() = 0;
    virtual HRESULT STDMETHODCALLTYPE RunWizard(
        HWND hwndParent,
        const GUID* pguidHost,
        const GUID* pguidTask,
        DWORD eWizardType,
        DWORD dwFlags,
        LPWSTR pszCommandLine,
        void* pContextData,
        DWORD dwReserved) = 0;
};

struct DsuiTaskContext {
    LPWSTR pszContainerId;
    DWORD dwFlags;
};

constexpr UINT kResIdSettingUpTitle = 1;
constexpr UINT kResIdDeviceReadyTitle = 4;

std::wstring g_cmdArg;
std::atomic<bool> g_handled{false};

std::wstring ExtractCmdLineArgument() {
    PCWSTR cmd = GetCommandLineW();
    if (!cmd) {
        return {};
    }

    // Skip executable path (quoted or unquoted), matching CRT wWinMain lpCmdLine.
    if (*cmd == L'"') {
        ++cmd;
        while (*cmd && *cmd != L'"') {
            ++cmd;
        }
        if (*cmd == L'"') {
            ++cmd;
        }
    } else {
        while (*cmd && *cmd != L' ' && *cmd != L'\t') {
            ++cmd;
        }
    }

    while (*cmd == L' ' || *cmd == L'\t') {
        ++cmd;
    }

    std::wstring arg(cmd);
    while (!arg.empty() && (arg.back() == L' ' || arg.back() == L'\t')) {
        arg.pop_back();
    }
    if (arg.size() >= 2 && arg.front() == L'"' && arg.back() == L'"') {
        arg = arg.substr(1, arg.size() - 2);
    }
    return arg;
}

HRESULT RunDsuiNative(PCWSTR pszContainerId) {
    if (!pszContainerId || !*pszContainerId) {
        return E_INVALIDARG;
    }

    const HRESULT hrInit = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const bool shouldUninit = SUCCEEDED(hrInit);
    if (FAILED(hrInit) && hrInit != RPC_E_CHANGED_MODE) {
        ModLog(L"CoInitializeEx failed: 0x%08lX", static_cast<unsigned long>(hrInit));
        return hrInit;
    }

    IXWizardMinimal* pWizard = nullptr;
    HRESULT hr = CoCreateInstance(
        kClsidXWizard, nullptr, CLSCTX_INPROC_SERVER, kIidIXWizard,
        reinterpret_cast<void**>(&pWizard));
    if (SUCCEEDED(hr) && pWizard) {
        std::wstring containerBuf(pszContainerId);
        DsuiTaskContext context{containerBuf.data(), 0};
        ModLog(L"Invoking IXWizard::RunWizard(CLSID_DSUITask) for %ls",
               containerBuf.c_str());
        hr = pWizard->RunWizard(
            nullptr, nullptr, &kClsidDsuiTask, 0, 0, nullptr, &context, 0);
        ModLog(L"IXWizard::RunWizard returned 0x%08lX",
               static_cast<unsigned long>(hr));
        pWizard->Release();
    } else {
        ModLog(L"CoCreateInstance(CLSID_CXWizard) failed: 0x%08lX",
               static_cast<unsigned long>(hr));
    }

    if (shouldUninit) {
        CoUninitialize();
    }
    return hr;
}

using LoadStringW_t = int(WINAPI*)(HINSTANCE hInstance, UINT uID,
                                   LPWSTR lpBuffer, int cchBufferMax);
LoadStringW_t LoadStringW_Original = nullptr;

int WINAPI LoadStringW_Hook(HINSTANCE hInstance, UINT uID,
                            LPWSTR lpBuffer, int cchBufferMax) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    if (guard.IsUnloading()) {
        return LoadStringW_Original(hInstance, uID, lpBuffer, cchBufferMax);
    }

    if (hInstance == GetModuleHandleW(nullptr) && g_cmdArg.size() > 2 &&
        g_cmdArg[1] == L'{') {
        const wchar_t prefix = g_cmdArg[0];
        if ((prefix == L'N' || prefix == L'n') && uID == kResIdSettingUpTitle) {
            if (!g_handled.exchange(true, std::memory_order_acq_rel)) {
                const HRESULT hr = RunDsuiNative(g_cmdArg.c_str() + 1);
                if (SUCCEEDED(hr) &&
                    g_settings.suppressSettingUpToast.load(
                        std::memory_order_relaxed)) {
                    ModLog(L"Suppressed 'Setting up a device' toast after RunDsui");
                    return 0;
                }
            }
        } else if ((prefix == L'C' || prefix == L'c') &&
                   uID == kResIdDeviceReadyTitle) {
            if (!g_handled.exchange(true, std::memory_order_acq_rel)) {
                if (g_settings.suppressDeviceReadyToast.load(
                        std::memory_order_relaxed)) {
                    ModLog(L"Suppressed 'Device is ready' toast for %ls",
                           g_cmdArg.c_str() + 1);
                    return 0;
                }
            }
        }
    }

    return LoadStringW_Original(hInstance, uID, lpBuffer, cchBufferMax);
}

void LoadSettings() {
    g_settings.suppressSettingUpToast.store(
        Wh_GetIntSetting(L"suppressSettingUpToast") != 0,
        std::memory_order_relaxed);
    g_settings.suppressDeviceReadyToast.store(
        Wh_GetIntSetting(L"suppressDeviceReadyToast") != 0,
        std::memory_order_relaxed);
    LoadFileLoggerSettings();
}

}  // namespace

BOOL Wh_ModInit() {
    g_hookDrain.Reset();
    LoadSettings();
    g_cmdArg = ExtractCmdLineArgument();
    ModLog(L"Init: arg='%ls'", g_cmdArg.c_str());

    // DsmUserTask.exe imports LoadStringW via api-ms-win-core-libraryloader-l1-2-0.dll
    // which resolves to KernelBase.dll!LoadStringW on Windows 10/11.
    void* pLoadStringW = nullptr;
    if (HMODULE hKernelBase = GetModuleHandleW(L"kernelbase.dll")) {
        pLoadStringW = reinterpret_cast<void*>(
            GetProcAddress(hKernelBase, "LoadStringW"));
    }
    if (!pLoadStringW) {
        if (HMODULE hUser32 = LoadLibraryW(L"user32.dll")) {
            pLoadStringW = reinterpret_cast<void*>(
                GetProcAddress(hUser32, "LoadStringW"));
        }
    }

    if (!pLoadStringW) {
        ModLog(L"Failed to resolve LoadStringW");
        g_fileLogger.SetEnabled(false);
        g_fileLogger.ClearPath();
        return FALSE;
    }

    if (!Wh_SetFunctionHook(pLoadStringW,
                            reinterpret_cast<void*>(LoadStringW_Hook),
                            reinterpret_cast<void**>(&LoadStringW_Original))) {
        ModLog(L"Failed to hook LoadStringW");
        g_fileLogger.SetEnabled(false);
        g_fileLogger.ClearPath();
        return FALSE;
    }

    return TRUE;
}

void Wh_ModUninit() {
    g_hookDrain.BeginUnloading();
    g_hookDrain.DrainAndPin(L"Wh_ModUninit");
    g_fileLogger.SetEnabled(false);
    g_fileLogger.ClearPath();
}

void Wh_ModSettingsChanged() {
    LoadSettings();
}
