// ==WindhawkMod==
// @id              always-uiaccess
// @name            Always UIAccess
// @description     Launches or patches allowlisted child processes as UIAccess via Windhawk's inclusion list
// @version         2.4.5
// @author          Antonomasia
// @github          https://github.com/Antonomasia3rd
// @include         windhawk.exe
// @compilerOptions -ladvapi32 -luser32
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
Simplified model:

1. Windhawk's built-in process inclusion list selects hook hosts.
   Add processes that should have a CreateProcessW hook installed, for example:

     explorer.exe
     CharmBar.exe

   Keep the built-in windhawk.exe include. The service copy is still needed so
   the mod can set TokenUIAccess with SeTcbPrivilege.

2. This mod's own "UIAccess target include list" selects programs that should
   run as UIAccess.

   The list supports Windhawk-style executable name/path patterns:

     D:\Program Files\Charms Bar\CharmBar.exe
     C:\Windows\System32\winver.exe
     YouTube Music.exe
     C:\Tools\*.exe

   Use semicolons if the settings textbox does not allow line breaks.

Runtime flow:

- Settings reloads atomically publish one immutable generation. A launch or
  broker request already in progress finishes with the generation it started
  with; later operations use the new settings.

- If a hook host creates an allowlisted non-debug child, the CreateProcessW hook
  asks the Windhawk service to create the child directly as UIAccess. There is no
  normal child PID that gets killed/relaunched.

- If a hook host creates an allowlisted debug child, the hook lets the original
  CreateProcessW call succeed, then patches the new child token immediately
  before returning to the parent. This preserves debugger/debuggee relationships
  such as CharmBar.exe's parent/child design.

- If an allowlisted target itself is injected by Windhawk and starts without
  UIAccess, the legacy self-relaunch path is still available as a fallback.

No osk.exe token source is used.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- targetPathAllowlist: |
  $name: UIAccess target include list
  $description: Executable names or full paths to run as UIAccess. Supports Windhawk-style * and ? wildcards, full paths, base names, environment variables such as %ProgramFiles%, comments starting with #, and semicolon-separated entries.
- patchDebugChildrenEarly: true
  $name: Patch debug child processes early
  $description: When a hook host creates an allowlisted child with DEBUG_PROCESS or DEBUG_ONLY_THIS_PROCESS, patch the child token immediately after CreateProcessW returns. Recommended for CharmBar.exe.
- patchSelfInPlace: true
  $name: Patch injected targets in-place (no relaunch)
  $description: When an allowlisted target (such as WerFault.exe) is injected directly by Windhawk without UIAccess, try patching its token in-place via the Windhawk service before falling back to relaunch. Preserves inherited handles.
- promoteInPlaceWindowsToUiAccessBand: true
  $name: Promote in-place patched windows to ZBID_UIACCESS
  $description: For targets whose token was patched in-place after startup (where win32k does not auto-promote ZBID_DEFAULT), redirect top-level windows and dialogs into ZBID_UIACCESS via CreateWindowInBand + band-owner inheritance. Forces WS_EX_TOPMOST on those windows; does not affect broker-launched apps.
- skipChromiumElectronSubprocessTargets: true
  $name: Skip Chromium/Electron subprocess targets
  $description: Do not intercept allowlisted child launches whose command line contains Chromium/Electron helper switches such as --type= or --mojo-platform-channel-handle=. Recommended for Electron apps such as YouTube Music; only the main/browser process is made UIAccess.
- autoAlwaysOnTop: false
  $name: Automatically always on top
  $description: Calls SetWindowPos(HWND_TOPMOST) on top-level windows owned by a UIAccess process. Usually unnecessary when windows naturally land in ZBID_UIACCESS.
- autoAlwaysOnTopVisibleOnly: true
  $name: Only visible top-level windows
  $description: Avoids forcing helper/IME/hidden message windows to topmost.
- autoAlwaysOnTopDurationMs: 15000
  $name: Auto-topmost scan duration, ms
  $description: How long after process start to scan for newly-created top-level windows. Use 0 to keep scanning until the process exits.
- autoAlwaysOnTopIntervalMs: 250
  $name: Auto-topmost scan interval, ms
  $description: How often to scan for windows while the auto-topmost worker is active.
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

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX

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

#include <sddl.h>
#include <tlhelp32.h>
#include <algorithm>
#include <atomic>
#include <cstddef>
#include <memory>
#include <string>
#include <vector>
#include <cwctype>

#define TOKEN_UI_ACCESS_CLASS ((TOKEN_INFORMATION_CLASS)26)

static constexpr const wchar_t* kPipeName =
    L"\\\\.\\pipe\\WindhawkAlwaysUIAccess";
static constexpr const wchar_t* kRelaunchMarkerName =
    L"WH_ALWAYS_UIACCESS_RELAUNCHED";
static constexpr const wchar_t* kRelaunchMarkerEntry =
    L"WH_ALWAYS_UIACCESS_RELAUNCHED=1";
static constexpr DWORD kPipeTimeoutMs = 5000;
static constexpr size_t kPathChars = 32768;
static constexpr size_t kCommandLineChars = 32768;
static constexpr size_t kEnvironmentChars = 32768;
static constexpr DWORD kRequestFlagPatchCurrentProcessToken = 0x00000001;
static constexpr DWORD kRequestFlagPatchTargetProcessToken = 0x00000002;
static constexpr DWORD kRequestFlagCreateTargetProcess = 0x00000004;
static constexpr DWORD kAllowedProxiedCreationFlags =
    CREATE_SUSPENDED | CREATE_NEW_CONSOLE | CREATE_NEW_PROCESS_GROUP |
    CREATE_NO_WINDOW | DETACHED_PROCESS | CREATE_SEPARATE_WOW_VDM |
    CREATE_BREAKAWAY_FROM_JOB | CREATE_DEFAULT_ERROR_MODE |
    IDLE_PRIORITY_CLASS | BELOW_NORMAL_PRIORITY_CLASS |
    NORMAL_PRIORITY_CLASS | ABOVE_NORMAL_PRIORITY_CLASS |
    HIGH_PRIORITY_CLASS;
static constexpr DWORD kPriorityClassFlags =
    IDLE_PRIORITY_CLASS | BELOW_NORMAL_PRIORITY_CLASS |
    NORMAL_PRIORITY_CLASS | ABOVE_NORMAL_PRIORITY_CLASS |
    HIGH_PRIORITY_CLASS | REALTIME_PRIORITY_CLASS;

using NtSetInformationToken_t = NTSTATUS(NTAPI*)(
    HANDLE TokenHandle,
    TOKEN_INFORMATION_CLASS TokenInformationClass,
    PVOID TokenInformation,
    ULONG TokenInformationLength);

using GetNamedPipeClientProcessId_t = BOOL(WINAPI*)(HANDLE, PULONG);
using Wow64DisableWow64FsRedirection_t = BOOL(WINAPI*)(PVOID*);
using Wow64RevertWow64FsRedirection_t = BOOL(WINAPI*)(PVOID);
using CreateProcessW_t = BOOL(WINAPI*)(
    LPCWSTR lpApplicationName,
    LPWSTR lpCommandLine,
    LPSECURITY_ATTRIBUTES lpProcessAttributes,
    LPSECURITY_ATTRIBUTES lpThreadAttributes,
    BOOL bInheritHandles,
    DWORD dwCreationFlags,
    LPVOID lpEnvironment,
    LPCWSTR lpCurrentDirectory,
    LPSTARTUPINFOW lpStartupInfo,
    LPPROCESS_INFORMATION lpProcessInformation);

static NtSetInformationToken_t g_NtSetInformationToken = nullptr;
static GetNamedPipeClientProcessId_t g_GetNamedPipeClientProcessId = nullptr;
static Wow64DisableWow64FsRedirection_t g_Wow64DisableWow64FsRedirection = nullptr;
static Wow64RevertWow64FsRedirection_t g_Wow64RevertWow64FsRedirection = nullptr;
static CreateProcessW_t g_CreateProcessW_Original = nullptr;
static wh_common::HookDrainState g_hookDrain;

struct ActiveCreateProcessGuard : wh_common::ActiveHookGuard {
    ActiveCreateProcessGuard() noexcept : wh_common::ActiveHookGuard(g_hookDrain) {}
};
static HANDLE g_stopEvent = nullptr;
static HANDLE g_pipeThread = nullptr;
static HANDLE g_autoTopmostStopEvent = nullptr;
static HANDLE g_autoTopmostThread = nullptr;
static bool g_createProcessHookInstalled = false;

// Settings are read from the CreateProcess hook and worker threads while
// Windhawk can reload them on another thread. Publish one immutable generation
// atomically: readers take a cheap shared_ptr snapshot and keep its strings and
// vector alive until the complete operation finishes.
struct Settings {
    bool patchDebugChildrenEarly = true;
    bool patchSelfInPlace = true;
    bool promoteInPlaceWindowsToUiAccessBand = true;
    bool autoAlwaysOnTop = false;
    bool autoAlwaysOnTopVisibleOnly = true;
    bool skipChromiumElectronSubprocessTargets = true;
    std::vector<std::wstring> uiAccessTargetPatterns;
    DWORD autoAlwaysOnTopDurationMs = 15000;
    DWORD autoAlwaysOnTopIntervalMs = 250;
};

using SettingsSnapshot = std::shared_ptr<const Settings>;

static SRWLOCK g_settingsLock = SRWLOCK_INIT;
static SettingsSnapshot g_settings = std::make_shared<const Settings>();

#pragma pack(push, 1)
struct UIAccessRequest {
    DWORD size;
    DWORD flags;
    DWORD targetPid;
    WCHAR exe[kPathChars];
    WCHAR currentDirectory[kPathChars];
    DWORD creationFlags;
    DWORD errorMode;
    DWORD startupFlags;
    WORD startupShowWindow;
    WCHAR commandLine[kCommandLineChars];
    DWORD environmentChars;
    WCHAR environment[kEnvironmentChars];
};

// Keep this structure pointer-size independent. The Windhawk service is often
// 64-bit while a target such as CharmBar.exe can be 32-bit. Using ULONG_PTR
// here changes sizeof(UIAccessResponse) across bitness and breaks the legacy
// client ReadFile(path) with message pipes.
struct UIAccessResponse {
    DWORD size;
    BOOL success;
    DWORD pid;
    DWORD tid;
    DWORD win32Error;
    NTSTATUS ntStatus;
    ULONGLONG processHandle;
    ULONGLONG threadHandle;
    WCHAR message[512];
};
#pragma pack(pop)

static_assert(sizeof(UIAccessResponse) == 1064,
              "UIAccessResponse must remain identical between 32-bit and 64-bit builds.");
static_assert(sizeof(UIAccessRequest) == 262174,
              "UIAccessRequest must remain identical between 32-bit and 64-bit builds.");

static bool CurrentProcessHasUIAccess();


static bool IsSlash(WCHAR ch) {
    return ch == L'\\' || ch == L'/';
}

static bool IsAbsolutePath(PCWSTR path) {
    if (!path || !*path) {
        return false;
    }

    if (IsSlash(path[0]) && IsSlash(path[1])) {
        return true;
    }

    return ((path[0] >= L'A' && path[0] <= L'Z') ||
            (path[0] >= L'a' && path[0] <= L'z')) &&
           path[1] == L':' && IsSlash(path[2]);
}

static void TrimStringInPlace(std::wstring* value) {
    size_t first = 0;
    while (first < value->size()) {
        WCHAR ch = (*value)[first];
        if (ch != L' ' && ch != L'\t' && ch != L'\r' && ch != L'\n') {
            break;
        }
        ++first;
    }

    size_t last = value->size();
    while (last > first) {
        WCHAR ch = (*value)[last - 1];
        if (ch != L' ' && ch != L'\t' && ch != L'\r' && ch != L'\n') {
            break;
        }
        --last;
    }

    *value = value->substr(first, last - first);

    if (value->size() >= 2 && value->front() == L'"' && value->back() == L'"') {
        *value = value->substr(1, value->size() - 2);
        TrimStringInPlace(value);
    }
}

static std::wstring ExpandEnvironmentStringsToString(PCWSTR value) {
    if (!value) {
        return std::wstring();
    }

    DWORD needed = ExpandEnvironmentStringsW(value, nullptr, 0);
    if (!needed) {
        return value;
    }

    std::wstring expanded(needed, L'\0');
    DWORD copied = ExpandEnvironmentStringsW(value, expanded.data(), needed);
    if (!copied || copied > needed) {
        return value;
    }

    if (!expanded.empty() && expanded.back() == L'\0') {
        expanded.pop_back();
    }
    return expanded;
}

static std::wstring FullPathToString(PCWSTR value) {
    if (!value || !*value) {
        return std::wstring();
    }

    DWORD needed = GetFullPathNameW(value, 0, nullptr, nullptr);
    if (!needed || needed > kPathChars) {
        return value;
    }

    std::vector<WCHAR> fullPath(needed);
    DWORD copied =
        GetFullPathNameW(value, needed, fullPath.data(), nullptr);
    if (copied && copied < needed) {
        return std::wstring(fullPath.data(), copied);
    }

    return value;
}

static std::wstring NormalizeTargetPathForMatch(std::wstring path) {
    TrimStringInPlace(&path);
    if (path.empty()) {
        return std::wstring();
    }

    path = ExpandEnvironmentStringsToString(path.c_str());
    TrimStringInPlace(&path);

    if (IsAbsolutePath(path.c_str()) || wcschr(path.c_str(), L'\\') ||
        wcschr(path.c_str(), L'/')) {
        return FullPathToString(path.c_str());
    }

    return path;
}

static bool PatternHasPathPart(PCWSTR pattern) {
    if (!pattern) {
        return false;
    }

    return IsAbsolutePath(pattern) || wcschr(pattern, L'\\') ||
           wcschr(pattern, L'/') || (pattern[0] && pattern[1] == L':');
}

static bool WildcardMatchInsensitive(PCWSTR pattern, PCWSTR text) {
    if (!pattern || !text) {
        return false;
    }

    PCWSTR star = nullptr;
    PCWSTR retryText = nullptr;

    while (*text) {
        if (*pattern == L'*') {
            star = pattern++;
            retryText = text;
            continue;
        }

        if (*pattern == L'?' ||
            towlower(static_cast<wint_t>(*pattern)) ==
                towlower(static_cast<wint_t>(*text))) {
            ++pattern;
            ++text;
            continue;
        }

        if (star) {
            pattern = star + 1;
            text = ++retryText;
            continue;
        }

        return false;
    }

    while (*pattern == L'*') {
        ++pattern;
    }

    return *pattern == L'\0';
}

static PCWSTR PathBaseName(PCWSTR path) {
    if (!path) {
        return L"";
    }

    PCWSTR base = wcsrchr(path, L'\\');
    PCWSTR baseForwardSlash = wcsrchr(path, L'/');
    if (baseForwardSlash && (!base || baseForwardSlash > base)) {
        base = baseForwardSlash;
    }

    return base ? base + 1 : path;
}

static void LoadTargetPathAllowlistSetting(Settings* settings) {
    PCWSTR rawAllowlist = Wh_GetStringSetting(L"targetPathAllowlist");
    if (!rawAllowlist) {
        return;
    }

    std::wstring text = rawAllowlist;
    Wh_FreeStringSetting(rawAllowlist);

    for (WCHAR& ch : text) {
        if (ch == L';') {
            ch = L'\n';
        }
    }

    size_t position = 0;
    while (position <= text.size()) {
        size_t next = text.find(L'\n', position);
        std::wstring line = text.substr(position,
                                        next == std::wstring::npos
                                            ? std::wstring::npos
                                            : next - position);
        position = next == std::wstring::npos ? text.size() + 1 : next + 1;

        TrimStringInPlace(&line);
        if (line.empty() || line[0] == L'#') {
            continue;
        }

        std::wstring normalized = NormalizeTargetPathForMatch(line);
        if (!normalized.empty()) {
            settings->uiAccessTargetPatterns.push_back(normalized);
        }
    }
}

