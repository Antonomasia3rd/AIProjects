// Experimental Win8/8.1-style Live Tile background task helper.
// Built as a small WinRT component DLL and declared in AppxManifest.xml.
// The task reads the product-scoped .livetile.pending.xml sidecar next to the DLL, updates
// the app tile under package identity, logs the result, and exits.
#define NOMINMAX
#include <windows.h>
#include <winstring.h>
#include <string>
#include <vector>
#include <algorithm>
#include <cstdio>
#include <cwctype>
#include <climits>
#include <winrt/base.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.ApplicationModel.Background.h>
#include <winrt/Windows.Data.Xml.Dom.h>
#include <winrt/Windows.UI.Notifications.h>
#include <winrt/Windows.UI.StartScreen.h>
#include <winrt/Windows.Storage.h>
#include "../tile_notification_winrt.inc"

static HMODULE g_module = nullptr;

static std::wstring ModulePath()
{
    std::vector<wchar_t> buf(32768);
    DWORD n = GetModuleFileNameW(g_module, buf.data(), static_cast<DWORD>(buf.size()));
    if (!n || n >= buf.size())
        return L"";
    return std::wstring(buf.data(), n);
}

static std::wstring ModuleDir()
{
    std::wstring path = ModulePath();
    size_t pos = path.find_last_of(L"\\/");
    if (pos == std::wstring::npos)
        return L".";
    return path.substr(0, pos);
}

static std::wstring ModuleBaseName()
{
    std::wstring path = ModulePath();
    size_t slash = path.find_last_of(L"\\/");
    if (slash != std::wstring::npos)
        path.erase(0, slash + 1);
    size_t dot = path.find_last_of(L'.');
    if (dot != std::wstring::npos)
        path.erase(dot);
    return path.empty() ? L"DesktopStub" : path;
}

static bool EndsWithNoCase(const std::wstring& text, const std::wstring& suffix)
{
    if (suffix.empty() || text.size() < suffix.size())
        return false;

    size_t offset = text.size() - suffix.size();
    for (size_t i = 0; i < suffix.size(); ++i)
    {
        if (towlower(text[offset + i]) != towlower(suffix[i]))
            return false;
    }
    return true;
}

static std::wstring ProductRuntimeBaseName()
{
    std::wstring base = ModuleBaseName();
    const std::wstring suffix = L"LiveTileTask";
    if (EndsWithNoCase(base, suffix) && base.size() > suffix.size())
        base.resize(base.size() - suffix.size());
    return base.empty() ? L"DesktopStub" : base;
}

static bool IsAsciiAlpha(wchar_t ch)
{
    return (ch >= L'a' && ch <= L'z') || (ch >= L'A' && ch <= L'Z');
}

static bool IsAsciiDigit(wchar_t ch)
{
    return ch >= L'0' && ch <= L'9';
}

static bool IsAsciiAlnum(wchar_t ch)
{
    return IsAsciiAlpha(ch) || IsAsciiDigit(ch);
}

static std::wstring TrimNonAlnumEnds(std::wstring value)
{
    while (!value.empty() && !IsAsciiAlnum(value.front()))
        value.erase(value.begin());
    while (!value.empty() && !IsAsciiAlnum(value.back()))
        value.pop_back();
    return value;
}

static std::wstring ProductManifestToken()
{
    std::wstring out;
    for (wchar_t ch : ProductRuntimeBaseName())
    {
        if (IsAsciiAlnum(ch) || ch == L'.' || ch == L'_' || ch == L'-')
            out.push_back(ch);
    }

    out = TrimNonAlnumEnds(out);
    if (out.empty())
        out = L"DesktopStub";
    if (!IsAsciiAlpha(out.front()))
        out = L"App" + out;
    return out;
}

static std::wstring BackgroundTaskClassId()
{
#ifdef DESKTOPSTUB_BACKGROUND_TASK_CLASS_ID
    return DESKTOPSTUB_BACKGROUND_TASK_CLASS_ID;
#else
    return ProductManifestToken() + L".LiveTileBackgroundTask";
#endif
}

