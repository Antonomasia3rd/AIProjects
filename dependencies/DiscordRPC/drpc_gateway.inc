#include "gateway_identify.h"
#include "gateway_voice_state.h"
static bool JsonIntegerTokenRange(const std::string& json, size_t valueStart, size_t valueEnd, size_t& tokenStart, size_t& tokenEnd)
{
    tokenStart = valueStart;
    tokenEnd = valueEnd;
    while (tokenStart < tokenEnd && isspace(static_cast<unsigned char>(json[tokenStart])))
    {
        ++tokenStart;
    }
    while (tokenEnd > tokenStart && isspace(static_cast<unsigned char>(json[tokenEnd - 1])))
    {
        --tokenEnd;
    }
    if (tokenStart == tokenEnd)
    {
        return false;
    }

    size_t pos = tokenStart;
    if (json[pos] == '-')
    {
        ++pos;
        if (pos == tokenEnd)
        {
            return false;
        }
    }

    if (json[pos] == '0')
    {
        ++pos;
    }
    else if (json[pos] >= '1' && json[pos] <= '9')
    {
        do
        {
            ++pos;
        } while (pos < tokenEnd && isdigit(static_cast<unsigned char>(json[pos])));
    }
    else
    {
        return false;
    }

    return pos == tokenEnd;
}

static bool JsonTryParseIntegerToken(const std::string& json, size_t valueStart, size_t valueEnd, long long& value, size_t* tokenStartOut = nullptr, size_t* tokenEndOut = nullptr)
{
    size_t tokenStart = 0;
    size_t tokenEnd = 0;
    if (!JsonIntegerTokenRange(json, valueStart, valueEnd, tokenStart, tokenEnd))
    {
        return false;
    }

    try
    {
        size_t consumed = 0;
        long long parsed = std::stoll(json.substr(tokenStart, tokenEnd - tokenStart), &consumed, 10);
        if (consumed != tokenEnd - tokenStart)
        {
            return false;
        }
        value = parsed;
        if (tokenStartOut != nullptr)
        {
            *tokenStartOut = tokenStart;
        }
        if (tokenEndOut != nullptr)
        {
            *tokenEndOut = tokenEnd;
        }
        return true;
    }
    catch (const std::exception&)
    {
        return false;
    }
}

static bool JsonTryExtractInt(const std::string& json, const char* key, int& value)
{
    size_t keyPos = 0;
    size_t valueStart = 0;
    size_t valueEnd = 0;
    if (!FindJsonFieldValue(json, key, keyPos, valueStart, valueEnd))
    {
        return false;
    }

    long long parsed = 0;
    if (!JsonTryParseIntegerToken(json, valueStart, valueEnd, parsed) || parsed < INT_MIN || parsed > INT_MAX)
    {
        return false;
    }

    value = static_cast<int>(parsed);
    return true;
}

static int JsonExtractInt(const std::string& json, const char* key, int fallback = -1)
{
    int value = fallback;
    return JsonTryExtractInt(json, key, value) ? value : fallback;
}

static void RemoveGatewayUnsupportedInstanceField(std::string& activity)
{
    size_t keyPos = 0;
    size_t valueStart = 0;
    size_t valueEnd = 0;
    if (!FindJsonFieldValue(activity, "instance", keyPos, valueStart, valueEnd))
    {
        return;
    }

    size_t rawEnd = valueEnd;
    while (rawEnd > valueStart && isspace(static_cast<unsigned char>(activity[rawEnd - 1])))
    {
        --rawEnd;
    }
    if (activity.compare(valueStart, rawEnd - valueStart, "true") == 0)
    {
        RemoveJsonObjectMember(activity, keyPos, valueEnd);
    }
}

static void NormalizeGatewayTimestampUnits(std::string& activity)
{
    size_t keyPos = 0;
    size_t timestampsStart = 0;
    size_t timestampsEnd = 0;
    if (!FindJsonFieldValue(activity, "timestamps", keyPos, timestampsStart, timestampsEnd) ||
        timestampsStart >= activity.size() ||
        activity[timestampsStart] != '{')
    {
        return;
    }

    std::string timestamps = activity.substr(timestampsStart, timestampsEnd - timestampsStart);
    bool modified = false;
    for (const char* field : { "start", "end" })
    {
        size_t fieldKeyPos = 0;
        size_t valueStart = 0;
        size_t valueEnd = 0;
        if (!FindJsonFieldValue(timestamps, field, fieldKeyPos, valueStart, valueEnd))
        {
            continue;
        }

        long long value = 0;
        size_t tokenStart = 0;
        size_t tokenEnd = 0;
        if (!JsonTryParseIntegerToken(timestamps, valueStart, valueEnd, value, &tokenStart, &tokenEnd) || value <= 0)
        {
            continue;
        }

        if (value < 100000000000LL)
        {
            timestamps.replace(tokenStart, tokenEnd - tokenStart, std::to_string(value * 1000LL));
            modified = true;
        }
    }

    if (modified)
    {
        activity.replace(timestampsStart, timestampsEnd - timestampsStart, timestamps);
    }
}

static bool ExtractJsonEscapedStringField(const std::string& objectJson, const char* key, std::string& value)
{
    size_t keyPos = 0;
    size_t valueStart = 0;
    size_t valueEnd = 0;
    if (!FindJsonFieldValue(objectJson, key, keyPos, valueStart, valueEnd) ||
        valueStart >= objectJson.size() ||
        valueEnd <= valueStart + 1 ||
        objectJson[valueStart] != '"' ||
        objectJson[valueEnd - 1] != '"')
    {
        return false;
    }

    value = objectJson.substr(valueStart + 1, valueEnd - valueStart - 2);
    return true;
}

static void ConvertGatewayButtons(std::string& activity)
{
    size_t keyPos = 0;
    size_t valueStart = 0;
    size_t valueEnd = 0;
    if (!FindJsonFieldValue(activity, "buttons", keyPos, valueStart, valueEnd) || valueStart >= activity.size() || activity[valueStart] != '[')
    {
        return;
    }

    std::string arrayText = activity.substr(valueStart, valueEnd - valueStart);
    std::vector<std::string> labels;
    std::vector<std::string> urls;
    size_t pos = 1;
    while (pos < arrayText.size() && labels.size() < 2)
    {
        while (pos < arrayText.size() && (isspace(static_cast<unsigned char>(arrayText[pos])) || arrayText[pos] == ','))
        {
            ++pos;
        }
        if (pos >= arrayText.size() || arrayText[pos] == ']')
        {
            break;
        }
        if (arrayText[pos] != '{')
        {
            ++pos;
            continue;
        }

        size_t objectEnd = JsonValueEnd(arrayText, pos);
        if (objectEnd == std::string::npos)
        {
            break;
        }

        std::string objectJson = arrayText.substr(pos, objectEnd - pos);
        std::string label;
        std::string url;
        if (ExtractJsonEscapedStringField(objectJson, "label", label) &&
            ExtractJsonEscapedStringField(objectJson, "url", url))
        {
            labels.push_back(label);
            urls.push_back(url);
        }
        pos = objectEnd;
    }

    if (labels.empty())
    {
        return;
    }

    auto buildStringArray = [](const std::vector<std::string>& values) {
        std::string json = "[";
        for (size_t i = 0; i < values.size(); ++i)
        {
            if (i != 0)
            {
                json.push_back(',');
            }
            json.push_back('"');
            json += values[i];
            json.push_back('"');
        }
        json.push_back(']');
        return json;
    };

    std::string labelArray = buildStringArray(labels);
    std::string urlArray = buildStringArray(urls);
    activity.replace(valueStart, valueEnd - valueStart, labelArray);
    size_t metaKeyPos = 0;
    size_t metaValueStart = 0;
    size_t metaValueEnd = 0;
    if (!FindJsonFieldValue(activity, "metadata", metaKeyPos, metaValueStart, metaValueEnd))
    {
        activity.insert(valueStart + labelArray.size(), ",\"metadata\":{\"button_urls\":" + urlArray + "}");
    }
    else if (metaValueStart < metaValueEnd && metaValueEnd <= activity.size() &&
             activity[metaValueStart] == '{' && activity[metaValueEnd - 1] == '}')
    {
        std::string metadataObject = activity.substr(metaValueStart, metaValueEnd - metaValueStart);
        size_t urlsKeyPos = 0;
        size_t urlsValueStart = 0;
        size_t urlsValueEnd = 0;
        if (FindJsonFieldValue(metadataObject, "button_urls", urlsKeyPos, urlsValueStart, urlsValueEnd))
        {
            metadataObject.replace(urlsValueStart, urlsValueEnd - urlsValueStart, urlArray);
        }
        else
        {
            size_t innerPos = 1;
            while (innerPos + 1 < metadataObject.size() &&
                   isspace(static_cast<unsigned char>(metadataObject[innerPos])))
            {
                ++innerPos;
            }
            const std::string insertion = (innerPos + 1 < metadataObject.size() ? "," : "") +
                std::string("\"button_urls\":") + urlArray;
            metadataObject.insert(metadataObject.size() - 1, insertion);
        }
        activity.replace(metaValueStart, metaValueEnd - metaValueStart, metadataObject);
    }
    else if (metaValueStart < metaValueEnd && metaValueEnd <= activity.size())
    {
        activity.replace(metaValueStart, metaValueEnd - metaValueStart, "{\"button_urls\":" + urlArray + "}");
    }
}

struct WinHttpHandle
{
    HINTERNET handle = nullptr;

    WinHttpHandle() = default;
    explicit WinHttpHandle(HINTERNET value) : handle(value) {}
    ~WinHttpHandle()
    {
        Reset();
    }

    WinHttpHandle(const WinHttpHandle&) = delete;
    WinHttpHandle& operator=(const WinHttpHandle&) = delete;

