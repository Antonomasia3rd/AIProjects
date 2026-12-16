#ifndef AIP_DEPENDENCIES_LOGGING_INC
#define AIP_DEPENDENCIES_LOGGING_INC

namespace aip
{
struct Utf8LoggerOptions
{
    bool enabled = true;
    bool fileEnabled = true;
    bool consoleEnabled = false;
    bool writeUtf8Bom = true;
    bool reportFileWriteFailuresToRecent = true;
    DWORD lockWaitMs = 5000;
    std::wstring filePath;
    size_t maxRecentLines = 250;
    std::uint64_t maxFileBytes = 0;
};

class ExclusiveFileRangeLock
{
public:
    explicit ExclusiveFileRangeLock(HANDLE file, DWORD waitMs = INFINITE)
        : file_(file), overlapped_{}
    {
        if (file_ == INVALID_HANDLE_VALUE)
        {
            error_ = ERROR_INVALID_HANDLE;
            return;
        }

        if (waitMs == INFINITE)
        {
            if (LockFileEx(file_, LOCKFILE_EXCLUSIVE_LOCK, 0, MAXDWORD, MAXDWORD, &overlapped_))
            {
                locked_ = true;
            }
            else
            {
                error_ = GetLastError();
            }
            return;
        }

        ULONGLONG start = GetTickCount64();
        for (;;)
        {
            if (LockFileEx(file_, LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY, 0, MAXDWORD, MAXDWORD, &overlapped_))
            {
                locked_ = true;
                return;
            }

            DWORD err = GetLastError();
            if (err != ERROR_LOCK_VIOLATION)
            {
                error_ = err;
                return;
            }

            ULONGLONG elapsed = GetTickCount64() - start;
            if (waitMs == 0 || elapsed >= waitMs)
            {
                error_ = ERROR_LOCK_VIOLATION;
                return;
            }

            DWORD remaining = static_cast<DWORD>(waitMs - elapsed);
            Sleep(std::min<DWORD>(remaining, 25));
        }
    }

    ~ExclusiveFileRangeLock()
    {
        if (locked_)
        {
            UnlockFileEx(file_, 0, MAXDWORD, MAXDWORD, &overlapped_);
        }
    }

    ExclusiveFileRangeLock(const ExclusiveFileRangeLock&) = delete;
    ExclusiveFileRangeLock& operator=(const ExclusiveFileRangeLock&) = delete;

    bool IsLocked() const
    {
        return locked_;
    }

    DWORD Error() const
    {
        return error_ == ERROR_SUCCESS ? ERROR_LOCK_FAILED : error_;
    }

private:
    HANDLE file_ = INVALID_HANDLE_VALUE;
    OVERLAPPED overlapped_ = {};
    bool locked_ = false;
    DWORD error_ = ERROR_SUCCESS;
};

inline HANDLE OpenAppendLogFileWithRetry(const std::wstring& filePath, DWORD waitMs)
{
    ULONGLONG start = GetTickCount64();
    for (;;)
    {
        HANDLE file = CreateFileW(
            filePath.c_str(),
            FILE_APPEND_DATA | FILE_WRITE_DATA | SYNCHRONIZE,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            nullptr,
            OPEN_ALWAYS,
            FILE_ATTRIBUTE_NORMAL,
            nullptr);
        if (file != INVALID_HANDLE_VALUE)
        {
            return file;
        }

        DWORD error = GetLastError();
        if (error != ERROR_SHARING_VIOLATION && error != ERROR_LOCK_VIOLATION)
        {
            return INVALID_HANDLE_VALUE;
        }

        ULONGLONG elapsed = GetTickCount64() - start;
        if (waitMs == 0 || (waitMs != INFINITE && elapsed >= waitMs))
        {
            SetLastError(error);
            return INVALID_HANDLE_VALUE;
        }

        DWORD delay = 25;
        if (waitMs != INFINITE)
        {
            delay = std::min<DWORD>(delay, static_cast<DWORD>(waitMs - elapsed));
        }
        Sleep(delay);
    }
}

inline bool AppendUtf8TextToFile(
    const std::wstring& filePath,
    const std::wstring& text,
    bool writeUtf8Bom = true,
    DWORD lockWaitMs = INFINITE,
    std::uint64_t maxFileBytes = 0)
{
    if (filePath.empty())
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return false;
    }

    EnsureDirectory(GetDirectoryName(filePath));
    bool ok = true;
    DWORD error = ERROR_SUCCESS;

