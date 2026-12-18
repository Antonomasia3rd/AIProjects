#define UNICODE
#define _UNICODE
#define NOMINMAX

#include <windows.h>
#include <wtsapi32.h>
#include <userenv.h>
#include <tlhelp32.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <cwctype>
#include <mutex>
#include <new>
#include <string>
#include <utility>
#include <vector>

#include "../desktop_app_baseline.h"
#include "../release_version.inc"
#include "../privileged_path_trust.h"
#include "service_identity.h"

#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "wtsapi32.lib")
#pragma comment(lib, "userenv.lib")

static const wchar_t* kServiceName = L"SecureDesktopLauncher";
static const wchar_t* kServiceDisplayName = L"Secure Desktop Launcher";

static SERVICE_STATUS_HANDLE gStatusHandle = nullptr;
static SERVICE_STATUS gStatus = {};
static HANDLE gStopEvent = nullptr;
static HANDLE gEnsureWorkersDrainedEvent = nullptr;
static std::atomic<bool> gStopping{ true };
static std::mutex gServiceStatusMutex;
static std::mutex gStopEventMutex;
static std::mutex gEnsureWorkersMutex;
static size_t gEnsureWorkerCount = 0;

struct SessionContext
{
    DWORD id = 0;
    WTS_CONNECTSTATE_CLASS state = WTSDisconnected;
    std::wstring userName;
    std::wstring domain;
    std::wstring account;
};

struct ProgramConfig
{
    std::wstring name;
    bool enabled = true;
    std::wstring path;
    std::wstring arguments;
    std::wstring commandLine;
    std::wstring workingDirectory;
    std::wstring desktop;
    std::vector<std::wstring> includeUsers;
    std::vector<std::wstring> excludeUsers;
    bool preventDuplicate = true;
    bool stopOnServiceStop = true;
    DWORD launchSpacingMs = 3000;
    int showWindow = SW_SHOWNOACTIVATE;
};

struct AppConfig
{
    bool valid = false;
    std::wstring configPath;
    std::wstring desktop = L"WinSta0\\Winlogon";
    DWORD launchSpacingMs = 3000;
    DWORD maxProgramsPerSession = 0;
    bool stopOnServiceStop = true;
    bool startOnServiceStart = true;
    bool startOnConsoleConnect = true;
    bool startOnRemoteConnect = true;
    bool startOnLogon = true;
    bool startOnLock = true;
    bool startOnUnlock = true;
    bool launchDisconnectedSessions = true;
    std::vector<std::wstring> includeUsers;
    std::vector<std::wstring> excludeUsers;
    std::vector<ProgramConfig> programs;
};

struct LaunchedProcessRecord
{
    DWORD pid = 0;
    std::wstring path;
    FILETIME creationTime = {};
    bool stopOnServiceStop = true;
};

static std::mutex gLaunchedProcessesMutex;
static std::vector<LaunchedProcessRecord> gLaunchedProcesses;

static void SetServiceState(
    DWORD state,
    DWORD win32ExitCode = NO_ERROR,
    DWORD waitHint = 0) noexcept
{
    try
    {
        std::lock_guard<std::mutex> lock(gServiceStatusMutex);
        static DWORD checkpoint = 1;
        gStatus.dwCurrentState = state;
        gStatus.dwWin32ExitCode = win32ExitCode;
        gStatus.dwWaitHint = waitHint;
        gStatus.dwControlsAccepted = 0;
        gStatus.dwCheckPoint =
            state == SERVICE_START_PENDING || state == SERVICE_STOP_PENDING
                ? checkpoint++
                : 0;

        if (state == SERVICE_RUNNING) {
            gStatus.dwControlsAccepted =
                SERVICE_ACCEPT_STOP | SERVICE_ACCEPT_SHUTDOWN | SERVICE_ACCEPT_SESSIONCHANGE;
        }

        if (gStatusHandle) {
            if (!SetServiceStatus(gStatusHandle, &gStatus)) {
                OutputDebugStringW(L"SecureDesktopLauncher: SetServiceStatus failed.\n");
            }
        }
    }
    catch (...)
    {
        // Service callbacks must never let a C++ synchronization exception
        // escape across the SCM ABI boundary.
        OutputDebugStringW(L"SecureDesktopLauncher: publishing service status threw an exception.\n");
    }
}

static bool SignalStopEvent() noexcept
{
    try
    {
        std::lock_guard<std::mutex> lock(gStopEventMutex);
        return gStopEvent == nullptr || SetEvent(gStopEvent) != FALSE;
    }
    catch (...)
    {
        OutputDebugStringW(L"SecureDesktopLauncher: signalling the stop event threw an exception.\n");
        return false;
    }
}

static std::wstring Trim(const std::wstring& value)
{
    size_t begin = 0;
    while (begin < value.size() && iswspace(value[begin])) {
        ++begin;
    }

    size_t end = value.size();
    while (end > begin && iswspace(value[end - 1])) {
        --end;
    }

    return value.substr(begin, end - begin);
}

static std::wstring Quote(const std::wstring& value)
{
    return L"\"" + value + L"\"";
}

static std::wstring NormalizePath(std::wstring path)
{
    path = Trim(path);
    if (path.rfind(L"\\\\?\\", 0) == 0) {
        path.erase(0, 4);
    }

    for (wchar_t& ch : path) {
        if (ch == L'/') {
            ch = L'\\';
        }
    }

    return path;
}

static std::wstring BaseName(const std::wstring& path)
{
    size_t pos = path.find_last_of(L"\\/");
    return pos == std::wstring::npos ? path : path.substr(pos + 1);
}

static std::wstring BaseNameWithoutExtension(const std::wstring& path)
{
    std::wstring name = BaseName(path);
    size_t dot = name.find_last_of(L'.');
    if (dot != std::wstring::npos) {
        name.resize(dot);
    }
    return name.empty() ? L"SecureDesktopLauncher" : name;
}

static std::wstring CurrentExePath()
{
    std::vector<wchar_t> buffer(MAX_PATH);
    for (;;) {
        DWORD len = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (len == 0) {
            return L"";
        }
        if (len < buffer.size() - 1) {
            return std::wstring(buffer.data(), len);
        }
        buffer.resize(buffer.size() * 2);
    }
}

static std::wstring DirectoryOf(const std::wstring& path)
{
    size_t pos = path.find_last_of(L"\\/");
    return pos == std::wstring::npos ? L"." : path.substr(0, pos);
}

static std::wstring CombinePath(const std::wstring& left, const std::wstring& right)
{
    if (left.empty()) {
        return right;
    }
    wchar_t last = left[left.size() - 1];
    if (last == L'\\' || last == L'/') {
        return left + right;
    }
    return left + L"\\" + right;
}

static void LogServiceWarning(const std::wstring& message)
{
    std::wstring debugLine = std::wstring(kServiceName) + L": " + message + L"\n";
    OutputDebugStringW(debugLine.c_str());

    // A LocalSystem service must not append through a path-controlled sidecar.
    // The Event Log service owns its storage and therefore cannot be redirected
    // with a reparse point or hard link beside this executable. This project
    // deliberately does not install a registry-backed message resource, so
    // Event Viewer may show its standard unregistered-source wording while the
    // insertion string below remains available in the event details.
    HANDLE eventSource = RegisterEventSourceW(nullptr, kServiceName);
    if (eventSource != nullptr)
    {
        LPCWSTR strings[] = { message.c_str() };
        ReportEventW(
            eventSource,
            EVENTLOG_WARNING_TYPE,
            0,
            0,
            nullptr,
            static_cast<WORD>(ARRAYSIZE(strings)),
            0,
            strings,
            nullptr);
        DeregisterEventSource(eventSource);
    }
}

static void LogServiceWarningNoThrow(const wchar_t* message) noexcept
{
    try {
        LogServiceWarning(message ? message : L"Unknown service error.");
    }
    catch (...) {
        OutputDebugStringW(L"SecureDesktopLauncher: logging failed while handling an exception.\n");
    }
}

static void LogServiceExceptionNoThrow(const wchar_t* context, const std::exception& ex) noexcept
{
    try {
        LogServiceWarning(std::wstring(context ? context : L"Service callback failed: ") +
            aip::Utf8ToWide(ex.what()));
    }
    catch (...) {
        OutputDebugStringW(L"SecureDesktopLauncher: exception reporting failed.\n");
    }
}

static std::wstring FindConfigPath(const std::wstring& exePath)
{
    std::wstring exeDir = DirectoryOf(exePath);
    return CombinePath(exeDir, BaseNameWithoutExtension(exePath) + L".ini");
}

static std::wstring ReadIniString(
    const std::vector<aip::IniSectionData>& document,
    const std::wstring& section,
    const std::wstring& key,
    const std::wstring& defaultValue)
{
    std::wstring value;
    return Trim(aip::ReadIniValueFromDoc(
        document,
        section.c_str(),
        key.c_str(),
        value)
        ? value
        : defaultValue);
}

