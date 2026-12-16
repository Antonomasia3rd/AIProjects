static std::wstring ExceptionTextToWide(const std::exception& ex)
{
    const char* text = ex.what();
    if (text && *text)
    {
        size_t len = 0;
        while (text[len])
            ++len;

        const BYTE* begin = reinterpret_cast<const BYTE*>(text);
        std::vector<BYTE> bytes(begin, begin + len);
        std::wstring decoded = DecodeProcessOutput(bytes);
        if (!decoded.empty())
            return decoded;
    }

    return GetUiStringsSnapshot()->unknownException.empty() ? L"unknown exception" : GetUiStringsSnapshot()->unknownException;
}

static std::wstring UnknownExceptionText()
{
    return GetUiStringsSnapshot()->unknownException.empty() ? L"unknown exception" : GetUiStringsSnapshot()->unknownException;
}
// -----------------------------------------------------------------------------
// Helpers
// -----------------------------------------------------------------------------

static void WriteConsoleLine(const std::wstring& line)
{
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    if (h != INVALID_HANDLE_VALUE && GetConsoleMode(h, &mode))
    {
        std::wstring s = line;
        s += L"\r\n";
        DWORD written = 0;
        if (WriteConsoleW(h, s.c_str(), (DWORD)s.size(), &written, nullptr))
            return;
    }

    fwprintf(stdout, L"%ls\n", line.c_str());
    fflush(stdout);
}

static std::wstring GetLogPathCopy()
{
    std::lock_guard<std::mutex> lk(g_pathMutex);
    return g_logPath;
}

static void SetLogPathCopy(const std::wstring& path)
{
    std::lock_guard<std::mutex> lk(g_pathMutex);
    g_logPath = path;
}

std::wstring Win32ErrorString(DWORD err);
static std::wstring FormatWideV(const wchar_t* fmt, va_list ap);
std::wstring FormatWide(const wchar_t* fmt, ...);
bool HasMatchingPrintfSpecifiers(const std::wstring& candidate, const std::wstring& defaultFmt);

void Log(const wchar_t* fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    std::wstring msg = FormatWideV(fmt, ap);
    va_end(ap);

    SYSTEMTIME st; GetLocalTime(&st);
    wchar_t ts[64];
    swprintf(ts, 64, L"[%04d-%02d-%02d %02d:%02d:%02d] ",
        static_cast<int>(st.wYear),
        static_cast<int>(st.wMonth),
        static_cast<int>(st.wDay),
        static_cast<int>(st.wHour),
        static_cast<int>(st.wMinute),
        static_cast<int>(st.wSecond));

    std::wstring line = ts + msg;

    std::wstring logPath;
    std::wstring formattedLine;
    bool shouldWriteFile = false;
    {
        std::lock_guard<std::mutex> lk(g_logMutex);
        int configuredMaxLogLines = g_logBufferLines.load();
        if (configuredMaxLogLines < 1) configuredMaxLogLines = 1;
        if (configuredMaxLogLines > 100000) configuredMaxLogLines = 100000;
        size_t maxLogLines = static_cast<size_t>(configuredMaxLogLines);
        g_logBuf.SetMaxLines(maxLogLines);
        g_logBuf.Push(line);
        if (g_console)
            WriteConsoleLine(line);

        if (g_logging)
        {
            logPath = GetLogPathCopy();
            if (!logPath.empty())
            {
                formattedLine = line + L"\r\n";
                shouldWriteFile = true;
            }
        }
    }

    if (shouldWriteFile)
    {
        if (AppendUtf8TextFile(logPath, formattedLine))
        {
            g_logWriteFailureReported = false;
        }
        else
        {
            DWORD err = GetLastError();
            if (err == ERROR_SUCCESS)
                err = ERROR_WRITE_FAULT;
            if (!g_logWriteFailureReported.exchange(true))
            {
                const auto ui = GetUiStringsSnapshot();
                const wchar_t* failureFmt = ui->logWriteFailed.empty()
                    ? L"[!] Log file write failed (error %lu: %s): %s"
                    : ui->logWriteFailed.c_str();
                std::wstring failureLine = ts + FormatWide(failureFmt, err, Win32ErrorString(err).c_str(), logPath.c_str());
                std::lock_guard<std::mutex> lk(g_logMutex);
                g_logBuf.Push(failureLine);
                if (g_console)
                    WriteConsoleLine(failureLine);
            }
        }
    }
}