    for (int attempt = 0; attempt < 2; ++attempt)
    {
        HANDLE file = OpenAppendLogFileWithRetry(filePath, lockWaitMs);
        if (file == INVALID_HANDLE_VALUE)
        {
            return false;
        }

        ok = true;
        error = ERROR_SUCCESS;
        bool needReopenAfterRotate = false;
        {
            ExclusiveFileRangeLock lock(file, lockWaitMs);
            if (!lock.IsLocked())
            {
                ok = false;
                error = lock.Error();
            }
            else
            {
                LARGE_INTEGER size = {};
                if (!GetFileSizeEx(file, &size))
                {
                    ok = false;
                    error = GetLastError();
                }

                if (ok &&
                    attempt == 0 &&
                    maxFileBytes > 0 &&
                    size.QuadPart > 0 &&
                    static_cast<std::uint64_t>(size.QuadPart) >= maxFileBytes)
                {
                    WIN32_FILE_ATTRIBUTE_DATA diskAttrs = {};
                    if (!GetFileAttributesExW(filePath.c_str(), GetFileExInfoStandard, &diskAttrs))
                    {
                        needReopenAfterRotate = true;
                    }
                    else
                    {
                        std::uint64_t diskSize =
                            (static_cast<std::uint64_t>(diskAttrs.nFileSizeHigh) << 32) |
                            static_cast<std::uint64_t>(diskAttrs.nFileSizeLow);
                        if (diskSize < maxFileBytes)
                        {
                            needReopenAfterRotate = true;
                        }
                        else
                        {
                            std::wstring rotatedPath = filePath + L".1";
                            if (MoveFileExW(filePath.c_str(), rotatedPath.c_str(), MOVEFILE_REPLACE_EXISTING))
                            {
                                needReopenAfterRotate = true;
                            }
                        }
                    }
                }

                if (ok && !needReopenAfterRotate)
                {
                    LARGE_INTEGER end = {};
                    if (!SetFilePointerEx(file, end, nullptr, FILE_END))
                    {
                        ok = false;
                        error = GetLastError();
                    }
                }

                if (ok && !needReopenAfterRotate && writeUtf8Bom && size.QuadPart == 0)
                {
                    static const BYTE bom[] = { 0xEF, 0xBB, 0xBF };
                    if (!WriteAllBytes(file, bom, static_cast<DWORD>(sizeof(bom))))
                    {
                        ok = false;
                        error = GetLastError();
                    }
                }

                if (ok && !needReopenAfterRotate && !text.empty())
                {
                    std::string utf8 = WideToUtf8Lossy(text);
                    if (utf8.empty())
                    {
                        ok = false;
                        error = GetLastError();
                        if (error == ERROR_SUCCESS)
                        {
                            error = ERROR_NO_UNICODE_TRANSLATION;
                        }
                    }
                    else if (utf8.size() > MAXDWORD)
                    {
                        ok = false;
                        error = ERROR_ARITHMETIC_OVERFLOW;
                    }
                    else if (!WriteAllBytes(file, utf8.data(), static_cast<DWORD>(utf8.size())))
                    {
                        ok = false;
                        error = GetLastError();
                    }
                }
            }
        }

        if (!CloseHandle(file) && ok && !needReopenAfterRotate)
        {
            ok = false;
            error = GetLastError();
        }
        if (needReopenAfterRotate)
        {
            continue;
        }
        break;
    }

    SetLastError(ok ? ERROR_SUCCESS : (error == ERROR_SUCCESS ? ERROR_WRITE_FAULT : error));
    return ok;
}

inline bool AppendUtf8LineToFile(
    const std::wstring& filePath,
    const std::wstring& line,
    bool writeUtf8Bom = true,
    DWORD lockWaitMs = INFINITE,
    std::uint64_t maxFileBytes = 0)
{
    return AppendUtf8TextToFile(filePath, line + L"\r\n", writeUtf8Bom, lockWaitMs, maxFileBytes);
}

