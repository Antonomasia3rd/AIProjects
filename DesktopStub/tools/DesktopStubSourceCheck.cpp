#include <cctype>
#include <fstream>
#include <iostream>
#include <regex>
#include <stdexcept>
#include <string>
#include <algorithm>
#include <vector>

struct Check
{
    std::string name;
    std::string sourceName;
    std::string sourceText;
    std::string pattern;
    std::string failure;
    bool absent;
};

static int g_checkCount = 0;

static std::string ReadSource(const std::string& relativePath)
{
    std::ifstream in(relativePath, std::ios::binary);
    if (!in)
    {
        std::string portablePath = relativePath;
        for (char& ch : portablePath)
        {
            if (ch == '\\')
                ch = '/';
        }
        in.open(portablePath, std::ios::binary);
    }
    if (!in)
        throw std::runtime_error("DesktopStub source regression: missing source file '" + relativePath + "'");

    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    return text;
}

static std::string JoinSource(const std::vector<std::string>& relativePaths)
{
    std::string joined;
    for (const auto& path : relativePaths)
    {
        if (!joined.empty())
            joined.push_back('\n');
        joined += ReadSource(path);
    }
    return joined;
}

static std::string NormalizeSource(const std::string& text)
{
    std::string normalized;
    normalized.reserve(text.size());
    bool lastWasSpace = false;
    for (unsigned char ch : text)
    {
        if (std::isspace(ch))
        {
            if (!lastWasSpace)
            {
                normalized.push_back(' ');
                lastWasSpace = true;
            }
            continue;
        }

        normalized.push_back(static_cast<char>(ch));
        lastWasSpace = false;
    }
    return normalized;
}

static std::string CompilerCommandForSource(const std::string& script,const std::string& source)
{
    // Inspect the actual invocation, not a flag on another target, a comment,
    // or an unrelated fixture compiler. Both normal product targets need it.
    std::string result,logical;std::size_t position=0;unsigned matches=0;
    while(position<script.size()) {
        const auto end=script.find('\n',position);auto line=script.substr(position,end==std::string::npos?end:end-position);
        if(!line.empty()&&line.back()=='\r')line.pop_back();
        const auto last=line.find_last_not_of(" \t");const bool continued=last!=std::string::npos&&line[last]=='^';
        if(continued)line.erase(last);
        logical+=line;
        if(!continued) {
            auto command=NormalizeSource(logical);const auto first=command.find_first_not_of(' ');if(first!=std::string::npos)command.erase(0,first);
            if((command.compare(0,3,"cl ")==0||command.compare(0,7,"cl.exe ")==0)&&
                (command.find(" "+source+" ")!=std::string::npos||command.find(" \""+source+"\" ")!=std::string::npos)) {
                // /link switches the parser to linker arguments. A compiler
                // charset flag after it would not fix source decoding.
                const auto linker=command.find(" /link");
                result=linker==std::string::npos?command:command.substr(0,linker);++matches;
            }
            logical.clear();
        }else logical+=' ';
        if(end==std::string::npos)break;
        position=end+1;
    }
    return matches==1?result:std::string();
}

static std::string StripDotAllFlag(std::string pattern)
{
    const std::string flag = "(?s)";
    size_t pos = 0;
    while ((pos = pattern.find(flag, pos)) != std::string::npos)
        pattern.erase(pos, flag.size());
    return pattern;
}

static std::string SliceSource(
    const std::string& sourceText,
    const std::string& startMarker,
    const std::string& endMarker)
{
    size_t start = sourceText.find(startMarker);
    if (start == std::string::npos)
        throw std::runtime_error("SliceSource missing start marker: " + startMarker);
    size_t end = sourceText.find(endMarker, start + startMarker.size());
    if (end == std::string::npos)
        return sourceText.substr(start);
    return sourceText.substr(start, end - start);
}

static std::string TrimAsciiSpaces(std::string value)
{
    size_t first = 0;
    while (first < value.size() && value[first] == ' ')
        ++first;
    size_t last = value.size();
    while (last > first && value[last - 1] == ' ')
        --last;
    return value.substr(first, last - first);
}

static void PushNormalizedNeedle(std::vector<std::string>& needles, std::string& token)
{
    std::string normalized = TrimAsciiSpaces(NormalizeSource(token));
    if (!normalized.empty())
        needles.push_back(normalized);
    token.clear();
}

static std::vector<std::string> SplitTopLevelAlternatives(const std::string& pattern)
{
    std::vector<std::string> alternatives;
    std::string current;
    bool escaped = false;
    int parenDepth = 0;
    bool inBracket = false;
    for (size_t i = 0; i < pattern.size(); ++i)
    {
        char ch = pattern[i];
        if (escaped)
        {
            current.push_back('\\');
            current.push_back(ch);
            escaped = false;
            continue;
        }
        if (ch == '\\')
        {
            escaped = true;
            continue;
        }
        if (inBracket)
        {
            if (ch == ']')
                inBracket = false;
            current.push_back(ch);
            continue;
        }
        if (ch == '[')
        {
            inBracket = true;
            current.push_back(ch);
            continue;
        }
        if (ch == '(')
        {
            ++parenDepth;
            current.push_back(ch);
            continue;
        }
        if (ch == ')' && parenDepth > 0)
        {
            --parenDepth;
            current.push_back(ch);
            continue;
        }
        if (ch == '|' && i + 1 < pattern.size() && pattern[i + 1] == '|')
        {
            current.push_back('|');
            current.push_back('|');
            ++i;
            continue;
        }
        if (ch == '|' && parenDepth == 0)
        {
            alternatives.push_back(current);
            current.clear();
            continue;
        }
        current.push_back(ch);
    }
    if (escaped)
        current.push_back('\\');
    alternatives.push_back(current);
    return alternatives;
}

static std::vector<std::string> SplitRegexAlternatives(const std::string& pattern)
{
    std::vector<std::string> expanded;
    for (const std::string& topAlt : SplitTopLevelAlternatives(pattern))
    {
        // Find the first parenthesized group that actually contains an alternation '|'
        size_t openPos = std::string::npos;
        size_t closePos = std::string::npos;
        bool escaped = false;
        bool inBracket = false;
        for (size_t i = 0; i < topAlt.size(); ++i)
        {
            char ch = topAlt[i];
            if (escaped) { escaped = false; continue; }
            if (ch == '\\') { escaped = true; continue; }
            if (inBracket) { if (ch == ']') inBracket = false; continue; }
            if (ch == '[') { inBracket = true; continue; }
            if (ch == '(')
            {
                int innerDepth = 1;
                bool innerEsc = false;
                bool innerBr = false;
                bool hasPipe = false;
                size_t j = i + 1;
                for (; j < topAlt.size() && innerDepth > 0; ++j)
                {
                    char c2 = topAlt[j];
                    if (innerEsc) { innerEsc = false; continue; }
                    if (c2 == '\\') { innerEsc = true; continue; }
                    if (innerBr) { if (c2 == ']') innerBr = false; continue; }
                    if (c2 == '[') { innerBr = true; continue; }
                    if (c2 == '(') ++innerDepth;
                    else if (c2 == ')') --innerDepth;
                    else if (c2 == '|' && j + 1 < topAlt.size() && topAlt[j + 1] == '|') { ++j; }
                    else if (c2 == '|' && innerDepth == 1) hasPipe = true;
                }
                if (innerDepth == 0 && hasPipe)
                {
                    openPos = i;
                    closePos = j - 1;
                    break;
                }
            }
        }
        if (openPos != std::string::npos && closePos != std::string::npos)
        {
            std::string prefix = topAlt.substr(0, openPos);
            std::string inner = topAlt.substr(openPos + 1, closePos - openPos - 1);
            if (inner.size() >= 2 && inner[0] == '?' && inner[1] == ':')
                inner.erase(0, 2);
            std::string suffix = topAlt.substr(closePos + 1);
            for (const std::string& innerAlt : SplitRegexAlternatives(inner))
            {
                auto combined = SplitRegexAlternatives(prefix + innerAlt + suffix);
                expanded.insert(expanded.end(), combined.begin(), combined.end());
            }
        }
        else
        {
            expanded.push_back(topAlt);
        }
    }
    return expanded;
}

static std::vector<std::string> ExtractOrderedNeedlesFromRegexLikePattern(const std::string& pattern)
{
    std::vector<std::string> needles;
    std::string token;
    std::string cleaned = StripDotAllFlag(pattern);

    for (size_t i = 0; i < cleaned.size(); ++i)
    {
        char ch = cleaned[i];
        if (ch == '\\')
        {
            if (i + 1 >= cleaned.size())
            {
                token.push_back(ch);
                continue;
            }

            char escaped = cleaned[++i];
            if (escaped == 's' || escaped == 'S' || escaped == 'd' || escaped == 'D' ||
                escaped == 'w' || escaped == 'W' || escaped == 'b' || escaped == 'B')
            {
                PushNormalizedNeedle(needles, token);
                if (i + 1 < cleaned.size() &&
                    (cleaned[i + 1] == '*' || cleaned[i + 1] == '+' || cleaned[i + 1] == '?'))
                {
                    ++i;
                    if (i + 1 < cleaned.size() && cleaned[i + 1] == '?')
                        ++i;
                }
                continue;
            }
            if (escaped == 'n' || escaped == 'r' || escaped == 't')
            {
                PushNormalizedNeedle(needles, token);
                continue;
            }

            token.push_back(escaped);
            continue;
        }

        if ((ch == '.' && i + 1 < cleaned.size() && cleaned[i + 1] == '*') ||
            (ch == '.' && i + 1 < cleaned.size() && cleaned[i + 1] == '+'))
        {
            PushNormalizedNeedle(needles, token);
            ++i;
            if (i + 1 < cleaned.size() && cleaned[i + 1] == '?')
                ++i;
            continue;
        }

        if (ch == '[')
        {
            PushNormalizedNeedle(needles, token);
            while (i + 1 < cleaned.size() && cleaned[i + 1] != ']')
            {
                ++i;
                if (cleaned[i] == '\\' && i + 1 < cleaned.size())
                    ++i;
            }
            if (i + 1 < cleaned.size())
                ++i;
            if (i + 1 < cleaned.size() &&
                (cleaned[i + 1] == '*' || cleaned[i + 1] == '+' || cleaned[i + 1] == '?'))
            {
                ++i;
                if (i + 1 < cleaned.size() && cleaned[i + 1] == '?')
                    ++i;
            }
            continue;
        }

        if (ch == '^' || ch == '$')
            continue;

        token.push_back(ch);
    }

    PushNormalizedNeedle(needles, token);
    return needles;
}

static bool OrderedNeedlesMatch(const std::string& normalizedSource, const std::vector<std::string>& needles)
{
    size_t pos = 0;
    for (const auto& needle : needles)
    {
        size_t found = normalizedSource.find(needle, pos);
        if (found == std::string::npos)
            return false;
        pos = found + needle.size();
    }
    return !needles.empty();
}

static bool RegexLikePatternMatches(const std::string& normalizedSource, const std::string& pattern)
{
    for (const auto& alternative : SplitRegexAlternatives(pattern))
    {
        if (OrderedNeedlesMatch(normalizedSource, ExtractOrderedNeedlesFromRegexLikePattern(alternative)))
            return true;
    }
    return false;
}

static bool RegexMatches(const std::string& sourceText, const std::string& pattern)
{
    const std::string normalizedSource = NormalizeSource(sourceText);
    const std::string cleaned = StripDotAllFlag(pattern);
    const std::string negativeLookahead = "(?!.*";
    size_t lookahead = cleaned.find(negativeLookahead);
    if (lookahead != std::string::npos)
    {
        std::string positive = cleaned.substr(0, lookahead);
        size_t negativeStart = lookahead + negativeLookahead.size();
        size_t negativeEnd = cleaned.rfind(')');
        std::string negative = negativeEnd == std::string::npos || negativeEnd < negativeStart
            ? cleaned.substr(negativeStart)
            : cleaned.substr(negativeStart, negativeEnd - negativeStart);

        return RegexLikePatternMatches(normalizedSource, positive) &&
            !RegexLikePatternMatches(normalizedSource, negative);
    }

    return RegexLikePatternMatches(normalizedSource, cleaned);
}

static void AssertCheck(const Check& check)
{
    ++g_checkCount;
    bool matched = RegexMatches(check.sourceText, check.pattern);
    if (check.absent ? matched : !matched)
    {
        std::cerr << "DesktopStub source regression: " << check.failure
            << " [" << check.name << " in " << check.sourceName << "]\n";
        throw std::runtime_error("source regression");
    }

    std::cout << "ok - " << check.name << "\n";
}


static void ReportManualCheckFailure(
    const std::string& name,
    const std::string& sourceName,
    const std::string& failure,
    const std::string& detail)
{
    std::cerr << "DesktopStub source regression: " << failure
        << " [" << name << " in " << sourceName << "]";
    if (!detail.empty())
        std::cerr << " missing/forbidden: " << detail;
    std::cerr << "\n";
    throw std::runtime_error("source regression");
}

static void AssertContainsAll(
    const std::string& name,
    const std::string& sourceName,
    const std::string& sourceText,
    const std::vector<std::string>& needles,
    const std::string& failure)
{
    ++g_checkCount;
    for (const auto& needle : needles)
    {
        if (sourceText.find(needle) == std::string::npos)
            ReportManualCheckFailure(name, sourceName, failure, needle);
    }

    std::cout << "ok - " << name << "\n";
}

static void AssertNotContainsAny(
    const std::string& name,
    const std::string& sourceName,
    const std::string& sourceText,
    const std::vector<std::string>& needles,
    const std::string& failure)
{
    ++g_checkCount;
    for (const auto& needle : needles)
    {
        if (sourceText.find(needle) != std::string::npos)
            ReportManualCheckFailure(name, sourceName, failure, needle);
    }

    std::cout << "ok - " << name << "\n";
}

static std::string UiPropertyName(const std::string& key)
{
    if (key.rfind("OK", 0) == 0)
        return "ok" + key.substr(2);
    if (key.rfind("PS", 0) == 0)
        return "ps" + key.substr(2);

    std::string property = key;
    if (!property.empty())
        property[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(property[0])));
    return property;
}

static bool DefaultStringNeedsFormatValidation(const std::string& defaults, const std::string& key)
{
    std::string marker = "{L\"" + key + "\",";
    size_t start = defaults.find(marker);
    if (start == std::string::npos)
        return false;

    size_t valueStart = defaults.find("L\"", start + marker.size());
    if (valueStart == std::string::npos)
        return false;
    valueStart += 2;

    bool escaped = false;
    for (size_t i = valueStart; i < defaults.size(); ++i)
    {
        char ch = defaults[i];
        if (escaped)
        {
            escaped = false;
            continue;
        }
        if (ch == '\\')
        {
            escaped = true;
            continue;
        }
        if (ch == '"')
            return false;
        if (ch == '%' && i + 1 < defaults.size() &&
            std::isalnum(static_cast<unsigned char>(defaults[i + 1])))
            return true;
    }
    return false;
}

static bool UiStringUsesSubjectSubstitution(const std::string& key)
{
    // These strings use literal named tokens, never printf formatting.
    if(key=="NotificationRssNewItems"||key=="CalendarReminderMinutes")return true;
    if(key.compare(0,11,"TileOption_")==0)return true; // Menu captions are literal data, never format strings.
    return key == "NotificationSourceFailedMessage" || key == "NotificationSourceRecoveredMessage" ||
        key == "NotificationAccountSavedMessage" || key == "NotificationTileAddedMessage" ||
        key == "NotificationRegistrationPreparedMessage" || key == "NotificationLiveDeliveryChangedMessage";
}

static void AssertUiStringWired(const std::string& key, const std::string& defaults, const std::string& uiSources)
{
    std::string property = UiPropertyName(key);
    Check defaultCheck{
        "UI string default exists: " + key,
        "..\\dependencies\\DesktopStub\\ga_config_defaults.inc",
        defaults,
        key,
        "default string missing for " + key,
        false
    };
    AssertCheck(defaultCheck);

    std::string loadPattern = "(?:g_ui|staged)\\." + property;
    // On-demand menu/provider strings use the same configurable INI reader
    // without retaining a duplicate field in the legacy g_ui structure.
    loadPattern += "|IniReadS\\(L\"Strings\",\\s*L\"" + key + "\"";
    loadPattern += "|(?:TileInstanceUi|SecondaryTileUiString)\\(L\"" + key + "\"";
    if(key.compare(0,11,"TileOption_")==0)
        loadPattern += "|TileInstanceUi\\(\\(L\"TileOption_\".*std::wstring\\(key\\).*L\""+key.substr(11)+"\"";
    if(key.compare(0,14,"GoogleCalendar")==0||key.compare(0,5,"Gmail")==0||key.compare(0,4,"Kuro")==0||key.compare(0,14,"SettingsWindow")==0)
        loadPattern += "|Text\\(L\"" + key + "\""; // Scoped setup/settings readers are guarded separately below.
    if (UiStringUsesSubjectSubstitution(key))
        loadPattern += "|NotificationSubjectText.*L\"" + key + "\"";
    if (key == "NotificationSourceFailed" || key == "NotificationSourceRecovered" ||
        key == "PinTilesProgressTitle" || key == "UnpinTilesProgressTitle")
        loadPattern += "|L\"" + key + "\""; // Conditional key; its reader is checked below.
    if (key.compare(0, 6, "Prayer") == 0) {
        // Prayer settings are read on demand through explicit shared readers,
        // rather than duplicating every value in the legacy g_ui structure.
        loadPattern += "|(?:PrayerUiString|SecondaryTileUiString)\\(L\"" + key + "\"";
        loadPattern += "|add\\([0-9]+,\\s*L\"" + key + "\"";
        loadPattern += "|IniReadS\\(L\"Strings\",\\s*L\"" + key + "\"";
        if (key.compare(0, 11, "PrayerLabel") == 0)
            loadPattern += R"rx(|IniReadS\(L"Strings", \(L"PrayerLabel" \+ std::wstring\(aip::prayer::PrayerName\(row.id\)\)\))rx";
    }
    Check loadCheck{
        "UI string is loaded: " + key,
        "UI/string sources",
        uiSources,
        loadPattern,
        "UI field load missing for " + key,
        false
    };
    AssertCheck(loadCheck);

    if (DefaultStringNeedsFormatValidation(defaults, key) && !UiStringUsesSubjectSubstitution(key))
    {
        Check formatCheck{
            "UI format is validated: " + key,
            "UI/string sources",
            uiSources,
            "RequireFormat\\((?:g_ui|ui)\\." + property,
            "format validation missing for " + key,
            false
        };
        AssertCheck(formatCheck);
    }
}

