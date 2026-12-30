#include <set>

std::wstring Win32ErrorString(DWORD err)
{
    wchar_t* buf = nullptr;
    DWORD flags = FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS;
    DWORD len = FormatMessageW(flags, nullptr, err, 0, (LPWSTR)&buf, 0, nullptr);

    std::wstring msg;
    if (len && buf)
    {
        msg.assign(buf, buf + len);
        while (!msg.empty() && (msg.back() == L'\r' || msg.back() == L'\n' || msg.back() == L'.' || msg.back() == L' '))
            msg.pop_back();
    }
    else
    {
        const auto ui = GetUiStringsSnapshot();
        msg = ui->unknownError.empty() ? L"Unknown error" : ui->unknownError;
    }

    if (buf) LocalFree(buf);
    return msg;
}

static std::wstring FormatWideV(const wchar_t* fmt, va_list ap)
{
    if (!fmt)
        return L"";

    va_list measure;
    va_copy(measure, ap);
    int needed = _vscwprintf(fmt, measure);
    va_end(measure);

    if (needed < 0)
        return L"";

    std::vector<wchar_t> buf(static_cast<size_t>(needed) + 1, L'\0');
    _vsnwprintf_s(buf.data(), buf.size(), _TRUNCATE, fmt, ap);
    std::wstring result(buf.data());
    return result;
}

std::wstring FormatWide(const wchar_t* fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    std::wstring result = FormatWideV(fmt, ap);
    va_end(ap);
    return result;
}

#include "ga_notifications.inc"

void NotifyTrayBalloon(const std::wstring& title, const std::wstring& msg, DWORD icon = NIIF_INFO, bool force = false)
{
    DispatchUserNotification(L"application", title, msg, icon, force);
}

static TextNormalizeResult NormalizeIniToUtf8BomIfNeeded()
{
    DesktopStubIniMutationGuard writeLock(CurrentIniWriteLockWaitMs());
    if (!writeLock.IsLocked())
        return TextNormalizeResult::Failed;
    return NormalizeTextFileToUtf8Bom(g_iniPath);
}

bool EnsureIniDefaults()
{
    DesktopStubIniMutationGuard writeLock(CurrentIniWriteLockWaitMs());
    if (!writeLock.IsLocked())
    {
        QueueStartupWarning(L"[!] Failed to lock INI while applying setting defaults (error " + std::to_wstring(GetLastError()) + L").");
        return false;
    }

    std::wstring iniText;
    if (!ReadIniFileForMutation(iniText))
    {
        QueueStartupWarning(L"[!] Failed to read INI while applying setting defaults (error " + std::to_wstring(GetLastError()) + L").");
        return false;
    }

    bool haveText = true;
    auto doc = ParseIniDocument(iniText);
    bool changed = false;

    // Inspect the saved schema before this version's defaults manufacture
    // Content/provider sections. In particular v1..v25 had only Desktop and
    // global TileText; adding modern defaults first loses that distinction.
    std::wstring existingInstances;
    if(!ReadIniValueFromDoc(doc,L"Tiles",L"Instances",existingInstances))
    {
        const auto originalRead=[&](const wchar_t* section,const wchar_t* key,const wchar_t* fallback){
            std::wstring value;return ReadIniValueFromDoc(doc,section,key,value)?value:std::wstring(fallback);
        };
        aip::content::TileInstanceMigrationPlan plan;std::wstring conversionError;
        if(!aip::content::PlanLegacyTileInstanceMigration(originalRead,plan,conversionError))
        {
            QueueStartupWarning(L"[!] Legacy tile conversion was not applied; the original profile was kept: "+conversionError);
            return false;
        }
        if(plan.changed)
        {
            auto staged=iniText;
            for(const auto& setting:plan.settings)
                if(!WriteIniValueToText(staged,setting.section.c_str(),setting.key.c_str(),setting.value.c_str()))return false;
            const auto stagedDoc=ParseIniDocument(staged);aip::content::TileInstanceConfiguration converted;
            if(!ValidateTileInstanceHostConfiguration([&](const wchar_t* section,const wchar_t* key,const wchar_t* fallback){
                std::wstring value;return ReadIniValueFromDoc(stagedDoc,section,key,value)?value:std::wstring(fallback);
            },converted,conversionError))
            {
                QueueStartupWarning(L"[!] Legacy tile conversion failed validation; the original profile was kept: "+conversionError);
                return false;
            }
            const auto backup=g_iniPath+L".before-tile-instances.bak";
            const auto attributes=GetFileAttributesW(backup.c_str());std::wstring prior;
            if(attributes!=INVALID_FILE_ATTRIBUTES&&((attributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))||!ReadTextFile(backup,prior)))
            {
                QueueStartupWarning(L"[!] The legacy tile backup is not an ordinary readable file; the original profile was kept.");return false;
            }
            if(attributes==INVALID_FILE_ATTRIBUTES&&!CopyFileW(g_iniPath.c_str(),backup.c_str(),TRUE))
            {
                QueueStartupWarning(L"[!] The legacy tile backup could not be created; the original profile was kept.");return false;
            }
            iniText=std::move(staged);doc=ParseIniDocument(iniText);changed=true;
        }
    }

    std::set<std::pair<std::wstring, std::wstring>> addedKeys;
    auto makeIniKey = [](const wchar_t* section, const wchar_t* key)
    {
        return std::make_pair(
            ToLowerCopy(section ? section : L""),
            ToLowerCopy(key ? key : L""));
    };

    for (const auto& d : g_defaults)
    {
        const auto pairKey = makeIniKey(d.section, d.key);
        if (addedKeys.count(pairKey) != 0)
            continue;

        std::wstring value;
        if (!haveText || !ReadIniValueFromDoc(doc, d.section, d.key, value))
        {
            if (!WriteIniValueToText(iniText, d.section, d.key, d.value))
            {
                QueueStartupWarning(L"[!] Failed to update INI setting default: [" + std::wstring(d.section ? d.section : L"") + L"] " + std::wstring(d.key ? d.key : L""));
                return false;
            }
            addedKeys.insert(pairKey);
            changed = true;
            haveText = true;
        }
    }

    std::vector<IniEntry> powerShellErrorEntries;
    bool havePowerShellErrorSection = ReadIniSectionFromDoc(doc, POWERSHELL_ERROR_MESSAGES_SECTION, powerShellErrorEntries);
    for (const auto& d : g_powerShellErrorMessageDefaults)
    {
        const auto pairKey = makeIniKey(d.section, d.key);
        std::wstring existing;
        if (addedKeys.count(pairKey) != 0 ||
            (havePowerShellErrorSection && ReadIniValueFromDoc(doc, d.section, d.key, existing)))
            continue;

        if (!WriteIniValueToText(iniText, d.section, d.key, d.value))
        {
            QueueStartupWarning(L"[!] Failed to update INI PowerShell error default: [" + std::wstring(d.section ? d.section : L"") + L"] " + std::wstring(d.key ? d.key : L""));
            return false;
        }
        addedKeys.insert(pairKey);
        changed = true;
    }

    std::vector<IniEntry> commandLineHelpEntries;
    bool haveCommandLineHelpSection = ReadIniSectionFromDoc(doc, COMMAND_LINE_HELP_SECTION, commandLineHelpEntries);
    for (const auto& d : g_commandLineHelpDefaults)
    {
        const auto pairKey = makeIniKey(d.section, d.key);
        std::wstring existing;
        if (addedKeys.count(pairKey) != 0 ||
            (haveCommandLineHelpSection && ReadIniValueFromDoc(doc, d.section, d.key, existing)))
            continue;

        if (!WriteIniValueToText(iniText, d.section, d.key, d.value))
        {
            QueueStartupWarning(L"[!] Failed to update INI command-line help default: [" + std::wstring(d.section ? d.section : L"") + L"] " + std::wstring(d.key ? d.key : L""));
            return false;
        }
        addedKeys.insert(pairKey);
        changed = true;
    }

    if (changed && !WriteUtf8BomTextFile(g_iniPath, iniText))
    {
        QueueStartupWarning(L"[!] Failed to write INI setting defaults (error " + std::to_wstring(GetLastError()) + L").");
        return false;
    }
    else if (changed)
    {
        std::lock_guard<std::mutex> lk(g_iniCacheMutex);
        SetIniCacheUnlocked(iniText);
    }
    return true;
}


static bool ExtractPrintfSpecifiers(const std::wstring& fmt, std::vector<std::wstring>& out)
{
    out.clear();
    for (size_t i = 0; i < fmt.size(); ++i)
    {
        if (fmt[i] != L'%')
            continue;

        if (i + 1 >= fmt.size())
            return false;

        if (fmt[i + 1] == L'%')
        {
            ++i;
            continue;
        }

        size_t p = i + 1;
        while (p < fmt.size() && (fmt[p] == L'-' || fmt[p] == L'+' || fmt[p] == L' ' || fmt[p] == L'#' || fmt[p] == L'0'))
            ++p;

        constexpr size_t kMaxPrintfWidthOrPrecision = 4096;
        if (p < fmt.size() && fmt[p] == L'*')
            return false;
        size_t width = 0;
        while (p < fmt.size() && fmt[p] >= L'0' && fmt[p] <= L'9')
        {
            width = width * 10 + static_cast<size_t>(fmt[p] - L'0');
            if (width > kMaxPrintfWidthOrPrecision)
                return false;
            ++p;
        }

        if (p < fmt.size() && fmt[p] == L'.')
        {
            ++p;
            if (p < fmt.size() && fmt[p] == L'*')
                return false;
            size_t precision = 0;
            while (p < fmt.size() && fmt[p] >= L'0' && fmt[p] <= L'9')
            {
                precision = precision * 10 + static_cast<size_t>(fmt[p] - L'0');
                if (precision > kMaxPrintfWidthOrPrecision)
                    return false;
                ++p;
            }
        }

        const size_t lenStart = p;
        if (p + 2 < fmt.size() && fmt[p] == L'I' &&
            ((fmt[p + 1] == L'6' && fmt[p + 2] == L'4') || (fmt[p + 1] == L'3' && fmt[p + 2] == L'2')))
        {
            p += 3;
        }
        else if (p + 1 < fmt.size() &&
            ((fmt[p] == L'h' && fmt[p + 1] == L'h') || (fmt[p] == L'l' && fmt[p + 1] == L'l')))
        {
            p += 2;
        }
        else if (p < fmt.size() && (fmt[p] == L'h' || fmt[p] == L'l' || fmt[p] == L'j' ||
            fmt[p] == L'z' || fmt[p] == L't' || fmt[p] == L'L' || fmt[p] == L'I' || fmt[p] == L'w'))
        {
            ++p;
        }
        std::wstring lengthMod = fmt.substr(lenStart, p - lenStart);

        if (p >= fmt.size())
            return false;

        const wchar_t conv = fmt[p];
        switch (conv)
        {
        case L'd': case L'i': case L'u': case L'o': case L'x': case L'X':
        case L'f': case L'F': case L'e': case L'E': case L'g': case L'G': case L'a': case L'A':
        case L'c': case L'C': case L's': case L'S': case L'p':
            break;
        default:
            return false;
        }

        std::wstring sig = std::move(lengthMod);
        sig.push_back(conv);
        out.push_back(std::move(sig));
        i = p;
    }
    return true;
}

bool HasMatchingPrintfSpecifiers(const std::wstring& candidate, const std::wstring& defaultFmt)
{
    if (defaultFmt.find(L'%') == std::wstring::npos)
        return candidate.find(L'%') == std::wstring::npos;

    std::vector<std::wstring> expected;
    if (!ExtractPrintfSpecifiers(defaultFmt, expected))
        return candidate == defaultFmt || candidate.find(L'%') == std::wstring::npos;

    std::vector<std::wstring> actual;
    if (!ExtractPrintfSpecifiers(candidate, actual))
        return false;

    return actual == expected;
}

static std::wstring ReadValidatedUiString(const wchar_t* key, const wchar_t* defaultValue)
{
    const std::wstring fallback = defaultValue ? defaultValue : L"";
    std::wstring candidate = IniReadS(L"Strings", key, fallback.c_str());
    if (!HasMatchingPrintfSpecifiers(candidate, fallback))
    {
        QueueStartupWarning(L"[!] Invalid format specifiers in [Strings] " + std::wstring(key ? key : L"") + L"; using built-in default for this session.");
        return fallback;
    }
    return candidate;
}

static void ValidateFormatStrings(UiStrings& ui);
static void NormalizeSeparatorStrings(UiStrings& ui);