inline bool AppendUtf16LineToFile(
    const std::wstring& filePath,
    const std::wstring& line,
    bool writeUtf16Bom = false,
    DWORD lockWaitMs = INFINITE)
{
    if (filePath.empty() || line.size() > (MAXDWORD / sizeof(wchar_t)) - 2)
    {
        SetLastError(filePath.empty() ? ERROR_INVALID_PARAMETER : ERROR_FILE_TOO_LARGE);
        return false;
    }

    std::wstring text = line + L"\r\n";
    EnsureDirectory(GetDirectoryName(filePath));
    HANDLE file = OpenAppendLogFileWithRetry(filePath, lockWaitMs);
    if (file == INVALID_HANDLE_VALUE)
    {
        return false;
    }

    bool ok = true;
    DWORD error = ERROR_SUCCESS;
    {
        ExclusiveFileRangeLock lock(file, lockWaitMs);
        if (!lock.IsLocked())
        {
            ok = false;
            error = lock.Error();
        }
        else
        {
            LARGE_INTEGER size = {};
            if (!GetFileSizeEx(file, &size))
            {
                ok = false;
                error = GetLastError();
            }

            if (ok)
            {
                LARGE_INTEGER end = {};
                if (!SetFilePointerEx(file, end, nullptr, FILE_END))
                {
                    ok = false;
                    error = GetLastError();
                }
            }

            if (ok && writeUtf16Bom && size.QuadPart == 0)
            {
                static const wchar_t bom = 0xFEFF;
                if (!WriteAllBytes(file, &bom, static_cast<DWORD>(sizeof(bom))))
                {
                    ok = false;
                    error = GetLastError();
                }
            }

            if (ok && !WriteAllBytes(
                    file,
                    text.data(),
                    static_cast<DWORD>(text.size() * sizeof(wchar_t))))
            {
                ok = false;
                error = GetLastError();
            }
        }
    }

    if (!CloseHandle(file) && ok)
    {
        ok = false;
        error = GetLastError();
    }
    SetLastError(ok ? ERROR_SUCCESS : (error == ERROR_SUCCESS ? ERROR_WRITE_FAULT : error));
    return ok;
}


class RecentLogBuffer
{
public:
    void SetMaxLines(size_t maxLines)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        maxLines_ = maxLines == 0 ? 1 : maxLines;
        TrimLocked();
    }

    size_t MaxLines() const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return maxLines_;
    }

    void Push(const std::wstring& line)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        lines_.push_back(line);
        TrimLocked();
    }

    std::vector<std::wstring> Snapshot() const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return std::vector<std::wstring>(lines_.begin(), lines_.end());
    }

    void Clear()
    {
        std::lock_guard<std::mutex> lock(mutex_);
        lines_.clear();
    }

private:
    void TrimLocked()
    {
        while (lines_.size() > maxLines_)
        {
            lines_.pop_front();
        }
    }

    mutable std::mutex mutex_;
    size_t maxLines_ = 250;
    std::deque<std::wstring> lines_;
};

class Utf8Logger
{
public:
    void Configure(const Utf8LoggerOptions& options)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        bool targetChanged =
            filePath_ != options.filePath ||
            fileEnabled_ != options.fileEnabled ||
            writeUtf8Bom_ != options.writeUtf8Bom ||
            lockWaitMs_ != options.lockWaitMs;
        enabled_ = options.enabled;
        fileEnabled_ = options.fileEnabled;
        consoleEnabled_ = options.consoleEnabled;
        writeUtf8Bom_ = options.writeUtf8Bom;
        reportFileWriteFailuresToRecent_ = options.reportFileWriteFailuresToRecent;
        lockWaitMs_ = options.lockWaitMs;
        filePath_ = options.filePath;
        maxRecentLines_ = options.maxRecentLines == 0 ? 1 : options.maxRecentLines;
        maxFileBytes_ = options.maxFileBytes;
        if (targetChanged)
        {
            ++targetGeneration_;
            ResetFileWriteFailureLocked();
        }
        TrimRecentLocked();
    }

    void SetFilePath(const std::wstring& filePath)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (filePath_ != filePath)
        {
            filePath_ = filePath;
            ++targetGeneration_;
            ResetFileWriteFailureLocked();
        }
    }

    std::wstring FilePath() const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return filePath_;
    }

    bool LastFileWriteFailed() const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return lastFileWriteFailed_;
    }

    DWORD LastFileWriteError() const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return lastFileWriteError_;
    }

    void Write(const wchar_t* level, const std::wstring& message)
    {
        SYSTEMTIME st = {};
        GetLocalTime(&st);

        wchar_t prefix[96] = {};
        _snwprintf_s(prefix,
            _countof(prefix),
            _TRUNCATE,
            L"%04u-%02u-%02u %02u:%02u:%02u [%s] ",
            st.wYear,
            st.wMonth,
            st.wDay,
            st.wHour,
            st.wMinute,
            st.wSecond,
            level != nullptr ? level : L"info");

        WriteLine(std::wstring(prefix) + message);
    }

    void WriteRawLine(const std::wstring& line)
    {
        WriteLine(line);
    }

    std::vector<std::wstring> RecentLines() const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return std::vector<std::wstring>(recent_.begin(), recent_.end());
    }

    void ClearRecent()
    {
        std::lock_guard<std::mutex> lock(mutex_);
        recent_.clear();
        ResetFileWriteFailureLocked();
    }

    void ReplayRecentToConsole() const
    {
        std::vector<std::wstring> lines;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            lines.assign(recent_.begin(), recent_.end());
        }
        for (const auto& line : lines)
        {
            WriteConsoleLine(line);
        }
    }

