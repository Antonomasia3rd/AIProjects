#pragma once
// Zero-copy Discord Gateway voice-channel metadata, timers, & occupancy tracker.
// Reads only already-received Gateway dispatch payloads (READY,
// READY_SUPPLEMENTAL, GUILD_CREATE, CHANNEL_CREATE, CHANNEL_UPDATE,
// CHANNEL_INFO, VOICE_CHANNEL_START_TIME_UPDATE, VOICE_STATE_UPDATE,
// PASSIVE_UPDATE_V1, PASSIVE_UPDATE_V2) with no retention of unrelated guilds.
#include "../core.inc"
#include <algorithm>
#include <climits>
#include <cstdint>
#include <cstring>
#include <set>
#include <string>

namespace aip { namespace discord {
namespace voice_json_detail {
inline void SkipWs(const std::string& json, size_t& pos, size_t end) {
    while (pos < end && aip::JsonIsWhitespace(json[pos])) ++pos;
}

inline size_t RangeValueEnd(const std::string& json, size_t start, size_t limit) {
    const size_t valueEnd = aip::JsonValueEnd(json, start);
    return (valueEnd == std::string::npos || valueEnd > limit) ? std::string::npos : valueEnd;
}

inline bool FindObjectFieldInRange(const std::string& json, size_t objStart, size_t objEnd,
    const char* key, size_t& valueStartOut, size_t& valueEndOut) {
    valueStartOut = std::string::npos;
    valueEndOut = std::string::npos;
    if (!key || !*key || objStart >= objEnd || objEnd > json.size()) return false;
    size_t pos = objStart;
    SkipWs(json, pos, objEnd);
    if (pos >= objEnd || json[pos] != '{') return false;
    ++pos;
    const size_t keyLen = std::strlen(key);
    bool first = true;
    while (pos < objEnd) {
        SkipWs(json, pos, objEnd);
        if (pos >= objEnd || json[pos] == '}') return false;
        if (!first) {
            if (json[pos] != ',') return false;
            ++pos;
            SkipWs(json, pos, objEnd);
            if (pos >= objEnd || json[pos] == '}') return false;
        }
        first = false;
        if (json[pos] != '"') return false;
        const size_t strEnd = aip::JsonStringEnd(json, pos);
        if (strEnd == std::string::npos || strEnd > objEnd) return false;
        size_t colon = strEnd;
        SkipWs(json, colon, objEnd);
        if (colon >= objEnd || json[colon] != ':') return false;
        size_t valStart = colon + 1;
        SkipWs(json, valStart, objEnd);
        const size_t valEnd = RangeValueEnd(json, valStart, objEnd);
        if (valEnd == std::string::npos || valEnd < valStart) return false;
        std::string decodedKey;
        if (aip::DecodeJsonStringUtf8Range(json, pos, strEnd, decodedKey) &&
            decodedKey.size() == keyLen && decodedKey.compare(0, keyLen, key) == 0) {
            valueStartOut = valStart;
            valueEndOut = valEnd;
            return true;
        }
        pos = valEnd;
    }
    return false;
}

inline bool TryExtractStringInRange(const std::string& json, size_t objStart, size_t objEnd,
    const char* key, std::wstring& valueOut) {
    valueOut.clear();
    size_t valStart = 0, valEnd = 0;
    if (!FindObjectFieldInRange(json, objStart, objEnd, key, valStart, valEnd)) return false;
    if (valStart >= valEnd || json[valStart] != '"') return false;
    return aip::DecodeJsonStringRange(json, valStart, valEnd, valueOut);
}

inline bool TryParseIso8601UtcSeconds(const std::string& iso, std::int64_t& valueOut) {
    valueOut = 0;
    if (iso.size() < 20) return false;
    auto parseDigits = [&](size_t pos, size_t count, int& out) -> bool {
        if (pos + count > iso.size()) return false;
        int v = 0;
        for (size_t i = 0; i < count; ++i) {
            const char c = iso[pos + i];
            if (c < '0' || c > '9') return false;
            v = v * 10 + (c - '0');
        }
        out = v;
        return true;
    };
    int year = 0, month = 0, day = 0, hour = 0, minute = 0, second = 0;
    if (!parseDigits(0, 4, year) || iso[4] != '-' ||
        !parseDigits(5, 2, month) || iso[7] != '-' ||
        !parseDigits(8, 2, day) || (iso[10] != 'T' && iso[10] != 't' && iso[10] != ' ') ||
        !parseDigits(11, 2, hour) || iso[13] != ':' ||
        !parseDigits(14, 2, minute) || iso[16] != ':' ||
        !parseDigits(17, 2, second)) {
        return false;
    }
    if (year < 1970 || year > 9999 || month < 1 || month > 12 || day < 1 || day > 31 ||
        hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 60) {
        return false;
    }
    size_t pos = 19;
    if (pos < iso.size() && iso[pos] == '.') {
        ++pos;
        const size_t fracStart = pos;
        while (pos < iso.size() && iso[pos] >= '0' && iso[pos] <= '9') ++pos;
        if (pos == fracStart) return false;
    }
    std::int64_t tzOffsetSeconds = 0;
    if (pos >= iso.size()) return false;
    if (iso[pos] == 'Z' || iso[pos] == 'z') {
        ++pos;
    } else if (iso[pos] == '+' || iso[pos] == '-') {
        const int sign = iso[pos] == '+' ? 1 : -1;
        ++pos;
        int tzH = 0, tzM = 0;
        if (!parseDigits(pos, 2, tzH)) return false;
        pos += 2;
        if (pos < iso.size() && iso[pos] == ':') ++pos;
        if (!parseDigits(pos, 2, tzM)) return false;
        pos += 2;
        if (tzH > 23 || tzM > 59) return false;
        tzOffsetSeconds = static_cast<std::int64_t>(sign) * (tzH * 3600 + tzM * 60);
    } else {
        return false;
    }
    if (pos != iso.size()) return false;
    static const int kDaysInMonth[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    const bool leap = (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
    const int maxDay = (month == 2 && leap) ? 29 : kDaysInMonth[month - 1];
    if (day > maxDay) return false;
    const std::int64_t y = year - (month <= 2 ? 1 : 0);
    const std::int64_t era = (y >= 0 ? y : y - 399) / 400;
    const std::int64_t yoe = y - era * 400;
    const std::int64_t doy = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
    const std::int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    const std::int64_t days = era * 146097 + doe - 719468;
    const std::int64_t utc = days * 86400 + hour * 3600 + minute * 60 + (second == 60 ? 59 : second) - tzOffsetSeconds;
    if (utc <= 0) return false;
    valueOut = utc;
    return true;
}

inline bool TryExtractUnixTimestampSecondsInRange(const std::string& json, size_t objStart, size_t objEnd,
    const char* key, std::int64_t& valueOut) {
    valueOut = 0;
    size_t valStart = 0, valEnd = 0;
    if (!FindObjectFieldInRange(json, objStart, objEnd, key, valStart, valEnd)) return false;
    while (valEnd > valStart && aip::JsonIsWhitespace(json[valEnd - 1])) --valEnd;
    if (valStart >= valEnd) return false;
    if (json[valStart] == '"') {
        std::string decoded;
        if (!aip::DecodeJsonStringUtf8Range(json, valStart, valEnd, decoded) || decoded.empty()) return false;
        if (TryParseIso8601UtcSeconds(decoded, valueOut)) return true;
        if (!aip::JsonIsNonZeroDigit(decoded[0])) return false;
        std::int64_t value = 0;
        for (char ch : decoded) {
            if (!aip::JsonIsDigit(ch)) return false;
            if (value > (INT64_MAX - 9) / 10) return false;
            value = value * 10 + (ch - '0');
        }
        if (value >= 100000000000LL) value /= 1000;
        if (value <= 0) return false;
        valueOut = value;
        return true;
    }
    if (!aip::JsonIsNonZeroDigit(json[valStart])) return false;
    std::int64_t value = 0;
    for (size_t pos = valStart; pos < valEnd; ++pos) {
        const char ch = json[pos];
        if (!aip::JsonIsDigit(ch)) return false;
        if (value > (INT64_MAX - 9) / 10) return false;
        value = value * 10 + (ch - '0');
    }
    // Discord voice timestamps are Unix seconds; normalize accidental
    // millisecond timestamps (>= 1e11) defensively.
    if (value >= 100000000000LL) value /= 1000;
    if (value <= 0) return false;
    valueOut = value;
    return true;
}

inline bool HasNullFieldInRange(const std::string& json, size_t objStart, size_t objEnd, const char* key) {
    size_t valStart = 0, valEnd = 0;
    if (!FindObjectFieldInRange(json, objStart, objEnd, key, valStart, valEnd)) return false;
    while (valEnd > valStart && aip::JsonIsWhitespace(json[valEnd - 1])) --valEnd;
    return (valEnd - valStart) == 4 && json.compare(valStart, 4, "null") == 0;
}

template <class Fn>
inline bool ForEachArrayElementInRange(const std::string& json, size_t arrStart, size_t arrEnd, Fn&& fn) {
    if (arrStart >= arrEnd || arrEnd > json.size()) return false;
    size_t pos = arrStart;
    SkipWs(json, pos, arrEnd);
    if (pos >= arrEnd || json[pos] != '[') return false;
    ++pos;
    bool first = true;
    while (pos < arrEnd) {
        SkipWs(json, pos, arrEnd);
        if (pos >= arrEnd || json[pos] == ']') return true;
        if (!first) {
            if (json[pos] != ',') return false;
            ++pos;
            SkipWs(json, pos, arrEnd);
            if (pos >= arrEnd || json[pos] == ']') return true;
        }
        first = false;
        const size_t elemEnd = RangeValueEnd(json, pos, arrEnd);
        if (elemEnd == std::string::npos || elemEnd <= pos) return false;
        if (!fn(pos, elemEnd)) return true;
        pos = elemEnd;
    }
    return false;
}

inline std::wstring SanitizeVoiceLabel(const std::wstring& value, size_t maxLength = 64) {
    std::wstring clean;
    clean.reserve((std::min)(value.size(), maxLength));
    for (wchar_t ch : value) {
        if (ch < 0x20 || ch == 0x7f) continue;
        clean.push_back(ch);
        if (clean.size() >= maxLength) break;
    }
    return aip::Trim(clean);
}
} // namespace voice_json_detail

struct GatewayVoiceTracker {
    std::wstring targetGuildId;
    std::wstring targetChannelId;
    std::wstring selfUserId;
    std::wstring channelName;
    std::wstring guildName;
    std::set<std::wstring> channelUserIds;
    std::int64_t selfConnectedAtUtc = 0;
    std::int64_t channelVoiceStartUtc = 0;
    bool memberCountKnown = false;

    void SetSelfUserId(const std::wstring& userId) {
        const auto cleanUser = aip::Trim(userId);
        if (cleanUser == selfUserId) return;
        selfUserId = cleanUser;
        selfConnectedAtUtc = 0;
    }

    void SetTarget(const std::wstring& guildId, const std::wstring& channelId) {
        const auto cleanGuild = aip::Trim(guildId);
        const auto cleanChannel = aip::Trim(channelId);
        if (cleanGuild == targetGuildId && cleanChannel == targetChannelId) return;
        targetGuildId = cleanGuild;
        targetChannelId = cleanChannel;
        Reset();
    }

    void Reset() {
        channelName.clear();
        guildName.clear();
        channelUserIds.clear();
        selfConnectedAtUtc = 0;
        channelVoiceStartUtc = 0;
        memberCountKnown = false;
    }

    int MemberCount(bool selfVoiceActive, const std::wstring& currentSelfUserId) const {
        if (!memberCountKnown) return -1;
        int count = static_cast<int>(channelUserIds.size());
        const auto& effectiveSelf = !currentSelfUserId.empty() ? currentSelfUserId : selfUserId;
        if (selfVoiceActive && !effectiveSelf.empty() && channelUserIds.count(effectiveSelf) == 0) {
            ++count;
        }
        return count;
    }

    void ApplyDispatchEvent(const std::wstring& eventName, const std::string& json, size_t dataStart, size_t dataEnd) {
        using namespace voice_json_detail;
        if (dataStart >= dataEnd || dataEnd > json.size() || json[dataStart] != '{') {
            return;
        }

        if (eventName == L"READY") {
            size_t userStart = 0, userEnd = 0;
            std::wstring uid;
            if (FindObjectFieldInRange(json, dataStart, dataEnd, "user", userStart, userEnd) &&
                userStart < userEnd && json[userStart] == '{' &&
                TryExtractStringInRange(json, userStart, userEnd, "id", uid) && !uid.empty()) {
                SetSelfUserId(uid);
            }
            if (targetGuildId.empty() || targetChannelId.empty()) return;
            size_t guildsStart = 0, guildsEnd = 0;
            if (FindObjectFieldInRange(json, dataStart, dataEnd, "guilds", guildsStart, guildsEnd) &&
                guildsStart < guildsEnd && json[guildsStart] == '[') {
                ForEachArrayElementInRange(json, guildsStart, guildsEnd, [&](size_t gStart, size_t gEnd) {
                    std::wstring gid;
                    if (!TryExtractStringInRange(json, gStart, gEnd, "id", gid) || gid != targetGuildId) {
                        return true;
                    }
                    ExtractGuildMetadata(json, gStart, gEnd);
                    ExtractGuildVoiceStatesReplace(json, gStart, gEnd, /*clearSelfIfAbsent=*/false);
                    return false;
                });
            }
            return;
        }

        if (targetGuildId.empty() || targetChannelId.empty()) {
            return;
        }

        if (eventName == L"READY_SUPPLEMENTAL") {
            size_t guildsStart = 0, guildsEnd = 0;
            if (FindObjectFieldInRange(json, dataStart, dataEnd, "guilds", guildsStart, guildsEnd) &&
                guildsStart < guildsEnd && json[guildsStart] == '[') {
                ForEachArrayElementInRange(json, guildsStart, guildsEnd, [&](size_t gStart, size_t gEnd) {
                    std::wstring gid;
                    if (!TryExtractStringInRange(json, gStart, gEnd, "id", gid) || gid != targetGuildId) {
                        return true;
                    }
                    ExtractGuildVoiceStatesReplace(json, gStart, gEnd, /*clearSelfIfAbsent=*/false);
                    return false;
                });
            }
            return;
        }

        if (eventName == L"GUILD_CREATE") {
            std::wstring gid;
            if (TryExtractStringInRange(json, dataStart, dataEnd, "id", gid) && gid == targetGuildId) {
                ExtractGuildMetadata(json, dataStart, dataEnd);
                ExtractGuildVoiceStatesReplace(json, dataStart, dataEnd, /*clearSelfIfAbsent=*/false);
            }
            return;
        }

        if (eventName == L"CHANNEL_UPDATE" || eventName == L"CHANNEL_CREATE") {
            std::wstring cid;
            if (TryExtractStringInRange(json, dataStart, dataEnd, "id", cid) && cid == targetChannelId) {
                std::wstring name;
                if (TryExtractStringInRange(json, dataStart, dataEnd, "name", name)) {
                    const auto clean = SanitizeVoiceLabel(name);
                    if (!clean.empty()) channelName = clean;
                }
                ApplyChannelVoiceStartTime(json, dataStart, dataEnd);
            }
            return;
        }

        if (eventName == L"CHANNEL_INFO") {
            std::wstring gid;
            if (!TryExtractStringInRange(json, dataStart, dataEnd, "guild_id", gid) || gid != targetGuildId) {
                return;
            }
            size_t chStart = 0, chEnd = 0;
            if (FindObjectFieldInRange(json, dataStart, dataEnd, "channels", chStart, chEnd) &&
                chStart < chEnd && json[chStart] == '[') {
                ForEachArrayElementInRange(json, chStart, chEnd, [&](size_t cStart, size_t cEnd) {
                    std::wstring cid;
                    if (!TryExtractStringInRange(json, cStart, cEnd, "id", cid) || cid != targetChannelId) {
                        return true;
                    }
                    ApplyChannelVoiceStartTime(json, cStart, cEnd);
                    return false;
                });
            }
            return;
        }

        if (eventName == L"VOICE_CHANNEL_START_TIME_UPDATE") {
            std::wstring gid;
            if (TryExtractStringInRange(json, dataStart, dataEnd, "guild_id", gid) && !gid.empty() && gid != targetGuildId) {
                return;
            }
            std::wstring cid;
            if (TryExtractStringInRange(json, dataStart, dataEnd, "id", cid) && cid == targetChannelId) {
                ApplyChannelVoiceStartTime(json, dataStart, dataEnd);
            }
            return;
        }

        if (eventName == L"VOICE_STATE_UPDATE") {
            std::wstring gid;
            if (!TryExtractStringInRange(json, dataStart, dataEnd, "guild_id", gid) || gid != targetGuildId) {
                return;
            }
            ApplySingleVoiceState(json, dataStart, dataEnd);
            return;
        }

        if (eventName == L"PASSIVE_UPDATE_V1") {
            std::wstring gid;
            if (!TryExtractStringInRange(json, dataStart, dataEnd, "guild_id", gid) || gid != targetGuildId) {
                return;
            }
            ExtractGuildVoiceStatesReplace(json, dataStart, dataEnd, /*clearSelfIfAbsent=*/true);
            return;
        }

        if (eventName == L"PASSIVE_UPDATE_V2") {
            std::wstring gid;
            if (!TryExtractStringInRange(json, dataStart, dataEnd, "guild_id", gid) || gid != targetGuildId) {
                return;
            }
            size_t removedStart = 0, removedEnd = 0;
            if (FindObjectFieldInRange(json, dataStart, dataEnd, "removed_voice_states", removedStart, removedEnd) &&
                removedStart < removedEnd && json[removedStart] == '[') {
                memberCountKnown = true;
                ForEachArrayElementInRange(json, removedStart, removedEnd, [&](size_t eStart, size_t eEnd) {
                    std::wstring uid;
                    if (eStart < eEnd && json[eStart] == '"' && aip::DecodeJsonStringRange(json, eStart, eEnd, uid) && !uid.empty()) {
                        channelUserIds.erase(uid);
                        if (!selfUserId.empty() && uid == selfUserId) {
                            selfConnectedAtUtc = 0;
                        }
                    }
                    return true;
                });
            }
            size_t updatedStart = 0, updatedEnd = 0;
            if (FindObjectFieldInRange(json, dataStart, dataEnd, "updated_voice_states", updatedStart, updatedEnd) &&
                updatedStart < updatedEnd && json[updatedStart] == '[') {
                memberCountKnown = true;
                ForEachArrayElementInRange(json, updatedStart, updatedEnd, [&](size_t eStart, size_t eEnd) {
                    ApplySingleVoiceState(json, eStart, eEnd);
                    return true;
                });
            }
            return;
        }
    }

private:
    void ExtractGuildMetadata(const std::string& json, size_t gStart, size_t gEnd) {
        using namespace voice_json_detail;
        std::wstring gName;
        size_t propsStart = 0, propsEnd = 0;
        if (FindObjectFieldInRange(json, gStart, gEnd, "properties", propsStart, propsEnd) &&
            propsStart < propsEnd && json[propsStart] == '{') {
            TryExtractStringInRange(json, propsStart, propsEnd, "name", gName);
        }
        if (gName.empty()) {
            TryExtractStringInRange(json, gStart, gEnd, "name", gName);
        }
        const auto cleanGuild = SanitizeVoiceLabel(gName);
        if (!cleanGuild.empty()) guildName = cleanGuild;

        size_t chStart = 0, chEnd = 0;
        if (FindObjectFieldInRange(json, gStart, gEnd, "channels", chStart, chEnd) &&
            chStart < chEnd && json[chStart] == '[') {
            ForEachArrayElementInRange(json, chStart, chEnd, [&](size_t cStart, size_t cEnd) {
                std::wstring cid;
                if (!TryExtractStringInRange(json, cStart, cEnd, "id", cid) || cid != targetChannelId) {
                    return true;
                }
                std::wstring cName;
                if (TryExtractStringInRange(json, cStart, cEnd, "name", cName)) {
                    const auto cleanCh = SanitizeVoiceLabel(cName);
                    if (!cleanCh.empty()) channelName = cleanCh;
                }
                ApplyChannelVoiceStartTime(json, cStart, cEnd);
                return false;
            });
        }
    }

    void ExtractGuildVoiceStatesReplace(const std::string& json, size_t objStart, size_t objEnd, bool clearSelfIfAbsent) {
        using namespace voice_json_detail;
        size_t vsStart = 0, vsEnd = 0;
        if (!FindObjectFieldInRange(json, objStart, objEnd, "voice_states", vsStart, vsEnd) ||
            vsStart >= vsEnd || json[vsStart] != '[') {
            return;
        }
        channelUserIds.clear();
        memberCountKnown = true;
        bool selfPresentInTarget = false;
        std::int64_t nextSelfConnectedAt = 0;
        ForEachArrayElementInRange(json, vsStart, vsEnd, [&](size_t eStart, size_t eEnd) {
            std::wstring uid, cid;
            if (TryExtractStringInRange(json, eStart, eEnd, "user_id", uid) && !uid.empty() &&
                TryExtractStringInRange(json, eStart, eEnd, "channel_id", cid) && cid == targetChannelId) {
                if (!selfUserId.empty() && uid == selfUserId) {
                    selfPresentInTarget = true;
                    std::int64_t ts = 0;
                    if (TryExtractUnixTimestampSecondsInRange(json, eStart, eEnd, "connected_at", ts)) {
                        nextSelfConnectedAt = ts;
                    }
                }
                channelUserIds.insert(std::move(uid));
            }
            return true;
        });
        if (!selfUserId.empty()) {
            if (selfPresentInTarget) {
                if (nextSelfConnectedAt > 0) selfConnectedAtUtc = nextSelfConnectedAt;
            } else if (clearSelfIfAbsent) {
                selfConnectedAtUtc = 0;
            }
        }
    }

    void ApplyChannelVoiceStartTime(const std::string& json, size_t objStart, size_t objEnd) {
        using namespace voice_json_detail;
        std::int64_t ts = 0;
        if (TryExtractUnixTimestampSecondsInRange(json, objStart, objEnd, "voice_start_time", ts)) {
            channelVoiceStartUtc = ts;
        } else if (HasNullFieldInRange(json, objStart, objEnd, "voice_start_time")) {
            channelVoiceStartUtc = 0;
        }
    }

    void ApplySingleVoiceState(const std::string& json, size_t vsStart, size_t vsEnd) {
        using namespace voice_json_detail;
        if (vsStart >= vsEnd || json[vsStart] != '{') return;
        std::wstring uid;
        if (!TryExtractStringInRange(json, vsStart, vsEnd, "user_id", uid) || uid.empty()) return;
        std::wstring cid;
        const bool hasChannel = TryExtractStringInRange(json, vsStart, vsEnd, "channel_id", cid);
        memberCountKnown = true;
        const bool isSelf = !selfUserId.empty() && uid == selfUserId;
        if (hasChannel && cid == targetChannelId) {
            if (isSelf) {
                std::int64_t ts = 0;
                if (TryExtractUnixTimestampSecondsInRange(json, vsStart, vsEnd, "connected_at", ts)) {
                    selfConnectedAtUtc = ts;
                }
            }
            channelUserIds.insert(std::move(uid));
        } else {
            channelUserIds.erase(uid);
            if (isSelf) {
                selfConnectedAtUtc = 0;
            }
        }
    }
};
} }