    HINTERNET Get() const
    {
        return handle;
    }

    HINTERNET Release()
    {
        HINTERNET value = handle;
        handle = nullptr;
        return value;
    }

    void Reset(HINTERNET value = nullptr)
    {
        if (handle != nullptr)
        {
            WinHttpCloseHandle(handle);
        }
        handle = value;
    }
};

class DiscordGatewayClient
{
public:
    DiscordGatewayClient(
        std::wstring token,
        std::wstring clientId,
        bool verbose,
        GatewayOptions options,
        std::function<bool()> cancellationRequested,
        bool readerOnly=false,
        std::function<void(const std::string&)> observer={})
        : token_(std::move(token)),
          clientId_(std::move(clientId)),
          verbose_(verbose),
          options_(std::move(options)),
          cancellationRequested_(std::move(cancellationRequested)),
          readerOnly_(readerOnly),observer_(std::move(observer))
    {
    }

    ~DiscordGatewayClient()
    {
        Close();
        if(!token_.empty())SecureZeroMemory(&token_[0],token_.size()*sizeof(wchar_t));
    }

    bool AuthenticationFailed()const{return closeStatus_.load()==4004;}
    // True once the latest Connect sent IDENTIFY, i.e. attempted a login.
    bool IdentifySent()const{return identifySent_.load();}
    bool InitialPresenceSentInIdentify()const{return initialPresenceSentInIdentify_.load();}
    bool CanResume() const
    {
        std::lock_guard<std::mutex> lock(sessionMutex_);
        return !resumeSessionId_.empty() && lastSequence_.load() != LLONG_MIN;
    }

    bool IsConnected() const
    {
        std::lock_guard<std::mutex> lock(websocketMutex_);
        return connected_.load() && websocket_ != nullptr;
    }

    void Connect(const std::string& initialActivityJson, const std::wstring& initialStatus)
    {
        CloseInternal(true);
        const auto retainedSequence=lastSequence_.load();
        std::wstring savedSessionId;
        std::wstring savedResumeHost;
        INTERNET_PORT savedResumePort = INTERNET_DEFAULT_HTTPS_PORT;
        {
            std::lock_guard<std::mutex> lock(sessionMutex_);
            savedSessionId = resumeSessionId_;
            savedResumeHost = resumeGatewayHost_;
            savedResumePort = resumeGatewayPort_;
        }
        const bool resume = !savedSessionId.empty() && retainedSequence != LLONG_MIN;
        if (Trim(token_).empty())
        {
            throw std::runtime_error("Missing [general] token or token_protected for Discord Gateway.");
        }
        if (!readerOnly_)
        {
            const std::wstring trimmedClientId = Trim(clientId_);
            if (trimmedClientId.empty())
            {
                throw std::runtime_error("Missing [general] client_id for Discord Gateway.");
            }
            if (!IsValidDiscordApplicationId(trimmedClientId))
            {
                throw std::runtime_error("Invalid [general] client_id for Discord Gateway: must be 17 to 20 ASCII digits.");
            }
        }

        closing_ = false;
        lastConnectError_.clear();
        heartbeatIntervalMs_ = 0;
        identified_ = false;
        heartbeatAcked_ = true;
        pendingServerHeartbeats_ = 0;
        lastSequence_ = resume?retainedSequence:LLONG_MIN;
        closeStatus_=0;
        identifySent_ = false;
        initialPresenceSentInIdentify_ = false;
        reconnectRequested_ = false;
        invalidSessionReceived_ = false;
        invalidSessionResumable_ = false;

        struct ConnectCleanupGuard
        {
            DiscordGatewayClient* self = nullptr;
            bool clearResumeOnFailure = false;
            ~ConnectCleanupGuard()
            {
                if (self != nullptr)
                {
                    if (clearResumeOnFailure)
                    {
                        self->ClearResumeSession();
                    }
                    self->CloseInternal(!clearResumeOnFailure);
                }
            }
        } cleanupGuard{ this, false };

        session_ = OpenWinHttpSession(options_.browserUserAgent.c_str());
        if (session_ == nullptr)
        {
            ThrowWinHttp("WinHttpOpen");
        }

        if (!WinHttpSetTimeouts(
                session_,
                options_.connectTimeoutMs,
                options_.connectTimeoutMs,
                options_.sendTimeoutMs,
                options_.sendTimeoutMs))
        {
            ThrowWinHttp("WinHttpSetTimeouts(Gateway)");
        }

        const std::wstring connectHost = (resume && !savedResumeHost.empty()) ? savedResumeHost : L"gateway.discord.gg";
        const INTERNET_PORT connectPort = (resume && !savedResumeHost.empty()) ? savedResumePort : INTERNET_DEFAULT_HTTPS_PORT;
        connect_ = WinHttpConnect(session_, connectHost.c_str(), connectPort, 0);
        if (connect_ == nullptr)
        {
            ThrowWinHttp("WinHttpConnect");
        }

        request_ = WinHttpOpenRequest(
            connect_,
            L"GET",
            L"/?encoding=json&v=9",
            nullptr,
            WINHTTP_NO_REFERER,
            WINHTTP_DEFAULT_ACCEPT_TYPES,
            WINHTTP_FLAG_SECURE);
        if (request_ == nullptr)
        {
            ThrowWinHttp("WinHttpOpenRequest");
        }

        if (!WinHttpSetOption(request_, WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, nullptr, 0))
        {
            ThrowWinHttp("WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET");
        }

        LogInfo(L"Connecting to Discord Gateway...");
        RunCancellableWinHttpRequest(
            request_,
            [&](CancellableRequestHandle& req) {
                {
                    CancellableRequestCallGuard call(req);
                    if (call.handle == nullptr)
                    {
                        return;
                    }
                    if (!WinHttpSendRequest(call.handle, L"Origin: https://discord.com\r\n", static_cast<DWORD>(-1L), WINHTTP_NO_REQUEST_DATA, 0, 0, 0))
                    {
                        ThrowWinHttp("WinHttpSendRequest");
                    }
                }
                {
                    CancellableRequestCallGuard call(req);
                    if (call.handle == nullptr)
                    {
                        return;
                    }
                    if (!WinHttpReceiveResponse(call.handle, nullptr))
                    {
                        ThrowWinHttp("WinHttpReceiveResponse");
                    }
                }
            },
            [this]() { request_ = nullptr; },
            "Gateway connection cancelled.");

        DWORD receiveTimeoutMs = 0;
        if (!WinHttpSetOption(
                request_,
                WINHTTP_OPTION_RECEIVE_TIMEOUT,
                &receiveTimeoutMs,
                sizeof(receiveTimeoutMs)))
        {
            ThrowWinHttp("WINHTTP_OPTION_RECEIVE_TIMEOUT");
        }
        HINTERNET rawWebsocket = WinHttpWebSocketCompleteUpgrade(request_, 0);
        if (rawWebsocket == nullptr)
        {
            ThrowWinHttp("WinHttpWebSocketCompleteUpgrade");
        }
        DWORD closeTimeoutMs = static_cast<DWORD>(options_.closeTimeoutMs);
        if (!WinHttpSetOption(
                rawWebsocket,
                WINHTTP_OPTION_WEB_SOCKET_CLOSE_TIMEOUT,
                &closeTimeoutMs,
                sizeof(closeTimeoutMs)))
        {
            DWORD error = GetLastError();
            WinHttpCloseHandle(rawWebsocket);
            SetLastError(error);
            ThrowWinHttp("WINHTTP_OPTION_WEB_SOCKET_CLOSE_TIMEOUT");
        }
        {
            std::lock_guard<std::mutex> lock(websocketMutex_);
            websocket_ = std::make_shared<WebSocketHandle>(rawWebsocket);
        }
        WinHttpCloseHandle(request_);
        request_ = nullptr;

        connected_ = true;
        try
        {
            reader_ = std::thread([this]() { ReadLoop(); });
        }
        catch (...)
        {
            CloseInternal(true);
            cleanupGuard.self = nullptr;
            throw;
        }

        if (!WaitFor([this]() {
                return heartbeatIntervalMs_.load() > 0 || !connected_.load() || CancellationRequested();
            }, options_.helloTimeoutMs))
        {
            CloseInternal(true);
            cleanupGuard.self = nullptr;
            throw std::runtime_error("Did not receive Gateway HELLO before timeout.");
        }
        if (CancellationRequested())
        {
            CloseInternal(true);
            cleanupGuard.self = nullptr;
            throw std::runtime_error("Gateway connection cancelled.");
        }
        if (!connected_.load())
        {
            const std::wstring helloError = GetLastConnectError();
            CloseInternal(true);
            cleanupGuard.self = nullptr;
            throw std::runtime_error(helloError.empty() ? std::string("Gateway disconnected before HELLO.") : WideToUtf8(helloError));
        }
        cleanupGuard.clearResumeOnFailure = resume;

        try
        {
            if (resume) Resume(); else Identify(initialActivityJson, initialStatus);
        }
        catch (...)
        {
            if (resume) ClearResumeSession();
            Close();
            throw;
        }
        try
        {
            heartbeat_ = std::thread([this]() { HeartbeatLoop(); });
        }
        catch (...)
        {
            if (resume) ClearResumeSession();
            Close();
            throw;
        }

        if (!WaitFor([this]() {
                return identified_.load() || !GetLastConnectError().empty() || !connected_.load() || CancellationRequested();
            }, options_.readyTimeoutMs))
        {
            if (resume) ClearResumeSession();
            Close();
            throw std::runtime_error("Did not receive Gateway READY before timeout.");
        }
        if (CancellationRequested())
        {
            if (resume) ClearResumeSession();
            Close();
            throw std::runtime_error("Gateway connection cancelled.");
        }

        std::wstring authError = GetLastConnectError();
        if (!authError.empty())
        {
            const bool reconnectRequested = reconnectRequested_.load();
            const bool transientResumeInvalidSession = resume && invalidSessionReceived_.load();
            const bool keepResumeSession = reconnectRequested || (transientResumeInvalidSession && invalidSessionResumable_.load());
            if (resume && !keepResumeSession) ClearResumeSession();
            CloseInternal(keepResumeSession);
            cleanupGuard.self = nullptr;
            if (reconnectRequested || transientResumeInvalidSession)
            {
                throw std::runtime_error(WideToUtf8(L"Gateway reconnect required: " + authError));
            }
            throw std::runtime_error(WideToUtf8(L"Gateway authentication error: " + authError));
        }
        if (!identified_.load())
        {
            if (resume) ClearResumeSession();
            Close();
            throw std::runtime_error("Gateway disconnected before READY.");
        }

        cleanupGuard.self = nullptr;
        LogInfo(L"Connected to Discord Gateway and identified.");
    }

