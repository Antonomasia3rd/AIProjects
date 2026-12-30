#include "service.h"
#include "profile_edit.h"
#include "service_cancel.h"
#include "gateway_login_pacer.h"
#define AIP_DISCORD_ENGINE_CONTEXT
#include "drpc_environment.inc"
#include <condition_variable>
#include <chrono>

static thread_local const aip::discord::Options* g_embeddedOptions = nullptr;
#include "drpc_types.inc"
#include "drpc_core.inc"
#include "drpc_config_defaults.inc"
#include "drpc_presence.inc"
#include "drpc_ipc.inc"
#include "drpc_gateway.inc"

namespace aip { namespace discord {
bool ResolveConfiguredToken(const std::wstring& plaintext, const std::wstring& protectedValue,
    const CredentialDecoder& decoder, std::wstring& token, std::wstring& error) {
    token.clear(); error.clear();
    const auto protectedToken = aip::Trim(protectedValue);
    if (!protectedToken.empty()) {
        if (!decoder) { error = L"A protected Discord token could not be decoded."; return false; }
        try { token = aip::Trim(decoder(protectedToken)); }
        catch (...) { error = L"A protected Discord token could not be decoded."; return false; }
        if (token.empty()) { error = L"A protected Discord token decoded to an empty value."; return false; }
        return true;
    }
    token = aip::Trim(plaintext);
    if (token.empty()) { error = L"No Discord token is configured."; return false; }
    return true;
}
std::vector<ProfileOptionDescriptor> ProfileOptions() {
    std::vector<ProfileOptionDescriptor> options;
    const std::vector<std::wstring> sections = {L"general", L"censor_map", L"large_time_ranges", L"small_time_ranges", L"large_assets", L"small_assets", L"layout", L"buttons", L"afk", L"ipc", L"gateway"};
    for (const auto& value : kDefaults) {
        if (std::find(sections.begin(), sections.end(), value.section) == sections.end()) continue;
        ProfileOptionDescriptor option;
        option.section = value.section; option.key = value.key; option.label = option.section + L"." + option.key; option.defaultValue = value.value;
        const auto integer = [&](int minimum, int maximum) { option.kind = ProfileOptionKind::Integer; option.minimum = minimum; option.maximum = maximum; };
        if ((option.section == L"general" && option.key == L"window_title_detection_enabled") ||
            (option.section == L"censor_map" && option.key == L"apply_pattern_on_raw") || option.section == L"layout" ||
            (option.section == L"afk" && option.key == L"show_idle_time") || (option.section == L"gateway" && option.key == L"supported")) option.kind = ProfileOptionKind::Boolean;
        else if (option.section == L"general" && option.key == L"activity_type") option.kind = ProfileOptionKind::ActivityType;
        else if (option.section == L"general" && option.key == L"client_id") option.kind = ProfileOptionKind::ClientId;
        else if (option.section == L"general" && option.key == L"token_protected") option.kind = ProfileOptionKind::OpaqueSecret;
        else if (option.section == L"general" && option.key == L"update_interval") { integer(1, 86400); option.hostCadence = true; }
        else if (option.section == L"general" && option.key == L"transport_mode") { option.kind = ProfileOptionKind::Enumeration; option.choices = {L"ipc", L"gateway", L"auto"}; }
        else if (option.section == L"general" && option.key == L"status") { option.kind = ProfileOptionKind::Enumeration; option.choices = {L"online", L"idle", L"dnd", L"invisible"}; }
        else if (option.section == L"large_time_ranges" || option.section == L"small_time_ranges") integer(0, 24);
        else if (option.section == L"afk" && option.key == L"idle_threshold") integer(0, 86400);
        else if (option.section == L"ipc") integer(option.key == L"connect_timeout_ms" ? 50 : 250, option.key == L"connect_timeout_ms" ? 30000 : 120000);
        else if (option.section == L"gateway") {
            if (option.key == L"client_build_number") integer(1, INT_MAX);
            else if (option.key == L"capabilities") integer(0, INT_MAX);
            else if (option.key == L"close_timeout_ms") integer(0, 30000);
            else if (option.key.size() >= 11 && option.key.substr(option.key.size() - 11) == L"_timeout_ms") integer(1000, option.key == L"ready_timeout_ms" ? 180000 : 120000);
        }
        options.push_back(std::move(option));
    }
    ProfileOptionDescriptor legacy;
    legacy.section = L"general"; legacy.key = L"token"; legacy.label = L"general.token (private input only)"; legacy.kind = ProfileOptionKind::SecretText;
    options.push_back(std::move(legacy));
    return options;
}
bool ValidateProfileFieldGrammar(const std::wstring& section, const std::wstring& key, const std::wstring& value, std::wstring& error) {
    error.clear();
    if (section != L"censor_map") return true;
    if (key == L"rule_order") {
        std::vector<std::wstring> unknown;
        ParseCensorRuleOrder(value, &unknown);
        if (!unknown.empty()) { error = L"Censor rule order contains an unknown rule kind."; return false; }
    } else if (key == L"full_replace" || key == L"word_replace" || key == L"pattern_replace") {
        const auto rules = ParseReplacementRules(value);
        if (!Trim(value).empty() && rules.empty()) { error = L"Censor replacement rules require a source and replacement separator."; return false; }
        if (key == L"pattern_replace") {
            try { for (const auto& rule : rules) { const std::wregex pattern(rule.first, std::regex_constants::icase); (void)pattern; } }
            catch (...) { error = L"A censor regular expression is invalid (value not shown)."; return false; }
        }
    }
    return true;
}
namespace {
class ActualTransport final : public Transport {
    CancellationRelay cancellation_; // Outlives client cleanup; callbacks also retain its state.
    std::unique_ptr<DiscordIpcClient> ipc_;
    std::unique_ptr<DiscordGatewayClient> gateway_;
    GatewayLoginPacer* pacer_ = nullptr; // Owned by the service worker and outlives this transport.
    bool autoGatewayPrepared_ = false;
    bool gatewayPresencePrepared_ = false;
    bool voiceActive_ = false;
    std::wstring voiceGuildId_;
    std::wstring voiceChannelId_;
    std::wstring voiceChannelInfoGuildId_;
    bool voiceSelfMute_ = true;
    bool voiceSelfDeaf_ = true;
    std::int64_t voiceConnectedAtUtc_ = 0;
    std::string preparedActivity_;
    std::wstring preparedStatus_;
    struct TokenWiper {
        std::wstring& value;
        ~TokenWiper() {
            if (!value.empty()) SecureZeroMemory(&value[0], value.size() * sizeof(wchar_t));
        }
    };
    static std::wstring ClientId() {
        const auto client = Trim(IniReadS(L"general", L"client_id", L""));
        if (client.empty()) throw std::runtime_error("Missing [general] client_id.");
        return client;
    }
    bool WantVoiceIdle() const {
        return g_embeddedOptions && g_embeddedOptions->voiceIdleEnabled &&
            IsDiscordSnowflake(g_embeddedOptions->voiceIdleGuildId) &&
            IsDiscordSnowflake(g_embeddedOptions->voiceIdleChannelId);
    }
    bool ConnectGateway(const std::wstring& client, const std::string& activity, const std::wstring& status, bool keepIpc = false, bool forceVoiceOnly = false) {
        if (!keepIpc) ipc_.reset();
        if(!g_embeddedOptions||!g_embeddedOptions->experimentalGatewayAcknowledged)
            throw std::runtime_error("Review the experimental personal-account warning before using Discord Gateway. No personal-token connection was started.");
        if (!IniReadB(L"gateway", L"supported", true)) throw std::runtime_error("Gateway transport is disabled in the profile.");
        if (gateway_ && gateway_->IsConnected()) return false;
        // Only full IDENTIFY logins consume the login pacer; a RESUME reuses
        // the existing session without a fresh IDENTIFY/READY burst.
        const bool willResume = gateway_ && gateway_->CanResume();
        if (pacer_) {
            const auto now = std::chrono::steady_clock::now();
            if (pacer_->CredentialRejected()) throw std::runtime_error(pacer_->PausedText({}));
            if (!willResume) {
                pacer_->ConnectionClosed(now);
                std::chrono::steady_clock::duration wait{};
                if (!pacer_->MayLogIn(now, wait)) throw std::runtime_error(pacer_->PausedText(wait));
            }
        }
        // Credentials are never resolved in preview mode or by injected
        // transports. No migration, encryption or configuration write occurs.
        const bool voiceOnly = forceVoiceOnly || (g_embeddedOptions && g_embeddedOptions->voiceIdleEnabled && !g_embeddedOptions->sendEnabled);
        if (!gateway_) {
            auto token = ResolveDiscordToken();
            TokenWiper tokenWiper{ token };
            if (token.empty()) throw std::runtime_error("Gateway sending needs a configured token.");
            gateway_.reset(new DiscordGatewayClient(std::move(token), voiceOnly ? L"" : client, false, LoadGatewayOptions(), cancellation_.Callback(), voiceOnly));
        }
        if (WantVoiceIdle()) {
            gateway_->SetTrackedVoiceTarget(g_embeddedOptions->voiceIdleGuildId, g_embeddedOptions->voiceIdleChannelId);
        } else {
            gateway_->SetTrackedVoiceTarget(L"", L"");
        }
        try {
            gateway_->Connect(voiceOnly ? "" : activity, status);
        } catch (...) {
            // A failure before IDENTIFY (network, TLS, HELLO, or RESUME) was no login.
            if (pacer_ && gateway_->IdentifySent()) pacer_->LoginFailed(std::chrono::steady_clock::now(), gateway_->AuthenticationFailed());
            if (gateway_->AuthenticationFailed()) gateway_.reset();
            throw;
        }
        const bool resumedSession = willResume && !gateway_->IdentifySent();
        voiceActive_ = false;
        voiceChannelInfoGuildId_.clear();
        if (!resumedSession) {
            voiceConnectedAtUtc_ = 0;
        }
        if (pacer_ && gateway_->IdentifySent()) pacer_->LoggedIn(std::chrono::steady_clock::now());
        return gateway_->InitialPresenceSentInIdentify();
    }
    void LeaveVoiceIfActive() {
        if (voiceActive_ && gateway_ && gateway_->IsConnected() && !voiceGuildId_.empty()) {
            gateway_->LeaveVoiceChannel(voiceGuildId_);
        }
        voiceActive_ = false;
        voiceGuildId_.clear();
        voiceChannelId_.clear();
        voiceChannelInfoGuildId_.clear();
        voiceConnectedAtUtc_ = 0;
    }
    void SyncVoiceState() {
        if (!gateway_ || !gateway_->IsConnected()) return;
        const bool wantVoice = WantVoiceIdle();
        if (!wantVoice) {
            LeaveVoiceIfActive();
            return;
        }
        const auto& guildId = g_embeddedOptions->voiceIdleGuildId;
        const auto& channelId = g_embeddedOptions->voiceIdleChannelId;
        const bool selfMute = g_embeddedOptions->voiceIdleSelfMute;
        const bool selfDeaf = g_embeddedOptions->voiceIdleSelfDeaf;
        gateway_->SetTrackedVoiceTarget(guildId, channelId);
        const bool sameChannel = !voiceGuildId_.empty() && voiceGuildId_ == guildId && voiceChannelId_ == channelId;
        if (voiceActive_ && sameChannel &&
            voiceSelfMute_ == selfMute && voiceSelfDeaf_ == selfDeaf) {
            if (voiceChannelInfoGuildId_ != guildId) {
                gateway_->RequestVoiceChannelInfo(guildId);
                voiceChannelInfoGuildId_ = guildId;
            }
            return;
        }
        if (voiceActive_ && !voiceGuildId_.empty() && voiceGuildId_ != guildId) {
            gateway_->LeaveVoiceChannel(voiceGuildId_);
        }
        gateway_->SendVoiceStateUpdate(guildId, channelId, selfMute, selfDeaf);
        if (voiceChannelInfoGuildId_ != guildId) {
            gateway_->RequestVoiceChannelInfo(guildId);
            voiceChannelInfoGuildId_ = guildId;
        }
        if (!sameChannel || voiceConnectedAtUtc_ <= 0) {
            voiceConnectedAtUtc_ = static_cast<std::int64_t>(std::time(nullptr));
        }
        voiceActive_ = true;
        voiceGuildId_ = guildId;
        voiceChannelId_ = channelId;
        voiceSelfMute_ = selfMute;
        voiceSelfDeaf_ = selfDeaf;
    }
    void SyncVoiceOverGatewayWithIpc(const std::wstring& status) {
        if (WantVoiceIdle()) {
            if (!(gateway_ && gateway_->IsConnected())) {
                ConnectGateway(L"", "", status, /*keepIpc=*/true, /*forceVoiceOnly=*/true);
            }
            SyncVoiceState();
        } else if (gateway_) {
            LeaveVoiceIfActive();
            gateway_.reset();
        }
    }
public:
    explicit ActualTransport(GatewayLoginPacer* pacer = nullptr) : pacer_(pacer) {}
    ~ActualTransport() override {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
        auto operation = cancellation_.Begin([deadline] { return std::chrono::steady_clock::now() >= deadline; });
        LeaveVoiceIfActive();
    }
    bool IsHealthy() const override {
        const bool voiceOnly = g_embeddedOptions && g_embeddedOptions->voiceIdleEnabled && !g_embeddedOptions->sendEnabled;
        const auto mode = voiceOnly ? std::wstring(L"gateway") : NormalizeTransportMode(IniReadS(L"general", L"transport_mode", L"ipc"));
        if (mode == L"gateway") return gateway_ && gateway_->IsConnected();
        const bool voiceOk = !WantVoiceIdle() || (gateway_ && gateway_->IsConnected());
        if (mode == L"auto") return ((ipc_ && ipc_->IsConnected()) && voiceOk) || (gateway_ && gateway_->IsConnected());
        return (ipc_ && ipc_->IsConnected()) && voiceOk;
    }
    SessionInfo CurrentSessionInfo() const override {
        SessionInfo info;
        const bool ipcUp = ipc_ && ipc_->IsConnected();
        const bool gwUp = gateway_ && gateway_->IsConnected();
        if (ipcUp && gwUp) info.transportName = L"IPC + Gateway";
        else if (ipcUp) info.transportName = L"IPC";
        else if (gwUp) info.transportName = L"Gateway";
        if (gwUp) {
            info.accountName = gateway_->ConnectedAccountName();
            info.voiceChannelName = gateway_->TrackedVoiceChannelName();
            info.voiceGuildName = gateway_->TrackedVoiceGuildName();
            info.voiceMemberCount = gateway_->TrackedVoiceMemberCount(voiceActive_);
            info.voiceChannelStartUtc = gateway_->TrackedVoiceChannelStartUtc();
        }
        if (info.accountName.empty() && ipcUp) info.accountName = ipc_->ConnectedAccountName();
        if (gwUp && voiceActive_) {
            info.voiceActive = true;
            info.voiceSelfMute = voiceSelfMute_;
            info.voiceSelfDeaf = voiceSelfDeaf_;
            info.voiceGuildId = voiceGuildId_;
            info.voiceChannelId = voiceChannelId_;
            const auto serverConnectedAt = gateway_->TrackedVoiceConnectedAtUtc();
            info.voiceConnectedAtUtc = serverConnectedAt > 0 ? serverConnectedAt : voiceConnectedAtUtc_;
        }
        return info;
    }
    // Gateway mode and auto-mode Gateway fallback log in here rather than in
    // Send: READY can take longer than the update deadline. The Gateway's
    // own connect, HELLO and READY timeouts bound the login, and Stop or
    // Reload aborts it.
    void Prepare(const std::string& activity, const std::wstring& status, const Cancel& abort) override {
        autoGatewayPrepared_ = false;
        gatewayPresencePrepared_ = false;
        preparedActivity_.clear();
        preparedStatus_.clear();
        const bool voiceOnly = g_embeddedOptions && g_embeddedOptions->voiceIdleEnabled && !g_embeddedOptions->sendEnabled;
        const auto mode = voiceOnly ? std::wstring(L"gateway") : NormalizeTransportMode(IniReadS(L"general", L"transport_mode", L"ipc"));
        if (mode == L"gateway") {
            if (gateway_ && gateway_->IsConnected()) return;
            auto operation = cancellation_.Begin(abort);
            if (ConnectGateway(voiceOnly ? L"" : ClientId(), activity, status)) {
                gatewayPresencePrepared_ = true;
                preparedActivity_ = activity;
                preparedStatus_ = status;
            }
            SyncVoiceState();
            return;
        }
        if (mode != L"auto") {
            if (WantVoiceIdle() && !(gateway_ && gateway_->IsConnected())) {
                auto operation = cancellation_.Begin(abort);
                ConnectGateway(L"", "", status, /*keepIpc=*/true, /*forceVoiceOnly=*/true);
                SyncVoiceState();
            }
            return;
        }
        if (ipc_ && ipc_->IsConnected()) {
            if (WantVoiceIdle() && !(gateway_ && gateway_->IsConnected())) {
                auto operation = cancellation_.Begin(abort);
                ConnectGateway(L"", "", status, /*keepIpc=*/true, /*forceVoiceOnly=*/true);
                SyncVoiceState();
            }
            return;
        }
        auto operation = cancellation_.Begin(abort);
        const auto client = ClientId();
        try {
            if (!ipc_) ipc_.reset(new DiscordIpcClient(client, false, LoadIpcOptions(), cancellation_.Callback()));
            ipc_->Connect();
            SyncVoiceOverGatewayWithIpc(status);
            return;
        } catch (...) {
            if (abort()) throw;
        }
        if (!(gateway_ && gateway_->IsConnected()) && ConnectGateway(client, activity, status)) {
            gatewayPresencePrepared_ = true;
            preparedActivity_ = activity;
            preparedStatus_ = status;
        }
        autoGatewayPrepared_ = true;
    }
    void Send(const std::string& activity, const std::wstring& status, const Cancel& cancel) override {
        auto operation = cancellation_.Begin(cancel);
        const bool alreadySentInIdentify = gatewayPresencePrepared_ && preparedActivity_ == activity && preparedStatus_ == status;
        gatewayPresencePrepared_ = false;
        preparedActivity_.clear();
        preparedStatus_.clear();
        const bool voiceOnly = g_embeddedOptions && g_embeddedOptions->voiceIdleEnabled && !g_embeddedOptions->sendEnabled;
        if (voiceOnly) {
            ConnectGateway(L"", "", status);
            SyncVoiceState();
            return;
        }
        const auto client = ClientId();
        const auto ipc = [&] {
            if (!ipc_) ipc_.reset(new DiscordIpcClient(client, false, LoadIpcOptions(), cancellation_.Callback()));
            if (!ipc_->IsConnected()) ipc_->Connect();
            // Drop the Gateway only once IPC works (unless Voice Idle requires
            // a companion voice-only Gateway connection alongside IPC presence).
            ipc_->SetActivity(activity);
            SyncVoiceOverGatewayWithIpc(status);
        };
        const auto gateway = [&] {
            if (alreadySentInIdentify && gateway_ && gateway_->IsConnected()) {
                SyncVoiceState();
                return;
            }
            if (ConnectGateway(client, activity, status)) {
                SyncVoiceState();
                return;
            }
            try {
                gateway_->SetPresence(activity, status);
                SyncVoiceState();
            } catch (...) {
                if (gateway_ && !gateway_->IsConnected()) gateway_->Close();
                throw;
            }
        };
        const auto mode = NormalizeTransportMode(IniReadS(L"general", L"transport_mode", L"ipc"));
        if (mode == L"gateway") gateway();
        else if (mode == L"auto") {
            const bool usePreparedGateway = autoGatewayPrepared_ && gateway_ && gateway_->IsConnected();
            autoGatewayPrepared_ = false;
            if (usePreparedGateway) { gateway(); return; }
            try { ipc(); }
            catch (...) { if (cancel()) throw; gateway(); }
        } else ipc();
    }
    void Clear(const std::wstring& status, const Cancel& cancel) override {
        gatewayPresencePrepared_ = false;
        preparedActivity_.clear();
        preparedStatus_.clear();
        auto operation = cancellation_.Begin(cancel);
        if (ipc_ && ipc_->IsConnected()) ipc_->ClearActivity();
        if (gateway_ && gateway_->IsConnected()) {
            LeaveVoiceIfActive();
            if (cancel()) gateway_->Close();
            else {
                gateway_->ClearPresence(status);
                if (cancel()) gateway_->Close();
            }
        }
    }
};
bool Validate(const Options& options, std::wstring& error) {
    if (!options.profileOverride && (options.profilePath.empty() || PathIsRelativeW(options.profilePath.c_str())))
        error = L"An explicit absolute Discord profile path is required.";
    else if (!options.profileOverride && (GetFileAttributesW(options.profilePath.c_str()) == INVALID_FILE_ATTRIBUTES ||
        (GetFileAttributesW(options.profilePath.c_str()) & FILE_ATTRIBUTE_DIRECTORY)))
        error = L"The Discord profile must be an existing file; the embedded service never creates one.";
    else if (options.refreshMs < 10 || options.refreshMs > 86400000)
        error = L"Refresh interval must be between 10 and 86400000 milliseconds.";
    else if (options.operationTimeoutMs < 100 || options.operationTimeoutMs > 30000)
        error = L"Operation timeout must be between 100 and 30000 milliseconds.";
    else if (options.voiceIdleEnabled && !IsDiscordSnowflake(Trim(options.voiceIdleGuildId)))
        error = L"Voice idle server (Guild) ID must be a 17-20 digit Discord snowflake.";
    else if (options.voiceIdleEnabled && !IsDiscordSnowflake(Trim(options.voiceIdleChannelId)))
        error = L"Voice idle channel ID must be a 17-20 digit Discord snowflake.";
    else { error.clear(); return true; }
    return false;
}
bool PrepareOptions(const Options& source, Options& result, std::wstring& error) {
    if (!Validate(source, error)) return false;
    result = source;
    auto profile = std::make_shared<Profile>();
    if (source.profileOverride) {
        for (const auto& entry : source.profileOverride->values)
            profile->values[{ToLower(entry.first.first), ToLower(entry.first.second)}] = entry.second;
    } else {
        std::vector<aip::IniSectionData> document;
        if (!aip::LoadIniDocument(source.profilePath, document)) { error = L"Could not read the Discord profile."; return false; }
        for (const auto& section : document)
            for (const auto& entry : section.entries)
                profile->values[{ToLower(section.name), ToLower(entry.key)}] = entry.value;
    }
    result.profileOverride = std::move(profile);
    if (source.sendEnabled) {
        const auto client = result.profileOverride->values.find({L"general", L"client_id"});
        if (client == result.profileOverride->values.end() || Trim(client->second).empty()) {
            error = L"Missing [general] client_id for sending.";
            return false;
        }
    }
    if (source.contextOverride) result.contextOverride = std::make_shared<Context>(*source.contextOverride);
    return true;
}
}

struct Service::Impl {
    struct State {
        std::mutex mutex;
        std::condition_variable changed;
        Options options;
        Snapshot snapshot;
        std::atomic<bool> stop{false};
        std::atomic<std::uint64_t> generation{1};
        bool done = false;
    };
    std::shared_ptr<State> state;
    std::thread worker;
    mutable std::mutex lifecycle;
    mutable std::mutex statePointer;

