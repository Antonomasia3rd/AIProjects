// ==WindhawkMod==
// @id              window-band-preference
// @name            Window Band Preference
// @description     Overrides the requested Z-order band for CreateWindowInBand calls in allowlisted processes
// @version         0.2.1
// @author          Antonomasia
// @github          https://github.com/Antonomasia3rd
// @include         *
// @architecture    x86-64
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
This mod hooks the undocumented user32 exports CreateWindowInBand and
CreateWindowInBandEx, and only in processes named in its own "Target
processes" list. That list is exact: one executable file name per row, no
wildcards. While it is empty the mod installs no hooks in any process, so the
broad `@include *` above cannot turn a chosen band into a system-wide change.
Windhawk's own process inclusion list can narrow loading further.

Choose one of the Windows-defined ZBID values below, or keep "Pass through"
to preserve each application's request.

This mod never changes a process token, enables a privilege, injects into a
broker, or moves an existing window. It does not intercept ordinary
CreateWindow/CreateWindowEx calls. If Windows rejects the preferred band, the
mod retries the application's original band so the application can continue
with its normal behavior.

What it can and cannot do:

- ZBID values are Windows-defined; applications cannot create custom bands.
- Selecting a protected band does not grant permission to use it. An ordinary
  process is refused, and most ordinary programs never call these exports at
  all, so for them this mod changes nothing. It cannot make a normal process
  display above the lock screen.
- Shell hosts that Windows already trusts with window bands (Explorer, Start,
  Search, the lock screen and sign-in hosts) are different: there an override
  succeeds and changes real shell z-order, including what sits above or below
  the lock screen. List one of them only on purpose; the mod logs a warning
  when it does.

The APIs are undocumented and their behavior can vary between Windows
versions.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- targetProcesses:
  - ""
  $name: Target processes
  $description: Executable file names this mod may act in, one per row, for example notepad.exe. Matching is exact and ignores case; wildcards are not supported. While the list is empty the mod installs no hooks anywhere.