static std::wstring ProductRuntimeFileName(const wchar_t* suffix)
{
    std::wstring name = ProductRuntimeBaseName();
    name += suffix ? suffix : L"";
    return name;
}

static std::wstring ProductRuntimeFilePath(const wchar_t* suffix)
{
    return ModuleDir() + L"\\" + ProductRuntimeFileName(suffix);
}

static std::wstring PendingXmlPath()
{
    return ProductRuntimeFilePath(L".livetile.pending.xml");
}

static std::wstring ActivationLogPath()
{
    return ProductRuntimeFilePath(L".appxactivation.log");
}

static std::wstring LocalStateDir()
{
    try
    {
        const auto appData = aip::AcquireUncachedActivationFactory<
            winrt::Windows::Storage::ApplicationData,
            winrt::Windows::Storage::IApplicationDataStatics>();
        return appData.Current().LocalFolder().Path().c_str();
    }
    catch (...)
    {
        return L"";
    }
}

static std::wstring LocalStatePath(const wchar_t* fileName)
{
    std::wstring dir = LocalStateDir();
    if (dir.empty())
        return L"";
    return dir + L"\\" + fileName;
}

static std::wstring LocalStateActivationLogPath()
{
    return LocalStatePath(ProductRuntimeFileName(L".appxactivation.log").c_str());
}

static std::wstring LocalStatePendingXmlPath()
{
    return LocalStatePath(ProductRuntimeFileName(L".livetile.pending.xml").c_str());
}

static std::wstring PendingClearPath()
{
    return ProductRuntimeFilePath(L".livetile.clear");
}

static std::wstring LocalStatePendingClearPath()
{
    return LocalStatePath(ProductRuntimeFileName(L".livetile.clear").c_str());
}

static std::wstring TrimCopy(const std::wstring& s)
{
    size_t first = 0;
    while (first < s.size() && iswspace(s[first]))
        ++first;
    size_t last = s.size();
    while (last > first && iswspace(s[last - 1]))
        --last;
    return s.substr(first, last - first);
}

static std::wstring NowStamp()
{
    SYSTEMTIME st{};
    GetLocalTime(&st);
    wchar_t buf[64]{};
    swprintf_s(buf, L"%04u-%02u-%02u %02u:%02u:%02u",
        st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    return buf;
}

static bool TryWideToUtf8(const std::wstring& text, std::string& out)
{
    out.clear();
    if (text.empty())
        return true;
    if (text.size() > static_cast<size_t>(INT_MAX))
    {
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return false;
    }

    int inputLength = static_cast<int>(text.size());
    int need = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.c_str(), inputLength, nullptr, 0, nullptr, nullptr);
    if (need <= 0)
    {
        DWORD err = GetLastError();
        SetLastError(err == ERROR_SUCCESS ? ERROR_NO_UNICODE_TRANSLATION : err);
        return false;
    }

    out.assign(static_cast<size_t>(need), '\0');
    int written = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.c_str(), inputLength, out.data(), need, nullptr, nullptr);
    if (written != need)
    {
        DWORD err = GetLastError();
        SetLastError(err == ERROR_SUCCESS ? ERROR_NO_UNICODE_TRANSLATION : err);
        out.clear();
        return false;
    }
    return true;
}

static bool WriteAllBytes(HANDLE h, const void* data, DWORD size)
{
    const BYTE* cursor = static_cast<const BYTE*>(data);
    DWORD remaining = size;
    while (remaining > 0)
    {
        DWORD written = 0;
        if (!WriteFile(h, cursor, remaining, &written, nullptr) || written == 0)
            return false;
        cursor += written;
        remaining -= written;
    }
    return true;
}

static bool ReadAllBytes(HANDLE h, std::string& bytes)
{
    char* cursor = bytes.empty() ? nullptr : &bytes[0];
    DWORD remaining = static_cast<DWORD>(bytes.size());
    while (remaining > 0)
    {
        DWORD read = 0;
        if (!ReadFile(h, cursor, remaining, &read, nullptr))
            return false;
        if (read == 0)
        {
            SetLastError(ERROR_READ_FAULT);
            return false;
        }
        cursor += read;
        remaining -= read;
    }
    return true;
}

