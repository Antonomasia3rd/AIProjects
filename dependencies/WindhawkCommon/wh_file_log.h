#pragma once

// Shared Windhawk opt-in, symlink-safe UTF-8 diagnostic file logger.
// Self-contained header-only helper for single-file .wh.cpp bundling.
// Strictly MSVCRT-safe (no %zu/%zd/%ll* format specifiers), opt-in (disabled
// by default), and architecture-neutral (x86, x86-64, arm64).

#include <windows.h>

#include <atomic>
#include <cstdarg>
#include <cwchar>
#include <string>

namespace wh_common {

// Opens a writable file without following reparse points/symlinks and rejects
// directories. Useful for privileged processes (SYSTEM / UIAccess) writing
// opt-in diagnostic logs.
inline HANDLE OpenSafeWritableFile(PCWSTR path,
                                   DWORD desiredAccess,
                                   DWORD shareMode,
                                   DWORD creationDisposition,
                                   bool truncateAfterCheck = false) noexcept {
    if (!path || !*path) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return INVALID_HANDLE_VALUE;
    }

    HANDLE file = CreateFileW(
        path,
        desiredAccess | FILE_READ_ATTRIBUTES,
        shareMode,
        nullptr,
        creationDisposition,
        FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT,
        nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return INVALID_HANDLE_VALUE;
    }

    BY_HANDLE_FILE_INFORMATION fileInfo{};
    if (!GetFileInformationByHandle(file, &fileInfo) ||
        (fileInfo.dwFileAttributes &
         (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)) != 0) {
        CloseHandle(file);
        SetLastError(ERROR_ACCESS_DENIED);
        return INVALID_HANDLE_VALUE;
    }

    if (truncateAfterCheck) {
        LARGE_INTEGER zero{};
        if (!SetFilePointerEx(file, zero, nullptr, FILE_BEGIN) ||
            !SetEndOfFile(file)) {
            const DWORD err = GetLastError();
            CloseHandle(file);
            SetLastError(err);
            return INVALID_HANDLE_VALUE;
        }
    }

    return file;
}

class FileLogger {
public:
    FileLogger() = default;
    FileLogger(const FileLogger&) = delete;
    FileLogger& operator=(const FileLogger&) = delete;

    // File logging is opt-in and disabled by default.
    void SetEnabled(bool enabled) noexcept {
        m_enabled.store(enabled, std::memory_order_release);
    }

    bool IsEnabled() const noexcept {
        return m_enabled.load(std::memory_order_acquire);
    }

    // Configures the target log path and optional maximum file size in bytes
    // (0 disables size-based truncation).
    void Configure(const std::wstring& path,
                   DWORD maxFileBytes = 0) {
        AcquireSRWLockExclusive(&m_lock);
        m_path = path;
        m_maxFileBytes = maxFileBytes;
        ReleaseSRWLockExclusive(&m_lock);
    }

    void ClearPath() {
        AcquireSRWLockExclusive(&m_lock);
        m_path.clear();
        ReleaseSRWLockExclusive(&m_lock);
    }

