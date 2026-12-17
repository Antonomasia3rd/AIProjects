#define UNICODE
#define _UNICODE
#define NOMINMAX

#include <windows.h>
#include <bcrypt.h>
#include <commctrl.h>
#include <objbase.h>
#include <shellapi.h>
#include <tlhelp32.h>
#include <winver.h>

#include <algorithm>
#include <cerrno>
#include <cwchar>
#include <cwctype>
#include <limits>
#include <string>
#include <vector>

#include "../desktop_app_baseline.h"
#include "../release_version.inc"
#include "../privileged_path_trust.h"

#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "version.lib")
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

static const wchar_t* kPasswordKdfName = L"PBKDF2-SHA256";
static const DWORD kPasswordKdfIterations = 210000;
static const DWORD kPasswordKdfMaxIterations = 5000000;

static std::wstring DefaultSystemDirectory()
{
    std::vector<wchar_t> buffer(MAX_PATH);
    for (;;) {
        UINT length = GetSystemDirectoryW(buffer.data(), static_cast<UINT>(buffer.size()));
        if (length == 0) {
            return L"C:\\Windows\\System32";
        }
        if (length < buffer.size()) {
            std::wstring directory(buffer.data(), length);
            while (directory.size() > 3 &&
                (directory[directory.size() - 1] == L'\\' ||
                 directory[directory.size() - 1] == L'/')) {
                directory.resize(directory.size() - 1);
            }
            return directory;
        }
        buffer.resize(static_cast<size_t>(length) + 1);
    }
}

struct GateConfig
{
    std::wstring configPath;
    std::wstring kdf;
    DWORD kdfIterations = kPasswordKdfIterations;
    std::wstring saltHex;
    std::wstring hashHex;
    std::wstring pbkdf2HashHex;
    bool keepLegacySha256Hash = false;
    DWORD maxAttempts = 3;
    DWORD lockoutSeconds = 30;
    std::wstring launchPath = DefaultSystemDirectory() + L"\\cmd.exe";
    std::wstring arguments;
    std::wstring workingDirectory = DefaultSystemDirectory();
    std::wstring desktop = L"WinSta0\\Winlogon";
    int showWindow = SW_SHOWNORMAL;
    bool startMinimized = true;
    bool topMost = false;
    DWORD autoLockMinutes = 0;
    bool valid = true;
    std::wstring validationError;
};

struct PasswordDialogState
{
    std::wstring title;
    std::wstring prompt;
    bool confirm = false;
    bool allowCancel = false;
    bool accepted = false;
    std::wstring password;
    HWND edit1 = nullptr;
    HWND edit2 = nullptr;
};

struct LaunchedProcess
{
    HANDLE process = nullptr;
    HANDLE wait = nullptr;
    DWORD pid = 0;
};

struct ControlWindowState
{
    GateConfig config;
    HANDLE job = nullptr;
    std::vector<LaunchedProcess> processes;
    std::vector<HWND> trackedWindows;
    HWND hwnd = nullptr;
    HWND processCount = nullptr;
    std::vector<HWND> processRows;
    HWND quickLock = nullptr;
    HWND openProgram = nullptr;
    HWND exitButton = nullptr;
    HINSTANCE classInstance = nullptr;
    const wchar_t* className = nullptr;
    ATOM classAtom = 0;
    HICON largeIcon = nullptr;
    HICON smallIcon = nullptr;
    bool destroyLargeIcon = false;
    bool destroySmallIcon = false;
    std::vector<HICON> rowIcons;
    bool lockInProgress = false;
    std::wstring targetFriendlyName;
    std::wstring targetDisplayName;
};

static const int kQuickLockButtonId = 2001;
static const int kOpenProgramButtonId = 2002;
static const int kExitButtonId = 2003;
static const UINT kProcessExitedMessage = WM_APP + 1;
static const UINT_PTR kAutoLockTimerId = 3001;
static const UINT_PTR kWindowRefreshTimerId = 3002;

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
    return name.empty() ? L"SecureDesktopPasswordLauncher" : name;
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

static std::wstring FindConfigPath(const std::wstring& executablePath)
{
    return CombinePath(
        DirectoryOf(executablePath),
        BaseNameWithoutExtension(executablePath) + L".ini");
}