    void SetPresence(const std::string& activityJson, const std::wstring& status)
    {
        if(readerOnly_)throw std::runtime_error("A Discord account reader cannot write presence.");
        if (!IsConnected())
        {
            throw std::runtime_error("Gateway is not connected.");
        }

        if (ActivityNeedsAssetIdLookup(activityJson))
        {
            FetchAssetIds(clientId_);
        }
        if (CancellationRequested())
        {
            throw std::runtime_error("Gateway operation cancelled.");
        }
        std::string data = BuildPresenceData(activityJson, status);
        if (verbose_)
        {
            LogDebug(L"Sending Gateway presence: " + SummarizeGatewayData(data));
        }
        SendPayload(3, data);
        LogInfo(L"Presence updated via Discord Gateway. Status=" + NormalizeStatus(status));
    }

    void SendVoiceStateUpdate(const std::wstring& guildId, const std::wstring& channelId, bool selfMute, bool selfDeaf)
    {
        if (!IsConnected()) {
            throw std::runtime_error("Discord Gateway is not connected.");
        }
        const std::wstring cleanGuild = Trim(guildId);
        const std::wstring cleanChannel = Trim(channelId);
        if (!aip::discord::IsDiscordSnowflake(cleanGuild)) {
            throw std::runtime_error("Invalid Discord guild ID for voice state update.");
        }
        if (!cleanChannel.empty() && !aip::discord::IsDiscordSnowflake(cleanChannel)) {
            throw std::runtime_error("Invalid Discord voice channel ID for voice state update.");
        }
        const std::string payload = aip::discord::BuildVoiceStateUpdatePayloadJson(
            WideToUtf8(cleanGuild), WideToUtf8(cleanChannel), selfMute, selfDeaf);
        SendText(payload);
    }

    void LeaveVoiceChannel(const std::wstring& guildId)
    {
        if (!IsConnected()) return;
        const std::wstring cleanGuild = Trim(guildId);
        if (!aip::discord::IsDiscordSnowflake(cleanGuild)) return;
        try {
            SendText(aip::discord::BuildVoiceStateLeavePayloadJson(WideToUtf8(cleanGuild)));
        } catch (...) {
        }
    }

    void RequestVoiceChannelInfo(const std::wstring& guildId)
    {
        if (!IsConnected()) return;
        const std::wstring cleanGuild = Trim(guildId);
        if (!aip::discord::IsDiscordSnowflake(cleanGuild)) return;
        try {
            SendText(aip::discord::BuildRequestChannelInfoPayloadJson(WideToUtf8(cleanGuild)));
        } catch (...) {
        }
    }

    void ClearPresence(const std::wstring& status)
    {
        if(readerOnly_)return;
        if (!IsConnected())
        {
            return;
        }
        try
        {
            std::string data = "{";
            bool first = true;
            std::wstring normalized = NormalizeStatus(status);
            if (normalized == L"idle")
            {
                JsonFieldNumber(data, first, "since", static_cast<long long>(std::time(nullptr)) * 1000LL);
            }
            else
            {
                JsonFieldRaw(data, first, "since", "null");
            }
            JsonFieldRaw(data, first, "activities", "[]");
            JsonFieldString(data, first, "status", normalized);
            JsonFieldBool(data, first, "afk", normalized == L"idle");
            data.push_back('}');
            SendPayload(3, data);
        }
        catch (const std::exception&)
        {
        }
    }

    void Close()
    {
        CloseInternal(false);
    }

    std::wstring ConnectedAccountName() const
    {
        std::lock_guard<std::mutex> lock(sessionMutex_);
        return connectedAccountName_;
    }

    void SetTrackedVoiceTarget(const std::wstring& guildId, const std::wstring& channelId)
    {
        std::lock_guard<std::mutex> lock(sessionMutex_);
        voiceTracker_.SetTarget(guildId, channelId);
    }

    std::wstring TrackedVoiceChannelName() const
    {
        std::lock_guard<std::mutex> lock(sessionMutex_);
        return voiceTracker_.channelName;
    }

    std::wstring TrackedVoiceGuildName() const
    {
        std::lock_guard<std::mutex> lock(sessionMutex_);
        return voiceTracker_.guildName;
    }

    int TrackedVoiceMemberCount(bool selfVoiceActive) const
    {
        std::lock_guard<std::mutex> lock(sessionMutex_);
        return voiceTracker_.MemberCount(selfVoiceActive, connectedUserId_);
    }

    std::int64_t TrackedVoiceConnectedAtUtc() const
    {
        std::lock_guard<std::mutex> lock(sessionMutex_);
        return voiceTracker_.selfConnectedAtUtc;
    }

    std::int64_t TrackedVoiceChannelStartUtc() const
    {
        std::lock_guard<std::mutex> lock(sessionMutex_);
        return voiceTracker_.channelVoiceStartUtc;
    }

private:
    void CloseInternal(bool preserveResume)
    {
        closing_ = true;
        connected_ = false;
        identified_ = false;
        heartbeatIntervalMs_ = 0;
        heartbeatAcked_ = true;
        pendingServerHeartbeats_ = 0;

        // Do not call WinHttpWebSocketClose concurrently with a blocking
        // WinHttpWebSocketReceive on the reader thread. Send the close frame
        // with WinHttpWebSocketShutdown under sendMutex_, then abortively
        // close the handle to unblock the reader before joining worker threads.
        const bool sentCloseFrame = AbortSocket(!preserveResume && !CancellationRequested());

        if (reader_.joinable() && reader_.get_id() != std::this_thread::get_id())
        {
            reader_.join();
        }
        if (heartbeat_.joinable() && heartbeat_.get_id() != std::this_thread::get_id())
        {
            heartbeat_.join();
        }

        if (!preserveResume && sentCloseFrame)
        {
            // WinHttpWebSocketShutdown sends close status 1000, which invalidates
            // the Discord Gateway session so subsequent Connect() must not RESUME.
            ClearResumeSession();
        }

        if (request_ != nullptr)
        {
            WinHttpCloseHandle(request_);
            request_ = nullptr;
        }
        if (connect_ != nullptr)
        {
            WinHttpCloseHandle(connect_);
            connect_ = nullptr;
        }
        if (session_ != nullptr)
        {
            WinHttpCloseHandle(session_);
            session_ = nullptr;
        }
    }

    struct WebSocketHandle
    {
        std::mutex stateMutex;
        std::condition_variable callsDrained;
        HINTERNET handle = nullptr;
        size_t activeCalls = 0;
        bool aborted = false;
        bool closePending = false;
        bool closed = false;

        explicit WebSocketHandle(HINTERNET value) : handle(value) {}
        ~WebSocketHandle()
        {
            AbortClose();
        }

        WebSocketHandle(const WebSocketHandle&) = delete;
        WebSocketHandle& operator=(const WebSocketHandle&) = delete;

        HINTERNET BeginCall()
        {
            std::lock_guard<std::mutex> lock(stateMutex);
            if (aborted || closePending || closed || handle == nullptr)
            {
                return nullptr;
            }
            ++activeCalls;
            return handle;
        }

        void EndCall()
        {
            HINTERNET toClose = nullptr;
            {
                std::lock_guard<std::mutex> lock(stateMutex);
                if (activeCalls > 0)
                {
                    --activeCalls;
                }
                if (activeCalls == 0)
                {
                    if (closePending && !closed && handle != nullptr)
                    {
                        closed = true;
                        toClose = handle;
                        handle = nullptr;
                    }
                    callsDrained.notify_all();
                }
            }
            if (toClose != nullptr)
            {
                WinHttpCloseHandle(toClose);
            }
        }

        bool Shutdown()
        {
            HINTERNET h = nullptr;
            {
                std::lock_guard<std::mutex> lock(stateMutex);
                if (aborted || closePending || closed || handle == nullptr)
                {
                    aborted = true;
                    return false;
                }
                aborted = true;
                h = handle;
                ++activeCalls;
            }
            const DWORD status = WinHttpWebSocketShutdown(h, WINHTTP_WEB_SOCKET_SUCCESS_CLOSE_STATUS, nullptr, 0);
            EndCall();
            return status == ERROR_SUCCESS;
        }

        void AbortClose(DWORD drainWaitMs = 250)
        {
            HINTERNET toClose = nullptr;
            {
                std::unique_lock<std::mutex> lock(stateMutex);
                aborted = true;
                closePending = true;
                if (activeCalls > 0 && !closed && drainWaitMs > 0)
                {
                    callsDrained.wait_for(
                        lock,
                        std::chrono::milliseconds(drainWaitMs),
                        [this]() { return activeCalls == 0 || closed; });
                }
                if (!closed && handle != nullptr)
                {
                    closed = true;
                    toClose = handle;
                    handle = nullptr;
                }
            }
            if (toClose != nullptr)
            {
                WinHttpCloseHandle(toClose);
            }
        }
    };

