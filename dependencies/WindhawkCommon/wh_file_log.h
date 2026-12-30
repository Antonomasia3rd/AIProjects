#pragma once

// Shared Windhawk opt-in, symlink-safe UTF-8 diagnostic file logger.
// Self-contained header-only helper for single-file .wh.cpp bundling.
// Strictly MSVCRT-safe (no %zu/%zd/%ll* format specifiers), opt-in (disabled
// by default), and architecture-neutral (x86, x86-64, arm64).

#include <windows.h>

#include <atomic>
#include <cstdarg>
#include <cstdint>
#include <cwchar>
#include <string>

namespace wh_common {

// Opens a writable file without following reparse points/symlinks and rejects
// directories. Useful for privileged processes (SYSTEM / UIAccess) writing
// opt-in diagnostic logs.
inline bool HasAncestorReparsePoint(PCWSTR path) noexcept {
    if (!path || !*path) {
        return false;
    }
    std::wstring current(path);
    // Strip trailing separators, then walk parent directories (skipping the leaf
    // itself, which is validated via FILE_FLAG_OPEN_REPARSE_POINT on the handle).
    while (!current.empty() && (current.back() == L'\\' || current.back() == L'/')) {
        current.pop_back();
    }
    for (;;) {
        const size_t sep = current.find_last_of(L"\\/");
        if (sep == std::wstring::npos || sep == 0) {
            break;
        }
        // Stop at drive root (e.g. "C:\") or UNC share root ("\\server\share").
        if (sep == 2 && current[1] == L':') {
            break;
        }
        current.resize(sep);
        if (current.size() >= 2 && current[0] == L'\\' && current[1] == L'\\' &&
            current.find(L'\\', 2) == std::wstring::npos) {
            break;
        }
        const DWORD attrs = GetFileAttributesW(current.c_str());
        if (attrs != INVALID_FILE_ATTRIBUTES &&
            (attrs & FILE_ATTRIBUTE_REPARSE_POINT) != 0) {
            return true;
        }
    }
    return false;
}

inline HANDLE OpenSafeWritableFile(PCWSTR path,
                                   DWORD desiredAccess,
                                   DWORD shareMode,
                                   DWORD creationDisposition,
                                   bool truncateAfterCheck = false) noexcept {
    if (!path || !*path) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return INVALID_HANDLE_VALUE;
    }

    if (HasAncestorReparsePoint(path)) {
        SetLastError(ERROR_ACCESS_DENIED);
        return INVALID_HANDLE_VALUE;
    }

    // Never allow CREATE_ALWAYS / TRUNCATE_EXISTING to truncate a target before
    // verifying it is not a reparse point or directory.
    if (creationDisposition == CREATE_ALWAYS) {
        creationDisposition = OPEN_ALWAYS;
        truncateAfterCheck = true;
    } else if (creationDisposition == TRUNCATE_EXISTING) {
        creationDisposition = OPEN_EXISTING;
        truncateAfterCheck = true;
    }