static void LogLine(const std::wstring& message)
{
    std::wstring debugLine =
        L"SecureDesktopPasswordLauncher: " + message + L"\n";
    OutputDebugStringW(debugLine.c_str());

    // This executable normally runs with the LocalSystem token inherited from
    // SecureDesktopLauncher. Never append through a sibling path that could be
    // redirected with a pre-planted hard link or reparse point.
    HANDLE eventSource = RegisterEventSourceW(
        nullptr,
        L"SecureDesktopPasswordLauncher");
    if (eventSource)
    {
        LPCWSTR strings[] = { message.c_str() };
        ReportEventW(
            eventSource,
            EVENTLOG_INFORMATION_TYPE,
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

static void MarkInvalid(GateConfig& config, const std::wstring& error)
{
    config.valid = false;
    config.validationError = error;
}

static GateConfig LoadConfig(
    const std::wstring& executablePath,
    bool enforceValidation = true)
{
    GateConfig config;
    std::wstring validationError;
    config.configPath = FindConfigPath(executablePath);
    DWORD configAttributes = GetFileAttributesW(config.configPath.c_str());
    bool configExists = configAttributes != INVALID_FILE_ATTRIBUTES;
    if (!configExists)
    {
        DWORD pathError = GetLastError();
        if (pathError != ERROR_FILE_NOT_FOUND &&
            pathError != ERROR_PATH_NOT_FOUND)
        {
            MarkInvalid(
                config,
                L"Could not inspect password launcher config: " +
                    config.configPath + L" (error " +
                    std::to_wstring(pathError) + L")");
            return config;
        }
    }
    if (enforceValidation && !configExists)
    {
        MarkInvalid(
            config,
            L"Password launcher config file does not exist: " +
                config.configPath +
                L"\n\nRun SecureDesktopPasswordLauncher.exe set-password first.");
        return config;
    }
    aip::PrivilegedPathPin configFile;
    std::vector<aip::IniSectionData> document;
    if (configExists)
    {
        if (!aip::OpenPinnedProtectedFile(
            config.configPath,
            aip::PrivilegedRootPolicy::ProgramFilesOnly,
            L"password launcher configuration",
            configFile,
            validationError,
            FILE_SHARE_READ | FILE_SHARE_WRITE))
        {
            MarkInvalid(config, validationError);
            return config;
        }
        config.configPath = configFile.finalPath;
        HANDLE pinnedConfigHandle = configFile.handles.empty() ? INVALID_HANDLE_VALUE : configFile.handles.back().Get();
        if (!ReadPinnedIniDocument(pinnedConfigHandle, document))
        {
            MarkInvalid(
                config,
                L"Could not parse password launcher config: " +
                    config.configPath + L" (error " +
                    std::to_wstring(GetLastError()) + L")");
            return config;
        }
    }

    config.kdf = ReadIniString(document, L"Security", L"Kdf", L"");
    config.kdfIterations = ReadIniDword(document, L"Security", L"Iterations", kPasswordKdfIterations);
    if (config.kdfIterations == 0) {
        config.kdfIterations = kPasswordKdfIterations;
    }
    constexpr DWORD kPasswordKdfMinIterations = 100000;
    if (config.kdfIterations < kPasswordKdfMinIterations) {
        if (enforceValidation) {
            MarkInvalid(config, L"Password KDF iteration count is too small: " + std::to_wstring(config.kdfIterations));
            return config;
        }
        config.kdfIterations = kPasswordKdfIterations;
    }
    if (config.kdfIterations > kPasswordKdfMaxIterations) {
        if (enforceValidation) {
            MarkInvalid(config, L"Password KDF iteration count is too large: " + std::to_wstring(config.kdfIterations));
            return config;
        }
        config.kdfIterations = kPasswordKdfIterations;
    }
    config.saltHex = ReadIniString(document, L"Security", L"SaltHex", L"");
    config.hashHex = ReadIniString(document, L"Security", L"PasswordHashHex", L"");
    config.pbkdf2HashHex = ReadIniString(document, L"Security", L"PasswordPbkdf2HashHex", L"");
    config.keepLegacySha256Hash = ReadIniBool(document, L"Security", L"KeepLegacySha256Hash", false);
    config.maxAttempts = ReadIniDword(document, L"Security", L"MaxAttempts", 3);
    config.lockoutSeconds = ReadIniDword(document, L"Security", L"LockoutSeconds", 30);
    if (config.maxAttempts == 0 || config.maxAttempts > 100)
    {
        if (enforceValidation)
        {
            MarkInvalid(
                config,
                L"MaxAttempts must be between 1 and 100: " +
                    std::to_wstring(config.maxAttempts));
            return config;
        }
        config.maxAttempts = 3;
    }
    config.launchPath = ReadIniString(document, L"Launch", L"Path", config.launchPath);
    config.arguments = ReadIniString(document, L"Launch", L"Arguments", L"");
    config.workingDirectory = ReadIniString(document, L"Launch", L"WorkingDirectory", config.workingDirectory);
    config.desktop = ReadIniString(document, L"Launch", L"Desktop", config.desktop);
    if (!aip::EqualsI(config.desktop, L"WinSta0\\Winlogon"))
    {
        if (enforceValidation)
        {
            MarkInvalid(
                config,
                L"Desktop must be WinSta0\\Winlogon: " + config.desktop);
            return config;
        }
        config.desktop = L"WinSta0\\Winlogon";
    }
    config.showWindow = ReadIniInt(document, L"Launch", L"ShowWindow", SW_SHOWNORMAL);
    config.startMinimized = ReadIniBool(document, L"UI", L"StartMinimized", true);
    config.topMost = ReadIniBool(document, L"UI", L"TopMost", false);
    config.autoLockMinutes = ReadIniDword(document, L"UI", L"AutoLockMinutes", 0);
    if (enforceValidation)
    {
        aip::PrivilegedPathPin targetFile;
        if (!aip::OpenPinnedProtectedFile(
            config.launchPath,
            aip::PrivilegedRootPolicy::WindowsOrProgramFiles,
            L"password-gated LocalSystem launch target",
            targetFile,
            validationError))
        {
            MarkInvalid(config, validationError);
            return config;
        }
        config.launchPath = targetFile.finalPath;

        if (!config.workingDirectory.empty())
        {
            aip::PrivilegedPathPin workingDirectory;
            if (!aip::OpenPinnedProtectedDirectory(
                config.workingDirectory,
                aip::PrivilegedRootPolicy::WindowsOrProgramFiles,
                L"password-gated LocalSystem working directory",
                workingDirectory,
                validationError))
            {
                MarkInvalid(config, validationError);
                return config;
            }
            config.workingDirectory = workingDirectory.finalPath;
        }
    }

    return config;
}

static std::wstring BytesToHex(const std::vector<BYTE>& bytes)
{
    static const wchar_t* digits = L"0123456789abcdef";
    std::wstring result;
    result.reserve(bytes.size() * 2);
    for (BYTE value : bytes) {
        result.push_back(digits[(value >> 4) & 0x0f]);
        result.push_back(digits[value & 0x0f]);
    }
    return result;
}

static bool HexToBytes(const std::wstring& hex, std::vector<BYTE>& bytes)
{
    auto hexValue = [](wchar_t ch) -> int {
        if (ch >= L'0' && ch <= L'9') return ch - L'0';
        if (ch >= L'a' && ch <= L'f') return ch - L'a' + 10;
        if (ch >= L'A' && ch <= L'F') return ch - L'A' + 10;
        return -1;
    };

    if ((hex.size() % 2) != 0) {
        return false;
    }

    bytes.clear();
    bytes.reserve(hex.size() / 2);
    for (size_t i = 0; i < hex.size(); i += 2) {
        int hi = hexValue(hex[i]);
        int lo = hexValue(hex[i + 1]);
        if (hi < 0 || lo < 0) {
            return false;
        }
        bytes.push_back(static_cast<BYTE>((hi << 4) | lo));
    }
    return true;
}

static bool GenerateRandomBytes(std::vector<BYTE>& bytes)
{
    return BCryptGenRandom(nullptr, bytes.data(), static_cast<ULONG>(bytes.size()), BCRYPT_USE_SYSTEM_PREFERRED_RNG) == 0;
}

static bool HashPasswordLegacySha256(const std::vector<BYTE>& salt, const std::wstring& password, std::vector<BYTE>& hash)
{
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE hashHandle = nullptr;
    DWORD objectSize = 0;
    DWORD dataSize = 0;
    bool ok = false;

    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0) {
        return false;
    }

    if (BCryptGetProperty(alg, BCRYPT_OBJECT_LENGTH, reinterpret_cast<PUCHAR>(&objectSize), sizeof(objectSize), &dataSize, 0) != 0) {
        BCryptCloseAlgorithmProvider(alg, 0);
        return false;
    }

    std::vector<BYTE> object(objectSize);
    hash.assign(32, 0);

    if (BCryptCreateHash(alg, &hashHandle, object.data(), static_cast<ULONG>(object.size()), nullptr, 0, 0) == 0 &&
        BCryptHashData(hashHandle, const_cast<PUCHAR>(salt.data()), static_cast<ULONG>(salt.size()), 0) == 0) {
        const BYTE* passwordBytes = reinterpret_cast<const BYTE*>(password.data());
        ULONG passwordByteCount = static_cast<ULONG>(password.size() * sizeof(wchar_t));
        if (BCryptHashData(hashHandle, const_cast<PUCHAR>(passwordBytes), passwordByteCount, 0) == 0 &&
            BCryptFinishHash(hashHandle, hash.data(), static_cast<ULONG>(hash.size()), 0) == 0) {
            ok = true;
        }
    }

    if (hashHandle) {
        BCryptDestroyHash(hashHandle);
    }
    if (!object.empty()) {
        SecureZeroMemory(object.data(), object.size());
    }
    BCryptCloseAlgorithmProvider(alg, 0);
    return ok;
}

static bool DerivePasswordHash(
    const std::vector<BYTE>& salt,
    const std::wstring& password,
    DWORD iterations,
    std::vector<BYTE>& hash)
{
    BCRYPT_ALG_HANDLE alg = nullptr;
    hash.assign(32, 0);

    if (iterations == 0 || BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, BCRYPT_ALG_HANDLE_HMAC_FLAG) != 0) {
        return false;
    }

    const BYTE* passwordBytes = reinterpret_cast<const BYTE*>(password.data());
    ULONG passwordByteCount = static_cast<ULONG>(password.size() * sizeof(wchar_t));
    NTSTATUS status = BCryptDeriveKeyPBKDF2(
        alg,
        const_cast<PUCHAR>(passwordBytes),
        passwordByteCount,
        const_cast<PUCHAR>(salt.data()),
        static_cast<ULONG>(salt.size()),
        iterations,
        hash.data(),
        static_cast<ULONG>(hash.size()),
        0);

    BCryptCloseAlgorithmProvider(alg, 0);
    return status == 0;
}

static bool ConstantTimeEquals(const std::vector<BYTE>& left, const std::vector<BYTE>& right)
{
    if (left.size() != right.size()) {
        return false;
    }

    BYTE diff = 0;
    for (size_t i = 0; i < left.size(); ++i) {
        diff |= left[i] ^ right[i];
    }
    return diff == 0;
}

static void SecureClear(std::wstring& value)
{
    if (!value.empty()) {
        SecureZeroMemory(&value[0], value.size() * sizeof(wchar_t));
        value.clear();
    }
}

template <typename Mutation>
static bool MutateProtectedConfig(
    const std::wstring& configPath,
    bool requireExisting,
    Mutation mutation,
    std::wstring& error)
{
    // Keep the protected parent chain pinned throughout the atomic rewrite.
    // The existing leaf must be released before ReplaceFileW can swap it, then
    // the replacement is immediately re-opened and validated.
    aip::PrivilegedPathPin parentDirectory;
    if (!aip::OpenPinnedProtectedDirectory(
        DirectoryOf(configPath),
        aip::PrivilegedRootPolicy::ProgramFilesOnly,
        L"password launcher configuration directory",
        parentDirectory,
        error))
    {
        return false;
    }

    DWORD attributes = GetFileAttributesW(configPath.c_str());
    bool exists = attributes != INVALID_FILE_ATTRIBUTES;
    if (!exists)
    {
        DWORD pathError = GetLastError();
        if (pathError != ERROR_FILE_NOT_FOUND &&
            pathError != ERROR_PATH_NOT_FOUND)
        {
            error = L"Could not inspect password launcher configuration: " +
                configPath + L" (error " + std::to_wstring(pathError) + L")";
            return false;
        }
        if (requireExisting)
        {
            error = L"Password launcher configuration no longer exists: " +
                configPath;
            return false;
        }
    }

    std::wstring effectivePath = configPath;
    if (exists)
    {
        aip::PrivilegedPathPin existingFile;
        if (!aip::OpenPinnedProtectedFile(
            configPath,
            aip::PrivilegedRootPolicy::ProgramFilesOnly,
            L"password launcher configuration",
            existingFile,
            error))
        {
            return false;
        }
        effectivePath = existingFile.finalPath;
    }

    if (!aip::IniConfigStore(effectivePath, L"", 5000).MutateFresh(mutation))
    {
        error = L"Could not atomically rewrite password launcher configuration: " +
            effectivePath;
        return false;
    }

    aip::PrivilegedPathPin replacementFile;
    if (!aip::OpenPinnedProtectedFile(
        effectivePath,
        aip::PrivilegedRootPolicy::ProgramFilesOnly,
        L"rewritten password launcher configuration",
        replacementFile,
        error))
    {
        return false;
    }
    return true;
}

static ULONGLONG CurrentUtcFileTimeValue()
{
    FILETIME fileTime = {};
    GetSystemTimeAsFileTime(&fileTime);
    ULARGE_INTEGER value = {};
    value.LowPart = fileTime.dwLowDateTime;
    value.HighPart = fileTime.dwHighDateTime;
    return value.QuadPart;
}

static DWORD EffectiveLockoutSeconds(const GateConfig& config)
{
    return (std::max<DWORD>)(1, (std::min<DWORD>)(config.lockoutSeconds, 3600));
}

static bool ReadUnsignedIniState(
    const std::vector<aip::IniSectionData>& document,
    const wchar_t* key,
    ULONGLONG maximum,
    ULONGLONG& value)
{
    std::wstring raw;
    if (!aip::ReadIniValueFromDoc(document, L"Security", key, raw))
    {
        value = 0;
        return true;
    }
    raw = Trim(raw);
    if (raw.empty())
    {
        value = 0;
        return true;
    }
    for (wchar_t ch : raw)
    {
        if (ch < L'0' || ch > L'9')
        {
            SetLastError(ERROR_INVALID_DATA);
            return false;
        }
    }

    errno = 0;
    wchar_t* end = nullptr;
    unsigned long long parsed = wcstoull(raw.c_str(), &end, 10);
    if (end == raw.c_str() || !end || *end != L'\0' ||
        errno == ERANGE || parsed > maximum)
    {
        SetLastError(ERROR_INVALID_DATA);
        return false;
    }
    value = static_cast<ULONGLONG>(parsed);
    return true;
}

enum class PasswordAttemptReservation
{
    Granted,
    GrantedAndLockoutArmed,
    Locked,
    Error,
};

static PasswordAttemptReservation ReservePasswordAttempt(
    const GateConfig& config,
    ULONGLONG& waitUntil,
    std::wstring& error)
{
    PasswordAttemptReservation result = PasswordAttemptReservation::Error;
    waitUntil = 0;
    const ULONGLONG now = CurrentUtcFileTimeValue();
    const ULONGLONG lockoutDuration =
        static_cast<ULONGLONG>(EffectiveLockoutSeconds(config)) * 10000000ULL;
    const ULONGLONG maximumAttempts =
        (std::max<DWORD>)(1, config.maxAttempts);

    bool saved = MutateProtectedConfig(
        config.configPath,
        true,
        [&](std::wstring& text) {
            std::vector<aip::IniSectionData> document =
                aip::ParseIniDocument(text);
            ULONGLONG attempts = 0;
            ULONGLONG lockoutUntil = 0;
            if (!ReadUnsignedIniState(
                    document,
                    L"PasswordAttemptCount",
                    MAXDWORD,
                    attempts) ||
                !ReadUnsignedIniState(
                    document,
                    L"LockoutUntilUtcFileTime",
                    (std::numeric_limits<ULONGLONG>::max)(),
                    lockoutUntil))
            {
                return false;
            }

            if (lockoutUntil > now)
            {
                waitUntil = lockoutUntil;
                result = PasswordAttemptReservation::Locked;
                return true;
            }
            if (lockoutUntil != 0)
            {
                attempts = 0;
                lockoutUntil = 0;
            }

            ++attempts;
            bool armLockout = attempts >= maximumAttempts;
            if (armLockout)
            {
                attempts = 0;
                lockoutUntil = now + lockoutDuration;
                waitUntil = lockoutUntil;
            }

            if (!aip::WriteIniValueToText(
                    text,
                    L"Security",
                    L"PasswordAttemptCount",
                    std::to_wstring(attempts)) ||
                !aip::WriteIniValueToText(
                    text,
                    L"Security",
                    L"LockoutUntilUtcFileTime",
                    std::to_wstring(lockoutUntil)))
            {
                return false;
            }
            result = armLockout
                ? PasswordAttemptReservation::GrantedAndLockoutArmed
                : PasswordAttemptReservation::Granted;
            return true;
        },
        error);
    return saved ? result : PasswordAttemptReservation::Error;
}

static bool ResetPasswordAttemptState(
    const GateConfig& config,
    std::wstring& error)
{
    return MutateProtectedConfig(
        config.configPath,
        true,
        [&](std::wstring& text) {
            return aip::WriteIniValueToText(
                       text,
                       L"Security",
                       L"PasswordAttemptCount",
                       L"0") &&
                aip::WriteIniValueToText(
                       text,
                       L"Security",
                       L"LockoutUntilUtcFileTime",
                       L"0");
        },
        error);
}

static LRESULT CALLBACK LockoutCountdownWndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == WM_CLOSE)
    {
        return 0;
    }
    if (message == WM_SYSCOMMAND && (wParam & 0xFFF0) == SC_CLOSE)
    {
        return 0;
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

static bool WaitForPasswordLockout(ULONGLONG waitUntil)
{
    const ULONGLONG now = CurrentUtcFileTimeValue();
    if (now >= waitUntil)
    {
        return true;
    }
    const ULONGLONG initialRemainingMs = (std::min<ULONGLONG>)(
        (waitUntil - now + 9999ULL) / 10000ULL,
        3600ULL * 1000ULL);
    const ULONGLONG deadlineTick = GetTickCount64() + initialRemainingMs;

    HINSTANCE instance = GetModuleHandleW(nullptr);
    const wchar_t* className = L"SecureDesktopPasswordLockoutWindow";
    WNDCLASSW wc = {};
    wc.lpfnWndProc = LockoutCountdownWndProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = className;
    RegisterClassW(&wc);

    struct WindowGuard
    {
        HWND hwnd = nullptr;
        ~WindowGuard()
        {
            if (hwnd && IsWindow(hwnd))
            {
                DestroyWindow(hwnd);
            }
        }
    };

    WindowGuard guard;
    HWND label = nullptr;
    guard.hwnd = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_APPWINDOW,
        className,
        L"Locked",
        WS_OVERLAPPED | WS_CAPTION,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        380,
        120,
        nullptr,
        nullptr,
        instance,
        nullptr);
    if (guard.hwnd)
    {
        RECT client = {};
        GetClientRect(guard.hwnd, &client);
        label = CreateWindowExW(
            0,
            L"STATIC",
            L"",
            WS_CHILD | WS_VISIBLE | SS_CENTER,
            16,
            20,
            (std::max)(client.right - 32, 100L),
            (std::max)(client.bottom - 36, 40L),
            guard.hwnd,
            nullptr,
            instance,
            nullptr);
        if (label)
        {
            SendMessageW(
                label,
                WM_SETFONT,
                reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)),
                TRUE);
        }
        RECT rect = {};
        GetWindowRect(guard.hwnd, &rect);
        int width = rect.right - rect.left;
        int height = rect.bottom - rect.top;
        int screenX = GetSystemMetrics(SM_CXSCREEN);
        int screenY = GetSystemMetrics(SM_CYSCREEN);
        SetWindowPos(
            guard.hwnd,
            HWND_TOPMOST,
            (screenX - width) / 2,
            (screenY - height) / 2,
            0,
            0,
            SWP_NOSIZE | SWP_NOACTIVATE);
        ShowWindow(guard.hwnd, SW_SHOWNORMAL);
        UpdateWindow(guard.hwnd);
    }

    ULONGLONG lastDisplayedSeconds = 0;
    for (;;)
    {
        const ULONGLONG currentTick = GetTickCount64();
        if (currentTick >= deadlineTick)
        {
            return true;
        }
        const ULONGLONG remainingMs = deadlineTick - currentTick;
        const ULONGLONG remainingSeconds = (remainingMs + 999ULL) / 1000ULL;
        if (label && remainingSeconds != lastDisplayedSeconds)
        {
            lastDisplayedSeconds = remainingSeconds;
            std::wstring text =
                L"Too many failed attempts.\r\nTry again in " +
                std::to_wstring(remainingSeconds) +
                (remainingSeconds == 1ULL ? L" second." : L" seconds.");
            SetWindowTextW(label, text.c_str());
        }
        const DWORD waitSlice = static_cast<DWORD>((std::min<ULONGLONG>)(remainingMs, 250ULL));
        MsgWaitForMultipleObjects(0, nullptr, FALSE, waitSlice, QS_ALLINPUT);
        MSG msg = {};
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
        {
            if (msg.message == WM_QUIT)
            {
                PostQuitMessage(static_cast<int>(msg.wParam));
                return false;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
}

static bool WritePasswordUpgrade(
    const GateConfig& config,
    const std::vector<BYTE>& pbkdf2Hash)
{
    std::wstring iterations = std::to_wstring(kPasswordKdfIterations);
    std::wstring pbkdf2Hex = BytesToHex(pbkdf2Hash);
    std::wstring keepLegacy = config.keepLegacySha256Hash ? L"1" : L"0";
    std::wstring error;
    bool saved = MutateProtectedConfig(
        config.configPath,
        true,
        [&](std::wstring& text) {
            return aip::WriteIniValueToText(text, L"Security", L"Kdf", kPasswordKdfName) &&
                aip::WriteIniValueToText(text, L"Security", L"Iterations", iterations) &&
                aip::WriteIniValueToText(text, L"Security", L"PasswordPbkdf2HashHex", pbkdf2Hex) &&
                aip::WriteIniValueToText(text, L"Security", L"KeepLegacySha256Hash", keepLegacy) &&
                (config.keepLegacySha256Hash ||
                    aip::WriteIniValueToText(text, L"Security", L"PasswordHashHex", L""));
        },
        error);
    if (!saved && !error.empty())
    {
        LogLine(error);
    }
    return saved;
}

static void TryUpgradeLegacyPasswordHash(
    const GateConfig& config,
    const std::vector<BYTE>& salt,
    const std::wstring& password)
{
    if (config.configPath.empty()) {
        return;
    }

    std::vector<BYTE> pbkdf2Hash;
    if (!DerivePasswordHash(salt, password, kPasswordKdfIterations, pbkdf2Hash)) {
        return;
    }

    if (!WritePasswordUpgrade(config, pbkdf2Hash)) {
        LogLine(L"Could not atomically upgrade the legacy password hash");
    }
}

static LRESULT CALLBACK PasswordWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    auto* state = reinterpret_cast<PasswordDialogState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));

    switch (msg) {
    case WM_NCCREATE: {
        auto* create = reinterpret_cast<CREATESTRUCTW*>(lParam);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create->lpCreateParams));
        return TRUE;
    }
    case WM_CREATE: {
        state = reinterpret_cast<PasswordDialogState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        HFONT font = static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));

        HWND label = CreateWindowExW(0, L"STATIC", state->prompt.c_str(), WS_CHILD | WS_VISIBLE,
            16, 16, 340, 20, hwnd, nullptr, nullptr, nullptr);
        SendMessageW(label, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);

        state->edit1 = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_PASSWORD | ES_AUTOHSCROLL,
            16, 44, 340, 24, hwnd, reinterpret_cast<HMENU>(1001), nullptr, nullptr);
        SendMessageW(state->edit1, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        SendMessageW(state->edit1, EM_LIMITTEXT, 511, 0);

        int buttonY = 84;
        if (state->confirm) {
            HWND label2 = CreateWindowExW(0, L"STATIC", L"Confirm password:", WS_CHILD | WS_VISIBLE,
                16, 82, 340, 20, hwnd, nullptr, nullptr, nullptr);
            SendMessageW(label2, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);

            state->edit2 = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_PASSWORD | ES_AUTOHSCROLL,
                16, 110, 340, 24, hwnd, reinterpret_cast<HMENU>(1002), nullptr, nullptr);
            SendMessageW(state->edit2, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
            SendMessageW(state->edit2, EM_LIMITTEXT, 511, 0);
            buttonY = 150;
        }

        HWND ok = CreateWindowExW(0, L"BUTTON", L"OK", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
            272, buttonY, 84, 28, hwnd, reinterpret_cast<HMENU>(IDOK), nullptr, nullptr);
        SendMessageW(ok, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        if (!label || !state->edit1 || !ok || (state->confirm && !state->edit2)) {
            return -1;
        }
        SetFocus(state->edit1);
        return 0;
    }
    case WM_COMMAND:
        if (LOWORD(wParam) == IDCANCEL && state && state->allowCancel) {
            DestroyWindow(hwnd);
            return 0;
        }
        if (LOWORD(wParam) == IDOK && state) {
            wchar_t first[512] = {};
            wchar_t second[512] = {};
            GetWindowTextW(state->edit1, first, static_cast<int>(std::size(first)));
            SetWindowTextW(state->edit1, L"");
            if (state->confirm) {
                GetWindowTextW(state->edit2, second, static_cast<int>(std::size(second)));
                SetWindowTextW(state->edit2, L"");
                if (wcscmp(first, second) != 0) {
                    SecureZeroMemory(first, sizeof(first));
                    SecureZeroMemory(second, sizeof(second));
                    MessageBoxW(hwnd, L"The passwords do not match.", L"Password", MB_OK | MB_ICONERROR);
                    return 0;
                }
                if (first[0] == L'\0') {
                    SecureZeroMemory(first, sizeof(first));
                    SecureZeroMemory(second, sizeof(second));
                    MessageBoxW(hwnd, L"Password cannot be empty.", L"Password", MB_OK | MB_ICONERROR);
                    return 0;
                }
            }
            state->password = first;
            SecureZeroMemory(first, sizeof(first));
            SecureZeroMemory(second, sizeof(second));
            state->accepted = true;
            DestroyWindow(hwnd);
            return 0;
        }
        break;
    case WM_ACTIVATE:
        if (LOWORD(wParam) != WA_INACTIVE && state && state->edit1) {
            SetFocus(state->edit1);
        }
        return 0;
    case WM_CLOSE:
        if (state && state->allowCancel) {
            DestroyWindow(hwnd);
        } else {
            ShowWindow(hwnd, SW_SHOWMINNOACTIVE);
        }
        return 0;
    case WM_DESTROY:
        if (state) {
            if (state->edit1) {
                SetWindowTextW(state->edit1, L"");
            }
            if (state->edit2) {
                SetWindowTextW(state->edit2, L"");
            }
        }
        PostQuitMessage(0);
        return 0;
    default:
        break;
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static bool ShowPasswordDialog(const std::wstring& title, const std::wstring& prompt, bool confirm, bool startMinimized, bool topMost, std::wstring& password, bool allowCancel = false, bool* outAborted = nullptr)
{
    if (outAborted) {
        *outAborted = false;
    }
    PasswordDialogState state;
    state.title = title;
    state.prompt = prompt;
    state.confirm = confirm;
    state.allowCancel = allowCancel;

    HINSTANCE instance = GetModuleHandleW(nullptr);
    const wchar_t* className = L"SecureDesktopPasswordLauncherWindow";

    WNDCLASSW wc = {};
    wc.lpfnWndProc = PasswordWndProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = className;
    ATOM classAtom = RegisterClassW(&wc);
    if (classAtom == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        if (outAborted) {
            *outAborted = true;
        }
        return false;
    }

    int height = confirm ? 230 : 164;
    DWORD exStyle = WS_EX_APPWINDOW;
    if (topMost) {
        exStyle |= WS_EX_TOPMOST;
    }

    HWND hwnd = CreateWindowExW(
        exStyle,
        className,
        title.c_str(),
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        390,
        height,
        nullptr,
        nullptr,
        instance,
        &state);

    if (!hwnd) {
        if (outAborted) {
            *outAborted = true;
        }
        return false;
    }

    RECT rect = {};
    GetWindowRect(hwnd, &rect);
    int width = rect.right - rect.left;
    height = rect.bottom - rect.top;
    int screenX = GetSystemMetrics(SM_CXSCREEN);
    int screenY = GetSystemMetrics(SM_CYSCREEN);
    SetWindowPos(hwnd, topMost ? HWND_TOPMOST : HWND_NOTOPMOST, (screenX - width) / 2, (screenY - height) / 2, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE);
    ShowWindow(hwnd, startMinimized ? SW_SHOWMINNOACTIVE : SW_SHOWNORMAL);

    MSG msg = {};
    for (;;) {
        BOOL result = GetMessageW(&msg, nullptr, 0, 0);
        if (result == 0) {
            if (IsWindow(hwnd)) {
                DestroyWindow(hwnd);
            }
            break;
        }
        if (result == -1) {
            LogLine(L"GetMessageW(password dialog) failed: " + std::to_wstring(GetLastError()));
            if (IsWindow(hwnd)) {
                DestroyWindow(hwnd);
            }
            SecureClear(state.password);
            if (outAborted) {
                *outAborted = true;
            }
            return false;
        }
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN) {
            if (state.confirm && state.edit1 && state.edit2 && GetFocus() == state.edit1) {
                SetFocus(state.edit2);
                continue;
            }
            SendMessageW(hwnd, WM_COMMAND, MAKEWPARAM(IDOK, BN_CLICKED), 0);
            continue;
        }
        if (IsDialogMessageW(hwnd, &msg)) {
            continue;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (state.accepted) {
        password = state.password;
    } else if (!allowCancel && outAborted) {
        *outAborted = true;
    }
    SecureClear(state.password);
    return state.accepted;
}

static int SetPassword(const std::wstring& executablePath)
{
    GateConfig config = LoadConfig(executablePath, false);
    if (!config.valid)
    {
        LogLine(L"Configuration invalid: " + config.validationError);
        MessageBoxW(
            nullptr,
            config.validationError.c_str(),
            L"Secure Desktop Password Launcher",
            MB_OK | MB_ICONERROR);
        return 1;
    }
    std::wstring password;
    if (!ShowPasswordDialog(L"Set Secure Desktop Password", L"New password:", true, false, true, password, true)) {
        return 1;
    }

    std::vector<BYTE> salt(16);
    std::vector<BYTE> legacyHash;
    std::vector<BYTE> pbkdf2Hash;
    if (!GenerateRandomBytes(salt) ||
        !DerivePasswordHash(salt, password, kPasswordKdfIterations, pbkdf2Hash) ||
        (config.keepLegacySha256Hash && !HashPasswordLegacySha256(salt, password, legacyHash))) {
        SecureClear(password);
        MessageBoxW(nullptr, L"Failed to generate password hash.", L"Password", MB_OK | MB_ICONERROR);
        return 1;
    }

    std::wstring saltHex = BytesToHex(salt);
    std::wstring legacyHex = config.keepLegacySha256Hash ? BytesToHex(legacyHash) : L"";
    std::wstring pbkdf2Hex = BytesToHex(pbkdf2Hash);
    std::wstring saveError;
    bool saved = MutateProtectedConfig(
        config.configPath,
        false,
        [&](std::wstring& text) {
            return aip::WriteIniValueToText(text, L"Security", L"Kdf", kPasswordKdfName) &&
                aip::WriteIniValueToText(text, L"Security", L"Iterations", std::to_wstring(kPasswordKdfIterations)) &&
                aip::WriteIniValueToText(text, L"Security", L"SaltHex", saltHex) &&
                aip::WriteIniValueToText(text, L"Security", L"KeepLegacySha256Hash", config.keepLegacySha256Hash ? L"1" : L"0") &&
                aip::WriteIniValueToText(text, L"Security", L"PasswordHashHex", legacyHex) &&
                aip::WriteIniValueToText(text, L"Security", L"PasswordPbkdf2HashHex", pbkdf2Hex) &&
                aip::WriteIniValueToText(text, L"Security", L"MaxAttempts", std::to_wstring(config.maxAttempts)) &&
                aip::WriteIniValueToText(text, L"Security", L"LockoutSeconds", std::to_wstring(config.lockoutSeconds)) &&
                aip::WriteIniValueToText(text, L"Security", L"PasswordAttemptCount", L"0") &&
                aip::WriteIniValueToText(text, L"Security", L"LockoutUntilUtcFileTime", L"0") &&
                aip::WriteIniValueToText(text, L"Launch", L"Path", config.launchPath) &&
                aip::WriteIniValueToText(text, L"Launch", L"Arguments", config.arguments) &&
                aip::WriteIniValueToText(text, L"Launch", L"WorkingDirectory", config.workingDirectory) &&
                aip::WriteIniValueToText(text, L"Launch", L"Desktop", config.desktop) &&
                aip::WriteIniValueToText(text, L"Launch", L"ShowWindow", std::to_wstring(config.showWindow)) &&
                aip::WriteIniValueToText(text, L"UI", L"AutoLockMinutes", std::to_wstring(config.autoLockMinutes)) &&
                aip::WriteIniValueToText(text, L"UI", L"StartMinimized", config.startMinimized ? L"1" : L"0") &&
                aip::WriteIniValueToText(text, L"UI", L"TopMost", config.topMost ? L"1" : L"0");
        },
        saveError);
    SecureClear(password);
    if (!saved) {
        LogLine(
            saveError.empty()
                ? L"Could not atomically save password configuration"
                : saveError);
        MessageBoxW(nullptr, L"Failed to save the password configuration.", L"Password", MB_OK | MB_ICONERROR);
        return 1;
    }

    LogLine(L"Password configuration saved");
    MessageBoxW(nullptr, config.configPath.c_str(), L"Password saved", MB_OK | MB_ICONINFORMATION);
    return 0;
}

static std::wstring FriendlyNameForImage(const std::wstring& imagePath);

static PasswordAttemptReservation CheckPasswordLockout(
    const GateConfig& config,
    ULONGLONG& waitUntil,
    std::wstring& error)
{
    waitUntil = 0;
    aip::PrivilegedPathPin configFile;
    if (!aip::OpenPinnedProtectedFile(
        config.configPath,
        aip::PrivilegedRootPolicy::ProgramFilesOnly,
        L"password launcher configuration",
        configFile,
        error,
        FILE_SHARE_READ | FILE_SHARE_WRITE))
    {
        return PasswordAttemptReservation::Error;
    }

    std::vector<aip::IniSectionData> document;
    HANDLE pinnedConfigHandle = configFile.handles.empty() ? INVALID_HANDLE_VALUE : configFile.handles.back().Get();
    if (!ReadPinnedIniDocument(pinnedConfigHandle, document))
    {
        error = L"Could not read password launcher configuration: " + configFile.finalPath;
        return PasswordAttemptReservation::Error;
    }

    ULONGLONG attempts = 0;
    ULONGLONG lockoutUntil = 0;
    if (!ReadUnsignedIniState(
            document,
            L"PasswordAttemptCount",
            MAXDWORD,
            attempts) ||
        !ReadUnsignedIniState(
            document,
            L"LockoutUntilUtcFileTime",
            (std::numeric_limits<ULONGLONG>::max)(),
            lockoutUntil))
    {
        error = L"Invalid protected password-attempt state in configuration.";
        return PasswordAttemptReservation::Error;
    }

    const ULONGLONG now = CurrentUtcFileTimeValue();
    if (lockoutUntil > now)
    {
        waitUntil = lockoutUntil;
        return PasswordAttemptReservation::Locked;
    }
    return PasswordAttemptReservation::Granted;
}

static bool LoadFreshPasswordMaterial(
    const GateConfig& fallbackConfig,
    GateConfig& activeConfig,
    std::vector<BYTE>& salt,
    std::vector<BYTE>& expectedHash,
    bool& hasPbkdf2Hash,
    bool* outStateError)
{
    salt.clear();
    expectedHash.clear();
    hasPbkdf2Hash = false;

    activeConfig = LoadConfig(CurrentExePath(), true);
    if (!activeConfig.valid) {
        LogLine(L"Fresh password configuration reload failed: " + activeConfig.validationError);
        MessageBoxW(
            nullptr,
            activeConfig.validationError.c_str(),
            L"Secure Desktop Password Launcher",
            MB_OK | MB_ICONERROR);
        if (outStateError) {
            *outStateError = true;
        }
        return false;
    }

    if (activeConfig.configPath.empty()) {
        activeConfig.configPath = fallbackConfig.configPath;
    }

    hasPbkdf2Hash = _wcsicmp(activeConfig.kdf.c_str(), kPasswordKdfName) == 0 &&
        HexToBytes(activeConfig.pbkdf2HashHex, expectedHash) &&
        !expectedHash.empty();
    if (!HexToBytes(activeConfig.saltHex, salt) ||
        (!hasPbkdf2Hash && (!HexToBytes(activeConfig.hashHex, expectedHash) || expectedHash.empty())) ||
        salt.empty()) {
        MessageBoxW(nullptr, L"Password is not configured. Run this program with the set-password argument first.",
            L"Secure Desktop Password Launcher", MB_OK | MB_ICONERROR);
        if (outStateError) {
            *outStateError = true;
        }
        return false;
    }
    return true;
}

static bool VerifyPassword(GateConfig& config, bool startMinimized, bool* outStateError = nullptr, bool* outAborted = nullptr)
{
    if (outStateError) {
        *outStateError = false;
    }
    if (outAborted) {
        *outAborted = false;
    }

    GateConfig activeConfig;
    std::vector<BYTE> salt;
    std::vector<BYTE> expectedHash;
    bool hasPbkdf2Hash = false;
    if (!LoadFreshPasswordMaterial(config, activeConfig, salt, expectedHash, hasPbkdf2Hash, outStateError)) {
        return false;
    }

    std::wstring promptTitle = L"Launching " + FriendlyNameForImage(activeConfig.launchPath) + L"...";
    for (;;) {
        ULONGLONG waitUntil = 0;
        std::wstring lockoutError;
        PasswordAttemptReservation lockoutState = CheckPasswordLockout(
            activeConfig,
            waitUntil,
            lockoutError);
        if (lockoutState == PasswordAttemptReservation::Error)
        {
            LogLine(
                lockoutError.empty()
                    ? L"Could not inspect the protected password-attempt state"
                    : lockoutError);
            MessageBoxW(
                nullptr,
                L"The protected password-attempt state could not be updated. Access is denied.",
                L"Secure Desktop Password Prompt",
                MB_OK | MB_ICONERROR);
            if (outStateError) {
                *outStateError = true;
            }
            return false;
        }
        if (lockoutState == PasswordAttemptReservation::Locked)
        {
            if (!WaitForPasswordLockout(waitUntil))
            {
                if (outAborted) {
                    *outAborted = true;
                }
                return false;
            }
            startMinimized = false;
            continue;
        }

        std::wstring password;
        bool dialogAborted = false;
        if (!ShowPasswordDialog(promptTitle, L"Password:", false, startMinimized, activeConfig.topMost, password, false, &dialogAborted)) {
            if (outAborted) {
                *outAborted = dialogAborted;
            }
            return false;
        }

        std::wstring reservationError;
        PasswordAttemptReservation reservation = ReservePasswordAttempt(
            activeConfig,
            waitUntil,
            reservationError);
        if (reservation == PasswordAttemptReservation::Error)
        {
            SecureClear(password);
            LogLine(
                reservationError.empty()
                    ? L"Could not reserve a protected password-attempt slot"
                    : reservationError);
            MessageBoxW(
                nullptr,
                L"The protected password-attempt state could not be updated. Access is denied.",
                L"Secure Desktop Password Prompt",
                MB_OK | MB_ICONERROR);
            if (outStateError) {
                *outStateError = true;
            }
            return false;
        }
        if (reservation == PasswordAttemptReservation::Locked)
        {
            SecureClear(password);
            if (!WaitForPasswordLockout(waitUntil))
            {
                if (outAborted) {
                    *outAborted = true;
                }
                return false;
            }
            startMinimized = false;
            continue;
        }

        if (!LoadFreshPasswordMaterial(config, activeConfig, salt, expectedHash, hasPbkdf2Hash, outStateError)) {
            SecureClear(password);
            return false;
        }

        std::vector<BYTE> actualHash;
        bool hashed = hasPbkdf2Hash
            ? DerivePasswordHash(salt, password, activeConfig.kdfIterations, actualHash)
            : HashPasswordLegacySha256(salt, password, actualHash);
        bool matches = hashed && ConstantTimeEquals(actualHash, expectedHash);
        if (matches) {
            if (!hasPbkdf2Hash) {
                TryUpgradeLegacyPasswordHash(activeConfig, salt, password);
            }
            SecureClear(password);
            if (!actualHash.empty()) {
                SecureZeroMemory(actualHash.data(), actualHash.size());
            }
            std::wstring resetError;
            if (!ResetPasswordAttemptState(activeConfig, resetError))
            {
                LogLine(
                    resetError.empty()
                        ? L"Could not reset the protected password-attempt state"
                        : resetError);
                MessageBoxW(
                    nullptr,
                    L"The password was correct, but the protected attempt state could not be reset. Access is denied.",
                    L"Secure Desktop Password Prompt",
                    MB_OK | MB_ICONERROR);
                if (outStateError) {
                    *outStateError = true;
                }
                return false;
            }
            config = activeConfig;
            return true;
        }

        SecureClear(password);
        if (!actualHash.empty()) {
            SecureZeroMemory(actualHash.data(), actualHash.size());
        }

        MessageBoxW(nullptr, L"Incorrect password.", L"Secure Desktop Password Prompt", MB_OK | MB_ICONERROR);
        startMinimized = false;
        if (reservation == PasswordAttemptReservation::GrantedAndLockoutArmed)
        {
            if (!WaitForPasswordLockout(waitUntil))
            {
                if (outAborted) {
                    *outAborted = true;
                }
                return false;
            }
            continue;
        }
    }
}

static bool ContainsWindow(const std::vector<HWND>& windows, HWND hwnd)
{
    return std::find(windows.begin(), windows.end(), hwnd) != windows.end();
}

static bool ContainsProcessId(const std::vector<DWORD>& pids, DWORD pid)
{
    return std::find(pids.begin(), pids.end(), pid) != pids.end();
}

static void AddProcessId(std::vector<DWORD>& pids, DWORD pid)
{
    if (pid != 0 && !ContainsProcessId(pids, pid)) {
        pids.push_back(pid);
    }
}

static void TrackWindow(ControlWindowState* state, HWND hwnd)
{
    if (!state) {
        return;
    }

    state->trackedWindows.erase(
        std::remove_if(
            state->trackedWindows.begin(),
            state->trackedWindows.end(),
            [](HWND tracked) { return !tracked || !IsWindow(tracked); }),
        state->trackedWindows.end());

    if (!hwnd || !IsWindow(hwnd) || hwnd == state->hwnd || ContainsWindow(state->trackedWindows, hwnd)) {
        return;
    }

    state->trackedWindows.push_back(hwnd);
}

static std::vector<DWORD> QueryJobProcessIds(HANDLE job)
{
    std::vector<DWORD> pids;
    if (!job) {
        return pids;
    }

    constexpr DWORD kMaxJobProcessCapacity = 65536;
    DWORD capacity = 32;
    for (;;) {
        DWORD bytes = static_cast<DWORD>(
            FIELD_OFFSET(JOBOBJECT_BASIC_PROCESS_ID_LIST, ProcessIdList) +
            static_cast<size_t>(capacity) * sizeof(ULONG_PTR));
        std::vector<BYTE> buffer(bytes);
        auto* info = reinterpret_cast<JOBOBJECT_BASIC_PROCESS_ID_LIST*>(buffer.data());

        if (QueryInformationJobObject(job, JobObjectBasicProcessIdList, info, bytes, nullptr)) {
            DWORD count = (std::min)(info->NumberOfProcessIdsInList, info->NumberOfAssignedProcesses);
            for (DWORD i = 0; i < count; ++i) {
                pids.push_back(static_cast<DWORD>(info->ProcessIdList[i]));
            }

            if (info->NumberOfProcessIdsInList >= info->NumberOfAssignedProcesses ||
                capacity >= kMaxJobProcessCapacity) {
                break;
            }

            pids.clear();
            DWORD nextCapacity = info->NumberOfAssignedProcesses >= kMaxJobProcessCapacity - 8
                ? kMaxJobProcessCapacity
                : info->NumberOfAssignedProcesses + 8;
            if (nextCapacity <= capacity) {
                break;
            }
            capacity = nextCapacity;
            continue;
        }

        if (GetLastError() != ERROR_MORE_DATA || capacity >= kMaxJobProcessCapacity) {
            break;
        }

        capacity = capacity > kMaxJobProcessCapacity / 2
            ? kMaxJobProcessCapacity
            : capacity * 2;
    }

    return pids;
}

static void PruneExitedProcesses(ControlWindowState* state);

static bool QueryLiveProcessCreationTime(DWORD pid, ULONGLONG& creationTime)
{
    creationTime = 0;
    if (pid == 0) {
        return false;
    }

    HANDLE handle = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, pid);
    if (!handle) {
        return false;
    }

    bool live = WaitForSingleObject(handle, 0) == WAIT_TIMEOUT;
    FILETIME creation = {};
    FILETIME exit = {};
    FILETIME kernel = {};
    FILETIME user = {};
    bool ok = live && GetProcessTimes(handle, &creation, &exit, &kernel, &user) != FALSE;
    CloseHandle(handle);
    if (!ok) {
        return false;
    }

    creationTime = (static_cast<ULONGLONG>(creation.dwHighDateTime) << 32) |
        static_cast<ULONGLONG>(creation.dwLowDateTime);
    return true;
}

static std::vector<DWORD> QueryOwnedProcessIds(ControlWindowState* state)
{
    std::vector<DWORD> pids;
    if (!state) {
        return pids;
    }

    PruneExitedProcesses(state);

    if (state->job) {
        pids = QueryJobProcessIds(state->job);
        for (const LaunchedProcess& process : state->processes) {
            if (process.process && WaitForSingleObject(process.process, 0) == WAIT_TIMEOUT) {
                AddProcessId(pids, process.pid);
            }
        }
        return pids;
    }

    for (const LaunchedProcess& process : state->processes) {
        if (process.process && WaitForSingleObject(process.process, 0) == WAIT_TIMEOUT) {
            AddProcessId(pids, process.pid);
        }
    }

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) {
        return pids;
    }

    bool changed = true;
    while (changed) {
        changed = false;

        PROCESSENTRY32W pe = {};
        pe.dwSize = sizeof(pe);
        if (Process32FirstW(snap, &pe)) {
            do {
                if (ContainsProcessId(pids, pe.th32ParentProcessID) &&
                    !ContainsProcessId(pids, pe.th32ProcessID)) {
                    ULONGLONG parentCreation = 0;
                    ULONGLONG childCreation = 0;
                    if (QueryLiveProcessCreationTime(pe.th32ParentProcessID, parentCreation) &&
                        QueryLiveProcessCreationTime(pe.th32ProcessID, childCreation) &&
                        parentCreation <= childCreation) {
                        pids.push_back(pe.th32ProcessID);
                        changed = true;
                    }
                }
            } while (Process32NextW(snap, &pe));
        }
    }

    CloseHandle(snap);
    return pids;
}

