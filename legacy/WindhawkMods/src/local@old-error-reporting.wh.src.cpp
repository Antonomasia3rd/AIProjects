// ==WindhawkMod==
// @id              old-error-reporting
// @name            Old Error Reporting (Classic WER Crash Dialog)
// @description     Restores the detailed Windows 7/8 Windows Error Reporting crash dialog in WerFault.exe with in-memory DontShowUI override and configurable Z-order band (ZBID).
// @version         0.2.0
// @author          Antonomasia
// @github          https://github.com/Antonomasia3rd
// @include         WerFault.exe
// @compilerOptions -luser32 -ladvapi32
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# Old Error Reporting (Classic WER Crash Dialog)

Symbol-free Windhawk mod for `WerFault.exe` that restores classic Windows 7/8
Windows Error Reporting (WER) crash dialog behavior on Windows 10 and 11 without
modifying the registry or installing an IFEO `Debugger` wrapper.

## What it does
1. **Detailed crash dialog (`werui.dll!WerUICreate`):** Switches `consentFlag`
   from hidden (`1`) to shown (`0`), restoring the expandable **View problem
   details** section (faulting module, exception code, fault offset, etc.).
2. **In-memory `DontShowUI = 0` override:** Intercepts `DontShowUI` registry
   reads inside user-session `WerFault.exe` so crash dialogs appear without
   editing `HKLM`/`HKCU\...\Windows Error Reporting`.
3. **Show suppressed crashes (`wer.dll!WerReportSubmit`):** Optionally strips
   `WER_SUBMIT_QUEUE` (silent `explorer.exe` auto-restart),
   `WER_SUBMIT_HONOR_RESTART` (apps registered via `RegisterApplicationRestart`),
   and immersive broker/app flags so their crash dialogs are displayed too.
4. **Configurable Z-order band (`dialogBand`):** Optionally creates `WerFault.exe`
   top-level dialogs in a chosen `ZBID_*` band via `CreateWindowInBand`/`Ex`
   (falling back automatically to the default band if Windows refuses access).
   - **Above Start Screen when `explorer.exe` crashes:** Add `WerFault.exe` to
     **Always UIAccess** (`always-uiaccess`) and set `dialogBand` to
     `ZBID_UIACCESS` (`uiaccess`). Because `WerFault.exe` then runs with a
     UIAccess token, Windows allows `CreateWindowInBand(..., ZBID_UIACCESS)` so
     the crash dialog renders above the Start Screen and shell overlays.

5. **Asynchronous crashed-app closing (`closeCrashedAppAsync`, opt-in, non-native):**
   Off by default (Windows natively keeps the crashed process open until the
   crash dialog is dismissed). When enabled, invokes `faultrep.dll`'s own
   `CCrashReport::ProcessRelease` callback once the classic crash dialog is
   being created (after problem details and monitor placement are captured) so
   frozen windows close and `explorer.exe` can restart immediately while the
   dialog remains open, falling back to `OnWerUICallbackCloseClicked` if
   `ProcessRelease` declines. Automatically skipped for hangs ("not responding")
   and when a JIT debugger ("Debug" button), application recovery, or
   application restart is active; respects `LocalDumps` and non-fatal reports.

## Notes
- Automatically skips the `SYSTEM` instance of `WerFault.exe` (Windows spawns
  both a `SYSTEM` and a user-session `WerFault.exe`; only the user-session
  instance shows UI).
- Protected processes (`WerFaultSecure.exe`, PPL) cannot be injected by Windhawk.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- showDetailedDialog: true
  $name: Restore detailed crash dialog ("View problem details")
  $description: Flip WerUICreate consentFlag to show the classic Windows 7/8 expandable problem details.
- overrideDontShowUI: true
  $name: Override DontShowUI = 0 in memory
  $description: Return DontShowUI = 0 to WerFault.exe without modifying the Windows registry.
- showForExplorer: true
  $name: Show crash dialog for explorer.exe
  $description: Strip WER_SUBMIT_QUEUE so Explorer crashes display a dialog instead of restarting silently.
- showForRestartApps: true
  $name: Show crash dialog for restart-registered apps
  $description: Strip WER_SUBMIT_HONOR_RESTART so apps using RegisterApplicationRestart still show a crash dialog.
- showForImmersiveBroker: true
  $name: Show crash dialog for immersive broker processes
  $description: Strip WER_SUBMIT_PROCESS_IS_IMMERSIVE_BROKER (0x00080000) in WerReportSubmit.
- showForImmersiveApps: false
  $name: Show crash dialog for immersive / UWP apps
  $description: Strip WER_SUBMIT_PROCESS_IS_IMMERSIVE (0x00100000) in WerReportSubmit.
- dialogBand: default
  $name: Crash dialog Z-order band (ZBID)
  $description: >-
    Optional ZBID for WerFault.exe top-level dialogs. Use ZBID_UIACCESS together
    with Always UIAccess (allowing WerFault.exe) so crash dialogs stay accessible
    above the Start Screen if explorer.exe crashes. Falls back automatically if
    Windows denies the requested band.
  $options:
    - default: Default (no override)
    - desktop: ZBID_DESKTOP (1)
    - uiaccess: ZBID_UIACCESS (2) - above Start Screen (requires UIAccess)
    - immersive_ihm: ZBID_IMMERSIVE_IHM (3)
    - immersive_notification: ZBID_IMMERSIVE_NOTIFICATION (4)
    - immersive_appchrome: ZBID_IMMERSIVE_APPCHROME (5)
    - immersive_mogo: ZBID_IMMERSIVE_MOGO (6)
    - immersive_edgy: ZBID_IMMERSIVE_EDGY (7)
    - immersive_inactivemobody: ZBID_IMMERSIVE_INACTIVEMOBODY (8)
    - immersive_inactivedock: ZBID_IMMERSIVE_INACTIVEDOCK (9)
    - immersive_activemobody: ZBID_IMMERSIVE_ACTIVEMOBODY (10)
    - immersive_activedock: ZBID_IMMERSIVE_ACTIVEDOCK (11)
    - immersive_background: ZBID_IMMERSIVE_BACKGROUND (12)
    - immersive_search: ZBID_IMMERSIVE_SEARCH (13)
    - genuine_windows: ZBID_GENUINE_WINDOWS (14)
    - immersive_restricted: ZBID_IMMERSIVE_RESTRICTED (15)
    - system_tools: ZBID_SYSTEM_TOOLS (16)
    - lock: ZBID_LOCK (17)
    - abovelock_ux: ZBID_ABOVELOCK_UX (18)
- disableAlwaysOnTop: false
  $name: Disable always-on-top on crash dialog
  $description: Prevent werui.dll from forcing HWND_TOPMOST via SetWindowPos.
- closeCrashedAppAsync: false
  $name: Close crashed program asynchronously (non-native)
  $description: >-
    Non-native option (Windows natively keeps the crashed process open until
    the crash dialog is closed). Releases or terminates the crashed process
    when the classic crash dialog opens so frozen windows close and
    explorer.exe can restart immediately while the crash dialog stays open.
    Automatically skipped for hung ("not responding") apps and when a JIT
    debugger ("Debug"), application recovery, or application restart is active;
    respects LocalDumps and non-fatal crash reports.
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

#include <atomic>
#include <cstddef>
#include <cstring>
#include <cwchar>
#include <vector>

// @include-dep "dependencies/WindhawkCommon/wh_hook_drain.h"
// @include-dep "dependencies/WindhawkCommon/wh_file_log.h"