    HANDLE file = CreateFileW(
        path,
        desiredAccess | FILE_READ_ATTRIBUTES | (truncateAfterCheck ? FILE_WRITE_DATA : 0),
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

        // Use integer-only _snwprintf_s for the timestamp/PID/TID prefix and
        // append strings directly so formatting is independent of MSVCRT vs.
        // MinGW ANSI stdio %s/%S/%ls ABI differences.
        wchar_t prefix[128]{};
        _snwprintf_s(
            prefix, sizeof(prefix) / sizeof(prefix[0]), _TRUNCATE,
            L"%04u-%02u-%02u %02u:%02u:%02u.%03u pid=%lu tid=%lu",
            static_cast<unsigned int>(st.wYear),
            static_cast<unsigned int>(st.wMonth),
            static_cast<unsigned int>(st.wDay),
            static_cast<unsigned int>(st.wHour),
            static_cast<unsigned int>(st.wMinute),
            static_cast<unsigned int>(st.wSecond),
            static_cast<unsigned int>(st.wMilliseconds),
            static_cast<unsigned long>(GetCurrentProcessId()),
            static_cast<unsigned long>(GetCurrentThreadId()));

        std::wstring line;
        line.reserve(256);
        line.append(prefix);
        if (sourceLine > 0 && sourceFunction && *sourceFunction) {
            wchar_t lineNum[32]{};
            _snwprintf_s(lineNum, sizeof(lineNum) / sizeof(lineNum[0]), _TRUNCATE,
                         L" [src:%d:", sourceLine);
            line.append(lineNum);
            for (const char* p = sourceFunction; *p; ++p) {
                line.push_back(static_cast<wchar_t>(static_cast<unsigned char>(*p)));
            }
            line.append(L"] ");
        } else {
            line.push_back(L' ');
        }
        line.append(message);
        line.append(L"\r\n");

        const int utf8Len = WideCharToMultiByte(
            CP_UTF8, 0, line.data(), static_cast<int>(line.size()),
            nullptr, 0, nullptr, nullptr);
        if (utf8Len <= 0) {
            AcquireSRWLockExclusive(&m_lock);
            ReportErrorOnceLocked(L"utf8", GetLastError() ? GetLastError() : ERROR_INVALID_DATA);
            ReleaseSRWLockExclusive(&m_lock);
            return false;
        }

        std::string utf8(static_cast<size_t>(utf8Len), '\0');
        if (WideCharToMultiByte(CP_UTF8, 0, line.data(), static_cast<int>(line.size()),
                                utf8.data(), utf8Len, nullptr, nullptr) <= 0) {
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
    static std::uint64_t HashNormalizedPath64(const std::wstring& path) noexcept {
        size_t end = path.size();
        while (end > 0 && (path[end - 1] == L'\\' || path[end - 1] == L'/')) {
            --end;
        }
        std::uint64_t hash = 14695981039346656037ULL;
        for (size_t i = 0; i < end; ++i) {
            wchar_t ch = path[i];
            if (ch == L'/') {
                ch = L'\\';
            } else if (ch >= L'A' && ch <= L'Z') {
                ch = static_cast<wchar_t>(ch - L'A' + L'a');
            }
            hash ^= static_cast<std::uint64_t>(static_cast<unsigned short>(ch));
            hash *= 1099511628211ULL;
        }
        return hash;
    }

    static HANDLE AcquireRotateMutex(const std::wstring& path) noexcept {
        static constexpr wchar_t kHex[] = L"0123456789abcdef";
        const std::uint64_t hash = HashNormalizedPath64(path);
        wchar_t hex[17]{};
        for (int i = 15; i >= 0; --i) {
            hex[i] = kHex[(hash >> ((15 - i) * 4)) & 0x0Fu];
        }

        // Prefer Global\ so processes across sessions serialize rotation; fall
        // back to Local\ when Session 0 / AppContainer blocks Global\.
        wchar_t globalName[64]{};
        wchar_t localName[64]{};
        _snwprintf_s(globalName, sizeof(globalName) / sizeof(globalName[0]),
                     _TRUNCATE, L"Global\\WhFileLogRotate_%ls", hex);
        _snwprintf_s(localName, sizeof(localName) / sizeof(localName[0]),
                     _TRUNCATE, L"Local\\WhFileLogRotate_%ls", hex);

        HANDLE mutex = CreateMutexW(nullptr, FALSE, globalName);
        if (!mutex) {
            mutex = CreateMutexW(nullptr, FALSE, localName);
        }
        if (!mutex) {
            return nullptr;
        }

        const DWORD waitResult = WaitForSingleObject(mutex, 5000);
        if (waitResult != WAIT_OBJECT_0 && waitResult != WAIT_ABANDONED) {
            CloseHandle(mutex);
            return nullptr;
        }
        return mutex;
    }

    void TruncateIfOverLimitLocked() noexcept {
        HANDLE rotateMutex = AcquireRotateMutex(m_path);
        if (!rotateMutex) {
            return;
        }

        HANDLE truncFile = OpenSafeWritableFile(
            m_path.c_str(),
            FILE_WRITE_DATA,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            OPEN_EXISTING,
            false);
        if (truncFile != INVALID_HANDLE_VALUE) {
            LARGE_INTEGER fileSize{};
            if (GetFileSizeEx(truncFile, &fileSize) != FALSE &&
                fileSize.QuadPart >= static_cast<LONGLONG>(m_maxFileBytes)) {
                LARGE_INTEGER zero{};
                (void)SetFilePointerEx(truncFile, zero, nullptr, FILE_BEGIN);
                (void)SetEndOfFile(truncFile);
            }
            CloseHandle(truncFile);
        }

        ReleaseMutex(rotateMutex);
        CloseHandle(rotateMutex);
    }

    bool AppendUtf8Locked(const std::string& utf8) noexcept {
        // Open with FILE_APPEND_DATA only (no FILE_WRITE_DATA, no manual
        // SetFilePointerEx(FILE_END)) so NTFS guarantees atomic EOF appends
        // across concurrent processes.
        HANDLE file = OpenSafeWritableFile(
            m_path.c_str(),
            FILE_APPEND_DATA,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            OPEN_ALWAYS,
            false);
        if (file == INVALID_HANDLE_VALUE) {
            ReportErrorOnceLocked(L"open", GetLastError());
            return false;
        }

        if (m_maxFileBytes > 0) {
            LARGE_INTEGER fileSize{};
            if (GetFileSizeEx(file, &fileSize) != FALSE &&
                fileSize.QuadPart >= static_cast<LONGLONG>(m_maxFileBytes)) {
                TruncateIfOverLimitLocked();
            }
        }

        DWORD written = 0;
        const BOOL writeOk = WriteFile(
            file, utf8.data(), static_cast<DWORD>(utf8.size()),
            &written, nullptr);
        const DWORD writeErr = writeOk != FALSE ? ERROR_SUCCESS : GetLastError();
        CloseHandle(file);
        if (writeOk == FALSE || written != static_cast<DWORD>(utf8.size())) {
            ReportErrorOnceLocked(L"write", writeErr);
            return false;
        }
        m_lastError = ERROR_SUCCESS;
        return true;
    }

    void ReportErrorOnceLocked(const wchar_t* op, DWORD err) noexcept {
        if (err == m_lastError) {
            return;
        }
        m_lastError = err;
#ifdef WH_MOD
        Wh_Log(L"[wh_file_log] %ls failed (err=%lu) path=%ls",
               op ? op : L"io",
               static_cast<unsigned long>(err),
               m_path.c_str());
#else
        (void)op;
#endif
    }

    SRWLOCK m_lock = SRWLOCK_INIT;
    std::atomic<bool> m_enabled{false};
    std::wstring m_path;
    DWORD m_maxFileBytes = 0;
    DWORD m_lastError = ERROR_SUCCESS;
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
        if (enabled && expandedPath.empty()) {
            Wh_Log(L"[wh_file_log] diagnostics.fileLogging is enabled but diagnostics.fileLogPath is empty");
        }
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
