// -----------------------------------------------------------------------------
// Globals
// -----------------------------------------------------------------------------
static std::atomic<bool> g_running(true), g_console(false), g_logging(true), g_tray(true);
static std::atomic<bool> g_listenWallpaper(true);
static std::atomic<bool> g_listenFit(true);
static std::atomic<bool> g_disableFitting(false);
static std::atomic<bool> g_wallpaperDetectionFallbackOnInvalid(true);
static std::atomic<bool> g_generateOnStartup(true);
static std::atomic<bool> g_generateOnStartupOnlyWhenChanged(true);
static std::atomic<int> g_liveTileUpdateMode(static_cast<int>(LiveTileUpdateMode::Auto));
static std::atomic<int> g_contentSource(static_cast<int>(ContentSource::Wallpaper));
static std::atomic<int> g_liveTileTemplateStyle(static_cast<int>(LiveTileTemplateStyle::Adaptive));
static std::atomic<int> g_liveTileBranding(static_cast<int>(LiveTileBranding::Auto));
static std::atomic<bool> g_liveTileRelaunchOnSwitch(true);
static std::atomic<bool> g_clearLiveTileOnShutdown(true);
static std::atomic<int> g_relaunchAfterExit(0);
static std::atomic<bool> g_desktopHostSetupPending(false);
static std::atomic<unsigned long long> g_desktopHostSetupRequestId(0);
static bool g_desktopHostSetupPreviousPending=false,g_desktopHostSetupRecovered=false;
static thread_local bool g_desktopHostSetupQueueAdmission=false;
static constexpr UINT WM_APP_DESKTOP_HOST_SETUP_COMPLETE=WM_APP+129;
static constexpr UINT WM_APP_REQUEST_DESKTOP_HOST_SETUP=WM_APP+128;
static std::atomic<int> g_manifestCompatibilityTarget(static_cast<int>(ManifestCompatibilityTarget::Windows10));
static std::atomic<bool> g_hideDisabled(false);
static std::atomic<bool> g_showMenuAsDropdown(true);
static std::atomic<bool> g_notificationsEnabled(true);
static std::atomic<bool> g_notifyOnStart(false);
static std::atomic<bool> g_notifyOnSuccess(false);
static std::atomic<bool> g_notifyOnFailure(true);
static std::atomic<bool> g_notifyOnBusy(false);
static std::atomic<bool> g_notifyOnAlreadyRunning(false);
static std::atomic<bool> g_notifyOnSingleInstanceFailure(true);
static std::atomic<bool> g_generateDesktopIconForDisabledEntries(true);
static std::atomic<bool> g_deleteDisabledAssets(false);
static std::atomic<bool> g_generateScaleAuto(true);
static std::atomic<bool> g_generateScale100(true);
static std::atomic<bool> g_generateScale125(true);
static std::atomic<bool> g_generateScale150(true);
static std::atomic<bool> g_generateScale200(false);
static std::atomic<bool> g_generateScale400(false);
static std::atomic<int> g_notificationTimeoutMs(4000);
static std::atomic<int> g_shutdownInitialNoticeMs(1000);
static std::atomic<int> g_shutdownRepeatNoticeMs(5000);
static std::atomic<int> g_trayIconHiddenDelayMs(750);
static std::atomic<int> g_logBufferLines(128);
static std::atomic<bool> g_trimWorkingSetOnIdle(true);
static std::atomic<bool> g_compactCrtHeapOnIdle(true);
static std::atomic<int> g_idleTrimIntervalMs(60000);
static std::atomic<bool> g_keepGdiPlusLoaded(false);
static std::atomic<int> g_pollInitialDebounceBypassMs(5000);
static std::atomic<int> g_wallpaperDetectionLogRepeatMs(60000);
static std::atomic<int> g_powerShellOutputMessageBoxChars(6000);
static std::mutex g_consoleApplyMutex;
static std::atomic<bool> g_consoleAttached(false);
static std::mutex g_startupWarningMutex;
static std::vector<std::wstring> g_startupWarnings;
static std::mutex g_registrationUnresolvedMutex;
static bool g_registrationUnresolved = false;
static HANDLE g_registrationUnresolvedProcess = nullptr;
static DWORD g_registrationUnresolvedPid = 0;
static steady_clock::time_point g_registrationUnresolvedSince{};
static std::wstring g_registrationUnresolvedReason;
static std::mutex g_generationMutex;
static std::mutex g_generationQueueMutex;
static std::condition_variable g_generationQueueCv;
static std::thread g_generationWorker;
static std::atomic<bool> g_generationActive(false);
static aip::ResidentShutdownState g_shutdownState;
static std::mutex g_generationStateMutex;
static std::wstring g_generationActiveReason;
static bool g_generationWorkerStarted = false;
static bool g_generationWorkerStop = false;
static bool g_generationQueued = false;
static std::wstring g_generationQueuedWallpaper;
static std::wstring g_generationQueuedReason;
static std::mutex g_pollWakeMutex;
static std::condition_variable g_pollWakeCv;
static std::atomic<unsigned long> g_pollWakeGeneration(0);
static constexpr UINT WM_APP_SHUTDOWN_READY = WM_APP + 1;
static constexpr UINT WM_APP_REQUEST_SHUTDOWN = WM_APP + 2;
static constexpr UINT_PTR SHUTDOWN_NOTICE_TIMER_ID = 1;
static constexpr UINT_PTR APPX_ACTIVATION_REQUEST_TIMER_ID = 2;
static constexpr UINT_PTR TRAY_ICON_HIDE_TIMER_ID = 3;
static std::atomic<HWND> g_shutdownWindow(nullptr);
static std::atomic<bool> g_consoleControlShutdownPending(false);

static void QueueStartupWarning(const std::wstring& warning)
{
    std::lock_guard<std::mutex> lk(g_startupWarningMutex);
    g_startupWarnings.push_back(warning);
}

static const IniDefault g_defaults[] = {
    {L"Profile",L"IdentityMode",L"Auto"},
    {L"Profile",L"StaticPackageName",L""},
    {L"Profile",L"StaticPublisher",L""},
    {L"Settings",L"AlreadyRunningProfilePrompt",L"1"},
    {L"Properties",L"HighlightMode",L"Accent"},
    {L"Properties",L"HighlightColor",L"#0078D4"},
    {L"Properties",L"HighlightSource",L"Auto"},
    {L"Properties",L"HighlightContrast",L"Readable"},
    {L"Properties",L"CaptionMode",L"Properties"},
    {L"Settings",L"LiveTileDisabledWarning",L"Startup"},
    {L"Settings",L"LiveTileDisabledCheckSeconds",L"300"},
    {L"Settings",L"TileIconFont",L"Auto"},
    {L"Settings",L"LiveTilePayloadLimit",L"Disabled"},
    {L"SMTC",L"SessionMode",L"Current"},
    {L"SMTC",L"SessionAppId",L""},
    {L"SMTC",L"SessionInstance",L"0"},
    {L"Settings",L"PrimaryRegistration",L"Separate"},
    // Settings
    {L"Settings", L"PollIntervalMs", L"2000"},
    {L"Settings", L"ConfirmMs", L"800"},
    {L"Settings", L"DebounceMinMs", L"1200"},
    {L"Settings", L"PollInitialDebounceBypassMs", L"5000"},
    {L"Settings", L"IniCacheRefreshMs", L"250"},
    {L"Settings", L"Logging", L"1"},
    {L"Settings", L"LogPath", L""},
    {L"Settings", L"LogBufferLines", L"128"},
    {L"Settings", L"LogAppendLockWaitMs", L"1000"},
    {L"Settings", L"IniWriteLockWaitMs", L"5000"},
    {L"Settings", L"TrimWorkingSetOnIdle", L"1"},
    {L"Settings", L"CompactCrtHeapOnIdle", L"1"},
    {L"Settings", L"KeepGdiPlusLoaded", L"0"},
    {L"Settings", L"IdleTrimIntervalMs", L"60000"},
    {L"Settings", L"TrayIcon", L"1"},
    {L"Settings", L"TrayIconHiddenDelayMs", L"750"},
    {L"Settings", L"ShowConsole", L"0"},
    {L"Settings", L"RunAtStartup", L"0"},
    {L"Settings", L"RunAtStartupPackaged", L"0"},
    {L"Settings", L"GenerateOnStartup", L"1"},
    {L"Settings", L"GenerateOnStartupOnlyWhenChanged", L"1"},
    {L"Settings", L"ContentSource", L"Wallpaper"},
    {L"Content", L"Enabled", L"0"},
    {L"Content", L"Count", L"1"},
    {L"Content", L"CycleEnabled", L"0"},
    {L"Content", L"CycleSeconds", L"10"},
    {L"Content", L"CycleDriver", L"DesktopStub"},
    {L"Content", L"RefreshSeconds", L"2"},
    {L"Content", L"TextMode", L"Auto"},
    {L"TileText", L"TextPreset", L"Default"},
    {L"PrayerTimes", L"City", L""},
    {L"PrayerTimes", L"Country", L""},
    {L"PrayerTimes", L"State", L""},
    {L"PrayerTimes", L"TimeZone", L""},
    {L"PrayerTimes", L"Method", L"Auto"},
    {L"PrayerTimes", L"School", L"0"},
    {L"PrayerTimes", L"LatitudeAdjustmentMethod", L"3"},
    {L"PrayerTimes", L"FajrAdjustmentMinutes", L"0"},
    {L"PrayerTimes", L"DhuhrAdjustmentMinutes", L"0"},
    {L"PrayerTimes", L"AsrAdjustmentMinutes", L"0"},
    {L"PrayerTimes", L"MaghribAdjustmentMinutes", L"0"},
    {L"PrayerTimes", L"IshaAdjustmentMinutes", L"0"},
    {L"PrayerTimes", L"RefreshSeconds", L"43200"},
    {L"PrayerTimes", L"TimeoutSeconds", L"10"},
    {L"PrayerTimes", L"MaximumBytes", L"262144"},
    {L"PrayerTimes", L"ShowSunrise", L"1"},
    {L"PrayerTimes", L"TwentyFourHour", L"0"},
    {L"PrayerTimes", L"ShowTimetable", L"1"},
    {L"PrayerTimes", L"TimetableGapLines", L"1"},
    {L"PrayerTimes", L"NextIncludesSunrise", L"0"},
    {L"SMTC", L"Indicator", L"Status"},
    {L"SMTC", L"ShowRepeatShuffle", L"0"},
    {L"Content.1", L"Enabled", L"1"},
    {L"Content.1", L"Name", L"Wallpaper"},
    {L"Content.1", L"Background", L"Wallpaper"},
    {L"Content.1", L"ImagePath", L""},
    {L"Content.1", L"TextSources", L""},
    {L"Content.1", L"Text", L""},
    {L"Content.1", L"SecondaryText", L""},
    {L"Content.1", L"BadgeText", L""},
    {L"Content.1", L"RssItem", L"1"},
    {L"Content.1", L"NotesResource", L"Resin"},
    {L"Notes", L"RefreshSeconds", L"300"},
    {L"Notes", L"HttpTimeoutSeconds", L"15"},
    {L"Notes", L"MaximumBytes", L"1048576"},
    {L"Notes.Resin", L"UID", L""},
    {L"Notes.Resin", L"LToken", L""},
    {L"Notes.Resin", L"LTUid", L""},
    {L"Notes.Stamina", L"UID", L""},
    {L"Notes.Stamina", L"LToken", L""},
    {L"Notes.Stamina", L"LTUid", L""},
    {L"Notes.Charge", L"UID", L""},
    {L"Notes.Charge", L"LToken", L""},
    {L"Notes.Charge", L"LTUid", L""},
    {L"Discord", L"ProfilePath", L""},
    {L"Discord", L"SendPresence", L"0"},
    {L"Discord", L"ClientId", L""},
    {L"Discord", L"Name", aip::discord::DefaultActivityName},
    {L"Discord", L"Details", aip::discord::DefaultDetailsTemplate},
    {L"Discord", L"State", aip::discord::DefaultStateTemplate},
    {L"Discord", L"RefreshSeconds", L"5"},
    {L"Discord", L"OperationTimeoutMs", L"5000"},
    {L"Discord", L"ClearOnStop", L"1"},
    {L"Discord", L"VoiceIdleEnabled", L"0"},
    {L"Discord", L"VoiceIdleGuildId", L""},
    {L"Discord", L"VoiceIdleChannelId", L""},
    {L"Discord", L"VoiceIdleSelfMute", L"1"},
    {L"Discord", L"VoiceIdleSelfDeaf", L"1"},
    {L"CapsBlink", L"HardwareEnabled", L"0"},
    {L"CapsBlink", L"KeyboardTargetPath", L"Auto"},
    {L"CapsBlink", L"BlinkIntervalMs", L"500"},
    {L"AsusBlink", L"HardwareEnabled", L"0"},
    {L"AsusBlink", L"ReadDiskActivity", L"0"},
    {L"AsusBlink", L"Paused", L"0"},
    {L"AsusBlink", L"ProfilePath", L""},
    {L"AsusBlink", L"MicState", L"off"},
    {L"AsusBlink", L"MicInterval", L"0"},
    {L"AsusBlink", L"MicDuration", L"once"},
    {L"AsusBlink", L"KeyboardState", L"off"},
    {L"AsusBlink", L"KeyboardInterval", L"0"},
    {L"AsusBlink", L"KeyboardDuration", L"once"},
    {L"AsusBlink", L"ErrorRetry", L"3"},
    {L"AsusBlink", L"ErrorAction", L"continue"},
    {L"Settings", L"ListenWallpaper", L"1"},
    {L"Settings", L"WallpaperDetectionMethod", L"TranscodedImageCache"},
    {L"Settings", L"WallpaperDetectionFallbackOnInvalid", L"1"},
    {L"Settings", L"WallpaperDetectionLogRepeatMs", L"60000"},
    {L"Settings", L"WallpaperDecodeLowMemory", L"1"},
    {L"Settings", L"WallpaperDecodeMaxLongEdge", L"0"},
    {L"Settings", L"LiveWallpaperCapture", L"0"},
    {L"Settings", L"LiveWallpaperCaptureDelayMs", L"2500"},
    {L"Settings", L"LiveWallpaperCaptureRefreshMs", L"10000"},
    {L"Settings", L"LiveWallpaperCaptureScreenFallback", L"0"},
    {L"Settings", L"LiveWallpaperCaptureStartupRefreshMs", L"1000"},
    {L"Settings", L"LiveWallpaperCaptureStartupRefreshDurationMs", L"0"},
    {L"Settings", L"GeneratedAssetCache", L"1"},
    {L"Settings", L"GeneratedAssetCacheMaxEntries", L"32"},
    {L"Settings", L"GeneratedAssetPrecache", L"0"},
    {L"Settings", L"GeneratedAssetPrecacheMaxFiles", L"16"},
    {L"Settings", L"ListenFit", L"1"},
    {L"Settings", L"DisableFitting", L"0"},
    {L"Settings", L"UsePowerShell", L"0"},
    {L"Settings", L"ProtectCredentialsWithDpapi", L"0"},
    {L"Settings", L"ExperimentalLiveTileUpdate", L"Auto"},
    {L"Settings", L"LiveTileTemplateStyle", L"Adaptive"},
    {L"Settings", L"LiveTileBranding", L"Auto"},
    {L"Settings", L"LiveTileRelaunchOnSwitch", L"1"},
    {L"Settings", L"ClearLiveTileOnShutdown", L"1"},
    {L"Settings", L"AppxManifestTarget", L"Windows10"},
    {L"Settings", L"ManifestIdentityName", L""},
    {L"Settings", L"ManifestPublisher", L"CN={ProductRuntimeBaseName}"},
    {L"Settings", L"ManifestPackageVersion", L""},
    {L"Settings", L"ManifestDisplayName", L"Desktop"},
    {L"Settings", L"ManifestPublisherDisplayName", L""},
    {L"Settings", L"ManifestDescription", L"Desktop"},
    {L"Settings", L"ManifestExecutable", L""},
    {L"Settings", L"ManifestApplicationId", L"App"},
    {L"Settings", L"ManifestTargetDeviceFamilyName", L"Windows.Desktop"},
    {L"Settings", L"ManifestMinVersion", L"10.0.15063.0"},
    {L"Settings", L"ManifestMaxVersionTested", L"10.0.15063.0"},
    {L"Settings", L"ManifestResourceLanguage", L"en-us"},
    {L"Settings", L"ManifestPropertiesLogo", L"Assets\\StoreLogo.png"},
    {L"Settings", L"ManifestSquare150x150Logo", L"Assets\\MediumTile.png"},
    {L"Settings", L"ManifestSquare44x44Logo", L"Assets\\Square44x44Logo.png"},
    {L"Settings", L"ManifestSquare30x30Logo", L"Assets\\Square30x30Logo.png"},
    {L"Settings", L"ManifestSquare71x71Logo", L"Assets\\SmallTile.png"},
    {L"Settings", L"ManifestWide310x150Logo", L"Assets\\WideTile.png"},
    {L"Settings", L"ManifestSquare310x310Logo", L"Assets\\LargeTile.png"},
    {L"Settings", L"ManifestBackgroundColor", L"transparent"},
    {L"Settings", L"ManifestShowNameOnTiles", L"square150x150Logo,wide310x150Logo,square310x310Logo"},
    {L"Settings", L"ManifestEntryPoint", L"Windows.FullTrustApplication"},
    {L"Settings", L"ManifestRestrictedCapability", L"runFullTrust"},
    {L"Settings", L"ManifestDisableFileSystemWriteVirtualization", L"0"},
    {L"Settings", L"ManifestSplashScreenImage", L"Assets\\SplashScreen.png"},
    {L"Settings", L"ManifestLiveTileBrokerExecutable", L"{ProductRuntimeBaseName}LiveTileBroker.exe"},
    {L"Settings", L"ManifestLiveTileBrokerEntryPoint", L"{ProductManifestToken}.LiveTileBroker.App"},
    {L"Settings", L"ManifestLiveTileOopServerName", L"{ProductManifestToken}LiveTileServer"},
    {L"Settings", L"ManifestLiveTileOopRuntimeClassId", L"{ProductManifestToken}.LiveTileUpdateServer"},
    {L"Settings", L"ManifestLiveTileBackgroundTaskDll", L"{ProductRuntimeBaseName}LiveTileTask.dll"},
    {L"Settings", L"ManifestLiveTileBackgroundTaskClassId", L"{ProductManifestToken}.LiveTileBackgroundTask"},
    {L"Settings", L"ManifestLiveTileBackgroundTaskName", L"{ProductManifestToken}LiveTileUpdate"},
    {L"Settings", L"Win8LiveTileOopHelper", L"0"},
    {L"Settings", L"Win8LiveTileBackgroundTask", L"0"},
    {L"Settings", L"Win8LiveTileBrokerApp", L"1"},
    {L"Settings", L"HideDisabledEntries", L"0"},
    {L"Settings", L"GenerateDesktopIconForDisabledEntries", L"1"},
    {L"Settings", L"DeleteDisabledAssets", L"0"},
    {L"Settings", L"GenerateScaleAuto", L"1"},
    {L"Settings", L"GenerateScale100", L"1"},
    {L"Settings", L"GenerateScale125", L"1"},
    {L"Settings", L"GenerateScale150", L"1"},
    {L"Settings", L"GenerateScale200", L"0"},
    {L"Settings", L"GenerateScale400", L"0"},
    {L"Settings", L"ShowMenuAsDropdown", L"1"},
    {L"Settings", L"NotificationsEnabled", L"1"},
    {L"Settings", L"NotificationApi", L"Auto"},
    {L"Settings", L"NotifyOnOperations", L"1"},
    {L"Settings", L"NotificationConfirmations", L"1"},
    {L"Settings", L"NotifyOnPinProgress", L"1"},
    {L"Settings", L"NotificationProgressIntervalMs", L"750"},
    {L"Settings", L"NotifySourceErrors", L"1"},
    {L"Settings", L"NotifyGalleryChanges", L"1"},
    {L"Settings", L"AutoUnpinRemovedGalleryTiles", L"1"},
    {L"Settings", L"ConfirmUnpinRemovedGalleryTiles", L"0"},
    {L"Settings", L"NotifyOnStart", L"0"},
    {L"Settings", L"NotifyOnSuccess", L"0"},
    {L"Settings", L"NotifyOnFailure", L"1"},
    {L"Settings", L"NotifyOnBusy", L"0"},
    {L"Settings", L"NotifyOnAlreadyRunning", L"0"},
    {L"Settings", L"NotifyOnSingleInstanceFailure", L"1"},
    {L"Settings", L"NotificationTimeoutMs", L"4000"},
    {L"Settings", L"ShutdownInitialNoticeMs", L"1000"},
    {L"Settings", L"ShutdownRepeatNoticeMs", L"5000"},
    {L"Settings", L"SingleInstanceSignalRetries", L"50"},
    {L"Settings", L"SingleInstanceSignalDelayMs", L"100"},
    {L"Settings", L"SingleInstanceFailureAction", L"Warn"},
    {L"Settings", L"AlreadyRunningAction", L"ShowTray"},
    {L"Settings", L"ComRegistrationTimeoutMs", L"120000"},
    {L"Settings", L"ComRegistrationCancelWaitMs", L"5000"},
    {L"Settings", L"ComRegistrationUseHelper", L"0"},
    {L"Settings", L"PowerShellExe", L""},
    {L"Settings", L"PowerShellPollMs", L"50"},
    {L"Settings", L"PowerShellTimeoutMs", L"120000"},
    {L"Settings", L"PowerShellTerminateWaitMs", L"5000"},
    {L"Settings", L"PowerShellOutputMessageBoxChars", L"6000"},
    {L"Settings", L"RegistrationUnresolvedBlockMs", L"300000"},
    {L"Settings", L"SavePngReplaceRetries", L"3"},
    {L"Settings", L"SavePngReplaceRetryDelayMs", L"75"},


    // Assets (IMPORTANT: correct defaults)
    {L"Assets", L"StoreLogo", L"0"},
    {L"Assets", L"MediumTile", L"1"},
    {L"Assets", L"Square44x44Logo", L"0"},
    {L"Assets", L"Square30x30Logo", L"0"},
    {L"Assets", L"SmallTile", L"0"},
    {L"Assets", L"WideTile", L"1"},
    {L"Assets", L"LargeTile", L"1"},
    {L"Assets", L"SplashScreen", L"0"},

    // Tile text overlay
    {L"TileText", L"Enabled", L"0"},
    {L"TileText", L"Text", L""},
    {L"TileText", L"SecondaryText", L""},
    {L"TileText", L"BadgeText", L""},
    {L"TileText", L"ApplyToMediumTile", L"1"},
    {L"TileText", L"ApplyToWideTile", L"1"},
    {L"TileText", L"ApplyToLargeTile", L"1"},

    // RSS/Atom content source
    {L"RssFeed", L"FeedUrl", L""},
    {L"RssFeed", L"UserAgent", L"Mozilla/5.0 (Windows NT; DesktopStub RSS Live Tile)"},
    {L"RssFeed", L"UpdateIntervalSeconds", L"900"},
    {L"RssFeed", L"MaxItems", L"5"},
    {L"RssFeed", L"HttpTimeoutSeconds", L"20"},
    {L"RssFeed", L"MaxFeedBytes", L"2097152"},

};

