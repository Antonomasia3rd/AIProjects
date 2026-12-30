#pragma once
// Pure serialization and parsing shared by the native Gateway and its inert
// contract tests. The IDENTIFY body contains the supplied secret: never log or
// persist it.
#include "../desktop_app_baseline.h"
namespace aip { namespace discord {
inline std::string BuildGatewayIdentifyBody(const std::wstring& token,const std::string& properties,
    const std::string& clientState,int capabilities,const std::string& presence,bool readerOnly){
    std::string data="{\"token\":"+aip::JsonEscape(token)+",\"capabilities\":"+std::to_string(capabilities)+
        ",\"properties\":"+properties+",\"compress\":false,\"client_state\":"+clientState;
    if(!readerOnly)data+=",\"presence\":"+presence;
    data+='}';return data;
}
// HELLO (op 10) carries heartbeat_interval inside "d":
// {"t":null,"s":null,"op":10,"d":{"heartbeat_interval":41250,...}}.
// aip::FindJsonFieldValue reads only the object it is given, so the field is
// looked up inside "d". Returns 0 unless it is a positive JSON integer.
inline int GatewayHelloHeartbeatIntervalMs(const std::string& hello){
    size_t key=0,start=0,end=0;
    if(!aip::FindJsonFieldValue(hello,"d",key,start,end)||start>=hello.size()||hello[start]!='{')return 0;
    const std::string data=hello.substr(start,end-start);
    if(!aip::FindJsonFieldValue(data,"heartbeat_interval",key,start,end))return 0;
    while(end>start&&aip::JsonIsWhitespace(data[end-1]))--end;
    if(start==end||end-start>9||!aip::JsonIsNonZeroDigit(data[start]))return 0;
    int interval=0;
    for(size_t pos=start;pos<end;++pos){if(!aip::JsonIsDigit(data[pos]))return 0;interval=interval*10+(data[pos]-'0');}
    return interval;
}
inline bool IsDiscordSnowflake(const std::wstring& value) {
    if (value.size() < 17 || value.size() > 20) return false;
    for (wchar_t ch : value) {
        if (ch < L'0' || ch > L'9') return false;
    }
    return true;
}

inline std::string BuildVoiceStateUpdatePayloadJson(
    const std::string& guildId,
    const std::string& channelId,
    bool selfMute,
    bool selfDeaf)
{
    std::string json = "{\"op\":4,\"d\":{\"guild_id\":\"";
    json += guildId;
    json += "\",\"channel_id\":";
    if (channelId.empty()) {
        json += "null";
    } else {
        json += "\"";
        json += channelId;
        json += "\"";
    }
    json += ",\"self_mute\":";
    json += selfMute ? "true" : "false";
    json += ",\"self_deaf\":";
    json += selfDeaf ? "true" : "false";
    json += "}}";
    return json;
}

inline std::string BuildVoiceStateLeavePayloadJson(const std::string& guildId) {
    return BuildVoiceStateUpdatePayloadJson(guildId, "", false, false);
}

inline std::string BuildRequestChannelInfoPayloadJson(const std::string& guildId) {
    return "{\"op\":43,\"d\":{\"guild_id\":\"" + guildId + "\",\"fields\":[\"voice_start_time\"]}}";
}
} }