void LoadUiStrings()
{
    UiStrings staged;
    staged.generalTitle = ReadValidatedUiString(L"GeneralTitle", L"Application:");
    staged.trayContentsTitle = ReadValidatedUiString(L"TrayContentsTitle", L"Tile contents");
    staged.traySourcesTitle = ReadValidatedUiString(L"TraySourcesTitle", L"Sources and accounts");
    staged.trayUpdatesTitle = ReadValidatedUiString(L"TrayUpdatesTitle", L"Updates and cycling");
    staged.trayQuickLayoutsTitle = ReadValidatedUiString(L"TrayQuickLayoutsTitle", L"Presets and imports");
    staged.trayStartupTitle = ReadValidatedUiString(L"TrayStartupTitle", L"Launch at sign-in");
    staged.trayInterfaceTitle = ReadValidatedUiString(L"TrayInterfaceTitle", L"Tray and console");
    staged.trayPackageTitle = ReadValidatedUiString(L"TrayPackageTitle", L"Package registration and compatibility");
    staged.wallpaperTitle = ReadValidatedUiString(L"WallpaperTitle", L"Wallpaper:");
    staged.appearanceAssetsTitle = ReadValidatedUiString(L"AppearanceAssetsTitle", L"Tile display:");
    staged.diagnosticsTitle = ReadValidatedUiString(L"DiagnosticsTitle", L"Diagnostics:");
    staged.loggingTitle = ReadValidatedUiString(L"LoggingTitle", L"Logging:");
    staged.wallpaperFittingTitle = ReadValidatedUiString(L"WallpaperFittingTitle", L"Wallpaper fitting:");
    staged.wallpaperDetectionTitle = ReadValidatedUiString(L"WallpaperDetectionTitle", L"Wallpaper detection");
    staged.wallpaperDecodeTitle = ReadValidatedUiString(L"WallpaperDecodeTitle", L"Decode memory");
    staged.methodsTitle = ReadValidatedUiString(L"MethodsTitle", L"Methods:");
    staged.assetsTitle = ReadValidatedUiString(L"AssetsTitle", L"Assets:");
    staged.dpiScalesTitle = ReadValidatedUiString(L"DpiScalesTitle", L"DPI scales:");
    staged.cachingTitle = ReadValidatedUiString(L"CachingTitle", L"Caching:");
    staged.liveTileTitle = ReadValidatedUiString(L"LiveTileTitle", L"Live Tile:");
    staged.tileAppearanceTitle = ReadValidatedUiString(L"TileAppearanceTitle", L"Tile appearance:");
    staged.tileTextTitle = ReadValidatedUiString(L"TileTextTitle", L"Default text (without tile contents)");
    staged.tileTextEnabled = ReadValidatedUiString(L"TileTextEnabled", L"Enable text overlay");
    staged.tileTextEdit = ReadValidatedUiString(L"TileTextEdit", L"Edit text...");
    staged.tileTextClear = ReadValidatedUiString(L"TileTextClear", L"Clear text");
    staged.tileTextCurrent = ReadValidatedUiString(L"TileTextCurrent", L"Text: %s");
    staged.tileTextSecondaryEdit = ReadValidatedUiString(L"TileTextSecondaryEdit", L"Edit secondary text...");
    staged.tileTextSecondaryClear = ReadValidatedUiString(L"TileTextSecondaryClear", L"Clear secondary text");
    staged.tileTextSecondaryCurrent = ReadValidatedUiString(L"TileTextSecondaryCurrent", L"Secondary: %s");
    staged.tileTextBadgeEdit = ReadValidatedUiString(L"TileTextBadgeEdit", L"Edit badge text...");
    staged.tileTextBadgeClear = ReadValidatedUiString(L"TileTextBadgeClear", L"Clear badge text");
    staged.tileTextBadgeCurrent = ReadValidatedUiString(L"TileTextBadgeCurrent", L"Badge: %s");
    staged.tileTextApplyMedium = ReadValidatedUiString(L"TileTextApplyMedium", L"Apply to Medium tile");
    staged.tileTextApplyWide = ReadValidatedUiString(L"TileTextApplyWide", L"Apply to Wide tile");
    staged.tileTextApplyLarge = ReadValidatedUiString(L"TileTextApplyLarge", L"Apply to Large tile");
    staged.tileTextEdited = ReadValidatedUiString(L"TileTextEdited", L"[i] Tile text changed: %s");
    staged.tileTextCleared = ReadValidatedUiString(L"TileTextCleared", L"[i] Tile text cleared.");
    staged.tileTextSummary = ReadValidatedUiString(L"TileTextSummary", L"[i] Tile text overlay: %s (%s)");
    staged.tileTextInputTitle = ReadValidatedUiString(L"TileTextInputTitle", L"Edit tile text");
    staged.tileTextSecondaryInputTitle = ReadValidatedUiString(L"TileTextSecondaryInputTitle", L"Edit secondary tile text");
    staged.tileTextBadgeInputTitle = ReadValidatedUiString(L"TileTextBadgeInputTitle", L"Edit tile badge text");
    staged.tileTextInputPrompt = ReadValidatedUiString(L"TileTextInputPrompt", L"Enter the primary text to render on generated tile assets.");
    staged.tileTextSecondaryInputPrompt = ReadValidatedUiString(L"TileTextSecondaryInputPrompt", L"Enter the secondary text to render with the primary tile text.");
    staged.tileTextBadgeInputPrompt = ReadValidatedUiString(L"TileTextBadgeInputPrompt", L"Enter the badge text to render on generated tile assets.");

    staged.listenWallpaper = ReadValidatedUiString(L"ListenWallpaper", L"Listen Wallpaper");
    staged.trayIcon = ReadValidatedUiString(L"TrayIcon", L"Tray Icon (this session)");
    staged.runAtStartup = ReadValidatedUiString(L"RunAtStartup", L"Run at startup");
    staged.contentSourceTitle = ReadValidatedUiString(L"ContentSourceTitle", L"Content and sources");
    staged.contentSourceWallpaper = ReadValidatedUiString(L"ContentSourceWallpaper", L"Wallpaper only");
    staged.contentSourceRssFeed = ReadValidatedUiString(L"ContentSourceRssFeed", L"RSS / Atom over wallpaper");
    staged.contentPresetSwitchPrompt = ReadValidatedUiString(L"ContentPresetSwitchPrompt", L"Applying a quick layout turns off tile contents. Numbered entries stay saved and can be re-enabled later. RSS uses wallpaper as its background; the selected text display determines whether it remains visible.");
    staged.rssFeedSettingsTitle = ReadValidatedUiString(L"RssFeedSettingsTitle", L"RSS / Atom settings");
    staged.rssFeedUrlLabel = ReadValidatedUiString(L"RssFeedUrlLabel", L"Feed URL: %s");
    staged.rssFeedUserAgentLabel = ReadValidatedUiString(L"RssFeedUserAgentLabel", L"User agent: %s");
    staged.rssFeedUpdateIntervalLabel = ReadValidatedUiString(L"RssFeedUpdateIntervalLabel", L"Update interval: %d seconds");
    staged.rssFeedMaxItemsLabel = ReadValidatedUiString(L"RssFeedMaxItemsLabel", L"Maximum items: %d");
    staged.rssFeedHttpTimeoutLabel = ReadValidatedUiString(L"RssFeedHttpTimeoutLabel", L"HTTP timeout: %d seconds");
    staged.rssFeedMaxFeedBytesLabel = ReadValidatedUiString(L"RssFeedMaxFeedBytesLabel", L"Response limit: %d bytes");
    staged.rssFeedUrlInputTitle = ReadValidatedUiString(L"RssFeedUrlInputTitle", L"Edit RSS feed URL");
    staged.rssFeedUrlInputPrompt = ReadValidatedUiString(L"RssFeedUrlInputPrompt", L"Enter a complete http:// or https:// RSS/Atom feed URL.");
    staged.rssFeedUserAgentInputTitle = ReadValidatedUiString(L"RssFeedUserAgentInputTitle", L"Edit RSS user agent");
    staged.rssFeedUserAgentInputPrompt = ReadValidatedUiString(L"RssFeedUserAgentInputPrompt", L"Enter the HTTP User-Agent sent when fetching the feed.");
    staged.usePowerShell = ReadValidatedUiString(L"UsePowerShell", L"PowerShell only");
    staged.experimentalLiveTileUpdate = ReadValidatedUiString(L"ExperimentalLiveTileUpdate", L"Live Tile update mode");
    staged.appxManifestTarget = ReadValidatedUiString(L"AppxManifestTarget", L"AppxManifest target");
    staged.appxManifestTargetWindows10 = ReadValidatedUiString(L"AppxManifestTargetWindows10", L"Windows 10");
    staged.appxManifestTargetWindows81 = ReadValidatedUiString(L"AppxManifestTargetWindows81", L"Windows 8.1");
    staged.appxManifestTargetWindows8 = ReadValidatedUiString(L"AppxManifestTargetWindows8", L"Windows 8");
    staged.win8LiveTileOopHelper = ReadValidatedUiString(L"Win8LiveTileOopHelper", L"Experimental Win8/8.1 OOP Live Tile helper (disabled; failed with class registration on loose packages)");
    staged.win8LiveTileBackgroundTask = ReadValidatedUiString(L"Win8LiveTileBackgroundTask", L"Experimental Win8/8.1 background task Live Tile helper (disabled; future research)");
    staged.win8LiveTileBrokerApp = ReadValidatedUiString(L"Win8LiveTileBrokerApp", L"Use packaged WinRT broker app for Win8/8.1 Live Tile updates (recommended)");
    staged.win8LiveTileOopHelperState = ReadValidatedUiString(L"Win8LiveTileOopHelperState", L"[i] Win8LiveTileOopHelper = %d");
    staged.win8LiveTileBackgroundTaskState = ReadValidatedUiString(L"Win8LiveTileBackgroundTaskState", L"[i] Win8LiveTileBackgroundTask = %d");
    staged.win8LiveTileBrokerAppState = ReadValidatedUiString(L"Win8LiveTileBrokerAppState", L"[i] Win8LiveTileBrokerApp = %d");
    staged.liveTileModeAuto = ReadValidatedUiString(L"LiveTileModeAuto", L"Auto");
    staged.liveTileModeRegistration = ReadValidatedUiString(L"LiveTileModeRegistration", L"Registration");
    staged.liveTileModeLiveTile = ReadValidatedUiString(L"LiveTileModeLiveTile", L"Live Tile");
    staged.liveTileModeEnabled = ReadValidatedUiString(L"LiveTileModeEnabled", L"Live Tile updates");
    staged.liveTileModeDisabled = ReadValidatedUiString(L"LiveTileModeDisabled", L"Static tile updates");
    staged.liveTileModeTitle = ReadValidatedUiString(L"LiveTileModeTitle", L"Mode");
    staged.liveTileTemplateTitle = ReadValidatedUiString(L"LiveTileTemplateTitle", L"Windows 10 template");
    staged.liveTileTemplateAdaptive = ReadValidatedUiString(L"LiveTileTemplateAdaptive", L"Adaptive");
    staged.liveTileTemplateWindows81Preset = ReadValidatedUiString(L"LiveTileTemplateWindows81Preset", L"Windows 8.1 preset catalog");
    staged.liveTileTemplateChangedReason = ReadValidatedUiString(L"LiveTileTemplateChangedReason", L"Live Tile template style changed");
    staged.liveTileBrandingTitle = ReadValidatedUiString(L"LiveTileBrandingTitle", L"Branding");
    staged.liveTileBrandingAuto = ReadValidatedUiString(L"LiveTileBrandingAuto", L"Automatic");
    staged.liveTileBrandingNone = ReadValidatedUiString(L"LiveTileBrandingNone", L"None");
    staged.liveTileBrandingLogo = ReadValidatedUiString(L"LiveTileBrandingLogo", L"Logo");
    staged.liveTileBrandingName = ReadValidatedUiString(L"LiveTileBrandingName", L"Name");
    staged.liveTileBrandingNameAndLogo = ReadValidatedUiString(L"LiveTileBrandingNameAndLogo", L"Name + logo");
    staged.liveTileBrandingChangedReason = ReadValidatedUiString(L"LiveTileBrandingChangedReason", L"Live Tile branding changed");
    staged.liveTileRegistrationTitle = ReadValidatedUiString(L"LiveTileRegistrationTitle", L"Registration");
    staged.liveTileRuntimeTitle = ReadValidatedUiString(L"LiveTileRuntimeTitle", L"Runtime behavior");
    staged.liveTileWindows8Title = ReadValidatedUiString(L"LiveTileWindows8Title", L"Windows 8 / 8.1");
    staged.liveTileRelaunchOnSwitch = ReadValidatedUiString(L"LiveTileRelaunchOnSwitch", L"Relaunch when runtime mismatches");
    staged.clearLiveTileOnShutdown = ReadValidatedUiString(L"ClearLiveTileOnShutdown", L"Clear Live Tile on shutdown");
    staged.liveTileRelaunchToPackagedQueued = ReadValidatedUiString(L"LiveTileRelaunchToPackagedQueued", L"[i] Live Tile runtime mismatch detected; relaunching through the registered package entry.");
    staged.liveTileRelaunchToUnpackagedQueued = ReadValidatedUiString(L"LiveTileRelaunchToUnpackagedQueued", L"[i] Live Tile runtime mismatch detected; relaunching as unpackaged desktop app.");
    staged.liveTileClearOnShutdown = ReadValidatedUiString(L"LiveTileClearOnShutdown", L"[i] Clearing Live Tile on shutdown.");
    staged.liveTileClearOnShutdownSkipped = ReadValidatedUiString(L"LiveTileClearOnShutdownSkipped", L"[i] Clear Live Tile on shutdown skipped: %s");
    staged.liveTileClearOnShutdownSuccess = ReadValidatedUiString(L"LiveTileClearOnShutdownSuccess", L"[i] Live Tile cleared on shutdown.");
    staged.liveTileClearForRegistration = ReadValidatedUiString(L"LiveTileClearForRegistration", L"[i] Clearing the previous native Live Tile notification before static registration.");
    staged.liveTileClearForRegistrationSuccess = ReadValidatedUiString(L"LiveTileClearForRegistrationSuccess", L"[i] Previous native Live Tile notification cleared before static registration.");
    staged.liveTileClearForRegistrationFailed = ReadValidatedUiString(L"LiveTileClearForRegistrationFailed", L"[!] Could not clear the previous native Live Tile notification before static registration: %s");
    staged.liveTileClearForRegistrationFailedUnknown = ReadValidatedUiString(L"LiveTileClearForRegistrationFailedUnknown", L"Could not clear the previous native Live Tile notification before static registration.");
    staged.liveTileStaticIconRefreshPending = ReadValidatedUiString(L"LiveTileStaticIconRefreshPending", L"[i] Live Tile static icon refresh is pending; relaunching as unpackaged desktop app first.");
    staged.liveTileRelaunchedUnpackaged = ReadValidatedUiString(L"LiveTileRelaunchedUnpackaged", L"[i] Relaunched unpackaged desktop instance after Live Tile mode switch.");
    staged.liveTileRelaunchedUnpackagedDirectFallback = ReadValidatedUiString(L"LiveTileRelaunchedUnpackagedDirectFallback", L"[i] Relaunched desktop instance after Live Tile mode switch using direct fallback.");
    staged.liveTileRelaunchedPackaged = ReadValidatedUiString(L"LiveTileRelaunchedPackaged", L"[i] Relaunched packaged app instance after Live Tile mode switch.");
    staged.liveTilePackagedRelaunchSkippedPending = ReadValidatedUiString(L"LiveTilePackagedRelaunchSkippedPending", L"[!] Packaged relaunch skipped because Live Tile mode re-registration is still pending.");
    staged.generateOnStartup = ReadValidatedUiString(L"GenerateOnStartup", L"Generate on Startup");
    staged.generateOnStartupOnlyWhenChanged = ReadValidatedUiString(L"GenerateOnStartupOnlyWhenChanged", L"Generate on Startup only when changed");
    staged.hideDisabledEntries = ReadValidatedUiString(L"HideDisabledEntries", L"Hide disabled entries");
    staged.generateDesktopIconForDisabledEntries = ReadValidatedUiString(L"GenerateDesktopIconForDisabledEntries", L"Generate Desktop Icon for disabled entries");
    staged.deleteDisabledAssets = ReadValidatedUiString(L"DeleteDisabledAssets", L"Auto-delete disabled asset files");
    staged.wallpaperDetectionFallback = ReadValidatedUiString(L"WallpaperDetectionFallback", L"Fallback when selected path is invalid");
    staged.wallpaperDecodeLowMemory = ReadValidatedUiString(L"WallpaperDecodeLowMemory", L"Low-memory wallpaper decode");
    staged.wallpaperDecodeMaxLongEdgeLabel = ReadValidatedUiString(L"WallpaperDecodeMaxLongEdgeLabel", L"Wallpaper decode max edge: %s");
    staged.wallpaperDecodeAuto = ReadValidatedUiString(L"WallpaperDecodeAuto", L"auto");
    staged.wallpaperDecodePxText = ReadValidatedUiString(L"WallpaperDecodePxText", L"%d px");
    staged.liveWallpaperCaptureTitle = ReadValidatedUiString(L"LiveWallpaperCaptureTitle", L"Live Wallpaper Detection:");
    staged.liveWallpaperCapture = ReadValidatedUiString(L"LiveWallpaperCapture", L"Capture live wallpaper snapshot");
    staged.liveWallpaperCaptureScreenFallback = ReadValidatedUiString(L"LiveWallpaperCaptureScreenFallback", L"Unsafe screen fallback (may capture desktop)");
    staged.liveWallpaperCaptureDelayMsLabel = ReadValidatedUiString(L"LiveWallpaperCaptureDelayMsLabel", L"Capture delay: %d ms");
    staged.liveWallpaperCaptureRefreshMsLabel = ReadValidatedUiString(L"LiveWallpaperCaptureRefreshMsLabel", L"Capture refresh: %s");
    staged.liveWallpaperCaptureStartupRefreshMsLabel = ReadValidatedUiString(L"LiveWallpaperCaptureStartupRefreshMsLabel", L"Startup recapture: %s");
    staged.liveWallpaperCaptureStartupRefreshDurationMsLabel = ReadValidatedUiString(L"LiveWallpaperCaptureStartupRefreshDurationMsLabel", L"Startup recapture duration: %s");
    staged.liveWallpaperCaptureRefreshOnce = ReadValidatedUiString(L"LiveWallpaperCaptureRefreshOnce", L"once");
    staged.liveWallpaperCaptureOff = ReadValidatedUiString(L"LiveWallpaperCaptureOff", L"off");
    staged.liveWallpaperCaptureMsText = ReadValidatedUiString(L"LiveWallpaperCaptureMsText", L"%d ms");
    staged.liveWallpaperProviderNone = ReadValidatedUiString(L"LiveWallpaperProviderNone", L"None");
    staged.liveWallpaperProviderLive = ReadValidatedUiString(L"LiveWallpaperProviderLive", L"Live wallpaper");
    staged.generateScaleAuto = ReadValidatedUiString(L"GenerateScaleAuto", L"Auto: current DPI scale");
    staged.generateScaleAutoPreservesManualToggles = ReadValidatedUiString(L"GenerateScaleAutoPreservesManualToggles", L"Manual scale checkboxes are remembered but ignored while Auto is enabled.");
    staged.generateScale100 = ReadValidatedUiString(L"GenerateScale100", L"100%");
    staged.generateScale125 = ReadValidatedUiString(L"GenerateScale125", L"125%");
    staged.generateScale150 = ReadValidatedUiString(L"GenerateScale150", L"150%");
    staged.generateScale200 = ReadValidatedUiString(L"GenerateScale200", L"200%");
    staged.generateScale400 = ReadValidatedUiString(L"GenerateScale400", L"400%");
    staged.currentDpiScaleLabel = ReadValidatedUiString(L"CurrentDpiScaleLabel", L"Current DPI: %d%% (asset scale: %d%%)");
    staged.generatedAssetCache = ReadValidatedUiString(L"GeneratedAssetCache", L"Generated asset cache");
    staged.generatedAssetPrecache = ReadValidatedUiString(L"GeneratedAssetPrecache", L"Pre-cache slideshow wallpapers");
    staged.generatedAssetCacheMaxEntriesLabel = ReadValidatedUiString(L"GeneratedAssetCacheMaxEntriesLabel", L"Cache max entries: %d");
    staged.generatedAssetPrecacheMaxFilesLabel = ReadValidatedUiString(L"GeneratedAssetPrecacheMaxFilesLabel", L"Pre-cache max files: %d");
    staged.showMenuAsDropdown = ReadValidatedUiString(L"ShowMenuAsDropdown", L"Group settings into submenus");
    staged.notificationsTitle = ReadValidatedUiString(L"NotificationsTitle", L"Notifications:");
    staged.notificationsEnabled = ReadValidatedUiString(L"NotificationsEnabled", L"Enable notifications");
    staged.notifyOnStart = ReadValidatedUiString(L"NotifyOnStart", L"Notify when generation starts");
    staged.notifyOnSuccess = ReadValidatedUiString(L"NotifyOnSuccess", L"Notify when generation succeeds");
    staged.notifyOnFailure = ReadValidatedUiString(L"NotifyOnFailure", L"Notify when generation, wallpaper, or registration fails");
    staged.notifyOnBusy = ReadValidatedUiString(L"NotifyOnBusy", L"Notify when generation is already running");
    staged.notifyOnAlreadyRunning = ReadValidatedUiString(L"NotifyOnAlreadyRunning", L"Notify when the app is already running");
    staged.notifyOnSingleInstanceFailure = ReadValidatedUiString(L"NotifyOnSingleInstanceFailure", L"Notify when single-instance protection fails");
    staged.showConsole = ReadValidatedUiString(L"ShowConsole", L"Show Console");
    staged.generateNow = ReadValidatedUiString(L"GenerateNow", L"Update tile now");
    staged.trimWorkingSetOnIdle = ReadValidatedUiString(L"TrimWorkingSetOnIdle", L"Trim working set when idle");
    staged.trimWorkingSetOperation = ReadValidatedUiString(L"TrimWorkingSetOperation", L"SetProcessWorkingSetSize(trim idle working set)");
    staged.idleTrimIntervalMsLabel = ReadValidatedUiString(L"IdleTrimIntervalMsLabel", L"Idle trim interval: %s");
    staged.compactCrtHeapOnIdle = ReadValidatedUiString(L"CompactCrtHeapOnIdle", L"Compact CRT heap when idle");
    staged.keepGdiPlusLoaded = ReadValidatedUiString(L"KeepGdiPlusLoaded", L"Keep GDI+ loaded after image work");

    staged.loggingEnable = ReadValidatedUiString(L"LoggingEnable", L"Enable");
    staged.changePath = ReadValidatedUiString(L"ChangePath", L"Change path...");
    staged.renamePath = ReadValidatedUiString(L"RenamePath", L"Rename path...");
    staged.openInExplorer = ReadValidatedUiString(L"OpenInExplorer", L"Open in Explorer");
    staged.resetDefault = ReadValidatedUiString(L"ResetDefault", L"Reset to default");
    staged.showPowerShellLog = ReadValidatedUiString(L"ShowPowerShellLog", L"Show PowerShell Log");

    staged.logPathPrefix = ReadValidatedUiString(L"LogPathPrefix", L"Path: ");
    staged.logPathTitle = ReadValidatedUiString(L"LogPathTitle", L"Log Path");
    staged.psStatusPrefix = ReadValidatedUiString(L"PSStatusPrefix", L"PS Status: ");
    staged.psStatusTitle = ReadValidatedUiString(L"PSStatusTitle", L"PS Status");

    staged.disableFitting = ReadValidatedUiString(L"DisableFitting", L"Disable Fitting");
    staged.listenFit = ReadValidatedUiString(L"ListenFit", L"Listen Fit Mode");
    staged.fitModePrefix = ReadValidatedUiString(L"FitModePrefix", L"Fit Mode: ");
    staged.fitModeForced = ReadValidatedUiString(L"FitModeForced", L"Fit Mode: Fill (forced)");

    staged.exitText = ReadValidatedUiString(L"Exit", L"Exit");
    staged.shutdownPendingTitle = ReadValidatedUiString(L"ShutdownPendingTitle", L"Shutdown pending:");
    staged.shutdownPendingReason = ReadValidatedUiString(L"ShutdownPendingReason", L"Waiting for generation/registration: %s");
    staged.cancelShutdown = ReadValidatedUiString(L"CancelShutdown", L"Cancel shutdown");
    staged.forceShutdown = ReadValidatedUiString(L"ForceShutdown", L"Force shutdown");
    staged.shutdownDelayedNotification = ReadValidatedUiString(L"ShutdownDelayedNotification", L"Exit is waiting for generation/registration to finish: %s");
    staged.shutdownRequested = ReadValidatedUiString(L"ShutdownRequested", L"[i] Shutdown requested.");
    staged.shutdownCancelled = ReadValidatedUiString(L"ShutdownCancelled", L"[i] Shutdown cancelled.");
    staged.forceShutdownRequested = ReadValidatedUiString(L"ForceShutdownRequested", L"[!] Force shutdown requested.");
    staged.previousForceShutdownCleanupTitle = ReadValidatedUiString(L"PreviousForceShutdownCleanupTitle", L"Previous force shutdown");
    staged.previousForceShutdownCleanupWarning = ReadValidatedUiString(L"PreviousForceShutdownCleanupWarning", L"Previous run used Force shutdown while work was pending (%s). Skipped cleanup: %s. Downside: %s");

    staged.renameDialogTitle = ReadValidatedUiString(L"RenameDialogTitle", L"Rename Log Path");
    staged.renameDialogPrompt = ReadValidatedUiString(L"RenameDialogPrompt", L"Enter the new log file path.");
    staged.okText = ReadValidatedUiString(L"OKText", L"OK");
    staged.cancelText = ReadValidatedUiString(L"CancelText", L"Cancel");
    staged.errorTitle = ReadValidatedUiString(L"ErrorTitle", L"Error");
    staged.pathCannotBeEmpty = ReadValidatedUiString(L"PathCannotBeEmpty", L"Path cannot be empty.");

    staged.noPowerShellOutputTitle = ReadValidatedUiString(L"NoPowerShellOutputTitle", L"PowerShell Output");
    staged.noPowerShellOutput = ReadValidatedUiString(L"NoPowerShellOutput", L"No PowerShell output.");
    staged.powerShellOutputTruncated = ReadValidatedUiString(L"PowerShellOutputTruncated", L"[i] Output truncated for display; see the log for the full output (%d characters hidden).");

    staged.generateNowTitle = ReadValidatedUiString(L"GenerateNowTitle", L"Generate Now");
    staged.wallpaperNotFound = ReadValidatedUiString(L"WallpaperNotFound", L"Could not detect current wallpaper.");
    staged.currentWallpaperNotFound = ReadValidatedUiString(L"CurrentWallpaperNotFound", L"Could not detect current wallpaper.");

    staged.programStarting = ReadValidatedUiString(L"ProgramStarting", L"Program starting...");
    staged.desktopStubVersionSummary = ReadValidatedUiString(L"DesktopStubVersionSummary", L"[i] DesktopStub version: %s");
    staged.notificationTitle = ReadValidatedUiString(L"NotificationTitle", L"DesktopStub");
    staged.notificationGenerationStarted = ReadValidatedUiString(L"NotificationGenerationStarted", L"Wallpaper generation started.");
    staged.notificationGenerationSuccess = ReadValidatedUiString(L"NotificationGenerationSuccess", L"Wallpaper generation completed successfully.");
    staged.notificationGenerationFailed = ReadValidatedUiString(L"NotificationGenerationFailed", L"Wallpaper generation failed.");
    staged.notificationGenerationBusy = ReadValidatedUiString(L"NotificationGenerationBusy", L"Wallpaper generation is already running.");
    staged.notificationAlreadyRunning = ReadValidatedUiString(L"NotificationAlreadyRunning", L"DesktopStub is already running.");
    staged.notificationAlreadyRunningTrayPersistent = ReadValidatedUiString(L"NotificationAlreadyRunningTrayPersistent", L"DesktopStub is already running. Tray icon is enabled in the config, so it will stay visible after restart.");
    staged.notificationAlreadyRunningTraySession = ReadValidatedUiString(L"NotificationAlreadyRunningTraySession", L"DesktopStub is already running. Tray icon is visible for this session only; it will be hidden again after restart because TrayIcon=0 in the config.");
    staged.notificationSingleInstanceFailure = ReadValidatedUiString(L"NotificationSingleInstanceFailure", L"Single-instance protection failed; another copy may run.");
    staged.notificationTrayIconHidden = ReadValidatedUiString(L"NotificationTrayIconHidden", L"Tray icon hidden for this session. Run this executable again to restore it.");
    staged.manualGenerateTriggered = ReadValidatedUiString(L"ManualGenerateTriggered", L"Manual generate triggered.");
    staged.liveTileModeChanged = ReadValidatedUiString(L"LiveTileModeChanged", L"Live Tile mode changed.");
    staged.manifestTargetChanged = ReadValidatedUiString(L"ManifestTargetChanged", L"AppxManifest target changed.");
    staged.liveTileModeReregistrationQueued = ReadValidatedUiString(L"LiveTileModeReregistrationQueued", L"[i] Queued one-time Appx re-registration because Live Tile mode changed.");
    staged.liveTileModeReregistrationQueuedNoWallpaper = ReadValidatedUiString(L"LiveTileModeReregistrationQueuedNoWallpaper", L"[!] Live Tile mode changed; one-time Appx re-registration is pending but current wallpaper could not be detected.");
    staged.startingWallpaperGeneration = ReadValidatedUiString(L"StartingWallpaperGeneration", L"Starting wallpaper generation due to %s.");
    staged.wallpaperSource = ReadValidatedUiString(L"WallpaperSource", L"Wallpaper source: %s");
    staged.wallpaperImageLoaded = ReadValidatedUiString(L"WallpaperImageLoaded", L"[i] Wallpaper image loaded (%d x %d).");
    staged.wallpaperImageLoadedWic = ReadValidatedUiString(L"WallpaperImageLoadedWic", L"[i] Wallpaper image loaded with low-memory WIC decode: %lu x %lu (max long edge=%d).");
    staged.wallpaperImageLoadedGdiWicFallback = ReadValidatedUiString(L"WallpaperImageLoadedGdiWicFallback", L"[i] Wallpaper image loaded with GDI+ after low-memory WIC decode fallback: %d x %d (requested max long edge=%d).");
    staged.wallpaperImageLoadedWicDownscaled = ReadValidatedUiString(L"WallpaperImageLoadedWicDownscaled", L"[i] Wallpaper image loaded with low-memory WIC decode: %lu x %lu -> %lu x %lu (max long edge=%d).");
    staged.wallpaperImageLoadedWicMemoryConstrained = ReadValidatedUiString(L"WallpaperImageLoadedWicMemoryConstrained", L"[i] Wallpaper image loaded with low-memory WIC decode: %lu x %lu -> %lu x %lu (requested %lu x %lu; memory-limited from max long edge=%d).");
    staged.renderModeSummary = ReadValidatedUiString(L"RenderModeSummary", L"[i] Render fit mode: %s");
    staged.assetsDirectoryReady = ReadValidatedUiString(L"AssetsDirectoryReady", L"[i] Assets directory ready: %s");
    staged.failedLoadWallpaper = ReadValidatedUiString(L"FailedLoadWallpaper", L"Failed to load wallpaper image.");
    staged.iniEncodingNormalized = ReadValidatedUiString(L"IniEncodingNormalized", L"[i] INI file normalized to UTF-8 with BOM.");
    staged.skippingAssetDisabled = ReadValidatedUiString(L"SkippingAssetDisabled", L"Skipping %s (disabled in settings).");
    staged.skippingStaticAssetLiveTileMode = ReadValidatedUiString(L"SkippingStaticAssetLiveTileMode", L"Skipping %s (static manifest assets are disabled in Live Tile mode).");
    staged.generatedDesktopIconAsset = ReadValidatedUiString(L"GeneratedDesktopIconAsset", L"Generated desktop icon for disabled %s");
    staged.activeScales = ReadValidatedUiString(L"ActiveScales", L"[i] Active scales: %s");
    staged.savedAsset = ReadValidatedUiString(L"SavedAsset", L"Saved %s");
    staged.savedScaledAsset = ReadValidatedUiString(L"SavedScaledAsset", L"Saved %s (scale %d%%)");
    staged.generatedAssetCacheHit = ReadValidatedUiString(L"GeneratedAssetCacheHit", L"[i] Reused cached generated assets: %s");
    staged.generatedAssetCacheSaved = ReadValidatedUiString(L"GeneratedAssetCacheSaved", L"[i] Saved generated asset cache: %s");
    staged.generatedAssetCacheSummary = ReadValidatedUiString(L"GeneratedAssetCacheSummary", L"[i] Generated asset cache: %s (max entries=%d)");
    staged.generatedAssetPrecacheSaved = ReadValidatedUiString(L"GeneratedAssetPrecacheSaved", L"[i] Precached generated assets: %s");
    staged.generatedAssetPrecacheSummary = ReadValidatedUiString(L"GeneratedAssetPrecacheSummary", L"[i] Generated asset pre-cache: %s (max files=%d)");
    staged.generatedAssetPrecacheInactive = ReadValidatedUiString(L"GeneratedAssetPrecacheInactive", L"[i] Generated asset pre-cache is configured on but inactive because generated asset cache is disabled or max entries is 0.");
    staged.failedSaveAsset = ReadValidatedUiString(L"FailedSaveAsset", L"Failed to save %s");
    staged.failedSaveScaledAsset = ReadValidatedUiString(L"FailedSaveScaledAsset", L"Failed to save %s (scale %d%%)");
    staged.savePngInvalidInput = ReadValidatedUiString(L"SavePngInvalidInput", L"[!] SavePNG skipped for %s: invalid bitmap, path, or PNG encoder.");
    staged.savePngGdiFailure = ReadValidatedUiString(L"SavePngGdiFailure", L"[!] SavePNG GDI+ save failed for %s (status=%d).");
    staged.savePngReplaceFailed = ReadValidatedUiString(L"SavePngReplaceFailed", L"[!] SavePNG replace failed for %s (temp=%s).");
    staged.savePngReplaceRetrying = ReadValidatedUiString(L"SavePngReplaceRetrying", L"[!] SavePNG replace attempt %d/%d failed for %s (error %lu: %s); retrying in %d ms.");
    staged.deletedDisabledAsset = ReadValidatedUiString(L"DeletedDisabledAsset", L"[i] Deleted disabled asset file: %s");
    staged.failedDeleteDisabledAsset = ReadValidatedUiString(L"FailedDeleteDisabledAsset", L"[!] Failed to delete disabled asset file: %s");

    staged.reRegisteringManifest = ReadValidatedUiString(L"ReRegisteringManifest", L"Re-registering AppxManifest due to regenerated assets.");
    staged.updatingLiveTile = ReadValidatedUiString(L"UpdatingLiveTile", L"Updating Live Tile from regenerated assets.");
    staged.reRegisteringManifestForLiveTileModeChange = ReadValidatedUiString(L"ReRegisteringManifestForLiveTileModeChange", L"Re-registering AppxManifest once because Live Tile mode changed.");
    staged.liveTileModeReregistrationComplete = ReadValidatedUiString(L"LiveTileModeReregistrationComplete", L"[i] Live Tile mode change re-registration completed.");
    staged.appxManifestCreated = ReadValidatedUiString(L"AppxManifestCreated", L"[i] Created AppxManifest.xml: %s");
    staged.appxManifestExisting = ReadValidatedUiString(L"AppxManifestExisting", L"[i] Using existing AppxManifest.xml: %s");
    staged.appxManifestRegenerated = ReadValidatedUiString(L"AppxManifestRegenerated", L"[i] Regenerated AppxManifest.xml from configured defaults: %s");
    staged.appxManifestVersionUpdated = ReadValidatedUiString(L"AppxManifestVersionUpdated", L"[i] Updated AppxManifest.xml package version to match DesktopStub: %s");
    staged.appxDowngradePromptTitle = ReadValidatedUiString(L"AppxDowngradePromptTitle", L"{Product} Registration (0x80073D06)");
    staged.appxDowngradePromptMessage = ReadValidatedUiString(L"AppxDowngradePromptMessage", L"AppX registration failed with error 0x80073D06 because a higher version of this {Product} package is already installed.\\r\\n\\r\\nThis happens when downgrading {Product} or switching to an older build.\\r\\n\\r\\nDo you want to uninstall the currently installed higher-version package for this user and re-register this version now?");
    staged.appxManifestCreateFailed = ReadValidatedUiString(L"AppxManifestCreateFailed", L"[!] Failed to create AppxManifest.xml: %s");
    staged.appxManifestRegenerateFailed = ReadValidatedUiString(L"AppxManifestRegenerateFailed", L"[!] Failed to regenerate AppxManifest.xml: %s");
    staged.manifestPath = ReadValidatedUiString(L"ManifestPath", L"Manifest path: %s");
    staged.usingComRegistration = ReadValidatedUiString(L"UsingComRegistration", L"Using COM Appx registration...");
    staged.comRegistrationUri = ReadValidatedUiString(L"ComRegistrationUri", L"[i] COM registration URI: %s");
    staged.comRegistrationTimeoutDetails = ReadValidatedUiString(L"ComRegistrationTimeoutDetails", L"[i] COM registration timeout=%s, cancel wait=%d ms");
    staged.comRegistrationHelperSummary = ReadValidatedUiString(L"ComRegistrationHelperSummary", L"[i] COM registration isolation helper: %s");
    staged.comRegistrationHelperStarted = ReadValidatedUiString(L"ComRegistrationHelperStarted", L"[i] COM registration helper started (pid=%lu).");
    staged.comRegistrationHelperExitCode = ReadValidatedUiString(L"ComRegistrationHelperExitCode", L"[i] COM registration helper exited with code 0x%08X.");
    staged.comRegistrationHelperCrashed = ReadValidatedUiString(L"ComRegistrationHelperCrashed", L"[!] COM registration helper crashed or was terminated (exit code 0x%08X).");
    staged.comRegistrationHelperTimedOut = ReadValidatedUiString(L"ComRegistrationHelperTimedOut", L"[!] COM registration helper timed out.");
    staged.comRegistrationHelperTerminateFailed = ReadValidatedUiString(L"ComRegistrationHelperTerminateFailed", L"[!] Failed to terminate timed-out COM registration helper (pid=%lu).");
    staged.comRegistrationHelperStillRunning = ReadValidatedUiString(L"ComRegistrationHelperStillRunning", L"[!] COM registration helper is still running after terminate wait (pid=%lu).");
    staged.comRegistrationHelperTerminated = ReadValidatedUiString(L"ComRegistrationHelperTerminated", L"[i] COM registration helper terminated after timeout (pid=%lu).");
    staged.invalidManifestPath = ReadValidatedUiString(L"InvalidManifestPath", L"Invalid manifest path.");
    staged.comRegistrationSuccess = ReadValidatedUiString(L"ComRegistrationSuccess", L"COM registration success.");
    staged.comRegistrationTimedOut = ReadValidatedUiString(L"ComRegistrationTimedOut", L"COM registration timed out.");
    staged.comRegistrationFailed = ReadValidatedUiString(L"ComRegistrationFailed", L"COM registration failed; falling back to PowerShell registration.");
    staged.comRegistrationCancelStillRunning = ReadValidatedUiString(L"ComRegistrationCancelStillRunning", L"COM registration is still running after cancel; PowerShell fallback skipped to avoid concurrent registration.");
    staged.comRegistrationFallbackSkippedAfterTimeout = ReadValidatedUiString(L"ComRegistrationFallbackSkippedAfterTimeout", L"COM registration timeout is unresolved; PowerShell fallback skipped to avoid concurrent registration.");
    staged.comRegistrationException = ReadValidatedUiString(L"ComRegistrationException", L"COM registration threw exception: 0x%08X");
    staged.comExceptionMessage = ReadValidatedUiString(L"ComExceptionMessage", L"COM message: %s");
    staged.launchingPowerShellRegistration = ReadValidatedUiString(L"LaunchingPowerShellRegistration", L"Launching PowerShell registration...");
    staged.powerShellCommand = ReadValidatedUiString(L"PowerShellCommand", L"Command: %s");
    staged.powerShellLaunchDetails = ReadValidatedUiString(L"PowerShellLaunchDetails", L"[i] PowerShell executable: %s (timeout=%s, poll=%d ms, terminate wait=%d ms)");
    staged.powerShellExeInvalidPath = ReadValidatedUiString(L"PowerShellExeInvalidPath", L"PowerShellExe must be a local absolute path; using default: %s");
    staged.powerShellProcessStarted = ReadValidatedUiString(L"PowerShellProcessStarted", L"[i] PowerShell process started (pid=%lu).");
    staged.powerShellTerminateRequested = ReadValidatedUiString(L"PowerShellTerminateRequested", L"[!] Terminating timed-out PowerShell process (pid=%lu).");
    staged.powerShellTerminateFailed = ReadValidatedUiString(L"PowerShellTerminateFailed", L"[!] Failed to terminate timed-out PowerShell process (pid=%lu).");
    staged.powerShellStillRunningAfterTimeout = ReadValidatedUiString(L"PowerShellStillRunningAfterTimeout", L"[!] PowerShell process is still running after terminate wait (pid=%lu).");
    staged.powerShellTerminatedAfterTimeout = ReadValidatedUiString(L"PowerShellTerminatedAfterTimeout", L"[i] PowerShell process terminated after timeout (pid=%lu).");
    staged.powerShellCompleted = ReadValidatedUiString(L"PowerShellCompleted", L"PowerShell registration completed successfully.");
    staged.powerShellTimedOut = ReadValidatedUiString(L"PowerShellTimedOut", L"PowerShell registration timed out.");
    staged.powerShellOutputLimitExceededLog = ReadValidatedUiString(L"PowerShellOutputLimitExceededLog", L"PowerShell output exceeded the configured limit (pid %lu); output was truncated and the process was terminated.");
    staged.powerShellOutputLimitExceededMessage = ReadValidatedUiString(L"PowerShellOutputLimitExceededMessage", L"PowerShell output exceeded the configured limit and the process was terminated.");
    staged.powerShellWaitFailedMessage = ReadValidatedUiString(L"PowerShellWaitFailedMessage", L"Waiting for PowerShell failed (Win32 error %lu).");
    staged.powerShellErrorSideloadDisabled = ReadValidatedUiString(L"PowerShellErrorSideloadDisabled", L"PowerShell error: Enable sideloading first!");
    staged.powerShellErrorCode = ReadValidatedUiString(L"PowerShellErrorCode", L"PowerShell registration failed with exit code 0x%08X.");
    staged.powerShellOutputFollows = ReadValidatedUiString(L"PowerShellOutputFollows", L"PowerShell output follows:");
    staged.powerShellRegistrationFailed = ReadValidatedUiString(L"PowerShellRegistrationFailed", L"PowerShell registration did not complete successfully.");
    staged.assetGenerationFinished = ReadValidatedUiString(L"AssetGenerationFinished", L"Asset generation and registration finished successfully.");
    staged.assetGenerationLiveTileFinished = ReadValidatedUiString(L"AssetGenerationLiveTileFinished", L"Asset generation and Live Tile update finished successfully.");
    staged.assetGenerationFailed = ReadValidatedUiString(L"AssetGenerationFailed", L"Asset generation did not complete successfully.");
    staged.appRegistrationFailed = ReadValidatedUiString(L"AppRegistrationFailed", L"App registration did not complete successfully.");
    staged.liveTileUpdateSuccess = ReadValidatedUiString(L"LiveTileUpdateSuccess", L"Live Tile update completed successfully.");
    staged.liveTileUpdateFailed = ReadValidatedUiString(L"LiveTileUpdateFailed", L"Live Tile update did not complete successfully.");
    staged.liveTileUpdateRequiresIdentity = ReadValidatedUiString(L"LiveTileUpdateRequiresIdentity", L"Live Tile update requires package identity; launch through the registered package entry.");
    staged.liveTileUpdateNoUsableAssets = ReadValidatedUiString(L"LiveTileUpdateNoUsableAssets", L"Live Tile update failed: no valid tile assets were available.");
    staged.liveTileUpdateException = ReadValidatedUiString(L"LiveTileUpdateException", L"Live Tile update threw exception: 0x%08X");
    staged.liveTileUpdateMessage = ReadValidatedUiString(L"LiveTileUpdateMessage", L"Live Tile message: %s");
    staged.liveTilePackageIdentity = ReadValidatedUiString(L"LiveTilePackageIdentity", L"[i] Live Tile package identity: %s");
    staged.liveTilePackagedHelperReportedSuccess = ReadValidatedUiString(L"LiveTilePackagedHelperReportedSuccess", L"[i] Packaged Live Tile helper reported success.");
    staged.liveTilePackagedBrokerReportedSuccess = ReadValidatedUiString(L"LiveTilePackagedBrokerReportedSuccess", L"[i] Packaged WinRT Live Tile broker reported success.");
    staged.liveTilePackagedHelperNoSuccess = ReadValidatedUiString(L"LiveTilePackagedHelperNoSuccess", L"Packaged Live Tile helper did not report success after activation: %s (package=%s, pid=%lu).");
    staged.liveTileClearHelperNoSuccess = ReadValidatedUiString(L"LiveTileClearHelperNoSuccess", L"Packaged Live Tile clear helper did not report success after activation: %s (package=%s, pid=%lu).");
    staged.liveTileClearHelperExitFailed = ReadValidatedUiString(L"LiveTileClearHelperExitFailed", L"Packaged Live Tile clear helper reported success but did not exit safely: %s (package=%s, pid=%lu, wait=%lu, error=%lu).");
    staged.liveTileUpdateRequiresIdentityDetails = ReadValidatedUiString(L"LiveTileUpdateRequiresIdentityDetails", L"Live Tile update requires package identity (GetCurrentPackageFullName failed, error=%lu).");
    staged.liveTileXmlEmpty = ReadValidatedUiString(L"LiveTileXmlEmpty", L"Live Tile XML is empty.");
    staged.liveTileUpdateFailedHresult = ReadValidatedUiString(L"LiveTileUpdateFailedHresult", L"Live Tile update failed, hresult=0x%s");
    staged.liveTileUpdateFailedException = ReadValidatedUiString(L"LiveTileUpdateFailedException", L"Live Tile update failed: %s");
    staged.liveTileClearRequiresIdentityDetails = ReadValidatedUiString(L"LiveTileClearRequiresIdentityDetails", L"Live Tile clear requires package identity (GetCurrentPackageFullName failed, error=%lu).");
    staged.liveTileClearFailedHresult = ReadValidatedUiString(L"LiveTileClearFailedHresult", L"Live Tile clear failed, hresult=0x%s");
    staged.liveTileClearFailedException = ReadValidatedUiString(L"LiveTileClearFailedException", L"Live Tile clear failed: %s");
    staged.liveTileClearRequestWriteFailed = ReadValidatedUiString(L"LiveTileClearRequestWriteFailed", L"Failed to write the packaged Live Tile clear request: %s (error=%lu).");
    staged.liveTileErrorMessageSuffix = ReadValidatedUiString(L"LiveTileErrorMessageSuffix", L", message=%s");
    staged.liveTileNoPendingXmlOrAssets = ReadValidatedUiString(L"LiveTileNoPendingXmlOrAssets", L"No pending Live Tile XML and no usable stable live-tile assets were found.");
    staged.powerShellPackageLookupFailed = ReadValidatedUiString(L"PowerShellPackageLookupFailed", L"PowerShell package lookup failed");
    staged.powerShellPackageLookupNoPackage = ReadValidatedUiString(L"PowerShellPackageLookupNoPackage", L"PowerShell package lookup returned no package for identity name %s.");
    staged.powerShellPackageLookupIncomplete = ReadValidatedUiString(L"PowerShellPackageLookupIncomplete", L"PowerShell package lookup returned incomplete package identity: %s");
    staged.powerShellPackageLookupFound = ReadValidatedUiString(L"PowerShellPackageLookupFound", L"[i] PowerShell package lookup found Live Tile helper package: %s");
    staged.liveTilePowerShellFailureDetailsSuffix = ReadValidatedUiString(L"LiveTilePowerShellFailureDetailsSuffix", L": %s");
    staged.liveTilePowerShellOutputDetailsSuffix = ReadValidatedUiString(L"LiveTilePowerShellOutputDetailsSuffix", L"; output=%s");
    staged.liveTilePackageLookupFallbackFailure = ReadValidatedUiString(L"LiveTilePackageLookupFallbackFailure", L"%s PowerShell fallback: %s");
    staged.liveTileWinRtPackageLookupNoPackage = ReadValidatedUiString(L"LiveTileWinRtPackageLookupNoPackage", L"WinRT package lookup returned no package for identity name %s.");
    staged.liveTileWinRtPackageLookupFailedHresult = ReadValidatedUiString(L"LiveTileWinRtPackageLookupFailedHresult", L"WinRT package lookup failed, hresult=0x%s");
    staged.liveTileWinRtPackageLookupFailedException = ReadValidatedUiString(L"LiveTileWinRtPackageLookupFailedException", L"WinRT package lookup failed: %s");
    staged.liveTilePackageLookupFound = ReadValidatedUiString(L"LiveTilePackageLookupFound", L"[i] %s package lookup found Live Tile helper package: %s");
    staged.liveTileExistingPackageRefresh = ReadValidatedUiString(L"LiveTileExistingPackageRefresh", L"[i] Win8/8.1 broker app mode is enabled; refreshing Appx registration once this process so the registered executable/manifest is current: %s");
    staged.liveTilePackageLookupNotFound = ReadValidatedUiString(L"LiveTilePackageLookupNotFound", L"[i] Registered package for Live Tile helper was not found: %s");
    staged.liveTilePrepareManifestForHelperFailed = ReadValidatedUiString(L"LiveTilePrepareManifestForHelperFailed", L"Failed to prepare AppxManifest.xml for Live Tile helper registration: %s (error=%lu).");
    staged.liveTileRegisteringManifestBroker = ReadValidatedUiString(L"LiveTileRegisteringManifestBroker", L"[i] Registering AppxManifest once so the packaged WinRT Live Tile broker can be activated.");
    staged.liveTileRegisteringManifestHelper = ReadValidatedUiString(L"LiveTileRegisteringManifestHelper", L"[i] Registering AppxManifest once so the packaged Live Tile helper can be activated.");
    staged.liveTileRegistrationBlockedRemoving = ReadValidatedUiString(L"LiveTileRegistrationBlockedRemoving", L"[i] Re-registration was blocked for existing development package %s; removing it and retrying once.");
    staged.liveTileHelperRegistrationFailed = ReadValidatedUiString(L"LiveTileHelperRegistrationFailed", L"Live Tile helper package registration failed: %s");
    staged.liveTileContinueExistingPackage = ReadValidatedUiString(L"LiveTileContinueExistingPackage", L"[!] %s Continuing with the already registered package: %s");
    staged.liveTileHelperRegistrationVerifying = ReadValidatedUiString(L"LiveTileHelperRegistrationVerifying", L"[i] Live Tile helper package registration completed; verifying package identity.");
    staged.liveTileHelperPackageReady = ReadValidatedUiString(L"LiveTileHelperPackageReady", L"[i] Registered package ready for Live Tile helper: %s");
    staged.liveTileHelperPackageMissingAfterRegister = ReadValidatedUiString(L"LiveTileHelperPackageMissingAfterRegister", L"Live Tile helper package registration completed, but the package still could not be found: %s");
    staged.win8LiveTileBackgroundTaskMissingDll = ReadValidatedUiString(L"Win8LiveTileBackgroundTaskMissingDll", L"[!] Experimental Win8/8.1 background task helper enabled, but DLL is missing: %s");
    staged.liveTilePrepareManifestForBackgroundTaskFailed = ReadValidatedUiString(L"LiveTilePrepareManifestForBackgroundTaskFailed", L"Failed to prepare AppxManifest.xml for background task registration: %s (error=%lu).");
    staged.liveTileRegisteringBackgroundTaskManifest = ReadValidatedUiString(L"LiveTileRegisteringBackgroundTaskManifest", L"[i] Registering AppxManifest for experimental Win8/8.1 background task helper.");
    staged.liveTileBackgroundTaskRegistrationFailed = ReadValidatedUiString(L"LiveTileBackgroundTaskRegistrationFailed", L"Background task helper package registration failed");
    staged.liveTileBackgroundTaskRegistrationVerifying = ReadValidatedUiString(L"LiveTileBackgroundTaskRegistrationVerifying", L"[i] Background task helper package registration completed; verifying package identity.");
    staged.liveTileBackgroundTaskPackageMissingAfterRegister = ReadValidatedUiString(L"LiveTileBackgroundTaskPackageMissingAfterRegister", L"Background task helper package registration completed, but the package could not be found: %s");
    staged.liveTileBackgroundAccessRequestReturned = ReadValidatedUiString(L"LiveTileBackgroundAccessRequestReturned", L"[i] BackgroundExecutionManager::RequestAccessAsync returned %s (%d).");
    staged.liveTileBackgroundTaskRemovingPrevious = ReadValidatedUiString(L"LiveTileBackgroundTaskRemovingPrevious", L"[i] Removing previous background task registration: %s");
    staged.liveTileBackgroundTaskRegistered = ReadValidatedUiString(L"LiveTileBackgroundTaskRegistered", L"[i] Registered experimental Live Tile background task: %s -> %s");
    staged.liveTileBackgroundTaskRequestReturned = ReadValidatedUiString(L"LiveTileBackgroundTaskRequestReturned", L"[i] ApplicationTrigger.RequestAsync returned %s (%d).");
    staged.liveTileBackgroundTaskRequestFailed = ReadValidatedUiString(L"LiveTileBackgroundTaskRequestFailed", L"ApplicationTrigger.RequestAsync returned %s.");
    staged.liveTileBackgroundTaskReportedSuccess = ReadValidatedUiString(L"LiveTileBackgroundTaskReportedSuccess", L"[i] Packaged Live Tile background task reported success.");
    staged.liveTileBackgroundTaskNoSuccess = ReadValidatedUiString(L"LiveTileBackgroundTaskNoSuccess", L"ApplicationTrigger returned %s, but the background task did not report Live Tile success.");
    staged.liveTileBackgroundTaskFailedHresult = ReadValidatedUiString(L"LiveTileBackgroundTaskFailedHresult", L"Experimental Live Tile background task path failed, hresult=0x%s");
    staged.liveTileBackgroundTaskFailedException = ReadValidatedUiString(L"LiveTileBackgroundTaskFailedException", L"Experimental Live Tile background task path failed: %s");
    staged.liveTileBackgroundTaskSkippedUnpackaged = ReadValidatedUiString(L"LiveTileBackgroundTaskSkippedUnpackaged", L"ApplicationTrigger background task path skipped: current process has no package identity.");
    staged.liveTileBackgroundTaskUnavailable = ReadValidatedUiString(L"LiveTileBackgroundTaskUnavailable", L"[!] Experimental Win8/8.1 background task Live Tile helper unavailable; falling back: %s");
    staged.liveTileOopRoInitializeFailed = ReadValidatedUiString(L"LiveTileOopRoInitializeFailed", L"RoInitialize failed before activating Live Tile OOP server, hresult=0x%s");
    staged.liveTileOopActivateFailed = ReadValidatedUiString(L"LiveTileOopActivateFailed", L"RoActivateInstance(%s) failed, hresult=0x%s");
    staged.liveTileOopActivated = ReadValidatedUiString(L"LiveTileOopActivated", L"[i] Packaged Live Tile OOP server activated: %s (package=%s)");
    staged.liveTileOopReportedSuccess = ReadValidatedUiString(L"LiveTileOopReportedSuccess", L"[i] Packaged Live Tile OOP server reported success.");
    staged.liveTileOopNoSuccess = ReadValidatedUiString(L"LiveTileOopNoSuccess", L"RoActivateInstance(%s) returned success, but the helper did not report Live Tile success.");
    staged.liveTileOopActivationFailedFallback = ReadValidatedUiString(L"LiveTileOopActivationFailedFallback", L"[!] Packaged Live Tile OOP server activation failed; falling back to packaged broker/helper activation: %s");
    staged.liveTileActivationCoInitializeFailed = ReadValidatedUiString(L"LiveTileActivationCoInitializeFailed", L"CoInitializeEx failed, hresult=0x%s");
    staged.liveTileActivationManagerCreateFailed = ReadValidatedUiString(L"LiveTileActivationManagerCreateFailed", L"CoCreateInstance(IApplicationActivationManager) failed, hresult=0x%s");
    staged.liveTileActivateApplicationFailed = ReadValidatedUiString(L"LiveTileActivateApplicationFailed", L"ActivateApplication(%s) failed, hresult=0x%s");
    staged.liveTileRegisteredPackageActivated = ReadValidatedUiString(L"LiveTileRegisteredPackageActivated", L"[i] Activated registered package application: %s (package=%s, pid=%lu)");
    staged.liveTilePendingXmlMirrored = ReadValidatedUiString(L"LiveTilePendingXmlMirrored", L"[i] Mirrored pending Live Tile XML to package LocalState: %s");
    staged.liveTilePendingXmlMirrorFailed = ReadValidatedUiString(L"LiveTilePendingXmlMirrorFailed", L"[!] Failed to mirror pending Live Tile XML to package LocalState: %s (error=%lu)");
    staged.liveTileActivateReturnedSuccessWithHelperSuccess = ReadValidatedUiString(L"LiveTileActivateReturnedSuccessWithHelperSuccess", L"[i] ActivateApplication(%s) returned hresult=0x%s, but the packaged helper reported Live Tile success; treating as success.");
    staged.liveTilePendingXmlWriteFailed = ReadValidatedUiString(L"LiveTilePendingXmlWriteFailed", L"Failed to write pending Live Tile XML: %s (error=%lu).");
    staged.liveTilePendingXmlWritten = ReadValidatedUiString(L"LiveTilePendingXmlWritten", L"[i] Pending Live Tile XML written for packaged Live Tile helper: %s");
    staged.liveTileHelperModeBroker = ReadValidatedUiString(L"LiveTileHelperModeBroker", L"[i] Win8/8.1 Live Tile helper mode: packaged WinRT broker app.");
    staged.liveTileHelperModeLegacy = ReadValidatedUiString(L"LiveTileHelperModeLegacy", L"[i] Win8/8.1 Live Tile helper mode: legacy activation stub.");
    staged.liveTilePackagedBrokerActivated = ReadValidatedUiString(L"LiveTilePackagedBrokerActivated", L"[i] Packaged WinRT Live Tile broker activated: %s (package=%s, pid=%lu)");
    staged.liveTilePackagedHelperActivated = ReadValidatedUiString(L"LiveTilePackagedHelperActivated", L"[i] Packaged Live Tile activation helper activated: %s (package=%s, pid=%lu)");
    staged.liveTileActivationFailureSummary = ReadValidatedUiString(L"LiveTileActivationFailureSummary", L"background task activation failed: %s; OOP server activation failed: %s; packaged broker/helper activation failed: %s");
    staged.appxActivationRequestReceived = ReadValidatedUiString(L"AppxActivationRequestReceived", L"[i] AppX activation request received: %s");
    staged.generationUnhandledException = ReadValidatedUiString(L"GenerationUnhandledException", L"[!] Generation worker caught an unhandled exception: %s");
    staged.generationThreadStartFailed = ReadValidatedUiString(L"GenerationThreadStartFailed", L"[!] Failed to start generation worker thread: %s");
    staged.generatedAssetPrecacheFailed = ReadValidatedUiString(L"GeneratedAssetPrecacheFailed", L"[w] Generated asset pre-cache failed: %s");
    staged.liveTileDeferredUntilPackagedRelaunch = ReadValidatedUiString(L"LiveTileDeferredUntilPackagedRelaunch", L"[i] Live Tile update deferred until the packaged relaunch starts with package identity.");
    staged.liveTileRequestThroughActivationStub = ReadValidatedUiString(L"LiveTileRequestThroughActivationStub", L"[i] Current process is unpackaged; requesting Live Tile update through the Win8/8.1 packaged activation stub.");
    staged.pollBaselineUpdatedAfterFailedGeneration = ReadValidatedUiString(L"PollBaselineUpdatedAfterFailedGeneration", L"[i] Poll baseline updated after failed generation attempt to avoid retrying the same wallpaper change endlessly.");
    staged.pollThreadUnhandledException = ReadValidatedUiString(L"PollThreadUnhandledException", L"[!] Wallpaper poll thread stopped after an unhandled exception: %s");
    staged.pollThreadStartFailed = ReadValidatedUiString(L"PollThreadStartFailed", L"[!] Failed to start wallpaper poll thread: %s");
    staged.unknownException = ReadValidatedUiString(L"UnknownException", L"unknown exception");
    staged.skippingRegistrationDueToAssetFailure = ReadValidatedUiString(L"SkippingRegistrationDueToAssetFailure", L"[!] Skipping Appx registration because asset generation failed.");
    staged.skippingLiveTileUpdateDueToAssetFailure = ReadValidatedUiString(L"SkippingLiveTileUpdateDueToAssetFailure", L"[!] Skipping Live Tile update because asset generation failed.");
    staged.createAssetsDirectoryOperation = ReadValidatedUiString(L"CreateAssetsDirectoryOperation", L"Create Assets directory");
    staged.missingManifestAssets = ReadValidatedUiString(L"MissingManifestAssets", L"[!] Registration failed and manifest assets are missing or invalid: %s");
    staged.notificationMissingManifestAssets = ReadValidatedUiString(L"NotificationMissingManifestAssets", L"Registration failed; one or more manifest assets are missing or invalid.");
    staged.registrationBlockedUnresolved = ReadValidatedUiString(L"RegistrationBlockedUnresolved", L"[!] Registration skipped because a previous registration is unresolved: %s");
    staged.registrationUnresolvedMarked = ReadValidatedUiString(L"RegistrationUnresolvedMarked", L"[!] Registration marked unresolved: %s");
    staged.registrationUnresolvedCleared = ReadValidatedUiString(L"RegistrationUnresolvedCleared", L"[i] Previous unresolved registration finished: %s");
    staged.registrationUnresolvedExpired = ReadValidatedUiString(L"RegistrationUnresolvedExpired", L"[!] Previous unresolved registration block expired; allowing registration again: %s");

    staged.changeConfirmed = ReadValidatedUiString(L"ChangeConfirmed", L"Change confirmed; regeneration allowed after debounce.");
    staged.wallpaperAndFitChangeDetected = ReadValidatedUiString(L"WallpaperAndFitChangeDetected", L"Wallpaper and fit mode change detected.");
    staged.wallpaperChangeDetected = ReadValidatedUiString(L"WallpaperChangeDetected", L"Wallpaper change detected.");
    staged.wallpaperDetectionEmptyDuringPoll = ReadValidatedUiString(L"WallpaperDetectionEmptyDuringPoll", L"[!] Wallpaper change ignored: wallpaper detection returned empty.");
    staged.wallpaperDetectionEmptyUsingLast = ReadValidatedUiString(L"WallpaperDetectionEmptyUsingLast", L"[!] Wallpaper detection returned empty during a fit/DPI-only change; using the last valid wallpaper path: %s");
    staged.wallpaperDetectionMethodFailed = ReadValidatedUiString(L"WallpaperDetectionMethodFailed", L"[!] Wallpaper detection method %s did not return a wallpaper path.");
    staged.wallpaperDetectionMethodReturnedInvalid = ReadValidatedUiString(L"WallpaperDetectionMethodReturnedInvalid", L"[!] Wallpaper detection method %s returned an unusable path: %s");
    staged.wallpaperDetectionFallbackSelected = ReadValidatedUiString(L"WallpaperDetectionFallbackSelected", L"[i] Wallpaper detection fallback selected %s: %s");
    staged.wallpaperDetectionFallbackDisabled = ReadValidatedUiString(L"WallpaperDetectionFallbackDisabled", L"[!] Wallpaper detection fallback disabled; using %s result as-is.");
    staged.fitModeChangeDetected = ReadValidatedUiString(L"FitModeChangeDetected", L"Fit mode change detected.");
    staged.dpiScaleChangeDetected = ReadValidatedUiString(L"DpiScaleChangeDetected", L"DPI scale change detected.");
    staged.enabledText = ReadValidatedUiString(L"EnabledText", L"enabled");
    staged.disabledText = ReadValidatedUiString(L"DisabledText", L"disabled");
    staged.onText = ReadValidatedUiString(L"OnText", L"on");
    staged.offText = ReadValidatedUiString(L"OffText", L"off");

    staged.trayTip = ReadValidatedUiString(L"TrayTip", L"DesktopStub");
    staged.versionLabel = ReadValidatedUiString(L"VersionLabel", L"Version: %s");
    staged.exeLabel = ReadValidatedUiString(L"ExeLabel", L"[i] EXE: %s");
    staged.iniLabel = ReadValidatedUiString(L"IniLabel", L"[i] INI: %s");
    staged.logFileLabel = ReadValidatedUiString(L"LogFileLabel", L"[i] Log file: %s");
    staged.timingLog = ReadValidatedUiString(L"TimingLog", L"[i] Timing: %s = %d ms");
    staged.timingPreLogInitialization = ReadValidatedUiString(L"TimingPreLogInitialization", L"pre-log initialization");
    staged.timingIniDefaultStringLoading = ReadValidatedUiString(L"TimingIniDefaultStringLoading", L"INI/default/string loading");
    staged.timingGdiStartup = ReadValidatedUiString(L"TimingGdiStartup", L"GDI+ startup");
    staged.timingAssetGeneration = ReadValidatedUiString(L"TimingAssetGeneration", L"asset generation");
    staged.timingAppRegistration = ReadValidatedUiString(L"TimingAppRegistration", L"app registration");
    staged.timingLiveTileUpdate = ReadValidatedUiString(L"TimingLiveTileUpdate", L"Live Tile update");
    staged.timingGenerationTotal = ReadValidatedUiString(L"TimingGenerationTotal", L"generation total");
    staged.powerShellRegistrationSummary = ReadValidatedUiString(L"PowerShellRegistrationSummary", L"[i] PowerShell registration: %s");
    staged.usePowerShellSummary = ReadValidatedUiString(L"UsePowerShellSummary", L"[i] UsePowerShell = %d (%s)");
    staged.liveTileUpdateSummary = ReadValidatedUiString(L"LiveTileUpdateSummary", L"[i] Live Tile update mode: %s");
    staged.liveTileTemplateStyleSummary = ReadValidatedUiString(L"LiveTileTemplateStyleSummary", L"[i] Windows 10 Live Tile template style: %s");
    staged.liveTileBrandingSummary = ReadValidatedUiString(L"LiveTileBrandingSummary", L"[i] Windows 10 Live Tile branding: %s");
    staged.contentSourceSummary = ReadValidatedUiString(L"ContentSourceSummary", L"[i] Content source saved as %s; the monitor will apply it.");
    staged.rssFeedSettingChanged = ReadValidatedUiString(L"RssFeedSettingChanged", L"[i] RSS setting changed: %s = %s");
    staged.manifestTargetSummary = ReadValidatedUiString(L"ManifestTargetSummary", L"[i] AppxManifest target: %s");
    staged.wallpaperDetectionFallbackSummary = ReadValidatedUiString(L"WallpaperDetectionFallbackSummary", L"[i] Wallpaper detection fallback on invalid path: %s");
    staged.liveWallpaperCaptureSummary = ReadValidatedUiString(L"LiveWallpaperCaptureSummary", L"[i] Live wallpaper capture: %s (delay=%d ms, refresh=%s)");
    staged.liveWallpaperCaptureDelayState = ReadValidatedUiString(L"LiveWallpaperCaptureDelayState", L"[i] LiveWallpaperCaptureDelayMs = %d");
    staged.liveWallpaperCaptureRefreshState = ReadValidatedUiString(L"LiveWallpaperCaptureRefreshState", L"[i] LiveWallpaperCaptureRefreshMs = %d");
    staged.liveWallpaperCaptureStartupRefreshState = ReadValidatedUiString(L"LiveWallpaperCaptureStartupRefreshState", L"[i] LiveWallpaperCaptureStartupRefreshMs = %d");
    staged.liveWallpaperCaptureStartupRefreshDurationState = ReadValidatedUiString(L"LiveWallpaperCaptureStartupRefreshDurationState", L"[i] LiveWallpaperCaptureStartupRefreshDurationMs = %d");
    staged.liveWallpaperCaptureScreenFallbackState = ReadValidatedUiString(L"LiveWallpaperCaptureScreenFallbackState", L"[i] LiveWallpaperCaptureScreenFallback = %d");
    staged.liveWallpaperCaptureStartupRefreshSummary = ReadValidatedUiString(L"LiveWallpaperCaptureStartupRefreshSummary", L"[i] Live wallpaper startup recapture: every %s for %s");
    staged.liveWallpaperCaptureStartupRefreshOffSummary = ReadValidatedUiString(L"LiveWallpaperCaptureStartupRefreshOffSummary", L"[i] Live wallpaper startup recapture: off");
    staged.liveWallpaperCaptureNoWindow = ReadValidatedUiString(L"LiveWallpaperCaptureNoWindow", L"[!] Live wallpaper capture could not find a source window for %s.");
    staged.liveWallpaperCaptureSnapshotPathFailed = ReadValidatedUiString(L"LiveWallpaperCaptureSnapshotPathFailed", L"[!] Live wallpaper capture could not create a snapshot path for %s.");
    staged.liveWallpaperCaptureSnapshotFailed = ReadValidatedUiString(L"LiveWallpaperCaptureSnapshotFailed", L"[!] Live wallpaper snapshot capture failed for %s.");
    staged.liveWallpaperCaptureSnapshotRejectedBlank = ReadValidatedUiString(L"LiveWallpaperCaptureSnapshotRejectedBlank", L"[!] Live wallpaper snapshot rejected because the captured frame was blank or black for %s.");
    staged.liveWallpaperCaptureSnapshotRejectedTooSmall = ReadValidatedUiString(L"LiveWallpaperCaptureSnapshotRejectedTooSmall", L"[!] Live wallpaper snapshot rejected because the candidate window was too small for %s: %d x %d (minimum %d x %d).");
    staged.liveWallpaperCaptureSnapshotCaptured = ReadValidatedUiString(L"LiveWallpaperCaptureSnapshotCaptured", L"[i] Live wallpaper snapshot captured from %s: %s");
    staged.trayIconSummary = ReadValidatedUiString(L"TrayIconSummary", L"[i] Tray icon: %s");
    staged.runAtStartupSummary = ReadValidatedUiString(L"RunAtStartupSummary", L"[i] Run at startup: %s");
    staged.consoleSummary = ReadValidatedUiString(L"ConsoleSummary", L"[i] Console %s.");
    staged.loggingSummary = ReadValidatedUiString(L"LoggingSummary", L"[i] Logging %s.");
    staged.trimWorkingSetOnIdleSummary = ReadValidatedUiString(L"TrimWorkingSetOnIdleSummary", L"[i] Idle working-set trimming: %s");
    staged.idleTrimIntervalMsSummary = ReadValidatedUiString(L"IdleTrimIntervalMsSummary", L"[i] Idle trim interval: %s");
    staged.compactCrtHeapOnIdleSummary = ReadValidatedUiString(L"CompactCrtHeapOnIdleSummary", L"[i] Idle CRT heap compaction: %s");
    staged.keepGdiPlusLoadedSummary = ReadValidatedUiString(L"KeepGdiPlusLoadedSummary", L"[i] Keep GDI+ loaded after image work: %s");
    staged.generateOnStartupSummary = ReadValidatedUiString(L"GenerateOnStartupSummary", L"[i] Generate on Startup: %s");
    staged.generateOnStartupOnlyWhenChangedSummary = ReadValidatedUiString(L"GenerateOnStartupOnlyWhenChangedSummary", L"[i] Startup generation only when changed: %s");
    staged.hideDisabledEntriesSummary = ReadValidatedUiString(L"HideDisabledEntriesSummary", L"[i] Hide disabled entries: %s");
    staged.generateDesktopIconForDisabledEntriesSummary = ReadValidatedUiString(L"GenerateDesktopIconForDisabledEntriesSummary", L"[i] Generate Desktop Icon for disabled entries: %s");
    staged.deleteDisabledAssetsSummary = ReadValidatedUiString(L"DeleteDisabledAssetsSummary", L"[i] Auto-delete disabled asset files: %s");
    staged.generateScaleAutoSummary = ReadValidatedUiString(L"GenerateScaleAutoSummary", L"[i] Generate current DPI scale automatically: %s");
    staged.generateScaleSummary = ReadValidatedUiString(L"GenerateScaleSummary", L"[i] Generate %d%% scale assets: %s");
    staged.showMenuAsDropdownSummary = ReadValidatedUiString(L"ShowMenuAsDropdownSummary", L"[i] Show menu as dropdown: %s");
    staged.notificationsSummary = ReadValidatedUiString(L"NotificationsSummary", L"[i] Tray notifications: %s (generation start=%s, generation success=%s, generation failure=%s, busy warning=%s, already running=%s, protection failure=%s)");
    staged.powerShellEnabledMode = ReadValidatedUiString(L"PowerShellEnabledMode", L"PowerShell enabled");
    staged.comPreferredMode = ReadValidatedUiString(L"ComPreferredMode", L"COM preferred with PowerShell fallback");
    staged.consoleAllocated = ReadValidatedUiString(L"ConsoleAllocated", L"[i] Console allocated.");
    staged.startupGenerationEnabled = ReadValidatedUiString(L"StartupGenerationEnabled", L"[i] Startup generation enabled.");
    staged.startupGenerationRestoringClearedLiveTile = ReadValidatedUiString(L"StartupGenerationRestoringClearedLiveTile", L"[i] Startup generation restoring Live Tile because it was cleared on shutdown.");
    staged.startupGenerationSkippedUnchanged = ReadValidatedUiString(L"StartupGenerationSkippedUnchanged", L"[i] Startup generation skipped: wallpaper/config unchanged.");
    staged.startupGenerationSkippedNoWallpaper = ReadValidatedUiString(L"StartupGenerationSkippedNoWallpaper", L"[!] Startup generation skipped: no wallpaper detected.");
    staged.startupGenerationReason = ReadValidatedUiString(L"StartupGenerationReason", L"startup generation");
    staged.startupLiveTileRestoreReason = ReadValidatedUiString(L"StartupLiveTileRestoreReason", L"startup Live Tile restore");
    staged.commandLineGenerationRequestReason = ReadValidatedUiString(L"CommandLineGenerationRequestReason", L"command-line generation request");
    staged.commandLineOnceReason = ReadValidatedUiString(L"CommandLineOnceReason", L"command-line --once");
    staged.commandLineWallpaperReason = ReadValidatedUiString(L"CommandLineWallpaperReason", L"command-line wallpaper");
    staged.commandLineForceGenerateReason = ReadValidatedUiString(L"CommandLineForceGenerateReason", L"command-line --generate");
    staged.manifestRegenerateReason = ReadValidatedUiString(L"ManifestRegenerateReason", L"manifest regeneration");
    staged.commandLineWallpaperPathInvalid = ReadValidatedUiString(L"CommandLineWallpaperPathInvalid", L"Wallpaper path does not exist or is not a file: %s");
    staged.commandLineTitle = ReadValidatedUiString(L"CommandLineTitle", L"DesktopStub");
    staged.commandLineErrorTitle = ReadValidatedUiString(L"CommandLineErrorTitle", L"DesktopStub command line");
    staged.commandLineSignalExistingFailed = ReadValidatedUiString(L"CommandLineSignalExistingFailed", L"Failed to signal the running DesktopStub instance.");
    staged.commandLineManifestSectionIgnored = ReadValidatedUiString(L"CommandLineManifestSectionIgnored", L"Manifest INI section is no longer supported: %s. Use Settings.Manifest* keys or edit AppxManifest.xml directly.");
    staged.commandLineIniPathLog = ReadValidatedUiString(L"CommandLineIniPathLog", L"[i] Command-line INI path: %s");
    staged.commandLineModeGenerateOnce = ReadValidatedUiString(L"CommandLineModeGenerateOnce", L"[i] Command-line mode: generate once, then exit.");
    staged.commandLineModeExit = ReadValidatedUiString(L"CommandLineModeExit", L"[i] Command-line mode: exit running instance.");
    staged.commandLineModeForceGenerate = ReadValidatedUiString(L"CommandLineModeForceGenerate", L"[i] Command-line mode: force startup generation.");
    staged.commandLineModeRegenerateManifest = ReadValidatedUiString(L"CommandLineModeRegenerateManifest", L"[i] Command-line mode: regenerate AppxManifest.xml once.");
    staged.commandLineModeNoMonitor = ReadValidatedUiString(L"CommandLineModeNoMonitor", L"[i] Command-line mode: monitoring disabled.");
    staged.commandLineWallpaperLog = ReadValidatedUiString(L"CommandLineWallpaperLog", L"[i] Command-line wallpaper: %s");
    staged.commandLineAppxServerIgnored = ReadValidatedUiString(L"CommandLineAppxServerIgnored", L"[i] AppX activation server argument ignored: %s");
    staged.commandLineAppxArgumentIgnored = ReadValidatedUiString(L"CommandLineAppxArgumentIgnored", L"[i] AppX activation argument ignored.");
    staged.commandLineLaunchAppxStub = ReadValidatedUiString(L"CommandLineLaunchAppxStub", L"[i] Command-line launch source: AppX activation stub.");
    staged.commandLineLaunchModeSwitch = ReadValidatedUiString(L"CommandLineLaunchModeSwitch", L"[i] Command-line launch source: Live Tile runtime mismatch relaunch.");
    staged.commandLineParentWaitPid = ReadValidatedUiString(L"CommandLineParentWaitPid", L"[i] Command-line parent wait pid: %lu");
    staged.commandLineSettingLog = ReadValidatedUiString(L"CommandLineSettingLog", L"[i] Command-line setting: [%s] %s = %s");
    staged.manualGenerationRequested = ReadValidatedUiString(L"ManualGenerationRequested", L"[i] Manual generation requested from the tray menu.");
    staged.generationRequestBusy = ReadValidatedUiString(L"GenerationRequestBusy", L"[!] Generation request ignored: another operation is already running.");
    staged.emptyWallpaper = ReadValidatedUiString(L"EmptyWallpaper", L"[!] Empty wallpaper.");
    staged.futureLogEntriesNewPath = ReadValidatedUiString(L"FutureLogEntriesNewPath", L"[i] Future log entries will be written to the new path.");
    staged.futureLogEntriesRenamedPath = ReadValidatedUiString(L"FutureLogEntriesRenamedPath", L"[i] Future log entries will be written to the renamed path.");
    staged.futureLogEntriesDefaultPath = ReadValidatedUiString(L"FutureLogEntriesDefaultPath", L"[i] Future log entries will be written to the default path.");
    staged.listenWallpaperState = ReadValidatedUiString(L"ListenWallpaperState", L"[i] ListenWallpaper = %d");
    staged.listenFitState = ReadValidatedUiString(L"ListenFitState", L"[i] ListenFit = %d");
    staged.disableFittingState = ReadValidatedUiString(L"DisableFittingState", L"[i] DisableFitting = %d");
    staged.assetToggleState = ReadValidatedUiString(L"AssetToggleState", L"[i] Asset %s %s.");
    staged.comRegistrationStatusFailed = ReadValidatedUiString(L"ComRegistrationStatusFailed", L"[!] COM registration failed (status=%d)");
    staged.comRegistrationAsyncError = ReadValidatedUiString(L"ComRegistrationAsyncError", L"[!] COM registration async error: 0x%08X");
    staged.comRegistrationDeploymentError = ReadValidatedUiString(L"ComRegistrationDeploymentError", L"[!] COM deployment error: 0x%08X");
    staged.comRegistrationDeploymentMessage = ReadValidatedUiString(L"ComRegistrationDeploymentMessage", L"COM deployment message: %s");
    staged.gdiPlusStartupFailedTitle = ReadValidatedUiString(L"GdiPlusStartupFailedTitle", L"GDI+");
    staged.gdiPlusStartupFailedMessage = ReadValidatedUiString(L"GdiPlusStartupFailedMessage", L"GDI+ startup failed");
    staged.gdiPlusOperationFailed = ReadValidatedUiString(L"GdiPlusOperationFailed", L"[!] GDI+ %s failed (status=%d).");
    staged.win32FailureFmt = ReadValidatedUiString(L"Win32FailureFmt", L"[!] %s failed (error %lu: %s)");
    staged.logPathChanged = ReadValidatedUiString(L"LogPathChanged", L"[i] Log path changed to: %s");
    staged.logPathRenamed = ReadValidatedUiString(L"LogPathRenamed", L"[i] Log path renamed to: %s");
    staged.logPathReset = ReadValidatedUiString(L"LogPathReset", L"[i] Log path reset to default: %s");
    staged.logWriteFailed = ReadValidatedUiString(L"LogWriteFailed", L"[!] Log file write failed (error %lu: %s): %s");
    staged.iniWriteFailed = ReadValidatedUiString(L"IniWriteFailed", L"[!] Failed to write INI value [%s] %s (error %lu: %s).");
    staged.listenFitAutoDisabled = ReadValidatedUiString(L"ListenFitAutoDisabled", L"[i] ListenFit auto-disabled due to DisableFitting.");
    staged.singleInstanceScopeSummary = ReadValidatedUiString(L"SingleInstanceScopeSummary", L"[i] Single-instance scope: %s");
    staged.singleInstanceMutexFailure = ReadValidatedUiString(L"SingleInstanceMutexFailure", L"[!] Single-instance mutex creation failed (error %lu: %s); action=%s.");

    staged.fitFill = ReadValidatedUiString(L"FitFill", L"Fill");
    staged.fitFit = ReadValidatedUiString(L"FitFit", L"Fit");
    staged.fitStretch = ReadValidatedUiString(L"FitStretch", L"Stretch");
    staged.fitCenter = ReadValidatedUiString(L"FitCenter", L"Center");
    staged.fitTile = ReadValidatedUiString(L"FitTile", L"Tile");
    staged.fitSpan = ReadValidatedUiString(L"FitSpan", L"Span");

    staged.notifyOnStartState = ReadValidatedUiString(L"NotifyOnStartState", L"[i] NotifyOnStart = %d");
    staged.notifyOnSuccessState = ReadValidatedUiString(L"NotifyOnSuccessState", L"[i] NotifyOnSuccess = %d");
    staged.notifyOnFailureState = ReadValidatedUiString(L"NotifyOnFailureState", L"[i] NotifyOnFailure = %d");
    staged.notifyOnBusyState = ReadValidatedUiString(L"NotifyOnBusyState", L"[i] NotifyOnBusy = %d");
    staged.notifyOnAlreadyRunningState = ReadValidatedUiString(L"NotifyOnAlreadyRunningState", L"[i] NotifyOnAlreadyRunning = %d");
    staged.notifyOnSingleInstanceFailureState = ReadValidatedUiString(L"NotifyOnSingleInstanceFailureState", L"[i] NotifyOnSingleInstanceFailure = %d");
    staged.unspecifiedReason = ReadValidatedUiString(L"UnspecifiedReason", L"an unspecified reason");
    staged.changeDetected = ReadValidatedUiString(L"ChangeDetected", L"change detected");
    staged.advancedTitle = ReadValidatedUiString(L"AdvancedTitle", L"Advanced:");
    staged.advancedTimingTitle = ReadValidatedUiString(L"AdvancedTimingTitle", L"Timing && detection");
    staged.advancedShutdownTitle = ReadValidatedUiString(L"AdvancedShutdownTitle", L"Shutdown && tray");
    staged.advancedRegistrationTitle = ReadValidatedUiString(L"AdvancedRegistrationTitle", L"Registration");
    staged.advancedLoggingTitle = ReadValidatedUiString(L"AdvancedLoggingTitle", L"Logging internals");
    staged.advancedPowerShellTitle = ReadValidatedUiString(L"AdvancedPowerShellTitle", L"PowerShell");
    staged.advancedPngSaveTitle = ReadValidatedUiString(L"AdvancedPngSaveTitle", L"PNG saving");
    staged.advancedSingleInstanceTitle = ReadValidatedUiString(L"AdvancedSingleInstanceTitle", L"Single instance");
    staged.pollIntervalLabel = ReadValidatedUiString(L"PollIntervalLabel", L"Poll interval: %d ms");
    staged.confirmMsLabel = ReadValidatedUiString(L"ConfirmMsLabel", L"Confirm: %d ms");
    staged.debounceMinMsLabel = ReadValidatedUiString(L"DebounceMinMsLabel", L"Debounce min: %d ms");
    staged.pollInitialDebounceBypassMsLabel = ReadValidatedUiString(L"PollInitialDebounceBypassMsLabel", L"Initial debounce bypass: %d ms");
    staged.iniCacheRefreshMsLabel = ReadValidatedUiString(L"IniCacheRefreshMsLabel", L"INI cache refresh: %d ms");
    staged.iniWriteLockWaitMsLabel = ReadValidatedUiString(L"IniWriteLockWaitMsLabel", L"INI write lock wait: %d ms");
    staged.wallpaperDetectionLogRepeatMsLabel = ReadValidatedUiString(L"WallpaperDetectionLogRepeatMsLabel", L"Wallpaper detection log repeat: %d ms");
    staged.notificationTimeoutMsLabel = ReadValidatedUiString(L"NotificationTimeoutMsLabel", L"Notification timeout: %d ms");
    staged.shutdownInitialNoticeMsLabel = ReadValidatedUiString(L"ShutdownInitialNoticeMsLabel", L"Shutdown first notice: %d ms");
    staged.shutdownRepeatNoticeMsLabel = ReadValidatedUiString(L"ShutdownRepeatNoticeMsLabel", L"Shutdown repeat notice: %d ms");
    staged.singleInstanceSignalRetriesLabel = ReadValidatedUiString(L"SingleInstanceSignalRetriesLabel", L"Single-instance signal retries: %d");
    staged.singleInstanceSignalDelayMsLabel = ReadValidatedUiString(L"SingleInstanceSignalDelayMsLabel", L"Single-instance signal delay: %d ms");
    staged.comRegistrationTimeoutMsLabel = ReadValidatedUiString(L"ComRegistrationTimeoutMsLabel", L"COM registration timeout: %s");
    staged.comRegistrationCancelWaitMsLabel = ReadValidatedUiString(L"ComRegistrationCancelWaitMsLabel", L"COM cancel wait: %d ms");
    staged.comRegistrationHelperLabel = ReadValidatedUiString(L"ComRegistrationHelperLabel", L"COM isolation helper: %s");
    staged.trayIconHiddenDelayMsLabel = ReadValidatedUiString(L"TrayIconHiddenDelayMsLabel", L"Tray hide warning delay: %d ms");
    staged.logBufferLinesLabel = ReadValidatedUiString(L"LogBufferLinesLabel", L"Log buffer lines: %d");
    staged.logAppendLockWaitMsLabel = ReadValidatedUiString(L"LogAppendLockWaitMsLabel", L"Log append lock wait: %d ms");
    staged.powerShellExeLabel = ReadValidatedUiString(L"PowerShellExeLabel", L"PowerShell executable: %s");
    staged.powerShellPollMsLabel = ReadValidatedUiString(L"PowerShellPollMsLabel", L"PowerShell poll: %d ms");
    staged.powerShellTimeoutMsLabel = ReadValidatedUiString(L"PowerShellTimeoutMsLabel", L"PowerShell timeout: %s");
    staged.powerShellTerminateWaitMsLabel = ReadValidatedUiString(L"PowerShellTerminateWaitMsLabel", L"PowerShell terminate wait: %d ms");
    staged.powerShellOutputMessageBoxCharsLabel = ReadValidatedUiString(L"PowerShellOutputMessageBoxCharsLabel", L"PowerShell output dialog limit: %d chars");
    staged.registrationUnresolvedBlockMsLabel = ReadValidatedUiString(L"RegistrationUnresolvedBlockMsLabel", L"Unresolved registration block: %d ms");
    staged.savePngReplaceRetriesLabel = ReadValidatedUiString(L"SavePngReplaceRetriesLabel", L"PNG replace retries: %d");
    staged.savePngReplaceRetryDelayMsLabel = ReadValidatedUiString(L"SavePngReplaceRetryDelayMsLabel", L"PNG replace retry delay: %d ms");
    staged.timeoutInfiniteText = ReadValidatedUiString(L"TimeoutInfiniteText", L"infinite");
    staged.manifestTitle = ReadValidatedUiString(L"ManifestTitle", L"Manifest:");
    staged.manifestDetailsTitle = ReadValidatedUiString(L"ManifestDetailsTitle", L"Manifest details");
    staged.manifestIdentityNameLabel = ReadValidatedUiString(L"ManifestIdentityNameLabel", L"Manifest identity: %s");
    staged.manifestPublisherLabel = ReadValidatedUiString(L"ManifestPublisherLabel", L"Manifest publisher: %s");
    staged.manifestPackageVersionLabel = ReadValidatedUiString(L"ManifestPackageVersionLabel", L"Manifest version: %s");
    staged.manifestDisplayNameLabel = ReadValidatedUiString(L"ManifestDisplayNameLabel", L"Manifest display name: %s");
    staged.manifestPublisherDisplayNameLabel = ReadValidatedUiString(L"ManifestPublisherDisplayNameLabel", L"Manifest publisher display: %s");
    staged.manifestDescriptionLabel = ReadValidatedUiString(L"ManifestDescriptionLabel", L"Manifest description: %s");
    staged.manifestExecutableLabel = ReadValidatedUiString(L"ManifestExecutableLabel", L"Manifest executable: %s");
    staged.manifestApplicationIdLabel = ReadValidatedUiString(L"ManifestApplicationIdLabel", L"Manifest app id: %s");
    staged.manifestTargetLabel = ReadValidatedUiString(L"ManifestTargetLabel", L"Manifest target: %s");
    staged.manifestTargetDeviceFamilyNameLabel = ReadValidatedUiString(L"ManifestTargetDeviceFamilyNameLabel", L"Manifest target family: %s");
    staged.manifestMinVersionLabel = ReadValidatedUiString(L"ManifestMinVersionLabel", L"Manifest min version: %s");
    staged.manifestMaxVersionTestedLabel = ReadValidatedUiString(L"ManifestMaxVersionTestedLabel", L"Manifest max tested: %s");
    staged.manifestResourceLanguageLabel = ReadValidatedUiString(L"ManifestResourceLanguageLabel", L"Manifest resource language: %s");
    staged.manifestPropertiesLogoLabel = ReadValidatedUiString(L"ManifestPropertiesLogoLabel", L"Manifest properties logo: %s");
    staged.manifestSquare150x150LogoLabel = ReadValidatedUiString(L"ManifestSquare150x150LogoLabel", L"Manifest square 150 logo: %s");
    staged.manifestSquare44x44LogoLabel = ReadValidatedUiString(L"ManifestSquare44x44LogoLabel", L"Manifest square 44 logo: %s");
    staged.manifestSquare30x30LogoLabel = ReadValidatedUiString(L"ManifestSquare30x30LogoLabel", L"Manifest square 30 logo: %s");
    staged.manifestSquare71x71LogoLabel = ReadValidatedUiString(L"ManifestSquare71x71LogoLabel", L"Manifest square 71 logo: %s");
    staged.manifestWide310x150LogoLabel = ReadValidatedUiString(L"ManifestWide310x150LogoLabel", L"Manifest wide 310 logo: %s");
    staged.manifestSquare310x310LogoLabel = ReadValidatedUiString(L"ManifestSquare310x310LogoLabel", L"Manifest square 310 logo: %s");
    staged.manifestBackgroundColorLabel = ReadValidatedUiString(L"ManifestBackgroundColorLabel", L"Manifest background color: %s");
    staged.manifestShowNameOnTilesLabel = ReadValidatedUiString(L"ManifestShowNameOnTilesLabel", L"Manifest show names on: %s");
    staged.manifestEntryPointLabel = ReadValidatedUiString(L"ManifestEntryPointLabel", L"Manifest entry point: %s");
    staged.manifestRestrictedCapabilityLabel = ReadValidatedUiString(L"ManifestRestrictedCapabilityLabel", L"Manifest restricted capability: %s");
    staged.manifestSplashScreenImageLabel = ReadValidatedUiString(L"ManifestSplashScreenImageLabel", L"Manifest splash screen image: %s");
    staged.manifestSourceLabel = ReadValidatedUiString(L"ManifestSourceLabel", L"Manifest source: %s");
    staged.manifestSourceExisting = ReadValidatedUiString(L"ManifestSourceExisting", L"existing AppxManifest.xml");
    staged.manifestSourceGenerated = ReadValidatedUiString(L"ManifestSourceGenerated", L"generated from configured defaults if missing");
    staged.manifestRegenerateNow = ReadValidatedUiString(L"ManifestRegenerateNow", L"Regenerate AppxManifest.xml from config");
    staged.manifestSettingChanged = ReadValidatedUiString(L"ManifestSettingChanged", L"[i] Manifest setting changed: Settings.%s = %s");
    staged.manifestSettingInputTitle = ReadValidatedUiString(L"ManifestSettingInputTitle", L"Edit manifest setting");
    staged.manifestSettingInputPrompt = ReadValidatedUiString(L"ManifestSettingInputPrompt", L"Edit Settings.%s. Leave empty to use the computed default.");
    staged.manifestExistingDefaultsChanged = ReadValidatedUiString(L"ManifestExistingDefaultsChanged", L"[i] Existing AppxManifest.xml no longer matches the current EXE name or manifest defaults. Regenerating manifest.");
    staged.manifestLiveTileBrokerExecutableLabel = ReadValidatedUiString(L"ManifestLiveTileBrokerExecutableLabel", L"Manifest broker executable: %s");
    staged.manifestLiveTileBrokerEntryPointLabel = ReadValidatedUiString(L"ManifestLiveTileBrokerEntryPointLabel", L"Manifest broker entry point: %s");
    staged.manifestLiveTileOopServerNameLabel = ReadValidatedUiString(L"ManifestLiveTileOopServerNameLabel", L"Manifest OOP server name: %s");
    staged.manifestLiveTileOopRuntimeClassIdLabel = ReadValidatedUiString(L"ManifestLiveTileOopRuntimeClassIdLabel", L"Manifest OOP runtime class: %s");
    staged.manifestLiveTileBackgroundTaskDllLabel = ReadValidatedUiString(L"ManifestLiveTileBackgroundTaskDllLabel", L"Manifest background task DLL: %s");
    staged.manifestLiveTileBackgroundTaskClassIdLabel = ReadValidatedUiString(L"ManifestLiveTileBackgroundTaskClassIdLabel", L"Manifest background task class: %s");
    staged.manifestLiveTileBackgroundTaskNameLabel = ReadValidatedUiString(L"ManifestLiveTileBackgroundTaskNameLabel", L"Manifest background task name: %s");
    staged.wallpaperDetectionMethodLabel = ReadValidatedUiString(L"WallpaperDetectionMethodLabel", L"Wallpaper detection method: %s");
    staged.singleInstanceFailureActionLabel = ReadValidatedUiString(L"SingleInstanceFailureActionLabel", L"Single-instance failure action: %s");
    staged.singleInstanceActionIgnore = ReadValidatedUiString(L"SingleInstanceActionIgnore", L"Ignore");
    staged.singleInstanceActionWarn = ReadValidatedUiString(L"SingleInstanceActionWarn", L"Warn");
    staged.singleInstanceActionExit = ReadValidatedUiString(L"SingleInstanceActionExit", L"Exit");
    staged.singleInstanceActionCrash = ReadValidatedUiString(L"SingleInstanceActionCrash", L"Crash");
    staged.alreadyRunningActionLabel = ReadValidatedUiString(L"AlreadyRunningActionLabel", L"Second-launch action: %s");
    staged.alreadyRunningActionShowTray = ReadValidatedUiString(L"AlreadyRunningActionShowTray", L"Show tray");
    staged.alreadyRunningActionGenerate = ReadValidatedUiString(L"AlreadyRunningActionGenerate", L"Generate now");
    staged.alreadyRunningActionShowConsole = ReadValidatedUiString(L"AlreadyRunningActionShowConsole", L"Show console");
    staged.alreadyRunningActionIgnore = ReadValidatedUiString(L"AlreadyRunningActionIgnore", L"Do nothing");
    staged.unknownError = ReadValidatedUiString(L"UnknownError", L"Unknown error");

    staged.logFileFilter = ReadValidatedUiString(L"LogFileFilter", L"Log files (*.log)|*.log|All files (*.*)|*.*||");

    ValidateFormatStrings(staged);
    NormalizeSeparatorStrings(staged);
    PublishUiStringsSnapshot(std::move(staged));
}