static const IniDefault g_powerShellErrorMessageDefaults[] = {
    {POWERSHELL_ERROR_MESSAGES_SECTION, L"0x80073CFF", L"PowerShell error: Enable sideloading first!"},
    {POWERSHELL_ERROR_MESSAGES_SECTION, L"0x80073CF9", L"PowerShell error: AppX install failed. If output also shows 0x80070002, a file referenced by AppxManifest.xml is missing or the manifest/assets path cannot be found."},
    {POWERSHELL_ERROR_MESSAGES_SECTION, L"0x80073D02", L"PowerShell error: AppX registration failed because the package is currently in use. Close the running DesktopStub package and retry."},
    {POWERSHELL_ERROR_MESSAGES_SECTION, L"0x80073D06", L"PowerShell error: AppX registration failed (0x80073D06) because a higher version of this package is already installed (e.g. after downgrading DesktopStub). Uninstall the newer package and register again."},
    {POWERSHELL_ERROR_MESSAGES_SECTION, L"0x80070002", L"PowerShell error: file not found during AppX registration. Check that AppxManifest.xml and every referenced asset file exist."},
};

static constexpr const wchar_t* COMMAND_LINE_HELP_SECTION = L"CommandLineHelp";
static constexpr const wchar_t* COMMAND_LINE_HELP_TEMPLATE_KEY = L"Template";
#define DESKTOPSTUB_PRESET_HELP_LINES \
    L"  --preset <Wallpaper|WallpaperRSS|WallpaperSMTC>  Apply a built-in layout; keep previous saved entries.\\r\\n" \
    L"  --cycle-driver <DesktopStub|Auto|Windows>        Choose app timer or Windows queue rotation.\\r\\n"

static const IniDefault g_commandLineHelpDefaults[] = {
    {COMMAND_LINE_HELP_SECTION, COMMAND_LINE_HELP_TEMPLATE_KEY,
        L"{exe} [options] [wallpaper-path]\\r\\n"
        L"\\r\\n"
        L"Options:\\r\\n"
        L"  --help, -h, /?                      Show this help.\\r\\n"
        L"  --version, -v                       Show build and package version.\\r\\n"
        L"  --ini <path>                        Use an alternate INI file.\\r\\n"
        L"  --set Section.Key=Value             Set and save any INI value.\\r\\n"
        DESKTOPSTUB_PRESET_HELP_LINES
        L"  --exit, --quit                      Ask the running instance to exit.\\r\\n"
        L"  --once                              Generate once, then exit.\\r\\n"
        L"  --render-only                       Write local tile assets from --wallpaper or Image/None content; no registration, publishing or providers.\\r\\n"
        L"                                      With --regenerate-manifest and no image: write the local manifest only.\\r\\n"
        L"  --configure-only                    Validate/write INI only; no resident signaling or Startup changes.\\r\\n"
        L"  --regenerate-manifest               Rewrite AppxManifest.xml once from Settings.Manifest* values.\\r\\n"
        L"  --generate, --generate-now           Force startup generation and keep running.\\r\\n"
        L"  --wallpaper <path>                  Generate from a specific image path.\\r\\n"
        L"  --content-source <wallpaper|rss>    Select a legacy preset; disable layered content but keep its entries.\\r\\n"
        L"  --rss-feed-url <http(s)://...>      Set and save the RSS/Atom feed URL.\\r\\n"
        L"  --rss-user-agent <text>             Set and save the RSS HTTP user agent.\\r\\n"
        L"  --rss-update-interval <seconds>     Set RSS refresh interval, 60-86400.\\r\\n"
        L"  --rss-max-items <count>             Set RSS tile item count, 1-20.\\r\\n"
        L"  --rss-http-timeout <seconds>        Set RSS HTTP timeout, 5-120.\\r\\n"
        L"  --rss-max-feed-bytes <bytes>        Set RSS response cap, 65536-16777216.\\r\\n"
        L"  --no-monitor                        Do not start wallpaper/fit/DPI monitoring.\\r\\n"
        L"  --tray | --no-tray                  Set and save tray icon startup visibility.\\r\\n"
        L"  --startup | --no-startup            Add or remove this INI profile's shell:startup shortcut.\\r\\n"
        L"  --packaged-startup | --no-packaged-startup  Save the default profile's Windows startup task preference.\\r\\n"
        L"  --console | --no-console            Set and save console visibility.\\r\\n"
        L"  --logging | --no-logging            Set and save file logging.\\r\\n"
        L"  --notifications | --no-notifications Set and save tray notifications.\\r\\n"
        L"  --trim-working-set-on-idle | --no-trim-working-set-on-idle\\r\\n"
        L"                                      Lower idle Task Manager memory by trimming the working set.\\r\\n"
        L"  --compact-crt-heap-on-idle | --no-compact-crt-heap-on-idle\\r\\n"
        L"                                      Release free CRT heap pages after idle work.\\r\\n"
        L"  --keep-gdiplus-loaded | --no-keep-gdiplus-loaded\\r\\n"
        L"                                      Keep/release GDI+ after image work for speed vs lower private bytes.\\r\\n"
        L"  --low-idle-memory | --no-low-idle-memory\\r\\n"
        L"                                      Convenience profile for lower idle memory vs warmer image runtime.\\r\\n"
        L"  --idle-trim-interval <ms|off>      Periodically trim idle working set; off=0.\\r\\n"
        L"  --powershell | --com-registration    Set and save registration command mode.\\r\\n"
        L"  --com-helper | --no-com-helper      Enable/disable COM isolation helper.\\r\\n"
        L"  --live-tile | --no-live-tile         Set and save Live Tile update mode.\\r\\n"
        L"  --live-tile-auto                     Set and save automatic Live Tile update mode.\\r\\n"
        L"  --live-tile-mode <mode>              Set mode: Auto, Registration, or LiveTile.\\r\\n"
        L"  --live-tile-template <style>         Set Windows 10 XML style: Adaptive or Windows81Preset.\\r\\n"
        L"  --live-tile-adaptive | --live-tile-windows81-preset\\r\\n"
        L"                                      Shortcuts for --live-tile-template.\\r\\n"
        L"  --live-tile-branding <value>        Set branding: Auto, None, Logo, Name, or NameAndLogo.\\r\\n"
        L"  --live-tile-relaunch-on-mismatch | --no-live-tile-relaunch-on-mismatch\\r\\n"
        L"                                      Relaunch when process package state does not match mode.\\r\\n"
        L"  --tile-text <text>                  Set primary tile text and enable it if non-empty.\\r\\n"
        L"  --tile-text-secondary <text> | --tile-subtext <text>\\r\\n"
        L"                                      Set secondary tile text and enable it if non-empty.\\r\\n"
        L"  --tile-text-badge <text> | --tile-badge <text>\\r\\n"
        L"                                      Set badge tile text and enable it if non-empty.\\r\\n"
        L"  --tile-text-enable | --tile-text-disable\\r\\n"
        L"                                      Enable/disable tile text overlay.\\r\\n"
        L"  --tile-text-clear | --tile-text-secondary-clear | --tile-text-badge-clear\\r\\n"
        L"                                      Clear primary, secondary, or badge tile text.\\r\\n"
        L"  --manifest-target <target>          Set and regenerate manifest: Windows10, Windows81, or Windows8.\\r\\n"
        L"  --manifest-win10|--manifest-win81|--manifest-win8\\r\\n"
        L"                                      Shortcuts for --manifest-target.\\r\\n"
        L"  --set Settings.ManifestDisplayName=Name\\r\\n"
        L"                                      Set manifest fields and regenerate the manifest.\\r\\n"
        L"  --win8-broker | --no-win8-broker    Enable/disable broker helper and regenerate the manifest.\\r\\n"
        L"  --win8-background-task | --no-win8-background-task\\r\\n"
        L"                                      Enable/disable background task helper and regenerate.\\r\\n"
        L"  --win8-oop-helper | --no-win8-oop-helper\\r\\n"
        L"                                      Enable/disable OOP helper and regenerate.\\r\\n"
        L"  --detect <method>                   Set and save wallpaper detection method.\\r\\n"
        L"  --live-wallpaper-capture | --no-live-wallpaper-capture\\r\\n"
        L"                                      Enable/disable live wallpaper snapshots.\\r\\n"
        L"  --wallpaper-decode-low-memory | --no-wallpaper-decode-low-memory\\r\\n"
        L"                                      Enable/disable low-memory static wallpaper decode.\\r\\n"
        L"  --wallpaper-decode-max-long-edge <px|auto>\\r\\n"
        L"                                      Set decode cap, 0-32768; auto=0.\\r\\n"
        L"  --live-wallpaper-screen-fallback | --no-live-wallpaper-screen-fallback\\r\\n"
        L"                                      Enable/disable unsafe screen-copy fallback.\\r\\n"
        L"  --live-wallpaper-delay <ms>          Set snapshot startup delay, 0-30000.\\r\\n"
        L"  --live-wallpaper-refresh <ms|once>   Set snapshot refresh, 0-3600000; once=0.\\r\\n"
        L"  --live-wallpaper-startup-refresh <ms|off>\\r\\n"
        L"                                      Recapture during live wallpaper startup; off=0.\\r\\n"
        L"  --live-wallpaper-startup-refresh-duration <ms|off>\\r\\n"
        L"                                      Startup recapture window duration; off=0.\\r\\n"
        L"  --scales auto|all|100,125,150,200,400\\r\\n"
        L"                                      Set and save generated DPI scales.\\r\\n"
        L"  --asset Name=0|1                    Set and save an asset toggle.\\r\\n"
        L"                                      Names: StoreLogo, MediumTile, Square44x44Logo,\\r\\n"
        L"                                      Square30x30Logo, SmallTile, WideTile, LargeTile, SplashScreen.\\r\\n"
        L"  --generated-asset-cache | --no-generated-asset-cache\\r\\n"
        L"                                      Enable/disable generated asset cache.\\r\\n"
        L"  --generated-asset-precache | --no-generated-asset-precache\\r\\n"
        L"                                      Enable/disable slideshow pre-cache.\\r\\n"
        L"  --generated-asset-cache-max <n>      Set cache max entries, 0-4096.\\r\\n"
        L"  --generated-asset-precache-max <n>   Set pre-cache max files, 0-256.\\r\\n"
        L"  --set Settings.Key=Value            Set any other INI-backed setting directly.\\r\\n"
        L"\\r\\n"
        L"Examples:\\r\\n"
        L"  {exe} --once\\r\\n"
        L"  {exe} --no-tray --console\\r\\n"
        L"  {exe} --ini D:\\\\Temp\\\\{iniExampleName}.ini --set Settings.PollIntervalMs=5000\\r\\n"
        L"  {exe} --wallpaper D:\\\\Pictures\\\\wallpaper.jpg --scales 100,200\\r\\n"
        L"  {exe} --exit\\r\\n"},
};

struct StringDefault {
    const wchar_t* key;
    const wchar_t* value;
};