- preferredBand: passThrough
  $name: Preferred ZBID
  $description: Replace the requested band for CreateWindowInBand/Ex calls in the target processes. Protected bands can still be rejected by Windows; rejected requests fall back to the app's original band.
  $options:
  - passThrough: Pass through (keep the app's requested ZBID)
  - default: ZBID_DEFAULT (0)
  - desktop: ZBID_DESKTOP (1)
  - uiAccess: ZBID_UIACCESS (2)
  - immersiveIhm: ZBID_IMMERSIVE_IHM (3)
  - immersiveNotification: ZBID_IMMERSIVE_NOTIFICATION (4)
  - immersiveAppChrome: ZBID_IMMERSIVE_APPCHROME (5)
  - immersiveMogo: ZBID_IMMERSIVE_MOGO (6)
  - immersiveEdgy: ZBID_IMMERSIVE_EDGY (7)
  - immersiveInactiveMobody: ZBID_IMMERSIVE_INACTIVEMOBODY (8)
  - immersiveInactiveDock: ZBID_IMMERSIVE_INACTIVEDOCK (9)
  - immersiveActiveMobody: ZBID_IMMERSIVE_ACTIVEMOBODY (10)
  - immersiveActiveDock: ZBID_IMMERSIVE_ACTIVEDOCK (11)
  - immersiveBackground: ZBID_IMMERSIVE_BACKGROUND (12)
  - immersiveSearch: ZBID_IMMERSIVE_SEARCH (13)
  - genuineWindows: ZBID_GENUINE_WINDOWS (14)
  - immersiveRestricted: ZBID_IMMERSIVE_RESTRICTED (15)
  - systemTools: ZBID_SYSTEM_TOOLS (16)
  - lock: ZBID_LOCK (17)
  - aboveLockUx: ZBID_ABOVELOCK_UX (18)
*/
// ==/WindhawkModSettings==

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX

#include <windows.h>
#include <atomic>
#include <string>
#include <wchar.h>

using CreateWindowInBand_t = HWND(WINAPI*)(DWORD dwExStyle,
                                           LPCWSTR lpClassName,
                                           LPCWSTR lpWindowName,
                                           DWORD dwStyle,
                                           int X,
                                           int Y,
                                           int nWidth,
                                           int nHeight,
                                           HWND hWndParent,
                                           HMENU hMenu,
                                           HINSTANCE hInstance,
                                           PVOID lpParam,
                                           DWORD dwBand);

using CreateWindowInBandEx_t = HWND(WINAPI*)(DWORD dwExStyle,
                                             LPCWSTR lpClassName,
                                             LPCWSTR lpWindowName,
                                             DWORD dwStyle,
                                             int X,
                                             int Y,
                                             int nWidth,
                                             int nHeight,
                                             HWND hWndParent,
                                             HMENU hMenu,
                                             HINSTANCE hInstance,
                                             PVOID lpParam,
                                             DWORD dwBand,
                                             DWORD dwTypeFlags);

static CreateWindowInBand_t g_CreateWindowInBand_Original = nullptr;
static CreateWindowInBandEx_t g_CreateWindowInBandEx_Original = nullptr;
static std::atomic<int> g_preferredBand{-1};
static std::atomic<unsigned int> g_loggedFallbackCount{0};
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

static int ParsePreferredBand(PCWSTR value) {
    if (!value || _wcsicmp(value, L"passThrough") == 0) {
        return -1;
    }

    struct BandOption {
        PCWSTR key;
        int value;
    };

    static constexpr BandOption kBandOptions[] = {
        {L"default", 0},
        {L"desktop", 1},
        {L"uiAccess", 2},
        {L"immersiveIhm", 3},
        {L"immersiveNotification", 4},
        {L"immersiveAppChrome", 5},
        {L"immersiveMogo", 6},
        {L"immersiveEdgy", 7},
        {L"immersiveInactiveMobody", 8},
        {L"immersiveInactiveDock", 9},
        {L"immersiveActiveMobody", 10},
        {L"immersiveActiveDock", 11},
        {L"immersiveBackground", 12},
        {L"immersiveSearch", 13},
        {L"genuineWindows", 14},
        {L"immersiveRestricted", 15},
        {L"systemTools", 16},
        {L"lock", 17},
        {L"aboveLockUx", 18},
    };

    for (const BandOption& option : kBandOptions) {
        if (_wcsicmp(value, option.key) == 0) {
            return option.value;
        }
    }

    Wh_Log(L"Unknown preferredBand setting '%s'; passing through the app's requested ZBID.",
           value);
    return -1;
}

static void LoadSettings() {
    PCWSTR value = Wh_GetStringSetting(L"preferredBand");
    int preferredBand = ParsePreferredBand(value);
    if (value) {
        Wh_FreeStringSetting(value);
    }

    g_preferredBand.store(preferredBand, std::memory_order_release);
    Wh_Log(L"Preferred ZBID setting loaded: %d (%s)",
           preferredBand,
           preferredBand < 0 ? L"pass through" : L"override enabled");
}

// Returns the file-name part of this process's image path, or empty when the
// path cannot be read in full. An unknown name is never treated as a target.
static std::wstring CurrentProcessFileName() {
    std::wstring path(MAX_PATH, L'\0');
    for (;;) {
        const DWORD length =
            GetModuleFileNameW(nullptr, path.data(),
                               static_cast<DWORD>(path.size()));
        if (!length) {
            return {};
        }
        if (length < path.size()) {
            path.resize(length);
            break;
        }
        if (path.size() >= 32768) {
            return {};
        }
        path.resize(path.size() * 2);
    }

    const size_t slash = path.find_last_of(L"\\/");
    return slash != std::wstring::npos ? path.substr(slash + 1) : path;
}

// The target list is the only thing that lets this mod act. It is exact on
// purpose: an empty list, a blank row or a wildcard matches nothing, so a
// chosen band can never become a system-wide override by omission.
//
// Windhawk returns an empty string both for a blank row and for a row that
// does not exist, and the default list is one blank row. A blank row must not
// end the scan, or a name added below the default row would be ignored, so
// the list is treated as ended only after several blank rows in a row.
static bool IsCurrentProcessTargeted(PCWSTR processName) {
    if (!processName || !*processName) {
        return false;
    }

    constexpr int kBlankRowsEndingList = 8;
    bool targeted = false;
    int blankRows = 0;
    for (int index = 0; index < 256; ++index) {
        PCWSTR entry = Wh_GetStringSetting(L"targetProcesses[%d]", index);
        const bool blank = !entry || !*entry;
        blankRows = blank ? blankRows + 1 : 0;
        const bool listEnded = blankRows >= kBlankRowsEndingList;

        if (!blank) {
            PCWSTR begin = entry;
            while (*begin == L' ' || *begin == L'\t') {
                ++begin;
            }
            size_t length = wcslen(begin);
            while (length &&
                   (begin[length - 1] == L' ' || begin[length - 1] == L'\t')) {
                --length;
            }

            if (length && wcslen(processName) == length &&
                _wcsnicmp(begin, processName, length) == 0) {
                targeted = true;
            }
        }

        if (entry) {
            Wh_FreeStringSetting(entry);
        }
        if (listEnded || targeted) {
            break;
        }
    }

    return targeted;
}

// Hosts that Windows already lets create windows in protected bands. An
// override in one of these succeeds and moves real shell surfaces.
static bool IsWindowBandPrivilegedHost(PCWSTR processName) {
    static constexpr PCWSTR kHosts[] = {
        L"explorer.exe",
        L"ShellExperienceHost.exe",
        L"StartMenuExperienceHost.exe",
        L"SearchHost.exe",
        L"SearchApp.exe",
        L"TextInputHost.exe",
        L"LockApp.exe",
        L"LogonUI.exe",
        L"dwm.exe",
    };

    for (PCWSTR host : kHosts) {
        if (_wcsicmp(processName, host) == 0) {
            return true;
        }
    }
    return false;
}

// Windows refuses a band the caller may not use with ERROR_ACCESS_DENIED, and
// an unusable band value with ERROR_INVALID_PARAMETER, before the window
// exists. Any other failure came from the window itself, for example its
// WM_NCCREATE or WM_CREATE handler said no, after its window procedure already
// ran. Creating it a second time would run those handlers twice with the same
// lpParam, so only a band refusal is retried.
static bool IsBandRefusal(DWORD error) {
    return error == ERROR_ACCESS_DENIED || error == ERROR_INVALID_PARAMETER;
}

static void LogFallback(DWORD preferredBand,
                        DWORD originalBand,
                        DWORD error,
                        PCWSTR apiName) {
    if (g_loggedFallbackCount.fetch_add(1, std::memory_order_relaxed) < 5) {
        Wh_Log(L"%s rejected preferred ZBID %u (error %u); retrying original ZBID %u.",
               apiName,
               preferredBand,
               error,
               originalBand);
    }
}

HWND WINAPI CreateWindowInBand_Hook(DWORD dwExStyle,
                                    LPCWSTR lpClassName,
                                    LPCWSTR lpWindowName,
                                    DWORD dwStyle,
                                    int X,
                                    int Y,
                                    int nWidth,
                                    int nHeight,
                                    HWND hWndParent,
                                    HMENU hMenu,
                                    HINSTANCE hInstance,
                                    PVOID lpParam,
                                    DWORD dwBand) {
    ActiveHookGuard activeGuard;
    int preferredBand = g_preferredBand.load(std::memory_order_acquire);
    if (!g_CreateWindowInBand_Original ||
        g_unloading.load(std::memory_order_acquire) || preferredBand < 0 ||
        static_cast<DWORD>(preferredBand) == dwBand) {
        return g_CreateWindowInBand_Original
                   ? g_CreateWindowInBand_Original(
                         dwExStyle, lpClassName, lpWindowName, dwStyle, X, Y,
                         nWidth, nHeight, hWndParent, hMenu, hInstance, lpParam,
                         dwBand)
                   : nullptr;
    }

    HWND window = g_CreateWindowInBand_Original(
        dwExStyle, lpClassName, lpWindowName, dwStyle, X, Y, nWidth, nHeight,
        hWndParent, hMenu, hInstance, lpParam,
        static_cast<DWORD>(preferredBand));
    if (window) {
        return window;
    }

    const DWORD preferredError = GetLastError();
    if (!IsBandRefusal(preferredError)) {
        SetLastError(preferredError);
        return nullptr;
    }

    LogFallback(static_cast<DWORD>(preferredBand), dwBand, preferredError,
                L"CreateWindowInBand");
    return g_CreateWindowInBand_Original(
        dwExStyle, lpClassName, lpWindowName, dwStyle, X, Y, nWidth, nHeight,
        hWndParent, hMenu, hInstance, lpParam, dwBand);
}

HWND WINAPI CreateWindowInBandEx_Hook(DWORD dwExStyle,
                                      LPCWSTR lpClassName,
                                      LPCWSTR lpWindowName,
                                      DWORD dwStyle,
                                      int X,
                                      int Y,
                                      int nWidth,
                                      int nHeight,
                                      HWND hWndParent,
                                      HMENU hMenu,
                                      HINSTANCE hInstance,
                                      PVOID lpParam,
                                      DWORD dwBand,
                                      DWORD dwTypeFlags) {
    ActiveHookGuard activeGuard;
    int preferredBand = g_preferredBand.load(std::memory_order_acquire);
    if (!g_CreateWindowInBandEx_Original ||
        g_unloading.load(std::memory_order_acquire) || preferredBand < 0 ||
        static_cast<DWORD>(preferredBand) == dwBand) {
        return g_CreateWindowInBandEx_Original
                   ? g_CreateWindowInBandEx_Original(
                         dwExStyle, lpClassName, lpWindowName, dwStyle, X, Y,
                         nWidth, nHeight, hWndParent, hMenu, hInstance, lpParam,
                         dwBand, dwTypeFlags)
                   : nullptr;
    }

    HWND window = g_CreateWindowInBandEx_Original(
        dwExStyle, lpClassName, lpWindowName, dwStyle, X, Y, nWidth, nHeight,
        hWndParent, hMenu, hInstance, lpParam,
        static_cast<DWORD>(preferredBand), dwTypeFlags);
    if (window) {
        return window;
    }

    const DWORD preferredError = GetLastError();
    if (!IsBandRefusal(preferredError)) {
        SetLastError(preferredError);
        return nullptr;
    }

    LogFallback(static_cast<DWORD>(preferredBand), dwBand, preferredError,
                L"CreateWindowInBandEx");
    return g_CreateWindowInBandEx_Original(
        dwExStyle, lpClassName, lpWindowName, dwStyle, X, Y, nWidth, nHeight,
        hWndParent, hMenu, hInstance, lpParam, dwBand, dwTypeFlags);
}

HMODULE g_loadedUser32 = nullptr;

BOOL Wh_ModInit() {
    g_unloading.store(false, std::memory_order_release);
    const std::wstring processNameStorage = CurrentProcessFileName();
    PCWSTR processName =
        processNameStorage.empty() ? nullptr : processNameStorage.c_str();

    // Do not stay loaded in non-targeted processes.
    if (!IsCurrentProcessTargeted(processName)) {
        return FALSE;
    }

    LoadSettings();

    if (IsWindowBandPrivilegedHost(processName)) {
        Wh_Log(L"WARNING: %s is a shell host that Windows trusts with window bands. A band override here succeeds and changes real shell z-order, including around the lock screen.",
               processName);
    }

    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (!user32) {
        user32 = LoadLibraryExW(L"user32.dll", nullptr,
                                LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (user32) {
            g_loadedUser32 = user32;
        }
    }
    if (!user32) {
        Wh_Log(L"user32.dll could not be loaded (err=%lu); no window-band hooks were installed.",
               GetLastError());
        return FALSE;
    }

    bool hookInstalled = false;

    FARPROC createWindowInBand =
        GetProcAddress(user32, "CreateWindowInBand");
    if (createWindowInBand) {
        if (Wh_SetFunctionHook(
                reinterpret_cast<void*>(createWindowInBand),
                reinterpret_cast<void*>(CreateWindowInBand_Hook),
                reinterpret_cast<void**>(&g_CreateWindowInBand_Original))) {
            hookInstalled = true;
        } else {
            Wh_Log(L"Failed to install the CreateWindowInBand hook.");
        }
    }

    FARPROC createWindowInBandEx =
        GetProcAddress(user32, "CreateWindowInBandEx");
    if (createWindowInBandEx) {
        if (Wh_SetFunctionHook(
                reinterpret_cast<void*>(createWindowInBandEx),
                reinterpret_cast<void*>(CreateWindowInBandEx_Hook),
                reinterpret_cast<void**>(&g_CreateWindowInBandEx_Original))) {
            hookInstalled = true;
        } else {
            Wh_Log(L"Failed to install the CreateWindowInBandEx hook.");
        }
    }

    if (!hookInstalled) {
        Wh_Log(L"Neither CreateWindowInBand export could be hooked in %s.",
               processName);
        if (g_loadedUser32) {
            FreeLibrary(g_loadedUser32);
            g_loadedUser32 = nullptr;
        }
        return FALSE;
    }

    Wh_Log(L"Window-band hooks installed in target process %s.",
           processName);
    return TRUE;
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
        Wh_Log(L"%s: timed out waiting for %d active hook call(s); pinning module.",
               phase, remaining);
    }
}

void Wh_ModBeforeUninit() {
    g_unloading.store(true, std::memory_order_release);
    DrainActiveHookCalls(L"Wh_ModBeforeUninit");
}

void Wh_ModUninit() {
    g_unloading.store(true, std::memory_order_release);
    DrainActiveHookCalls(L"Wh_ModUninit");
    if (g_loadedUser32 && !g_modulePinned.load(std::memory_order_acquire)) {
        FreeLibrary(g_loadedUser32);
        g_loadedUser32 = nullptr;
    }
}

// Both the target list and the band are read at load. Reloading on every
// change re-evaluates targeting in processes where the mod is already loaded
// (so removing a process stops the override), while newly added processes
// take effect on next launch.
BOOL Wh_ModSettingsChanged(BOOL* bReload) {
    if (bReload) *bReload = TRUE;
    return TRUE;
}