static bool ReadIniBool(
    const std::vector<aip::IniSectionData>& document,
    const std::wstring& section,
    const std::wstring& key,
    bool defaultValue)
{
    bool value = false;
    return aip::ParseBoolValue(ReadIniString(document, section, key, L""), value)
        ? value
        : defaultValue;
}

static DWORD ReadIniDword(
    const std::vector<aip::IniSectionData>& document,
    const std::wstring& section,
    const std::wstring& key,
    DWORD defaultValue)
{
    std::wstring raw = ReadIniString(document, section, key, L"");
    if (raw.empty()) {
        return defaultValue;
    }

    errno = 0;
    wchar_t* end = nullptr;
    unsigned long long value = wcstoull(raw.c_str(), &end, 10);
    return end != raw.c_str() &&
        end != nullptr &&
        *end == L'\0' &&
        errno != ERANGE &&
        value <= MAXDWORD
        ? static_cast<DWORD>(value)
        : defaultValue;
}

static int ReadIniInt(
    const std::vector<aip::IniSectionData>& document,
    const std::wstring& section,
    const std::wstring& key,
    int defaultValue)
{
    int value = 0;
    return aip::ParseIntValue(ReadIniString(document, section, key, L""), value)
        ? value
        : defaultValue;
}

static std::vector<std::wstring> SplitList(const std::wstring& value)
{
    std::vector<std::wstring> result;
    size_t start = 0;

    while (start <= value.size()) {
        size_t pos = value.find_first_of(L",;", start);
        std::wstring item = Trim(value.substr(start, pos == std::wstring::npos ? pos : pos - start));
        if (!item.empty()) {
            result.push_back(item);
        }
        if (pos == std::wstring::npos) {
            break;
        }
        start = pos + 1;
    }

    return result;
}

static bool WildcardMatchInsensitive(const wchar_t* pattern, const wchar_t* text)
{
    const wchar_t* starPattern = nullptr;
    const wchar_t* starText = nullptr;

    while (*text) {
        if (*pattern == L'*') {
            while (*pattern == L'*') {
                ++pattern;
            }
            starPattern = pattern;
            starText = text;
        } else if (*pattern == L'?' || (*pattern != L'\0' && towlower(*pattern) == towlower(*text))) {
            ++pattern;
            ++text;
        } else if (starPattern != nullptr) {
            pattern = starPattern;
            ++starText;
            text = starText;
        } else {
            return false;
        }
    }

    while (*pattern == L'*') {
        ++pattern;
    }

    return *pattern == L'\0';
}

static bool UserListMatches(const std::vector<std::wstring>& patterns, const SessionContext& session)
{
    for (std::wstring pattern : patterns) {
        pattern = Trim(pattern);
        if (pattern.empty()) {
            continue;
        }

        for (wchar_t& ch : pattern) {
            if (ch == L'/') {
                ch = L'\\';
            }
        }

        if (pattern == L"*") {
            return true;
        }

        std::wstring target;
        if (pattern.find(L'\\') != std::wstring::npos) {
            target = session.account;
        } else if (pattern.find(L'@') != std::wstring::npos) {
            target = session.userName + L"@" + session.domain;
        } else {
            target = session.userName;
        }

        if (!target.empty() && WildcardMatchInsensitive(pattern.c_str(), target.c_str())) {
            return true;
        }
    }

    return false;
}

static bool UserAllowed(
    const SessionContext& session,
    const std::vector<std::wstring>& includeUsers,
    const std::vector<std::wstring>& excludeUsers)
{
    if (!includeUsers.empty() && !UserListMatches(includeUsers, session)) {
        return false;
    }

    if (!excludeUsers.empty() && UserListMatches(excludeUsers, session)) {
        return false;
    }

    return true;
}

static void DoubleTrailingBackslashes(std::wstring& text)
{
    size_t trailing = 0;
    for (size_t i = text.size(); i > 0 && text[i - 1] == L'\\'; --i) {
        ++trailing;
    }
    if (trailing > 0) {
        text.append(trailing, L'\\');
    }
}

static std::wstring SanitizeExpandedToken(
    const std::wstring& value,
    bool inDoubleQuotes,
    bool atTokenStart,
    size_t precedingBackslashes = 0,
    bool followedByQuote = false)
{
    std::wstring sanitized;
    sanitized.reserve(value.size());
    bool hasWhitespace = false;
    for (wchar_t ch : value) {
        if (ch < 0x20 || ch == 0x7F) {
            continue;
        }
        switch (ch) {
        case L'"':
        case L'\'':
        case L'$':
        case L'%':
        case L'^':
        case L'&':
        case L'|':
        case L'<':
        case L'>':
        case L';':
        case L'`':
        case L'!':
        case L'(':
        case L')':
            continue;
        default:
            if (!inDoubleQuotes && atTokenStart && sanitized.empty() && (ch == L'-' || ch == L'/')) {
                continue;
            }
            if (ch == L' ' || ch == L'\t') {
                hasWhitespace = true;
            }
            sanitized.push_back(ch);
            break;
        }
    }
    auto escapeTrailingForFollowingQuote = [&]() {
        bool allBackslashes = true;
        for (wchar_t ch : sanitized) {
            if (ch != L'\\') {
                allBackslashes = false;
                break;
            }
        }
        DoubleTrailingBackslashes(sanitized);
        if (allBackslashes && (precedingBackslashes % 2) != 0) {
            sanitized.push_back(L'\\');
        }
    };
    if (inDoubleQuotes) {
        if (followedByQuote) {
            escapeTrailingForFollowingQuote();
        }
        return sanitized;
    }
    if (hasWhitespace) {
        DoubleTrailingBackslashes(sanitized);
        return Quote(sanitized);
    }
    if (followedByQuote) {
        escapeTrailingForFollowingQuote();
    }
    return sanitized;
}

static std::wstring ExpandTokens(const std::wstring& value, const ProgramConfig& program, const SessionContext& session)
{
    const std::wstring sessionIdText = std::to_wstring(session.id);
    struct TokenEntry
    {
        const wchar_t* name;
        const std::wstring* value;
        bool sanitize;
    };
    const TokenEntry tokens[] = {
        { L"{ProgramName}", &program.name, true },
        { L"{SessionId}", &sessionIdText, false },
        { L"{UserName}", &session.userName, true },
        { L"{Domain}", &session.domain, true },
        { L"{Account}", &session.account, true }
    };

    std::wstring result;
    result.reserve(value.size());
    bool inDoubleQuotes = false;
    size_t consecutiveBackslashes = 0;
    auto appendTrackedChar = [&](wchar_t ch) {
        result.push_back(ch);
        if (ch == L'\\') {
            ++consecutiveBackslashes;
        } else if (ch == L'"') {
            if ((consecutiveBackslashes % 2) == 0) {
                inDoubleQuotes = !inDoubleQuotes;
            }
            consecutiveBackslashes = 0;
        } else {
            consecutiveBackslashes = 0;
        }
    };

    size_t pos = 0;
    while (pos < value.size()) {
        if (value[pos] == L'{') {
            bool matched = false;
            for (const auto& token : tokens) {
                const size_t tokenLen = wcslen(token.name);
                if (value.compare(pos, tokenLen, token.name) == 0) {
                    if (token.sanitize) {
                        const bool atTokenStart = result.empty() || iswspace(result.back()) != 0;
                        size_t afterToken = pos + tokenLen;
                        while (afterToken < value.size() && value[afterToken] == L'\\') {
                            ++afterToken;
                        }
                        const bool followedByQuote = (afterToken < value.size() && value[afterToken] == L'"');
                        const std::wstring expanded = SanitizeExpandedToken(
                            *token.value,
                            inDoubleQuotes,
                            atTokenStart,
                            consecutiveBackslashes,
                            followedByQuote);
                        if (!expanded.empty() && expanded.front() == L'"' && consecutiveBackslashes > 0) {
                            result.append(consecutiveBackslashes, L'\\');
                            consecutiveBackslashes *= 2;
                        }
                        for (wchar_t ch : expanded) {
                            appendTrackedChar(ch);
                        }
                    } else {
                        for (wchar_t ch : *token.value) {
                            appendTrackedChar(ch);
                        }
                    }
                    pos += tokenLen;
                    matched = true;
                    break;
                }
            }
            if (matched) {
                continue;
            }
        }
        appendTrackedChar(value[pos]);
        ++pos;
    }
    return result;
}

static bool EnablePrivilegeOnToken(HANDLE token, const wchar_t* name)
{
    if (!token) {
        return false;
    }

    TOKEN_PRIVILEGES tp = {};
    tp.PrivilegeCount = 1;
    if (!LookupPrivilegeValueW(nullptr, name, &tp.Privileges[0].Luid)) {
        return false;
    }

    tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
    if (!AdjustTokenPrivileges(token, FALSE, &tp, sizeof(tp), nullptr, nullptr)) {
        return false;
    }
    return GetLastError() == ERROR_SUCCESS;
}

struct ScopedLaunchPrivileges
{
    bool impersonating = false;
    aip::UniqueKernelHandle threadToken;