namespace {

wh_common::FileLogger g_fileLogger;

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

// WER_SUBMIT_* flags used by WerReportSubmit (verified against werapi.h and
// faultrep.dll!CCrashReport::GetSubmissionFlags):
constexpr DWORD kWerSubmitHonorRecovery = 0x00000001;
constexpr DWORD kWerSubmitHonorRestart = 0x00000002;
constexpr DWORD kWerSubmitQueue = 0x00000004;
constexpr DWORD kWerSubmitShowDebug = 0x00000008;
constexpr DWORD kWerSubmitProcessIsImmersiveBroker = 0x00080000;
constexpr DWORD kWerSubmitProcessIsImmersive = 0x00100000;

// WER_REPORT_TYPE (werapi.h):
constexpr DWORD kWerReportApplicationCrash = 2;

// faultrep.dll!CCrashReport::WerCallbackFunction callback types & UI events
// (verified on Windows 10 22H2 and Windows 11 25H2, x86 and x64):
constexpr DWORD kWerCallbackUi = 9;
constexpr DWORD kWerCallbackCabProgress = 18;
constexpr DWORD kWerUiEventCloseClicked = 3;

// Leading fields shared by WER_REPORT_INFORMATION V1..V5 (werapi.h).
struct WerReportInfoHeader {
    DWORD dwSize;
    HANDLE hProcess;
};

// Internal callback payload passed by wer.dll (ExternalCallbackUI /
// ExternalCallbackCabProgress) to faultrep.dll!CCrashReport::Static_WerCallbackFunction.
struct WerCallbackData {
    HANDLE hReport;
    DWORD dwCallbackType;
    HANDLE hCancelEvent;
    union {
        struct {
            DWORD dwUiEvent;
            ULONG_PTR param;
        } ui;
        struct {
            DWORD dwArg1;
            DWORD dwArg2;
            DWORD dwArg3;
        } cabProgress;
        BYTE rawPadding[88];
    };
};

#if defined(_WIN64)
static_assert(offsetof(WerCallbackData, dwCallbackType) == 0x08,
              "64-bit WerCallbackData::dwCallbackType offset mismatch");
static_assert(offsetof(WerCallbackData, hCancelEvent) == 0x10,
              "64-bit WerCallbackData::hCancelEvent offset mismatch");
static_assert(offsetof(WerCallbackData, ui.dwUiEvent) == 0x18,
              "64-bit WerCallbackData::ui.dwUiEvent offset mismatch");
static_assert(sizeof(WerCallbackData) == 0x70,
              "64-bit WerCallbackData size mismatch");
#else
static_assert(offsetof(WerCallbackData, dwCallbackType) == 0x04,
              "32-bit WerCallbackData::dwCallbackType offset mismatch");
static_assert(offsetof(WerCallbackData, hCancelEvent) == 0x08,
              "32-bit WerCallbackData::hCancelEvent offset mismatch");
static_assert(offsetof(WerCallbackData, ui.dwUiEvent) == 0x0C,
              "32-bit WerCallbackData::ui.dwUiEvent offset mismatch");
static_assert(sizeof(WerCallbackData) >= 0x44,
              "32-bit WerCallbackData size too small");
#endif

// WerUICreate parameter 2 (enum EVENTUI_STATE initialState, verified against
// Win7/8.1/11 wer.dll!CReportManager::GetInitialUIState & werui.dll!CEventUI):
//   0 = initial consent UI (classic Win7/8 dialog with View problem details)
//   1 = checking-for-solution UI (forced by Win10/11 when TelGetWerTelemetryMode() >= 1)
constexpr DWORD kWerConsentShow = 0;
constexpr DWORD kWerConsentHide = 1;

enum : int {
    kBandNoOverride = -1,
    kZbidDesktop = 1,
    kZbidUiAccess = 2,
    kZbidImmersiveIhm = 3,
    kZbidImmersiveNotification = 4,
    kZbidImmersiveAppChrome = 5,
    kZbidImmersiveMogo = 6,
    kZbidImmersiveEdgy = 7,
    kZbidImmersiveInactiveMobody = 8,
    kZbidImmersiveInactiveDock = 9,
    kZbidImmersiveActiveMobody = 10,
    kZbidImmersiveActiveDock = 11,
    kZbidImmersiveBackground = 12,
    kZbidImmersiveSearch = 13,
    kZbidGenuineWindows = 14,
    kZbidImmersiveRestricted = 15,
    kZbidSystemTools = 16,
    kZbidLock = 17,
    kZbidAboveLockUx = 18,
};

struct Settings {
    std::atomic<bool> showDetailedDialog{true};
    std::atomic<bool> overrideDontShowUI{true};
    std::atomic<bool> showForExplorer{true};
    std::atomic<bool> showForRestartApps{true};
    std::atomic<bool> showForImmersiveBroker{true};
    std::atomic<bool> showForImmersiveApps{false};
    std::atomic<bool> disableAlwaysOnTop{false};
    std::atomic<bool> closeCrashedAppAsync{false};
    std::atomic<int> dialogBand{kBandNoOverride};
};

Settings g_settings;
wh_common::HookDrainState g_hookDrain;
HMODULE g_loadedWerModule = nullptr;
HMODULE g_loadedWerUiModule = nullptr;
std::atomic<bool> g_loggedBandDenied{false};
bool g_hasUiAccess = false;

thread_local bool t_inCreateWindowHook = false;

struct ScopedBoolGuard {
    bool& flag;
    explicit ScopedBoolGuard(bool& f) : flag(f) { flag = true; }
    ~ScopedBoolGuard() { flag = false; }
};

using WerCallback_t = BOOL(WINAPI*)(PVOID pContext, WerCallbackData* pData);

using WerReportCreate_t = HRESULT(WINAPI*)(PCWSTR pwzEventType,
                                           DWORD repType,
                                           const WerReportInfoHeader* pReportInformation,
                                           HANDLE* phReportHandle);

using WerReportCloseHandle_t = HRESULT(WINAPI*)(HANDLE hReportHandle);

using WerpSetCallBack_t = HRESULT(WINAPI*)(HANDLE hReportHandle,
                                           WerCallback_t pfnCallback,
                                           PVOID pContext);

using WerReportSubmit_t = HRESULT(WINAPI*)(HANDLE hReportHandle,
                                           DWORD consent,
                                           DWORD dwFlags,
                                           DWORD* pSubmitResult);

using WerUICreate_t = HRESULT(WINAPI*)(LPVOID pUnknown1,
                                       DWORD consentFlag,
                                       LPVOID pfnUiCallback,
                                       LPVOID pUnknown2,
                                       HANDLE hEvent1,
                                       HANDLE hEvent2,
                                       HANDLE hEvent3,
                                       LPVOID pUnknown3);

using RegQueryValueExW_t = LSTATUS(WINAPI*)(HKEY hKey,
                                            LPCWSTR lpValueName,
                                            LPDWORD lpReserved,
                                            LPDWORD lpType,
                                            LPBYTE lpData,
                                            LPDWORD lpcbData);

using RegGetValueW_t = LSTATUS(WINAPI*)(HKEY hkey,
                                        LPCWSTR lpSubKey,
                                        LPCWSTR lpValue,
                                        DWORD dwFlags,
                                        LPDWORD pdwType,
                                        PVOID pvData,
                                        LPDWORD pcbData);

using CreateWindowExW_t = HWND(WINAPI*)(DWORD dwExStyle,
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
                                        LPVOID lpParam);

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

using SetWindowPos_t = BOOL(WINAPI*)(HWND hWnd,
                                     HWND hWndInsertAfter,
                                     int X,
                                     int Y,
                                     int cx,
                                     int cy,
                                     UINT uFlags);

using GetWindowBand_t = BOOL(WINAPI*)(HWND hWnd, DWORD* pdwBand);

using DialogBoxIndirectParamW_t = INT_PTR(WINAPI*)(HINSTANCE hInstance,
                                                   LPCDLGTEMPLATEW hDialogTemplate,
                                                   HWND hWndParent,
                                                   DLGPROC lpDialogFunc,
                                                   LPARAM dwInitParam);

using CreateDialogIndirectParamW_t = HWND(WINAPI*)(HINSTANCE hInstance,
                                                   LPCDLGTEMPLATEW lpTemplate,
                                                   HWND hWndParent,
                                                   DLGPROC lpDialogFunc,
                                                   LPARAM lParamInit);

WerReportCreate_t WerReportCreate_Original = nullptr;
WerReportCloseHandle_t WerReportCloseHandle_Original = nullptr;
WerpSetCallBack_t WerpSetCallBack_Original = nullptr;
WerReportSubmit_t WerReportSubmit_Original = nullptr;
WerUICreate_t WerUICreate_Original = nullptr;
RegQueryValueExW_t RegQueryValueExW_Original = nullptr;
RegGetValueW_t RegGetValueW_Original = nullptr;
CreateWindowExW_t CreateWindowExW_Original = nullptr;
CreateWindowInBand_t CreateWindowInBand_Original = nullptr;
CreateWindowInBandEx_t CreateWindowInBandEx_Original = nullptr;
SetWindowPos_t SetWindowPos_Original = nullptr;
GetWindowBand_t g_GetWindowBand = nullptr;
DialogBoxIndirectParamW_t DialogBoxIndirectParamW_Original = nullptr;
CreateDialogIndirectParamW_t CreateDialogIndirectParamW_Original = nullptr;

int ParseDialogBand(LPCWSTR value) {
    if (!value || !*value || _wcsicmp(value, L"default") == 0) {
        return kBandNoOverride;
    }
    if (_wcsicmp(value, L"desktop") == 0) return kZbidDesktop;
    if (_wcsicmp(value, L"uiaccess") == 0) return kZbidUiAccess;
    if (_wcsicmp(value, L"immersive_ihm") == 0) return kZbidImmersiveIhm;
    if (_wcsicmp(value, L"immersive_notification") == 0) return kZbidImmersiveNotification;
    if (_wcsicmp(value, L"immersive_appchrome") == 0) return kZbidImmersiveAppChrome;
    if (_wcsicmp(value, L"immersive_mogo") == 0) return kZbidImmersiveMogo;
    if (_wcsicmp(value, L"immersive_edgy") == 0) return kZbidImmersiveEdgy;
    if (_wcsicmp(value, L"immersive_inactivemobody") == 0) return kZbidImmersiveInactiveMobody;
    if (_wcsicmp(value, L"immersive_inactivedock") == 0) return kZbidImmersiveInactiveDock;
    if (_wcsicmp(value, L"immersive_activemobody") == 0) return kZbidImmersiveActiveMobody;
    if (_wcsicmp(value, L"immersive_activedock") == 0) return kZbidImmersiveActiveDock;
    if (_wcsicmp(value, L"immersive_background") == 0) return kZbidImmersiveBackground;
    if (_wcsicmp(value, L"immersive_search") == 0) return kZbidImmersiveSearch;
    if (_wcsicmp(value, L"genuine_windows") == 0) return kZbidGenuineWindows;
    if (_wcsicmp(value, L"immersive_restricted") == 0) return kZbidImmersiveRestricted;
    if (_wcsicmp(value, L"system_tools") == 0) return kZbidSystemTools;
    if (_wcsicmp(value, L"lock") == 0) return kZbidLock;
    if (_wcsicmp(value, L"abovelock_ux") == 0) return kZbidAboveLockUx;
    return kBandNoOverride;
}

void LoadSettings() {
    g_settings.showDetailedDialog.store(
        Wh_GetIntSetting(L"showDetailedDialog") != 0, std::memory_order_relaxed);
    g_settings.overrideDontShowUI.store(
        Wh_GetIntSetting(L"overrideDontShowUI") != 0, std::memory_order_relaxed);
    g_settings.showForExplorer.store(
        Wh_GetIntSetting(L"showForExplorer") != 0, std::memory_order_relaxed);
    g_settings.showForRestartApps.store(
        Wh_GetIntSetting(L"showForRestartApps") != 0, std::memory_order_relaxed);
    g_settings.showForImmersiveBroker.store(
        Wh_GetIntSetting(L"showForImmersiveBroker") != 0, std::memory_order_relaxed);
    g_settings.showForImmersiveApps.store(
        Wh_GetIntSetting(L"showForImmersiveApps") != 0, std::memory_order_relaxed);
    g_settings.disableAlwaysOnTop.store(
        Wh_GetIntSetting(L"disableAlwaysOnTop") != 0, std::memory_order_relaxed);
    g_settings.closeCrashedAppAsync.store(
        Wh_GetIntSetting(L"closeCrashedAppAsync") != 0, std::memory_order_relaxed);

    PCWSTR bandStr = Wh_GetStringSetting(L"dialogBand");
    g_settings.dialogBand.store(ParseDialogBand(bandStr), std::memory_order_relaxed);
    Wh_FreeStringSetting(bandStr);

    LoadFileLoggerSettings();
}

bool IsCurrentProcessSystem() {
    HANDLE hToken = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &hToken)) {
        return false;
    }

    DWORD needed = 0;
    GetTokenInformation(hToken, TokenUser, nullptr, 0, &needed);
    bool isSystem = false;
    if (needed > 0) {
        std::vector<BYTE> buf(needed);
        if (GetTokenInformation(hToken, TokenUser, buf.data(), needed, &needed)) {
            const auto* user = reinterpret_cast<const TOKEN_USER*>(buf.data());
            isSystem = IsWellKnownSid(user->User.Sid, WinLocalSystemSid) != FALSE;
        }
    }
    CloseHandle(hToken);
    return isSystem;
}