static bool ResolveCanonicalExecutablePath(PCWSTR path, std::wstring* canonicalOut) {
    if (!path || !*path || !canonicalOut) {
        return false;
    }

    HANDLE file = CreateFileW(
        path,
        0,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }

    std::vector<WCHAR> buffer(MAX_PATH);
    std::wstring resolved;
    for (;;) {
        DWORD needed = GetFinalPathNameByHandleW(
            file,
            buffer.data(),
            static_cast<DWORD>(buffer.size()),
            FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
        if (needed == 0) {
            CloseHandle(file);
            return false;
        }
        if (needed < buffer.size()) {
            resolved.assign(buffer.data(), needed);
            break;
        }
        if (needed > 32768) {
            CloseHandle(file);
            return false;
        }
        buffer.resize(needed);
    }
    CloseHandle(file);

    if (resolved.size() >= 7 &&
        wcsncmp(resolved.c_str(), L"\\\\?\\", 4) == 0 &&
        iswalpha(resolved[4]) &&
        resolved[5] == L':' &&
        (resolved[6] == L'\\' || resolved[6] == L'/')) {
        resolved.erase(0, 4);
    }

    std::wstring normalized = NormalizeTargetPathForMatch(resolved);
    if (normalized.empty()) {
        return false;
    }
    *canonicalOut = std::move(normalized);
    return true;
}

static bool IsPathInTargetAllowlist(PCWSTR path,
                                    const Settings& settings,
                                    bool allowBareBasename = true) {
    if (settings.uiAccessTargetPatterns.empty()) {
        return false;
    }

    std::wstring normalizedPath = NormalizeTargetPathForMatch(path ? path : L"");
    if (normalizedPath.empty()) {
        return false;
    }

    PCWSTR baseName = PathBaseName(normalizedPath.c_str());

    for (const std::wstring& pattern : settings.uiAccessTargetPatterns) {
        if (PatternHasPathPart(pattern.c_str())) {
            if (WildcardMatchInsensitive(pattern.c_str(), normalizedPath.c_str())) {
                return true;
            }
        } else if (allowBareBasename) {
            if (WildcardMatchInsensitive(pattern.c_str(), baseName)) {
                return true;
            }
        }
    }

    return false;
}


static bool IsNativeSystem32Path(PCWSTR path) {
    if (!path || !*path) {
        return false;
    }

    std::vector<WCHAR> windowsDirectoryBuffer(256);
    std::wstring windowsDirectory;
    for (;;) {
        UINT windowsDirectoryLength = GetWindowsDirectoryW(
            windowsDirectoryBuffer.data(),
            static_cast<UINT>(windowsDirectoryBuffer.size()));
        if (!windowsDirectoryLength) {
            return false;
        }
        if (windowsDirectoryLength < windowsDirectoryBuffer.size()) {
            windowsDirectory.assign(
                windowsDirectoryBuffer.data(),
                windowsDirectoryLength);
            break;
        }
        if (windowsDirectoryLength > 32768) {
            return false;
        }
        windowsDirectoryBuffer.resize(windowsDirectoryLength);
    }

    std::wstring normalizedPath = FullPathToString(path);
    std::wstring system32Prefix = FullPathToString(windowsDirectory.c_str());
    TrimStringInPlace(&normalizedPath);
    TrimStringInPlace(&system32Prefix);

    if (normalizedPath.empty() || system32Prefix.empty()) {
        return false;
    }

    while (!system32Prefix.empty() && IsSlash(system32Prefix.back())) {
        system32Prefix.pop_back();
    }

    system32Prefix += L"\\System32\\";

    return normalizedPath.size() > system32Prefix.size() &&
           _wcsnicmp(normalizedPath.c_str(),
                     system32Prefix.c_str(),
                     system32Prefix.size()) == 0;
}

class ScopedWow64FsRedirectionDisable {
public:
    explicit ScopedWow64FsRedirectionDisable(bool enabled) {
        if (enabled && g_Wow64DisableWow64FsRedirection &&
            g_Wow64RevertWow64FsRedirection) {
            disabled_ = !!g_Wow64DisableWow64FsRedirection(&oldValue_);
        }
    }

    ~ScopedWow64FsRedirectionDisable() {
        if (disabled_) {
            g_Wow64RevertWow64FsRedirection(oldValue_);
        }
    }

    ScopedWow64FsRedirectionDisable(const ScopedWow64FsRedirectionDisable&) = delete;
    ScopedWow64FsRedirectionDisable& operator=(const ScopedWow64FsRedirectionDisable&) = delete;

    bool disabled() const {
        return disabled_;
    }

private:
    PVOID oldValue_ = nullptr;
    bool disabled_ = false;
};


static DWORD ClampDword(DWORD value, DWORD minimum, DWORD maximum) {
    if (value < minimum) {
        return minimum;
    }

    if (value > maximum) {
        return maximum;
    }

    return value;
}

static SettingsSnapshot GetSettingsSnapshot() {
    AcquireSRWLockShared(&g_settingsLock);
    SettingsSnapshot snapshot = g_settings;
    ReleaseSRWLockShared(&g_settingsLock);
    return snapshot;
}

static SettingsSnapshot LoadSettings() {
    auto settings = std::make_shared<Settings>();
    LoadTargetPathAllowlistSetting(settings.get());

    settings->patchDebugChildrenEarly =
        Wh_GetIntSetting(L"patchDebugChildrenEarly") != 0;
    settings->patchSelfInPlace =
        Wh_GetIntSetting(L"patchSelfInPlace") != 0;
    settings->promoteInPlaceWindowsToUiAccessBand =
        Wh_GetIntSetting(L"promoteInPlaceWindowsToUiAccessBand") != 0;
    settings->autoAlwaysOnTop =
        Wh_GetIntSetting(L"autoAlwaysOnTop") != 0;
    settings->autoAlwaysOnTopVisibleOnly =
        Wh_GetIntSetting(L"autoAlwaysOnTopVisibleOnly") != 0;
    settings->skipChromiumElectronSubprocessTargets =
        Wh_GetIntSetting(L"skipChromiumElectronSubprocessTargets") != 0;

    settings->autoAlwaysOnTopDurationMs = static_cast<DWORD>(
        Wh_GetIntSetting(L"autoAlwaysOnTopDurationMs"));
    if (settings->autoAlwaysOnTopDurationMs != 0) {
        settings->autoAlwaysOnTopDurationMs = ClampDword(
            settings->autoAlwaysOnTopDurationMs,
            500,
            120000);
    }

    settings->autoAlwaysOnTopIntervalMs = ClampDword(
        static_cast<DWORD>(Wh_GetIntSetting(L"autoAlwaysOnTopIntervalMs")),
        50,
        5000);

    SettingsSnapshot snapshot = settings;
    AcquireSRWLockExclusive(&g_settingsLock);
    g_settings = snapshot;
    ReleaseSRWLockExclusive(&g_settingsLock);
    return snapshot;
}

static BOOL CALLBACK AutoTopmostEnumWindowsProc(HWND hwnd, LPARAM context) {
    const auto* settings = reinterpret_cast<const Settings*>(context);
    DWORD windowPid = 0;
    GetWindowThreadProcessId(hwnd, &windowPid);
    if (windowPid != GetCurrentProcessId()) {
        return TRUE;
    }

    LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_STYLE);
    if (style & WS_CHILD) {
        return TRUE;
    }

    if (settings->autoAlwaysOnTopVisibleOnly && !IsWindowVisible(hwnd)) {
        return TRUE;
    }

    SetWindowPos(hwnd,
                 HWND_TOPMOST,
                 0,
                 0,
                 0,
                 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE |
                     SWP_NOOWNERZORDER | SWP_NOSENDCHANGING);
    return TRUE;
}

static void ApplyAutoAlwaysOnTop(const Settings& settings) {
    EnumWindows(AutoTopmostEnumWindowsProc,
                reinterpret_cast<LPARAM>(&settings));
}

struct AutoTopmostThreadContext {
    SettingsSnapshot settings;
    HANDLE stopEvent = nullptr;
};

static DWORD WINAPI AutoTopmostThreadProc(LPVOID parameter) {
    std::unique_ptr<AutoTopmostThreadContext> context(
        static_cast<AutoTopmostThreadContext*>(parameter));
    const Settings& settings = *context->settings;

    ModLog(L"[Always UIAccess] Auto always-on-top worker started. duration=%u interval=%u visibleOnly=%d",
           settings.autoAlwaysOnTopDurationMs,
           settings.autoAlwaysOnTopIntervalMs,
           settings.autoAlwaysOnTopVisibleOnly ? 1 : 0);

    const DWORD started = GetTickCount();

    for (;;) {
        ApplyAutoAlwaysOnTop(settings);

        if (settings.autoAlwaysOnTopDurationMs != 0 &&
            GetTickCount() - started >= settings.autoAlwaysOnTopDurationMs) {
            break;
        }

        if (WaitForSingleObject(context->stopEvent,
                                settings.autoAlwaysOnTopIntervalMs) ==
            WAIT_OBJECT_0) {
            break;
        }
    }

    ModLog(L"[Always UIAccess] Auto always-on-top worker stopped.");
    return 0;
}

static bool StartAutoTopmostThreadIfNeeded(
    const SettingsSnapshot& settings) {
    if (!settings->autoAlwaysOnTop || g_autoTopmostThread) {
        return g_autoTopmostThread != nullptr;
    }

    bool createdStopEvent = false;
    if (g_autoTopmostStopEvent) {
        ResetEvent(g_autoTopmostStopEvent);
    } else {
        g_autoTopmostStopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (!g_autoTopmostStopEvent) {
            ModLog(L"[Always UIAccess] CreateEventW(auto-topmost stop) failed: %u",
                   GetLastError());
            return false;
        }
        createdStopEvent = true;
    }

    auto context = std::make_unique<AutoTopmostThreadContext>();
    context->settings = settings;
    context->stopEvent = g_autoTopmostStopEvent;

    g_autoTopmostThread = CreateThread(nullptr,
                                       0,
                                       AutoTopmostThreadProc,
                                       context.get(),
                                       0,
                                       nullptr);
    if (!g_autoTopmostThread) {
        ModLog(L"[Always UIAccess] CreateThread(auto-topmost) failed: %u",
               GetLastError());
        if (createdStopEvent) {
            CloseHandle(g_autoTopmostStopEvent);
            g_autoTopmostStopEvent = nullptr;
        } else {
            SetEvent(g_autoTopmostStopEvent);
        }
        return false;
    }

    context.release();
    return true;
}

static void StopAutoTopmostThread() {
    if (g_autoTopmostStopEvent) {
        SetEvent(g_autoTopmostStopEvent);
    }

    bool timedOut = false;
    if (g_autoTopmostThread) {
        if (!g_hookDrain.WaitWorkerOrPin(
                g_autoTopmostThread, 5000, L"[Always UIAccess] auto-topmost thread",
                reinterpret_cast<const void*>(&StopAutoTopmostThread))) {
            timedOut = true;
        }
        CloseHandle(g_autoTopmostThread);
        g_autoTopmostThread = nullptr;
    }

    if (g_autoTopmostStopEvent && !timedOut) {
        CloseHandle(g_autoTopmostStopEvent);
        g_autoTopmostStopEvent = nullptr;
    }
}

static bool KeepModLoadedForAutoTopmostIfEnabled(
    const SettingsSnapshot& settings) {
    if (!settings->autoAlwaysOnTop) {
        return false;
    }

    if (!CurrentProcessHasUIAccess()) {
        ModLog(L"[Always UIAccess] Auto always-on-top requested, but process does not have UIAccess.");
        return false;
    }

    StartAutoTopmostThreadIfNeeded(settings);
    return g_autoTopmostThread != nullptr;
}

static void SetResponseError(UIAccessResponse* response,
                             const wchar_t* message,
                             DWORD win32Error = 0,
                             NTSTATUS ntStatus = 0) {
    response->size = sizeof(*response);
    response->success = FALSE;
    response->win32Error = win32Error;
    response->ntStatus = ntStatus;
    wcsncpy_s(response->message, message, _TRUNCATE);
}

static bool IsWindhawkProcess() {
    std::wstring path;
    std::vector<WCHAR> buffer(512);
    for (;;) {
        DWORD copied = GetModuleFileNameW(
            nullptr,
            buffer.data(),
            static_cast<DWORD>(buffer.size()));
        if (!copied) {
            return false;
        }
        if (copied < buffer.size()) {
            path.assign(buffer.data(), copied);
            break;
        }
        if (buffer.size() >= kPathChars) {
            SetLastError(ERROR_BUFFER_OVERFLOW);
            return false;
        }
        buffer.resize((std::min)(buffer.size() * 2, kPathChars));
    }

    const WCHAR* base = wcsrchr(path.c_str(), L'\\');
    if (!base) {
        return false;
    }
    return _wcsicmp(base + 1, L"windhawk.exe") == 0;
}

static bool IsWindhawkServiceProcess() {
    if (!IsWindhawkProcess()) {
        return false;
    }

    const WCHAR* cmd = GetCommandLineW();
    const WCHAR* serviceArg = wcsstr(cmd, L" -service");
    if (!serviceArg) {
        return false;
    }

    WCHAR next = serviceArg[9];
    return (next == L'\0' || next == L' ') && !wcsstr(cmd, L"-tray-only");
}

static bool EnablePrivilege(PCWSTR privilegeName) {
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(),
                          TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY,
                          &token)) {
        return false;
    }

    TOKEN_PRIVILEGES privileges{};
    privileges.PrivilegeCount = 1;
    privileges.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;

    bool ok = false;
    if (LookupPrivilegeValueW(nullptr,
                              privilegeName,
                              &privileges.Privileges[0].Luid)) {
        ok = AdjustTokenPrivileges(token,
                                   FALSE,
                                   &privileges,
                                   sizeof(privileges),
                                   nullptr,
                                   nullptr) &&
             GetLastError() == ERROR_SUCCESS;
    }

    CloseHandle(token);
    return ok;
}

static bool TokenHasUIAccess(HANDLE token) {
    DWORD uiAccess = 0;
    DWORD returned = 0;
    return !!GetTokenInformation(token,
                                 TOKEN_UI_ACCESS_CLASS,
                                 &uiAccess,
                                 sizeof(uiAccess),
                                 &returned) &&
           uiAccess != 0;
}

static bool CurrentProcessHasUIAccess() {
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) {
        return false;
    }

    bool result = TokenHasUIAccess(token);
    CloseHandle(token);
    return result;
}

static bool QueryCurrentProcessPath(std::wstring* path) {
    path->clear();
    std::vector<WCHAR> buffer(512);
    for (;;) {
        DWORD copied = GetModuleFileNameW(
            nullptr,
            buffer.data(),
            static_cast<DWORD>(buffer.size()));
        if (!copied) {
            return false;
        }
        if (copied < buffer.size()) {
            path->assign(buffer.data(), copied);
            return true;
        }
        if (buffer.size() >= kPathChars) {
            SetLastError(ERROR_BUFFER_OVERFLOW);
            return false;
        }
        buffer.resize((std::min)(buffer.size() * 2, kPathChars));
    }
}

static bool QueryProcessPath(HANDLE process, std::wstring* path) {
    path->clear();
    std::vector<WCHAR> buffer(512);
    for (;;) {
        DWORD chars = static_cast<DWORD>(buffer.size());
        if (QueryFullProcessImageNameW(
                process,
                0,
                buffer.data(),
                &chars)) {
            if (!chars) {
                SetLastError(ERROR_INVALID_DATA);
                return false;
            }
            path->assign(buffer.data(), chars);
            return true;
        }
        if (GetLastError() != ERROR_INSUFFICIENT_BUFFER ||
            buffer.size() >= kPathChars) {
            return false;
        }
        buffer.resize((std::min)(buffer.size() * 2, kPathChars));
    }
}

static bool QueryProcessParentId(DWORD processId, DWORD* parentId) {
    *parentId = 0;
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) {
        return false;
    }

    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    bool found = false;
    if (Process32FirstW(snapshot, &entry)) {
        do {
            if (entry.th32ProcessID == processId) {
                *parentId = entry.th32ParentProcessID;
                found = true;
                break;
            }
        } while (Process32NextW(snapshot, &entry));
    }

    CloseHandle(snapshot);
    return found;
}

static std::wstring CopyFirstCommandLineToken(PCWSTR commandLine) {
    if (!commandLine) {
        return std::wstring();
    }

    while (*commandLine == L' ' || *commandLine == L'\t') {
        ++commandLine;
    }

    if (!*commandLine) {
        return std::wstring();
    }

    const WCHAR* start = commandLine;
    const WCHAR* end = nullptr;

    if (*start == L'"') {
        ++start;
        end = wcschr(start, L'"');
        if (!end) {
            end = start + wcslen(start);
        }
    } else {
        end = start;
        while (*end && *end != L' ' && *end != L'\t') {
            ++end;
        }
    }

    return std::wstring(start, end);
}


static bool SearchPathToString(PCWSTR fileName, std::wstring* resolved) {
    std::vector<WCHAR> found(512);
    for (;;) {
        DWORD copied = SearchPathW(
            nullptr,
            fileName,
            L".exe",
            static_cast<DWORD>(found.size()),
            found.data(),
            nullptr);
        if (!copied) {
            return false;
        }
        if (copied < found.size()) {
            *resolved = FullPathToString(found.data());
            return true;
        }
        if (copied >= kPathChars) {
            SetLastError(ERROR_BUFFER_OVERFLOW);
            return false;
        }
        found.resize(static_cast<size_t>(copied) + 1);
    }
}