struct ProcessWindowContext
{
    ControlWindowState* state = nullptr;
    std::vector<DWORD>* pids = nullptr;
};

static BOOL CALLBACK TrackProcessWindowProc(HWND hwnd, LPARAM lParam)
{
    auto* context = reinterpret_cast<ProcessWindowContext*>(lParam);
    if (!context || !context->state || !context->pids || hwnd == context->state->hwnd) {
        return TRUE;
    }
    if (!IsWindowVisible(hwnd)) {
        return TRUE;
    }

    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid != 0 && ContainsProcessId(*context->pids, pid)) {
        TrackWindow(context->state, hwnd);
    }

    return TRUE;
}

static void AddWindowsForTrackedProcesses(ControlWindowState* state)
{
    if (!state) {
        return;
    }

    std::vector<DWORD> pids = QueryOwnedProcessIds(state);
    ProcessWindowContext context = {};
    context.state = state;
    context.pids = &pids;
    EnumWindows(TrackProcessWindowProc, reinterpret_cast<LPARAM>(&context));
}

static ControlWindowState* gLockHookState = nullptr;

static bool IsOwnedProcessIdFast(ControlWindowState* state, DWORD pid)
{
    if (!state || pid == 0) {
        return false;
    }
    for (const LaunchedProcess& process : state->processes) {
        if (process.pid == pid &&
            process.process != nullptr &&
            WaitForSingleObject(process.process, 0) == WAIT_TIMEOUT) {
            return true;
        }
    }
    if (state->job) {
        HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (process) {
            BOOL inJob = FALSE;
            BOOL ok = IsProcessInJob(process, state->job, &inJob);
            CloseHandle(process);
            if (ok) {
                return inJob != FALSE;
            }
        }
        std::vector<DWORD> jobPids = QueryJobProcessIds(state->job);
        return ContainsProcessId(jobPids, pid);
    }
    if (state->processes.empty()) {
        return false;
    }
    std::vector<DWORD> ownedPids = QueryOwnedProcessIds(state);
    return ContainsProcessId(ownedPids, pid);
}

