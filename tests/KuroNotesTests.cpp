#include "../dependencies/content_sources/kuro_notes.inc"
#include "../dependencies/content_source_host.h"
#include <iostream>
#define DESKTOPSTUB_INERT_HARDWARE 1
static std::atomic<bool> g_running{true};
static void WakePollThread() {}
#include "../dependencies/DesktopStub/ga_kuro_provider.inc"

namespace {
int checks = 0, failures = 0;
void Check(bool value, const char* message) { ++checks; if (!value) { ++failures; std::cout << "FAIL: " << message << '\n'; } }
using namespace aip::kuro;
std::string RoleDocument(std::string base) {
    const auto details = L"{\"Base\":" + aip::Utf8ToWide(base) + L"}";
    return "{\"code\":0,\"data\":{\"Europe\":" + aip::JsonEscape(details) + "}}";
}
const std::string normalBase = R"({"Id":12345,"Name":"Rover","Energy":120,"MaxEnergy":240,"EnergyRecoverTime":1700003600,"StoreEnergy":20,"MaxStoreEnergy":480,"StoreEnergyRecoverTime":1700007200000,"Liveness":60,"LivenessMaxCount":100,"LivenessUnlock":true,"WeeklyInstCount":2})";
const std::string roleBody = RoleDocument(normalBase);
const Role role{L"12345",L"Europe",L"Rover",60};
void ParseTests() {
    auto result = ParseRoleResponse(roleBody, role, 1700000000);
    Check(result.state == State::Ok && result.current == 120 && result.maximum == 240 && result.recoverySeconds == 3600, "parse upstream Base waveplate fields and recovery timestamp");
    Check(result.refined == 20 && result.refinedMaximum == 480 && result.refinedRecoverySeconds == 7200, "millisecond refined-waveplate recovery timestamps");
    Check(result.activity == 60 && result.activityMaximum == 100 && result.activityUnlocked && result.weeklyChallengesRemaining == 2, "parse activity and remaining weekly challenges");
    Check(result.rows.size() == 4 && result.rows[0].label == L"Waveplates 120/240" && result.rows[0].value == L"Full in 1h 0m" && result.rows[2].value == L"60/100", "compose game-specific detail rows without fabricated maxima; the resource row matches the HoYo count-in-title shape");
    Check(result.playerId == L"12345" && result.playerName == L"Rover" && result.region == L"Europe", "retain selected role identity");
    result = ParseRoleResponse(RoleDocument(R"({"Id":12345,"Name":"Rover","Energy":240,"MaxEnergy":240})"), role, 1700000000);
    Check(result.state == State::Full && result.recoverySeconds == 0 && result.line2 == L"Full" && result.rows[0].label == L"Waveplates 240/240" && result.rows[0].value == L"Full", "full waveplates do not require a recovery timestamp");
    result = ParseRoleResponse(RoleDocument(R"({"Id":12345,"Name":"Rover","Energy":240,"MaxEnergy":240,"EnergyRecoverTime":null,"StoreEnergy":480,"MaxStoreEnergy":480,"StoreEnergyRecoverTime":""})"), role, 1700000000);
    Check(result.state == State::Full && result.recoverySeconds == 0 && result.refinedRecoverySeconds == 0, "null or empty recovery timestamps treat remaining recovery seconds as 0");
    result = ParseRoleResponse(RoleDocument(R"({"Id":12345,"Name":"Rover","Energy":1,"MaxEnergy":240})"), role, 1700000000);
    Check(result.state == State::Ok && result.recoverySeconds == -1 && result.line2 == L"Recovery unavailable" && result.rows[0].value == L"Recovery unavailable", "absent recovery remains unavailable instead of falsely Full");
    result = ParseRoleResponse(RoleDocument(R"({"Id":12345,"Name":"Rover","Energy":1,"MaxEnergy":240,"Liveness":0,"LivenessMaxCount":100,"LivenessUnlock":false})"), role);
    Check(result.rows.size() == 2 && result.rows[1].value == L"Not unlocked", "locked activities have explicit state");
    result = ParseRoleResponse(RoleDocument(R"({"Id":12345,"Name":"Rover","Energy":1,"MaxEnergy":240,"EnergyRecoverTime":0,"StoreEnergy":0,"MaxStoreEnergy":0,"Liveness":0,"LivenessMaxCount":0,"LivenessUnlock":false})"), role);
    Check(result.state == State::Ok && result.line2 == L"Recovery unavailable" && result.rows.size() == 2 && result.rows[1].value == L"Not unlocked", "unlocked-only maxima and expired countdowns never falsely report resource Full");
    for (const auto& base : std::vector<std::string>{
        R"({"Id":999,"Name":"Rover","Energy":1,"MaxEnergy":240})",
        R"({"Id":12345,"Name":"Rover","Energy":-1,"MaxEnergy":240})",
        R"({"Id":12345,"Name":"Rover","Energy":1,"MaxEnergy":0})",
        R"({"Id":12345,"Name":"Rover","Energy":2147483648,"MaxEnergy":240})",
        R"({"Id":12345,"Name":"Rover","Energy":1,"Energy":2,"MaxEnergy":240})",
        R"({"Id":12345,"Name":"Rover","nested":{"Energy":1,"MaxEnergy":240}})",
        R"({"Id":12345,"Name":"Rover","Energy":1,"MaxEnergy":240,"EnergyRecoverTime":"unknown"})",
        R"({"Id":12345,"Name":"Rover","Energy":1,"MaxEnergy":240,"StoreEnergy":10})",
        R"({"Id":12345,"Name":"Rover","Energy":1,"MaxEnergy":240,"Liveness":1,"LivenessMaxCount":100,"LivenessUnlock":"false"})"
    }) Check(ParseRoleResponse(RoleDocument(base), role).state == State::Error, "reject corrupt, duplicated, nested-only, mismatched, and unbounded game fields");
    Check(ParseRoleResponse("[]", role).state == State::Error && ParseRoleResponse(roleBody + "x", role).state == State::Error, "strict bounded JSON envelope");
    auto other = role; other.region = L"Asia";
    Check(ParseRoleResponse(roleBody, other).state == State::Error, "never silently take another region's data");
    std::int64_t epoch = 0;
    Check(detail::Timestamp("\"2023-11-14T22:13:20Z\"", epoch) && epoch == 1700000000, "UTC date recovery timestamp");
    Check(detail::Timestamp("\"2023-11-15T05:13:20.123+07:00\"", epoch) && epoch == 1700000000, "offset and fraction recovery timestamp");
    for (const auto* raw : {"\"2023-02-29T00:00:00Z\"", "\"2023-11-14T22:13:20\"", "\"2023-11-14T25:13:20Z\"", "\"2023-11-14T22:13:20+24:00\"", "-1"})
        Check(!detail::Timestamp(raw, epoch), "reject invalid or ambiguous recovery dates");
    Check(Recovery(INT_MAX - 59).size() < 32, "bounded duration formatting");
}
Configuration Settings() { Configuration cfg; cfg.gameToken = L"PRIVATE+TOKEN&VALUE"; cfg.deviceId = L"01234567-89AB-4DEF-8123-456789ABCDEF"; return cfg; }
std::string Discovery(bool multiple = false) {
    return "{\"code\":0,\"data\":{\"Europe\":" + aip::JsonEscape(L"{\"roleId\":12345,\"roleName\":\"Rover\",\"level\":60}") +
        (multiple ? ",\"Asia\":" + aip::JsonEscape(L"{\"roleId\":54321,\"roleName\":\"Other\",\"level\":10}") : "") + "}}";
}
void Respond(aip::HttpFetchResponse& response, const std::string& body) { response.statusCode = 200; response.body.assign(body.begin(), body.end()); }
void TransportTests() {
    auto cfg = Settings(); int calls = 0;
    const HttpTransport transport = [&](const aip::HttpFetchOptions& options, aip::HttpFetchResponse& response, std::wstring&) {
        Check(options.method == L"POST" && !options.followRedirects && options.allowNon2xx && options.url.find(cfg.gameToken) == std::wstring::npos, "all credential requests POST to fixed endpoints with redirects disabled and non-2xx diagnostics enabled");
        Check(options.timeout.count() > 0 && options.timeout <= std::chrono::seconds(cfg.timeoutSeconds) && options.maximumBytes == 1048576, "each request uses remaining whole-flow deadline and bounded bytes");
        if (++calls == 1) {
            Check(options.url == L"https://sdkapi.kurogame-service.com/sdkcom/v2/user/oauth/code/generate.lg" && options.body.find("PRIVATE%2BTOKEN%26VALUE") != std::string::npos && options.body.find("scope=launcher") != std::string::npos, "OAuth access token form encoding matches verified launcher flow");
            Respond(response, R"({"codes":0,"oauthCode":"CODE"})");
        } else if (calls == 2) {
            Check(options.url == L"https://pc-launcher-sdk-api.kurogame.net/game/queryPlayerInfo" && options.body == "{\"oauthCode\":\"CODE\"}", "role discovery request matches upstream");
            Respond(response, Discovery());
        } else {
            Check(options.url == L"https://pc-launcher-sdk-api.kurogame.net/game/queryRole" && options.body == "{\"oauthCode\":\"CODE\",\"playerId\":12345,\"region\":\"Europe\"}", "role query carries discovered region and numeric player ID");
            Respond(response, roleBody);
        }
        return true;
    };
    auto result = Fetch(cfg, transport);
    Check(calls == 3 && result.state == State::Ok && result.current == 120, "single overseas role auto-discovered and rendered through full adapter");
    cfg.playerId = L"12345"; cfg.region = L"Europe"; calls = 0;
    result = Fetch(cfg, [&](const auto& options, auto& response, auto&) {
        ++calls; Respond(response, calls == 1 ? R"({"codes":null,"oauthCode":"CODE"})" : roleBody);
        Check(calls == 1 || options.url.find(L"queryRole") != std::wstring::npos, "explicit role bypasses discovery"); return true;
    });
    Check(calls == 2 && result.state == State::Ok, "explicit UID and region use two requests");
    cfg = Settings(); calls = 0;
    result = Fetch(cfg, [&](const auto&, auto& response, auto&) { Respond(response, ++calls == 1 ? R"({"codes":0,"oauthCode":"CODE"})" : Discovery(true)); return true; });
    Check(calls == 2 && result.state == State::Error && result.line1 == L"Select a Wuthering Waves role", "multiple roles require explicit selection and never choose wrong account");
    std::vector<Role> roles; std::wstring error; calls = 0;
    Check(DiscoverRoles(cfg, roles, error, [&](const auto&, auto& response, auto&) { Respond(response, ++calls == 1 ? R"({"codes":0,"oauthCode":"CODE"})" : Discovery(true)); return true; }) && roles.size() == 2, "explicit setup can obtain game-identified role choices");
    calls = 0; result = Fetch(cfg, [&](const auto&, auto&, auto&) { ++calls; return false; }, {}, [] { return true; });
    Check(calls == 0 && result.state == State::Error, "cancel before OAuth never executes a transport");
    result = Fetch(cfg, [&](const auto&, auto&, auto& transportError) { transportError = cfg.gameToken + L" leaked server diagnostic"; return false; });
    Check(result.state == State::Error && result.failure==FailureKind::Transient && result.line2.find(cfg.gameToken) == std::wstring::npos, "transport diagnostics never echo game credentials and classify a temporary connection failure");
    result = Fetch(cfg, [&](const auto& options, auto& response, auto&) { Check(options.allowNon2xx, "Kuro requests allow non-2xx status inspection"); response.statusCode = 401; return true; });
    Check(result.state == State::Error && result.failure == FailureKind::Rejected && result.line2.find(L"HTTP 401") != std::wstring::npos, "HTTP 401 reaches the Kuro rejection diagnostic branch");
    result = Fetch(cfg, [&](const auto&, auto& response, auto&) { Respond(response, R"({"codes":-1,"message":"PRIVATE+TOKEN&VALUE"})"); return true; });
    Check(result.state == State::Error && result.line2.find(cfg.gameToken) == std::wstring::npos, "upstream API errors never echo game credentials");
    Check(result.failure==FailureKind::Rejected&&result.line2.find(L"code -1")!=std::wstring::npos&&result.line2.find(L"expired")==std::wstring::npos,
        "numeric OAuth rejection does not invent credential expiration or expose upstream messages");
    cfg.gameTokenProtected = L"protected-test"; calls = 0;
    result = Fetch(cfg, [&](const auto&, auto&, auto&) { ++calls; return false; }, [](const auto&, auto&) { return false; });
    Check(calls == 0 && result.state == State::Error, "protected credential failure never falls back to plaintext or starts network");
    result = Fetch(cfg, [&](const auto& options, auto& response, auto&) { ++calls; Check(options.body.find("RESOLVED") != std::string::npos, "decoder supplies token only to OAuth body"); Respond(response, R"({"codes":-1})"); return true; }, [](const auto&, auto& token) { token = L"RESOLVED"; return true; });
    Check(calls == 1 && result.state == State::Error, "optional account decoder is used");
    cfg = Settings(); cfg.playerId = L"12345"; cfg.region = L"Europe"; calls = 0;
    result = Fetch(cfg, [&](const auto&, auto& response, auto&) { Respond(response, ++calls == 1 ? R"({"codes":0,"oauthCode":"CODE"})" : R"({"code":1005})"); return true; });
    Check(calls == 5 && result.state == State::Error && result.failure==FailureKind::Transient && result.line2.find(L"1005")!=std::wstring::npos,
        "launcher retry matches the initial request plus three retries and reports a redacted stage/status");
    calls=0;result=Fetch(cfg,[&](const auto&,auto& response,auto&){++calls;
        Respond(response,calls==1?R"({"codes":0,"oauthCode":"CODE"})":calls<5?R"({"code":1005})":roleBody);return true;});
    Check(calls==5&&result.state==State::Ok,"a launcher result becoming ready on the fourth attempt is accepted");
    calls=0;bool returnedPending=false;unsigned cancelChecks=0;
    result=Fetch(cfg,[&](const auto&,auto& response,auto&){++calls;returnedPending=calls>1;
        Respond(response,calls==1?R"({"codes":0,"oauthCode":"CODE"})":R"({"code":1005})");return true;},{},[&]{return returnedPending&&++cancelChecks>=3;});
    Check(calls==2&&result.state==State::Error&&cancelChecks>=3,"cancellation interrupts retry spacing before another launcher request");
    auto shortDeadline=cfg;shortDeadline.timeoutSeconds=1;calls=0;
    result=Fetch(shortDeadline,[&](const auto&,auto& response,auto&){Respond(response,++calls==1?R"({"codes":0,"oauthCode":"CODE"})":R"({"code":1005})");return true;});
    Check(calls<=4&&result.state==State::Error,"retry spacing never extends the source's whole-flow deadline");
    cfg.gameToken.clear(); calls = 0;
    result = Fetch(cfg, [&](const auto&, auto&, auto&) { ++calls; return false; });
    Check(calls == 0 && result.line1 == L"Wuthering Waves setup", "unconfigured tile is inert and labels exact game credential");
}
void SettingsTests() {
    std::wstring error;
    for (auto item : {std::make_pair(L"GameToken", L"value\r\nInjected"), {L"PlayerId", L"hsr-123"}, {L"RefreshSeconds", L"1"}, {L"TimeoutSeconds", L"121"}, {L"MaximumBytes", L"999999999999"}}) {
        std::wstring value = item.second; Check(!NormalizeSetting(item.first, value, error), "reject unsafe or unbounded account settings");
    }
    std::wstring region = L" Europe "; Check(NormalizeSetting(L"Region", region, error) && region == L"Europe", "region preserves exact discovered dictionary key");
    auto cfg = Settings(), changed = cfg; changed.region = L"Asia";
    Check(ConfigurationKey(cfg) != ConfigurationKey(changed), "role changes invalidate provider state");
    changed = cfg; changed.gameTokenProtected = L"x";
    Check(ConfigurationKey(cfg) != ConfigurationKey(changed), "protected account changes invalidate provider state");
    aip::HttpFetchOptions options; Check(options.method == L"GET" && options.body.empty() && options.followRedirects, "shared HTTP defaults preserve existing callers");
    aip::HttpFetchResponse response; options.method = L"DELETE";
    Check(!aip::FetchHttpBytes(options, response, error), "shared HTTP rejects unsupported verbs before opening network");
    options.method = L"GET"; options.body = "credentials";
    Check(!aip::FetchHttpBytes(options, response, error), "shared HTTP rejects accidental GET bodies before opening network");
}
void ProviderTests() {
    ContentKuroProvider provider; auto cfg = Settings(); int calls = 0;
    provider.testTransport = [&](const auto&, auto& response, auto&) {
        Respond(response, ++calls == 1 ? R"({"codes":0,"oauthCode":"CODE"})" : calls == 2 ? Discovery() : roleBody); return true;
    };
    provider.Refresh(cfg, true); bool completed = false;
    auto result = provider.Read(cfg, &completed);
    Check(completed && result.state == State::Ok && calls == 3, "host per-tile provider completes injected token/discovery/query flow");
    provider.Refresh(cfg, true); result = provider.Read(cfg, &completed);
    Check(completed && calls == 3, "unchanged provider refresh uses result cache rather than repeating account/network work");
    auto changed = cfg; changed.region = L"Other";
    Check(provider.Read(changed).state == State::Loading, "old role result never publishes under changed settings");
    provider.Cancel();
    Check(provider.Read(cfg).state == State::Loading && !provider.source.HasPendingWork(), "cancel discards role result and pending demand");
    cfg.gameToken.clear(); provider.Refresh(cfg, true); result = provider.Read(cfg, &completed);
    Check(completed && result.state == State::Error && calls == 3 && !provider.source.HasPendingWork(), "unconfigured host tile is inert without creating account work");
    provider.Stop();

    ContentKuroProvider retained;auto selected=Settings();selected.playerId=L"12345";selected.region=L"Europe";
    bool offline=false,invalid=false;
    retained.testTransport=[&](const auto& options,auto& response,auto& transportError){
        if(offline){transportError=L"PRIVATE+TOKEN&VALUE raw upstream account diagnostic";return false;}
        Respond(response,invalid?"[]":options.url.find(L"oauth/code")!=std::wstring::npos?R"({"codes":0,"oauthCode":"CODE"})":roleBody);return true;
    };
    retained.Refresh(selected,true);result=retained.Read(selected,&completed);
    Check(completed&&result.state==State::Ok&&!result.stale&&!retained.ShouldNotifyFailure(),"healthy per-account baseline has no failure notice");
    offline=true;retained.Refresh(selected,true,true);result=retained.Read(selected,&completed);
    Check(completed&&result.state==State::Ok&&result.stale&&result.current==120&&result.rows.size()==5&&result.failure==FailureKind::Transient&&result.rows.front().value.find(L"Refreshed")!=std::wstring::npos,
        "temporary refresh failure retains the last successful same-account notes with explicit stale metadata");
    Check(result.diagnostic.find(L"last successful")!=std::wstring::npos&&result.diagnostic.find(selected.gameToken)==std::wstring::npos&&!retained.ShouldNotifyFailure(),
        "first transient failure is diagnostic-only and never leaks raw transport details");
    for(int i=0;i<10;++i)retained.Read(selected);
    Check(!retained.ShouldNotifyFailure(),"poll reads of one completed failure do not count as additional failed attempts");
    retained.Refresh(selected,true,true);result=retained.Read(selected);
    Check(result.stale&&!retained.ShouldNotifyFailure(),"a second completed transient refresh remains below the configurable default five-attempt notice threshold");
    for(int attempt=0;attempt<3;++attempt){retained.Refresh(selected,true,true);result=retained.Read(selected);}
    Check(result.stale&&retained.ShouldNotifyFailure(),"fifth completed transient refresh reaches the configured default notice threshold");
    offline=false;retained.Refresh(selected,true,true);result=retained.Read(selected);
    Check(!result.stale&&result.failure==FailureKind::None&&!retained.ShouldNotifyFailure(),"successful refresh clears stale state and resets transient failure threshold");
    const auto normalTransport=retained.testTransport;
    retained.testTransport=[](const auto&,auto&,auto&)->bool{throw std::runtime_error("PRIVATE+TOKEN&VALUE upstream exception");};
    retained.Refresh(selected,true,true);result=retained.Read(selected);
    const auto exceptionSequence=result.refreshSequence;
    Check(result.stale&&result.failure==FailureKind::Transient&&exceptionSequence!=0&&!retained.ShouldNotifyFailure()&&result.diagnostic.find(selected.gameToken)==std::wstring::npos,
        "throwing transport has one nonzero completed attempt identity and a sanitized transient diagnostic");
    for(int i=0;i<10;++i)result=retained.Read(selected);
    Check(result.refreshSequence==exceptionSequence&&!retained.ShouldNotifyFailure(),"repeated reads of a throwing transport result cannot inflate its failure attempt count");
    retained.Refresh(selected,true,true);result=retained.Read(selected);
    Check(result.refreshSequence!=exceptionSequence&&!retained.ShouldNotifyFailure(),"a new throwing transport attempt advances actual attempt count without bypassing the five-attempt policy");
    retained.testTransport=normalTransport;retained.Refresh(selected,true,true);retained.Read(selected);
    invalid=true;retained.Refresh(selected,true,true);result=retained.Read(selected);
    Check(result.stale&&result.failure==FailureKind::InvalidData&&!retained.ShouldNotifyFailure(),"invalid service data preserves notes and follows the configured completed-attempt threshold");
    auto otherAccount=selected;otherAccount.playerId=L"99999";retained.Refresh(otherAccount,true,true);result=retained.Read(otherAccount);
    Check(result.state==State::Loading&&!result.stale&&result.rows.empty(),"account changes cannot expose another role's retained notes while quietly waiting for first success");
    retained.Cancel();Check(retained.Read(selected).state==State::Loading&&!retained.ShouldNotifyFailure(),"cancel releases retained account data and notice state");retained.Stop();
}
void AutoRefreshProviderTests(){
    std::wstring error,val=L"bad\nauto";
    Check(!NormalizeSetting(L"AutoToken",val,error),"AutoToken rejects multiline input");
    val=L"has space";Check(!NormalizeSetting(L"AutoTokenProtected",val,error),"AutoTokenProtected rejects whitespace");
    val=L"bad\ncuid";Check(!NormalizeSetting(L"Cuid",val,error),"Cuid rejects multiline input");
    auto baseCfg=Settings(),modCfg=baseCfg;modCfg.autoToken=L"AUTO-A";
    Check(ConfigurationKey(baseCfg)!=ConfigurationKey(modCfg),"autoToken changes invalidate provider key");
    modCfg=baseCfg;modCfg.cuid=L"123456";
    Check(ConfigurationKey(baseCfg)!=ConfigurationKey(modCfg),"cuid changes invalidate provider key");

    ContentKuroProvider provider;auto cfg=Settings();
    cfg.gameToken=L"EXPIRED-GAME-TOKEN";cfg.autoToken=L"PRIVATE-AUTO-TOKEN";cfg.cuid=L"123456";
    cfg.playerId=L"12345";cfg.region=L"Europe";
    int calls=0,refreshCallbacks=0;std::wstring savedToken,savedAuto,savedCuid;int savedExpires=0;
    provider.onTokensRefreshed=[&](const std::wstring& tok,const std::wstring& aut,const std::wstring& cuid,int exp){
        ++refreshCallbacks;savedToken=tok;savedAuto=aut;savedCuid=cuid;savedExpires=exp;
    };
    provider.testTransport=[&](const auto& options,auto& response,auto&){
        ++calls;
        if(options.url.find(L"oauth/code/generate.lg")!=std::wstring::npos){
            if(options.body.find("EXPIRED-GAME-TOKEN")!=std::string::npos){Respond(response,R"({"codes":-3})");return true;}
            Check(options.body.find("FRESH-GAME-TOKEN")!=std::string::npos,"retried OAuth request uses refreshed game token");
            Respond(response,R"({"codes":0,"oauthCode":"CODE"})");return true;
        }
        if(options.url.find(L"login/auto.lg")!=std::wstring::npos){
            Check(options.body.find("token=PRIVATE-AUTO-TOKEN")!=std::string::npos&&options.body.find("cuid=123456")!=std::string::npos,
                "provider auto-refresh sends stored autoToken and cuid");
            Respond(response,R"({"codes":0,"code":"NEW-AUTH-CODE","autoToken":"ROTATED-AUTO-TOKEN","cuid":"123456"})");return true;
        }
        if(options.url.find(L"auth/getToken.lg")!=std::wstring::npos){
            Respond(response,R"({"codes":0,"access_token":"FRESH-GAME-TOKEN","expires_in":259200})");return true;
        }
        Respond(response,roleBody);return true;
    };
    provider.Refresh(cfg,true);bool completed=false;auto res=provider.Read(cfg,&completed);
    Check(completed&&calls==5&&res.state==State::Ok&&res.current==120&&!res.stale&&!provider.health->authRejected,
        "provider automatically refreshes expired game token on code -3 and retries role fetch");
    Check(refreshCallbacks==1&&savedToken==L"FRESH-GAME-TOKEN"&&savedAuto==L"ROTATED-AUTO-TOKEN"&&savedCuid==L"123456"&&savedExpires==259200,
        "provider invokes onTokensRefreshed with rotated tokens and expiry");
    provider.Stop();

    ContentKuroProvider dpapiProvider;auto dpapiCfg=Settings();
    dpapiCfg.gameToken=L"EXPIRED-GAME-TOKEN";dpapiCfg.autoToken.clear();dpapiCfg.autoTokenProtected=L"DPAPI-BLOB";
    dpapiCfg.cuid=L"123456";dpapiCfg.playerId=L"12345";dpapiCfg.region=L"Europe";
    int dpapiCallbacks=0;
    dpapiProvider.testDecoder=[](const std::wstring& blob,std::wstring& out){
        if(blob==L"DPAPI-BLOB"){out=L"DECODED-AUTO-TOKEN";return true;}
        return false;
    };
    dpapiProvider.onTokensRefreshed=[&](const std::wstring&,const std::wstring&,const std::wstring&,int){++dpapiCallbacks;};
    dpapiProvider.testTransport=[&](const auto& options,auto& response,auto&){
        if(options.url.find(L"oauth/code/generate.lg")!=std::wstring::npos){
            Respond(response,options.body.find("EXPIRED-GAME-TOKEN")!=std::string::npos?R"({"codes":-3})":R"({"codes":0,"oauthCode":"CODE"})");
            return true;
        }
        if(options.url.find(L"login/auto.lg")!=std::wstring::npos){
            Check(options.body.find("token=DECODED-AUTO-TOKEN")!=std::string::npos,"protected autoToken is decoded via CredentialDecoder");
            Respond(response,R"({"codes":0,"code":"NEW-AUTH-CODE","autoToken":"ROTATED-AUTO-TOKEN"})");return true;
        }
        if(options.url.find(L"auth/getToken.lg")!=std::wstring::npos){
            Respond(response,R"({"codes":0,"access_token":"FRESH-GAME-TOKEN","expires_in":259200})");return true;
        }
        Respond(response,roleBody);return true;
    };
    dpapiProvider.Refresh(dpapiCfg,true);res=dpapiProvider.Read(dpapiCfg,&completed);
    Check(completed&&res.state==State::Ok&&dpapiCallbacks==1,"protected autoToken refreshes expired game token cleanly");
    dpapiProvider.Stop();

    ContentKuroProvider failedProvider;auto failCfg=cfg;
    int failRefreshCallbacks=0;std::wstring loggedFailure;
    failedProvider.onTokensRefreshed=[&](const std::wstring&,const std::wstring&,const std::wstring&,int){++failRefreshCallbacks;};
    failedProvider.onAutoRefreshLog=[&](const std::wstring& msg){loggedFailure=msg;};
    failedProvider.testTransport=[&](const auto& options,auto& response,auto&){
        if(options.url.find(L"login/auto.lg")!=std::wstring::npos){
            Respond(response,R"({"codes":20000,"error_description":"PRIVATE-AUTO-TOKEN"})");return true;
        }
        Respond(response,R"({"codes":-3})");return true;
    };
    failedProvider.Refresh(failCfg,true);res=failedProvider.Read(failCfg,&completed);
    Check(completed&&res.state==State::Error&&res.failure==FailureKind::Rejected&&failedProvider.health->authRejected&&failRefreshCallbacks==0,
        "failed auto-refresh preserves FailureKind::Rejected and stops background polling");
    Check(loggedFailure.find(L"20000")!=std::wstring::npos&&loggedFailure.find(L"PRIVATE-AUTO-TOKEN")==std::wstring::npos,
        "failed auto-refresh logs non-secret diagnostic without leaking autoToken");
    failedProvider.Stop();

    ContentKuroProvider transientProvider;auto transientCfg=cfg;transientCfg.deviceId.clear();
    bool autoOffline=true;int autoAttempts=0;
    transientProvider.testTransport=[&](const auto& options,auto& response,std::wstring& err){
        if(options.url.find(L"login/auto.lg")!=std::wstring::npos){
            ++autoAttempts;
            if(autoOffline){err=L"temporary timeout";return false;}
            Respond(response,R"({"codes":0,"code":"NEW-AUTH-CODE","autoToken":"ROTATED-AUTO-TOKEN","cuid":"123456"})");return true;
        }
        if(options.url.find(L"auth/getToken.lg")!=std::wstring::npos){
            Respond(response,R"({"codes":0,"access_token":"FRESH-GAME-TOKEN","expires_in":259200})");return true;
        }
        if(options.url.find(L"oauth/code/generate.lg")!=std::wstring::npos){
            Respond(response,options.body.find("EXPIRED-GAME-TOKEN")!=std::string::npos?R"({"codes":-3})":R"({"codes":0,"oauthCode":"CODE"})");
            return true;
        }
        Respond(response,roleBody);return true;
    };
    transientProvider.Refresh(transientCfg,true);res=transientProvider.Read(transientCfg,&completed);
    Check(completed&&autoAttempts==1&&res.state==State::Loading&&res.failure==FailureKind::Transient&&!transientProvider.health->authRejected,
        "transient auto-refresh transport failure uses fallback deviceId and does not permanently lock out polling");
    autoOffline=false;transientProvider.Refresh(transientCfg,true,true);res=transientProvider.Read(transientCfg,&completed);
    Check(completed&&autoAttempts==2&&res.state==State::Ok&&res.current==120&&!transientProvider.health->authRejected,
        "subsequent auto-refresh succeeds after transient failure clears");
    transientProvider.Stop();
}
void HealthProviderTests(){
    ContentKuroProvider provider;auto cfg=Settings();cfg.playerId=L"12345";cfg.region=L"Europe";
    std::atomic<std::uint64_t> now{0};provider.testNow=[&]{return now.load();};bool offline=false;unsigned requests=0;
    provider.testTransport=[&](const auto& options,auto& response,auto&){++requests;if(offline)return false;
        Respond(response,options.url.find(L"oauth/code")!=std::wstring::npos?R"({"codes":0,"oauthCode":"CODE"})":roleBody);return true;};
    provider.Refresh(cfg,true);bool completed=false;auto result=provider.Read(cfg,&completed);
    Check(completed&&provider.HealthState().hasSuccess&&provider.HealthState().attempts==1&&result.rows.size()==4,"worker completion captures success time and useful rows before any age decoration");
    offline=true;now=300000;provider.Refresh(cfg,true,true);result=provider.Read(cfg);
    Check(result.stale&&result.rows.front().value==L"Refreshed 5m ago"&&result.rows[1].label.find(L"120/240")!=std::wstring::npos,"stale presentation shows configurable last-success age without replacing original resource values");
    const auto failureCount=provider.HealthState().consecutiveFailures;const auto calls=requests;
    for(int i=0;i<50;++i)result=provider.Read(cfg);
    Check(provider.HealthState().consecutiveFailures==failureCount&&requests==calls,"many idle reads start no HTTP and add no failed source attempts");
    aip::source_health::Configuration policy;policy.tileFailureAttempts=0;policy.tileFailureSeconds=600;policy.popupFailureAttempts=7;
    now=899999;result=provider.Read(cfg,policy);Check(result.rows.front().value.find(L"Refresh delayed")==std::wstring::npos&&!provider.ShouldNotifyFailure(policy),"independent elapsed tile gate stays quiet before its exact deadline");
    now=900000;result=provider.Read(cfg,policy);Check(result.rows.front().value.find(L"Refresh delayed")!=std::wstring::npos&&!provider.ShouldNotifyFailure(policy)&&provider.HealthState().consecutiveFailures==1,"elapsed time opens tile error without adding attempts or prematurely notifying");
    policy.tileFailureMode=L"Off";policy.popupFailureAttempts=1;
    Check(provider.Read(cfg,policy).rows.front().value.find(L"Refresh delayed")==std::wstring::npos&&provider.ShouldNotifyFailure(policy),"tile failure text and popup failure can be controlled independently");
    policy.tileFailureMode=L"Replace";result=provider.Read(cfg,policy);Check(result.state==State::Error&&result.rows.size()==1,"explicit Replace policy hides retained resources only in the presentation");
    policy.tileFailureMode=L"Append";result=provider.Read(cfg,policy);Check(result.stale&&result.current==120&&result.rows.size()==5,"changing presentation policy recovers retained resources without another source request");
    policy.popupFailureEnabled=false;Check(!provider.ShouldNotifyFailure(policy),"per-tile popup disabling is independent of retained tile values");
    policy.ageDisplay=L"Off";policy.tileFailureMode=L"Off";result=provider.Read(cfg,policy);Check(result.rows.size()==4&&result.stale,"age can be hidden while stale resource values stay intact");
    offline=false;now=960000;provider.Refresh(cfg,true,true);result=provider.Read(cfg);
    Check(!result.stale&&result.rows.size()==4&&provider.HealthState().consecutiveFailures==0&&!provider.ShouldNotifyFailure(),"a successful completed refresh removes age/error rows and resets failure notices");
    policy={};policy.ageDisplay=L"Always";now=1260000;result=provider.Read(cfg,policy);Check(result.rows.front().value==L"Refreshed 5m ago","optional healthy age uses actual completion time and no extra timer");
    policy.ageTemplate=L"%tile% refreshed %age% ago";result=provider.Read(cfg,policy,nullptr,L"Named WuWa");Check(result.rows.front().value==L"Named WuWa refreshed 5m ago","tile templates receive the same human-readable tile-name context as popup templates");
    auto slower=cfg;slower.refreshSeconds=600;offline=true;now=1320000;provider.Refresh(slower,true);result=provider.Read(slower);
    Check(result.stale&&result.current==120&&provider.HealthState().lastSuccess==960000&&provider.HealthState().consecutiveFailures==1,"changing cadence keeps same-account last-good data and its true success time");
    provider.Cancel();Check(!provider.HealthState().hasSuccess&&!provider.HealthState().failing,"cancel or account change discards previous account health and last-success data");provider.Stop();

    ContentKuroProvider rejected;auto rejCfg=Settings();rejCfg.playerId=L"12345";rejCfg.region=L"Europe";
    std::atomic<std::uint64_t> rejNow{0};rejected.testNow=[&]{return rejNow.load();};
    bool tokenRejected=true;unsigned rejCalls=0;
    rejected.testTransport=[&](const auto& options,auto& response,auto&){++rejCalls;
        if(tokenRejected){Respond(response,R"({"codes":-3})");return true;}
        Respond(response,options.url.find(L"oauth/code")!=std::wstring::npos?R"({"codes":0,"oauthCode":"CODE"})":roleBody);return true;};
    rejected.Refresh(rejCfg,true);auto rejRes=rejected.Read(rejCfg);
    Check(rejCalls==1&&rejRes.failure==FailureKind::Rejected,"rejected token records FailureKind::Rejected");
    rejNow=86400000ULL;rejected.Refresh(rejCfg,true,false);
    Check(rejCalls==1,"rejected token stops automatic background polling even after 24 hours");
    tokenRejected=false;rejected.Refresh(rejCfg,true,true);rejRes=rejected.Read(rejCfg);
    Check(rejCalls==3&&rejRes.state==State::Ok,"manual force refresh clears auth-rejected stop gate");
    tokenRejected=true;rejected.Refresh(rejCfg,true,true);
    const unsigned afterSecondReject=rejCalls;rejNow+=86400000ULL;rejected.Refresh(rejCfg,true,false);
    Check(rejCalls==afterSecondReject,"automatic polling remains stopped after subsequent rejection");
    tokenRejected=false;rejCfg.gameToken=L"NEW-SYNTHETIC-TOKEN";rejected.Refresh(rejCfg,true,false);rejRes=rejected.Read(rejCfg);
    Check(rejCalls>afterSecondReject&&rejRes.state==State::Ok,"updating credentials clears auth-rejected state and resumes polling");
    rejected.Stop();
}
}
int main() {
    ParseTests(); TransportTests(); SettingsTests(); ProviderTests();HealthProviderTests();AutoRefreshProviderTests();
    std::cout << checks << " checks, " << failures << " failures\n";
    return failures ? 1 : 0;
}