static bool IsExistingFilePath(PCWSTR path) {
    DWORD attrs = GetFileAttributesW(path);
    return attrs != INVALID_FILE_ATTRIBUTES &&
           (attrs & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

static bool TryResolveExistingTargetCandidate(const std::wstring& rawCandidate,
                                              std::wstring* resolved) {
    std::wstring target = ExpandEnvironmentStringsToString(rawCandidate.c_str());
    TrimStringInPlace(&target);
    if (target.empty()) {
        return false;
    }

    if (IsAbsolutePath(target.c_str()) || wcschr(target.c_str(), L'\\') ||
        wcschr(target.c_str(), L'/')) {
        if (IsExistingFilePath(target.c_str())) {
            *resolved = FullPathToString(target.c_str());
            return !resolved->empty();
        }
        std::wstring withExe = target + L".exe";
        if (IsExistingFilePath(withExe.c_str())) {
            *resolved = FullPathToString(withExe.c_str());
            return !resolved->empty();
        }
        return false;
    }

    return SearchPathToString(target.c_str(), resolved);
}

static bool ResolveCreateProcessTargetPath(LPCWSTR applicationName,
                                           LPCWSTR commandLine,
                                           std::wstring* resolved) {
    if (!(applicationName && *applicationName) && commandLine) {
        const WCHAR* start = commandLine;
        while (*start == L' ' || *start == L'\t') {
            ++start;
        }
        if (*start && *start != L'"') {
            const WCHAR* scan = start;
            while (*scan) {
                while (*scan && *scan != L' ' && *scan != L'\t') {
                    ++scan;
                }
                std::wstring prefix(start, scan);
                if (TryResolveExistingTargetCandidate(prefix, resolved)) {
                    return true;
                }
                while (*scan == L' ' || *scan == L'\t') {
                    ++scan;
                }
            }
        }
    }

    std::wstring rawTarget =
        applicationName && *applicationName
            ? std::wstring(applicationName)
            : CopyFirstCommandLineToken(commandLine);

    std::wstring target = ExpandEnvironmentStringsToString(rawTarget.c_str());
    TrimStringInPlace(&target);
    if (target.empty()) {
        return false;
    }

    if (IsAbsolutePath(target.c_str()) || wcschr(target.c_str(), L'\\') ||
        wcschr(target.c_str(), L'/')) {
        *resolved = FullPathToString(target.c_str());
        return !resolved->empty();
    }

    if (SearchPathToString(target.c_str(), resolved)) {
        return true;
    }

    *resolved = FullPathToString(target.c_str());
    return !resolved->empty();
}

static bool QueryCurrentDirectoryPath(std::wstring* path) {
    path->clear();
    DWORD needed = GetCurrentDirectoryW(0, nullptr);
    if (!needed || needed > kPathChars) {
        if (needed > kPathChars) {
            SetLastError(ERROR_BUFFER_OVERFLOW);
        }
        return false;
    }

    std::vector<WCHAR> buffer(needed);
    DWORD copied =
        GetCurrentDirectoryW(needed, buffer.data());
    if (!copied || copied >= needed) {
        return false;
    }
    path->assign(buffer.data(), copied);
    return true;
}

static bool CopyRequestString(WCHAR* destination,
                              size_t destinationChars,
                              PCWSTR source,
                              PCWSTR fieldName,
                              UIAccessResponse* response) {
    if (!source) {
        destination[0] = L'\0';
        return true;
    }

    size_t length = 0;
    while (length < destinationChars && source[length]) {
        ++length;
    }
    if (length >= destinationChars) {
        WCHAR message[160]{};
        swprintf_s(message,
                   L"%s exceeds the broker protocol limit.",
                   fieldName);
        SetResponseError(response, message, ERROR_BUFFER_OVERFLOW);
        return false;
    }

    memcpy(destination, source, (length + 1) * sizeof(WCHAR));
    return true;
}

static bool CopyEnvironmentToRequest(PCWSTR environment,
                                     UIAccessRequest* request,
                                     UIAccessResponse* response) {
    PWSTR ownedEnvironment = nullptr;
    if (!environment) {
        ownedEnvironment = GetEnvironmentStringsW();
        environment = ownedEnvironment;
    }
    if (!environment) {
        SetResponseError(response,
                         L"Could not read the client environment.",
                         GetLastError());
        return false;
    }

    size_t chars = 0;
    bool complete = false;
    while (chars + 1 < kEnvironmentChars) {
        if (environment[chars] == L'\0' &&
            environment[chars + 1] == L'\0') {
            chars += 2;
            complete = true;
            break;
        }
        ++chars;
    }

    if (!complete) {
        if (ownedEnvironment) {
            FreeEnvironmentStringsW(ownedEnvironment);
        }
        SetResponseError(response,
                         L"Client environment exceeds the broker protocol limit.",
                         ERROR_BUFFER_OVERFLOW);
        return false;
    }

    memcpy(request->environment, environment, chars * sizeof(WCHAR));
    request->environmentChars = static_cast<DWORD>(chars);
    if (ownedEnvironment) {
        FreeEnvironmentStringsW(ownedEnvironment);
    }
    return true;
}

static bool RequestEnvironmentIsValid(const UIAccessRequest* request) {
    if (request->environmentChars < 2 ||
        request->environmentChars > kEnvironmentChars) {
        return false;
    }

    for (DWORD i = 0; i + 1 < request->environmentChars; ++i) {
        if (request->environment[i] == L'\0' &&
            request->environment[i + 1] == L'\0') {
            return i + 2 == request->environmentChars;
        }
    }

    return false;
}

static bool IsLocalDrivePath(PCWSTR path) {
    if (!path) {
        return false;
    }
    if (wcsncmp(path, L"\\\\?\\", 4) == 0) {
        path += 4;
    }
    return iswalpha(path[0]) &&
           path[1] == L':' &&
           (path[2] == L'\\' || path[2] == L'/');
}

static bool IsBlockedInjectionEnvEntry(PCWSTR entry) {
    if (!entry || !*entry) {
        return true;
    }
    const WCHAR* eq = wcschr(entry, L'=');
    if (!eq || eq == entry) {
        return false;
    }
    size_t nameLen = static_cast<size_t>(eq - entry);

    static constexpr PCWSTR kBlockedExactNames[] = {
        kRelaunchMarkerName,
        L"COR_ENABLE_PROFILING",
        L"COR_PROFILER",
        L"COR_PROFILER_PATH",
        L"COR_PROFILER_PATH_32",
        L"COR_PROFILER_PATH_64",
        L"CORECLR_ENABLE_PROFILING",
        L"CORECLR_PROFILER",
        L"CORECLR_PROFILER_PATH",
        L"CORECLR_PROFILER_PATH_32",
        L"CORECLR_PROFILER_PATH_64",
        L"DOTNET_STARTUP_HOOKS",
        L"DOTNET_ADDITIONAL_DEPS",
        L"NODE_OPTIONS",
        L"ELECTRON_RUN_AS_NODE",
        L"PYTHONSTARTUP",
        L"PYTHONPATH",
        L"PYTHONHOME",
        L"JAVA_TOOL_OPTIONS",
        L"_JAVA_OPTIONS",
        L"JDK_JAVA_OPTIONS",
        L"__COMPAT_LAYER",
    };
    for (PCWSTR blocked : kBlockedExactNames) {
        if (wcslen(blocked) == nameLen &&
            _wcsnicmp(entry, blocked, nameLen) == 0) {
            return true;
        }
    }
    if (nameLen >= 8 && _wcsnicmp(entry, L"COMPLUS_", 8) == 0) {
        return true;
    }
    return false;
}

static bool AppendRelaunchMarkerToEnvironment(LPVOID environment,
                                               std::vector<WCHAR>* patched) {
    patched->clear();

    if (!environment) {
        return false;
    }

    const WCHAR* cursor = static_cast<const WCHAR*>(environment);

    while (*cursor) {
        size_t itemLength = wcslen(cursor) + 1;
        if (!IsBlockedInjectionEnvEntry(cursor)) {
            patched->insert(patched->end(), cursor, cursor + itemLength);
        }
        cursor += itemLength;
    }

    size_t markerLength = wcslen(kRelaunchMarkerEntry) + 1;
    patched->insert(patched->end(),
                    kRelaunchMarkerEntry,
                    kRelaunchMarkerEntry + markerLength);
    patched->push_back(L'\0');
    return true;
}

static bool SetTokenUIAccess(HANDLE token, UIAccessResponse* response) {
    ULONG uiAccess = 1;
    NTSTATUS status = g_NtSetInformationToken(
        token,
        TOKEN_UI_ACCESS_CLASS,
        &uiAccess,
        sizeof(uiAccess));

    if (status < 0) {
        WCHAR message[160]{};
        swprintf_s(message,
                   L"NtSetInformationToken(TokenUIAccess) failed: 0x%08X",
                   static_cast<ULONG>(status));
        SetResponseError(response, message, 0, status);
        return false;
    }

    return true;
}


static bool QueryTokenUserSid(HANDLE token, std::vector<BYTE>* buffer) {
    DWORD needed = 0;
    GetTokenInformation(token, TokenUser, nullptr, 0, &needed);
    if (!needed) {
        return false;
    }

    buffer->resize(needed);
    return !!GetTokenInformation(
        token, TokenUser, buffer->data(), needed, &needed);
}

static bool TokensMatchUserAndSession(HANDLE firstToken, HANDLE secondToken) {
    DWORD firstSession = 0;
    DWORD secondSession = 0;
    DWORD returned = 0;
    if (!GetTokenInformation(firstToken, TokenSessionId, &firstSession,
                             sizeof(firstSession), &returned) ||
        !GetTokenInformation(secondToken, TokenSessionId, &secondSession,
                             sizeof(secondSession), &returned) ||
        firstSession != secondSession) {
        return false;
    }

    std::vector<BYTE> firstUserBuf;
    std::vector<BYTE> secondUserBuf;
    if (!QueryTokenUserSid(firstToken, &firstUserBuf) ||
        !QueryTokenUserSid(secondToken, &secondUserBuf)) {
        return false;
    }

    const auto* firstUser =
        reinterpret_cast<const TOKEN_USER*>(firstUserBuf.data());
    const auto* secondUser =
        reinterpret_cast<const TOKEN_USER*>(secondUserBuf.data());
    return !!EqualSid(firstUser->User.Sid, secondUser->User.Sid);
}

static bool VerifyTrustedHookHostClient(DWORD clientPid,
                                        UIAccessResponse* response) {
    HANDLE clientProcess = OpenProcess(
        PROCESS_QUERY_LIMITED_INFORMATION, FALSE, clientPid);
    if (!clientProcess) {
        SetResponseError(response,
                         L"Could not open the pipe client for trust verification.",
                         GetLastError());
        return false;
    }

    std::wstring clientPath;
    bool havePath = QueryProcessPath(clientProcess, &clientPath);
    DWORD pathError = GetLastError();
    if (!havePath || clientPath.empty()) {
        CloseHandle(clientProcess);
        SetResponseError(response,
                         L"Could not query the pipe client image path.",
                         pathError);
        return false;
    }

    if (!IsLocalDrivePath(clientPath.c_str())) {
        CloseHandle(clientProcess);
        SetResponseError(response,
                         L"Remote or non-local callers are not permitted to broker UIAccess targets.",
                         ERROR_ACCESS_DENIED);
        return false;
    }

    HANDLE clientToken = nullptr;
    if (!OpenProcessToken(clientProcess, TOKEN_QUERY, &clientToken)) {
        DWORD error = GetLastError();
        CloseHandle(clientProcess);
        SetResponseError(response,
                         L"Could not open the pipe client token.",
                         error);
        return false;
    }
    CloseHandle(clientProcess);

    DWORD isAppContainer = 0;
    DWORD returned = 0;
    if (GetTokenInformation(clientToken, TokenIsAppContainer, &isAppContainer,
                            sizeof(isAppContainer), &returned) &&
        isAppContainer) {
        CloseHandle(clientToken);
        SetResponseError(response,
                         L"AppContainer callers are not permitted to broker UIAccess targets.",
                         ERROR_ACCESS_DENIED);
        return false;
    }

    if (IsTokenRestricted(clientToken)) {
        CloseHandle(clientToken);
        SetResponseError(response,
                         L"Restricted tokens are not permitted to broker UIAccess targets.",
                         ERROR_ACCESS_DENIED);
        return false;
    }

    DWORD clientSessionId = 0;
    if (!GetTokenInformation(clientToken, TokenSessionId, &clientSessionId,
                             sizeof(clientSessionId), &returned) ||
        clientSessionId == 0) {
        CloseHandle(clientToken);
        SetResponseError(response,
                         L"Non-interactive session callers are not permitted to broker UIAccess targets.",
                         ERROR_ACCESS_DENIED);
        return false;
    }

    DWORD integrityNeeded = 0;
    GetTokenInformation(clientToken, TokenIntegrityLevel, nullptr, 0,
                        &integrityNeeded);
    bool integrityOk = false;
    if (integrityNeeded) {
        std::vector<BYTE> integrityBuf(integrityNeeded);
        if (GetTokenInformation(clientToken, TokenIntegrityLevel,
                                integrityBuf.data(), integrityNeeded,
                                &integrityNeeded)) {
            const auto* label =
                reinterpret_cast<const TOKEN_MANDATORY_LABEL*>(
                    integrityBuf.data());
            if (label->Label.Sid && IsValidSid(label->Label.Sid)) {
                UCHAR subAuthCount = *GetSidSubAuthorityCount(label->Label.Sid);
                if (subAuthCount > 0) {
                    DWORD rid = *GetSidSubAuthority(
                        label->Label.Sid, subAuthCount - 1);
                    integrityOk = rid >= SECURITY_MANDATORY_MEDIUM_RID;
                }
            }
        }
    }
    CloseHandle(clientToken);

    if (!integrityOk) {
        SetResponseError(response,
                         L"Caller integrity level is too low to broker UIAccess targets.",
                         ERROR_ACCESS_DENIED);
        return false;
    }

    return true;
}

static bool IsTokenElevated(HANDLE token) {
    TOKEN_ELEVATION elevation{};
    DWORD returned = 0;
    return GetTokenInformation(token, TokenElevation, &elevation,
                               sizeof(elevation), &returned) &&
           elevation.TokenIsElevated != 0;
}

static bool IsProcessFullySuspended(DWORD targetPid) {
    struct LocalUnicodeString {
        USHORT Length;
        USHORT MaximumLength;
        PWSTR Buffer;
    };
    struct LocalClientId {
        HANDLE UniqueProcess;
        HANDLE UniqueThread;
    };
    struct LocalSystemThreadInformation {
        LARGE_INTEGER KernelTime;
        LARGE_INTEGER UserTime;
        LARGE_INTEGER CreateTime;
        ULONG WaitTime;
        PVOID StartAddress;
        LocalClientId ClientId;
        LONG Priority;
        LONG BasePriority;
        ULONG ContextSwitches;
        ULONG ThreadState;
        ULONG WaitReason;
    };
    struct LocalSystemProcessInformation {
        ULONG NextEntryOffset;
        ULONG NumberOfThreads;
        LARGE_INTEGER WorkingSetPrivateSize;
        ULONG HardFaultCount;
        ULONG NumberOfThreadsHighWatermark;
        ULONGLONG CycleTime;
        LARGE_INTEGER CreateTime;
        LARGE_INTEGER UserTime;
        LARGE_INTEGER KernelTime;
        LocalUnicodeString ImageName;
        LONG BasePriority;
        HANDLE UniqueProcessId;
        HANDLE InheritedFromUniqueProcessId;
        ULONG HandleCount;
        ULONG SessionId;
        ULONG_PTR UniqueProcessKey;
        SIZE_T PeakVirtualSize;
        SIZE_T VirtualSize;
        ULONG PageFaultCount;
        SIZE_T PeakWorkingSetSize;
        SIZE_T WorkingSetSize;
        SIZE_T QuotaPeakPagedPoolUsage;
        SIZE_T QuotaPagedPoolUsage;
        SIZE_T QuotaPeakNonPagedPoolUsage;
        SIZE_T QuotaNonPagedPoolUsage;
        SIZE_T PagefileUsage;
        SIZE_T PeakPagefileUsage;
        SIZE_T PrivatePageCount;
        LARGE_INTEGER ReadOperationCount;
        LARGE_INTEGER WriteOperationCount;
        LARGE_INTEGER OtherOperationCount;
        LARGE_INTEGER ReadTransferCount;
        LARGE_INTEGER WriteTransferCount;
        LARGE_INTEGER OtherTransferCount;
        LocalSystemThreadInformation Threads[1];
    };
    using NtQuerySystemInformation_t = NTSTATUS(NTAPI*)(
        ULONG SystemInformationClass,
        PVOID SystemInformation,
        ULONG SystemInformationLength,
        PULONG ReturnLength);

    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    if (!ntdll) {
        return false;
    }
    auto pNtQuerySystemInformation = reinterpret_cast<NtQuerySystemInformation_t>(
        reinterpret_cast<void*>(GetProcAddress(ntdll, "NtQuerySystemInformation")));
    if (!pNtQuerySystemInformation) {
        return false;
    }

    constexpr ULONG kSystemProcessInformation = 5;
    constexpr NTSTATUS kStatusInfoLengthMismatch = static_cast<NTSTATUS>(0xC0000004L);
    constexpr ULONG kThreadStateWait = 5;
    constexpr ULONG kWaitReasonSuspended = 5;

    std::vector<BYTE> buffer(256 * 1024);
    ULONG returnedLength = 0;
    NTSTATUS status = kStatusInfoLengthMismatch;
    for (int attempt = 0; attempt < 6; ++attempt) {
        status = pNtQuerySystemInformation(
            kSystemProcessInformation,
            buffer.data(),
            static_cast<ULONG>(buffer.size()),
            &returnedLength);
        if (status != kStatusInfoLengthMismatch) {
            break;
        }
        size_t nextSize = returnedLength > buffer.size()
            ? static_cast<size_t>(returnedLength) + 65536
            : buffer.size() * 2;
        if (nextSize > 64 * 1024 * 1024) {
            return false;
        }
        buffer.resize(nextSize);
    }
    if (status < 0) {
        return false;
    }

    size_t offset = 0;
    while (offset + sizeof(LocalSystemProcessInformation) <= buffer.size()) {
        const auto* info = reinterpret_cast<const LocalSystemProcessInformation*>(
            buffer.data() + offset);
        if (reinterpret_cast<ULONG_PTR>(info->UniqueProcessId) ==
            static_cast<ULONG_PTR>(targetPid)) {
            if (info->NumberOfThreads == 0) {
                return false;
            }
            const size_t threadsOffset =
                offsetof(LocalSystemProcessInformation, Threads);
            const size_t neededBytes =
                threadsOffset +
                static_cast<size_t>(info->NumberOfThreads) *
                    sizeof(LocalSystemThreadInformation);
            if (offset + neededBytes > buffer.size()) {
                return false;
            }
            for (ULONG i = 0; i < info->NumberOfThreads; ++i) {
                if (info->Threads[i].ThreadState != kThreadStateWait ||
                    info->Threads[i].WaitReason != kWaitReasonSuspended) {
                    return false;
                }
            }
            return true;
        }
        if (info->NextEntryOffset == 0 ||
            info->NextEntryOffset > buffer.size() - offset) {
            break;
        }
        offset += info->NextEntryOffset;
    }
    return false;
}

static bool HasDisallowedNonElevatedCommandLineFlags(const std::wstring& commandLine) {
    static constexpr const wchar_t* kDisallowedFlags[] = {
        L"--inspect",
        L"--inspect-brk",
        L"--gpu-launcher",
        L"--renderer-cmd-prefix",
        L"--utility-cmd-prefix",
        L"--no-sandbox",
        L"--load-extension",
        L"--disable-web-security",
    };

    size_t i = 0;
    const size_t n = commandLine.size();
    while (i < n) {
        while (i < n && std::iswspace(commandLine[i])) {
            ++i;
        }
        if (i >= n) {
            break;
        }
        std::wstring token;
        bool inQuotes = false;
        while (i < n) {
            const wchar_t ch = commandLine[i];
            if (ch == L'"') {
                inQuotes = !inQuotes;
                ++i;
                continue;
            }
            if (!inQuotes && std::iswspace(ch)) {
                break;
            }
            token.push_back(static_cast<wchar_t>(std::towlower(ch)));
            ++i;
        }
        for (const wchar_t* flag : kDisallowedFlags) {
            const size_t flagLen = wcslen(flag);
            if (token.size() >= flagLen &&
                token.compare(0, flagLen, flag) == 0 &&
                (token.size() == flagLen || token[flagLen] == L'=')) {
                return true;
            }
        }
    }
    return false;
}

static bool PatchClientProcessTokenUIAccess(DWORD clientPid,
                                            PCWSTR clientPathForPolicy,
                                            const Settings& settings,
                                            UIAccessResponse* response,
                                            DWORD expectedParentPid = 0) {
    response->size = sizeof(*response);

    if (!g_NtSetInformationToken) {
        SetResponseError(response, L"NtSetInformationToken is unavailable.");
        return false;
    }

    if (!EnablePrivilege(SE_TCB_NAME)) {
        SetResponseError(response,
                         L"SeTcbPrivilege is unavailable. Windhawk must be running as a service.",
                         GetLastError());
        return false;
    }

    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,
                                 FALSE,
                                 clientPid);
    if (!process) {
        SetResponseError(response,
                         L"OpenProcess(client) failed.",
                         GetLastError());
        return false;
    }

    std::wstring actualPath;
    if (!QueryProcessPath(process, &actualPath)) {
        DWORD error = GetLastError();
        CloseHandle(process);
        SetResponseError(response,
                         L"Could not verify the target process image path.",
                         error);
        return false;
    }

    std::wstring normalizedActual =
        NormalizeTargetPathForMatch(actualPath);
    std::wstring normalizedRequested =
        NormalizeTargetPathForMatch(clientPathForPolicy);
    if (normalizedActual.empty() || normalizedRequested.empty() ||
        _wcsicmp(normalizedActual.c_str(), normalizedRequested.c_str()) != 0) {
        CloseHandle(process);
        SetResponseError(response,
                         L"Requested path does not match the target process image.",
                         ERROR_ACCESS_DENIED);
        return false;
    }

    if (expectedParentPid) {
        DWORD actualParentPid = 0;
        if (!QueryProcessParentId(clientPid, &actualParentPid) ||
            actualParentPid != expectedParentPid) {
            CloseHandle(process);
            SetResponseError(response,
                             L"Target process is not a child of the requesting process.",
                             ERROR_ACCESS_DENIED);
            return false;
        }
    }

    HANDLE token = nullptr;
    if (!OpenProcessToken(process,
                          TOKEN_QUERY | TOKEN_ADJUST_DEFAULT,
                          &token)) {
        DWORD error = GetLastError();
        CloseHandle(process);
        SetResponseError(response,
                         L"OpenProcessToken(client for in-place UIAccess patch) failed.",
                         error);
        return false;
    }

    CloseHandle(process);

    bool callerElevated = false;
    if (expectedParentPid) {
        HANDLE parentProcess = OpenProcess(
            PROCESS_QUERY_LIMITED_INFORMATION, FALSE, expectedParentPid);
        HANDLE parentToken = nullptr;
        bool matched = false;
        if (parentProcess) {
            if (OpenProcessToken(parentProcess, TOKEN_QUERY, &parentToken)) {
                matched = TokensMatchUserAndSession(parentToken, token);
                callerElevated = IsTokenElevated(parentToken);
                CloseHandle(parentToken);
            }
            CloseHandle(parentProcess);
        }
        if (!matched) {
            CloseHandle(token);
            SetResponseError(
                response,
                L"Target process user or session does not match the requesting process.",
                ERROR_ACCESS_DENIED);
            return false;
        }
    } else {
        callerElevated = IsTokenElevated(token);
    }

    if (!callerElevated && !IsLocalDrivePath(normalizedActual.c_str())) {
        CloseHandle(token);
        SetResponseError(response,
                         L"Non-elevated callers require a canonical local target executable path.",
                         ERROR_ACCESS_DENIED);
        return false;
    }

    if (!IsPathInTargetAllowlist(normalizedActual.c_str(), settings, callerElevated)) {
        CloseHandle(token);
        SetResponseError(response,
                         callerElevated
                             ? L"Target process image is not in the UIAccess allowlist."
                             : L"Non-elevated callers require an explicit full-path UIAccess allowlist match.",
                         ERROR_ACCESS_DENIED);
        return false;
    }

    if (expectedParentPid && !callerElevated && !IsProcessFullySuspended(clientPid)) {
        CloseHandle(token);
        SetResponseError(
            response,
            L"Non-elevated child token patching requires the target process to be suspended.",
            ERROR_ACCESS_DENIED);
        return false;
    }

    if (!SetTokenUIAccess(token, response)) {
        CloseHandle(token);
        return false;
    }

    if (!TokenHasUIAccess(token)) {
        CloseHandle(token);
        SetResponseError(response,
                         L"TokenUIAccess was set but verification still reports UIAccess=0.",
                         ERROR_INVALID_DATA);
        return false;
    }

    CloseHandle(token);

    response->success = TRUE;
    response->pid = clientPid;
    response->tid = 0;
    response->win32Error = 0;
    response->ntStatus = 0;
    response->message[0] = L'\0';
    return true;
}

static HANDLE DuplicateClientPrimaryToken(DWORD clientPid,
                                          UIAccessResponse* response) {
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,
                                 FALSE,
                                 clientPid);
    if (!process) {
        SetResponseError(response,
                         L"OpenProcess(client) failed.",
                         GetLastError());
        return nullptr;
    }

    HANDLE sourceToken = nullptr;
    if (!OpenProcessToken(process,
                          TOKEN_DUPLICATE | TOKEN_QUERY,
                          &sourceToken)) {
        DWORD error = GetLastError();
        CloseHandle(process);
        SetResponseError(response, L"OpenProcessToken(client) failed.", error);
        return nullptr;
    }

    CloseHandle(process);

    HANDLE duplicatedToken = nullptr;
    BOOL duplicated = DuplicateTokenEx(
        sourceToken,
        TOKEN_ASSIGN_PRIMARY | TOKEN_DUPLICATE | TOKEN_QUERY |
            TOKEN_ADJUST_DEFAULT | TOKEN_ADJUST_SESSIONID,
        nullptr,
        SecurityImpersonation,
        TokenPrimary,
        &duplicatedToken);
    DWORD duplicateError = GetLastError();
    CloseHandle(sourceToken);

    if (!duplicated) {
        SetResponseError(response,
                         L"DuplicateTokenEx(client token) failed.",
                         duplicateError);
        return nullptr;
    }

    return duplicatedToken;
}