static void CALLBACK LockWindowEventProc(
    HWINEVENTHOOK,
    DWORD event,
    HWND hwnd,
    LONG idObject,
    LONG idChild,
    DWORD,
    DWORD)
{
    if (event != EVENT_OBJECT_SHOW && event != EVENT_OBJECT_CREATE) {
        return;
    }
    if (idObject != OBJID_WINDOW || idChild != CHILDID_SELF || !hwnd) {
        return;
    }
    ControlWindowState* state = gLockHookState;
    if (!state || !state->lockInProgress || hwnd == state->hwnd ||
        (state->processes.empty() && !state->job)) {
        return;
    }
    if (!IsWindow(hwnd) || !IsWindowVisible(hwnd)) {
        return;
    }
    if ((GetWindowLongPtrW(hwnd, GWL_STYLE) & WS_CHILD) != 0) {
        return;
    }
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid == 0 || pid == GetCurrentProcessId()) {
        return;
    }
    if (IsOwnedProcessIdFast(state, pid)) {
        TrackWindow(state, hwnd);
        ShowWindow(hwnd, SW_HIDE);
    }
}

static void HideTrackedWindows(ControlWindowState* state)
{
    if (!state) {
        return;
    }

    AddWindowsForTrackedProcesses(state);
    std::vector<DWORD> ownedPids = QueryOwnedProcessIds(state);
    for (HWND hwnd : state->trackedWindows) {
        DWORD pid = 0;
        GetWindowThreadProcessId(hwnd, &pid);
        if (IsWindow(hwnd) && IsWindowVisible(hwnd) && hwnd != state->hwnd && ContainsProcessId(ownedPids, pid)) {
            ShowWindow(hwnd, SW_HIDE);
        }
    }
}