void LogText(const std::wstring& text)
{
    Log(L"%ls", text.c_str());
}

static errno_t BindConsoleStreams()
{
    FILE* f = nullptr;
    errno_t firstError = freopen_s(&f, "CONOUT$", "w", stdout);
    errno_t error = freopen_s(&f, "CONOUT$", "w", stderr);
    if (firstError == 0)
        firstError = error;
    error = freopen_s(&f, "CONIN$", "r", stdin);
    if (firstError == 0)
        firstError = error;
    ConfigureConsoleCP();
    return firstError;
}

static void ReplayLogBufferToConsole()
{
    std::lock_guard<std::mutex> lk(g_logMutex);
    for (const auto& line : g_logBuf.Snapshot())
        WriteConsoleLine(line);
}

static void LogWin32FailureText(const wchar_t* what, DWORD err)
{
    const auto ui = GetUiStringsSnapshot();
    const wchar_t* fmt = ui->win32FailureFmt.empty()
        ? L"[!] %s failed (error %lu: %s)."
        : ui->win32FailureFmt.c_str();
    Log(fmt, what, err, Win32ErrorString(err).c_str());
}

void LogWin32Failure(const wchar_t* what, DWORD err = GetLastError())
{
    LogWin32FailureText(what, err);
}

#include "../idle_maintenance.h"
static std::atomic<std::uint64_t> g_lastIdleMemoryTrim(aip::idle::Never);
static bool GenerationWorkPending();
static void TrimIdleWorkingSetIfConfigured()
{
    const bool compact = g_compactCrtHeapOnIdle.load(), trim = g_trimWorkingSetOnIdle.load();
    if ((!compact && !trim) || GenerationWorkPending() || !aip::idle::Claim(g_lastIdleMemoryTrim, GetTickCount64(),
            static_cast<std::uint64_t>((std::max)(0, g_idleTrimIntervalMs.load())))) return;
#ifdef DESKTOPSTUB_TEST_IDLE_MEMORY_TRIM
    DESKTOPSTUB_TEST_IDLE_MEMORY_TRIM(compact, trim);
#else
    if (compact)
    {
        errno = 0;
        int heapStatus = _heapmin();
        if (heapStatus != 0 && errno != 0)
            Log(L"[w] _heapmin failed while compacting the idle CRT heap, errno=%d.", errno);
    }

    if (!trim)
        return;

    // This trims the resident working set that Task Manager shows as "Memory".
    // It does not discard program state; pages are faulted back only if needed.
    SetLastError(ERROR_SUCCESS);
    if (!SetProcessWorkingSetSize(GetCurrentProcess(), static_cast<SIZE_T>(-1), static_cast<SIZE_T>(-1)))
    {
        DWORD err = GetLastError();
        if (err != ERROR_SUCCESS)
            LogWin32FailureText(GetUiStringsSnapshot()->trimWorkingSetOperation.c_str(), err);
    }
#endif
}