static bool DuplicateProcessHandleForClient(DWORD clientPid,
                                            HANDLE sourceHandle,
                                            DWORD desiredAccess,
                                            ULONGLONG* duplicatedHandleValue,
                                            UIAccessResponse* response) {
    *duplicatedHandleValue = 0;

    HANDLE clientProcess = OpenProcess(PROCESS_DUP_HANDLE, FALSE, clientPid);
    if (!clientProcess) {
        SetResponseError(response,
                         L"OpenProcess(client for handle duplication) failed.",
                         GetLastError());
        return false;
    }

    HANDLE duplicatedHandle = nullptr;
    BOOL duplicated = DuplicateHandle(GetCurrentProcess(),
                                      sourceHandle,
                                      clientProcess,
                                      &duplicatedHandle,
                                      desiredAccess,
                                      FALSE,
                                      0);
    DWORD duplicateError = GetLastError();
    CloseHandle(clientProcess);

    if (!duplicated) {
        SetResponseError(response,
                         L"DuplicateHandle(process/thread into client) failed.",
                         duplicateError);
        return false;
    }

    *duplicatedHandleValue = static_cast<ULONGLONG>(reinterpret_cast<ULONG_PTR>(duplicatedHandle));
    return true;
}

static void CloseDuplicatedHandleInClient(DWORD clientPid,
                                          ULONGLONG duplicatedHandleValue) {
    if (!duplicatedHandleValue) {
        return;
    }

    HANDLE clientProcess = OpenProcess(PROCESS_DUP_HANDLE, FALSE, clientPid);
    if (!clientProcess) {
        return;
    }

    HANDLE localCopy = nullptr;
    if (DuplicateHandle(
            clientProcess,
            reinterpret_cast<HANDLE>(
                static_cast<ULONG_PTR>(duplicatedHandleValue)),
            GetCurrentProcess(),
            &localCopy,
            0,
            FALSE,
            DUPLICATE_CLOSE_SOURCE | DUPLICATE_SAME_ACCESS)) {
        CloseHandle(localCopy);
    }
    CloseHandle(clientProcess);
}

static BOOL CreateProcessAsUserPreservingSystem32W(
    HANDLE token,
    LPCWSTR applicationName,
    LPWSTR commandLine,
    LPSECURITY_ATTRIBUTES processAttributes,
    LPSECURITY_ATTRIBUTES threadAttributes,
    BOOL inheritHandles,
    DWORD creationFlags,
    LPVOID environment,
    LPCWSTR currentDirectory,
    LPSTARTUPINFOW startupInfo,
    LPPROCESS_INFORMATION processInfo) {
    // If the Windhawk service copy running this code is 32-bit/WOW64, a request
    // for C:\Windows\System32\foo.exe would otherwise be file-system redirected
    // to C:\Windows\SysWOW64\foo.exe. Disable redirection only around the
    // process creation call so exact System32 allowlist entries stay exact.
    ScopedWow64FsRedirectionDisable wow64RedirectionGuard(
        IsNativeSystem32Path(applicationName));

    BOOL created = CreateProcessAsUserW(token,
                                        applicationName,
                                        commandLine,
                                        processAttributes,
                                        threadAttributes,
                                        inheritHandles,
                                        creationFlags,
                                        environment,
                                        currentDirectory,
                                        startupInfo,
                                        processInfo);

    if (wow64RedirectionGuard.disabled() && created) {
        ModLog(L"[Always UIAccess] Created System32 target with WOW64 file-system redirection temporarily disabled: %s",
               applicationName ? applicationName : L"(null)");
    }

    return created;
}

static bool BuildHardenedEnvironmentAndCwd(HANDLE token,
                                           bool callerElevated,
                                           const UIAccessRequest* request,
                                           const std::wstring& canonicalExePath,
                                           std::vector<WCHAR>* patchedEnvironment,
                                           LPVOID* environmentBlockOut,
                                           DWORD* creationFlagsInOut,
                                           std::wstring* targetExeDirectoryOut,
                                           LPCWSTR* effectiveCurrentDirectoryOut,
                                           UIAccessResponse* response) {
    if (callerElevated) {
        if (!AppendRelaunchMarkerToEnvironment(
                const_cast<WCHAR*>(request->environment),
                patchedEnvironment)) {
            SetResponseError(response,
                             L"Could not prepare the client environment.",
                             ERROR_INVALID_DATA);
            return false;
        }
        *environmentBlockOut = patchedEnvironment->data();
        *creationFlagsInOut |= CREATE_UNICODE_ENVIRONMENT;
        *effectiveCurrentDirectoryOut =
            request->currentDirectory[0] ? request->currentDirectory : nullptr;
        return true;
    }

    // Ignore caller-supplied environment blocks from non-elevated callers
    // to prevent environment injection into a UIAccess=1 process; build a
    // clean user environment block via CreateEnvironmentBlock and fail closed
    // rather than inheriting the SYSTEM service environment.
    using CreateEnvironmentBlock_t = BOOL(WINAPI*)(LPVOID*, HANDLE, BOOL);
    using DestroyEnvironmentBlock_t = BOOL(WINAPI*)(LPVOID);
    bool builtCleanEnv = false;
    DWORD envError = ERROR_ACCESS_DENIED;
    HMODULE userenv = LoadLibraryExW(
        L"userenv.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (userenv) {
        auto pCreateEnvironmentBlock =
            reinterpret_cast<CreateEnvironmentBlock_t>(
                GetProcAddress(userenv, "CreateEnvironmentBlock"));
        auto pDestroyEnvironmentBlock =
            reinterpret_cast<DestroyEnvironmentBlock_t>(
                GetProcAddress(userenv, "DestroyEnvironmentBlock"));
        LPVOID cleanEnv = nullptr;
        if (pCreateEnvironmentBlock && pDestroyEnvironmentBlock &&
            pCreateEnvironmentBlock(&cleanEnv, token, FALSE) && cleanEnv) {
            if (AppendRelaunchMarkerToEnvironment(cleanEnv,
                                                  patchedEnvironment)) {
                *environmentBlockOut = patchedEnvironment->data();
                *creationFlagsInOut |= CREATE_UNICODE_ENVIRONMENT;
                builtCleanEnv = true;
            } else {
                envError = ERROR_INVALID_DATA;
            }
            pDestroyEnvironmentBlock(cleanEnv);
        } else {
            DWORD lastErr = GetLastError();
            if (lastErr != ERROR_SUCCESS) {
                envError = lastErr;
            }
        }
        FreeLibrary(userenv);
    } else {
        DWORD lastErr = GetLastError();
        if (lastErr != ERROR_SUCCESS) {
            envError = lastErr;
        }
    }

    if (!builtCleanEnv) {
        SetResponseError(
            response,
            L"Could not create a clean user environment block for non-elevated caller.",
            envError);
        return false;
    }

    targetExeDirectoryOut->clear();
    const size_t slashPos = canonicalExePath.find_last_of(L"\\/");
    if (slashPos != std::wstring::npos) {
        if (slashPos == 2 && canonicalExePath[1] == L':') {
            *targetExeDirectoryOut = canonicalExePath.substr(0, 3);
        } else if (slashPos > 0) {
            *targetExeDirectoryOut = canonicalExePath.substr(0, slashPos);
        }
    }
    *effectiveCurrentDirectoryOut =
        targetExeDirectoryOut->empty() ? nullptr : targetExeDirectoryOut->c_str();
    return true;
}