struct LockWindowHideGuard
{
    HWINEVENTHOOK hook = nullptr;
    ControlWindowState* previousState = nullptr;
    bool active = false;

    explicit LockWindowHideGuard(ControlWindowState* state)
    {
        previousState = gLockHookState;
        gLockHookState = state;
        active = true;
        hook = SetWinEventHook(
            EVENT_OBJECT_CREATE,
            EVENT_OBJECT_SHOW,
            nullptr,
            LockWindowEventProc,
            0,
            0,
            WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
        HideTrackedWindows(state);
    }

    void Release()
    {
        if (!active) {
            return;
        }
        if (hook) {
            UnhookWinEvent(hook);
            hook = nullptr;
        }
        gLockHookState = previousState;
        previousState = nullptr;
        active = false;
    }

    ~LockWindowHideGuard()
    {
        Release();
    }
};

static void RestoreTrackedWindows(ControlWindowState* state)
{
    if (!state) {
        return;
    }

    AddWindowsForTrackedProcesses(state);
    std::vector<DWORD> ownedPids = QueryOwnedProcessIds(state);
    int showWindow = state->config.showWindow == SW_HIDE ? SW_SHOWNORMAL : state->config.showWindow;
    for (HWND hwnd : state->trackedWindows) {
        DWORD pid = 0;
        GetWindowThreadProcessId(hwnd, &pid);
        if (IsWindow(hwnd) && hwnd != state->hwnd && ContainsProcessId(ownedPids, pid)) {
            ShowWindow(hwnd, showWindow);
        }
    }
}

static std::wstring QueryProcessImagePath(HANDLE process)
{
    if (!process) {
        return L"";
    }

    std::vector<wchar_t> path(32768);
    DWORD size = static_cast<DWORD>(path.size());
    if (!QueryFullProcessImageNameW(process, 0, path.data(), &size)) {
        return L"";
    }

    return std::wstring(path.data(), size);
}

static std::wstring StripExeExtension(const std::wstring& baseName)
{
    const std::wstring extension = L".exe";
    if (baseName.size() > extension.size() &&
        _wcsicmp(baseName.c_str() + baseName.size() - extension.size(), extension.c_str()) == 0) {
        return baseName.substr(0, baseName.size() - extension.size());
    }

    return baseName;
}

static std::wstring QueryFileDescription(const std::wstring& path)
{
    if (path.empty()) {
        return L"";
    }

    DWORD handle = 0;
    DWORD versionSize = GetFileVersionInfoSizeW(path.c_str(), &handle);
    if (versionSize == 0) {
        return L"";
    }

    std::vector<BYTE> data(versionSize);
    if (!GetFileVersionInfoW(path.c_str(), 0, versionSize, data.data())) {
        return L"";
    }

    struct LangAndCodePage
    {
        WORD language;
        WORD codePage;
    };

    LangAndCodePage* translations = nullptr;
    UINT translationsBytes = 0;
    if (VerQueryValueW(
            data.data(),
            L"\\VarFileInfo\\Translation",
            reinterpret_cast<LPVOID*>(&translations),
            &translationsBytes) &&
        translations &&
        translationsBytes >= sizeof(LangAndCodePage)) {
        UINT count = translationsBytes / sizeof(LangAndCodePage);
        for (UINT i = 0; i < count; ++i) {
            wchar_t subBlock[96] = {};
            swprintf_s(
                subBlock,
                L"\\StringFileInfo\\%04x%04x\\FileDescription",
                translations[i].language,
                translations[i].codePage);

            LPWSTR description = nullptr;
            UINT descriptionChars = 0;
            if (VerQueryValueW(
                    data.data(),
                    subBlock,
                    reinterpret_cast<LPVOID*>(&description),
                    &descriptionChars) &&
                description &&
                descriptionChars > 0) {
                return Trim(std::wstring(description, wcsnlen(description, descriptionChars)));
            }
        }
    }

    LPWSTR description = nullptr;
    UINT descriptionChars = 0;
    if (VerQueryValueW(
            data.data(),
            L"\\StringFileInfo\\040904b0\\FileDescription",
            reinterpret_cast<LPVOID*>(&description),
            &descriptionChars) &&
        description &&
        descriptionChars > 0) {
        return Trim(std::wstring(description, wcsnlen(description, descriptionChars)));
    }

    return L"";
}

static std::wstring FriendlyNameForImage(const std::wstring& imagePath)
{
    std::wstring baseName = BaseName(imagePath);
    if (baseName.empty()) {
        return L"Program";
    }

    std::wstring displayName;
    if (_wcsicmp(baseName.c_str(), L"cmd.exe") == 0) {
        displayName = L"Command Prompt";
    } else {
        displayName = QueryFileDescription(imagePath);
    }

    if (displayName.empty()) {
        displayName = StripExeExtension(baseName);
    }

    return displayName;
}

static std::wstring ImageDisplayName(const std::wstring& imagePath)
{
    std::wstring baseName = BaseName(imagePath);
    std::wstring friendlyName = FriendlyNameForImage(imagePath);
    return baseName.empty() ? friendlyName : friendlyName + L" (" + baseName + L")";
}

static std::wstring Ellipsize(const std::wstring& value, size_t maxChars)
{
    if (value.size() <= maxChars || maxChars < 4) {
        return value;
    }

    return value.substr(0, maxChars - 3) + L"...";
}

static HICON LoadTargetIcon(const std::wstring& path, bool useSmallIcon, bool* destroyRequired)
{
    if (destroyRequired) {
        *destroyRequired = false;
    }

    SHFILEINFOW info = {};
    UINT sizeFlag = useSmallIcon ? SHGFI_SMALLICON : SHGFI_LARGEICON;
    if (SHGetFileInfoW(path.c_str(), 0, &info, sizeof(info), SHGFI_ICON | sizeFlag) && info.hIcon) {
        if (destroyRequired) {
            *destroyRequired = true;
        }
        return info.hIcon;
    }

    info = {};
    if (SHGetFileInfoW(path.c_str(), FILE_ATTRIBUTE_NORMAL, &info, sizeof(info), SHGFI_ICON | SHGFI_USEFILEATTRIBUTES | sizeFlag) && info.hIcon) {
        if (destroyRequired) {
            *destroyRequired = true;
        }
        return info.hIcon;
    }

    return LoadIconW(nullptr, IDI_APPLICATION);
}

struct DisplayProcess
{
    DWORD pid = 0;
    std::wstring imagePath;
};

static HANDLE FindTrackedProcessHandle(ControlWindowState* state, DWORD pid)
{
    if (!state) {
        return nullptr;
    }

    for (const LaunchedProcess& process : state->processes) {
        if (process.pid == pid) {
            return process.process;
        }
    }

    return nullptr;
}

static std::wstring QueryProcessImagePathByPid(ControlWindowState* state, DWORD pid)
{
    HANDLE tracked = FindTrackedProcessHandle(state, pid);
    if (tracked) {
        return QueryProcessImagePath(tracked);
    }

    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process) {
        return L"";
    }