    bool Acquire()
    {
        if (!ImpersonateSelf(SecurityImpersonation)) {
            return false;
        }
        impersonating = true;

        HANDLE rawThreadToken = nullptr;
        if (!OpenThreadToken(
                GetCurrentThread(),
                TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY,
                TRUE,
                &rawThreadToken)) {
            Release();
            return false;
        }
        threadToken.Reset(rawThreadToken);

        if (!EnablePrivilegeOnToken(threadToken.Get(), SE_ASSIGNPRIMARYTOKEN_NAME) ||
            !EnablePrivilegeOnToken(threadToken.Get(), SE_INCREASE_QUOTA_NAME) ||
            !EnablePrivilegeOnToken(threadToken.Get(), SE_TCB_NAME)) {
            Release();
            return false;
        }
        return true;
    }

    void Release() noexcept
    {
        threadToken.Reset();
        if (impersonating) {
            RevertToSelf();
            impersonating = false;
        }
    }

    ~ScopedLaunchPrivileges()
    {
        Release();
    }
};

static bool StripUnneededChildPrivileges(HANDLE token)
{
    if (!token) {
        return false;
    }

    DWORD needed = 0;
    GetTokenInformation(token, TokenPrivileges, nullptr, 0, &needed);
    if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || needed < sizeof(TOKEN_PRIVILEGES)) {
        return false;
    }

    std::vector<BYTE> buffer(needed);
    if (!GetTokenInformation(token, TokenPrivileges, buffer.data(), needed, &needed)) {
        return false;
    }

    LUID changeNotifyLuid = {};
    const bool keepChangeNotify =
        LookupPrivilegeValueW(nullptr, SE_CHANGE_NOTIFY_NAME, &changeNotifyLuid) != FALSE;

    TOKEN_PRIVILEGES* privileges = reinterpret_cast<TOKEN_PRIVILEGES*>(buffer.data());
    std::vector<LUID_AND_ATTRIBUTES> toRemove;
    toRemove.reserve(privileges->PrivilegeCount);
    for (DWORD i = 0; i < privileges->PrivilegeCount; ++i) {
        const LUID& luid = privileges->Privileges[i].Luid;
        if (keepChangeNotify &&
            luid.LowPart == changeNotifyLuid.LowPart &&
            luid.HighPart == changeNotifyLuid.HighPart) {
            continue;
        }
        LUID_AND_ATTRIBUTES entry = {};
        entry.Luid = luid;
        entry.Attributes = SE_PRIVILEGE_REMOVED;
        toRemove.push_back(entry);
    }
    if (toRemove.empty()) {
        return true;
    }

    const size_t removeBytes =
        sizeof(DWORD) + toRemove.size() * sizeof(LUID_AND_ATTRIBUTES);
    std::vector<BYTE> removeBuffer(removeBytes);
    TOKEN_PRIVILEGES* removeTp = reinterpret_cast<TOKEN_PRIVILEGES*>(removeBuffer.data());
    removeTp->PrivilegeCount = static_cast<DWORD>(toRemove.size());
    std::memcpy(
        removeTp->Privileges,
        toRemove.data(),
        toRemove.size() * sizeof(LUID_AND_ATTRIBUTES));

    if (!AdjustTokenPrivileges(
            token,
            FALSE,
            removeTp,
            static_cast<DWORD>(removeBuffer.size()),
            nullptr,
            nullptr)) {
        return false;
    }
    DWORD err = GetLastError();
    return err == ERROR_SUCCESS || err == ERROR_NOT_ALL_ASSIGNED;
}

static bool IsLocalSystemProcess(DWORD pid)
{
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process) {
        return false;
    }

    HANDLE token = nullptr;
    if (!OpenProcessToken(process, TOKEN_QUERY, &token)) {
        CloseHandle(process);
        return false;
    }

    DWORD needed = 0;
    bool result = false;
    if (!GetTokenInformation(token, TokenUser, nullptr, 0, &needed) &&
        GetLastError() == ERROR_INSUFFICIENT_BUFFER &&
        needed > 0) {
        std::vector<BYTE> userBuffer(needed);
        if (GetTokenInformation(token, TokenUser, userBuffer.data(), needed, &needed)) {
            BYTE systemSidBuffer[SECURITY_MAX_SID_SIZE] = {};
            DWORD systemSidSize = sizeof(systemSidBuffer);
            if (CreateWellKnownSid(WinLocalSystemSid, nullptr, systemSidBuffer, &systemSidSize)) {
                auto tokenUser = reinterpret_cast<TOKEN_USER*>(userBuffer.data());
                result = EqualSid(tokenUser->User.Sid, systemSidBuffer) != FALSE;
            }
        }
    }

    CloseHandle(token);
    CloseHandle(process);
    return result;
}

static bool ProcessPathEquals(DWORD pid, const std::wstring& expectedPath)
{
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process) {
        return false;
    }

    std::vector<wchar_t> path(32768);
    DWORD pathLen = static_cast<DWORD>(path.size());
    bool result = false;

    if (QueryFullProcessImageNameW(process, 0, path.data(), &pathLen)) {
        std::wstring actual = NormalizePath(std::wstring(path.data(), pathLen));
        std::wstring expected = NormalizePath(expectedPath);
        result = _wcsicmp(actual.c_str(), expected.c_str()) == 0;
    }

    CloseHandle(process);
    return result;
}

static bool TryGetProcessCreationTime(HANDLE process, FILETIME& creationTime)
{
    FILETIME exitTime = {};
    FILETIME kernelTime = {};
    FILETIME userTime = {};
    return GetProcessTimes(process, &creationTime, &exitTime, &kernelTime, &userTime) != FALSE;
}

static bool FileTimeEquals(const FILETIME& left, const FILETIME& right)
{
    return left.dwLowDateTime == right.dwLowDateTime &&
        left.dwHighDateTime == right.dwHighDateTime;
}

static bool TrackedProcessIsStillRunning(
    const LaunchedProcessRecord& record) noexcept
{
    aip::UniqueKernelHandle process(OpenProcess(
        SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION,
        FALSE,
        record.pid));
    if (!process || WaitForSingleObject(process.Get(), 0) != WAIT_TIMEOUT)
    {
        return false;
    }

    FILETIME creationTime = {};
    return TryGetProcessCreationTime(process.Get(), creationTime) &&
        FileTimeEquals(creationTime, record.creationTime);
}

static bool RecordLaunchedProcess(
    const ProgramConfig& program,
    const PROCESS_INFORMATION& pi) noexcept
{
    if (!pi.hProcess || pi.dwProcessId == 0)
    {
        return false;
    }

    try {
        LaunchedProcessRecord record;
        record.pid = pi.dwProcessId;
        record.path = program.path;
        record.stopOnServiceStop = program.stopOnServiceStop;
        if (!TryGetProcessCreationTime(pi.hProcess, record.creationTime))
        {
            LogServiceWarningNoThrow(L"Could not read process creation time for a launched process.");
            return false;
        }

        std::lock_guard<std::mutex> lock(gLaunchedProcessesMutex);
        // Keep shutdown work proportional to live children rather than service
        // uptime. PID reuse is rejected using the recorded creation time.
        auto existing = gLaunchedProcesses.begin();
        while (existing != gLaunchedProcesses.end())
        {
            if (!TrackedProcessIsStillRunning(*existing))
            {
                existing = gLaunchedProcesses.erase(existing);
            }
            else
            {
                ++existing;
            }
        }
        gLaunchedProcesses.push_back(record);
        return true;
    }
    catch (const std::exception& ex) {
        LogServiceExceptionNoThrow(L"Could not record a launched process: ", ex);
    }
    catch (...) {
        LogServiceWarningNoThrow(L"Could not record a launched process due to an unknown exception.");
    }
    return false;
}

static bool ConfiguredProgramAlreadyRunningInSession(const ProgramConfig& program, DWORD sessionId)
{
    if (!program.preventDuplicate) {
        return false;
    }

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) {
        return false;
    }

    PROCESSENTRY32W pe = {};
    pe.dwSize = sizeof(pe);
    std::wstring expectedBaseName = BaseName(program.path);
    bool found = false;

    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, expectedBaseName.c_str()) != 0) {
                continue;
            }

            DWORD processSessionId = 0;
            if (!ProcessIdToSessionId(pe.th32ProcessID, &processSessionId) || processSessionId != sessionId) {
                continue;
            }

            if (IsLocalSystemProcess(pe.th32ProcessID) && ProcessPathEquals(pe.th32ProcessID, program.path)) {
                found = true;
                break;
            }
        } while (Process32NextW(snap, &pe));
    }

    CloseHandle(snap);
    return found;
}

static std::wstring QuerySessionString(DWORD sessionId, WTS_INFO_CLASS infoClass)
{
    LPWSTR value = nullptr;
    DWORD bytes = 0;
    std::wstring result;

    if (WTSQuerySessionInformationW(WTS_CURRENT_SERVER_HANDLE, sessionId, infoClass, &value, &bytes) && value) {
        result.assign(value);
    }

    if (value) {
        WTSFreeMemory(value);
    }

    return result;
}

