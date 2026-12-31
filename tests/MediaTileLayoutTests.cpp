// Pure presentation and settings policy; no Windows, media, files or tile APIs.
#include "../dependencies/media_tile_layout.h"
#include "../dependencies/prayer_tile_layout.h"
#include "../dependencies/rss_tile_layout.h"
#include "../dependencies/discord_presence_tile_layout.h"
#include "../dependencies/secondary_tile_anchor.h"
#include "../dependencies/datetime_tile_layout.h"
#include "../dependencies/battery_tile_layout.h"
#include <iostream>
#include <map>
#include <stdexcept>
using namespace aip::content;
namespace {
int checks = 0;
void Check(bool condition, const char* label) { ++checks; if (!condition) throw std::runtime_error(label); }
struct Profile {
    std::map<std::pair<std::wstring, std::wstring>, std::wstring> values;
    std::wstring operator()(const wchar_t* section, const wchar_t* key, const wchar_t* fallback) const {
        const auto found = values.find({section, key});
        return found == values.end() ? std::wstring(fallback) : found->second;
    }
};
std::size_t Count(const std::wstring& text, const std::wstring& needle) {
    std::size_t count = 0, position = 0;
    while ((position = text.find(needle, position)) != std::wstring::npos) { ++count; position += needle.size(); }
    return count;
}
void TestStatus() {
    Snapshot snapshot; snapshot.smtcSource = true; snapshot.text.badge = L"Playing - a misleading visible caption";
    const MediaPlaybackState states[] = {MediaPlaybackState::Playing, MediaPlaybackState::Paused, MediaPlaybackState::Stopped, MediaPlaybackState::Unknown};
    const wchar_t* topics[] = {L"play", L"pause", L"stop", L"unknown"};
    for (std::size_t index = 0; index < 4; ++index) {
        snapshot.smtcState = states[index];
        Check(std::wstring(MediaStatusTopic(snapshot.smtcState)) == topics[index], "indicator expresses current playback state independently of formatted captions or click actions");
    }
    snapshot.smtcShowRepeatShuffle = true;
    Check(MediaExtraTopics(snapshot).empty(), "unknown repeat/shuffle metadata is omitted instead of invented as off");
    snapshot.smtcRepeat = MediaRepeatMode::Off; snapshot.smtcShuffle = MediaToggleState::Off;
    Check(MediaExtraTopics(snapshot) == std::vector<std::wstring>({L"repeat-off", L"shuffle-off"}), "known off metadata is distinct from missing metadata");
    snapshot.smtcRepeat = MediaRepeatMode::Track; snapshot.smtcShuffle = MediaToggleState::On;
    Check(MediaExtraTopics(snapshot) == std::vector<std::wstring>({L"repeat-track", L"shuffle-on"}), "current track repeat and shuffle-on have their own indicators");
    Check(MediaStatusCaption(snapshot).find(L"Repeat track") != std::wstring::npos &&
        MediaStatusCaption(snapshot).find(L"Shuffle on") != std::wstring::npos, "visible metadata labels use the same explicit current values");
    snapshot.smtcShowRepeatShuffle = false;
    Check(MediaExtraTopics(snapshot).empty() && MediaStatusCaption(snapshot).find(L"Repeat") == std::wstring::npos,
        "optional metadata is hidden without discarding the provider values");
}
void TestLayouts() {
    const int widths[] = {150, 310, 310}, heights[] = {150, 150, 310};
    const wchar_t* names[] = {L"TileMedium", L"TileWide", L"TileLarge"};
    for (std::size_t size = 0; size < 3; ++size) {
        const auto layout = ComputeMediaTileGeometry(widths[size], heights[size], true);
        Check(layout.textY == 10 && layout.iconY == 10 && layout.textX + layout.textWidth < layout.iconX &&
            layout.iconX + layout.iconSide <= widths[size] - layout.margin && layout.textHeight > 0,
            "each bitmap size places text and indicator at the top in disjoint bounded columns");
        const auto plain = ComputeMediaTileGeometry(widths[size], heights[size], false);
        Check(plain.textWidth > layout.textWidth && plain.iconSide == 0, "no-indicator mode gives the caption the full available width");
        const auto extras = ComputeMediaTileGeometry(widths[size], heights[size], true, 2);
        Check(extras.iconY + extras.iconSide * 3 + 16 <= heights[size] - 26+.0001,
            "playback plus repeat/shuffle include both gaps and stay above the name/logo footer");
        std::wstring xml;
        Check(AppendMediaTileBinding(xml, names[size], {L"Song <&>", L"Artist", L"Paused - Player"}, L"ms-appx:///pause.png", {}, {}, L"Paused") &&
            xml.find(L"hint-textStacking=\"center\"") == std::wstring::npos &&
            xml.find(L"Song &lt;&amp;&gt;") != std::wstring::npos && xml.find(L"alt=\"Paused\"") != std::wstring::npos,
            "native media bindings use top stacking, escaped text and current-status descriptions");
        xml.clear();
        Check(AppendMediaTileBinding(xml, names[size], {L"Song", L"Artist", L"Playing"}, L"") &&
            xml.find(L"hint-weight") == std::wstring::npos && xml.find(L"<image") == std::wstring::npos,
            "no-indicator native bindings do not reserve an empty icon column");
        xml.clear();
        std::vector<Text> rows;
        for (int row = 0; row < 6; ++row) rows.push_back({L"Resource " + std::to_wstring(row), L"Value <&>", L""});
        Check(AppendDetailRowsBinding(xml, names[size], heights[size], rows, L"", L"ms-appx:///resin.png") &&
            Count(xml, L"<group>") == DetailTileRows(heights[size]) && Count(xml, L"<image") == 1 &&
            xml.find(L"1. Resource") == std::wstring::npos && xml.find(L"Value &lt;&amp;&gt;") != std::wstring::npos,
            "detail rows are bounded for each size, unnumbered, escaped and have one resource icon");
        xml.clear();
        std::vector<MediaIndicatorImage> rowIcons;
        for (std::size_t row = 0; row < rows.size(); ++row) rowIcons.push_back({L"ms-appx:///activity" + std::to_wstring(row) + L".png", L"Activity <&>"});
        Check(AppendDetailRowsBinding(xml, names[size], heights[size], rows, L"", L"", rowIcons) &&
            Count(xml, L"<image") == DetailTileRows(heights[size]) &&
            xml.find(L"<image") < xml.find(L"<text") && xml.find(L"alt=\"Activity &lt;&amp;&gt;\"") != std::wstring::npos,
            "every visible activity row has its own escaped original icon in a consistent left subgroup");
        for (std::size_t row = 0; row < DetailTileRows(heights[size]); ++row) {
            const auto geometry = ComputeDetailRowGeometry(widths[size], heights[size], DetailTileRows(heights[size]), row, true);
            Check(geometry.iconSide > 0 && geometry.iconX + geometry.iconSide < geometry.textX &&
                geometry.textX + geometry.textWidth <= widths[size] - 10 && geometry.iconY + geometry.iconSide <= geometry.bottom,
                "bitmap row geometry keeps each left icon and text in disjoint bounded columns at every tile size");
        }
        xml.clear();
        Check(AppendDetailRowsBinding(xml, names[size], heights[size], rows, L"", L"", {}) &&
            xml.find(L"hint-weight") == std::wstring::npos && xml.find(L"<image") == std::wstring::npos,
            "absent icons have a clean full-width text fallback with no empty column");
        xml.clear();
        Check(AppendWrappedSourceBinding(xml, names[size], {L"Discord presence", L"Set Details and State in Discord settings.", L""}) &&
            xml.find(L"hint-wrap=\"true\" hint-maxLines=\""+std::to_wstring(StatusWrappedSecondaryLines(widths[size],heights[size]))+L"\"") != std::wstring::npos,
            "compact source headlines keep setup instructions in a wrapped lower field");
    }
    std::wstring xml;
    Check(!AppendMediaTileBinding(xml, nullptr, {}, L"") && !AppendDetailRowsBinding(xml, L"TileWide", 150, {}, L""),
        "invalid/empty native bindings fail without partial markup");
}
void TestSettings() {
    Profile profile; Configuration cfg; std::wstring error;
    Check(ReadConfiguration(profile, cfg, error) && cfg.smtc.indicatorMode == MediaIndicatorMode::Status && !cfg.smtc.showRepeatShuffle,
        "default media presentation uses current status without extra metadata");
    for (const auto* mode : {L"Status", L"AppIcon", L"None"}) {
        profile.values[{L"SMTC", L"Indicator"}] = mode;
        Check(ReadConfiguration(profile, cfg, error), "every public indicator preference is accepted by the shared model");
    }
    profile.values[{L"SMTC", L"ShowRepeatShuffle"}] = L"yes";
    Check(ReadConfiguration(profile, cfg, error) && cfg.smtc.indicatorMode == MediaIndicatorMode::None && cfg.smtc.showRepeatShuffle,
        "typed boolean accepts optional metadata independently of the main indicator choice");
    auto value = std::wstring(L" appicon ");
    Check(KnownSection(L"smtc") && NormalizeSetting(L"smtc", L"Indicator", value, error) && value == L"AppIcon",
        "generic CLI/tray normalization reuses case-insensitive canonical media values");
    value = L"show a play action";
    Check(!NormalizeSetting(L"SMTC", L"Indicator", value, error), "action names are not accepted as playback indicator modes");
    profile.values[{L"SMTC", L"Indicator"}] = L"invalid";
    Check(!ReadConfiguration(profile, cfg, error), "invalid persisted indicator preferences reject configuration");
    value = L"OS_ASIA";
    Check(NormalizeSetting(L"Notes.Resin", L"Server", value, error) && value == L"os_asia", "account server values normalize through the game-specific pure whitelist");
    value = L"os_asia";
    Check(!NormalizeSetting(L"Notes.Charge", L"Server", value, error), "a server from a different game is not silently reused");
}
void TestPresentation() {
    TextPresentation p; const std::wstring xml=L"<binding template=\"TileLarge\"><text hint-style=\"caption\">Line one\nLine two &amp;</text><image src=\"icon.png\"/></binding>";
    Check(!p.Active() && ApplyTextPresentationXml(xml,p)==xml,"Default presentation preserves exact native XML");
    for(const auto* style:TextPresentationStyles){auto value=std::wstring(style);std::wstring error;Check(NormalizeTextPresentationSetting(L"TextStyle",value,error),"every documented named text style is selectable");}
    Profile profile;profile.values[{L"TileText",L"TextPreset"}]=L"Custom";profile.values[{L"TileText",L"TextStyle"}]=L"headerNumeral";
    profile.values[{L"TileText",L"TextAlign"}]=L"center";std::wstring error;
    Check(ReadTextPresentation(profile,L"TileText",p,error)&&p.Active()&&p.primaryStyle==L"headerNumeral","typed global presentation accepts named numeral size and alignment");
    auto styled=ApplyTextPresentationXml(xml,p);
    Check(styled.find(L"headerNumeral")!=std::wstring::npos&&styled.find(L"hint-align=\"center\"")!=std::wstring::npos&&
        styled.find(L"Line one\nLine two &amp;")!=std::wstring::npos&&styled.find(L"icon.png")!=std::wstring::npos,"custom styling preserves explicit line breaks, escaped data and source images");
    TextPresentation inherited;Check(ReadTextPresentation(profile,L"Tile.prayer",inherited,error,&p)&&TextPresentationKey(inherited)==TextPresentationKey(p),"per-source presentation inherits global defaults");
    profile.values[{L"Tile.prayer",L"TextStyle"}]=L"body";
    Check(ReadTextPresentation(profile,L"Tile.prayer",inherited,error,&p)&&inherited.primaryStyle==L"body"&&p.primaryStyle==L"headerNumeral","per-source overrides do not mutate global settings");
    profile.values[{L"Tile.prayer",L"TextMaxLines"}]=L"99";const auto before=TextPresentationKey(inherited);
    Check(!ReadTextPresentation(profile,L"Tile.prayer",inherited,error,&p)&&TextPresentationKey(inherited)==before,"invalid presentation reload leaves prior settings intact");
    std::vector<Text> prayers;for(const auto* name:{L"Fajr",L"Dhuhr",L"Asr",L"Maghrib",L"Isha"})prayers.push_back({name,L"12:00",L""});
    std::wstring prayer;AppendPrayerTileBinding(prayer,L"TileLarge",310,{L"Next",L"City",L"Sunrise"},prayers);
    const auto presented=ApplyTextPresentationXml(prayer,p);
    Check(Count(presented,L"<group>")==5&&presented.find(L"Isha")!=std::wstring::npos,"font changes retain all five Prayer rows even when selected size must clip within bounds");
    std::vector<Text> headlines;for(int i=0;i<5;++i)headlines.push_back({L"Wrapped headline\nsecond line "+std::to_wstring(i),L"Description",L""});
    std::wstring rich;AppendRssRichTileBinding(rich,L"TileMedium",150,headlines,L"");
    Check(Count(rich,L"<group>")==1&&rich.find(L"\nsecond line")!=std::wstring::npos&&rich.find(L"Description")!=std::wstring::npos,"RSS rich preset explicitly selects one larger wrapped Medium headline with its description");
}
void TestStatusHeadingDefaults() {
    const wchar_t* bindings[]={L"TileMedium",L"TileWide",L"TileLarge"};
    const int widths[]={150,310,310},heights[]={150,150,310},pixels[]={15,24,34};
    const wchar_t* styles[]={L"base",L"title",L"subheader"};
    for(size_t i=0;i<3;++i){
        Check(ClockTimeStyle(widths[i],heights[i])==std::wstring(styles[i])&&
            StatusTilePrimaryStyle(bindings[i])==std::wstring(styles[i])&&StatusTilePrimaryPixels(widths[i],heights[i])==pixels[i],
            "shared status headings retain the traced native Clock contract for each size");
        BatteryTileText battery;battery.charge=L"80%";std::wstring batteryXml;
        AppendBatteryTileBinding(batteryXml,bindings[i],widths[i],heights[i],battery);
        const auto chargeStyle=L"<text hint-style=\""+std::wstring(styles[i])+L"\"";
        Check(batteryXml.find(chargeStyle)!=std::wstring::npos&&BuildBatteryTilePlan(battery,widths[i],heights[i]).groups.front().columns.front().texts.front().style==styles[i],
            "Battery native XML and bitmap plan share the size-dependent Clock heading");
        std::wstring media,wrapped;AppendMediaTileBinding(media,bindings[i],{L"Song",L"Artist",L"Paused"},L"");
        AppendWrappedSourceBinding(wrapped,bindings[i],{L"Presence",L"Details",L""});
        Check(media.find(chargeStyle)!=std::wstring::npos&&wrapped.find(chargeStyle)!=std::wstring::npos,
            "Now Playing and Discord-style wrapped headings follow the same Clock defaults");
        TextPresentation custom;custom.preset=L"Custom";custom.primaryStyle=L"headerNumeral";
        const auto customMedia=ApplyTextPresentationXml(media,custom);batteryXml.clear();
        AppendBatteryTileBinding(batteryXml,bindings[i],widths[i],heights[i],battery,custom);
        Check(customMedia.find(L"hint-style=\"headerNumeral\"")!=std::wstring::npos&&batteryXml.find(L"hint-style=\"headerNumeral\"")!=std::wstring::npos,
            "explicit custom typography remains effective instead of being overwritten by shared defaults");
        std::wstring gameFallback;AppendWrappedSourceBinding(gameFallback,bindings[i],{L"Game setup",L"Details",L""},{},L"base");
        Check(gameFallback.find(L"hint-style=\"base\"")!=std::wstring::npos,
            "empty/error game rows retain the RSS-style heading exception at every size");
        std::wstring noIconMetadata;AppendMediaTileBinding(noIconMetadata,bindings[i],{L"Title",L"Artist",L"Repeat track\nShuffle on"},L"",{}, {},L"Playback status",true);
        Check(noIconMetadata.find(L"hint-maxLines=\""+std::to_wstring(StatusMediaTextBudget(widths[i],heights[i],true).badge)+L"\">Repeat track")!=std::wstring::npos&&
            noIconMetadata.find(L"<image")==std::wstring::npos,
            "known metadata keeps its text allocation when optional icon export is unavailable");
    }
    Snapshot clock;clock.clockSource=true;Snapshot calendar;calendar.calendarSource=true;Snapshot mail;mail.mailSource=true;
    Snapshot image;Snapshot game;game.gameSource=true;game.wrapSourceText=true;Snapshot rss;rss.rssSource=true;rss.wrapSourceText=true;
    Snapshot discordPresence;discordPresence.discordPresenceSource=true;discordPresence.wrapSourceText=true;
    for(const auto& exception:{clock,calendar,mail,image,game,rss,discordPresence})Check(!HasDefaultStatusHeading(exception),
        "unchanged native and source-specific layouts receive no unrelated status cache-version invalidation");
    Snapshot status;status.smtcSource=true;Check(HasDefaultStatusHeading(status),"a status layout invalidates old implicit font caches");
    status.presentation.preset=L"Custom";Check(!HasDefaultStatusHeading(status),"explicit custom layouts retain their existing cache policy");
}
void TestRssReadableDefaults() {
    std::vector<Text> headlines;
    for (int i = 0; i < 6; ++i) headlines.push_back({L"Headline <&> " + std::to_wstring(i),L"Summary & details",L""});
    const int widths[] = {150,310,310}, heights[] = {150,150,310};
    const wchar_t* bindings[] = {L"TileMedium",L"TileWide",L"TileLarge"};
    const std::size_t expected[] = {1,2,3};
    TextPresentation defaults;
    Check(RssUsesRichLayout(defaults),"RSS Default is readable without an extra preset switch or profile mutation");
    for (std::size_t index = 0; index < 3; ++index) {
        std::wstring xml;
        Check(AppendRssRichTileBinding(xml,bindings[index],heights[index],headlines,L"image<&>.png",defaults) &&
            Count(xml,L"<group>") == expected[index] && RssRichTileRows(widths[index],heights[index]) == expected[index],
            "RSS native and bitmap policy show one Medium, two Wide and three Large rich entries");
        const auto p = RssRichPresentation(defaults,widths[index],heights[index]);
        Check(p.primaryStyle == L"base" && p.secondaryStyle == L"captionSubtle" && p.wrap && !p.gapLines &&
            xml.find(L"hint-style=\"base\"") != std::wstring::npos && xml.find(L"hint-style=\"captionSubtle\"") != std::wstring::npos,
            "readable RSS distinguishes semibold titles from subdued summaries without blank lines inside each entry");
        Check(xml.find(L"Headline &lt;&amp;&gt;") != std::wstring::npos && xml.find(L"Summary &amp; details") != std::wstring::npos &&
            xml.find(L"image&lt;&amp;&gt;.png") != std::wstring::npos && xml.find(L"1. Headline") == std::wstring::npos,
            "RSS rich layout escapes every field and avoids list numbering noise");
        Check(p.primaryLines <= 3 && p.secondaryLines <= 2 && (index != 1 || p.secondaryLines == 1),
            "each tile size reserves bounded space for both the title and its summary");
        auto larger = defaults; larger.preset = L"RssHeadlines"; larger.primaryStyle = L"subtitle";
        const auto sized = RssRichPresentation(larger,widths[index],heights[index]);
        Check(sized.primaryStyle == L"subtitle" && (index != 1 || sized.primaryLines == 1),
            "explicit larger RSS titles are retained with size-aware line limits");
    }
    auto custom = defaults; custom.preset = L"Custom";
    Check(!RssUsesRichLayout(custom),"intentional Custom list composition is not silently upgraded");
    auto spaced = defaults; spaced.preset = L"RssHeadlines"; spaced.gapLines = 2;
    const auto spacedWide = RssRichPresentation(spaced,310,150);
    Check(spacedWide.gapLines == 2 && spacedWide.primaryLines == 1 && spacedWide.secondaryLines == 1,
        "explicit RSS text spacing remains effective while wide row limits reserve summary space");
    Profile profile; profile.values[{L"TileText",L"TextPreset"}] = L"RssHeadlines";
    TextPresentation parsed; std::wstring error;
    Check(ReadTextPresentation(profile,L"TileText",parsed,error) && parsed.primaryStyle == L"base" && parsed.gapLines == 0,
        "named RSS preset shares the same readable title defaults as automatic RSS layout");
    std::wstring invalid;
    Check(!AppendRssRichTileBinding(invalid,nullptr,150,headlines,L"") && invalid.empty(),"invalid RSS binding preserves the output");
    std::wstring surrogateSample = L"A";
    surrogateSample.push_back(static_cast<wchar_t>(0xD83D));
    surrogateSample.push_back(static_cast<wchar_t>(0xDE00));
    surrogateSample.push_back(static_cast<wchar_t>(0xD800));
    surrogateSample.push_back(L'B');
    surrogateSample.push_back(static_cast<wchar_t>(0xDC00));
    surrogateSample.push_back(L'C');
    std::wstring expectedSurrogate = L"A";
    expectedSurrogate.push_back(static_cast<wchar_t>(0xD83D));
    expectedSurrogate.push_back(static_cast<wchar_t>(0xDE00));
    expectedSurrogate += L"BC";
    Check(MediaXmlEscape(surrogateSample) == expectedSurrogate && RssXmlEscape(surrogateSample) == expectedSurrogate,
        "MediaXmlEscape and RssXmlEscape preserve valid surrogate pairs and skip lone unpaired surrogates");
}
void TestDiscordPresenceRssLayout() {
    Check(FormatDiscordDurationMinutes(-1).empty() && FormatDiscordDurationMinutes(0) == L"<1m" &&
        FormatDiscordDurationMinutes(59) == L"<1m" && FormatDiscordDurationMinutes(60) == L"1m" &&
        FormatDiscordDurationMinutes(3600) == L"1h" && FormatDiscordDurationMinutes(4980) == L"1h 23m" &&
        FormatDiscordDurationMinutes(86400) == L"1d" && FormatDiscordDurationMinutes(100800) == L"1d 4h",
        "Discord compact duration formatter covers sub-minute, minute, hour, and multi-day ranges");

    aip::discord::Snapshot snap;
    snap.running = true;
    snap.sendingEnabled = true;
    snap.phase = aip::discord::Phase::Active;
    snap.name = L"on Desktop";
    snap.details = L"Working on DesktopStub";
    snap.state = L"CPU: 27%, RAM: 89% (of 15.6GB)";
    snap.status = L"online";
    snap.accountName = L"Amiya (@antonomasia3rd)";
    snap.transportName = L"Gateway";
    snap.button1Label = L"Website";
    snap.button2Label = L"GitHub";
    snap.voiceIdleEnabled = true;
    snap.voiceActive = true;
    snap.voiceSelfMute = true;
    snap.voiceSelfDeaf = true;
    snap.voiceChannelId = L"987654321098765432";
    snap.voiceChannelName = L"Lounge";
    snap.voiceGuildName = L"Wonderstage";
    snap.voiceMemberCount = 3;
    snap.voiceConnectedAtUtc = 1700000000;
    snap.activityStartUtc = 1699990000;

    const std::int64_t nowUtc = 1700004980; // 1h 23m in VC, 4h 9m activity elapsed
    Snapshot frame;
    frame.active = true;
    frame.discordPresenceSource = true;
    frame.discordPresenceRows = BuildDiscordPresenceRows(snap, nowUtc);
    Check(frame.discordPresenceRows.size() == 4, "rich Discord Presence builds four sections: Activity, Account/Session, Voice, and Buttons");
    Check(frame.discordPresenceRows[0].primary == L"on Desktop" &&
        frame.discordPresenceRows[0].secondary.find(L"Working on DesktopStub") != std::wstring::npos &&
        frame.discordPresenceRows[0].secondary.find(L"CPU: 27%") != std::wstring::npos,
        "Row 0 contains activity title, details, and state");
    Check(frame.discordPresenceRows[1].primary == L"Amiya (@antonomasia3rd)" &&
        frame.discordPresenceRows[1].secondary.find(L"Sending (Gateway)") != std::wstring::npos &&
        frame.discordPresenceRows[1].secondary.find(L"Online") != std::wstring::npos &&
        frame.discordPresenceRows[1].secondary.find(L"Up 4h 9m") != std::wstring::npos,
        "Row 1 contains account name, transport status, online state, and elapsed timer");
    Check(frame.discordPresenceRows[2].primary == L"Lounge" &&
        frame.discordPresenceRows[2].secondary.find(L"In VC") != std::wstring::npos &&
        frame.discordPresenceRows[2].secondary.find(L"1h 23m") != std::wstring::npos &&
        frame.discordPresenceRows[2].secondary.find(L"Muted & deafened") != std::wstring::npos &&
        frame.discordPresenceRows[2].secondary.find(L"3 people in VC") != std::wstring::npos &&
        frame.discordPresenceRows[2].secondary.find(L"Wonderstage") != std::wstring::npos &&
        frame.discordPresenceRows[2].secondary.find(L"987654321098765432") == std::wstring::npos,
        "Row 2 uses VC channel name as title and replaces raw channel ID with live occupancy and server name");
    Check(frame.discordPresenceRows[3].primary == L"Buttons" &&
        frame.discordPresenceRows[3].secondary == L"1. Website\n2. GitHub",
        "Row 3 lists configured Button 1 and Button 2 labels");

    std::wstring mediumXml, wideXml, largeXml;
    Check(AppendDiscordPresenceTileBinding(mediumXml, L"TileMedium", 150, 150, frame) &&
        Count(mediumXml, L"<group>") == 2 &&
        mediumXml.find(L"hint-style=\"base\"") != std::wstring::npos &&
        mediumXml.find(L"hint-style=\"subheader\"") == std::wstring::npos &&
        mediumXml.find(L"Lounge") != std::wstring::npos &&
        mediumXml.find(L"1h 23m") != std::wstring::npos &&
        mediumXml.find(L"3 in VC") != std::wstring::npos,
        "Medium Discord Presence tile uses 2 compact RSS-style rows and keeps VC name, timer, and count visible");
    Check(AppendDiscordPresenceTileBinding(wideXml, L"TileWide", 310, 150, frame) &&
        Count(wideXml, L"<group>") == 2 &&
        wideXml.find(L"hint-style=\"base\"") != std::wstring::npos &&
        wideXml.find(L"hint-style=\"title\"") == std::wstring::npos &&
        wideXml.find(L"Sending (Gateway)") != std::wstring::npos &&
        wideXml.find(L"1h 23m") != std::wstring::npos &&
        wideXml.find(L"3 in VC") != std::wstring::npos,
        "Wide Discord Presence tile uses 2 compact RSS-style rows with session status and VC summary");
    Check(AppendDiscordPresenceTileBinding(largeXml, L"TileLarge", 310, 310, frame) &&
        Count(largeXml, L"<group>") == 4 &&
        largeXml.find(L"hint-style=\"base\"") != std::wstring::npos &&
        largeXml.find(L"hint-style=\"subheader\"") == std::wstring::npos &&
        largeXml.find(L"Amiya (@antonomasia3rd)") != std::wstring::npos &&
        largeXml.find(L"Lounge") != std::wstring::npos &&
        largeXml.find(L"1h 23m") != std::wstring::npos &&
        largeXml.find(L"3 people in VC") != std::wstring::npos &&
        largeXml.find(L"1. Website") != std::wstring::npos &&
        largeXml.find(L"2. GitHub") != std::wstring::npos,
        "Large Discord Presence tile shows all 4 compact RSS-style sections with VC name and member count");

    // Fallback when VC name and occupancy are unavailable still shows Voice channel + Channel ID.
    auto fallbackSnap = snap;
    fallbackSnap.voiceChannelName.clear();
    fallbackSnap.voiceGuildName.clear();
    fallbackSnap.voiceMemberCount = -1;
    const auto fallbackRows = BuildDiscordPresenceRows(fallbackSnap, nowUtc);
    Check(fallbackRows.size() == 4 && fallbackRows[2].primary == L"Voice channel" &&
        fallbackRows[2].secondary.find(L"Channel 987654321098765432") != std::wstring::npos,
        "unresolved VC metadata falls back cleanly to Voice channel and Channel ID");
    auto soloSnap = snap;
    soloSnap.voiceMemberCount = 1;
    Check(BuildDiscordPresenceRows(soloSnap, nowUtc)[2].secondary.find(L"1 person in VC") != std::wstring::npos,
        "single VC member uses singular phrasing");
    const auto skewedRows = BuildDiscordPresenceRows(snap, snap.voiceConnectedAtUtc - 2);
    Check(skewedRows[2].secondary.find(L"In VC \u00b7 <1m") != std::wstring::npos,
        "small negative clock skew against server connected_at clamps to <1m instead of hiding the VC timer");
    const auto zeroClockRows = BuildDiscordPresenceRows(snap, 0);
    Check(zeroClockRows[2].secondary.find(L"<1m") == std::wstring::npos,
        "zero reference clock omits elapsed VC timer cleanly");
    auto totalTimerSnap = snap;
    totalTimerSnap.voiceChannelStartUtc = nowUtc - (241LL * 86400LL + 14LL * 3600LL);
    const auto totalTimerRows = BuildDiscordPresenceRows(totalTimerSnap, nowUtc);
    Check(totalTimerRows[2].secondary.find(L"3 people in VC \u00b7 Total 241d 14h") != std::wstring::npos &&
        totalTimerRows[2].secondary.find(L"Wonderstage") == std::wstring::npos,
        "when voiceChannelStartUtc is available, Row 2 shows total VC timer instead of server name");
    const auto totalSkewRows = BuildDiscordPresenceRows(totalTimerSnap, totalTimerSnap.voiceChannelStartUtc - 2);
    Check(totalSkewRows[2].secondary.find(L"Total <1m") != std::wstring::npos,
        "small negative clock skew on global voice_start_time clamps to Total <1m");

    // Voice-only mode should not emit a duplicate Voice channel row.
    aip::discord::Snapshot voiceOnly = snap;
    voiceOnly.name = L"Discord Voice Idle";
    voiceOnly.button1Label.clear(); voiceOnly.button2Label.clear(); voiceOnly.activityStartUtc = 0;
    const auto voiceOnlyRows = BuildDiscordPresenceRows(voiceOnly, nowUtc);
    Check(voiceOnlyRows.size() == 2 && voiceOnlyRows[0].secondary.find(L"1h 23m") != std::wstring::npos,
        "voice-only mode keeps VC timer in the primary section without duplicating a Voice channel row");

    // Explicit Custom typography override remains respected.
    auto customFrame = frame;
    customFrame.presentation.preset = L"Custom";
    customFrame.presentation.primaryStyle = L"subtitle";
    std::wstring customXml;
    Check(AppendDiscordPresenceTileBinding(customXml, L"TileLarge", 310, 310, customFrame) &&
        customXml.find(L"hint-style=\"subtitle\"") != std::wstring::npos,
        "explicit Custom typography overrides remain effective on Discord Presence tiles");
}
void TestCenteredPinAnchor() {
    const auto primary = CenteredSecondaryPinAnchor({0,0,1920,1040},0,0,96);
    Check(primary.x == 960 && primary.y == 520 && primary.width == 1 && primary.height == 1,
        "pin selection uses the work-area center instead of the cursor position");
    const auto secondary = CenteredSecondaryPinAnchor({-2560,-1440,0,0},-2560,-1440,144);
    Check(secondary.x > 853.3f && secondary.x < 853.4f && secondary.y == 480,
        "negative-origin monitor coordinates are first made owner-relative then converted to DIPs");
    const auto visible = CenteredSecondaryPinAnchor({1920,0,5760,2080},2100,120,192);
    Check(visible.x == 870 && visible.y == 460,
        "an already positioned visible owner receives its own client-coordinate anchor at 200 percent DPI");
    const auto fallback = CenteredSecondaryPinAnchor({0,40,1920,1080},0,40,0);
    Check(fallback.x == 960 && fallback.y == 520,
        "unknown DPI falls back to 96 without changing work-area taskbar offsets");
}
}
int main() {
    try { TestStatus(); TestLayouts(); TestSettings(); TestPresentation(); TestStatusHeadingDefaults(); TestRssReadableDefaults(); TestDiscordPresenceRssLayout(); TestCenteredPinAnchor(); std::cout << checks << " media presentation checks passed\n"; return 0; }
    catch (const std::exception& error) { std::cerr << "After " << checks << " checks: " << error.what() << '\n'; return 1; }
}
