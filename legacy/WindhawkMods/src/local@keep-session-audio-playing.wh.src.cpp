// ==WindhawkMod==
// @id              keep-session-audio-playing
// @name            Keep audio playing in switched-away sessions
// @description     Prevents Windows Audio from muting the previous session when switching users (Windows 7 behavior)
// @version         0.2.0
// @author          Antonomasia
// @github          https://github.com/Antonomasia3rd
// @include         svchost.exe
// @architecture    x86-64
// @compilerOptions -ladvapi32
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# Keep audio playing in switched-away sessions

Since Windows 8 the Windows Audio service mutes every app of the previous console session
when another session becomes the "primary console audio session" (fast user switching):
`TsSessionNewPrimaryConsoleAudioSession` queues `CApplicationManager::MuteAllAppsInSession`
-> `SilenceAndRevokePLMExemption` (the same fade-out primitive used for closed/suspended
WinRT apps) and flags the old session as muted (`TsSessionIdIsMuted`, used by
`CApplicationManager::GetSoundLevel`).

All of that is only armed when `g_MaxSessions <= 1`. The service fills that global once, in
`TS_ServiceStart`, from `WinStationQueryEnforcementCore(0, 0, 1, &g_MaxSessions, 4, &len)`
and falls back to 1 when the call fails. This mod hooks that call (inside the Audiosrv
svchost only) and reports a limit of 2 - the state a multi-session SKU is in: nobody is
flagged muted and no mute work item is queued.

Where the code lives: audiosrv.dll on Windows 8/8.1, AudioSrvPolicyManager.dll on
Windows 10/11 (checked against 10.0.26100.5074).

After enabling the mod, restart the audio service (or reboot) so `TS_ServiceStart` runs
again with the hook in place:

    net stop audiosrv && net start audiosrv

Notes:
* Windhawk must be able to inject into the svchost that hosts Audiosrv. If the
  "Enable svchost.exe mitigation options" policy
  (HKLM\SYSTEM\CurrentControlSet\Control\SCMConfig\EnableSvchostMitigationPolicy) is on,
  code integrity guard refuses non-Microsoft DLLs there and the mod can't load.
* Only the session-switch mute is touched, not the PLM / Connected Standby fade paths.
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
    const bool enabled = Wh_GetIntSetting(L"diagnostics.fileLogging") != 0;
    PCWSTR rawPath = Wh_GetStringSetting(L"diagnostics.fileLogPath");
    std::wstring expandedPath;
    if (rawPath && rawPath[0] != L'\0') {
        const DWORD needed = ExpandEnvironmentStringsW(rawPath, nullptr, 0);
        if (needed > 1) {
            std::wstring buffer(static_cast<size_t>(needed), L'\0');
            const DWORD written =
                ExpandEnvironmentStringsW(rawPath, buffer.data(), needed);
            if (written > 0 && written <= needed) {
                buffer.resize(written - 1);
                expandedPath.swap(buffer);
            }
        }
    }
    if (rawPath) {
        Wh_FreeStringSetting(rawPath);
    }

    constexpr DWORD kMaxFileLogBytes = 2u * 1024u * 1024u;  // 2 MiB
    if (enabled && !expandedPath.empty()) {
        g_fileLogger.Configure(expandedPath, kMaxFileLogBytes);
        g_fileLogger.SetEnabled(true);
    } else {
        g_fileLogger.SetEnabled(false);
        g_fileLogger.ClearPath();
    }
}


#include <cwctype>
#include <cwchar>
#include <string>

// BOOLEAN WinStationQueryEnforcementCore(HANDLE hServer, ULONG, ULONG queryClass,
//                                        PVOID buffer, ULONG bufferSize, PULONG returnLength);
// Signature recovered from the call site in audiosrv!TS_ServiceStart (Win 8.0 / 8.1):
//   rcx = 0, edx = 0, r8d = 1, r9 = &g_MaxSessions, [rsp+0x20] = 4, [rsp+0x28] = &len
using WinStationQueryEnforcementCore_t =
    BOOLEAN(WINAPI*)(HANDLE, ULONG, ULONG, PVOID, ULONG, PULONG);
static WinStationQueryEnforcementCore_t WinStationQueryEnforcementCore_Original;
static HMODULE g_winstaModule = nullptr;
static wh_common::HookDrainState g_hookDrain;

static BOOLEAN WINAPI WinStationQueryEnforcementCore_Hook(HANDLE hServer,
                                                          ULONG arg2,
                                                          ULONG queryClass,
                                                          PVOID buffer,
                                                          ULONG bufferSize,
                                                          PULONG returnLength) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    BOOLEAN ok = WinStationQueryEnforcementCore_Original(
        hServer, arg2, queryClass, buffer, bufferSize, returnLength);

    if (activeGuard.IsUnloading()) {
        return ok;
    }

    // Only the "max sessions" query audiosrv issues: class 1, DWORD output.
    if (queryClass == 1 && bufferSize == sizeof(DWORD) && buffer) {
        DWORD original = ok ? *static_cast<DWORD*>(buffer) : 0;
        if (!ok || original < 2) {
            Wh_Log(L"max sessions query: ok=%d value=%u -> reporting 2", (int)ok,
                   (unsigned)original);
            *static_cast<DWORD*>(buffer) = 2;
            if (returnLength) {
                *returnLength = sizeof(DWORD);
            }
            return TRUE;
        }
    }

    return ok;
}