static bool CreateUIAccessTargetProcessForClient(
    DWORD clientPid,
    const UIAccessRequest* request,
    const Settings& settings,
    UIAccessResponse* response,
    HANDLE* createdProcessHandleOut = nullptr) {
    response->size = sizeof(*response);

    if (!IsLocalDrivePath(request->exe)) {
        SetResponseError(response,
                         L"Target path must be a local drive executable path.",
                         ERROR_ACCESS_DENIED);
        return false;
    }

    if (!g_NtSetInformationToken) {
        SetResponseError(response, L"NtSetInformationToken is unavailable.");
        return false;
    }

    if (!EnablePrivilege(SE_TCB_NAME)) {
        SetResponseError(response,
                         L"SeTcbPrivilege is unavailable. Windhawk must be running as a service.",
                         GetLastError());
        return false;
    }

    EnablePrivilege(SE_ASSIGNPRIMARYTOKEN_NAME);
    EnablePrivilege(SE_INCREASE_QUOTA_NAME);

    HANDLE token = DuplicateClientPrimaryToken(clientPid, response);
    if (!token) {
        return false;
    }

    TOKEN_ELEVATION tokenElevation{};
    DWORD elevationReturned = 0;
    const bool callerElevated =
        GetTokenInformation(token, TokenElevation, &tokenElevation,
                            sizeof(tokenElevation), &elevationReturned) &&
        tokenElevation.TokenIsElevated != 0;

    std::wstring effectiveExePath;
    if (!callerElevated) {
        if (!ResolveCanonicalExecutablePath(request->exe, &effectiveExePath) ||
            !IsLocalDrivePath(effectiveExePath.c_str())) {
            CloseHandle(token);
            SetResponseError(response,
                             L"Could not resolve a canonical local target executable path.",
                             ERROR_ACCESS_DENIED);
            return false;
        }
        if (!IsPathInTargetAllowlist(effectiveExePath.c_str(), settings, false)) {
            CloseHandle(token);
            SetResponseError(response,
                             L"Non-elevated callers require an explicit full-path UIAccess allowlist match.",
                             ERROR_ACCESS_DENIED);
            return false;
        }
    } else {
        effectiveExePath = request->exe;
        if (!IsPathInTargetAllowlist(effectiveExePath.c_str(), settings, true)) {
            CloseHandle(token);
            SetResponseError(response,
                             L"Target path is not in the UIAccess allowlist.",
                             ERROR_ACCESS_DENIED);
            return false;
        }
    }

    if (!SetTokenUIAccess(token, response)) {
        CloseHandle(token);
        return false;
    }

    std::vector<WCHAR> patchedEnvironment;
    LPVOID environmentBlock = nullptr;
    DWORD creationFlags =
        request->creationFlags & kAllowedProxiedCreationFlags;
    std::wstring targetExeDirectory;
    LPCWSTR effectiveCurrentDirectory = nullptr;
    if (!BuildHardenedEnvironmentAndCwd(token,
                                        callerElevated,
                                        request,
                                        effectiveExePath,
                                        &patchedEnvironment,
                                        &environmentBlock,
                                        &creationFlags,
                                        &targetExeDirectory,
                                        &effectiveCurrentDirectory,
                                        response)) {
        CloseHandle(token);
        return false;
    }

    STARTUPINFOW startupInfo{};
    startupInfo.cb = sizeof(startupInfo);
    startupInfo.lpDesktop = const_cast<LPWSTR>(L"winsta0\\default");
    if (request->startupFlags & STARTF_USESHOWWINDOW) {
        startupInfo.dwFlags |= STARTF_USESHOWWINDOW;
        startupInfo.wShowWindow = request->startupShowWindow;
    }

    PROCESS_INFORMATION processInfo{};
    std::wstring commandLine = request->commandLine[0]
        ? request->commandLine
        : std::wstring(L"\"") + effectiveExePath + L"\"";

    if (!callerElevated && HasDisallowedNonElevatedCommandLineFlags(commandLine)) {
        CloseHandle(token);
        SetResponseError(
            response,
            L"Command line contains a flag disallowed for non-elevated UIAccess requests.",
            ERROR_ACCESS_DENIED);
        return false;
    }

    DWORD previousErrorMode = 0;
    bool changedErrorMode =
        (request->creationFlags & CREATE_DEFAULT_ERROR_MODE) == 0;
    if (changedErrorMode &&
        !SetThreadErrorMode(request->errorMode, &previousErrorMode)) {
        DWORD error = GetLastError();
        CloseHandle(token);
        SetResponseError(
            response,
            L"SetThreadErrorMode(client mode) failed.",
            error);
        return false;
    }

    BOOL created = CreateProcessAsUserPreservingSystem32W(
        token,
        effectiveExePath.empty() ? nullptr : effectiveExePath.c_str(),
        commandLine.data(),
        nullptr,
        nullptr,
        FALSE,
        creationFlags,
        environmentBlock,
        effectiveCurrentDirectory,
        &startupInfo,
        &processInfo);
    DWORD createError = GetLastError();
    if (changedErrorMode) {
        SetThreadErrorMode(previousErrorMode, nullptr);
    }

    CloseHandle(token);

    if (!created) {
        SetResponseError(response,
                         L"CreateProcessAsUserW(target from hook host) failed.",
                         createError);
        return false;
    }

    AllowSetForegroundWindow(processInfo.dwProcessId);

    const DWORD processDesiredAccess = callerElevated
        ? PROCESS_ALL_ACCESS
        : (SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION);
    DWORD threadDesiredAccess = callerElevated
        ? THREAD_ALL_ACCESS
        : (SYNCHRONIZE | THREAD_QUERY_LIMITED_INFORMATION);
    if (!callerElevated && (creationFlags & CREATE_SUSPENDED)) {
        threadDesiredAccess |= THREAD_SUSPEND_RESUME;
    }

    ULONGLONG duplicatedProcessHandle = 0;
    ULONGLONG duplicatedThreadHandle = 0;
    bool duplicatedHandles =
        DuplicateProcessHandleForClient(clientPid,
                                        processInfo.hProcess,
                                        processDesiredAccess,
                                        &duplicatedProcessHandle,
                                        response) &&
        DuplicateProcessHandleForClient(clientPid,
                                        processInfo.hThread,
                                        threadDesiredAccess,
                                        &duplicatedThreadHandle,
                                        response);

    if (!duplicatedHandles) {
        CloseDuplicatedHandleInClient(clientPid, duplicatedProcessHandle);
        CloseDuplicatedHandleInClient(clientPid, duplicatedThreadHandle);
        TerminateProcess(processInfo.hProcess, ERROR_ACCESS_DENIED);
        CloseHandle(processInfo.hThread);
        CloseHandle(processInfo.hProcess);
        return false;
    }

    response->success = TRUE;
    response->pid = processInfo.dwProcessId;
    response->tid = processInfo.dwThreadId;
    response->processHandle = duplicatedProcessHandle;
    response->threadHandle = duplicatedThreadHandle;
    response->win32Error = 0;
    response->ntStatus = 0;
    response->message[0] = L'\0';

    CloseHandle(processInfo.hThread);
    if (createdProcessHandleOut) {
        *createdProcessHandleOut = processInfo.hProcess;
    } else {
        CloseHandle(processInfo.hProcess);
    }
    return true;
}

static bool CreateUIAccessProcessForClient(
    DWORD clientPid,
    const UIAccessRequest* request,
    const Settings& settings,
    UIAccessResponse* response,
    HANDLE* createdProcessHandleOut = nullptr) {
    response->size = sizeof(*response);

    if (!IsLocalDrivePath(request->exe)) {
        SetResponseError(response,
                         L"Target path must be a local drive executable path.",
                         ERROR_ACCESS_DENIED);
        return false;
    }

    if (!g_NtSetInformationToken) {
        SetResponseError(response, L"NtSetInformationToken is unavailable.");
        return false;
    }

    if (!EnablePrivilege(SE_TCB_NAME)) {
        SetResponseError(response,
                         L"SeTcbPrivilege is unavailable. Windhawk must be running as a service.",
                         GetLastError());
        return false;
    }

    EnablePrivilege(SE_ASSIGNPRIMARYTOKEN_NAME);
    EnablePrivilege(SE_INCREASE_QUOTA_NAME);

    HANDLE token = DuplicateClientPrimaryToken(clientPid, response);
    if (!token) {
        return false;
    }

    TOKEN_ELEVATION tokenElevation{};
    DWORD elevationReturned = 0;
    const bool callerElevated =
        GetTokenInformation(token, TokenElevation, &tokenElevation,
                            sizeof(tokenElevation), &elevationReturned) &&
        tokenElevation.TokenIsElevated != 0;

    std::wstring effectiveExePath;
    if (!callerElevated) {
        if (!ResolveCanonicalExecutablePath(request->exe, &effectiveExePath) ||
            !IsLocalDrivePath(effectiveExePath.c_str())) {
            CloseHandle(token);
            SetResponseError(response,
                             L"Could not resolve a canonical local target executable path.",
                             ERROR_ACCESS_DENIED);
            return false;
        }
        if (!IsPathInTargetAllowlist(effectiveExePath.c_str(), settings, false)) {
            CloseHandle(token);
            SetResponseError(response,
                             L"Non-elevated callers require an explicit full-path UIAccess allowlist match.",
                             ERROR_ACCESS_DENIED);
            return false;
        }
    } else {
        effectiveExePath = request->exe;
        if (!IsPathInTargetAllowlist(effectiveExePath.c_str(), settings, true)) {
            CloseHandle(token);
            SetResponseError(response,
                             L"Target path is not in the UIAccess allowlist.",
                             ERROR_ACCESS_DENIED);
            return false;
        }
    }

    if (!SetTokenUIAccess(token, response)) {
        CloseHandle(token);
        return false;
    }

    std::vector<WCHAR> patchedEnvironment;
    LPVOID environmentBlock = nullptr;
    DWORD creationFlags =
        request->creationFlags & kAllowedProxiedCreationFlags;
    std::wstring targetExeDirectory;
    LPCWSTR effectiveCurrentDirectory = nullptr;
    if (!BuildHardenedEnvironmentAndCwd(token,
                                        callerElevated,
                                        request,
                                        effectiveExePath,
                                        &patchedEnvironment,
                                        &environmentBlock,
                                        &creationFlags,
                                        &targetExeDirectory,
                                        &effectiveCurrentDirectory,
                                        response)) {
        CloseHandle(token);
        return false;
    }

    STARTUPINFOW startupInfo{};
    startupInfo.cb = sizeof(startupInfo);
    startupInfo.lpDesktop = const_cast<LPWSTR>(L"winsta0\\default");
    startupInfo.dwFlags = STARTF_USESHOWWINDOW;
    startupInfo.wShowWindow = SW_SHOWNORMAL;

    PROCESS_INFORMATION processInfo{};
    std::wstring commandLine = request->commandLine[0]
        ? request->commandLine
        : std::wstring(L"\"") + effectiveExePath + L"\"";

    if (!callerElevated && HasDisallowedNonElevatedCommandLineFlags(commandLine)) {
        CloseHandle(token);
        SetResponseError(
            response,
            L"Command line contains a flag disallowed for non-elevated UIAccess requests.",
            ERROR_ACCESS_DENIED);
        return false;
    }

    DWORD previousErrorMode = 0;
    bool changedErrorMode =
        (request->creationFlags & CREATE_DEFAULT_ERROR_MODE) == 0;
    if (changedErrorMode &&
        !SetThreadErrorMode(request->errorMode, &previousErrorMode)) {
        DWORD error = GetLastError();
        CloseHandle(token);
        SetResponseError(
            response,
            L"SetThreadErrorMode(client mode) failed.",
            error);
        return false;
    }

    BOOL created = CreateProcessAsUserPreservingSystem32W(
        token,
        effectiveExePath.empty() ? nullptr : effectiveExePath.c_str(),
        commandLine.data(),
        nullptr,
        nullptr,
        FALSE,
        creationFlags,
        environmentBlock,
        effectiveCurrentDirectory,
        &startupInfo,
        &processInfo);
    DWORD createError = GetLastError();
    if (changedErrorMode) {
        SetThreadErrorMode(previousErrorMode, nullptr);
    }

    CloseHandle(token);

    if (!created) {
        SetResponseError(response,
                         L"CreateProcessAsUserW failed.",
                         createError);
        return false;
    }

    AllowSetForegroundWindow(processInfo.dwProcessId);

    response->success = TRUE;
    response->pid = processInfo.dwProcessId;
    response->tid = processInfo.dwThreadId;
    response->win32Error = 0;
    response->ntStatus = 0;
    response->message[0] = L'\0';

    CloseHandle(processInfo.hThread);
    if (createdProcessHandleOut) {
        *createdProcessHandleOut = processInfo.hProcess;
    } else {
        CloseHandle(processInfo.hProcess);
    }
    return true;
}

static HANDLE CreateServerPipe(bool isFirstInstance) {
    PSECURITY_DESCRIPTOR securityDescriptor = nullptr;
    SECURITY_ATTRIBUTES securityAttributes{};
    SECURITY_ATTRIBUTES* securityAttributesPtr = nullptr;

    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(
            L"D:P(A;;GA;;;SY)(A;;GA;;;BA)(A;;GRGW;;;IU)",
            SDDL_REVISION_1,
            &securityDescriptor,
            nullptr)) {
        return INVALID_HANDLE_VALUE;
    }
    securityAttributes.nLength = sizeof(securityAttributes);
    securityAttributes.lpSecurityDescriptor = securityDescriptor;
    securityAttributes.bInheritHandle = FALSE;
    securityAttributesPtr = &securityAttributes;

    DWORD openMode = PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED;
    if (isFirstInstance) {
        openMode |= FILE_FLAG_FIRST_PIPE_INSTANCE;
    }
    DWORD pipeMode = PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT;
#ifdef PIPE_REJECT_REMOTE_CLIENTS
    pipeMode |= PIPE_REJECT_REMOTE_CLIENTS;
#endif

    HANDLE pipe = CreateNamedPipeW(
        kPipeName,
        openMode,
        pipeMode,
        PIPE_UNLIMITED_INSTANCES,
        sizeof(UIAccessResponse),
        sizeof(UIAccessRequest),
        kPipeTimeoutMs,
        securityAttributesPtr);

    if (securityDescriptor) {
        LocalFree(securityDescriptor);
    }

    return pipe;
}

static bool WaitForPipeIo(HANDLE pipe,
                          OVERLAPPED* overlapped,
                          DWORD* transferred,
                          DWORD timeoutMs,
                          bool stopAware) {
    HANDLE waitHandles[2] = {overlapped->hEvent, g_stopEvent};
    DWORD handleCount = stopAware && g_stopEvent ? 2 : 1;
    DWORD wait = WaitForMultipleObjects(
        handleCount,
        waitHandles,
        FALSE,
        timeoutMs);
    if (wait == WAIT_OBJECT_0) {
        return !!GetOverlappedResult(
            pipe,
            overlapped,
            transferred,
            FALSE);
    }

    DWORD waitError = ERROR_OPERATION_ABORTED;
    if (wait == WAIT_TIMEOUT) {
        waitError = ERROR_SEM_TIMEOUT;
    } else if (wait == WAIT_FAILED) {
        waitError = GetLastError();
    }
    CancelIoEx(pipe, overlapped);
    DWORD ignored = 0;
    GetOverlappedResult(pipe, overlapped, &ignored, TRUE);
    SetLastError(waitError);
    return false;
}

static bool PipeReadBounded(HANDLE pipe,
                            void* buffer,
                            DWORD bufferBytes,
                            DWORD* bytesRead,
                            DWORD timeoutMs,
                            bool stopAware) {
    OVERLAPPED overlapped{};
    overlapped.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!overlapped.hEvent) {
        return false;
    }

    BOOL read = ReadFile(
        pipe,
        buffer,
        bufferBytes,
        bytesRead,
        &overlapped);
    bool result = false;
    if (read) {
        result = true;
    } else if (GetLastError() == ERROR_IO_PENDING) {
        result = WaitForPipeIo(
            pipe,
            &overlapped,
            bytesRead,
            timeoutMs,
            stopAware);
    }

    CloseHandle(overlapped.hEvent);
    return result;
}

static bool PipeReadWithStop(HANDLE pipe,
                             void* buffer,
                             DWORD bufferBytes,
                             DWORD* bytesRead) {
    return PipeReadBounded(
        pipe,
        buffer,
        bufferBytes,
        bytesRead,
        kPipeTimeoutMs,
        true);
}

static bool PipeWriteBounded(HANDLE pipe,
                             const void* buffer,
                             DWORD bufferBytes,
                             DWORD* bytesWritten,
                             DWORD timeoutMs,
                             bool stopAware) {
    OVERLAPPED overlapped{};
    overlapped.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!overlapped.hEvent) {
        return false;
    }

    BOOL written = WriteFile(
        pipe,
        buffer,
        bufferBytes,
        bytesWritten,
        &overlapped);
    bool result = false;
    if (written) {
        result = true;
    } else if (GetLastError() == ERROR_IO_PENDING) {
        result = WaitForPipeIo(
            pipe,
            &overlapped,
            bytesWritten,
            timeoutMs,
            stopAware);
    }

    CloseHandle(overlapped.hEvent);
    return result;
}

static bool PipeWriteWithStop(HANDLE pipe,
                              const void* buffer,
                              DWORD bufferBytes,
                              DWORD* bytesWritten) {
    return PipeWriteBounded(
        pipe,
        buffer,
        bufferBytes,
        bytesWritten,
        kPipeTimeoutMs,
        true);
}

static bool WaitForPipeClient(HANDLE pipe) {
    OVERLAPPED overlapped{};
    overlapped.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!overlapped.hEvent) {
        return false;
    }

    BOOL connected = ConnectNamedPipe(pipe, &overlapped);
    DWORD error = connected ? ERROR_SUCCESS : GetLastError();
    bool result = false;

    if (connected || error == ERROR_PIPE_CONNECTED) {
        result = true;
    } else if (error == ERROR_IO_PENDING) {
        DWORD transferred = 0;
        result = WaitForPipeIo(
            pipe,
            &overlapped,
            &transferred,
            INFINITE,
            true);
    }

    CloseHandle(overlapped.hEvent);
    return result;
}