bool QueryProcessUiAccess() {
    HANDLE hToken = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &hToken)) {
        return false;
    }
    DWORD uiAccess = 0;
    DWORD needed = 0;
    const bool ok = GetTokenInformation(hToken, TokenUIAccess, &uiAccess,
                                        sizeof(uiAccess), &needed) != FALSE;
    CloseHandle(hToken);
    return ok && uiAccess != 0;
}

bool IsDontShowUiValueName(LPCWSTR valueName) {
    return valueName &&
           (valueName[0] == L'D' || valueName[0] == L'd') &&
           _wcsicmp(valueName, L"DontShowUI") == 0;
}

bool WriteZeroDwordResult(LPDWORD lpType, PVOID lpData, LPDWORD lpcbData,
                          LSTATUS* outStatus) {
    if (lpType) {
        *lpType = REG_DWORD;
    }
    if (!lpcbData) {
        *outStatus = ERROR_SUCCESS;
        return true;
    }
    if (!lpData) {
        *lpcbData = sizeof(DWORD);
        *outStatus = ERROR_SUCCESS;
        return true;
    }
    if (*lpcbData < sizeof(DWORD)) {
        *lpcbData = sizeof(DWORD);
        *outStatus = ERROR_MORE_DATA;
        return true;
    }
    const DWORD zero = 0;
    std::memcpy(lpData, &zero, sizeof(DWORD));
    *lpcbData = sizeof(DWORD);
    *outStatus = ERROR_SUCCESS;
    return true;
}

SRWLOCK g_reportsLock = SRWLOCK_INIT;

struct TrackedReport {
    HANDLE hReport = nullptr;
    HANDLE hProcess = nullptr;  // Borrowed from WER_REPORT_INFORMATION; owned by CCrashReport.
    DWORD targetPid = 0;
    WerCallback_t origCallback = nullptr;
    PVOID origContext = nullptr;
    HANDLE hCancelEvent = nullptr;
    DWORD submitOrigFlags = 0;
    DWORD submitEffectiveFlags = 0;
    bool isCrash = false;
    bool inSubmit = false;
    bool uiCreatedWithClassicDialog = false;
    bool released = false;
};

std::vector<TrackedReport> g_trackedReports;

TrackedReport* FindTrackedReportLocked(HANDLE hReport) {
    for (auto& entry : g_trackedReports) {
        if (entry.hReport == hReport) {
            return &entry;
        }
    }
    return nullptr;
}

void RemoveTrackedReport(HANDLE hReport) {
    if (!hReport) {
        return;
    }
    AcquireSRWLockExclusive(&g_reportsLock);
    for (auto it = g_trackedReports.begin(); it != g_trackedReports.end();) {
        if (it->hReport == hReport) {
            it = g_trackedReports.erase(it);
        } else {
            ++it;
        }
    }
    ReleaseSRWLockExclusive(&g_reportsLock);
}