static SessionContext GetSessionContext(DWORD sessionId, WTS_CONNECTSTATE_CLASS fallbackState = WTSDisconnected)
{
    SessionContext session;
    session.id = sessionId;
    session.state = fallbackState;

    LPWSTR stateBuffer = nullptr;
    DWORD stateBytes = 0;
    if (WTSQuerySessionInformationW(
            WTS_CURRENT_SERVER_HANDLE,
            sessionId,
            WTSConnectState,
            &stateBuffer,
            &stateBytes) &&
        stateBuffer &&
        stateBytes >= sizeof(WTS_CONNECTSTATE_CLASS)) {
        session.state = *reinterpret_cast<WTS_CONNECTSTATE_CLASS*>(stateBuffer);
    }
    if (stateBuffer) {
        WTSFreeMemory(stateBuffer);
    }

    session.userName = QuerySessionString(sessionId, WTSUserName);
    session.domain = QuerySessionString(sessionId, WTSDomainName);

    if (!session.userName.empty() && !session.domain.empty()) {
        session.account = session.domain + L"\\" + session.userName;
    } else {
        session.account = session.userName;
    }

    return session;
}

static bool ReadPinnedIniDocument(HANDLE file, std::vector<aip::IniSectionData>& doc)
{
    doc.clear();
    if (file == nullptr || file == INVALID_HANDLE_VALUE)
    {
        SetLastError(ERROR_INVALID_HANDLE);
        return false;
    }
    LARGE_INTEGER zero = {};
    if (!SetFilePointerEx(file, zero, nullptr, FILE_BEGIN))
    {
        return false;
    }
    LARGE_INTEGER fileSize = {};
    if (!GetFileSizeEx(file, &fileSize))
    {
        return false;
    }
    if (fileSize.QuadPart < 0 || static_cast<unsigned long long>(fileSize.QuadPart) > aip::kMaxIniFileBytes)
    {
        SetLastError(ERROR_FILE_TOO_LARGE);
        return false;
    }

    std::vector<BYTE> bytes;
    bytes.reserve(static_cast<size_t>(fileSize.QuadPart));
    BYTE buffer[8192];
    for (;;)
    {
        DWORD read = 0;
        if (!ReadFile(file, buffer, sizeof(buffer), &read, nullptr))
        {
            return false;
        }
        if (read == 0)
        {
            break;
        }
        if (read > aip::kMaxIniFileBytes - bytes.size())
        {
            SetLastError(ERROR_FILE_TOO_LARGE);
            return false;
        }
        bytes.insert(bytes.end(), buffer, buffer + read);
    }

    std::wstring text;
    if (!aip::DecodeTextBytes(bytes, text))
    {
        SetLastError(ERROR_NO_UNICODE_TRANSLATION);
        return false;
    }
    doc = aip::ParseIniDocument(text);
    return true;
}

static AppConfig LoadConfig()
{
    AppConfig config;
    std::wstring validationError;
    aip::PrivilegedPathPin serviceExecutable;
    if (!aip::OpenPinnedProtectedFile(
        CurrentExePath(),
        aip::PrivilegedRootPolicy::ProgramFilesOnly,
        L"service executable",
        serviceExecutable,
        validationError))
    {
        LogServiceWarning(L"Refusing to load configuration: " + validationError);
        return config;
    }
    config.configPath = FindConfigPath(serviceExecutable.finalPath);
    aip::PrivilegedPathPin configFile;
    if (!aip::OpenPinnedProtectedFile(
        config.configPath,
        aip::PrivilegedRootPolicy::ProgramFilesOnly,
        L"service configuration",
        configFile,
        validationError,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE))
    {
        LogServiceWarning(L"Refusing to load configuration: " + validationError);
        return config;
    }
    config.configPath = configFile.finalPath;

    std::vector<aip::IniSectionData> document;
    HANDLE pinnedConfigHandle = configFile.handles.empty() ? INVALID_HANDLE_VALUE : configFile.handles.back().Get();
    if (!ReadPinnedIniDocument(pinnedConfigHandle, document))
    {
        LogServiceWarning(
            L"Could not parse configuration file: " +
            config.configPath +
            L" (error " +
            std::to_wstring(GetLastError()) +
            L")");
        return config;
    }

    const std::wstring general = L"General";
    config.desktop = ReadIniString(document, general, L"Desktop", config.desktop);
    if (!aip::EqualsI(config.desktop, L"WinSta0\\Winlogon"))
    {
        LogServiceWarning(L"Rejected unsupported General Desktop setting: " + config.desktop);
        return config;
    }
    config.launchSpacingMs = ReadIniDword(document, general, L"LaunchSpacingMs", config.launchSpacingMs);
    config.maxProgramsPerSession = ReadIniDword(document, general, L"MaxProgramsPerSession", 0);
    config.stopOnServiceStop = ReadIniBool(document, general, L"StopOnServiceStop", true);
    config.startOnServiceStart = ReadIniBool(document, general, L"StartOnServiceStart", true);
    config.startOnConsoleConnect = ReadIniBool(document, general, L"StartOnConsoleConnect", true);
    config.startOnRemoteConnect = ReadIniBool(document, general, L"StartOnRemoteConnect", true);
    config.startOnLogon = ReadIniBool(document, general, L"StartOnLogon", true);
    config.startOnLock = ReadIniBool(document, general, L"StartOnLock", true);
    config.startOnUnlock = ReadIniBool(document, general, L"StartOnUnlock", true);
    config.launchDisconnectedSessions = ReadIniBool(document, general, L"LaunchDisconnectedSessions", true);
    config.includeUsers = SplitList(ReadIniString(document, general, L"IncludeUsers", L""));
    config.excludeUsers = SplitList(ReadIniString(document, general, L"ExcludeUsers", L""));

    bool invalidProgramSection = false;
    for (const aip::IniSectionData& sectionData : document) {
        const std::wstring& section = sectionData.name;
        const std::wstring prefix = L"Program:";
        if (!aip::StartsWithI(section, prefix.c_str())) {
            continue;
        }

        ProgramConfig program;
        program.name = section.substr(prefix.size());
        program.enabled = ReadIniBool(document, section, L"Enabled", true);
        if (!program.enabled)
        {
            continue;
        }
        program.path = ReadIniString(document, section, L"Path", L"");
        program.arguments = ReadIniString(document, section, L"Arguments", L"");
        program.commandLine = ReadIniString(document, section, L"CommandLine", L"");
        program.workingDirectory = ReadIniString(
            document,
            section,
            L"WorkingDirectory",
            program.path.empty() ? L"" : DirectoryOf(program.path));
        program.desktop = ReadIniString(document, section, L"Desktop", config.desktop);
        if (program.desktop.empty())
        {
            program.desktop = config.desktop;
        }
        if (!aip::EqualsI(program.desktop, L"WinSta0\\Winlogon"))
        {
            LogServiceWarning(
                L"Rejected unsupported Desktop setting for program " + program.name + L": " + program.desktop);
            invalidProgramSection = true;
            continue;
        }
        program.includeUsers = SplitList(ReadIniString(document, section, L"IncludeUsers", L""));
        program.excludeUsers = SplitList(ReadIniString(document, section, L"ExcludeUsers", L""));
        program.preventDuplicate = ReadIniBool(document, section, L"PreventDuplicate", true);
        program.stopOnServiceStop = ReadIniBool(
            document,
            section,
            L"StopOnServiceStop",
            config.stopOnServiceStop);
        program.launchSpacingMs = ReadIniDword(document, section, L"LaunchSpacingMs", config.launchSpacingMs);
        program.showWindow = ReadIniInt(document, section, L"ShowWindow", SW_SHOWNOACTIVATE);

        aip::PrivilegedPathPin targetFile;
        aip::PrivilegedPathPin workingDirectory;
        validationError.clear();
        bool validPath = false;
        if (program.path.empty()) {
            validationError = L"Missing required Path setting for program section: " + section;
        } else {
            validPath = aip::OpenPinnedProtectedFile(
                program.path,
                aip::PrivilegedRootPolicy::WindowsOrProgramFiles,
                L"configured LocalSystem launch target",
                targetFile,
                validationError);
        }
        bool validWorkingDirectory = !validPath ||
            program.workingDirectory.empty() ||
            aip::OpenPinnedProtectedDirectory(
                program.workingDirectory,
                aip::PrivilegedRootPolicy::WindowsOrProgramFiles,
                L"configured LocalSystem working directory",
                workingDirectory,
                validationError);

        if (!program.name.empty() && validPath && validWorkingDirectory) {
            program.path = targetFile.finalPath;
            if (!program.workingDirectory.empty()) {
                program.workingDirectory = workingDirectory.finalPath;
            }
            config.programs.push_back(program);
        } else if (!program.name.empty()) {
            invalidProgramSection = true;
            if (!validationError.empty()) {
                LogServiceWarning(validationError);
            }
            LogServiceWarning(L"Skipped invalid program section: " + section);
        } else {
            invalidProgramSection = true;
            LogServiceWarning(L"Skipped a program section with an empty name: " + section);
        }
    }

    config.valid = !invalidProgramSection;
    return config;
}

