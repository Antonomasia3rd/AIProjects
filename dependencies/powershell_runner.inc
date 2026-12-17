#ifndef AIP_DEPENDENCIES_POWERSHELL_RUNNER_INC
#define AIP_DEPENDENCIES_POWERSHELL_RUNNER_INC

// Shared "spawn powershell.exe, capture output, enforce a timeout" primitive.
//
// This unifies two implementations that had drifted apart:
//  - DesktopStub's ga_registration.inc PS_Run, which has INI-configurable
//    timeout/poll/terminate values and a hook for tracking processes that
//    could not be confirmed terminated after a timeout, but had no cap on
//    captured output size.
//  - RssLiveTile's RunPowerShellCommand, which capped captured output at
//    1 MiB but hardcoded its timeout values and had no unresolved-process
//    tracking hook.
//
// DesktopStub's behavior is treated as the reference implementation (it is
// the more mature, widely-used surface); RssLiveTile's output cap is folded
// in as a strict improvement since unbounded capture of a runaway process's
// output is a real (if rare) resource-exhaustion gap. Assumes
// desktop_app_baseline.h (or at least core.inc + config_ini.inc) is already
// included, matching the convention used by dpapi.inc and tray.inc.

namespace aip
{

// ---------------------------------------------------------------------------
// Text quoting / encoding helpers for building -EncodedCommand invocations
// ---------------------------------------------------------------------------

// Quotes a value for embedding inside a single-quoted PowerShell string
// literal (doubles embedded single quotes, per PowerShell's own escaping
// rule -- this is unrelated to QuoteCommandLineArg, which quotes a Win32
// argv entry).
inline std::wstring PowerShellSingleQuotedString(const std::wstring& value)
{
    std::wstring quoted = L"'";
    quoted.reserve(value.size() + 2);
    for (wchar_t ch : value)
    {
        if (ch == L'\'' || ch == static_cast<wchar_t>(0x2018) || ch == static_cast<wchar_t>(0x2019) ||
            ch == static_cast<wchar_t>(0x201A) || ch == static_cast<wchar_t>(0x201B))
        {
            quoted.push_back(ch);
            quoted.push_back(ch);
        }
        else
        {
            quoted.push_back(ch);
        }
    }
    quoted.push_back(L'\'');
    return quoted;
}

inline std::wstring Base64EncodeBytes(const BYTE* data, size_t len)
{
    static const wchar_t alphabet[] = L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::wstring out;
    out.reserve(((len + 2) / 3) * 4);

    for (size_t i = 0; i < len; i += 3)
    {
        DWORD block = (static_cast<DWORD>(data[i])) << 16;
        bool have2 = i + 1 < len;
        bool have3 = i + 2 < len;
        if (have2) block |= (static_cast<DWORD>(data[i + 1])) << 8;
        if (have3) block |= data[i + 2];

        out.push_back(alphabet[(block >> 18) & 0x3F]);
        out.push_back(alphabet[(block >> 12) & 0x3F]);
        out.push_back(have2 ? alphabet[(block >> 6) & 0x3F] : L'=');
        out.push_back(have3 ? alphabet[block & 0x3F] : L'=');
    }

    return out;
}

inline std::wstring PowerShellEncodedCommand(const std::wstring& command)
{
    const BYTE* bytes = reinterpret_cast<const BYTE*>(command.data());
    return Base64EncodeBytes(bytes, command.size() * sizeof(wchar_t));
}

inline std::wstring PowerShellUtf8Preamble()
{
    return L"[Console]::OutputEncoding = [System.Text.Encoding]::UTF8; "
        L"$OutputEncoding = [System.Text.Encoding]::UTF8; "
        L"$ProgressPreference = 'SilentlyContinue'; ";
}

// ---------------------------------------------------------------------------
// powershell.exe path resolution
// ---------------------------------------------------------------------------

inline std::wstring DefaultPowerShellExe()
{
    std::wstring systemDirectory = GetSystemDirectoryPath();
    if (!systemDirectory.empty())
    {
        return systemDirectory + L"\\WindowsPowerShell\\v1.0\\powershell.exe";
    }
    return L"C:\\Windows\\System32\\WindowsPowerShell\\v1.0\\powershell.exe";
}

inline bool IsLocalAbsoluteFilePath(const std::wstring& path)
{
    std::wstring trimmed = Trim(path);
    if (trimmed.rfind(L"\\\\?\\", 0) == 0)
    {
        trimmed.erase(0, 4);
    }

    return trimmed.size() >= 3 &&
        ((trimmed[0] >= L'A' && trimmed[0] <= L'Z') ||
         (trimmed[0] >= L'a' && trimmed[0] <= L'z')) &&
        trimmed[1] == L':' &&
        (trimmed[2] == L'\\' || trimmed[2] == L'/');
}

// Resolves the effective powershell.exe path from a (possibly empty)
// configured override string. Sets usedInvalidOverride when the override was
// non-empty but not a local absolute file path, so the caller can log a
// fallback warning with its own localized text -- this function never logs,
// so it stays usable from any product regardless of its logging setup.
inline std::wstring ResolveConfiguredPowerShellExe(const std::wstring& configuredOverride, bool& usedInvalidOverride)
{
    usedInvalidOverride = false;
    std::wstring fallback = DefaultPowerShellExe();
    std::wstring configured = Trim(configuredOverride);
    if (configured.empty())
    {
        return fallback;
    }
    if (!IsLocalAbsoluteFilePath(configured))
    {
        usedInvalidOverride = true;
        return fallback;
    }
    size_t slash = configured.find_last_of(L"\\/");
    std::wstring exeName = slash == std::wstring::npos ? configured : configured.substr(slash + 1);
    if (!EqualsI(exeName, L"powershell.exe") && !EqualsI(exeName, L"pwsh.exe"))
    {
        usedInvalidOverride = true;
        return fallback;
    }
    wchar_t fullBuf[MAX_PATH * 4]{};
    DWORD fullLen = GetFullPathNameW(configured.c_str(), _countof(fullBuf), fullBuf, nullptr);
    if (fullLen == 0 || fullLen >= _countof(fullBuf))
    {
        usedInvalidOverride = true;
        return fallback;
    }
    std::wstring canonical(fullBuf, fullLen);
    auto startsWithTrustedDir = [&](const wchar_t* envVar, const wchar_t* subPath) -> bool {
        wchar_t envBuf[MAX_PATH * 2]{};
        DWORD envLen = GetEnvironmentVariableW(envVar, envBuf, _countof(envBuf));
        if (envLen == 0 || envLen >= _countof(envBuf)) return false;
        std::wstring prefix(envBuf, envLen);
        if (!prefix.empty() && prefix.back() != L'\\') prefix.push_back(L'\\');
        prefix += subPath;
        return canonical.size() > prefix.size() &&
               _wcsnicmp(canonical.c_str(), prefix.c_str(), prefix.size()) == 0;
    };
    const bool trusted =
        startsWithTrustedDir(L"SystemRoot", L"System32\\WindowsPowerShell\\") ||
        startsWithTrustedDir(L"SystemRoot", L"SysWOW64\\WindowsPowerShell\\") ||
        startsWithTrustedDir(L"ProgramFiles", L"PowerShell\\") ||
        startsWithTrustedDir(L"ProgramFiles(x86)", L"PowerShell\\");
    if (!trusted)
    {
        usedInvalidOverride = true;
        return fallback;
    }
    return canonical;
}

// Decodes captured process output bytes: BOM-aware text detection first,
// then explicit UTF-8, then the system ANSI code page as a last resort.
inline std::wstring DecodePowerShellOutputBytes(const std::vector<BYTE>& bytes)
{
    std::wstring out;
    if (DecodeTextBytes(bytes, out))
    {
        return out;
    }
    if (DecodeCodePageText(CP_UTF8, bytes.data(), bytes.size(), out, MB_ERR_INVALID_CHARS))
    {
        return out;
    }
    if (DecodeCodePageText(CP_ACP, bytes.data(), bytes.size(), out, 0))
    {
        return out;
    }
    if (DecodeCodePageText(CP_UTF8, bytes.data(), bytes.size(), out, 0))
    {
        return out;
    }
    return L"";
}

// ---------------------------------------------------------------------------
// Process execution
// ---------------------------------------------------------------------------

using PowerShellUnresolvedHandler = void(*)(const std::wstring& reason, HANDLE processHandle, DWORD processId);

struct PowerShellRunOptions
{
    std::wstring powerShellExe;
    DWORD timeoutMs = 120000;
    DWORD pollMs = 50;
    DWORD terminateWaitMs = 5000;
    // 0 means unbounded capture. Callers that previously had no cap
    // (DesktopStub) can keep that behavior explicitly; new/updated callers
    // should set a real limit (RssLiveTile uses 1 MiB).
    size_t outputLimitBytes = 0;
    // Invoked if, after timeout/output overflow/wait failure and the
    // terminate-wait window, the process has not confirmed exit. Receives an
    // owning HANDLE the callback becomes responsible for eventually closing.
    // When null, the runner itself closes the handle and drops the case.
    PowerShellUnresolvedHandler onUnresolvedAfterTimeout = nullptr;
    // Reason text passed to onUnresolvedAfterTimeout (the legacy API name is
    // retained). Callers with their own
    // localized string (e.g. DesktopStub's g_ui.powerShellTimedOut) should
    // set this explicitly; the default only matters for callers that supply
    // onUnresolvedAfterTimeout but not a custom reason.
    std::wstring unresolvedReason = L"PowerShell command timed out and could not be confirmed terminated.";
};

struct PowerShellRunResult
{
    bool ok = false;
    bool started = true;
    DWORD exitCode = 1;
    std::wstring rawOutput;
    bool timedOut = false;
    bool terminateConfirmed = false;
    bool waitFailed = false;
    DWORD waitError = ERROR_SUCCESS;
    bool outputLimitExceeded = false;
    DWORD processId = 0;
    // Set when 'started' is false, naming the Win32 call that failed. Empty
    // otherwise. Callers that want a formatted GetLastError message can pair
    // this with GetLastErrorText() themselves, preserving each product's own
    // logging phrasing.
    std::wstring failedCall;
    DWORD failedCallError = ERROR_SUCCESS;
};

inline PowerShellRunResult RunPowerShellCaptured(const std::wstring& command, const PowerShellRunOptions& options)
{
    PowerShellRunResult result;

    const std::wstring powerShellExe = Trim(options.powerShellExe);
    if (!IsLocalAbsoluteFilePath(powerShellExe))
    {
        result.started = false;
        result.failedCall = L"Validate PowerShell executable path";
        result.failedCallError = ERROR_INVALID_NAME;
        SetLastError(result.failedCallError);
        return result;
    }

    std::wstring cmdline = QuoteCommandLineArg(powerShellExe) +
        L" -NoLogo -NoProfile -NonInteractive -ExecutionPolicy Bypass -EncodedCommand " +
        PowerShellEncodedCommand(PowerShellUtf8Preamble() + command);
    if (cmdline.size() >= 32767)
    {
        result.started = false;
        result.failedCall = L"Validate PowerShell command line length";
        result.failedCallError = ERROR_FILENAME_EXCED_RANGE;
        SetLastError(result.failedCallError);
        return result;
    }

    struct ScopedHandle
    {
        HANDLE h = nullptr;
        ~ScopedHandle() { Reset(); }
        void Reset(HANDLE next = nullptr) noexcept
        {
            if (h != nullptr && h != INVALID_HANDLE_VALUE)
            {
                CloseHandle(h);
            }
            h = next;
        }
        HANDLE Release() noexcept
        {
            HANDLE out = h;
            h = nullptr;
            return out;
        }
        explicit operator bool() const noexcept { return h != nullptr && h != INVALID_HANDLE_VALUE; }
    };
    struct ScopedAttrList
    {
        LPPROC_THREAD_ATTRIBUTE_LIST list = nullptr;
        ~ScopedAttrList() { Reset(); }
        void Reset() noexcept
        {
            if (list != nullptr)
            {
                DeleteProcThreadAttributeList(list);
                list = nullptr;
            }
        }
    };

    SECURITY_ATTRIBUTES sa{ sizeof(sa), nullptr, TRUE };
    ScopedHandle r;
    ScopedHandle w;
    if (!CreatePipe(&r.h, &w.h, &sa, 0))
    {
        result.started = false;
        result.failedCall = L"CreatePipe";
        result.failedCallError = GetLastError();
        return result;
    }
    if (!SetHandleInformation(r.h, HANDLE_FLAG_INHERIT, 0))
    {
        result.started = false;
        result.failedCall = L"SetHandleInformation(pipe read handle)";
        result.failedCallError = GetLastError();
        return result;
    }

    ScopedHandle nulIn{ CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr) };
    if (!nulIn)
    {
        result.started = false;
        result.failedCall = L"CreateFileW(NUL)";
        result.failedCallError = GetLastError();
        return result;
    }