static void AppendActivationLog(const std::wstring& message)
{
    std::wstring line = L"[" + NowStamp() + L"] pid=" + std::to_wstring(GetCurrentProcessId()) + L" " + message + L"\r\n";
    std::string bytes;
    if (!TryWideToUtf8(line, bytes) || bytes.empty())
        return;

    static constexpr ULONGLONG kMaxActivationLogBytes = 10ULL * 1024ULL * 1024ULL;
    auto appendToPath = [&](const std::wstring& path) -> bool
    {
        if (path.empty())
            return false;

        WIN32_FILE_ATTRIBUTE_DATA attrs{};
        if (GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &attrs))
        {
            const ULONGLONG currentSize =
                (static_cast<ULONGLONG>(attrs.nFileSizeHigh) << 32) |
                static_cast<ULONGLONG>(attrs.nFileSizeLow);
            if (currentSize >= kMaxActivationLogBytes)
            {
                const std::wstring rotatedPath = path + L".1";
                if (!MoveFileExW(path.c_str(), rotatedPath.c_str(), MOVEFILE_REPLACE_EXISTING))
                    DeleteFileW(path.c_str());
            }
        }

        HANDLE h = CreateFileW(path.c_str(), FILE_APPEND_DATA | FILE_READ_ATTRIBUTES,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE)
            return false;

        bool ok = true;
        LARGE_INTEGER size{};
        if (GetFileSizeEx(h, &size) && size.QuadPart == 0)
        {
            std::string payload;
            payload.reserve(3 + bytes.size());
            static const char bom[3] = { static_cast<char>(0xEF), static_cast<char>(0xBB), static_cast<char>(0xBF) };
            payload.append(bom, sizeof(bom));
            payload.append(bytes);
            ok = WriteAllBytes(h, payload.data(), static_cast<DWORD>(payload.size()));
        }
        else
        {
            ok = WriteAllBytes(h, bytes.data(), static_cast<DWORD>(bytes.size()));
        }
        CloseHandle(h);
        return ok;
    };

    std::wstring mutexName = L"Local\\" + ProductRuntimeBaseName() + L"LiveTileBrokerActivationLogMutex";
    HANDLE logMutex = CreateMutexW(nullptr, FALSE, mutexName.c_str());
    bool logLocked = false;
    if (logMutex != nullptr)
    {
        DWORD wait = WaitForSingleObject(logMutex, 5000);
        logLocked = (wait == WAIT_OBJECT_0 || wait == WAIT_ABANDONED);
    }

    if (logMutex != nullptr && !logLocked)
    {
        CloseHandle(logMutex);
        return;
    }

    bool wroteLocalState = appendToPath(LocalStateActivationLogPath());
    bool wroteModuleDir = appendToPath(ActivationLogPath());

    if (logLocked)
        ReleaseMutex(logMutex);
    if (logMutex != nullptr)
        CloseHandle(logMutex);

    (void)wroteLocalState;
    (void)wroteModuleDir;
}

struct PendingFileStamp
{
    FILETIME lastWriteTime{};
    DWORD sizeHigh = 0;
    DWORD sizeLow = 0;
    bool valid = false;
};

static bool QueryPendingFileStamp(const std::wstring& path, PendingFileStamp& stamp)
{
    stamp = {};
    WIN32_FILE_ATTRIBUTE_DATA data{};
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data) || (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
        return false;
    stamp.lastWriteTime = data.ftLastWriteTime;
    stamp.sizeHigh = data.nFileSizeHigh;
    stamp.sizeLow = data.nFileSizeLow;
    stamp.valid = true;
    return true;
}

