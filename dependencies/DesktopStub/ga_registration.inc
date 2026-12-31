// -----------------------------------------------------------------------------
// PowerShell execution
// -----------------------------------------------------------------------------
#include "../winrt_activation.h"
static void MarkRegistrationUnresolved(const std::wstring& reason, HANDLE processHandle, DWORD processId);

// Base64EncodeBytes / PowerShellEncodedCommand / PowerShellUtf8Preamble /
// DefaultPowerShellExe / IsLocalAbsoluteFilePath / ResolveConfiguredPowerShellExe
// now live in the shared dependencies/powershell_runner.inc (aip::), exposed
// unqualified here via the `using aip::...;` declarations in ga_core.inc.
// RssLiveTile shares the same implementations instead of maintaining its own
// independent copies.

static std::wstring ReadPowerShellExe()
{
    bool usedInvalidOverride = false;
    std::wstring resolved = aip::ResolveConfiguredPowerShellExe(IniReadS(L"Settings", L"PowerShellExe", L""), usedInvalidOverride);
    if (usedInvalidOverride)
        Log(GetUiStringsSnapshot()->powerShellExeInvalidPath.c_str(), resolved.c_str());

    return resolved;
}

static bool IsAsciiHexDigit(wchar_t ch)
{
    return (ch >= L'0' && ch <= L'9') ||
        (ch >= L'a' && ch <= L'f') ||
        (ch >= L'A' && ch <= L'F');
}

static bool IsErrorCodeBoundary(const std::wstring& text, size_t pos)
{
    if (pos >= text.size())
        return true;

    wchar_t ch = text[pos];
    return !IsAsciiHexDigit(ch) && ch != L'x' && ch != L'X';
}

static bool HasErrorCodeBoundaryBefore(const std::wstring& text, size_t pos)
{
    return pos == 0 || IsErrorCodeBoundary(text, pos - 1);
}

static bool ContainsPowerShellErrorCode(const std::wstring& output, const std::wstring& codeWithPrefix, const std::wstring& codeWithoutPrefix)
{
    std::wstring haystack = ToLowerCopy(output);
    std::wstring prefixed = ToLowerCopy(codeWithPrefix);
    std::wstring bare = ToLowerCopy(codeWithoutPrefix);

    size_t pos = 0;
    while ((pos = haystack.find(prefixed, pos)) != std::wstring::npos)
    {
        if (HasErrorCodeBoundaryBefore(haystack, pos) &&
            IsErrorCodeBoundary(haystack, pos + prefixed.size()))
        {
            return true;
        }
        ++pos;
    }

    pos = 0;
    while ((pos = haystack.find(bare, pos)) != std::wstring::npos)
    {
        if (HasErrorCodeBoundaryBefore(haystack, pos) &&
            IsErrorCodeBoundary(haystack, pos + bare.size()))
        {
            return true;
        }
        ++pos;
    }

    return false;
}

static bool NormalizePowerShellErrorCodeKey(const std::wstring& raw, std::wstring& withPrefix, std::wstring& withoutPrefix)
{
    std::wstring code = TrimCopy(raw);
    if (code.size() >= 2 && code[0] == L'0' && (code[1] == L'x' || code[1] == L'X'))
        code.erase(0, 2);
    if (code.empty() || code.size() > 8)
        return false;

    errno = 0;
    wchar_t* end = nullptr;
    unsigned long parsed = wcstoul(code.c_str(), &end, 16);
    if (end == code.c_str() || errno == ERANGE)
        return false;
    while (end && *end && iswspace(*end) != 0)
        ++end;
    if (end && *end)
        return false;

    wchar_t buf[16];
    swprintf(buf, _countof(buf), L"%08lX", parsed);
    withoutPrefix = buf;
    withPrefix = L"0x" + withoutPrefix;
    return true;
}

static bool LookupConfiguredPowerShellErrorMessage(const std::wstring& output, std::wstring& message)
{
    std::vector<IniEntry> entries;
    bool hasConfiguredSection = ReadIniSectionCached(POWERSHELL_ERROR_MESSAGES_SECTION, entries);
    if (!hasConfiguredSection)
    {
        for (const auto& d : g_powerShellErrorMessageDefaults)
            entries.push_back(IniEntry{ d.key, d.value });
    }

    for (const auto& entry : entries)
    {
        std::wstring value = TrimCopy(entry.value);
        if (value.empty())
            continue;

        std::wstring codeWithPrefix;
        std::wstring codeWithoutPrefix;
        if (!NormalizePowerShellErrorCodeKey(entry.key, codeWithPrefix, codeWithoutPrefix))
            continue;

        if (ContainsPowerShellErrorCode(output, codeWithPrefix, codeWithoutPrefix))
        {
            message = value;
            return true;
        }
    }

    message.clear();
    return false;
}