private:
    static void WriteConsoleLine(const std::wstring& line)
    {
        HANDLE handle = GetStdHandle(STD_OUTPUT_HANDLE);
        if (handle == nullptr || handle == INVALID_HANDLE_VALUE)
        {
            return;
        }
        DWORD mode = 0;
        if (!GetConsoleMode(handle, &mode))
        {
            return;
        }

        std::wstring output = line + L"\r\n";
        size_t offset = 0;
        while (offset < output.size())
        {
            DWORD chunk = static_cast<DWORD>((std::min<size_t>)(output.size() - offset, 16384));
            DWORD written = 0;
            if (!WriteConsoleW(handle, output.data() + offset, chunk, &written, nullptr) || written == 0)
            {
                return;
            }
            offset += written;
        }
    }

    void ResetFileWriteFailureLocked()
    {
        failureReported_ = false;
        lastFileWriteFailed_ = false;
        lastFileWriteError_ = ERROR_SUCCESS;
    }

    void WriteLine(const std::wstring& line)
    {
        std::wstring filePath;
        bool shouldWriteFile = false;
        bool shouldWriteConsole = false;
        bool writeUtf8Bom = true;
        bool reportFailure = true;
        DWORD lockWaitMs = INFINITE;
        std::uint64_t maxFileBytes = 0;
        unsigned long long targetGeneration = 0;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (!enabled_)
            {
                return;
            }

            recent_.push_back(line);
            TrimRecentLocked();
            shouldWriteFile = fileEnabled_ && !filePath_.empty();
            shouldWriteConsole = consoleEnabled_;
            filePath = filePath_;
            writeUtf8Bom = writeUtf8Bom_;
            reportFailure = reportFileWriteFailuresToRecent_;
            lockWaitMs = lockWaitMs_;
            maxFileBytes = maxFileBytes_;
            targetGeneration = targetGeneration_;
        }

        if (shouldWriteConsole)
        {
            WriteConsoleLine(line);
        }

        if (!shouldWriteFile)
        {
            return;
        }

        if (AppendUtf8LineToFile(filePath, line, writeUtf8Bom, lockWaitMs, maxFileBytes))
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (targetGeneration_ == targetGeneration)
            {
                lastFileWriteFailed_ = false;
                lastFileWriteError_ = ERROR_SUCCESS;
                failureReported_ = false;
            }
            return;
        }

        DWORD error = GetLastError();
        std::lock_guard<std::mutex> lock(mutex_);
        if (targetGeneration_ != targetGeneration)
        {
            return;
        }
        lastFileWriteFailed_ = true;
        lastFileWriteError_ = error;
        if (reportFailure && !failureReported_)
        {
            std::wstring message = L"Log file write failed for " + filePath + L" (" + GetLastErrorText(error) + L")";
            recent_.push_back(message);
            TrimRecentLocked();
            failureReported_ = true;
        }
    }

    void TrimRecentLocked()
    {
        while (recent_.size() > maxRecentLines_)
        {
            recent_.pop_front();
        }
    }

    mutable std::mutex mutex_;
    bool enabled_ = true;
    bool fileEnabled_ = true;
    bool consoleEnabled_ = false;
    bool writeUtf8Bom_ = true;
    bool reportFileWriteFailuresToRecent_ = true;
    DWORD lockWaitMs_ = 5000;
    unsigned long long targetGeneration_ = 0;
    bool failureReported_ = false;
    bool lastFileWriteFailed_ = false;
    DWORD lastFileWriteError_ = ERROR_SUCCESS;
    size_t maxRecentLines_ = 250;
    std::uint64_t maxFileBytes_ = 0;
    std::wstring filePath_;
    std::deque<std::wstring> recent_;
};
}

#endif