static bool LaunchProgramOnDesktop(const AppConfig& config, const ProgramConfig& program, const SessionContext& session)
{
    if (gStopping.load() ||
        session.id == 0 ||
        session.id == 0xFFFFFFFF ||
        !program.enabled ||
        program.path.empty()) {
        return false;
    }

    if (!UserAllowed(session, config.includeUsers, config.excludeUsers) ||
        !UserAllowed(session, program.includeUsers, program.excludeUsers)) {
        return false;
    }

    static CRITICAL_SECTION launchLock;
    static INIT_ONCE launchLockOnce = INIT_ONCE_STATIC_INIT;
    if (!InitOnceExecuteOnce(
        &launchLockOnce,
        [](PINIT_ONCE, PVOID, PVOID*) -> BOOL {
            InitializeCriticalSection(&launchLock);
            return TRUE;
        },
        nullptr,
        nullptr)) {
        LogServiceWarningNoThrow(L"Could not initialize the process-launch lock.");
        return false;
    }

    BOOL ok = FALSE;
    DWORD spacingMs = 0;
    {
        aip::CriticalSectionLock lock(launchLock);

        if (gStopping.load()) {
            return false;
        }

    if (ConfiguredProgramAlreadyRunningInSession(program, session.id)) {
        return true;
    }

    // Re-open and pin every path immediately before the privileged launch.
    // The handles deny write/delete sharing until CreateProcessAsUserW has
    // consumed the canonical paths, closing the validate-then-replace race.
    std::wstring validationError;
    aip::PrivilegedPathPin targetFile;
    if (!aip::OpenPinnedProtectedFile(
        program.path,
        aip::PrivilegedRootPolicy::WindowsOrProgramFiles,
        L"LocalSystem launch target",
        targetFile,
        validationError))
    {
        LogServiceWarning(validationError);
        return false;
    }
    aip::PrivilegedPathPin workingDirectoryPin;
    if (!program.workingDirectory.empty() &&
        !aip::OpenPinnedProtectedDirectory(
            program.workingDirectory,
            aip::PrivilegedRootPolicy::WindowsOrProgramFiles,
            L"LocalSystem working directory",
            workingDirectoryPin,
            validationError))
    {
        LogServiceWarning(validationError);
        return false;
    }

    ProgramConfig verifiedProgram = program;
    verifiedProgram.path = targetFile.finalPath;
    if (!verifiedProgram.workingDirectory.empty())
    {
        verifiedProgram.workingDirectory = workingDirectoryPin.finalPath;
    }

    ScopedLaunchPrivileges launchPrivileges;
    if (!launchPrivileges.Acquire()) {
        LogServiceWarning(L"Could not enable required token privileges for session " + std::to_wstring(session.id));
        return false;
    }

    HANDLE rawSelfToken = nullptr;
    if (!OpenProcessToken(
            GetCurrentProcess(),
            TOKEN_DUPLICATE | TOKEN_ASSIGN_PRIMARY | TOKEN_QUERY |
                TOKEN_ADJUST_DEFAULT | TOKEN_ADJUST_SESSIONID | TOKEN_ADJUST_PRIVILEGES,
            &rawSelfToken)) {
        return false;
    }
    aip::UniqueKernelHandle selfToken(rawSelfToken);

    HANDLE rawPrimaryToken = nullptr;
    if (!DuplicateTokenEx(
            selfToken.Get(),
            MAXIMUM_ALLOWED,
            nullptr,
            SecurityImpersonation,
            TokenPrimary,
            &rawPrimaryToken)) {
        return false;
    }
    aip::UniqueKernelHandle primaryToken(rawPrimaryToken);

    if (!StripUnneededChildPrivileges(primaryToken.Get())) {
        LogServiceWarning(L"Could not strip unneeded privileges on child token for session " + std::to_wstring(session.id));
        return false;
    }

    DWORD tokenSessionId = session.id;
    if (!SetTokenInformation(primaryToken.Get(), TokenSessionId, &tokenSessionId, sizeof(tokenSessionId))) {
        return false;
    }

    struct EnvironmentBlockGuard
    {
        LPVOID value = nullptr;
        ~EnvironmentBlockGuard()
        {
            if (value) {
                DestroyEnvironmentBlock(value);
            }
        }
    } environment;
    if (!CreateEnvironmentBlock(&environment.value, primaryToken.Get(), FALSE)) {
        LogServiceWarning(L"Could not create environment block for session " + std::to_wstring(session.id));
        return false;
    }

    std::wstring desktop = verifiedProgram.desktop.empty() ? config.desktop : verifiedProgram.desktop;
    if (!aip::EqualsI(desktop, L"WinSta0\\Winlogon")) {
        LogServiceWarning(L"Refused to launch program on unsupported desktop: " + desktop);
        return false;
    }

    STARTUPINFOW si = {};
    si.cb = sizeof(si);
    si.lpDesktop = const_cast<LPWSTR>(desktop.c_str());
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = static_cast<WORD>(verifiedProgram.showWindow);

    PROCESS_INFORMATION pi = {};
    std::wstring commandLine;
    if (!verifiedProgram.commandLine.empty()) {
        commandLine = ExpandTokens(verifiedProgram.commandLine, verifiedProgram, session);
    } else {
        commandLine = Quote(verifiedProgram.path);
        std::wstring args = ExpandTokens(verifiedProgram.arguments, verifiedProgram, session);
        if (!args.empty()) {
            commandLine += L" " + args;
        }
    }

    // Use the pinned, trust-validated working directory directly without
    // post-validation token expansion.
    const std::wstring& workingDirectory = verifiedProgram.workingDirectory;
    DWORD creationFlags = CREATE_UNICODE_ENVIRONMENT | CREATE_NEW_PROCESS_GROUP;
        ok = CreateProcessAsUserW(
            primaryToken.Get(),
            verifiedProgram.path.c_str(),
            commandLine.empty() ? nullptr : &commandLine[0],
            nullptr,
            nullptr,
            FALSE,
            creationFlags,
            environment.value,
            workingDirectory.empty() ? nullptr : workingDirectory.c_str(),
            &si,
            &pi);

        aip::UniqueKernelHandle process(pi.hProcess);
        aip::UniqueKernelHandle thread(pi.hThread);
        if (ok && verifiedProgram.stopOnServiceStop &&
            !RecordLaunchedProcess(verifiedProgram, pi)) {
            LogServiceWarningNoThrow(
                L"Terminating a launched process because its shutdown identity could not be recorded.");
            if (!TerminateProcess(pi.hProcess, ERROR_GEN_FAILURE))
            {
                LogServiceWarningNoThrow(
                    L"Could not terminate the untracked LocalSystem process after a tracking failure.");
            }
            ok = FALSE;
        }
        spacingMs = (std::min<DWORD>)(verifiedProgram.launchSpacingMs, 60000);
    }

    if (ok && spacingMs > 0 && !gStopping.load()) {
        HANDLE stopEvent = nullptr;
        {
            std::lock_guard<std::mutex> lock(gStopEventMutex);
            stopEvent = gStopEvent;
        }
        if (stopEvent != nullptr) {
            DWORD wait = WaitForSingleObject(stopEvent, spacingMs);
            if (wait == WAIT_FAILED) {
                LogServiceWarningNoThrow(L"Waiting between configured program launches failed.");
            }
        } else {
            Sleep(spacingMs);
        }
    }

    return ok != FALSE;
}

static bool ShouldHandleSessionEvent(const AppConfig& config, DWORD eventType);

static void EnsureProgramsForSessionWithConfig(
    const AppConfig& config,
    DWORD sessionId,
    WTS_CONNECTSTATE_CLASS fallbackState = WTSDisconnected,
    bool hasSessionEvent = false,
    DWORD sessionEventType = 0)
{
    if (gStopping.load() || sessionId == 0 || sessionId == 0xFFFFFFFF || !config.valid) {
        return;
    }
    if (hasSessionEvent && !ShouldHandleSessionEvent(config, sessionEventType)) {
        return;
    }
    SessionContext session = GetSessionContext(sessionId, fallbackState);

    if (!UserAllowed(session, config.includeUsers, config.excludeUsers)) {
        return;
    }

    DWORD startedOrPresent = 0;
    for (const ProgramConfig& program : config.programs) {
        if (gStopping.load()) {
            break;
        }
        if (config.maxProgramsPerSession > 0 && startedOrPresent >= config.maxProgramsPerSession) {
            break;
        }

        if (LaunchProgramOnDesktop(config, program, session)) {
            ++startedOrPresent;
        }
    }
}

static void EnsureProgramsForSession(
    DWORD sessionId,
    WTS_CONNECTSTATE_CLASS fallbackState = WTSDisconnected,
    bool hasSessionEvent = false,
    DWORD sessionEventType = 0)
{
    if (gStopping.load() || sessionId == 0 || sessionId == 0xFFFFFFFF) {
        return;
    }

    AppConfig config = LoadConfig();
    if (!config.valid) {
        return;
    }
    EnsureProgramsForSessionWithConfig(config, sessionId, fallbackState, hasSessionEvent, sessionEventType);
}