    struct WebSocketCallGuard
    {
        std::shared_ptr<WebSocketHandle> owner;
        HINTERNET handle = nullptr;

        explicit WebSocketCallGuard(std::shared_ptr<WebSocketHandle> target)
            : owner(std::move(target)),
              handle(owner ? owner->BeginCall() : nullptr)
        {
        }

        ~WebSocketCallGuard()
        {
            if (owner && handle != nullptr)
            {
                owner->EndCall();
            }
        }

        WebSocketCallGuard(const WebSocketCallGuard&) = delete;
        WebSocketCallGuard& operator=(const WebSocketCallGuard&) = delete;
    };

    struct SensitiveStringWiper
    {
        std::string& value;
        explicit SensitiveStringWiper(std::string& target) : value(target) {}
        ~SensitiveStringWiper() noexcept
        {
            if (!value.empty())
            {
                SecureZeroMemory(&value[0], value.size());
            }
        }
        SensitiveStringWiper(const SensitiveStringWiper&) = delete;
        SensitiveStringWiper& operator=(const SensitiveStringWiper&) = delete;
    };

    HINTERNET session_ = nullptr;
    HINTERNET connect_ = nullptr;
    HINTERNET request_ = nullptr;
    std::shared_ptr<WebSocketHandle> websocket_;
    std::wstring token_;
    std::wstring clientId_;
    bool verbose_ = false;
    GatewayOptions options_;
    std::function<bool()> cancellationRequested_;
    bool readerOnly_=false;
    std::function<void(const std::string&)> observer_;
    std::wstring resumeSessionId_;
    std::wstring resumeGatewayHost_;
    INTERNET_PORT resumeGatewayPort_ = INTERNET_DEFAULT_HTTPS_PORT;
    std::wstring connectedAccountName_;
    std::wstring connectedUserId_;
    aip::discord::GatewayVoiceTracker voiceTracker_;
    std::atomic<unsigned> closeStatus_{0};
    std::atomic<bool> identifySent_{ false };
    std::atomic<bool> initialPresenceSentInIdentify_{ false };
    std::atomic<bool> reconnectRequested_{ false };
    std::atomic<bool> invalidSessionReceived_{ false };
    std::atomic<bool> invalidSessionResumable_{ false };
    mutable std::mutex websocketMutex_;
    mutable std::mutex sendMutex_;
    std::mutex errorMutex_;
    mutable std::mutex sessionMutex_;
    std::thread reader_;
    std::thread heartbeat_;
    std::atomic<bool> closing_{ false };
    std::atomic<bool> connected_{ false };
    std::atomic<bool> identified_{ false };
    std::atomic<bool> heartbeatAcked_{ true };
    std::atomic<int> pendingServerHeartbeats_{ 0 };
    std::atomic<int> heartbeatIntervalMs_{ 0 };
    std::atomic<long long> lastSequence_{ LLONG_MIN };
    std::wstring lastConnectError_;
    std::map<std::wstring, std::wstring, std::less<>> assetIdCache_;
    std::wstring cachedAssetApplicationId_;
    ULONGLONG assetFetchRetryAfterMs_ = 0;
    unsigned assetFetchFailures_ = 0;

    template <typename Predicate>
    static bool WaitFor(Predicate predicate, int timeoutMs)
    {
        ULONGLONG start = GetTickCount64();
        while (!predicate())
        {
            if (GetTickCount64() - start >= static_cast<ULONGLONG>(timeoutMs))
            {
                return predicate();
            }
            Sleep(50);
        }
        return true;
    }

    bool CancellationRequested() const
    {
        return cancellationRequested_ && cancellationRequested_();
    }

    struct CancellableRequestHandle
    {
        std::mutex stateMutex;
        HINTERNET handle = nullptr;
        size_t activeCalls = 0;
        bool cancelled = false;
        bool closePending = false;
        bool closed = false;

        explicit CancellableRequestHandle(HINTERNET value) : handle(value) {}

        CancellableRequestHandle(const CancellableRequestHandle&) = delete;
        CancellableRequestHandle& operator=(const CancellableRequestHandle&) = delete;

        HINTERNET BeginCall()
        {
            std::lock_guard<std::mutex> lock(stateMutex);
            if (cancelled || closePending || closed || handle == nullptr)
            {
                return nullptr;
            }
            ++activeCalls;
            return handle;
        }

        void EndCall()
        {
            HINTERNET toClose = nullptr;
            {
                std::lock_guard<std::mutex> lock(stateMutex);
                if (activeCalls > 0)
                {
                    --activeCalls;
                }
                if (activeCalls == 0)
                {
                    if (closePending && !closed && handle != nullptr)
                    {
                        closed = true;
                        toClose = handle;
                        handle = nullptr;
                    }
                }
            }
            if (toClose != nullptr)
            {
                WinHttpCloseHandle(toClose);
            }
        }

        void CancelClose()
        {
            HINTERNET toClose = nullptr;
            {
                std::lock_guard<std::mutex> lock(stateMutex);
                cancelled = true;
                closePending = true;
                // Never close a synchronous WinHTTP handle while a call is in flight;
                // the last EndCall() closes it once activeCalls drains to 0.
                if (activeCalls == 0 && !closed && handle != nullptr)
                {
                    closed = true;
                    toClose = handle;
                    handle = nullptr;
                }
            }
            if (toClose != nullptr)
            {
                WinHttpCloseHandle(toClose);
            }
        }

        bool WasCancelled()
        {
            std::lock_guard<std::mutex> lock(stateMutex);
            return cancelled;
        }

        bool WasClosed()
        {
            std::lock_guard<std::mutex> lock(stateMutex);
            return closed;
        }
    };

    struct CancellableRequestCallGuard
    {
        CancellableRequestHandle& owner;
        HINTERNET handle = nullptr;

        explicit CancellableRequestCallGuard(CancellableRequestHandle& target)
            : owner(target),
              handle(target.BeginCall())
        {
        }

        ~CancellableRequestCallGuard()
        {
            if (handle != nullptr)
            {
                owner.EndCall();
            }
        }

        CancellableRequestCallGuard(const CancellableRequestCallGuard&) = delete;
        CancellableRequestCallGuard& operator=(const CancellableRequestCallGuard&) = delete;
    };

    static bool IsValidDiscordApplicationId(const std::wstring& value)
    {
        if (value.size() < 17 || value.size() > 20)
        {
            return false;
        }
        return std::all_of(value.begin(), value.end(), [](wchar_t c) {
            return c >= L'0' && c <= L'9';
        });
    }

    static HINTERNET OpenWinHttpSession(const wchar_t* userAgent)
    {
        HINTERNET session = WinHttpOpen(
            userAgent,
            WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
            WINHTTP_NO_PROXY_NAME,
            WINHTTP_NO_PROXY_BYPASS,
            0);
        // Automatic-proxy mode was added in Windows 8.1; fall back to
        // default-proxy mode on systems that reject it with ERROR_INVALID_PARAMETER.
        if (session == nullptr && GetLastError() == ERROR_INVALID_PARAMETER)
        {
            session = WinHttpOpen(
                userAgent,
                WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                WINHTTP_NO_PROXY_NAME,
                WINHTTP_NO_PROXY_BYPASS,
                0);
        }
        if (session == nullptr)
        {
            return nullptr;
        }
#ifndef WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3
        constexpr DWORD kTls13Flag = 0x00002000;
#else
        constexpr DWORD kTls13Flag = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3;
#endif
        DWORD secureProtocols = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2 | kTls13Flag;
        if (!WinHttpSetOption(session, WINHTTP_OPTION_SECURE_PROTOCOLS, &secureProtocols, sizeof(secureProtocols)))
        {
            secureProtocols = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
            if (!WinHttpSetOption(session, WINHTTP_OPTION_SECURE_PROTOCOLS, &secureProtocols, sizeof(secureProtocols)))
            {
                const DWORD err = GetLastError();
                WinHttpCloseHandle(session);
                SetLastError(err);
                return nullptr;
            }
        }
        return session;
    }

    static bool TryParseResumeGatewayUrl(const std::wstring& url, std::wstring& hostOut, INTERNET_PORT& portOut)
    {
        hostOut.clear();
        portOut = INTERNET_DEFAULT_HTTPS_PORT;
        if (url.size() < 18 || url.size() > 512)
        {
            return false;
        }
        for (wchar_t c : url)
        {
            if (c < 0x20 || c == 0x7f)
            {
                return false;
            }
        }
        std::wstring prefix = url.substr(0, 6);
        for (wchar_t& c : prefix)
        {
            if (c >= L'A' && c <= L'Z') c = static_cast<wchar_t>(c - L'A' + L'a');
        }
        if (prefix != L"wss://")
        {
            return false;
        }
        const size_t authorityStart = 6;
        const size_t delim = url.find_first_of(L"/?#", authorityStart);
        const std::wstring authority = delim == std::wstring::npos
            ? url.substr(authorityStart)
            : url.substr(authorityStart, delim - authorityStart);
        if (delim != std::wstring::npos && url.substr(delim) != L"/")
        {
            return false;
        }
        if (authority.empty() || authority.find(L'@') != std::wstring::npos)
        {
            return false;
        }
        std::wstring host = authority;
        INTERNET_PORT port = INTERNET_DEFAULT_HTTPS_PORT;
        const size_t colon = authority.rfind(L':');
        if (colon != std::wstring::npos)
        {
            host = authority.substr(0, colon);
            const std::wstring portText = authority.substr(colon + 1);
            if (portText.empty() || portText.size() > 5)
            {
                return false;
            }
            unsigned long parsedPort = 0;
            for (wchar_t c : portText)
            {
                if (c < L'0' || c > L'9') return false;
                parsedPort = parsedPort * 10 + static_cast<unsigned long>(c - L'0');
            }
            if (parsedPort == 0 || parsedPort > 65535)
            {
                return false;
            }
            port = static_cast<INTERNET_PORT>(parsedPort);
        }
        for (wchar_t& c : host)
        {
            if (c >= L'A' && c <= L'Z') c = static_cast<wchar_t>(c - L'A' + L'a');
            if (!((c >= L'a' && c <= L'z') || (c >= L'0' && c <= L'9') || c == L'-' || c == L'.'))
            {
                return false;
            }
        }
        constexpr wchar_t kSuffix[] = L".discord.gg";
        constexpr size_t kSuffixLen = 11;
        if (host.size() <= kSuffixLen ||
            host.front() == L'.' || host.front() == L'-' ||
            host.back() == L'.' || host.back() == L'-' ||
            host.find(L"..") != std::wstring::npos ||
            host.compare(host.size() - kSuffixLen, kSuffixLen, kSuffix) != 0)
        {
            return false;
        }
        hostOut = std::move(host);
        portOut = port;
        return true;
    }