    // Appends a pre-formatted wide line (adds timestamp, pid, tid, and CRLF).
    bool WriteMessage(int sourceLine,
                      const char* sourceFunction,
                      const wchar_t* message) {
        if (!IsEnabled() || !message) {
            return false;
        }

        SYSTEMTIME st{};
        GetLocalTime(&st);

        wchar_t line[2600]{};
        if (sourceLine > 0 && sourceFunction && *sourceFunction) {
            _snwprintf_s(
                line, sizeof(line) / sizeof(line[0]), _TRUNCATE,
                L"%04u-%02u-%02u %02u:%02u:%02u.%03u pid=%lu tid=%lu [src:%d:%S] %ls\r\n",
                static_cast<unsigned int>(st.wYear),
                static_cast<unsigned int>(st.wMonth),
                static_cast<unsigned int>(st.wDay),
                static_cast<unsigned int>(st.wHour),
                static_cast<unsigned int>(st.wMinute),
                static_cast<unsigned int>(st.wSecond),
                static_cast<unsigned int>(st.wMilliseconds),
                static_cast<unsigned long>(GetCurrentProcessId()),
                static_cast<unsigned long>(GetCurrentThreadId()),
                sourceLine,
                sourceFunction,
                message);
        } else {
            _snwprintf_s(
                line, sizeof(line) / sizeof(line[0]), _TRUNCATE,
                L"%04u-%02u-%02u %02u:%02u:%02u.%03u pid=%lu tid=%lu %ls\r\n",
                static_cast<unsigned int>(st.wYear),
                static_cast<unsigned int>(st.wMonth),
                static_cast<unsigned int>(st.wDay),
                static_cast<unsigned int>(st.wHour),
                static_cast<unsigned int>(st.wMinute),
                static_cast<unsigned int>(st.wSecond),
                static_cast<unsigned int>(st.wMilliseconds),
                static_cast<unsigned long>(GetCurrentProcessId()),
                static_cast<unsigned long>(GetCurrentThreadId()),
                message);
        }

        const int utf8Len = WideCharToMultiByte(
            CP_UTF8, 0, line, -1, nullptr, 0, nullptr, nullptr);
        if (utf8Len <= 1) {
            return false;
        }

        std::string utf8(static_cast<size_t>(utf8Len - 1), '\0');
        if (WideCharToMultiByte(CP_UTF8, 0, line, -1, utf8.data(),
                                utf8Len - 1, nullptr, nullptr) <= 0) {
            return false;
        }

        bool ok = false;
        AcquireSRWLockExclusive(&m_lock);
        if (!m_path.empty()) {
            ok = AppendUtf8Locked(utf8);
        }
        ReleaseSRWLockExclusive(&m_lock);
        return ok;
    }

    // Formats a wide message using MSVCRT-safe format specifiers and appends
    // it to the configured log file when enabled.
    bool Logf(int sourceLine,
              const char* sourceFunction,
              const wchar_t* format,
              ...) {
        if (!IsEnabled() || !format) {
            return false;
        }

        wchar_t message[2048]{};
        va_list args;
        va_start(args, format);
        _vsnwprintf_s(message, sizeof(message) / sizeof(message[0]), _TRUNCATE, format, args);
        va_end(args);

        return WriteMessage(sourceLine, sourceFunction, message);
    }

private:
    bool AppendUtf8Locked(const std::string& utf8) noexcept {
        const DWORD desiredAccess =
            m_maxFileBytes > 0 ? (FILE_WRITE_DATA | FILE_APPEND_DATA)
                               : FILE_APPEND_DATA;
        HANDLE file = OpenSafeWritableFile(
            m_path.c_str(),
            desiredAccess,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            OPEN_ALWAYS,
            false);
        if (file == INVALID_HANDLE_VALUE) {
            return false;
        }

        if (m_maxFileBytes > 0) {
            LARGE_INTEGER fileSize{};
            const bool overLimit =
                GetFileSizeEx(file, &fileSize) != FALSE &&
                fileSize.QuadPart >= static_cast<LONGLONG>(m_maxFileBytes);
            if (overLimit) {
                LARGE_INTEGER zero{};
                (void)SetFilePointerEx(file, zero, nullptr, FILE_BEGIN);
                (void)SetEndOfFile(file);
            } else {
                LARGE_INTEGER zero{};
                (void)SetFilePointerEx(file, zero, nullptr, FILE_END);
            }
        }

        DWORD written = 0;
        const BOOL writeOk = WriteFile(
            file, utf8.data(), static_cast<DWORD>(utf8.size()),
            &written, nullptr);
        CloseHandle(file);
        return writeOk != FALSE && written == static_cast<DWORD>(utf8.size());
    }

    SRWLOCK m_lock = SRWLOCK_INIT;
    std::atomic<bool> m_enabled{false};
    std::wstring m_path;
    DWORD m_maxFileBytes = 0;
};

#ifdef WH_MOD
// Reads standard diagnostics.fileLogging / diagnostics.fileLogPath settings
// from Windhawk and configures `logger` with an optional size cap.
inline void LoadWindhawkFileLoggerSettings(
    FileLogger& logger,
    DWORD maxFileBytes = 2u * 1024u * 1024u) {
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

    if (enabled && !expandedPath.empty()) {
        logger.Configure(expandedPath, maxFileBytes);
        logger.SetEnabled(true);
    } else {
        logger.SetEnabled(false);
        logger.ClearPath();
    }
}
#else
inline void LoadWindhawkFileLoggerSettings(
    FileLogger& logger,
    DWORD maxFileBytes = 2u * 1024u * 1024u) noexcept {
    (void)logger;
    (void)maxFileBytes;
}
#endif

}  // namespace wh_common
