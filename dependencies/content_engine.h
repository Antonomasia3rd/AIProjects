#pragma once
#include "app_launcher.h"

// Platform-neutral composition policy. Providers return data; the host owns
// rendering and delivery. No provider writes the user's configuration.
#include <algorithm>
#include <array>
#include <cstdint>
#include <cwctype>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include <utility>
#include "hardware/caps_blink_engine.h"
#include "asusblink/pattern.h"
#include "content_sources/notes_model.h"
#include "content_sources/notes_signin_model.h"
#include "content_sources/prayer_times_model.h"
#include "tile_text_presentation.h"
#include "battery_tile_layout.h"
#include "smtc_selection.h"
#include "tile_delivery_policy.h"
#include "DiscordRPC/presence_defaults.h"

namespace aip { namespace content {
constexpr int MaxEntries = 32;
constexpr std::size_t MaxText = 4096;
enum class TextMode { Auto, Overlay, Off };
enum class CycleDriver { DesktopStub, Auto, Windows };
enum class MediaPlaybackState { Unknown, Playing, Paused, Stopped };
enum class MediaRepeatMode { Unknown, Off, List, Track };
enum class MediaToggleState { Unknown, Off, On };
enum class MediaIndicatorMode { Status, AppIcon, None };
struct SmtcConfiguration {
    SmtcSelection selection;
    MediaIndicatorMode indicatorMode = MediaIndicatorMode::Status;
    bool showRepeatShuffle = false;
};
struct Choice { const wchar_t* value; const wchar_t* label; };
enum class BackgroundId {
    Wallpaper,
    LiveWallpaper,
    Image,
    None,
    SmtcArtwork,
    Transparent,
    Unknown,
};
struct BackgroundDescriptor {
    const wchar_t* value;
    const wchar_t* label;
    BackgroundId id;
};
enum class SourceId {
    CustomText,
    RssFeed,
    CapsLock,
    Smtc,
    Notes,
    DiscordRpc,
    CapsBlink,
    AsusBlink,
    PrayerTimes,
    Unknown,
};
// This is the one canonical source catalog. INI normalization, the tray
// source picker, and the DesktopStub source host share its IDs and labels.
struct SourceDescriptor {
    const wchar_t* value;
    const wchar_t* label;
    SourceId id;
    // Read-only data can refresh ahead of a future cycle slot. Sources that
    // can send output or change device state run only in the active content.
    bool refreshesWhileInactive;
};
inline constexpr Choice TextModes[] = {
    {L"Auto", L"Windows text with bitmap fallback"},
    {L"Overlay", L"Text over the background image"},
    {L"Off", L"Hide text"},
};
inline constexpr Choice CycleDrivers[] = {
    {L"DesktopStub", L"DesktopStub timer (chosen interval)"},
    {L"Auto", L"Windows when available, otherwise DesktopStub"},
    {L"Windows", L"Windows Live Tile queue (up to five items)"},
};
inline constexpr BackgroundDescriptor Backgrounds[] = {
    {L"Wallpaper", L"Desktop wallpaper", BackgroundId::Wallpaper},
    {L"LiveWallpaper", L"Live wallpaper capture", BackgroundId::LiveWallpaper},
    {L"Image", L"Custom image", BackgroundId::Image},
    {L"None", L"Solid color", BackgroundId::None},
    {L"SMTCArtwork", L"Now playing artwork (SMTC)", BackgroundId::SmtcArtwork},
    {L"Transparent", L"Nothing / transparent", BackgroundId::Transparent},
};
inline constexpr SourceDescriptor Sources[] = {
    {L"CustomText", L"Custom text", SourceId::CustomText, false},
    {L"RssFeed", L"RSS / Atom headlines", SourceId::RssFeed, true},
    {L"CapsLock", L"Caps Lock status", SourceId::CapsLock, false},
    {L"SMTC", L"Now playing (SMTC)", SourceId::Smtc, true},
    {L"Notes", L"Real-Time Notes", SourceId::Notes, true},
    {L"DiscordRPC", L"Discord Rich Presence", SourceId::DiscordRpc, false},
    {L"CapsBlink", L"Caps indicator pattern", SourceId::CapsBlink, false},
    {L"AsusBlink", L"ASUS indicator patterns", SourceId::AsusBlink, false},
    {L"PrayerTimes", L"Islamic prayer times", SourceId::PrayerTimes, true},
};
inline constexpr const wchar_t* AsusPatternKeys[] = {L"MicState", L"MicInterval", L"MicDuration", L"KeyboardState", L"KeyboardInterval", L"KeyboardDuration", L"ErrorRetry", L"ErrorAction"};
inline constexpr const wchar_t* AsusPatternDefaults[] = {L"off", L"0", L"once", L"off", L"0", L"once", L"3", L"continue"};
struct AsusConfiguration {
    bool hardwareEnabled = false, readDiskActivity = false, paused = false;
    std::wstring profilePath;
    std::map<std::wstring, std::wstring> settings;
};
struct DiscordConfiguration {
    bool send = false, clearOnStop = true;
    int refreshSeconds = 5, timeoutMs = 5000;
    bool voiceIdleEnabled = false, voiceIdleSelfMute = true, voiceIdleSelfDeaf = true;
    std::wstring voiceIdleGuildId, voiceIdleChannelId;
    std::wstring profilePath, clientId, name = aip::discord::DefaultActivityName,
        details = aip::discord::DefaultDetailsTemplate, state = aip::discord::DefaultStateTemplate;
    std::map<std::pair<std::wstring, std::wstring>, std::wstring> profileValues;
};
inline constexpr Choice NotesResources[] = {{L"Resin", L"Genshin Impact resin"}, {L"Stamina", L"Star Rail stamina"}, {L"Charge", L"Zenless Zone Zero charge"}};
struct NotesAccount {
    std::wstring uid, token, userId, tokenProtected, userIdProtected, server;
    int refreshSeconds = 0; // Zero inherits the global refresh preference.
};
struct NotesConfiguration {
    int refreshSeconds = 300, timeoutSeconds = 15, maximumBytes = 1048576;
    std::array<NotesAccount, 3> accounts;
};
struct Text { std::wstring primary, secondary, badge, iconTopic; };
struct Entry {
    bool enabled = true;
    std::wstring name, background = L"Wallpaper", imagePath;
    std::vector<std::wstring> sources;
    Text custom;
    int rssItem = 1; // One-based index; independent of the content's cycle position.
    int notesResource = 0;
    aip::notes::DetailId notesDetail = aip::notes::DetailId::Summary;
};
struct Configuration {
    bool enabled = false, cycle = false;
    int cycleSeconds = 10, refreshSeconds = 2;
    TextMode textMode = TextMode::Auto;
    CycleDriver cycleDriver = CycleDriver::DesktopStub;
    std::vector<Entry> entries;
    NotesConfiguration notes;
    SmtcConfiguration smtc;
    DiscordConfiguration discord;
    aip::caps::Config caps;
    AsusConfiguration asus;
    aip::prayer::Configuration prayer;
    TextPresentation presentation;
};
struct TileAppearance {
    std::wstring background = L"Transparent";
    std::wstring branding = L"Name";
    std::wstring backgroundColor = L"Auto";
};
// Calendar presentation is structured before formatting a particular tile.
// Never recover date/time columns by splitting locale-dependent display text.
struct CalendarEvent {
    std::wstring title,timeRange,startTime,dateLabel,location;
    bool isToday=false,allDay=false;
    // Native Medium and Wide request different formatter flags. Keep their
    // prepared labels separate from the Large range and compact agenda time.
    std::wstring mediumWhen,wideWhen;
    std::wstring dayKey; // Locale-independent civil day identity; never group by display labels.
};
enum class CalendarFlavor { NextEvent, Agenda };
struct Snapshot {
    bool discordAccountSource=false,discordProfileSource=false,discordPresenceSource=false;
    std::vector<Text> discordAccountRows;
    std::vector<Text> discordPresenceRows;
    std::wstring discordAvatarPath;
    std::shared_ptr<const void> discordAvatarLease;
    int discordAvatarScalePercent=100;
    bool batterySource=false;
    BatteryTileText batteryText;
    bool appLauncherSource=false;
    aip::app_launcher::Configuration launcher;
    bool mailSource=false,mailIncludeLarge=true,mailBadgeEnabled=true;
    bool rssSource=false;
    std::vector<Text> mailRows;
    std::size_t mailMessageIndex=0;
    int mailUnreadCount=0;
    std::wstring mailboxAddress; // Private current-account activation hint; not XML text/arguments.
    bool active = false;
    int capturedWallpaperFit = -1; // Host FitMode ordinal; -1 keeps legacy desktop resolution.
    TileDeliveryPolicy policy;
    // In-memory explicit host-preparation receipt; ordinary source frames leave
    // it empty. Admission must still verify the captured current tile policy.
    std::wstring mainHostSetupPolicyKey;
    TileAppearance registrationAppearance;
    std::wstring artworkTopic, sourceDiagnostic,deliveryDiagnostic;
    std::wstring name, backgroundPath, activationArguments;
    Text text;
    TextMode textMode = TextMode::Auto;
    BackgroundId backgroundId = BackgroundId::Wallpaper;
    bool nativeQueue = false, nativeQueueReset = false;
    std::wstring nativeQueueTag, nativeQueueLayout, nativeQueueFrameKey;
    std::wstring secondaryTileId, secondaryFrameKey;
    std::wstring secondaryBranding;
    bool galleryFrame = false, galleryContain = false;
    std::wstring galleryGroupId, galleryTileId, galleryEpoch, galleryImageId;
    std::uint64_t galleryTicket = 0;
    unsigned gallerySlot = 0, gallerySlotCount = 0;
    std::vector<Text> rssHeadlines;
    std::vector<Text> detailRows;
    bool prayerSource = false;
    aip::prayer::ClockText prayerClock;
    bool clockSource = false, calendarSource = false;
    struct DateTimeText { std::wstring time,weekday,dayNumber,date,location,shortWeekday; bool rightToLeft=false; } dateTime;
    std::vector<CalendarEvent> calendarEvents;
    CalendarFlavor calendarFlavor=CalendarFlavor::NextEvent;
    std::wstring calendarAgendaHeader=L"Today",calendarAgendaEmpty=L"No other events today";
    unsigned calendarAgendaHighlightThrough=0;
    std::wstring detailTopic;
    bool gameSource=false;
    bool smtcSource = false, smtcShowRepeatShuffle = false, wrapSourceText = false;
    MediaPlaybackState smtcState = MediaPlaybackState::Unknown;
    MediaIndicatorMode smtcIndicator = MediaIndicatorMode::Status;
    MediaRepeatMode smtcRepeat = MediaRepeatMode::Unknown;
    MediaToggleState smtcShuffle = MediaToggleState::Unknown;
    std::wstring smtcAppName, smtcAppIconPath;
    std::shared_ptr<const void> smtcAppIconLease;
    // Keep an immutable source asset alive while a published/render snapshot
    // still reads it. The portable composition model does not own its files.
    std::shared_ptr<const void> backgroundLease;
    TextPresentation presentation;
};
inline std::wstring Trim(std::wstring s) {
    const auto first = s.find_first_not_of(L" \t\r\n");
    if (first == std::wstring::npos) return {};
    return s.substr(first, s.find_last_not_of(L" \t\r\n") - first + 1);
}
inline std::wstring Lower(std::wstring s) {
    for (auto& ch : s) ch = static_cast<wchar_t>(std::towlower(ch));
    return s;
}
inline const BackgroundDescriptor* FindBackgroundDescriptor(const std::wstring& value) {
    const auto canonical = Lower(Trim(value));
    for (const auto& background : Backgrounds)
        if (canonical == Lower(background.value)) return &background;
    return nullptr;
}
inline BackgroundId BackgroundIdFor(const std::wstring& value) {
    const auto* background = FindBackgroundDescriptor(value);
    return background ? background->id : BackgroundId::Unknown;
}
inline std::wstring SupportedBackgroundNames() {
    std::wstring names;
    for (const auto& background : Backgrounds) {
        if (!names.empty()) names += L", ";
        names += background.value;
    }
    return names;
}
inline const SourceDescriptor* FindSourceDescriptor(const std::wstring& value) {
    const auto canonical = Lower(Trim(value));
    for (const auto& source : Sources)
        if (canonical == Lower(source.value)) return &source;
    return nullptr;
}
inline const SourceDescriptor* FindSourceDescriptor(SourceId id) {
    for (const auto& source : Sources)
        if (source.id == id) return &source;
    return nullptr;
}
inline SourceId SourceIdFor(const std::wstring& value) {
    const auto* source = FindSourceDescriptor(value);
    return source ? source->id : SourceId::Unknown;
}
inline bool SourceRefreshesWhileInactive(SourceId id) {
    const auto* source = FindSourceDescriptor(id);
    return source && source->refreshesWhileInactive;
}
inline std::wstring SupportedSourceNames() {
    std::wstring names;
    for (const auto& source : Sources) {
        if (!names.empty()) names += L", ";
        names += source.value;
    }
    return names;
}
inline bool EntryUsesSource(const Entry& entry, SourceId id) {
    return std::any_of(entry.sources.begin(), entry.sources.end(), [id](const std::wstring& source) {
        return SourceIdFor(source) == id;
    });
}
inline bool ParseInt(const std::wstring& input, int low, int high, int& result) {
    auto s = Trim(input);
    if (s.empty()) return false;
    std::uint64_t value = 0;
    for (auto ch : s) {
        if (ch < L'0' || ch > L'9') return false;
        value = value * 10 + static_cast<unsigned>(ch - L'0');
        if (value > static_cast<std::uint64_t>(high)) return false;
    }
    if (value < static_cast<std::uint64_t>(low)) return false;
    result = static_cast<int>(value); return true;
}
inline bool ParseBool(const std::wstring& input, bool& value) {
    auto s = Lower(Trim(input));
    if (s == L"1" || s == L"true" || s == L"yes" || s == L"on" || s == L"enabled") { value = true; return true; }
    if (s == L"0" || s == L"false" || s == L"no" || s == L"off" || s == L"disabled") { value = false; return true; }
    return false;
}
inline bool EntrySection(const std::wstring& section) {
    auto s = Lower(section);
    if (s.compare(0, 8, L"content.") != 0) return false;
    int index = 0;
    return ParseInt(s.substr(8), 1, MaxEntries, index) && s.substr(8) == std::to_wstring(index);
}
inline bool KnownSection(const std::wstring& section) {
    auto s = Lower(section);
    return s == L"content" || s.compare(0, 8, L"content.") == 0 || s == L"notes" || s.compare(0, 6, L"notes.") == 0 || s == L"discord" || s == L"capsblink" || s == L"asusblink" || s == L"smtc" || s == L"prayertimes" || s == L"tiletext";
}
inline bool SensitiveSetting(const std::wstring& section, const std::wstring& key) {
    const auto k = Lower(key);
    return Lower(section).compare(0, 6, L"notes.") == 0 && (k.compare(0, 6, L"ltoken") == 0 || k.compare(0, 5, L"ltuid") == 0);
}
inline bool ParseSources(const std::wstring& value, std::vector<std::wstring>& sources) {
    sources.clear();
    if (Trim(value).empty()) return true;
    std::size_t start = 0;
    while (start <= value.size()) {
        auto end = value.find(L',', start);
        const auto* source = FindSourceDescriptor(value.substr(start, end == std::wstring::npos ? end : end - start));
        if (!source) return false;
        const std::wstring canonical = source->value;
        if (std::find(sources.begin(), sources.end(), canonical) != sources.end()) return false;
        sources.push_back(canonical);
        if (end == std::wstring::npos) break;
        start = end + 1;
    }
    return true;
}
inline bool ParseDiscordProfileKey(const std::wstring& key, std::wstring& profileSection, std::wstring& profileKey) {
    profileSection.clear(); profileKey.clear();
    const auto lower = Lower(Trim(key));
    if (lower.compare(0, 8, L"profile.") != 0) return false;
    const auto dot = lower.find(L'.', 8);
    if (dot == std::wstring::npos || dot == 8 || dot + 1 >= lower.size()) return false;
    const auto sec = lower.substr(8, dot - 8), opt = lower.substr(dot + 1);
    const auto validIdent = [](const std::wstring& s) {
        return !s.empty() && s.size() <= 64 && std::all_of(s.begin(), s.end(), [](wchar_t c) {
            return (c >= L'a' && c <= L'z') || (c >= L'0' && c <= L'9') || c == L'_';
        });
    };
    if (!validIdent(sec) || !validIdent(opt)) return false;
    profileSection = sec; profileKey = opt; return true;
}
inline bool NormalizeSetting(const std::wstring& section, const std::wstring& key,
                             std::wstring& value, std::wstring& error) {
    if (!KnownSection(section)) return true;
    const bool root = Lower(section) == L"content";
    const auto k = Lower(key);
    error = section + L"." + key + L": ";
    if (Lower(section) == L"tiletext") {
        if (IsTextPresentationKey(key)) return NormalizeTextPresentationSetting(key, value, error);
        error.clear(); return true; // Existing TileText content/applicability keys keep their prior policy.
    }
    if (Lower(section) == L"prayertimes") {
        auto canonicalKey = key;
        return aip::prayer::NormalizeSetting(canonicalKey, value, error);
    }
    if (Lower(section) == L"smtc") {
        if(k==L"sessionmode"||k==L"sessionappid"||k==L"sessioninstance")return NormalizeSmtcSelectionSetting(k,value,error);
        if (k == L"indicator") {
            const auto mode = Lower(Trim(value));
            if (mode == L"status") value = L"Status";
            else if (mode == L"appicon") value = L"AppIcon";
            else if (mode == L"none") value = L"None";
            else { error += L"expected Status, AppIcon, or None."; return false; }
        } else if (k == L"showrepeatshuffle") {
            bool enabled = false;
            if (!ParseBool(value, enabled)) { error += L"expected true/false."; return false; }
            value = enabled ? L"1" : L"0";
        } else { error += L"unknown SMTC setting."; return false; }
        error.clear(); return true;
    }
    if (Lower(section) == L"asusblink") {
        if (k == L"hardwareenabled" || k == L"readdiskactivity" || k == L"paused") {
            bool parsed = false;
            if (!ParseBool(value, parsed)) { error += L"expected true/false."; return false; }
            value = parsed ? L"1" : L"0";
        } else if (k == L"profilepath") {
            if (value.size() > MaxText || value.find(L'\0') != std::wstring::npos) { error += L"invalid path text."; return false; }
        } else {
            bool known = false;
            for (const auto* name : AsusPatternKeys) if (k == Lower(name)) known = true;
            // The native parser owns numbered-event spelling and bounds; no
            // second event grammar or invented limit is needed in the host.
            if (!known && k.compare(0, 5, L"event") != 0) { error += L"unknown inline pattern setting."; return false; }
            aip::asus::Configuration parsed;
            if (!aip::asus::ParseConfiguration({{key, value}}, parsed, error)) return false;
        }
        error.clear(); return true;
    }
    if (Lower(section) == L"capsblink") {
        if (k == L"hardwareenabled") {
            bool parsed = false;
            if (!ParseBool(value, parsed)) { error += L"expected true/false."; return false; }
            value = parsed ? L"1" : L"0";
        } else if (k == L"blinkintervalms") {
            int parsed = 0;
            if (!ParseInt(value, 50, 86400000, parsed)) { error += L"expected 50-86400000 milliseconds."; return false; }
            value = std::to_wstring(parsed);
        } else if (k == L"keyboardtargetpath") {
            aip::caps::Config config;
            config.target = value;
            if (!aip::caps::Normalize(config, error)) return false;
            value = config.target;
        } else { error += L"unknown CapsBlink setting."; return false; }
        error.clear(); return true;
    }
    if (Lower(section) == L"discord") {
        if (k == L"sendpresence" || k == L"clearonstop" ||
            k == L"voiceidleenabled" || k == L"voiceidleselfmute" || k == L"voiceidleselfdeaf") {
            bool parsed = false;
            if (!ParseBool(value, parsed)) { error += L"expected true/false."; return false; }
            value = parsed ? L"1" : L"0";
        } else if (k == L"refreshseconds" || k == L"operationtimeoutms") {
            int parsed = 0;
            if (!ParseInt(value, k == L"refreshseconds" ? 1 : 100, k == L"refreshseconds" ? 86400 : 30000, parsed)) {
                error += L"integer outside supported range."; return false;
            }
            value = std::to_wstring(parsed);
        } else if (k == L"clientid" || k == L"voiceidleguildid" || k == L"voiceidlechannelid") {
            value = Trim(value);
            if (!value.empty() && (value.size() < 17 || value.size() > 20 ||
                std::any_of(value.begin(), value.end(), [](wchar_t ch) { return ch < L'0' || ch > L'9'; }))) {
                error += L"expected 17-20 digits or an empty preview client ID."; return false;
            }
        } else if (k == L"profilepath" || k == L"name" || k == L"details" || k == L"state") {
            if (value.size() > MaxText || value.find(L'\0') != std::wstring::npos) { error += L"invalid text length or NUL."; return false; }
        } else if (std::wstring ps, pk; ParseDiscordProfileKey(k, ps, pk)) {
            const std::size_t limit = (pk == L"token" || pk == L"token_protected") ? 65536 : 4096;
            if (value.size() > limit || value.find(L'\0') != std::wstring::npos) { error += L"invalid Discord profile option length or NUL."; return false; }
        } else { error += L"unknown Discord setting."; return false; }
        error.clear(); return true;
    }
    if (Lower(section) == L"notes") {
        int low = 0, high = 0, parsed = 0;
        if (k == L"refreshseconds") { low = 30; high = 86400; }
        else if (k == L"httptimeoutseconds") { low = 1; high = 120; }
        else if (k == L"maximumbytes") { low = 1024; high = 16777216; }
        else { error += L"unknown Notes setting."; return false; }
        if (!ParseInt(value, low, high, parsed)) { error += L"integer outside supported range."; return false; }
        value = std::to_wstring(parsed); error.clear(); return true;
    }
    if (Lower(section).compare(0, 6, L"notes.") == 0) {
        auto accountKey = k;
        if (accountKey == L"ltoken_v2" || accountKey == L"ltuid_v2")
            accountKey.erase(std::remove(accountKey.begin(), accountKey.end(), L'_'), accountKey.end());
        bool known = false;
        for (const auto& resource : NotesResources) if (Lower(section.substr(6)) == Lower(resource.value)) known = true;
        const bool protectedValue = accountKey == L"ltokenprotected" || accountKey == L"ltuidprotected" || accountKey == L"ltokenv2protected" || accountKey == L"ltuidv2protected";
        if (!known || (accountKey != L"uid" && accountKey != L"server" && accountKey != L"ltoken" && accountKey != L"ltuid" && accountKey != L"ltokenv2" && accountKey != L"ltuidv2" && !protectedValue && accountKey != L"refreshseconds" && accountKey != L"refreshintervalseconds")) { error += L"unknown account setting."; return false; }
        value = Trim(value);
        if (accountKey == L"server") {
            value = Lower(value);
            int resource = 0;
            for (; resource < 3; ++resource) if (Lower(section.substr(6)) == Lower(NotesResources[resource].value)) break;
            if (!value.empty() && !aip::notes::ValidAccountServer(static_cast<aip::notes::ResourceKind>(resource), value)) {
                error += L"server is not supported by this game."; return false;
            }
            error.clear(); return true;
        }
        if (accountKey == L"refreshseconds" || accountKey == L"refreshintervalseconds") {
            int parsed = 0;
            if (!ParseInt(value, 0, 86400, parsed) || (parsed && parsed < 30)) { error += L"expected 0 (inherit) or 30-86400 seconds."; return false; }
            value = std::to_wstring(parsed); error.clear(); return true;
        }
        if (protectedValue) {
            if (!value.empty()) {
                const auto lower = Lower(value);
                const auto prefix = lower.compare(0, 14, L"dpapi:v1:utf8:") == 0 ? 14u : lower.compare(0, 6, L"dpapi:") == 0 ? 6u : 0u;
                if (!prefix || value.size() > 65536 || value.size() <= prefix || (value.size() - prefix) % 2 ||
                    std::any_of(value.begin() + prefix, value.end(), [](wchar_t ch) { return !((ch >= L'0' && ch <= L'9') || (ch >= L'a' && ch <= L'f') || (ch >= L'A' && ch <= L'F')); })) {
                    error += L"invalid protected credential encoding (not shown)."; return false;
                }
            }
            error.clear(); return true;
        }
        if (value.size() > (accountKey == L"uid" ? 32u : MaxText) ||
            std::any_of(value.begin(), value.end(), [&](wchar_t ch) { return accountKey == L"uid" ? ch < L'0' || ch > L'9' : ch < 0x20 || ch == L';' || ch == 0x7F; })) {
            error += L"invalid account value (not shown)."; return false;
        }
        error.clear(); return true;
    }
    if (!root && !EntrySection(section)) { error += L"entry number must be 1 through 32 (without leading zeroes)."; return false; }
    if (k == L"enabled" || (root && k == L"cycleenabled")) {
        bool parsed = false;
        if (!ParseBool(value, parsed)) { error += L"expected true/false."; return false; }
        value = parsed ? L"1" : L"0";
    } else if (root && (k == L"count" || k == L"cycleseconds" || k == L"refreshseconds")) {
        int parsed = 0;
        if (!ParseInt(value, 1, k == L"count" ? MaxEntries : 86400, parsed)) { error += L"integer outside supported range."; return false; }
        value = std::to_wstring(parsed);
    } else if (!root && k == L"notesresource") {
        for (const auto& resource : NotesResources) if (Lower(Trim(value)) == Lower(resource.value)) {
            value = resource.value; error.clear(); return true;
        }
        error += L"expected Resin, Stamina, or Charge."; return false;
    } else if (!root && k == L"notesdetail") {
        for (const auto& detail : aip::notes::Details) if (Lower(Trim(value)) == Lower(detail.value)) {
            value = detail.value; error.clear(); return true;
        }
        error += L"unknown Notes detail."; return false;
    } else if (!root && k == L"rssitem") {
        int parsed = 0;
        if (!ParseInt(value, 1, 20, parsed)) { error += L"expected a headline number from 1 to 20."; return false; }
        value = std::to_wstring(parsed);
    } else if (root && k == L"textmode") {
        auto mode = Lower(Trim(value));
        if (mode == L"auto") value = L"Auto";
        else if (mode == L"overlay") value = L"Overlay";
        else if (mode == L"off") value = L"Off";
        else { error += L"expected Auto, Overlay, or Off."; return false; }
    } else if (root && k == L"cycledriver") {
        auto driver = Lower(Trim(value));
        if (driver == L"desktopstub") value = L"DesktopStub";
        else if (driver == L"auto") value = L"Auto";
        else if (driver == L"windows") value = L"Windows";
        else { error += L"expected DesktopStub, Auto, or Windows."; return false; }
    } else if (!root && k == L"background") {
        const auto* background = FindBackgroundDescriptor(value);
        if (!background) {
            error += L"expected " + SupportedBackgroundNames() + L".";
            return false;
        }
        value = background->value;
    } else if (!root && k == L"textsources") {
        std::vector<std::wstring> sources;
        if (!ParseSources(value, sources)) {
            error += L"expected unique " + SupportedSourceNames() + L" names separated by commas.";
            return false;
        }
        value.clear();
        for (auto& source : sources) { if (!value.empty()) value += L","; value += source; }
    } else if (!root && (k == L"name" || k == L"imagepath" || k == L"text" || k == L"secondarytext" || k == L"badgetext")) {
        if (value.size() > MaxText || value.find(L'\0') != std::wstring::npos) { error += L"text must contain at most 4096 characters and no NUL."; return false; }
    } else { error += L"unknown setting."; return false; }
    error.clear(); return true;
}
template<class Reader> bool ReadConfiguration(Reader read, Configuration& result, std::wstring& error,
        const std::map<std::wstring, std::wstring>& asusEvents = {},
        const std::map<std::pair<std::wstring, std::wstring>, std::wstring>& discordProfileValues = {}) {
    Configuration cfg;
    bool valid = true;
    auto get = [&](const std::wstring& section, const wchar_t* key, const wchar_t* fallback) {
        auto value = read(section.c_str(), key, fallback);
        std::wstring issue;
        if (!NormalizeSetting(section, key, value, issue)) { if (valid) error = issue; valid = false; }
        return value;
    };
    cfg.enabled = get(L"Content", L"Enabled", L"0") == L"1";
    cfg.cycle = get(L"Content", L"CycleEnabled", L"0") == L"1";
    ParseInt(get(L"Content", L"CycleSeconds", L"10"), 1, 86400, cfg.cycleSeconds);
    ParseInt(get(L"Content", L"RefreshSeconds", L"2"), 1, 86400, cfg.refreshSeconds);
    auto mode = get(L"Content", L"TextMode", L"Auto");
    cfg.textMode = mode == L"Overlay" ? TextMode::Overlay : mode == L"Off" ? TextMode::Off : TextMode::Auto;
    const auto driver = get(L"Content", L"CycleDriver", L"DesktopStub");
    cfg.cycleDriver = driver == L"Auto" ? CycleDriver::Auto : driver == L"Windows" ? CycleDriver::Windows : CycleDriver::DesktopStub;
    int count = 1;
    ParseInt(get(L"Content", L"Count", L"1"), 1, MaxEntries, count);
    for (int i = 1; i <= count; ++i) {
        auto section = L"Content." + std::to_wstring(i);
        Entry entry;
        entry.enabled = get(section, L"Enabled", L"1") == L"1";
        entry.name = get(section, L"Name", section.c_str());
        entry.background = get(section, L"Background", L"Wallpaper");
        entry.imagePath = get(section, L"ImagePath", L"");
        ParseSources(get(section, L"TextSources", L""), entry.sources);
        entry.custom.primary = get(section, L"Text", L"");
        entry.custom.secondary = get(section, L"SecondaryText", L"");
        entry.custom.badge = get(section, L"BadgeText", L"");
        ParseInt(get(section, L"RssItem", L"1"), 1, 20, entry.rssItem);
        const auto notesResource = get(section, L"NotesResource", L"Resin");
        for (int resource = 0; resource < 3; ++resource) if (notesResource == NotesResources[resource].value) entry.notesResource = resource;
        const auto notesDetail = get(section, L"NotesDetail", L"Summary");
        for (const auto& detail : aip::notes::Details) if (notesDetail == detail.value) entry.notesDetail = detail.id;
        if (!aip::notes::DetailAvailable(entry.notesResource, entry.notesDetail)) {
            if (valid) error = section + L".NotesDetail is unavailable for its selected game.";
            valid = false;
        }
        if (entry.enabled && BackgroundIdFor(entry.background) == BackgroundId::Image && Trim(entry.imagePath).empty()) {
            if (valid) error = section + L".ImagePath is required for an Image background.";
            valid = false;
        }
        cfg.entries.push_back(std::move(entry));
    }
    ParseInt(get(L"Notes", L"RefreshSeconds", L"300"), 30, 86400, cfg.notes.refreshSeconds);
    ParseInt(get(L"Notes", L"HttpTimeoutSeconds", L"15"), 1, 120, cfg.notes.timeoutSeconds);
    ParseInt(get(L"Notes", L"MaximumBytes", L"1048576"), 1024, 16777216, cfg.notes.maximumBytes);
    for (int resource = 0; resource < 3; ++resource) {
        const auto section = L"Notes." + std::wstring(NotesResources[resource].value);
        cfg.notes.accounts[resource].uid = get(section, L"UID", L"");
        cfg.notes.accounts[resource].server = get(section, L"Server", L"");
        cfg.notes.accounts[resource].token = get(section, L"LToken", read(section.c_str(), L"LTokenV2", read(section.c_str(), L"ltoken_v2", L"").c_str()).c_str());
        cfg.notes.accounts[resource].userId = get(section, L"LTUid", read(section.c_str(), L"LTuidV2", read(section.c_str(), L"ltuid_v2", L"").c_str()).c_str());
        cfg.notes.accounts[resource].tokenProtected = get(section, L"LTokenProtected", read(section.c_str(), L"LTokenV2Protected", L"").c_str());
        cfg.notes.accounts[resource].userIdProtected = get(section, L"LTUidProtected", read(section.c_str(), L"LTuidV2Protected", L"").c_str());
        ParseInt(get(section, L"RefreshSeconds", read(section.c_str(), L"RefreshIntervalSeconds", L"0").c_str()), 0, 86400, cfg.notes.accounts[resource].refreshSeconds);
    }
    cfg.discord.profilePath = get(L"Discord", L"ProfilePath", L"");
    const auto mediaIndicator = get(L"SMTC", L"Indicator", L"Status");
    cfg.smtc.indicatorMode = mediaIndicator == L"AppIcon" ? MediaIndicatorMode::AppIcon :
        mediaIndicator == L"None" ? MediaIndicatorMode::None : MediaIndicatorMode::Status;
    cfg.smtc.showRepeatShuffle = get(L"SMTC", L"ShowRepeatShuffle", L"0") == L"1";
    cfg.smtc.selection.mode=get(L"SMTC",L"SessionMode",L"Current");
    cfg.smtc.selection.appId=get(L"SMTC",L"SessionAppId",L"");
    ParseInt(get(L"SMTC",L"SessionInstance",L"0"),0,64,cfg.smtc.selection.instance);
    const bool externalDiscordProfile = !Trim(cfg.discord.profilePath).empty();
    const auto discordInline = [&](const wchar_t* key, const wchar_t* fallback) {
        // Preserve dormant inline values for repair/switching. Only the active
        // representation's semantics may reject a complete configuration.
        return externalDiscordProfile ? read(L"Discord", key, fallback) : get(L"Discord", key, fallback);
    };
    cfg.discord.clientId = discordInline(L"ClientId", L"");
    cfg.discord.name = discordInline(L"Name", aip::discord::DefaultActivityName);
    cfg.discord.details = discordInline(L"Details", aip::discord::DefaultDetailsTemplate);
    cfg.discord.state = discordInline(L"State", aip::discord::DefaultStateTemplate);
    cfg.discord.send = get(L"Discord", L"SendPresence", L"0") == L"1";
    cfg.discord.clearOnStop = get(L"Discord", L"ClearOnStop", L"1") == L"1";
    ParseInt(get(L"Discord", L"RefreshSeconds", L"5"), 1, 86400, cfg.discord.refreshSeconds);
    ParseInt(get(L"Discord", L"OperationTimeoutMs", L"5000"), 100, 30000, cfg.discord.timeoutMs);
    cfg.discord.voiceIdleEnabled = get(L"Discord", L"VoiceIdleEnabled", L"0") == L"1";
    cfg.discord.voiceIdleGuildId = get(L"Discord", L"VoiceIdleGuildId", L"");
    cfg.discord.voiceIdleChannelId = get(L"Discord", L"VoiceIdleChannelId", L"");
    cfg.discord.voiceIdleSelfMute = get(L"Discord", L"VoiceIdleSelfMute", L"1") == L"1";
    cfg.discord.voiceIdleSelfDeaf = get(L"Discord", L"VoiceIdleSelfDeaf", L"1") == L"1";
    for (const auto& entry : discordProfileValues) {
        const auto settingKey = L"Profile." + entry.first.first + L"." + entry.first.second;
        auto value = entry.second;
        std::wstring issue;
        if (!externalDiscordProfile && !NormalizeSetting(L"Discord", settingKey, value, issue)) { if (valid) error = issue; valid = false; }
        cfg.discord.profileValues[entry.first] = std::move(value);
    }
    cfg.caps.actionsEnabled = get(L"CapsBlink", L"HardwareEnabled", L"0") == L"1";
    cfg.caps.target = get(L"CapsBlink", L"KeyboardTargetPath", L"Auto");
    ParseInt(get(L"CapsBlink", L"BlinkIntervalMs", L"500"), 50, 86400000, cfg.caps.intervalMs);
    cfg.asus.hardwareEnabled = get(L"AsusBlink", L"HardwareEnabled", L"0") == L"1";
    cfg.asus.readDiskActivity = get(L"AsusBlink", L"ReadDiskActivity", L"0") == L"1";
    cfg.asus.paused = get(L"AsusBlink", L"Paused", L"0") == L"1";
    cfg.asus.profilePath = get(L"AsusBlink", L"ProfilePath", L"");
    const bool externalAsusProfile = !Trim(cfg.asus.profilePath).empty();
    for (std::size_t option = 0; option < 8; ++option)
        cfg.asus.settings[AsusPatternKeys[option]] = !externalAsusProfile
            ? get(L"AsusBlink", AsusPatternKeys[option], AsusPatternDefaults[option])
            : read(L"AsusBlink", AsusPatternKeys[option], AsusPatternDefaults[option]);
    for (const auto& setting : asusEvents) {
        auto value = setting.second;
        std::wstring issue;
        if (Lower(setting.first).compare(0, 5, L"event") != 0 ||
            (!externalAsusProfile && !NormalizeSetting(L"AsusBlink", setting.first, value, issue))) {
            if (valid) error = issue.empty() ? L"Expected an ASUS numbered-event setting." : issue;
            valid = false;
        } else cfg.asus.settings[setting.first] = std::move(value);
    }
    if (!externalAsusProfile) {
        aip::asus::Configuration parsed;
        std::wstring issue;
        if (!aip::asus::ParseConfiguration(cfg.asus.settings, parsed, issue)) { if (valid) error = issue; valid = false; }
    }
    std::wstring prayerError;
    if (!ReadTextPresentation(read, L"TileText", cfg.presentation, prayerError)) { if (valid) error = prayerError; valid = false; }
    if (!aip::prayer::ReadConfiguration([&](const wchar_t* key, const wchar_t* fallback) {
        return read(L"PrayerTimes", key, fallback);
    }, cfg.prayer, prayerError)) { if (valid) error = prayerError; valid = false; }
    if (!valid) return false; // failed reload leaves the caller's last configuration intact
    error.clear(); result = std::move(cfg); return true;
}
inline void AppendBounded(std::wstring& destination, const std::wstring& source) {
    if (source.empty() || destination.size() >= MaxText) return;
    if (!destination.empty()) destination += L"\n";
    destination.append(source, 0, MaxText - destination.size());
    // Avoid splitting a UTF-16 pair on Windows; harmless for UTF-32 wchar_t.
    if (!destination.empty() && destination.back() >= 0xD800 && destination.back() <= 0xDBFF) destination.pop_back();
}
inline void Overlay(Text& destination, const Text& source) {
    AppendBounded(destination.primary, source.primary);
    AppendBounded(destination.secondary, source.secondary);
    AppendBounded(destination.badge, source.badge);
}
// Relative timer avoids wall-clock adjustments, multiplication overflow and
// bursts of catch-up rendering after resume. A stalled host advances once.
class Cycle {
    std::vector<std::size_t> enabled_;
    std::size_t position_ = 0;
    std::uint64_t last_ = 0;
    bool initialized_ = false, cycling_ = false;
    int seconds_ = 0;
public:
    std::size_t Select(const Configuration& cfg, std::uint64_t now) {
        std::vector<std::size_t> enabled;
        for (std::size_t i = 0; i < cfg.entries.size(); ++i) if (cfg.entries[i].enabled) enabled.push_back(i);
        if (!initialized_ || enabled != enabled_ || cycling_ != cfg.cycle || seconds_ != cfg.cycleSeconds || now < last_) {
            enabled_ = std::move(enabled); position_ = 0; last_ = now; initialized_ = true;
            cycling_ = cfg.cycle; seconds_ = cfg.cycleSeconds;
        } else if (cfg.cycle && enabled_.size() > 1 && now - last_ >= static_cast<std::uint64_t>(cfg.cycleSeconds) * 1000) {
            position_ = (position_ + 1) % enabled_.size(); last_ = now;
        }
        return enabled_.empty() ? static_cast<std::size_t>(-1) : enabled_[position_];
    }
};
inline bool NativeQueueEligible(const Configuration& cfg, bool nativeLiveTile) {
    const auto count = std::count_if(cfg.entries.begin(), cfg.entries.end(), [](const Entry& entry) { return entry.enabled; });
    if (!cfg.enabled || !cfg.cycle || cfg.cycleDriver == CycleDriver::DesktopStub || !nativeLiveTile || count < 2 || count > 5) return false;
    for (const auto& entry : cfg.entries) if (entry.enabled) {
        // Windows does not report which queued item is currently visible. Keep
        // actuator timing under the host when visibility controls its actions.
        if ((EntryUsesSource(entry, SourceId::DiscordRpc) && cfg.discord.send) ||
            (EntryUsesSource(entry, SourceId::CapsBlink) && cfg.caps.actionsEnabled) ||
            (EntryUsesSource(entry, SourceId::AsusBlink) && cfg.asus.hardwareEnabled)) return false;
    }
    return true;
}
inline std::wstring NativeQueueLayoutKey(const Configuration& cfg) {
    std::wstring key = std::to_wstring(static_cast<int>(cfg.textMode));
    for (std::size_t index = 0; index < cfg.entries.size(); ++index)
        if (cfg.entries[index].enabled) key += L":" + std::to_wstring(index + 1);
    return key;
}
inline std::wstring NativeQueueTag(std::size_t index) { return L"Content" + std::to_wstring(index + 1); }
inline std::wstring TimingWarning(const Configuration& cfg, bool nativeLiveTile) {
    const auto count = std::count_if(cfg.entries.begin(), cfg.entries.end(), [](const Entry& e) { return e.enabled; });
    if (!cfg.cycle || count < 2) return {};
    if (NativeQueueEligible(cfg, nativeLiveTile)) return L"Windows manages Live Tile rotation timing. The app cycle interval is used only if DesktopStub must handle rotation instead.";
    if (cfg.cycleDriver != CycleDriver::DesktopStub && nativeLiveTile)
        return L"Windows queues support at most five enabled contents and cannot follow which content is visible for hardware/presence actions. DesktopStub will use its own cycle timer for this layout.";
    if (!nativeLiveTile) return L"Cycling in registration mode can repeatedly render assets and register the package, causing CPU and disk spikes. Cached images do not eliminate registration cost.";
    if (cfg.cycleSeconds < 10) return L"Windows controls visible Live Tile timing. Cycles below 10 seconds may be skipped. 10 seconds is an advisory threshold, not a guaranteed Windows minimum.";
    return {};
}
inline std::wstring TimingChangeWarning(const Configuration& before, const Configuration& after, bool nativeLiveTile) {
    if (!after.enabled) return {};
    auto warning = TimingWarning(after, nativeLiveTile);
    if (warning.empty()) return {};
    if (!before.enabled || warning != TimingWarning(before, nativeLiveTile) || after.cycleSeconds < before.cycleSeconds)
        return warning;
    return {}; // Editing text/name does not require approving the same risk again.
}
} }