static const StringDefault g_stringDefaults[] = {
    {L"GoogleCalendarChangedAfterSave",L"Settings changed again after this save. Reopen setup to use the current account and calendar."},
    {L"GoogleCalendarCancelButton", L"Cancel operation"},
    {L"GoogleCalendarCanceled", L"The pending operation was canceled. You may close the Google browser tab. Saved account settings were kept."},
    {L"GoogleCalendarChoose", L"Choose All calendars to combine upcoming events from every readable calendar, or select one calendar. Click Use selected calendars to save this tile's choice."},
    {L"GoogleCalendarClientConnected", L"Google account connected. Refresh the list, then choose All calendars or one calendar."},
    {L"GoogleCalendarClientMissing", L"No Desktop OAuth client imported."},
    {L"GoogleCalendarClientReady", L"Desktop OAuth client ready. Choose Connect to Google."},
    {L"GoogleCalendarCloseButton", L"Close"},
    {L"GoogleCalendarConnectButton", L"Connect to Google..."},
    {L"GoogleCalendarConnectedMessage", L"Read-only Calendar access was saved for this tile with Windows protection."},
    {L"GoogleCalendarConnectedPlainMessage", L"Read-only Calendar access was saved for this tile."},
    {L"GoogleCalendarConnectedTitle", L"Google Calendar connected"},
    {L"GoogleCalendarConnecting", L"Continue Google sign-in in your default browser. This window stays available; Cancel operation closes the local listener."},
    {L"GoogleCalendarDisconnectButton", L"Disconnect on this device"},
    {L"GoogleCalendarDisconnected", L"Disconnected on this device. The saved grant and memory token were removed. Google account permissions can be reviewed separately in your account."},
    {L"GoogleCalendarDisconnectedMessage", L"This tile's saved Google grant was removed. No Google calendar or event was deleted."},
    {L"GoogleCalendarDisconnectedTitle", L"Google Calendar disconnected"},
    {L"GoogleCalendarExpired", L"Google Calendar setup expired. No pending account was saved. Start Connect again when ready."},
    {L"GoogleCalendarImportButton", L"Import Desktop OAuth JSON..."},
    {L"GoogleCalendarImportReadFailed", L"Could not read the selected Desktop OAuth JSON. The file must be available and at most 128 KiB."},
    {L"GoogleCalendarImportTitle", L"Import your Google Cloud Desktop OAuth credentials"},
    {L"GoogleCalendarImported", L"Desktop OAuth client imported. Choose Connect to Google, then approve read-only Calendar access in your browser."},
    {L"GoogleCalendarListButton", L"Refresh calendar list"},
    {L"GoogleCalendarListing", L"Reading the calendars you allowed this app to access..."},
    {L"GoogleCalendarNoCalendars", L"No readable calendars were returned. Check this account's calendar sharing permissions."},
    {L"GoogleCalendarPrimarySuffix", L" (primary)"},
    {L"GoogleCalendarProfileChanged", L"The active profile changed. Reopen Google Calendar setup before continuing."},
    {L"GoogleCalendarRequestFailed", L"Google Calendar could not complete this request. Previous saved settings were kept."},
    {L"GoogleCalendarSaveFailed", L"Google Calendar settings could not be saved. Previous settings were kept."},
    {L"GoogleCalendarSelectFirst", L"Select All calendars or one calendar from the list first."},
    {L"GoogleCalendarSelectedMessage", L"This Calendar tile will display the selected Google calendar's upcoming events."},
    {L"GoogleCalendarSelectedSaved", L"Selected calendar saved. This tile will refresh automatically. You may close this window."},
    {L"GoogleCalendarSelectedTitle", L"Calendars selected"},
    {L"GoogleCalendarSetup", L"Google account and calendars..."},
    {L"GoogleCalendarSetupFailed", L"Google Calendar setup could not complete. Previous saved settings were kept; reopen setup to retry."},
    {L"GoogleCalendarSetupInitial", L"No browser or account request starts until you choose Connect or Refresh calendar list."},
    {L"GoogleCalendarSetupInstructions", L"Import your Google Cloud Desktop app credentials, then connect in your browser. Choose All calendars to combine upcoming events or select one calendar. Access is read-only; DesktopStub never asks for your Google password."},
    {L"GoogleCalendarTileChanged", L"This tile or its Google settings changed. Reopen setup; no previous account was replaced."},
    {L"GoogleCalendarTimerFailed", L"Windows could not start the setup completion timer. No browser or account request was started; try again."},
    {L"GoogleCalendarUseButton", L"Use selected calendars"},
    {L"GmailProfileChanged",L"The active profile changed. Reopen Mail setup before continuing."},
    {L"GmailTileChanged",L"This Mail tile or its read permissions changed. Reopen setup; no previous account was replaced."},
    {L"GmailClientMissing",L"No Desktop OAuth client imported."},
    {L"GmailClientReady",L"Desktop OAuth client ready. Choose Connect to Google."},
    {L"GmailGrantPresent",L"A Google credential is saved. Reconnect after changing Headers/Snippet access."},
    {L"GmailSaveFailed",L"Mail account settings could not be saved. Previous settings were kept."},
    {L"GmailChangedAfterSave",L"Settings changed again after saving. Reopen Mail setup before continuing."},
    {L"GmailImportFailed",L"Choose an available Google Desktop OAuth JSON file of at most 128 KiB."},
    {L"GmailImported",L"Desktop client imported. Enable the Gmail API in that Google Cloud project, then choose Connect to Google."},
    {L"GmailImportTitle",L"Import your Google Cloud Desktop OAuth credentials"},
    {L"GmailExpired",L"Gmail setup expired. No pending account was saved. Start Connect again when ready."},
    {L"GmailConnectedTitle",L"Gmail connected"},
    {L"GmailConnectedMessage",L"Read-only Gmail access was saved for this Mail tile with Windows protection."},
    {L"GmailConnectedPlainMessage",L"Read-only Gmail access was saved for this Mail tile."},
    {L"AppxDowngradePromptTitle",L"{Product} Registration (0x80073D06)"},
    {L"AppxDowngradePromptMessage",L"AppX registration failed with error 0x80073D06 because a higher version of this {Product} package is already installed.\\r\\n\\r\\nThis happens when downgrading {Product} or switching to an older build.\\r\\n\\r\\nDo you want to uninstall the currently installed higher-version package for this user and re-register this version now?"},
    {L"GmailConnected",L"Gmail is connected. This tile refreshes while pinned; you may close this window."},
    {L"GmailConnectFailed",L"Gmail sign-in did not complete. Previous saved settings were kept."},
    {L"GmailWorkerBusy",L"Previous sign-ins are stopping. Try again shortly."},
    {L"GmailConnecting",L"Continue Google sign-in in your browser. Cancel closes the local listener; no Google password is entered here."},
    {L"GmailTimerFailed",L"Windows could not start sign-in completion monitoring. No account request was started."},
    {L"GmailWorkerFailed",L"The Gmail sign-in worker could not start. No account was changed."},
    {L"GmailDisconnected",L"Disconnected on this device. No email was changed or deleted. Google account permissions can be reviewed separately."},
    {L"GmailDisconnectedTitle",L"Gmail disconnected"},
    {L"GmailDisconnectedMessage",L"This Mail tile's saved Google grant was removed. No email was changed."},
    {L"GmailCanceled",L"Sign-in canceled. You may close the Google tab. Saved account settings were kept."},
    {L"GmailSetupFailed",L"Mail setup could not complete. Reopen it to retry; previous settings were kept."},
    {L"GmailWindowSuffix",L" — Gmail account"},
    {L"GmailInstructions",L"Import your Google Cloud Desktop app JSON with the Gmail API enabled, then connect in your browser. Headers access reads sender/subject only. Snippet access is optional in the tile's source settings and requires reconnecting. No sending or editing permission is requested."},
    {L"GmailImportButton",L"Import Desktop OAuth JSON..."},
    {L"GmailConnectButton",L"Connect to Google..."},
    {L"GmailDisconnectButton",L"Disconnect on this device"},
    {L"GmailCancelButton",L"Cancel sign-in"},
    {L"GmailCloseButton",L"Close"},
    {L"GmailInitial",L"No browser or account request starts until you choose Connect."},
    {L"GmailSetup",L"Google account for this Mail tile..."},
    {L"GmailOpenInbox",L"Open the Gmail inbox"},
    {L"TileOption_Mail.Preview",L"Read access"},
    {L"TileOption_Mail.UnreadOnly",L"Show only unread Inbox messages"},
    {L"TileOption_Mail.BadgeEnabled",L"Show unread count badge"},
    {L"TileOption_Mail.MaxMessages",L"Messages to rotate (1-5, non-native)"},
    {L"TileOption_Mail.PrimaryField",L"Primary message text (non-native)"},
    {L"TileOption_Mail.SecondaryField",L"Secondary message text (non-native)"},
    {L"TileOption_Mail.RefreshSeconds",L"Fetch Inbox every (seconds)"},
    {L"TileOption_Mail.TimeoutSeconds",L"HTTP timeout (seconds)"},
    {L"TileOption_Mail.MaximumBytes",L"Aggregate response limit (bytes)"},
    {L"TileOption_Mail.ClientId",L"Google Desktop OAuth client ID"},
    {L"TileOption_Mail.ClientSecret",L"Google Desktop OAuth client secret"},
    {L"BatteryCriticalView",L"Critical-action view"},
    {L"BatteryTextLabels",L"Text templates and labels"},
    {L"NowPlayingInfoPreset",L"Information"},
    {L"NowPlayingArtworkPreset",L"Album art only"},
    {L"NowPlayingPresentationPresets",L"Presentation presets"},
    {L"SmtcWindowsCurrent",L"Windows current session"},
    {L"SmtcSourceSelection",L"Media application (last refresh)"},
    {L"GoogleCalendarAllCalendars", L"All calendars"},
    {L"GoogleCalendarPickerFailed", L"The calendar picker could not be prepared. Saved account settings were kept; refresh the list to retry."},
    {L"GoogleCalendarAllSelectedSaved", L"All readable calendars selected. Their upcoming events will be combined on this tile. You may close this window."},
    {L"GoogleCalendarAllSelectedMessage", L"This Calendar tile will combine upcoming events from all readable calendars in this Google account."},
    {L"SettingsWindowAdd", L"Add tile..."},
    {L"SettingsWindowApplied", L"Settings refreshed. Any requested confirmation must finish before its change is applied."},
    {L"SettingsWindowBack", L"\u2190 Back"},
    {L"SettingsWindowHeading", L"Settings"},
    {L"SettingsWindowNoTiles", L"No tiles configured"},
    {L"SettingsWindowOpenIni", L"Open configuration file..."},
    {L"SettingsWindowReference", L"ExplorerPatcher-style presentation, independently implemented for DesktopStub."},
    {L"SettingsWindowReloadShort", L"Reload"},
    {L"SettingsWindowReloaded", L"Settings reloaded."},
    {L"SettingsWindowStale", L"The profile or settings changed. Press F5 to reload before applying another change."},
    {L"SettingsWindowTile", L"Tile"},
    {L"SettingsWindowTiles", L"Tiles"},
    {L"SettingsWindowTitle", L"DesktopStub Properties"},
    {L"LiveTileDisabledTitle",L"Live Tile updates are disabled"},
    {L"LiveTileDisabledHelp",L"If this is intentional, turn off this tile's disabled-update warning in Delivery settings."},
    {L"TileDeliveryDiagnostic",L"Delivery note"},
    {L"SettingsWindowRestart",L"Restart DesktopStub"},
    {L"PropertiesOptions",L"Properties window"},
    {L"DefaultIconFont",L"Default icon font (legacy and newly added tiles)"},
    {L"AlreadyRunningProfilePrompt",L"Offer a fresh profile when launched again"},
    {L"MailUnknownSender",L"Unknown sender"},
    {L"MailNoSubject",L"(No subject)"},
    {L"ProfilePackageSetup",L"Profile package identity and setup"},
    {L"ProfileImageEngine",L"Image engine (profile)"},
    {L"ProfileIdentityMigrationFailed",L"Profile identity migration could not finish. Open Profiles for details."},
    {L"ProfileIdentityTitle",L"Profile identity"},
    {L"ProfileIdentityStatusMenu",L"Identity status..."},
    {L"ProfileIdentityMigrateAutoMenu",L"Migrate to automatic identity..."},
    {L"ProfileIdentityUseStaticMenu",L"Use a static identity..."},
    {L"ProfilesTitle",L"Profiles"},
    {L"ProfilesMenu",L"Profiles..."},
    {L"ProfilesPropertiesOpenFailed",L"The Properties window could not be opened. Existing profiles were kept."},
    {L"PropertiesHighlight",L"Highlight color"},
    {L"PropertiesAccent",L"Windows accent color"},
    {L"PropertiesCustom",L"Custom color"},
    {L"PropertiesColor",L"Custom color (#RRGGBB)..."},
    {L"PropertiesColorPrompt",L"Enter a color as #RRGGBB, for example #0078D4. Select Custom color to use it."},
    {L"PropertiesCaption",L"Title bar"},
    {L"PropertiesCaptionCustom",L"Properties heading"},
    {L"PropertiesCaptionSystem",L"Windows title bar"},
    {L"PropertiesSaveFailed",L"The Properties preference could not be saved."},
    {L"TileOption_TextIconPlacement",L"Row icon placement"},
    {L"TileOption_TextIconScalePercent",L"Row icon scale (%)"},
    {L"TileOption_TextRowSpacing",L"Space between rows (pixels)"},
    {L"CalendarToday",L"Today"},
    {L"CalendarTomorrow",L"Tomorrow"},
    {L"CalendarAllDay",L"All day"},
    {L"CalendarAllDayLower",L"all day"},
    {L"CalendarNoOtherEventsToday",L"No other events today"},
    {L"CalendarNoOtherEvents",L"No other events"},
    {L"CalendarReminderMinutes",L"%minutes% minutes"},
    {L"CalendarReminderSourcePolicy",L"Uses this tile's reminder time, not imported event alarms"},
    {L"CalendarReminderBalloonLimit",L"Snooze and Dismiss buttons require the Toast notification API"},
    {L"TileOption_CalendarReminders.Enabled",L"Enable Calendar reminders"},
    {L"TileOption_CalendarReminders.LeadMinutes",L"Remind before event (minutes, 0 = at start)"},
    {L"TileOption_CalendarReminders.Type",L"Notification type"},
    {L"TileOption_CalendarReminders.Sound",L"Notification sound"},
    {L"TileOption_CalendarReminders.IncludeAllDay",L"Include all-day events"},
    {L"TileOption_CalendarReminders.SnoozeMinutes",L"Snooze choices (minutes, up to 5)"},
    {L"TileOption_CalendarReminders.DefaultSnoozeMinutes",L"Default snooze (minutes)"},
    {L"TileOption_CalendarReminders.Title",L"Reminder title (%event%, %tile%, %minutes%)"},
    {L"TileOption_CalendarReminders.Body",L"Reminder body (%details%, %time%, %location%)"},
    {L"DesktopSettingsWindow", L"Settings..."},
    {L"GoogleCalendarWindowSuffix", L" — Google Calendar"},
    {L"GoogleCalendarWorkerBusy", L"Previous requests are stopping. Try again in a moment."},
    {L"GoogleCalendarWorkerFailed", L"The Google Calendar worker could not start. No account was changed."},
    {L"GoogleCalendarWorkerFailure", L"Google Calendar setup could not complete. No new account was saved; try again when ready."},
    {L"KuroAccountSavedMessage", L"The selected character is connected. Its tile will refresh automatically."},
    {L"KuroAccountSavedTitle", L"Wuthering Waves account saved"},
    {L"KuroSignIn", L"Sign in to Kuro and choose character..."},
    {L"KuroRetryVerification", L"Retry verification"},
    {L"KuroRetryCharacterLookup", L"Retry character lookup"},
    {L"KuroVerificationFailed", L"Verification could not complete. The password was discarded; retry sign-in."},
    {L"KuroSignInFailed", L"Sign-in could not complete. No account was saved; retry when ready."},
    {L"PrayerAtTimeNotification", L"At prayer time"},
    {L"PrayerCurrentDismissible", L"Windows allows dismissal; expires at the next prayer"},
    {L"PrayerCurrentNotification", L"Current prayer status"},
    {L"PrayerUpcomingNotification", L"Before prayer"},
    {L"TileInstanceAdvanced", L"Advanced"},
    {L"PrayerCity", L"City"},
    {L"PrayerState", L"State / region (optional)"},
    {L"PrayerTimeZone", L"Time zone override (blank uses schedule)"},
    {L"PrayerRefreshSeconds", L"Schedule refresh (seconds)"},
    {L"PrayerTimeoutSeconds", L"HTTP timeout (seconds)"},
    {L"PrayerMaximumBytes", L"Response limit (bytes)"},
    {L"PrayerRefreshNow", L"Refresh prayer schedule now"},
    {L"PrayerShowTimetable", L"Show prayer timetable on Large tiles"},
    {L"PrayerTimetableGap", L"Blank lines before timetable (0–3)"},
    {L"PrayerMethodAuto", L"Auto (regional calculation method)"},
    {L"PrayerMethodKemenag", L"20 - KEMENAG (Indonesia)"},
    {L"PrayerMethod", L"Calculation method"},
    {L"PrayerSchoolStandard", L"Standard (Shafi / Maliki / Hanbali)"},
    {L"PrayerSchoolHanafi", L"Hanafi"},
    {L"PrayerSchool", L"Asr calculation"},
    {L"PrayerAdjustments", L"Local minute adjustments"},
    {L"PrayerShowSunrise", L"Show Sunrise / Shuruq in header and timetable"},
    {L"PrayerNextSunrise", L"Include Sunrise / Shuruq in next-event countdown"},
    {L"Prayer24Hour", L"Use 24-hour times"},
    {L"PrayerLocation", L"Set city and country..."},
    {L"PrayerCityPrompt", L"Enter the city manually. Leave blank to keep prayer times unconfigured."},
    {L"PrayerCountry", L"Country"},
    {L"PrayerCountryPrompt", L"Enter the country for this city. No location detection is used."},
    {L"PrayerSettingsTitle", L"Prayer times settings"},
    {L"PrayerSettingPrompt", L"Edit PrayerTimes setting:"},
    {L"PrayerMappingPrompt", L"Choose a content; PrayerTimes is added to its existing text sources."},
    {L"PrayerLoading", L"Loading prayer schedule..."},
    {L"PrayerLabelFajr", L"Fajr"},
    {L"PrayerLabelDhuhr", L"Dhuhr"},
    {L"PrayerLabelAsr", L"Asr"},
    {L"PrayerLabelMaghrib", L"Maghrib"},
    {L"PrayerLabelIsha", L"Isha"},

    {L"EnabledText", L"enabled"},
    {L"DisabledText", L"disabled"},
    {L"OnText", L"on"},
    {L"OffText", L"off"},

    {L"TrayTip", L"DesktopStub"},
    {L"VersionLabel", L"Version: %s"},
    {L"ExeLabel", L"[i] EXE: %s"},
    {L"IniLabel", L"[i] INI: %s"},
    {L"LogFileLabel", L"[i] Log file: %s"},
    {L"TimingLog", L"[i] Timing: %s = %d ms"},
    {L"TimingPreLogInitialization", L"pre-log initialization"},
    {L"TimingIniDefaultStringLoading", L"INI/default/string loading"},
    {L"TimingGdiStartup", L"GDI+ startup"},
    {L"TimingAssetGeneration", L"asset generation"},
    {L"TimingAppRegistration", L"app registration"},
    {L"TimingLiveTileUpdate", L"Live Tile update"},
    {L"TimingGenerationTotal", L"generation total"},
    {L"DesktopStubVersionSummary", L"[i] DesktopStub version: %s"},
    {L"PowerShellRegistrationSummary", L"[i] PowerShell registration: %s"},
    {L"UsePowerShellSummary", L"[i] UsePowerShell = %d (%s)"},
    {L"LiveTileUpdateSummary", L"[i] Live Tile update mode: %s"},
    {L"LiveTileTemplateStyleSummary", L"[i] Windows 10 Live Tile template style: %s"},
    {L"LiveTileBrandingSummary", L"[i] Windows 10 Live Tile branding: %s"},
    {L"ContentSourceSummary", L"[i] Content source saved as %s; the monitor will apply it."},
    {L"RssFeedSettingChanged", L"[i] RSS setting changed: %s = %s"},
    {L"ManifestTargetSummary", L"[i] AppxManifest target: %s"},
    {L"WallpaperDetectionFallbackSummary", L"[i] Wallpaper detection fallback on invalid path: %s"},
    {L"LiveWallpaperCaptureSummary", L"[i] Live wallpaper capture: %s (delay=%d ms, refresh=%s)"},
    {L"LiveWallpaperCaptureDelayState", L"[i] LiveWallpaperCaptureDelayMs = %d"},
    {L"LiveWallpaperCaptureRefreshState", L"[i] LiveWallpaperCaptureRefreshMs = %d"},
    {L"LiveWallpaperCaptureStartupRefreshState", L"[i] LiveWallpaperCaptureStartupRefreshMs = %d"},
    {L"LiveWallpaperCaptureStartupRefreshDurationState", L"[i] LiveWallpaperCaptureStartupRefreshDurationMs = %d"},
    {L"LiveWallpaperCaptureScreenFallbackState", L"[i] LiveWallpaperCaptureScreenFallback = %d"},
    {L"LiveWallpaperCaptureStartupRefreshSummary", L"[i] Live wallpaper startup recapture: every %s for %s"},
    {L"LiveWallpaperCaptureStartupRefreshOffSummary", L"[i] Live wallpaper startup recapture: off"},
    {L"LiveWallpaperCaptureNoWindow", L"[!] Live wallpaper capture could not find a source window for %s."},
    {L"LiveWallpaperCaptureSnapshotPathFailed", L"[!] Live wallpaper capture could not create a snapshot path for %s."},
    {L"LiveWallpaperCaptureSnapshotFailed", L"[!] Live wallpaper snapshot capture failed for %s."},
    {L"LiveWallpaperCaptureSnapshotRejectedBlank", L"[!] Live wallpaper snapshot rejected because the captured frame was blank or black for %s."},
    {L"LiveWallpaperCaptureSnapshotRejectedTooSmall", L"[!] Live wallpaper snapshot rejected because the candidate window was too small for %s: %d x %d (minimum %d x %d)."},
    {L"LiveWallpaperCaptureSnapshotCaptured", L"[i] Live wallpaper snapshot captured from %s: %s"},
    {L"Win8LiveTileOopHelperState", L"[i] Win8LiveTileOopHelper = %d"},
    {L"Win8LiveTileBackgroundTaskState", L"[i] Win8LiveTileBackgroundTask = %d"},
    {L"Win8LiveTileBrokerAppState", L"[i] Win8LiveTileBrokerApp = %d"},
    {L"Win8LiveTileBackgroundTaskMissingDll", L"[!] Experimental Win8/8.1 background task helper enabled, but DLL is missing: %s"},
    {L"TrayIconSummary", L"[i] Tray icon: %s"},
    {L"RunAtStartupSummary", L"[i] Run at startup: %s"},
    {L"ConsoleSummary", L"[i] Console %s."},
    {L"TrimWorkingSetOnIdleSummary", L"[i] Idle working-set trimming: %s"},
    {L"IdleTrimIntervalMsSummary", L"[i] Idle trim interval: %s"},
    {L"CompactCrtHeapOnIdleSummary", L"[i] Idle CRT heap compaction: %s"},
    {L"KeepGdiPlusLoadedSummary", L"[i] Keep GDI+ loaded after image work: %s"},
    {L"LoggingSummary", L"[i] Logging %s."},
    {L"GenerateOnStartupSummary", L"[i] Generate on Startup: %s"},
    {L"GenerateOnStartupOnlyWhenChangedSummary", L"[i] Startup generation only when changed: %s"},
    {L"HideDisabledEntriesSummary", L"[i] Hide disabled entries: %s"},
    {L"GenerateDesktopIconForDisabledEntriesSummary", L"[i] Generate Desktop Icon for disabled entries: %s"},
    {L"DeleteDisabledAssetsSummary", L"[i] Auto-delete disabled asset files: %s"},
    {L"GenerateScaleAutoSummary", L"[i] Generate current DPI scale automatically: %s"},
    {L"GenerateScaleSummary", L"[i] Generate %d%% scale assets: %s"},
    {L"ShowMenuAsDropdownSummary", L"[i] Show menu as dropdown: %s"},
    {L"NotificationsSummary", L"[i] Tray notifications: %s (generation start=%s, generation success=%s, generation failure=%s, busy warning=%s, already running=%s, protection failure=%s)"},
    {L"PowerShellEnabledMode", L"PowerShell enabled"},
    {L"ComPreferredMode", L"COM preferred with PowerShell fallback"},
    {L"ConsoleAllocated", L"[i] Console allocated."},
    {L"StartupGenerationEnabled", L"[i] Startup generation enabled."},
    {L"StartupGenerationRestoringClearedLiveTile", L"[i] Startup generation restoring Live Tile because it was cleared on shutdown."},
    {L"StartupGenerationReason", L"startup generation"},
    {L"StartupLiveTileRestoreReason", L"startup Live Tile restore"},
    {L"CommandLineGenerationRequestReason", L"command-line generation request"},
    {L"CommandLineOnceReason", L"command-line --once"},
    {L"CommandLineWallpaperReason", L"command-line wallpaper"},
    {L"CommandLineForceGenerateReason", L"command-line --generate"},
    {L"ManifestRegenerateReason", L"manifest regeneration"},
    {L"CommandLineWallpaperPathInvalid", L"Wallpaper path does not exist or is not a file: %s"},
    {L"CommandLineTitle", L"DesktopStub"},
    {L"CommandLineErrorTitle", L"DesktopStub command line"},
    {L"CommandLineSignalExistingFailed", L"Failed to signal the running DesktopStub instance."},
    {L"CommandLineManifestSectionIgnored", L"Manifest INI section is no longer supported: %s. Use Settings.Manifest* keys or edit AppxManifest.xml directly."},
    {L"CommandLineIniPathLog", L"[i] Command-line INI path: %s"},
    {L"CommandLineModeGenerateOnce", L"[i] Command-line mode: generate once, then exit."},
    {L"CommandLineModeExit", L"[i] Command-line mode: exit running instance."},
    {L"CommandLineModeForceGenerate", L"[i] Command-line mode: force startup generation."},
    {L"CommandLineModeRegenerateManifest", L"[i] Command-line mode: regenerate AppxManifest.xml once."},
    {L"CommandLineModeNoMonitor", L"[i] Command-line mode: monitoring disabled."},
    {L"CommandLineWallpaperLog", L"[i] Command-line wallpaper: %s"},
    {L"CommandLineAppxServerIgnored", L"[i] AppX activation server argument ignored: %s"},
    {L"CommandLineAppxArgumentIgnored", L"[i] AppX activation argument ignored."},
    {L"CommandLineLaunchAppxStub", L"[i] Command-line launch source: AppX activation stub."},
    {L"CommandLineLaunchModeSwitch", L"[i] Command-line launch source: Live Tile runtime mismatch relaunch."},
    {L"CommandLineParentWaitPid", L"[i] Command-line parent wait pid: %lu"},
    {L"CommandLineSettingLog", L"[i] Command-line setting: [%s] %s = %s"},
    {L"StartupGenerationSkippedUnchanged", L"[i] Startup generation skipped: wallpaper/config unchanged."},
    {L"StartupGenerationSkippedNoWallpaper", L"[!] Startup generation skipped: no wallpaper detected."},
    {L"ManualGenerationRequested", L"[i] Manual generation requested from the tray menu."},
    {L"GenerationRequestBusy", L"[!] Generation request ignored: another operation is already running."},
    {L"EmptyWallpaper", L"[!] Empty wallpaper."},
    {L"IniEncodingNormalized", L"[i] INI file normalized to UTF-8 with BOM."},
    {L"FutureLogEntriesNewPath", L"[i] Future log entries will be written to the new path."},
    {L"FutureLogEntriesRenamedPath", L"[i] Future log entries will be written to the renamed path."},
    {L"FutureLogEntriesDefaultPath", L"[i] Future log entries will be written to the default path."},
    {L"ListenWallpaperState", L"[i] ListenWallpaper = %d"},
    {L"ListenFitState", L"[i] ListenFit = %d"},
    {L"DisableFittingState", L"[i] DisableFitting = %d"},
    {L"AssetToggleState", L"[i] Asset %s %s."},
    {L"ComRegistrationStatusFailed", L"[!] COM registration failed (status=%d)"},
    {L"ComRegistrationAsyncError", L"[!] COM registration async error: 0x%08X"},
    {L"ComRegistrationDeploymentError", L"[!] COM deployment error: 0x%08X"},
    {L"ComRegistrationDeploymentMessage", L"COM deployment message: %s"},
    {L"GdiPlusStartupFailedTitle", L"GDI+"},
    {L"GdiPlusStartupFailedMessage", L"GDI+ startup failed"},
    {L"Win32FailureFmt", L"[!] %s failed (error %lu: %s)"},
    {L"LogPathChanged", L"[i] Log path changed to: %s"},
    {L"LogPathRenamed", L"[i] Log path renamed to: %s"},
    {L"LogPathReset", L"[i] Log path reset to default: %s"},
    {L"LogWriteFailed", L"[!] Log file write failed (error %lu: %s): %s"},
    {L"IniWriteFailed", L"[!] Failed to write INI value [%s] %s (error %lu: %s)."},
    {L"ListenFitAutoDisabled", L"[i] ListenFit auto-disabled due to DisableFitting."},
    {L"SingleInstanceScopeSummary", L"[i] Single-instance scope: %s"},
    {L"GdiPlusOperationFailed", L"[!] GDI+ %s failed (status=%d)."},

    {L"FitFill", L"Fill"},
    {L"FitFit", L"Fit"},
    {L"FitStretch", L"Stretch"},
    {L"FitCenter", L"Center"},
    {L"FitTile", L"Tile"},
    {L"FitSpan", L"Span"},

    {L"NotifyOnStartState", L"[i] NotifyOnStart = %d"},
    {L"NotifyOnSuccessState", L"[i] NotifyOnSuccess = %d"},
    {L"NotifyOnFailureState", L"[i] NotifyOnFailure = %d"},
    {L"NotifyOnBusyState", L"[i] NotifyOnBusy = %d"},
    {L"NotifyOnAlreadyRunningState", L"[i] NotifyOnAlreadyRunning = %d"},
    {L"NotifyOnSingleInstanceFailureState", L"[i] NotifyOnSingleInstanceFailure = %d"},
    {L"UnspecifiedReason", L"an unspecified reason"},
    {L"ChangeDetected", L"change detected"},
    {L"AdvancedTitle", L"Advanced:"},
    {L"CachingTitle", L"Caching:"},
    {L"PollIntervalLabel", L"Poll interval: %d ms"},
    {L"ConfirmMsLabel", L"Confirm: %d ms"},
    {L"DebounceMinMsLabel", L"Debounce min: %d ms"},
    {L"PollInitialDebounceBypassMsLabel", L"Initial debounce bypass: %d ms"},
    {L"IniCacheRefreshMsLabel", L"INI cache refresh: %d ms"},
    {L"WallpaperDetectionLogRepeatMsLabel", L"Wallpaper detection log repeat: %d ms"},
    {L"NotificationTimeoutMsLabel", L"Notification timeout: %d ms"},
    {L"ShutdownInitialNoticeMsLabel", L"Shutdown first notice: %d ms"},
    {L"ShutdownRepeatNoticeMsLabel", L"Shutdown repeat notice: %d ms"},
    {L"SingleInstanceSignalRetriesLabel", L"Single-instance signal retries: %d"},
    {L"SingleInstanceSignalDelayMsLabel", L"Single-instance signal delay: %d ms"},
    {L"ComRegistrationTimeoutMsLabel", L"COM registration timeout: %s"},
    {L"ComRegistrationCancelWaitMsLabel", L"COM cancel wait: %d ms"},
    {L"ComRegistrationHelperLabel", L"COM isolation helper: %s"},
    {L"TrayIconHiddenDelayMsLabel", L"Tray hide warning delay: %d ms"},
    {L"LogBufferLinesLabel", L"Log buffer lines: %d"},
    {L"IdleTrimIntervalMsLabel", L"Idle trim interval: %s"},
    {L"LogAppendLockWaitMsLabel", L"Log append lock wait: %d ms"},
    {L"IniWriteLockWaitMsLabel", L"INI write lock wait: %d ms"},
    {L"TrimWorkingSetOnIdle", L"Trim working set when idle"},
    {L"TrimWorkingSetOperation", L"SetProcessWorkingSetSize(trim idle working set)"},
    {L"CompactCrtHeapOnIdle", L"Compact CRT heap when idle"},
    {L"KeepGdiPlusLoaded", L"Keep GDI+ loaded after image work"},
    {L"PowerShellExeLabel", L"PowerShell executable: %s"},
    {L"PowerShellPollMsLabel", L"PowerShell poll: %d ms"},
    {L"PowerShellTimeoutMsLabel", L"PowerShell timeout: %s"},
    {L"PowerShellTerminateWaitMsLabel", L"PowerShell terminate wait: %d ms"},
    {L"PowerShellOutputMessageBoxCharsLabel", L"PowerShell output dialog limit: %d chars"},
    {L"RegistrationUnresolvedBlockMsLabel", L"Unresolved registration block: %d ms"},
    {L"SavePngReplaceRetriesLabel", L"PNG replace retries: %d"},
    {L"SavePngReplaceRetryDelayMsLabel", L"PNG replace retry delay: %d ms"},
    {L"TimeoutInfiniteText", L"infinite"},
    {L"ManifestTitle", L"Manifest:"},
    {L"ManifestDetailsTitle", L"Manifest details"},
    {L"ManifestIdentityNameLabel", L"Manifest identity: %s"},
    {L"ManifestPublisherLabel", L"Manifest publisher: %s"},
    {L"ManifestPackageVersionLabel", L"Manifest version: %s"},
    {L"ManifestDisplayNameLabel", L"Manifest display name: %s"},
    {L"ManifestPublisherDisplayNameLabel", L"Manifest publisher display: %s"},
    {L"ManifestDescriptionLabel", L"Manifest description: %s"},
    {L"ManifestExecutableLabel", L"Manifest executable: %s"},
    {L"ManifestApplicationIdLabel", L"Manifest app id: %s"},
    {L"ManifestTargetLabel", L"Manifest target: %s"},
    {L"ManifestTargetDeviceFamilyNameLabel", L"Manifest target family: %s"},
    {L"ManifestMinVersionLabel", L"Manifest min version: %s"},
    {L"ManifestMaxVersionTestedLabel", L"Manifest max tested: %s"},
    {L"ManifestResourceLanguageLabel", L"Manifest resource language: %s"},
    {L"ManifestPropertiesLogoLabel", L"Manifest properties logo: %s"},
    {L"ManifestSquare150x150LogoLabel", L"Manifest square 150 logo: %s"},
    {L"ManifestSquare44x44LogoLabel", L"Manifest square 44 logo: %s"},
    {L"ManifestSquare30x30LogoLabel", L"Manifest square 30 logo: %s"},
    {L"ManifestSquare71x71LogoLabel", L"Manifest square 71 logo: %s"},
    {L"ManifestWide310x150LogoLabel", L"Manifest wide 310 logo: %s"},
    {L"ManifestSquare310x310LogoLabel", L"Manifest square 310 logo: %s"},
    {L"ManifestBackgroundColorLabel", L"Manifest background color: %s"},
    {L"ManifestShowNameOnTilesLabel", L"Manifest show names on: %s"},
    {L"ManifestEntryPointLabel", L"Manifest entry point: %s"},
    {L"ManifestRestrictedCapabilityLabel", L"Manifest restricted capability: %s"},
    {L"ManifestSplashScreenImageLabel", L"Manifest splash screen image: %s"},
    {L"ManifestSourceLabel", L"Manifest source: %s"},
    {L"ManifestSourceExisting", L"existing AppxManifest.xml"},
    {L"ManifestSourceGenerated", L"generated from configured defaults if missing"},
    {L"ManifestRegenerateNow", L"Regenerate AppxManifest.xml from config"},
    {L"ManifestSettingChanged", L"[i] Manifest setting changed: Settings.%s = %s"},
    {L"ManifestSettingInputTitle", L"Edit manifest setting"},
    {L"ManifestSettingInputPrompt", L"Edit Settings.%s. Leave empty to use the computed default."},
    {L"ManifestExistingDefaultsChanged", L"[i] Existing AppxManifest.xml no longer matches the current EXE name or manifest defaults. Regenerating manifest."},
    {L"ManifestLiveTileBrokerExecutableLabel", L"Manifest broker executable: %s"},
    {L"ManifestLiveTileBrokerEntryPointLabel", L"Manifest broker entry point: %s"},
    {L"ManifestLiveTileOopServerNameLabel", L"Manifest OOP server name: %s"},
    {L"ManifestLiveTileOopRuntimeClassIdLabel", L"Manifest OOP runtime class: %s"},
    {L"ManifestLiveTileBackgroundTaskDllLabel", L"Manifest background task DLL: %s"},
    {L"ManifestLiveTileBackgroundTaskClassIdLabel", L"Manifest background task class: %s"},
    {L"ManifestLiveTileBackgroundTaskNameLabel", L"Manifest background task name: %s"},
    {L"WallpaperDetectionMethodLabel", L"Wallpaper detection method: %s"},
    {L"WallpaperDetectionFallback", L"Fallback when selected path is invalid"},
    {L"WallpaperDecodeLowMemory", L"Low-memory wallpaper decode"},
    {L"WallpaperDecodeMaxLongEdgeLabel", L"Wallpaper decode max edge: %s"},
    {L"WallpaperDecodeAuto", L"auto"},
    {L"WallpaperDecodePxText", L"%d px"},
    {L"LiveWallpaperCaptureTitle", L"Live Wallpaper Detection:"},
    {L"LiveWallpaperCapture", L"Capture live wallpaper snapshot"},
    {L"LiveWallpaperCaptureScreenFallback", L"Unsafe screen fallback (may capture desktop)"},
    {L"LiveWallpaperCaptureDelayMsLabel", L"Capture delay: %d ms"},
    {L"LiveWallpaperCaptureRefreshMsLabel", L"Capture refresh: %s"},
    {L"LiveWallpaperCaptureStartupRefreshMsLabel", L"Startup recapture: %s"},
    {L"LiveWallpaperCaptureStartupRefreshDurationMsLabel", L"Startup recapture duration: %s"},
    {L"LiveWallpaperCaptureRefreshOnce", L"once"},
    {L"LiveWallpaperCaptureOff", L"off"},
    {L"LiveWallpaperCaptureMsText", L"%d ms"},
    {L"LiveWallpaperProviderNone", L"None"},
    {L"LiveWallpaperProviderLive", L"Live wallpaper"},
    {L"SingleInstanceFailureActionLabel", L"Single-instance failure action: %s"},
    {L"SingleInstanceActionIgnore", L"Ignore"},
    {L"SingleInstanceActionWarn", L"Warn"},
    {L"SingleInstanceActionExit", L"Exit"},
    {L"SingleInstanceActionCrash", L"Crash"},
    {L"AlreadyRunningActionLabel", L"Second-launch action: %s"},
    {L"AlreadyRunningActionShowTray", L"Show tray"},
    {L"AlreadyRunningActionGenerate", L"Generate now"},
    {L"AlreadyRunningActionShowConsole", L"Show console"},
    {L"AlreadyRunningActionIgnore", L"Do nothing"},
    {L"UnknownError", L"Unknown error"},
    {L"LogFileFilter", L"Log files (*.log)|*.log|All files (*.*)|*.*||"},

    {L"GeneralTitle", L"Application:"},
    {L"TrayContentsTitle", L"Tile contents"},
    {L"TraySourcesTitle", L"Sources and accounts"},
    {L"TrayUpdatesTitle", L"Updates and cycling"},
    {L"TrayQuickLayoutsTitle", L"Presets and imports"},
    {L"TrayStartupTitle", L"Launch at sign-in"},
    {L"TrayInterfaceTitle", L"Tray and console"},
    {L"TrayPackageTitle", L"Package registration and compatibility"},
    {L"WallpaperTitle", L"Wallpaper:"},
    {L"AppearanceAssetsTitle", L"Tile display:"},
    {L"DiagnosticsTitle", L"Diagnostics:"},
    {L"LoggingTitle", L"Logging:"},
    {L"WallpaperFittingTitle", L"Wallpaper fitting:"},
    {L"WallpaperDetectionTitle", L"Wallpaper detection"},
    {L"WallpaperDecodeTitle", L"Decode memory"},
    {L"MethodsTitle", L"Methods:"},
    {L"AssetsTitle", L"Assets:"},
    {L"DpiScalesTitle", L"DPI scales:"},
    {L"GeneratedAssetCache", L"Generated asset cache"},
    {L"GeneratedAssetPrecache", L"Pre-cache slideshow wallpapers"},
    {L"GeneratedAssetCacheMaxEntriesLabel", L"Cache max entries: %d"},
    {L"GeneratedAssetPrecacheMaxFilesLabel", L"Pre-cache max files: %d"},
    {L"GeneratedAssetPrecacheInactive", L"[i] Generated asset pre-cache is configured on but inactive because generated asset cache is disabled or max entries is 0."},
    {L"ListenWallpaper", L"Listen Wallpaper"},
    {L"TrayIcon", L"Tray Icon (this session)"},
    {L"RunAtStartup", L"Run at sign-in (Startup folder)"},
    {L"ContentSourceTitle", L"Content and sources"},
    {L"ContentSourceWallpaper", L"Wallpaper only"},
    {L"ContentSourceRssFeed", L"RSS / Atom over wallpaper"},
    {L"ContentPresetSwitchPrompt", L"Applying a quick layout turns off tile contents. Numbered entries stay saved and can be re-enabled later. RSS uses wallpaper as its background; the selected text display determines whether it remains visible."},
    {L"RssFeedSettingsTitle", L"RSS / Atom settings"},
    {L"RssFeedUrlLabel", L"Feed URL: %s"},
    {L"RssFeedUserAgentLabel", L"User agent: %s"},
    {L"RssFeedUpdateIntervalLabel", L"Update interval: %d seconds"},
    {L"RssFeedMaxItemsLabel", L"Maximum items: %d"},
    {L"RssFeedHttpTimeoutLabel", L"HTTP timeout: %d seconds"},
    {L"RssFeedMaxFeedBytesLabel", L"Response limit: %d bytes"},
    {L"RssFeedUrlInputTitle", L"Edit RSS feed URL"},
    {L"RssFeedUrlInputPrompt", L"Enter a complete http:// or https:// RSS/Atom feed URL."},
    {L"RssFeedUserAgentInputTitle", L"Edit RSS user agent"},
    {L"RssFeedUserAgentInputPrompt", L"Enter the HTTP User-Agent sent when fetching the feed."},
    {L"UsePowerShell", L"PowerShell only"},
    {L"ExperimentalLiveTileUpdate", L"Live Tile update mode"},
    {L"AppxManifestTarget", L"AppxManifest target"},
    {L"AppxManifestTargetWindows10", L"Windows 10"},
    {L"AppxManifestTargetWindows81", L"Windows 8.1"},
    {L"AppxManifestTargetWindows8", L"Windows 8"},
    {L"Win8LiveTileOopHelper", L"Experimental Win8/8.1 OOP Live Tile helper (disabled; failed with class registration on loose packages)"},
    {L"Win8LiveTileBackgroundTask", L"Experimental Win8/8.1 background task Live Tile helper (disabled; future research)"},
    {L"Win8LiveTileBrokerApp", L"Use packaged WinRT broker app for Win8/8.1 Live Tile updates (recommended)"},
    {L"LiveTileModeAuto", L"Auto"},
    {L"LiveTileModeRegistration", L"Registration"},
    {L"LiveTileModeLiveTile", L"Live Tile"},
    {L"LiveTileModeEnabled", L"Live Tile updates"},
    {L"LiveTileModeDisabled", L"Static tile updates"},
    {L"LiveTileModeTitle", L"Mode"},
    {L"LiveTileTemplateTitle", L"Windows 10 template"},
    {L"LiveTileTemplateAdaptive", L"Adaptive"},
    {L"LiveTileTemplateWindows81Preset", L"Windows 8.1 preset catalog"},
    {L"LiveTileTemplateChangedReason", L"Live Tile template style changed"},
    {L"LiveTileBrandingTitle", L"Branding"},
    {L"LiveTileBrandingAuto", L"Automatic"},
    {L"LiveTileBrandingNone", L"None"},
    {L"LiveTileBrandingLogo", L"Logo"},
    {L"LiveTileBrandingName", L"Name"},
    {L"LiveTileBrandingNameAndLogo", L"Name + logo"},
    {L"LiveTileBrandingChangedReason", L"Live Tile branding changed"},
    {L"LiveTileRegistrationTitle", L"Registration"},
    {L"LiveTileRuntimeTitle", L"Runtime behavior"},
    {L"LiveTileWindows8Title", L"Windows 8 / 8.1"},
    {L"LiveTileRelaunchOnSwitch", L"Relaunch when runtime mismatches"},
    {L"ClearLiveTileOnShutdown", L"Clear Live Tile on shutdown"},
    {L"LiveTileRelaunchToPackagedQueued", L"[i] Live Tile runtime mismatch detected; relaunching through the registered package entry."},
    {L"LiveTileRelaunchToUnpackagedQueued", L"[i] Live Tile runtime mismatch detected; relaunching as unpackaged desktop app."},
    {L"LiveTileClearOnShutdown", L"[i] Clearing Live Tile on shutdown."},
    {L"LiveTileClearOnShutdownSkipped", L"[i] Clear Live Tile on shutdown skipped: %s"},
    {L"LiveTileClearOnShutdownSuccess", L"[i] Live Tile cleared on shutdown."},
    {L"LiveTileClearForRegistration", L"[i] Clearing the previous native Live Tile notification before static registration."},
    {L"LiveTileClearForRegistrationSuccess", L"[i] Previous native Live Tile notification cleared before static registration."},
    {L"LiveTileClearForRegistrationFailed", L"[!] Could not clear the previous native Live Tile notification before static registration: %s"},
    {L"LiveTileClearForRegistrationFailedUnknown", L"Could not clear the previous native Live Tile notification before static registration."},
    {L"TileAppearanceTitle", L"Tile appearance:"},
    {L"TileTextTitle", L"Default text (without tile contents)"},
    {L"TileTextEnabled", L"Enable text overlay"},
    {L"TileTextEdit", L"Edit text..."},
    {L"TileTextClear", L"Clear text"},
    {L"TileTextCurrent", L"Text: %s"},
    {L"TileTextSecondaryEdit", L"Edit secondary text..."},
    {L"TileTextSecondaryClear", L"Clear secondary text"},
    {L"TileTextSecondaryCurrent", L"Secondary: %s"},
    {L"TileTextBadgeEdit", L"Edit badge text..."},
    {L"TileTextBadgeClear", L"Clear badge text"},
    {L"TileTextBadgeCurrent", L"Badge: %s"},
    {L"TileTextApplyMedium", L"Apply to Medium tile"},
    {L"TileTextApplyWide", L"Apply to Wide tile"},
    {L"TileTextApplyLarge", L"Apply to Large tile"},
    {L"TileTextEdited", L"[i] Tile text changed: %s"},
    {L"TileTextCleared", L"[i] Tile text cleared."},
    {L"TileTextSummary", L"[i] Tile text overlay: %s (%s)"},
    {L"TileTextInputTitle", L"Edit tile text"},
    {L"TileTextSecondaryInputTitle", L"Edit secondary tile text"},
    {L"TileTextBadgeInputTitle", L"Edit tile badge text"},
    {L"TileTextInputPrompt", L"Enter the primary text to render on generated tile assets."},
    {L"TileTextSecondaryInputPrompt", L"Enter the secondary text to render with the primary tile text."},
    {L"TileTextBadgeInputPrompt", L"Enter the badge text to render on generated tile assets."},
    {L"GenerateOnStartup", L"Generate on Startup"},
    {L"GenerateOnStartupOnlyWhenChanged", L"Generate on Startup only when changed"},
    {L"HideDisabledEntries", L"Hide disabled entries"},
    {L"GenerateDesktopIconForDisabledEntries", L"Generate Desktop Icon for disabled entries"},
    {L"DeleteDisabledAssets", L"Auto-delete disabled asset files"},
    {L"GenerateScaleAuto", L"Auto: current DPI scale"},
    {L"GenerateScaleAutoPreservesManualToggles", L"Manual scale checkboxes are remembered but ignored while Auto is enabled."},
    {L"GenerateScale100", L"100%"},
    {L"GenerateScale125", L"125%"},
    {L"GenerateScale150", L"150%"},
    {L"GenerateScale200", L"200%"},
    {L"GenerateScale400", L"400%"},
    {L"CurrentDpiScaleLabel", L"Current DPI: %d%% (asset scale: %d%%)"},
    {L"ShowMenuAsDropdown", L"Group settings into submenus"},
    {L"NotificationsTitle", L"Notifications:"},
    {L"NotificationsEnabled", L"Enable notifications"},
    {L"NotificationApiTitle", L"Notification style"},
    {L"NotificationApiAuto", L"Automatic (Windows notification, balloon fallback)"},
    {L"NotificationApiBalloon", L"Classic tray balloon (Windows 7 / ExplorerPatcher)"},
    {L"NotificationApiToast", L"Windows notification (progress bar when available)"},
    {L"NotifyOnOperations", L"Notify about operations and tile source changes"},
    {L"NotificationConfirmations", L"Use Yes/No notifications for confirmations when available"},
    {L"NotificationConfirmationYes", L"Yes"},
    {L"NotificationConfirmationNo", L"No"},
    {L"NotificationUnconfiguredPin", L"This Start pin is not in the current tile settings. Add a tile from the tray menu, restore the saved settings, or unpin the old entry."},
    {L"NotificationTileActivationFailed", L"This tile could not be opened. Check its settings and source availability, then try again. Saved settings and pins were kept."},
    {L"NotifyOnPinProgress", L"Show progress while pinning multiple tiles"},
    {L"NotifySourceErrors", L"Notify once when a tile source fails or recovers"},
    {L"NotifyGalleryChanges", L"Notify when gallery tiles are added or removed"},
    {L"AutoUnpinRemovedGalleryTiles", L"Unpin removed gallery tiles automatically"},
    {L"ConfirmUnpinRemovedGalleryTiles", L"Ask before unpinning removed gallery tiles"},
    {L"PinTilesProgressTitle", L"Pinning tiles to Start"},
    {L"UnpinTilesProgressTitle", L"Removing old gallery pins"},
    {L"ConfirmRemovedGalleryPins", L"Remove the old gallery tiles from Start after saving? Windows may also ask for confirmation. Photos and ownership history are kept."},
    {L"GalleryChangedTitle", L"Gallery updated"},
    {L"TileBatchStopped", L"Stopped before all requests finished. Unfinished requests were not counted as applied."},
    {L"UnpinRemainingManually", L". Unpin remaining tiles manually from Start."},
    {L"NotificationProgressInterval", L"Progress update interval (milliseconds)"},
    {L"NotificationSourceFailed", L"A tile source needs attention"},
    {L"NotificationSourceFailedMessage", L"%s could not refresh. Open this tile's settings or status for details. DesktopStub will retry automatically."},
    {L"NotificationSourceRecovered", L"A tile source is available again"},
    {L"NotificationSourceRecoveredMessage", L"%s refreshed successfully. Its tile will update when Windows displays the new content."},
    {L"NotificationRssTitle", L"Feed updated"},
    {L"NotificationRssNewItems", L"%count% new items in %tile%."},
    {L"GalleryClickAction",L"When clicked"},
    {L"GalleryClickImage",L"Open the displayed photo (when Windows identifies it)"},
    {L"GalleryClickSetup",L"Open this tile's settings"},
    {L"NotificationGalleryImageFallback",L"Windows did not provide an exact available photo for this click. Opening the gallery folder instead."},
    {L"NotificationTileConfigurationFailed", L"The tile configuration could not be read. Open Tiles to repair its settings; existing pins and saved accounts were kept."},
    {L"NotificationAccountSaved", L"Game account saved"},
    {L"NotificationAccountSavedMessage", L"The account for %s was saved. Its resource information will refresh automatically."},
    {L"NotificationTileAdded", L"Tile created"},
    {L"NotificationTileAddedMessage", L"%s was created. Open its settings to configure and pin it."},
    {L"NotificationDeliveryChanged", L"Tile delivery changed"},
    {L"NotificationRegistrationPreparedMessage", L"%s is prepared for Registration. After its first successful update, pin its separate app from Start. Existing pins were kept."},
    {L"NotificationLiveDeliveryChangedMessage", L"%s now uses Live Tile delivery. Existing Registration pins were kept."},
    {L"NotifyOnStart", L"Notify when generation starts"},
    {L"NotifyOnSuccess", L"Notify when generation succeeds"},
    {L"NotifyOnFailure", L"Notify when generation, wallpaper, or registration fails"},
    {L"NotifyOnBusy", L"Notify when generation is already running"},
    {L"NotifyOnAlreadyRunning", L"Notify when the app is already running"},
    {L"NotifyOnSingleInstanceFailure", L"Notify when single-instance protection fails"},
    {L"ShowConsole", L"Show Console"},
    {L"GenerateNow", L"Update tile now"},
    {L"LoggingEnable", L"Enable"},
    {L"ChangePath", L"Change path..."},
    {L"RenamePath", L"Rename path..."},
    {L"OpenInExplorer", L"Open in Explorer"},
    {L"ResetDefault", L"Reset to default"},
    {L"ShowPowerShellLog", L"Show PowerShell Log"},
    {L"LogPathPrefix", L"Path: "},
    {L"LogPathTitle", L"Log Path"},
    {L"PSStatusPrefix", L"PS Status: "},
    {L"PSStatusTitle", L"PS Status"},
    {L"DisableFitting", L"Disable Fitting"},
    {L"ListenFit", L"Listen Fit Mode"},
    {L"FitModePrefix", L"Fit Mode: "},
    {L"FitModeForced", L"Fit Mode: Fill (forced)"},
    {L"Exit", L"Exit"},
    {L"ShutdownPendingTitle", L"Shutdown pending:"},
    {L"ShutdownPendingReason", L"Waiting for generation/registration: %s"},
    {L"CancelShutdown", L"Cancel shutdown"},
    {L"ForceShutdown", L"Force shutdown"},
    {L"ShutdownDelayedNotification", L"Exit is waiting for generation/registration to finish: %s"},
    {L"ShutdownRequested", L"[i] Shutdown requested."},
    {L"ShutdownCancelled", L"[i] Shutdown cancelled."},
    {L"ForceShutdownRequested", L"[!] Force shutdown requested."},
    {L"PreviousForceShutdownCleanupTitle", L"Previous force shutdown"},
    {L"PreviousForceShutdownCleanupWarning", L"Previous run used Force shutdown while work was pending (%s). Skipped cleanup: %s. Downside: %s"},
    {L"RenameDialogTitle", L"Rename Log Path"},
    {L"RenameDialogPrompt", L"Enter the new log file path."},
    {L"OKText", L"OK"},
    {L"CancelText", L"Cancel"},
    {L"ErrorTitle", L"Error"},
    {L"PathCannotBeEmpty", L"Path cannot be empty."},
    {L"NoPowerShellOutputTitle", L"PowerShell Output"},
    {L"NoPowerShellOutput", L"No PowerShell output."},
    {L"PowerShellOutputTruncated", L"[i] Output truncated for display; see the log for the full output (%d characters hidden)."},
    {L"GenerateNowTitle", L"Generate Now"},
    {L"WallpaperNotFound", L"Could not detect current wallpaper."},
    {L"CurrentWallpaperNotFound", L"Could not detect current wallpaper."},
    {L"ProgramStarting", L"Program starting..."},
    {L"NotificationTitle", L"DesktopStub"},
    {L"NotificationGenerationStarted", L"Wallpaper generation started."},
    {L"NotificationGenerationSuccess", L"Wallpaper generation completed successfully."},
    {L"NotificationGenerationFailed", L"Wallpaper generation failed."},
    {L"NotificationGenerationBusy", L"Wallpaper generation is already running."},
    {L"NotificationAlreadyRunning", L"DesktopStub is already running."},
    {L"NotificationAlreadyRunningTrayPersistent", L"DesktopStub is already running. Tray icon is enabled in the config, so it will stay visible after restart."},
    {L"NotificationAlreadyRunningTraySession", L"DesktopStub is already running. Tray icon is visible for this session only; it will be hidden again after restart because TrayIcon=0 in the config."},
    {L"NotificationSingleInstanceFailure", L"Single-instance protection failed; another copy may run."},
    {L"NotificationTrayIconHidden", L"Tray icon hidden for this session. Run this executable again to restore it."},
    {L"ManualGenerateTriggered", L"Manual generate triggered."},
    {L"LiveTileModeChanged", L"Live Tile mode changed."},
    {L"ManifestTargetChanged", L"AppxManifest target changed."},
    {L"LiveTileModeReregistrationQueued", L"[i] Queued one-time Appx re-registration because Live Tile mode changed."},
    {L"LiveTileModeReregistrationQueuedNoWallpaper", L"[!] Live Tile mode changed; one-time Appx re-registration is pending but current wallpaper could not be detected."},
    {L"StartingWallpaperGeneration", L"Starting wallpaper generation: %s"},
    {L"WallpaperSource", L"Wallpaper source: %s"},
    {L"WallpaperImageLoaded", L"[i] Wallpaper image loaded (%d x %d)."},
    {L"WallpaperImageLoadedWic", L"[i] Wallpaper image loaded with low-memory WIC decode: %lu x %lu (max long edge=%d)."},
    {L"WallpaperImageLoadedGdiWicFallback", L"[i] Wallpaper image loaded with GDI+ after low-memory WIC decode fallback: %d x %d (requested max long edge=%d)."},
    {L"WallpaperImageLoadedWicDownscaled", L"[i] Wallpaper image loaded with low-memory WIC decode: %lu x %lu -> %lu x %lu (max long edge=%d)."},
    {L"WallpaperImageLoadedWicMemoryConstrained", L"[i] Wallpaper image loaded with low-memory WIC decode: %lu x %lu -> %lu x %lu (requested %lu x %lu; memory-limited from max long edge=%d)."},
    {L"RenderModeSummary", L"[i] Render fit mode: %s"},
    {L"AssetsDirectoryReady", L"[i] Assets directory ready: %s"},
    {L"FailedLoadWallpaper", L"Failed to load wallpaper image."},
    {L"SkippingAssetDisabled", L"Skipping %s (disabled in settings)."},
    {L"SkippingStaticAssetLiveTileMode", L"Skipping %s (static manifest assets are disabled in Live Tile mode)."},
    {L"GeneratedDesktopIconAsset", L"Generated desktop icon for disabled %s"},
    {L"ActiveScales", L"[i] Active scales: %s"},
    {L"SavedAsset", L"Saved %s"},
    {L"SavedScaledAsset", L"Saved %s (scale %d%%)"},
    {L"GeneratedAssetCacheHit", L"[i] Reused cached generated assets: %s"},
    {L"GeneratedAssetCacheSaved", L"[i] Saved generated asset cache: %s"},
    {L"GeneratedAssetCacheSummary", L"[i] Generated asset cache: %s (max entries=%d)"},
    {L"GeneratedAssetPrecacheSaved", L"[i] Precached generated assets: %s"},
    {L"GeneratedAssetPrecacheSummary", L"[i] Generated asset pre-cache: %s (max files=%d)"},
    {L"FailedSaveAsset", L"Failed to save %s"},
    {L"FailedSaveScaledAsset", L"Failed to save %s (scale %d%%)"},
    {L"SavePngInvalidInput", L"[!] SavePNG skipped for %s: invalid bitmap, path, or PNG encoder."},
    {L"SavePngGdiFailure", L"[!] SavePNG GDI+ save failed for %s (status=%d)."},
    {L"SavePngReplaceFailed", L"[!] SavePNG replace failed for %s (temp=%s)."},
    {L"SavePngReplaceRetrying", L"[!] SavePNG replace attempt %d/%d failed for %s (error %lu: %s); retrying in %d ms."},
    {L"DeletedDisabledAsset", L"[i] Deleted disabled asset file: %s"},
    {L"FailedDeleteDisabledAsset", L"[!] Failed to delete disabled asset file: %s"},
    {L"ReRegisteringManifest", L"Re-registering AppxManifest due to regenerated assets."},
    {L"UpdatingLiveTile", L"Updating Live Tile from regenerated assets."},
    {L"ReRegisteringManifestForLiveTileModeChange", L"Re-registering AppxManifest once because Live Tile mode changed."},
    {L"LiveTileModeReregistrationComplete", L"[i] Live Tile mode change re-registration completed."},
    {L"AppxManifestCreated", L"[i] Created AppxManifest.xml: %s"},
    {L"AppxManifestExisting", L"[i] Using existing AppxManifest.xml: %s"},
    {L"AppxManifestRegenerated", L"[i] Regenerated AppxManifest.xml from configured defaults: %s"},
    {L"AppxManifestVersionUpdated", L"[i] Updated AppxManifest.xml package version to match DesktopStub: %s"},
    {L"AppxManifestCreateFailed", L"[!] Failed to create AppxManifest.xml: %s"},
    {L"AppxManifestRegenerateFailed", L"[!] Failed to regenerate AppxManifest.xml: %s"},
    {L"ManifestPath", L"Manifest path: %s"},
    {L"UsingComRegistration", L"Using COM Appx registration..."},
    {L"ComRegistrationUri", L"[i] COM registration URI: %s"},
    {L"ComRegistrationTimeoutDetails", L"[i] COM registration timeout=%s, cancel wait=%d ms"},
    {L"ComRegistrationHelperSummary", L"[i] COM registration isolation helper: %s"},
    {L"ComRegistrationHelperStarted", L"[i] COM registration helper started (pid=%lu)."},
    {L"ComRegistrationHelperExitCode", L"[i] COM registration helper exited with code 0x%08X."},
    {L"ComRegistrationHelperCrashed", L"[!] COM registration helper crashed or was terminated (exit code 0x%08X)."},
    {L"ComRegistrationHelperTimedOut", L"[!] COM registration helper timed out."},
    {L"ComRegistrationHelperTerminateFailed", L"[!] Failed to terminate timed-out COM registration helper (pid=%lu)."},
    {L"ComRegistrationHelperStillRunning", L"[!] COM registration helper is still running after terminate wait (pid=%lu)."},
    {L"ComRegistrationHelperTerminated", L"[i] COM registration helper terminated after timeout (pid=%lu)."},
    {L"InvalidManifestPath", L"Invalid manifest path."},
    {L"ComRegistrationSuccess", L"COM registration success."},
    {L"ComRegistrationTimedOut", L"COM registration timed out."},
    {L"ComRegistrationFailed", L"COM registration failed; falling back to PowerShell registration."},
    {L"ComRegistrationCancelStillRunning", L"COM registration is still running after cancel; PowerShell fallback skipped to avoid concurrent registration."},
    {L"ComRegistrationFallbackSkippedAfterTimeout", L"COM registration timeout is unresolved; PowerShell fallback skipped to avoid concurrent registration."},
    {L"ComRegistrationException", L"COM registration threw exception: 0x%08X"},
    {L"ComExceptionMessage", L"COM message: %s"},
    {L"LaunchingPowerShellRegistration", L"Launching PowerShell registration..."},
    {L"PowerShellCommand", L"Command: %s"},
    {L"PowerShellLaunchDetails", L"[i] PowerShell executable: %s (timeout=%s, poll=%d ms, terminate wait=%d ms)"},
    {L"PowerShellExeInvalidPath", L"PowerShellExe must be a local absolute path; using default: %s"},
    {L"PowerShellProcessStarted", L"[i] PowerShell process started (pid=%lu)."},
    {L"PowerShellTerminateRequested", L"[!] Terminating timed-out PowerShell process (pid=%lu)."},
    {L"PowerShellTerminateFailed", L"[!] Failed to terminate timed-out PowerShell process (pid=%lu)."},
    {L"PowerShellStillRunningAfterTimeout", L"[!] PowerShell process is still running after terminate wait (pid=%lu)."},
    {L"PowerShellTerminatedAfterTimeout", L"[i] PowerShell process terminated after timeout (pid=%lu)."},
    {L"PowerShellCompleted", L"PowerShell registration completed successfully."},
    {L"PowerShellTimedOut", L"PowerShell registration timed out."},
    {L"PowerShellOutputLimitExceededLog", L"PowerShell output exceeded the configured limit (pid %lu); output was truncated and the process was terminated."},
    {L"PowerShellOutputLimitExceededMessage", L"PowerShell output exceeded the configured limit and the process was terminated."},
    {L"PowerShellWaitFailedMessage", L"Waiting for PowerShell failed (Win32 error %lu)."},
    {L"PowerShellErrorSideloadDisabled", L"PowerShell error: Enable sideloading first!"},
    {L"PowerShellErrorCode", L"PowerShell registration failed with exit code 0x%08X."},
    {L"PowerShellOutputFollows", L"PowerShell output follows:"},
    {L"PowerShellRegistrationFailed", L"PowerShell registration did not complete successfully."},
    {L"AssetGenerationFinished", L"Asset generation and registration finished successfully."},
    {L"AssetGenerationLiveTileFinished", L"Asset generation and Live Tile update finished successfully."},
    {L"AssetGenerationFailed", L"Asset generation did not complete successfully."},
    {L"AppRegistrationFailed", L"App registration did not complete successfully."},
    {L"LiveTileUpdateSuccess", L"Live Tile update completed successfully."},
    {L"LiveTileUpdateFailed", L"Live Tile update did not complete successfully."},
    {L"LiveTileUpdateRequiresIdentity", L"Live Tile update requires package identity; launch through the registered package entry."},
    {L"LiveTileUpdateNoUsableAssets", L"Live Tile update failed: no valid tile assets were available."},
    {L"LiveTileUpdateException", L"Live Tile update threw exception: 0x%08X"},
    {L"LiveTileUpdateMessage", L"Live Tile message: %s"},
    {L"LiveTilePackageIdentity", L"[i] Live Tile package identity: %s"},
    {L"LiveTilePackagedHelperReportedSuccess", L"[i] Packaged Live Tile helper reported success."},
    {L"LiveTilePackagedBrokerReportedSuccess", L"[i] Packaged WinRT Live Tile broker reported success."},
    {L"LiveTilePackagedHelperNoSuccess", L"Packaged Live Tile helper did not report success after activation: %s (package=%s, pid=%lu)."},
    {L"LiveTileClearHelperNoSuccess", L"Packaged Live Tile clear helper did not report success after activation: %s (package=%s, pid=%lu)."},
    {L"LiveTileClearHelperExitFailed", L"Packaged Live Tile clear helper reported success but did not exit safely: %s (package=%s, pid=%lu, wait=%lu, error=%lu)."},
    {L"LiveTileStaticIconRefreshPending", L"[i] Live Tile static icon refresh is pending; relaunching as unpackaged desktop app first."},
    {L"LiveTileRelaunchedUnpackaged", L"[i] Relaunched unpackaged desktop instance after Live Tile mode switch."},
    {L"LiveTileRelaunchedUnpackagedDirectFallback", L"[i] Relaunched desktop instance after Live Tile mode switch using direct fallback."},
    {L"LiveTileRelaunchedPackaged", L"[i] Relaunched packaged app instance after Live Tile mode switch."},
    {L"LiveTilePackagedRelaunchSkippedPending", L"[!] Packaged relaunch skipped because Live Tile mode re-registration is still pending."},
    {L"AppxActivationRequestReceived", L"[i] AppX activation request received: %s"},
    {L"LiveTileUpdateRequiresIdentityDetails", L"Live Tile update requires package identity (GetCurrentPackageFullName failed, error=%lu)."},
    {L"LiveTileXmlEmpty", L"Live Tile XML is empty."},
    {L"LiveTileUpdateFailedHresult", L"Live Tile update failed, hresult=0x%s"},
    {L"LiveTileUpdateFailedException", L"Live Tile update failed: %s"},
    {L"LiveTileClearRequiresIdentityDetails", L"Live Tile clear requires package identity (GetCurrentPackageFullName failed, error=%lu)."},
    {L"LiveTileClearFailedHresult", L"Live Tile clear failed, hresult=0x%s"},
    {L"LiveTileClearFailedException", L"Live Tile clear failed: %s"},
    {L"LiveTileClearRequestWriteFailed", L"Failed to write the packaged Live Tile clear request: %s (error=%lu)."},
    {L"LiveTileErrorMessageSuffix", L", message=%s"},
    {L"LiveTileNoPendingXmlOrAssets", L"No pending Live Tile XML and no usable stable live-tile assets were found."},
    {L"PowerShellPackageLookupFailed", L"PowerShell package lookup failed"},
    {L"PowerShellPackageLookupNoPackage", L"PowerShell package lookup returned no package for identity name %s."},
    {L"PowerShellPackageLookupIncomplete", L"PowerShell package lookup returned incomplete package identity: %s"},
    {L"PowerShellPackageLookupFound", L"[i] PowerShell package lookup found Live Tile helper package: %s"},
    {L"LiveTilePowerShellFailureDetailsSuffix", L": %s"},
    {L"LiveTilePowerShellOutputDetailsSuffix", L"; output=%s"},
    {L"LiveTilePackageLookupFallbackFailure", L"%s PowerShell fallback: %s"},
    {L"LiveTileWinRtPackageLookupNoPackage", L"WinRT package lookup returned no package for identity name %s."},
    {L"LiveTileWinRtPackageLookupFailedHresult", L"WinRT package lookup failed, hresult=0x%s"},
    {L"LiveTileWinRtPackageLookupFailedException", L"WinRT package lookup failed: %s"},
    {L"LiveTilePackageLookupFound", L"[i] %s package lookup found Live Tile helper package: %s"},
    {L"LiveTileExistingPackageRefresh", L"[i] Win8/8.1 broker app mode is enabled; refreshing Appx registration once this process so the registered executable/manifest is current: %s"},
    {L"LiveTilePackageLookupNotFound", L"[i] Registered package for Live Tile helper was not found: %s"},
    {L"LiveTilePrepareManifestForHelperFailed", L"Failed to prepare AppxManifest.xml for Live Tile helper registration: %s (error=%lu)."},
    {L"LiveTileRegisteringManifestBroker", L"[i] Registering AppxManifest once so the packaged WinRT Live Tile broker can be activated."},
    {L"LiveTileRegisteringManifestHelper", L"[i] Registering AppxManifest once so the packaged Live Tile helper can be activated."},
    {L"LiveTileRegistrationBlockedRemoving", L"[i] Re-registration was blocked for existing development package %s; removing it and retrying once."},
    {L"LiveTileHelperRegistrationFailed", L"Live Tile helper package registration failed: %s"},
    {L"LiveTileContinueExistingPackage", L"[!] %s Continuing with the already registered package: %s"},
    {L"LiveTileHelperRegistrationVerifying", L"[i] Live Tile helper package registration completed; verifying package identity."},
    {L"LiveTileHelperPackageReady", L"[i] Registered package ready for Live Tile helper: %s"},
    {L"LiveTileHelperPackageMissingAfterRegister", L"Live Tile helper package registration completed, but the package still could not be found: %s"},
    {L"LiveTilePrepareManifestForBackgroundTaskFailed", L"Failed to prepare AppxManifest.xml for background task registration: %s (error=%lu)."},
    {L"LiveTileRegisteringBackgroundTaskManifest", L"[i] Registering AppxManifest for experimental Win8/8.1 background task helper."},
    {L"LiveTileBackgroundTaskRegistrationFailed", L"Background task helper package registration failed"},
    {L"LiveTileBackgroundTaskRegistrationVerifying", L"[i] Background task helper package registration completed; verifying package identity."},
    {L"LiveTileBackgroundTaskPackageMissingAfterRegister", L"Background task helper package registration completed, but the package could not be found: %s"},
    {L"LiveTileBackgroundAccessRequestReturned", L"[i] BackgroundExecutionManager::RequestAccessAsync returned %s (%d)."},
    {L"LiveTileBackgroundTaskRemovingPrevious", L"[i] Removing previous background task registration: %s"},
    {L"LiveTileBackgroundTaskRegistered", L"[i] Registered experimental Live Tile background task: %s -> %s"},
    {L"LiveTileBackgroundTaskRequestReturned", L"[i] ApplicationTrigger.RequestAsync returned %s (%d)."},
    {L"LiveTileBackgroundTaskRequestFailed", L"ApplicationTrigger.RequestAsync returned %s."},
    {L"LiveTileBackgroundTaskReportedSuccess", L"[i] Packaged Live Tile background task reported success."},
    {L"LiveTileBackgroundTaskNoSuccess", L"ApplicationTrigger returned %s, but the background task did not report Live Tile success."},
    {L"LiveTileBackgroundTaskFailedHresult", L"Experimental Live Tile background task path failed, hresult=0x%s"},
    {L"LiveTileBackgroundTaskFailedException", L"Experimental Live Tile background task path failed: %s"},
    {L"LiveTileBackgroundTaskSkippedUnpackaged", L"ApplicationTrigger background task path skipped: current process has no package identity."},
    {L"LiveTileBackgroundTaskUnavailable", L"[!] Experimental Win8/8.1 background task Live Tile helper unavailable; falling back: %s"},
    {L"LiveTileOopRoInitializeFailed", L"RoInitialize failed before activating Live Tile OOP server, hresult=0x%s"},
    {L"LiveTileOopActivateFailed", L"RoActivateInstance(%s) failed, hresult=0x%s"},
    {L"LiveTileOopActivated", L"[i] Packaged Live Tile OOP server activated: %s (package=%s)"},
    {L"LiveTileOopReportedSuccess", L"[i] Packaged Live Tile OOP server reported success."},
    {L"LiveTileOopNoSuccess", L"RoActivateInstance(%s) returned success, but the helper did not report Live Tile success."},
    {L"LiveTileOopActivationFailedFallback", L"[!] Packaged Live Tile OOP server activation failed; falling back to packaged broker/helper activation: %s"},
    {L"LiveTileActivationCoInitializeFailed", L"CoInitializeEx failed, hresult=0x%s"},
    {L"LiveTileActivationManagerCreateFailed", L"CoCreateInstance(IApplicationActivationManager) failed, hresult=0x%s"},
    {L"LiveTileActivateApplicationFailed", L"ActivateApplication(%s) failed, hresult=0x%s"},
    {L"LiveTileRegisteredPackageActivated", L"[i] Activated registered package application: %s (package=%s, pid=%lu)"},
    {L"LiveTilePendingXmlMirrored", L"[i] Mirrored pending Live Tile XML to package LocalState: %s"},
    {L"LiveTilePendingXmlMirrorFailed", L"[!] Failed to mirror pending Live Tile XML to package LocalState: %s (error=%lu)"},
    {L"LiveTileActivateReturnedSuccessWithHelperSuccess", L"[i] ActivateApplication(%s) returned hresult=0x%s, but the packaged helper reported Live Tile success; treating as success."},
    {L"LiveTilePendingXmlWriteFailed", L"Failed to write pending Live Tile XML: %s (error=%lu)."},
    {L"LiveTilePendingXmlWritten", L"[i] Pending Live Tile XML written for packaged Live Tile helper: %s"},
    {L"LiveTileHelperModeBroker", L"[i] Win8/8.1 Live Tile helper mode: packaged WinRT broker app."},
    {L"LiveTileHelperModeLegacy", L"[i] Win8/8.1 Live Tile helper mode: legacy activation stub."},
    {L"LiveTilePackagedBrokerActivated", L"[i] Packaged WinRT Live Tile broker activated: %s (package=%s, pid=%lu)"},
    {L"LiveTilePackagedHelperActivated", L"[i] Packaged Live Tile activation helper activated: %s (package=%s, pid=%lu)"},
    {L"LiveTileActivationFailureSummary", L"background task activation failed: %s; OOP server activation failed: %s; packaged broker/helper activation failed: %s"},
    {L"LiveTileDeferredUntilPackagedRelaunch", L"[i] Live Tile update deferred until the packaged relaunch starts with package identity."},
    {L"LiveTileRequestThroughActivationStub", L"[i] Current process is unpackaged; requesting Live Tile update through the Win8/8.1 packaged activation stub."},
    {L"PollBaselineUpdatedAfterFailedGeneration", L"[i] Poll baseline updated after failed generation attempt to avoid retrying the same wallpaper change endlessly."},
    {L"GeneratedAssetPrecacheFailed", L"[w] Generated asset pre-cache failed: %s"},
    {L"GenerationUnhandledException", L"[!] Generation worker caught an unhandled exception: %s"},
    {L"GenerationThreadStartFailed", L"[!] Failed to start generation worker thread: %s"},
    {L"PollThreadUnhandledException", L"[!] Wallpaper poll thread stopped after an unhandled exception: %s"},
    {L"PollThreadStartFailed", L"[!] Failed to start wallpaper poll thread: %s"},
    {L"UnknownException", L"unknown exception"},
    {L"SkippingRegistrationDueToAssetFailure", L"[!] Skipping Appx registration because asset generation failed."},
    {L"SkippingLiveTileUpdateDueToAssetFailure", L"[!] Skipping Live Tile update because asset generation failed."},
    {L"CreateAssetsDirectoryOperation", L"Create Assets directory"},
    {L"MissingManifestAssets", L"[!] Registration failed and manifest assets are missing or invalid: %s"},
    {L"NotificationMissingManifestAssets", L"Registration failed; one or more manifest assets are missing or invalid."},
    {L"RegistrationBlockedUnresolved", L"[!] Registration skipped because a previous registration is unresolved: %s"},
    {L"RegistrationUnresolvedMarked", L"[!] Registration marked unresolved: %s"},
    {L"RegistrationUnresolvedCleared", L"[i] Previous unresolved registration finished: %s"},
    {L"RegistrationUnresolvedExpired", L"[!] Previous unresolved registration block expired; allowing registration again: %s"},
    {L"ChangeConfirmed", L"Change confirmed; regeneration allowed after debounce."},
    {L"WallpaperAndFitChangeDetected", L"Wallpaper and fit mode change detected."},
    {L"WallpaperChangeDetected", L"Wallpaper change detected."},
    {L"WallpaperDetectionEmptyDuringPoll", L"[!] Wallpaper change ignored: wallpaper detection returned empty."},
    {L"WallpaperDetectionEmptyUsingLast", L"[!] Wallpaper detection returned empty during a fit/DPI-only change; using the last valid wallpaper path: %s"},
    {L"WallpaperDetectionMethodFailed", L"[!] Wallpaper detection method %s did not return a wallpaper path."},
    {L"WallpaperDetectionMethodReturnedInvalid", L"[!] Wallpaper detection method %s returned an unusable path: %s"},
    {L"WallpaperDetectionFallbackSelected", L"[i] Wallpaper detection fallback selected %s: %s"},
    {L"WallpaperDetectionFallbackDisabled", L"[!] Wallpaper detection fallback disabled; using %s result as-is."},
    {L"FitModeChangeDetected", L"Fit mode change detected."},
    {L"DpiScaleChangeDetected", L"DPI scale change detected."},
    {L"SingleInstanceMutexFailure", L"[!] Single-instance mutex creation failed (error %lu: %s); action=%s."},
    {L"TrayTilesTitle", L"Tiles"},
    {L"TrayBuiltInPresetsNote", L"Built-in presets add new contents and keep previous entries"},
    {L"TrayPresetWallpaperRss", L"Wallpaper with RSS headlines..."},
    {L"TrayPresetWallpaperNowPlaying", L"Wallpaper and now playing (two-item cycle)..."},
    {L"TrayCompatibilityModesNote", L"Older modes turn off tile contents; saved entries stay available"},
    {L"TrayCompatibilityModesTitle", L"Compatibility modes"},
    {L"TrayImportNowPlayingProfile", L"Import old NowPlayingTile profile (replace contents)..."},
    {L"TrayTextOnTileSizesTitle", L"Text on tile sizes"},
    {L"TrayTextFromActiveSourcesNote", L"Text comes from the active content sources"},
    {L"TrayEmptyValueLabel", L"(empty)"},
    {L"TrayRunAtStartupPackaged", L"Run at sign-in (Windows startup task)"},
    {L"TrayRunAtStartupPackagedStatus", L"Windows startup task status..."},
    {L"TrayRunAtStartupPackagedStatusTitle", L"Windows startup task"},
    {L"TileCheckSettingsTitle", L"Check tile settings"},
    {L"TileRepairSettingsHint", L"Click this tile to repair its settings."},
    {L"TileRssChooseFeedUrl", L"Choose a feed URL in this tile's settings."},
    {L"TileRssSetupTitle", L"Set up RSS"},
    {L"TileGalleryTitle", L"Photo gallery"},
    {L"TileGallerySetupHint", L"Choose a folder and gallery tiles in Photo galleries."},
    {L"SettingsWindowActionFailed", L"Settings could not complete this action. Reload before retrying."},
    {L"SettingsWindowReadFailed", L"The settings file could not be read."},
    {L"SettingsWindowAllTileContents", L"All tile contents"},
};