static bool IsNullTerminated(const WCHAR* value, size_t chars) {
    return value && chars != 0 && value[chars - 1] == L'\0';
}

static bool ValidateUIAccessRequest(const UIAccessRequest* request,
                                    UIAccessResponse* response) {
    if (request->size != sizeof(*request) ||
        !IsNullTerminated(request->exe, ARRAYSIZE(request->exe)) ||
        !IsNullTerminated(
            request->currentDirectory,
            ARRAYSIZE(request->currentDirectory)) ||
        !IsNullTerminated(
            request->commandLine,
            ARRAYSIZE(request->commandLine)) ||
        request->exe[0] == L'\0') {
        SetResponseError(
            response,
            L"Invalid or unterminated pipe request.",
            ERROR_INVALID_DATA);
        return false;
    }

    bool validFlags =
        request->flags == 0 ||
        request->flags == kRequestFlagPatchCurrentProcessToken ||
        request->flags == kRequestFlagPatchTargetProcessToken ||
        request->flags == kRequestFlagCreateTargetProcess;
    if (!validFlags) {
        SetResponseError(
            response,
            L"Pipe request contains an unsupported flag combination.",
            ERROR_INVALID_PARAMETER);
        return false;
    }

    if (request->flags == kRequestFlagPatchTargetProcessToken) {
        if (!request->targetPid) {
            SetResponseError(
                response,
                L"Target PID missing for token patch request.",
                ERROR_INVALID_PARAMETER);
            return false;
        }
    } else if (request->targetPid) {
        SetResponseError(
            response,
            L"Target PID is only valid for a target-token patch request.",
            ERROR_INVALID_PARAMETER);
        return false;
    }

    bool createsProcess =
        request->flags == 0 ||
        request->flags == kRequestFlagCreateTargetProcess;
    if (createsProcess && !RequestEnvironmentIsValid(request)) {
        SetResponseError(
            response,
            L"Pipe request contains an invalid environment block.",
            ERROR_INVALID_DATA);
        return false;
    }

    if ((request->creationFlags & ~kAllowedProxiedCreationFlags) != 0 ||
        (request->startupFlags & ~STARTF_USESHOWWINDOW) != 0) {
        SetResponseError(
            response,
            L"Pipe request contains process-creation semantics the broker cannot preserve.",
            ERROR_NOT_SUPPORTED);
        return false;
    }

    return true;
}

static bool RequestPathMatchesClient(DWORD clientPid,
                                     PCWSTR requestedPath,
                                     UIAccessResponse* response) {
    HANDLE process = OpenProcess(
        PROCESS_QUERY_LIMITED_INFORMATION,
        FALSE,
        clientPid);
    if (!process) {
        SetResponseError(
            response,
            L"Could not open the pipe client for image-path verification.",
            GetLastError());
        return false;
    }

    std::wstring actualPath;
    bool queried = QueryProcessPath(process, &actualPath);
    DWORD queryError = GetLastError();
    CloseHandle(process);
    if (!queried) {
        SetResponseError(
            response,
            L"Could not query the pipe client image path.",
            queryError);
        return false;
    }

    std::wstring normalizedActual =
        NormalizeTargetPathForMatch(actualPath);
    std::wstring normalizedRequested =
        NormalizeTargetPathForMatch(requestedPath);
    if (normalizedActual.empty() || normalizedRequested.empty() ||
        _wcsicmp(normalizedActual.c_str(), normalizedRequested.c_str()) != 0) {
        SetResponseError(
            response,
            L"Requested path does not match the pipe client image.",
            ERROR_ACCESS_DENIED);
        return false;
    }
    return true;
}

static DWORD WINAPI PipeServerThread(LPVOID) {
    ModLog(L"[Always UIAccess] Service pipe started: %s", kPipeName);

    HANDLE pipe = INVALID_HANDLE_VALUE;
    bool isFirstInstance = true;
    while (WaitForSingleObject(g_stopEvent, 0) != WAIT_OBJECT_0) {
        if (pipe == INVALID_HANDLE_VALUE) {
            pipe = CreateServerPipe(isFirstInstance);
            if (pipe == INVALID_HANDLE_VALUE) {
                DWORD err = GetLastError();
                ModLog(L"[Always UIAccess] CreateNamedPipeW failed: %u", err);
                if (isFirstInstance && err == ERROR_ACCESS_DENIED) {
                    ModLog(L"[Always UIAccess] Pipe already exists or is squatted; refusing to join an existing instance.");
                    break;
                }
                WaitForSingleObject(g_stopEvent, 1000);
                continue;
            }
            isFirstInstance = false;
        }

        if (!WaitForPipeClient(pipe)) {
            if (WaitForSingleObject(g_stopEvent, 0) == WAIT_OBJECT_0) {
                CloseHandle(pipe);
                pipe = INVALID_HANDLE_VALUE;
                break;
            }
            HANDLE nextPipe = CreateServerPipe(false);
            CloseHandle(pipe);
            pipe = nextPipe;
            continue;
        }

        // Create the next listening pipe instance before closing the current
        // connected instance so the pipe name never drops to zero instances.
        HANDLE nextPipe = INVALID_HANDLE_VALUE;
        if (WaitForSingleObject(g_stopEvent, 0) != WAIT_OBJECT_0) {
            nextPipe = CreateServerPipe(false);
        }

        auto request = std::make_unique<UIAccessRequest>();
        UIAccessResponse response{};
        response.size = sizeof(response);

        DWORD bytesRead = 0;
        BOOL readOk = PipeReadWithStop(
            pipe,
            request.get(),
            sizeof(*request),
            &bytesRead);

        ULONG clientPid = 0;
        bool requestReady = false;
        if (!readOk) {
            SetResponseError(
                &response,
                L"Could not read the pipe request.",
                GetLastError());
        } else if (bytesRead != sizeof(*request)) {
            SetResponseError(
                &response,
                L"Pipe request has an unexpected size.",
                ERROR_INVALID_DATA);
        } else if (ValidateUIAccessRequest(request.get(), &response)) {
            if (!g_GetNamedPipeClientProcessId ||
                !g_GetNamedPipeClientProcessId(pipe, &clientPid)) {
                SetResponseError(
                    &response,
                    L"Could not identify the pipe client.",
                    GetLastError());
            } else {
                requestReady = true;
            }
        }

        HANDLE createdProcess = nullptr;
        if (requestReady) {
            SettingsSnapshot settings = GetSettingsSnapshot();
            if (request->flags & kRequestFlagCreateTargetProcess) {
                ModLog(L"[Always UIAccess] Hook-host target creation request from PID %u: %s",
                       clientPid,
                       request->exe);
                if (VerifyTrustedHookHostClient(clientPid, &response)) {
                    CreateUIAccessTargetProcessForClient(
                        clientPid,
                        request.get(),
                        *settings,
                        &response,
                        &createdProcess);
                }
            } else if (request->flags & kRequestFlagPatchTargetProcessToken) {
                DWORD targetPid = request->targetPid;
                ModLog(L"[Always UIAccess] Early target token patch request from PID %u for PID %u: %s",
                       clientPid,
                       targetPid,
                       request->exe);

                if (targetPid) {
                    if (VerifyTrustedHookHostClient(clientPid, &response)) {
                        PatchClientProcessTokenUIAccess(
                            targetPid,
                            request->exe,
                            *settings,
                            &response,
                            clientPid);
                    }
                } else {
                    SetResponseError(&response,
                                     L"Target PID missing for token patch request.",
                                     ERROR_INVALID_PARAMETER);
                }
            } else if (request->flags & kRequestFlagPatchCurrentProcessToken) {
                ModLog(L"[Always UIAccess] In-place token patch request from PID %u: %s",
                       clientPid,
                       request->exe);
                if (VerifyTrustedHookHostClient(clientPid, &response)) {
                    PatchClientProcessTokenUIAccess(
                        clientPid,
                        request->exe,
                        *settings,
                        &response);
                }
            } else {
                ModLog(L"[Always UIAccess] Relaunch request from PID %u: %s",
                       clientPid,
                       request->exe);
                if (VerifyTrustedHookHostClient(clientPid, &response) &&
                    RequestPathMatchesClient(
                        clientPid,
                        request->exe,
                        &response)) {
                    CreateUIAccessProcessForClient(
                        clientPid,
                        request.get(),
                        *settings,
                        &response,
                        &createdProcess);
                }
            }
        }

        DWORD bytesWritten = 0;
        BOOL writeOk = PipeWriteWithStop(
            pipe,
            &response,
            sizeof(response),
            &bytesWritten);
        if ((!writeOk || bytesWritten != sizeof(response)) &&
            response.success) {
            if (createdProcess) {
                TerminateProcess(createdProcess, ERROR_BROKEN_PIPE);
            }
            if (clientPid) {
                CloseDuplicatedHandleInClient(
                    clientPid,
                    response.processHandle);
                CloseDuplicatedHandleInClient(
                    clientPid,
                    response.threadHandle);
            }
        }
        if (createdProcess) {
            CloseHandle(createdProcess);
        }
        DisconnectNamedPipe(pipe);
        CloseHandle(pipe);
        pipe = nextPipe;
    }

    if (pipe != INVALID_HANDLE_VALUE) {
        CloseHandle(pipe);
    }

    ModLog(L"[Always UIAccess] Service pipe stopped.");
    return 0;
}

static bool SendUIAccessRequest(DWORD flags,
                                  DWORD targetPid,
                                  PCWSTR targetExeForLog,
                                  DWORD creationFlags,
                                  const STARTUPINFOW* startupInfo,
                                  LPCWSTR currentDirectoryOverride,
                                  LPCWSTR commandLineOverride,
                                  LPCWSTR environmentOverride,
                                  UIAccessResponse* response) {
    auto request = std::make_unique<UIAccessRequest>();
    request->size = sizeof(*request);
    request->flags = flags;
    request->targetPid = targetPid;
    request->creationFlags =
        creationFlags & ~CREATE_UNICODE_ENVIRONMENT;
    request->errorMode = GetErrorMode();
    if (startupInfo) {
        request->startupFlags = startupInfo->dwFlags;
        request->startupShowWindow = startupInfo->wShowWindow;
    }

    if (targetExeForLog && *targetExeForLog) {
        if (!CopyRequestString(
                request->exe,
                ARRAYSIZE(request->exe),
                targetExeForLog,
                L"Executable path",
                response)) {
            return false;
        }
    } else {
        std::wstring currentProcessPath;
        if (!QueryCurrentProcessPath(&currentProcessPath) ||
            !CopyRequestString(
                request->exe,
                ARRAYSIZE(request->exe),
                currentProcessPath.c_str(),
                L"Executable path",
                response)) {
            if (response->win32Error == 0) {
                SetResponseError(response,
                                 L"GetModuleFileNameW failed.",
                                 GetLastError());
            }
            return false;
        }
    }

    if (currentDirectoryOverride && *currentDirectoryOverride) {
        if (!CopyRequestString(
                request->currentDirectory,
                ARRAYSIZE(request->currentDirectory),
                currentDirectoryOverride,
                L"Current directory",
                response)) {
            return false;
        }
    } else {
        std::wstring currentDirectory;
        if (!QueryCurrentDirectoryPath(&currentDirectory) ||
            !CopyRequestString(
                request->currentDirectory,
                ARRAYSIZE(request->currentDirectory),
                currentDirectory.c_str(),
                L"Current directory",
                response)) {
            if (response->win32Error == 0) {
                SetResponseError(
                    response,
                    L"GetCurrentDirectoryW failed.",
                    GetLastError());
            }
            return false;
        }
    }

    if (commandLineOverride) {
        if (!CopyRequestString(
                request->commandLine,
                ARRAYSIZE(request->commandLine),
                commandLineOverride,
                L"Command line",
                response)) {
            return false;
        }
    } else if (flags & kRequestFlagCreateTargetProcess) {
        request->commandLine[0] = L'\0';
    } else {
        if (!CopyRequestString(
                request->commandLine,
                ARRAYSIZE(request->commandLine),
                GetCommandLineW(),
                L"Command line",
                response)) {
            return false;
        }
    }

    bool createsProcess =
        flags == 0 || flags == kRequestFlagCreateTargetProcess;
    if (createsProcess) {
        if (environmentOverride &&
            (creationFlags & CREATE_UNICODE_ENVIRONMENT) == 0) {
            SetResponseError(
                response,
                L"ANSI custom environment blocks cannot be proxied safely.",
                ERROR_NOT_SUPPORTED);
            return false;
        }
        if (!CopyEnvironmentToRequest(
                environmentOverride,
                request.get(),
                response)) {
            return false;
        }
    }

    HANDLE pipe = INVALID_HANDLE_VALUE;
    DWORD pipeOpenError = ERROR_FILE_NOT_FOUND;
    ULONGLONG pipeOpenStart = GetTickCount64();

    for (;;) {
        pipe = CreateFileW(kPipeName,
                           GENERIC_READ | GENERIC_WRITE,
                           0,
                           nullptr,
                           OPEN_EXISTING,
                           FILE_FLAG_OVERLAPPED | SECURITY_SQOS_PRESENT | SECURITY_ANONYMOUS,
                           nullptr);
        if (pipe != INVALID_HANDLE_VALUE) {
            break;
        }

        pipeOpenError = GetLastError();
        if (pipeOpenError != ERROR_PIPE_BUSY &&
            pipeOpenError != ERROR_FILE_NOT_FOUND) {
            SetResponseError(response, L"CreateFileW(pipe) failed.", pipeOpenError);
            return false;
        }

        ULONGLONG elapsed = GetTickCount64() - pipeOpenStart;
        if (elapsed >= kPipeTimeoutMs) {
            pipeOpenError = ERROR_SEM_TIMEOUT;
            break;
        }

        DWORD remaining = static_cast<DWORD>(kPipeTimeoutMs - elapsed);
        if (pipeOpenError == ERROR_PIPE_BUSY) {
            if (!WaitNamedPipeW(kPipeName, remaining)) {
                DWORD waitError = GetLastError();
                if (waitError != ERROR_SEM_TIMEOUT &&
                    waitError != ERROR_FILE_NOT_FOUND) {
                    SetResponseError(response, L"WaitNamedPipeW failed.", waitError);
                    return false;
                }
                pipeOpenError = waitError;
            }
        } else {
            Sleep((std::min)(remaining, 50UL));
        }
    }

    if (pipe == INVALID_HANDLE_VALUE) {
        SetResponseError(response,
                         L"The Windhawk Always UIAccess service pipe is unavailable.",
                         pipeOpenError);
        return false;
    }

    {
        using GetNamedPipeServerProcessId_t = BOOL(WINAPI*)(HANDLE, PULONG);
        auto pGetServerPid = reinterpret_cast<GetNamedPipeServerProcessId_t>(
            GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "GetNamedPipeServerProcessId"));
        ULONG serverPid = 0;
        bool serverIsSystem = false;
        if (pGetServerPid && pGetServerPid(pipe, &serverPid) && serverPid != 0) {
            HANDLE serverProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, serverPid);
            if (serverProc) {
                HANDLE serverToken = nullptr;
                if (OpenProcessToken(serverProc, TOKEN_QUERY, &serverToken) && serverToken) {
                    DWORD needed = 0;
                    GetTokenInformation(serverToken, TokenUser, nullptr, 0, &needed);
                    if (needed > 0 && needed <= 4096) {
                        std::vector<BYTE> userBuf(needed);
                        if (GetTokenInformation(serverToken, TokenUser, userBuf.data(), needed, &needed)) {
                            const auto* user = reinterpret_cast<const TOKEN_USER*>(userBuf.data());
                            if (user && user->User.Sid) {
                                serverIsSystem = IsWellKnownSid(user->User.Sid, WinLocalSystemSid) != FALSE;
                            }
                        }
                    }
                    CloseHandle(serverToken);
                }
                CloseHandle(serverProc);
            }
        }
        if (!serverIsSystem) {
            CloseHandle(pipe);
            SetResponseError(response,
                             L"Refusing Always UIAccess pipe: server process is not LocalSystem.",
                             ERROR_ACCESS_DENIED);
            return false;
        }
    }

    DWORD mode = PIPE_READMODE_MESSAGE;
    if (!SetNamedPipeHandleState(pipe, &mode, nullptr, nullptr)) {
        DWORD error = GetLastError();
        CloseHandle(pipe);
        SetResponseError(response, L"SetNamedPipeHandleState failed.", error);
        return false;
    }

    DWORD bytesWritten = 0;
    BOOL writeOk = PipeWriteBounded(
        pipe,
        request.get(),
        sizeof(*request),
        &bytesWritten,
        kPipeTimeoutMs,
        false);
    DWORD writeError = writeOk ? ERROR_SUCCESS : GetLastError();

    DWORD bytesRead = 0;
    BOOL readOk = FALSE;
    DWORD readError = ERROR_SUCCESS;
    if (writeOk && bytesWritten == sizeof(*request)) {
        readOk = PipeReadBounded(
            pipe,
            response,
            sizeof(*response),
            &bytesRead,
            kPipeTimeoutMs,
            false);
        if (!readOk) {
            readError = GetLastError();
        }
    }

    CloseHandle(pipe);

    if (!writeOk || bytesWritten != sizeof(*request)) {
        SetResponseError(
            response,
            L"WriteFile(pipe) failed.",
            writeError == ERROR_SUCCESS ? ERROR_WRITE_FAULT : writeError);
        return false;
    }

    if (!readOk || bytesRead != sizeof(*response) || response->size != sizeof(*response)) {
        SetResponseError(
            response,
            L"ReadFile(pipe) failed.",
            readError == ERROR_SUCCESS ? ERROR_INVALID_DATA : readError);
        return false;
    }

    return response->success != FALSE;
}