static std::vector<std::string> ExtractUiStringDefaultKeys(const std::string& defaults)
{
    std::string slice = SliceSource(
        defaults,
        "static const StringDefault g_stringDefaults[]",
        "};");
    if (slice.empty())
        throw std::runtime_error("DesktopStub source regression: g_stringDefaults block not found");

    std::vector<std::string> keys;
    std::regex re(R"rx(\{L"([^"]+)",\s*L")rx");
    for (std::sregex_iterator it(slice.begin(), slice.end(), re), end; it != end; ++it)
        keys.push_back((*it)[1].str());

    std::sort(keys.begin(), keys.end());
    keys.erase(std::unique(keys.begin(), keys.end()), keys.end());
    if (keys.empty())
        throw std::runtime_error("DesktopStub source regression: no UI string defaults found");
    return keys;
}

int main(int argc, char** argv)
{
    bool listChecks = false;
    for (int i = 1; i < argc; ++i)
    {
        std::string arg = argv[i];
        if (arg == "--list" || arg == "/list" || arg == "-l")
            listChecks = true;
        else
        {
            std::cerr << "usage: DesktopStubSourceCheck.exe [--list]\n";
            return 2;
        }
    }

    try
    {
        const std::string generation = ReadSource("..\\dependencies\\DesktopStub\\ga_generation.inc");
        const std::string app = ReadSource("..\\dependencies\\DesktopStub\\ga_app.inc");
        const std::string offline = ReadSource("..\\dependencies\\DesktopStub\\ga_render_only.inc");
        const std::string core = ReadSource("..\\dependencies\\DesktopStub\\ga_core.inc");
        const std::string contentEngine = ReadSource("..\\dependencies\\content_engine.h");
        const std::string contentRuntime = ReadSource("..\\dependencies\\DesktopStub\\ga_content_runtime.inc");
        const std::string notifications = ReadSource("..\\dependencies\\DesktopStub\\ga_notifications.inc");
        const std::string notificationPolicy = ReadSource("..\\dependencies\\notification_policy.h");
        const std::string confirmationPolicy = ReadSource("..\\dependencies\\notification_confirmation.h");
        const std::string confirmationAdapter = ReadSource("..\\dependencies\\DesktopStub\\ga_notification_confirmation.inc");
        const std::string sourceNotificationState = ReadSource("..\\dependencies\\source_notification_state.h");
        const std::string tileInstanceRuntime = ReadSource("..\\dependencies\\DesktopStub\\ga_tile_instance_runtime.inc");
        const std::string uiWording = ReadSource("..\\dependencies\\DesktopStub\\ga_ui_wording.inc");
        const std::string settingsWindow = ReadSource("..\\dependencies\\DesktopStub\\ga_settings_window.inc");
        const std::string textInputDialog = ReadSource("..\\dependencies\\DesktopStub\\ga_text_input_dialog.inc");
        const std::string tileStatus = ReadSource("..\\dependencies\\DesktopStub\\ga_tile_status.inc");
        const std::string googleCalendarModel = ReadSource("..\\dependencies\\content_sources\\google_calendar_model.h");
        const std::string googleCalendarSetup = ReadSource("..\\dependencies\\DesktopStub\\ga_google_calendar_setup.inc");
        const std::string discordProfileHost = ReadSource("..\\dependencies\\DesktopStub\\ga_discord_profile.inc");
        const std::string contentHardware = ReadSource("..\\dependencies\\DesktopStub\\ga_content_hardware.inc");
        const std::string contentHardwareUnavailable = ReadSource("..\\dependencies\\DesktopStub\\ga_content_hardware_unavailable.inc");
        const std::string contentRuntimeNoHardware = ReadSource("tools\\ContentRuntimeNoHardwareTests.cpp");
        const std::string contentRuntimeTests = ReadSource("tools\\ContentRuntimeTests.cpp");
        const std::string contentRuntimeTestScript = ReadSource("..\\tools\\TestContentRuntime.cmd");
        const std::string desktopStub = ReadSource("DesktopStub.cpp");
        const std::string buildScript = ReadSource("BuildDesktopStub.cmd");
        const std::string readme = ReadSource("README.md");
        const std::string developerDoc = ReadSource("DEVELOPER.md");
        const std::string tileInstanceGuide = ReadSource("..\\docs\\tile-instances-2026-10-20.md");
        const std::string tileInstances = ReadSource("..\\dependencies\\tile_instances.h");
        const std::string tilePolicyScope = ReadSource("..\\dependencies\\tile_policy_scope.h");
        const std::string tileRegistration = ReadSource("..\\dependencies\\DesktopStub\\ga_tile_registration.inc");
        const std::string tileRegistrationModel = ReadSource("..\\dependencies\\tile_registration.h");
        const std::string tileInstanceTray = ReadSource("..\\dependencies\\DesktopStub\\ga_tile_instance_tray.inc");
        const std::string tileInstanceTrayTests = ReadSource("tools\\TileInstanceTrayHostTests.inc");
        const std::string tileTextSpec = ReadSource("..\\dependencies\\DesktopStub\\tile_text_layout_spec.inc");
        const std::string image = ReadSource("..\\dependencies\\DesktopStub\\ga_image.inc") + "\n" + ReadSource("..\\dependencies\\DesktopStub\\tile_text_render.inc");
        const std::string desktopIcon = ReadSource("..\\dependencies\\DesktopStub\\ga_desktop_icon_png.inc");
        const std::string registration = ReadSource("..\\dependencies\\DesktopStub\\ga_registration.inc");
        const std::string liveTile = ReadSource("..\\dependencies\\DesktopStub\\ga_live_tile.inc");
        const std::string liveTileTemplates = ReadSource("..\\dependencies\\DesktopStub\\ga_live_tile_templates.inc");
        const std::string liveTileSources = liveTile + "\n" + liveTileTemplates;
        const std::string rssFeed = ReadSource("..\\dependencies\\DesktopStub\\ga_rss_feed.inc");
        const std::string manifest = ReadSource("..\\dependencies\\DesktopStub\\ga_manifest.inc");
        const std::string version = JoinSource({
            "..\\dependencies\\DesktopStub\\ga_version.inc",
            "..\\dependencies\\DesktopStub\\core\\ga_version.h",
            "..\\dependencies\\DesktopStub\\core\\ga_version.cpp"
        });
        const std::string versionResource = ReadSource("..\\dependencies\\DesktopStub\\DesktopStubVersionResource.rc.inc");
        const std::string desktopStubResource = ReadSource("DesktopStub.rc");
        const std::string brokerResource = ReadSource("LiveTileBroker.rc");
        const std::string trayWrapper = ReadSource("..\\dependencies\\DesktopStub\\ga_tray.inc");
        const std::string trayDispatch = ReadSource("..\\dependencies\\DesktopStub\\ga_tray_dispatch.inc");
        const std::string tray = JoinSource({
            "..\\dependencies\\DesktopStub\\ga_tray.inc",
            "..\\dependencies\\DesktopStub\\ga_tray_helpers.inc",
            "..\\dependencies\\DesktopStub\\ga_content_tray.inc",
            "..\\dependencies\\DesktopStub\\ga_tray_menu.inc",
            "..\\dependencies\\DesktopStub\\ga_tray_dispatch.inc"
        });
        const std::string runtime = ReadSource("..\\dependencies\\DesktopStub\\ga_runtime_helpers.inc");
        const std::string commandLine = ReadSource("..\\dependencies\\DesktopStub\\ga_command_line.inc");
        const std::string defaults = ReadSource("..\\dependencies\\DesktopStub\\ga_config_defaults.inc");
        const std::string startupShortcut = ReadSource("..\\dependencies\\startup_shortcut.inc");
        const std::string wallpaper = ReadSource("..\\dependencies\\DesktopStub\\ga_wallpaper.inc");
        const std::string loggingCore = ReadSource("..\\dependencies\\DesktopStub\\ga_logging_core.inc");
        const std::string brokerApp = ReadSource("..\\dependencies\\DesktopStub\\ga_livetile_broker_app.inc");
        const std::string backgroundTask = ReadSource("..\\dependencies\\DesktopStub\\ga_livetile_background_task_dll.inc");
        const std::string gitAttributes = ReadSource("..\\.gitattributes");
        const std::string exportSourceOnly = ReadSource("..\\tools\\ExportSourceOnly.cmd");
        const std::string repoTools = ReadSource("..\\.github\\tools\\RepoTools.cs");
        const std::string buildWorkflow = ReadSource("..\\.github\\workflows\\build-windows.yml");
        const std::string liveTileUpdateBare = SliceSource(
            liveTile,
            "static bool Appx_Update_LiveTileXmlBare",
            "static bool Appx_Clear_LiveTileBare");
        const std::string uiSources = JoinSource({
            "..\\dependencies\\DesktopStub\\ga_app.inc",
            "..\\dependencies\\DesktopStub\\ga_gallery_image_activation.inc",
            "..\\dependencies\\DesktopStub\\ga_desktop_host_setup.inc",
            "..\\dependencies\\DesktopStub\\ga_source_alert_runtime.inc",
            "..\\dependencies\\DesktopStub\\ga_calendar_reminders.inc",
            "..\\dependencies\\DesktopStub\\ga_tile_delivery_warning.inc",
            "..\\dependencies\\DesktopStub\\ga_clock_calendar.inc",
            "..\\dependencies\\DesktopStub\\ga_tile_status.inc",
            "..\\dependencies\\DesktopStub\\ga_ui_logging.inc",
            "..\\dependencies\\DesktopStub\\ga_ui_state.inc",
            "..\\dependencies\\DesktopStub\\ga_logging_core.inc",
            "..\\dependencies\\DesktopStub\\ga_manifest.inc",
            "..\\dependencies\\DesktopStub\\ga_ui_strings.inc",
            "..\\dependencies\\DesktopStub\\ga_notifications.inc",
            "..\\dependencies\\DesktopStub\\ga_notification_confirmation.inc",
            "..\\dependencies\\DesktopStub\\ga_ui_wording.inc",
            "..\\dependencies\\DesktopStub\\ga_settings_window.inc",
            "..\\dependencies\\DesktopStub\\ga_properties_options.inc",
            "..\\dependencies\\DesktopStub\\ga_text_input_dialog.inc",
            "..\\dependencies\\DesktopStub\\ga_tray_menu.inc",
            "..\\dependencies\\DesktopStub\\ga_tray_dispatch.inc",
            "..\\dependencies\\DesktopStub\\ga_gallery_tray.inc",
            "..\\dependencies\\DesktopStub\\ga_secondary_tile_api.inc",
            "..\\dependencies\\DesktopStub\\ga_tile_instance_runtime.inc",
            "..\\dependencies\\DesktopStub\\ga_tile_instance_tray.inc",
            "..\\dependencies\\DesktopStub\\ga_tile_registration.inc",
            "..\\dependencies\\DesktopStub\\ga_notes_signin.inc",
            "..\\dependencies\\DesktopStub\\ga_kuro_signin.inc",
            "..\\dependencies\\DesktopStub\\ga_google_calendar_setup.inc",
            "..\\dependencies\\DesktopStub\\ga_gmail_setup.inc",
            "..\\dependencies\\DesktopStub\\ga_profile_manager.inc",
            "..\\dependencies\\DesktopStub\\ga_prayer_settings_tray.inc",
            "..\\dependencies\\DesktopStub\\ga_secondary_tile_tray.inc",
            "..\\dependencies\\DesktopStub\\ga_content_runtime.inc",
            "..\\dependencies\\DesktopStub\\ga_runtime_helpers.inc"
        });

        std::vector<Check> checks;
        checks.push_back({"Both DesktopStub PowerShell registration paths use the shared literal builder", "registration orchestration", generation,
            R"rx(RegisterAppxManifest.*BuildAppxRegistrationScript.*PowerShellSingleQuotedString.*BuildAppxRegistrationScript.*PowerShellSingleQuotedString)rx",
            "primary and fallback registration scripts must preserve literal manifest paths through the shared builder", false});
        checks.push_back({"Live Tile helper registration uses shared literal paths", "live tile helper registration", liveTile,
            R"rx(BuildAppxRegistrationScript.*PowerShellSingleQuotedString.*Remove-AppxPackage -Package.*PowerShellSingleQuotedString.*BuildAppxRegistrationScript.*PowerShellSingleQuotedString)rx",
            "legacy helper registration and retry paths must quote manifest and package names through the shared builder", false});
        checks.push_back({"Live Tile helper registration has no interpolated Add-AppxPackage path", "live tile helper registration", liveTile,
            R"rx(Add-AppxPackage -Register \\")rx",
            "literal command fragments must not interpolate paths through PowerShell double quotes", true});
        const std::string packagedStartup = ReadSource("..\\dependencies\\DesktopStub\\ga_packaged_startup.inc");
        const std::string sharedPackagedStartup = ReadSource("..\\dependencies\\packaged_startup.inc");
        checks.push_back({"Packaged startup uses queued worker and cached UI status", "packaged startup adapter", packagedStartup,
            R"rx(struct DesktopStubPackagedStartupWorker.*std::condition_variable.*SetPackagedStartupTaskEnabled.*QueryPackagedStartupTask.*DesktopStubPackagedStartupStatusText)rx",
            "tray operations must queue Windows API work and read cached status", false});
        checks.push_back({"Packaged startup protects custom profile scope", "packaged startup adapter", packagedStartup,
            R"rx(DesktopStubDefaultStartupProfile.*Windows startup tasks launch the default INI only.*Custom profiles may inspect package-wide state, but never change it)rx",
            "custom INI profiles must not change package-wide startup state", false});
        checks.push_back({"Packaged startup async waits have deadlines", "shared packaged startup", sharedPackagedStartup,
            R"rx(AwaitWinrtOperation.*wait_for\(timeout\).*operation.Cancel\(\).*ERROR_TIMEOUT.*operation.GetResults\(\).*AwaitPackagedStartupOperation.*milliseconds\(5000\).*AwaitWinrtOperation)rx",
            "shared StartupTask waits must use a bounded deadline", false});
        checks.push_back({"Packaged startup avoids unbounded async get", "shared packaged startup", sharedPackagedStartup,
            R"rx(\.get\(\))rx", "StartupTask APIs must not use unbounded get()", true});
        checks.push_back({"Experimental background task WinRT requests have deadlines", "..\\dependencies\\DesktopStub\\ga_live_tile.inc", liveTile,
            R"rx(TriggerPackagedLiveTileBackgroundTask.*backgroundTaskTimeout.*milliseconds\(5000\).*AwaitWinrtOperation.*RequestAccessAsync.*backgroundTaskTimeout.*AwaitWinrtOperation.*trigger\.RequestAsync.*backgroundTaskTimeout)rx",
            "experimental background-task access and activation requests must cancel after a finite shared WinRT deadline", false});
        checks.push_back({"Experimental background task has no unbounded WinRT get", "..\\dependencies\\DesktopStub\\ga_live_tile.inc", liveTile,
            R"rx(RequestAccessAsync\(\)\.get\(\)|trigger\.RequestAsync\(\)\.get\(\))rx",
            "experimental background-task requests must not block indefinitely on WinRT get()", true});
        checks.push_back({"Windows10 manifest declares initially disabled packaged startup via shared builder", "manifest generation", manifest,
            R"rx(if \(target == ManifestCompatibilityTarget::Windows10\).*DesktopStartupNamespace.*BuildDesktopStartupExtension\(L"DesktopStubStartup".*if \(target == ManifestCompatibilityTarget::Windows81\))rx",
            "only the Windows10 branch may emit the shared desktop startup extension", false});

        checks.push_back({"DesktopStub imports standard min/max before the SDK 19041 GDI+ headers", "DesktopStub.cpp", desktopStub, R"rx(#include <windows\.h>\s*#include <algorithm>\s*namespace Gdiplus\s*\{\s*using std::max;\s*using std::min;\s*\}\s*#include <gdiplus\.h>)rx", "NOMINMAX removes the Windows macros, so SDK 19041 GDI+ must see std::min and std::max in its namespace before gdiplus.h is parsed", false});
        checks.push_back({"Build script ignores legacy target arguments", "BuildDesktopStub.cmd", buildScript, R"rx(Build policy:.*ignores every argument.*%DESKTOPSTUB_BROKER_EXE_NAME%.*if not "%~1"=="".*One or more arguments were supplied and ignored)rx", "BuildDesktopStub.cmd must accept but ignore old target arguments so every invocation builds the same outputs", false});
        checks.push_back({"Build script always builds host and broker", "BuildDesktopStub.cmd", buildScript, R"rx(echo Building packaged Live Tile broker\.\.\..*LiveTileBroker\.cpp.*echo Building main DesktopStub host\.\.\..*DesktopStub\.cpp)rx", "BuildDesktopStub.cmd must always build both DesktopStub.exe and DesktopStubLiveTileBroker.exe", false});
        checks.push_back({"Normal host compiler decodes source as UTF-8", "BuildDesktopStub.cmd host compiler", CompilerCommandForSource(buildScript,"DesktopStub.cpp"),
            R"rx(/utf-8 /std:c++17.*DesktopStub.cpp)rx",
            "the normal DesktopStub.cpp compiler invocation must specify /utf-8 before /link so Unicode UI literals match the fixtures", false});
        checks.push_back({"Normal broker compiler decodes source as UTF-8", "BuildDesktopStub.cmd broker compiler", CompilerCommandForSource(buildScript,"LiveTileBroker.cpp"),
            R"rx(/utf-8 /std:c++17.*LiveTileBroker.cpp)rx",
            "the normal LiveTileBroker.cpp compiler invocation must specify /utf-8 before /link independently of the host and fixture flags", false});
        checks.push_back({"Local tag refresh is explicit and non-destructive", "BuildDesktopStub.cmd", buildScript, R"rx(DESKTOPSTUB_REFRESH_TAGS.*call :RefreshDesktopStubTags.*:RefreshDesktopStubTags.*git remote get-url origin.*git fetch --quiet --tags origin.*continuing with local tags.*:ResolveDesktopStubVersion)rx", "normal local builds must stay offline and must not force-update or prune local tags; explicit refresh remains available", false});
        checks.push_back({"Local tag refresh never force-updates or prunes tags", "BuildDesktopStub.cmd", buildScript, R"rx(git fetch[^\r\n]*(--force|--prune-tags)|DESKTOPSTUB_SKIP_TAG_REFRESH)rx", "tag refresh must be opt-in and non-destructive", true});
        checks.push_back({"Build script derives DesktopStub version from configurable CI release tags", "BuildDesktopStub.cmd", buildScript, R"rx(ResolveDesktopStubVersion.*DESKTOPSTUB_VERSION.*DESKTOPSTUB_RELEASE_TAG_PREFIX.*git tag --points-at HEAD --list "%DESKTOPSTUB_RELEASE_TAG_PREFIX%\*".*git tag --list "%DESKTOPSTUB_RELEASE_TAG_PREFIX%\*".*%DESKTOPSTUB_RELEASE_TAG_PREFIX%%NEXT_DESKTOPSTUB_TAG_NUMBER%)rx", "BuildDesktopStub.cmd must derive the default DesktopStub version from a configurable vN release tag family while allowing explicit overrides", false});
        checks.push_back({"Build script embeds DesktopStub version resources", "BuildDesktopStub.cmd", buildScript, R"rx(RC_INCLUDE_DEFINES.*LiveTileBroker\.rc.*LiveTileBroker\.cpp.*RC_INCLUDE_DEFINES.*DesktopStub\.rc.*DesktopStub\.cpp)rx", "DesktopStub executables must compile version resources while allowing output filenames to be parameterized", false});
        checks.push_back({"CI build checkout fetches release tags for DesktopStub versioning", "..\\.github\\workflows\\build-windows.yml", buildWorkflow, R"rx(build-windows:.*Check out repository.*actions/checkout@.*fetch-depth:\s*0)rx", "the CI build job must fetch tags so DesktopStub can embed the same DesktopStub-vN version that release publishing will use", false});
        checks.push_back({"DesktopStub version constants are shared by runtime and manifest", "version/runtime sources", desktopStub + "\n" + version + "\n" + manifest, R"rx(core/ga_version\.h.*DesktopStubPackageVersion.*DESKTOPSTUB_VERSION_TEXT_W.*DesktopStubVersionDisplayText.*EffectiveManifestPackageVersion.*DesktopStubPackageVersion)rx", "runtime diagnostics and generated AppxManifest.xml must use the same build version constants", false});
        checks.push_back({"Build script archives and links DesktopStubCore.lib", "BuildDesktopStub.cmd", buildScript, R"rx(core\\ga_version\.cpp.*core\\tile_text_layout_core\.cpp.*lib /nologo /OUT:"%OBJECT_DIR%\\DesktopStubCore\.lib".*DesktopStub\.cpp.*"%OBJECT_DIR%\\DesktopStubCore\.lib")rx", "BuildDesktopStub.cmd must compile stateless core sources into DesktopStubCore.lib and link it into DesktopStub.exe", false});
        checks.push_back({"Build script links kernel32.lib before windowsapp.lib for Windows 10 1703 compatibility", "BuildDesktopStub.cmd", buildScript, R"rx(LiveTileBroker\.cpp[^\r\n]*/link[^\r\n]*kernel32\.lib[^\r\n]*windowsapp\.lib.*DesktopStub\.cpp[^\r\n]*/link[^\r\n]*kernel32\.lib[^\r\n]*windowsapp\.lib)rx", "BuildDesktopStub.cmd must link kernel32.lib before windowsapp.lib so Win32 console/kernel imports resolve to kernel32.dll instead of post-1703 API sets such as api-ms-win-core-console-l3-2-0.dll", false});
        checks.push_back({"Win32 version resources carry the DesktopStub build version", "resource scripts", versionResource + "\n" + desktopStubResource + "\n" + brokerResource, R"rx(VERSIONINFO.*FILEVERSION DESKTOPSTUB_VERSION_COMMA.*PRODUCTVERSION DESKTOPSTUB_VERSION_COMMA.*FileVersion.*DESKTOPSTUB_VERSION_TEXT.*ProductVersion.*DESKTOPSTUB_VERSION_TEXT.*DesktopStub\.exe.*DesktopStubLiveTileBroker\.exe)rx", "DesktopStub.exe and DesktopStubLiveTileBroker.exe must have FileVersion/ProductVersion resources", false});
        checks.push_back({"Existing manifests are updated to the current package version", "..\\dependencies\\DesktopStub\\ga_manifest.inc", manifest, R"rx(ReplaceXmlAttributeInFirstTagByLocalName.*expectedPackageVersion = EffectiveManifestPackageVersion\(\).*packageVersionMismatch.*ExtractXmlAttributeFromTag\(xml,\s*L"<Identity ",\s*L"Version".*ReplaceXmlAttributeInFirstTagByLocalName\(updatedXml,\s*L"Identity",\s*L"Version",\s*expectedPackageVersion\).*appxManifestVersionUpdated)rx", "normal startup must keep AppxManifest.xml Identity Version aligned with the DesktopStub build version without resetting custom identity names", false});
        checks.push_back({"DesktopStub version is visible in CLI", "..\\dependencies\\DesktopStub\\ga_command_line.inc", commandLine, R"rx(--version.*CommandLineVersionText.*DesktopStubVersionDisplayText.*CommandLineShouldShowVersion)rx", "DesktopStub --version must report the release tag and package version", false});
        checks.push_back({"DesktopStub version is visible in the baseline tray header", "..\\dependencies\\DesktopStub\\ga_tray_menu.inc", tray, R"rx(versionLine.*DesktopStubVersionDisplayText.*AppendBaselineTrayMenuHeader.*versionLine)rx", "DesktopStub tray root must pass its release version through the shared baseline header", false});
        checks.push_back({"DesktopStub version is visible in startup logs", "DesktopStub startup sources", app + "\n" + defaults, R"rx(desktopStubVersionSummary.*DesktopStubVersionDisplayText.*DesktopStubVersionSummary)rx", "DesktopStub startup diagnostics must report the release tag and package version", false});
        checks.push_back({"DesktopStub uses shared command-line primitives", "..\\dependencies\\DesktopStub\\ga_command_line.inc", commandLine, R"rx(using CommandLineIniSetting = aip::IniSetting.*aip::IsOptionOrInlineValue.*aip::TakeCommandLineValue.*aip::ParseBoolValue.*aip::ParseIniSetSpec)rx", "DesktopStub must retain its product-specific option semantics while consuming the shared command-line primitives", false});
        checks.push_back({"DesktopStub uses shared INI parsing primitives", "DesktopStub INI sources", desktopStub + "\n" + core, R"rx(dependencies\\desktop_app_baseline\.h.*aip::ReadWholeFileBytes.*aip::DecodeTextBytes.*aip::ParseIniDocument.*aip::WriteIniValueToText)rx", "DesktopStub must retain its cache and synchronization while consuming the shared baseline INI implementation", false});
        checks.push_back({"DesktopStub mutations bypass the timestamp cache", "..\\dependencies\\DesktopStub\\ga_core.inc", core, R"rx(static bool ReadIniFileForMutation\(std::wstring& text\)\s*\{\s*if \(!aip::IniConfigStore\(g_iniPath\)\.ReadFreshText\(text\)\).*\}\s*static bool ReadIniValueCached)rx", "INI mutations must reread disk after taking the mutation lock so preserved or coalesced timestamps cannot overwrite external edits", false});
        checks.push_back({"DesktopStub mutation reads do not reuse cached text", "..\\dependencies\\DesktopStub\\ga_core.inc", SliceSource(core, "static bool ReadIniFileForMutation(", "static bool ReadIniValueCached"), R"rx(ReadIniFileAuto)rx", "the mutation path must never trust the read cache", true});
        checks.push_back({"DesktopStub consumes shared application subsystems", "DesktopStub baseline sources", desktopStub + "\n" + app + "\n" + commandLine + "\n" + tray, R"rx(dependencies\\desktop_app_baseline\.h.*aip::BuildPathScopedInstanceIdentity.*aip::SendInstanceWindowRequest.*aip::RegisterTaskbarCreatedMessage.*aip::FormatTextTemplate.*aip::TraySectionLayout)rx", "DesktopStub must be a consumer of the reusable baseline rather than the source of private implementations", false});
        checks.push_back({"Advanced Discord host fragment precedes tray and offline consumers", "DesktopStub.cpp", desktopStub,
            R"rx(ga_content_runtime\.inc.*ga_discord_profile\.inc.*ga_tray\.inc.*ga_render_only\.inc)rx", "advanced profile transactions must be defined before UI/offline consumers", false});
        checks.push_back({"Advanced Discord transactions preserve raw snapshots and rollback both files", "ga_discord_profile.inc", discordProfileHost,
            R"rx(IniWriteMutexGuard first.*IniWriteMutexGuard second.*RestoreDiscordRawFile\(profilePath, profile\).*RestoreDiscordRawFile\(hostPath, host\))rx", "a failed second save must restore both raw configuration snapshots under the coordinated locks", false});
        checks.push_back({"Advanced Discord editor has no eager provider or external integration calls", "ga_discord_profile.inc", discordProfileHost,
            R"rx(Service::Start|g_contentDiscord\.(Refresh|Start)|SetStartup|Reconcile.*Startup|ProtectSecretForCurrentUser|UnprotectSecretForCurrentUser|Add-AppxPackage)rx", "passive file editing must not start providers, migrate credentials or enter Startup/package integration", true});
        checks.push_back({"DesktopStub acknowledges handled instance requests", "..\\dependencies\\DesktopStub\\ga_app.inc", app, R"rx(HandleSingleInstanceRequest\(w\);\s*return aip::INSTANCE_REQUEST_HANDLED;)rx", "single-instance senders must not report success when the target window did not recognize the request", false});
        checks.push_back({"DesktopStub derives sidecar paths through shared helper", "..\\dependencies\\DesktopStub\\ga_app.inc", app, R"rx(aip::TryBuildSidecarPathsFromExecutable)rx", "DesktopStub startup path derivation must use the shared sidecar path helper", false});
        checks.push_back({"DesktopStub preserves executable-side default log paths", "..\\dependencies\\DesktopStub\\ga_manifest.inc", manifest, R"rx(DefaultLogPath\(\).*BuildExecutableSidecarLogPath\(g_exePath,\s*L"DesktopStub"\))rx", "DesktopStub empty LogPath defaults should remain beside the executable even when --ini points elsewhere", false});
        checks.push_back({"DesktopStub single-instance identity uses shared path-scoped helper", "..\\dependencies\\DesktopStub\\ga_app.inc", app, R"rx(aip::BuildPathScopedInstanceIdentity\()rx", "DesktopStub single-instance naming must use the shared path-scoped identity helper", false});
        checks.push_back({"DesktopStub log appends use shared UTF-8 append primitive", "..\\dependencies\\DesktopStub\\ga_core.inc", core, R"rx(aip::AppendUtf8TextToFile\(path, text, true, lockWaitMs\))rx", "DesktopStub log append compatibility must be provided by the shared logging helper", false});
        checks.push_back({"DesktopStub tray log buffer uses shared recent-log model", "DesktopStub logging sources", ReadSource("..\\dependencies\\DesktopStub\\ga_ui_state.inc") + "\n" + loggingCore, R"rx(aip::RecentLogBuffer\s+g_logBuf.*g_logBuf\.SetMaxLines.*g_logBuf\.Push.*g_logBuf\.Snapshot\(\))rx", "DesktopStub should use the shared recent-log buffer while keeping product-specific logging text and console behavior", false});
        checks.push_back({"DesktopStub tray wrapper splits helpers, content, menu, and dispatch", "..\\dependencies\\DesktopStub\\ga_tray.inc", trayWrapper, R"rx(#include "ga_tray_helpers\.inc"\s*#include "ga_content_tray\.inc"\s*#include "ga_tray_menu\.inc"\s*#include "ga_tray_dispatch\.inc")rx", "DesktopStub tray should compose the content menu with the shared helpers and host dispatch", false});
        checks.push_back({"Live Tile preset catalog is split from transport code", "..\\dependencies\\DesktopStub\\ga_live_tile.inc", liveTile, R"rx(#include "ga_live_tile_templates\.inc")rx", "preset catalog selection should remain isolated from package activation and update transport code", false});
        checks.push_back({"DesktopStub uses shared tray menu primitives", "DesktopStub tray sources", tray, R"rx(aip::AppendTrayMenuItem.*aip::BeginTrayNestedMenu.*aip::EndTrayNestedMenu.*aip::AppendBaselineTrayMenuHeader)rx", "DesktopStub must consume the shared root header, item, and submenu helpers while retaining its product-specific sections", false});
        checks.push_back({"DesktopStub tray presentation is separated from command dispatch", "..\\dependencies\\DesktopStub\\ga_tray.inc", tray, R"rx(static void DispatchTrayCommand\(HWND h, UINT cmd\);.*void Menu\(HWND h\).*DispatchTrayCommand\(h, cmd\);\s*\}\s*static void DispatchTrayCommand\(HWND h, UINT cmd\)\s*\{.*ID_MANIFEST_EDIT_IDENTITY_NAME.*ID_MANIFEST_EDIT_LIVE_TILE_BACKGROUND_TASK_NAME.*CurrentManifestDisplayInfo\(\).*switch\(cmd\))rx", "DesktopStub Menu must build and display the tray while a dedicated dispatcher owns command behavior and its own manifest state", false});
        checks.push_back({"DesktopStub smoke verifies binary, manifest, and concurrent INI behavior", "..\\.github\\tools\\RepoTools.cs", repoTools, R"rx(VerifyBinaryVersion\(sourceExe,\s*"DesktopStub"\).*DesktopStubLiveTileBroker\.exe.*helper version does not match.*--version.*VerifyDesktopStubConcurrentIniWrites\(exe,\s*concurrentIni\).*VerifyManifestVersion\(manifestAfterSmoke,\s*desktopStubVersion,\s*"DesktopStub"\))rx", "DesktopStub smoke tests must verify Win32 file/product versions, broker version parity, --version, concurrent INI writes, and AppxManifest.xml version parity", false});
        checks.push_back({"Versioned release tags follow built executable versions", "..\\.github\\tools\\RepoTools.cs", repoTools, R"rx(EmbeddedBinaryReleaseTag.*DesktopStub.*VerifyBinaryVersion.*embeddedBinaryTag.*release tag does not match the executable FileVersion)rx", "automatic releases for migrated versioned apps must use the vN embedded in the built executable", false});
        checks.push_back({"Zero-download latest releases reuse their version before build", "..\\.github\\tools\\RepoTools.cs", repoTools, R"rx(PrepareReleaseVersions.*FindReplaceableLatestRelease.*--yes --cleanup-tag.*IsReplaceableLatestRelease.*downloadCount)rx", "automatic releases must rebuild and replace the highest zero-download release without incrementing its version", false});
        checks.push_back({"DesktopStub smoke verifies configurable second-launch actions", "..\\.github\\tools\\RepoTools.cs", repoTools, R"rx(VerifyDesktopStubSecondLaunchActions\(exe,\s*tempRoot\).*AlreadyRunningAction.*Ignore.*second-launch ignore.*ShowConsole.*second-launch show console.*Console on\..*ShowConsole.*0.*explicit exit override)rx", "DesktopStub smoke tests must exercise ordinary second-launch no-op and session-only console actions while preserving explicit exit precedence", false});
        checks.push_back({"DesktopStub smoke verifies Live Tile template persistence", "..\\.github\\tools\\RepoTools.cs", repoTools, R"rx(--live-tile-template.*Windows81Preset.*LiveTileTemplateStyle.*Windows81Preset)rx", "DesktopStub smoke tests must exercise and verify persistence of the optional Windows 8.1 preset catalog setting", false});
        checks.push_back({"DesktopStub smoke verifies Live Tile branding persistence", "..\\.github\\tools\\RepoTools.cs", repoTools, R"rx(--live-tile-branding.*NameAndLogo.*LiveTileBranding.*NameAndLogo)rx", "DesktopStub smoke tests must exercise and verify persistence of Windows 10 Live Tile branding", false});
        checks.push_back({"DesktopStub smoke rejects invalid Live Tile branding", "..\\.github\\tools\\RepoTools.cs", repoTools, R"rx(invalidBrandingIni.*--live-tile-branding.*invalid.*new\[\]\s*\{\s*2\s*\}.*AssertFileDoesNotExist\(invalidBrandingIni)rx", "invalid Live Tile branding must fail without creating or mutating a configuration file", false});
        checks.push_back({"Startup skip validates manifest-resolved assets", "..\\dependencies\\DesktopStub\\ga_generation.inc", generation, R"rx(static bool StartupGeneratedAssetsPresent.*CurrentManifestDisplayInfo\(\).*ManifestAssetPathForTile\(manifestInfo,\s*t\).*ResolveManifestAssetPath\(exeDir,\s*manifestAssetPath\).*if \(!IsValidGeneratedPngWithDimensions\(basePath,\s*t\.w,\s*t\.h\)\)\s*return false;)rx", "startup skip validation must use manifest-resolved asset paths and require the manifest base asset", false});
        checks.push_back({"COM registration logs async and deployment details", "..\\dependencies\\DesktopStub\\ga_registration.inc", registration, R"rx(static void LogComRegistrationOperationFailure.*op\.ErrorCode\(\)\.value.*LogComRegistrationDeploymentResult\(op\.GetResults\(\)\))rx", "COM registration failures must log async HRESULT and deployment-result details", false});
        checks.push_back({"COM registration handles AsyncStatus::Error", "..\\dependencies\\DesktopStub\\ga_registration.inc", registration, R"rx(AsyncStatus::Error)rx", "COM registration must handle failed async status before op.get() can hide status diagnostics", false});
        checks.push_back({"Force shutdown records skipped cleanup first", "..\\dependencies\\DesktopStub\\ga_generation.inc", generation, R"rx(static void ForceShutdownNow\(\).*RecordForceShutdownPendingCleanup\(\).*ExitProcess\(0\))rx", "force shutdown must persist skipped-cleanup details before bypassing normal shutdown", false});
        checks.push_back({"Startup warns after previous forced shutdown", "..\\dependencies\\DesktopStub\\ga_app.inc", app, R"rx(ConsumePreviousForceShutdownCleanupWarning\(previousForceShutdownCleanupWarning\).*QueueStartupWarning\(previousForceShutdownCleanupWarning\).*MessageBoxW\()rx", "startup must warn the user when a previous force shutdown skipped cleanup", false});
        checks.push_back({"Live Tile update mode defaults auto", "..\\dependencies\\DesktopStub\\ga_config_defaults.inc", defaults, R"rx(\{L"Settings",\s*L"ExperimentalLiveTileUpdate",\s*L"Auto"\})rx", "Live Tile update mode must default to Auto so Start tile launches can use package identity while direct launches use registration", false});
        checks.push_back({"Windows 10 Live Tile template defaults adaptive", "config/runtime sources", defaults + "\n" + runtime, R"rx(\{L"Settings",\s*L"LiveTileTemplateStyle",\s*L"Adaptive"\}.*ConfiguredLiveTileTemplateStyle.*LiveTileTemplateStyle::Adaptive)rx", "the optional Windows 8.1 preset catalog must not change DesktopStub's existing adaptive default", false});
        checks.push_back({"Windows 10 Live Tile branding uses style-aware defaults", "branding sources", defaults + "\n" + runtime, R"rx(\{L"Settings",\s*L"LiveTileBranding",\s*L"Auto"\}.*EffectiveLiveTileBranding.*Windows81Preset.*LiveTileBranding::Name.*LiveTileBranding::NameAndLogo)rx", "automatic branding must preserve Adaptive name-and-logo behavior while restoring the manifest display name in preset mode", false});
        checks.push_back({"Live Tile Auto mode chooses by package identity", "..\\dependencies\\DesktopStub\\ga_runtime_helpers.inc", runtime, R"rx(ConfiguredLiveTileUpdateMode.*EffectiveLiveTileUpdateMode.*CurrentProcessHasPackageIdentity\(\).*LiveTileUpdateMode::LiveTile.*LiveTileUpdateMode::Registration)rx", "Auto Live Tile mode must choose Live Tile updates only when the process has package identity", false});
        checks.push_back({"INI template does not expose obsolete Manifest section", "..\\dependencies\\DesktopStub\\ga_config_defaults.inc", defaults, R"rx(BuildInitialIniTemplate(?!.*lines\.push_back\(L"\[Manifest\]"\)))rx", "INI template must not recreate the obsolete [Manifest] editor section", false});
        checks.push_back({"Manifest executable fallback uses Win10 host and Win8 broker", "..\\dependencies\\DesktopStub\\ga_manifest.inc", manifest, R"rx(EffectiveManifestExecutable.*ConfiguredManifestCompatibilityTarget\(\).*ManifestHostExecutableName\(\).*target\s*!=\s*ManifestCompatibilityTarget::Windows10.*Win8LiveTileBrokerAppEnabled\(\).*ManifestLiveTileBrokerExecutableName\(\).*ManifestAppxActivationStubExecutableName\(\).*ManifestSettingValidated\(L"Executable",\s*fallback\.c_str\(\))rx", "manifest executable fallback must keep Windows 10 on the current host EXE while Windows 8/8.1 targets default to the packaged broker helper", false});
        checks.push_back({"Manifest host executable follows renamed EXE", "..\\dependencies\\DesktopStub\\ga_manifest.inc", manifest, R"rx(PortableHostBaseName.*AppxStub.*ManifestHostExecutableName\(\).*PortableHostBaseName\(\) \+ L"\.exe".*ManifestAppxActivationStubExecutableName\(\).*PortableHostBaseName\(\) \+ L"AppxStub\.exe")rx", "renaming DesktopStub.exe to GenerateAssets.exe or DeskStub.exe must make the manifest point at the current host EXE and matching AppxStub copy", false});
        checks.push_back({"Existing manifest is regenerated after EXE rename", "..\\dependencies\\DesktopStub\\ga_manifest.inc", manifest, R"rx(EnsureAppxManifest.*existingExecutable.*expectedExecutable = EffectiveManifestExecutable\(\).*executableMismatch.*BuildDefaultAppxManifest\(\))rx", "renaming the EXE must repair an existing AppxManifest.xml that still points at the old executable name", false});
        checks.push_back({"Custom manifest identity is preserved", "..\\dependencies\\DesktopStub\\ga_manifest.inc", manifest, R"rx(ExistingManifestIdentityLooksGeneratedDefault.*identityNameMismatch.*ExistingManifestIdentityLooksGeneratedDefault\(existingIdentityName,\s*existingExecutable\).*preservedIdentity.*rebuiltManifest\.replace)rx", "manual AppxManifest.xml package identity edits must not be overwritten by normal startup regeneration", false});
        checks.push_back({"Manifest generation reads Settings manifest defaults", "..\\dependencies\\DesktopStub\\ga_manifest.inc", manifest, R"rx(ManifestSetting.*legacySettingsKey.*IniReadS\(L"Settings",\s*legacySettingsKey)rx", "generated AppxManifest.xml must be configurable through Settings.Manifest* defaults instead of hardwired project identity", false});
        checks.push_back({"Manifest project identity defaults are in Settings", "..\\dependencies\\DesktopStub\\ga_config_defaults.inc", defaults, R"rx(ManifestIdentityName.*ManifestPublisher.*ManifestDisplayName.*ManifestLiveTileBrokerExecutable)rx", "manifest project identity and broker defaults must be present as Settings.Manifest* INI defaults", false});
        checks.push_back({"Obsolete Manifest INI section is preserved but blocked", "command-line/config sources", commandLine + "\n" + defaults, R"rx(CommandLineSettingTargetsObsoleteManifestSection.*IEquals\(entry\.section,\s*L"Manifest"\))rx", "new command-line writes to the obsolete [Manifest] section must remain blocked", false});
        checks.push_back({"Obsolete Manifest INI section has no remover", "..\\dependencies\\DesktopStub\\ga_config_defaults.inc", defaults, R"rx(RemoveObsoleteManifestIniSettings)rx", "obsolete user configuration must be left untouched instead of being deleted during startup", true});
        checks.push_back({"Manifest executable path rejects traversal segments", "..\\dependencies\\DesktopStub\\ga_manifest.inc", manifest, R"rx(IsManifestSafeRelativePath.*segment == L"\.".*segment == L"\.\.".*IsManifestExecutableValue.*IsManifestSafeRelativePath)rx", "manifest executable validation must reject . and .. relative path segments", false});
        checks.push_back({"Live Tile update mode skips AppX registration path", "..\\dependencies\\DesktopStub\\ga_generation.inc", generation, R"rx(else\s+if\s*\(useLiveTileUpdateForThisRun\).*Appx_Update_Or_Request_LiveTile\(exeDir,\s*manifestInfo,\s*liveTileUpdateAssets,\s*appUpdateFailureMessage,\s*&skippedUnpinnedSecondary\).*else\s*\{.*RegisterAppxManifest\(manifestPath,\s*appUpdateFailureMessage\))rx", "Live Tile update mode must call the tile updater instead of re-registering the AppX manifest", false});
        checks.push_back({"Live Tile mode menu queues one-time re-registration", "..\\dependencies\\DesktopStub\\ga_tray.inc", tray, R"rx(ID_LIVE_TILE_MODE_AUTO.*ID_LIVE_TILE_MODE_REGISTRATION.*ID_LIVE_TILE_MODE_LIVE_TILE.*IniWrite\(L"Settings",\s*L"ExperimentalLiveTileUpdate".*QueueLiveTileModeReregistration\(\))rx", "changing the Live Tile mode menu must queue a one-time AppX re-registration", false});
        checks.push_back({"Command line exposes Live Tile mode overrides", "..\\dependencies\\DesktopStub\\ga_command_line.inc", commandLine, R"rx(--live-tile.*--no-live-tile.*--live-tile-auto.*--live-tile-mode.*ExperimentalLiveTileUpdate)rx", "command-line options must expose Auto, Registration, and Live Tile update mode overrides", false});
        checks.push_back({"Windows 10 Live Tile template style is configurable", "template-style sources", defaults + "\n" + commandLine + "\n" + tray + "\n" + app, R"rx(LiveTileTemplateStyle.*Adaptive.*Windows81Preset.*--live-tile-template.*--live-tile-adaptive.*--live-tile-windows81-preset.*ID_LIVE_TILE_TEMPLATE_ADAPTIVE.*ID_LIVE_TILE_TEMPLATE_WINDOWS81_PRESET.*IniWrite\(L"Settings",\s*L"LiveTileTemplateStyle".*QueueGenerate)rx", "adaptive and Windows 8.1 preset XML styles must be selectable from INI, command line, and tray and refresh the current tile", false});
        checks.push_back({"Windows 10 Live Tile branding is configurable", "branding sources", defaults + "\n" + commandLine + "\n" + tray + "\n" + app, R"rx(LiveTileBranding.*Auto.*None.*Logo.*Name.*NameAndLogo.*--live-tile-branding.*ID_LIVE_TILE_BRANDING_AUTO.*ID_LIVE_TILE_BRANDING_NONE.*ID_LIVE_TILE_BRANDING_LOGO.*ID_LIVE_TILE_BRANDING_NAME.*ID_LIVE_TILE_BRANDING_NAME_AND_LOGO.*IniWrite\(L"Settings",\s*L"LiveTileBranding".*QueueGenerate)rx", "all Windows 10 branding values must be selectable from INI, command line, and tray and refresh the current tile", false});
        checks.push_back({"Command line exposes one-shot manifest regeneration", "command-line/app sources", commandLine + "\n" + app, R"rx(--regenerate-manifest.*CommandLineShouldRegenerateManifest.*RegenerateAppxManifestFromConfig)rx", "manifest regeneration must be available as a one-shot command-line action", false});
        checks.push_back({"Win8 helper settings regenerate the manifest", "command-line/tray sources", commandLine + "\n" + tray, R"rx(CommandLineSettingChangesManifest.*Win8LiveTileBrokerApp.*Win8LiveTileBackgroundTask.*Win8LiveTileOopHelper.*ID_WIN8_LIVE_TILE_BROKER_APP.*IniWrite\(L"Settings",\s*L"Win8LiveTileBrokerApp".*RegenerateManifestAndQueueGeneration.*ID_WIN8_LIVE_TILE_BACKGROUND_TASK.*IniWrite\(L"Settings",\s*L"Win8LiveTileBackgroundTask".*RegenerateManifestAndQueueGeneration.*ID_WIN8_LIVE_TILE_OOP_HELPER.*IniWrite\(L"Settings",\s*L"Win8LiveTileOopHelper".*RegenerateManifestAndQueueGeneration)rx", "helper switches alter generated manifest structure and must not leave an existing AppxManifest.xml stale", false});
        checks.push_back({"Command-line help is INI-backed", "command-line/config sources", commandLine + "\n" + defaults + "\n" + uiSources, R"rx(FormatCommandLineHelpTemplate.*aip::FormatTextTemplate.*g_commandLineHelpDefaults.*CommandLineUsageText.*IniReadS\( COMMAND_LINE_HELP_SECTION, COMMAND_LINE_HELP_TEMPLATE_KEY, g_commandLineHelpDefaults\[0\]\.value\).*COMMAND_LINE_HELP_SECTION.*g_commandLineHelpDefaults.*EnsureIniDefaults.*g_commandLineHelpDefaults)rx", "command-line help text must stay configurable from [CommandLineHelp] Template while falling back to the built-in template without side effects", false});
        checks.push_back({"Built-in command-line help revisions are upgraded", "..\\dependencies\\DesktopStub\\ga_config_defaults.inc", defaults, R"rx(UpgradeCommandLineHelpDefaultIfUnmodified.*8096.*ce47473f6c8921e3.*6040.*775f1ff3c40747f0.*6271.*d1a1d116fb1b5ba7.*6366.*d895e53d6fd772c1.*StableHashHex64\(current,\s*false\).*current\.size\(\) == managedDefault\.length.*IniWrite\(COMMAND_LINE_HELP_SECTION,\s*COMMAND_LINE_HELP_TEMPLATE_KEY,\s*g_commandLineHelpDefaults\[0\]\.value\).*UpgradeRenamedStringDefaults.*UpgradeCommandLineHelpDefaultIfUnmodified)rx", "known historical built-in help templates must be refreshed without treating arbitrary user templates as managed defaults", false});
        checks.push_back({"Command-line help is side-effect-free", "..\\dependencies\\DesktopStub\\ga_app.inc", app, R"rx(if \(g_commandLine\.helpRequested\).*ShowCommandLineMessage\(CommandLineUsageText\(\), false\))rx", "--help may read an existing configured template but must not create, normalize, or repair the INI", false});
        checks.push_back({"Manifest tray action is one-shot", "..\\dependencies\\DesktopStub\\ga_tray.inc", tray, R"rx(ID_MANIFEST_REGENERATE.*RegenerateAppxManifestFromConfigAndLog\(\).*DESKTOPSTUB_CONTENT_QUEUE_GENERATE)rx", "tray manifest regeneration must execute once and queue generation instead of toggling a persistent INI setting", false});
        checks.push_back({"Effective INI uses separate single-instance scope", "..\\dependencies\\DesktopStub\\ga_app.inc", app, R"rx(ConfigureSingleInstanceIdentity\(const std::wstring& exeDir,\s*const std::wstring& iniPath,\s*bool customIniPath\).*Scope by the effective INI path.*!iniPath\.empty\(\)\s*\?\s*iniPath\s*:\s*exeDir.*aip::BuildPathScopedInstanceIdentity.*ConfigureSingleInstanceIdentity\(dir,\s*g_iniPath,\s*g_commandLine\.customIniPath\))rx", "renamed EXE/default INI and alternate --ini runs must not signal each other unless they share the same INI", false});
        checks.push_back({"Ordinary second-launch action is configurable", "single-instance sources", defaults + "\n" + runtime + "\n" + tray + "\n" + app, R"rx(AlreadyRunningAction",\s*L"ShowTray".*ParseAlreadyRunningAction.*AlreadyRunningAction::Generate.*AlreadyRunningAction::ShowConsole.*AlreadyRunningAction::Ignore.*ID_ADV_ALREADY_RUNNING_ACTION.*CycleAlreadyRunningActionSetting.*ApplyConsoleSetting\(true,\s*false,\s*true\).*SINGLE_INSTANCE_REQUEST_SHOW_CONSOLE.*TryGetAlreadyRunningRequest)rx", "ordinary launches must support tray restore, generation, session-only console display, and no-op actions through one persisted policy", false});
        checks.push_back({"Explicit single-instance commands override ordinary launch policy", "..\\dependencies\\DesktopStub\\ga_app.inc", app, R"rx(bool explicitSingleInstanceRequest = false;.*CommandLineShouldExit\(\).*explicitSingleInstanceRequest = true;.*CommandLineShouldGenerateNow\(\).*explicitSingleInstanceRequest = true;.*CommandLineShouldRegenerateManifest\(\).*explicitSingleInstanceRequest = true;.*CommandLineHasPersistentSettings\(\).*explicitSingleInstanceRequest = true;.*TryGetAlreadyRunningRequest)rx", "explicit exit, generate, manifest, and persistent-setting requests must retain precedence over AlreadyRunningAction", false});
        checks.push_back({"Command-line requests fail when existing instance cannot be signaled", "..\\dependencies\\DesktopStub\\ga_app.inc", app, R"rx(if \(!SignalExistingInstance\(singleInstanceRequest\)\).*\(explicitSingleInstanceRequest\).*ShowCommandLineMessage\(.*CommandLineSignalExistingFailed.*true\).*return 2)rx", "command-line exit/generate/reload requests must not report success when the running instance cannot be signaled", false});
        checks.push_back({"Main message-loop failures are handled", "..\\dependencies\\DesktopStub\\ga_app.inc", app, R"rx(if \(messageResult == -1\)\s*\{\s*LogWin32Failure\(L"GetMessageW", GetLastError\(\)\);\s*messageLoopExitCode = 1;)rx", "GetMessageW failure must not dispatch an uninitialized MSG or report success", false});
        checks.push_back({"Main message-loop status reaches process exit", "..\\dependencies\\DesktopStub\\ga_app.inc", app, R"rx(return messageLoopExitCode;)rx", "DesktopStub must return nonzero when its main message queue fails", false});
        checks.push_back({"Console control handler only acknowledges delivered shutdown requests", "..\\dependencies\\DesktopStub\\ga_app.inc", app, R"rx(if \(!h\)\s*return TRUE;\s*if \(PostMessageW\(h,\s*WM_APP_REQUEST_SHUTDOWN,\s*ctrlType,\s*0\)\)\s*return TRUE;\s*g_consoleControlShutdownPending = false;\s*return FALSE;)rx", "a failed console-control PostMessage must fall through to the next handler instead of silently swallowing process shutdown", false});
        checks.push_back({"AppX host detection requires an exact queried image path", "..\\dependencies\\DesktopStub\\ga_app.inc", app, R"rx(if \(!QueryProcessImagePath\(pe\.th32ProcessID,\s*imagePath\)\s*\|\|\s*!SamePathI\(imagePath,\s*hostPath\)\)\s*continue;)rx", "a same-named inaccessible process must not suppress launching the configured AppX host", false});
        checks.push_back({"AppX host image-path queries grow beyond MAX_PATH", "..\\dependencies\\DesktopStub\\ga_app.inc", app, R"rx(QueryProcessImagePath.*std::vector<wchar_t> buffer\(512\).*ERROR_INSUFFICIENT_BUFFER.*32768)rx", "long host paths must not be treated as query failures or name-only matches", false});
        checks.push_back({"Command-line reload only applies tray visibility when TrayIcon changed", "command-line/app sources", commandLine + "\n" + app, R"rx(CommandLineSettingChangesTrayIcon.*IEquals\(entry\.section,\s*L"Settings"\).*IEquals\(entry\.key,\s*L"TrayIcon"\).*ApplySettingsChangedByCommandLine\(bool applyTrayIcon\).*if \(applyTrayIcon\)\s*ApplyTrayIconSettingFromIni\(\).*CommandLineTrayIconChanged\(\).*SINGLE_INSTANCE_FLAG_APPLY_TRAY_ICON)rx", "command-line settings reloads must not resurrect or hide the session tray icon unless TrayIcon changed", false});
        checks.push_back({"Live Tile mode change forces registration before Live Tile updates", "..\\dependencies\\DesktopStub\\ga_generation.inc", generation, R"rx(LiveTileModeReregistrationPending\(\).*StartupGenerationCanSkip.*LiveTileModeReregistrationPending\(\).*return false.*liveTileModeReregistrationPending.*useLiveTileUpdateForThisRun\s*=\s*liveTileUpdateMode\s*&&\s*!liveTileModeReregistrationPending.*RegisterAppxManifest\(manifestPath,\s*appUpdateFailureMessage\).*SetLiveTileModeReregistrationPending\(false\))rx", "Live Tile setting changes must bypass startup skip, force one registration, and clear the pending flag after registration succeeds", false});
        checks.push_back({"Registration transition clears stale native Live Tile before static registration", "..\\dependencies\\DesktopStub\\ga_generation.inc", generation, R"rx(else if \(liveTileModeReregistrationPending\).*if \(!liveTileUpdateMode\).*Appx_Clear_Or_Request_LiveTile\(nativeLiveTileClearFailure\).*if \(nativeLiveTileClearOk\).*RegisterAppxManifest\(manifestPath,\s*appUpdateFailureMessage\).*appUpdateFailureIsLiveTile = true.*if \(registrationOk\).*SetLiveTileModeReregistrationPending\(false\))rx", "switching away from native Live Tile mode must clear its notification before static manifest assets can become visible, must not re-register while clearing failed, and must retain the pending transition for retry", false});
        checks.push_back({"Unpackaged Live Tile clear waits for packaged completion", "..\\dependencies\\DesktopStub\\ga_live_tile.inc", liveTile, R"rx(Appx_Clear_Or_Request_LiveTile.*ManifestCompatibilityTarget::Windows10.*ManifestCompatibilityTarget::Windows81.*LiveTileSuccessLogWatch.*ActivateRegisteredPackageApplication\(.*L"tile-clear".*WaitForPackagedLiveTileHelperSuccess\(.*L"Live Tile cleared under package identity".*reportedPid.*WaitForLiveTileHelperProcessExit)rx", "an unpackaged mode switch must require the clear-specific package-identity success record and the responsible helper process to exit before package re-registration", false});
        checks.push_back({"Packaged Live Tile helper exit wait is bounded and handle-safe", "..\\dependencies\\DesktopStub\\ga_live_tile.inc", liveTile, R"rx(WaitForLiveTileHelperProcessExit.*OpenProcess\(SYNCHRONIZE,\s*FALSE,\s*pid\).*WaitForSingleObject\(process,\s*timeoutMs\).*CloseHandle\(process\).*return waitResult == WAIT_OBJECT_0)rx", "the native-to-static transition must close its process handle and fail rather than racing a still-running registered-package helper", false});
        checks.push_back({"Packaged Live Tile clear helper exits before single-instance handling", "command-line/app sources", commandLine + "\n" + app, R"rx(tile-clear.*liveTileClearOnly.*CommandLineRequestsLiveTileClearOnly.*HandlePackagedLiveTileClearOnlyAndExit.*Appx_Clear_LiveTileBare.*HandlePackagedLiveTileClearOnlyAndExit\(\).*CreateMutexW)rx", "Windows 10 must be able to run the registered host as a one-shot package-identity clear helper without colliding with the normal path-scoped instance", false});
        checks.push_back({"Live Tile update requires package identity", "..\\dependencies\\DesktopStub\\ga_live_tile.inc", liveTile, R"rx(GetCurrentPackageFullName.*liveTileUpdateRequiresIdentity)rx", "Live Tile updater must detect missing package identity and report a clear failure", false});
        checks.push_back({"Live Tile mode disables static wallpaper manifest assets", "..\\dependencies\\DesktopStub\\ga_generation.inc", generation, R"rx(staticWallpaperAssetEnabled\s*=\s*!liveTileUpdateMode\s*&&\s*IniReadI\(L"Assets",\s*t\.name,\s*0\)\s*!=\s*0.*if \(!RenderIconForDisabled\(\) && !separateRegistration\).*RenderDeleteDisabled\(\)\s*\|\|\s*liveTileUpdateMode)rx", "Live Tile mode must treat static manifest assets as disabled and remove stale files when desktop-icon fallback is off; an independently registered tile retains its required manifest logos", false});
        checks.push_back({"Desktop icon placeholder assets use full tile canvases", "..\\dependencies\\DesktopStub\\ga_generation.inc", generation, R"rx(RenderDisabledTileAsset\(t\.w,\s*t\.h,\s*t\.w,\s*t\.h\).*ScalePixels\(t\.w,\s*scale\).*ScalePixels\(t\.h,\s*scale\).*RenderDisabledTileAsset\(scaledW,\s*scaledH,\s*t\.w,\s*t\.h\))rx", "disabled/static icon placeholders must be rendered to target tile dimensions instead of saving the raw icon directly", false});
        checks.push_back({"Desktop icon placeholder renderer uses Windows 8 tile placement", "..\\dependencies\\DesktopStub\\ga_image.inc", image, R"rx(DesktopIconVisibleWidthForAsset.*MulDiv\(logicalShortSide,\s*74,\s*150\).*MulDiv\(logicalVisibleW,\s*assetShortSide,\s*logicalShortSide\).*DesktopIconCenterYForAsset.*MulDiv\(logicalShortSide,\s*119,\s*300\).*MulDiv\(logicalCenterY,\s*assetHeight,\s*logicalHeight\).*static Bitmap\* RenderDesktopIconAsset.*DrawImage\(icon,\s*Rect\(dx,\s*dy,\s*targetVisibleW,\s*targetVisibleH\))rx", "Desktop icon placeholder renderer must use Windows 8-style logical tile sizing and placement without stretching the icon or shrinking high-DPI variants", false});
        checks.push_back({"Desktop icon placeholder uses embedded high-resolution source", "..\\dependencies\\DesktopStub\\ga_desktop_icon_png.inc", desktopIcon, R"rx(Embedded 864x640 RGBA PNG generated from the Windows 8\.1 Desktop tile logo proportions.*0x00,\s*0x00,\s*0x03,\s*0x60,\s*0x00,\s*0x00,\s*0x02,\s*0x80)rx", "Desktop icon placeholder must use an embedded high-resolution PNG source so the app stays portable and avoids low-resolution upscaling", false});
        checks.push_back({"Generated asset cache restores before loading wallpaper", "..\\dependencies\\DesktopStub\\ga_generation.inc", generation, R"rx(PrepareGeneratedImageAssets\(Reuse reuse, Restore restore, Render render, bool& reusedAssets\).*reusedAssets = reuse\(\);.*if \(!reusedAssets\) reusedAssets = restore\(\);.*return reusedAssets \|\| render\(\);.*BuildGenerationStateKey\(wp\).*const auto renderAssets = .*LoadWallpaperBitmapForRender.*PrepareGeneratedImageAssets\(.*TryReusePublishedSecondaryLiveTileAssets\(.*TryRestoreGeneratedAssetCache\(.*renderAssets, restoredFromGeneratedAssetCache)rx", "generated asset cache or retained-output hits must bypass the deferred wallpaper loader and PNG renderer", false});
        checks.push_back({"Generated asset cache is populated after successful generation", "..\\dependencies\\DesktopStub\\ga_generation.inc", generation, R"rx(GeneratedAssetCache.*AddGeneratedAssetCacheFile.*if \(ok\).*SaveGeneratedAssetCache\(exeDir,\s*generationStateKey,\s*generatedAssetCacheFiles\))rx", "successful generation must save generated PNGs into the bounded asset cache using the captured generationStateKey", false});
        checks.push_back({"SmallTile static asset override is shared across cache, cleanup, and render", "..\\dependencies\\DesktopStub\\ga_generation.inc", generation, R"rx(IsStaticWallpaperAssetEnabledForTile.*calendarSource \|\| g_renderContent->batterySource.*SmallTile.*BuildGeneratedAssetCacheFileList.*IsStaticWallpaperAssetEnabledForTile.*DeleteDisabledAssetsForCurrentConfig.*IsStaticWallpaperAssetEnabledForTile.*Generate\(.*IsStaticWallpaperAssetEnabledForTile)rx", "SmallTile calendar/battery override must agree across cache-hit listing, disabled-asset deletion, and generation", false});
        checks.push_back({"UI strings are staged, validated, and published atomically as immutable snapshots", "UI state/string sources", ReadSource("..\\dependencies\\DesktopStub\\ga_ui_state.inc") + "\n" + ReadSource("..\\dependencies\\DesktopStub\\ga_ui_strings.inc"), R"rx(std::shared_ptr<const UiStrings> g_uiSnapshot.*GetUiStringsSnapshot\(\).*PublishUiStringsSnapshot\(UiStrings&& staged\).*void LoadUiStrings\(\).*UiStrings staged;.*ValidateFormatStrings\(staged\);.*NormalizeSeparatorStrings\(staged\);.*PublishUiStringsSnapshot\(std::move\(staged\)\);)rx", "LoadUiStrings must stage, validate, and normalize before publishing snapshots so background threads never observe unvalidated or mutated strings", false});
        checks.push_back({"Main window handle uses atomic acquire/release helpers for cross-thread access", "UI state/runtime sources", ReadSource("..\\dependencies\\DesktopStub\\ga_ui_state.inc") + "\n" + ReadSource("..\\dependencies\\DesktopStub\\ga_secondary_tile_api.inc") + "\n" + ReadSource("..\\dependencies\\DesktopStub\\ga_tile_instance_runtime.inc") + "\n" + ReadSource("..\\dependencies\\DesktopStub\\ga_notification_confirmation.inc"), R"rx(std::atomic<HWND> g_hwnd.*GetMainHwnd\(\) noexcept.*memory_order_acquire.*SetMainHwnd\(HWND hwnd\) noexcept.*memory_order_release)rx", "g_hwnd must be atomic with acquire/release helpers for cross-thread PostMessageW callers", false});
        checks.push_back({"Modeless HoYoLAB sign-in window participates in main loop dialog dispatch", "app/notes sign-in sources", ReadSource("..\\dependencies\\DesktopStub\\ga_notes_signin.inc") + "\n" + app, R"rx(IsEmbeddedNotesSignInMessage\(MSG& message\).*IsDialogMessageW\(hwnd, &message\).*IsEmbeddedNotesSignInMessage\(msg\))rx", "modeless HoYoLAB sign-in windows must be dispatched through IsDialogMessageW in the main message loop", false});
        checks.push_back({"Kuro sign-in protects window and COM ownership across map insertion", "..\\dependencies\\DesktopStub\\ga_kuro_signin.inc", ReadSource("..\\dependencies\\DesktopStub\\ga_kuro_signin.inc"), R"rx(if\(!state->window\)return false;.*NewWindowGuard.*windows\.emplace\(state->window,state\);state->comInitialized=comGuard\.active;comGuard\.active=false;)rx", "OpenKuroSignInForTile must guard the window and retain COM cleanup until windows.emplace succeeds", false});
        checks.push_back({"Generated asset cache mirrors the active Assets layout", "..\\dependencies\\DesktopStub\\ga_generation.inc", generation, R"rx(ManifestGeneratedAssetCacheName.*return L"Assets\\\\.*LiveGeneratedAssetCacheName.*return L"Assets\\\\)rx", "generated asset cache entries should mirror the active Assets directory layout instead of using confusing Manifest or Live cache roots", false});
        checks.push_back({"Generated asset cache key includes asset, text, and Live Tile presentation settings", "..\\dependencies\\DesktopStub\\ga_generation.inc", generation, R"rx(BuildGenerationStateKey.*LiveTileTemplateStyleIniValue\(ConfiguredLiveTileTemplateStyle\(\)\).*LiveTileBrandingIniValue\(ConfiguredLiveTileBranding\(\)\).*for \(const auto& t : g_tiles\).*IniReadI\(L"Assets",\s*t\.name,\s*0\).*IniReadS\(L"TileText",\s*L"Text",\s*L""\).*EffectiveManifestBackgroundColor\(\).*IniReadI\(L"TileText",\s*L"ApplyToMediumTile",\s*1\).*IniReadI\(L"TileText",\s*L"ApplyToWideTile",\s*1\).*IniReadI\(L"TileText",\s*L"ApplyToLargeTile",\s*1\))rx", "generated asset cache keys must include render-affecting template, branding, asset, text, background, and tile-target settings", false});
        checks.push_back({"Generated asset pre-cache warms likely slideshow siblings in the background", "..\\dependencies\\DesktopStub\\ga_generation.inc", generation, R"rx(RenderWallpaperToGeneratedAssetCache.*EnumerateSiblingWallpaperCandidates.*RunGeneratedAssetPrecache.*GeneratedAssetPrecacheThread.*QueueGeneratedAssetPrecache.*MarkGenerationActive\(false\).*QueueGeneratedAssetPrecache)rx", "successful generation must opportunistically pre-cache likely slideshow siblings without blocking the foreground tile update", false});
        checks.push_back({"Generated asset cache settings are exposed in a Caching menu", "..\\dependencies\\DesktopStub\\ga_tray.inc", tray, R"rx(ID_GENERATED_ASSET_CACHE.*ID_GENERATED_ASSET_PRECACHE.*beginNestedMenu\(advancedMenu,\s*L"CreatePopupMenu\(Caching\)".*g_ui\.generatedAssetCache.*g_ui\.generatedAssetPrecache.*g_ui\.generatedAssetCacheMaxEntriesLabel.*g_ui\.generatedAssetPrecacheMaxFilesLabel.*endNestedMenu\(advancedMenu,\s*cachingMenu,\s*g_ui\.cachingTitle\).*IniWrite\(L"Settings",\s*L"GeneratedAssetCache".*IniWrite\(L"Settings",\s*L"GeneratedAssetPrecache")rx", "cache and slideshow pre-cache settings must be configurable from a dedicated Caching menu section", false});
        checks.push_back({"Generated asset cache runtime clamps match documented maxima", "..\\dependencies\\DesktopStub\\ga_generation.inc", generation, R"rx(GeneratedAssetCacheMaxEntries\(\).*IniReadClampedI\(.*4096.*GeneratedAssetPrecacheMaxFiles\(\).*IniReadClampedI\(.*256)rx", "cache max runtime clamps must stay at the documented 4096 entry and 256 pre-cache file limits", false});
        checks.push_back({"Generated asset cache command-line bounds match runtime clamps", "..\\dependencies\\DesktopStub\\ga_command_line.inc", commandLine, R"rx(--generated-asset-cache-max.*0,\s*4096.*--generated-asset-precache-max.*0,\s*256)rx", "cache max command-line bounds must match runtime clamps", false});
        checks.push_back({"Generated asset cache tray presets match runtime clamps", "..\\dependencies\\DesktopStub\\ga_tray.inc", tray, R"rx(CycleSettingIntPreset\(L"GeneratedAssetCacheMaxEntries",\s*32,\s*0,\s*4096.*CycleSettingIntPreset\(L"GeneratedAssetPrecacheMaxFiles",\s*16,\s*0,\s*256)rx", "cache max tray presets must match runtime clamps", false});
        checks.push_back({"Idle trim interval is exposed in config, tray, and CLI", "idle-trim sources", defaults + "\n" + tray + "\n" + commandLine + "\n" + app, R"rx(IdleTrimIntervalMs",\s*L"60000".*ID_ADV_IDLE_TRIM_INTERVAL_MS.*CycleSettingIntPreset\(L"IdleTrimIntervalMs",\s*60000,\s*0,\s*3600000.*--idle-trim-interval.*IniReadClampedI\(L"Settings",\s*L"IdleTrimIntervalMs",\s*60000,\s*0,\s*3600000)rx", "IdleTrimIntervalMs must remain configurable through INI defaults, tray menu, command line, and runtime diagnostics", false});
        checks.push_back({"DesktopStub smoke runs from a temporary build directory", "..\\.github\\tools\\RepoTools.cs", repoTools, R"rx(DesktopStubSmoke-.*string exe = Path\.Combine\(tempRoot,\s*"DesktopStub\.exe"\).*File\.Copy\(sourceExe,\s*exe,\s*true\).*DesktopStubLiveTileBroker\.exe.*DesktopStubAppxStub\.exe.*Path\.Combine\(Path\.GetDirectoryName\(exe\),\s*"AppxManifest\.xml"\))rx", "DesktopStub smoke must copy the selected fresh binary into a temporary output directory", false});
        checks.push_back({"DesktopStub package integration is explicitly gated", "..\\.github\\tools\\RepoTools.cs", repoTools, R"rx(--allow-package-integration.*dev\.local\.desktopstubsmoke.*allowPackageIntegration\s*\?\s*"--once"\s*:\s*"--render-only".*if \(allowPackageIntegration\) VerifyDesktopStubSecondLaunchActions.*allowPackageIntegration && !String\.IsNullOrWhiteSpace\(smokeIdentity\).*UnregisterDesktopStubSmokePackage)rx", "default smoke must not register, activate, clear native tiles or start the normal DesktopStub resident", false});
        checks.push_back({"Offline commands precede activation and resident handling", "app source", app, R"rx(if \(g_commandLine\.renderOnly \|\| g_commandLine\.configureOnly\).*return RunRenderOnlyCommand\(\).*CommandLineComRegistrationHelper.*HandleAppxActivationAndExit.*CreateMutexW)rx", "offline commands must exit before every helper, activation or existing-instance path", false});
        checks.push_back({"Informational and offline commands precede parent wait", "app source", app, R"rx(int WINAPI wWinMain.*if \(g_commandLine\.helpRequested\).*return 0;.*if \(CommandLineShouldShowVersion\(\)\).*return 0;.*return RunRenderOnlyCommand\(\);\s*WaitForModeSwitchParentExitIfRequested\(\);)rx", "help/version must not wait for a mode-switch parent and offline commands must validate their own arguments first", false});
        checks.push_back({"Offline rendering stops before package updates", "generation source", generation, R"rx(bool Generate\(.*bool renderOnly = false.*if \(renderOnly\).*return true;.*LogText\(liveTileModeReregistrationPending.*RegisterAppxManifest)rx", "offline asset generation must return before registration, native publishing and activation", false});
        checks.push_back({"Offline settings exclude Startup transactions and providers", "offline source", offline, R"rx(CommitDesktopStubStartup|ApplyCommandLinePersistentSettings|ReconcileDesktopStub|ContentEngineTick|GetWallpaper\(|ReadSmtcContent|RssHttpGetText)rx", "offline entry must not invoke resident settings transactions or live providers", true});
        checks.push_back({"Offline commands reject explicit startup operations", "offline source", offline, R"rx(RunAtStartup.*RunAtStartupPackaged.*return fail.*MutateDesktopStubIniWithWait)rx", "both startup mechanisms must be rejected before local persistent mutation", false});
        checks.push_back({"Smoke descendants are lifetime-contained", "repo tools", repoTools, R"rx(JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE.*AssignProcessToJobObject.*smokeLifetimeJob = job.*SmokeCleanupTests.*forced runner termination.*InstallSmokeLifetime\(15 \* 60 \* 1000\))rx", "the default runner and interruption fixtures must use kill-on-close jobs before spawning children", false});
        checks.push_back({"TileText simulation uses fixed Windows 8 layouts", "..\\dependencies\\DesktopStub\\ga_image.inc", image, R"rx(SimulatedTileTextLayout.*RenderMediumTileTextSimulation.*Segoe UI Light.*RenderWideTileTextSimulation.*fill wide tile text band.*RenderLargeTileTextSimulation.*darken large tile image)rx", "baked tile text must use fixed medium, wide, and large Windows 8/8.1-style template geometry", false});
        checks.push_back({"TileText one-line fields disable wrapping", "..\\dependencies\\DesktopStub\\ga_image.inc", image, R"rx(maxLines\s*<=\s*1.*StringFormatFlagsNoWrap.*region\.documentedMaxLines)rx", "single-line Windows tile template fields must ellipsize instead of disappearing when a multi-word label would otherwise wrap", false});
        checks.push_back({"Rendered smoke pins one-line multi-word TileText", "..\\.github\\tools\\RepoTools.cs", repoTools, R"rx(DESKTOPSTUB TEST.*DESKTOPSTUB WIDE.*new\[\]\s*\{\s*"Medium",\s*"Large"\s*\}.*VerifyTileTextFieldPixelDiff)rx", "the Windows bitmap smoke test must compare same-prefix multi-word labels so removing NoWrap makes the rendered assets identical and fails the assertion", false});
        checks.push_back({"Tray tooltip reload updates an existing icon", "tray sources", tray + "\n" + app, R"rx(UpdateTrayIconTooltip.*aip::ModifyTrayIconTooltip.*ApplyTrayIconSettingFromIni.*UpdateTrayIconTooltip)rx", "changing Strings.TrayTip through INI/command line must update the resident tray icon instead of leaving stale hover text", false});
        checks.push_back({"Blank tray tooltip uses the product fallback", "tray sources", tray, R"rx(RegisterTrayIcon\(.*g_ui\.trayTip,\s*L"DesktopStub".*ModifyTrayIconTooltip\(\s*g_nid,\s*g_ui\.trayTip,\s*L"DesktopStub")rx", "blank or whitespace-only Strings.TrayTip values must still show a DesktopStub hover label", false});
        checks.push_back({"Tray desired state survives a transient shell add failure", "app source", app, R"rx(g_tray = desiredTray;.*if \(!EnsureTrayIcon\(&err\)\).*LogWin32Failure.*return;)rx", "TaskbarCreated must retry a desired tray icon after a transient Explorer failure", false});
        checks.push_back({"Relative log paths resolve beside the executable", "manifest source", manifest, R"rx(EffectiveConfiguredLogPath.*PathIsRelativeW\(configured\.c_str\(\)\).*aip::PathJoin\(GetExeDir\(\), configured\))rx", "an explicit relative LogPath must not depend on the caller's working directory", false});
        checks.push_back({"Opening the tray reloads strings and refreshes its tooltip", "tray menu", tray, R"rx(Menu\(HWND h\).*LoadUiStrings\(\).*UpdateTrayIconTooltip)rx", "external INI edits to Strings.TrayTip must take effect without restarting", false});
        checks.push_back({"Arbitrary TileText fonts and unsupported small/logo text stay excluded", "TileText sources", defaults + "\n" + commandLine + "\n" + tray + "\n" + image + "\n" + readme + "\n" + developerDoc, R"rx(--tile-text-font|--tile-text-align|ID_TILE_TEXT_FONT|PromptTileTextStringSetting|CreateTileTextFontFamily|L"TileText",\s*L"Font"|ApplyToSmallTile|ApplyToLogos)rx", "named adaptive text styles use the shared presentation model; arbitrary font families and unsupported small/logo text must remain excluded", true});
        checks.push_back({"Wide badge text mapping matches the three-slot template", "TileText layout/XML", tileTextSpec + "\n" + liveTileTemplates, R"rx(TILE_TEXT_REGION\(Wide, 7, Body, 1, 210, 103.*AppendPresetLiveTileText\(xml, 1, primaryText\).*AppendPresetLiveTileText\(xml, 2, badgeText\).*AppendPresetLiveTileText\(xml, 3, secondaryText\))rx", "the static overlay and native preset XML must map primary, badge, and secondary to the same left/block/caption slots", false});
        checks.push_back({"Live Tile mode writes dedicated notification assets", "..\\dependencies\\DesktopStub\\ga_generation.inc", generation, R"rx(g_liveTileAssets.*Assets\\\\LiveMediumTile\.png.*Assets\\\\LiveWideTile\.png.*Assets\\\\LiveLargeTile\.png.*NewLiveTileAssetToken.*VersionedLiveTileAssetPath.*if \(liveTileUpdateMode\).*VersionedLiveTileAssetPath\(t,\s*liveTileToken\).*liveTileUpdateAssets\.push_back)rx", "Live Tile mode must write dedicated versioned Live*.png notification assets instead of relying on manifest logo assets or overwriting the displayed tile image in place", false});
        checks.push_back({"Manifest target can generate Windows 10, 8.1, and 8 manifests", "manifest/command-line sources", manifest + "\n" + commandLine + "\n" + tray, R"rx(appx/2010/manifest.*xmlns:m2=.*2013/manifest.*AppxManifestTarget.*--manifest-target.*ID_MANIFEST_TARGET_WINDOWS10.*ID_MANIFEST_TARGET_WINDOWS81.*ID_MANIFEST_TARGET_WINDOWS8)rx", "manifest target selection must cover Windows 10, Windows 8.1, and Windows 8 from command line and tray", false});
        checks.push_back({"Windows 8 broker helper is the default stabilized Live Tile path", "manifest/live-tile/config sources", defaults + "\n" + manifest + "\n" + liveTile, R"rx(\{L"Settings",\s*L"Win8LiveTileOopHelper",\s*L"0"\}.*\{L"Settings",\s*L"Win8LiveTileBackgroundTask",\s*L"0"\}.*\{L"Settings",\s*L"Win8LiveTileBrokerApp",\s*L"1"\}.*Win8LiveTileBrokerApp.*IniReadI\(L"Settings",\s*L"Win8LiveTileBrokerApp",\s*1\).*Packaged WinRT Live Tile broker reported success)rx", "Windows 8/8.1 compatibility mode should default to the packaged WinRT broker while leaving background/OOP experiments disabled", false});
        checks.push_back({"Renamed helper command-line aliases are tolerated", "..\\dependencies\\DesktopStub\\ga_command_line.inc", commandLine, R"rx(WAIT_FOR_PID_ARG.*WAIT_FOR_PID_ARG_LEGACY.*COM_REGISTRATION_HELPER_ARG.*COM_REGISTRATION_HELPER_ARG_LEGACY)rx", "internal helper command-line parsing must accept both DesktopStub-era and GenerateAssets-era hidden switches", false});
        checks.push_back({"Windows 8 app activation command line arguments are tolerated", "..\\dependencies\\DesktopStub\\ga_command_line.inc", commandLine, R"rx(TryParseAppxActivationArgument.*-ServerName:.*IsAppxActivationServerNameOption.*IsIgnoredAppxActivationArgument.*-Embedding.*appxActivationServer)rx", "Windows 8/8.1-style AppX activation arguments such as -ServerName:... must not be rejected as unknown command-line options", false});
        checks.push_back({"Legacy Live Tile XML uses Windows 8/8.1 templates", "..\\dependencies\\DesktopStub\\ga_live_tile.inc", liveTile, R"rx(LiveTileTemplateForTarget.*TileSquare150x150Image.*TileSquareImage.*TileWide310x150Image.*TileWideImage.*TileSquare310x310Image.*visual version=.*2)rx", "Windows 8/8.1 manifest targets must use legacy tile notification templates instead of Windows 10 adaptive templates", false});
        checks.push_back({"Windows 10 Live Tile XML emits configured branding", "Live Tile XML sources", runtime + "\n" + liveTileSources, R"rx(LiveTileBrandingXmlValue.*none.*logo.*name.*nameAndLogo.*visual branding=.*LiveTileBrandingXmlValue.*visual version=.*4.*branding=.*LiveTileBrandingXmlValue)rx", "adaptive and preset Windows 10 XML must emit the selected branding value", false});
        checks.push_back({"Windows 10 preset XML uses the native Windows 8.1 catalog", "Live Tile XML sources", liveTileSources, R"rx(LiveTileUsesWindows81PresetXml.*visual version=.*4.*TileSquare150x150Block.*TileSquareBlock.*TileSquare150x150Text02.*TileSquareText02.*TileWide310x150BlockAndText02.*TileWideBlockAndText02.*TileWide310x150ImageAndText02.*TileWideImageAndText02.*TileSquare310x310BlockAndText02.*TileSquare310x310ImageAndTextOverlay02)rx", "Windows81Preset must emit native version-4 catalog bindings and Windows 8 fallback names instead of simulated adaptive geometry", false});
        checks.push_back({"Live Tile XML uses dedicated notification assets", "Live Tile XML sources", liveTileSources, R"rx(BuildLiveTileXml.*const std::vector<LiveTileUpdateAsset>& liveTileAssets.*for \(const auto& asset : liveTileAssets\).*LiveTileAssetUriIfValid\(exeDir,\s*asset\.file,\s*asset\.w,\s*asset\.h\).*AppendWindows81PresetLiveTileBinding\(xml,\s*asset\.binding,\s*asset\.name,\s*uri\).*LiveTileTemplateForTarget\(asset\.binding\).*AppendLiveTileImageBinding\(xml,\s*templateName)rx", "adaptive, preset, and legacy Live Tile XML must reference validated dedicated Live*.png notification assets whenever their selected template uses an image", false});
        checks.push_back({"Live wallpaper capture rejects blank PrintWindow frames", "..\\dependencies\\DesktopStub\\ga_wallpaper.inc", wallpaper, R"rx(SurfaceLooksBlankOrBlack.*rejectedBlank\s*=\s*true)rx", "live wallpaper capture must reject black/blank snapshots instead of generating black tiles", false});
        checks.push_back({"Wallpaper fallback uses dynamic roaming AppData lookup", "..\\dependencies\\DesktopStub\\ga_wallpaper.inc", wallpaper, R"rx(SHGetKnownFolderPath\(FOLDERID_RoamingAppData.*CoTaskMemFree\(appData\))rx", "long roaming-profile paths must not disable the TranscodedWallpaper fallback", false});
        checks.push_back({"Live wallpaper snapshots use shared growable temp-path lookup", "..\\dependencies\\DesktopStub\\ga_wallpaper.inc", wallpaper, R"rx(aip::GetTemporaryDirectoryPath\(\))rx", "long TEMP paths must not silently redirect snapshots beside the executable", false});
        checks.push_back({"System executable paths use shared growable lookup", "DesktopStub process-launch sources", app + "\n" + registration, R"rx(aip::GetSystemDirectoryPath\(\).*(cmd\.exe|WindowsPowerShell))rx", "DesktopStub helper process paths must not depend on MAX_PATH-sized system-directory buffers", false});
        checks.push_back({"Live wallpaper capture skips desktop icon WorkerW", "..\\dependencies\\DesktopStub\\ga_wallpaper.inc", wallpaper, R"rx(SHELLDLL_DefView.*desktop icon layer)rx", "live wallpaper capture must skip the WorkerW that owns desktop icons", false});
        checks.push_back({"Live wallpaper capture waits for a real host window", "..\\dependencies\\DesktopStub\\ga_wallpaper.inc", wallpaper, R"rx(HasPotentialLiveWallpaperChildWindow)rx", "live wallpaper capture should require a real WorkerW host/child window", false});
        checks.push_back({"Live wallpaper capture rejects tiny helper windows", "..\\dependencies\\DesktopStub\\ga_wallpaper.inc", wallpaper, R"rx(LiveWallpaperCaptureRectLooksLargeEnough)rx", "live wallpaper capture must reject tiny helper windows such as 136x39 UI fragments", false});
        checks.push_back({"Live wallpaper startup recapture is supported", "..\\dependencies\\DesktopStub\\ga_wallpaper.inc", wallpaper, R"rx(LiveWallpaperCaptureStartupRefreshMs)rx", "live wallpaper capture must retry briefly while WorkerW-hosted renderers are still starting", false});
        checks.push_back({"Live wallpaper snapshots use rotating paths", "..\\dependencies\\DesktopStub\\ga_wallpaper.inc", wallpaper, R"rx(s_captureSequence)rx", "live wallpaper recaptures should use bounded rotating paths for changed snapshots", false});
        checks.push_back({"Live wallpaper startup settle does not publish every warm-up capture", "..\\dependencies\\DesktopStub\\ga_wallpaper.inc", wallpaper, R"rx(Do not publish the warm-up snapshots one by one)rx", "startup recapture should settle and publish the latest good snapshot once instead of regenerating repeatedly", false});
        checks.push_back({"WorkerW live wallpaper capture is available", "..\\dependencies\\DesktopStub\\ga_wallpaper.inc", wallpaper, R"rx(LiveWallpaperProvider::Active)rx", "live wallpaper capture should include a WorkerW provider for unknown WorkerW-hosted live wallpaper apps", false});
        checks.push_back({"Live wallpaper capture is WorkerW-only", "..\\dependencies\\DesktopStub\\ga_wallpaper.inc", wallpaper, R"rx(Capture is intentionally limited)rx", "live wallpaper capture must not enumerate arbitrary top-level app windows", false});
        checks.push_back({"WorkerW parent fallback is kept for DirectX wallpaper hosts", "..\\dependencies\\DesktopStub\\ga_wallpaper.inc", wallpaper, R"rx(workerCandidates.*AddUniqueWindowCandidate\(workerCandidates, worker\)|AddUniqueWindowCandidate\(workerCandidates, worker\).*workerCandidates)rx", "WorkerW detection should keep the non-icon WorkerW parent as a fallback when child PrintWindow capture is black", false});
        checks.push_back({"Live wallpaper refresh defaults to ten seconds", "..\\dependencies\\DesktopStub\\ga_config_defaults.inc", defaults, R"rx(LiveWallpaperCaptureRefreshMs", L"10000)rx", "LiveWallpaperCaptureRefreshMs should default to 10000 ms", false});
        checks.push_back({"Live wallpaper startup recapture duration defaults off", "..\\dependencies\\DesktopStub\\ga_config_defaults.inc", defaults, R"rx(LiveWallpaperCaptureStartupRefreshDurationMs", L"0)rx", "LiveWallpaperCaptureStartupRefreshDurationMs should default to 0/off", false});
        checks.push_back({"Live wallpaper pending blocks static fallback only when live wallpaper is requested", "..\\dependencies\\DesktopStub\\ga_wallpaper.inc", wallpaper, R"rx(if \(includeLiveWallpaper && g_liveWallpaperCapturePending\))rx", "live wallpaper startup should defer fallback only when includeLiveWallpaper is true, leaving GetWallpaper(false) working", false});
        checks.push_back({"Live wallpaper screen fallback is opt-in", "..\\dependencies\\DesktopStub\\ga_wallpaper.inc", wallpaper, R"rx(LiveWallpaperCaptureScreenFallbackEnabled)rx", "screen-DC fallback must be opt-in because it can capture the visible desktop", false});

        checks.push_back({"Generated PNG validation checks full PNG structure", "..\\dependencies\\DesktopStub\\ga_generation.inc", generation, R"rx(PngCrc32.*sawIhdr.*sawIdat.*sawIend.*expectedCrc.*PngChunkTypeEquals\(chunkType,\s*"IDAT"\).*PngChunkTypeEquals\(chunkType,\s*"IEND"\))rx", "generated PNG validation must reject truncated or header-only cache files", false});
        checks.push_back({"Generated PNG validation records dimensions", "..\\dependencies\\DesktopStub\\ga_generation.inc", generation, R"rx(TryReadGeneratedPngInfo.*info\.width = width.*info\.height = height.*IsValidGeneratedPngWithDimensions.*expectedWidth.*expectedHeight)rx", "generated PNG validation must expose dimensions so wrong-size tile assets cannot pass as valid", false});
        checks.push_back({"Generated asset cache entries carry expected dimensions", "..\\dependencies\\DesktopStub\\ga_generation.inc", generation, R"rx(GeneratedAssetCacheFile.*expectedWidth.*expectedHeight)rx", "generated asset cache entries must record expected tile dimensions", false});
        checks.push_back({"Generated asset cache rejects dimensionless entries", "..\\dependencies\\DesktopStub\\ga_generation.inc", generation, R"rx(AddGeneratedAssetCacheFile.*expectedWidth <= 0 \|\| expectedHeight <= 0.*files\.push_back\(\{ cacheRelativePath,\s*activePath,\s*expectedWidth,\s*expectedHeight \}\))rx", "generated asset cache entries must not be added without expected dimensions", false});
        checks.push_back({"Generated asset cache presence checks expected dimensions", "..\\dependencies\\DesktopStub\\ga_generation.inc", generation, R"rx(GeneratedAssetCacheFilesPresent.*IsValidGeneratedPngWithDimensions)rx", "generated asset cache restore must reject syntactically valid PNGs that do not match the expected tile dimensions", false});
        checks.push_back({"Startup asset validation checks expected dimensions", "..\\dependencies\\DesktopStub\\ga_generation.inc", generation, R"rx(StartupGeneratedAssetsPresent.*IsValidGeneratedPngWithDimensions\(basePath,\s*t\.w,\s*t\.h\).*ScalePixels\(t\.w,\s*scale\).*ScalePixels\(t\.h,\s*scale\).*IsValidGeneratedPngWithDimensions\(path,\s*asset\.w,\s*asset\.h\))rx", "startup skip validation must reject wrong-size generated assets", false});
        checks.push_back({"Live Tile XML validates expected asset dimensions", "..\\dependencies\\DesktopStub\\ga_live_tile.inc", liveTile, R"rx(LiveTileAssetUriIfValid.*expectedWidth.*expectedHeight.*IsValidGeneratedPngWithDimensions\(fullPath,\s*expectedWidth,\s*expectedHeight\).*asset\.w,\s*asset\.h)rx", "Live Tile XML must not reference wrong-size image assets", false});
        checks.push_back({"AppData VFS Live Tile assets route via ms-appdata:///local/", "..\\dependencies\\DesktopStub\\ga_live_tile.inc", liveTile, R"rx(KnownFolderPathNoPackageRedirection.*KF_FLAG_NO_PACKAGE_REDIRECTION.*IsExeDirSubjectToAppDataVfsRedirection.*MirrorAssetToPackageLocalStateUri.*ms-appdata:///local/.*ResolveLiveTileNotificationAssetUri)rx", "packaged instances under AppData must mirror Live Tile PNGs into LocalState and reference ms-appdata:///local/ so Start can load them across Desktop Bridge VFS redirection", false});
        checks.push_back({"Opt-in FileSystemWriteVirtualization requires Windows 10 1903+", "..\\dependencies\\DesktopStub\\ga_manifest.inc", manifest, R"rx(EffectiveManifestDisableFileSystemWriteVirtualization.*ManifestWindows10BuildAtLeast\(18362\).*desktop6:FileSystemWriteVirtualization.*unvirtualizedResources)rx", "opt-in FileSystemWriteVirtualization=disabled must stay gated to Windows 10 1903+ (Build 18362) and declare unvirtualizedResources", false});
        checks.push_back({"Missing manifest asset diagnostics include square30 and splash", "..\\dependencies\\DesktopStub\\ga_generation.inc", generation, R"rx(CurrentManifestAssetPaths.*info\.square44x44Logo.*info\.square30x30Logo.*info\.square71x71Logo.*info\.square310x310Logo.*info\.splashScreenImage)rx", "missing-asset diagnostics should cover every manifest image slot DesktopStub can generate", false});
        checks.push_back({"Generated PNG validation avoids whole-file cache allocation", "..\\dependencies\\DesktopStub\\ga_generation.inc", generation, R"rx(std::vector<BYTE>\s+png\(static_cast<size_t>\(size\.QuadPart\)\))rx", "generated PNG validation must stream cache files instead of allocating by PNG file size", true});
        checks.push_back({"PNG encoder cache is synchronized", "..\\dependencies\\DesktopStub\\ga_image.inc", image, R"rx(static std::mutex g_pngMutex.*FindPngEncoder\(\).*std::lock_guard<std::mutex> lk\(g_pngMutex\))rx", "PNG encoder CLSID cache must be protected against foreground/pre-cache races", false});
        checks.push_back({"GDI+ release trims idle memory", "..\\dependencies\\DesktopStub\\ga_image.inc", image, R"rx(ReleaseGdiPlus\(\).*GdiplusShutdown\(token\).*released = true.*TrimIdleWorkingSetIfConfigured\(\))rx", "GDI+ shutdown should trim idle memory promptly in low-memory mode", false});
        checks.push_back({"LocalAppDataPath avoids large stack buffers", "..\\dependencies\\DesktopStub\\ga_live_tile.inc", liveTile, R"rx(LocalAppDataPath\(\).*GetEnvironmentVariableW\(L"LOCALAPPDATA",\s*nullptr,\s*0\).*std::vector<wchar_t> buffer)rx", "LocalAppDataPath must not allocate a 32K wchar_t buffer on the stack", false});
        checks.push_back({"RoActivateInstance is guarded against null HSTRING", "..\\dependencies\\DesktopStub\\ga_live_tile.inc", liveTile, R"rx(WindowsCreateString\(classId\.c_str\(\).*if \(SUCCEEDED\(hr\) && className\).*RoActivateInstance\(className,\s*&instance\).*else if \(SUCCEEDED\(hr\)\).*E_POINTER)rx", "RoActivateInstance must not receive a null HSTRING", false});
        checks.push_back({"CRT heap compaction return is checked", "..\\dependencies\\DesktopStub\\ga_logging_core.inc", loggingCore, R"rx(int heapStatus = _heapmin\(\).*heapStatus != 0.*errno)rx", "_heapmin return value should be handled intentionally", false});

        checks.push_back({"Build script no longer has argument-selected targets", "BuildDesktopStub.cmd", buildScript, R"rx(BUILD_BROKER|BUILD_BACKGROUND_TASK|unknown build option|:ParseArgs|:ShowHelp)rx", "BuildDesktopStub.cmd must not restore argument-selected target branches", true});
        checks.push_back({"Live Tile update does not clear the existing tile first", "..\\dependencies\\DesktopStub\\ga_live_tile.inc", liveTileUpdateBare, R"rx(updater\.Clear\s*\()rx", "Live Tile updater must not call Clear before Update because that causes a visible blank tile during refresh", true});
        checks.push_back({"Manifest overwrite is not a persistent default", "..\\dependencies\\DesktopStub\\ga_config_defaults.inc", defaults, R"rx(\{L"Manifest",\s*L"OverwriteExisting")rx", "manifest overwrite must not be recreated as a persistent INI default", true});
        checks.push_back({"Manifest overwrite is not persisted from tray", "..\\dependencies\\DesktopStub\\ga_tray.inc", tray, R"rx(IniWrite\(L"Manifest",\s*L"OverwriteExisting")rx", "tray manifest regeneration must not write a persistent OverwriteExisting key", true});
        checks.push_back({"Provider-specific live wallpaper code was removed", "..\\dependencies\\DesktopStub\\ga_wallpaper.inc", wallpaper, R"rx(LivelyProcess|WallpaperEngineProcess|WindowProcessMatchesLively|WindowProcessMatchesWallpaperEngine|IsLivelyRunning|IsWallpaperEngineRunning|webwallpaper64\.exe|Lively\.Player)rx", "legacy Lively/Wallpaper Engine-specific live wallpaper detection should stay removed; WorkerW detection is the maintained path", true});
        checks.push_back({"Provider-specific live wallpaper settings were removed", "source tree", JoinSource({"..\\dependencies\\DesktopStub\\ga_config_defaults.inc","..\\dependencies\\DesktopStub\\ga_command_line.inc","..\\dependencies\\DesktopStub\\ga_tray.inc","..\\dependencies\\DesktopStub\\ga_tray_helpers.inc","..\\dependencies\\DesktopStub\\ga_tray_menu.inc","..\\dependencies\\DesktopStub\\ga_tray_dispatch.inc","..\\dependencies\\DesktopStub\\ga_ui_strings.inc","..\\dependencies\\DesktopStub\\ga_ui_state.inc"}), R"rx(LiveWallpaperCaptureLively|LiveWallpaperCaptureWallpaperEngine|live-wallpaper-lively|live-wallpaper-wallpaper-engine|LiveWallpaperProviderLively|LiveWallpaperProviderWallpaperEngine)rx", "legacy provider-specific live wallpaper settings/strings/command-line switches should stay removed", true});
        checks.push_back({"Legacy named live wallpaper UI was removed", "source tree", JoinSource({"README.md","..\\dependencies\\DesktopStub\\ga_config_defaults.inc","..\\dependencies\\DesktopStub\\ga_command_line.inc","..\\dependencies\\DesktopStub\\ga_tray.inc","..\\dependencies\\DesktopStub\\ga_tray_helpers.inc","..\\dependencies\\DesktopStub\\ga_tray_menu.inc","..\\dependencies\\DesktopStub\\ga_tray_dispatch.inc","..\\dependencies\\DesktopStub\\ga_ui_strings.inc","..\\dependencies\\DesktopStub\\ga_ui_state.inc","..\\dependencies\\DesktopStub\\ga_wallpaper.inc"}), R"rx(Capture generic WorkerW live wallpaper|Generic live wallpaper|Generic=|LiveWallpaperSnapshot_Generic|LiveWallpaperCaptureGeneric|LiveWallpaperProviderGeneric|live-wallpaper-generic)rx", "after provider-specific live wallpaper capture was removed, the remaining WorkerW detector should be presented as the normal live wallpaper detector", true});

        checks.push_back({"Per-tile policy readers restore the previous thread-local scope", "..\\dependencies\\tile_policy_scope.h", tilePolicyScope,
            R"rx(thread_local const TileDeliveryPolicy* g_currentTileDeliveryPolicy=nullptr.*TryReadTilePolicy.*g_currentTileDeliveryPolicy->Lookup(section,key,value).*previous_(g_currentTileDeliveryPolicy).*g_currentTileDeliveryPolicy=policy.included?&policy:nullptr.*~TilePolicyReadScope(){g_currentTileDeliveryPolicy=previous_;})rx",
            "render settings must use the current tile policy and restore the enclosing policy when a nested render returns", false});
        checks.push_back({"Both typed and string INI reads honor the captured tile policy first", "..\\dependencies\\DesktopStub\\ga_logging_core.inc", loggingCore,
            R"rx(int IniReadI.*TryReadTilePolicy(s ? s : L"", k ? k : L"", value).*ReadIniValueCached(s, k, value).*IsDesktopStubDisplayBoolSetting(s, k).*ParseBoolValue(value, enabled).*ParseIntValue(value, parsed).*std::wstring IniReadS.*TryReadTilePolicy(s ? s : L"", k ? k : L"", out).*return out.*ReadIniValueCached(s, k, out))rx",
            "numeric and boolean per-tile settings must not bypass the scoped policy while strings use it", false});
        checks.push_back({"Per-tile cache preferences use the scoped typed INI readers", "..\\dependencies\\DesktopStub\\ga_generation.inc", generation,
            R"rx(GeneratedAssetCacheEnabled().*IniReadI(L"Settings", L"GeneratedAssetCache", 1).*GeneratedAssetCacheMaxEntries().*IniReadClampedI(L"Settings", L"GeneratedAssetCacheMaxEntries", 32, 0, 4096))rx",
            "per-tile cache enablement and bounds must flow through the same scoped boolean/integer readers as rendered assets", false});
        checks.push_back({"Disabled icon helpers preserve the Desktop fallback and scoped preferences", "..\\dependencies\\DesktopStub\\ga_generation.inc", generation,
            R"rx(ScopedTileFlag.*TryReadTilePolicy(L"Settings", setting, value).*RenderIconForDisabled.*ScopedTileFlag(L"GenerateDesktopIconForDisabledEntries", g_generateDesktopIconForDisabledEntries).*RenderDeleteDisabled.*ScopedTileFlag(L"DeleteDisabledAssets", g_deleteDisabledAssets).*RenderDisabledTileAsset.*LoadEmbeddedDesktopIcon().*RenderDesktopIconAsset(icon.get(), width, height, logicalWidth, logicalHeight))rx",
            "scoped icon/deletion preferences must preserve the full-canvas legacy Desktop icon fallback", false});
        checks.push_back({"Separate Registration generation stays within its owned tile root", "..\\dependencies\\DesktopStub\\ga_generation.inc", generation,
            R"rx(const bool separateRegistration = TileSnapshotUsesSeparateRegistration(contentScope.snapshot).*if (separateRegistration).*BuildTileRegistrationTarget(contentScope.snapshot.policy.owner.*PrepareTileRegistrationPackage(registrationTarget, false, registrationError).*if (!renderOnly) exeDir = registrationTarget.root;)rx",
            "background static rendering must use the configured tile's owned output root without silently performing explicit setup", false});
        checks.push_back({"Static gallery generation preserves immutable receipt fields", "..\\dependencies\\DesktopStub\\ga_generation.inc", generation,
            R"rx(if (!useLiveTileUpdateForThisRun).*contentScope.snapshot.nativeQueue = false.*if (!contentScope.snapshot.galleryFrame).*contentScope.snapshot.nativeQueueTag.clear().*contentScope.snapshot.nativeQueueReset = false;)rx",
            "static gallery delivery must preserve its tag/reset receipt for the late stale-frame validation", false});
        checks.push_back({"Registration package identities and cache ownership include the current user", "per-tile Registration sources", tileRegistration + "\n" + tileRegistrationModel,
            R"rx(CurrentTileRegistrationUserScope.*CurrentUserIdentity(sid).*StableIdentityHash(sid,cached).*TileRegistrationOwnerText.*target.userScope.*target.profileScope.*target.tileScope.*TileRegistrationTargetPathsValid.*target.userScope != CurrentTileRegistrationUserScope().*profileHash != target.profileScope.*tileHash != target.tileScope.*IdentityName(const std::wstring& user.*ScopeKey(user).*ScopeKey(profile).*ScopeKey(tile))rx",
            "independent package identities and owned cache validation must distinguish Windows users, profile identities, and tile IDs", false});
        checks.push_back({"Background Registration cannot create an unowned package cache", "..\\dependencies\\DesktopStub\\ga_tile_registration.inc", tileRegistration,
            R"rx(PrepareTileRegistrationPackage.*if (!explicitSetup).*return false.*EnsureDirectoryTreeExists(target.root).*if (explicitSetup && !TileRegistrationWriteText(target.root.*registration.authorized.*TileRegistrationOwnerText(target)))rx",
            "new static package ownership and setup authorization must require the explicit per-tile setup choice", false});
        checks.push_back({"Registration deployment validates ownership and explicit authorization", "..\\dependencies\\DesktopStub\\ga_tile_registration.inc", tileRegistration,
            R"rx(RegisterTileRegistrationPackage.*if (!TileRegistrationOwnedSetup(target,error)) return false;.*if (!explicitSetup && GetFileAttributesW(receipt.c_str()) == INVALID_FILE_ATTRIBUTES).*registration.authorized.*authorization != TileRegistrationOwnerText(target).*return false.*if(!ResolveTileRegistrationDeploymentFile(target,deployment,error))return false;.*RegisterAppxManifest(deployment.path,error).*TileRegistrationWriteText(receipt,target.packageVersion))rx",
            "background package deployment must require matching ownership plus prior setup authorization or a successful published receipt", false});

        checks.push_back({"Legacy notification callers route through the selected backend", "notification adapter wiring", uiSources,
            R"rx(#include "ga_notifications.inc".*void NotifyTrayBalloon.*DispatchUserNotification(L"application", title, msg, icon, force))rx",
            "existing notification call sites must retain their gates while using the configurable shared transport", false});
        checks.push_back({"Notification master and inert modes cannot be bypassed", "notification adapter", notifications,
            R"rx(static bool NotificationAllowed(bool force).*if (g_commandLine.renderOnly || g_commandLine.configureOnly) return false;.*return g_notificationsEnabled.load();)rx",
            "even forced notification calls must honor the master switch and remain inert during render/configuration-only validation", false});
        checks.push_back({"Classic balloons snapshot tray identity before shell delivery", "notification adapter", notifications,
            R"rx(static bool NotificationBalloon.*NOTIFYICONDATAW nid{};.*std::lock_guard<std::mutex> lock(g_trayMutex);.*if ((!force && !g_tray) || !g_nid.hWnd) return false;.*nid = g_nid;.*}.*aip::ShowTrayBalloon(nid, title, message, icon)rx",
            "the Windows 7 balloon route must copy the current tray identity under its mutex and release the lock before shell delivery", false});
        checks.push_back({"Notification API selection uses existing identity and configurable fallback", "notification adapter and policy", notifications + "\n" + notificationPolicy,
            R"rx(ConfiguredNotificationApi().*ParseApi(IniReadS(L"Settings", L"NotificationApi", L"Auto")).*NotificationExistingIdentity().*DispatchUserNotification.*NotificationToast.*NotificationBalloon.*EffectiveApi(Api requested, bool existingIdentity).*requested != Api::Balloon && existingIdentity ? Api::Toast : Api::Balloon)rx",
            "Auto/Toast must use an existing packaged identity and preserve explicit classic balloons without creating package state", false});
        checks.push_back({"Toast progress updates one operation with sequence and terminal replacement", "notification adapter", notifications,
            R"rx(const auto tag = aip::notifications::StableId(key);.*const auto group = options&&!options->group.empty()?options->group:NotificationGroup();.*data.SequenceNumber(progress->sequence);.*data.Values().Insert(L"progressValue".*if (!progress->first && !progress->finished && toastStarted).*notifier.Update(data, tag, group).*NotificationNotFound.*ProgressXml(title).*MessageXml(title, message).*toast.Tag(tag); toast.Group(group);.*notifier.Show(toast))rx",
            "bulk pin progress must update the same toast identity and finish with a replacement message rather than creating a popup per tile", false});
        checks.push_back({"Notification category switches and rate limits stay at the adapter boundary", "notification adapter", notifications,
            R"rx(NotifyUserOperation.*NotificationAllowed(force).*NotifyOnOperations.*NotifyOperationProgress.*NotificationAllowed(false).*NotifyOnPinProgress.*NotificationProgressIntervalMs.*g_notificationProgress.Next.*3000)rx",
            "operation/progress gates and the slower classic-balloon limit must apply before transport dispatch", false});
        checks.push_back({"Source notices report transitions instead of each poll", "source notification state", sourceNotificationState,
            R"rx(SourceNotice Observe(SourceState state).*SourceState::Pending.*SourceNotice::None.*SourceState::Unconfigured.*failed_ = false.*SourceState::Failed.*if (failed_) return SourceNotice::None;.*failed_ = true; return SourceNotice::Failed;.*if (!failed_) return SourceNotice::None;.*failed_ = false; return SourceNotice::Recovered;)rx",
            "pending/setup states and repeated failures must remain quiet; one recovery may follow an actual failure", false});
        checks.push_back({"Tile source notices use completed results and configurable safe wording", "independent provider host", tileInstanceRuntime,
            R"rx(NotifyTileSourceTransition.*notificationTransitions.Observe(current).*NotifySourceErrors.*IniReadS(L"Strings",failed?L"NotificationSourceFailed":L"NotificationSourceRecovered".*NotificationSubjectText(failed?L"NotificationSourceFailedMessage":L"NotificationSourceRecoveredMessage".*DispatchUserNotification(L"source-".*state.rss->Read(settings,&completed).*state.prayer->Read(tile.configuration.prayer,&completed))rx",
            "source failures must come from completed provider results and use safe subject-only notifications without raw account or URL diagnostics", false});
        checks.push_back({"Configurable notification subjects use literal substitution", "UI wording helper", uiWording,
            R"rx(NotificationSubjectText.*IniReadS(L"Strings",key,fallback).*result.find(L"%s",offset).*result.replace(offset,2,subject))rx",
            "new message templates must substitute subjects as data instead of interpreting configurable printf directives", false});
        checks.push_back({"Source reminder tokens use literal substitution", "source alert adapter", ReadSource("..\\dependencies\\DesktopStub\\ga_source_alert_runtime.inc"),
            R"rx(SourceAlertReplace.*text.find(token,at).*text.replace(at,token.size(),value).*ObserveRssTileAlerts.*SourceAlertReplace(text,L"%count%".*SourceAlertReplace(text,L"%tile%".*format(title),format(message).*PrayerNotificationText.*%event%.*%minutes%.*%time%.*%city%.*%country%.*%tile%.*SourceAlertReplace(text,entry.first,entry.second))rx",
            "source reminders must replace named fields as data without interpreting configurable strings as printf formats", false});
        checks.push_back({"All three Prayer phases use the same safe formatter", "source alert adapter", ReadSource("..\\dependencies\\DesktopStub\\ga_source_alert_runtime.inc"),
            R"rx(ObservePrayerTileAlerts.*PrayerNotificationText(upcoming?settings.upcomingTitle:settings.atTimeTitle.*PrayerNotificationText(upcoming?settings.upcomingBody:settings.atTimeBody.*PrayerNotificationText(settings.currentTitle.*PrayerNotificationText(settings.currentBody)rx",
            "upcoming, at-time and current-status text must pass their per-tile templates through literal token substitution", false});
        checks.push_back({"Google setup strings use the configurable shared reader", "Google setup UI", ReadSource("..\\dependencies\\DesktopStub\\ga_google_calendar_setup.inc"),
            R"rx(namespace google_calendar_setup.*Text(const wchar_t* key,const wchar_t* fallback).*IniReadS(L"Strings",key,fallback))rx",
            "Google setup Text(key,fallback) must stay backed by the Strings INI section", false});
        checks.push_back({"Kuro setup strings use the configurable shared reader", "Kuro setup UI", ReadSource("..\\dependencies\\DesktopStub\\ga_kuro_signin.inc"),
            R"rx(namespace kuro_signin.*Text(const wchar_t* key,const wchar_t* fallback).*IniReadS(L"Strings",key,fallback))rx",
            "Kuro setup Text(key,fallback) must stay backed by the Strings INI section", false});
        checks.push_back({"Gmail setup strings use the configurable shared reader","Gmail setup UI",ReadSource("..\\dependencies\\DesktopStub\\ga_gmail_setup.inc"),
            R"rx(namespace gmail_setup.*Text(const wchar_t* key,const wchar_t* fallback).*IniReadS(L"Strings",key,fallback))rx",
            "Gmail setup Text(key,fallback) must stay backed by the Strings INI section",false});
        checks.push_back({"Settings window strings use the scoped configurable reader", "native settings UI", settingsWindow,
            R"rx(namespace desktop_settings.*Text(const wchar_t* key,const wchar_t* fallback).*IniReadS(L"Strings",key,fallback))rx",
            "SettingsWindow wording must use its scoped Text reader backed by the Strings INI section", false});
        checks.push_back({"Native settings presenter is included after tray command dispatch", "tray composition", trayWrapper,
            R"rx(#include "ga_tray_dispatch.inc".*#include "ga_settings_window.inc")rx",
            "the settings presenter must reuse the established command dispatcher rather than inventing independent settings writes", false});
        checks.push_back({"Shared input dialog preserves configurable titles and prompts", "runtime and text input dialog", runtime+"\n"+textInputDialog,
            R"rx(#include "ga_text_input_dialog.inc".*INT_PTR ShowTextInputDialog.*UiLiteralText(title.empty()?g_ui.renameDialogTitle:title,true).*UiLiteralText(prompt.empty()?caption:prompt,true).*TextInputDialogTemplate(caption,question,password).*DialogBoxIndirectParamW)rx",
            "the native input presenter must remain behind ShowTextInputDialog and preserve configurable wording and password mode", false});
        checks.push_back({"Confirmation foreground payload carries a profile and dedicated inert body action", "confirmation payload", SliceSource(confirmationPolicy,"inline std::wstring XMLConfirmationXml", "} }"),
            R"rx(ConfirmationProfilePrefix(profile).*argument(L"--notification-review").*activationType=\\\"foreground\\\".*argument(L"confirm="+token+L"&choice=yes").*activationType=\\\"foreground\\\".*argument(L"confirm="+token+L"&choice=no"))rx",
            "confirmation buttons must retain profile-scoped random choices while a body click uses only the dedicated inert review marker", false});
        checks.push_back({"Foreground confirmation dispatch precedes general command-line parsing", "application entry", SliceSource(app,"int WINAPI wWinMain", "g_iniPath = sidecarPaths.configPath;"),
            R"rx(HandleNotificationConfirmationLaunch(captureArguments).*if(notificationResult>=0)return notificationResult;.*ParseCommandLineOptions())rx",
            "toast choices must exit through their reserved endpoint before positional wallpaper, INI mutation or normal resident startup", false});
        checks.push_back({"Cold confirmation initializes renamed executable scope before IPC", "confirmation launch endpoint", SliceSource(app,"static int HandleNotificationConfirmationLaunch", "static bool TryGetAlreadyRunningRequest"),
            R"rx(ParseConfirmationLaunch(arguments,launch,recognized).*if(!recognized)return -1;if(!valid)return 2;if(launch.review)return 0;.*TryBuildSidecarPathsFromExecutable.*g_exePath=paths.exePath;.*ConfigureSingleInstanceIdentity.*FindWindowW.*NOTIFICATION_CONFIRMATION_COPY_DATA.*launch.action.size().*SendMessageTimeoutW.*return 0;)rx",
            "the one-shot confirmation endpoint must scope the current executable/profile, send only the bounded action, and exit without starting a resident", false});
        checks.push_back({"Native confirmation callback only queues action arguments", "native confirmation callback", SliceSource(confirmationAdapter,"record.activated=record.toast.Activated", "record.dismissed=record.toast.Dismissed"),
            R"rx(Activated.*noexcept.*ToastActivatedEventArgs.*QueueUserConfirmationAction)rx",
            "native toast activation must marshal a decision to the resident UI queue, never execute a continuation on the notification thread", false});
        checks.push_back({"Confirmation UI drain requires a live profile-bound resolution", "confirmation UI drain", SliceSource(confirmationAdapter,"static void DrainUserConfirmations()", "static bool ConfirmUserOperation"),
            R"rx(UserConfirmationProfile().*ParseConfirmationAction(arguments,action).*g_confirmations.Resolve(action.token,action.choice,profile,GetTickCount64()).*if(resolved->approved)approved=std::move(callback->second);.*g_confirmationCallbacks.erase(callback).*if(approved&&g_running.load())approved();)rx",
            "only a consumed live registry resolution may invoke a Yes continuation; replayed, expired, foreign-profile and No actions must not execute it", false});
        checks.push_back({"Calendar setup notes remain separate from visible Calendar contents", "Calendar source composition", SliceSource(tileInstanceRuntime,"frame.clockSource=tile.type==TileInstanceType::Clock", "case TileInstanceType::Wuwa"),
            R"rx(if(frame.calendarSource)frame.sourceDiagnostic=view.status;.*frame.text={frame.clockSource?view.time:view.weekday+L" "+view.dayNumber,frame.clockSource?view.location:L"",view.date};.*frame.detailRows.push_back)rx",
            "setup/loading/empty-source notes belong in diagnostics; a normal Calendar snapshot must keep secondary text empty instead of rendering source status onto its date face", false});
        checks.push_back({"Tile contents displays Calendar source diagnostics explicitly", "tile status dialog", SliceSource(tileStatus,"static std::wstring BuildTileStatusTextWithLabels", "static TileStatusLabels ReadTileStatusLabels"),
            R"rx(if(!frame.sourceDiagnostic.empty()).*IniReadS(L"Strings",L"TileSourceDiagnostic",L"Source note").*frame.sourceDiagnostic)rx",
            "source diagnostics must remain accessible in Tile contents with a configurable label rather than being silently lost", false});
        checks.push_back({"All-calendars mode is validated persisted configuration and invalidates source cache", "Google Calendar model", googleCalendarModel,
            R"rx({L"AllCalendars",L"0"}.*if(lower==L"allcalendars").*if(boolean==L"1".*value=L"1";.*else if(boolean==L"0".*value=L"0";.*ReadConfiguration.*else if(key==L"AllCalendars")c.allCalendars=value==L"1";.*ConfigurationKey.*std::to_wstring(c.allCalendars))rx",
            "GoogleCalendar.AllCalendars must validate as a boolean, be read into the configuration, and change the source identity when toggled", false});
        checks.push_back({"Google Calendar picker uses the tested All/individual selection contract", "Google setup picker", googleCalendarSetup,
            R"rx(PopulateChoices.*GoogleCalendarAllCalendars.*PickerSelection(state->configuration.allCalendars,state->configuration.calendarId,state->choices).*SaveSelected.*PickerSettings.*Save(state,selection,error))rx",
            "the modeless picker must use the shared row-offset/save contract so All does not overwrite CalendarId or select a shifted individual row", false});
        checks.push_back({"Notification transport tests replace both operating system APIs", "notification behavioral fixture", ReadSource("..\\tools\\NotificationPolicyTests.cpp"),
            R"rx(DESKTOPSTUB_TEST_NOTIFICATION_IDENTITY.*DESKTOPSTUB_TEST_NOTIFICATION_BALLOON.*DESKTOPSTUB_TEST_NOTIFICATION_TOAST.*ga_notifications.inc)rx",
            "notification behavior regressions must run the real adapter with injected transports instead of displaying notifications", false});

        const std::vector<std::string> uiStringKeys = ExtractUiStringDefaultKeys(defaults);

        if (listChecks)
        {
            std::cout << "DesktopStub source regression guardrails:\n";
            for (const auto& check : checks)
                std::cout << "- " << check.name << "\n";
            for (const auto& key : uiStringKeys)
                std::cout << "- UI string default/load/format wiring: " << key << "\n";
            return 0;
        }

        std::cout << "Running DesktopStub maintainer source regression checks...\n";
        std::cout << "This checks source guardrails only; it does not build or launch the app.\n";

        for (const auto& check : checks)
            AssertCheck(check);

        AssertNotContainsAny(
            "Forced notices cannot bypass the notification master switch",
            "notification admission helper",
            SliceSource(notifications,"static bool NotificationAllowed","static bool NotificationBalloon"),
            {"force ||", "|| force", "if (force) return true", "if(force)return true"},
            "force is a visibility/category override only; the master notification setting must always win");
        AssertContainsAll(
            "Notification and source transition behavioral regressions remain wired",
            "private notification and provider fixtures",
            ReadSource("..\\tools\\NotificationPolicyTests.cpp")+"\n"+ReadSource("tools\\TileInstanceRuntimeHostTests.inc"),
            {"master off also suppresses forced warnings", "offline render/configure mode suppresses even forced notices",
                "SourceTransitions source", "repeated failures and intervening pending work cannot create a notification storm",
                "notification subject formatting treats configurable text as data"},
            "source/backend regression coverage must retain master-off, inert-validation, non-spam and safe-wording assertions");

        const auto confirmationEndpoint=SliceSource(app,"static int HandleNotificationConfirmationLaunch", "static bool TryGetAlreadyRunningRequest");
        AssertNotContainsAny(
            "Cold confirmation endpoint cannot create files, settings or another resident",
            "one-shot notification launch endpoint",confirmationEndpoint,
            {"EnsureIni", "EnsureAppxManifest", "EnsureSingleInstance", "IniWrite(", "WriteIni", "MutateDesktopStubIni", "CreateWindow", "CreateProcess",
                "ShellExecute", "RegisterAppxManifest", "QueueGenerate", "Generate(", "SetStartup", "SignalExistingInstance"},
            "a valid, stale or malformed confirmation launch may only locate the existing profile resident and forward the strict decision; it must not enter normal startup, file creation or settings mutation");
        AssertContainsAll(
            "Confirmation launch parser reserves its marker without claiming ordinary profile values",
            "reserved confirmation argument parser",SliceSource(confirmationPolicy,"inline bool ParseConfirmationLaunch", "inline std::wstring ConfirmationProfilePrefix"),
            {"const bool legacyReview=", "args.size()==2", "args.size()==3", "L\"-ToastActivated\"", "L\"--notification-review\"",
                "if(args[i]==L\"--ini\"&&i+1<args.size()){++i;continue;}", "ParseConfirmationAction(arg,action)", "if(actionSeen)return false;"},
            "legacy bare review must be isolated, INI values must not become actions, and every button action must pass the exact nonce/choice parser");
        AssertContainsAll(
            "Native foreground callbacks strip only a matching profile before queueing",
            "confirmation callback admission",SliceSource(confirmationAdapter,"static void QueueUserConfirmationAction", "struct NativeUserConfirmation"),
            {"ParseConfirmationAction(action,parsed)", "arguments.size()>33000", "CommandLineToArgvW", "ParseConfirmationLaunch(values,launch,recognized)",
                "launch.review", "profile!=UserConfirmationProfile()", "g_confirmationActions.size()>=64", "g_confirmationActions.push_back(action)"},
            "wrapped foreground arguments must remain bounded, strictly parsed and profile-matched before joining the resident decision queue");
        const auto confirmationIpc=SliceSource(app,"if(data&&data->dwData==NOTIFICATION_CONFIRMATION_COPY_DATA)", "if(data&&data->dwData==TILE_ACTIVATION_NOTICE_COPY_DATA)");
        AssertContainsAll(
            "Confirmation IPC accepts only a bounded terminated strict decision",
            "resident confirmation COPYDATA handler",confirmationIpc,
            {"data->cbData>53*sizeof(wchar_t)", "data->cbData%sizeof(wchar_t)", "text[count-1]!=L'\\0'", "ParseConfirmationAction(action,parsed)",
                "QueueUserConfirmationAction(action);return TRUE;"},
            "cross-process toast replies must carry only the bounded exact token/choice message and run continuations later on the UI queue");
        AssertNotContainsAny(
            "Confirmation IPC never approves while SendMessage is active",
            "resident confirmation COPYDATA handler",confirmationIpc,
            {"DrainUserConfirmations(", "approved(", "accepted(", "g_confirmations.Resolve", "Generate(", "RegisterAppxManifest"},
            "synchronous COPYDATA delivery must queue only; approval, COM and configuration work belong after SendMessage has unwound");
        AssertContainsAll(
            "Native settings applies captured commands through existing guarded dispatchers",
            "native settings apply boundary",SliceSource(settingsWindow,"static void Apply(", "static void Activate("),
            {"RevisionMatches(s)", "DesktopStubIniMutationGuard>(s->profile", "!lease->IsLocked()||!RevisionMatches(s)",
                "RegistryScope registry", "RegisterTileInstanceCommand(command)", "DispatchTileInstanceCommand(g_hwnd,id)",
                "DispatchTrayCommand(g_hwnd,node.global)"},
            "the property window must retain revision checks and the shared typed/global command paths rather than create a parallel configuration engine");
        AssertNotContainsAny(
            "Calendar visible-text adapter does not expose source diagnostics",
            "size-specific visible tile text",SliceSource(tileStatus,"static std::wstring TileSnapshotVisibleText", "static std::wstring BuildTileStatusTextWithLabels"),
            {"sourceDiagnostic", "TileSourceDiagnostic", "Source note"},
            "source notes are diagnostic information, not part of the size-specific visible Calendar text contract");
        AssertNotContainsAny(
            "Calendar source status is not assigned to its ordinary secondary text",
            "successful Calendar snapshot",SliceSource(tileInstanceRuntime,"frame.clockSource=tile.type==TileInstanceType::Clock", "case TileInstanceType::Wuwa"),
            {"frame.clockSource?view.location:view.status", "frame.text.secondary=view.status", "frame.text.secondary = view.status"},
            "Calendar setup/loading/no-events status must remain in sourceDiagnostic instead of leaking onto a normal Calendar tile face");
        const auto googleChoiceBinding=SliceSource(googleCalendarSetup,"static std::wstring AccountKey", "static void EmptyChoices");
        AssertContainsAll(
            "Loaded Google calendar choices are bound to the account grant",
            "Google picker account binding",googleChoiceBinding,{"configuration.ownerKey", "configuration.clientId", "configuration.clientSecret", "configuration.refreshTokenProtected"},
            "loaded picker rows must retain their Windows/profile/tile and OAuth grant binding");
        AssertNotContainsAny(
            "Switching All versus one Google calendar does not discard account choices",
            "Google picker account binding",googleChoiceBinding,{"allCalendars", "calendarId"},
            "the full configuration fingerprint may include selection state, but account-bound picker rows must survive a selection-only save");

        AssertNotContainsAny(
            "DesktopStub tray dispatch checks direct INI writes",
            "..\\dependencies\\DesktopStub\\ga_tray_dispatch.inc",
            trayDispatch,
            {"\n        IniWrite(", "\n            IniWrite(", "\n                IniWrite(", "\n    IniWrite("},
            "tray command handlers must not log or proceed after unchecked INI write failures");

        AssertContainsAll(
            "Runtime sidecar file names are product-scoped",
            "Live Tile runtime sources",
            manifest + "\n" + liveTile + "\n" + brokerApp + "\n" + backgroundTask + "\n" + wallpaper,
            {
                "ProductRuntimeBaseName()",
                "ProductRuntimeFileName(const wchar_t* suffix)",
                "ProductRuntimeFilePath(const wchar_t* suffix)",
                "ProductRuntimeFilePath(L\".livetile.pending.xml\")",
                "ProductRuntimeFilePath(L\".livetile.clear\")",
                "ProductRuntimeFilePath(L\".appxactivation.log\")",
                "GetLiveWallpaperSnapshotDirectory()",
                "std::wstring productBase = g_exePath;",
                "const std::wstring suffix = L\"LiveTileBroker\"",
                "const std::wstring suffix = L\"LiveTileTask\""
            },
            "Live Tile pending XML, clear flags, activation traces, and temp wallpaper snapshots must be derived from the product/runtime base name instead of hard-coded DesktopStub file names");
        AssertNotContainsAny(
            "Runtime sidecar files do not hard-code DesktopStub",
            "Live Tile runtime sources",
            liveTile + "\n" + brokerApp + "\n" + backgroundTask,
            {"DesktopStub.livetile", "DesktopStub.appxactivation"},
            "Live Tile runtime sidecar file names must not be hard-coded to DesktopStub");
        AssertContainsAll(
            "Generated manifest identity strips generic AppxStub suffix",
            "..\\dependencies\\DesktopStub\\ga_manifest.inc",
            manifest,
            {
                "constexpr const wchar_t* appxStubSuffix = L\"AppxStub\";",
                "IEquals(base.substr(base.size() - appxStubSuffixLen), appxStubSuffix)",
                "base.resize(base.size() - appxStubSuffixLen);"
            },
            "generated manifest identity detection must strip any copied project AppxStub suffix, not only DesktopStubAppxStub");
        AssertContainsAll(
            "Manifest defaults support product tokens",
            "manifest/default sources",
            manifest + "\n" + defaults,
            {
                "ExpandManifestSettingTokens",
                "L\"{ProductRuntimeBaseName}\"",
                "L\"{ProductManifestToken}\"",
                "L\"ManifestLiveTileBrokerExecutable\"",
                "L\"{ProductRuntimeBaseName}LiveTileBroker.exe\"",
                "L\"ManifestLiveTileBrokerEntryPoint\"",
                "L\"{ProductManifestToken}.LiveTileBroker.App\""
            },
            "manifest defaults should use product tokens so copied baseline projects do not inherit DesktopStub package helper identities");
        AssertContainsAll(
            "Single-instance identity is product-scoped",
            "..\\dependencies\\DesktopStub\\ga_app.inc",
            app,
            {
                "std::wstring productBase = SanitizeManifestToken(ProductRuntimeBaseName(), L\"DesktopStub\");",
                "aip::BuildPathScopedInstanceIdentity(",
                "productBase + L\".RestoreRunningInstance\"",
                "g_singleInstanceMutexName = std::move(identity.mutexName);",
                "g_singleInstanceMessageName = std::move(identity.messageName);"
            },
            "single-instance mutex/message names should include the product base so copied baseline projects do not share identity prefixes");
        AssertContainsAll(
            "Product-scoped single-instance policy is enforced",
            "..\\dependencies\\DesktopStub\\ga_app.inc",
            app,
            {
                "std::wstring productBase = SanitizeManifestToken(ProductRuntimeBaseName(), L\"DesktopStub\");"
            },
            "copied baseline projects must remain product-scoped even when an explicit --ini is shared");
        AssertContainsAll(
            "DesktopStub uses bounded shared INI write waits",
            "INI write sources",
            desktopStub + "\n" + defaults + "\n" + core,
            {
                "g_iniWriteLockWaitMs",
                "L\"IniWriteLockWaitMs\", L\"5000\"",
                "CurrentIniWriteLockWaitMs()",
                "DesktopStubIniMutationGuard(g_iniPath, waitMs)",
                "sharedLock_(profilePath, waitMs)",
                "WriteIniValueWithWait"
            },
            "DesktopStub INI writes should use the shared bounded mutex wait so tray/CLI writes cannot hang forever on a wedged writer");
        AssertContainsAll(
            "DesktopStub consumes the shared Startup shortcut lifecycle",
            "DesktopStub startup sources",
            desktopStub + "\n" + buildScript + "\n" + core + "\n" + startupShortcut,
            {
                "#include \"..\\dependencies\\startup_shortcut.inc\"",
                "uuid.lib",
                "FOLDERID_Startup",
                "DesktopStubStartupShortcutSpec()",
                "spec.identityPath = configPath;",
                "spec.arguments = L\"--ini \" + aip::QuoteCommandLineArg(configPath);",
                "aip::SetStartupShortcutDesired(",
                "aip::QueryStartupShortcutInstalled("
            },
            "DesktopStub must use the profile-scoped shared ShellLink helper and link the ShellLink GUID library");
        AssertNotContainsAny(
            "DesktopStub Startup integration avoids forbidden launch stores",
            "DesktopStub startup sources",
            desktopStub + "\n" + core + "\n" + commandLine + "\n" + tray,
            {
                "HKEY_CURRENT_USER\\\\Software\\\\Microsoft\\\\Windows\\\\CurrentVersion\\\\Run",
                "CurrentVersion\\\\Run",
                "schtasks",
                "TaskScheduler"
            },
            "DesktopStub startup must use only the current user's shell:startup folder, never Run registry or Task Scheduler state");
        AssertContainsAll(
            "DesktopStub Startup setting is consistent across defaults, CLI, and tray",
            "DesktopStub configuration surfaces",
            defaults + "\n" + commandLine + "\n" + tray,
            {
                "{L\"Settings\", L\"RunAtStartup\", L\"0\"}",
                "--startup | --no-startup",
                "IEquals(arg, L\"--startup\")",
                "IEquals(arg, L\"--no-startup\")",
                "Settings.RunAtStartup expects a true/false value.",
                "ID_RUN_AT_STARTUP",
                "QueryDesktopStubStartupShortcutInstalled(installed, error)",
                "PersistDesktopStubStartupPreference(desired, error)"
            },
            "DesktopStub must expose one typed RunAtStartup preference through its INI, command line, and tray menu");
        AssertContainsAll(
            "DesktopStub command-line settings commit as one transaction",
            "DesktopStub command-line/INI sources",
            commandLine + "\n" + core,
            {
                "if (g_commandLine.settings.empty() && g_commandLine.presetName.empty())",
                "FindDesktopStubStartupPreference(",
                "CommitDesktopStubStartupIniState(",
                "aip::CommitStartupShortcutIniState(",
                "auto mutateSettings =",
                "MutateDesktopStubIniWithWait(",
                "for (const auto& entry : g_commandLine.settings)"
            },
            "DesktopStub must preflight and commit the full settings batch once through the shared crash-consistent Startup/INI transaction");
        AssertContainsAll(
            "DesktopStub shared Startup transaction is direction-safe and lock-coupled",
            "..\\dependencies\\startup_shortcut.inc",
            startupShortcut,
            {
                "CommitStartupShortcutIniState(",
                "IniWriteMutexGuard iniLock",
                "ExecuteCrashConsistentLaunchConfigState("
            },
            "DesktopStub Startup changes must hold the shared INI lock and use direction-safe commit ordering");
        AssertNotContainsAny(
            "DesktopStub command-line settings do not write entries independently",
            "ApplyCommandLinePersistentSettings",
            SliceSource(
                commandLine,
                "static bool ApplyCommandLinePersistentSettings()",
                "static bool CommandLineShouldShowHelp()"),
            {
                "WriteIniValue(entry.section.c_str(), entry.key.c_str(), entry.value.c_str())",
                "IniWrite(entry.section.c_str(), entry.key.c_str(), entry.value.c_str())"
            },
            "a multi-setting command must not persist an arbitrary prefix through one write per entry");
        AssertContainsAll(
            "DesktopStub reconciles Startup after launch and settings reload",
            "DesktopStub application sources",
            app,
            {
                "ReconcileDesktopStubStartupShortcutFromConfig(startupError)",
                "ReconcileDesktopStubStartupShortcutFromConfig(startupShortcutError)",
                "Could not synchronize the shell:startup shortcut"
            },
            "resident DesktopStub instances must repair the effective profile's shortcut after startup and settings reload");
        AssertContainsAll(
            "DesktopStub smoke covers Startup help and invalid values without mutation",
            "..\\.github\\tools\\RepoTools.cs",
            repoTools,
            {
                "\"--help\", \"--ini\", helpIni, \"--startup\"",
                "DesktopStub --help did not expose the Startup setting.",
                "AssertFileDoesNotExist(helpIni, \"DesktopStub --help must be side-effect-free\")",
                "\"Settings.RunAtStartup=maybe\"",
                "DesktopStub invalid Startup boolean",
                "AssertFileDoesNotExist(invalidStartupIni"
            },
            "Windows smoke must prove that Startup appears in help and invalid typed values fail before creating the INI or touching Startup");
        AssertContainsAll(
            "DesktopStub generates a canonical RSS content profile",
            "DesktopStub defaults",
            defaults,
            {
                "{L\"Settings\", L\"ContentSource\", L\"Wallpaper\"}",
                "{L\"RssFeed\", L\"FeedUrl\", L\"\"}",
                "{L\"RssFeed\", L\"UserAgent\", L\"Mozilla/5.0 (Windows NT; DesktopStub RSS Live Tile)\"}",
                "{L\"RssFeed\", L\"UpdateIntervalSeconds\", L\"900\"}",
                "{L\"RssFeed\", L\"MaxItems\", L\"5\"}",
                "{L\"RssFeed\", L\"HttpTimeoutSeconds\", L\"20\"}",
                "{L\"RssFeed\", L\"MaxFeedBytes\", L\"2097152\"}",
                "lines.push_back(L\"[RssFeed]\")",
                "IEquals(d.section, L\"RssFeed\")"
            },
            "new profiles must expose every RSS setting instead of relying on hidden read-time fallbacks");
        AssertContainsAll(
            "DesktopStub RSS settings have one typed CLI contract",
            "DesktopStub command line",
            commandLine,
            {
                "NormalizeDesktopStubTypedSetting(",
                "Settings.ContentSource expects Wallpaper or RssFeed.",
                "ValidateRssFeedUrlSetting(",
                "ValidateRssFeedUserAgentSetting(",
                "RssFeedIntegerRange(",
                "ValidateDesktopStubContentProfile(true, g_commandLine.applyError)",
                "Invalid content-source configuration:",
                "L\"--content-source\"",
                "AddCommandLineIniSetting(L\"Content\", L\"Enabled\", L\"0\");",
                "L\"--rss-feed-url\"",
                "L\"--rss-user-agent\"",
                "L\"--rss-update-interval\"",
                "L\"--rss-max-items\"",
                "L\"--rss-http-timeout\"",
                "L\"--rss-max-feed-bytes\""
            },
            "generic --set, dedicated aliases, and direct INI startup validation must share strict URL, enum, string, and range rules");
        AssertContainsAll(
            "DesktopStub tray exposes the complete RSS profile",
            "DesktopStub tray sources",
            tray,
            {
                "ID_CONTENT_SOURCE_WALLPAPER",
                "ID_CONTENT_SOURCE_RSS_FEED",
                "ID_RSS_FEED_URL",
                "ID_RSS_FEED_USER_AGENT",
                "ID_RSS_FEED_UPDATE_INTERVAL",
                "ID_RSS_FEED_MAX_ITEMS",
                "ID_RSS_FEED_HTTP_TIMEOUT",
                "ID_RSS_FEED_MAX_FEED_BYTES",
                "ValidateConfiguredRssSettingsForContentSource(",
                "g_ui.trayQuickLayoutsTitle",
                "contentPresetSwitchPrompt",
                "DESKTOPSTUB_CONTENT_MESSAGEBOX(",
                "PromptRssFeedStringSetting(",
                "CycleRssFeedIntPreset(",
                "WakePollThread()"
            },
            "the tray must configure the same source, URL, user-agent, interval, item, timeout, and response-cap values as INI and CLI");
        AssertContainsAll(
            "Legacy source presets preserve the layered profile transparently",
            "tray/menu/runtime content sources",
            tray + "\n" + defaults + "\n" + contentRuntimeTests + "\n" + commandLine,
            {
                "Switching to a legacy preset turns off layered content.",
                "Numbered entries stay saved and can be re-enabled later.",
                "RSS / Atom over wallpaper",
                "legacy preset warns before disabling layered content and leaves it unchanged when declined",
                "accepted legacy preset disables layered content while retaining its saved entries",
                "AddCommandLineIniSetting(L\"Content\", L\"Enabled\", L\"0\");"
            },
            "legacy RSS and wallpaper presets must be explicit about their wallpaper background and the reversible switch away from numbered content");
        AssertContainsAll(
            "DesktopStub reloads the source for its unified monitor",
            "DesktopStub runtime settings",
            loggingCore,
            {
                "if (includeTrayIcon)",
                "One monitor routes the current profile",
                "g_contentSource = static_cast<int>(ParseContentSourceValue("
            },
            "resident reloads must apply source selection without creating competing workers");
        AssertContainsAll(
            "DesktopStub RSS polling rejects invalid live edits",
            "DesktopStub RSS source",
            rssFeed + ReadSource("..\\dependencies\\DesktopStub\\ga_content_runtime.inc"),
            {
                "bool valid = true;",
                "std::wstring validationError;",
                "ValidateDesktopStubContentProfileValues(",
                "settings.validationError",
                "settings.valid"
            },
            "post-start external INI edits must fail explicitly instead of being silently clamped on the next RSS poll");
        AssertContainsAll(
            "Independent DesktopStub RSS configuration parity is documented",
            "DesktopStub developer and instance guides",
            developerDoc + "\n" + tileInstanceGuide,
            {
                "Tiles > Add tile...",
                "Source settings",
                "Tile.releases.RssFeed.FeedUrl",
                "RssFeed.UpdateIntervalSeconds",
                "typed CLI/INI contract",
                "same validation",
                "complete new document",
                "before-tile-instances.bak"
            },
            "current documentation must describe independent RSS defaults, tray/INI/CLI parity, atomic validation and backed-up conversion");
        AssertContainsAll(
            "Independent tile configuration preserves explicit identities and source validation",
            "tile instance model",
            tileInstances,
            {"ReadTileInstanceConfiguration", "ParseTileInstanceIds", "TileInstanceRead", "ReadConfiguration(",
                "PlanLegacyTileInstanceMigration", "StageLegacyTileInstances", "tile.settings", "AipSource_"},
            "instance composition must reuse provider validation, capture immutable source settings and preserve stable pin identities during staged conversion");
        AssertContainsAll(
            "Independent tile menus retain atomic validation and bounded navigation",
            "tile instance tray",
            tileInstanceTray,
            {"MutateDesktopStubIniWithWait", "ValidateTileInstanceHostConfiguration", "TileInstanceMenuPageSize", "TileInstanceMenuVerb::Page",
                "TileInstanceMenuVerb::Status", "TileInstanceMenuVerb::Overview", "ReadTileInstanceMenuConfiguration"},
            "per-tile edits must validate whole staged documents, preserve repair routes and page menu commands instead of imposing a fixed tile-count limit");
        AssertContainsAll(
            "Independent tile behavior regressions stay wired",
            "private host instance fixture",
            contentRuntimeTests + "\n" + tileInstanceTrayTests,
            {"TileInstanceTrayHostTests.inc", "TestTileInstanceTrayHost();", "layoutCommand", "RssHeadlines", "cfg.tiles.size() == 40",
                "CaptureGalleryConfigurationView", "CurrentSecondaryAppearanceFingerprint", "invalid unused legacy gate"},
            "private behavioral tests must cover independent RSS settings, actual tray dispatch, repair, pagination and gallery demand/appearance in instance mode");
        AssertNotContainsAny(
            "DesktopStub does not use unbounded startup INI mutation locks",
            "DesktopStub source",
            desktopStub,
            { "DesktopStubIniMutationGuard writeLock;" },
            "Startup/default INI mutations must use CurrentIniWriteLockWaitMs() instead of the legacy infinite default wait");
        AssertContainsAll(
            "DesktopStub force shutdown records cleanup best-effort",
            "..\\dependencies\\DesktopStub\\ga_generation.inc",
            generation,
            {
                "WriteIniValueWithWait(L\"State\", L\"ForceShutdownPendingCleanup\", L\"1\", 250)",
                "Force shutdown cleanup state could not be recorded before process exit.",
                "ExitProcess(0)"
            },
            "Force shutdown must not wait forever on the INI write mutex before reaching ExitProcess and must report if skipped-cleanup state could not be persisted");
        AssertContainsAll(
            "Build script quotes configurable output paths",
            "BuildDesktopStub.cmd",
            buildScript,
            {
                "/Fe\"%BROKER_EXE%\" /Fo\"%BROKER_OBJ%\"",
                "/Fe\"%OUT_EXE%\" /Fo\"%OBJ_FILE%\"",
                "/fo\"%BROKER_RES%\"",
                "/fo\"%RES_FILE%\""
            },
            "BuildDesktopStub.cmd must quote cl/rc outputs so parameterized output names cannot break the command line");
        AssertContainsAll(
            "Build script validates configurable product names",
            "BuildDesktopStub.cmd",
            buildScript,
            {
                "call :ValidateBuildValue \"DESKTOPSTUB_PRODUCT_NAME\"",
                "powershell.exe -NoProfile -ExecutionPolicy Bypass -Command",
                "foreach ($c in @(0,10,13,33,34,37,38,40,41,60,62,94,124))",
                "DESKTOPSTUB_RELEASE_TAG_PRODUCT=!DESKTOPSTUB_PRODUCT_NAME: =!",
                "invalid in a Git tag prefix",
                "contains command-shell metacharacters, control characters, or quotes"
            },
            "BuildDesktopStub.cmd must reject command-shell metacharacters and line breaks in configurable product/output names while allowing ordinary spaces");
        AssertContainsAll(
            "DesktopStub optional hardware sources have a separate host boundary",
            "DesktopStub content source providers",
            contentRuntime + "\n" + contentHardware + "\n" + contentHardwareUnavailable,
            {
                "#define DESKTOPSTUB_ENABLE_HARDWARE_SOURCES 1",
                "#include \"ga_content_hardware.inc\"",
                "#include \"ga_content_hardware_unavailable.inc\"",
                "This DesktopStub build excludes optional hardware sources."
            },
            "the runtime must choose a full or unavailable provider implementation instead of compiling raw hardware access directly into its general source file");
        AssertNotContainsAny(
            "DesktopStub general content runtime does not directly include raw hardware providers",
            "..\\dependencies\\DesktopStub\\ga_content_runtime.inc",
            contentRuntime,
            {
                "caps_blink_windows.inc",
                "content_sources/asus.h"
            },
            "raw keyboard and ASUS provider includes belong behind the optional hardware-source boundary");
        AssertContainsAll(
            "Unavailable hardware providers preserve tray restart compatibility",
            "..\\dependencies\\DesktopStub\\ga_content_hardware_unavailable.inc",
            contentHardwareUnavailable,
            {
                "std::atomic<bool> restart{false};",
                "void Refresh(const aip::caps::Config&) { restart = false; }",
                "void Refresh(const aip::content::AsusConfiguration&) { restart = false; }"
            },
            "the shared tray's restart commands must compile and remain harmless in a host that omits raw hardware providers");
        AssertContainsAll(
            "Inert host checks cover the no-hardware build flavor",
            "ContentRuntimeNoHardwareTests.cpp + TestContentRuntime.cmd",
            contentRuntimeNoHardware + "\n" + contentRuntimeTestScript,
            {
                "#define DESKTOPSTUB_ENABLE_HARDWARE_SOURCES 0",
                "excludes optional hardware sources",
                "ContentRuntimeNoHardwareTests.cpp",
                "ContentRuntimeNoHardwareTests.exe",
                "never enters DesktopStub's app path"
            },
            "the Windows host suite must compile the omitted-provider flavor and verify its tray-facing status without calling the application entry point");
        AssertContainsAll(
            "Inert host checks cover active content scope for hardware sources",
            "ContentRuntimeTests.cpp",
            contentRuntimeTests,
            {
                "TextSources=CapsBlink",
                "an enabled CapsBlink entry outside the active cycle slot does not start its inert controller",
                "the selected CapsBlink entry starts only the injected inert preview controller",
                "cycle-scope regression restores the baseline temporary configuration"
            },
            "the host suite must prevent inactive cycle entries from starting optional hardware providers while preserving the selected-entry preview");
        AssertContainsAll(
            "Solid content backgrounds use the product temporary directory",
            "content runtime and ContentRuntimeTests.cpp",
            contentRuntime + "\n" + contentRuntimeTests,
            {
                "aip::GetTemporaryDirectoryPath().empty()",
                "GetLiveWallpaperSnapshotDirectory()",
                "ContentSolid-",
                "solid content background is generated in the product temporary snapshot directory",
                "DeleteFileW(solidPath.c_str())"
            },
            "solid content backgrounds must not require writing a hidden BMP beside the executable");
        AssertNotContainsAny(
            "Solid content backgrounds do not write beside the executable",
            "..\\dependencies\\DesktopStub\\ga_content_runtime.inc",
            contentRuntime,
            {
                "GetExeDir() + L\"\\\\.DesktopStubContent-\""
            },
            "a protected installation directory must not prevent the None content background from rendering");
        AssertContainsAll(
            "Unavailable content backgrounds do not silently synthesize None",
            "content runtime and ContentRuntimeTests.cpp",
            contentRuntime + "\n" + contentRuntimeTests,
            {
                "if (!path.empty()) return path;",
                "case aip::content::BackgroundId::None:",
                "case aip::content::BackgroundId::Unknown:",
                "default:",
                "unknown content backgrounds do not silently become solid-color backgrounds"
            },
            "only the explicit None background may synthesize a solid BMP; failed wallpaper lookups must reach the normal diagnostic path");
        AssertContainsAll(
            "Content source and background catalogs control every content surface",
            "content engine and DesktopStub content sources",
            contentEngine + "\n" + contentRuntime + "\n" + tray + "\n" + offline + "\n" + commandLine,
            {
                "#include <map>",
                "enum class BackgroundId",
                "struct BackgroundDescriptor",
                "FindBackgroundDescriptor",
                "SupportedBackgroundNames",
                "enum class SourceId",
                "struct SourceDescriptor",
                "FindSourceDescriptor",
                "SupportedSourceNames",
                "EntryUsesSource",
                "SourceRefreshesWhileInactive",
                "const auto sourceNeeded",
                "SourceIdFor(source)",
                "prompt += aip::content::SupportedSourceNames();",
                "SourceIdFor(provider)",
                "EntryUsesSource(*selected, aip::content::SourceId::CustomText)",
                "EntryUsesSource(entry, aip::content::SourceId::RssFeed)",
                "BackgroundIdFor(entry.background)",
                "BackgroundIdFor(selected->background)",
                "BackgroundIdFor(background)"
            },
            "public source/background IDs and inactive-refresh scope must have one catalog shared by normalization, tray presentation, provider lifecycle, runtime dispatch, and offline input gating");
        AssertNotContainsAny(
            "RSS profile validation does not compare raw source names",
            "DesktopStub command-line and tray content sources",
            commandLine + "\n" + tray,
            {
                "std::find(entry.sources.begin(), entry.sources.end(), L\"RssFeed\")"
            },
            "RSS validation must use the shared source catalog rather than a duplicate string membership check");
        AssertNotContainsAny(
            "Runtime background resolver does not compare raw background names",
            "..\\dependencies\\DesktopStub\\ga_content_runtime.inc",
            contentRuntime,
            {
                "entry.background == L\"Image\"",
                "entry.background != L\"None\"",
                "entry.background == L\"LiveWallpaper\""
            },
            "background routing must use the shared typed catalog rather than a second set of string comparisons");
        AssertNotContainsAny(
            "Tray source prompt does not duplicate the catalog",
            "..\\dependencies\\DesktopStub\\ga_content_tray.inc",
            tray,
            {
                "CustomText, RssFeed, CapsLock, SMTC, Notes, DiscordRPC, CapsBlink, AsusBlink in display order."
            },
            "the tray source prompt must derive its public list from the shared catalog");
        AssertContainsAll(
            "Build script can omit optional hardware sources",
            "BuildDesktopStub.cmd",
            buildScript,
            {
                "DESKTOPSTUB_ENABLE_HARDWARE_SOURCES=1",
                "call :ValidateBuildBoolean \"DESKTOPSTUB_ENABLE_HARDWARE_SOURCES\" \"%DESKTOPSTUB_ENABLE_HARDWARE_SOURCES%\"",
                "CPP_FEATURE_DEFINES=/DDESKTOPSTUB_ENABLE_HARDWARE_SOURCES=%DESKTOPSTUB_ENABLE_HARDWARE_SOURCES%",
                "if \"%DESKTOPSTUB_ENABLE_HARDWARE_SOURCES%\"==\"1\"",
                "HARDWARE_OBJECTS=",
                "HARDWARE_LINK_LIBRARIES=",
                "native_backend.cpp",
                "Optional hardware sources are excluded from this host build."
            },
            "a no-hardware host build must skip the ASUS objects and Pdh import rather than merely disabling their configuration values");
        AssertContainsAll(
            "Build script writes generated string define includes",
            "Build/resource scripts",
            buildScript + "\n" + desktopStub + "\n" + desktopStubResource + "\n" + brokerResource,
            {
                "call :WriteCppVersionDefines \"%CPP_VERSION_DEFINES_FILE%\" \"%DESKTOPSTUB_RELEASE_TAG%\"",
                "DesktopStubVersionDefines.inc",
                "#define DESKTOPSTUB_RELEASE_TAG",
                "#include \"DesktopStubVersionDefines.inc\"",
                "call :WriteRcDefines \"%RC_HOST_DEFINES_FILE%\"",
                "DesktopStubHostResourceDefines.rc.inc",
                "DesktopStubBrokerResourceDefines.rc.inc",
                "#define DESKTOPSTUB_PRODUCT_NAME",
                "#include \"DesktopStubHostResourceDefines.rc.inc\"",
                "#include \"DesktopStubBrokerResourceDefines.rc.inc\""
            },
            "BuildDesktopStub.cmd must pass resource string values through generated include files so product names with spaces do not break rc.exe parsing");
        AssertNotContainsAny(
            "Build script avoids RC defines with spaces",
            "BuildDesktopStub.cmd",
            buildScript,
            {
                "/D\\\"DESKTOPSTUB_RELEASE_TAG=\\\\\\\"%DESKTOPSTUB_RELEASE_TAG%\\\\\\\"\\\"",
                "DESKTOPSTUB_FILE_DESCRIPTION=\\\"%DESKTOPSTUB_PRODUCT_NAME% tray",
                "DESKTOPSTUB_FILE_DESCRIPTION=\\\"%DESKTOPSTUB_PRODUCT_NAME% Live Tile"
            },
            "BuildDesktopStub.cmd must not pass resource string macros containing spaces through rc.exe /d arguments");
        AssertContainsAll(
            "Experimental background task manifest is gated by the built DLL",
            "background task sources",
            manifest + "\n" + liveTile + "\n" + backgroundTask,
            {
                "Win8LiveTileBackgroundTaskConfigured()",
                "Win8LiveTileBackgroundTaskDllPresent",
                "Win8LiveTileBackgroundTaskEnabled()",
                "return Win8LiveTileBackgroundTaskConfigured() && Win8LiveTileBackgroundTaskDllPresent();",
                "BackgroundTaskClassId()",
                "return ProductManifestToken() + L\".LiveTileBackgroundTask\";"
            },
            "experimental background task manifest entries must only be advertised when the setting is enabled and the DLL exists, and its fallback class id must be product-scoped");
        AssertContainsAll(
            "Live Tile background task logging is hardened",
            "..\\dependencies\\DesktopStub\\ga_livetile_background_task_dll.inc",
            backgroundTask,
            {
                "TryWideToUtf8",
                "WC_ERR_INVALID_CHARS",
                "WriteAllBytes",
                "FILE_APPEND_DATA",
                "GetFileSizeEx(h, &size) && size.QuadPart == 0",
                "ProductRuntimeBaseName() + L\"LiveTileBrokerActivationLogMutex\"",
                "CreateMutexW",
                "WaitForSingleObject",
                "if (logMutex != nullptr && !logLocked)",
                "ReleaseMutex"
            },
            "background-task activation logging must use checked UTF-8 conversion, looped writes, FILE_APPEND_DATA, and the shared product-scoped cross-process mutex");
        AssertContainsAll(
            "Live Tile broker activation logging is hardened",
            "..\\dependencies\\DesktopStub\\ga_livetile_broker_app.inc",
            brokerApp,
            {
                "TryWideToUtf8",
                "WC_ERR_INVALID_CHARS",
                "WriteAllBytes",
                "FILE_APPEND_DATA",
                "GetFileSizeEx(h, &size) && size.QuadPart == 0",
                "ProductRuntimeBaseName() + L\"LiveTileBrokerActivationLogMutex\"",
                "CreateMutexW",
                "WaitForSingleObject",
                "if (logMutex != nullptr && !logLocked)",
                "ReleaseMutex"
            },
            "packaged broker activation logging must use checked UTF-8 conversion, looped writes, FILE_APPEND_DATA, and a product-scoped cross-process mutex instead of silent conversion loss or partial/racing WriteFile calls");
        AssertNotContainsAny(
            "Live Tile broker activation logging has no duplicated EOF seek check",
            "..\\dependencies\\DesktopStub\\ga_livetile_broker_app.inc",
            NormalizeSource(brokerApp),
            {
                "SetFilePointerEx(h, eof, nullptr, FILE_END)) if (ok && !SetFilePointerEx(h, eof, nullptr, FILE_END))"
            },
            "packaged broker activation logging must not accidentally duplicate the EOF seek condition");
        AssertContainsAll(
            "DesktopStub local UTF-8 text encoding uses shared checked conversion",
            "..\\dependencies\\DesktopStub\\ga_core.inc",
            core,
            {
                "EncodeUtf8Text",
                "aip::TryWideToUtf8(text, utf8)",
                "out.insert(out.end(), utf8.begin(), utf8.end())"
            },
            "DesktopStub-local UTF-8 text writes must use the shared checked converter instead of a weaker WideCharToMultiByte(CP_UTF8, 0) duplicate");
        AssertContainsAll(
            "DesktopStub local code-page decoder verifies exact second decode length",
            "..\\dependencies\\DesktopStub\\ga_core.inc",
            core,
            {
                "DecodeCodePageText",
                "int written = MultiByteToWideChar",
                "if (written != need)",
                "out.clear()"
            },
            "DesktopStub local process-output decoding must not ignore a failed or short second MultiByteToWideChar call");
        AssertContainsAll(
            "Live Tile URI path encoding uses shared checked UTF-8 conversion",
            "..\\dependencies\\DesktopStub\\ga_live_tile.inc",
            liveTile,
            {
                "PercentEncodeUriPath",
                "aip::TryWideToUtf8(path, bytes)",
                "return L\"\";"
            },
            "Live Tile ms-appx URI path encoding must fail safely on invalid UTF-16 instead of returning raw unencoded text");
        AssertContainsAll(
            "Live Tile UTF-8 read helpers reject invalid UTF-8 before fallback",
            "live tile UTF-8 readers",
            liveTile + "\n" + brokerApp + "\n" + backgroundTask,
            {
                "MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS",
                "ReadAllBytes(HANDLE h, std::string& bytes)",
                "if (written != need)",
                "if (written != needed)"
            },
            "Live Tile log/XML readers must not silently accept malformed UTF-8 bytes or ignore a failed second decode call");
        AssertContainsAll(
            "DesktopStub integer parsing uses shared strict parser",
            "integer parsing sources",
            manifest + "\n" + commandLine + "\n" + loggingCore,
            {
                "return aip::ParseIntValue(value, parsed);",
                "aip::ParseIntValueInRange(rawValue, minValue, maxValue, parsed)",
                "return aip::ParseIntValue(rawValue, value);",
                "return aip::ParseIntValue(value, parsed) ? parsed : d;"
            },
            "DesktopStub should route local INI, command-line, and manifest integer parsing through the shared strict parser");
        AssertNotContainsAny(
            "DesktopStub no longer has local wcstol integer parsers",
            "DesktopStub src",
            JoinSource({
                "..\\dependencies\\DesktopStub\\ga_manifest.inc",
                "..\\dependencies\\DesktopStub\\ga_command_line.inc",
                "..\\dependencies\\DesktopStub\\ga_logging_core.inc"
            }),
            {"wcstol("},
            "DesktopStub baseline integer parsing should not drift from shared aip::ParseIntValue");
        AssertContainsAll(
            "DesktopStub redirected command-line output uses the shared baseline",
            "..\\dependencies\\DesktopStub\\ga_command_line.inc",
            commandLine,
            {
                "aip::WriteCommandLineText(text, error)"
            },
            "DesktopStub --help/--version output should not keep a private console-output implementation");
        AssertContainsAll(
            "--once survives Live Tile runtime relaunch",
            "..\\dependencies\\DesktopStub\\ga_app.inc",
            app,
            {
                "ModeSwitchRelaunchArguments(bool forceGenerate, bool waitForThisProcessToExit, bool generateOnce)",
                "if (generateOnce)",
                "args += L\" --once\";",
                "ModeSwitchRelaunchArguments(true, false, CommandLineShouldGenerateOnce())"
            },
            "A one-shot --once run that must bounce between unpackaged/packaged Live Tile runtimes must relaunch with --once, not --generate, so it exits after updating.");
        AssertContainsAll(
            "--once skips tray icon initialization",
            "..\\dependencies\\DesktopStub\\ga_app.inc",
            app,
            {
                "if (CommandLineShouldGenerateOnce())",
                "g_tray = false;",
                "else if (g_tray)"
            },
            "One-shot --once generation must not call Shell_NotifyIcon before exiting; Explorer can timeout and make the command look hung.");
        AssertContainsAll(
            "Source-only export excludes local artifacts",
            "source export guardrails",
            gitAttributes + "\n" + exportSourceOnly,
            {"**/build/** export-ignore", "**/*.ini export-ignore", "**/*.exe export-ignore", "git archive --format=zip"},
            "source archives should be created with git archive and export-ignore build/runtime artifacts");
        AssertContainsAll(
            "Tray dispatch guards text presentation IDs and handles IniWriteLockWaitMs",
            "..\\dependencies\\DesktopStub\\ga_tray_dispatch.inc",
            trayDispatch,
            {
                "static_assert(ID_TEXT_PRESENTATION >= ID_GALLERY_GROUP + aip::gallery::MaxTiles * 4",
                "case ID_ADV_INI_WRITE_LOCK_WAIT_MS:",
                "CycleSettingIntPreset(L\"IniWriteLockWaitMs\", 5000, 0, 60000,"
            },
            "Tray dispatch must prevent text-presentation command ID overlap with gallery groups and dispatch ID_ADV_INI_WRITE_LOCK_WAIT_MS");
        for (const auto& key : uiStringKeys)
            AssertUiStringWired(key, defaults, uiSources);

        std::cout << "DesktopStub source regression checks passed (" << g_checkCount << " checks).\n";
    }
    catch (const std::regex_error& ex)
    {
        std::cerr << "DesktopStub source regression: invalid regex in C++ source checker: "
            << ex.what() << "\n";
        return 1;
    }
    catch (const std::exception& ex)
    {
        std::string msg = ex.what();
        if (msg != "source regression")
            std::cerr << msg << "\n";
        return 1;
    }

    return 0;
}