void InvokeWerCallbackCabProgress(const TrackedReport& report) {
    WerCallbackData cbData = {};
    cbData.hReport = report.hReport;
    cbData.dwCallbackType = kWerCallbackCabProgress;
    cbData.hCancelEvent = report.hCancelEvent;
    cbData.cabProgress.dwArg3 = 1;
    report.origCallback(report.origContext, &cbData);
}

void InvokeWerCallbackUiCloseClicked(const TrackedReport& report) {
    WerCallbackData cbData = {};
    cbData.hReport = report.hReport;
    cbData.dwCallbackType = kWerCallbackUi;
    cbData.hCancelEvent = report.hCancelEvent;
    cbData.ui.dwUiEvent = kWerUiEventCloseClicked;
    report.origCallback(report.origContext, &cbData);
}

void TryReleaseArmedCrashReportAsync() {
    TrackedReport snapshot;
    bool found = false;

    AcquireSRWLockExclusive(&g_reportsLock);
    for (auto& entry : g_trackedReports) {
        if (entry.isCrash && entry.inSubmit && entry.uiCreatedWithClassicDialog &&
            !entry.released && entry.origCallback != nullptr &&
            entry.origContext != nullptr) {
            entry.released = true;
            snapshot = entry;
            found = true;
            break;
        }
    }
    ReleaseSRWLockExclusive(&g_reportsLock);

    if (!found) {
        return;
    }

    if ((snapshot.submitEffectiveFlags & kWerSubmitShowDebug) != 0) {
        ModLog(L"Async close skipped for pid=%lu: JIT debugger button is active "
               L"(WER_SUBMIT_SHOW_DEBUG, flags=0x%08lX).",
               static_cast<unsigned long>(snapshot.targetPid),
               static_cast<unsigned long>(snapshot.submitEffectiveFlags));
        return;
    }
    if ((snapshot.submitEffectiveFlags & kWerSubmitHonorRecovery) != 0) {
        ModLog(L"Async close skipped for pid=%lu: application recovery is active "
               L"(WER_SUBMIT_HONOR_RECOVERY, flags=0x%08lX).",
               static_cast<unsigned long>(snapshot.targetPid),
               static_cast<unsigned long>(snapshot.submitEffectiveFlags));
        return;
    }
    if ((snapshot.submitEffectiveFlags & kWerSubmitHonorRestart) != 0) {
        ModLog(L"Async close skipped for pid=%lu: application restart is active "
               L"(WER_SUBMIT_HONOR_RESTART, flags=0x%08lX).",
               static_cast<unsigned long>(snapshot.targetPid),
               static_cast<unsigned long>(snapshot.submitEffectiveFlags));
        return;
    }

    // Try CCrashReport::ProcessRelease first. Inside faultrep.dll, ProcessRelease
    // itself declines when LocalDumps or AeDebug applies to this specific process
    // or when restart/recovery is pending; otherwise it signals hProcessReleaseEvent
    // and resumes the process so it exits cleanly with its authentic exception code.
    ModLog(L"Async close for pid=%lu: invoking CCrashReport::ProcessRelease "
           L"(origFlags=0x%08lX effectiveFlags=0x%08lX).",
           static_cast<unsigned long>(snapshot.targetPid),
           static_cast<unsigned long>(snapshot.submitOrigFlags),
           static_cast<unsigned long>(snapshot.submitEffectiveFlags));
    InvokeWerCallbackCabProgress(snapshot);

    if (snapshot.hProcess && snapshot.hProcess != INVALID_HANDLE_VALUE) {
        const DWORD waitRes = WaitForSingleObject(snapshot.hProcess, 250);
        if (waitRes == WAIT_OBJECT_0) {
            ModLog(L"Async close succeeded cleanly via ProcessRelease for pid=%lu.",
                   static_cast<unsigned long>(snapshot.targetPid));
        } else if (waitRes == WAIT_TIMEOUT) {
            // ProcessRelease declined (e.g. LocalDumps configured for this process,
            // RegisterApplicationRestart when showForRestartApps stripped the flag,
            // or no release event). Fall back to OnWerUICallbackCloseClicked, which
            // writes LocalDumps first and respects both LocalDumps and non-fatal flags.
            ModLog(L"ProcessRelease left pid=%lu alive after 250ms; falling back "
                   L"to OnWerUICallbackCloseClicked.",
                   static_cast<unsigned long>(snapshot.targetPid));
            InvokeWerCallbackUiCloseClicked(snapshot);
        }
    }
}

HRESULT WINAPI WerReportCreate_Hook(PCWSTR pwzEventType,
                                    DWORD repType,
                                    const WerReportInfoHeader* pReportInformation,
                                    HANDLE* phReportHandle) {
    wh_common::ActiveHookGuard hookGuard(g_hookDrain);
    const HRESULT hr = WerReportCreate_Original(
        pwzEventType, repType, pReportInformation, phReportHandle);
    if (!hookGuard.IsUnloading() && SUCCEEDED(hr) && phReportHandle &&
        *phReportHandle) {
        HANDLE hProcess = nullptr;
        DWORD targetPid = 0;
        if (pReportInformation &&
            pReportInformation->dwSize >= sizeof(WerReportInfoHeader)) {
            hProcess = pReportInformation->hProcess;
            if (hProcess && hProcess != INVALID_HANDLE_VALUE) {
                targetPid = GetProcessId(hProcess);
            }
        }

        AcquireSRWLockExclusive(&g_reportsLock);
        TrackedReport* existing = FindTrackedReportLocked(*phReportHandle);
        if (existing) {
            *existing = TrackedReport{};
            existing->hReport = *phReportHandle;
            existing->hProcess = hProcess;
            existing->targetPid = targetPid;
            existing->isCrash = (repType == kWerReportApplicationCrash);
        } else {
            TrackedReport entry;
            entry.hReport = *phReportHandle;
            entry.hProcess = hProcess;
            entry.targetPid = targetPid;
            entry.isCrash = (repType == kWerReportApplicationCrash);
            g_trackedReports.push_back(entry);
        }
        ReleaseSRWLockExclusive(&g_reportsLock);

        ModLog(L"WerReportCreate hReport=%p repType=%lu pid=%lu",
               reinterpret_cast<void*>(*phReportHandle),
               static_cast<unsigned long>(repType),
               static_cast<unsigned long>(targetPid));
    }
    return hr;
}

HRESULT WINAPI WerReportCloseHandle_Hook(HANDLE hReportHandle) {
    wh_common::ActiveHookGuard hookGuard(g_hookDrain);
    RemoveTrackedReport(hReportHandle);
    return WerReportCloseHandle_Original(hReportHandle);
}

HRESULT WINAPI WerpSetCallBack_Hook(HANDLE hReportHandle,
                                    WerCallback_t pfnCallback,
                                    PVOID pContext) {
    wh_common::ActiveHookGuard hookGuard(g_hookDrain);
    const HRESULT hr =
        WerpSetCallBack_Original(hReportHandle, pfnCallback, pContext);
    if (!hookGuard.IsUnloading() && SUCCEEDED(hr) && hReportHandle) {
        AcquireSRWLockExclusive(&g_reportsLock);
        if (TrackedReport* entry = FindTrackedReportLocked(hReportHandle)) {
            entry->origCallback = pfnCallback;
            entry->origContext = pContext;
        }
        ReleaseSRWLockExclusive(&g_reportsLock);
    }
    return hr;
}

struct ScopedSubmitTracker {
    HANDLE hReport = nullptr;
    ScopedSubmitTracker(HANDLE report, DWORD origFlags, DWORD effectiveFlags)
        : hReport(report) {
        if (!hReport) {
            return;
        }
        AcquireSRWLockExclusive(&g_reportsLock);
        if (TrackedReport* entry = FindTrackedReportLocked(hReport)) {
            entry->submitOrigFlags = origFlags;
            entry->submitEffectiveFlags = effectiveFlags;
            entry->inSubmit = true;
            entry->released = false;
        }
        ReleaseSRWLockExclusive(&g_reportsLock);
    }
    ~ScopedSubmitTracker() {
        if (!hReport) {
            return;
        }
        AcquireSRWLockExclusive(&g_reportsLock);
        if (TrackedReport* entry = FindTrackedReportLocked(hReport)) {
            entry->inSubmit = false;
        }
        ReleaseSRWLockExclusive(&g_reportsLock);
    }
};