static bool SendRelaunchRequest(UIAccessResponse* response) {
    return SendUIAccessRequest(
        0, 0, nullptr, 0, nullptr, nullptr, nullptr, nullptr, response);
}

static bool SendPatchCurrentProcessTokenRequest(UIAccessResponse* response) {
    return SendUIAccessRequest(kRequestFlagPatchCurrentProcessToken,
                               0,
                               nullptr,
                               0,
                               nullptr,
                               nullptr,
                               nullptr,
                               nullptr,
                               response);
}

static bool SendPatchTargetProcessTokenRequest(DWORD targetPid,
                                               PCWSTR targetExeForLog,
                                               UIAccessResponse* response) {
    return SendUIAccessRequest(kRequestFlagPatchTargetProcessToken,
                               targetPid,
                               targetExeForLog,
                               0,
                               nullptr,
                               nullptr,
                               nullptr,
                               nullptr,
                               response);
}


static bool SendCreateTargetProcessRequest(PCWSTR targetExe,
                                           DWORD creationFlags,
                                            const STARTUPINFOW* startupInfo,
                                            LPCWSTR currentDirectory,
                                            LPCWSTR commandLine,
                                            LPVOID environment,
                                            UIAccessResponse* response) {
    return SendUIAccessRequest(kRequestFlagCreateTargetProcess,
                               0,
                               targetExe,
                               creationFlags,
                               startupInfo,
                               currentDirectory,
                               commandLine,
                               static_cast<LPCWSTR>(environment),
                               response);
}

static bool RelaunchMarkerIsSet() {
    WCHAR buffer[4]{};
    return GetEnvironmentVariableW(kRelaunchMarkerName,
                                   buffer,
                                   ARRAYSIZE(buffer)) != 0;
}
static bool CommandLineHasChromiumOrElectronSubprocessSwitch(PCWSTR commandLine) {
    if (!commandLine || !*commandLine) {
        return false;
    }

    return wcsstr(commandLine, L" --type=") ||
           wcsstr(commandLine, L"\t--type=") ||
           wcsstr(commandLine, L" --mojo-platform-channel-handle=") ||
           wcsstr(commandLine, L"\t--mojo-platform-channel-handle=") ||
           wcsncmp(commandLine, L"--type=", 7) == 0 ||
           wcsncmp(commandLine, L"--mojo-platform-channel-handle=", 31) == 0;
}

static bool IsChromiumOrElectronSubprocess() {
    return CommandLineHasChromiumOrElectronSubprocessSwitch(GetCommandLineW());
}

static bool BrokerCanPreserveCreateProcessRequest(
    LPSECURITY_ATTRIBUTES processAttributes,
    LPSECURITY_ATTRIBUTES threadAttributes,
    BOOL inheritHandles,
    DWORD creationFlags,
    LPVOID environment,
    const STARTUPINFOW* startupInfo,
    LPPROCESS_INFORMATION processInformation) {
    if (!processInformation || !startupInfo ||
        startupInfo->cb != sizeof(STARTUPINFOW) ||
        processAttributes || threadAttributes || inheritHandles) {
        return false;
    }

    if ((creationFlags &
         ~(kAllowedProxiedCreationFlags | REALTIME_PRIORITY_CLASS |
           CREATE_UNICODE_ENVIRONMENT)) != 0 ||
        (startupInfo->dwFlags & ~STARTF_USESHOWWINDOW) != 0) {
        return false;
    }

    if (environment &&
        (creationFlags & CREATE_UNICODE_ENVIRONMENT) == 0) {
        return false;
    }

    if (startupInfo->lpReserved || startupInfo->lpDesktop ||
        startupInfo->lpTitle || startupInfo->cbReserved2 ||
        startupInfo->lpReserved2) {
        return false;
    }

    BOOL inJob = FALSE;
    if (!IsProcessInJob(GetCurrentProcess(), nullptr, &inJob)) {
        return false;
    }
    if (inJob && (creationFlags & CREATE_BREAKAWAY_FROM_JOB) == 0) {
        return false;
    }

    return true;
}

static BOOL WINAPI CreateProcessW_Hook(
    LPCWSTR lpApplicationName,
    LPWSTR lpCommandLine,
    LPSECURITY_ATTRIBUTES lpProcessAttributes,
    LPSECURITY_ATTRIBUTES lpThreadAttributes,
    BOOL bInheritHandles,
    DWORD dwCreationFlags,
    LPVOID lpEnvironment,
    LPCWSTR lpCurrentDirectory,
    LPSTARTUPINFOW lpStartupInfo,
    LPPROCESS_INFORMATION lpProcessInformation) {
    ActiveCreateProcessGuard activeGuard;
    if (g_hookDrain.IsUnloading()) {
        return g_CreateProcessW_Original(
            lpApplicationName,
            lpCommandLine,
            lpProcessAttributes,
            lpThreadAttributes,
            bInheritHandles,
            dwCreationFlags,
            lpEnvironment,
            lpCurrentDirectory,
            lpStartupInfo,
            lpProcessInformation);
    }
    SettingsSnapshot settings = GetSettingsSnapshot();
    std::wstring targetPath;
    bool targetIsUiAccessListed =
        ResolveCreateProcessTargetPath(lpApplicationName,
                                       lpCommandLine,
                                       &targetPath) &&
        IsPathInTargetAllowlist(targetPath.c_str(), *settings);

    if (targetIsUiAccessListed &&
        settings->skipChromiumElectronSubprocessTargets &&
        CommandLineHasChromiumOrElectronSubprocessSwitch(lpCommandLine)) {
        ModLog(L"[Always UIAccess] Chromium/Electron subprocess target detected in CreateProcessW hook; leaving launch unchanged: %s",
               targetPath.c_str());
        targetIsUiAccessListed = false;
    }

    bool debugCreation =
        (dwCreationFlags & (DEBUG_PROCESS | DEBUG_ONLY_THIS_PROCESS)) != 0;
    bool canUseBrokerCreation =
        targetIsUiAccessListed && !debugCreation &&
        BrokerCanPreserveCreateProcessRequest(
            lpProcessAttributes,
            lpThreadAttributes,
            bInheritHandles,
            dwCreationFlags,
            lpEnvironment,
            lpStartupInfo,
            lpProcessInformation);

    if (canUseBrokerCreation) {
        DWORD brokerCreationFlags = dwCreationFlags;
        if ((brokerCreationFlags & REALTIME_PRIORITY_CLASS) != 0) {
            brokerCreationFlags =
                (brokerCreationFlags & ~REALTIME_PRIORITY_CLASS) |
                HIGH_PRIORITY_CLASS;
        }
        if ((brokerCreationFlags & kPriorityClassFlags) == 0) {
            DWORD priorityClass = GetPriorityClass(GetCurrentProcess());
            if (priorityClass == REALTIME_PRIORITY_CLASS) {
                priorityClass = HIGH_PRIORITY_CLASS;
            }
            if (priorityClass) {
                brokerCreationFlags |=
                    (priorityClass & kAllowedProxiedCreationFlags);
            }
        }

        UIAccessResponse response{};
        if (SendCreateTargetProcessRequest(targetPath.c_str(),
                                           brokerCreationFlags,
                                           lpStartupInfo,
                                           lpCurrentDirectory,
                                           lpCommandLine,
                                           lpEnvironment,
                                           &response)) {
            lpProcessInformation->hProcess =
                reinterpret_cast<HANDLE>(static_cast<ULONG_PTR>(response.processHandle));
            lpProcessInformation->hThread =
                reinterpret_cast<HANDLE>(static_cast<ULONG_PTR>(response.threadHandle));
            lpProcessInformation->dwProcessId = response.pid;
            lpProcessInformation->dwThreadId = response.tid;
            ModLog(L"[Always UIAccess] Intercepted CreateProcessW in PID %u; created UIAccess target PID %u directly: %s",
                   GetCurrentProcessId(),
                   response.pid,
                   targetPath.c_str());
            SetLastError(ERROR_SUCCESS);
            return TRUE;
        }

        ModLog(L"[Always UIAccess] UIAccess target creation failed for %s: %s (win32=%u nt=0x%08X); falling back to normal CreateProcessW",
               targetPath.c_str(),
               response.message[0] ? response.message : L"unknown error",
               response.win32Error,
                static_cast<ULONG>(response.ntStatus));
    }

    const bool patchRequested =
        !debugCreation || settings->patchDebugChildrenEarly;
    bool forceSuspendedForPatch =
        targetIsUiAccessListed &&
        patchRequested &&
        (dwCreationFlags & CREATE_SUSPENDED) == 0;
    DWORD actualCreationFlags = dwCreationFlags;
    if (targetIsUiAccessListed && patchRequested) {
        actualCreationFlags |= CREATE_SUSPENDED;
        if (!canUseBrokerCreation && !debugCreation) {
            ModLog(L"[Always UIAccess] CreateProcessW request uses semantics the direct broker cannot preserve; creating it suspended in the caller and patching the child token instead: %s",
                   targetPath.c_str());
        }
    }

    BOOL result = g_CreateProcessW_Original(lpApplicationName,
                                             lpCommandLine,
                                             lpProcessAttributes,
                                             lpThreadAttributes,
                                             bInheritHandles,
                                             actualCreationFlags,
                                             lpEnvironment,
                                             lpCurrentDirectory,
                                             lpStartupInfo,
                                             lpProcessInformation);

    if (!result || !lpProcessInformation || !targetIsUiAccessListed) {
        return result;
    }

    UIAccessResponse response{};
    if (patchRequested &&
        SendPatchTargetProcessTokenRequest(
            lpProcessInformation->dwProcessId,
            targetPath.c_str(),
            &response)) {
        ModLog(L"[Always UIAccess] Patched child PID %u before returning from CreateProcessW: %s",
               lpProcessInformation->dwProcessId,
               targetPath.c_str());
    } else if (patchRequested) {
        ModLog(L"[Always UIAccess] Failed to patch child PID %u before returning from CreateProcessW: %s (win32=%u nt=0x%08X)",
               lpProcessInformation->dwProcessId,
               response.message[0] ? response.message : L"unknown error",
               response.win32Error,
               static_cast<ULONG>(response.ntStatus));
    }

    if (forceSuspendedForPatch) {
        if (ResumeThread(lpProcessInformation->hThread) == static_cast<DWORD>(-1)) {
            DWORD resumeError = GetLastError();
            TerminateProcess(lpProcessInformation->hProcess, resumeError);
            CloseHandle(lpProcessInformation->hThread);
            CloseHandle(lpProcessInformation->hProcess);
            ZeroMemory(lpProcessInformation, sizeof(*lpProcessInformation));
            SetLastError(resumeError);
            return FALSE;
        }
    }

    return result;
}

static bool InstallCreateProcessHookIfNeeded(
    const SettingsSnapshot& settings,
    bool* newlyInstalled = nullptr,
    void** outHookTarget = nullptr) {
    if (newlyInstalled) {
        *newlyInstalled = false;
    }
    if (outHookTarget) {
        *outHookTarget = nullptr;
    }
    if (g_createProcessHookInstalled) {
        return true;
    }

    HMODULE kernel32 = GetModuleHandleW(L"kernel32.dll");
    if (!kernel32) {
        return false;
    }

    void* createProcessW = reinterpret_cast<void*>(
        GetProcAddress(kernel32, "CreateProcessW"));
    if (!createProcessW) {
        ModLog(L"[Always UIAccess] GetProcAddress(CreateProcessW) failed.");
        return false;
    }

    if (!Wh_SetFunctionHook(createProcessW,
                            reinterpret_cast<void*>(CreateProcessW_Hook),
                            reinterpret_cast<void**>(&g_CreateProcessW_Original))) {
        ModLog(L"[Always UIAccess] Wh_SetFunctionHook(CreateProcessW) failed.");
        return false;
    }

    g_createProcessHookInstalled = true;
    if (newlyInstalled) {
        *newlyInstalled = true;
    }
    if (outHookTarget) {
        *outHookTarget = createProcessW;
    }
    ModLog(L"[Always UIAccess] Installed CreateProcessW hook in PID %u. UIAccess target patterns=%u",
           GetCurrentProcessId(),
           static_cast<unsigned>(settings->uiAccessTargetPatterns.size()));
    return true;
}