static bool EnsureIniStringDefaults()
{
    DesktopStubIniMutationGuard writeLock(CurrentIniWriteLockWaitMs());
    if (!writeLock.IsLocked())
    {
        QueueStartupWarning(L"[!] Failed to lock INI while applying string defaults (error " + std::to_wstring(GetLastError()) + L").");
        return false;
    }

    std::wstring iniText;
    if (!ReadIniFileForMutation(iniText))
    {
        QueueStartupWarning(L"[!] Failed to read INI while applying string defaults (error " + std::to_wstring(GetLastError()) + L").");
        return false;
    }

    bool haveText = true;
    const auto doc = ParseIniDocument(iniText);
    std::set<std::wstring> addedKeys;
    bool changed = false;

    for (const auto& d : g_stringDefaults)
    {
        const auto lowerKey = ToLowerCopy(d.key ? d.key : L"");
        if (addedKeys.count(lowerKey) != 0)
            continue;

        std::wstring value;
        if (!haveText || !ReadIniValueFromDoc(doc, L"Strings", d.key, value))
        {
            if (!WriteIniValueToText(iniText, L"Strings", d.key, d.value))
            {
                QueueStartupWarning(L"[!] Failed to update INI string default: " + std::wstring(d.key ? d.key : L""));
                return false;
            }
            addedKeys.insert(lowerKey);
            changed = true;
            haveText = true;
        }
    }

    if (changed && !WriteUtf8BomTextFile(g_iniPath, iniText))
    {
        QueueStartupWarning(L"[!] Failed to write INI string defaults (error " + std::to_wstring(GetLastError()) + L").");
        return false;
    }
    else if (changed)
    {
        std::lock_guard<std::mutex> lk(g_iniCacheMutex);
        SetIniCacheUnlocked(iniText);
    }
    return true;
}

