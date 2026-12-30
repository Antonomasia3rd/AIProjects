#include "../dependencies/DiscordRPC/service.h"
#include "../dependencies/DiscordRPC/profile_edit.h"
#include "../dependencies/DiscordRPC/service_cancel.h"
#include "../dependencies/DiscordRPC/gateway_identify.h"
#include "../dependencies/DiscordRPC/gateway_login_pacer.h"
#include "../dependencies/DiscordRPC/gateway_voice_state.h"
#include "../dependencies/content_sources/discord.h"
#include "../dependencies/tile_instances.h"
#include <atomic>
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <thread>
#include <vector>
using namespace aip::discord;
namespace {
int checks = 0;
void Check(bool value, const char* label) { ++checks; if (!value) throw std::runtime_error(label); }
struct Traffic {
    std::atomic<int> created{0}, prepared{0}, sent{0}, cleared{0}, destroyed{0};
    std::atomic<bool> fail{false}, block{false}, ignoreCancel{false}, release{false};
    SessionInfo sessionInfo;
};
class FakeTransport final : public Transport {
    std::shared_ptr<Traffic> traffic_;
public:
    explicit FakeTransport(std::shared_ptr<Traffic> traffic) : traffic_(std::move(traffic)) { ++traffic_->created; }
    ~FakeTransport() override { ++traffic_->destroyed; }
    bool IsHealthy() const override { return !traffic_->fail; }
    SessionInfo CurrentSessionInfo() const override { return traffic_->fail ? SessionInfo{} : traffic_->sessionInfo; }
    void Send(const std::string& json, const std::wstring&, const Cancel& cancel) override {
        if (json.find("Fixture app") == std::string::npos) throw std::runtime_error("real builder did not produce fixture activity");
        ++traffic_->sent;
        if (traffic_->fail) throw std::runtime_error("fixture transport error");
        while (traffic_->block && !traffic_->release) {
            if (!traffic_->ignoreCancel && cancel()) throw std::runtime_error("fixture send cancelled");
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
    void Clear(const std::wstring&, const Cancel& cancel) override { if (!cancel()) ++traffic_->cleared; }
};
// Connection setup that outlasts the update deadline, like a Gateway login.
class SetupTransport final : public Transport {
    std::shared_ptr<Traffic> traffic_;
    int setupMs_;
public:
    SetupTransport(std::shared_ptr<Traffic> traffic, int setupMs) : traffic_(std::move(traffic)), setupMs_(setupMs) { ++traffic_->created; }
    ~SetupTransport() override { ++traffic_->destroyed; }
    void Prepare(const std::string&, const std::wstring&, const Cancel& abort) override {
        ++traffic_->prepared;
        const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(setupMs_);
        while (std::chrono::steady_clock::now() < until) {
            if (abort()) throw std::runtime_error("fixture setup aborted");
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
    void Send(const std::string&, const std::wstring&, const Cancel& cancel) override {
        if (cancel()) throw std::runtime_error("update deadline was spent on connection setup");
        ++traffic_->sent;
    }
    void Clear(const std::wstring&, const Cancel&) override {}
};
Options Fixture(const std::wstring& details = L"ALPHA") {
    Options options;
    options.profilePath = L"fixture-only-do-not-open.ini";
    options.refreshMs = 20;
    options.operationTimeoutMs = 200;
    auto profile = std::make_shared<Profile>();
    profile->values[{L"general", L"activity_name"}] = L"Fixture app";
    profile->values[{L"general", L"client_id"}] = L"123456789012345678";
    profile->values[{L"general", L"details_template"}] = L"{fixture}";
    profile->values[{L"general", L"state_template"}] = L"fixture state";
    options.profileOverride = profile;
    auto context = std::make_shared<Context>(); context->tokens[L"fixture"] = details;
    options.contextOverride = context;
    return options;
}
template<class Predicate> Snapshot Wait(Service& service, Predicate predicate) {
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(3);
    do {
        auto snapshot = service.Read();
        if (predicate(snapshot)) return snapshot;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    } while (std::chrono::steady_clock::now() < until);
    const auto snapshot = service.Read();
    std::cerr << "wait expired at phase " << static_cast<int>(snapshot.phase) << " revision " << snapshot.revision << "\n";
    std::wcerr << L"fixture details=" << snapshot.details << L" error=" << snapshot.error << L"\n";
    throw std::runtime_error("bounded wait for service snapshot expired");
}
void FactoryDefaults() {
    using namespace aip::content;
    TileInstanceConfiguration tiles;std::wstring error;
    const auto reader=[](const wchar_t* section,const wchar_t* key,const wchar_t* fallback)->std::wstring {
        if(std::wstring(section)==L"Tiles"&&std::wstring(key)==L"Instances")return L"discord-a,discord-b";
        if(std::wstring(section).find(L"Tile.discord-")==0&&std::wstring(key)==L"Type")return L"Discord";
        if(std::wstring(section)==L"Tile.discord-b"&&std::wstring(key)==L"Discord.State")return L"Explicit custom state";
        return fallback;
    };
    Check(ReadTileInstanceConfiguration(reader,tiles,error)&&tiles.tiles.size()==2,"read independent Discord factory and custom instances");
    Check(tiles.tiles[0].configuration.discord.name==DefaultActivityName&&tiles.tiles[0].configuration.discord.details==DefaultDetailsTemplate&&
        tiles.tiles[0].configuration.discord.state==DefaultStateTemplate,"new tile defaults match shared standalone activity, foreground and CPU/RAM templates");
    Check(tiles.tiles[1].configuration.discord.state==L"Explicit custom state","factory fallback preserves existing explicit per-tile template");
    const auto optionsList=ProfileOptions();
    const auto standaloneDefault=[&](const wchar_t* key){for(const auto& option:optionsList)if(option.section==L"general"&&option.key==key)return option.defaultValue;return std::wstring{};};
    Check(standaloneDefault(L"activity_name")==DefaultActivityName&&standaloneDefault(L"details_template")==DefaultDetailsTemplate&&standaloneDefault(L"state_template")==DefaultStateTemplate,
        "standalone editor and embedded tile share the exact same factory templates");
    auto profile=std::make_shared<Profile>();
    const auto& cfg=tiles.tiles[0].configuration.discord;
    profile->values[{L"general",L"activity_name"}]=cfg.name;
    profile->values[{L"general",L"details_template"}]=cfg.details;
    profile->values[{L"general",L"state_template"}]=cfg.state;
    Options options;options.profileOverride=profile;options.refreshMs=50;
    auto context=std::make_shared<Context>();context->tokens[L"win_title"]=L"Foreground application";
    context->tokens[L"cpu"]=L"5%";context->tokens[L"ram_used"]=L"0.8GB";context->tokens[L"ram_total"]=L"16GB";context->tokens[L"ram_pct"]=L"5%";
    options.contextOverride=context;int transports=0;
    options.transportFactory=[&]()->std::unique_ptr<Transport>{++transports;return {};};
    Service service;Check(service.Start(options,error),"factory preview starts without a Discord client or token");
    const auto snapshot=Wait(service,[](const aip::discord::Snapshot& state){return state.phase==Phase::Preview;});
    Check(snapshot.details==L"Foreground application"&&snapshot.state==L"CPU: 5%, RAM: 5% (of 16GB)",
        "real shared presence builder evaluates foreground and complete CPU/RAM template in preview");
    Check(snapshot.details.find(L"Configure")==std::wstring::npos&&snapshot.name!=L"DesktopStub"&&transports==0,
        "factory preview uses resolved data and does not construct transport or setup placeholders");
    Check(service.Stop(2000),"factory preview stops within deadline");
}
void PreviewAndReload() {
    Service service; std::wstring error;
    Check(!service.Read().running && service.Stop(1), "new service is stopped");
    auto missingClient = Fixture(); missingClient.sendEnabled = true;
    auto missingProfile = std::make_shared<Profile>(*missingClient.profileOverride);
    missingProfile->values[{L"general", L"client_id"}] = L"";
    missingClient.profileOverride = missingProfile;
    Check(!service.Start(missingClient, error) && !error.empty(), "enabled sending rejects a missing client before starting a transport");
    auto options = Fixture();
    auto traffic = std::make_shared<Traffic>();
    options.transportFactory = [traffic] { return std::unique_ptr<Transport>(new FakeTransport(traffic)); };
    Check(service.Start(options, error), "preview service starts from immutable fixture data");
    auto first = Wait(service, [](const Snapshot& s) { return s.phase == Phase::Preview; });
    Check(first.name == L"Fixture app" && first.details == L"ALPHA" && first.state == L"fixture state", "actual presence builder supplies preview fields");
    Check(traffic->created == 0 && traffic->sent == 0, "network-off default never constructs any transport");
    auto text = aip::content::DiscordContent(first);
    Check(text.primary == L"Fixture app" && text.secondary == L"Preview\nALPHA\nfixture state" && text.badge.empty(), "tile adapter keeps a compact headline and preserves preview/details/state in the wrapped description");
    auto setup = first;
    setup.name = L"DesktopStub"; setup.details = L"Configure Details and State under Tiles > Sources and accounts > Discord";
    const auto setupText = aip::content::DiscordContent(setup);
    Check(setupText.primary == L"Discord presence" && setupText.secondary.find(L"Set Details and State in Discord settings.") != std::wstring::npos &&
        setupText.secondary.find(L"under Tiles") == std::wstring::npos, "legacy setup placeholders use a short headline and compact lower instruction");
    first.details = L"changed copy";
    Check(service.Read().details == L"ALPHA", "mutating a returned snapshot cannot alter service state");
    Options invalid = options; invalid.refreshMs = 0;
    Check(!service.Reload(invalid, error) && !error.empty(), "invalid reload is rejected");
    Check(service.Read().details == L"ALPHA", "invalid reload preserves previous preview");
    auto replacement = Fixture(L"BETA");
    Check(service.Reload(replacement, error), "valid reload accepted");
    Wait(service, [](const Snapshot& s) { return s.phase == Phase::Preview && s.details == L"BETA"; });
    Check(service.Stop(2000), "preview stops within deadline");
    Check(!service.Read().running && service.Read().phase == Phase::Stopped, "stopped snapshot is explicit");
    Check(traffic->created == 0 && traffic->cleared == 0, "preview lifecycle never reads credentials or clears a transport");
}
void SendingAndErrors() {
    Service service; std::wstring error;
    auto traffic = std::make_shared<Traffic>(); auto options = Fixture(); options.sendEnabled = true;
    options.transportFactory = [traffic] { return std::unique_ptr<Transport>(new FakeTransport(traffic)); };
    Check(service.Start(options, error), "fake sending service starts");
    Wait(service, [](const Snapshot& s) { return s.phase == Phase::Active; });
    Check(traffic->sent > 0 && traffic->created == 1, "owned fake transport receives the real activity JSON");
    traffic->fail = true;
    auto failed = Wait(service, [](const Snapshot& s) { return s.phase == Phase::Error; });
    Check(failed.error == L"fixture transport error" && failed.details == L"ALPHA", "transport errors retain useful preview fields");
    Check(aip::content::DiscordContent(failed).secondary.find(L"Error") == 0 && aip::content::DiscordContent(failed).badge.empty(), "failed service is visible without selecting a counter layout");
    auto sending = failed; sending.phase = Phase::Sending; sending.error.clear();
    Check(aip::content::DiscordContent(sending).secondary.find(L"Sending") == 0, "Sending phase displays Sending instead of flickering to Loading");
    traffic->fail = false;
    Wait(service, [](const Snapshot& s) { return s.phase == Phase::Active; });
    Check(service.Stop(2000), "active fake service stops");
    Check(traffic->cleared == 1 && traffic->created == traffic->destroyed, "active transport clears and releases at stop");
}
void CancellationAndLifetime() {
    Service service; std::wstring error;
    auto traffic = std::make_shared<Traffic>(); traffic->block = true;
    auto options = Fixture(); options.sendEnabled = true;
    options.transportFactory = [traffic] { return std::unique_ptr<Transport>(new FakeTransport(traffic)); };
    Check(service.Start(options, error), "blocking fake transport starts");
    Wait(service, [traffic](const Snapshot&) { return traffic->sent > 0; });
    Check(service.Stop(1000), "stop interrupts a cooperative in-flight send");
    Check(traffic->created == traffic->destroyed, "cancelled transport is released");
    traffic = std::make_shared<Traffic>(); traffic->block = true; traffic->ignoreCancel = true;
    options.transportFactory = [traffic] { return std::unique_ptr<Transport>(new FakeTransport(traffic)); };
    Check(service.Start(options, error), "service can restart after a completed stop");
    Wait(service, [traffic](const Snapshot&) { return traffic->sent > 0; });
    Check(!service.Stop(1), "noncooperative transport reports pending cleanup rather than pretending to stop");
    Check(service.Read().phase == Phase::Stopping, "pending cleanup is visible to the host");
    const auto before = std::chrono::steady_clock::now();
    service.Read();
    Check(std::chrono::steady_clock::now() - before < std::chrono::milliseconds(100), "snapshot reads do not wait for transport cleanup");
    traffic->release = true;
    Check(service.Stop(1000), "pending transport can complete cleanup after its release");
    Check(traffic->created == traffic->destroyed, "pending cleanup retains no dead host references");
}
void SlowConnectionSetup() {
    Service service; std::wstring error;
    auto traffic = std::make_shared<Traffic>(); auto options = Fixture(); options.sendEnabled = true; options.refreshMs = 60000;
    options.transportFactory = [traffic] { return std::unique_ptr<Transport>(new SetupTransport(traffic, 600)); };
    Check(service.Start(options, error), "transport with slow connection setup starts");
    const auto done = Wait(service, [](const Snapshot& s) { return s.phase == Phase::Active || s.phase == Phase::Error; });
    Check(done.phase == Phase::Active && done.error.empty() && traffic->prepared == 1 && traffic->sent == 1,
        "setup three times longer than the 200 ms update deadline still delivers the update");
    Check(service.Stop(2000) && traffic->created == traffic->destroyed, "service stops after slow setup and releases the transport");
    traffic = std::make_shared<Traffic>();
    options.transportFactory = [traffic] { return std::unique_ptr<Transport>(new SetupTransport(traffic, 60000)); };
    Check(service.Start(options, error), "transport with endless connection setup starts");
    Wait(service, [traffic](const Snapshot&) { return traffic->prepared > 0; });
    const auto before = std::chrono::steady_clock::now();
    Check(service.Stop(2000) && std::chrono::steady_clock::now() - before < std::chrono::milliseconds(1000),
        "Stop aborts connection setup that the update deadline does not bound");
    Check(traffic->sent == 0 && traffic->created == traffic->destroyed, "aborted setup sends nothing and releases its transport");
}
void LoginPacing() {
    using Clock = GatewayLoginPacer::Clock; using std::chrono::seconds; using std::chrono::minutes;
    const auto t0 = Clock::now(); Clock::duration wait{};
    GatewayLoginPacer pacer;
    Check(pacer.MayLogIn(t0, wait) && wait == Clock::duration::zero(), "the first Gateway login is not delayed");
    pacer.LoginFailed(t0, false);
    Check(!pacer.MayLogIn(t0 + seconds(14), wait) && pacer.MayLogIn(t0 + seconds(15), wait), "a failed login waits 15 s before the next one");
    auto now = t0 + seconds(15); bool doubling = true;
    for (const long long expected : {30LL, 60LL, 120LL, 240LL, 480LL, 900LL, 900LL}) {
        pacer.LoginFailed(now, false);
        doubling = doubling && !pacer.MayLogIn(now + seconds(expected - 1), wait) && pacer.MayLogIn(now + seconds(expected), wait);
        now += seconds(expected);
    }
    Check(doubling, "further failed logins wait 30 s, 1, 2, 4 and 8 min, then never more than 15 min");
    Check(pacer.PausedText(seconds(150)) == "Gateway login paused after 8 failed or dropped logins; next attempt in about 3 min.", "the tile says when the next login is due");
    pacer.LoggedIn(now);
    pacer.ConnectionClosed(now + minutes(3));
    Check(!pacer.MayLogIn(now + minutes(3) + seconds(899), wait) && pacer.MayLogIn(now + minutes(3) + seconds(900), wait),
        "a connection that closes within 10 min keeps the backoff");
    GatewayLoginPacer stable;
    stable.LoginFailed(t0, false); stable.LoggedIn(t0 + seconds(20)); stable.ConnectionClosed(t0 + seconds(20) + minutes(10));
    Check(stable.MayLogIn(t0 + seconds(20) + minutes(10), wait) && stable.Logins() == 0, "a connection open for 10 min lets the next login start at once");
    stable.LoginFailed(t0 + minutes(11), false);
    Check(!stable.MayLogIn(t0 + minutes(11) + seconds(14), wait) && stable.MayLogIn(t0 + minutes(11) + seconds(15), wait), "after a stable connection the backoff starts again at 15 s");
    GatewayLoginPacer rejected;
    rejected.LoginFailed(t0, true);
    Check(!rejected.MayLogIn(t0 + std::chrono::hours(24), wait) && rejected.CredentialRejected() && wait == Clock::duration::zero(), "a token Discord rejected (4004) is not retried");
    Check(rejected.PausedText(wait).find("4004") != std::string::npos, "the tile names the rejection");
    GatewayLoginPacer idle;
    idle.ConnectionClosed(t0);
    Check(idle.MayLogIn(t0, wait) && idle.Logins() == 0, "closing without an open connection does not delay a login");
}
void SnapshotStress() {
    Service first, second; std::wstring error;
    Check(first.Start(Fixture(L"FIRST"), error) && second.Start(Fixture(L"SECOND"), error), "independent profiles start together");
    Wait(first, [](const Snapshot& s) { return s.phase == Phase::Preview; });
    Wait(second, [](const Snapshot& s) { return s.phase == Phase::Preview; });
    std::atomic<bool> bad{false};
    std::vector<std::thread> readers;
    for (int t = 0; t < 4; ++t) readers.emplace_back([&] {
        for (int i = 0; i < 5000; ++i) {
            const auto a = first.Read(), b = second.Read();
            if ((!a.details.empty() && a.details != L"FIRST" && a.details != L"RELOADED") || b.details != L"SECOND") bad = true;
        }
    });
    for (int i = 0; i < 100; ++i) Check(first.Reload(Fixture(L"RELOADED"), error), "stress reload accepted");
    for (auto& reader : readers) reader.join();
    Wait(first, [](const Snapshot& s) { return s.details == L"RELOADED"; });
    Check(!bad, "40000 concurrent snapshot reads preserve profile and field isolation");
    Check(first.Stop(2000) && second.Stop(2000), "stress services drain workers");
}
void CancellationRelayLifetime() {
    CancellationRelay relay;
    const auto observe = relay.Callback();
    Check(!observe(), "idle transport has no expired operation deadline");
    std::atomic<bool> expired{false};
    {
        auto operation = relay.Begin([&expired] { return expired.load(); });
        Check(!observe(), "active operation initially remains uncancelled");
        expired = true;
        Check(observe(), "operation deadline still cancels while its scope is active");
    }
    Check(!observe(), "completed operation deadline cannot poison idle Gateway callbacks");
    {
        auto operation = relay.Begin([] { return false; });
        Check(!observe(), "later operation does not inherit the previous deadline");
    }
    Cancel surviving;
    std::weak_ptr<int> retained;
    {
        auto owner = std::make_unique<CancellationRelay>();
        auto marker = std::make_shared<int>(7); retained = marker;
        surviving = owner->Callback();
        auto operation = owner->Begin([marker] { return *marker == 7; });
        marker.reset(); owner.reset();
        Check(surviving() && !retained.expired(), "callbacks retain cancellation state after the transport owner disappears");
    }
    Check(!surviving() && retained.expired(), "completed scope releases callback captures without dangling owner access");
    std::atomic<bool> ready{false}, bad{false};
    std::atomic<int> calls{0};
    std::vector<std::thread> readers;
    for (int i = 0; i < 4; ++i) readers.emplace_back([&] {
        while (!ready) std::this_thread::yield();
        for (int read = 0; read < 20000; ++read) observe();
    });
    ready = true;
    for (int value = 0; value < 5000; ++value) {
        auto marker = std::make_shared<const int>(value);
        auto operation = relay.Begin([marker, value, &bad, &calls] {
            if (*marker != value) bad = true;
            ++calls; return (value & 1) != 0;
        });
        observe();
        std::this_thread::yield();
    }
    for (auto& reader : readers) reader.join();
    Check(!bad && calls >= 5000, "concurrent relay readers never observe a torn mutable callback");
    Check(!observe(), "concurrent operation scopes leave idle cancellation clear");
}
void RichMetadataAndButtons() {
    Service service; std::wstring error;
    auto traffic = std::make_shared<Traffic>();
    traffic->sessionInfo.accountName = L"Amiya (@antonomasia3rd)";
    traffic->sessionInfo.transportName = L"Gateway";
    traffic->sessionInfo.voiceActive = true;
    traffic->sessionInfo.voiceSelfMute = true;
    traffic->sessionInfo.voiceSelfDeaf = true;
    traffic->sessionInfo.voiceGuildId = L"123456789012345678";
    traffic->sessionInfo.voiceChannelId = L"987654321098765432";
    traffic->sessionInfo.voiceChannelName = L"Lounge";
    traffic->sessionInfo.voiceGuildName = L"Wonderstage";
    traffic->sessionInfo.voiceMemberCount = 3;
    traffic->sessionInfo.voiceConnectedAtUtc = 1700000000;
    traffic->sessionInfo.voiceChannelStartUtc = 1679127200;

    auto options = Fixture();
    options.sendEnabled = true;
    options.voiceIdleEnabled = true;
    options.voiceIdleGuildId = L"123456789012345678";
    options.voiceIdleChannelId = L"987654321098765432";
    auto profile = std::make_shared<Profile>(*options.profileOverride);
    profile->values[{L"buttons", L"button_1_label"}] = L"My Site";
    profile->values[{L"buttons", L"button_1_url"}] = L"https://example.com/site";
    profile->values[{L"buttons", L"button_2_label"}] = L"GitHub";
    profile->values[{L"buttons", L"button_2_url"}] = L"https://github.com/example";
    options.profileOverride = profile;
    options.transportFactory = [traffic] { return std::unique_ptr<Transport>(new FakeTransport(traffic)); };

    Check(service.Start(options, error), "rich metadata service starts");
    const auto active = Wait(service, [](const Snapshot& s) { return s.phase == Phase::Active; });
    Check(active.accountName == L"Amiya (@antonomasia3rd)" && active.transportName == L"Gateway",
        "active snapshot exposes connected account name and transport label");
    Check(active.button1Label == L"My Site" && active.button2Label == L"GitHub" && active.activityStartUtc > 0,
        "active snapshot exposes configured button 1 and button 2 labels and activity start timestamp");
    Check(active.voiceIdleEnabled && active.voiceActive && active.voiceConnectedAtUtc == 1700000000 &&
        active.voiceChannelStartUtc == 1679127200 &&
        active.voiceChannelId == L"987654321098765432" && active.voiceChannelName == L"Lounge" &&
        active.voiceGuildName == L"Wonderstage" && active.voiceMemberCount == 3 &&
        active.voiceSelfMute && active.voiceSelfDeaf,
        "active snapshot exposes live voice idle status, VC name, guild name, member count, and timestamps");

    auto hiddenButtons = options;
    auto hiddenProfile = std::make_shared<Profile>(*profile);
    hiddenProfile->values[{L"layout", L"show_buttons"}] = L"false";
    hiddenButtons.profileOverride = hiddenProfile;
    Check(service.Reload(hiddenButtons, error), "reloading with show_buttons=false succeeds");
    const auto noButtons = Wait(service, [](const Snapshot& s) { return s.phase == Phase::Active && s.button1Label.empty(); });
    Check(noButtons.button1Label.empty() && noButtons.button2Label.empty(),
        "disabled layout.show_buttons omits button labels from the snapshot");

    Check(service.Stop(2000), "rich metadata service stops");
    const auto stopped = service.Read();
    Check(!stopped.voiceActive && stopped.voiceConnectedAtUtc == 0 && stopped.voiceChannelStartUtc == 0 &&
        stopped.transportName.empty() && stopped.voiceChannelName.empty() && stopped.voiceMemberCount == -1,
        "stopped snapshot clears live voice, VC metadata, and transport state");
}
void GatewayVoiceTrackerTests() {
    GatewayVoiceTracker tracker;
    tracker.SetTarget(L"111111111111111111", L"222222222222222222");
    Check(tracker.MemberCount(true, L"999") == -1, "member count remains unknown until a guild voice_states payload arrives");

    const std::string readyData =
        R"({"user":{"id":"999"},"guilds":[)"
        R"({"id":"000000000000000000","properties":{"name":"Other"},"channels":[{"id":"222222222222222222","name":"Wrong"}]},)"
        R"({"id":"111111111111111111","properties":{"name":"Wonderstage"},"channels":[{"id":"333333333333333333","name":"text"},{"id":"222222222222222222","name":"Lounge \u2605"}]})"
        R"(]})";
    tracker.ApplyDispatchEvent(L"READY", readyData, 0, readyData.size());
    Check(tracker.guildName == L"Wonderstage" && tracker.channelName == L"Lounge \u2605",
        "READY extracts target guild properties.name and voice channel name with Unicode escapes");
    Check(tracker.MemberCount(true, L"999") == -1,
        "READY without voice_states (prioritized payload) leaves occupancy unknown until READY_SUPPLEMENTAL");

    const std::string readySuppData =
        R"({"guilds":[{"id":"111111111111111111","voice_states":[)"
        R"({"channel_id":"222222222222222222","user_id":"101","connected_at":1699990000},)"
        R"({"channel_id":"222222222222222222","user_id":"102","connected_at":1699991000},)"
        R"({"channel_id":"333333333333333333","user_id":"103","connected_at":1699992000})"
        R"(]}]})";
    tracker.ApplyDispatchEvent(L"READY_SUPPLEMENTAL", readySuppData, 0, readySuppData.size());
    Check(tracker.MemberCount(false, L"999") == 2 && tracker.MemberCount(true, L"999") == 3,
        "READY_SUPPLEMENTAL seeds target VC occupancy and counts active self before VOICE_STATE_UPDATE echo");
    Check(tracker.selfConnectedAtUtc == 0,
        "other users' connected_at values do not populate selfConnectedAtUtc");

    const std::string joinSelf = R"({"guild_id":"111111111111111111","channel_id":"222222222222222222","user_id":"999","connected_at":1700001234})";
    tracker.ApplyDispatchEvent(L"VOICE_STATE_UPDATE", joinSelf, 0, joinSelf.size());
    Check(tracker.MemberCount(true, L"999") == 3 && tracker.selfConnectedAtUtc == 1700001234,
        "self VOICE_STATE_UPDATE echo does not double-count active self and captures Discord connected_at");

    const std::string muteToggleSelf = R"({"guild_id":"111111111111111111","channel_id":"222222222222222222","user_id":"999","self_mute":true})";
    tracker.ApplyDispatchEvent(L"VOICE_STATE_UPDATE", muteToggleSelf, 0, muteToggleSelf.size());
    Check(tracker.selfConnectedAtUtc == 1700001234,
        "self VOICE_STATE_UPDATE in same channel without connected_at preserves existing server timestamp");

    // Late READY_SUPPLEMENTAL lacking self must not wipe a newer VOICE_STATE_UPDATE connected_at.
    tracker.ApplyDispatchEvent(L"READY_SUPPLEMENTAL", readySuppData, 0, readySuppData.size());
    Check(tracker.selfConnectedAtUtc == 1700001234,
        "delayed READY_SUPPLEMENTAL without self does not clobber live VOICE_STATE_UPDATE connected_at");

    // Re-seed self in channelUserIds and verify leave of another user does not touch selfConnectedAtUtc.
    tracker.ApplyDispatchEvent(L"VOICE_STATE_UPDATE", joinSelf, 0, joinSelf.size());
    const std::string leaveOne = R"({"guild_id":"111111111111111111","channel_id":null,"user_id":"102"})";
    tracker.ApplyDispatchEvent(L"VOICE_STATE_UPDATE", leaveOne, 0, leaveOne.size());
    Check(tracker.MemberCount(true, L"999") == 2 && tracker.selfConnectedAtUtc == 1700001234,
        "VOICE_STATE_UPDATE with null channel_id decrements VC member count without clearing self connected_at");

    const std::string passiveV2 =
        R"({"guild_id":"111111111111111111","removed_voice_states":["101"],"updated_voice_states":[{"channel_id":"222222222222222222","user_id":"104"},{"channel_id":"222222222222222222","user_id":"105"},{"channel_id":"222222222222222222","user_id":"999","connected_at":1700002345000}]})";
    tracker.ApplyDispatchEvent(L"PASSIVE_UPDATE_V2", passiveV2, 0, passiveV2.size());
    Check(tracker.MemberCount(true, L"999") == 3 && tracker.selfConnectedAtUtc == 1700002345,
        "PASSIVE_UPDATE_V2 applies deltas and normalizes millisecond connected_at defensively");

    const std::string passiveV2RemoveSelf =
        R"({"guild_id":"111111111111111111","removed_voice_states":["999"],"updated_voice_states":[]})";
    tracker.ApplyDispatchEvent(L"PASSIVE_UPDATE_V2", passiveV2RemoveSelf, 0, passiveV2RemoveSelf.size());
    Check(tracker.selfConnectedAtUtc == 0,
        "PASSIVE_UPDATE_V2 removing self clears selfConnectedAtUtc");

    const std::string passiveV1 =
        R"({"guild_id":"111111111111111111","voice_states":[{"channel_id":"222222222222222222","user_id":"999","connected_at":1700003456}]})";
    tracker.ApplyDispatchEvent(L"PASSIVE_UPDATE_V1", passiveV1, 0, passiveV1.size());
    Check(tracker.MemberCount(true, L"999") == 1 && tracker.selfConnectedAtUtc == 1700003456,
        "PASSIVE_UPDATE_V1 replaces guild voice_states snapshot and captures self connected_at");

    const std::string leaveSelf = R"({"guild_id":"111111111111111111","channel_id":null,"user_id":"999"})";
    tracker.ApplyDispatchEvent(L"VOICE_STATE_UPDATE", leaveSelf, 0, leaveSelf.size());
    Check(tracker.selfConnectedAtUtc == 0,
        "self VOICE_STATE_UPDATE with null channel_id clears selfConnectedAtUtc");

    const std::string readySuppWithSelf =
        R"({"guilds":[{"id":"111111111111111111","voice_states":[{"channel_id":"222222222222222222","user_id":"999","connected_at":1700004567}]}]})";
    tracker.ApplyDispatchEvent(L"READY_SUPPLEMENTAL", readySuppWithSelf, 0, readySuppWithSelf.size());
    Check(tracker.selfConnectedAtUtc == 1700004567,
        "READY_SUPPLEMENTAL restores pre-existing self connected_at after restart or reconnect");

    tracker.SetTarget(L"111111111111111111", L"444444444444444444");
    Check(tracker.selfConnectedAtUtc == 0 && tracker.selfUserId == L"999",
        "changing target VC clears selfConnectedAtUtc while retaining selfUserId");
    const std::string newChannelSelf = R"({"guild_id":"111111111111111111","channel_id":"444444444444444444","user_id":"999","connected_at":1700005678})";
    tracker.ApplyDispatchEvent(L"VOICE_STATE_UPDATE", newChannelSelf, 0, newChannelSelf.size());
    Check(tracker.selfConnectedAtUtc == 1700005678,
        "selfUserId retained across target channel switches captures connected_at in the new channel");

    const std::string renameCh = R"({"id":"444444444444444444","name":"Late Night VC"})";
    tracker.ApplyDispatchEvent(L"CHANNEL_UPDATE", renameCh, 0, renameCh.size());
    Check(tracker.channelName == L"Late Night VC",
        "CHANNEL_UPDATE updates tracked VC channel name live");

    Check(BuildRequestChannelInfoPayloadJson("111111111111111111") ==
        R"({"op":43,"d":{"guild_id":"111111111111111111","fields":["voice_start_time"]}})",
        "Opcode 43 RequestChannelInfo payload serializes guild_id and voice_start_time field");

    const std::string channelInfoInt =
        R"({"guild_id":"111111111111111111","channels":[{"id":"999999999999999999","voice_start_time":1600000000},{"id":"444444444444444444","voice_start_time":1679127200}]})";
    tracker.ApplyDispatchEvent(L"CHANNEL_INFO", channelInfoInt, 0, channelInfoInt.size());
    Check(tracker.channelVoiceStartUtc == 1679127200,
        "CHANNEL_INFO extracts target channel integer voice_start_time");

    const std::string channelInfoIso =
        R"({"guild_id":"111111111111111111","channels":[{"id":"444444444444444444","voice_start_time":"2021-03-31T18:45:31.297561+00:00"}]})";
    tracker.ApplyDispatchEvent(L"CHANNEL_INFO", channelInfoIso, 0, channelInfoIso.size());
    Check(tracker.channelVoiceStartUtc == 1617216331,
        "CHANNEL_INFO also decodes ISO-8601 UTC voice_start_time timestamps accurately");

    const std::string startTimeUpdate =
        R"({"guild_id":"111111111111111111","id":"444444444444444444","voice_start_time":1690000000})";
    tracker.ApplyDispatchEvent(L"VOICE_CHANNEL_START_TIME_UPDATE", startTimeUpdate, 0, startTimeUpdate.size());
    Check(tracker.channelVoiceStartUtc == 1690000000,
        "VOICE_CHANNEL_START_TIME_UPDATE updates target channel global start timestamp live");

    const std::string wrongGuildStartUpdate =
        R"({"guild_id":"000000000000000000","id":"444444444444444444","voice_start_time":null})";
    tracker.ApplyDispatchEvent(L"VOICE_CHANNEL_START_TIME_UPDATE", wrongGuildStartUpdate, 0, wrongGuildStartUpdate.size());
    Check(tracker.channelVoiceStartUtc == 1690000000,
        "VOICE_CHANNEL_START_TIME_UPDATE from another guild does not clear target channel start time");

    const std::string clearStartTime =
        R"({"guild_id":"111111111111111111","id":"444444444444444444","voice_start_time":null})";
    tracker.ApplyDispatchEvent(L"VOICE_CHANNEL_START_TIME_UPDATE", clearStartTime, 0, clearStartTime.size());
    Check(tracker.channelVoiceStartUtc == 0,
        "VOICE_CHANNEL_START_TIME_UPDATE with null voice_start_time clears global VC start time");
}
}
int main() {
    try { FactoryDefaults(); PreviewAndReload(); SendingAndErrors(); RichMetadataAndButtons(); GatewayVoiceTrackerTests(); CancellationAndLifetime(); SlowConnectionSetup(); LoginPacing(); SnapshotStress(); CancellationRelayLifetime();
        std::cout << "Discord service fixture tests passed (" << checks << " checks; 40000 snapshot reads; 80000 relay reads; no real network or token files).\n"; return 0;
    } catch (const std::exception& error) { std::cerr << "Discord service fixture failure after " << checks << " checks: " << error.what() << "\n"; return 1; }
}
