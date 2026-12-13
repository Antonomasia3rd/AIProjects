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
        return winrt::Windows::Storage::ApplicationData::Current().LocalFolder().Path().c_str();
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

    auto appendToPath = [&](const std::wstring& path)
    {
        if (path.empty())
            return;

        HANDLE h = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE)
            return;

        const bool createdNew = (GetLastError() != ERROR_ALREADY_EXISTS);
        if (createdNew)
        {
            std::string payload;
            payload.reserve(3 + bytes.size());
            static const char bom[3] = { static_cast<char>(0xEF), static_cast<char>(0xBB), static_cast<char>(0xBF) };
            payload.append(bom, sizeof(bom));
            payload.append(bytes);
            (void)WriteAllBytes(h, payload.data(), static_cast<DWORD>(payload.size()));
        }
        else
        {
            (void)WriteAllBytes(h, bytes.data(), static_cast<DWORD>(bytes.size()));
        }
        CloseHandle(h);
    };

    appendToPath(LocalStateActivationLogPath());
    appendToPath(ActivationLogPath());
}

static bool ReadUtf8BomTextFile(const std::wstring& path, std::wstring& out)
{
    out.clear();
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return false;

    LARGE_INTEGER li{};
    if (!GetFileSizeEx(h, &li) || li.QuadPart < 0 || li.QuadPart >
        static_cast<LONGLONG>(aip::tile_notification::MaximumXmlUtf8Bytes + aip::tile_notification::MaximumHeaderCharacters + 3u))
    {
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
        return false;
    out.resize(static_cast<size_t>(need));
    int written = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(), static_cast<int>(bytes.size()), &out[0], need);
    if (written != need)
    {
        out.clear();
        return false;
    }
    return true;
}

static bool FileExists(const std::wstring& path)
{
    DWORD attrs = GetFileAttributesW(path.c_str());
    return attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

static bool ClearLiveTileIfRequested(bool& handled, std::wstring& failure)
{
    handled = false;
    failure.clear();

    std::wstring localClear = LocalStatePendingClearPath();
    bool requested = (!localClear.empty() && FileExists(localClear)) || FileExists(PendingClearPath());
    if (!requested)
        return true;

    handled = true;
    try
    {
        using namespace winrt::Windows::UI::Notifications;
        TileUpdater updater = TileUpdateManager::CreateTileUpdaterForApplication();
        updater.Clear();
        DeleteFileW(PendingClearPath().c_str());
        if (!localClear.empty())
            DeleteFileW(localClear.c_str());
        return true;
    }
    catch (const winrt::hresult_error& e)
    {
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
        failure = L"Live Tile clear failed in background task due to an unknown exception.";
        return false;
    }
}

static bool UpdateLiveTileFromPendingXml(std::wstring& failure)
{
    failure.clear();
    std::wstring xmlText;
    std::wstring localPending = LocalStatePendingXmlPath();
    std::wstring sourcePath = PendingXmlPath();
    if (!localPending.empty())
    {
        const auto attributes = GetFileAttributesW(localPending.c_str());
        const auto queryError = attributes == INVALID_FILE_ATTRIBUTES ? GetLastError() : ERROR_SUCCESS;
        if (attributes != INVALID_FILE_ATTRIBUTES)
            sourcePath = localPending;
        else if (queryError != ERROR_FILE_NOT_FOUND && queryError != ERROR_PATH_NOT_FOUND)
        {
            failure = L"The LocalState tile notification payload could not be inspected.";
            return false;
        }
    }
    if (!ReadUtf8BomTextFile(sourcePath, xmlText) || TrimCopy(xmlText).empty())
    {
        failure = L"No pending Live Tile XML was found for the background task.";
        return false;
    }

    try
    {
        if (!aip::tile_notification::DeliverWinrt(xmlText, failure)) return false;
        DeleteFileW(PendingXmlPath().c_str());
        std::wstring localPendingAfterUpdate = LocalStatePendingXmlPath();
        if (!localPendingAfterUpdate.empty())
            DeleteFileW(localPendingAfterUpdate.c_str());
        return true;
    }
    catch (const winrt::hresult_error& e)
    {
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
        else if (clearHandled)
            AppendActivationLog(L"Live Tile cleared under package identity");
        else if (UpdateLiveTileFromPendingXml(failure))
            AppendActivationLog(L"Live Tile update completed under package identity");
        else
            AppendActivationLog(L"Live Tile background task failed: " + failure);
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
    return S_FALSE;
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