HRESULT WINAPI WerReportSubmit_Hook(HANDLE hReportHandle,
                                    DWORD consent,
                                    DWORD dwFlags,
                                    DWORD* pSubmitResult) {
    wh_common::ActiveHookGuard hookGuard(g_hookDrain);
    const DWORD origFlags = dwFlags;
    if (!hookGuard.IsUnloading()) {
        if (g_settings.showForRestartApps.load(std::memory_order_relaxed)) {
            dwFlags &= ~kWerSubmitHonorRestart;
        }
        if (g_settings.showForExplorer.load(std::memory_order_relaxed)) {
            dwFlags &= ~kWerSubmitQueue;
        }
        if (g_settings.showForImmersiveBroker.load(std::memory_order_relaxed)) {
            dwFlags &= ~kWerSubmitProcessIsImmersiveBroker;
        }
        if (g_settings.showForImmersiveApps.load(std::memory_order_relaxed)) {
            dwFlags &= ~kWerSubmitProcessIsImmersive;
        }
        if (dwFlags != origFlags) {
            ModLog(L"WerReportSubmit flags 0x%08lX -> 0x%08lX",
                   static_cast<unsigned long>(origFlags),
                   static_cast<unsigned long>(dwFlags));
        }
    }

    ScopedSubmitTracker submitScope(
        hookGuard.IsUnloading() ? nullptr : hReportHandle, origFlags, dwFlags);
    return WerReportSubmit_Original(hReportHandle, consent, dwFlags, pSubmitResult);
}

HRESULT WINAPI WerUICreate_Hook(LPVOID pUnknown1,
                                DWORD consentFlag,
                                LPVOID pfnUiCallback,
                                LPVOID pUnknown2,
                                HANDLE hEvent1,
                                HANDLE hEvent2,
                                HANDLE hEvent3,
                                LPVOID pUnknown3) {
    wh_common::ActiveHookGuard hookGuard(g_hookDrain);
    if (!hookGuard.IsUnloading() &&
        g_settings.showDetailedDialog.load(std::memory_order_relaxed) &&
        consentFlag == kWerConsentHide) {
        ModLog(L"WerUICreate consentFlag %lu -> %lu (showing detailed crash dialog)",
               static_cast<unsigned long>(consentFlag),
               static_cast<unsigned long>(kWerConsentShow));
        consentFlag = kWerConsentShow;
    }

    const HRESULT hr = WerUICreate_Original(pUnknown1, consentFlag, pfnUiCallback,
                                            pUnknown2, hEvent1, hEvent2, hEvent3,
                                            pUnknown3);
    if (!hookGuard.IsUnloading() && SUCCEEDED(hr) && pUnknown1) {
        AcquireSRWLockExclusive(&g_reportsLock);
        if (TrackedReport* entry = FindTrackedReportLocked(pUnknown1)) {
            entry->hCancelEvent = hEvent3;
            entry->uiCreatedWithClassicDialog = (consentFlag == kWerConsentShow);
        }
        ReleaseSRWLockExclusive(&g_reportsLock);
    }
    return hr;
}

LSTATUS WINAPI RegQueryValueExW_Hook(HKEY hKey,
                                     LPCWSTR lpValueName,
                                     LPDWORD lpReserved,
                                     LPDWORD lpType,
                                     LPBYTE lpData,
                                     LPDWORD lpcbData) {
    wh_common::ActiveHookGuard hookGuard(g_hookDrain);
    if (!hookGuard.IsUnloading() &&
        g_settings.overrideDontShowUI.load(std::memory_order_relaxed) &&
        IsDontShowUiValueName(lpValueName)) {
        LSTATUS status = ERROR_SUCCESS;
        WriteZeroDwordResult(lpType, lpData, lpcbData, &status);
        return status;
    }

    return RegQueryValueExW_Original(hKey, lpValueName, lpReserved, lpType,
                                     lpData, lpcbData);
}

LSTATUS WINAPI RegGetValueW_Hook(HKEY hkey,
                                 LPCWSTR lpSubKey,
                                 LPCWSTR lpValue,
                                 DWORD dwFlags,
                                 LPDWORD pdwType,
                                 PVOID pvData,
                                 LPDWORD pcbData) {
    wh_common::ActiveHookGuard hookGuard(g_hookDrain);
    const DWORD rtMask = dwFlags & 0xFFFFu;
    const bool acceptsDword = (rtMask == 0) || ((rtMask & RRF_RT_REG_DWORD) != 0);
    if (!hookGuard.IsUnloading() &&
        acceptsDword &&
        g_settings.overrideDontShowUI.load(std::memory_order_relaxed) &&
        IsDontShowUiValueName(lpValue)) {
        LSTATUS status = ERROR_SUCCESS;
        WriteZeroDwordResult(pdwType, pvData, pcbData, &status);
        return status;
    }

    return RegGetValueW_Original(hkey, lpSubKey, lpValue, dwFlags, pdwType,
                                 pvData, pcbData);
}

void LogBandFallbackOnce(int band, DWORD err, DWORD exStyle, DWORD style,
                         HWND hWndParent) {
    if (!g_loggedBandDenied.exchange(true, std::memory_order_acq_rel)) {
        ModLog(L"CreateWindowInBand(ZBID=%d) failed (err=%lu, uiAccess=%d, "
               L"exStyle=0x%08lX, style=0x%08lX, parent=%p); falling back to default band.",
               band, static_cast<unsigned long>(err), g_hasUiAccess ? 1 : 0,
               static_cast<unsigned long>(exStyle),
               static_cast<unsigned long>(style),
               reinterpret_cast<void*>(hWndParent));
    }
}

DWORD AdjustExStyleForBand(DWORD dwExStyle, int targetBand) {
    // win32k requires WS_EX_TOPMOST for ZBID_UIACCESS (and other above-desktop bands);
    // calling CreateWindowInBand(..., ZBID_UIACCESS) without WS_EX_TOPMOST returns ERROR_INVALID_PARAMETER (87).
    if (targetBand >= kZbidUiAccess) {
        return dwExStyle | WS_EX_TOPMOST;
    }
    return dwExStyle;
}

bool ShouldSkipOwnedBandOverride(HWND hWndParent, int targetBand) {
    if (!hWndParent || hWndParent == HWND_MESSAGE ||
        hWndParent == GetDesktopWindow() || !g_GetWindowBand) {
        return false;
    }
    DWORD parentBand = 0;
    if (g_GetWindowBand(hWndParent, &parentBand) &&
        parentBand != 0 &&
        parentBand != static_cast<DWORD>(targetBand)) {
        return true;
    }
    return false;
}

struct ScopedDlgTemplateTopmost {
    DWORD* exStylePtr = nullptr;
    DWORD origExStyle = 0;

    ScopedDlgTemplateTopmost(LPCDLGTEMPLATEW tmpl, bool enable) {
        if (!enable || !tmpl) {
            return;
        }
        MEMORY_BASIC_INFORMATION mbi = {};
        if (!VirtualQuery(tmpl, &mbi, sizeof(mbi))) {
            return;
        }
        const DWORD prot = mbi.Protect & 0xFF;
        const bool writable = (prot == PAGE_READWRITE || prot == PAGE_WRITECOPY ||
                               prot == PAGE_EXECUTE_READWRITE ||
                               prot == PAGE_EXECUTE_WRITECOPY);
        if (!writable) {
            return;
        }
        auto* words = reinterpret_cast<WORD*>(const_cast<LPDLGTEMPLATEW>(tmpl));
        DWORD* target = nullptr;
        if (words[0] == 1 && words[1] == 0xFFFF) {
            // DLGTEMPLATEEX: dlgVer(0), signature(2), helpID(4), exStyle(8)
            target = reinterpret_cast<DWORD*>(reinterpret_cast<BYTE*>(words) + 8);
        } else {
            // DLGTEMPLATE: style(0), dwExtendedStyle(4)
            target = reinterpret_cast<DWORD*>(reinterpret_cast<BYTE*>(words) + 4);
        }
        origExStyle = *target;
        if ((origExStyle & WS_EX_TOPMOST) == 0) {
            *target = origExStyle | WS_EX_TOPMOST;
            exStylePtr = target;
        }
    }