static bool PendingFileStampMatches(const std::wstring& path, const PendingFileStamp& expected)
{
    PendingFileStamp current{};
    if (!expected.valid || !QueryPendingFileStamp(path, current))
        return false;
    return current.lastWriteTime.dwLowDateTime == expected.lastWriteTime.dwLowDateTime &&
           current.lastWriteTime.dwHighDateTime == expected.lastWriteTime.dwHighDateTime &&
           current.sizeHigh == expected.sizeHigh &&
           current.sizeLow == expected.sizeLow;
}

static bool TryClaimPendingFile(const std::wstring& sourcePath, std::wstring& claimedPath)
{
    claimedPath.clear();
    static volatile LONG s_claimSeq = 0;
    const LONG seq = InterlockedIncrement(&s_claimSeq);
    std::wstring candidate = sourcePath + L".processing." +
        std::to_wstring(GetCurrentProcessId()) + L"." +
        std::to_wstring(GetTickCount64()) + L"." +
        std::to_wstring(static_cast<unsigned long>(seq));
    if (MoveFileExW(sourcePath.c_str(), candidate.c_str(), 0))
    {
        claimedPath = std::move(candidate);
        return true;
    }
    return false;
}

static void RestoreOrDiscardClaimedFile(const std::wstring& claimedPath, const std::wstring& originalPath)
{
    if (claimedPath.empty())
        return;
    if (!MoveFileExW(claimedPath.c_str(), originalPath.c_str(), 0))
        DeleteFileW(claimedPath.c_str());
}

static bool ReadUtf8BomTextFile(const std::wstring& path, std::wstring& out, PendingFileStamp* outStamp = nullptr, bool* outInvalidContent = nullptr)
{
    out.clear();
    if (outStamp)
        *outStamp = {};
    if (outInvalidContent)
        *outInvalidContent = false;
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return false;

    if (outStamp)
    {
        BY_HANDLE_FILE_INFORMATION info{};
        if (GetFileInformationByHandle(h, &info))
        {
            outStamp->lastWriteTime = info.ftLastWriteTime;
            outStamp->sizeHigh = info.nFileSizeHigh;
            outStamp->sizeLow = info.nFileSizeLow;
            outStamp->valid = true;
        }
    }

    LARGE_INTEGER li{};
    if (!GetFileSizeEx(h, &li) || li.QuadPart < 0)
    {
        CloseHandle(h);
        return false;
    }
    if (li.QuadPart >
        static_cast<LONGLONG>(aip::tile_notification::MaximumXmlUtf8Bytes + aip::tile_notification::MaximumHeaderCharacters + 3u))
    {
        if (outInvalidContent)
            *outInvalidContent = true;
        CloseHandle(h);
        return false;
    }

    std::string bytes(static_cast<size_t>(li.QuadPart), '\0');
    bool ok = ReadAllBytes(h, bytes);
    CloseHandle(h);
    if (!ok)
        return false;

    if (bytes.size() >= 3 &&
        static_cast<unsigned char>(bytes[0]) == 0xEF &&
        static_cast<unsigned char>(bytes[1]) == 0xBB &&
        static_cast<unsigned char>(bytes[2]) == 0xBF)
    {
        bytes.erase(0, 3);
    }

    if (bytes.empty())
        return true;

    int need = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(), static_cast<int>(bytes.size()), nullptr, 0);
    if (need <= 0)
    {
        if (outInvalidContent)
            *outInvalidContent = true;
        return false;
    }
    out.resize(static_cast<size_t>(need));
    int written = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(), static_cast<int>(bytes.size()), &out[0], need);
    if (written != need)
    {
        if (outInvalidContent)
            *outInvalidContent = true;
        out.clear();
        return false;
    }
    return true;
}