static const wchar_t* FindStringDefault(const wchar_t* key, const wchar_t* fallback)
{
    for (const auto& d : g_stringDefaults)
    {
        if (IEquals(d.key, key))
            return d.value;
    }
    return fallback;
}

static std::vector<std::wstring> ExtractFormatTokens(const std::wstring& fmt)
{
    std::vector<std::wstring> tokens;
    for (size_t i = 0; i < fmt.size(); ++i)
    {
        if (fmt[i] != L'%')
            continue;

        if (i + 1 < fmt.size() && fmt[i + 1] == L'%')
        {
            ++i;
            continue;
        }

        if (fmt.compare(i, 4, L"%08X") == 0)
        {
            tokens.push_back(L"%08X");
            i += 3;
        }
        else if (fmt.compare(i, 3, L"%lu") == 0)
        {
            tokens.push_back(L"%lu");
            i += 2;
        }
        else if (fmt.compare(i, 2, L"%s") == 0)
        {
            tokens.push_back(L"%s");
            i += 1;
        }
        else if (fmt.compare(i, 2, L"%d") == 0)
        {
            tokens.push_back(L"%d");
            i += 1;
        }
        else
        {
            tokens.push_back(L"<invalid>");
        }
    }
    return tokens;
}

static bool FormatTokensMatch(const std::wstring& fmt, std::initializer_list<const wchar_t*> expected)
{
    std::vector<std::wstring> actual = ExtractFormatTokens(fmt);
    if (actual.size() != expected.size())
        return false;

    size_t i = 0;
    for (const wchar_t* token : expected)
    {
        if (actual[i++] != token)
            return false;
    }
    return true;
}