    ~ScopedDlgTemplateTopmost() {
        if (exStylePtr) {
            *exStylePtr = origExStyle;
        }
    }
};

HWND WINAPI CreateWindowExW_Hook(DWORD dwExStyle,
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
                                 LPVOID lpParam) {
    wh_common::ActiveHookGuard hookGuard(g_hookDrain);
    const int targetBand = g_settings.dialogBand.load(std::memory_order_relaxed);
    const bool isTopLevel = (dwStyle & WS_CHILD) == 0 && hWndParent != HWND_MESSAGE;

    if (!hookGuard.IsUnloading() && !t_inCreateWindowHook &&
        targetBand != kBandNoOverride && isTopLevel &&
        !ShouldSkipOwnedBandOverride(hWndParent, targetBand) &&
        CreateWindowInBand_Original != nullptr) {
        ScopedBoolGuard reentrancy(t_inCreateWindowHook);
        const DWORD bandExStyle = AdjustExStyleForBand(dwExStyle, targetBand);
        HWND hwnd = CreateWindowInBand_Original(
            bandExStyle, lpClassName, lpWindowName, dwStyle, X, Y, nWidth,
            nHeight, hWndParent, hMenu, hInstance, lpParam,
            static_cast<DWORD>(targetBand));
        if (hwnd) {
            DWORD actualBand = 0;
            if (g_GetWindowBand && g_GetWindowBand(hwnd, &actualBand)) {
                ModLog(L"CreateWindowInBand succeeded: hwnd=%p requested=%d actual=%lu",
                       reinterpret_cast<void*>(hwnd), targetBand,
                       static_cast<unsigned long>(actualBand));
            }
            return hwnd;
        }
        LogBandFallbackOnce(targetBand, GetLastError(), bandExStyle, dwStyle, hWndParent);
    }

    return CreateWindowExW_Original(dwExStyle, lpClassName, lpWindowName,
                                    dwStyle, X, Y, nWidth, nHeight, hWndParent,
                                    hMenu, hInstance, lpParam);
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
    wh_common::ActiveHookGuard hookGuard(g_hookDrain);
    const int targetBand = g_settings.dialogBand.load(std::memory_order_relaxed);
    const bool isTopLevel = (dwStyle & WS_CHILD) == 0 && hWndParent != HWND_MESSAGE;

    if (!hookGuard.IsUnloading() && !t_inCreateWindowHook &&
        targetBand != kBandNoOverride && isTopLevel &&
        !ShouldSkipOwnedBandOverride(hWndParent, targetBand) &&
        static_cast<DWORD>(targetBand) != dwBand) {
        ScopedBoolGuard reentrancy(t_inCreateWindowHook);
        const DWORD bandExStyle = AdjustExStyleForBand(dwExStyle, targetBand);
        HWND hwnd = CreateWindowInBand_Original(
            bandExStyle, lpClassName, lpWindowName, dwStyle, X, Y, nWidth,
            nHeight, hWndParent, hMenu, hInstance, lpParam,
            static_cast<DWORD>(targetBand));
        if (hwnd) {
            return hwnd;
        }
        LogBandFallbackOnce(targetBand, GetLastError(), bandExStyle, dwStyle, hWndParent);
    }

    return CreateWindowInBand_Original(dwExStyle, lpClassName, lpWindowName,
                                       dwStyle, X, Y, nWidth, nHeight,
                                       hWndParent, hMenu, hInstance, lpParam,
                                       dwBand);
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
    wh_common::ActiveHookGuard hookGuard(g_hookDrain);
    const int targetBand = g_settings.dialogBand.load(std::memory_order_relaxed);
    const bool isTopLevel = (dwStyle & WS_CHILD) == 0 && hWndParent != HWND_MESSAGE;

    if (!hookGuard.IsUnloading() && !t_inCreateWindowHook &&
        targetBand != kBandNoOverride && isTopLevel &&
        !ShouldSkipOwnedBandOverride(hWndParent, targetBand) &&
        static_cast<DWORD>(targetBand) != dwBand) {
        ScopedBoolGuard reentrancy(t_inCreateWindowHook);
        const DWORD bandExStyle = AdjustExStyleForBand(dwExStyle, targetBand);
        HWND hwnd = CreateWindowInBandEx_Original(
            bandExStyle, lpClassName, lpWindowName, dwStyle, X, Y, nWidth,
            nHeight, hWndParent, hMenu, hInstance, lpParam,
            static_cast<DWORD>(targetBand), dwTypeFlags);
        if (hwnd) {
            return hwnd;
        }
        LogBandFallbackOnce(targetBand, GetLastError(), bandExStyle, dwStyle, hWndParent);
    }

    return CreateWindowInBandEx_Original(dwExStyle, lpClassName, lpWindowName,
                                         dwStyle, X, Y, nWidth, nHeight,
                                         hWndParent, hMenu, hInstance, lpParam,
                                         dwBand, dwTypeFlags);
}

struct ScopedBandOwnerWindow {
    HWND hwnd = nullptr;

    ScopedBandOwnerWindow(int targetBand, bool enable) {
        if (!enable || targetBand == kBandNoOverride ||
            !CreateWindowInBand_Original) {
            return;
        }
        ScopedBoolGuard reentrancy(t_inCreateWindowHook);
        const DWORD exStyle = AdjustExStyleForBand(
            WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, targetBand);
        hwnd = CreateWindowInBand_Original(
            exStyle, L"Static", L"", WS_POPUP, 0, 0, 0, 0,
            nullptr, nullptr, nullptr, nullptr,
            static_cast<DWORD>(targetBand));
        if (hwnd) {
            DWORD actualBand = 0;
            if (g_GetWindowBand && g_GetWindowBand(hwnd, &actualBand)) {
                ModLog(L"ScopedBandOwnerWindow created hwnd=%p requested=%d actual=%lu",
                       reinterpret_cast<void*>(hwnd), targetBand,
                       static_cast<unsigned long>(actualBand));
            }
        } else {
            LogBandFallbackOnce(targetBand, GetLastError(), exStyle, WS_POPUP, nullptr);
        }
    }

    ~ScopedBandOwnerWindow() {
        if (hwnd) {
            DestroyWindow(hwnd);
            hwnd = nullptr;
        }
    }
};

INT_PTR WINAPI DialogBoxIndirectParamW_Hook(HINSTANCE hInstance,
                                            LPCDLGTEMPLATEW hDialogTemplate,
                                            HWND hWndParent,
                                            DLGPROC lpDialogFunc,
                                            LPARAM dwInitParam) {
    wh_common::ActiveHookGuard hookGuard(g_hookDrain);
    const int targetBand = g_settings.dialogBand.load(std::memory_order_relaxed);
    const bool wantBand = !hookGuard.IsUnloading() &&
                          targetBand != kBandNoOverride;

    // user32!InternalCreateDialog calls NtUserCreateWindowEx directly with ZBID_DEFAULT,
    // bypassing CreateWindowExW. However, win32k automatically inherits the owner's ZBID
    // when an owned dialog is created, so passing a hidden same-thread owner created in
    // targetBand via CreateWindowInBand places unowned TaskDialogs directly in targetBand
    // while preserving real parent modality for nested sub-dialogs.
    const bool isUnowned = (!hWndParent || hWndParent == GetDesktopWindow());
    if (!hookGuard.IsUnloading() && isUnowned &&
        g_settings.closeCrashedAppAsync.load(std::memory_order_relaxed)) {
        TryReleaseArmedCrashReportAsync();
    }
    ScopedBandOwnerWindow bandOwner(targetBand, wantBand && isUnowned);
    if (bandOwner.hwnd) {
        hWndParent = bandOwner.hwnd;
    }
    const bool applyTopmost = wantBand && targetBand >= kZbidUiAccess &&
                              (isUnowned || !ShouldSkipOwnedBandOverride(hWndParent, targetBand));
    ScopedDlgTemplateTopmost topmostGuard(hDialogTemplate, applyTopmost);

    return DialogBoxIndirectParamW_Original(hInstance, hDialogTemplate,
                                            hWndParent, lpDialogFunc,
                                            dwInitParam);
}