void PS_Clear()
{
    std::lock_guard<std::mutex> lk(g_psMutex);
    g_psErr=false; g_psOut.clear(); g_psMsg.clear(); g_psCode=0;
}

bool PS_Run(const std::wstring& cmd)
{
    LogText(GetUiStringsSnapshot()->launchingPowerShellRegistration);
    Log(GetUiStringsSnapshot()->powerShellCommand.c_str(), cmd.c_str());
    PS_Clear();

    aip::PowerShellRunOptions options;
    options.powerShellExe = ReadPowerShellExe();
    options.timeoutMs = static_cast<DWORD>(IniReadClampedI(L"Settings", L"PowerShellTimeoutMs", 120000, 0, 600000));
    options.pollMs = static_cast<DWORD>(IniReadClampedI(L"Settings", L"PowerShellPollMs", 50, 10, 1000));
    options.terminateWaitMs = static_cast<DWORD>(IniReadClampedI(L"Settings", L"PowerShellTerminateWaitMs", 5000, 0, 60000));
    // Historically unbounded; defaults to a generous 4 MiB cap now so a
    // runaway/verbose PowerShell invocation can't grow captured output
    // without limit. Set to 0 to restore the old unbounded behavior.
    options.outputLimitBytes = static_cast<size_t>(IniReadClampedI(L"Settings", L"PowerShellOutputLimitBytes", 4 * 1024 * 1024, 0, 64 * 1024 * 1024));
    options.onUnresolvedAfterTimeout = &MarkRegistrationUnresolved;
    options.unresolvedReason = GetUiStringsSnapshot()->powerShellTimedOut;

    std::wstring timeoutDisplay = TimeoutDisplayText(static_cast<int>(options.timeoutMs));
    Log(GetUiStringsSnapshot()->powerShellLaunchDetails.c_str(), options.powerShellExe.c_str(), timeoutDisplay.c_str(), static_cast<int>(options.pollMs), static_cast<int>(options.terminateWaitMs));

    aip::PowerShellRunResult psResult = aip::RunPowerShellCaptured(cmd, options);

    if (!psResult.started)
    {
        LogWin32Failure(psResult.failedCall.c_str(), psResult.failedCallError);
        return false;
    }
    Log(GetUiStringsSnapshot()->powerShellProcessStarted.c_str(), psResult.processId);

    if (psResult.waitFailed)
        LogWin32Failure(L"WaitForSingleObject", psResult.waitError);

    if (psResult.outputLimitExceeded)
        Log(GetUiStringsSnapshot()->powerShellOutputLimitExceededLog.c_str(), psResult.processId);

    bool timedOut = psResult.timedOut;
    if (timedOut)
    {
        Log(GetUiStringsSnapshot()->powerShellTerminateRequested.c_str(), psResult.processId);
        if (psResult.terminateConfirmed)
            Log(GetUiStringsSnapshot()->powerShellTerminatedAfterTimeout.c_str(), psResult.processId);
        else
            Log(GetUiStringsSnapshot()->powerShellStillRunningAfterTimeout.c_str(), psResult.processId);
        // aip::RunPowerShellCaptured already invoked MarkRegistrationUnresolved
        // itself (via options.onUnresolvedAfterTimeout) if the process still
        // could not be confirmed terminated after every wait window.
    }

    DWORD ec = psResult.exitCode;

    std::wstring out = FormatPowerShellOutput(psResult.rawOutput);
    std::wstring psMsg;
    bool psErr = false;
    if (psResult.ok) {
        psMsg = GetUiStringsSnapshot()->powerShellCompleted;
        {
            std::lock_guard<std::mutex> lk(g_psMutex);
            g_psOut = out;
            g_psCode = ec;
            g_psErr = false;
            g_psMsg = psMsg;
        }
        LogText(GetUiStringsSnapshot()->powerShellCompleted);
        return true;
    }

    psErr = true;

    if (timedOut) {
        psMsg = GetUiStringsSnapshot()->powerShellTimedOut;
        {
            std::lock_guard<std::mutex> lk(g_psMutex);
            g_psOut = out;
            g_psCode = ec;
            g_psErr = psErr;
            g_psMsg = psMsg;
        }
        LogText(GetUiStringsSnapshot()->powerShellTimedOut);
    } else if (psResult.outputLimitExceeded) {
        psMsg = GetUiStringsSnapshot()->powerShellOutputLimitExceededMessage;
        {
            std::lock_guard<std::mutex> lk(g_psMutex);
            g_psOut = out;
            g_psCode = ec;
            g_psErr = psErr;
            g_psMsg = psMsg;
        }
        LogText(psMsg);
    } else if (psResult.waitFailed) {
        psMsg = FormatWide(GetUiStringsSnapshot()->powerShellWaitFailedMessage.c_str(), psResult.waitError);
        {
            std::lock_guard<std::mutex> lk(g_psMutex);
            g_psOut = out;
            g_psCode = ec;
            g_psErr = psErr;
            g_psMsg = psMsg;
        }
        LogText(psMsg);
    } else if (LookupConfiguredPowerShellErrorMessage(out, psMsg)) {
        {
            std::lock_guard<std::mutex> lk(g_psMutex);
            g_psOut = out;
            g_psCode = ec;
            g_psErr = psErr;
            g_psMsg = psMsg;
        }
        LogText(psMsg);
    } else {
        psMsg = FormatWide(GetUiStringsSnapshot()->powerShellErrorCode.c_str(), ec);
        {
            std::lock_guard<std::mutex> lk(g_psMutex);
            g_psOut = out;
            g_psCode = ec;
            g_psErr = psErr;
            g_psMsg = psMsg;
        }
        Log(GetUiStringsSnapshot()->powerShellErrorCode.c_str(), ec);
    }

    LogText(GetUiStringsSnapshot()->powerShellOutputFollows);
    Log(L"%ls", out.c_str());

    return false;
}