static std::wstring BuildInitialIniTemplate()
{
    std::vector<std::wstring> lines;
    lines.push_back(L"; ============================================================");
    lines.push_back(L"; DesktopStub - Configuration");
    lines.push_back(L"; ============================================================");
    lines.push_back(L"; Keys and values are quoted so ; and # can be used literally");
    lines.push_back(L"; inside strings. Keep required printf tokens such as %s/%d.");
    lines.push_back(L"; ============================================================");
    lines.push_back(L"");
    lines.push_back(L"[Settings]");
    lines.push_back(L"; General runtime behaviour.");
    for (const auto& d : g_defaults)
    {
        if (wcscmp(d.section, L"Settings") == 0)
            lines.push_back(FormatIniAssignment(d.key, d.value));
    }
    lines.push_back(L"");
    lines.push_back(L"; WallpaperDetectionMethod options:");
    lines.push_back(L"; TranscodedImageCache, SystemParametersInfo, DesktopWallpaperCOM,");
    lines.push_back(L"; TranscodedWallpaperFile, Auto.");
    lines.push_back(L"; Live wallpaper capture support scans non-icon WorkerW desktop-host");
    lines.push_back(L"; trees and can capture a still frame internally instead of changing");
    lines.push_back(L"; the user's real wallpaper.");
    lines.push_back(L"");
    lines.push_back(L"[RssFeed]");
    lines.push_back(L"; RSS/Atom source settings. FeedUrl is required only when Settings.ContentSource=RssFeed.");
    for (const auto& d : g_defaults)
    {
        if (IEquals(d.section, L"RssFeed"))
            lines.push_back(FormatIniAssignment(d.key, d.value));
    }
    for (const wchar_t* section : {L"Content", L"Content.1", L"SMTC", L"Notes", L"Notes.Resin", L"Notes.Stamina", L"Notes.Charge", L"Discord", L"CapsBlink", L"AsusBlink", L"PrayerTimes"})
    {
        lines.push_back(L"");
        lines.push_back(L"[" + std::wstring(section) + L"]");
        lines.push_back(L"; Content entries compose backgrounds and text; see DesktopStub/README.md.");
        for (const auto& d : g_defaults)
            if (IEquals(d.section, section)) lines.push_back(FormatIniAssignment(d.key, d.value));
    }
    // Fresh installations begin with the original Desktop wallpaper use case.
    // Keep this out of g_defaults: filling missing defaults in an existing
    // legacy profile must not silently replace its source list or saved layout.
    lines.push_back(L"");
    lines.push_back(L"[Tiles]");
    lines.push_back(FormatIniAssignment(L"SchemaVersion",L"1"));
    lines.push_back(FormatIniAssignment(L"Instances",L"desktop"));
    lines.push_back(L"");
    lines.push_back(L"[Tile.desktop]");
    lines.push_back(FormatIniAssignment(L"Type",L"Wallpaper"));
    lines.push_back(FormatIniAssignment(L"Name",L"Desktop"));
    lines.push_back(FormatIniAssignment(L"Primary",L"1"));
    lines.push_back(FormatIniAssignment(L"Content.Background",L"Wallpaper"));
    lines.push_back(FormatIniAssignment(L"Delivery.Mode",L"Registration"));
    lines.push_back(FormatIniAssignment(L"Delivery.PrimaryRegistration",L"Main"));
    lines.push_back(FormatIniAssignment(L"Branding",L"NameAndLogo"));
    lines.push_back(L"");
    lines.push_back(L"[PowerShellErrorMessages]");
    lines.push_back(L"; Optional HRESULT/error-code matches for PowerShell registration failures.");
    lines.push_back(L"; Add lines like \"0x80070002\" = \"Readable reason\".");
    lines.push_back(L"; Delete an entry, or set its value empty, to stop using that special case.");
    for (const auto& d : g_powerShellErrorMessageDefaults)
        lines.push_back(FormatIniAssignment(d.key, d.value));
    lines.push_back(L"");
    lines.push_back(L"[CommandLineHelp]");
    lines.push_back(L"; Template for --help output. Use \\r\\n for line breaks.");
    lines.push_back(L"; Supported placeholders: {exe}, {iniExampleName}.");
    for (const auto& d : g_commandLineHelpDefaults)
        lines.push_back(FormatIniAssignment(d.key, d.value));
    lines.push_back(L"");
    lines.push_back(L"[Assets]");
    lines.push_back(L"; Toggle which AppX tile/logo assets are generated.");
    for (const auto& d : g_defaults)
    {
        if (wcscmp(d.section, L"Assets") == 0)
            lines.push_back(FormatIniAssignment(d.key, d.value));
    }
    lines.push_back(L"");
    lines.push_back(L"[TileText]");
    lines.push_back(L"; Optional text overlay for tiles. Live Tile mode uses XML text; static mode bakes the text into generated PNG assets.");
    for (const auto& d : g_defaults)
    {
        if (wcscmp(d.section, L"TileText") == 0)
            lines.push_back(FormatIniAssignment(d.key, d.value));
    }
    lines.push_back(L"");
    lines.push_back(L"[Strings]");
    lines.push_back(L"; User-visible strings. Keep format tokens unchanged.");
    for (const auto& d : g_stringDefaults)
        lines.push_back(FormatIniAssignment(d.key, d.value));

    return JoinLines(lines) + L"\r\n";
}

