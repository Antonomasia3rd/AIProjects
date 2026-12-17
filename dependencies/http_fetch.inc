#ifndef AIP_DEPENDENCIES_HTTP_FETCH_INC
#define AIP_DEPENDENCIES_HTTP_FETCH_INC

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <winhttp.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <climits>
#include <condition_variable>
#include <cwctype>
#include <cwchar>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include <utility>
#ifdef AIP_HTTP_FETCH_TESTING
#include <atomic>
#endif

namespace aip {
struct HttpFetchOptions {
    std::wstring url;
    std::wstring userAgent = L"AIProjects";
    std::wstring accept = L"*/*";
    std::vector<std::pair<std::wstring, std::wstring>> headers;
    std::chrono::milliseconds timeout{20000};
    size_t maximumBytes = 2u * 1024u * 1024u;
    bool useSystemProxy = true;
    // Defaults preserve the read-only GET callers. Credential-bearing API
    // adapters explicitly opt into POST and disable automatic redirects.
    std::wstring method = L"GET";
    std::string body;
    bool followRedirects = true;
    bool allowNon2xx = false;
    // Evaluated on the calling worker only, never from a WinHTTP callback.
    std::function<bool()> canceled;
};
struct HttpFetchResponse {
    DWORD statusCode = 0;
    std::wstring contentType;
    std::vector<BYTE> body;
};

namespace http_detail {
using Clock = std::chrono::steady_clock;
inline bool HasDisallowedControlChar(const std::wstring& value, bool allowTab = false)
{
    return std::any_of(value.begin(), value.end(), [allowTab](wchar_t ch) {
        return (ch < 0x20 && !(allowTab && ch == L'\t')) || ch == 0x7F;
    });
}
inline bool ValidateRequestHeaders(const HttpFetchOptions& options, std::wstring& error)
{
    error.clear();
    if (HasDisallowedControlChar(options.accept) ||
        options.accept.size() > 65526 || options.headers.size() > 64)
    {
        error = L"HTTP headers have invalid syntax or exceed the supported size.";
        return false;
    }
    size_t totalSize = 10 + options.accept.size();
    for (const auto& item : options.headers)
    {
        const auto validName = [](wchar_t ch) {
            return (ch >= L'0' && ch <= L'9') || (ch >= L'A' && ch <= L'Z') ||
                (ch >= L'a' && ch <= L'z') || (ch != L'\0' && std::wcschr(L"!#$%&'*+-.^_`|~", ch) != nullptr);
        };
        if (item.first.empty() || !std::all_of(item.first.begin(), item.first.end(), validName) ||
            HasDisallowedControlChar(item.second, true) ||
            totalSize > 65532 || item.first.size() > 65532 - totalSize ||
            item.second.size() > 65532 - totalSize - item.first.size())
        {
            // Never include header names/values in diagnostics: callers may
            // supply cookies or other authentication material.
            error = L"HTTP headers have invalid syntax or exceed the supported size.";
            return false;
        }
        totalSize += item.first.size() + 4 + item.second.size();
    }
    return true;
}
inline bool HeaderNameEqualsAsciiI(const std::wstring& name, const wchar_t* target)
{
    size_t i = 0;
    for (; target[i] != L'\0'; ++i)
    {
        if (i >= name.size()) return false;
        const wchar_t ch = name[i];
        const wchar_t lower = (ch >= L'A' && ch <= L'Z') ? static_cast<wchar_t>(ch - L'A' + L'a') : ch;
        if (lower != target[i]) return false;
    }
    return i == name.size();
}
inline bool HasSensitiveAuthHeader(const std::vector<std::pair<std::wstring, std::wstring>>& headers)
{
    return std::any_of(headers.begin(), headers.end(), [](const std::pair<std::wstring, std::wstring>& item) {
        return HeaderNameEqualsAsciiI(item.first, L"authorization") ||
            HeaderNameEqualsAsciiI(item.first, L"cookie");
    });
}
inline bool BuildRequestHeaders(const HttpFetchOptions& options, std::wstring& headers, std::wstring& error)
{
    headers.clear();
    if (!ValidateRequestHeaders(options, error)) return false;
    headers = L"Accept: " + options.accept + L"\r\n";
    for (const auto& item : options.headers)
        headers += item.first + L": " + item.second + L"\r\n";
    return true;
}
#ifdef AIP_HTTP_FETCH_TESTING
inline std::atomic<unsigned> liveCallbackStates{0};
#endif
struct Url {
    std::wstring host, target;
    INTERNET_PORT port = 0;
    bool secure = false;
};
inline bool ParseUrl(const std::wstring& input, Url& result, std::wstring& error)
{
    result = {};
    if (input.empty() || input.size() > 32768 || std::any_of(input.begin(), input.end(),
        [](wchar_t ch) { return ch == L'\0' || iswspace(ch) || ch < 0x20 || ch == 0x7F; }))
    {
        error = L"HTTP URL must be nonempty, at most 32768 characters, and contain no raw whitespace/control characters.";
        return false;
    }
    URL_COMPONENTS parts{};
    parts.dwStructSize = sizeof(parts);
    parts.dwHostNameLength = parts.dwUrlPathLength = parts.dwExtraInfoLength =
        parts.dwUserNameLength = parts.dwPasswordLength = static_cast<DWORD>(-1);
    if (!WinHttpCrackUrl(input.c_str(), static_cast<DWORD>(input.size()), 0, &parts) ||
        (parts.nScheme != INTERNET_SCHEME_HTTP && parts.nScheme != INTERNET_SCHEME_HTTPS) ||
        parts.dwHostNameLength == 0)
    {
        error = L"HTTP URL requires an http/https scheme and a host.";
        return false;
    }
    if (parts.dwUserNameLength != 0 || parts.dwPasswordLength != 0)
    {
        error = L"HTTP URL user-info credentials are not supported by this downloader.";
        return false;
    }
    result.host.assign(parts.lpszHostName, parts.dwHostNameLength);
    if (parts.dwUrlPathLength != 0) result.target.assign(parts.lpszUrlPath, parts.dwUrlPathLength);
    if (result.target.empty()) result.target = L"/";
    if (parts.dwExtraInfoLength != 0)
    {
        std::wstring extra(parts.lpszExtraInfo, parts.dwExtraInfoLength);
        const auto fragment = extra.find(L'#');
        if (fragment != std::wstring::npos) extra.resize(fragment);
        if (!extra.empty() && extra.front() != L'?')
        {
            error = L"HTTP URL has an invalid query component.";
            return false;
        }
        result.target += extra;
    }
    result.port = parts.nPort;
    result.secure = parts.nScheme == INTERNET_SCHEME_HTTPS;
    return true;
}
struct Handle {
    HINTERNET value = nullptr;
    ~Handle() { if (value) WinHttpCloseHandle(value); }
    Handle() = default;
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
};
struct State {
#ifdef AIP_HTTP_FETCH_TESTING
    State() { ++liveCallbackStates; }
#endif
    ~State() {
        if (!requestBody.empty()) SecureZeroMemory(requestBody.data(), requestBody.size());
#ifdef AIP_HTTP_FETCH_TESTING
        --liveCallbackStates;
#endif
    }
    std::mutex mutex;
    std::condition_variable changed;
    DWORD completion = 0, error = 0, bytesRead = 0;
    bool closing = false;
    // An asynchronous read buffer belongs to callback state, not caller stack
    // storage. It survives a timed-out fetch until HANDLE_CLOSING.
    std::array<BYTE, 16384> buffer{};
    // WinHTTP can still access the POST bytes after a timed-out caller exits.
    std::string requestBody;
};
struct CallbackLease { std::shared_ptr<State> state; };

inline void CALLBACK Callback(HINTERNET, DWORD_PTR context, DWORD status, void* information, DWORD length) noexcept
{
    if (!context) return;
    if (status == WINHTTP_CALLBACK_STATUS_HANDLE_CREATED) return;
    auto* lease = reinterpret_cast<CallbackLease*>(context);
    const auto state = lease->state;
    {
        std::lock_guard<std::mutex> lock(state->mutex);
        if (status == WINHTTP_CALLBACK_STATUS_REQUEST_ERROR)
        {
            state->error = information && length >= sizeof(WINHTTP_ASYNC_RESULT)
                ? static_cast<WINHTTP_ASYNC_RESULT*>(information)->dwError : ERROR_GEN_FAILURE;
            if (!state->error) state->error = ERROR_GEN_FAILURE;
        }
        else if (status == WINHTTP_CALLBACK_STATUS_HANDLE_CLOSING)
            state->closing = true;
        else
        {
            state->completion = status;
            if (status == WINHTTP_CALLBACK_STATUS_READ_COMPLETE) state->bytesRead = length;
        }
    }
    state->changed.notify_all();
    // Microsoft defines HANDLE_CLOSING as the final callback for this handle.
    // Do not unregister the callback and prematurely free its context.
    if (status == WINHTTP_CALLBACK_STATUS_HANDLE_CLOSING) delete lease;
}
inline bool Continue(const HttpFetchOptions& options, Clock::time_point deadline, std::wstring& error)
{
    if (options.canceled && options.canceled())
    {
        error = L"HTTP request canceled.";
        return false;
    }
    if (Clock::now() >= deadline)
    {
        error = L"HTTP request exceeded its total timeout.";
        return false;
    }
    return true;
}
inline void Prepare(const std::shared_ptr<State>& state)
{
    std::lock_guard<std::mutex> lock(state->mutex);
    state->completion = 0;
    state->bytesRead = 0;
}
inline bool Wait(const std::shared_ptr<State>& state, DWORD completion,
    const HttpFetchOptions& options, Clock::time_point deadline, std::wstring& error)
{
    for (;;)
    {
        if (!Continue(options, deadline, error)) return false;
        std::unique_lock<std::mutex> lock(state->mutex);
        if (state->error || state->closing)
        {
            error = L"HTTP asynchronous operation failed (WinHTTP " +
                std::to_wstring(state->error ? state->error : ERROR_OPERATION_ABORTED) + L").";
            return false;
        }
        if (state->completion == completion) return true;
        state->changed.wait_until(lock, (std::min)(deadline, Clock::now() + std::chrono::milliseconds(25)));
    }
}
inline bool Started(BOOL result, std::wstring& error)
{
    if (result) return true;
    const DWORD code = GetLastError();
    if (code == ERROR_IO_PENDING) return true;
    error = L"HTTP operation failed (WinHTTP " + std::to_wstring(code) + L").";
    return false;
}
inline std::wstring Header(HINTERNET request, DWORD header)
{
    DWORD size = 0;
    WinHttpQueryHeaders(request, header, WINHTTP_HEADER_NAME_BY_INDEX, nullptr, &size, WINHTTP_NO_HEADER_INDEX);
    if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || size == 0 || size > 65536) return {};
    std::vector<wchar_t> buffer(((size + sizeof(wchar_t) - 1) / sizeof(wchar_t)) + 1, L'\0');
    if (!WinHttpQueryHeaders(request, header, WINHTTP_HEADER_NAME_BY_INDEX, buffer.data(), &size, WINHTTP_NO_HEADER_INDEX)) return {};
    return std::wstring(buffer.data());
}
inline bool LengthExceeds(const std::wstring& length, size_t maximum)
{
    size_t start = 0;
    size_t end = length.size();
    while (start < end && (length[start] == L' ' || length[start] == L'\t' || length[start] == L'\r' || length[start] == L'\n')) ++start;
    while (end > start && (length[end - 1] == L' ' || length[end - 1] == L'\t' || length[end - 1] == L'\r' || length[end - 1] == L'\n')) --end;
    if (start == end) return false;
    size_t parsed = 0;
    for (size_t i = start; i < end; ++i)
    {
        const auto ch = length[i];
        if (ch < L'0' || ch > L'9') return false;
        const auto digit = static_cast<size_t>(ch - L'0');
        if (parsed > maximum / 10 || (parsed == maximum / 10 && digit > maximum % 10)) return true;
        parsed = parsed * 10 + digit;
    }
    return false;
}
} // namespace http_detail