enum class AppxRegistrationResult
{
    Success,
    Failed,
    TimeoutUncertain
};

using DeploymentResult = winrt::Windows::Management::Deployment::DeploymentResult;
using DeploymentProgress = winrt::Windows::Management::Deployment::DeploymentProgress;
using DeploymentOperation = winrt::Windows::Foundation::IAsyncOperationWithProgress<DeploymentResult, DeploymentProgress>;
using FoundationAsyncStatus = winrt::Windows::Foundation::AsyncStatus;

static void LogComRegistrationDeploymentResult(const DeploymentResult& result)
{
    HRESULT extendedError = result.ExtendedErrorCode().value;
    if (extendedError != S_OK)
        Log(GetUiStringsSnapshot()->comRegistrationDeploymentError.c_str(), static_cast<unsigned int>(extendedError));

    std::wstring errorText = result.ErrorText().c_str();
    if (!TrimCopy(errorText).empty())
        Log(GetUiStringsSnapshot()->comRegistrationDeploymentMessage.c_str(), errorText.c_str());
}

static void LogComRegistrationOperationFailure(
    const DeploymentOperation& op,
    FoundationAsyncStatus status)
{
    Log(GetUiStringsSnapshot()->comRegistrationStatusFailed.c_str(), static_cast<int>(status));

    HRESULT asyncError = op.ErrorCode().value;
    if (asyncError != S_OK)
        Log(GetUiStringsSnapshot()->comRegistrationAsyncError.c_str(), static_cast<unsigned int>(asyncError));

    try
    {
        LogComRegistrationDeploymentResult(op.GetResults());
    }
    catch (const winrt::hresult_error& e)
    {
        HRESULT getResultsError = e.code().value;
        if (getResultsError != S_OK && getResultsError != asyncError)
            Log(GetUiStringsSnapshot()->comRegistrationAsyncError.c_str(), static_cast<unsigned int>(getResultsError));
        if (!std::wstring(e.message().c_str()).empty())
            Log(GetUiStringsSnapshot()->comExceptionMessage.c_str(), e.message().c_str());
    }
}

struct WinrtApartmentGuard
{
    bool initialized = false;
    bool changedMode = false;