static void ApplyConsoleSetting(bool enable, bool writeIni, bool logState)
{
    std::lock_guard<std::mutex> applyLock(g_consoleApplyMutex);
    bool attached = GetConsoleWindow() != nullptr;

    if (enable)
    {
        if (g_consoleAttached && attached)
        {
            g_console = true;
        }
        else
        {
            if (!attached)
            {
                if (!AllocConsole())
                {
                    DWORD err = GetLastError();
                    g_console = false;
                    g_consoleAttached = false;
                    LogWin32FailureText(L"AllocConsole", err);
                    if (writeIni && !IniWrite(L"Settings", L"ShowConsole", L"0"))
                        return;
                    return;
                }
            }

            if (!SetConsoleCtrlHandler(ConsoleCtrlHandler, TRUE))
                LogWin32FailureText(L"SetConsoleCtrlHandler", GetLastError());
            errno_t streamBindError = 0;
            {
                std::lock_guard<std::mutex> logLock(g_logMutex);
                streamBindError = BindConsoleStreams();
                g_consoleAttached = true;
                g_console = true;
            }
            ReplayLogBufferToConsole();
            if (streamBindError != 0)
                Log(L"[w] One or more CRT console streams could not be rebound (errno=%d).", static_cast<int>(streamBindError));
            LogText(GetUiStringsSnapshot()->consoleAllocated);
        }
    }
    else
    {
        std::lock_guard<std::mutex> logLock(g_logMutex);
        const bool hadConsole = attached || g_consoleAttached;
        g_console = false;
        if (hadConsole)
            FreeConsole();
        g_consoleAttached = false;
    }

    if (writeIni && !IniWrite(L"Settings", L"ShowConsole", g_console ? L"1" : L"0"))
        return;
    if (logState)
    {
        const auto ui = GetUiStringsSnapshot();
        Log(ui->consoleSummary.c_str(), g_console ? ui->onText.c_str() : ui->offText.c_str());
    }
}

static void FlushStartupWarnings()
{
    std::vector<std::wstring> warnings;
    {
        std::lock_guard<std::mutex> lk(g_startupWarningMutex);
        warnings.swap(g_startupWarnings);
    }

    for (const auto& warning : warnings)
        LogText(warning);
}

int IniReadI(const wchar_t* s, const wchar_t* k, int d)
{
    std::wstring value;
    if (!aip::content::TryReadTilePolicy(s ? s : L"", k ? k : L"", value) && !ReadIniValueCached(s, k, value))
        return d;

    if (s && k && IsDesktopStubDisplayBoolSetting(s, k))
    {
        bool enabled = false;
        return aip::ParseBoolValue(value, enabled) ? (enabled ? 1 : 0) : d;
    }
    int parsed = 0;
    return aip::ParseIntValue(value, parsed) ? parsed : d;
}

static int ClampInt(int value, int minValue, int maxValue)
{
    return std::max(minValue, std::min(value, maxValue));
}

static int ElapsedMs(steady_clock::time_point start, steady_clock::time_point end)
{
    auto ms = duration_cast<milliseconds>(end - start).count();
    if (ms < 0) return 0;
    if (ms > INT_MAX) return INT_MAX;
    return static_cast<int>(ms);
}

static int IniReadClampedI(const wchar_t* s, const wchar_t* k, int d, int minValue, int maxValue)
{
    return ClampInt(IniReadI(s, k, d), minValue, maxValue);
}

static std::wstring EffectiveConfiguredLogPath();