// Blocking worker-facing facade over ASYNCHRONOUS WinHTTP. Every pending
// network wait shares one monotonic deadline and checks cancellation. Only the
// caller issues request APIs; closing its async request cancels pending I/O.
inline bool FetchHttpBytes(const HttpFetchOptions& options, HttpFetchResponse& response, std::wstring& error)
{
    response = {};
    error.clear();
    try
    {
        using namespace http_detail;
        if (options.timeout.count() < 1 || options.timeout.count() > INT_MAX || options.maximumBytes == 0 ||
            options.userAgent.empty() || HasDisallowedControlChar(options.userAgent) ||
            HasDisallowedControlChar(options.accept) ||
            (options.method != L"GET" && options.method != L"POST") ||
            options.body.size() > 1048576 || (options.method == L"GET" && !options.body.empty()))
        {
            error = L"HTTP options require a positive finite timeout/byte limit and valid single-line headers.";
            return false;
        }
        const auto deadline = Clock::now() + options.timeout;
        struct HeaderScrub {
            std::wstring& value;
            void Scrub() {
                if (!value.empty()) {
                    SecureZeroMemory(&value[0], value.size() * sizeof(wchar_t));
                    value.clear();
                }
            }
            ~HeaderScrub() { Scrub(); }
        };
        if (!ValidateRequestHeaders(options, error)) return false;
        if (!Continue(options, deadline, error)) return false;
        Url url;
        if (!ParseUrl(options.url, url, error)) return false;
        auto state = std::make_shared<State>();
        state->requestBody = options.body;
        Handle session, connection, request;
        session.value = WinHttpOpen(options.userAgent.c_str(), options.useSystemProxy
            ? WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY : WINHTTP_ACCESS_TYPE_NO_PROXY,
            WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, WINHTTP_FLAG_ASYNC);
        // Automatic-proxy mode was added in Windows 8.1. Preserve Windows 8
        // operation using that system's default-proxy mode when unavailable.
        if (!session.value && options.useSystemProxy && GetLastError() == ERROR_INVALID_PARAMETER)
            session.value = WinHttpOpen(options.userAgent.c_str(), WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, WINHTTP_FLAG_ASYNC);
        if (!session.value) return Started(FALSE, error);
#ifndef WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3
        constexpr DWORD kTls13Flag = 0x00002000;
#else
        constexpr DWORD kTls13Flag = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3;
#endif
        DWORD secureProtocols = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2 | kTls13Flag;
        if (!WinHttpSetOption(session.value, WINHTTP_OPTION_SECURE_PROTOCOLS, &secureProtocols, sizeof(secureProtocols)))
        {
            secureProtocols = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
            if (!WinHttpSetOption(session.value, WINHTTP_OPTION_SECURE_PROTOCOLS, &secureProtocols, sizeof(secureProtocols)))
                return Started(FALSE, error);
        }
        const auto timeout = static_cast<int>(options.timeout.count());
        if (!WinHttpSetTimeouts(session.value, timeout, timeout, timeout, timeout)) return Started(FALSE, error);
        connection.value = WinHttpConnect(session.value, url.host.c_str(), url.port, 0);
        if (!connection.value) return Started(FALSE, error);
        request.value = WinHttpOpenRequest(connection.value, options.method.c_str(), url.target.c_str(), nullptr,
            WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, url.secure ? WINHTTP_FLAG_SECURE : 0);
        if (!request.value) return Started(FALSE, error);
        if (!options.followRedirects || HasSensitiveAuthHeader(options.headers)) {
            DWORD policy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
            if (!WinHttpSetOption(request.value, WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof(policy)))
                return Started(FALSE, error);
        }
        const DWORD notifications = WINHTTP_CALLBACK_FLAG_SENDREQUEST_COMPLETE | WINHTTP_CALLBACK_FLAG_HEADERS_AVAILABLE |
            WINHTTP_CALLBACK_FLAG_READ_COMPLETE | WINHTTP_CALLBACK_FLAG_REQUEST_ERROR | WINHTTP_CALLBACK_FLAG_HANDLES;
        if (WinHttpSetStatusCallback(request.value, Callback, notifications, 0) == WINHTTP_INVALID_STATUS_CALLBACK)
            return Started(FALSE, error);
        auto lease = std::unique_ptr<CallbackLease>(new CallbackLease{state});
        DWORD_PTR context = reinterpret_cast<DWORD_PTR>(lease.get());
        if (!WinHttpSetOption(request.value, WINHTTP_OPTION_CONTEXT_VALUE, &context, sizeof(context)))
            return Started(FALSE, error);
        lease.release(); // Request handle's final callback owns this reference.
        const auto isAcceptHeader = [](const std::wstring& name) {
            if (name.size() != 6) return false;
            constexpr wchar_t target[] = L"accept";
            for (size_t i = 0; i < 6; ++i)
            {
                const wchar_t ch = name[i];
                const wchar_t lower = (ch >= L'A' && ch <= L'Z') ? static_cast<wchar_t>(ch - L'A' + L'a') : ch;
                if (lower != target[i]) return false;
            }
            return true;
        };
        const bool callerHasAccept = std::any_of(options.headers.begin(), options.headers.end(),
            [&](const std::pair<std::wstring, std::wstring>& item) { return isAcceptHeader(item.first); });
        if (!callerHasAccept)
        {
            std::wstring acceptHeader = L"Accept: " + options.accept + L"\r\n";
            HeaderScrub scrubAccept{acceptHeader};
            if (!WinHttpAddRequestHeaders(request.value, acceptHeader.c_str(), static_cast<DWORD>(acceptHeader.size()),
                WINHTTP_ADDREQ_FLAG_ADD | WINHTTP_ADDREQ_FLAG_REPLACE))
                return Started(FALSE, error);
        }
        bool replacedAccept = false;
        for (const auto& item : options.headers)
        {
            std::wstring line = item.first + L": " + item.second + L"\r\n";
            HeaderScrub scrubLine{line};
            DWORD flags = WINHTTP_ADDREQ_FLAG_ADD;
            if (callerHasAccept && !replacedAccept && isAcceptHeader(item.first))
            {
                flags |= WINHTTP_ADDREQ_FLAG_REPLACE;
                replacedAccept = true;
            }
            if (!WinHttpAddRequestHeaders(request.value, line.c_str(), static_cast<DWORD>(line.size()), flags))
                return Started(FALSE, error);
        }
        if (!Continue(options, deadline, error)) return false;
        Prepare(state);
        if (!Started(WinHttpSendRequest(request.value, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                state->requestBody.empty() ? WINHTTP_NO_REQUEST_DATA : state->requestBody.data(),
                static_cast<DWORD>(state->requestBody.size()), static_cast<DWORD>(state->requestBody.size()), context), error) ||
            !Wait(state, WINHTTP_CALLBACK_STATUS_SENDREQUEST_COMPLETE, options, deadline, error)) return false;
        Prepare(state);
        if (!Started(WinHttpReceiveResponse(request.value, nullptr), error) ||
            !Wait(state, WINHTTP_CALLBACK_STATUS_HEADERS_AVAILABLE, options, deadline, error)) return false;
        DWORD statusSize = sizeof(response.statusCode);
        if (!WinHttpQueryHeaders(request.value, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX, &response.statusCode, &statusSize, WINHTTP_NO_HEADER_INDEX)) return Started(FALSE, error);
        if (!options.allowNon2xx && (response.statusCode < 200 || response.statusCode >= 300))
        {
            error = L"HTTP request failed with status " + std::to_wstring(response.statusCode) + L".";
            return false;
        }
        if (LengthExceeds(Header(request.value, WINHTTP_QUERY_CONTENT_LENGTH), options.maximumBytes))
        {
            error = L"HTTP response exceeded the configured byte limit.";
            return false;
        }
        HttpFetchResponse completed;
        completed.statusCode = response.statusCode;
        completed.contentType = Header(request.value, WINHTTP_QUERY_CONTENT_TYPE);
        for (;;)
        {
            if (!Continue(options, deadline, error)) return false;
            Prepare(state);
            if (!Started(WinHttpReadData(request.value, state->buffer.data(),
                    static_cast<DWORD>(state->buffer.size()), nullptr), error) ||
                !Wait(state, WINHTTP_CALLBACK_STATUS_READ_COMPLETE, options, deadline, error)) return false;
            DWORD read = 0;
            { std::lock_guard<std::mutex> lock(state->mutex); read = state->bytesRead; }
            if (read == 0) break;
            if (read > state->buffer.size() || read > options.maximumBytes - completed.body.size())
            {
                error = L"HTTP response exceeded the configured byte limit.";
                return false;
            }
            completed.body.insert(completed.body.end(), state->buffer.begin(), state->buffer.begin() + read);
        }
        response = std::move(completed);
        return true;
    }
    catch (const std::exception&)
    {
        error = L"HTTP response could not be retrieved or buffered.";
    }
    catch (...)
    {
        error = L"HTTP request failed unexpectedly.";
    }
    response.body.clear();
    return false;
}
} // namespace aip
#endif