    explicit WinrtApartmentGuard(winrt::apartment_type type)
    {
        try
        {
            winrt::init_apartment(type);
            initialized = true;
        }
        catch (const winrt::hresult_error& e)
        {
            if (e.code() != RPC_E_CHANGED_MODE)
                throw;
            changedMode = true;
        }
    }

    ~WinrtApartmentGuard()
    {
        if (initialized)
            winrt::uninit_apartment();
    }

    WinrtApartmentGuard(const WinrtApartmentGuard&) = delete;
    WinrtApartmentGuard& operator=(const WinrtApartmentGuard&) = delete;
};

static bool NormalizeManifestPathForComRegistration(const std::wstring& rawPath, std::wstring& normalizedPath)
{
    normalizedPath.clear();
    std::wstring trimmed = TrimCopy(rawPath);
    if (trimmed.empty())
        return false;

    DWORD need = GetFullPathNameW(trimmed.c_str(), 0, nullptr, nullptr);
    if (!need)
        return false;

    std::vector<wchar_t> full(need);
    DWORD n = GetFullPathNameW(trimmed.c_str(), static_cast<DWORD>(full.size()), full.data(), nullptr);
    if (!n || n >= full.size())
        return false;

    std::wstring p(full.data(), n);
    if (p.rfind(L"\\\\?\\UNC\\", 0) == 0)
        p = L"\\\\" + p.substr(8);
    else if (p.rfind(L"\\\\?\\", 0) == 0 && p.rfind(L"\\\\?\\Volume{", 0) != 0)
        p.erase(0, 4);

    while (p.size() > 3 && (p.back() == L'\\' || p.back() == L'/'))
        p.pop_back();

    const DWORD attrs = GetFileAttributesW(p.c_str());
    if (attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0)
    {
        if (!p.empty() && p.back() != L'\\' && p.back() != L'/')
            p.push_back(L'\\');
        p += L"AppxManifest.xml";
    }

    HANDLE file = CreateFileW(p.c_str(), FILE_READ_ATTRIBUTES,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (file != INVALID_HANDLE_VALUE)
    {
        std::vector<wchar_t> finalBuf(32768);
        const DWORD finalLen = GetFinalPathNameByHandleW(
            file, finalBuf.data(), static_cast<DWORD>(finalBuf.size()),
            FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
        CloseHandle(file);
        if (finalLen > 0 && finalLen < finalBuf.size())
        {
            p.assign(finalBuf.data(), finalLen);
            if (p.rfind(L"\\\\?\\UNC\\", 0) == 0)
                p = L"\\\\" + p.substr(8);
            else if (p.rfind(L"\\\\?\\", 0) == 0 && p.rfind(L"\\\\?\\Volume{", 0) != 0)
                p.erase(0, 4);
        }
    }
    else
    {
        DWORD longNeed = GetLongPathNameW(p.c_str(), nullptr, 0);
        if (longNeed > 0)
        {
            std::vector<wchar_t> longBuf(longNeed);
            const DWORD longLen = GetLongPathNameW(p.c_str(), longBuf.data(), static_cast<DWORD>(longBuf.size()));
            if (longLen > 0 && longLen < longBuf.size())
                p.assign(longBuf.data(), longLen);
        }
    }

    const size_t slash = p.find_last_of(L"\\/");
    const std::wstring fileName = (slash == std::wstring::npos) ? p : p.substr(slash + 1);
    if (!IEquals(fileName, L"AppxManifest.xml"))
        return false;

    if (slash != std::wstring::npos)
        p.replace(slash + 1, fileName.size(), L"AppxManifest.xml");

    normalizedPath = std::move(p);
    return true;
}

static AppxRegistrationResult Appx_Register_COM_InProcessMta(const std::wstring& manifestPath, bool allowWorkerFallback)
{
    try
    {
        if (allowWorkerFallback)
            LogText(GetUiStringsSnapshot()->usingComRegistration);

        WinrtApartmentGuard apartment(winrt::apartment_type::multi_threaded);
        if (apartment.changedMode)
        {
            if (!allowWorkerFallback)
                return AppxRegistrationResult::Failed;

            AppxRegistrationResult workerResult = AppxRegistrationResult::Failed;
            try
            {
                std::thread worker([&manifestPath, &workerResult]()
                {
                    workerResult = Appx_Register_COM_InProcessMta(manifestPath, false);
                });
                worker.join();
            }
            catch (...)
            {
                return AppxRegistrationResult::Failed;
            }
            return workerResult;
        }

        using namespace winrt::Windows::Management::Deployment;
        using namespace winrt::Windows::Foundation;
        using namespace winrt::Windows::Foundation::Collections;

        const auto pmFactory = aip::AcquireUncachedActivationFactory<PackageManager, winrt::Windows::Foundation::IActivationFactory>();
        auto pm = pmFactory.ActivateInstance<PackageManager>();

        std::wstring normalizedManifestPath;
        if (!NormalizeManifestPathForComRegistration(manifestPath, normalizedManifestPath))
        {
            LogText(GetUiStringsSnapshot()->invalidManifestPath);
            return AppxRegistrationResult::Failed;
        }

        std::wstring uriStr = MakeFileUri(normalizedManifestPath);
        if (uriStr.empty())
        {
            LogText(GetUiStringsSnapshot()->invalidManifestPath);
            return AppxRegistrationResult::Failed;
        }
        Log(GetUiStringsSnapshot()->comRegistrationUri.c_str(), uriStr.c_str());
        const auto uriFactory = aip::AcquireUncachedActivationFactory<Uri, IUriRuntimeClassFactory>();
        auto uri = uriFactory.CreateUri(winrt::hstring(uriStr));

        IVector<Uri> deps = winrt::single_threaded_vector<Uri>();

        const auto supportsForceUpdateFromAnyVersion = []() -> bool
        {
            // DeploymentOptions::ForceUpdateFromAnyVersion was introduced in Windows 10 1809 (build 17763).
            using RtlGetVersionFn = LONG(WINAPI*)(OSVERSIONINFOW*);
            const HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
            const auto rtlGetVersion = ntdll ? reinterpret_cast<RtlGetVersionFn>(GetProcAddress(ntdll, "RtlGetVersion")) : nullptr;
            OSVERSIONINFOW version{};
            version.dwOSVersionInfoSize = sizeof(version);
            return rtlGetVersion && rtlGetVersion(&version) >= 0 && version.dwMajorVersion >= 10 && version.dwBuildNumber >= 17763;
        };
        const DeploymentOptions options = supportsForceUpdateFromAnyVersion()
            ? (DeploymentOptions::DevelopmentMode | DeploymentOptions::ForceUpdateFromAnyVersion)
            : DeploymentOptions::DevelopmentMode;
        auto op = pm.RegisterPackageAsync(
            uri,
            deps,
            options
        );

        int timeoutMs = IniReadClampedI(L"Settings", L"ComRegistrationTimeoutMs", 120000, 0, 600000);
        int cancelWaitMs = IniReadClampedI(L"Settings", L"ComRegistrationCancelWaitMs", 5000, 0, 60000);
        std::wstring timeoutDisplay = TimeoutDisplayText(timeoutMs);
        Log(GetUiStringsSnapshot()->comRegistrationTimeoutDetails.c_str(), timeoutDisplay.c_str(), cancelWaitMs);
        if (timeoutMs > 0)
        {
            auto status = op.wait_for(std::chrono::milliseconds(timeoutMs));
            if (status == winrt::Windows::Foundation::AsyncStatus::Started)
            {
                op.Cancel();
                LogText(GetUiStringsSnapshot()->comRegistrationTimedOut);

                if (cancelWaitMs <= 0)
                    return AppxRegistrationResult::TimeoutUncertain;

                status = op.wait_for(std::chrono::milliseconds(cancelWaitMs));
                if (status == winrt::Windows::Foundation::AsyncStatus::Started)
                {
                    LogText(GetUiStringsSnapshot()->comRegistrationCancelStillRunning);
                    return AppxRegistrationResult::TimeoutUncertain;
                }
            }
            if (status == winrt::Windows::Foundation::AsyncStatus::Canceled)
            {
                LogComRegistrationOperationFailure(op, status);
                return AppxRegistrationResult::Failed;
            }
            if (status == winrt::Windows::Foundation::AsyncStatus::Error)
            {
                LogComRegistrationOperationFailure(op, status);
                return AppxRegistrationResult::Failed;
            }
        }

        DeploymentResult result = op.get(); // wait/throw if Windows deployment reports an error

        if (op.Status() == winrt::Windows::Foundation::AsyncStatus::Completed)
        {
            LogComRegistrationDeploymentResult(result);
            if (FAILED(static_cast<HRESULT>(result.ExtendedErrorCode().value)))
                return AppxRegistrationResult::Failed;
            LogText(GetUiStringsSnapshot()->comRegistrationSuccess);
            return AppxRegistrationResult::Success;
        }
        else
        {
            LogComRegistrationOperationFailure(op, op.Status());
            return AppxRegistrationResult::Failed;
        }
    }
    catch (const winrt::hresult_error& e)
    {
        Log(GetUiStringsSnapshot()->comRegistrationException.c_str(), e.code().value);
        Log(GetUiStringsSnapshot()->comExceptionMessage.c_str(), e.message().c_str());
        return AppxRegistrationResult::Failed;
    }
    catch (const std::exception& ex)
    {
        Log(GetUiStringsSnapshot()->comExceptionMessage.c_str(), ExceptionTextToWide(ex).c_str());
        return AppxRegistrationResult::Failed;
    }
    catch (...)
    {
        Log(GetUiStringsSnapshot()->comExceptionMessage.c_str(), GetUiStringsSnapshot()->unknownException.c_str());
        return AppxRegistrationResult::Failed;
    }
}

static AppxRegistrationResult Appx_Register_COM_InProcess(const std::wstring& manifestPath)
{
    return Appx_Register_COM_InProcessMta(manifestPath, true);
}

static void InitializeComRegistrationHelperRuntime()
{
    bool initialIniCreated = EnsureInitialIniTemplate();
    if (!initialIniCreated)
        NormalizeIniToUtf8BomIfNeeded();

    EnsureIniDefaults();
    EnsureIniStringDefaults();
    UpgradeRenamedStringDefaults();
    LoadUiStrings();

    g_logging = IniReadI(L"Settings", L"Logging", 1) != 0;
    SetLogPathCopy(EffectiveConfiguredLogPath());
    g_logBufferLines = IniReadClampedI(L"Settings", L"LogBufferLines", 128, 1, 100000);
    g_logAppendLockWaitMs = IniReadClampedI(L"Settings", L"LogAppendLockWaitMs", 1000, 0, 60000);
    g_iniWriteLockWaitMs = IniReadClampedI(L"Settings", L"IniWriteLockWaitMs", 5000, 0, 60000);
    g_iniCacheRefreshMs = IniReadClampedI(L"Settings", L"IniCacheRefreshMs", 250, 0, 60000);
    FlushStartupWarnings();
}

static int RunComRegistrationHelper(const std::wstring& manifestPath)
{
    InitializeComRegistrationHelperRuntime();

    if (TrimCopy(manifestPath).empty())
    {
        LogText(GetUiStringsSnapshot()->invalidManifestPath);
        return 1;
    }

    AppxRegistrationResult result = Appx_Register_COM_InProcess(manifestPath);
    switch (result)
    {
    case AppxRegistrationResult::Success:
        return 0;
    case AppxRegistrationResult::TimeoutUncertain:
        return 2;
    case AppxRegistrationResult::Failed:
    default:
        return 1;
    }
}

static AppxRegistrationResult Appx_Register_COM_OutOfProcess(const std::wstring& manifestPath)
{
    LogText(GetUiStringsSnapshot()->usingComRegistration);

    const int timeoutMs = IniReadClampedI(L"Settings", L"ComRegistrationTimeoutMs", 120000, 0, 600000);
    const int cancelWaitMs = IniReadClampedI(L"Settings", L"ComRegistrationCancelWaitMs", 5000, 0, 60000);
    std::wstring timeoutDisplay = TimeoutDisplayText(timeoutMs);
    Log(GetUiStringsSnapshot()->comRegistrationTimeoutDetails.c_str(), timeoutDisplay.c_str(), cancelWaitMs);

    if (g_exePath.empty())
    {
        LogWin32Failure(L"GetModuleFileNameW", ERROR_INVALID_DATA);
        return AppxRegistrationResult::Failed;
    }

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;

    PROCESS_INFORMATION pi{};
    std::wstring cmdline = QuoteCommandLineArg(g_exePath) + L" " +
        COM_REGISTRATION_HELPER_ARG + L" " + QuoteCommandLineArg(manifestPath);
    AppendCommandLineForwardedOptions(cmdline);
    std::wstring workingDir = GetExeDir();

    BOOL ok = CreateProcessW(g_exePath.c_str(), &cmdline[0], nullptr, nullptr, FALSE,
        CREATE_NO_WINDOW, nullptr, workingDir.empty() ? nullptr : workingDir.c_str(), &si, &pi);
    if (!ok)
    {
        LogWin32Failure(L"CreateProcessW(COM registration helper)");
        return AppxRegistrationResult::Failed;
    }

    Log(GetUiStringsSnapshot()->comRegistrationHelperStarted.c_str(), pi.dwProcessId);

    DWORD waitMs = timeoutMs > 0 ? static_cast<DWORD>(timeoutMs + cancelWaitMs + 5000) : INFINITE;
    DWORD waitResult = WaitForSingleObject(pi.hProcess, waitMs);
    if (waitResult == WAIT_TIMEOUT)
    {
        LogText(GetUiStringsSnapshot()->comRegistrationHelperTimedOut);
        bool helperExitConfirmed = false;
        if (!TerminateProcess(pi.hProcess, 3))
        {
            Log(GetUiStringsSnapshot()->comRegistrationHelperTerminateFailed.c_str(), pi.dwProcessId);
        }
        else if (cancelWaitMs > 0)
        {
            DWORD terminateWait = WaitForSingleObject(pi.hProcess, static_cast<DWORD>(cancelWaitMs));
            if (terminateWait == WAIT_TIMEOUT)
                Log(GetUiStringsSnapshot()->comRegistrationHelperStillRunning.c_str(), pi.dwProcessId);
            else if (terminateWait == WAIT_FAILED)
                LogWin32Failure(L"WaitForSingleObject(COM registration helper terminate)");
            else
            {
                helperExitConfirmed = true;
                Log(GetUiStringsSnapshot()->comRegistrationHelperTerminated.c_str(), pi.dwProcessId);
            }
        }
        else if (WaitForSingleObject(pi.hProcess, 0) == WAIT_OBJECT_0)
        {
            helperExitConfirmed = true;
            Log(GetUiStringsSnapshot()->comRegistrationHelperTerminated.c_str(), pi.dwProcessId);
        }

        if (!helperExitConfirmed)
        {
            DWORD finalWait = WaitForSingleObject(pi.hProcess, 0);
            if (finalWait == WAIT_OBJECT_0)
            {
                Log(GetUiStringsSnapshot()->comRegistrationHelperTerminated.c_str(), pi.dwProcessId);
            }
            else if (finalWait == WAIT_FAILED)
            {
                LogWin32Failure(L"WaitForSingleObject(COM registration helper final)");
            }
            else
            {
                MarkRegistrationUnresolved(GetUiStringsSnapshot()->comRegistrationHelperTimedOut, pi.hProcess, pi.dwProcessId);
                pi.hProcess = nullptr;
            }
        }

        CloseHandle(pi.hThread);
        if (pi.hProcess)
            CloseHandle(pi.hProcess);
        return AppxRegistrationResult::TimeoutUncertain;
    }

    if (waitResult == WAIT_FAILED)
    {
        LogWin32Failure(L"WaitForSingleObject(COM registration helper)");
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return AppxRegistrationResult::Failed;
    }

    DWORD exitCode = 1;
    if (!GetExitCodeProcess(pi.hProcess, &exitCode))
    {
        LogWin32Failure(L"GetExitCodeProcess(COM registration helper)");
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return AppxRegistrationResult::Failed;
    }

    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);

    Log(GetUiStringsSnapshot()->comRegistrationHelperExitCode.c_str(), exitCode);
    if (exitCode == 0)
        return AppxRegistrationResult::Success;
    if (exitCode == 2)
        return AppxRegistrationResult::TimeoutUncertain;
    if ((exitCode & 0x80000000UL) != 0)
        Log(GetUiStringsSnapshot()->comRegistrationHelperCrashed.c_str(), exitCode);
    return AppxRegistrationResult::Failed;
}

AppxRegistrationResult Appx_Register_COM(const std::wstring& manifestPath)
{
    if (IniReadI(L"Settings", L"ComRegistrationUseHelper", 0) != 0)
        return Appx_Register_COM_OutOfProcess(manifestPath);
    return Appx_Register_COM_InProcess(manifestPath);
}