// Success and creation are separate: an existing readable file is a successful
// no-op, whereas a read/lock/write failure must reach offline command callers.
static bool TryEnsureInitialIniTemplate(bool& created)
{
    created = false;
    DesktopStubIniMutationGuard writeLock(CurrentIniWriteLockWaitMs());
    if (!writeLock.IsLocked())
        return false;

    std::vector<BYTE> bytes;
    DWORD attrs = GetFileAttributesW(g_iniPath.c_str());
    if (attrs != INVALID_FILE_ATTRIBUTES)
    {
        if ((attrs & FILE_ATTRIBUTE_DIRECTORY) != 0)
        {
            SetLastError(ERROR_ACCESS_DENIED);
            return false;
        }

        if (!ReadWholeFileBytes(g_iniPath, bytes))
            return false;
        if (!bytes.empty())
            return true;
    }
    else
    {
        DWORD err = GetLastError();
        if (!IsMissingFileError(err))
        {
            SetLastError(err);
            return false;
        }
    }

    std::wstring text = BuildInitialIniTemplate();
    if (!WriteUtf8BomTextFile(g_iniPath, text))
        return false;

    {
        std::lock_guard<std::mutex> lk(g_iniCacheMutex);
        SetIniCacheUnlocked(text);
    }
    created = true;
    return true;
}