    std::wstring imagePath = QueryProcessImagePath(process);
    CloseHandle(process);
    return imagePath;
}

static std::vector<DisplayProcess> QueryDisplayedProcesses(ControlWindowState* state)
{
    std::vector<DisplayProcess> displayProcesses;
    if (!state) {
        return displayProcesses;
    }

    std::vector<DWORD> pids = QueryOwnedProcessIds(state);
    for (DWORD pid : pids) {
        DisplayProcess process;
        process.pid = pid;
        process.imagePath = QueryProcessImagePathByPid(state, pid);
        displayProcesses.push_back(process);
    }

    return displayProcesses;
}

static void PruneExitedProcesses(ControlWindowState* state)
{
    if (!state) {
        return;
    }

    auto process = state->processes.begin();
    while (process != state->processes.end()) {
        if (!process->process) {
            process = state->processes.erase(process);
            continue;
        }

        DWORD wait = WaitForSingleObject(process->process, 0);
        if (wait == WAIT_TIMEOUT) {
            ++process;
            continue;
        }
        if (wait == WAIT_FAILED) {
            LogLine(L"Could not query a tracked process state: " + std::to_wstring(GetLastError()));
            ++process;
            continue;
        }

        if (process->wait) {
            UnregisterWaitEx(process->wait, INVALID_HANDLE_VALUE);
            process->wait = nullptr;
        }
        CloseHandle(process->process);
        process = state->processes.erase(process);
    }
}

static std::wstring RunningProcessText(size_t count)
{
    if (count == 0) {
        return L"No running processes";
    }

    return std::to_wstring(count) + (count == 1 ? L" running process" : L" running processes");
}

static void DestroyProcessRows(ControlWindowState* state)
{
    if (!state) {
        return;
    }

    for (HWND row : state->processRows) {
        if (IsWindow(row)) {
            DestroyWindow(row);
        }
    }
    state->processRows.clear();

    for (HICON icon : state->rowIcons) {
        if (icon) {
            DestroyIcon(icon);
        }
    }
    state->rowIcons.clear();
}