    template <typename Operation, typename ClearOwner>
    void RunCancellableWinHttpRequest(
        HINTERNET request,
        Operation operation,
        ClearOwner clearOwner,
        const char* cancellationMessage)
    {
        if (CancellationRequested())
        {
            WinHttpCloseHandle(request);
            clearOwner();
            throw std::runtime_error(cancellationMessage);
        }

        HANDLE completed = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (completed == nullptr)
        {
            throw std::runtime_error(WideToUtf8(L"CreateEvent failed: " + GetLastErrorText(GetLastError())));
        }

        CancellableRequestHandle requestHandle(request);
        std::thread cancellationThread;
        try
        {
            cancellationThread = std::thread([&]() {
                while (WaitForSingleObject(completed, 50) == WAIT_TIMEOUT)
                {
                    if (!CancellationRequested())
                    {
                        continue;
                    }
                    requestHandle.CancelClose();
                    return;
                }
            });
        }
        catch (...)
        {
            CloseHandle(completed);
            throw;
        }

        std::exception_ptr failure;
        try
        {
            operation(requestHandle);
        }
        catch (...)
        {
            failure = std::current_exception();
        }

        SetEvent(completed);
        cancellationThread.join();
        CloseHandle(completed);

        if (requestHandle.WasClosed())
        {
            clearOwner();
        }
        if (requestHandle.WasCancelled() || CancellationRequested())
        {
            if (!requestHandle.WasClosed())
            {
                requestHandle.CancelClose();
                clearOwner();
            }
            throw std::runtime_error(cancellationMessage);
        }
        if (failure)
        {
            std::rethrow_exception(failure);
        }
    }

    static void ThrowWinHttp(const char* action)
    {
        DWORD error = GetLastError();
        throw std::runtime_error(WideToUtf8(Utf8ToWide(action) + L" failed: " + GetLastErrorText(error)));
    }

    void SetLastConnectError(const std::wstring& value)
    {
        std::lock_guard<std::mutex> lock(errorMutex_);
        lastConnectError_ = value;
    }

    std::wstring GetLastConnectError()
    {
        std::lock_guard<std::mutex> lock(errorMutex_);
        return lastConnectError_;
    }

    void Identify(const std::string& initialActivityJson, const std::wstring& initialStatus)
    {
        if (!readerOnly_ && !clientId_.empty() && ActivityNeedsAssetIdLookup(initialActivityJson))
        {
            FetchAssetIds(clientId_);
        }

        const std::wstring browserName = options_.browser.empty() ? L"Discord Client" : options_.browser;
        const bool isDesktopClient = EqualsI(browserName, L"Discord Client");
        std::string properties = "{";
        bool propFirst = true;
        JsonFieldString(properties, propFirst, "os", L"Windows");
        JsonFieldString(properties, propFirst, "browser", browserName);
        JsonFieldString(properties, propFirst, "device", L"");
        JsonFieldString(properties, propFirst, "system_locale", options_.systemLocale);
        JsonFieldString(properties, propFirst, "browser_user_agent", options_.browserUserAgent);
        JsonFieldString(properties, propFirst, "browser_version", options_.browserVersion);
        JsonFieldString(properties, propFirst, "os_version", options_.osVersion);
        if (!isDesktopClient)
        {
            JsonFieldString(properties, propFirst, "referrer", L"");
            JsonFieldString(properties, propFirst, "referring_domain", L"");
            JsonFieldString(properties, propFirst, "referrer_current", L"");
            JsonFieldString(properties, propFirst, "referring_domain_current", L"");
        }
        JsonFieldString(properties, propFirst, "release_channel", options_.releaseChannel);
        JsonFieldNumber(properties, propFirst, "client_build_number", options_.clientBuildNumber);
        if (isDesktopClient)
        {
            JsonFieldString(properties, propFirst, "os_arch", L"x64");
            JsonFieldString(properties, propFirst, "app_arch", L"x64");
            JsonFieldRaw(properties, propFirst, "has_client_mods", "false");
        }
        JsonFieldRaw(properties, propFirst, "client_event_source", "null");
        properties.push_back('}');

        std::string clientState =
            "{\"guild_versions\":{},"
            "\"highest_last_message_id\":\"0\","
            "\"read_state_version\":0,"
            "\"user_guild_settings_version\":-1,"
            "\"user_settings_version\":-1,"
            "\"private_channels_version\":\"0\","
            "\"api_code_version\":0}";

        bool includedInitialPresence = !readerOnly_;
        std::string data=aip::discord::BuildGatewayIdentifyBody(token_,properties,clientState,options_.capabilities,
            readerOnly_?std::string{}:BuildPresenceData(initialActivityJson,initialStatus),readerOnly_);
        SensitiveStringWiper dataWiper{ data };
        if (!readerOnly_ && data.size() + 14 > 4096)
        {
            LogInfo(L"Gateway IDENTIFY payload with initial presence exceeds 4096 bytes; omitting initial presence.");
            includedInitialPresence = false;
            std::string trimmed = aip::discord::BuildGatewayIdentifyBody(token_, properties, clientState, options_.capabilities, std::string{}, true);
            data.swap(trimmed);
            SensitiveStringWiper trimmedWiper{ trimmed };
        }

        identifySent_ = true; // counted even if the send fails part-way
        initialPresenceSentInIdentify_ = includedInitialPresence;
        SendPayload(2, data);
        LogInfo(L"Gateway IDENTIFY sent.");
    }

    bool AbortSocket(bool sendCloseFrame)
    {
        bool sentCloseFrame = false;
        std::shared_ptr<WebSocketHandle> ws;
        if (sendCloseFrame)
        {
            // Only send a graceful close frame if no outgoing send is currently
            // stalled inside sendMutex_; otherwise abort immediately to unblock it.
            std::unique_lock<std::mutex> sendLock(sendMutex_, std::try_to_lock);
            {
                std::lock_guard<std::mutex> wsLock(websocketMutex_);
                ws = std::move(websocket_);
            }
            if (ws && sendLock.owns_lock())
            {
                sentCloseFrame = ws->Shutdown();
            }
        }
        else
        {
            std::lock_guard<std::mutex> wsLock(websocketMutex_);
            ws = std::move(websocket_);
        }
        if (ws)
        {
            ws->AbortClose();
        }
        return sentCloseFrame;
    }

    void Resume()
    {
        std::wstring sessionId;
        {
            std::lock_guard<std::mutex> lock(sessionMutex_);
            sessionId = resumeSessionId_;
        }
        std::string data = "{"; SensitiveStringWiper dataWiper{ data };
        bool first = true; JsonFieldString(data, first, "token", token_);
        JsonFieldString(data, first, "session_id", sessionId); JsonFieldNumber(data, first, "seq", lastSequence_.load()); data += '}';
        SendPayload(6, data); LogInfo(L"Gateway resume requested.");
    }

    std::string BuildPresenceData(const std::string& activityJson, const std::wstring& status)
    {
        std::wstring normalized = NormalizeStatus(status);
        std::string gatewayActivity = BuildGatewayActivity(activityJson);

        std::string data = "{";
        bool first = true;
        if (normalized == L"idle")
        {
            JsonFieldNumber(data, first, "since", static_cast<long long>(std::time(nullptr)) * 1000LL);
        }
        else
        {
            JsonFieldRaw(data, first, "since", "null");
        }
        JsonFieldRaw(data, first, "activities", "[" + gatewayActivity + "]");
        JsonFieldString(data, first, "status", normalized);
        JsonFieldBool(data, first, "afk", normalized == L"idle");
        data.push_back('}');
        return data;
    }

    std::string BuildGatewayActivity(const std::string& ipcActivityJson)
    {
        std::string activity = ipcActivityJson;
        RemoveGatewayUnsupportedInstanceField(activity);
        NormalizeGatewayTimestampUnits(activity);
        ConvertGatewayButtons(activity);
        ResolveGatewayAssets(activity);

        size_t keyPos = 0;
        size_t valueStart = 0;
        size_t valueEnd = 0;
        if (!FindJsonFieldValue(activity, "application_id", keyPos, valueStart, valueEnd))
        {
            if (activity.empty() || activity.front() != '{')
            {
                LogError(L"Gateway activity JSON was not an object; rebuilding a minimal activity object.");
                activity = "{}";
            }
            size_t nextNonSpace = 1;
            while (nextNonSpace < activity.size() &&
                   isspace(static_cast<unsigned char>(activity[nextNonSpace])))
            {
                ++nextNonSpace;
            }
            const bool emptyObject = nextNonSpace < activity.size() && activity[nextNonSpace] == '}';
            activity.insert(1, "\"application_id\":" + JsonEscape(clientId_) + (emptyObject ? "" : ","));
        }
        return activity;
    }