// Preserve the resident startup callers' "new file created" notification.
static bool EnsureInitialIniTemplate()
{
    bool created = false;
    TryEnsureInitialIniTemplate(created);
    return created;
}

static void UpgradeStringDefaultIfUnmodified(const wchar_t* key, const wchar_t* oldValue, const wchar_t* newValue)
{
    std::wstring current = IniReadS(L"Strings", key, L"");
    if (current == oldValue && !IniWrite(L"Strings", key, newValue))
        return;
}

static void UpgradeCommandLineHelpDefaultIfUnmodified()
{
    struct ManagedHelpTemplateFingerprint
    {
        size_t length;
        const wchar_t* hash;
    };

    static constexpr ManagedHelpTemplateFingerprint managedDefaults[] = {
        {8096, L"ce47473f6c8921e3"},
        {6040, L"775f1ff3c40747f0"},
        {6271, L"d1a1d116fb1b5ba7"},
        {6366, L"d895e53d6fd772c1"},
    };

    std::wstring current = IniReadS(COMMAND_LINE_HELP_SECTION, COMMAND_LINE_HELP_TEMPLATE_KEY, L"");
    if (current.empty() || current == g_commandLineHelpDefaults[0].value)
        return;

    std::wstring beforePresetFlags = g_commandLineHelpDefaults[0].value;
    const auto newFlags = beforePresetFlags.find(DESKTOPSTUB_PRESET_HELP_LINES);
    if (newFlags != std::wstring::npos) {
        beforePresetFlags.erase(newFlags, std::wstring(DESKTOPSTUB_PRESET_HELP_LINES).size());
        if (current == beforePresetFlags) {
            IniWrite(COMMAND_LINE_HELP_SECTION, COMMAND_LINE_HELP_TEMPLATE_KEY, g_commandLineHelpDefaults[0].value);
            return;
        }
    }

    std::wstring previousPresetHelp = beforePresetFlags;
    const std::wstring newPresetHelp = L"Select a legacy preset; disable layered content but keep its entries.";
    const auto presetHelpPosition = previousPresetHelp.find(newPresetHelp);
    if (presetHelpPosition != std::wstring::npos)
    {
        previousPresetHelp.replace(presetHelpPosition, newPresetHelp.size(), L"Select and save the startup content source.");
        if (current == previousPresetHelp)
        {
            IniWrite(COMMAND_LINE_HELP_SECTION, COMMAND_LINE_HELP_TEMPLATE_KEY, g_commandLineHelpDefaults[0].value);
            return;
        }
    }

    std::wstring hash = aip::StableHashHex64(current, false);
    for (const auto& managedDefault : managedDefaults)
    {
        if (current.size() == managedDefault.length && hash == managedDefault.hash)
        {
            IniWrite(COMMAND_LINE_HELP_SECTION, COMMAND_LINE_HELP_TEMPLATE_KEY, g_commandLineHelpDefaults[0].value);
            return;
        }
    }
}