static int ResizeControlWindow(ControlWindowState* state, size_t rowCount)
{
    if (!state || !state->hwnd) {
        return 62;
    }

    MONITORINFO monitorInfo = {};
    monitorInfo.cbSize = sizeof(monitorInfo);
    RECT workArea = {};
    HMONITOR monitor = MonitorFromWindow(state->hwnd, MONITOR_DEFAULTTONEAREST);
    if (monitor && GetMonitorInfoW(monitor, &monitorInfo)) {
        workArea = monitorInfo.rcWork;
    } else if (!SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0)) {
        workArea.left = 0;
        workArea.top = 0;
        workArea.right = GetSystemMetrics(SM_CXSCREEN);
        workArea.bottom = GetSystemMetrics(SM_CYSCREEN);
    }
    int maxWindowHeight = (std::max)(static_cast<int>(workArea.bottom - workArea.top), 200);

    DWORD style = static_cast<DWORD>(GetWindowLongPtrW(state->hwnd, GWL_STYLE));
    DWORD exStyle = static_cast<DWORD>(GetWindowLongPtrW(state->hwnd, GWL_EXSTYLE));
    RECT ncProbe = { 0, 0, 620, 0 };
    AdjustWindowRectEx(&ncProbe, style, FALSE, exStyle);
    int ncHeight = static_cast<int>(ncProbe.bottom - ncProbe.top);
    int maxClientHeight = (std::max)(maxWindowHeight - ncHeight, 120);
    int maxButtonY = (std::max)(maxClientHeight - 48, 62);

    size_t visibleRows = (std::max)(rowCount, static_cast<size_t>(1));
    int buttonY = (std::min)(44 + static_cast<int>(visibleRows) * 54 + 18, maxButtonY);

    if (state->quickLock) {
        MoveWindow(state->quickLock, 16, buttonY, 190, 30, TRUE);
    }
    if (state->openProgram) {
        MoveWindow(state->openProgram, 218, buttonY, 190, 30, TRUE);
    }
    if (state->exitButton) {
        MoveWindow(state->exitButton, 420, buttonY, 84, 30, TRUE);
    }

    RECT desired = { 0, 0, 620, buttonY + 48 };
    AdjustWindowRectEx(&desired, style, FALSE, exStyle);
    int windowWidth = static_cast<int>(desired.right - desired.left);
    int windowHeight = (std::min)(static_cast<int>(desired.bottom - desired.top), maxWindowHeight);
    RECT currentRect = {};
    if (GetWindowRect(state->hwnd, &currentRect) &&
        currentRect.top + windowHeight > workArea.bottom) {
        int clampedTop = (std::max)(
            static_cast<int>(workArea.top),
            static_cast<int>(workArea.bottom) - windowHeight);
        SetWindowPos(
            state->hwnd,
            nullptr,
            currentRect.left,
            clampedTop,
            windowWidth,
            windowHeight,
            SWP_NOZORDER | SWP_NOACTIVATE);
    } else {
        SetWindowPos(
            state->hwnd,
            nullptr,
            0,
            0,
            windowWidth,
            windowHeight,
            SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
    return buttonY;
}

static void AddProcessRow(ControlWindowState* state, HFONT font, int y, const DisplayProcess& process)
{
    std::wstring imagePath = process.imagePath.empty() ? L"(unavailable)" : process.imagePath;

    HWND icon = CreateWindowExW(
        0,
        L"STATIC",
        nullptr,
        WS_CHILD | WS_VISIBLE | SS_ICON,
        16,
        y + 4,
        32,
        32,
        state->hwnd,
        nullptr,
        nullptr,
        nullptr);
    bool destroyIcon = false;
    HICON rowIcon = process.imagePath.empty()
        ? state->largeIcon
        : LoadTargetIcon(process.imagePath, false, &destroyIcon);
    if (icon && rowIcon) {
        SendMessageW(icon, STM_SETICON, reinterpret_cast<WPARAM>(rowIcon), 0);
    }
    if (destroyIcon && rowIcon) {
        state->rowIcons.push_back(rowIcon);
    }

    std::wstring processName = process.imagePath.empty() ? L"Process" : ImageDisplayName(process.imagePath);
    std::wstring title = processName + L", PID " + std::to_wstring(process.pid);
    HWND titleControl = CreateWindowExW(
        0,
        L"STATIC",
        title.c_str(),
        WS_CHILD | WS_VISIBLE | SS_PATHELLIPSIS,
        60,
        y,
        520,
        20,
        state->hwnd,
        nullptr,
        nullptr,
        nullptr);

    std::wstring path = L"Path: " + imagePath;
    HWND pathControl = CreateWindowExW(
        0,
        L"STATIC",
        path.c_str(),
        WS_CHILD | WS_VISIBLE | SS_PATHELLIPSIS,
        60,
        y + 24,
        520,
        20,
        state->hwnd,
        nullptr,
        nullptr,
        nullptr);

    SendMessageW(titleControl, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    SendMessageW(pathControl, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    state->processRows.push_back(icon);
    state->processRows.push_back(titleControl);
    state->processRows.push_back(pathControl);
}

static void AddEmptyProcessRow(ControlWindowState* state, HFONT font)
{
    HWND empty = CreateWindowExW(
        0,
        L"STATIC",
        L"No opened processes are currently running.",
        WS_CHILD | WS_VISIBLE,
        16,
        44,
        568,
        22,
        state->hwnd,
        nullptr,
        nullptr,
        nullptr);
    SendMessageW(empty, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    state->processRows.push_back(empty);
}

static void UpdateProcessListDisplay(ControlWindowState* state)
{
    if (!state || !state->hwnd || !IsWindow(state->hwnd)) {
        return;
    }

    PruneExitedProcesses(state);

    std::vector<DisplayProcess> displayProcesses = QueryDisplayedProcesses(state);
    size_t count = displayProcesses.size();
    std::wstring titleText = RunningProcessText(count);
    if (state->hwnd) {
        SetWindowTextW(state->hwnd, titleText.c_str());
    }

    if (state->processCount) {
        std::wstring countText = titleText + L":";
        SetWindowTextW(state->processCount, countText.c_str());
    }

    DestroyProcessRows(state);
    int buttonY = ResizeControlWindow(state, count);

    HFONT font = static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
    if (count == 0) {
        AddEmptyProcessRow(state, font);
        return;
    }

    size_t maxUnclippedRows = buttonY > 44 ? static_cast<size_t>((buttonY - 44) / 54) : 0;
    size_t renderCount = count;
    if (count > maxUnclippedRows) {
        renderCount = buttonY > 70 ? static_cast<size_t>((buttonY - 70) / 54) : 0;
    }

    int y = 44;
    for (size_t i = 0; i < renderCount; ++i) {
        AddProcessRow(state, font, y, displayProcesses[i]);
        y += 54;
    }
    if (count > renderCount && y < buttonY) {
        std::wstring moreText = L"+" + std::to_wstring(count - renderCount) + L" more...";
        int labelHeight = (std::min)(20, buttonY - y);
        HWND moreLabel = CreateWindowExW(
            0,
            L"STATIC",
            moreText.c_str(),
            WS_CHILD | WS_VISIBLE,
            16,
            y,
            568,
            labelHeight,
            state->hwnd,
            nullptr,
            nullptr,
            nullptr);
        if (moreLabel) {
            SendMessageW(moreLabel, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
            state->processRows.push_back(moreLabel);
        }
    }
}

static HANDLE CreateKillOnCloseJob()
{
    HANDLE job = CreateJobObjectW(nullptr, nullptr);
    if (!job) {
        return nullptr;
    }

    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limitInfo = {};
    limitInfo.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limitInfo, sizeof(limitInfo))) {
        CloseHandle(job);
        return nullptr;
    }

    return job;
}

static void ReleaseTrackedProcessHandles(ControlWindowState* state)
{
    if (!state) {
        return;
    }

    for (LaunchedProcess& process : state->processes) {
        if (process.wait) {
            UnregisterWaitEx(process.wait, INVALID_HANDLE_VALUE);
            process.wait = nullptr;
        }
        if (process.process) {
            CloseHandle(process.process);
            process.process = nullptr;
        }
    }
    state->processes.clear();
}

static bool ClearSpawnedProcesses(ControlWindowState* state)
{
    if (!state) {
        return false;
    }

    ReleaseTrackedProcessHandles(state);
    if (state->job) {
        CloseHandle(state->job);
        state->job = nullptr;
    }

    state->trackedWindows.clear();
    DestroyProcessRows(state);
    state->job = CreateKillOnCloseJob();
    return state->job != nullptr;
}

static void CleanupControlWindowState(ControlWindowState* state)
{
    if (!state) {
        return;
    }

    DestroyProcessRows(state);
    ReleaseTrackedProcessHandles(state);

    if (state->job) {
        CloseHandle(state->job);
        state->job = nullptr;
    }

    if (state->hwnd && IsWindow(state->hwnd)) {
        DestroyWindow(state->hwnd);
        state->hwnd = nullptr;
    }
    if (state->classAtom != 0 && state->className && state->classInstance) {
        const wchar_t* className = state->className;
        HINSTANCE instance = state->classInstance;
        UnregisterClassW(className, instance);
        state->classAtom = 0;
        state->className = nullptr;
        state->classInstance = nullptr;
    }

    if (state->destroyLargeIcon && state->largeIcon) {
        DestroyIcon(state->largeIcon);
        state->largeIcon = nullptr;
    }
    if (state->destroySmallIcon && state->smallIcon) {
        DestroyIcon(state->smallIcon);
        state->smallIcon = nullptr;
    }
}

static void CALLBACK ProcessExitedCallback(PVOID context, BOOLEAN)
{
    HWND hwnd = reinterpret_cast<HWND>(context);
    if (hwnd && !PostMessageW(hwnd, kProcessExitedMessage, 0, 0)) {
        OutputDebugStringW(L"SecureDesktopPasswordLauncher: could not publish process-exit notification.\n");
    }
}

static bool LaunchConfiguredTarget(ControlWindowState* state)
{
    if (!state || !state->job) {
        return false;
    }

    std::wstring validationError;
    aip::PrivilegedPathPin targetFile;
    if (!aip::OpenPinnedProtectedFile(
        state->config.launchPath,
        aip::PrivilegedRootPolicy::WindowsOrProgramFiles,
        L"password-gated LocalSystem launch target",
        targetFile,
        validationError))
    {
        MessageBoxW(state->hwnd, validationError.c_str(), L"Secure Desktop Password Launcher", MB_OK | MB_ICONERROR);
        return false;
    }
    aip::PrivilegedPathPin workingDirectory;
    if (!state->config.workingDirectory.empty() &&
        !aip::OpenPinnedProtectedDirectory(
            state->config.workingDirectory,
            aip::PrivilegedRootPolicy::WindowsOrProgramFiles,
            L"password-gated LocalSystem working directory",
            workingDirectory,
            validationError))
    {
        MessageBoxW(state->hwnd, validationError.c_str(), L"Secure Desktop Password Launcher", MB_OK | MB_ICONERROR);
        return false;
    }
    const std::wstring verifiedTarget = targetFile.finalPath;
    const std::wstring verifiedWorkingDirectory =
        state->config.workingDirectory.empty()
            ? L""
            : workingDirectory.finalPath;

    if (!aip::EqualsI(state->config.desktop, L"WinSta0\\Winlogon")) {
        MessageBoxW(state->hwnd, L"Refused to launch target on an unsupported desktop.", L"Secure Desktop Password Launcher", MB_OK | MB_ICONERROR);
        return false;
    }

    STARTUPINFOW si = {};
    si.cb = sizeof(si);
    si.lpDesktop = const_cast<LPWSTR>(state->config.desktop.c_str());
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = static_cast<WORD>(state->config.showWindow);

    PROCESS_INFORMATION pi = {};
    std::wstring commandLine = Quote(verifiedTarget);
    if (!state->config.arguments.empty()) {
        commandLine += L" " + state->config.arguments;
    }

    DWORD creationFlags = CREATE_NEW_CONSOLE | CREATE_NEW_PROCESS_GROUP | CREATE_SUSPENDED;
    BOOL ok = CreateProcessW(
        verifiedTarget.c_str(),
        &commandLine[0],
        nullptr,
        nullptr,
        FALSE,
        creationFlags,
        nullptr,
        verifiedWorkingDirectory.empty() ? nullptr : verifiedWorkingDirectory.c_str(),
        &si,
        &pi);

    if (!ok) {
        MessageBoxW(state->hwnd, L"Failed to launch target program.", L"Secure Desktop Password Launcher", MB_OK | MB_ICONERROR);
        return false;
    }

    if (!AssignProcessToJobObject(state->job, pi.hProcess)) {
        TerminateProcess(pi.hProcess, 1);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        MessageBoxW(state->hwnd, L"Failed to attach target program to the job object.", L"Secure Desktop Password Launcher", MB_OK | MB_ICONERROR);
        return false;
    }

    LaunchedProcess launched = {};
    launched.process = pi.hProcess;
    launched.pid = pi.dwProcessId;
    if (!RegisterWaitForSingleObject(
        &launched.wait,
        launched.process,
        ProcessExitedCallback,
        state->hwnd,
        INFINITE,
        WT_EXECUTEONLYONCE)) {
        TerminateProcess(pi.hProcess, 1);
        WaitForSingleObject(pi.hProcess, 5000);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        MessageBoxW(state->hwnd, L"Failed to register target process monitoring.", L"Secure Desktop Password Launcher", MB_OK | MB_ICONERROR);
        return false;
    }

    if (ResumeThread(pi.hThread) == static_cast<DWORD>(-1)) {
        UnregisterWaitEx(launched.wait, INVALID_HANDLE_VALUE);
        TerminateProcess(pi.hProcess, 1);
        WaitForSingleObject(pi.hProcess, 5000);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        MessageBoxW(state->hwnd, L"Failed to resume the target program.", L"Secure Desktop Password Launcher", MB_OK | MB_ICONERROR);
        return false;
    }
    try {
        state->processes.push_back(launched);
    }
    catch (...) {
        UnregisterWaitEx(launched.wait, INVALID_HANDLE_VALUE);
        TerminateProcess(pi.hProcess, 1);
        WaitForSingleObject(pi.hProcess, 5000);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        MessageBoxW(state->hwnd, L"Failed to track the target process.", L"Secure Desktop Password Launcher", MB_OK | MB_ICONERROR);
        return false;
    }

    CloseHandle(pi.hThread);

    AddWindowsForTrackedProcesses(state);
    UpdateProcessListDisplay(state);
    if (state->hwnd) {
        SetTimer(state->hwnd, kWindowRefreshTimerId, 300, nullptr);
    }
    return true;
}

static void QuickLock(ControlWindowState* state)
{
    if (!state || state->lockInProgress) {
        return;
    }

    state->lockInProgress = true;
    PruneExitedProcesses(state);
    HideTrackedWindows(state);
    if (state->hwnd) {
        ShowWindow(state->hwnd, SW_HIDE);
    }

    LockWindowHideGuard lockWindowGuard(state);
    bool stateError = false;
    bool dialogAborted = false;
    while (!VerifyPassword(state->config, false, &stateError, &dialogAborted)) {
        if (stateError || dialogAborted) {
            lockWindowGuard.Release();
            LogLine(stateError
                ? L"QuickLock aborted because the protected password-attempt state could not be accessed."
                : L"QuickLock aborted because the password dialog could not be displayed or received a quit signal.");
            ClearSpawnedProcesses(state);
            if (state->hwnd) {
                DestroyWindow(state->hwnd);
            }
            state->lockInProgress = false;
            return;
        }
    }

    lockWindowGuard.Release();
    RestoreTrackedWindows(state);
    if (state->hwnd) {
        ShowWindow(state->hwnd, SW_SHOWNORMAL);
        SetForegroundWindow(state->hwnd);
    }
    state->lockInProgress = false;
}

static void ResetToPasswordPrompt(ControlWindowState* state)
{
    if (!state || state->lockInProgress) {
        return;
    }

    state->lockInProgress = true;
    if (state->hwnd) {
        ShowWindow(state->hwnd, SW_HIDE);
    }

    if (!ClearSpawnedProcesses(state)) {
        MessageBoxW(state->hwnd, L"Failed to reset the process job.", L"Secure Desktop Password Launcher", MB_OK | MB_ICONERROR);
        if (state->hwnd) {
            ShowWindow(state->hwnd, SW_SHOWNORMAL);
        }
        state->lockInProgress = false;
        return;
    }

    bool stateError = false;
    bool dialogAborted = false;
    while (!VerifyPassword(state->config, false, &stateError, &dialogAborted)) {
        if (stateError || dialogAborted) {
            LogLine(stateError
                ? L"Password prompt aborted because the protected password-attempt state could not be accessed."
                : L"Password prompt aborted because the password dialog could not be displayed or received a quit signal.");
            if (state->hwnd) {
                DestroyWindow(state->hwnd);
            }
            state->lockInProgress = false;
            return;
        }
    }

    if (state->hwnd) {
        ShowWindow(state->hwnd, SW_SHOWNORMAL);
        SetForegroundWindow(state->hwnd);
    }

    state->lockInProgress = false;
    LaunchConfiguredTarget(state);
}

static bool ShouldAutoLock(ControlWindowState* state)
{
    if (!state || state->lockInProgress || state->config.autoLockMinutes == 0) {
        return false;
    }

    if (QueryDisplayedProcesses(state).empty()) {
        return false;
    }

    LASTINPUTINFO input = {};
    input.cbSize = sizeof(input);
    if (!GetLastInputInfo(&input)) {
        return false;
    }

    ULONGLONG timeoutMs64 = static_cast<ULONGLONG>(state->config.autoLockMinutes) * 60ULL * 1000ULL;
    DWORD timeoutMs = timeoutMs64 > 0xFFFFFFFFULL ? 0xFFFFFFFFUL : static_cast<DWORD>(timeoutMs64);
    DWORD idleMs = GetTickCount() - input.dwTime;
    return idleMs >= timeoutMs;
}

static LRESULT CALLBACK ControlWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    auto* state = reinterpret_cast<ControlWindowState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));

    switch (msg) {
    case WM_NCCREATE: {
        auto* create = reinterpret_cast<CREATESTRUCTW*>(lParam);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create->lpCreateParams));
        state = reinterpret_cast<ControlWindowState*>(create->lpCreateParams);
        if (state) {
            state->hwnd = hwnd;
        }
        return TRUE;
    }
    case WM_CREATE: {
        HFONT font = static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
        if (state) {
            state->processCount = CreateWindowExW(
                0,
                L"STATIC",
                L"",
                WS_CHILD | WS_VISIBLE,
                16,
                16,
                568,
                18,
                hwnd,
                nullptr,
                nullptr,
                nullptr);
            SendMessageW(state->processCount, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        }

        std::wstring openText = L"Open " + Ellipsize(state ? state->targetFriendlyName : L"Program", 28);
        HWND quickLock = CreateWindowExW(0, L"BUTTON", L"Lock", WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
            16, 116, 190, 30, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kQuickLockButtonId)), nullptr, nullptr);
        HWND openProgram = CreateWindowExW(0, L"BUTTON", openText.c_str(), WS_CHILD | WS_VISIBLE,
            218, 116, 190, 30, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kOpenProgramButtonId)), nullptr, nullptr);
        if (state) {
            state->quickLock = quickLock;
            state->openProgram = openProgram;
        }
        HWND exit = CreateWindowExW(0, L"BUTTON", L"Exit", WS_CHILD | WS_VISIBLE,
            420, 116, 84, 30, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(kExitButtonId)), nullptr, nullptr);
        if (state) {
            state->exitButton = exit;
        }
        SendMessageW(quickLock, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        SendMessageW(openProgram, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        SendMessageW(exit, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        if (!state || !state->processCount || !quickLock || !openProgram || !exit) {
            return -1;
        }
        if (SetTimer(hwnd, kAutoLockTimerId, 10000, nullptr) == 0) {
            return -1;
        }
        UpdateProcessListDisplay(state);
        return 0;
    }
    case WM_COMMAND:
        if (LOWORD(wParam) == kQuickLockButtonId) {
            QuickLock(state);
            UpdateProcessListDisplay(state);
            return 0;
        }
        if (LOWORD(wParam) == kOpenProgramButtonId) {
            LaunchConfiguredTarget(state);
            UpdateProcessListDisplay(state);
            return 0;
        }
        if (LOWORD(wParam) == kExitButtonId) {
            ResetToPasswordPrompt(state);
            return 0;
        }
        break;
    case WM_TIMER:
        if (wParam == kWindowRefreshTimerId) {
            KillTimer(hwnd, kWindowRefreshTimerId);
            AddWindowsForTrackedProcesses(state);
            UpdateProcessListDisplay(state);
            return 0;
        }
        if (wParam == kAutoLockTimerId && ShouldAutoLock(state)) {
            QuickLock(state);
            UpdateProcessListDisplay(state);
            return 0;
        }
        break;
    case kProcessExitedMessage:
        UpdateProcessListDisplay(state);
        return 0;
    case WM_CTLCOLORSTATIC: {
        HDC dc = reinterpret_cast<HDC>(wParam);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, GetSysColor(COLOR_WINDOWTEXT));
        return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_WINDOW));
    }
    case WM_CLOSE:
        ShowWindow(hwnd, SW_SHOWMINNOACTIVE);
        return 0;
    case WM_DESTROY:
        KillTimer(hwnd, kAutoLockTimerId);
        KillTimer(hwnd, kWindowRefreshTimerId);
        ReleaseTrackedProcessHandles(state);
        if (state) {
            state->hwnd = nullptr;
        }
        PostQuitMessage(0);
        return 0;
    default:
        break;
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static int RunControlWindow(const GateConfig& config)
{
    ControlWindowState state;
    state.config = config;
    state.targetFriendlyName = FriendlyNameForImage(config.launchPath);
    state.targetDisplayName = ImageDisplayName(config.launchPath);
    state.largeIcon = LoadTargetIcon(config.launchPath, false, &state.destroyLargeIcon);
    state.smallIcon = LoadTargetIcon(config.launchPath, true, &state.destroySmallIcon);
    state.job = CreateKillOnCloseJob();
    if (!state.job) {
        CleanupControlWindowState(&state);
        return 1;
    }

    HINSTANCE instance = GetModuleHandleW(nullptr);
    const wchar_t* className = L"SecureDesktopPasswordLauncherControlWindow";

    WNDCLASSW wc = {};
    wc.lpfnWndProc = ControlWndProc;
    wc.hInstance = instance;
    wc.hIcon = state.largeIcon;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = className;
    ATOM classAtom = RegisterClassW(&wc);
    if (classAtom == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        CleanupControlWindowState(&state);
        return 1;
    }
    if (classAtom != 0) {
        state.classInstance = instance;
        state.className = className;
        state.classAtom = classAtom;
    }

    DWORD exStyle = WS_EX_APPWINDOW;
    if (config.topMost) {
        exStyle |= WS_EX_TOPMOST;
    }

    std::wstring windowTitle = RunningProcessText(0);
    HWND hwnd = CreateWindowExW(
        exStyle,
        className,
        windowTitle.c_str(),
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT,
        CW_USEDEFAULT,
        620,
        190,
        nullptr,
        nullptr,
        instance,
        &state);

    if (!hwnd) {
        CleanupControlWindowState(&state);
        return 1;
    }

    if (state.largeIcon) {
        SendMessageW(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(state.largeIcon));
    }
    if (state.smallIcon) {
        SendMessageW(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(state.smallIcon));
    }

    RECT rect = {};
    GetWindowRect(hwnd, &rect);
    int width = rect.right - rect.left;
    int height = rect.bottom - rect.top;
    int screenX = GetSystemMetrics(SM_CXSCREEN);
    int screenY = GetSystemMetrics(SM_CYSCREEN);
    SetWindowPos(hwnd, config.topMost ? HWND_TOPMOST : HWND_NOTOPMOST, (screenX - width) / 2, (screenY - height) / 2, 0, 0, SWP_NOSIZE);
    ShowWindow(hwnd, SW_SHOWNORMAL);
    UpdateWindow(hwnd);

    LaunchConfiguredTarget(&state);

    MSG msg = {};
    int rc = 0;
    for (;;) {
        BOOL result = GetMessageW(&msg, nullptr, 0, 0);
        if (result == 0) {
            break;
        }
        if (result == -1) {
            LogLine(L"GetMessageW(control window) failed: " + std::to_wstring(GetLastError()));
            rc = 1;
            break;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    CleanupControlWindowState(&state);
    return rc;
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int)
{
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);

    const HRESULT comInit = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    struct ComApartmentGuard
    {
        bool initialized = false;
        ~ComApartmentGuard()
        {
            if (initialized)
            {
                CoUninitialize();
            }
        }
    } comGuard{ SUCCEEDED(comInit) };

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    std::wstring command;
    if (argv && argc > 1)
    {
        command = argv[1] ? argv[1] : L"";
    }
    if (argv)
    {
        LocalFree(argv);
    }

    const std::wstring help =
        L"SecureDesktopPasswordLauncher\r\n"
        L"Usage: SecureDesktopPasswordLauncher.exe [set-password]\r\n\r\n"
        L"  set-password  Set/reset the protected password configuration.\r\n"
        L"  --help, -h    Show this help without opening the password UI.\r\n"
        L"  --version     Show version information without opening the password UI.\r\n\r\n"
        L"With no command, verify the configured password and launch the gate.";
    if (argc > 2)
    {
        aip::WriteCommandLineText(
            L"SecureDesktopPasswordLauncher accepts at most one command.\r\n\r\n" + help,
            true);
        return 2;
    }
    if (_wcsicmp(command.c_str(), L"--help") == 0 ||
        _wcsicmp(command.c_str(), L"-h") == 0 ||
        _wcsicmp(command.c_str(), L"/?") == 0)
    {
        aip::WriteCommandLineText(help);
        return 0;
    }
    if (_wcsicmp(command.c_str(), L"--version") == 0 ||
        _wcsicmp(command.c_str(), L"-v") == 0)
    {
        aip::WriteCommandLineText(
            L"SecureDesktopPasswordLauncher " + aip::ReleaseVersionDisplayText());
        return 0;
    }
    const bool setPasswordCommand =
        _wcsicmp(command.c_str(), L"set-password") == 0;
    if (!command.empty() && !setPasswordCommand)
    {
        aip::WriteCommandLineText(
            L"Unknown SecureDesktopPasswordLauncher command: " + command +
                L"\r\n\r\n" + help,
            true);
        return 2;
    }

    aip::PrivilegedPathPin launcherExecutable;
    std::wstring pathError;
    if (!aip::OpenPinnedProtectedFile(
        CurrentExePath(),
        aip::PrivilegedRootPolicy::ProgramFilesOnly,
        L"password launcher executable",
        launcherExecutable,
        pathError))
    {
        LogLine(L"Startup refused: " + pathError);
        MessageBoxW(
            nullptr,
            pathError.c_str(),
            L"Secure Desktop Password Launcher",
            MB_OK | MB_ICONERROR);
        return 1;
    }

    LogLine(L"Starting");

    INITCOMMONCONTROLSEX controls = {};
    controls.dwSize = sizeof(controls);
    controls.dwICC = ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&controls);

    if (setPasswordCommand) {
        return SetPassword(launcherExecutable.finalPath);
    }

    GateConfig config = LoadConfig(launcherExecutable.finalPath);
    if (!config.valid) {
        LogLine(L"Configuration invalid: " + config.validationError);
        MessageBoxW(nullptr, config.validationError.c_str(), L"Secure Desktop Password Launcher", MB_OK | MB_ICONERROR);
        return 1;
    }
    if (!VerifyPassword(config, config.startMinimized)) {
        LogLine(L"Password verification did not complete");
        return 1;
    }

    LogLine(L"Password verified");
    return RunControlWindow(config);
}