static void LoadRuntimeSettingsFromIni(bool includeTrayIcon, bool allowConsole = true)
{
    g_logging = IniReadI(L"Settings", L"Logging", 1) != 0;
    if (includeTrayIcon)
    {
        g_tray = IniReadI(L"Settings", L"TrayIcon", 1) != 0;
    }
    // One monitor routes the current profile into wallpaper or composition.
    g_contentSource = static_cast<int>(ParseContentSourceValue(
        IniReadS(L"Settings", L"ContentSource", L"Wallpaper")));
    SetLogPathCopy(EffectiveConfiguredLogPath());

    if (allowConsole)
        ApplyConsoleSetting(IniReadI(L"Settings", L"ShowConsole", 0) != 0, false, false);
    g_generateOnStartup = IniReadI(L"Settings", L"GenerateOnStartup", 1) != 0;
    g_generateOnStartupOnlyWhenChanged = IniReadI(L"Settings", L"GenerateOnStartupOnlyWhenChanged", 1) != 0;
    g_liveTileUpdateMode = static_cast<int>(ParseLiveTileUpdateModeValue(
        IniReadS(L"Settings", L"ExperimentalLiveTileUpdate", L"Auto")));
    g_liveTileTemplateStyle = static_cast<int>(ParseLiveTileTemplateStyleValue(
        IniReadS(L"Settings", L"LiveTileTemplateStyle", L"Adaptive")));
    g_liveTileBranding = static_cast<int>(ParseLiveTileBrandingValue(
        IniReadS(L"Settings", L"LiveTileBranding", L"Auto")));
    g_liveTileRelaunchOnSwitch = IniReadI(L"Settings", L"LiveTileRelaunchOnSwitch", 1) != 0;
    g_clearLiveTileOnShutdown = IniReadI(L"Settings", L"ClearLiveTileOnShutdown", 1) != 0;
    g_manifestCompatibilityTarget = static_cast<int>(ParseManifestCompatibilityTargetValue(
        IniReadS(L"Settings", L"AppxManifestTarget", L"Windows10")));
    g_hideDisabled = IniReadI(L"Settings", L"HideDisabledEntries", 0) != 0;
    g_generateDesktopIconForDisabledEntries = IniReadI(L"Settings", L"GenerateDesktopIconForDisabledEntries", 1) != 0;
    g_deleteDisabledAssets = IniReadI(L"Settings", L"DeleteDisabledAssets", 0) != 0;
    g_generateScaleAuto = IniReadI(L"Settings", L"GenerateScaleAuto", 1) != 0;
    g_generateScale100 = IniReadI(L"Settings", L"GenerateScale100", 1) != 0;
    g_generateScale125 = IniReadI(L"Settings", L"GenerateScale125", 1) != 0;
    g_generateScale150 = IniReadI(L"Settings", L"GenerateScale150", 1) != 0;
    g_generateScale200 = IniReadI(L"Settings", L"GenerateScale200", 0) != 0;
    g_generateScale400 = IniReadI(L"Settings", L"GenerateScale400", 0) != 0;
    g_showMenuAsDropdown = IniReadI(L"Settings", L"ShowMenuAsDropdown", 1) != 0;
    g_notificationsEnabled = IniReadI(L"Settings", L"NotificationsEnabled", 1) != 0;
    g_notifyOnStart = IniReadI(L"Settings", L"NotifyOnStart", 0) != 0;
    g_notifyOnSuccess = IniReadI(L"Settings", L"NotifyOnSuccess", 0) != 0;
    g_notifyOnFailure = IniReadI(L"Settings", L"NotifyOnFailure", 1) != 0;
    g_notifyOnBusy = IniReadI(L"Settings", L"NotifyOnBusy", 0) != 0;
    g_notifyOnAlreadyRunning = IniReadI(L"Settings", L"NotifyOnAlreadyRunning", 0) != 0;
    g_notifyOnSingleInstanceFailure = IniReadI(L"Settings", L"NotifyOnSingleInstanceFailure", 1) != 0;
    g_listenWallpaper = IniReadI(L"Settings", L"ListenWallpaper", 1) != 0;
    g_listenFit = IniReadI(L"Settings", L"ListenFit", 1) != 0;
    g_disableFitting = IniReadI(L"Settings", L"DisableFitting", 0) != 0;
    g_wallpaperDetectionFallbackOnInvalid = IniReadI(L"Settings", L"WallpaperDetectionFallbackOnInvalid", 1) != 0;
    g_notificationTimeoutMs = IniReadClampedI(L"Settings", L"NotificationTimeoutMs", 4000, 1000, 60000);
    g_shutdownInitialNoticeMs = IniReadClampedI(L"Settings", L"ShutdownInitialNoticeMs", 1000, 250, 60000);
    g_shutdownRepeatNoticeMs = IniReadClampedI(L"Settings", L"ShutdownRepeatNoticeMs", 5000, 250, 60000);
    g_trayIconHiddenDelayMs = IniReadClampedI(L"Settings", L"TrayIconHiddenDelayMs", 750, 0, 10000);
    g_logBufferLines = IniReadClampedI(L"Settings", L"LogBufferLines", 128, 1, 100000);
    g_logAppendLockWaitMs = IniReadClampedI(L"Settings", L"LogAppendLockWaitMs", 1000, 0, 60000);
    g_maxLogFileBytes = static_cast<std::uint64_t>(IniReadClampedI(
        L"Settings",
        L"MaxLogFileBytes",
        static_cast<int>(kDefaultMaxLogFileBytes),
        0,
        1024 * 1024 * 1024));
    g_verboseTileLogs = IniReadI(L"Settings", L"VerboseTileLogs", 0) != 0;
    g_iniWriteLockWaitMs = IniReadClampedI(L"Settings", L"IniWriteLockWaitMs", 5000, 0, 60000);
    g_trimWorkingSetOnIdle = IniReadI(L"Settings", L"TrimWorkingSetOnIdle", 1) != 0;
    g_compactCrtHeapOnIdle = IniReadI(L"Settings", L"CompactCrtHeapOnIdle", 1) != 0;
    g_idleTrimIntervalMs = IniReadClampedI(L"Settings", L"IdleTrimIntervalMs", 60000, 0, 3600000);
    g_keepGdiPlusLoaded = IniReadI(L"Settings", L"KeepGdiPlusLoaded", 0) != 0;
    g_pollInitialDebounceBypassMs = IniReadClampedI(L"Settings", L"PollInitialDebounceBypassMs", 5000, 0, 60000);
    g_wallpaperDetectionLogRepeatMs = IniReadClampedI(L"Settings", L"WallpaperDetectionLogRepeatMs", 60000, 0, 3600000);
    g_powerShellOutputMessageBoxChars = IniReadClampedI(L"Settings", L"PowerShellOutputMessageBoxChars", 6000, 0, 60000);
    g_iniCacheRefreshMs = IniReadClampedI(L"Settings", L"IniCacheRefreshMs", 250, 0, 60000);
}