    void ResolveGatewayAssets(std::string& activity)
    {
        size_t keyPos = 0;
        size_t valueStart = 0;
        size_t valueEnd = 0;
        if (!FindJsonFieldValue(activity, "assets", keyPos, valueStart, valueEnd) || valueStart >= activity.size() || activity[valueStart] != '{')
        {
            return;
        }

        std::string assets = activity.substr(valueStart, valueEnd - valueStart);
        ResolveAssetField(assets, "large_image");
        ResolveAssetField(assets, "small_image");
        activity.replace(valueStart, valueEnd - valueStart, assets);
    }

    void ResolveAssetField(std::string& assets, const char* key)
    {
        size_t keyPos = 0;
        size_t valueStart = 0;
        size_t valueEnd = 0;
        if (!FindJsonFieldValue(assets, key, keyPos, valueStart, valueEnd) || valueStart >= assets.size() || assets[valueStart] != '"')
        {
            return;
        }

        std::wstring decoded;
        if (!DecodeJsonStringRange(assets, valueStart, valueEnd, decoded) ||
            StartsWithI(decoded, L"http://") ||
            StartsWithI(decoded, L"https://") ||
            StartsWithI(decoded, L"mp:"))
        {
            return;
        }

        auto found = assetIdCache_.find(decoded);
        if (found == assetIdCache_.end())
        {
            return;
        }

        std::string replacement = JsonEscape(found->second);
        assets.replace(valueStart, valueEnd - valueStart, replacement);
    }

    void SendPayload(int op, const std::string& dataJson)
    {
        std::string payload = "{";
        SensitiveStringWiper payloadWiper{ payload };
        bool first = true;
        JsonFieldNumber(payload, first, "op", op);
        JsonFieldRaw(payload, first, "d", dataJson);
        payload.push_back('}');
        SendText(payload);

        if (verbose_)
        {
            LogDebug(L"Gateway send: op=" + std::to_wstring(op) + L" bytes=" + std::to_wstring(payload.size()));
        }
    }

    void SendText(const std::string& json, bool honorForegroundCancel = true)
    {
        static constexpr size_t kMaxGatewayPayloadBytes = 4096;
        if (json.size() > kMaxGatewayPayloadBytes)
        {
            throw std::runtime_error(
                "Gateway payload exceeds Discord's 4096-byte limit (" +
                std::to_string(json.size()) + " bytes).");
        }

        if (honorForegroundCancel ? CancellationRequested() : closing_.load())
        {
            throw std::runtime_error("Gateway operation cancelled.");
        }

        std::lock_guard<std::mutex> lock(sendMutex_);
        std::shared_ptr<WebSocketHandle> ws;
        {
            std::lock_guard<std::mutex> wsLock(websocketMutex_);
            if (connected_.load())
            {
                ws = websocket_;
            }
        }
        if (!ws)
        {
            throw std::runtime_error("Gateway WebSocket is not connected.");
        }
        WebSocketCallGuard call(ws);
        if (call.handle == nullptr)
        {
            throw std::runtime_error("Gateway WebSocket is not connected.");
        }

        HANDLE completed = nullptr;
        std::thread cancellationThread;
        std::atomic<bool> cancelledByWatcher{ false };
        const bool needWatcher = (honorForegroundCancel && cancellationRequested_) || !honorForegroundCancel;
        if (needWatcher)
        {
            completed = CreateEventW(nullptr, TRUE, FALSE, nullptr);
            if (completed != nullptr)
            {
                try
                {
                    cancellationThread = std::thread([this, ws, completed, honorForegroundCancel, &cancelledByWatcher]() {
                        while (WaitForSingleObject(completed, 50) == WAIT_TIMEOUT)
                        {
                            const bool shouldAbort = honorForegroundCancel ? CancellationRequested() : closing_.load();
                            if (!shouldAbort)
                            {
                                continue;
                            }
                            cancelledByWatcher.store(true);
                            connected_ = false;
                            ws->AbortClose(0);
                            return;
                        }
                    });
                }
                catch (...)
                {
                    CloseHandle(completed);
                    completed = nullptr;
                }
            }
        }

        DWORD result = WinHttpWebSocketSend(
            call.handle,
            WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE,
            const_cast<char*>(json.data()),
            static_cast<DWORD>(json.size()));

        if (completed != nullptr)
        {
            SetEvent(completed);
            if (cancellationThread.joinable())
            {
                cancellationThread.join();
            }
            CloseHandle(completed);
        }

        if (cancelledByWatcher.load())
        {
            connected_ = false;
            ws->AbortClose(0);
            throw std::runtime_error("Gateway operation cancelled.");
        }
        if (result != ERROR_SUCCESS)
        {
            throw std::runtime_error(WideToUtf8(L"Gateway send failed: " + GetLastErrorText(result)));
        }
        if (honorForegroundCancel ? CancellationRequested() : closing_.load())
        {
            throw std::runtime_error("Gateway operation cancelled.");
        }
    }

    void SendHeartbeat(bool periodic = true)
    {
        if (periodic)
        {
            heartbeatAcked_ = false;
        }
        else
        {
            pendingServerHeartbeats_.fetch_add(1);
        }
        std::string payload = "{";
        bool first = true;
        JsonFieldNumber(payload, first, "op", 1);
        const auto seq = lastSequence_.load();
        if (seq == LLONG_MIN)
        {
            JsonFieldRaw(payload, first, "d", "null");
        }
        else
        {
            JsonFieldNumber(payload, first, "d", seq);
        }
        payload.push_back('}');
        SendText(payload, false);
        if (verbose_)
        {
            LogDebug(L"Gateway heartbeat sent.");
        }
    }

    void HeartbeatLoop()
    {
        int interval = heartbeatIntervalMs_.load();
        if (interval <= 0)
        {
            interval = 41250;
        }

        std::random_device seed;
        std::mt19937 random(seed());
        std::uniform_int_distribution<int> initialDelay(0, std::max(interval - 1, 0));
        int remaining = initialDelay(random);

        auto nextHeartbeat = std::chrono::steady_clock::now() + std::chrono::milliseconds(remaining);
        while (connected_.load())
        {
            while (connected_.load())
            {
                const auto now = std::chrono::steady_clock::now();
                if (now >= nextHeartbeat)
                {
                    break;
                }
                const auto leftMs = std::chrono::duration_cast<std::chrono::milliseconds>(nextHeartbeat - now).count();
                const DWORD slice = static_cast<DWORD>(std::min<long long>(std::max<long long>(leftMs, 1), 250));
                Sleep(slice);
            }
            if (!connected_.load())
            {
                break;
            }
            if (!heartbeatAcked_.load())
            {
                LogError(L"Gateway heartbeat ACK not received; reconnecting.");
                connected_ = false;
                AbortSocket(false);
                break;
            }
            try
            {
                SendHeartbeat();
            }
            catch (const std::exception& ex)
            {
                if (connected_.load())
                {
                    LogError(L"Gateway heartbeat failed: " + Utf8ToWide(ex.what()));
                }
                connected_ = false;
                AbortSocket(false);
                break;
            }
            interval = heartbeatIntervalMs_.load();
            const int nextInterval = interval > 0 ? interval : 41250;
            nextHeartbeat = std::chrono::steady_clock::now() + std::chrono::milliseconds(nextInterval);
        }
    }

    void ReadLoop()
    {
        try
        {
            // A personal account's READY measured 9.55 MiB on 2026-11-29 (its
            // guild list alone 8.9 MiB). The cap only bounds memory against a
            // malformed or runaway stream.
            static constexpr size_t kMaxGatewayInboundPayloadBytes = 64 * 1024 * 1024;
            std::vector<char> buffer(65536);
            while (connected_.load())
            {
                std::string message;
                for (;;)
                {
                    std::shared_ptr<WebSocketHandle> ws;
                    {
                        std::lock_guard<std::mutex> lock(websocketMutex_);
                        ws = websocket_;
                    }
                    DWORD bytesRead = 0;
                    WINHTTP_WEB_SOCKET_BUFFER_TYPE type = WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE;
                    DWORD result = ERROR_INVALID_HANDLE;
                    {
                        WebSocketCallGuard receiveCall(ws);
                        if (receiveCall.handle == nullptr)
                        {
                            connected_ = false;
                            return;
                        }
                        result = WinHttpWebSocketReceive(
                            receiveCall.handle,
                            buffer.data(),
                            static_cast<DWORD>(buffer.size()),
                            &bytesRead,
                            &type);
                    }
                    if (result != ERROR_SUCCESS)
                    {
                        if (connected_.load())
                        {
                            LogError(L"Gateway receive failed: " + GetLastErrorText(result));
                        }
                        connected_ = false;
                        AbortSocket(false);
                        return;
                    }

                    if (type == WINHTTP_WEB_SOCKET_CLOSE_BUFFER_TYPE)
                    {
                        USHORT closeStatus = 0;
                        char reason[256] = {};
                        DWORD reasonLength = 0;
                        DWORD closeResult = ERROR_INVALID_HANDLE;
                        {
                            WebSocketCallGuard closeQueryCall(ws);
                            closeResult = closeQueryCall.handle != nullptr
                                ? WinHttpWebSocketQueryCloseStatus(
                                    closeQueryCall.handle,
                                    &closeStatus,
                                    reason,
                                    static_cast<DWORD>(sizeof(reason) - 1),
                                    &reasonLength)
                                : ERROR_INVALID_HANDLE;
                        }
                        std::wstring closeText = L"Gateway websocket closed.";
                        if (closeResult == ERROR_SUCCESS)
                        {
                            reason[std::min<DWORD>(reasonLength, static_cast<DWORD>(sizeof(reason) - 1))] = '\0';
                            closeText += L" Status=" + std::to_wstring(closeStatus);
                            // Close text is server controlled; expose only the
                            // code rather than private payload fragments.
                            closeStatus_=closeStatus;
                            if (IsNonResumableCloseCode(closeStatus))
                            {
                                ClearResumeSession();
                            }
                            if (closeStatus == 4004)
                            {
                                SetLastConnectError(L"4004 Authentication failed. Check [general] token or token_protected.");
                            }
                            else if (closeStatus != 0)
                            {
                                SetLastConnectError(L"Gateway websocket closed (status " + std::to_wstring(closeStatus) + L").");
                            }
                        }
                        LogError(closeText);
                        connected_ = false;
                        AbortSocket(false);
                        return;
                    }

                    if (type == WINHTTP_WEB_SOCKET_BINARY_FRAGMENT_BUFFER_TYPE ||
                        type == WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE)
                    {
                        LogError(L"Gateway received unsupported binary WebSocket frame; closing connection.");
                        connected_ = false;
                        AbortSocket(false);
                        return;
                    }

                    if (bytesRead > 0)
                    {
                        if (message.size() >
                            kMaxGatewayInboundPayloadBytes - bytesRead)
                        {
                            AbortSocket(false);
                            throw std::runtime_error(
                                "Gateway inbound payload exceeds the 64 MiB safety limit.");
                        }
                        message.append(buffer.data(), buffer.data() + bytesRead);
                    }

                    if (type == WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE)
                    {
                        break;
                    }
                }

                if (verbose_)
                {
                    LogDebug(L"Gateway recv: " + SummarizeGatewayPayload(message));
                }
                HandleMessage(message);
            }
        }
        catch (const std::exception& ex)
        {
            if (connected_.load())
            {
                LogError(L"Gateway read error: " + Utf8ToWide(ex.what()));
            }
            AbortSocket(false);
        }

        connected_ = false;
        LogInfo(L"Gateway reader exited.");
    }