SRWLOCK g_modelessOwnersLock = SRWLOCK_INIT;
struct ModelessBandOwnerEntry {
    HWND dialog = nullptr;
    HWND owner = nullptr;
};
std::vector<ModelessBandOwnerEntry> g_modelessBandOwners;

void ReapModelessBandOwners(bool destroyAll) {
    std::vector<HWND> toDestroy;
    AcquireSRWLockExclusive(&g_modelessOwnersLock);
    for (auto it = g_modelessBandOwners.begin(); it != g_modelessBandOwners.end();) {
        if (destroyAll || !IsWindow(it->dialog)) {
            if (it->owner && IsWindow(it->owner)) {
                toDestroy.push_back(it->owner);
            }
            it = g_modelessBandOwners.erase(it);
        } else {
            ++it;
        }
    }
    ReleaseSRWLockExclusive(&g_modelessOwnersLock);
    for (HWND owner : toDestroy) {
        PostMessageW(owner, WM_CLOSE, 0, 0);
    }
}

HWND WINAPI CreateDialogIndirectParamW_Hook(HINSTANCE hInstance,
                                            LPCDLGTEMPLATEW lpTemplate,
                                            HWND hWndParent,
                                            DLGPROC lpDialogFunc,
                                            LPARAM lParamInit) {
    wh_common::ActiveHookGuard hookGuard(g_hookDrain);
    const int targetBand = g_settings.dialogBand.load(std::memory_order_relaxed);
    const bool wantBand = !hookGuard.IsUnloading() &&
                          targetBand != kBandNoOverride;
    const bool isUnowned = (!hWndParent || hWndParent == GetDesktopWindow());

    ReapModelessBandOwners(false);

    HWND createdOwner = nullptr;
    if (wantBand && isUnowned && CreateWindowInBand_Original) {
        ScopedBoolGuard reentrancy(t_inCreateWindowHook);
        const DWORD exStyle = AdjustExStyleForBand(
            WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, targetBand);
        createdOwner = CreateWindowInBand_Original(
            exStyle, L"Static", L"", WS_POPUP, 0, 0, 0, 0,
            nullptr, nullptr, nullptr, nullptr,
            static_cast<DWORD>(targetBand));
        if (createdOwner) {
            hWndParent = createdOwner;
        } else {
            LogBandFallbackOnce(targetBand, GetLastError(), exStyle, WS_POPUP, nullptr);
        }
    }
    const bool applyTopmost = wantBand && targetBand >= kZbidUiAccess &&
                              (isUnowned || !ShouldSkipOwnedBandOverride(hWndParent, targetBand));
    ScopedDlgTemplateTopmost topmostGuard(lpTemplate, applyTopmost);

    HWND hwnd = CreateDialogIndirectParamW_Original(hInstance, lpTemplate,
                                                    hWndParent, lpDialogFunc,
                                                    lParamInit);
    if (createdOwner) {
        if (hwnd) {
            AcquireSRWLockExclusive(&g_modelessOwnersLock);
            g_modelessBandOwners.push_back({hwnd, createdOwner});
            ReleaseSRWLockExclusive(&g_modelessOwnersLock);
        } else {
            DestroyWindow(createdOwner);
        }
    }
    if (hwnd && wantBand && g_GetWindowBand) {
        DWORD actualBand = 0;
        if (g_GetWindowBand(hwnd, &actualBand)) {
            ModLog(L"CreateDialogIndirectParamW hwnd=%p actualBand=%lu",
                   reinterpret_cast<void*>(hwnd),
                   static_cast<unsigned long>(actualBand));
        }
    }
    return hwnd;
}

BOOL WINAPI SetWindowPos_Hook(HWND hWnd,
                              HWND hWndInsertAfter,
                              int X,
                              int Y,
                              int cx,
                              int cy,
                              UINT uFlags) {
    wh_common::ActiveHookGuard hookGuard(g_hookDrain);
    if (!hookGuard.IsUnloading() &&
        g_settings.disableAlwaysOnTop.load(std::memory_order_relaxed) &&
        hWndInsertAfter == HWND_TOPMOST) {
        uFlags |= SWP_NOZORDER;
    }

    const BOOL ok = SetWindowPos_Original(hWnd, hWndInsertAfter, X, Y, cx, cy, uFlags);
    if (ok && hWndInsertAfter == HWND_TOPMOST && g_GetWindowBand &&
        g_settings.dialogBand.load(std::memory_order_relaxed) != kBandNoOverride) {
        DWORD actualBand = 0;
        if (g_GetWindowBand(hWnd, &actualBand)) {
            ModLog(L"SetWindowPos(HWND_TOPMOST) hwnd=%p actualBand=%lu",
                   reinterpret_cast<void*>(hWnd),
                   static_cast<unsigned long>(actualBand));
        }
    }
    return ok;
}

}  // namespace

// ===========================================================================
// Windhawk Lifecycle
// ===========================================================================