// ---------------------------------------------------------------------------
// In-place patched target ZBID_UIACCESS window promotion
// ---------------------------------------------------------------------------
namespace {

constexpr DWORD kZbidUiAccess = 2;

using CreateWindowExW_t = HWND(WINAPI*)(DWORD, LPCWSTR, LPCWSTR, DWORD, int,
                                        int, int, int, HWND, HMENU, HINSTANCE,
                                        LPVOID);
using CreateWindowInBand_t = HWND(WINAPI*)(DWORD, LPCWSTR, LPCWSTR, DWORD, int,
                                           int, int, int, HWND, HMENU, HINSTANCE,
                                           PVOID, DWORD);
using GetWindowBand_t = BOOL(WINAPI*)(HWND, DWORD*);
using DialogBoxIndirectParamW_t = INT_PTR(WINAPI*)(HINSTANCE, LPCDLGTEMPLATEW,
                                                   HWND, DLGPROC, LPARAM);
using CreateDialogIndirectParamW_t = HWND(WINAPI*)(HINSTANCE, LPCDLGTEMPLATEW,
                                                   HWND, DLGPROC, LPARAM);

std::atomic<bool> g_patchedInPlace{false};
bool g_uiAccessBandHooksInstalled = false;
HMODULE g_loadedBandUser32 = nullptr;
CreateWindowExW_t g_CreateWindowExW_Original = nullptr;
CreateWindowInBand_t g_CreateWindowInBand = nullptr;
GetWindowBand_t g_GetWindowBand = nullptr;
DialogBoxIndirectParamW_t g_DialogBoxIndirectParamW_Original = nullptr;
CreateDialogIndirectParamW_t g_CreateDialogIndirectParamW_Original = nullptr;
thread_local bool t_inUiAccessBandHook = false;

SRWLOCK g_uiAccessModelessOwnersLock = SRWLOCK_INIT;
struct UiAccessModelessBandOwnerEntry {
    HWND dialog = nullptr;
    HWND owner = nullptr;
};
std::vector<UiAccessModelessBandOwnerEntry> g_uiAccessModelessBandOwners;

void ReapUiAccessModelessBandOwners(bool destroyAll) {
    std::vector<HWND> toDestroy;
    AcquireSRWLockExclusive(&g_uiAccessModelessOwnersLock);
    for (auto it = g_uiAccessModelessBandOwners.begin();
         it != g_uiAccessModelessBandOwners.end();) {
        if (destroyAll || !IsWindow(it->dialog)) {
            if (it->owner && IsWindow(it->owner)) {
                toDestroy.push_back(it->owner);
            }
            it = g_uiAccessModelessBandOwners.erase(it);
        } else {
            ++it;
        }
    }
    ReleaseSRWLockExclusive(&g_uiAccessModelessOwnersLock);
    for (HWND owner : toDestroy) {
        PostMessageW(owner, WM_CLOSE, 0, 0);
    }
}

struct ScopedBandReentrancyGuard {
    bool& flag;
    explicit ScopedBandReentrancyGuard(bool& f) : flag(f) { flag = true; }
    ~ScopedBandReentrancyGuard() { flag = false; }
};

bool OwnerHasDifferentBand(HWND hWndParent, DWORD targetBand) {
    if (!hWndParent || hWndParent == HWND_MESSAGE ||
        hWndParent == GetDesktopWindow() || !g_GetWindowBand) {
        return false;
    }
    DWORD parentBand = 0;
    return g_GetWindowBand(hWndParent, &parentBand) &&
           parentBand != 0 &&
           parentBand != targetBand;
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
            target = reinterpret_cast<DWORD*>(reinterpret_cast<BYTE*>(words) + 8);
        } else {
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

struct ScopedUiAccessBandOwner {
    HWND hwnd = nullptr;

    explicit ScopedUiAccessBandOwner(bool enable) {
        if (!enable || !g_CreateWindowInBand) {
            return;
        }
        ScopedBandReentrancyGuard guard(t_inUiAccessBandHook);
        hwnd = g_CreateWindowInBand(
            WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
            L"Static", L"", WS_POPUP, 0, 0, 0, 0,
            nullptr, nullptr, nullptr, nullptr, kZbidUiAccess);
    }

    ~ScopedUiAccessBandOwner() {
        if (hwnd) {
            DestroyWindow(hwnd);
            hwnd = nullptr;
        }
    }
};

bool ShouldPromoteInPlaceWindows() {
    if (!g_patchedInPlace.load(std::memory_order_acquire)) {
        return false;
    }
    SettingsSnapshot settings = GetSettingsSnapshot();
    return settings && settings->promoteInPlaceWindowsToUiAccessBand;
}

HWND WINAPI UiAccess_CreateWindowExW_Hook(DWORD dwExStyle,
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
    const bool isTopLevel = (dwStyle & WS_CHILD) == 0 && hWndParent != HWND_MESSAGE;

    if (!hookGuard.IsUnloading() && !t_inUiAccessBandHook && isTopLevel &&
        g_CreateWindowInBand && ShouldPromoteInPlaceWindows() &&
        !OwnerHasDifferentBand(hWndParent, kZbidUiAccess)) {
        ScopedBandReentrancyGuard guard(t_inUiAccessBandHook);
        HWND hwnd = g_CreateWindowInBand(
            dwExStyle | WS_EX_TOPMOST, lpClassName, lpWindowName, dwStyle,
            X, Y, nWidth, nHeight, hWndParent, hMenu, hInstance, lpParam,
            kZbidUiAccess);
        if (hwnd) {
            return hwnd;
        }
    }

    return g_CreateWindowExW_Original(dwExStyle, lpClassName, lpWindowName,
                                      dwStyle, X, Y, nWidth, nHeight,
                                      hWndParent, hMenu, hInstance, lpParam);
}

INT_PTR WINAPI UiAccess_DialogBoxIndirectParamW_Hook(
    HINSTANCE hInstance,
    LPCDLGTEMPLATEW hDialogTemplate,
    HWND hWndParent,
    DLGPROC lpDialogFunc,
    LPARAM dwInitParam) {
    wh_common::ActiveHookGuard hookGuard(g_hookDrain);
    const bool promote = !hookGuard.IsUnloading() && ShouldPromoteInPlaceWindows();
    const bool isUnowned = (!hWndParent || hWndParent == GetDesktopWindow());
    ScopedUiAccessBandOwner bandOwner(promote && isUnowned);
    if (bandOwner.hwnd) {
        hWndParent = bandOwner.hwnd;
    }
    const bool applyTopmost =
        promote && (isUnowned || !OwnerHasDifferentBand(hWndParent, kZbidUiAccess));
    ScopedDlgTemplateTopmost topmostGuard(hDialogTemplate, applyTopmost);
    return g_DialogBoxIndirectParamW_Original(
        hInstance, hDialogTemplate, hWndParent, lpDialogFunc, dwInitParam);
}

HWND WINAPI UiAccess_CreateDialogIndirectParamW_Hook(
    HINSTANCE hInstance,
    LPCDLGTEMPLATEW lpTemplate,
    HWND hWndParent,
    DLGPROC lpDialogFunc,
    LPARAM lParamInit) {
    wh_common::ActiveHookGuard hookGuard(g_hookDrain);
    const bool promote = !hookGuard.IsUnloading() && ShouldPromoteInPlaceWindows();
    const bool isUnowned = (!hWndParent || hWndParent == GetDesktopWindow());
    ReapUiAccessModelessBandOwners(false);

    HWND createdOwner = nullptr;
    if (promote && isUnowned && g_CreateWindowInBand) {
        ScopedBandReentrancyGuard guard(t_inUiAccessBandHook);
        createdOwner = g_CreateWindowInBand(
            WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
            L"Static", L"", WS_POPUP, 0, 0, 0, 0,
            nullptr, nullptr, nullptr, nullptr, kZbidUiAccess);
        if (createdOwner) {
            hWndParent = createdOwner;
        }
    }

    const bool applyTopmost =
        promote && (isUnowned || !OwnerHasDifferentBand(hWndParent, kZbidUiAccess));
    ScopedDlgTemplateTopmost topmostGuard(lpTemplate, applyTopmost);
    HWND hwnd = g_CreateDialogIndirectParamW_Original(
        hInstance, lpTemplate, hWndParent, lpDialogFunc, lParamInit);
    if (createdOwner) {
        if (hwnd) {
            AcquireSRWLockExclusive(&g_uiAccessModelessOwnersLock);
            g_uiAccessModelessBandOwners.push_back({hwnd, createdOwner});
            ReleaseSRWLockExclusive(&g_uiAccessModelessOwnersLock);
        } else {
            DestroyWindow(createdOwner);
        }
    }
    return hwnd;
}

bool InstallUiAccessBandHooksIfNeeded(const SettingsSnapshot& settings) {
    if (g_uiAccessBandHooksInstalled) {
        return true;
    }
    if (!g_patchedInPlace.load(std::memory_order_acquire) ||
        !settings->promoteInPlaceWindowsToUiAccessBand) {
        return false;
    }
    HMODULE hUser32 = GetModuleHandleW(L"user32.dll");
    HMODULE loadedUser32 = nullptr;
    if (!hUser32) {
        loadedUser32 = LoadLibraryExW(L"user32.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        hUser32 = loadedUser32;
    }
    if (!hUser32) {
        return false;
    }
    g_CreateWindowInBand = reinterpret_cast<CreateWindowInBand_t>(
        GetProcAddress(hUser32, "CreateWindowInBand"));
    g_GetWindowBand = reinterpret_cast<GetWindowBand_t>(
        GetProcAddress(hUser32, "GetWindowBand"));
    if (!g_CreateWindowInBand) {
        if (loadedUser32) {
            FreeLibrary(loadedUser32);
        }
        return false;
    }

    bool anyHooked = false;
    if (void* p = reinterpret_cast<void*>(GetProcAddress(hUser32, "CreateWindowExW"))) {
        anyHooked |= Wh_SetFunctionHook(
                         p, reinterpret_cast<void*>(UiAccess_CreateWindowExW_Hook),
                         reinterpret_cast<void**>(&g_CreateWindowExW_Original)) != FALSE;
    }
    if (void* p = reinterpret_cast<void*>(GetProcAddress(hUser32, "DialogBoxIndirectParamW"))) {
        anyHooked |= Wh_SetFunctionHook(
                         p, reinterpret_cast<void*>(UiAccess_DialogBoxIndirectParamW_Hook),
                         reinterpret_cast<void**>(&g_DialogBoxIndirectParamW_Original)) != FALSE;
    }
    if (void* p = reinterpret_cast<void*>(GetProcAddress(hUser32, "CreateDialogIndirectParamW"))) {
        anyHooked |= Wh_SetFunctionHook(
                         p, reinterpret_cast<void*>(UiAccess_CreateDialogIndirectParamW_Hook),
                         reinterpret_cast<void**>(&g_CreateDialogIndirectParamW_Original)) != FALSE;
    }
    if (anyHooked) {
        g_loadedBandUser32 = loadedUser32;
        g_uiAccessBandHooksInstalled = true;
        ModLog(L"[Always UIAccess] Installed ZBID_UIACCESS promotion hooks for in-place patched PID %u.",
               GetCurrentProcessId());
    } else if (loadedUser32) {
        FreeLibrary(loadedUser32);
    }
    return anyHooked;
}

}  // namespace

static bool KeepModLoadedForHooksOrAutoTopmostIfNeeded(
    const SettingsSnapshot& settings) {
    bool keepLoaded = false;

    if (InstallCreateProcessHookIfNeeded(settings)) {
        keepLoaded = true;
    }

    if (InstallUiAccessBandHooksIfNeeded(settings)) {
        keepLoaded = true;
    }

    if (KeepModLoadedForAutoTopmostIfEnabled(settings)) {
        keepLoaded = true;
    }

    return keepLoaded;
}

// ---------------------------------------------------------------------------
// Windhawk Lifecycle
// ---------------------------------------------------------------------------

BOOL Wh_ModInit() {
    g_hookDrain.Reset();
    SettingsSnapshot settings = LoadSettings();

    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    if (ntdll) {
        g_NtSetInformationToken = reinterpret_cast<NtSetInformationToken_t>(
            GetProcAddress(ntdll, "NtSetInformationToken"));
    }

    HMODULE kernel32 = GetModuleHandleW(L"kernel32.dll");
    if (kernel32) {
        g_GetNamedPipeClientProcessId = reinterpret_cast<GetNamedPipeClientProcessId_t>(
            GetProcAddress(kernel32, "GetNamedPipeClientProcessId"));
        g_Wow64DisableWow64FsRedirection = reinterpret_cast<Wow64DisableWow64FsRedirection_t>(
            GetProcAddress(kernel32, "Wow64DisableWow64FsRedirection"));
        g_Wow64RevertWow64FsRedirection = reinterpret_cast<Wow64RevertWow64FsRedirection_t>(
            GetProcAddress(kernel32, "Wow64RevertWow64FsRedirection"));
    }

    if (IsWindhawkServiceProcess()) {
        g_stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (!g_stopEvent) {
            return FALSE;
        }

        g_pipeThread = CreateThread(nullptr, 0, PipeServerThread, nullptr, 0, nullptr);
        if (!g_pipeThread) {
            CloseHandle(g_stopEvent);
            g_stopEvent = nullptr;
            return FALSE;
        }

        LoadFileLoggerSettings();
        g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModInit: file logging active (service)");
        return TRUE;
    }

    if (IsWindhawkProcess()) {
        return FALSE;
    }

    LoadFileLoggerSettings();
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModInit: file logging active");

    std::wstring currentPath;
    bool haveCurrentPath = QueryCurrentProcessPath(&currentPath);
    bool currentProcessIsTarget =
        haveCurrentPath &&
        IsPathInTargetAllowlist(currentPath.c_str(), *settings);

    bool hasUIAccess = CurrentProcessHasUIAccess();
    if (hasUIAccess) {
        SetEnvironmentVariableW(kRelaunchMarkerName, nullptr);
        ModLog(L"[Always UIAccess] Process already has UIAccess.");
        return KeepModLoadedForHooksOrAutoTopmostIfNeeded(settings) ? TRUE
                                                                    : FALSE;
    }

    if (!currentProcessIsTarget) {
        return KeepModLoadedForHooksOrAutoTopmostIfNeeded(settings) ? TRUE
                                                                    : FALSE;
    }

    DWORD currentSessionId = 0;
    if (ProcessIdToSessionId(GetCurrentProcessId(), &currentSessionId) &&
        currentSessionId == 0) {
        ModLog(L"[Always UIAccess] Target process is in non-interactive session 0; skipping UIAccess brokering.");
        return KeepModLoadedForHooksOrAutoTopmostIfNeeded(settings) ? TRUE
                                                                    : FALSE;
    }

    if (settings->skipChromiumElectronSubprocessTargets &&
        IsChromiumOrElectronSubprocess()) {
        ModLog(L"[Always UIAccess] Chromium/Electron subprocess target detected; skipping self-relaunch.");
        return KeepModLoadedForHooksOrAutoTopmostIfNeeded(settings) ? TRUE
                                                                    : FALSE;
    }

    if (IsDebuggerPresent()) {
        UIAccessResponse response{};
        if (SendPatchCurrentProcessTokenRequest(&response) && CurrentProcessHasUIAccess()) {
            g_patchedInPlace.store(true, std::memory_order_release);
            ModLog(L"[Always UIAccess] Debuggee target token patched in-place; continuing without relaunch.");
        } else {
            ModLog(L"[Always UIAccess] Debuggee target detected; in-place token patch failed: %s (win32=%u nt=0x%08X). Continuing without relaunch to avoid breaking the debugger relationship.",
                   response.message[0] ? response.message : L"unknown error",
                   response.win32Error,
                   static_cast<ULONG>(response.ntStatus));
        }
        return KeepModLoadedForHooksOrAutoTopmostIfNeeded(settings) ? TRUE
                                                                    : FALSE;
    }

    if (settings->patchSelfInPlace) {
        UIAccessResponse response{};
        if (SendPatchCurrentProcessTokenRequest(&response) && CurrentProcessHasUIAccess()) {
            g_patchedInPlace.store(true, std::memory_order_release);
            ModLog(L"[Always UIAccess] Target process token patched in-place; continuing without relaunch.");
            return KeepModLoadedForHooksOrAutoTopmostIfNeeded(settings) ? TRUE
                                                                        : FALSE;
        }
        ModLog(L"[Always UIAccess] In-place self-patch failed: %s (win32=%u nt=0x%08X); falling back to relaunch.",
               response.message[0] ? response.message : L"unknown error",
               response.win32Error,
               static_cast<ULONG>(response.ntStatus));
    }

    if (RelaunchMarkerIsSet()) {
        ModLog(L"[Always UIAccess] Relaunch marker is set but UIAccess is absent; leaving target process unchanged.");
        return KeepModLoadedForHooksOrAutoTopmostIfNeeded(settings) ? TRUE
                                                                    : FALSE;
    }

    UIAccessResponse response{};
    if (SendRelaunchRequest(&response)) {
        ModLog(L"[Always UIAccess] Relaunched target as UIAccess PID %u. Exiting original.",
               response.pid);
        ExitProcess(0);
    }

    ModLog(L"[Always UIAccess] Relaunch failed for target process: %s (win32=%u nt=0x%08X)",
           response.message[0] ? response.message : L"unknown error",
           response.win32Error,
           static_cast<ULONG>(response.ntStatus));
    return KeepModLoadedForHooksOrAutoTopmostIfNeeded(settings) ? TRUE
                                                                : FALSE;
}

static SRWLOCK g_hookLifecycleLock = SRWLOCK_INIT;

void Wh_ModSettingsChanged() {
    LoadFileLoggerSettings();
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModSettingsChanged: reloaded file logger settings");
    if (g_hookDrain.IsUnloading()) {
        return;
    }

    SettingsSnapshot settings = LoadSettings();

    if (IsWindhawkProcess()) {
        return;
    }

    AcquireSRWLockExclusive(&g_hookLifecycleLock);
    if (g_hookDrain.IsUnloading()) {
        ReleaseSRWLockExclusive(&g_hookLifecycleLock);
        return;
    }

    bool newlyInstalled = false;
    void* hookTarget = nullptr;
    if (InstallCreateProcessHookIfNeeded(settings, &newlyInstalled,
                                         &hookTarget) &&
        newlyInstalled) {
        if (!Wh_ApplyHookOperations()) {
            ModLog(L"[Always UIAccess] Wh_ApplyHookOperations(CreateProcessW) failed; rolling back hook.");
            if (hookTarget) {
                Wh_RemoveFunctionHook(hookTarget);
            }
            g_createProcessHookInstalled = false;
            g_CreateProcessW_Original = nullptr;
        }
    }
    ReleaseSRWLockExclusive(&g_hookLifecycleLock);

    if (g_hookDrain.IsUnloading()) {
        return;
    }

    // Restart so the worker uses exactly the newly-published duration,
    // interval, and visibility policy instead of retaining a prior generation.
    StopAutoTopmostThread();
    if (!g_hookDrain.IsUnloading() &&
        CurrentProcessHasUIAccess() && settings->autoAlwaysOnTop) {
        StartAutoTopmostThreadIfNeeded(settings);
    }
}

void Wh_ModBeforeUninit() {
    AcquireSRWLockExclusive(&g_hookLifecycleLock);
    g_hookDrain.BeginUnloading();
    ReleaseSRWLockExclusive(&g_hookLifecycleLock);

    if (g_stopEvent) {
        SetEvent(g_stopEvent);
    }

    if (g_autoTopmostStopEvent) {
        SetEvent(g_autoTopmostStopEvent);
    }

    g_hookDrain.DrainAndPin(
        L"Wh_ModBeforeUninit",
        2000,
        reinterpret_cast<const void*>(&Wh_ModBeforeUninit));
}

void Wh_ModUninit() {
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModUninit");
    AcquireSRWLockExclusive(&g_hookLifecycleLock);
    g_hookDrain.BeginUnloading();
    ReleaseSRWLockExclusive(&g_hookLifecycleLock);
    // Drain after Windhawk removes hooks so any in-flight call completes safely.
    const bool drained = g_hookDrain.DrainAndPin(L"[Always UIAccess] Wh_ModUninit");
    ReapUiAccessModelessBandOwners(true);
    AcquireSRWLockExclusive(&g_hookLifecycleLock);
    g_createProcessHookInstalled = false;
    g_CreateProcessW_Original = nullptr;
    if (drained && !g_hookDrain.IsModulePinned()) {
        g_uiAccessBandHooksInstalled = false;
        g_patchedInPlace.store(false, std::memory_order_release);
        g_CreateWindowExW_Original = nullptr;
        g_CreateWindowInBand = nullptr;
        g_GetWindowBand = nullptr;
        g_DialogBoxIndirectParamW_Original = nullptr;
        g_CreateDialogIndirectParamW_Original = nullptr;
        if (g_loadedBandUser32) {
            FreeLibrary(g_loadedBandUser32);
            g_loadedBandUser32 = nullptr;
        }
    }
    ReleaseSRWLockExclusive(&g_hookLifecycleLock);
    StopAutoTopmostThread();

    bool pipeTimedOut = false;
    if (g_pipeThread) {
        if (!g_hookDrain.WaitWorkerOrPin(
                g_pipeThread, 5000, L"[Always UIAccess] pipe thread",
                reinterpret_cast<const void*>(&Wh_ModUninit))) {
            pipeTimedOut = true;
        }
        CloseHandle(g_pipeThread);
        g_pipeThread = nullptr;
    }

    if (g_stopEvent && !pipeTimedOut) {
        CloseHandle(g_stopEvent);
        g_stopEvent = nullptr;
    }
}