static bool ClearLiveTileIfRequested(bool& handled, std::wstring& failure)
{
    handled = false;
    failure.clear();

    std::wstring localClear = LocalStatePendingClearPath();
    std::wstring moduleClear = PendingClearPath();
    std::wstring clearPath;
    PendingFileStamp clearStamp{};
    PendingFileStamp moduleClearStamp{};
    bool consumedLocal = false;
    if (!localClear.empty() && QueryPendingFileStamp(localClear, clearStamp))
    {
        clearPath = localClear;
        consumedLocal = true;
        QueryPendingFileStamp(moduleClear, moduleClearStamp);
    }
    else if (QueryPendingFileStamp(moduleClear, clearStamp))
        clearPath = moduleClear;
    else
        return true;

    handled = true;
    std::wstring claimedPath;
    const bool claimed = TryClaimPendingFile(clearPath, claimedPath);
    const std::wstring& readPath = claimed ? claimedPath : clearPath;
    std::wstring requestText;
    if (!ReadUtf8BomTextFile(readPath, requestText))
    {
        if (claimed)
            RestoreOrDiscardClaimedFile(claimedPath, clearPath);
        failure = L"The pending Live Tile clear request could not be read in background task.";
        AppendActivationLog(failure + L" Path=" + readPath);
        return false;
    }
    bool clearPrimary = false;
    std::vector<std::wstring> secondaryIds;
    {
        size_t pos = 0;
        while (pos <= requestText.size())
        {
            size_t next = requestText.find_first_of(L"\r\n", pos);
            std::wstring line = TrimCopy(requestText.substr(pos, next == std::wstring::npos ? std::wstring::npos : next - pos));
            if (!line.empty())
            {
                if (_wcsicmp(line.c_str(), L"clear") == 0 || _wcsicmp(line.c_str(), L"primary") == 0)
                    clearPrimary = true;
                else if (line.size() > 10 && _wcsnicmp(line.c_str(), L"secondary:", 10) == 0)
                {
                    std::wstring id = TrimCopy(line.substr(10));
                    if (!id.empty())
                        secondaryIds.push_back(std::move(id));
                }
            }
            if (next == std::wstring::npos)
                break;
            pos = next + 1;
        }
        if (!clearPrimary && secondaryIds.empty())
            clearPrimary = true;
    }
    try
    {
        using namespace winrt::Windows::UI::Notifications;
        const auto updates = aip::AcquireUncachedActivationFactory<TileUpdateManager, ITileUpdateManagerStatics>();
        if (clearPrimary)
        {
            TileUpdater updater = updates.CreateTileUpdaterForApplication();
            updater.Clear();
        }
        if (!secondaryIds.empty())
        {
            const auto nativeTiles = aip::AcquireUncachedActivationFactory<
                winrt::Windows::UI::StartScreen::SecondaryTile,
                winrt::Windows::UI::StartScreen::ISecondaryTileStatics>();
            for (const auto& id : secondaryIds)
            {
                try
                {
                    if (nativeTiles.Exists(winrt::hstring(id)))
                        updates.CreateTileUpdaterForSecondaryTile(winrt::hstring(id)).Clear();
                }
                catch (...)
                {
                    AppendActivationLog(L"Could not clear owned secondary tile notification in background task: " + id);
                }
            }
        }
        if (claimed)
            DeleteFileW(claimedPath.c_str());
        else if (PendingFileStampMatches(clearPath, clearStamp))
            DeleteFileW(clearPath.c_str());
        if (consumedLocal && moduleClearStamp.valid && PendingFileStampMatches(moduleClear, moduleClearStamp))
            DeleteFileW(moduleClear.c_str());
        return true;
    }
    catch (const winrt::hresult_error& e)
    {
        if (claimed)
            RestoreOrDiscardClaimedFile(claimedPath, clearPath);
        wchar_t buf[128]{};
        swprintf_s(buf, L"Live Tile clear failed in background task, hresult=0x%08X", static_cast<unsigned int>(e.code().value));
        failure = buf;
        std::wstring msg = e.message().c_str();
        if (!msg.empty())
            failure += L", message=" + msg;
        return false;
    }
    catch (...)
    {
        if (claimed)
            RestoreOrDiscardClaimedFile(claimedPath, clearPath);
        failure = L"Live Tile clear failed in background task due to an unknown exception.";
        return false;
    }
}