static void RepairBrokenPowerShellOutputTruncatedDefault()
{
    DesktopStubIniMutationGuard writeLock(CurrentIniWriteLockWaitMs());
    if (!writeLock.IsLocked())
        return;

    std::wstring iniText;
    if (!ReadIniFileForMutation(iniText))
        return;

    std::vector<std::wstring> lines = SplitLines(iniText);
    if (!lines.empty())
        StripLeadingBom(lines[0]);

    bool inStrings = false;
    bool changed = false;
    const std::wstring repaired = FormatIniAssignment(
        L"PowerShellOutputTruncated",
        L"[i] Output truncated for display; see the log for the full output (%d characters hidden).");

    for (size_t i = 0; i < lines.size(); ++i)
    {
        std::wstring trimmed = TrimCopy(lines[i]);
        if (trimmed.empty() || trimmed.front() == L';' || trimmed.front() == L'#')
            continue;

        std::wstring sectionName;
        if (TryParseIniSectionHeader(lines[i], sectionName))
        {
            inStrings = IEquals(sectionName, L"Strings");
            continue;
        }

        if (!inStrings)
            continue;

        size_t eq = lines[i].find(L'=');
        if (eq == std::wstring::npos)
            continue;

        std::wstring key = ParseIniName(lines[i].substr(0, eq));
        if (!IEquals(key, L"PowerShellOutputTruncated"))
            continue;

        if (TrimCopy(lines[i].substr(eq + 1)) != L"\"")
            break;

        lines[i] = repaired;
        changed = true;

        size_t j = i + 1;
        if (j < lines.size() && TrimCopy(lines[j]).empty())
            lines.erase(lines.begin() + static_cast<std::vector<std::wstring>::difference_type>(j));
        if (j < lines.size() && lines[j].find(L"[i] Output truncated for display;") != std::wstring::npos)
            lines.erase(lines.begin() + static_cast<std::vector<std::wstring>::difference_type>(j));
        if (j < lines.size() && lines[j].find(L"characters hidden).\"") != std::wstring::npos)
            lines.erase(lines.begin() + static_cast<std::vector<std::wstring>::difference_type>(j));
        break;
    }

    if (!changed)
        return;

    TrimTrailingEmptyLines(lines);
    std::wstring text = JoinLines(lines);
    if (!text.empty())
        text += L"\r\n";
    if (!WriteUtf8BomTextFile(g_iniPath, text))
        return;

    std::lock_guard<std::mutex> lk(g_iniCacheMutex);
    SetIniCacheUnlocked(text);
}


static void UpgradePowerShellExeDefault()
{
    const wchar_t* legacyDefault = L"C:\\Windows\\System32\\WindowsPowerShell\\v1.0\\powershell.exe";
    std::wstring current = TrimCopy(IniReadS(L"Settings", L"PowerShellExe", L""));
    if (IEquals(current, legacyDefault) && !IniWrite(L"Settings", L"PowerShellExe", L""))
        return;
}

static void UpgradeRenamedStringDefaults()
{
    UpgradeStringDefaultIfUnmodified(L"TrayQuickLayoutsTitle", L"Quick layouts", L"Presets and imports");
    UpgradeStringDefaultIfUnmodified(L"GenerateNow", L"Generate now", L"Update tile now");
    UpgradeStringDefaultIfUnmodified(L"ShowMenuAsDropdown", L"Show menu as dropdown", L"Group settings into submenus");
    UpgradeStringDefaultIfUnmodified(L"GeneralTitle", L"General:", L"Application:");
    UpgradeStringDefaultIfUnmodified(L"AppearanceAssetsTitle", L"Appearance && assets:", L"Tile display:");
    UpgradeStringDefaultIfUnmodified(L"TileTextTitle", L"Windows tile text", L"Default text (without tile contents)");
    UpgradeStringDefaultIfUnmodified(L"LiveTileModeEnabled", L"Enabled", L"Live Tile updates");
    UpgradeStringDefaultIfUnmodified(L"LiveTileModeDisabled", L"Disabled", L"Static tile updates");
    UpgradeStringDefaultIfUnmodified(L"ContentPresetSwitchPrompt",
        L"Switching to a legacy preset turns off layered content. Numbered entries stay saved and can be re-enabled later. The RSS preset uses wallpaper as its background; the selected text layout determines whether it remains visible.",
        L"Applying a quick layout turns off tile contents. Numbered entries stay saved and can be re-enabled later. RSS uses wallpaper as its background; the selected text display determines whether it remains visible.");
    UpgradeStringDefaultIfUnmodified(L"ContentSourceWallpaper", L"Wallpaper", L"Wallpaper only");
    UpgradeStringDefaultIfUnmodified(L"ContentSourceRssFeed", L"RSS / Atom feed", L"RSS / Atom over wallpaper");
    UpgradeStringDefaultIfUnmodified(L"RunAtStartup", L"Run at startup", L"Run at sign-in (Startup folder)");
    RepairBrokenPowerShellOutputTruncatedDefault();
    UpgradeCommandLineHelpDefaultIfUnmodified();
    UpgradeStringDefaultIfUnmodified(L"UsePowerShell", L"Use PowerShell", L"PowerShell only");
    UpgradeStringDefaultIfUnmodified(L"TrayIcon", L"Tray Icon", L"Tray Icon (this session)");
    UpgradeStringDefaultIfUnmodified(L"ExperimentalLiveTileUpdate", L"Experimental Live Tile update", L"Live Tile update mode");
    UpgradeStringDefaultIfUnmodified(L"LiveTileUpdateSummary", L"[i] Experimental Live Tile update: %s", L"[i] Live Tile update mode: %s");
    UpgradeStringDefaultIfUnmodified(L"LiveTileRelaunchOnSwitch", L"Relaunch on switch", L"Relaunch when runtime mismatches");
    UpgradeStringDefaultIfUnmodified(L"LiveTileRelaunchToPackagedQueued", L"[i] Live Tile mode changed; relaunching through the registered package entry.", L"[i] Live Tile runtime mismatch detected; relaunching through the registered package entry.");
    UpgradeStringDefaultIfUnmodified(L"LiveTileRelaunchToUnpackagedQueued", L"[i] Live Tile mode changed; relaunching as unpackaged desktop app.", L"[i] Live Tile runtime mismatch detected; relaunching as unpackaged desktop app.");
    UpgradeStringDefaultIfUnmodified(L"MissingManifestAssets", L"[!] Registration failed and manifest assets are missing: %s", L"[!] Registration failed and manifest assets are missing or invalid: %s");
    UpgradeStringDefaultIfUnmodified(L"NotificationMissingManifestAssets", L"Registration failed because one or more manifest assets are missing.", L"Registration failed; one or more manifest assets are missing or invalid.");
    UpgradeStringDefaultIfUnmodified(L"NotificationMissingManifestAssets", L"Registration failed because one or more manifest assets are missing or invalid.", L"Registration failed; one or more manifest assets are missing or invalid.");
    UpgradeStringDefaultIfUnmodified(L"PowerShellOutputTruncated", L"\"", L"[i] Output truncated for display; see the log for the full output (%d characters hidden).");
    UpgradeStringDefaultIfUnmodified(L"PowerShellOutputTruncated", L"\r\n\r\n[i] Output truncated for display; see the log for the full output (%d characters hidden).", L"[i] Output truncated for display; see the log for the full output (%d characters hidden).");
    UpgradeStringDefaultIfUnmodified(L"ComRegistrationTimeoutMsLabel", L"COM registration timeout: %d ms", L"COM registration timeout: %s");
    UpgradeStringDefaultIfUnmodified(L"PowerShellTimeoutMsLabel", L"PowerShell timeout: %d ms", L"PowerShell timeout: %s");
    UpgradeStringDefaultIfUnmodified(L"ComRegistrationTimeoutDetails", L"[i] COM registration timeout=%d ms, cancel wait=%d ms", L"[i] COM registration timeout=%s, cancel wait=%d ms");
    UpgradeStringDefaultIfUnmodified(L"PowerShellLaunchDetails", L"[i] PowerShell executable: %s (timeout=%d ms, poll=%d ms, terminate wait=%d ms)", L"[i] PowerShell executable: %s (timeout=%s, poll=%d ms, terminate wait=%d ms)");
    UpgradeStringDefaultIfUnmodified(L"StartingWallpaperGeneration", L"Starting wallpaper generation due to %s.", L"Starting wallpaper generation: %s");
    UpgradeStringDefaultIfUnmodified(L"DesktopHostSetup",L"Set up Desktop tile...",L"Set up main Live Tile host...");
    UpgradeStringDefaultIfUnmodified(L"DesktopHostSetup",L"Set up main Live Tile host...",L"Prepare Live Tile support (keep tile delivery)...");
    UpgradeStringDefaultIfUnmodified(L"AppxManifestRegenerated", L"[i] Regenerated AppxManifest.xml from built-in defaults: %s", L"[i] Regenerated AppxManifest.xml from configured defaults: %s");
    UpgradeStringDefaultIfUnmodified(L"ManifestSourceGenerated", L"generated from INI if missing", L"generated from configured defaults if missing");
    UpgradeStringDefaultIfUnmodified(L"ManifestSourceGenerated", L"generated from built-in defaults if missing", L"generated from configured defaults if missing");
    UpgradeStringDefaultIfUnmodified(L"ManifestRegenerateNow", L"Regenerate AppxManifest.xml from built-in defaults", L"Regenerate AppxManifest.xml from config");
    UpgradeStringDefaultIfUnmodified(L"WallpaperImageLoadedWic", L"[i] Wallpaper image loaded with WIC: %lu x %lu.", L"[i] Wallpaper image loaded with low-memory WIC decode: %lu x %lu (max long edge=%d).");
    UpgradeStringDefaultIfUnmodified(L"GoogleCalendarClientConnected",L"Google account connected. Refresh the calendar list or choose a calendar.",L"Google account connected. Refresh the list, then choose All calendars or one calendar.");
    UpgradeStringDefaultIfUnmodified(L"GoogleCalendarChoose",L"Choose a calendar and click Use selected calendar. Each Calendar tile can select its own account and calendar.",L"Choose All calendars to combine upcoming events from every readable calendar, or select one calendar. Click Use selected calendars to save this tile's choice.");
    UpgradeStringDefaultIfUnmodified(L"GoogleCalendarSelectFirst",L"Select a calendar from the list first.",L"Select All calendars or one calendar from the list first.");
    UpgradeStringDefaultIfUnmodified(L"GoogleCalendarSelectedTitle",L"Calendar selected",L"Calendars selected");
    UpgradeStringDefaultIfUnmodified(L"GoogleCalendarSetupInstructions",L"Import the credentials JSON for your Google Cloud Desktop app, then connect in your default browser. Only read-only Calendar access is requested; DesktopStub never asks for your Google password.",L"Import your Google Cloud Desktop app credentials, then connect in your browser. Choose All calendars to combine upcoming events or select one calendar. Access is read-only; DesktopStub never asks for your Google password.");
    UpgradeStringDefaultIfUnmodified(L"GoogleCalendarUseButton",L"Use selected calendar",L"Use selected calendars");
    UpgradePowerShellExeDefault();
    UpgradeStringDefaultIfUnmodified(L"GoogleCalendarWindowSuffix",L" \u00e2\u20ac\u201d Google Calendar",L" \u2014 Google Calendar");
    UpgradeStringDefaultIfUnmodified(L"TileOption_Mail.UnreadOnly",L"Show only unread Inbox messages (non-native)",L"Show only unread Inbox messages");
    UpgradeStringDefaultIfUnmodified(L"TileOption_Mail.BadgeEnabled",L"Show unread count badge (non-native)",L"Show unread count badge");
}