static void StopConfiguredProcesses()
{
    constexpr ULONGLONG kChildShutdownDeadlineMs = 10000;
    const ULONGLONG started = GetTickCount64();
    bool timedOut = false;
    bool terminateFailed = false;
    bool waitFailed = false;

    std::vector<LaunchedProcessRecord> targets;
    {
        std::lock_guard<std::mutex> lock(gLaunchedProcessesMutex);
        // Workers have already drained and gStopping prevents new launches.
        // Swap is constant-time and avoids an unbounded copy before the stop
        // deadline starts being enforced.
        targets.swap(gLaunchedProcesses);
    }

    std::vector<aip::UniqueKernelHandle> terminatedProcesses;
    for (const LaunchedProcessRecord& target : targets) {
        if (GetTickCount64() - started >= kChildShutdownDeadlineMs)
        {
            timedOut = true;
            break;
        }
        if (!target.stopOnServiceStop ||
            !IsLocalSystemProcess(target.pid) ||
            !ProcessPathEquals(target.pid, target.path)) {
            continue;
        }

        aip::UniqueKernelHandle process(OpenProcess(
            PROCESS_TERMINATE | PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE,
            FALSE,
            target.pid));
        if (!process) {
            continue;
        }

        FILETIME creationTime = {};
        if (!TryGetProcessCreationTime(process.Get(), creationTime) ||
            !FileTimeEquals(creationTime, target.creationTime)) {
            continue;
        }

        if (!TerminateProcess(process.Get(), 0)) {
            terminateFailed = true;
            continue;
        }
        terminatedProcesses.push_back(std::move(process));
    }

    // Terminate every eligible child first, then share the same deadline across
    // validation, termination, and all waits. This prevents either many stale
    // records or N live children from extending the advertised stop deadline.
    for (aip::UniqueKernelHandle& process : terminatedProcesses)
    {
        if (timedOut)
        {
            break;
        }
        for (;;)
        {
            ULONGLONG elapsed = GetTickCount64() - started;
            if (elapsed >= kChildShutdownDeadlineMs)
            {
                timedOut = true;
                break;
            }
            DWORD waitMs = static_cast<DWORD>((std::min)(
                kChildShutdownDeadlineMs - elapsed,
                static_cast<ULONGLONG>(1000)));
            DWORD wait = WaitForSingleObject(process.Get(), waitMs);
            if (wait == WAIT_OBJECT_0)
            {
                break;
            }
            if (wait == WAIT_FAILED)
            {
                waitFailed = true;
                break;
            }
            SetServiceState(
                SERVICE_STOP_PENDING,
                NO_ERROR,
                static_cast<DWORD>(kChildShutdownDeadlineMs - elapsed));
        }
    }

    // Keep diagnostics constant in count after the deadline; per-record Event
    // Log writes could otherwise make a timed-out stop unbounded again.
    if (timedOut)
    {
        LogServiceWarningNoThrow(
            L"Timed out while validating, terminating, or waiting for configured processes during service shutdown.");
    }
    if (terminateFailed)
    {
        LogServiceWarningNoThrow(
            L"One or more configured processes could not be terminated during service shutdown.");
    }
    if (waitFailed)
    {
        LogServiceWarningNoThrow(
            L"One or more configured process waits failed during service shutdown.");
    }
}

static bool ShouldLaunchState(const AppConfig& config, WTS_CONNECTSTATE_CLASS state)
{
    switch (state) {
    case WTSActive:
    case WTSConnected:
    case WTSConnectQuery:
    case WTSShadow:
        return true;
    case WTSDisconnected:
        return config.launchDisconnectedSessions;
    default:
        return false;
    }
}

static void ReconcileSessions()
{
    if (gStopping.load()) {
        return;
    }

    AppConfig config = LoadConfig();
    if (!config.valid) {
        return;
    }
    if (!config.startOnServiceStart) {
        return;
    }

    const DWORD consoleSession = WTSGetActiveConsoleSessionId();
    bool consoleSessionProcessed = false;
    PWTS_SESSION_INFOW sessions = nullptr;
    DWORD count = 0;
    if (WTSEnumerateSessionsW(WTS_CURRENT_SERVER_HANDLE, 0, 1, &sessions, &count)) {
        for (DWORD i = 0; i < count; ++i) {
            if (sessions[i].SessionId == consoleSession) {
                consoleSessionProcessed = true;
            }
            if (!ShouldLaunchState(config, sessions[i].State)) {
                continue;
            }
            EnsureProgramsForSessionWithConfig(config, sessions[i].SessionId, sessions[i].State);
        }
        WTSFreeMemory(sessions);
    }

    if (consoleSession != 0xFFFFFFFF && !consoleSessionProcessed) {
        EnsureProgramsForSessionWithConfig(config, consoleSession, WTSActive);
    }
}

static void CompleteEnsureWorker()
{
    std::lock_guard<std::mutex> lock(gEnsureWorkersMutex);
    if (gEnsureWorkerCount > 0) {
        --gEnsureWorkerCount;
    }
    if (gEnsureWorkerCount == 0 && gEnsureWorkersDrainedEvent) {
        if (!SetEvent(gEnsureWorkersDrainedEvent)) {
            LogServiceWarningNoThrow(L"Could not signal the worker-drained event.");
        }
    }
}

struct EnsureRequest
{
    DWORD sessionId = 0;
    DWORD eventType = 0;
    bool hasEventType = false;
};

static DWORD WINAPI EnsureWorker(void* ctx)
{
    auto* request = reinterpret_cast<EnsureRequest*>(ctx);
    EnsureRequest localRequest = *request;
    delete request;
    try {
        if (!gStopping.load()) {
            EnsureProgramsForSession(
                localRequest.sessionId,
                WTSDisconnected,
                localRequest.hasEventType,
                localRequest.eventType);
        }
    }
    catch (const std::exception& ex) {
        LogServiceExceptionNoThrow(L"Session worker failed: ", ex);
    }
    catch (...) {
        LogServiceWarningNoThrow(L"Session worker failed with an unknown exception.");
    }
    CompleteEnsureWorker();
    return 0;
}

static void QueueEnsure(DWORD sessionId, DWORD eventType = 0, bool hasEventType = false)
{
    if (gStopping.load()) {
        return;
    }

    auto* request = new (std::nothrow) EnsureRequest{ sessionId, eventType, hasEventType };
    if (!request) {
        LogServiceWarningNoThrow(L"Could not allocate a session worker request.");
        return;
    }
    {
        std::lock_guard<std::mutex> lock(gEnsureWorkersMutex);
        if (gStopping.load()) {
            delete request;
            return;
        }
        if (gEnsureWorkerCount == 0 && gEnsureWorkersDrainedEvent) {
            if (!ResetEvent(gEnsureWorkersDrainedEvent)) {
                LogServiceWarningNoThrow(L"Could not reset the worker-drained event.");
                delete request;
                return;
            }
        }
        ++gEnsureWorkerCount;
    }

    if (!QueueUserWorkItem(EnsureWorker, request, WT_EXECUTEDEFAULT)) {
        delete request;
        CompleteEnsureWorker();
    }
}

static bool WaitForEnsureWorkersToDrain()
{
    constexpr ULONGLONG kWorkerDrainDeadlineMs = 15000ULL;
    const ULONGLONG started = GetTickCount64();
    for (;;) {
        {
            std::lock_guard<std::mutex> lock(gEnsureWorkersMutex);
            if (gEnsureWorkerCount == 0) {
                return true;
            }
        }

        if (GetTickCount64() - started >= kWorkerDrainDeadlineMs) {
            LogServiceWarningNoThrow(L"Timed out waiting for session ensure workers to drain during service shutdown.");
            return false;
        }

        DWORD wait = WaitForSingleObject(gEnsureWorkersDrainedEvent, 1000);
        if (wait == WAIT_FAILED) {
            LogServiceWarningNoThrow(L"Waiting for session workers failed; polling worker state.");
            Sleep(100);
        }
        else if (wait == WAIT_OBJECT_0) {
            // A stale signal must not bypass the protected worker count.
            Sleep(10);
        }
        SetServiceState(SERVICE_STOP_PENDING, NO_ERROR, 10000);
    }
}

static bool ShouldHandleSessionEvent(const AppConfig& config, DWORD eventType)
{
    switch (eventType) {
    case WTS_CONSOLE_CONNECT:
        return config.startOnConsoleConnect;
    case WTS_REMOTE_CONNECT:
        return config.startOnRemoteConnect;
    case WTS_SESSION_LOGON:
        return config.startOnLogon;
    case WTS_SESSION_LOCK:
        return config.startOnLock;
    case WTS_SESSION_UNLOCK:
        return config.startOnUnlock;
    default:
        return false;
    }
}