static void RequireFormat(std::wstring& text, const wchar_t* key, std::initializer_list<const wchar_t*> expected)
{
    if (!FormatTokensMatch(text, expected))
    {
        QueueStartupWarning(L"[!] Invalid format tokens in [Strings] " + std::wstring(key ? key : L"") + L"; using built-in default for this session.");
        text = FindStringDefault(key, L"");
    }
}

static void ValidateFormatStrings(UiStrings& ui)
{
    RequireFormat(ui.versionLabel, L"VersionLabel", { L"%s" });
    RequireFormat(ui.desktopStubVersionSummary, L"DesktopStubVersionSummary", { L"%s" });
    RequireFormat(ui.exeLabel, L"ExeLabel", { L"%s" });
    RequireFormat(ui.iniLabel, L"IniLabel", { L"%s" });
    RequireFormat(ui.logFileLabel, L"LogFileLabel", { L"%s" });
    RequireFormat(ui.timingLog, L"TimingLog", { L"%s", L"%d" });
    RequireFormat(ui.powerShellRegistrationSummary, L"PowerShellRegistrationSummary", { L"%s" });
    RequireFormat(ui.usePowerShellSummary, L"UsePowerShellSummary", { L"%d", L"%s" });
    RequireFormat(ui.liveTileUpdateSummary, L"LiveTileUpdateSummary", { L"%s" });
    RequireFormat(ui.liveTileTemplateStyleSummary, L"LiveTileTemplateStyleSummary", { L"%s" });
    RequireFormat(ui.liveTileBrandingSummary, L"LiveTileBrandingSummary", { L"%s" });
    RequireFormat(ui.contentSourceSummary, L"ContentSourceSummary", { L"%s" });
    RequireFormat(ui.rssFeedSettingChanged, L"RssFeedSettingChanged", { L"%s", L"%s" });
    RequireFormat(ui.rssFeedUrlLabel, L"RssFeedUrlLabel", { L"%s" });
    RequireFormat(ui.rssFeedUserAgentLabel, L"RssFeedUserAgentLabel", { L"%s" });
    RequireFormat(ui.rssFeedUpdateIntervalLabel, L"RssFeedUpdateIntervalLabel", { L"%d" });
    RequireFormat(ui.rssFeedMaxItemsLabel, L"RssFeedMaxItemsLabel", { L"%d" });
    RequireFormat(ui.rssFeedHttpTimeoutLabel, L"RssFeedHttpTimeoutLabel", { L"%d" });
    RequireFormat(ui.rssFeedMaxFeedBytesLabel, L"RssFeedMaxFeedBytesLabel", { L"%d" });
    RequireFormat(ui.wallpaperDetectionFallbackSummary, L"WallpaperDetectionFallbackSummary", { L"%s" });
    RequireFormat(ui.win8LiveTileOopHelperState, L"Win8LiveTileOopHelperState", { L"%d" });
    RequireFormat(ui.win8LiveTileBackgroundTaskState, L"Win8LiveTileBackgroundTaskState", { L"%d" });
    RequireFormat(ui.win8LiveTileBrokerAppState, L"Win8LiveTileBrokerAppState", { L"%d" });
    RequireFormat(ui.liveTileClearOnShutdownSkipped, L"LiveTileClearOnShutdownSkipped", { L"%s" });
    RequireFormat(ui.liveTileClearForRegistrationFailed, L"LiveTileClearForRegistrationFailed", { L"%s" });
    RequireFormat(ui.liveWallpaperCaptureSummary, L"LiveWallpaperCaptureSummary", { L"%s", L"%d", L"%s" });
    RequireFormat(ui.liveWallpaperCaptureDelayState, L"LiveWallpaperCaptureDelayState", { L"%d" });
    RequireFormat(ui.liveWallpaperCaptureRefreshState, L"LiveWallpaperCaptureRefreshState", { L"%d" });
    RequireFormat(ui.liveWallpaperCaptureStartupRefreshState, L"LiveWallpaperCaptureStartupRefreshState", { L"%d" });
    RequireFormat(ui.liveWallpaperCaptureStartupRefreshDurationState, L"LiveWallpaperCaptureStartupRefreshDurationState", { L"%d" });
    RequireFormat(ui.liveWallpaperCaptureScreenFallbackState, L"LiveWallpaperCaptureScreenFallbackState", { L"%d" });
    RequireFormat(ui.liveWallpaperCaptureStartupRefreshSummary, L"LiveWallpaperCaptureStartupRefreshSummary", { L"%s", L"%s" });
    RequireFormat(ui.liveWallpaperCaptureNoWindow, L"LiveWallpaperCaptureNoWindow", { L"%s" });
    RequireFormat(ui.liveWallpaperCaptureSnapshotPathFailed, L"LiveWallpaperCaptureSnapshotPathFailed", { L"%s" });
    RequireFormat(ui.liveWallpaperCaptureSnapshotFailed, L"LiveWallpaperCaptureSnapshotFailed", { L"%s" });
    RequireFormat(ui.liveWallpaperCaptureSnapshotRejectedBlank, L"LiveWallpaperCaptureSnapshotRejectedBlank", { L"%s" });
    RequireFormat(ui.liveWallpaperCaptureSnapshotRejectedTooSmall, L"LiveWallpaperCaptureSnapshotRejectedTooSmall", { L"%s", L"%d", L"%d", L"%d", L"%d" });
    RequireFormat(ui.liveWallpaperCaptureSnapshotCaptured, L"LiveWallpaperCaptureSnapshotCaptured", { L"%s", L"%s" });
    RequireFormat(ui.trayIconSummary, L"TrayIconSummary", { L"%s" });
    RequireFormat(ui.runAtStartupSummary, L"RunAtStartupSummary", { L"%s" });
    RequireFormat(ui.consoleSummary, L"ConsoleSummary", { L"%s" });
    RequireFormat(ui.loggingSummary, L"LoggingSummary", { L"%s" });
    RequireFormat(ui.trimWorkingSetOnIdleSummary, L"TrimWorkingSetOnIdleSummary", { L"%s" });
    RequireFormat(ui.idleTrimIntervalMsSummary, L"IdleTrimIntervalMsSummary", { L"%s" });
    RequireFormat(ui.compactCrtHeapOnIdleSummary, L"CompactCrtHeapOnIdleSummary", { L"%s" });
    RequireFormat(ui.keepGdiPlusLoadedSummary, L"KeepGdiPlusLoadedSummary", { L"%s" });
    RequireFormat(ui.generateOnStartupSummary, L"GenerateOnStartupSummary", { L"%s" });
    RequireFormat(ui.generateOnStartupOnlyWhenChangedSummary, L"GenerateOnStartupOnlyWhenChangedSummary", { L"%s" });
    RequireFormat(ui.hideDisabledEntriesSummary, L"HideDisabledEntriesSummary", { L"%s" });
    RequireFormat(ui.generateDesktopIconForDisabledEntriesSummary, L"GenerateDesktopIconForDisabledEntriesSummary", { L"%s" });
    RequireFormat(ui.deleteDisabledAssetsSummary, L"DeleteDisabledAssetsSummary", { L"%s" });
    RequireFormat(ui.generateScaleAutoSummary, L"GenerateScaleAutoSummary", { L"%s" });
    RequireFormat(ui.generateScaleSummary, L"GenerateScaleSummary", { L"%d", L"%s" });
    RequireFormat(ui.currentDpiScaleLabel, L"CurrentDpiScaleLabel", { L"%d", L"%d" });
    RequireFormat(ui.idleTrimIntervalMsLabel, L"IdleTrimIntervalMsLabel", { L"%s" });
    RequireFormat(ui.showMenuAsDropdownSummary, L"ShowMenuAsDropdownSummary", { L"%s" });
    RequireFormat(ui.tileTextCurrent, L"TileTextCurrent", { L"%s" });
    RequireFormat(ui.tileTextSecondaryCurrent, L"TileTextSecondaryCurrent", { L"%s" });
    RequireFormat(ui.tileTextBadgeCurrent, L"TileTextBadgeCurrent", { L"%s" });
    RequireFormat(ui.tileTextEdited, L"TileTextEdited", { L"%s" });
    RequireFormat(ui.tileTextSummary, L"TileTextSummary", { L"%s", L"%s" });
    RequireFormat(ui.notificationsSummary, L"NotificationsSummary", { L"%s", L"%s", L"%s", L"%s", L"%s", L"%s", L"%s" });
    RequireFormat(ui.listenWallpaperState, L"ListenWallpaperState", { L"%d" });
    RequireFormat(ui.listenFitState, L"ListenFitState", { L"%d" });
    RequireFormat(ui.disableFittingState, L"DisableFittingState", { L"%d" });
    RequireFormat(ui.assetToggleState, L"AssetToggleState", { L"%s", L"%s" });
    RequireFormat(ui.comRegistrationStatusFailed, L"ComRegistrationStatusFailed", { L"%d" });
    RequireFormat(ui.comRegistrationAsyncError, L"ComRegistrationAsyncError", { L"%08X" });
    RequireFormat(ui.comRegistrationDeploymentError, L"ComRegistrationDeploymentError", { L"%08X" });
    RequireFormat(ui.comRegistrationDeploymentMessage, L"ComRegistrationDeploymentMessage", { L"%s" });
    RequireFormat(ui.liveTileUpdateException, L"LiveTileUpdateException", { L"%08X" });
    RequireFormat(ui.liveTileUpdateMessage, L"LiveTileUpdateMessage", { L"%s" });
    RequireFormat(ui.liveTilePackageIdentity, L"LiveTilePackageIdentity", { L"%s" });
    RequireFormat(ui.liveTilePackagedHelperNoSuccess, L"LiveTilePackagedHelperNoSuccess", { L"%s", L"%s", L"%lu" });
    RequireFormat(ui.liveTileClearHelperNoSuccess, L"LiveTileClearHelperNoSuccess", { L"%s", L"%s", L"%lu" });
    RequireFormat(ui.liveTileClearHelperExitFailed, L"LiveTileClearHelperExitFailed", { L"%s", L"%s", L"%lu", L"%lu", L"%lu" });
    RequireFormat(ui.liveTileUpdateRequiresIdentityDetails, L"LiveTileUpdateRequiresIdentityDetails", { L"%lu" });
    RequireFormat(ui.liveTileUpdateFailedHresult, L"LiveTileUpdateFailedHresult", { L"%s" });
    RequireFormat(ui.liveTileUpdateFailedException, L"LiveTileUpdateFailedException", { L"%s" });
    RequireFormat(ui.liveTileClearRequiresIdentityDetails, L"LiveTileClearRequiresIdentityDetails", { L"%lu" });
    RequireFormat(ui.liveTileClearFailedHresult, L"LiveTileClearFailedHresult", { L"%s" });
    RequireFormat(ui.liveTileClearFailedException, L"LiveTileClearFailedException", { L"%s" });
    RequireFormat(ui.liveTileClearRequestWriteFailed, L"LiveTileClearRequestWriteFailed", { L"%s", L"%lu" });
    RequireFormat(ui.liveTileErrorMessageSuffix, L"LiveTileErrorMessageSuffix", { L"%s" });
    RequireFormat(ui.powerShellPackageLookupNoPackage, L"PowerShellPackageLookupNoPackage", { L"%s" });
    RequireFormat(ui.powerShellPackageLookupIncomplete, L"PowerShellPackageLookupIncomplete", { L"%s" });
    RequireFormat(ui.powerShellPackageLookupFound, L"PowerShellPackageLookupFound", { L"%s" });
    RequireFormat(ui.liveTilePowerShellFailureDetailsSuffix, L"LiveTilePowerShellFailureDetailsSuffix", { L"%s" });
    RequireFormat(ui.liveTilePowerShellOutputDetailsSuffix, L"LiveTilePowerShellOutputDetailsSuffix", { L"%s" });
    RequireFormat(ui.liveTilePackageLookupFallbackFailure, L"LiveTilePackageLookupFallbackFailure", { L"%s", L"%s" });
    RequireFormat(ui.liveTileWinRtPackageLookupNoPackage, L"LiveTileWinRtPackageLookupNoPackage", { L"%s" });
    RequireFormat(ui.liveTileWinRtPackageLookupFailedHresult, L"LiveTileWinRtPackageLookupFailedHresult", { L"%s" });
    RequireFormat(ui.liveTileWinRtPackageLookupFailedException, L"LiveTileWinRtPackageLookupFailedException", { L"%s" });
    RequireFormat(ui.liveTilePackageLookupFound, L"LiveTilePackageLookupFound", { L"%s", L"%s" });
    RequireFormat(ui.liveTileExistingPackageRefresh, L"LiveTileExistingPackageRefresh", { L"%s" });
    RequireFormat(ui.liveTilePackageLookupNotFound, L"LiveTilePackageLookupNotFound", { L"%s" });
    RequireFormat(ui.liveTilePrepareManifestForHelperFailed, L"LiveTilePrepareManifestForHelperFailed", { L"%s", L"%lu" });
    RequireFormat(ui.liveTileRegistrationBlockedRemoving, L"LiveTileRegistrationBlockedRemoving", { L"%s" });
    RequireFormat(ui.liveTileHelperRegistrationFailed, L"LiveTileHelperRegistrationFailed", { L"%s" });
    RequireFormat(ui.liveTileContinueExistingPackage, L"LiveTileContinueExistingPackage", { L"%s", L"%s" });
    RequireFormat(ui.liveTileHelperPackageReady, L"LiveTileHelperPackageReady", { L"%s" });
    RequireFormat(ui.liveTileHelperPackageMissingAfterRegister, L"LiveTileHelperPackageMissingAfterRegister", { L"%s" });
    RequireFormat(ui.win8LiveTileBackgroundTaskMissingDll, L"Win8LiveTileBackgroundTaskMissingDll", { L"%s" });
    RequireFormat(ui.liveTilePrepareManifestForBackgroundTaskFailed, L"LiveTilePrepareManifestForBackgroundTaskFailed", { L"%s", L"%lu" });
    RequireFormat(ui.liveTileBackgroundTaskPackageMissingAfterRegister, L"LiveTileBackgroundTaskPackageMissingAfterRegister", { L"%s" });
    RequireFormat(ui.liveTileBackgroundAccessRequestReturned, L"LiveTileBackgroundAccessRequestReturned", { L"%s", L"%d" });
    RequireFormat(ui.liveTileBackgroundTaskRemovingPrevious, L"LiveTileBackgroundTaskRemovingPrevious", { L"%s" });
    RequireFormat(ui.liveTileBackgroundTaskRegistered, L"LiveTileBackgroundTaskRegistered", { L"%s", L"%s" });
    RequireFormat(ui.liveTileBackgroundTaskRequestReturned, L"LiveTileBackgroundTaskRequestReturned", { L"%s", L"%d" });
    RequireFormat(ui.liveTileBackgroundTaskRequestFailed, L"LiveTileBackgroundTaskRequestFailed", { L"%s" });
    RequireFormat(ui.liveTileBackgroundTaskNoSuccess, L"LiveTileBackgroundTaskNoSuccess", { L"%s" });
    RequireFormat(ui.liveTileBackgroundTaskFailedHresult, L"LiveTileBackgroundTaskFailedHresult", { L"%s" });
    RequireFormat(ui.liveTileBackgroundTaskFailedException, L"LiveTileBackgroundTaskFailedException", { L"%s" });
    RequireFormat(ui.liveTileBackgroundTaskUnavailable, L"LiveTileBackgroundTaskUnavailable", { L"%s" });
    RequireFormat(ui.liveTileOopRoInitializeFailed, L"LiveTileOopRoInitializeFailed", { L"%s" });
    RequireFormat(ui.liveTileOopActivateFailed, L"LiveTileOopActivateFailed", { L"%s", L"%s" });
    RequireFormat(ui.liveTileOopActivated, L"LiveTileOopActivated", { L"%s", L"%s" });
    RequireFormat(ui.liveTileOopNoSuccess, L"LiveTileOopNoSuccess", { L"%s" });
    RequireFormat(ui.liveTileOopActivationFailedFallback, L"LiveTileOopActivationFailedFallback", { L"%s" });
    RequireFormat(ui.liveTileActivationCoInitializeFailed, L"LiveTileActivationCoInitializeFailed", { L"%s" });
    RequireFormat(ui.liveTileActivationManagerCreateFailed, L"LiveTileActivationManagerCreateFailed", { L"%s" });
    RequireFormat(ui.liveTileActivateApplicationFailed, L"LiveTileActivateApplicationFailed", { L"%s", L"%s" });
    RequireFormat(ui.liveTileRegisteredPackageActivated, L"LiveTileRegisteredPackageActivated", { L"%s", L"%s", L"%lu" });
    RequireFormat(ui.liveTilePendingXmlMirrored, L"LiveTilePendingXmlMirrored", { L"%s" });
    RequireFormat(ui.liveTilePendingXmlMirrorFailed, L"LiveTilePendingXmlMirrorFailed", { L"%s", L"%lu" });
    RequireFormat(ui.liveTileActivateReturnedSuccessWithHelperSuccess, L"LiveTileActivateReturnedSuccessWithHelperSuccess", { L"%s", L"%s" });
    RequireFormat(ui.liveTilePendingXmlWriteFailed, L"LiveTilePendingXmlWriteFailed", { L"%s", L"%lu" });
    RequireFormat(ui.liveTilePendingXmlWritten, L"LiveTilePendingXmlWritten", { L"%s" });
    RequireFormat(ui.liveTilePackagedBrokerActivated, L"LiveTilePackagedBrokerActivated", { L"%s", L"%s", L"%lu" });
    RequireFormat(ui.liveTilePackagedHelperActivated, L"LiveTilePackagedHelperActivated", { L"%s", L"%s", L"%lu" });
    RequireFormat(ui.liveTileActivationFailureSummary, L"LiveTileActivationFailureSummary", { L"%s", L"%s", L"%s" });
    RequireFormat(ui.appxActivationRequestReceived, L"AppxActivationRequestReceived", { L"%s" });
    RequireFormat(ui.generatedAssetPrecacheFailed, L"GeneratedAssetPrecacheFailed", { L"%s" });
    RequireFormat(ui.gdiPlusOperationFailed, L"GdiPlusOperationFailed", { L"%s", L"%d" });
    RequireFormat(ui.win32FailureFmt, L"Win32FailureFmt", { L"%s", L"%lu", L"%s" });
    RequireFormat(ui.logPathChanged, L"LogPathChanged", { L"%s" });
    RequireFormat(ui.logPathRenamed, L"LogPathRenamed", { L"%s" });
    RequireFormat(ui.logPathReset, L"LogPathReset", { L"%s" });
    RequireFormat(ui.logWriteFailed, L"LogWriteFailed", { L"%lu", L"%s", L"%s" });
    RequireFormat(ui.iniWriteFailed, L"IniWriteFailed", { L"%s", L"%s", L"%lu", L"%s" });
    RequireFormat(ui.singleInstanceScopeSummary, L"SingleInstanceScopeSummary", { L"%s" });
    RequireFormat(ui.singleInstanceMutexFailure, L"SingleInstanceMutexFailure", { L"%lu", L"%s", L"%s" });
    RequireFormat(ui.notifyOnStartState, L"NotifyOnStartState", { L"%d" });
    RequireFormat(ui.notifyOnSuccessState, L"NotifyOnSuccessState", { L"%d" });
    RequireFormat(ui.notifyOnFailureState, L"NotifyOnFailureState", { L"%d" });
    RequireFormat(ui.notifyOnBusyState, L"NotifyOnBusyState", { L"%d" });
    RequireFormat(ui.notifyOnAlreadyRunningState, L"NotifyOnAlreadyRunningState", { L"%d" });
    RequireFormat(ui.notifyOnSingleInstanceFailureState, L"NotifyOnSingleInstanceFailureState", { L"%d" });
    RequireFormat(ui.pollIntervalLabel, L"PollIntervalLabel", { L"%d" });
    RequireFormat(ui.confirmMsLabel, L"ConfirmMsLabel", { L"%d" });
    RequireFormat(ui.debounceMinMsLabel, L"DebounceMinMsLabel", { L"%d" });
    RequireFormat(ui.pollInitialDebounceBypassMsLabel, L"PollInitialDebounceBypassMsLabel", { L"%d" });
    RequireFormat(ui.iniCacheRefreshMsLabel, L"IniCacheRefreshMsLabel", { L"%d" });
    RequireFormat(ui.iniWriteLockWaitMsLabel, L"IniWriteLockWaitMsLabel", { L"%d" });
    RequireFormat(ui.wallpaperDetectionLogRepeatMsLabel, L"WallpaperDetectionLogRepeatMsLabel", { L"%d" });
    RequireFormat(ui.notificationTimeoutMsLabel, L"NotificationTimeoutMsLabel", { L"%d" });
    RequireFormat(ui.shutdownInitialNoticeMsLabel, L"ShutdownInitialNoticeMsLabel", { L"%d" });
    RequireFormat(ui.shutdownRepeatNoticeMsLabel, L"ShutdownRepeatNoticeMsLabel", { L"%d" });
    RequireFormat(ui.singleInstanceSignalRetriesLabel, L"SingleInstanceSignalRetriesLabel", { L"%d" });
    RequireFormat(ui.singleInstanceSignalDelayMsLabel, L"SingleInstanceSignalDelayMsLabel", { L"%d" });
    RequireFormat(ui.comRegistrationTimeoutMsLabel, L"ComRegistrationTimeoutMsLabel", { L"%s" });
    RequireFormat(ui.comRegistrationCancelWaitMsLabel, L"ComRegistrationCancelWaitMsLabel", { L"%d" });
    RequireFormat(ui.comRegistrationHelperLabel, L"ComRegistrationHelperLabel", { L"%s" });
    RequireFormat(ui.trayIconHiddenDelayMsLabel, L"TrayIconHiddenDelayMsLabel", { L"%d" });
    RequireFormat(ui.logBufferLinesLabel, L"LogBufferLinesLabel", { L"%d" });
    RequireFormat(ui.logAppendLockWaitMsLabel, L"LogAppendLockWaitMsLabel", { L"%d" });
    RequireFormat(ui.powerShellExeLabel, L"PowerShellExeLabel", { L"%s" });
    RequireFormat(ui.powerShellPollMsLabel, L"PowerShellPollMsLabel", { L"%d" });
    RequireFormat(ui.powerShellTimeoutMsLabel, L"PowerShellTimeoutMsLabel", { L"%s" });
    RequireFormat(ui.powerShellTerminateWaitMsLabel, L"PowerShellTerminateWaitMsLabel", { L"%d" });
    RequireFormat(ui.powerShellOutputMessageBoxCharsLabel, L"PowerShellOutputMessageBoxCharsLabel", { L"%d" });
    RequireFormat(ui.registrationUnresolvedBlockMsLabel, L"RegistrationUnresolvedBlockMsLabel", { L"%d" });
    RequireFormat(ui.savePngReplaceRetriesLabel, L"SavePngReplaceRetriesLabel", { L"%d" });
    RequireFormat(ui.savePngReplaceRetryDelayMsLabel, L"SavePngReplaceRetryDelayMsLabel", { L"%d" });
    RequireFormat(ui.manifestIdentityNameLabel, L"ManifestIdentityNameLabel", { L"%s" });
    RequireFormat(ui.manifestPublisherLabel, L"ManifestPublisherLabel", { L"%s" });
    RequireFormat(ui.manifestPackageVersionLabel, L"ManifestPackageVersionLabel", { L"%s" });
    RequireFormat(ui.manifestDisplayNameLabel, L"ManifestDisplayNameLabel", { L"%s" });
    RequireFormat(ui.manifestPublisherDisplayNameLabel, L"ManifestPublisherDisplayNameLabel", { L"%s" });
    RequireFormat(ui.manifestDescriptionLabel, L"ManifestDescriptionLabel", { L"%s" });
    RequireFormat(ui.manifestExecutableLabel, L"ManifestExecutableLabel", { L"%s" });
    RequireFormat(ui.manifestApplicationIdLabel, L"ManifestApplicationIdLabel", { L"%s" });
    RequireFormat(ui.manifestTargetLabel, L"ManifestTargetLabel", { L"%s" });
    RequireFormat(ui.manifestTargetDeviceFamilyNameLabel, L"ManifestTargetDeviceFamilyNameLabel", { L"%s" });
    RequireFormat(ui.manifestMinVersionLabel, L"ManifestMinVersionLabel", { L"%s" });
    RequireFormat(ui.manifestMaxVersionTestedLabel, L"ManifestMaxVersionTestedLabel", { L"%s" });
    RequireFormat(ui.manifestResourceLanguageLabel, L"ManifestResourceLanguageLabel", { L"%s" });
    RequireFormat(ui.manifestPropertiesLogoLabel, L"ManifestPropertiesLogoLabel", { L"%s" });
    RequireFormat(ui.manifestSquare150x150LogoLabel, L"ManifestSquare150x150LogoLabel", { L"%s" });
    RequireFormat(ui.manifestSquare44x44LogoLabel, L"ManifestSquare44x44LogoLabel", { L"%s" });
    RequireFormat(ui.manifestSquare30x30LogoLabel, L"ManifestSquare30x30LogoLabel", { L"%s" });
    RequireFormat(ui.manifestSquare71x71LogoLabel, L"ManifestSquare71x71LogoLabel", { L"%s" });
    RequireFormat(ui.manifestWide310x150LogoLabel, L"ManifestWide310x150LogoLabel", { L"%s" });
    RequireFormat(ui.manifestSquare310x310LogoLabel, L"ManifestSquare310x310LogoLabel", { L"%s" });
    RequireFormat(ui.manifestBackgroundColorLabel, L"ManifestBackgroundColorLabel", { L"%s" });
    RequireFormat(ui.manifestShowNameOnTilesLabel, L"ManifestShowNameOnTilesLabel", { L"%s" });
    RequireFormat(ui.manifestEntryPointLabel, L"ManifestEntryPointLabel", { L"%s" });
    RequireFormat(ui.manifestRestrictedCapabilityLabel, L"ManifestRestrictedCapabilityLabel", { L"%s" });
    RequireFormat(ui.manifestSplashScreenImageLabel, L"ManifestSplashScreenImageLabel", { L"%s" });
    RequireFormat(ui.manifestSourceLabel, L"ManifestSourceLabel", { L"%s" });
    RequireFormat(ui.manifestSettingChanged, L"ManifestSettingChanged", { L"%s", L"%s" });
    RequireFormat(ui.manifestSettingInputPrompt, L"ManifestSettingInputPrompt", { L"%s" });
    RequireFormat(ui.manifestLiveTileBrokerExecutableLabel, L"ManifestLiveTileBrokerExecutableLabel", { L"%s" });
    RequireFormat(ui.manifestLiveTileBrokerEntryPointLabel, L"ManifestLiveTileBrokerEntryPointLabel", { L"%s" });
    RequireFormat(ui.manifestLiveTileOopServerNameLabel, L"ManifestLiveTileOopServerNameLabel", { L"%s" });
    RequireFormat(ui.manifestLiveTileOopRuntimeClassIdLabel, L"ManifestLiveTileOopRuntimeClassIdLabel", { L"%s" });
    RequireFormat(ui.manifestLiveTileBackgroundTaskDllLabel, L"ManifestLiveTileBackgroundTaskDllLabel", { L"%s" });
    RequireFormat(ui.manifestLiveTileBackgroundTaskClassIdLabel, L"ManifestLiveTileBackgroundTaskClassIdLabel", { L"%s" });
    RequireFormat(ui.manifestLiveTileBackgroundTaskNameLabel, L"ManifestLiveTileBackgroundTaskNameLabel", { L"%s" });
    RequireFormat(ui.appxManifestVersionUpdated, L"AppxManifestVersionUpdated", { L"%s" });
    RequireFormat(ui.liveWallpaperCaptureDelayMsLabel, L"LiveWallpaperCaptureDelayMsLabel", { L"%d" });
    RequireFormat(ui.liveWallpaperCaptureRefreshMsLabel, L"LiveWallpaperCaptureRefreshMsLabel", { L"%s" });
    RequireFormat(ui.liveWallpaperCaptureStartupRefreshMsLabel, L"LiveWallpaperCaptureStartupRefreshMsLabel", { L"%s" });
    RequireFormat(ui.liveWallpaperCaptureStartupRefreshDurationMsLabel, L"LiveWallpaperCaptureStartupRefreshDurationMsLabel", { L"%s" });
    RequireFormat(ui.liveWallpaperCaptureMsText, L"LiveWallpaperCaptureMsText", { L"%d" });
    RequireFormat(ui.wallpaperDecodeMaxLongEdgeLabel, L"WallpaperDecodeMaxLongEdgeLabel", { L"%s" });
    RequireFormat(ui.wallpaperDecodePxText, L"WallpaperDecodePxText", { L"%d" });
    RequireFormat(ui.wallpaperDetectionMethodLabel, L"WallpaperDetectionMethodLabel", { L"%s" });
    RequireFormat(ui.singleInstanceFailureActionLabel, L"SingleInstanceFailureActionLabel", { L"%s" });
    RequireFormat(ui.alreadyRunningActionLabel, L"AlreadyRunningActionLabel", { L"%s" });
    RequireFormat(ui.generatedAssetCacheMaxEntriesLabel, L"GeneratedAssetCacheMaxEntriesLabel", { L"%d" });
    RequireFormat(ui.generatedAssetPrecacheMaxFilesLabel, L"GeneratedAssetPrecacheMaxFilesLabel", { L"%d" });
    RequireFormat(ui.shutdownPendingReason, L"ShutdownPendingReason", { L"%s" });
    RequireFormat(ui.shutdownDelayedNotification, L"ShutdownDelayedNotification", { L"%s" });
    RequireFormat(ui.previousForceShutdownCleanupWarning, L"PreviousForceShutdownCleanupWarning", { L"%s", L"%s", L"%s" });

    RequireFormat(ui.commandLineWallpaperPathInvalid, L"CommandLineWallpaperPathInvalid", { L"%s" });
    RequireFormat(ui.commandLineManifestSectionIgnored, L"CommandLineManifestSectionIgnored", { L"%s" });
    RequireFormat(ui.commandLineIniPathLog, L"CommandLineIniPathLog", { L"%s" });
    RequireFormat(ui.commandLineWallpaperLog, L"CommandLineWallpaperLog", { L"%s" });
    RequireFormat(ui.commandLineAppxServerIgnored, L"CommandLineAppxServerIgnored", { L"%s" });
    RequireFormat(ui.commandLineParentWaitPid, L"CommandLineParentWaitPid", { L"%lu" });
    RequireFormat(ui.commandLineSettingLog, L"CommandLineSettingLog", { L"%s", L"%s", L"%s" });
    RequireFormat(ui.manifestTargetSummary, L"ManifestTargetSummary", { L"%s" });
    RequireFormat(ui.startingWallpaperGeneration, L"StartingWallpaperGeneration", { L"%s" });
    RequireFormat(ui.wallpaperSource, L"WallpaperSource", { L"%s" });
    RequireFormat(ui.wallpaperImageLoaded, L"WallpaperImageLoaded", { L"%d", L"%d" });
    RequireFormat(ui.wallpaperImageLoadedWic, L"WallpaperImageLoadedWic", { L"%lu", L"%lu", L"%d" });
    RequireFormat(ui.wallpaperImageLoadedGdiWicFallback, L"WallpaperImageLoadedGdiWicFallback", { L"%d", L"%d", L"%d" });
    RequireFormat(ui.wallpaperImageLoadedWicDownscaled, L"WallpaperImageLoadedWicDownscaled", { L"%lu", L"%lu", L"%lu", L"%lu", L"%d" });
    RequireFormat(ui.wallpaperImageLoadedWicMemoryConstrained, L"WallpaperImageLoadedWicMemoryConstrained", { L"%lu", L"%lu", L"%lu", L"%lu", L"%lu", L"%lu", L"%d" });
    RequireFormat(ui.renderModeSummary, L"RenderModeSummary", { L"%s" });
    RequireFormat(ui.assetsDirectoryReady, L"AssetsDirectoryReady", { L"%s" });
    RequireFormat(ui.skippingAssetDisabled, L"SkippingAssetDisabled", { L"%s" });
    RequireFormat(ui.skippingStaticAssetLiveTileMode, L"SkippingStaticAssetLiveTileMode", { L"%s" });
    RequireFormat(ui.generatedDesktopIconAsset, L"GeneratedDesktopIconAsset", { L"%s" });
    RequireFormat(ui.activeScales, L"ActiveScales", { L"%s" });
    RequireFormat(ui.savedAsset, L"SavedAsset", { L"%s" });
    RequireFormat(ui.savedScaledAsset, L"SavedScaledAsset", { L"%s", L"%d" });
    RequireFormat(ui.generatedAssetCacheHit, L"GeneratedAssetCacheHit", { L"%s" });
    RequireFormat(ui.generatedAssetCacheSaved, L"GeneratedAssetCacheSaved", { L"%s" });
    RequireFormat(ui.generatedAssetCacheSummary, L"GeneratedAssetCacheSummary", { L"%s", L"%d" });
    RequireFormat(ui.generatedAssetPrecacheSaved, L"GeneratedAssetPrecacheSaved", { L"%s" });
    RequireFormat(ui.generatedAssetPrecacheSummary, L"GeneratedAssetPrecacheSummary", { L"%s", L"%d" });
    RequireFormat(ui.failedSaveAsset, L"FailedSaveAsset", { L"%s" });
    RequireFormat(ui.failedSaveScaledAsset, L"FailedSaveScaledAsset", { L"%s", L"%d" });
    RequireFormat(ui.savePngInvalidInput, L"SavePngInvalidInput", { L"%s" });
    RequireFormat(ui.savePngGdiFailure, L"SavePngGdiFailure", { L"%s", L"%d" });
    RequireFormat(ui.savePngReplaceFailed, L"SavePngReplaceFailed", { L"%s", L"%s" });
    RequireFormat(ui.savePngReplaceRetrying, L"SavePngReplaceRetrying", { L"%d", L"%d", L"%s", L"%lu", L"%s", L"%d" });
    RequireFormat(ui.deletedDisabledAsset, L"DeletedDisabledAsset", { L"%s" });
    RequireFormat(ui.failedDeleteDisabledAsset, L"FailedDeleteDisabledAsset", { L"%s" });
    RequireFormat(ui.appxManifestCreated, L"AppxManifestCreated", { L"%s" });
    RequireFormat(ui.appxManifestExisting, L"AppxManifestExisting", { L"%s" });
    RequireFormat(ui.appxManifestRegenerated, L"AppxManifestRegenerated", { L"%s" });
    RequireFormat(ui.appxManifestCreateFailed, L"AppxManifestCreateFailed", { L"%s" });
    RequireFormat(ui.appxManifestRegenerateFailed, L"AppxManifestRegenerateFailed", { L"%s" });
    RequireFormat(ui.manifestPath, L"ManifestPath", { L"%s" });
    RequireFormat(ui.comRegistrationUri, L"ComRegistrationUri", { L"%s" });
    RequireFormat(ui.comRegistrationTimeoutDetails, L"ComRegistrationTimeoutDetails", { L"%s", L"%d" });
    RequireFormat(ui.comRegistrationHelperSummary, L"ComRegistrationHelperSummary", { L"%s" });
    RequireFormat(ui.comRegistrationHelperStarted, L"ComRegistrationHelperStarted", { L"%lu" });
    RequireFormat(ui.comRegistrationHelperExitCode, L"ComRegistrationHelperExitCode", { L"%08X" });
    RequireFormat(ui.comRegistrationHelperCrashed, L"ComRegistrationHelperCrashed", { L"%08X" });
    RequireFormat(ui.comRegistrationHelperTerminateFailed, L"ComRegistrationHelperTerminateFailed", { L"%lu" });
    RequireFormat(ui.comRegistrationHelperStillRunning, L"ComRegistrationHelperStillRunning", { L"%lu" });
    RequireFormat(ui.comRegistrationHelperTerminated, L"ComRegistrationHelperTerminated", { L"%lu" });
    RequireFormat(ui.comRegistrationException, L"ComRegistrationException", { L"%08X" });
    RequireFormat(ui.comExceptionMessage, L"ComExceptionMessage", { L"%s" });
    RequireFormat(ui.powerShellCommand, L"PowerShellCommand", { L"%s" });
    RequireFormat(ui.powerShellLaunchDetails, L"PowerShellLaunchDetails", { L"%s", L"%s", L"%d", L"%d" });
    RequireFormat(ui.powerShellExeInvalidPath, L"PowerShellExeInvalidPath", { L"%s" });
    RequireFormat(ui.powerShellProcessStarted, L"PowerShellProcessStarted", { L"%lu" });
    RequireFormat(ui.powerShellTerminateRequested, L"PowerShellTerminateRequested", { L"%lu" });
    RequireFormat(ui.powerShellTerminateFailed, L"PowerShellTerminateFailed", { L"%lu" });
    RequireFormat(ui.powerShellStillRunningAfterTimeout, L"PowerShellStillRunningAfterTimeout", { L"%lu" });
    RequireFormat(ui.powerShellTerminatedAfterTimeout, L"PowerShellTerminatedAfterTimeout", { L"%lu" });
    RequireFormat(ui.powerShellOutputLimitExceededLog, L"PowerShellOutputLimitExceededLog", { L"%lu" });
    RequireFormat(ui.powerShellWaitFailedMessage, L"PowerShellWaitFailedMessage", { L"%lu" });
    RequireFormat(ui.powerShellErrorCode, L"PowerShellErrorCode", { L"%08X" });
    RequireFormat(ui.powerShellOutputTruncated, L"PowerShellOutputTruncated", { L"%d" });
    RequireFormat(ui.generationUnhandledException, L"GenerationUnhandledException", { L"%s" });
    RequireFormat(ui.generationThreadStartFailed, L"GenerationThreadStartFailed", { L"%s" });
    RequireFormat(ui.pollThreadUnhandledException, L"PollThreadUnhandledException", { L"%s" });
    RequireFormat(ui.pollThreadStartFailed, L"PollThreadStartFailed", { L"%s" });
    RequireFormat(ui.missingManifestAssets, L"MissingManifestAssets", { L"%s" });
    RequireFormat(ui.registrationBlockedUnresolved, L"RegistrationBlockedUnresolved", { L"%s" });
    RequireFormat(ui.registrationUnresolvedMarked, L"RegistrationUnresolvedMarked", { L"%s" });
    RequireFormat(ui.registrationUnresolvedCleared, L"RegistrationUnresolvedCleared", { L"%s" });
    RequireFormat(ui.registrationUnresolvedExpired, L"RegistrationUnresolvedExpired", { L"%s" });
    RequireFormat(ui.wallpaperDetectionMethodFailed, L"WallpaperDetectionMethodFailed", { L"%s" });
    RequireFormat(ui.wallpaperDetectionEmptyUsingLast, L"WallpaperDetectionEmptyUsingLast", { L"%s" });
    RequireFormat(ui.wallpaperDetectionMethodReturnedInvalid, L"WallpaperDetectionMethodReturnedInvalid", { L"%s", L"%s" });
    RequireFormat(ui.wallpaperDetectionFallbackSelected, L"WallpaperDetectionFallbackSelected", { L"%s", L"%s" });
    RequireFormat(ui.wallpaperDetectionFallbackDisabled, L"WallpaperDetectionFallbackDisabled", { L"%s" });
}

static std::wstring EnsureTrailingSpace(std::wstring s)
{
    if (!s.empty() && s.back() != L' ')
        s.push_back(L' ');
    return s;
}

static void NormalizeSeparatorStrings(UiStrings& ui)
{
    ui.logPathPrefix = EnsureTrailingSpace(ui.logPathPrefix);
    ui.psStatusPrefix = EnsureTrailingSpace(ui.psStatusPrefix);
    ui.fitModePrefix = EnsureTrailingSpace(ui.fitModePrefix);
}