static void ReloadRuntimeSettingsFromIni()
{
    // TrayIcon is session-scoped after startup; do not resurrect or hide it
    // because the INI changed while this instance is already running.
    LoadRuntimeSettingsFromIni(false);
}

static std::wstring IntToWString(int value)
{
    wchar_t buf[32];
    swprintf(buf, _countof(buf), L"%d", value);
    return buf;
}

static std::wstring TimeoutDisplayText(int timeoutMs)
{
    if (timeoutMs <= 0)
        return GetUiStringsSnapshot()->timeoutInfiniteText.empty() ? L"infinite" : GetUiStringsSnapshot()->timeoutInfiniteText;
    return IntToWString(timeoutMs) + L" ms";
}

std::wstring IniReadS(const wchar_t* s, const wchar_t* k, const wchar_t* d)
{
    std::wstring out;
    if (aip::content::TryReadTilePolicy(s ? s : L"", k ? k : L"", out))
        return out;
    if (ReadIniValueCached(s, k, out))
        return out;
    return d ? d : L"";
}

bool IniWrite(const wchar_t* s, const wchar_t* k, const wchar_t* v)
{
    if (WriteIniValue(s, k, v))
        return true;

    DWORD err = GetLastError();
    if (err == ERROR_SUCCESS)
        err = ERROR_WRITE_FAULT;

    const auto ui = GetUiStringsSnapshot();
    const wchar_t* fmt = ui->iniWriteFailed.empty()
        ? L"[!] Failed to write INI value [%s] %s (error %lu: %s)."
        : ui->iniWriteFailed.c_str();
    Log(fmt, s ? s : L"", k ? k : L"", err, Win32ErrorString(err).c_str());
    return false;
}