    void HandleMessage(const std::string& json)
    {
        int op = JsonExtractInt(json, "op");
        long long seq=0;size_t sequenceKey=0,sequenceStart=0,sequenceEnd=0;
        if (FindJsonFieldValue(json,"s",sequenceKey,sequenceStart,sequenceEnd)&&JsonTryParseIntegerToken(json,sequenceStart,sequenceEnd,seq)&&seq>=0)
        {
            lastSequence_ = seq;
        }

        if (op == 10)
        {
            // The interval is nested in "d"; a lookup on the whole payload
            // never finds it, and the client then never sends IDENTIFY.
            const int interval = aip::discord::GatewayHelloHeartbeatIntervalMs(json);
            if (interval <= 0)
            {
                SetLastConnectError(L"Gateway HELLO had no usable heartbeat_interval.");
                connected_ = false;
                AbortSocket(false);
                return;
            }
            heartbeatIntervalMs_ = interval;
            LogInfo(L"Gateway HELLO received. Heartbeat interval: " + std::to_wstring(interval) + L"ms.");
            return;
        }

        if (op == 11)
        {
            int expected = pendingServerHeartbeats_.load();
            while (expected > 0 && !pendingServerHeartbeats_.compare_exchange_weak(expected, expected - 1)) {}
            // Any op 11 ACK proves the gateway is alive; clear heartbeatAcked_ even if an op 1 interleaved.
            heartbeatAcked_ = true;
            if (verbose_)
            {
                LogDebug(L"Gateway heartbeat ACK received.");
            }
            return;
        }

        if (op == 1)
        {
            try
            {
                SendHeartbeat(false);
            }
            catch (const std::exception& ex)
            {
                std::wstring message =
                    L"Gateway-requested heartbeat failed: " + Utf8ToWide(ex.what());
                SetLastConnectError(message);
                LogError(message);
                connected_ = false;
                AbortSocket(false);
            }
            return;
        }

        if (op == 9)
        {
            bool resumable = false;
            size_t dataKey = 0, dataStart = 0, dataEnd = 0;
            if (FindJsonFieldValue(json, "d", dataKey, dataStart, dataEnd))
            {
                std::string token = json.substr(dataStart, dataEnd - dataStart);
                const size_t first = token.find_first_not_of(" \t\r\n");
                const size_t last = token.find_last_not_of(" \t\r\n");
                if (first != std::string::npos)
                {
                    token = token.substr(first, last - first + 1);
                }
                resumable = (token == "true");
            }
            invalidSessionReceived_ = true;
            invalidSessionResumable_ = resumable;
            if (!resumable)
            {
                ClearResumeSession();
            }
            SetLastConnectError(resumable
                ? L"Invalid Gateway session (resumable)."
                : L"Invalid Gateway session.");
            connected_ = false;
            AbortSocket(false);
            if(observer_)observer_(json);
            return;
        }
        if(op==7){reconnectRequested_=true;SetLastConnectError(L"Discord requested a Gateway reconnect.");connected_=false;AbortSocket(false);if(observer_)observer_(json);
            return;
        }

        if (op == 0)
        {
            std::wstring eventName;
            bool eventNamePresent = TryExtractJsonStringValue(json, "t", eventName);
            if (eventNamePresent && eventName == L"READY")
            {
                size_t dataKey=0,dataStart=0,dataEnd=0;std::wstring sessionId;
                if (FindJsonFieldValue(json, "d", dataKey, dataStart, dataEnd))
                {
                    std::wstring accountName;
                    std::wstring userId;
                    size_t userStart = 0, userEnd = 0;
                    if (aip::discord::voice_json_detail::FindObjectFieldInRange(json, dataStart, dataEnd, "user", userStart, userEnd) &&
                        userStart < userEnd && json[userStart] == '{')
                    {
                        const std::string userJson = json.substr(userStart, userEnd - userStart);
                        accountName = FormatDiscordUserDisplayName(userJson);
                        TryExtractJsonStringValue(userJson, "id", userId);
                    }
                    std::wstring resumeUrl;
                    std::wstring validatedHost;
                    INTERNET_PORT validatedPort = INTERNET_DEFAULT_HTTPS_PORT;
                    const bool validSession =
                        aip::discord::voice_json_detail::TryExtractStringInRange(json, dataStart, dataEnd, "session_id", sessionId) &&
                        !sessionId.empty() && sessionId.size() <= 256 &&
                        std::none_of(sessionId.begin(), sessionId.end(), [](wchar_t c) { return c < 0x20 || c == 0x7f; });
                    if (validSession &&
                        aip::discord::voice_json_detail::TryExtractStringInRange(json, dataStart, dataEnd, "resume_gateway_url", resumeUrl))
                    {
                        TryParseResumeGatewayUrl(resumeUrl, validatedHost, validatedPort);
                    }
                    {
                        std::lock_guard<std::mutex> lock(sessionMutex_);
                        if (validSession)
                        {
                            resumeSessionId_ = std::move(sessionId);
                            resumeGatewayHost_ = std::move(validatedHost);
                            resumeGatewayPort_ = validatedPort;
                        }
                        if (!accountName.empty())
                        {
                            connectedAccountName_ = std::move(accountName);
                        }
                        if (!userId.empty())
                        {
                            connectedUserId_ = std::move(userId);
                            voiceTracker_.SetSelfUserId(connectedUserId_);
                        }
                        voiceTracker_.ApplyDispatchEvent(eventName, json, dataStart, dataEnd);
                    }
                }
                identified_ = true;
                LogInfo(readerOnly_?L"Gateway account reader READY.":L"Gateway READY received. Presence is now live.");
            }
            else if (eventNamePresent && eventName == L"RESUMED")
            {
                identified_ = true;
                LogInfo(L"Gateway RESUMED.");
            }
            else if (eventNamePresent &&
                (eventName == L"READY_SUPPLEMENTAL" ||
                 eventName == L"GUILD_CREATE" ||
                 eventName == L"CHANNEL_CREATE" ||
                 eventName == L"CHANNEL_UPDATE" ||
                 eventName == L"CHANNEL_INFO" ||
                 eventName == L"VOICE_CHANNEL_START_TIME_UPDATE" ||
                 eventName == L"VOICE_STATE_UPDATE" ||
                 eventName == L"PASSIVE_UPDATE_V1" ||
                 eventName == L"PASSIVE_UPDATE_V2"))
            {
                size_t dataKey = 0, dataStart = 0, dataEnd = 0;
                if (FindJsonFieldValue(json, "d", dataKey, dataStart, dataEnd))
                {
                    std::lock_guard<std::mutex> lock(sessionMutex_);
                    voiceTracker_.ApplyDispatchEvent(eventName, json, dataStart, dataEnd);
                }
                if (verbose_)
                {
                    LogDebug(L"Gateway dispatch: " + eventName);
                }
            }
            else if (verbose_ && eventNamePresent && eventName == L"SESSIONS_REPLACE")
            {
                LogDebug(L"Gateway SESSIONS_REPLACE received.");
            }
            else if (verbose_ && eventNamePresent && !eventName.empty())
            {
                LogDebug(L"Gateway dispatch: " + eventName);
            }
            if(observer_)observer_(json);
        }
    }

    static bool IsNonResumableCloseCode(USHORT code)
    {
        return code == 1000 || code == 1001 || code == 4004 || code == 4007 ||
            code == 4009 || (code >= 4010 && code <= 4014);
    }