// Value following `flag` ("-k" / "-s") in a svchost command line, lower-cased and
// unquoted ("" if the flag is absent). Parses tokens across any whitespace.
static std::wstring GetSvchostArg(const std::wstring& commandLine, const wchar_t* flag) {
    size_t i = 0;
    const size_t n = commandLine.size();
    bool expectValue = false;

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

        if (expectValue) {
            return token;
        }
        if (token == flag) {
            expectValue = true;
        }
    }

    return L"";
}

// True if this svchost instance can be verified as hosting Audiosrv.
static bool IsAudioServiceHost() {
    std::wstring commandLine = GetCommandLineW();

    // Split svchost (Windows 10+ with enough RAM): one service per process, "-s <name>".
    std::wstring service = GetSvchostArg(commandLine, L"-s");
    if (!service.empty()) {
        return service == L"audiosrv";
    }

    // Shared host: same "-k <group>" as Audiosrv's configured ImagePath.
    std::wstring imagePath;
    DWORD size = 0;
    LSTATUS status = ERROR_MORE_DATA;
    for (int attempt = 0; attempt < 3 && status == ERROR_MORE_DATA; ++attempt) {
        if (size == 0) {
            status = RegGetValueW(
                HKEY_LOCAL_MACHINE,
                L"SYSTEM\\CurrentControlSet\\Services\\Audiosrv",
                L"ImagePath",
                RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ | RRF_NOEXPAND,
                nullptr, nullptr, &size);
            if (status != ERROR_SUCCESS || size == 0) {
                break;
            }
        }
        imagePath.assign((size + sizeof(WCHAR) - 1) / sizeof(WCHAR) + 1, L'\0');
        DWORD bufBytes = static_cast<DWORD>(imagePath.size() * sizeof(WCHAR));
        status = RegGetValueW(
            HKEY_LOCAL_MACHINE,
            L"SYSTEM\\CurrentControlSet\\Services\\Audiosrv",
            L"ImagePath",
            RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ | RRF_NOEXPAND,
            nullptr, &imagePath[0], &bufBytes);
        if (status == ERROR_MORE_DATA) {
            size = bufBytes;
        }
    }
    if (status != ERROR_SUCCESS || imagePath.empty()) {
        Wh_Log(L"Audiosrv ImagePath not readable (%ld); skipping unverified svchost",
               (long)status);
        return false;
    }
    imagePath.resize(std::wcslen(imagePath.c_str()));

    std::wstring serviceGroup = GetSvchostArg(imagePath, L"-k");
    std::wstring ourGroup = GetSvchostArg(commandLine, L"-k");
    if (serviceGroup.empty() || ourGroup.empty()) {
        return false;
    }

    return serviceGroup == ourGroup;
}

BOOL Wh_ModInit() {
    LoadFileLoggerSettings();
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModInit: file logging active");
    g_hookDrain.Reset();
    if (!IsAudioServiceHost()) {
        return FALSE;
    }

    // audiosrv delay-loads this through ext-ms-win-session-winsta-l1-1-0 (-> winsta.dll).
    // Resolve it ourselves so the export can be hooked before the service starts; the later
    // delay-load resolves to the same (hooked) function.
    HMODULE winsta = LoadLibraryExW(L"ext-ms-win-session-winsta-l1-1-0.dll", nullptr,
                                    LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!winsta) {
        winsta = LoadLibraryExW(L"winsta.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    }
    if (!winsta) {
        Wh_Log(L"loading the winsta apiset / winsta.dll failed: %lu", GetLastError());
        return FALSE;
    }
    g_winstaModule = winsta;

    void* target =
        reinterpret_cast<void*>(GetProcAddress(winsta, "WinStationQueryEnforcementCore"));
    if (!target) {
        Wh_Log(L"WinStationQueryEnforcementCore not exported by winsta.dll");
        FreeLibrary(g_winstaModule);
        g_winstaModule = nullptr;
        return FALSE;
    }

    if (!Wh_SetFunctionHook(
            target, reinterpret_cast<void*>(WinStationQueryEnforcementCore_Hook),
            reinterpret_cast<void**>(&WinStationQueryEnforcementCore_Original))) {
        Wh_Log(L"Wh_SetFunctionHook failed");
        FreeLibrary(g_winstaModule);
        g_winstaModule = nullptr;
        return FALSE;
    }

    Wh_Log(L"hooked, restart Audiosrv (or reboot) for it to take effect");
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
    if (g_winstaModule && !g_hookDrain.IsModulePinned()) {
        FreeLibrary(g_winstaModule);
        g_winstaModule = nullptr;
    }
}
