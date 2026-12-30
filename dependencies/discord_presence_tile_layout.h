#pragma once
// RSS-style compact multi-row presentation for Discord Rich Presence / Voice Idle tiles.
// Pure layout helpers only: no platform UI, network, credential, or config writes.
#include "DiscordRPC/service.h"
#include "content_engine.h"
#include "rss_tile_layout.h"

namespace aip { namespace content {
inline std::wstring FormatDiscordDurationMinutes(std::int64_t elapsedSeconds) {
    if (elapsedSeconds < 0) return {};
    if (elapsedSeconds < 60) return L"<1m";
    if (elapsedSeconds < 3600) return std::to_wstring(elapsedSeconds / 60) + L"m";
    if (elapsedSeconds < 86400) {
        const auto hours = elapsedSeconds / 3600;
        const auto minutes = (elapsedSeconds % 3600) / 60;
        return minutes > 0
            ? std::to_wstring(hours) + L"h " + std::to_wstring(minutes) + L"m"
            : std::to_wstring(hours) + L"h";
    }
    const auto days = elapsedSeconds / 86400;
    const auto hours = (elapsedSeconds % 86400) / 3600;
    return hours > 0
        ? std::to_wstring(days) + L"d " + std::to_wstring(hours) + L"h"
        : std::to_wstring(days) + L"d";
}

inline std::wstring DiscordPresencePhaseLabel(const aip::discord::Snapshot& snapshot) {
    if (snapshot.phase == aip::discord::Phase::Preview) return L"Preview";
    if (snapshot.phase == aip::discord::Phase::Error) return L"Error";
    if (snapshot.phase == aip::discord::Phase::Active || snapshot.phase == aip::discord::Phase::Sending) return L"Sending";
    if (snapshot.phase == aip::discord::Phase::Stopping) return L"Stopping";
    if (!snapshot.running) return L"Stopped";
    return L"Loading";
}

inline std::wstring DiscordPresenceStatusLabel(const std::wstring& status) {
    const auto lower = Lower(Trim(status));
    if (lower == L"online") return L"Online";
    if (lower == L"idle") return L"Idle";
    if (lower == L"dnd") return L"Do not disturb";
    if (lower == L"invisible") return L"Invisible";
    return {};
}

inline std::wstring DiscordVoiceMuteLabel(bool selfMute, bool selfDeaf) {
    return selfDeaf ? L"Muted & deafened" : (selfMute ? L"Muted" : L"Connected");
}

inline std::wstring FormatDiscordVoicePeople(int count) {
    if (count < 0) return {};
    if (count == 0) return L"Empty VC";
    if (count == 1) return L"1 person in VC";
    return std::to_wstring(count) + L" people in VC";
}

inline std::vector<Text> BuildDiscordPresenceRows(const aip::discord::Snapshot& snapshot, std::int64_t nowUtc = 0) {
    std::vector<Text> rows;
    const auto phaseLabel = DiscordPresencePhaseLabel(snapshot);
    const auto statusLabel = DiscordPresenceStatusLabel(snapshot.status);
    const bool sendingPhase = snapshot.phase == aip::discord::Phase::Active || snapshot.phase == aip::discord::Phase::Sending;
    const auto phaseWithTransport = (sendingPhase && !Trim(snapshot.transportName).empty())
        ? (phaseLabel + L" (" + Trim(snapshot.transportName) + L")")
        : phaseLabel;

    const auto btn1 = Trim(snapshot.button1Label);
    const auto btn2 = Trim(snapshot.button2Label);
    const bool voiceOnly = snapshot.name == L"Discord Voice Idle" && snapshot.voiceIdleEnabled &&
        btn1.empty() && btn2.empty() && snapshot.activityStartUtc == 0;

    std::wstring voiceTimer;
    if (snapshot.voiceActive && snapshot.voiceConnectedAtUtc > 0 && nowUtc > 0) {
        const auto elapsed = nowUtc >= snapshot.voiceConnectedAtUtc
            ? (nowUtc - snapshot.voiceConnectedAtUtc)
            : 0;
        voiceTimer = FormatDiscordDurationMinutes(elapsed);
    }
    std::wstring voiceChannelTimer;
    if (snapshot.voiceChannelStartUtc > 0 && nowUtc > 0) {
        const auto elapsed = nowUtc >= snapshot.voiceChannelStartUtc
            ? (nowUtc - snapshot.voiceChannelStartUtc)
            : 0;
        voiceChannelTimer = FormatDiscordDurationMinutes(elapsed);
    }
    std::wstring activityTimer;
    if (!voiceOnly && snapshot.activityStartUtc > 0 && nowUtc >= snapshot.activityStartUtc) {
        activityTimer = FormatDiscordDurationMinutes(nowUtc - snapshot.activityStartUtc);
    }

    const auto voiceChannelName = Trim(snapshot.voiceChannelName);
    const auto voiceGuildName = Trim(snapshot.voiceGuildName);
    const auto voicePeople = FormatDiscordVoicePeople(snapshot.voiceMemberCount);
    std::wstring voiceSecondaryDetail;
    if (!voicePeople.empty()) {
        voiceSecondaryDetail = voicePeople;
        if (!voiceChannelTimer.empty()) voiceSecondaryDetail += L" \u00b7 Total " + voiceChannelTimer;
        else if (!voiceGuildName.empty()) voiceSecondaryDetail += L" \u00b7 " + voiceGuildName;
    } else if (!voiceChannelTimer.empty()) {
        voiceSecondaryDetail = L"Total " + voiceChannelTimer;
    } else if (!voiceGuildName.empty()) {
        voiceSecondaryDetail = voiceGuildName;
    } else if (voiceChannelName.empty() && !Trim(snapshot.voiceChannelId).empty()) {
        voiceSecondaryDetail = L"Channel " + Trim(snapshot.voiceChannelId);
    }

    std::wstring voiceSummary;
    std::wstring voiceCompactBadge;
    if (snapshot.voiceActive) {
        voiceSummary = L"In VC";
        if (!voiceTimer.empty()) voiceSummary += L" \u00b7 " + voiceTimer;
        voiceSummary += L" \u00b7 " + DiscordVoiceMuteLabel(snapshot.voiceSelfMute, snapshot.voiceSelfDeaf);
        voiceCompactBadge = !voiceChannelName.empty() ? voiceChannelName : L"In VC";
        if (!voiceTimer.empty()) voiceCompactBadge += L" \u00b7 " + voiceTimer;
        if (snapshot.voiceMemberCount >= 0) {
            voiceCompactBadge += L" \u00b7 " + std::to_wstring(snapshot.voiceMemberCount) + L" in VC";
        } else {
            voiceCompactBadge += L" \u00b7 " + DiscordVoiceMuteLabel(snapshot.voiceSelfMute, snapshot.voiceSelfDeaf);
        }
    } else if (snapshot.voiceIdleEnabled) {
        const bool inactive = snapshot.phase == aip::discord::Phase::Error ||
            snapshot.phase == aip::discord::Phase::Stopped ||
            snapshot.phase == aip::discord::Phase::Stopping ||
            snapshot.phase == aip::discord::Phase::Preview;
        voiceSummary = std::wstring(inactive ? L"VC off" : L"Joining VC\u2026") +
            L" \u00b7 " + DiscordVoiceMuteLabel(snapshot.voiceSelfMute, snapshot.voiceSelfDeaf);
        voiceCompactBadge = voiceSummary;
    }

    std::wstring buttonsLines;
    std::wstring buttonsCompact;
    if (!btn1.empty() && !btn2.empty()) {
        buttonsLines = L"1. " + btn1 + L"\n2. " + btn2;
        buttonsCompact = L"Buttons: " + btn1 + L" \u00b7 " + btn2;
    } else if (!btn1.empty()) {
        buttonsLines = L"1. " + btn1;
        buttonsCompact = L"Button 1: " + btn1;
    } else if (!btn2.empty()) {
        buttonsLines = L"2. " + btn2;
        buttonsCompact = L"Button 2: " + btn2;
    }

    // Row 0: Rich Presence activity (or Voice Idle summary in voice-only mode).
    Text activityRow;
    activityRow.primary = voiceOnly && !voiceChannelName.empty()
        ? voiceChannelName
        : (snapshot.name.empty() || snapshot.name == L"DesktopStub" ? L"Discord presence" : snapshot.name);
    if (!snapshot.error.empty()) {
        AppendBounded(activityRow.secondary, L"Error: " + snapshot.error);
    }
    if (voiceOnly) {
        AppendBounded(activityRow.secondary, voiceSummary);
        AppendBounded(activityRow.secondary, voiceSecondaryDetail);
    } else {
        const auto details = Lower(Trim(snapshot.details)).find(L"configure details and state") == 0
            ? std::wstring(L"Set Details and State in Discord settings.")
            : snapshot.details;
        AppendBounded(activityRow.secondary, details);
        AppendBounded(activityRow.secondary, snapshot.state);
    }
    if (activityRow.secondary.empty()) {
        activityRow.secondary = phaseWithTransport;
    }
    rows.push_back(std::move(activityRow));

    // Row 1: Account & session status (plus compact overflow badge for Medium/Wide).
    Text sessionRow;
    std::wstring sessionDetails;
    const auto account = Trim(snapshot.accountName);
    if (!account.empty()) {
        sessionRow.primary = account;
        sessionDetails = phaseWithTransport;
        if (!statusLabel.empty()) sessionDetails += L" \u00b7 " + statusLabel;
        if (!activityTimer.empty()) sessionDetails += L" \u00b7 Up " + activityTimer;
    } else {
        sessionRow.primary = phaseWithTransport;
        sessionDetails = statusLabel;
        if (!activityTimer.empty()) {
            if (!sessionDetails.empty()) sessionDetails += L" \u00b7 ";
            sessionDetails += L"Up " + activityTimer;
        }
    }
    sessionRow.secondary = std::move(sessionDetails);
    if (!voiceOnly && !voiceCompactBadge.empty()) {
        sessionRow.badge = voiceCompactBadge;
    } else if (!buttonsCompact.empty()) {
        sessionRow.badge = buttonsCompact;
    }
    if (!sessionRow.primary.empty()) {
        rows.push_back(std::move(sessionRow));
    }

    // Row 2 (Large): Voice channel name, live VC timer, and member occupancy.
    if (!voiceOnly && !voiceSummary.empty()) {
        Text voiceRow;
        voiceRow.primary = !voiceChannelName.empty() ? voiceChannelName : L"Voice channel";
        voiceRow.secondary = voiceSummary;
        AppendBounded(voiceRow.secondary, voiceSecondaryDetail);
        rows.push_back(std::move(voiceRow));
    }

    // Row 3 (Large): Configured Rich Presence buttons.
    if (!buttonsLines.empty()) {
        Text buttonsRow;
        buttonsRow.primary = L"Buttons";
        buttonsRow.secondary = buttonsLines;
        rows.push_back(std::move(buttonsRow));
    }

    return rows;
}

inline std::vector<Text> DiscordPresenceVisibleRows(const Snapshot& frame, int width, int height) {
    std::vector<Text> source = frame.discordPresenceRows;
    if (source.empty() && (!frame.text.primary.empty() || !frame.text.secondary.empty())) {
        source.push_back({frame.text.primary, frame.text.secondary, L""});
    }
    if (source.empty()) return {};
    const bool large = height > 200;
    const std::size_t limit = large ? 4u : 2u;
    std::vector<Text> visible;
    const auto count = (std::min)(source.size(), limit);
    visible.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        visible.push_back(source[i]);
    }
    if (!large && source.size() > limit && visible.size() >= 2 && !visible[1].badge.empty()) {
        // On Medium/Wide where dedicated Voice/Buttons rows are omitted, fold the
        // compact summary into Row 1 so VC timer or buttons remain visible.
        if (width <= 200 && !visible[1].secondary.empty()) {
            visible[1].secondary = visible[1].badge;
        } else {
            AppendBounded(visible[1].secondary, visible[1].badge);
        }
    }
    for (auto& row : visible) {
        row.badge.clear();
    }
    return visible;
}

inline TextPresentation DiscordPresencePresentation(const TextPresentation& supplied, int width, int height,
    std::size_t rowCount, std::size_t rowIndex) {
    auto value = supplied;
    const bool large = height > 200;
    const bool singleRow = rowCount <= 1;
    if (!value.Active() || value.preset == L"RssHeadlines") {
        value = TextPresentation{};
        value.preset = L"RssHeadlines";
        value.primaryStyle = L"base";
        value.secondaryStyle = L"captionSubtle";
        value.badgeStyle = L"captionSubtle";
        value.wrap = true;
        value.gapLines = 0;
        value.primaryLines = (singleRow || (large && rowCount <= 2 && rowIndex == 0)) ? 2 : 1;
        value.secondaryLines = singleRow ? (large ? 5 : 4) : (large && rowIndex == 0) ? 3 : 2;
        value.badgeLines = 1;
        return value;
    }
    const bool largerTitle = TextStylePixels(value.primaryStyle) > 15;
    if (!singleRow) {
        value.primaryLines = (std::min)(value.primaryLines, (large && rowCount <= 2 && rowIndex == 0 && !largerTitle) ? 2 : 1);
        value.secondaryLines = (std::min)(value.secondaryLines, (large && rowIndex == 0 && !largerTitle) ? 3 : 2);
    }
    value.badgeLines = 1;
    (void)width;
    return value;
}

inline std::wstring DiscordPresencePresentationKey(const Snapshot& frame) {
    std::wstring key = L"DiscordPresenceRss1:" + TextPresentationKey(frame.presentation);
    for (const auto& row : frame.discordPresenceRows) {
        key += L":" + std::to_wstring(row.primary.size()) + L":" + row.primary +
            L":" + std::to_wstring(row.secondary.size()) + L":" + row.secondary +
            L":" + std::to_wstring(row.badge.size()) + L":" + row.badge;
    }
    return key;
}

inline bool AppendDiscordPresenceTileBinding(std::wstring& xml, const wchar_t* binding, int width, int height,
    const Snapshot& frame, const std::wstring& background = {}) {
    if (!binding || !*binding || !frame.discordPresenceSource) return false;
    const auto visible = DiscordPresenceVisibleRows(frame, width, height);
    if (visible.empty()) return false;
    xml += L"<binding template=\"" + std::wstring(binding) + L"\" hint-textStacking=\"top\">";
    if (!background.empty()) xml += L"<image placement=\"background\" src=\"" + RssXmlEscape(background) + L"\"/>";
    const bool large = height > 200;
    const bool insertSpacer = large && visible.size() <= 3;
    for (std::size_t i = 0; i < visible.size(); ++i) {
        if (i && insertSpacer) {
            xml += L"<text hint-style=\"caption\" hint-minLines=\"1\" hint-maxLines=\"1\"> </text>";
        }
        const auto presentation = DiscordPresencePresentation(frame.presentation, width, height, visible.size(), i);
        const auto group = L"<group><subgroup><text>" + RssXmlEscape(visible[i].primary) + L"</text>" +
            (visible[i].secondary.empty() ? std::wstring{} : L"<text>" + RssXmlEscape(visible[i].secondary) + L"</text>") +
            L"</subgroup></group>";
        xml += ApplyTextPresentationXml(group, presentation);
    }
    xml += L"</binding>";
    return true;
}
} }