static DWORD WINAPI ServiceHandlerEx(DWORD control, DWORD eventType, LPVOID eventData, LPVOID)
{
    try {
        switch (control) {
        case SERVICE_CONTROL_STOP:
        case SERVICE_CONTROL_SHUTDOWN:
            gStopping.store(true);
            SetServiceState(SERVICE_STOP_PENDING, NO_ERROR, 10000);
            if (!SignalStopEvent()) {
                LogServiceWarningNoThrow(L"Could not signal the service stop event.");
            }
            return NO_ERROR;

        case SERVICE_CONTROL_SESSIONCHANGE:
            if (eventData) {
                switch (eventType) {
                case WTS_CONSOLE_CONNECT:
                case WTS_REMOTE_CONNECT:
                case WTS_SESSION_LOGON:
                case WTS_SESSION_LOCK:
                case WTS_SESSION_UNLOCK: {
                    auto* notice = reinterpret_cast<WTSSESSION_NOTIFICATION*>(eventData);
                    QueueEnsure(notice->dwSessionId, eventType, true);
                    break;
                }
                default:
                    break;
                }
            }
            return NO_ERROR;

        default:
            return NO_ERROR;
        }
    }
    catch (const std::exception& ex) {
        LogServiceExceptionNoThrow(L"Service control handler failed: ", ex);
    }
    catch (...) {
        LogServiceWarningNoThrow(L"Service control handler failed with an unknown exception.");
    }
    return ERROR_UNHANDLED_EXCEPTION;
}

static void CloseServiceEventsNoThrow() noexcept
{
    bool workersStillActive = false;
    try
    {
        std::lock_guard<std::mutex> lock(gEnsureWorkersMutex);
        workersStillActive = gEnsureWorkerCount > 0;
        if (!workersStillActive && gEnsureWorkersDrainedEvent != nullptr)
        {
            CloseHandle(gEnsureWorkersDrainedEvent);
            gEnsureWorkersDrainedEvent = nullptr;
        }
    }
    catch (...)
    {
        workersStillActive = true;
    }
    try
    {
        std::lock_guard<std::mutex> lock(gStopEventMutex);
        if (!workersStillActive && gStopEvent != nullptr)
        {
            CloseHandle(gStopEvent);
            gStopEvent = nullptr;
        }
    }
    catch (...)
    {
        // The process is leaving ServiceMain; do not let cleanup escape the
        // service callback if locking itself reports a runtime failure.
    }
}

static void WINAPI ServiceMain(DWORD, LPWSTR*)
{
    gStatusHandle = RegisterServiceCtrlHandlerExW(kServiceName, ServiceHandlerEx, nullptr);
    if (!gStatusHandle) {
        return;
    }

    aip::PrivilegedPathPin serviceExecutable;
    try
    {
        gStatus.dwServiceType = SERVICE_WIN32_OWN_PROCESS;
        SetServiceState(SERVICE_START_PENDING, NO_ERROR, 3000);

        std::wstring validationError;
        if (!aip::OpenPinnedProtectedFile(
            CurrentExePath(),
            aip::PrivilegedRootPolicy::ProgramFilesOnly,
            L"service executable",
            serviceExecutable,
            validationError))
        {
            LogServiceWarning(L"Service startup refused: " + validationError);
            SetServiceState(SERVICE_STOPPED, ERROR_ACCESS_DENIED);
            return;
        }
        if (!IsLocalSystemProcess(GetCurrentProcessId()))
        {
            LogServiceWarning(L"Service startup refused because the configured service account is not LocalSystem.");
            SetServiceState(SERVICE_STOPPED, ERROR_ACCESS_DENIED);
            return;
        }
        const std::wstring configPath = FindConfigPath(serviceExecutable.finalPath);
        {
            aip::PrivilegedPathPin serviceConfiguration;
            if (!aip::OpenPinnedProtectedFile(
                configPath,
                aip::PrivilegedRootPolicy::ProgramFilesOnly,
                L"service configuration",
                serviceConfiguration,
                validationError,
                FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE))
            {
                LogServiceWarning(L"Service startup refused: " + validationError);
                SetServiceState(SERVICE_STOPPED, ERROR_ACCESS_DENIED);
                return;
            }
        }

        AppConfig initialConfig = LoadConfig();
        if (!initialConfig.valid)
        {
            LogServiceWarning(L"Service startup refused because the configuration is invalid.");
            SetServiceState(SERVICE_STOPPED, ERROR_INVALID_DATA);
            return;
        }

        {
            std::lock_guard<std::mutex> lock(gStopEventMutex);
            gStopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        }
        if (!gStopEvent) {
            SetServiceState(SERVICE_STOPPED, GetLastError());
            return;
        }
        gEnsureWorkersDrainedEvent = CreateEventW(nullptr, TRUE, TRUE, nullptr);
        if (!gEnsureWorkersDrainedEvent) {
            DWORD error = GetLastError();
            CloseServiceEventsNoThrow();
            SetServiceState(SERVICE_STOPPED, error);
            return;
        }
    }
    catch (const std::exception& ex)
    {
        CloseServiceEventsNoThrow();
        LogServiceExceptionNoThrow(L"Service initialization failed: ", ex);
        SetServiceState(SERVICE_STOPPED, ERROR_UNHANDLED_EXCEPTION);
        return;
    }
    catch (...)
    {
        CloseServiceEventsNoThrow();
        LogServiceWarningNoThrow(L"Service initialization failed with an unknown exception.");
        SetServiceState(SERVICE_STOPPED, ERROR_UNHANDLED_EXCEPTION);
        return;
    }

    gStopping.store(false);
    SetServiceState(SERVICE_RUNNING);
    DWORD serviceError = NO_ERROR;
    try {
        ReconcileSessions();

        DWORD stopWait = WaitForSingleObject(gStopEvent, INFINITE);
        if (stopWait != WAIT_OBJECT_0) {
            serviceError = stopWait == WAIT_FAILED ? GetLastError() : ERROR_GEN_FAILURE;
            if (serviceError == ERROR_SUCCESS) {
                serviceError = ERROR_GEN_FAILURE;
            }
            LogServiceWarningNoThrow(L"Waiting for the service stop event failed.");
        }
    }
    catch (const std::exception& ex) {
        serviceError = ERROR_UNHANDLED_EXCEPTION;
        LogServiceExceptionNoThrow(L"Service main loop failed: ", ex);
    }
    catch (...) {
        serviceError = ERROR_UNHANDLED_EXCEPTION;
        LogServiceWarningNoThrow(L"Service main loop failed with an unknown exception.");
    }

    gStopping.store(true);
    SetServiceState(SERVICE_STOP_PENDING, NO_ERROR, 10000);
    bool workersDrained = false;
    try {
        workersDrained = WaitForEnsureWorkersToDrain();
        StopConfiguredProcesses();
    }
    catch (const std::exception& ex) {
        serviceError = ERROR_UNHANDLED_EXCEPTION;
        LogServiceExceptionNoThrow(L"Service shutdown cleanup failed: ", ex);
    }
    catch (...) {
        serviceError = ERROR_UNHANDLED_EXCEPTION;
        LogServiceWarningNoThrow(L"Service shutdown cleanup failed with an unknown exception.");
    }

    if (!workersDrained) {
        try {
            std::lock_guard<std::mutex> lock(gEnsureWorkersMutex);
            workersDrained = (gEnsureWorkerCount == 0);
        }
        catch (...) {
            workersDrained = false;
        }
    }
    if (workersDrained) {
        CloseServiceEventsNoThrow();
    }
    SetServiceState(SERVICE_STOPPED, serviceError);
    if (!workersDrained) {
        std::_Exit(serviceError == NO_ERROR ? 0 : 1);
    }
}