static bool UpdateLiveTileFromPendingXml(std::wstring& failure)
{
    failure.clear();
    std::wstring xmlText;
    std::wstring localPending = LocalStatePendingXmlPath();
    std::wstring modulePending = PendingXmlPath();
    std::wstring sourcePath = modulePending;
    PendingFileStamp modulePendingStamp{};
    bool consumedLocal = false;
    if (!localPending.empty())
    {
        const auto attributes = GetFileAttributesW(localPending.c_str());
        const auto queryError = attributes == INVALID_FILE_ATTRIBUTES ? GetLastError() : ERROR_SUCCESS;
        if (attributes != INVALID_FILE_ATTRIBUTES)
        {
            if ((attributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
            {
                failure = L"The LocalState tile notification payload path is a directory.";
                return false;
            }
            sourcePath = localPending;
            consumedLocal = true;
            QueryPendingFileStamp(modulePending, modulePendingStamp);
        }
        else if (queryError != ERROR_FILE_NOT_FOUND && queryError != ERROR_PATH_NOT_FOUND)
        {
            failure = L"The LocalState tile notification payload could not be inspected.";
            return false;
        }
    }
    std::wstring claimedPath;
    const bool claimed = TryClaimPendingFile(sourcePath, claimedPath);
    const std::wstring& readPath = claimed ? claimedPath : sourcePath;
    PendingFileStamp readStamp{};
    bool invalidContent = false;
    const bool readOk = ReadUtf8BomTextFile(readPath, xmlText, &readStamp, &invalidContent);
    if (!readOk || TrimCopy(xmlText).empty())
    {
        if (claimed)
        {
            if (readOk || invalidContent)
                DeleteFileW(claimedPath.c_str());
            else
                RestoreOrDiscardClaimedFile(claimedPath, sourcePath);
        }
        failure = L"No pending Live Tile XML was found for the background task.";
        return false;
    }

    try
    {
        aip::tile_notification::Payload parsedPayload;
        if (!aip::tile_notification::Decode(xmlText, parsedPayload, failure))
        {
            if (claimed)
                DeleteFileW(claimedPath.c_str());
            return false;
        }
        {
            const auto xmlFactory = aip::AcquireUncachedActivationFactory<winrt::Windows::Data::Xml::Dom::XmlDocument, winrt::Windows::Foundation::IActivationFactory>();
            auto xmlDoc = xmlFactory.ActivateInstance<winrt::Windows::Data::Xml::Dom::XmlDocument>();
            try
            {
                xmlDoc.LoadXml(winrt::hstring(parsedPayload.xml));
            }
            catch (const winrt::hresult_error& e)
            {
                if (claimed)
                    DeleteFileW(claimedPath.c_str());
                wchar_t buf[128]{};
                swprintf_s(buf, L"Pending Live Tile XML failed to parse in background task, hresult=0x%08X", static_cast<unsigned int>(e.code().value));
                failure = buf;
                std::wstring msg = e.message().c_str();
                if (!msg.empty())
                    failure += L", message=" + msg;
                return false;
            }
        }
        bool secondaryTileMissing = false;
        if (!aip::tile_notification::DeliverWinrt(xmlText, failure, nullptr, &secondaryTileMissing))
        {
            if (secondaryTileMissing)
            {
                AppendActivationLog(L"Skipped Live Tile update for unpinned secondary tile: " + parsedPayload.options.secondaryTileId);
                failure.clear();
                if (claimed)
                    DeleteFileW(claimedPath.c_str());
                else if (PendingFileStampMatches(sourcePath, readStamp))
                    DeleteFileW(sourcePath.c_str());
                if (consumedLocal && modulePendingStamp.valid && PendingFileStampMatches(modulePending, modulePendingStamp))
                    DeleteFileW(modulePending.c_str());
                return true;
            }
            if (claimed)
                RestoreOrDiscardClaimedFile(claimedPath, sourcePath);
            return false;
        }
        if (claimed)
            DeleteFileW(claimedPath.c_str());
        else if (PendingFileStampMatches(sourcePath, readStamp))
            DeleteFileW(sourcePath.c_str());
        if (consumedLocal && modulePendingStamp.valid && PendingFileStampMatches(modulePending, modulePendingStamp))
            DeleteFileW(modulePending.c_str());
        return true;
    }
    catch (const winrt::hresult_error& e)
    {
        if (claimed)
            RestoreOrDiscardClaimedFile(claimedPath, sourcePath);
        wchar_t buf[128]{};
        swprintf_s(buf, L"Live Tile update failed in background task, hresult=0x%08X", static_cast<unsigned int>(e.code().value));
        failure = buf;
        std::wstring msg = e.message().c_str();
        if (!msg.empty())
            failure += L", message=" + msg;
        return false;
    }
    catch (...)
    {
        if (claimed)
            RestoreOrDiscardClaimedFile(claimedPath, sourcePath);
        failure = L"Live Tile update failed in background task due to an unknown exception.";
        return false;
    }
}

struct LiveTileBackgroundTask : winrt::implements<LiveTileBackgroundTask, winrt::Windows::ApplicationModel::Background::IBackgroundTask>
{
    void Run(winrt::Windows::ApplicationModel::Background::IBackgroundTaskInstance const& taskInstance)
    {
        auto deferral = taskInstance.GetDeferral();
        struct DeferralGuard
        {
            decltype(deferral)& ref;
            ~DeferralGuard() noexcept
            {
                try { ref.Complete(); } catch (...) {}
            }
        } deferralGuard{ deferral };

        AppendActivationLog(L"received background task activation");

        std::wstring failure;
        bool clearHandled = false;
        if (!ClearLiveTileIfRequested(clearHandled, failure))
            AppendActivationLog(L"Live Tile background task failed: " + failure);
        else
        {
            if (clearHandled)
                AppendActivationLog(L"Live Tile cleared under package identity");
            const std::wstring localPending = LocalStatePendingXmlPath();
            const std::wstring modulePending = PendingXmlPath();
            const bool hasPendingXml =
                (!localPending.empty() && GetFileAttributesW(localPending.c_str()) != INVALID_FILE_ATTRIBUTES) ||
                (!modulePending.empty() && GetFileAttributesW(modulePending.c_str()) != INVALID_FILE_ATTRIBUTES);
            if (!clearHandled || hasPendingXml)
            {
                if (UpdateLiveTileFromPendingXml(failure))
                    AppendActivationLog(L"Live Tile update completed under package identity");
                else
                    AppendActivationLog(L"Live Tile background task failed: " + failure);
            }
        }
    }
};

struct LiveTileBackgroundTaskFactory : winrt::implements<LiveTileBackgroundTaskFactory, winrt::Windows::Foundation::IActivationFactory>
{
    winrt::Windows::Foundation::IInspectable ActivateInstance()
    {
        return winrt::make<LiveTileBackgroundTask>();
    }
};

extern "C" HRESULT __stdcall DllGetActivationFactory(HSTRING classId, void** factory) noexcept
{
    if (!factory)
        return E_POINTER;
    *factory = nullptr;

    try
    {
        UINT32 len = 0;
        const wchar_t* raw = WindowsGetStringRawBuffer(classId, &len);
        std::wstring requested = raw ? std::wstring(raw, len) : std::wstring();
        std::wstring expected = BackgroundTaskClassId();
        if (_wcsicmp(requested.c_str(), expected.c_str()) != 0)
            return CLASS_E_CLASSNOTAVAILABLE;

        winrt::Windows::Foundation::IActivationFactory f = winrt::make<LiveTileBackgroundTaskFactory>();
        *factory = winrt::detach_abi(f);
        return S_OK;
    }
    catch (...)
    {
        return E_OUTOFMEMORY;
    }
}

STDAPI DllCanUnloadNow(void)
{
    if (winrt::get_module_lock())
        return S_FALSE;
    winrt::clear_factory_cache();
    return S_OK;
}

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH)
    {
        g_module = instance;
        DisableThreadLibraryCalls(instance);
    }
    return TRUE;
}