    STARTUPINFOEXW siEx{};
    siEx.StartupInfo.cb = sizeof(siEx);
    siEx.StartupInfo.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    siEx.StartupInfo.wShowWindow = SW_HIDE;
    siEx.StartupInfo.hStdInput = nulIn.h;
    siEx.StartupInfo.hStdOutput = w.h;
    siEx.StartupInfo.hStdError = w.h;

    HANDLE inheritedHandles[2] = { nulIn.h, w.h };
    constexpr DWORD inheritedCount = 2;
    HANDLE* handleList = inheritedHandles;
    SIZE_T attrSize = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &attrSize);
    std::vector<BYTE> attrStorage(attrSize);
    LPPROC_THREAD_ATTRIBUTE_LIST attrList = attrSize > 0
        ? reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(attrStorage.data())
        : nullptr;
    ScopedAttrList attrGuard;
    if (attrList == nullptr || !InitializeProcThreadAttributeList(attrList, 1, 0, &attrSize))
    {
        result.started = false;
        result.failedCall = L"InitializeProcThreadAttributeList";
        result.failedCallError = GetLastError();
        return result;
    }
    attrGuard.list = attrList;
    if (!UpdateProcThreadAttribute(attrList, 0,
            PROC_THREAD_ATTRIBUTE_HANDLE_LIST, handleList, sizeof(HANDLE) * inheritedCount, nullptr, nullptr))
    {
        result.started = false;
        result.failedCall = L"UpdateProcThreadAttribute";
        result.failedCallError = GetLastError();
        return result;
    }
    siEx.lpAttributeList = attrList;

    ScopedHandle job{ CreateJobObjectW(nullptr, nullptr) };
    if (job)
    {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION jobLimits{};
        jobLimits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if (!SetInformationJobObject(job.h, JobObjectExtendedLimitInformation, &jobLimits, sizeof(jobLimits)))
        {
            job.Reset();
        }
    }

    PROCESS_INFORMATION pi{};

    DWORD creationFlags = CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT | CREATE_SUSPENDED;
    BOOL started = CreateProcessW(powerShellExe.c_str(), &cmdline[0], nullptr, nullptr, TRUE,
        creationFlags, nullptr, nullptr, &siEx.StartupInfo, &pi);
    attrGuard.Reset();

    w.Reset();
    nulIn.Reset();
    if (!started)
    {
        result.started = false;
        result.failedCall = L"CreateProcessW";
        result.failedCallError = GetLastError();
        return result;
    }

    ScopedHandle hProcess{ pi.hProcess };
    ScopedHandle hThread{ pi.hThread };
    struct ProcessUnwindGuard
    {
        ScopedHandle& job;
        ScopedHandle& process;
        DWORD terminateWaitMs = 0;
        bool armed = true;
        ~ProcessUnwindGuard()
        {
            if (armed && process)
            {
                if (WaitForSingleObject(process.h, 0) != WAIT_OBJECT_0)
                {
                    if (job)
                    {
                        TerminateJobObject(job.h, ERROR_OPERATION_ABORTED);
                    }
                    TerminateProcess(process.h, ERROR_OPERATION_ABORTED);
                    if (terminateWaitMs > 0)
                    {
                        WaitForSingleObject(process.h, terminateWaitMs);
                    }
                }
            }
        }
    } processGuard{ job, hProcess, options.terminateWaitMs, true };

    if (job && !AssignProcessToJobObject(job.h, hProcess.h))
    {
        job.Reset();
    }
    if (ResumeThread(hThread.h) == static_cast<DWORD>(-1))
    {
        result.started = false;
        result.failedCall = L"ResumeThread";
        result.failedCallError = GetLastError();
        if (job)
        {
            TerminateJobObject(job.h, ERROR_OPERATION_ABORTED);
        }
        TerminateProcess(hProcess.h, ERROR_OPERATION_ABORTED);
        if (options.terminateWaitMs > 0)
        {
            WaitForSingleObject(hProcess.h, options.terminateWaitMs);
        }
        processGuard.armed = false;
        return result;
    }

    auto terminateChildTree = [&](DWORD termExitCode)
    {
        if (job)
        {
            TerminateJobObject(job.h, termExitCode);
        }
        TerminateProcess(hProcess.h, termExitCode);
    };

    result.processId = pi.dwProcessId;

    char buf[2048];
    std::vector<BYTE> outBytes;
    bool outputLimitExceeded = false;

    auto drainPipe = [&]()
    {
        // Yield to the timeout/process checks even if a child keeps stdout
        // continuously readable (including callers with uncapped capture).
        size_t drainedThisPass = 0;
        constexpr size_t drainBudgetBytes = 64 * 1024;
        while (drainedThisPass < drainBudgetBytes)
        {
            DWORD available = 0;
            if (!PeekNamedPipe(r.h, nullptr, 0, nullptr, &available, nullptr) || available == 0)
            {
                break;
            }

            DWORD toRead = (std::min)(available, static_cast<DWORD>(sizeof(buf)));
            DWORD n = 0;
            if (!ReadFile(r.h, buf, toRead, &n, nullptr) || n == 0)
            {
                break;
            }
            drainedThisPass += n;

            if (options.outputLimitBytes > 0)
            {
                size_t remaining = options.outputLimitBytes > outBytes.size()
                    ? options.outputLimitBytes - outBytes.size()
                    : 0;
                DWORD toKeep = static_cast<DWORD>((std::min)(static_cast<size_t>(n), remaining));
                if (toKeep > 0)
                {
                    outBytes.insert(outBytes.end(), buf, buf + toKeep);
                }
                if (toKeep != n)
                {
                    outputLimitExceeded = true;
                    return;
                }
            }
            else
            {
                outBytes.insert(outBytes.end(), buf, buf + n);
            }
        }
    };

    const ULONGLONG psStart = GetTickCount64();
    bool timedOut = false;
    bool waitFailed = false;
    DWORD waitError = ERROR_SUCCESS;
    bool timeoutExitConfirmed = false;

    DWORD effectivePollMs = options.pollMs < 10 ? 10 : options.pollMs;
    if (options.timeoutMs > 0 && effectivePollMs > options.timeoutMs)
    {
        effectivePollMs = options.timeoutMs;
    }

    for (;;)
    {
        drainPipe();
        if (outputLimitExceeded)
        {
            terminateChildTree(ERROR_FILE_TOO_LARGE);
            if (options.terminateWaitMs > 0)
            {
                timeoutExitConfirmed = WaitForSingleObject(hProcess.h, options.terminateWaitMs) == WAIT_OBJECT_0;
            }
            break;
        }

        DWORD availableAfterDrain = 0;
        const bool hasMorePipeData =
            PeekNamedPipe(r.h, nullptr, 0, nullptr, &availableAfterDrain, nullptr) &&
            availableAfterDrain > 0;
        DWORD waitResult = WaitForSingleObject(hProcess.h, hasMorePipeData ? 0 : effectivePollMs);
        if (waitResult == WAIT_OBJECT_0)
        {
            // Drain all remaining buffered output after the child exits
            // instead of truncating at one 64 KiB pass, while still enforcing
            // the timeout deadline in case an inherited-pipe grandchild keeps
            // writing.
            for (;;)
            {
                size_t before = outBytes.size();
                drainPipe();
                if (outputLimitExceeded || outBytes.size() == before)
                    break;
                if (options.timeoutMs > 0 && (GetTickCount64() - psStart) >= options.timeoutMs)
                {
                    timedOut = true;
                    terminateChildTree(WAIT_TIMEOUT);
                    break;
                }
            }
            break;
        }
        if (waitResult == WAIT_FAILED)
        {
            // Distinct from DesktopStub's original PS_Run, which just logged
            // and broke here without terminating: an invalid wait almost
            // never happens on a live handle, but if it does, terminate
            // rather than leave the child running unmonitored. Matches
            // RssLiveTile's slightly more defensive handling.
            waitFailed = true;
            waitError = GetLastError();
            terminateChildTree(waitError);
            if (options.terminateWaitMs > 0)
            {
                timeoutExitConfirmed = WaitForSingleObject(hProcess.h, options.terminateWaitMs) == WAIT_OBJECT_0;
            }
            break;
        }
        if (options.timeoutMs > 0 && (GetTickCount64() - psStart) >= options.timeoutMs)
        {
            timedOut = true;
            terminateChildTree(WAIT_TIMEOUT);
            if (options.terminateWaitMs > 0)
            {
                DWORD terminateWaitResult = WaitForSingleObject(hProcess.h, options.terminateWaitMs);
                timeoutExitConfirmed = terminateWaitResult == WAIT_OBJECT_0;
            }
            else if (WaitForSingleObject(hProcess.h, 0) == WAIT_OBJECT_0)
            {
                timeoutExitConfirmed = true;
            }
            drainPipe();
            break;
        }
    }

    r.Reset();
    processGuard.armed = false;

    DWORD exitCode = STILL_ACTIVE;
    bool gotExitCode = GetExitCodeProcess(hProcess.h, &exitCode) != FALSE;
    if (!gotExitCode)
    {
        exitCode = 1;
    }
    if (timedOut)
    {
        exitCode = WAIT_TIMEOUT;
    }
    else if (outputLimitExceeded)
    {
        exitCode = ERROR_FILE_TOO_LARGE;
    }

    if ((timedOut || outputLimitExceeded || waitFailed) && !timeoutExitConfirmed)
    {
        DWORD finalWait = WaitForSingleObject(hProcess.h, 0);
        if (finalWait == WAIT_OBJECT_0)
        {
            timeoutExitConfirmed = true;
        }
        else if (options.onUnresolvedAfterTimeout)
        {
            options.onUnresolvedAfterTimeout(options.unresolvedReason, hProcess.h, pi.dwProcessId);
            hProcess.Release(); // Ownership transferred to the callback.
        }
    }

    hProcess.Reset();
    hThread.Reset();

    result.rawOutput = DecodePowerShellOutputBytes(outBytes);
    result.exitCode = exitCode;
    result.timedOut = timedOut;
    result.terminateConfirmed = timeoutExitConfirmed;
    result.waitFailed = waitFailed;
    result.waitError = waitError;
    result.outputLimitExceeded = outputLimitExceeded;
    result.ok = gotExitCode && exitCode == 0 && !timedOut && !waitFailed && !outputLimitExceeded;
    return result;
}

} // namespace aip

#endif
