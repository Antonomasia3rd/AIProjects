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

    for (const auto& d : g_defaults)
    {
        std::wstring value;
        if (!haveText || !ReadIniValueFromDoc(doc, d.section, d.key, value))
        {
            if (!WriteIniValueToText(iniText, d.section, d.key, d.value))
            {
                QueueStartupWarning(L"[!] Failed to update INI setting default: [" + std::wstring(d.section ? d.section : L"") + L"] " + std::wstring(d.key ? d.key : L""));
                return false;
            }
            changed = true;
            doc = ParseIniDocument(iniText);
            haveText = true;
        }
    }

    std::vector<IniEntry> powerShellErrorEntries;
    bool havePowerShellErrorSection = ReadIniSectionFromDoc(doc, POWERSHELL_ERROR_MESSAGES_SECTION, powerShellErrorEntries);
    for (const auto& d : g_powerShellErrorMessageDefaults)
    {
        std::wstring existing;
        if (havePowerShellErrorSection && ReadIniValueFromDoc(doc, d.section, d.key, existing))
            continue;

        if (!WriteIniValueToText(iniText, d.section, d.key, d.value))
        {
            QueueStartupWarning(L"[!] Failed to update INI PowerShell error default: [" + std::wstring(d.section ? d.section : L"") + L"] " + std::wstring(d.key ? d.key : L""));
            return false;
        }
        changed = true;
        doc = ParseIniDocument(iniText);
        havePowerShellErrorSection = true;
    }

    std::vector<IniEntry> commandLineHelpEntries;
    bool haveCommandLineHelpSection = ReadIniSectionFromDoc(doc, COMMAND_LINE_HELP_SECTION, commandLineHelpEntries);
    for (const auto& d : g_commandLineHelpDefaults)
    {
        std::wstring existing;
        if (haveCommandLineHelpSection && ReadIniValueFromDoc(doc, d.section, d.key, existing))
            continue;

        if (!WriteIniValueToText(iniText, d.section, d.key, d.value))
        {
            QueueStartupWarning(L"[!] Failed to update INI command-line help default: [" + std::wstring(d.section ? d.section : L"") + L"] " + std::wstring(d.key ? d.key : L""));
            return false;
        }
        changed = true;
        doc = ParseIniDocument(iniText);
        haveCommandLineHelpSection = true;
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


static void ValidateFormatStrings(UiStrings& ui);
static void NormalizeSeparatorStrings(UiStrings& ui);

void LoadUiStrings()
{
    UiStrings staged;
    staged.generalTitle = IniReadS(L"Strings", L"GeneralTitle", L"Application:");
    staged.trayContentsTitle = IniReadS(L"Strings", L"TrayContentsTitle", L"Tile contents");
    staged.traySourcesTitle = IniReadS(L"Strings", L"TraySourcesTitle", L"Sources and accounts");
    staged.trayUpdatesTitle = IniReadS(L"Strings", L"TrayUpdatesTitle", L"Updates and cycling");
    staged.trayQuickLayoutsTitle = IniReadS(L"Strings", L"TrayQuickLayoutsTitle", L"Presets and imports");
    staged.trayStartupTitle = IniReadS(L"Strings", L"TrayStartupTitle", L"Launch at sign-in");
    staged.trayInterfaceTitle = IniReadS(L"Strings", L"TrayInterfaceTitle", L"Tray and console");
    staged.trayPackageTitle = IniReadS(L"Strings", L"TrayPackageTitle", L"Package registration and compatibility");
    staged.wallpaperTitle = IniReadS(L"Strings", L"WallpaperTitle", L"Wallpaper:");
    staged.appearanceAssetsTitle = IniReadS(L"Strings", L"AppearanceAssetsTitle", L"Tile display:");
    staged.diagnosticsTitle = IniReadS(L"Strings", L"DiagnosticsTitle", L"Diagnostics:");
    staged.loggingTitle = IniReadS(L"Strings", L"LoggingTitle", L"Logging:");
    staged.wallpaperFittingTitle = IniReadS(L"Strings", L"WallpaperFittingTitle", L"Wallpaper fitting:");
    staged.wallpaperDetectionTitle = IniReadS(L"Strings", L"WallpaperDetectionTitle", L"Wallpaper detection");
    staged.wallpaperDecodeTitle = IniReadS(L"Strings", L"WallpaperDecodeTitle", L"Decode memory");
    staged.methodsTitle = IniReadS(L"Strings", L"MethodsTitle", L"Methods:");
    staged.assetsTitle = IniReadS(L"Strings", L"AssetsTitle", L"Assets:");
    staged.dpiScalesTitle = IniReadS(L"Strings", L"DpiScalesTitle", L"DPI scales:");
    staged.cachingTitle = IniReadS(L"Strings", L"CachingTitle", L"Caching:");
    staged.liveTileTitle = IniReadS(L"Strings", L"LiveTileTitle", L"Live Tile:");
    staged.tileAppearanceTitle = IniReadS(L"Strings", L"TileAppearanceTitle", L"Tile appearance:");
    staged.tileTextTitle = IniReadS(L"Strings", L"TileTextTitle", L"Default text (without tile contents)");
    staged.tileTextEnabled = IniReadS(L"Strings", L"TileTextEnabled", L"Enable text overlay");
    staged.tileTextEdit = IniReadS(L"Strings", L"TileTextEdit", L"Edit text...");
    staged.tileTextClear = IniReadS(L"Strings", L"TileTextClear", L"Clear text");
    staged.tileTextCurrent = IniReadS(L"Strings", L"TileTextCurrent", L"Text: %s");
    staged.tileTextSecondaryEdit = IniReadS(L"Strings", L"TileTextSecondaryEdit", L"Edit secondary text...");
    staged.tileTextSecondaryClear = IniReadS(L"Strings", L"TileTextSecondaryClear", L"Clear secondary text");
    staged.tileTextSecondaryCurrent = IniReadS(L"Strings", L"TileTextSecondaryCurrent", L"Secondary: %s");
    staged.tileTextBadgeEdit = IniReadS(L"Strings", L"TileTextBadgeEdit", L"Edit badge text...");
    staged.tileTextBadgeClear = IniReadS(L"Strings", L"TileTextBadgeClear", L"Clear badge text");
    staged.tileTextBadgeCurrent = IniReadS(L"Strings", L"TileTextBadgeCurrent", L"Badge: %s");
    staged.tileTextApplyMedium = IniReadS(L"Strings", L"TileTextApplyMedium", L"Apply to Medium tile");
    staged.tileTextApplyWide = IniReadS(L"Strings", L"TileTextApplyWide", L"Apply to Wide tile");
    staged.tileTextApplyLarge = IniReadS(L"Strings", L"TileTextApplyLarge", L"Apply to Large tile");
    staged.tileTextEdited = IniReadS(L"Strings", L"TileTextEdited", L"[i] Tile text changed: %s");
    staged.tileTextCleared = IniReadS(L"Strings", L"TileTextCleared", L"[i] Tile text cleared.");
    staged.tileTextSummary = IniReadS(L"Strings", L"TileTextSummary", L"[i] Tile text overlay: %s (%s)");
    staged.tileTextInputTitle = IniReadS(L"Strings", L"TileTextInputTitle", L"Edit tile text");
    staged.tileTextSecondaryInputTitle = IniReadS(L"Strings", L"TileTextSecondaryInputTitle", L"Edit secondary tile text");
    staged.tileTextBadgeInputTitle = IniReadS(L"Strings", L"TileTextBadgeInputTitle", L"Edit tile badge text");
    staged.tileTextInputPrompt = IniReadS(L"Strings", L"TileTextInputPrompt", L"Enter the primary text to render on generated tile assets.");
    staged.tileTextSecondaryInputPrompt = IniReadS(L"Strings", L"TileTextSecondaryInputPrompt", L"Enter the secondary text to render with the primary tile text.");
    staged.tileTextBadgeInputPrompt = IniReadS(L"Strings", L"TileTextBadgeInputPrompt", L"Enter the badge text to render on generated tile assets.");

    staged.listenWallpaper = IniReadS(L"Strings", L"ListenWallpaper", L"Listen Wallpaper");
    staged.trayIcon = IniReadS(L"Strings", L"TrayIcon", L"Tray Icon (this session)");
    staged.runAtStartup = IniReadS(L"Strings", L"RunAtStartup", L"Run at startup");
    staged.contentSourceTitle = IniReadS(L"Strings", L"ContentSourceTitle", L"Content and sources");
    staged.contentSourceWallpaper = IniReadS(L"Strings", L"ContentSourceWallpaper", L"Wallpaper only");
    staged.contentSourceRssFeed = IniReadS(L"Strings", L"ContentSourceRssFeed", L"RSS / Atom over wallpaper");
    staged.contentPresetSwitchPrompt = IniReadS(L"Strings", L"ContentPresetSwitchPrompt", L"Applying a quick layout turns off tile contents. Numbered entries stay saved and can be re-enabled later. RSS uses wallpaper as its background; the selected text display determines whether it remains visible.");
    staged.rssFeedSettingsTitle = IniReadS(L"Strings", L"RssFeedSettingsTitle", L"RSS / Atom settings");
    staged.rssFeedUrlLabel = IniReadS(L"Strings", L"RssFeedUrlLabel", L"Feed URL: %s");
    staged.rssFeedUserAgentLabel = IniReadS(L"Strings", L"RssFeedUserAgentLabel", L"User agent: %s");
    staged.rssFeedUpdateIntervalLabel = IniReadS(L"Strings", L"RssFeedUpdateIntervalLabel", L"Update interval: %d seconds");
    staged.rssFeedMaxItemsLabel = IniReadS(L"Strings", L"RssFeedMaxItemsLabel", L"Maximum items: %d");
    staged.rssFeedHttpTimeoutLabel = IniReadS(L"Strings", L"RssFeedHttpTimeoutLabel", L"HTTP timeout: %d seconds");
    staged.rssFeedMaxFeedBytesLabel = IniReadS(L"Strings", L"RssFeedMaxFeedBytesLabel", L"Response limit: %d bytes");
    staged.rssFeedUrlInputTitle = IniReadS(L"Strings", L"RssFeedUrlInputTitle", L"Edit RSS feed URL");
    staged.rssFeedUrlInputPrompt = IniReadS(L"Strings", L"RssFeedUrlInputPrompt", L"Enter a complete http:// or https:// RSS/Atom feed URL.");
    staged.rssFeedUserAgentInputTitle = IniReadS(L"Strings", L"RssFeedUserAgentInputTitle", L"Edit RSS user agent");
    staged.rssFeedUserAgentInputPrompt = IniReadS(L"Strings", L"RssFeedUserAgentInputPrompt", L"Enter the HTTP User-Agent sent when fetching the feed.");
    staged.usePowerShell = IniReadS(L"Strings", L"UsePowerShell", L"PowerShell only");
    staged.experimentalLiveTileUpdate = IniReadS(L"Strings", L"ExperimentalLiveTileUpdate", L"Live Tile update mode");
    staged.appxManifestTarget = IniReadS(L"Strings", L"AppxManifestTarget", L"AppxManifest target");
    staged.appxManifestTargetWindows10 = IniReadS(L"Strings", L"AppxManifestTargetWindows10", L"Windows 10");
    staged.appxManifestTargetWindows81 = IniReadS(L"Strings", L"AppxManifestTargetWindows81", L"Windows 8.1");
    staged.appxManifestTargetWindows8 = IniReadS(L"Strings", L"AppxManifestTargetWindows8", L"Windows 8");
    staged.win8LiveTileOopHelper = IniReadS(L"Strings", L"Win8LiveTileOopHelper", L"Experimental Win8/8.1 OOP Live Tile helper (disabled; failed with class registration on loose packages)");
    staged.win8LiveTileBackgroundTask = IniReadS(L"Strings", L"Win8LiveTileBackgroundTask", L"Experimental Win8/8.1 background task Live Tile helper (disabled; future research)");
    staged.win8LiveTileBrokerApp = IniReadS(L"Strings", L"Win8LiveTileBrokerApp", L"Use packaged WinRT broker app for Win8/8.1 Live Tile updates (recommended)");
    staged.win8LiveTileOopHelperState = IniReadS(L"Strings", L"Win8LiveTileOopHelperState", L"[i] Win8LiveTileOopHelper = %d");
    staged.win8LiveTileBackgroundTaskState = IniReadS(L"Strings", L"Win8LiveTileBackgroundTaskState", L"[i] Win8LiveTileBackgroundTask = %d");
    staged.win8LiveTileBrokerAppState = IniReadS(L"Strings", L"Win8LiveTileBrokerAppState", L"[i] Win8LiveTileBrokerApp = %d");
    staged.liveTileModeAuto = IniReadS(L"Strings", L"LiveTileModeAuto", L"Auto");
    staged.liveTileModeRegistration = IniReadS(L"Strings", L"LiveTileModeRegistration", L"Registration");
    staged.liveTileModeLiveTile = IniReadS(L"Strings", L"LiveTileModeLiveTile", L"Live Tile");
    staged.liveTileModeEnabled = IniReadS(L"Strings", L"LiveTileModeEnabled", L"Live Tile updates");
    staged.liveTileModeDisabled = IniReadS(L"Strings", L"LiveTileModeDisabled", L"Static tile updates");
    staged.liveTileModeTitle = IniReadS(L"Strings", L"LiveTileModeTitle", L"Mode");
    staged.liveTileTemplateTitle = IniReadS(L"Strings", L"LiveTileTemplateTitle", L"Windows 10 template");
    staged.liveTileTemplateAdaptive = IniReadS(L"Strings", L"LiveTileTemplateAdaptive", L"Adaptive");
    staged.liveTileTemplateWindows81Preset = IniReadS(L"Strings", L"LiveTileTemplateWindows81Preset", L"Windows 8.1 preset catalog");
    staged.liveTileTemplateChangedReason = IniReadS(L"Strings", L"LiveTileTemplateChangedReason", L"Live Tile template style changed");
    staged.liveTileBrandingTitle = IniReadS(L"Strings", L"LiveTileBrandingTitle", L"Branding");
    staged.liveTileBrandingAuto = IniReadS(L"Strings", L"LiveTileBrandingAuto", L"Automatic");
    staged.liveTileBrandingNone = IniReadS(L"Strings", L"LiveTileBrandingNone", L"None");
    staged.liveTileBrandingLogo = IniReadS(L"Strings", L"LiveTileBrandingLogo", L"Logo");
    staged.liveTileBrandingName = IniReadS(L"Strings", L"LiveTileBrandingName", L"Name");
    staged.liveTileBrandingNameAndLogo = IniReadS(L"Strings", L"LiveTileBrandingNameAndLogo", L"Name + logo");
    staged.liveTileBrandingChangedReason = IniReadS(L"Strings", L"LiveTileBrandingChangedReason", L"Live Tile branding changed");
    staged.liveTileRegistrationTitle = IniReadS(L"Strings", L"LiveTileRegistrationTitle", L"Registration");
    staged.liveTileRuntimeTitle = IniReadS(L"Strings", L"LiveTileRuntimeTitle", L"Runtime behavior");
    staged.liveTileWindows8Title = IniReadS(L"Strings", L"LiveTileWindows8Title", L"Windows 8 / 8.1");
    staged.liveTileRelaunchOnSwitch = IniReadS(L"Strings", L"LiveTileRelaunchOnSwitch", L"Relaunch when runtime mismatches");
    staged.clearLiveTileOnShutdown = IniReadS(L"Strings", L"ClearLiveTileOnShutdown", L"Clear Live Tile on shutdown");
    staged.liveTileRelaunchToPackagedQueued = IniReadS(L"Strings", L"LiveTileRelaunchToPackagedQueued", L"[i] Live Tile runtime mismatch detected; relaunching through the registered package entry.");
    staged.liveTileRelaunchToUnpackagedQueued = IniReadS(L"Strings", L"LiveTileRelaunchToUnpackagedQueued", L"[i] Live Tile runtime mismatch detected; relaunching as unpackaged desktop app.");
    staged.liveTileClearOnShutdown = IniReadS(L"Strings", L"LiveTileClearOnShutdown", L"[i] Clearing Live Tile on shutdown.");
    staged.liveTileClearOnShutdownSkipped = IniReadS(L"Strings", L"LiveTileClearOnShutdownSkipped", L"[i] Clear Live Tile on shutdown skipped: %s");
    staged.liveTileClearOnShutdownSuccess = IniReadS(L"Strings", L"LiveTileClearOnShutdownSuccess", L"[i] Live Tile cleared on shutdown.");
    staged.liveTileClearForRegistration = IniReadS(L"Strings", L"LiveTileClearForRegistration", L"[i] Clearing the previous native Live Tile notification before static registration.");
    staged.liveTileClearForRegistrationSuccess = IniReadS(L"Strings", L"LiveTileClearForRegistrationSuccess", L"[i] Previous native Live Tile notification cleared before static registration.");
    staged.liveTileClearForRegistrationFailed = IniReadS(L"Strings", L"LiveTileClearForRegistrationFailed", L"[!] Could not clear the previous native Live Tile notification before static registration: %s");
    staged.liveTileClearForRegistrationFailedUnknown = IniReadS(L"Strings", L"LiveTileClearForRegistrationFailedUnknown", L"Could not clear the previous native Live Tile notification before static registration.");
    staged.liveTileStaticIconRefreshPending = IniReadS(L"Strings", L"LiveTileStaticIconRefreshPending", L"[i] Live Tile static icon refresh is pending; relaunching as unpackaged desktop app first.");
    staged.liveTileRelaunchedUnpackaged = IniReadS(L"Strings", L"LiveTileRelaunchedUnpackaged", L"[i] Relaunched unpackaged desktop instance after Live Tile mode switch.");
    staged.liveTileRelaunchedUnpackagedDirectFallback = IniReadS(L"Strings", L"LiveTileRelaunchedUnpackagedDirectFallback", L"[i] Relaunched desktop instance after Live Tile mode switch using direct fallback.");
    staged.liveTileRelaunchedPackaged = IniReadS(L"Strings", L"LiveTileRelaunchedPackaged", L"[i] Relaunched packaged app instance after Live Tile mode switch.");
    staged.liveTilePackagedRelaunchSkippedPending = IniReadS(L"Strings", L"LiveTilePackagedRelaunchSkippedPending", L"[!] Packaged relaunch skipped because Live Tile mode re-registration is still pending.");
    staged.generateOnStartup = IniReadS(L"Strings", L"GenerateOnStartup", L"Generate on Startup");
    staged.generateOnStartupOnlyWhenChanged = IniReadS(L"Strings", L"GenerateOnStartupOnlyWhenChanged", L"Generate on Startup only when changed");
    staged.hideDisabledEntries = IniReadS(L"Strings", L"HideDisabledEntries", L"Hide disabled entries");
    staged.generateDesktopIconForDisabledEntries = IniReadS(L"Strings", L"GenerateDesktopIconForDisabledEntries", L"Generate Desktop Icon for disabled entries");
    staged.deleteDisabledAssets = IniReadS(L"Strings", L"DeleteDisabledAssets", L"Auto-delete disabled asset files");
    staged.wallpaperDetectionFallback = IniReadS(L"Strings", L"WallpaperDetectionFallback", L"Fallback when selected path is invalid");
    staged.wallpaperDecodeLowMemory = IniReadS(L"Strings", L"WallpaperDecodeLowMemory", L"Low-memory wallpaper decode");
    staged.wallpaperDecodeMaxLongEdgeLabel = IniReadS(L"Strings", L"WallpaperDecodeMaxLongEdgeLabel", L"Wallpaper decode max edge: %s");
    staged.wallpaperDecodeAuto = IniReadS(L"Strings", L"WallpaperDecodeAuto", L"auto");
    staged.wallpaperDecodePxText = IniReadS(L"Strings", L"WallpaperDecodePxText", L"%d px");
    staged.liveWallpaperCaptureTitle = IniReadS(L"Strings", L"LiveWallpaperCaptureTitle", L"Live Wallpaper Detection:");
    staged.liveWallpaperCapture = IniReadS(L"Strings", L"LiveWallpaperCapture", L"Capture live wallpaper snapshot");
    staged.liveWallpaperCaptureScreenFallback = IniReadS(L"Strings", L"LiveWallpaperCaptureScreenFallback", L"Unsafe screen fallback (may capture desktop)");
    staged.liveWallpaperCaptureDelayMsLabel = IniReadS(L"Strings", L"LiveWallpaperCaptureDelayMsLabel", L"Capture delay: %d ms");
    staged.liveWallpaperCaptureRefreshMsLabel = IniReadS(L"Strings", L"LiveWallpaperCaptureRefreshMsLabel", L"Capture refresh: %s");
    staged.liveWallpaperCaptureStartupRefreshMsLabel = IniReadS(L"Strings", L"LiveWallpaperCaptureStartupRefreshMsLabel", L"Startup recapture: %s");
    staged.liveWallpaperCaptureStartupRefreshDurationMsLabel = IniReadS(L"Strings", L"LiveWallpaperCaptureStartupRefreshDurationMsLabel", L"Startup recapture duration: %s");
    staged.liveWallpaperCaptureRefreshOnce = IniReadS(L"Strings", L"LiveWallpaperCaptureRefreshOnce", L"once");
    staged.liveWallpaperCaptureOff = IniReadS(L"Strings", L"LiveWallpaperCaptureOff", L"off");
    staged.liveWallpaperCaptureMsText = IniReadS(L"Strings", L"LiveWallpaperCaptureMsText", L"%d ms");
    staged.liveWallpaperProviderNone = IniReadS(L"Strings", L"LiveWallpaperProviderNone", L"None");
    staged.liveWallpaperProviderLive = IniReadS(L"Strings", L"LiveWallpaperProviderLive", L"Live wallpaper");
    staged.generateScaleAuto = IniReadS(L"Strings", L"GenerateScaleAuto", L"Auto: current DPI scale");
    staged.generateScaleAutoPreservesManualToggles = IniReadS(L"Strings", L"GenerateScaleAutoPreservesManualToggles", L"Manual scale checkboxes are remembered but ignored while Auto is enabled.");
    staged.generateScale100 = IniReadS(L"Strings", L"GenerateScale100", L"100%");
    staged.generateScale125 = IniReadS(L"Strings", L"GenerateScale125", L"125%");
    staged.generateScale150 = IniReadS(L"Strings", L"GenerateScale150", L"150%");
    staged.generateScale200 = IniReadS(L"Strings", L"GenerateScale200", L"200%");
    staged.generateScale400 = IniReadS(L"Strings", L"GenerateScale400", L"400%");
    staged.currentDpiScaleLabel = IniReadS(L"Strings", L"CurrentDpiScaleLabel", L"Current DPI: %d%% (asset scale: %d%%)");
    staged.generatedAssetCache = IniReadS(L"Strings", L"GeneratedAssetCache", L"Generated asset cache");
    staged.generatedAssetPrecache = IniReadS(L"Strings", L"GeneratedAssetPrecache", L"Pre-cache slideshow wallpapers");
    staged.generatedAssetCacheMaxEntriesLabel = IniReadS(L"Strings", L"GeneratedAssetCacheMaxEntriesLabel", L"Cache max entries: %d");
    staged.generatedAssetPrecacheMaxFilesLabel = IniReadS(L"Strings", L"GeneratedAssetPrecacheMaxFilesLabel", L"Pre-cache max files: %d");
    staged.showMenuAsDropdown = IniReadS(L"Strings", L"ShowMenuAsDropdown", L"Group settings into submenus");
    staged.notificationsTitle = IniReadS(L"Strings", L"NotificationsTitle", L"Notifications:");
    staged.notificationsEnabled = IniReadS(L"Strings", L"NotificationsEnabled", L"Enable notifications");
    staged.notifyOnStart = IniReadS(L"Strings", L"NotifyOnStart", L"Notify when generation starts");
    staged.notifyOnSuccess = IniReadS(L"Strings", L"NotifyOnSuccess", L"Notify when generation succeeds");
    staged.notifyOnFailure = IniReadS(L"Strings", L"NotifyOnFailure", L"Notify when generation, wallpaper, or registration fails");
    staged.notifyOnBusy = IniReadS(L"Strings", L"NotifyOnBusy", L"Notify when generation is already running");
    staged.notifyOnAlreadyRunning = IniReadS(L"Strings", L"NotifyOnAlreadyRunning", L"Notify when the app is already running");
    staged.notifyOnSingleInstanceFailure = IniReadS(L"Strings", L"NotifyOnSingleInstanceFailure", L"Notify when single-instance protection fails");
    staged.showConsole = IniReadS(L"Strings", L"ShowConsole", L"Show Console");
    staged.generateNow = IniReadS(L"Strings", L"GenerateNow", L"Update tile now");
    staged.trimWorkingSetOnIdle = IniReadS(L"Strings", L"TrimWorkingSetOnIdle", L"Trim working set when idle");
    staged.trimWorkingSetOperation = IniReadS(L"Strings", L"TrimWorkingSetOperation", L"SetProcessWorkingSetSize(trim idle working set)");
    staged.idleTrimIntervalMsLabel = IniReadS(L"Strings", L"IdleTrimIntervalMsLabel", L"Idle trim interval: %s");
    staged.compactCrtHeapOnIdle = IniReadS(L"Strings", L"CompactCrtHeapOnIdle", L"Compact CRT heap when idle");
    staged.keepGdiPlusLoaded = IniReadS(L"Strings", L"KeepGdiPlusLoaded", L"Keep GDI+ loaded after image work");

    staged.loggingEnable = IniReadS(L"Strings", L"LoggingEnable", L"Enable");
    staged.changePath = IniReadS(L"Strings", L"ChangePath", L"Change path...");
    staged.renamePath = IniReadS(L"Strings", L"RenamePath", L"Rename path...");
    staged.openInExplorer = IniReadS(L"Strings", L"OpenInExplorer", L"Open in Explorer");
    staged.resetDefault = IniReadS(L"Strings", L"ResetDefault", L"Reset to default");
    staged.showPowerShellLog = IniReadS(L"Strings", L"ShowPowerShellLog", L"Show PowerShell Log");

    staged.logPathPrefix = IniReadS(L"Strings", L"LogPathPrefix", L"Path: ");
    staged.logPathTitle = IniReadS(L"Strings", L"LogPathTitle", L"Log Path");
    staged.psStatusPrefix = IniReadS(L"Strings", L"PSStatusPrefix", L"PS Status: ");
    staged.psStatusTitle = IniReadS(L"Strings", L"PSStatusTitle", L"PS Status");

    staged.disableFitting = IniReadS(L"Strings", L"DisableFitting", L"Disable Fitting");
    staged.listenFit = IniReadS(L"Strings", L"ListenFit", L"Listen Fit Mode");
    staged.fitModePrefix = IniReadS(L"Strings", L"FitModePrefix", L"Fit Mode: ");
    staged.fitModeForced = IniReadS(L"Strings", L"FitModeForced", L"Fit Mode: Fill (forced)");

    staged.exitText = IniReadS(L"Strings", L"Exit", L"Exit");
    staged.shutdownPendingTitle = IniReadS(L"Strings", L"ShutdownPendingTitle", L"Shutdown pending:");
    staged.shutdownPendingReason = IniReadS(L"Strings", L"ShutdownPendingReason", L"Waiting for generation/registration: %s");
    staged.cancelShutdown = IniReadS(L"Strings", L"CancelShutdown", L"Cancel shutdown");
    staged.forceShutdown = IniReadS(L"Strings", L"ForceShutdown", L"Force shutdown");
    staged.shutdownDelayedNotification = IniReadS(L"Strings", L"ShutdownDelayedNotification", L"Exit is waiting for generation/registration to finish: %s");
    staged.shutdownRequested = IniReadS(L"Strings", L"ShutdownRequested", L"[i] Shutdown requested.");
    staged.shutdownCancelled = IniReadS(L"Strings", L"ShutdownCancelled", L"[i] Shutdown cancelled.");
    staged.forceShutdownRequested = IniReadS(L"Strings", L"ForceShutdownRequested", L"[!] Force shutdown requested.");
    staged.previousForceShutdownCleanupTitle = IniReadS(L"Strings", L"PreviousForceShutdownCleanupTitle", L"Previous force shutdown");
    staged.previousForceShutdownCleanupWarning = IniReadS(L"Strings", L"PreviousForceShutdownCleanupWarning", L"Previous run used Force shutdown while work was pending (%s). Skipped cleanup: %s. Downside: %s");

    staged.renameDialogTitle = IniReadS(L"Strings", L"RenameDialogTitle", L"Rename Log Path");
    staged.renameDialogPrompt = IniReadS(L"Strings", L"RenameDialogPrompt", L"Enter the new log file path.");
    staged.okText = IniReadS(L"Strings", L"OKText", L"OK");
    staged.cancelText = IniReadS(L"Strings", L"CancelText", L"Cancel");
    staged.errorTitle = IniReadS(L"Strings", L"ErrorTitle", L"Error");
    staged.pathCannotBeEmpty = IniReadS(L"Strings", L"PathCannotBeEmpty", L"Path cannot be empty.");

    staged.noPowerShellOutputTitle = IniReadS(L"Strings", L"NoPowerShellOutputTitle", L"PowerShell Output");
    staged.noPowerShellOutput = IniReadS(L"Strings", L"NoPowerShellOutput", L"No PowerShell output.");
    staged.powerShellOutputTruncated = IniReadS(L"Strings", L"PowerShellOutputTruncated", L"[i] Output truncated for display; see the log for the full output (%d characters hidden).");

    staged.generateNowTitle = IniReadS(L"Strings", L"GenerateNowTitle", L"Generate Now");
    staged.wallpaperNotFound = IniReadS(L"Strings", L"WallpaperNotFound", L"Could not detect current wallpaper.");
    staged.currentWallpaperNotFound = IniReadS(L"Strings", L"CurrentWallpaperNotFound", L"Could not detect current wallpaper.");

    staged.programStarting = IniReadS(L"Strings", L"ProgramStarting", L"Program starting...");
    staged.desktopStubVersionSummary = IniReadS(L"Strings", L"DesktopStubVersionSummary", L"[i] DesktopStub version: %s");
    staged.notificationTitle = IniReadS(L"Strings", L"NotificationTitle", L"DesktopStub");
    staged.notificationGenerationStarted = IniReadS(L"Strings", L"NotificationGenerationStarted", L"Wallpaper generation started.");
    staged.notificationGenerationSuccess = IniReadS(L"Strings", L"NotificationGenerationSuccess", L"Wallpaper generation completed successfully.");
    staged.notificationGenerationFailed = IniReadS(L"Strings", L"NotificationGenerationFailed", L"Wallpaper generation failed.");
    staged.notificationGenerationBusy = IniReadS(L"Strings", L"NotificationGenerationBusy", L"Wallpaper generation is already running.");
    staged.notificationAlreadyRunning = IniReadS(L"Strings", L"NotificationAlreadyRunning", L"DesktopStub is already running.");
    staged.notificationAlreadyRunningTrayPersistent = IniReadS(L"Strings", L"NotificationAlreadyRunningTrayPersistent", L"DesktopStub is already running. Tray icon is enabled in the config, so it will stay visible after restart.");
    staged.notificationAlreadyRunningTraySession = IniReadS(L"Strings", L"NotificationAlreadyRunningTraySession", L"DesktopStub is already running. Tray icon is visible for this session only; it will be hidden again after restart because TrayIcon=0 in the config.");
    staged.notificationSingleInstanceFailure = IniReadS(L"Strings", L"NotificationSingleInstanceFailure", L"Single-instance protection failed; another copy may run.");
    staged.notificationTrayIconHidden = IniReadS(L"Strings", L"NotificationTrayIconHidden", L"Tray icon hidden for this session. Run this executable again to restore it.");
    staged.manualGenerateTriggered = IniReadS(L"Strings", L"ManualGenerateTriggered", L"Manual generate triggered.");
    staged.liveTileModeChanged = IniReadS(L"Strings", L"LiveTileModeChanged", L"Live Tile mode changed.");
    staged.manifestTargetChanged = IniReadS(L"Strings", L"ManifestTargetChanged", L"AppxManifest target changed.");
    staged.liveTileModeReregistrationQueued = IniReadS(L"Strings", L"LiveTileModeReregistrationQueued", L"[i] Queued one-time Appx re-registration because Live Tile mode changed.");
    staged.liveTileModeReregistrationQueuedNoWallpaper = IniReadS(L"Strings", L"LiveTileModeReregistrationQueuedNoWallpaper", L"[!] Live Tile mode changed; one-time Appx re-registration is pending but current wallpaper could not be detected.");
    staged.startingWallpaperGeneration = IniReadS(L"Strings", L"StartingWallpaperGeneration", L"Starting wallpaper generation due to %s.");
    staged.wallpaperSource = IniReadS(L"Strings", L"WallpaperSource", L"Wallpaper source: %s");
    staged.wallpaperImageLoaded = IniReadS(L"Strings", L"WallpaperImageLoaded", L"[i] Wallpaper image loaded (%d x %d).");
    staged.wallpaperImageLoadedWic = IniReadS(L"Strings", L"WallpaperImageLoadedWic", L"[i] Wallpaper image loaded with low-memory WIC decode: %lu x %lu (max long edge=%d).");
    staged.wallpaperImageLoadedGdiWicFallback = IniReadS(L"Strings", L"WallpaperImageLoadedGdiWicFallback", L"[i] Wallpaper image loaded with GDI+ after low-memory WIC decode fallback: %d x %d (requested max long edge=%d).");
    staged.wallpaperImageLoadedWicDownscaled = IniReadS(L"Strings", L"WallpaperImageLoadedWicDownscaled", L"[i] Wallpaper image loaded with low-memory WIC decode: %lu x %lu -> %lu x %lu (max long edge=%d).");
    staged.wallpaperImageLoadedWicMemoryConstrained = IniReadS(L"Strings", L"WallpaperImageLoadedWicMemoryConstrained", L"[i] Wallpaper image loaded with low-memory WIC decode: %lu x %lu -> %lu x %lu (requested %lu x %lu; memory-limited from max long edge=%d).");
    staged.renderModeSummary = IniReadS(L"Strings", L"RenderModeSummary", L"[i] Render fit mode: %s");
    staged.assetsDirectoryReady = IniReadS(L"Strings", L"AssetsDirectoryReady", L"[i] Assets directory ready: %s");
    staged.failedLoadWallpaper = IniReadS(L"Strings", L"FailedLoadWallpaper", L"Failed to load wallpaper image.");
    staged.iniEncodingNormalized = IniReadS(L"Strings", L"IniEncodingNormalized", L"[i] INI file normalized to UTF-8 with BOM.");
    staged.skippingAssetDisabled = IniReadS(L"Strings", L"SkippingAssetDisabled", L"Skipping %s (disabled in settings).");
    staged.skippingStaticAssetLiveTileMode = IniReadS(L"Strings", L"SkippingStaticAssetLiveTileMode", L"Skipping %s (static manifest assets are disabled in Live Tile mode).");
    staged.generatedDesktopIconAsset = IniReadS(L"Strings", L"GeneratedDesktopIconAsset", L"Generated desktop icon for disabled %s");
    staged.activeScales = IniReadS(L"Strings", L"ActiveScales", L"[i] Active scales: %s");
    staged.savedAsset = IniReadS(L"Strings", L"SavedAsset", L"Saved %s");
    staged.savedScaledAsset = IniReadS(L"Strings", L"SavedScaledAsset", L"Saved %s (scale %d%%)");
    staged.generatedAssetCacheHit = IniReadS(L"Strings", L"GeneratedAssetCacheHit", L"[i] Reused cached generated assets: %s");
    staged.generatedAssetCacheSaved = IniReadS(L"Strings", L"GeneratedAssetCacheSaved", L"[i] Saved generated asset cache: %s");
    staged.generatedAssetCacheSummary = IniReadS(L"Strings", L"GeneratedAssetCacheSummary", L"[i] Generated asset cache: %s (max entries=%d)");
    staged.generatedAssetPrecacheSaved = IniReadS(L"Strings", L"GeneratedAssetPrecacheSaved", L"[i] Precached generated assets: %s");
    staged.generatedAssetPrecacheSummary = IniReadS(L"Strings", L"GeneratedAssetPrecacheSummary", L"[i] Generated asset pre-cache: %s (max files=%d)");
    staged.generatedAssetPrecacheInactive = IniReadS(L"Strings", L"GeneratedAssetPrecacheInactive", L"[i] Generated asset pre-cache is configured on but inactive because generated asset cache is disabled or max entries is 0.");
    staged.failedSaveAsset = IniReadS(L"Strings", L"FailedSaveAsset", L"Failed to save %s");
    staged.failedSaveScaledAsset = IniReadS(L"Strings", L"FailedSaveScaledAsset", L"Failed to save %s (scale %d%%)");
    staged.savePngInvalidInput = IniReadS(L"Strings", L"SavePngInvalidInput", L"[!] SavePNG skipped for %s: invalid bitmap, path, or PNG encoder.");
    staged.savePngGdiFailure = IniReadS(L"Strings", L"SavePngGdiFailure", L"[!] SavePNG GDI+ save failed for %s (status=%d).");
    staged.savePngReplaceFailed = IniReadS(L"Strings", L"SavePngReplaceFailed", L"[!] SavePNG replace failed for %s (temp=%s).");
    staged.savePngReplaceRetrying = IniReadS(L"Strings", L"SavePngReplaceRetrying", L"[!] SavePNG replace attempt %d/%d failed for %s (error %lu: %s); retrying in %d ms.");
    staged.deletedDisabledAsset = IniReadS(L"Strings", L"DeletedDisabledAsset", L"[i] Deleted disabled asset file: %s");
    staged.failedDeleteDisabledAsset = IniReadS(L"Strings", L"FailedDeleteDisabledAsset", L"[!] Failed to delete disabled asset file: %s");

    staged.reRegisteringManifest = IniReadS(L"Strings", L"ReRegisteringManifest", L"Re-registering AppxManifest due to regenerated assets.");
    staged.updatingLiveTile = IniReadS(L"Strings", L"UpdatingLiveTile", L"Updating Live Tile from regenerated assets.");
    staged.reRegisteringManifestForLiveTileModeChange = IniReadS(L"Strings", L"ReRegisteringManifestForLiveTileModeChange", L"Re-registering AppxManifest once because Live Tile mode changed.");
    staged.liveTileModeReregistrationComplete = IniReadS(L"Strings", L"LiveTileModeReregistrationComplete", L"[i] Live Tile mode change re-registration completed.");
    staged.appxManifestCreated = IniReadS(L"Strings", L"AppxManifestCreated", L"[i] Created AppxManifest.xml: %s");
    staged.appxManifestExisting = IniReadS(L"Strings", L"AppxManifestExisting", L"[i] Using existing AppxManifest.xml: %s");
    staged.appxManifestRegenerated = IniReadS(L"Strings", L"AppxManifestRegenerated", L"[i] Regenerated AppxManifest.xml from configured defaults: %s");
    staged.appxManifestVersionUpdated = IniReadS(L"Strings", L"AppxManifestVersionUpdated", L"[i] Updated AppxManifest.xml package version to match DesktopStub: %s");
    staged.appxManifestCreateFailed = IniReadS(L"Strings", L"AppxManifestCreateFailed", L"[!] Failed to create AppxManifest.xml: %s");
    staged.appxManifestRegenerateFailed = IniReadS(L"Strings", L"AppxManifestRegenerateFailed", L"[!] Failed to regenerate AppxManifest.xml: %s");
    staged.manifestPath = IniReadS(L"Strings", L"ManifestPath", L"Manifest path: %s");
    staged.usingComRegistration = IniReadS(L"Strings", L"UsingComRegistration", L"Using COM Appx registration...");
    staged.comRegistrationUri = IniReadS(L"Strings", L"ComRegistrationUri", L"[i] COM registration URI: %s");
    staged.comRegistrationTimeoutDetails = IniReadS(L"Strings", L"ComRegistrationTimeoutDetails", L"[i] COM registration timeout=%s, cancel wait=%d ms");
    staged.comRegistrationHelperSummary = IniReadS(L"Strings", L"ComRegistrationHelperSummary", L"[i] COM registration isolation helper: %s");
    staged.comRegistrationHelperStarted = IniReadS(L"Strings", L"ComRegistrationHelperStarted", L"[i] COM registration helper started (pid=%lu).");
    staged.comRegistrationHelperExitCode = IniReadS(L"Strings", L"ComRegistrationHelperExitCode", L"[i] COM registration helper exited with code 0x%08X.");
    staged.comRegistrationHelperCrashed = IniReadS(L"Strings", L"ComRegistrationHelperCrashed", L"[!] COM registration helper crashed or was terminated (exit code 0x%08X).");
    staged.comRegistrationHelperTimedOut = IniReadS(L"Strings", L"ComRegistrationHelperTimedOut", L"[!] COM registration helper timed out.");
    staged.comRegistrationHelperTerminateFailed = IniReadS(L"Strings", L"ComRegistrationHelperTerminateFailed", L"[!] Failed to terminate timed-out COM registration helper (pid=%lu).");
    staged.comRegistrationHelperStillRunning = IniReadS(L"Strings", L"ComRegistrationHelperStillRunning", L"[!] COM registration helper is still running after terminate wait (pid=%lu).");
    staged.comRegistrationHelperTerminated = IniReadS(L"Strings", L"ComRegistrationHelperTerminated", L"[i] COM registration helper terminated after timeout (pid=%lu).");
    staged.invalidManifestPath = IniReadS(L"Strings", L"InvalidManifestPath", L"Invalid manifest path.");
    staged.comRegistrationSuccess = IniReadS(L"Strings", L"ComRegistrationSuccess", L"COM registration success.");
    staged.comRegistrationTimedOut = IniReadS(L"Strings", L"ComRegistrationTimedOut", L"COM registration timed out.");
    staged.comRegistrationFailed = IniReadS(L"Strings", L"ComRegistrationFailed", L"COM registration failed; falling back to PowerShell registration.");
    staged.comRegistrationCancelStillRunning = IniReadS(L"Strings", L"ComRegistrationCancelStillRunning", L"COM registration is still running after cancel; PowerShell fallback skipped to avoid concurrent registration.");
    staged.comRegistrationFallbackSkippedAfterTimeout = IniReadS(L"Strings", L"ComRegistrationFallbackSkippedAfterTimeout", L"COM registration timeout is unresolved; PowerShell fallback skipped to avoid concurrent registration.");
    staged.comRegistrationException = IniReadS(L"Strings", L"ComRegistrationException", L"COM registration threw exception: 0x%08X");
    staged.comExceptionMessage = IniReadS(L"Strings", L"ComExceptionMessage", L"COM message: %s");
    staged.launchingPowerShellRegistration = IniReadS(L"Strings", L"LaunchingPowerShellRegistration", L"Launching PowerShell registration...");
    staged.powerShellCommand = IniReadS(L"Strings", L"PowerShellCommand", L"Command: %s");
    staged.powerShellLaunchDetails = IniReadS(L"Strings", L"PowerShellLaunchDetails", L"[i] PowerShell executable: %s (timeout=%s, poll=%d ms, terminate wait=%d ms)");
    staged.powerShellExeInvalidPath = IniReadS(L"Strings", L"PowerShellExeInvalidPath", L"PowerShellExe must be a local absolute path; using default: %s");
    staged.powerShellProcessStarted = IniReadS(L"Strings", L"PowerShellProcessStarted", L"[i] PowerShell process started (pid=%lu).");
    staged.powerShellTerminateRequested = IniReadS(L"Strings", L"PowerShellTerminateRequested", L"[!] Terminating timed-out PowerShell process (pid=%lu).");
    staged.powerShellTerminateFailed = IniReadS(L"Strings", L"PowerShellTerminateFailed", L"[!] Failed to terminate timed-out PowerShell process (pid=%lu).");
    staged.powerShellStillRunningAfterTimeout = IniReadS(L"Strings", L"PowerShellStillRunningAfterTimeout", L"[!] PowerShell process is still running after terminate wait (pid=%lu).");
    staged.powerShellTerminatedAfterTimeout = IniReadS(L"Strings", L"PowerShellTerminatedAfterTimeout", L"[i] PowerShell process terminated after timeout (pid=%lu).");
    staged.powerShellCompleted = IniReadS(L"Strings", L"PowerShellCompleted", L"PowerShell registration completed successfully.");
    staged.powerShellTimedOut = IniReadS(L"Strings", L"PowerShellTimedOut", L"PowerShell registration timed out.");
    staged.powerShellErrorSideloadDisabled = IniReadS(L"Strings", L"PowerShellErrorSideloadDisabled", L"PowerShell error: Enable sideloading first!");
    staged.powerShellErrorCode = IniReadS(L"Strings", L"PowerShellErrorCode", L"PowerShell registration failed with exit code 0x%08X.");
    staged.powerShellOutputFollows = IniReadS(L"Strings", L"PowerShellOutputFollows", L"PowerShell output follows:");
    staged.powerShellRegistrationFailed = IniReadS(L"Strings", L"PowerShellRegistrationFailed", L"PowerShell registration did not complete successfully.");
    staged.assetGenerationFinished = IniReadS(L"Strings", L"AssetGenerationFinished", L"Asset generation and registration finished successfully.");
    staged.assetGenerationLiveTileFinished = IniReadS(L"Strings", L"AssetGenerationLiveTileFinished", L"Asset generation and Live Tile update finished successfully.");
    staged.assetGenerationFailed = IniReadS(L"Strings", L"AssetGenerationFailed", L"Asset generation did not complete successfully.");
    staged.appRegistrationFailed = IniReadS(L"Strings", L"AppRegistrationFailed", L"App registration did not complete successfully.");
    staged.liveTileUpdateSuccess = IniReadS(L"Strings", L"LiveTileUpdateSuccess", L"Live Tile update completed successfully.");
    staged.liveTileUpdateFailed = IniReadS(L"Strings", L"LiveTileUpdateFailed", L"Live Tile update did not complete successfully.");
    staged.liveTileUpdateRequiresIdentity = IniReadS(L"Strings", L"LiveTileUpdateRequiresIdentity", L"Live Tile update requires package identity; launch through the registered package entry.");
    staged.liveTileUpdateNoUsableAssets = IniReadS(L"Strings", L"LiveTileUpdateNoUsableAssets", L"Live Tile update failed: no valid tile assets were available.");
    staged.liveTileUpdateException = IniReadS(L"Strings", L"LiveTileUpdateException", L"Live Tile update threw exception: 0x%08X");
    staged.liveTileUpdateMessage = IniReadS(L"Strings", L"LiveTileUpdateMessage", L"Live Tile message: %s");
    staged.liveTilePackageIdentity = IniReadS(L"Strings", L"LiveTilePackageIdentity", L"[i] Live Tile package identity: %s");
    staged.liveTilePackagedHelperReportedSuccess = IniReadS(L"Strings", L"LiveTilePackagedHelperReportedSuccess", L"[i] Packaged Live Tile helper reported success.");
    staged.liveTilePackagedBrokerReportedSuccess = IniReadS(L"Strings", L"LiveTilePackagedBrokerReportedSuccess", L"[i] Packaged WinRT Live Tile broker reported success.");
    staged.liveTilePackagedHelperNoSuccess = IniReadS(L"Strings", L"LiveTilePackagedHelperNoSuccess", L"Packaged Live Tile helper did not report success after activation: %s (package=%s, pid=%lu).");
    staged.liveTileClearHelperNoSuccess = IniReadS(L"Strings", L"LiveTileClearHelperNoSuccess", L"Packaged Live Tile clear helper did not report success after activation: %s (package=%s, pid=%lu).");
    staged.liveTileClearHelperExitFailed = IniReadS(L"Strings", L"LiveTileClearHelperExitFailed", L"Packaged Live Tile clear helper reported success but did not exit safely: %s (package=%s, pid=%lu, wait=%lu, error=%lu).");
    staged.liveTileUpdateRequiresIdentityDetails = IniReadS(L"Strings", L"LiveTileUpdateRequiresIdentityDetails", L"Live Tile update requires package identity (GetCurrentPackageFullName failed, error=%lu).");
    staged.liveTileXmlEmpty = IniReadS(L"Strings", L"LiveTileXmlEmpty", L"Live Tile XML is empty.");
    staged.liveTileUpdateFailedHresult = IniReadS(L"Strings", L"LiveTileUpdateFailedHresult", L"Live Tile update failed, hresult=0x%s");
    staged.liveTileUpdateFailedException = IniReadS(L"Strings", L"LiveTileUpdateFailedException", L"Live Tile update failed: %s");
    staged.liveTileClearRequiresIdentityDetails = IniReadS(L"Strings", L"LiveTileClearRequiresIdentityDetails", L"Live Tile clear requires package identity (GetCurrentPackageFullName failed, error=%lu).");
    staged.liveTileClearFailedHresult = IniReadS(L"Strings", L"LiveTileClearFailedHresult", L"Live Tile clear failed, hresult=0x%s");
    staged.liveTileClearFailedException = IniReadS(L"Strings", L"LiveTileClearFailedException", L"Live Tile clear failed: %s");
    staged.liveTileClearRequestWriteFailed = IniReadS(L"Strings", L"LiveTileClearRequestWriteFailed", L"Failed to write the packaged Live Tile clear request: %s (error=%lu).");
    staged.liveTileErrorMessageSuffix = IniReadS(L"Strings", L"LiveTileErrorMessageSuffix", L", message=%s");
    staged.liveTileNoPendingXmlOrAssets = IniReadS(L"Strings", L"LiveTileNoPendingXmlOrAssets", L"No pending Live Tile XML and no usable stable live-tile assets were found.");
    staged.powerShellPackageLookupFailed = IniReadS(L"Strings", L"PowerShellPackageLookupFailed", L"PowerShell package lookup failed");
    staged.powerShellPackageLookupNoPackage = IniReadS(L"Strings", L"PowerShellPackageLookupNoPackage", L"PowerShell package lookup returned no package for identity name %s.");
    staged.powerShellPackageLookupIncomplete = IniReadS(L"Strings", L"PowerShellPackageLookupIncomplete", L"PowerShell package lookup returned incomplete package identity: %s");
    staged.powerShellPackageLookupFound = IniReadS(L"Strings", L"PowerShellPackageLookupFound", L"[i] PowerShell package lookup found Live Tile helper package: %s");
    staged.liveTilePowerShellFailureDetailsSuffix = IniReadS(L"Strings", L"LiveTilePowerShellFailureDetailsSuffix", L": %s");
    staged.liveTilePowerShellOutputDetailsSuffix = IniReadS(L"Strings", L"LiveTilePowerShellOutputDetailsSuffix", L"; output=%s");
    staged.liveTilePackageLookupFallbackFailure = IniReadS(L"Strings", L"LiveTilePackageLookupFallbackFailure", L"%s PowerShell fallback: %s");
    staged.liveTileWinRtPackageLookupNoPackage = IniReadS(L"Strings", L"LiveTileWinRtPackageLookupNoPackage", L"WinRT package lookup returned no package for identity name %s.");
    staged.liveTileWinRtPackageLookupFailedHresult = IniReadS(L"Strings", L"LiveTileWinRtPackageLookupFailedHresult", L"WinRT package lookup failed, hresult=0x%s");
    staged.liveTileWinRtPackageLookupFailedException = IniReadS(L"Strings", L"LiveTileWinRtPackageLookupFailedException", L"WinRT package lookup failed: %s");
    staged.liveTilePackageLookupFound = IniReadS(L"Strings", L"LiveTilePackageLookupFound", L"[i] %s package lookup found Live Tile helper package: %s");
    staged.liveTileExistingPackageRefresh = IniReadS(L"Strings", L"LiveTileExistingPackageRefresh", L"[i] Win8/8.1 broker app mode is enabled; refreshing Appx registration once this process so the registered executable/manifest is current: %s");
    staged.liveTilePackageLookupNotFound = IniReadS(L"Strings", L"LiveTilePackageLookupNotFound", L"[i] Registered package for Live Tile helper was not found: %s");
    staged.liveTilePrepareManifestForHelperFailed = IniReadS(L"Strings", L"LiveTilePrepareManifestForHelperFailed", L"Failed to prepare AppxManifest.xml for Live Tile helper registration: %s (error=%lu).");
    staged.liveTileRegisteringManifestBroker = IniReadS(L"Strings", L"LiveTileRegisteringManifestBroker", L"[i] Registering AppxManifest once so the packaged WinRT Live Tile broker can be activated.");
    staged.liveTileRegisteringManifestHelper = IniReadS(L"Strings", L"LiveTileRegisteringManifestHelper", L"[i] Registering AppxManifest once so the packaged Live Tile helper can be activated.");
    staged.liveTileRegistrationBlockedRemoving = IniReadS(L"Strings", L"LiveTileRegistrationBlockedRemoving", L"[i] Re-registration was blocked for existing development package %s; removing it and retrying once.");
    staged.liveTileHelperRegistrationFailed = IniReadS(L"Strings", L"LiveTileHelperRegistrationFailed", L"Live Tile helper package registration failed: %s");
    staged.liveTileContinueExistingPackage = IniReadS(L"Strings", L"LiveTileContinueExistingPackage", L"[!] %s Continuing with the already registered package: %s");
    staged.liveTileHelperRegistrationVerifying = IniReadS(L"Strings", L"LiveTileHelperRegistrationVerifying", L"[i] Live Tile helper package registration completed; verifying package identity.");
    staged.liveTileHelperPackageReady = IniReadS(L"Strings", L"LiveTileHelperPackageReady", L"[i] Registered package ready for Live Tile helper: %s");
    staged.liveTileHelperPackageMissingAfterRegister = IniReadS(L"Strings", L"LiveTileHelperPackageMissingAfterRegister", L"Live Tile helper package registration completed, but the package still could not be found: %s");
    staged.win8LiveTileBackgroundTaskMissingDll = IniReadS(L"Strings", L"Win8LiveTileBackgroundTaskMissingDll", L"[!] Experimental Win8/8.1 background task helper enabled, but DLL is missing: %s");
    staged.liveTilePrepareManifestForBackgroundTaskFailed = IniReadS(L"Strings", L"LiveTilePrepareManifestForBackgroundTaskFailed", L"Failed to prepare AppxManifest.xml for background task registration: %s (error=%lu).");
    staged.liveTileRegisteringBackgroundTaskManifest = IniReadS(L"Strings", L"LiveTileRegisteringBackgroundTaskManifest", L"[i] Registering AppxManifest for experimental Win8/8.1 background task helper.");
    staged.liveTileBackgroundTaskRegistrationFailed = IniReadS(L"Strings", L"LiveTileBackgroundTaskRegistrationFailed", L"Background task helper package registration failed");
    staged.liveTileBackgroundTaskRegistrationVerifying = IniReadS(L"Strings", L"LiveTileBackgroundTaskRegistrationVerifying", L"[i] Background task helper package registration completed; verifying package identity.");
    staged.liveTileBackgroundTaskPackageMissingAfterRegister = IniReadS(L"Strings", L"LiveTileBackgroundTaskPackageMissingAfterRegister", L"Background task helper package registration completed, but the package could not be found: %s");
    staged.liveTileBackgroundAccessRequestReturned = IniReadS(L"Strings", L"LiveTileBackgroundAccessRequestReturned", L"[i] BackgroundExecutionManager::RequestAccessAsync returned %s (%d).");
    staged.liveTileBackgroundTaskRemovingPrevious = IniReadS(L"Strings", L"LiveTileBackgroundTaskRemovingPrevious", L"[i] Removing previous background task registration: %s");
    staged.liveTileBackgroundTaskRegistered = IniReadS(L"Strings", L"LiveTileBackgroundTaskRegistered", L"[i] Registered experimental Live Tile background task: %s -> %s");
    staged.liveTileBackgroundTaskRequestReturned = IniReadS(L"Strings", L"LiveTileBackgroundTaskRequestReturned", L"[i] ApplicationTrigger.RequestAsync returned %s (%d).");
    staged.liveTileBackgroundTaskRequestFailed = IniReadS(L"Strings", L"LiveTileBackgroundTaskRequestFailed", L"ApplicationTrigger.RequestAsync returned %s.");
    staged.liveTileBackgroundTaskReportedSuccess = IniReadS(L"Strings", L"LiveTileBackgroundTaskReportedSuccess", L"[i] Packaged Live Tile background task reported success.");
    staged.liveTileBackgroundTaskNoSuccess = IniReadS(L"Strings", L"LiveTileBackgroundTaskNoSuccess", L"ApplicationTrigger returned %s, but the background task did not report Live Tile success.");
    staged.liveTileBackgroundTaskFailedHresult = IniReadS(L"Strings", L"LiveTileBackgroundTaskFailedHresult", L"Experimental Live Tile background task path failed, hresult=0x%s");
    staged.liveTileBackgroundTaskFailedException = IniReadS(L"Strings", L"LiveTileBackgroundTaskFailedException", L"Experimental Live Tile background task path failed: %s");
    staged.liveTileBackgroundTaskSkippedUnpackaged = IniReadS(L"Strings", L"LiveTileBackgroundTaskSkippedUnpackaged", L"ApplicationTrigger background task path skipped: current process has no package identity.");
    staged.liveTileBackgroundTaskUnavailable = IniReadS(L"Strings", L"LiveTileBackgroundTaskUnavailable", L"[!] Experimental Win8/8.1 background task Live Tile helper unavailable; falling back: %s");
    staged.liveTileOopRoInitializeFailed = IniReadS(L"Strings", L"LiveTileOopRoInitializeFailed", L"RoInitialize failed before activating Live Tile OOP server, hresult=0x%s");
    staged.liveTileOopActivateFailed = IniReadS(L"Strings", L"LiveTileOopActivateFailed", L"RoActivateInstance(%s) failed, hresult=0x%s");
    staged.liveTileOopActivated = IniReadS(L"Strings", L"LiveTileOopActivated", L"[i] Packaged Live Tile OOP server activated: %s (package=%s)");
    staged.liveTileOopReportedSuccess = IniReadS(L"Strings", L"LiveTileOopReportedSuccess", L"[i] Packaged Live Tile OOP server reported success.");
    staged.liveTileOopNoSuccess = IniReadS(L"Strings", L"LiveTileOopNoSuccess", L"RoActivateInstance(%s) returned success, but the helper did not report Live Tile success.");
    staged.liveTileOopActivationFailedFallback = IniReadS(L"Strings", L"LiveTileOopActivationFailedFallback", L"[!] Packaged Live Tile OOP server activation failed; falling back to packaged broker/helper activation: %s");
    staged.liveTileActivationCoInitializeFailed = IniReadS(L"Strings", L"LiveTileActivationCoInitializeFailed", L"CoInitializeEx failed, hresult=0x%s");
    staged.liveTileActivationManagerCreateFailed = IniReadS(L"Strings", L"LiveTileActivationManagerCreateFailed", L"CoCreateInstance(IApplicationActivationManager) failed, hresult=0x%s");
    staged.liveTileActivateApplicationFailed = IniReadS(L"Strings", L"LiveTileActivateApplicationFailed", L"ActivateApplication(%s) failed, hresult=0x%s");
    staged.liveTileRegisteredPackageActivated = IniReadS(L"Strings", L"LiveTileRegisteredPackageActivated", L"[i] Activated registered package application: %s (package=%s, pid=%lu)");
    staged.liveTilePendingXmlMirrored = IniReadS(L"Strings", L"LiveTilePendingXmlMirrored", L"[i] Mirrored pending Live Tile XML to package LocalState: %s");
    staged.liveTilePendingXmlMirrorFailed = IniReadS(L"Strings", L"LiveTilePendingXmlMirrorFailed", L"[!] Failed to mirror pending Live Tile XML to package LocalState: %s (error=%lu)");
    staged.liveTileActivateReturnedSuccessWithHelperSuccess = IniReadS(L"Strings", L"LiveTileActivateReturnedSuccessWithHelperSuccess", L"[i] ActivateApplication(%s) returned hresult=0x%s, but the packaged helper reported Live Tile success; treating as success.");
    staged.liveTilePendingXmlWriteFailed = IniReadS(L"Strings", L"LiveTilePendingXmlWriteFailed", L"Failed to write pending Live Tile XML: %s (error=%lu).");
    staged.liveTilePendingXmlWritten = IniReadS(L"Strings", L"LiveTilePendingXmlWritten", L"[i] Pending Live Tile XML written for packaged Live Tile helper: %s");
    staged.liveTileHelperModeBroker = IniReadS(L"Strings", L"LiveTileHelperModeBroker", L"[i] Win8/8.1 Live Tile helper mode: packaged WinRT broker app.");
    staged.liveTileHelperModeLegacy = IniReadS(L"Strings", L"LiveTileHelperModeLegacy", L"[i] Win8/8.1 Live Tile helper mode: legacy activation stub.");
    staged.liveTilePackagedBrokerActivated = IniReadS(L"Strings", L"LiveTilePackagedBrokerActivated", L"[i] Packaged WinRT Live Tile broker activated: %s (package=%s, pid=%lu)");
    staged.liveTilePackagedHelperActivated = IniReadS(L"Strings", L"LiveTilePackagedHelperActivated", L"[i] Packaged Live Tile activation helper activated: %s (package=%s, pid=%lu)");
    staged.liveTileActivationFailureSummary = IniReadS(L"Strings", L"LiveTileActivationFailureSummary", L"background task activation failed: %s; OOP server activation failed: %s; packaged broker/helper activation failed: %s");
    staged.appxActivationRequestReceived = IniReadS(L"Strings", L"AppxActivationRequestReceived", L"[i] AppX activation request received: %s");
    staged.generationUnhandledException = IniReadS(L"Strings", L"GenerationUnhandledException", L"[!] Generation worker caught an unhandled exception: %s");
    staged.generationThreadStartFailed = IniReadS(L"Strings", L"GenerationThreadStartFailed", L"[!] Failed to start generation worker thread: %s");
    staged.generatedAssetPrecacheFailed = IniReadS(L"Strings", L"GeneratedAssetPrecacheFailed", L"[w] Generated asset pre-cache failed: %s");
    staged.liveTileDeferredUntilPackagedRelaunch = IniReadS(L"Strings", L"LiveTileDeferredUntilPackagedRelaunch", L"[i] Live Tile update deferred until the packaged relaunch starts with package identity.");
    staged.liveTileRequestThroughActivationStub = IniReadS(L"Strings", L"LiveTileRequestThroughActivationStub", L"[i] Current process is unpackaged; requesting Live Tile update through the Win8/8.1 packaged activation stub.");
    staged.pollBaselineUpdatedAfterFailedGeneration = IniReadS(L"Strings", L"PollBaselineUpdatedAfterFailedGeneration", L"[i] Poll baseline updated after failed generation attempt to avoid retrying the same wallpaper change endlessly.");
    staged.pollThreadUnhandledException = IniReadS(L"Strings", L"PollThreadUnhandledException", L"[!] Wallpaper poll thread stopped after an unhandled exception: %s");
    staged.pollThreadStartFailed = IniReadS(L"Strings", L"PollThreadStartFailed", L"[!] Failed to start wallpaper poll thread: %s");
    staged.unknownException = IniReadS(L"Strings", L"UnknownException", L"unknown exception");
    staged.skippingRegistrationDueToAssetFailure = IniReadS(L"Strings", L"SkippingRegistrationDueToAssetFailure", L"[!] Skipping Appx registration because asset generation failed.");
    staged.skippingLiveTileUpdateDueToAssetFailure = IniReadS(L"Strings", L"SkippingLiveTileUpdateDueToAssetFailure", L"[!] Skipping Live Tile update because asset generation failed.");
    staged.createAssetsDirectoryOperation = IniReadS(L"Strings", L"CreateAssetsDirectoryOperation", L"Create Assets directory");
    staged.missingManifestAssets = IniReadS(L"Strings", L"MissingManifestAssets", L"[!] Registration failed and manifest assets are missing or invalid: %s");
    staged.notificationMissingManifestAssets = IniReadS(L"Strings", L"NotificationMissingManifestAssets", L"Registration failed; one or more manifest assets are missing or invalid.");
    staged.registrationBlockedUnresolved = IniReadS(L"Strings", L"RegistrationBlockedUnresolved", L"[!] Registration skipped because a previous registration is unresolved: %s");
    staged.registrationUnresolvedMarked = IniReadS(L"Strings", L"RegistrationUnresolvedMarked", L"[!] Registration marked unresolved: %s");
    staged.registrationUnresolvedCleared = IniReadS(L"Strings", L"RegistrationUnresolvedCleared", L"[i] Previous unresolved registration finished: %s");
    staged.registrationUnresolvedExpired = IniReadS(L"Strings", L"RegistrationUnresolvedExpired", L"[!] Previous unresolved registration block expired; allowing registration again: %s");

    staged.changeConfirmed = IniReadS(L"Strings", L"ChangeConfirmed", L"Change confirmed; regeneration allowed after debounce.");
    staged.wallpaperAndFitChangeDetected = IniReadS(L"Strings", L"WallpaperAndFitChangeDetected", L"Wallpaper and fit mode change detected.");
    staged.wallpaperChangeDetected = IniReadS(L"Strings", L"WallpaperChangeDetected", L"Wallpaper change detected.");
    staged.wallpaperDetectionEmptyDuringPoll = IniReadS(L"Strings", L"WallpaperDetectionEmptyDuringPoll", L"[!] Wallpaper change ignored: wallpaper detection returned empty.");
    staged.wallpaperDetectionEmptyUsingLast = IniReadS(L"Strings", L"WallpaperDetectionEmptyUsingLast", L"[!] Wallpaper detection returned empty during a fit/DPI-only change; using the last valid wallpaper path: %s");
    staged.wallpaperDetectionMethodFailed = IniReadS(L"Strings", L"WallpaperDetectionMethodFailed", L"[!] Wallpaper detection method %s did not return a wallpaper path.");
    staged.wallpaperDetectionMethodReturnedInvalid = IniReadS(L"Strings", L"WallpaperDetectionMethodReturnedInvalid", L"[!] Wallpaper detection method %s returned an unusable path: %s");
    staged.wallpaperDetectionFallbackSelected = IniReadS(L"Strings", L"WallpaperDetectionFallbackSelected", L"[i] Wallpaper detection fallback selected %s: %s");
    staged.wallpaperDetectionFallbackDisabled = IniReadS(L"Strings", L"WallpaperDetectionFallbackDisabled", L"[!] Wallpaper detection fallback disabled; using %s result as-is.");
    staged.fitModeChangeDetected = IniReadS(L"Strings", L"FitModeChangeDetected", L"Fit mode change detected.");
    staged.dpiScaleChangeDetected = IniReadS(L"Strings", L"DpiScaleChangeDetected", L"DPI scale change detected.");
    staged.enabledText = IniReadS(L"Strings", L"EnabledText", L"enabled");
    staged.disabledText = IniReadS(L"Strings", L"DisabledText", L"disabled");
    staged.onText = IniReadS(L"Strings", L"OnText", L"on");
    staged.offText = IniReadS(L"Strings", L"OffText", L"off");

    staged.trayTip = IniReadS(L"Strings", L"TrayTip", L"DesktopStub");
    staged.versionLabel = IniReadS(L"Strings", L"VersionLabel", L"Version: %s");
    staged.exeLabel = IniReadS(L"Strings", L"ExeLabel", L"[i] EXE: %s");
    staged.iniLabel = IniReadS(L"Strings", L"IniLabel", L"[i] INI: %s");
    staged.logFileLabel = IniReadS(L"Strings", L"LogFileLabel", L"[i] Log file: %s");
    staged.timingLog = IniReadS(L"Strings", L"TimingLog", L"[i] Timing: %s = %d ms");
    staged.timingPreLogInitialization = IniReadS(L"Strings", L"TimingPreLogInitialization", L"pre-log initialization");
    staged.timingIniDefaultStringLoading = IniReadS(L"Strings", L"TimingIniDefaultStringLoading", L"INI/default/string loading");
    staged.timingGdiStartup = IniReadS(L"Strings", L"TimingGdiStartup", L"GDI+ startup");
    staged.timingAssetGeneration = IniReadS(L"Strings", L"TimingAssetGeneration", L"asset generation");
    staged.timingAppRegistration = IniReadS(L"Strings", L"TimingAppRegistration", L"app registration");
    staged.timingLiveTileUpdate = IniReadS(L"Strings", L"TimingLiveTileUpdate", L"Live Tile update");
    staged.timingGenerationTotal = IniReadS(L"Strings", L"TimingGenerationTotal", L"generation total");
    staged.powerShellRegistrationSummary = IniReadS(L"Strings", L"PowerShellRegistrationSummary", L"[i] PowerShell registration: %s");
    staged.usePowerShellSummary = IniReadS(L"Strings", L"UsePowerShellSummary", L"[i] UsePowerShell = %d (%s)");
    staged.liveTileUpdateSummary = IniReadS(L"Strings", L"LiveTileUpdateSummary", L"[i] Live Tile update mode: %s");
    staged.liveTileTemplateStyleSummary = IniReadS(L"Strings", L"LiveTileTemplateStyleSummary", L"[i] Windows 10 Live Tile template style: %s");
    staged.liveTileBrandingSummary = IniReadS(L"Strings", L"LiveTileBrandingSummary", L"[i] Windows 10 Live Tile branding: %s");
    staged.contentSourceSummary = IniReadS(L"Strings", L"ContentSourceSummary", L"[i] Content source saved as %s; the monitor will apply it.");
    staged.rssFeedSettingChanged = IniReadS(L"Strings", L"RssFeedSettingChanged", L"[i] RSS setting changed: %s = %s");
    staged.manifestTargetSummary = IniReadS(L"Strings", L"ManifestTargetSummary", L"[i] AppxManifest target: %s");
    staged.wallpaperDetectionFallbackSummary = IniReadS(L"Strings", L"WallpaperDetectionFallbackSummary", L"[i] Wallpaper detection fallback on invalid path: %s");
    staged.liveWallpaperCaptureSummary = IniReadS(L"Strings", L"LiveWallpaperCaptureSummary", L"[i] Live wallpaper capture: %s (delay=%d ms, refresh=%s)");
    staged.liveWallpaperCaptureDelayState = IniReadS(L"Strings", L"LiveWallpaperCaptureDelayState", L"[i] LiveWallpaperCaptureDelayMs = %d");
    staged.liveWallpaperCaptureRefreshState = IniReadS(L"Strings", L"LiveWallpaperCaptureRefreshState", L"[i] LiveWallpaperCaptureRefreshMs = %d");
    staged.liveWallpaperCaptureStartupRefreshState = IniReadS(L"Strings", L"LiveWallpaperCaptureStartupRefreshState", L"[i] LiveWallpaperCaptureStartupRefreshMs = %d");
    staged.liveWallpaperCaptureStartupRefreshDurationState = IniReadS(L"Strings", L"LiveWallpaperCaptureStartupRefreshDurationState", L"[i] LiveWallpaperCaptureStartupRefreshDurationMs = %d");
    staged.liveWallpaperCaptureScreenFallbackState = IniReadS(L"Strings", L"LiveWallpaperCaptureScreenFallbackState", L"[i] LiveWallpaperCaptureScreenFallback = %d");
    staged.liveWallpaperCaptureStartupRefreshSummary = IniReadS(L"Strings", L"LiveWallpaperCaptureStartupRefreshSummary", L"[i] Live wallpaper startup recapture: every %s for %s");
    staged.liveWallpaperCaptureStartupRefreshOffSummary = IniReadS(L"Strings", L"LiveWallpaperCaptureStartupRefreshOffSummary", L"[i] Live wallpaper startup recapture: off");
    staged.liveWallpaperCaptureNoWindow = IniReadS(L"Strings", L"LiveWallpaperCaptureNoWindow", L"[!] Live wallpaper capture could not find a source window for %s.");
    staged.liveWallpaperCaptureSnapshotPathFailed = IniReadS(L"Strings", L"LiveWallpaperCaptureSnapshotPathFailed", L"[!] Live wallpaper capture could not create a snapshot path for %s.");
    staged.liveWallpaperCaptureSnapshotFailed = IniReadS(L"Strings", L"LiveWallpaperCaptureSnapshotFailed", L"[!] Live wallpaper snapshot capture failed for %s.");
    staged.liveWallpaperCaptureSnapshotRejectedBlank = IniReadS(L"Strings", L"LiveWallpaperCaptureSnapshotRejectedBlank", L"[!] Live wallpaper snapshot rejected because the captured frame was blank or black for %s.");
    staged.liveWallpaperCaptureSnapshotRejectedTooSmall = IniReadS(L"Strings", L"LiveWallpaperCaptureSnapshotRejectedTooSmall", L"[!] Live wallpaper snapshot rejected because the candidate window was too small for %s: %d x %d (minimum %d x %d).");
    staged.liveWallpaperCaptureSnapshotCaptured = IniReadS(L"Strings", L"LiveWallpaperCaptureSnapshotCaptured", L"[i] Live wallpaper snapshot captured from %s: %s");
    staged.trayIconSummary = IniReadS(L"Strings", L"TrayIconSummary", L"[i] Tray icon: %s");
    staged.runAtStartupSummary = IniReadS(L"Strings", L"RunAtStartupSummary", L"[i] Run at startup: %s");
    staged.consoleSummary = IniReadS(L"Strings", L"ConsoleSummary", L"[i] Console %s.");
    staged.loggingSummary = IniReadS(L"Strings", L"LoggingSummary", L"[i] Logging %s.");
    staged.trimWorkingSetOnIdleSummary = IniReadS(L"Strings", L"TrimWorkingSetOnIdleSummary", L"[i] Idle working-set trimming: %s");
    staged.idleTrimIntervalMsSummary = IniReadS(L"Strings", L"IdleTrimIntervalMsSummary", L"[i] Idle trim interval: %s");
    staged.compactCrtHeapOnIdleSummary = IniReadS(L"Strings", L"CompactCrtHeapOnIdleSummary", L"[i] Idle CRT heap compaction: %s");
    staged.keepGdiPlusLoadedSummary = IniReadS(L"Strings", L"KeepGdiPlusLoadedSummary", L"[i] Keep GDI+ loaded after image work: %s");
    staged.generateOnStartupSummary = IniReadS(L"Strings", L"GenerateOnStartupSummary", L"[i] Generate on Startup: %s");
    staged.generateOnStartupOnlyWhenChangedSummary = IniReadS(L"Strings", L"GenerateOnStartupOnlyWhenChangedSummary", L"[i] Startup generation only when changed: %s");
    staged.hideDisabledEntriesSummary = IniReadS(L"Strings", L"HideDisabledEntriesSummary", L"[i] Hide disabled entries: %s");
    staged.generateDesktopIconForDisabledEntriesSummary = IniReadS(L"Strings", L"GenerateDesktopIconForDisabledEntriesSummary", L"[i] Generate Desktop Icon for disabled entries: %s");
    staged.deleteDisabledAssetsSummary = IniReadS(L"Strings", L"DeleteDisabledAssetsSummary", L"[i] Auto-delete disabled asset files: %s");
    staged.generateScaleAutoSummary = IniReadS(L"Strings", L"GenerateScaleAutoSummary", L"[i] Generate current DPI scale automatically: %s");
    staged.generateScaleSummary = IniReadS(L"Strings", L"GenerateScaleSummary", L"[i] Generate %d%% scale assets: %s");
    staged.showMenuAsDropdownSummary = IniReadS(L"Strings", L"ShowMenuAsDropdownSummary", L"[i] Show menu as dropdown: %s");
    staged.notificationsSummary = IniReadS(L"Strings", L"NotificationsSummary", L"[i] Tray notifications: %s (generation start=%s, generation success=%s, generation failure=%s, busy warning=%s, already running=%s, protection failure=%s)");
    staged.powerShellEnabledMode = IniReadS(L"Strings", L"PowerShellEnabledMode", L"PowerShell enabled");
    staged.comPreferredMode = IniReadS(L"Strings", L"ComPreferredMode", L"COM preferred with PowerShell fallback");
    staged.consoleAllocated = IniReadS(L"Strings", L"ConsoleAllocated", L"[i] Console allocated.");
    staged.startupGenerationEnabled = IniReadS(L"Strings", L"StartupGenerationEnabled", L"[i] Startup generation enabled.");
    staged.startupGenerationRestoringClearedLiveTile = IniReadS(L"Strings", L"StartupGenerationRestoringClearedLiveTile", L"[i] Startup generation restoring Live Tile because it was cleared on shutdown.");
    staged.startupGenerationSkippedUnchanged = IniReadS(L"Strings", L"StartupGenerationSkippedUnchanged", L"[i] Startup generation skipped: wallpaper/config unchanged.");
    staged.startupGenerationSkippedNoWallpaper = IniReadS(L"Strings", L"StartupGenerationSkippedNoWallpaper", L"[!] Startup generation skipped: no wallpaper detected.");
    staged.startupGenerationReason = IniReadS(L"Strings", L"StartupGenerationReason", L"startup generation");
    staged.startupLiveTileRestoreReason = IniReadS(L"Strings", L"StartupLiveTileRestoreReason", L"startup Live Tile restore");
    staged.commandLineGenerationRequestReason = IniReadS(L"Strings", L"CommandLineGenerationRequestReason", L"command-line generation request");
    staged.commandLineOnceReason = IniReadS(L"Strings", L"CommandLineOnceReason", L"command-line --once");
    staged.commandLineWallpaperReason = IniReadS(L"Strings", L"CommandLineWallpaperReason", L"command-line wallpaper");
    staged.commandLineForceGenerateReason = IniReadS(L"Strings", L"CommandLineForceGenerateReason", L"command-line --generate");
    staged.manifestRegenerateReason = IniReadS(L"Strings", L"ManifestRegenerateReason", L"manifest regeneration");
    staged.commandLineWallpaperPathInvalid = IniReadS(L"Strings", L"CommandLineWallpaperPathInvalid", L"Wallpaper path does not exist or is not a file: %s");
    staged.commandLineTitle = IniReadS(L"Strings", L"CommandLineTitle", L"DesktopStub");
    staged.commandLineErrorTitle = IniReadS(L"Strings", L"CommandLineErrorTitle", L"DesktopStub command line");
    staged.commandLineSignalExistingFailed = IniReadS(L"Strings", L"CommandLineSignalExistingFailed", L"Failed to signal the running DesktopStub instance.");
    staged.commandLineManifestSectionIgnored = IniReadS(L"Strings", L"CommandLineManifestSectionIgnored", L"Manifest INI section is no longer supported: %s. Use Settings.Manifest* keys or edit AppxManifest.xml directly.");
    staged.commandLineIniPathLog = IniReadS(L"Strings", L"CommandLineIniPathLog", L"[i] Command-line INI path: %s");
    staged.commandLineModeGenerateOnce = IniReadS(L"Strings", L"CommandLineModeGenerateOnce", L"[i] Command-line mode: generate once, then exit.");
    staged.commandLineModeExit = IniReadS(L"Strings", L"CommandLineModeExit", L"[i] Command-line mode: exit running instance.");
    staged.commandLineModeForceGenerate = IniReadS(L"Strings", L"CommandLineModeForceGenerate", L"[i] Command-line mode: force startup generation.");
    staged.commandLineModeRegenerateManifest = IniReadS(L"Strings", L"CommandLineModeRegenerateManifest", L"[i] Command-line mode: regenerate AppxManifest.xml once.");
    staged.commandLineModeNoMonitor = IniReadS(L"Strings", L"CommandLineModeNoMonitor", L"[i] Command-line mode: monitoring disabled.");
    staged.commandLineWallpaperLog = IniReadS(L"Strings", L"CommandLineWallpaperLog", L"[i] Command-line wallpaper: %s");
    staged.commandLineAppxServerIgnored = IniReadS(L"Strings", L"CommandLineAppxServerIgnored", L"[i] AppX activation server argument ignored: %s");
    staged.commandLineAppxArgumentIgnored = IniReadS(L"Strings", L"CommandLineAppxArgumentIgnored", L"[i] AppX activation argument ignored.");
    staged.commandLineLaunchAppxStub = IniReadS(L"Strings", L"CommandLineLaunchAppxStub", L"[i] Command-line launch source: AppX activation stub.");
    staged.commandLineLaunchModeSwitch = IniReadS(L"Strings", L"CommandLineLaunchModeSwitch", L"[i] Command-line launch source: Live Tile runtime mismatch relaunch.");
    staged.commandLineParentWaitPid = IniReadS(L"Strings", L"CommandLineParentWaitPid", L"[i] Command-line parent wait pid: %lu");
    staged.commandLineSettingLog = IniReadS(L"Strings", L"CommandLineSettingLog", L"[i] Command-line setting: [%s] %s = %s");
    staged.manualGenerationRequested = IniReadS(L"Strings", L"ManualGenerationRequested", L"[i] Manual generation requested from the tray menu.");
    staged.generationRequestBusy = IniReadS(L"Strings", L"GenerationRequestBusy", L"[!] Generation request ignored: another operation is already running.");
    staged.emptyWallpaper = IniReadS(L"Strings", L"EmptyWallpaper", L"[!] Empty wallpaper.");
    staged.futureLogEntriesNewPath = IniReadS(L"Strings", L"FutureLogEntriesNewPath", L"[i] Future log entries will be written to the new path.");
    staged.futureLogEntriesRenamedPath = IniReadS(L"Strings", L"FutureLogEntriesRenamedPath", L"[i] Future log entries will be written to the renamed path.");
    staged.futureLogEntriesDefaultPath = IniReadS(L"Strings", L"FutureLogEntriesDefaultPath", L"[i] Future log entries will be written to the default path.");
    staged.listenWallpaperState = IniReadS(L"Strings", L"ListenWallpaperState", L"[i] ListenWallpaper = %d");
    staged.listenFitState = IniReadS(L"Strings", L"ListenFitState", L"[i] ListenFit = %d");
    staged.disableFittingState = IniReadS(L"Strings", L"DisableFittingState", L"[i] DisableFitting = %d");
    staged.assetToggleState = IniReadS(L"Strings", L"AssetToggleState", L"[i] Asset %s %s.");
    staged.comRegistrationStatusFailed = IniReadS(L"Strings", L"ComRegistrationStatusFailed", L"[!] COM registration failed (status=%d)");
    staged.comRegistrationAsyncError = IniReadS(L"Strings", L"ComRegistrationAsyncError", L"[!] COM registration async error: 0x%08X");
    staged.comRegistrationDeploymentError = IniReadS(L"Strings", L"ComRegistrationDeploymentError", L"[!] COM deployment error: 0x%08X");
    staged.comRegistrationDeploymentMessage = IniReadS(L"Strings", L"ComRegistrationDeploymentMessage", L"COM deployment message: %s");
    staged.gdiPlusStartupFailedTitle = IniReadS(L"Strings", L"GdiPlusStartupFailedTitle", L"GDI+");
    staged.gdiPlusStartupFailedMessage = IniReadS(L"Strings", L"GdiPlusStartupFailedMessage", L"GDI+ startup failed");
    staged.gdiPlusOperationFailed = IniReadS(L"Strings", L"GdiPlusOperationFailed", L"[!] GDI+ %s failed (status=%d).");
    staged.win32FailureFmt = IniReadS(L"Strings", L"Win32FailureFmt", L"[!] %s failed (error %lu: %s)");
    staged.logPathChanged = IniReadS(L"Strings", L"LogPathChanged", L"[i] Log path changed to: %s");
    staged.logPathRenamed = IniReadS(L"Strings", L"LogPathRenamed", L"[i] Log path renamed to: %s");
    staged.logPathReset = IniReadS(L"Strings", L"LogPathReset", L"[i] Log path reset to default: %s");
    staged.logWriteFailed = IniReadS(L"Strings", L"LogWriteFailed", L"[!] Log file write failed (error %lu: %s): %s");
    staged.iniWriteFailed = IniReadS(L"Strings", L"IniWriteFailed", L"[!] Failed to write INI value [%s] %s (error %lu: %s).");
    staged.listenFitAutoDisabled = IniReadS(L"Strings", L"ListenFitAutoDisabled", L"[i] ListenFit auto-disabled due to DisableFitting.");
    staged.singleInstanceScopeSummary = IniReadS(L"Strings", L"SingleInstanceScopeSummary", L"[i] Single-instance scope: %s");
    staged.singleInstanceMutexFailure = IniReadS(L"Strings", L"SingleInstanceMutexFailure", L"[!] Single-instance mutex creation failed (error %lu: %s); action=%s.");

    staged.fitFill = IniReadS(L"Strings", L"FitFill", L"Fill");
    staged.fitFit = IniReadS(L"Strings", L"FitFit", L"Fit");
    staged.fitStretch = IniReadS(L"Strings", L"FitStretch", L"Stretch");
    staged.fitCenter = IniReadS(L"Strings", L"FitCenter", L"Center");
    staged.fitTile = IniReadS(L"Strings", L"FitTile", L"Tile");
    staged.fitSpan = IniReadS(L"Strings", L"FitSpan", L"Span");

    staged.notifyOnStartState = IniReadS(L"Strings", L"NotifyOnStartState", L"[i] NotifyOnStart = %d");
    staged.notifyOnSuccessState = IniReadS(L"Strings", L"NotifyOnSuccessState", L"[i] NotifyOnSuccess = %d");
    staged.notifyOnFailureState = IniReadS(L"Strings", L"NotifyOnFailureState", L"[i] NotifyOnFailure = %d");
    staged.notifyOnBusyState = IniReadS(L"Strings", L"NotifyOnBusyState", L"[i] NotifyOnBusy = %d");
    staged.notifyOnAlreadyRunningState = IniReadS(L"Strings", L"NotifyOnAlreadyRunningState", L"[i] NotifyOnAlreadyRunning = %d");
    staged.notifyOnSingleInstanceFailureState = IniReadS(L"Strings", L"NotifyOnSingleInstanceFailureState", L"[i] NotifyOnSingleInstanceFailure = %d");
    staged.unspecifiedReason = IniReadS(L"Strings", L"UnspecifiedReason", L"an unspecified reason");
    staged.changeDetected = IniReadS(L"Strings", L"ChangeDetected", L"change detected");
    staged.advancedTitle = IniReadS(L"Strings", L"AdvancedTitle", L"Advanced:");
    staged.advancedTimingTitle = IniReadS(L"Strings", L"AdvancedTimingTitle", L"Timing && detection");
    staged.advancedShutdownTitle = IniReadS(L"Strings", L"AdvancedShutdownTitle", L"Shutdown && tray");
    staged.advancedRegistrationTitle = IniReadS(L"Strings", L"AdvancedRegistrationTitle", L"Registration");
    staged.advancedLoggingTitle = IniReadS(L"Strings", L"AdvancedLoggingTitle", L"Logging internals");
    staged.advancedPowerShellTitle = IniReadS(L"Strings", L"AdvancedPowerShellTitle", L"PowerShell");
    staged.advancedPngSaveTitle = IniReadS(L"Strings", L"AdvancedPngSaveTitle", L"PNG saving");
    staged.advancedSingleInstanceTitle = IniReadS(L"Strings", L"AdvancedSingleInstanceTitle", L"Single instance");
    staged.pollIntervalLabel = IniReadS(L"Strings", L"PollIntervalLabel", L"Poll interval: %d ms");
    staged.confirmMsLabel = IniReadS(L"Strings", L"ConfirmMsLabel", L"Confirm: %d ms");
    staged.debounceMinMsLabel = IniReadS(L"Strings", L"DebounceMinMsLabel", L"Debounce min: %d ms");
    staged.pollInitialDebounceBypassMsLabel = IniReadS(L"Strings", L"PollInitialDebounceBypassMsLabel", L"Initial debounce bypass: %d ms");
    staged.iniCacheRefreshMsLabel = IniReadS(L"Strings", L"IniCacheRefreshMsLabel", L"INI cache refresh: %d ms");
    staged.iniWriteLockWaitMsLabel = IniReadS(L"Strings", L"IniWriteLockWaitMsLabel", L"INI write lock wait: %d ms");
    staged.wallpaperDetectionLogRepeatMsLabel = IniReadS(L"Strings", L"WallpaperDetectionLogRepeatMsLabel", L"Wallpaper detection log repeat: %d ms");
    staged.notificationTimeoutMsLabel = IniReadS(L"Strings", L"NotificationTimeoutMsLabel", L"Notification timeout: %d ms");
    staged.shutdownInitialNoticeMsLabel = IniReadS(L"Strings", L"ShutdownInitialNoticeMsLabel", L"Shutdown first notice: %d ms");
    staged.shutdownRepeatNoticeMsLabel = IniReadS(L"Strings", L"ShutdownRepeatNoticeMsLabel", L"Shutdown repeat notice: %d ms");
    staged.singleInstanceSignalRetriesLabel = IniReadS(L"Strings", L"SingleInstanceSignalRetriesLabel", L"Single-instance signal retries: %d");
    staged.singleInstanceSignalDelayMsLabel = IniReadS(L"Strings", L"SingleInstanceSignalDelayMsLabel", L"Single-instance signal delay: %d ms");
    staged.comRegistrationTimeoutMsLabel = IniReadS(L"Strings", L"ComRegistrationTimeoutMsLabel", L"COM registration timeout: %s");
    staged.comRegistrationCancelWaitMsLabel = IniReadS(L"Strings", L"ComRegistrationCancelWaitMsLabel", L"COM cancel wait: %d ms");
    staged.comRegistrationHelperLabel = IniReadS(L"Strings", L"ComRegistrationHelperLabel", L"COM isolation helper: %s");
    staged.trayIconHiddenDelayMsLabel = IniReadS(L"Strings", L"TrayIconHiddenDelayMsLabel", L"Tray hide warning delay: %d ms");
    staged.logBufferLinesLabel = IniReadS(L"Strings", L"LogBufferLinesLabel", L"Log buffer lines: %d");
    staged.logAppendLockWaitMsLabel = IniReadS(L"Strings", L"LogAppendLockWaitMsLabel", L"Log append lock wait: %d ms");
    staged.powerShellExeLabel = IniReadS(L"Strings", L"PowerShellExeLabel", L"PowerShell executable: %s");
    staged.powerShellPollMsLabel = IniReadS(L"Strings", L"PowerShellPollMsLabel", L"PowerShell poll: %d ms");
    staged.powerShellTimeoutMsLabel = IniReadS(L"Strings", L"PowerShellTimeoutMsLabel", L"PowerShell timeout: %s");
    staged.powerShellTerminateWaitMsLabel = IniReadS(L"Strings", L"PowerShellTerminateWaitMsLabel", L"PowerShell terminate wait: %d ms");
    staged.powerShellOutputMessageBoxCharsLabel = IniReadS(L"Strings", L"PowerShellOutputMessageBoxCharsLabel", L"PowerShell output dialog limit: %d chars");
    staged.registrationUnresolvedBlockMsLabel = IniReadS(L"Strings", L"RegistrationUnresolvedBlockMsLabel", L"Unresolved registration block: %d ms");
    staged.savePngReplaceRetriesLabel = IniReadS(L"Strings", L"SavePngReplaceRetriesLabel", L"PNG replace retries: %d");
    staged.savePngReplaceRetryDelayMsLabel = IniReadS(L"Strings", L"SavePngReplaceRetryDelayMsLabel", L"PNG replace retry delay: %d ms");
    staged.timeoutInfiniteText = IniReadS(L"Strings", L"TimeoutInfiniteText", L"infinite");
    staged.manifestTitle = IniReadS(L"Strings", L"ManifestTitle", L"Manifest:");
    staged.manifestDetailsTitle = IniReadS(L"Strings", L"ManifestDetailsTitle", L"Manifest details");
    staged.manifestIdentityNameLabel = IniReadS(L"Strings", L"ManifestIdentityNameLabel", L"Manifest identity: %s");
    staged.manifestPublisherLabel = IniReadS(L"Strings", L"ManifestPublisherLabel", L"Manifest publisher: %s");
    staged.manifestPackageVersionLabel = IniReadS(L"Strings", L"ManifestPackageVersionLabel", L"Manifest version: %s");
    staged.manifestDisplayNameLabel = IniReadS(L"Strings", L"ManifestDisplayNameLabel", L"Manifest display name: %s");
    staged.manifestPublisherDisplayNameLabel = IniReadS(L"Strings", L"ManifestPublisherDisplayNameLabel", L"Manifest publisher display: %s");
    staged.manifestDescriptionLabel = IniReadS(L"Strings", L"ManifestDescriptionLabel", L"Manifest description: %s");
    staged.manifestExecutableLabel = IniReadS(L"Strings", L"ManifestExecutableLabel", L"Manifest executable: %s");
    staged.manifestApplicationIdLabel = IniReadS(L"Strings", L"ManifestApplicationIdLabel", L"Manifest app id: %s");
    staged.manifestTargetLabel = IniReadS(L"Strings", L"ManifestTargetLabel", L"Manifest target: %s");
    staged.manifestTargetDeviceFamilyNameLabel = IniReadS(L"Strings", L"ManifestTargetDeviceFamilyNameLabel", L"Manifest target family: %s");
    staged.manifestMinVersionLabel = IniReadS(L"Strings", L"ManifestMinVersionLabel", L"Manifest min version: %s");
    staged.manifestMaxVersionTestedLabel = IniReadS(L"Strings", L"ManifestMaxVersionTestedLabel", L"Manifest max tested: %s");
    staged.manifestResourceLanguageLabel = IniReadS(L"Strings", L"ManifestResourceLanguageLabel", L"Manifest resource language: %s");
    staged.manifestPropertiesLogoLabel = IniReadS(L"Strings", L"ManifestPropertiesLogoLabel", L"Manifest properties logo: %s");
    staged.manifestSquare150x150LogoLabel = IniReadS(L"Strings", L"ManifestSquare150x150LogoLabel", L"Manifest square 150 logo: %s");
    staged.manifestSquare44x44LogoLabel = IniReadS(L"Strings", L"ManifestSquare44x44LogoLabel", L"Manifest square 44 logo: %s");
    staged.manifestSquare30x30LogoLabel = IniReadS(L"Strings", L"ManifestSquare30x30LogoLabel", L"Manifest square 30 logo: %s");
    staged.manifestSquare71x71LogoLabel = IniReadS(L"Strings", L"ManifestSquare71x71LogoLabel", L"Manifest square 71 logo: %s");
    staged.manifestWide310x150LogoLabel = IniReadS(L"Strings", L"ManifestWide310x150LogoLabel", L"Manifest wide 310 logo: %s");
    staged.manifestSquare310x310LogoLabel = IniReadS(L"Strings", L"ManifestSquare310x310LogoLabel", L"Manifest square 310 logo: %s");
    staged.manifestBackgroundColorLabel = IniReadS(L"Strings", L"ManifestBackgroundColorLabel", L"Manifest background color: %s");
    staged.manifestShowNameOnTilesLabel = IniReadS(L"Strings", L"ManifestShowNameOnTilesLabel", L"Manifest show names on: %s");
    staged.manifestEntryPointLabel = IniReadS(L"Strings", L"ManifestEntryPointLabel", L"Manifest entry point: %s");
    staged.manifestRestrictedCapabilityLabel = IniReadS(L"Strings", L"ManifestRestrictedCapabilityLabel", L"Manifest restricted capability: %s");
    staged.manifestSplashScreenImageLabel = IniReadS(L"Strings", L"ManifestSplashScreenImageLabel", L"Manifest splash screen image: %s");
    staged.manifestSourceLabel = IniReadS(L"Strings", L"ManifestSourceLabel", L"Manifest source: %s");
    staged.manifestSourceExisting = IniReadS(L"Strings", L"ManifestSourceExisting", L"existing AppxManifest.xml");
    staged.manifestSourceGenerated = IniReadS(L"Strings", L"ManifestSourceGenerated", L"generated from configured defaults if missing");
    staged.manifestRegenerateNow = IniReadS(L"Strings", L"ManifestRegenerateNow", L"Regenerate AppxManifest.xml from config");
    staged.manifestSettingChanged = IniReadS(L"Strings", L"ManifestSettingChanged", L"[i] Manifest setting changed: Settings.%s = %s");
    staged.manifestSettingInputTitle = IniReadS(L"Strings", L"ManifestSettingInputTitle", L"Edit manifest setting");
    staged.manifestSettingInputPrompt = IniReadS(L"Strings", L"ManifestSettingInputPrompt", L"Edit Settings.%s. Leave empty to use the computed default.");
    staged.manifestExistingDefaultsChanged = IniReadS(L"Strings", L"ManifestExistingDefaultsChanged", L"[i] Existing AppxManifest.xml no longer matches the current EXE name or manifest defaults. Regenerating manifest.");
    staged.manifestLiveTileBrokerExecutableLabel = IniReadS(L"Strings", L"ManifestLiveTileBrokerExecutableLabel", L"Manifest broker executable: %s");
    staged.manifestLiveTileBrokerEntryPointLabel = IniReadS(L"Strings", L"ManifestLiveTileBrokerEntryPointLabel", L"Manifest broker entry point: %s");
    staged.manifestLiveTileOopServerNameLabel = IniReadS(L"Strings", L"ManifestLiveTileOopServerNameLabel", L"Manifest OOP server name: %s");
    staged.manifestLiveTileOopRuntimeClassIdLabel = IniReadS(L"Strings", L"ManifestLiveTileOopRuntimeClassIdLabel", L"Manifest OOP runtime class: %s");
    staged.manifestLiveTileBackgroundTaskDllLabel = IniReadS(L"Strings", L"ManifestLiveTileBackgroundTaskDllLabel", L"Manifest background task DLL: %s");
    staged.manifestLiveTileBackgroundTaskClassIdLabel = IniReadS(L"Strings", L"ManifestLiveTileBackgroundTaskClassIdLabel", L"Manifest background task class: %s");
    staged.manifestLiveTileBackgroundTaskNameLabel = IniReadS(L"Strings", L"ManifestLiveTileBackgroundTaskNameLabel", L"Manifest background task name: %s");
    staged.wallpaperDetectionMethodLabel = IniReadS(L"Strings", L"WallpaperDetectionMethodLabel", L"Wallpaper detection method: %s");
    staged.singleInstanceFailureActionLabel = IniReadS(L"Strings", L"SingleInstanceFailureActionLabel", L"Single-instance failure action: %s");
    staged.singleInstanceActionIgnore = IniReadS(L"Strings", L"SingleInstanceActionIgnore", L"Ignore");
    staged.singleInstanceActionWarn = IniReadS(L"Strings", L"SingleInstanceActionWarn", L"Warn");
    staged.singleInstanceActionExit = IniReadS(L"Strings", L"SingleInstanceActionExit", L"Exit");
    staged.singleInstanceActionCrash = IniReadS(L"Strings", L"SingleInstanceActionCrash", L"Crash");
    staged.alreadyRunningActionLabel = IniReadS(L"Strings", L"AlreadyRunningActionLabel", L"Second-launch action: %s");
    staged.alreadyRunningActionShowTray = IniReadS(L"Strings", L"AlreadyRunningActionShowTray", L"Show tray");
    staged.alreadyRunningActionGenerate = IniReadS(L"Strings", L"AlreadyRunningActionGenerate", L"Generate now");
    staged.alreadyRunningActionShowConsole = IniReadS(L"Strings", L"AlreadyRunningActionShowConsole", L"Show console");
    staged.alreadyRunningActionIgnore = IniReadS(L"Strings", L"AlreadyRunningActionIgnore", L"Do nothing");
    staged.unknownError = IniReadS(L"Strings", L"UnknownError", L"Unknown error");

    staged.logFileFilter = IniReadS(L"Strings", L"LogFileFilter", L"Log files (*.log)|*.log|All files (*.*)|*.*||");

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