    void ClearResumeSession()
    {
        {
            std::lock_guard<std::mutex> lock(sessionMutex_);
            resumeSessionId_.clear();
            resumeGatewayHost_.clear();
            resumeGatewayPort_ = INTERNET_DEFAULT_HTTPS_PORT;
            connectedAccountName_.clear();
            connectedUserId_.clear();
            voiceTracker_.SetSelfUserId(L"");
            voiceTracker_.Reset();
        }
        lastSequence_ = LLONG_MIN;
    }

    static std::wstring SummarizeGatewayPayload(const std::string& json)
    {
        int op = JsonExtractInt(json, "op");
        std::wstring eventName = ExtractJsonStringValue(json, "t");
        std::wstring summary = L"op=" + std::to_wstring(op);
        if (!eventName.empty())
        {
            summary += L" t=" + eventName;
        }
        summary += L" bytes=" + std::to_wstring(json.size());
        return summary;
    }

    static std::wstring SummarizeGatewayData(const std::string& json)
    {
        return L"bytes=" + std::to_wstring(json.size()) + L" status=" + ExtractJsonStringValue(json, "status");
    }

    static bool AssetFieldNeedsIdLookup(const std::string& assets, const char* key)
    {
        size_t keyPos = 0;
        size_t valueStart = 0;
        size_t valueEnd = 0;
        if (!FindJsonFieldValue(assets, key, keyPos, valueStart, valueEnd) || valueStart >= assets.size() || assets[valueStart] != '"')
        {
            return false;
        }

        std::wstring decoded;
        if (!DecodeJsonStringRange(assets, valueStart, valueEnd, decoded) || decoded.empty() ||
            StartsWithI(decoded, L"http://") ||
            StartsWithI(decoded, L"https://") ||
            StartsWithI(decoded, L"mp:"))
        {
            return false;
        }
        return true;
    }

    static bool ActivityNeedsAssetIdLookup(const std::string& activityJson)
    {
        size_t keyPos = 0;
        size_t valueStart = 0;
        size_t valueEnd = 0;
        if (!FindJsonFieldValue(activityJson, "assets", keyPos, valueStart, valueEnd) ||
            valueStart >= activityJson.size() ||
            activityJson[valueStart] != '{')
        {
            return false;
        }

        const std::string assets = activityJson.substr(valueStart, valueEnd - valueStart);
        return AssetFieldNeedsIdLookup(assets, "large_image") || AssetFieldNeedsIdLookup(assets, "small_image");
    }

    void RecordAssetFetchFailure()
    {
        const unsigned shift = std::min<unsigned>(assetFetchFailures_, 4u);
        const ULONGLONG backoffMs = std::min<ULONGLONG>(30000ULL << shift, 300000ULL);
        assetFetchRetryAfterMs_ = GetTickCount64() + backoffMs;
        if (assetFetchFailures_ < 4u)
        {
            ++assetFetchFailures_;
        }
    }

    void FetchAssetIds(const std::wstring& applicationId)
    {
        const std::wstring trimmedId = Trim(applicationId);
        if (trimmedId.empty() || cachedAssetApplicationId_ == trimmedId)
        {
            return;
        }
        if (!IsValidDiscordApplicationId(trimmedId))
        {
            LogError(L"Invalid Discord application ID for Gateway asset lookup; skipping asset fetch.");
            return;
        }
        if (assetFetchRetryAfterMs_ != 0 && GetTickCount64() < assetFetchRetryAfterMs_)
        {
            return;
        }

        try
        {
            std::wstring path = L"/api/v10/oauth2/applications/" + trimmedId + L"/assets";
            std::string response = HttpGetDiscord(path, options_.assetFetchUserAgent, options_.assetFetchTimeoutMs);
            assetIdCache_.clear();

            size_t search = 0;
            while (search < response.size() && isspace(static_cast<unsigned char>(response[search])))
            {
                ++search;
            }
            if (search >= response.size() || response[search] != '[')
            {
                RecordAssetFetchFailure();
                LogError(L"Gateway asset ID response was not a JSON array; asset IDs were not cached for application " + applicationId + L".");
                return;
            }
            ++search;

            bool parsedArray = false;
            bool malformedArray = false;
            for (;;)
            {
                while (search < response.size() && (isspace(static_cast<unsigned char>(response[search])) || response[search] == ','))
                {
                    ++search;
                }
                if (search >= response.size())
                {
                    malformedArray = true;
                    break;
                }
                if (response[search] == ']')
                {
                    parsedArray = true;
                    break;
                }
                if (response[search] != '{')
                {
                    malformedArray = true;
                    break;
                }

                size_t objStart = search;
                size_t objEnd = JsonValueEnd(response, objStart);
                if (objEnd == std::string::npos)
                {
                    malformedArray = true;
                    break;
                }

                std::string entry = response.substr(objStart, objEnd - objStart);
                std::wstring assetId;
                std::wstring assetName;
                if (TryExtractJsonStringValue(entry, "id", assetId) &&
                    TryExtractJsonStringValue(entry, "name", assetName) &&
                    !assetId.empty() &&
                    !assetName.empty())
                {
                    assetIdCache_[assetName] = assetId;
                }
                search = objEnd;
            }

            if (!parsedArray || malformedArray)
            {
                assetIdCache_.clear();
                RecordAssetFetchFailure();
                LogError(L"Gateway asset ID response could not be parsed completely; asset IDs were not cached for application " + applicationId + L".");
                return;
            }

            cachedAssetApplicationId_ = trimmedId;
            assetFetchRetryAfterMs_ = 0;
            assetFetchFailures_ = 0;
            LogInfo(L"Gateway asset IDs cached: " + std::to_wstring(assetIdCache_.size()) + L" asset(s) for application " + trimmedId + L".");
        }
        catch (const std::exception& ex)
        {
            if (CancellationRequested())
            {
                throw;
            }
            RecordAssetFetchFailure();
            LogError(L"Could not fetch Gateway asset IDs for application " + applicationId + L": " + Utf8ToWide(ex.what()));
        }
    }

    std::string HttpGetDiscord(const std::wstring& path, const std::wstring& userAgent, int timeoutMs)
    {
        HINTERNET session = OpenWinHttpSession(
            userAgent.empty() ? L"DiscordRPC" : userAgent.c_str());
        if (session == nullptr)
        {
            ThrowWinHttp("WinHttpOpen");
        }
        WinHttpHandle closeSession(session);

        if (!WinHttpSetTimeouts(
                session,
                timeoutMs,
                timeoutMs,
                timeoutMs,
                timeoutMs))
        {
            ThrowWinHttp("WinHttpSetTimeouts(asset request)");
        }
        HINTERNET connect = WinHttpConnect(session, L"discord.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
        if (connect == nullptr)
        {
            ThrowWinHttp("WinHttpConnect");
        }
        WinHttpHandle closeConnect(connect);

        HINTERNET request = WinHttpOpenRequest(
            connect,
            L"GET",
            path.c_str(),
            nullptr,
            WINHTTP_NO_REFERER,
            WINHTTP_DEFAULT_ACCEPT_TYPES,
            WINHTTP_FLAG_SECURE);
        if (request == nullptr)
        {
            ThrowWinHttp("WinHttpOpenRequest");
        }
        WinHttpHandle closeRequest(request);

        std::string response;
        RunCancellableWinHttpRequest(
            request,
            [&](CancellableRequestHandle& req) {
                {
                    CancellableRequestCallGuard call(req);
                    if (call.handle == nullptr)
                    {
                        return;
                    }
                    if (!WinHttpSendRequest(call.handle, L"Origin: https://discord.com\r\n", static_cast<DWORD>(-1L), WINHTTP_NO_REQUEST_DATA, 0, 0, 0))
                    {
                        ThrowWinHttp("WinHttpSendRequest");
                    }
                }
                {
                    CancellableRequestCallGuard call(req);
                    if (call.handle == nullptr)
                    {
                        return;
                    }
                    if (!WinHttpReceiveResponse(call.handle, nullptr))
                    {
                        ThrowWinHttp("WinHttpReceiveResponse");
                    }
                }

                DWORD status = 0;
                DWORD statusSize = sizeof(status);
                {
                    CancellableRequestCallGuard call(req);
                    if (call.handle == nullptr)
                    {
                        return;
                    }
                    if (!WinHttpQueryHeaders(call.handle, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize, WINHTTP_NO_HEADER_INDEX))
                    {
                        ThrowWinHttp("WinHttpQueryHeaders");
                    }
                }
                if (status < 200 || status >= 300)
                {
                    throw std::runtime_error("Discord asset API returned HTTP " + std::to_string(status) + ".");
                }

                for (;;)
                {
                    DWORD available = 0;
                    {
                        CancellableRequestCallGuard call(req);
                        if (call.handle == nullptr)
                        {
                            return;
                        }
                        if (!WinHttpQueryDataAvailable(call.handle, &available))
                        {
                            ThrowWinHttp("WinHttpQueryDataAvailable");
                        }
                    }
                    if (available == 0)
                    {
                        break;
                    }

                    static constexpr size_t kMaxAssetResponseBytes =
                        4 * 1024 * 1024;
                    if (available > kMaxAssetResponseBytes ||
                        response.size() > kMaxAssetResponseBytes - available)
                    {
                        throw std::runtime_error(
                            "Discord asset response exceeds the 4 MiB safety limit.");
                    }
                    std::string chunk(available, '\0');
                    DWORD read = 0;
                    {
                        CancellableRequestCallGuard call(req);
                        if (call.handle == nullptr)
                        {
                            return;
                        }
                        if (!WinHttpReadData(call.handle, chunk.data(), available, &read))
                        {
                            ThrowWinHttp("WinHttpReadData");
                        }
                    }
                    chunk.resize(read);
                    response += chunk;
                }
            },
            [&]() { closeRequest.Release(); },
            "Discord asset request cancelled.");
        return response;
    }
};