static int InstallService()
{
    aip::PrivilegedPathPin serviceExecutable;
    aip::PrivilegedPathPin serviceConfiguration;
    std::wstring validationError;
    if (!aip::OpenPinnedProtectedFile(
        CurrentExePath(),
        aip::PrivilegedRootPolicy::ProgramFilesOnly,
        L"service executable",
        serviceExecutable,
        validationError))
    {
        std::fwprintf(stderr, L"SecureDesktopLauncher install refused: %ls\n", validationError.c_str());
        return 1;
    }
    const std::wstring configPath = FindConfigPath(serviceExecutable.finalPath);
    if (!aip::OpenPinnedProtectedFile(
        configPath,
        aip::PrivilegedRootPolicy::ProgramFilesOnly,
        L"service configuration",
        serviceConfiguration,
        validationError,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE))
    {
        std::fwprintf(
            stderr,
            L"SecureDesktopLauncher install refused: %ls\n",
            validationError.c_str());
        return 1;
    }
    std::wstring serviceBinaryPath = Quote(serviceExecutable.finalPath);

    SC_HANDLE scm = OpenSCManagerW(
        nullptr,
        nullptr,
        SC_MANAGER_CREATE_SERVICE | SC_MANAGER_CONNECT);
    if (!scm) {
        return 1;
    }

    SC_HANDLE service = CreateServiceW(
        scm,
        kServiceName,
        kServiceDisplayName,
        SERVICE_ALL_ACCESS,
        SERVICE_WIN32_OWN_PROCESS,
        SERVICE_DEMAND_START,
        SERVICE_ERROR_NORMAL,
        serviceBinaryPath.c_str(),
        nullptr,
        nullptr,
        nullptr,
        L"LocalSystem",
        nullptr);

    bool configured = service != nullptr;
    DWORD configurationError = ERROR_SUCCESS;
    if (!service) {
        DWORD createError = GetLastError();
        if (createError == ERROR_SERVICE_EXISTS)
        {
            service = OpenServiceW(scm, kServiceName, SERVICE_QUERY_CONFIG | SERVICE_CHANGE_CONFIG);
            if (service) {
                DWORD needed = 0;
                QueryServiceConfigW(service, nullptr, 0, &needed);
                std::vector<BYTE> configuration(needed);
                auto* details = needed >= sizeof(QUERY_SERVICE_CONFIGW)
                    ? reinterpret_cast<QUERY_SERVICE_CONFIGW*>(configuration.data()) : nullptr;
                if (!details || !QueryServiceConfigW(service, details, needed, &needed)) {
                    configurationError = GetLastError();
                    configured = false;
                } else if (!aip::secure_desktop::MatchesServiceIdentity(
                    details->lpBinaryPathName ? details->lpBinaryPathName : L"",
                    details->lpServiceStartName ? details->lpServiceStartName : L"",
                    serviceExecutable.finalPath)) {
                    std::fwprintf(
                        stderr,
                        L"SecureDesktopLauncher install refused: existing service belongs to a different executable or account.\n");
                    configurationError = ERROR_ACCESS_DENIED;
                    configured = false;
                } else {
                    configured = ChangeServiceConfigW(
                        service,
                        SERVICE_WIN32_OWN_PROCESS,
                        SERVICE_DEMAND_START,
                        SERVICE_ERROR_NORMAL,
                        serviceBinaryPath.c_str(),
                        nullptr,
                        nullptr,
                        nullptr,
                        L"LocalSystem",
                        nullptr,
                        kServiceDisplayName) != FALSE;
                    if (!configured)
                    {
                        configurationError = GetLastError();
                    }
                }
            }
            else
            {
                configurationError = GetLastError();
            }
        }
        else
        {
            configurationError = createError;
        }
    }

    if (service && configured) {
        SERVICE_DESCRIPTIONW desc = {};
        desc.lpDescription = const_cast<LPWSTR>(
            L"Starts configured programs as LocalSystem on each matching session's secure desktop.");
        if (!ChangeServiceConfig2W(
                service,
                SERVICE_CONFIG_DESCRIPTION,
                &desc))
        {
            // The executable path/start mode update has already succeeded and
            // cannot be rolled back atomically for an existing service. A
            // cosmetic description failure must not report the installation
            // as wholly failed after leaving a runnable service configured.
            std::fwprintf(
                stderr,
                L"SecureDesktopLauncher warning: service installed/updated, but its description could not be set (error %lu).\n",
                GetLastError());
        }
    }
    const bool success = service != nullptr && configured;
    if (service)
    {
        CloseServiceHandle(service);
    }

    CloseServiceHandle(scm);
    if (!configured && configurationError != ERROR_SUCCESS)
    {
        SetLastError(configurationError);
    }
    return success ? 0 : 1;
}

static int UninstallService()
{
    SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (!scm) {
        return 1;
    }

    SC_HANDLE service = OpenServiceW(scm, kServiceName, DELETE | SERVICE_STOP | SERVICE_QUERY_STATUS | SERVICE_QUERY_CONFIG);
    if (!service) {
        const DWORD error = GetLastError();
        CloseServiceHandle(scm);
        return error == ERROR_SERVICE_DOES_NOT_EXIST ? 0 : 1;
    }

    DWORD needed = 0;
    QueryServiceConfigW(service, nullptr, 0, &needed);
    std::vector<BYTE> configuration(needed);
    auto* details = needed >= sizeof(QUERY_SERVICE_CONFIGW)
        ? reinterpret_cast<QUERY_SERVICE_CONFIGW*>(configuration.data()) : nullptr;
    aip::PrivilegedPathPin serviceExecutable;
    std::wstring validationError;
    const std::wstring currentPath = aip::OpenPinnedProtectedFile(
        CurrentExePath(),
        aip::PrivilegedRootPolicy::ProgramFilesOnly,
        L"service executable",
        serviceExecutable,
        validationError)
        ? serviceExecutable.finalPath
        : CurrentExePath();
    if (!details || !QueryServiceConfigW(service, details, needed, &needed) ||
        !aip::secure_desktop::MatchesServiceIdentity(details->lpBinaryPathName ? details->lpBinaryPathName : L"",
            details->lpServiceStartName ? details->lpServiceStartName : L"", currentPath))
    {
        aip::WriteCommandLineText(L"Refusing to uninstall a service belonging to a different executable or account.", true);
        CloseServiceHandle(service);
        CloseServiceHandle(scm);
        return 1;
    }

    SERVICE_STATUS status = {};
    ControlService(service, SERVICE_CONTROL_STOP, &status);
    const ULONGLONG stopDeadline = GetTickCount64() + 10000ULL;
    SERVICE_STATUS_PROCESS processStatus = {};
    DWORD statusBytes = 0;
    while (QueryServiceStatusEx(
               service,
               SC_STATUS_PROCESS_INFO,
               reinterpret_cast<LPBYTE>(&processStatus),
               sizeof(processStatus),
               &statusBytes) &&
           processStatus.dwCurrentState != SERVICE_STOPPED &&
           GetTickCount64() < stopDeadline)
    {
        Sleep(100);
    }
    BOOL ok = DeleteService(service);

    CloseServiceHandle(service);
    CloseServiceHandle(scm);
    return ok ? 0 : 1;
}

static int ValidateServiceConfiguration()
{
    AppConfig config = LoadConfig();
    if (!config.valid)
    {
        aip::WriteCommandLineText(
            L"SecureDesktopLauncher validation failed. See the Application event log or debugger output for details.",
            true);
        return 1;
    }
    aip::WriteCommandLineText(
        L"SecureDesktopLauncher configuration is valid (" +
        std::to_wstring(config.programs.size()) +
        L" enabled program section(s)).");
    return 0;
}

static std::wstring ServiceCommandLineHelp()
{
    return
        L"SecureDesktopLauncher\r\n"
        L"Usage: SecureDesktopLauncher.exe [command]\r\n\r\n"
        L"  install       Validate the protected install and create/update the service.\r\n"
        L"  uninstall     Stop and remove this executable's LocalSystem installation.\r\n"
        L"  validate      Validate protected paths and configuration without launching programs.\r\n"
        L"  test          Alias for validate; retained for compatibility.\r\n"
        L"  --help, -h    Show this help without changing service state.\r\n"
        L"  --version     Show version information without changing service state.\r\n\r\n"
        L"With no command, the executable connects to the Service Control Manager.";
}

int wmain(int argc, wchar_t** argv)
{
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);

    if (argc > 1) {
        if (argc != 2)
        {
            aip::WriteCommandLineText(
                L"SecureDesktopLauncher accepts exactly one command.\r\n\r\n" +
                    ServiceCommandLineHelp(),
                true);
            return 2;
        }
        if (_wcsicmp(argv[1], L"--help") == 0 ||
            _wcsicmp(argv[1], L"-h") == 0 ||
            _wcsicmp(argv[1], L"/?") == 0) {
            aip::WriteCommandLineText(ServiceCommandLineHelp());
            return 0;
        }
        if (_wcsicmp(argv[1], L"--version") == 0 ||
            _wcsicmp(argv[1], L"-v") == 0) {
            aip::WriteCommandLineText(
                L"SecureDesktopLauncher " + aip::ReleaseVersionDisplayText());
            return 0;
        }
        if (_wcsicmp(argv[1], L"install") == 0) {
            return InstallService();
        }
        if (_wcsicmp(argv[1], L"uninstall") == 0) {
            return UninstallService();
        }
        if (_wcsicmp(argv[1], L"validate") == 0 ||
            _wcsicmp(argv[1], L"test") == 0) {
            return ValidateServiceConfiguration();
        }
        aip::WriteCommandLineText(
            L"Unknown SecureDesktopLauncher command: " +
                std::wstring(argv[1]) + L"\r\n\r\n" +
                ServiceCommandLineHelp(),
            true);
        return 2;
    }

    SERVICE_TABLE_ENTRYW table[] = {
        { const_cast<LPWSTR>(kServiceName), ServiceMain },
        { nullptr, nullptr }
    };

    if (!StartServiceCtrlDispatcherW(table)) {
        DWORD error = GetLastError();
        if (error == ERROR_FAILED_SERVICE_CONTROLLER_CONNECT)
        {
            aip::WriteCommandLineText(
                L"SecureDesktopLauncher was not started by the Service Control Manager.\r\n\r\n" +
                    ServiceCommandLineHelp(),
                true);
        }
        return 1;
    }

    return 0;
}