BOOL Wh_ModInit() {
    g_hookDrain.Reset();
    g_loggedBandDenied.store(false, std::memory_order_relaxed);

    if (IsCurrentProcessSystem()) {
        ModLog(L"Skipping SYSTEM WerFault.exe instance.");
        return FALSE;
    }

    g_hasUiAccess = QueryProcessUiAccess();
    LoadSettings();

    // 1. wer.dll!WerReportCreate / WerReportCloseHandle / WerpSetCallBack / WerReportSubmit
    HMODULE hWer = GetModuleHandleW(L"wer.dll");
    if (!hWer) {
        hWer = LoadLibraryExW(L"wer.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        g_loadedWerModule = hWer;
    }
    bool hookedCreate = false;
    bool hookedClose = false;
    bool hookedSetCb = false;
    bool hookedSubmit = false;
    if (hWer) {
        if (void* pCreate = reinterpret_cast<void*>(GetProcAddress(hWer, "WerReportCreate"))) {
            hookedCreate = Wh_SetFunctionHook(
                               pCreate,
                               reinterpret_cast<void*>(WerReportCreate_Hook),
                               reinterpret_cast<void**>(&WerReportCreate_Original)) != FALSE;
        }
        if (void* pClose = reinterpret_cast<void*>(GetProcAddress(hWer, "WerReportCloseHandle"))) {
            hookedClose = Wh_SetFunctionHook(
                              pClose,
                              reinterpret_cast<void*>(WerReportCloseHandle_Hook),
                              reinterpret_cast<void**>(&WerReportCloseHandle_Original)) != FALSE;
        }
        if (void* pSetCb = reinterpret_cast<void*>(GetProcAddress(hWer, "WerpSetCallBack"))) {
            hookedSetCb = Wh_SetFunctionHook(
                              pSetCb,
                              reinterpret_cast<void*>(WerpSetCallBack_Hook),
                              reinterpret_cast<void**>(&WerpSetCallBack_Original)) != FALSE;
        }
        if (void* pSubmit = reinterpret_cast<void*>(GetProcAddress(hWer, "WerReportSubmit"))) {
            hookedSubmit = Wh_SetFunctionHook(
                               pSubmit,
                               reinterpret_cast<void*>(WerReportSubmit_Hook),
                               reinterpret_cast<void**>(&WerReportSubmit_Original)) != FALSE;
        }
    }

    // 2. werui.dll!WerUICreate (delay-loaded by wer.dll; preload so we can hook directly)
    HMODULE hWerUi = GetModuleHandleW(L"werui.dll");
    if (!hWerUi) {
        hWerUi = LoadLibraryExW(L"werui.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        g_loadedWerUiModule = hWerUi;
    }
    bool hookedUi = false;
    if (hWerUi) {
        if (void* pUiCreate = reinterpret_cast<void*>(GetProcAddress(hWerUi, "WerUICreate"))) {
            hookedUi = Wh_SetFunctionHook(
                           pUiCreate,
                           reinterpret_cast<void*>(WerUICreate_Hook),
                           reinterpret_cast<void**>(&WerUICreate_Original)) != FALSE;
        }
    }

    // 3. In-memory DontShowUI = 0 override (kernelbase.dll with advapi32 fallback)
    HMODULE hRegMod = GetModuleHandleW(L"kernelbase.dll");
    if (!hRegMod) {
        hRegMod = GetModuleHandleW(L"advapi32.dll");
    }
    bool hookedRegQuery = false;
    bool hookedRegGet = false;
    if (hRegMod) {
        if (void* pQuery = reinterpret_cast<void*>(GetProcAddress(hRegMod, "RegQueryValueExW"))) {
            hookedRegQuery = Wh_SetFunctionHook(
                                 pQuery,
                                 reinterpret_cast<void*>(RegQueryValueExW_Hook),
                                 reinterpret_cast<void**>(&RegQueryValueExW_Original)) != FALSE;
        }
        if (void* pGet = reinterpret_cast<void*>(GetProcAddress(hRegMod, "RegGetValueW"))) {
            hookedRegGet = Wh_SetFunctionHook(
                               pGet,
                               reinterpret_cast<void*>(RegGetValueW_Hook),
                               reinterpret_cast<void**>(&RegGetValueW_Original)) != FALSE;
        }
    }

    // 4. Configurable Z-order band (CreateWindowExW / CreateWindowInBand / Ex) & SetWindowPos
    HMODULE hUser32 = GetModuleHandleW(L"user32.dll");
    bool hookedCreateEx = false;
    bool hookedInBand = false;
    bool hookedInBandEx = false;
    bool hookedSetPos = false;
    if (hUser32) {
        g_GetWindowBand = reinterpret_cast<GetWindowBand_t>(
            GetProcAddress(hUser32, "GetWindowBand"));
        if (void* pInBand = reinterpret_cast<void*>(GetProcAddress(hUser32, "CreateWindowInBand"))) {
            hookedInBand = Wh_SetFunctionHook(
                               pInBand,
                               reinterpret_cast<void*>(CreateWindowInBand_Hook),
                               reinterpret_cast<void**>(&CreateWindowInBand_Original)) != FALSE;
        }
        if (void* pInBandEx = reinterpret_cast<void*>(GetProcAddress(hUser32, "CreateWindowInBandEx"))) {
            hookedInBandEx = Wh_SetFunctionHook(
                                 pInBandEx,
                                 reinterpret_cast<void*>(CreateWindowInBandEx_Hook),
                                 reinterpret_cast<void**>(&CreateWindowInBandEx_Original)) != FALSE;
        }
        if (void* pCreateEx = reinterpret_cast<void*>(GetProcAddress(hUser32, "CreateWindowExW"))) {
            hookedCreateEx = Wh_SetFunctionHook(
                                 pCreateEx,
                                 reinterpret_cast<void*>(CreateWindowExW_Hook),
                                 reinterpret_cast<void**>(&CreateWindowExW_Original)) != FALSE;
        }
        if (void* pSetPos = reinterpret_cast<void*>(GetProcAddress(hUser32, "SetWindowPos"))) {
            hookedSetPos = Wh_SetFunctionHook(
                               pSetPos,
                               reinterpret_cast<void*>(SetWindowPos_Hook),
                               reinterpret_cast<void**>(&SetWindowPos_Original)) != FALSE;
        }
    }

    bool hookedDlgBox = false;
    bool hookedCreateDlg = false;
    if (hUser32) {
        if (void* pDlgBox = reinterpret_cast<void*>(GetProcAddress(hUser32, "DialogBoxIndirectParamW"))) {
            hookedDlgBox = Wh_SetFunctionHook(
                               pDlgBox,
                               reinterpret_cast<void*>(DialogBoxIndirectParamW_Hook),
                               reinterpret_cast<void**>(&DialogBoxIndirectParamW_Original)) != FALSE;
        }
        if (void* pCreateDlg = reinterpret_cast<void*>(GetProcAddress(hUser32, "CreateDialogIndirectParamW"))) {
            hookedCreateDlg = Wh_SetFunctionHook(
                                  pCreateDlg,
                                  reinterpret_cast<void*>(CreateDialogIndirectParamW_Hook),
                                  reinterpret_cast<void**>(&CreateDialogIndirectParamW_Original)) != FALSE;
        }
    }

    ModLog(L"Old Error Reporting v0.2.0 initialized (uiAccess=%d, band=%d, asyncClose=%d, "
           L"wer=%d/%d/%d/%d, werui=%d, reg=%d/%d, win=%d/%d/%d, dlg=%d/%d, setPos=%d).",
           g_hasUiAccess ? 1 : 0,
           g_settings.dialogBand.load(std::memory_order_relaxed),
           g_settings.closeCrashedAppAsync.load(std::memory_order_relaxed) ? 1 : 0,
           hookedCreate ? 1 : 0, hookedClose ? 1 : 0,
           hookedSetCb ? 1 : 0, hookedSubmit ? 1 : 0,
           hookedUi ? 1 : 0,
           hookedRegQuery ? 1 : 0, hookedRegGet ? 1 : 0,
           hookedCreateEx ? 1 : 0, hookedInBand ? 1 : 0, hookedInBandEx ? 1 : 0,
           hookedDlgBox ? 1 : 0, hookedCreateDlg ? 1 : 0,
           hookedSetPos ? 1 : 0);

    const bool anyHooked = hookedCreate || hookedClose || hookedSetCb ||
                           hookedSubmit || hookedUi || hookedRegQuery || hookedRegGet ||
                           hookedCreateEx || hookedInBand || hookedInBandEx ||
                           hookedDlgBox || hookedCreateDlg || hookedSetPos;
    if (!anyHooked) {
        if (g_loadedWerUiModule) {
            FreeLibrary(g_loadedWerUiModule);
            g_loadedWerUiModule = nullptr;
        }
        if (g_loadedWerModule) {
            FreeLibrary(g_loadedWerModule);
            g_loadedWerModule = nullptr;
        }
        g_fileLogger.SetEnabled(false);
        g_fileLogger.ClearPath();
        return FALSE;
    }

    return TRUE;
}

void Wh_ModSettingsChanged() {
    g_loggedBandDenied.store(false, std::memory_order_relaxed);
    LoadSettings();
    ModLog(L"Old Error Reporting settings reloaded (band=%d, asyncClose=%d).",
           g_settings.dialogBand.load(std::memory_order_relaxed),
           g_settings.closeCrashedAppAsync.load(std::memory_order_relaxed) ? 1 : 0);
}

void Wh_ModBeforeUninit() {
    g_hookDrain.BeginUnloading();
    g_hookDrain.DrainAndPin(
        L"Wh_ModBeforeUninit",
        2000,
        reinterpret_cast<const void*>(&Wh_ModBeforeUninit));
}

void Wh_ModUninit() {
    g_hookDrain.BeginUnloading();
    ReapModelessBandOwners(true);
    const bool drained = g_hookDrain.DrainAndPin(
        L"Wh_ModUninit",
        2000,
        reinterpret_cast<const void*>(&Wh_ModUninit));
    AcquireSRWLockExclusive(&g_reportsLock);
    g_trackedReports.clear();
    ReleaseSRWLockExclusive(&g_reportsLock);
    if (drained && !g_hookDrain.IsModulePinned()) {
        if (g_loadedWerUiModule) {
            FreeLibrary(g_loadedWerUiModule);
            g_loadedWerUiModule = nullptr;
        }
        if (g_loadedWerModule) {
            FreeLibrary(g_loadedWerModule);
            g_loadedWerModule = nullptr;
        }
    }
    g_fileLogger.SetEnabled(false);
    g_fileLogger.ClearPath();
}
