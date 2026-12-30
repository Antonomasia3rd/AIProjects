class DiscordIpcClient
{
public:
    DiscordIpcClient(
        std::wstring clientId,
        bool verbose,
        IpcOptions options,
        std::function<bool()> cancellationRequested)
        : clientId_(std::move(clientId)),
          verbose_(verbose),
          options_(options),
          cancellationRequested_(std::move(cancellationRequested))
    {
    }

    ~DiscordIpcClient()
    {
        Close();
    }

    bool IsConnected() const
    {
        return pipe_ != INVALID_HANDLE_VALUE;
    }

    std::wstring ConnectedAccountName() const
    {
        return connectedAccountName_;
    }

    void Connect()
    {
        Close();
        if (Trim(clientId_).empty())
        {
            throw std::runtime_error("Missing [general] client_id for Discord IPC.");
        }

        std::wstring lastError;
        for (int i = 0; i < 10; ++i)
        {
            ThrowIfCancellationRequested();
            std::wstring pipeName = L"\\\\.\\pipe\\discord-ipc-" + std::to_wstring(i);
            const ULONGLONG connectDeadline = GetTickCount64() + static_cast<DWORD>(std::max(options_.connectTimeoutMs, 0));
            HANDLE candidate = INVALID_HANDLE_VALUE;
            for (;;)
            {
                ThrowIfCancellationRequested();
                const DWORD remainingConnect = RemainingTimeout(connectDeadline);
                if (!WaitForPipe(pipeName, remainingConnect))
                {
                    ThrowIfCancellationRequested();
                    DWORD err = GetLastError();
                    if (err != ERROR_FILE_NOT_FOUND && err != ERROR_SEM_TIMEOUT)
                    {
                        lastError = GetLastErrorText(err);
                    }
                    break;
                }

                candidate = CreateFileW(
                    pipeName.c_str(),
                    GENERIC_READ | GENERIC_WRITE,
                    0,
                    nullptr,
                    OPEN_EXISTING,
                    FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OVERLAPPED | SECURITY_SQOS_PRESENT | SECURITY_ANONYMOUS,
                    nullptr);

                if (candidate != INVALID_HANDLE_VALUE)
                {
                    break;
                }

                DWORD err = GetLastError();
                if (err == ERROR_PIPE_BUSY && RemainingTimeout(connectDeadline) > 0)
                {
                    continue;
                }
                lastError = GetLastErrorText(err);
                break;
            }

            if (candidate == INVALID_HANDLE_VALUE)
            {
                continue;
            }

            pipe_ = candidate;
            pipeName_ = pipeName;
            try
            {
                std::string handshake = "{";
                bool first = true;
                JsonFieldNumber(handshake, first, "v", 1);
                JsonFieldString(handshake, first, "client_id", Trim(clientId_));
                handshake.push_back('}');
                SendFrame(0, handshake);

                std::string response = ReadFrame(options_.responseTimeoutMs);
                std::wstring eventName;
                std::wstring commandName;
                bool haveEvent = TryExtractJsonStringValue(response, "evt", eventName);
                bool haveCommand = TryExtractJsonStringValue(response, "cmd", commandName);
                if (!haveEvent || eventName != L"READY" ||
                    !haveCommand || commandName != L"DISPATCH")
                {
                    throw std::runtime_error("Unexpected Discord IPC handshake response: " + WideToUtf8(SummarizeJson(response)));
                }

                size_t dataKey = 0;
                size_t dataStart = 0;
                size_t dataEnd = 0;
                if (FindJsonFieldValue(response, "data", dataKey, dataStart, dataEnd) &&
                    dataStart < response.size() &&
                    dataEnd > dataStart &&
                    response[dataStart] == '{')
                {
                    connectedAccountName_ = ExtractDiscordUserDisplayNameFromContainer(
                        response.substr(dataStart, dataEnd - dataStart));
                }

                LogInfo(L"Connected to Discord IPC pipe " + pipeName_ + L".");
                return;
            }
            catch (const std::exception& ex)
            {
                lastError = Utf8ToWide(ex.what());
                Close();
            }
        }

        std::wstring message = lastError.empty() ? L"no Discord IPC pipe found" : lastError;
        throw std::runtime_error(WideToUtf8(L"Discord IPC is unavailable. Make sure the Discord desktop app is running. Last error: " + message));
    }

    void SetActivity(const std::string& activityJson)
    {
        if (!IsConnected())
        {
            throw std::runtime_error("Discord IPC is not connected.");
        }

        std::wstring nonce = NextDiscordRpcNonce();
        std::string payload = BuildSetActivityPayload(activityJson, nonce);
        SendFrame(1, payload);
        std::string response = ReadResponseForNonce(nonce, options_.responseTimeoutMs);
        ThrowIfError(response);
        LogInfo(L"Presence updated via Discord IPC.");
    }

    void ClearActivity()
    {
        if (!IsConnected())
        {
            return;
        }

        try
        {
            std::wstring nonce = NextDiscordRpcNonce();
            SendFrame(1, BuildClearActivityPayload(nonce));
            ThrowIfError(ReadResponseForNonce(nonce, options_.responseTimeoutMs));
        }
        catch (const std::exception&)
        {
        }
    }

    void Close()
    {
        if (pipe_ != INVALID_HANDLE_VALUE)
        {
            CloseHandle(pipe_);
            pipe_ = INVALID_HANDLE_VALUE;
        }
        pipeName_.clear();
        connectedAccountName_.clear();
    }

private:
    HANDLE pipe_ = INVALID_HANDLE_VALUE;
    std::wstring pipeName_;
    std::wstring connectedAccountName_;
    std::wstring clientId_;
    bool verbose_ = false;
    IpcOptions options_;
    std::function<bool()> cancellationRequested_;

    static void ThrowLastError(const char* action, DWORD error)
    {
        std::wstring message = Utf8ToWide(action) + L" failed: " + GetLastErrorText(error);
        throw std::runtime_error(WideToUtf8(message));
    }

    bool IsCancellationRequested() const
    {
        return cancellationRequested_ && cancellationRequested_();
    }

    void ThrowIfCancellationRequested() const
    {
        if (IsCancellationRequested())
        {
            throw std::runtime_error("Discord IPC operation cancelled.");
        }
    }

    bool WaitForPipe(const std::wstring& pipeName, DWORD timeoutMs) const
    {
        ULONGLONG deadline = GetTickCount64() + timeoutMs;
        for (;;)
        {
            ThrowIfCancellationRequested();
            ULONGLONG now = GetTickCount64();
            DWORD remaining = now >= deadline
                ? 0
                : static_cast<DWORD>(deadline - now);
            if (remaining == 0)
            {
                SetLastError(ERROR_SEM_TIMEOUT);
                return false;
            }
            DWORD slice = std::min<DWORD>(remaining, 50);
            if (WaitNamedPipeW(pipeName.c_str(), slice))
            {
                return true;
            }

            DWORD error = GetLastError();
            if (error != ERROR_SEM_TIMEOUT || remaining == 0)
            {
                SetLastError(error);
                return false;
            }
        }
    }

    static void CancelPendingIo(HANDLE handle, OVERLAPPED& overlapped)
    {
        CancelIoEx(handle, &overlapped);

        // The OVERLAPPED object and event are stack-local in callers. Wait for
        // cancellation completion so Windows cannot access them after return.
        DWORD cancelledTransferred = 0;
        GetOverlappedResult(handle, &overlapped, &cancelledTransferred, TRUE);
    }

    DWORD WaitForOverlapped(HANDLE handle, OVERLAPPED& overlapped, DWORD timeoutMs, const char* action)
    {
        ULONGLONG deadline = GetTickCount64() + timeoutMs;
        for (;;)
        {
            if (IsCancellationRequested())
            {
                CancelPendingIo(handle, overlapped);
                throw std::runtime_error("Discord IPC operation cancelled.");
            }

            ULONGLONG now = GetTickCount64();
            DWORD remaining = now >= deadline
                ? 0
                : static_cast<DWORD>(std::min<ULONGLONG>(deadline - now, 50));
            DWORD wait = WaitForSingleObject(overlapped.hEvent, remaining);
            if (wait == WAIT_OBJECT_0)
            {
                break;
            }
            if (wait != WAIT_TIMEOUT)
            {
                DWORD waitErr = GetLastError();
                CancelPendingIo(handle, overlapped);
                ThrowLastError(action, waitErr);
            }
            if (IsCancellationRequested())
            {
                CancelPendingIo(handle, overlapped);
                throw std::runtime_error("Discord IPC operation cancelled.");
            }
            if (GetTickCount64() >= deadline)
            {
                CancelPendingIo(handle, overlapped);
                throw std::runtime_error(std::string(action) + " timed out.");
            }
        }

        DWORD transferred = 0;
        if (!GetOverlappedResult(handle, &overlapped, &transferred, FALSE))
        {
            ThrowLastError(action, GetLastError());
        }
        return transferred;
    }

    void WriteExact(const void* data, DWORD size, DWORD timeoutMs)
    {
        const ULONGLONG deadline = GetTickCount64() + timeoutMs;
        const BYTE* bytes = static_cast<const BYTE*>(data);
        DWORD offset = 0;
        while (offset < size)
        {
            ThrowIfCancellationRequested();
            const DWORD remaining = RemainingTimeout(deadline);
            if (remaining == 0)
            {
                throw std::runtime_error("Discord IPC write timed out.");
            }

            OVERLAPPED overlapped = {};
            overlapped.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
            if (overlapped.hEvent == nullptr)
            {
                ThrowLastError("CreateEvent", GetLastError());
            }

            DWORD written = 0;
            BOOL ok = WriteFile(pipe_, bytes + offset, size - offset, &written, &overlapped);
            if (ok)
            {
                if (!GetOverlappedResult(pipe_, &overlapped, &written, FALSE))
                {
                    DWORD err = GetLastError();
                    CloseHandle(overlapped.hEvent);
                    ThrowLastError("Discord IPC write", err);
                }
            }
            else
            {
                DWORD err = GetLastError();
                if (err == ERROR_IO_PENDING)
                {
                    try
                    {
                        written = WaitForOverlapped(pipe_, overlapped, remaining, "Discord IPC write");
                    }
                    catch (...)
                    {
                        CloseHandle(overlapped.hEvent);
                        throw;
                    }
                }
                else
                {
                    CloseHandle(overlapped.hEvent);
                    ThrowLastError("Discord IPC write", err);
                }
            }

            CloseHandle(overlapped.hEvent);
            if (written == 0)
            {
                throw std::runtime_error("Discord IPC write transferred zero bytes.");
            }
            offset += written;
        }
    }

    void ReadExact(void* data, DWORD size, DWORD timeoutMs)
    {
        const ULONGLONG deadline = GetTickCount64() + timeoutMs;
        BYTE* bytes = static_cast<BYTE*>(data);
        DWORD offset = 0;
        while (offset < size)
        {
            ThrowIfCancellationRequested();
            const DWORD remaining = RemainingTimeout(deadline);
            if (remaining == 0)
            {
                throw std::runtime_error("Discord IPC read timed out.");
            }

            OVERLAPPED overlapped = {};
            overlapped.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
            if (overlapped.hEvent == nullptr)
            {
                ThrowLastError("CreateEvent", GetLastError());
            }

            DWORD read = 0;
            BOOL ok = ReadFile(pipe_, bytes + offset, size - offset, &read, &overlapped);
            if (ok)
            {
                if (!GetOverlappedResult(pipe_, &overlapped, &read, FALSE))
                {
                    DWORD err = GetLastError();
                    CloseHandle(overlapped.hEvent);
                    ThrowLastError("Discord IPC read", err);
                }
            }
            else
            {
                DWORD err = GetLastError();
                if (err == ERROR_IO_PENDING)
                {
                    try
                    {
                        read = WaitForOverlapped(pipe_, overlapped, remaining, "Discord IPC read");
                    }
                    catch (...)
                    {
                        CloseHandle(overlapped.hEvent);
                        throw;
                    }
                }
                else
                {
                    CloseHandle(overlapped.hEvent);
                    ThrowLastError("Discord IPC read", err);
                }
            }

            CloseHandle(overlapped.hEvent);
            if (read == 0)
            {
                throw std::runtime_error("Discord IPC pipe closed.");
            }
            offset += read;
        }
    }

    void SendRawFrame(uint32_t opcode, const std::string& payload, DWORD timeoutMs)
    {
        if (!IsConnected())
        {
            throw std::runtime_error("Discord IPC pipe is not connected.");
        }
        if (payload.size() > 1024 * 1024)
        {
            throw std::runtime_error(
                "Discord IPC outbound frame exceeds the 1 MiB safety limit.");
        }

        uint32_t header[2] = { opcode, static_cast<uint32_t>(payload.size()) };
        std::string frame;
        frame.resize(sizeof(header) + payload.size());
        std::memcpy(&frame[0], header, sizeof(header));
        if (!payload.empty())
        {
            std::memcpy(&frame[sizeof(header)], payload.data(), payload.size());
        }
        try
        {
            WriteExact(frame.data(), static_cast<DWORD>(frame.size()), timeoutMs);
        }
        catch (...)
        {
            Close();
            throw;
        }
    }

    void SendRawFrame(uint32_t opcode, const std::string& payload)
    {
        SendRawFrame(opcode, payload, static_cast<DWORD>(std::max(options_.responseTimeoutMs, 0)));
    }

    void SendFrame(uint32_t opcode, const std::string& payload)
    {
        SendRawFrame(opcode, payload);
        if (verbose_ && opcode == 1)
        {
            LogDebug(L"IPC send: " + SummarizeRpcPayload(payload));
        }
    }

    static DWORD RemainingTimeout(ULONGLONG deadline)
    {
        ULONGLONG now = GetTickCount64();
        if (now >= deadline)
        {
            return 0;
        }
        return static_cast<DWORD>(std::min<ULONGLONG>(deadline - now, MAXDWORD));
    }

    std::string ReadFrameUntil(ULONGLONG deadline)
    {
        try
        {
            for (;;)
            {
                ThrowIfCancellationRequested();
                DWORD remaining = RemainingTimeout(deadline);
                if (remaining == 0)
                {
                    throw std::runtime_error("Discord IPC read timed out.");
                }

                uint32_t header[2] = {};
                ReadExact(header, sizeof(header), remaining);
                uint32_t opcode = header[0];
                uint32_t length = header[1];
                if (length > 1024 * 1024)
                {
                    throw std::runtime_error("Invalid Discord IPC frame length.");
                }

                std::string payload(length, '\0');
                if (length > 0)
                {
                    ThrowIfCancellationRequested();
                    remaining = RemainingTimeout(deadline);
                    if (remaining == 0)
                    {
                        throw std::runtime_error("Discord IPC read timed out.");
                    }
                    ReadExact(payload.data(), length, remaining);
                }

                if (verbose_)
                {
                    LogDebug(L"IPC recv: " + SummarizeRpcPayload(payload));
                }

                if (opcode == 3)
                {
                    ThrowIfCancellationRequested();
                    remaining = RemainingTimeout(deadline);
                    if (remaining == 0)
                    {
                        throw std::runtime_error("Discord IPC read timed out.");
                    }
                    SendRawFrame(4, payload, remaining);
                    continue;
                }
                if (opcode == 4)
                {
                    continue;
                }
                if (opcode == 2)
                {
                    throw std::runtime_error("Discord IPC closed: " + WideToUtf8(SummarizeJson(payload)));
                }
                if (opcode != 1)
                {
                    throw std::runtime_error("Unexpected Discord IPC opcode.");
                }
                return payload;
            }
        }
        catch (...)
        {
            Close();
            throw;
        }
    }

    std::string ReadFrame(int timeoutMs)
    {
        DWORD timeout = static_cast<DWORD>(std::max(timeoutMs, 0));
        return ReadFrameUntil(GetTickCount64() + timeout);
    }

    std::string ReadResponseForNonce(const std::wstring& expectedNonce, int timeoutMs)
    {
        DWORD timeout = static_cast<DWORD>(std::max(timeoutMs, 0));
        ULONGLONG deadline = GetTickCount64() + timeout;
        for (;;)
        {
            ThrowIfCancellationRequested();
            if (RemainingTimeout(deadline) == 0)
            {
                throw std::runtime_error("Discord IPC read timed out.");
            }
            std::string response = ReadFrameUntil(deadline);
            std::wstring responseNonce;
            bool hasNonce = TryExtractJsonStringValue(response, "nonce", responseNonce);
            if (hasNonce && responseNonce == expectedNonce)
            {
                return response;
            }
            if ((!hasNonce || responseNonce.empty()) &&
                ExtractJsonStringValue(response, "evt") == L"ERROR")
            {
                return response;
            }

            if (verbose_)
            {
                LogDebug(L"Ignoring unrelated Discord IPC frame while waiting for nonce " +
                    expectedNonce + L": " + SummarizeRpcPayload(response));
            }
        }
    }

    static std::wstring SummarizeRpcPayload(const std::string& json)
    {
        std::wstring cmd = ExtractJsonStringValue(json, "cmd");
        std::wstring evt = ExtractJsonStringValue(json, "evt");
        std::wstring nonce = ExtractJsonStringValue(json, "nonce");
        std::wstring result;
        if (!cmd.empty())
        {
            result += L"cmd=" + cmd + L" ";
        }
        if (!evt.empty())
        {
            result += L"evt=" + evt + L" ";
        }
        if (!nonce.empty())
        {
            result += L"nonce=" + nonce + L" ";
        }
        result += L"bytes=" + std::to_wstring(json.size());
        return Trim(result);
    }

    static std::wstring SummarizeJson(const std::string& json)
    {
        std::wstring message = ExtractJsonStringValue(json, "message");
        if (!message.empty())
        {
            return message;
        }

        size_t keyPos = 0;
        size_t valueStart = 0;
        size_t valueEnd = 0;
        if (FindJsonFieldValue(json, "data", keyPos, valueStart, valueEnd) &&
            valueStart < json.size() &&
            json[valueStart] == '{')
        {
            message = ExtractJsonStringValue(json.substr(valueStart, valueEnd - valueStart), "message");
            if (!message.empty())
            {
                return message;
            }
        }

        return SummarizeRpcPayload(json);
    }

    static void ThrowIfError(const std::string& response)
    {
        if (ExtractJsonStringValue(response, "evt") == L"ERROR")
        {
            throw std::runtime_error("Discord IPC error: " + WideToUtf8(SummarizeJson(response)));
        }
    }
};