    static bool SameSnapshotContent(const Snapshot& a, const Snapshot& b) {
        return a.phase == b.phase &&
            a.running == b.running &&
            a.sendingEnabled == b.sendingEnabled &&
            a.name == b.name &&
            a.details == b.details &&
            a.state == b.state &&
            a.status == b.status &&
            a.error == b.error &&
            a.activityJson == b.activityJson &&
            a.accountName == b.accountName &&
            a.transportName == b.transportName &&
            a.button1Label == b.button1Label &&
            a.button2Label == b.button2Label &&
            a.voiceIdleEnabled == b.voiceIdleEnabled &&
            a.voiceActive == b.voiceActive &&
            a.voiceSelfMute == b.voiceSelfMute &&
            a.voiceSelfDeaf == b.voiceSelfDeaf &&
            a.voiceGuildId == b.voiceGuildId &&
            a.voiceChannelId == b.voiceChannelId &&
            a.voiceChannelName == b.voiceChannelName &&
            a.voiceGuildName == b.voiceGuildName &&
            a.voiceMemberCount == b.voiceMemberCount &&
            a.voiceConnectedAtUtc == b.voiceConnectedAtUtc &&
            a.voiceChannelStartUtc == b.voiceChannelStartUtc &&
            a.activityStartUtc == b.activityStartUtc;
    }
    static void Publish(const std::shared_ptr<State>& state, Snapshot snapshot) {
        std::lock_guard<std::mutex> lock(state->mutex);
        snapshot.revision = state->snapshot.revision + 1;
        state->snapshot = std::move(snapshot);
    }
    static void PublishIfChanged(const std::shared_ptr<State>& state, Snapshot snapshot) {
        std::lock_guard<std::mutex> lock(state->mutex);
        if (SameSnapshotContent(state->snapshot, snapshot)) return;
        snapshot.revision = state->snapshot.revision + 1;
        state->snapshot = std::move(snapshot);
    }
    static void Run(std::shared_ptr<State> state) noexcept {
        // Paces Gateway logins across transport resets; a Reload starts it
        // afresh. Declared first so the transport is destroyed before it.
        GatewayLoginPacer pacer;
        std::unique_ptr<Transport> transport;
        Options current;
        std::uint64_t generation = 0;
        Snapshot snapshot;
        bool hasSentPayload = false;
        std::string lastSentActivity;
        std::wstring lastSentStatus;
        std::chrono::steady_clock::time_point lastSentAt{};
        constexpr auto kPresenceKeepaliveInterval = std::chrono::seconds(60);
        try {
            for (;;) {
                if (state->stop.load()) break;
                const auto requested = state->generation.load();
                if (requested != generation) {
                    transport.reset();
                    pacer = GatewayLoginPacer();
                    hasSentPayload = false;
                    lastSentActivity.clear();
                    lastSentStatus.clear();
                    { std::lock_guard<std::mutex> lock(state->mutex); current = state->options; }
                    generation = requested;
                    g_iniPath = current.profilePath;
                    g_embeddedOptions = &current;
                }
                snapshot.running = true;
                snapshot.sendingEnabled = current.sendEnabled || current.voiceIdleEnabled;
                snapshot.error.clear();
                snapshot.phase = Phase::Starting;
                try {
                    TemplateContext context;
                    if (current.contextOverride) { context.tokens = current.contextOverride->tokens; context.idleSeconds = current.contextOverride->idleSeconds; }
                    auto payload = BuildPresencePayload(current.contextOverride ? &context : nullptr);
                    snapshot.activityJson = std::move(payload.activityJson);
                    snapshot.name = ExtractJsonStringValue(snapshot.activityJson, "name");
                    snapshot.details = ExtractJsonStringValue(snapshot.activityJson, "details");
                    snapshot.state = ExtractJsonStringValue(snapshot.activityJson, "state");
                    snapshot.status = NormalizeStatus(IniReadS(L"general", L"status", L"online"));
                    snapshot.button1Label = std::move(payload.button1Label);
                    snapshot.button2Label = std::move(payload.button2Label);
                    snapshot.activityStartUtc = payload.activityStartUtc;
                    snapshot.voiceIdleEnabled = current.voiceIdleEnabled;
                    snapshot.voiceGuildId = current.voiceIdleGuildId;
                    snapshot.voiceChannelId = current.voiceIdleChannelId;
                    snapshot.voiceSelfMute = current.voiceIdleSelfMute;
                    snapshot.voiceSelfDeaf = current.voiceIdleSelfDeaf;
                    snapshot.accountName.clear();
                    snapshot.transportName.clear();
                    snapshot.voiceChannelName.clear();
                    snapshot.voiceGuildName.clear();
                    snapshot.voiceMemberCount = -1;
                    snapshot.voiceActive = false;
                    snapshot.voiceConnectedAtUtc = 0;
                    snapshot.voiceChannelStartUtc = 0;
                    const auto applySessionInfo = [&](const Transport* activeTransport) {
                        if (!activeTransport) return;
                        const auto session = activeTransport->CurrentSessionInfo();
                        snapshot.accountName = session.accountName;
                        snapshot.transportName = session.transportName;
                        snapshot.voiceChannelName = session.voiceChannelName;
                        snapshot.voiceGuildName = session.voiceGuildName;
                        snapshot.voiceMemberCount = session.voiceMemberCount;
                        snapshot.voiceActive = session.voiceActive;
                        snapshot.voiceConnectedAtUtc = session.voiceConnectedAtUtc;
                        snapshot.voiceChannelStartUtc = session.voiceChannelStartUtc;
                        if (session.voiceActive) {
                            snapshot.voiceSelfMute = session.voiceSelfMute;
                            snapshot.voiceSelfDeaf = session.voiceSelfDeaf;
                            if (!session.voiceGuildId.empty()) snapshot.voiceGuildId = session.voiceGuildId;
                            if (!session.voiceChannelId.empty()) snapshot.voiceChannelId = session.voiceChannelId;
                        }
                    };
                    if (!current.sendEnabled && current.voiceIdleEnabled) {
                        snapshot.name = L"Discord Voice Idle";
                        snapshot.details = L"Channel " + current.voiceIdleChannelId;
                        snapshot.state = current.voiceIdleSelfDeaf ? L"Muted & deafened" : (current.voiceIdleSelfMute ? L"Muted" : L"Connected");
                        snapshot.button1Label.clear();
                        snapshot.button2Label.clear();
                        snapshot.activityStartUtc = 0;
                    }
                    if (!current.sendEnabled && !current.voiceIdleEnabled) {
                        snapshot.phase = Phase::Preview;
                    } else {
                        const auto now = std::chrono::steady_clock::now();
                        const bool transportHealthy = transport && transport->IsHealthy();
                        const bool payloadChanged = !hasSentPayload ||
                            snapshot.activityJson != lastSentActivity ||
                            snapshot.status != lastSentStatus;
                        const bool keepaliveDue = hasSentPayload && (now - lastSentAt) >= kPresenceKeepaliveInterval;
                        const bool needSend = !transportHealthy || payloadChanged || keepaliveDue;
                        if (needSend) {
                            if (!hasSentPayload || !transportHealthy) {
                                applySessionInfo(transport.get());
                                snapshot.phase = Phase::Sending;
                                PublishIfChanged(state, snapshot);
                            }
                            const Cancel abort = [state, generation] {
                                return state->stop.load() || state->generation.load() != generation;
                            };
                            if (!transport) transport = current.transportFactory ? current.transportFactory() : std::unique_ptr<Transport>(new ActualTransport(&pacer));
                            if (!transport) throw std::runtime_error("Transport factory returned no transport.");
                            transport->Prepare(snapshot.activityJson, snapshot.status, abort);
                            if (abort()) throw std::runtime_error("Presence update cancelled or timed out.");
                            // The update deadline starts once connection setup is done.
                            const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(current.operationTimeoutMs);
                            const Cancel cancel = [abort, deadline] {
                                return abort() || std::chrono::steady_clock::now() >= deadline;
                            };
                            transport->Send(snapshot.activityJson, snapshot.status, cancel);
                            if (cancel()) throw std::runtime_error("Presence update cancelled or timed out.");
                            hasSentPayload = true;
                            lastSentActivity = snapshot.activityJson;
                            lastSentStatus = snapshot.status;
                            lastSentAt = std::chrono::steady_clock::now();
                        }
                        applySessionInfo(transport.get());
                        snapshot.phase = Phase::Active;
                    }
                } catch (const std::exception& error) {
                    hasSentPayload = false;
                    snapshot.phase = Phase::Error;
                    snapshot.error = Utf8ToWide(error.what());
                    if (pacer.CredentialRejected()) transport.reset();
                    if (transport) {
                        const auto session = transport->CurrentSessionInfo();
                        snapshot.accountName = session.accountName;
                        snapshot.transportName = session.transportName;
                        snapshot.voiceChannelName = session.voiceChannelName;
                        snapshot.voiceGuildName = session.voiceGuildName;
                        snapshot.voiceMemberCount = session.voiceMemberCount;
                        snapshot.voiceActive = session.voiceActive;
                        snapshot.voiceConnectedAtUtc = session.voiceConnectedAtUtc;
                        snapshot.voiceChannelStartUtc = session.voiceChannelStartUtc;
                    }
                } catch (...) {
                    hasSentPayload = false;
                    snapshot.phase = Phase::Error;
                    snapshot.error = L"Unexpected presence provider failure.";
                    transport.reset();
                }
                if (state->generation.load() == generation) PublishIfChanged(state, snapshot);
                std::unique_lock<std::mutex> lock(state->mutex);
                state->changed.wait_for(lock, std::chrono::milliseconds(current.refreshMs), [&] {
                    return state->stop.load() || state->generation.load() != generation;
                });
            }
            if (transport && ((current.sendEnabled && current.clearOnStop) || current.voiceIdleEnabled)) {
                const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(std::min(current.operationTimeoutMs, 1000));
                try { transport->Clear(snapshot.status, [deadline] { return std::chrono::steady_clock::now() >= deadline; }); }
                catch (...) { }
            }
            transport.reset();
        } catch (...) {
            snapshot.error = L"The Discord service stopped after an unexpected internal failure.";
        }
        g_embeddedOptions = nullptr;
        snapshot.running = false;
        snapshot.phase = Phase::Stopped;
        snapshot.transportName.clear();
        snapshot.voiceChannelName.clear();
        snapshot.voiceGuildName.clear();
        snapshot.voiceMemberCount = -1;
        snapshot.voiceActive = false;
        snapshot.voiceConnectedAtUtc = 0;
        snapshot.voiceChannelStartUtc = 0;
        Publish(state, snapshot);
        { std::lock_guard<std::mutex> lock(state->mutex); state->done = true; }
        state->changed.notify_all();
    }
};

Service::Service() : impl_(new Impl()) {
    static std::once_flag configured;
    std::call_once(configured, [] {
        // Engine diagnostics stay in snapshots. Never configure app logging,
        // console, tray, startup, mutexes, or token migration from this TU.
        g_exePath = aip::GetCurrentExecutablePath();
    });
}
Service::~Service() {
    if (!Stop(5000)) {
        // A transport that violates its cancellation contract must not retain
        // a host reference. Its worker owns State until it eventually unwinds.
        std::lock_guard<std::mutex> lock(impl_->lifecycle);
        if (impl_->worker.joinable()) impl_->worker.detach();
    }
}
bool Service::Start(const Options& options, std::wstring& error) {
    Options prepared;
    if (!PrepareOptions(options, prepared, error)) return false;
    std::lock_guard<std::mutex> lock(impl_->lifecycle);
    if (impl_->worker.joinable()) { error = L"The Discord service is already started; use Reload or Stop first."; return false; }
    auto state = std::make_shared<Impl::State>();
    state->options = std::move(prepared); state->snapshot.phase = Phase::Starting; state->snapshot.running = true;
    try { impl_->worker = std::thread(&Impl::Run, state); }
    catch (...) { error = L"Could not create the Discord service worker."; return false; }
    { std::lock_guard<std::mutex> stateLock(impl_->statePointer); impl_->state = std::move(state); }
    return true;
}
bool Service::Reload(const Options& options, std::wstring& error) {
    Options prepared;
    if (!PrepareOptions(options, prepared, error)) return false;
    std::lock_guard<std::mutex> lock(impl_->lifecycle);
    auto state = impl_->state;
    if (!state) { error = L"The Discord service is not running."; return false; }
    {
        std::lock_guard<std::mutex> stateLock(state->mutex);
        if (state->stop.load() || state->done) { error = L"The Discord service is not running."; return false; }
        state->options = std::move(prepared);
        state->generation.fetch_add(1);
    }
    state->changed.notify_all(); return true;
}
bool Service::Stop(unsigned timeoutMs) {
    std::lock_guard<std::mutex> lock(impl_->lifecycle);
    if (!impl_->worker.joinable()) return true;
    auto state = impl_->state;
    std::unique_lock<std::mutex> stateLock(state->mutex);
    state->stop = true; state->changed.notify_all();
    if (!state->done) { state->snapshot.phase = Phase::Stopping; ++state->snapshot.revision; }
    if (!state->changed.wait_for(stateLock, std::chrono::milliseconds(std::min(timeoutMs, 30000u)), [&] { return state->done; })) return false;
    stateLock.unlock(); impl_->worker.join(); return true;
}
Snapshot Service::Read() const {
    std::shared_ptr<Impl::State> state;
    { std::lock_guard<std::mutex> lock(impl_->statePointer); state = impl_->state; }
    if (!state) return {};
    std::lock_guard<std::mutex> stateLock(state->mutex);
    return state->snapshot;
}
} }

#include "account_reader.inc"
