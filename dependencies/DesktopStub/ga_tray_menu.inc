// Construction is separate from resident Startup reconciliation and popup tracking,
// so tests can inspect the complete menu without changing live system state.
static void PopulateDesktopStubTrayMenu(HMENU m, bool showMenuAsDropdown, bool startupInstalled)
{
    {std::lock_guard<std::mutex> lock(g_menuWordingMutex);g_menuWordingDefaults.clear();}
    auto addTo = [&](HMENU target, UINT id, const std::wstring& t, bool chk=false, bool en=true){
        if (g_hideDisabled && !en)
            return;
        if (!aip::AppendTrayMenuItem(target, id, t, chk, en))
            LogWin32Failure(L"AppendMenuW");
    };

    aip::TraySectionLayout sectionLayout(m, showMenuAsDropdown);
    std::vector<HMENU> categoryMenus;
    std::set<std::wstring> categoryHeaders;
    auto beginSection = [&](const std::wstring& title) -> HMENU {
        bool created = false;
        const auto heading = aip::TrayMenuTitle(title) + L":";
        HMENU section = sectionLayout.Begin(showMenuAsDropdown ? title : heading, &created);
        if(showMenuAsDropdown) categoryMenus.push_back(section); else categoryHeaders.insert(heading);
        if (!created)
            LogWin32Failure(showMenuAsDropdown ? L"CreatePopupMenu(section)" : L"AppendMenuW(section)");
        return section;
    };

    auto endSection = [&](HMENU target, const std::wstring& title) {
        if (!sectionLayout.End(target, title) &&
            (!showMenuAsDropdown || (target != nullptr && target != m)))
            LogWin32Failure(L"AppendMenuW(section)");
    };

    auto beginNestedMenu = [&](HMENU parent, const wchar_t* logName) -> HMENU {
        HMENU fallback = parent ? parent : m;
        HMENU submenu = aip::BeginTrayNestedMenu(fallback);
        if (submenu == fallback)
        {
            LogWin32Failure(logName);
            return fallback;
        }
        return submenu;
    };

    auto endNestedMenu = [&](HMENU parent, HMENU child, const std::wstring& title) {
        if (!parent || !child)
            return;
        bool fallback = child == parent;
        if (!aip::EndTrayNestedMenu(parent, child, title) && !fallback)
            LogWin32Failure(L"AppendMenuW");
    };

    std::wstring versionLine = FormatWide(g_ui.versionLabel.c_str(), DesktopStubVersionDisplayText().c_str());
    aip::AppendTrayMenuItem(m,ID_DESKTOPSTUB_SETTINGS_WINDOW,IniReadS(L"Strings",L"DesktopSettingsWindow",L"Settings..."),false,true);
    SetMenuDefaultItem(m, ID_DESKTOPSTUB_SETTINGS_WINDOW, FALSE);
    if (!aip::AppendBaselineTrayMenuHeader(
            m,
            ID_SHOW_MENU_DROPDOWN,
            g_ui.showMenuAsDropdown,
            showMenuAsDropdown,
            ID_GENERATE_NOW,
            g_ui.generateNow,
            versionLine))
    {
        LogWin32Failure(L"AppendBaselineTrayMenuHeader");
    }

    if (TileInstanceModeRequested()) {
        HMENU tilesMenu = beginSection(SecondaryTileUiString(L"TileInstancesTitle", L"Tiles"));
        AppendTileInstancesMenu(tilesMenu);
        if(IniReadI(L"QuickActions",L"Enabled",0)!=0)AppendQuickActionsMenu(tilesMenu);
        aip::gallery::Configuration galleryMenuConfiguration;std::wstring galleryMenuError;
        if(!ReadGalleryConfiguration(galleryMenuConfiguration,galleryMenuError)||!galleryMenuConfiguration.groupId.empty()||GalleryTransactionPending(GalleryProfilePath()))AppendGalleryTilesMenu(tilesMenu);
        endSection(tilesMenu, SecondaryTileUiString(L"TileInstancesTitle", L"Tiles"));
        HMENU pluginsMenu = beginSection(SecondaryTileUiString(L"TilePluginsTitle", L"Plugins"));
        AppendTileInstancePluginsMenu(pluginsMenu);
        endSection(pluginsMenu, SecondaryTileUiString(L"TilePluginsTitle", L"Plugins"));
    } else {
    const auto& contentsTitle = g_ui.trayContentsTitle;
    const auto& sourcesTitle = g_ui.traySourcesTitle;
    const auto& updatesTitle = g_ui.trayUpdatesTitle;
    const auto tilesTitle = IniReadS(L"Strings", L"TrayTilesTitle", L"Tiles");
    HMENU secondaryTilesMenu = beginSection(tilesTitle);
    AppendSecondaryTilesMenu(secondaryTilesMenu);
    AppendQuickActionsMenu(secondaryTilesMenu);
    AppendGalleryTilesMenu(secondaryTilesMenu);
    endSection(secondaryTilesMenu, tilesTitle);
    HMENU contentSourceMenu = beginSection(contentsTitle);
    AppendContentEngineMenu(contentSourceMenu, ContentMenuPart::Contents);
    HMENU quickLayoutsMenu = beginNestedMenu(contentSourceMenu, L"CreatePopupMenu(Presets and imports)");
    AppendMenuChecked(quickLayoutsMenu, MF_STRING | MF_DISABLED, 0, IniReadS(L"Strings", L"TrayBuiltInPresetsNote", L"Built-in presets add new contents and keep previous entries").c_str());
    addTo(quickLayoutsMenu, ID_CONTENT_BUILTIN_PRESET, aip::content::WallpaperPreset().label);
    addTo(quickLayoutsMenu, ID_CONTENT_BUILTIN_PRESET + 1, IniReadS(L"Strings", L"TrayPresetWallpaperRss", L"Wallpaper with RSS headlines..."));
    addTo(quickLayoutsMenu, ID_CONTENT_BUILTIN_PRESET + 2, IniReadS(L"Strings", L"TrayPresetWallpaperNowPlaying", L"Wallpaper and now playing (two-item cycle)..."));
    aip::AppendMenuSeparator(quickLayoutsMenu);
    HMENU compatibilityPresetsMenu = beginNestedMenu(quickLayoutsMenu, L"CreatePopupMenu(Compatibility presets)");
    AppendMenuChecked(compatibilityPresetsMenu, MF_STRING | MF_DISABLED, 0, IniReadS(L"Strings", L"TrayCompatibilityModesNote", L"Older modes turn off tile contents; saved entries stay available").c_str());
    ContentSource configuredContentSource = ParseContentSourceValue(
        IniReadS(L"Settings", L"ContentSource", L"Wallpaper"),
        static_cast<ContentSource>(-1));
    bool layeredContent = false;
    aip::content::ParseBool(IniReadS(L"Content", L"Enabled", L"0"), layeredContent);
    addTo(
        compatibilityPresetsMenu,
        ID_CONTENT_SOURCE_WALLPAPER,
        g_ui.contentSourceWallpaper,
        !layeredContent && configuredContentSource == ContentSource::Wallpaper);
    addTo(
        compatibilityPresetsMenu,
        ID_CONTENT_SOURCE_RSS_FEED,
        g_ui.contentSourceRssFeed,
        !layeredContent && configuredContentSource == ContentSource::RssFeed);

    endNestedMenu(quickLayoutsMenu, compatibilityPresetsMenu, IniReadS(L"Strings", L"TrayCompatibilityModesTitle", L"Compatibility modes"));
    aip::AppendMenuSeparator(quickLayoutsMenu);
    addTo(quickLayoutsMenu, ID_CONTENT_NOW_PLAYING_IMPORT, IniReadS(L"Strings", L"TrayImportNowPlayingProfile", L"Import old NowPlayingTile profile (replace contents)..."));
    endNestedMenu(contentSourceMenu, quickLayoutsMenu, g_ui.trayQuickLayoutsTitle);
    endSection(contentSourceMenu, contentsTitle);

    HMENU sourcesMenu = beginSection(sourcesTitle);
    HMENU wallpaperMenu = beginNestedMenu(sourcesMenu, L"CreatePopupMenu(Wallpaper source)");
    HMENU fittingMenu = beginNestedMenu(wallpaperMenu, L"CreatePopupMenu(Wallpaper fitting)");
    addTo(fittingMenu, ID_DISABLE_FIT, g_ui.disableFitting.c_str(), g_disableFitting);
    addTo(fittingMenu, ID_LISTEN_FIT, g_ui.listenFit.c_str(), g_listenFit, !g_disableFitting);
    FitMode mode = g_disableFitting ? FitMode::Fill : GetWallpaperFit();
    std::wstring fitLine;
    if (g_disableFitting)
        fitLine = g_ui.fitModeForced;
    else {
        fitLine = g_ui.fitModePrefix;
        fitLine += FitModeToString(mode);
    }
    AppendMenuChecked(fittingMenu, MF_STRING | MF_DISABLED, 0, fitLine.c_str());
    endNestedMenu(wallpaperMenu, fittingMenu, g_ui.wallpaperFittingTitle);

    HMENU methodsMenu = beginNestedMenu(wallpaperMenu, L"CreatePopupMenu(Wallpaper detection)");
    WallpaperDetectionMethod wallpaperMethod = CurrentWallpaperDetectionMethod();
    addTo(methodsMenu, ID_WP_METHOD_TRANSCODED_CACHE, WallpaperDetectionMethodName(WallpaperDetectionMethod::TranscodedImageCache), wallpaperMethod == WallpaperDetectionMethod::TranscodedImageCache);
    addTo(methodsMenu, ID_WP_METHOD_SYSTEM_PARAMETERS, WallpaperDetectionMethodName(WallpaperDetectionMethod::SystemParametersInfo), wallpaperMethod == WallpaperDetectionMethod::SystemParametersInfo);
    addTo(methodsMenu, ID_WP_METHOD_DESKTOP_WALLPAPER_COM, WallpaperDetectionMethodName(WallpaperDetectionMethod::DesktopWallpaperCOM), wallpaperMethod == WallpaperDetectionMethod::DesktopWallpaperCOM);
    addTo(methodsMenu, ID_WP_METHOD_TRANSCODED_WALLPAPER_FILE, WallpaperDetectionMethodName(WallpaperDetectionMethod::TranscodedWallpaperFile), wallpaperMethod == WallpaperDetectionMethod::TranscodedWallpaperFile);
    addTo(methodsMenu, ID_WP_METHOD_AUTO, WallpaperDetectionMethodName(WallpaperDetectionMethod::Auto), wallpaperMethod == WallpaperDetectionMethod::Auto);
    addTo(methodsMenu, ID_WP_METHOD_FALLBACK, g_ui.wallpaperDetectionFallback.c_str(), g_wallpaperDetectionFallbackOnInvalid);
    std::wstring wallpaperDetectionLine = FormatWide(g_ui.wallpaperDetectionMethodLabel.c_str(), WallpaperDetectionMethodName(wallpaperMethod));
    AppendMenuChecked(methodsMenu, MF_STRING | MF_DISABLED, 0, wallpaperDetectionLine.c_str());
    endNestedMenu(wallpaperMenu, methodsMenu, g_ui.wallpaperDetectionTitle);

    HMENU wallpaperDecodeMenu = beginNestedMenu(wallpaperMenu, L"CreatePopupMenu(Wallpaper decode)");
    bool wallpaperDecodeLowMemory = IniReadI(L"Settings", L"WallpaperDecodeLowMemory", 1) != 0;
    int wallpaperDecodeMaxLongEdge = IniReadClampedI(L"Settings", L"WallpaperDecodeMaxLongEdge", 0, 0, 32768);
    std::wstring wallpaperDecodeMaxLongEdgeText = WallpaperDecodeMaxLongEdgeDisplayText(wallpaperDecodeMaxLongEdge);
    std::wstring wallpaperDecodeMaxLongEdgeLine = FormatWide(g_ui.wallpaperDecodeMaxLongEdgeLabel.c_str(), wallpaperDecodeMaxLongEdgeText.c_str());
    addTo(wallpaperDecodeMenu, ID_WALLPAPER_DECODE_LOW_MEMORY, g_ui.wallpaperDecodeLowMemory.c_str(), wallpaperDecodeLowMemory);
    addTo(wallpaperDecodeMenu, ID_WALLPAPER_DECODE_MAX_LONG_EDGE, wallpaperDecodeMaxLongEdgeLine);
    endNestedMenu(wallpaperMenu, wallpaperDecodeMenu, g_ui.wallpaperDecodeTitle);

    HMENU liveWallpaperMenu = beginNestedMenu(wallpaperMenu, L"CreatePopupMenu(Live Wallpaper Detection)");
    {
        bool liveWallpaperCapture = IniReadI(L"Settings", L"LiveWallpaperCapture", 0) != 0;
        bool liveWallpaperCaptureScreenFallback = IniReadI(L"Settings", L"LiveWallpaperCaptureScreenFallback", 0) != 0;
        int liveWallpaperCaptureDelayMs = IniReadClampedI(L"Settings", L"LiveWallpaperCaptureDelayMs", 2500, 0, 30000);
        int liveWallpaperCaptureRefreshMs = IniReadClampedI(L"Settings", L"LiveWallpaperCaptureRefreshMs", 10000, 0, 3600000);
        int liveWallpaperCaptureStartupRefreshMs = IniReadClampedI(L"Settings", L"LiveWallpaperCaptureStartupRefreshMs", 1000, 0, 3600000);
        int liveWallpaperCaptureStartupRefreshDurationMs = IniReadClampedI(L"Settings", L"LiveWallpaperCaptureStartupRefreshDurationMs", 0, 0, 3600000);
        std::wstring liveWallpaperCaptureDelayLine = FormatWide(g_ui.liveWallpaperCaptureDelayMsLabel.c_str(), liveWallpaperCaptureDelayMs);
        std::wstring liveWallpaperCaptureRefreshLine = FormatWide(g_ui.liveWallpaperCaptureRefreshMsLabel.c_str(), LiveWallpaperRefreshDisplayText(liveWallpaperCaptureRefreshMs).c_str());
        std::wstring liveWallpaperCaptureStartupRefreshLine = FormatWide(g_ui.liveWallpaperCaptureStartupRefreshMsLabel.c_str(), LiveWallpaperOffDisplayText(liveWallpaperCaptureStartupRefreshMs).c_str());
        std::wstring liveWallpaperCaptureStartupRefreshDurationLine = FormatWide(g_ui.liveWallpaperCaptureStartupRefreshDurationMsLabel.c_str(), LiveWallpaperOffDisplayText(liveWallpaperCaptureStartupRefreshDurationMs).c_str());
        addTo(liveWallpaperMenu, ID_LIVE_WALLPAPER_CAPTURE, g_ui.liveWallpaperCapture.c_str(), liveWallpaperCapture);
        addTo(liveWallpaperMenu, ID_LIVE_WALLPAPER_CAPTURE_SCREEN_FALLBACK, g_ui.liveWallpaperCaptureScreenFallback.c_str(), liveWallpaperCaptureScreenFallback, liveWallpaperCapture);
        addTo(liveWallpaperMenu, ID_LIVE_WALLPAPER_CAPTURE_DELAY, liveWallpaperCaptureDelayLine.c_str(), false, liveWallpaperCapture);
        addTo(liveWallpaperMenu, ID_LIVE_WALLPAPER_CAPTURE_REFRESH, liveWallpaperCaptureRefreshLine.c_str(), false, liveWallpaperCapture);
        addTo(liveWallpaperMenu, ID_LIVE_WALLPAPER_CAPTURE_STARTUP_REFRESH, liveWallpaperCaptureStartupRefreshLine.c_str(), false, liveWallpaperCapture);
        addTo(liveWallpaperMenu, ID_LIVE_WALLPAPER_CAPTURE_STARTUP_REFRESH_DURATION, liveWallpaperCaptureStartupRefreshDurationLine.c_str(), false, liveWallpaperCapture);
    }
    endNestedMenu(wallpaperMenu, liveWallpaperMenu, g_ui.liveWallpaperCaptureTitle);
    endNestedMenu(sourcesMenu, wallpaperMenu, g_ui.wallpaperTitle);

    HMENU rssFeedMenu = beginNestedMenu(
        sourcesMenu,
        L"CreatePopupMenu(RSS feed settings)");
    std::wstring rssFeedUrlLine = FormatWide(
        g_ui.rssFeedUrlLabel.c_str(),
        TraySettingDisplayValue(
            IniReadS(L"RssFeed", L"FeedUrl", L"")).c_str());
    std::wstring rssFeedUserAgentLine = FormatWide(
        g_ui.rssFeedUserAgentLabel.c_str(),
        TraySettingDisplayValue(
            IniReadS(
                L"RssFeed",
                L"UserAgent",
                L"Mozilla/5.0 (Windows NT; DesktopStub RSS Live Tile)")).c_str());
    std::wstring rssFeedUpdateIntervalLine = FormatWide(
        g_ui.rssFeedUpdateIntervalLabel.c_str(),
        IniReadClampedI(L"RssFeed", L"UpdateIntervalSeconds", 900, 60, 86400));
    std::wstring rssFeedMaxItemsLine = FormatWide(
        g_ui.rssFeedMaxItemsLabel.c_str(),
        IniReadClampedI(L"RssFeed", L"MaxItems", 5, 1, 20));
    std::wstring rssFeedHttpTimeoutLine = FormatWide(
        g_ui.rssFeedHttpTimeoutLabel.c_str(),
        IniReadClampedI(L"RssFeed", L"HttpTimeoutSeconds", 20, 5, 120));
    std::wstring rssFeedMaxFeedBytesLine = FormatWide(
        g_ui.rssFeedMaxFeedBytesLabel.c_str(),
        IniReadClampedI(
            L"RssFeed",
            L"MaxFeedBytes",
            2 * 1024 * 1024,
            64 * 1024,
            16 * 1024 * 1024));
    addTo(rssFeedMenu, ID_RSS_FEED_URL, rssFeedUrlLine);
    addTo(rssFeedMenu, ID_RSS_FEED_USER_AGENT, rssFeedUserAgentLine);
    addTo(rssFeedMenu, ID_RSS_FEED_UPDATE_INTERVAL, rssFeedUpdateIntervalLine);
    addTo(rssFeedMenu, ID_RSS_FEED_MAX_ITEMS, rssFeedMaxItemsLine);
    addTo(rssFeedMenu, ID_RSS_FEED_HTTP_TIMEOUT, rssFeedHttpTimeoutLine);
    addTo(rssFeedMenu, ID_RSS_FEED_MAX_FEED_BYTES, rssFeedMaxFeedBytesLine);
    endNestedMenu(
        sourcesMenu,
        rssFeedMenu,
        g_ui.rssFeedSettingsTitle);
    AppendContentEngineMenu(sourcesMenu, ContentMenuPart::Sources);
    endSection(sourcesMenu, sourcesTitle);

    HMENU appearanceAssetsMenu = beginSection(g_ui.appearanceAssetsTitle);
    HMENU liveTileMenu = beginNestedMenu(appearanceAssetsMenu, L"CreatePopupMenu(Live Tile delivery)");
    {
        LiveTileUpdateMode liveTileMode = ConfiguredLiveTileUpdateMode();

        HMENU modeMenu = CreatePopupMenu();
        if (modeMenu)
        {
            addTo(modeMenu, ID_LIVE_TILE_MODE_LIVE_TILE, g_ui.liveTileModeEnabled.c_str(), liveTileMode == LiveTileUpdateMode::LiveTile);
            addTo(modeMenu, ID_LIVE_TILE_MODE_REGISTRATION, g_ui.liveTileModeDisabled.c_str(), liveTileMode == LiveTileUpdateMode::Registration);
            addTo(modeMenu, ID_LIVE_TILE_MODE_AUTO, g_ui.liveTileModeAuto.c_str(), liveTileMode == LiveTileUpdateMode::Auto);
            if (!AppendMenuChecked(liveTileMenu, MF_POPUP, (UINT_PTR)modeMenu, g_ui.liveTileModeTitle.c_str()))
                DestroyMenu(modeMenu);
        }
        else
        {
            LogWin32Failure(L"CreatePopupMenu(Live Tile Mode)");
            addTo(liveTileMenu, ID_LIVE_TILE_MODE_LIVE_TILE, g_ui.liveTileModeEnabled.c_str(), liveTileMode == LiveTileUpdateMode::LiveTile);
            addTo(liveTileMenu, ID_LIVE_TILE_MODE_REGISTRATION, g_ui.liveTileModeDisabled.c_str(), liveTileMode == LiveTileUpdateMode::Registration);
            addTo(liveTileMenu, ID_LIVE_TILE_MODE_AUTO, g_ui.liveTileModeAuto.c_str(), liveTileMode == LiveTileUpdateMode::Auto);
        }

        LiveTileTemplateStyle templateStyle = ConfiguredLiveTileTemplateStyle();
        bool templateStyleAvailable =
            ConfiguredManifestCompatibilityTarget() == ManifestCompatibilityTarget::Windows10;
        HMENU templateMenu = CreatePopupMenu();
        if (templateMenu)
        {
            addTo(templateMenu,
                ID_LIVE_TILE_TEMPLATE_ADAPTIVE,
                g_ui.liveTileTemplateAdaptive.c_str(),
                templateStyle == LiveTileTemplateStyle::Adaptive,
                templateStyleAvailable);
            addTo(templateMenu,
                ID_LIVE_TILE_TEMPLATE_WINDOWS81_PRESET,
                g_ui.liveTileTemplateWindows81Preset.c_str(),
                templateStyle == LiveTileTemplateStyle::Windows81Preset,
                templateStyleAvailable);
            if (!AppendMenuChecked(liveTileMenu, MF_POPUP, (UINT_PTR)templateMenu, g_ui.liveTileTemplateTitle.c_str()))
                DestroyMenu(templateMenu);
        }
        else
        {
            LogWin32Failure(L"CreatePopupMenu(Live Tile Template)");
            addTo(liveTileMenu,
                ID_LIVE_TILE_TEMPLATE_ADAPTIVE,
                g_ui.liveTileTemplateAdaptive.c_str(),
                templateStyle == LiveTileTemplateStyle::Adaptive,
                templateStyleAvailable);
            addTo(liveTileMenu,
                ID_LIVE_TILE_TEMPLATE_WINDOWS81_PRESET,
                g_ui.liveTileTemplateWindows81Preset.c_str(),
                templateStyle == LiveTileTemplateStyle::Windows81Preset,
                templateStyleAvailable);
        }

        LiveTileBranding branding = ConfiguredLiveTileBranding();
        std::wstring automaticBrandingLine = g_ui.liveTileBrandingAuto +
            L" (" + LiveTileBrandingName(EffectiveLiveTileBranding()) + L")";
        HMENU brandingMenu = CreatePopupMenu();
        if (brandingMenu)
        {
            addTo(brandingMenu, ID_LIVE_TILE_BRANDING_AUTO, automaticBrandingLine.c_str(), branding == LiveTileBranding::Auto, templateStyleAvailable);
            addTo(brandingMenu, ID_LIVE_TILE_BRANDING_NONE, g_ui.liveTileBrandingNone.c_str(), branding == LiveTileBranding::None, templateStyleAvailable);
            addTo(brandingMenu, ID_LIVE_TILE_BRANDING_LOGO, g_ui.liveTileBrandingLogo.c_str(), branding == LiveTileBranding::Logo, templateStyleAvailable);
            addTo(brandingMenu, ID_LIVE_TILE_BRANDING_NAME, g_ui.liveTileBrandingName.c_str(), branding == LiveTileBranding::Name, templateStyleAvailable);
            addTo(brandingMenu, ID_LIVE_TILE_BRANDING_NAME_AND_LOGO, g_ui.liveTileBrandingNameAndLogo.c_str(), branding == LiveTileBranding::NameAndLogo, templateStyleAvailable);
            if (!AppendMenuChecked(liveTileMenu, MF_POPUP, (UINT_PTR)brandingMenu, g_ui.liveTileBrandingTitle.c_str()))
                DestroyMenu(brandingMenu);
        }
        else
        {
            LogWin32Failure(L"CreatePopupMenu(Live Tile Branding)");
            addTo(liveTileMenu, ID_LIVE_TILE_BRANDING_AUTO, automaticBrandingLine.c_str(), branding == LiveTileBranding::Auto, templateStyleAvailable);
            addTo(liveTileMenu, ID_LIVE_TILE_BRANDING_NONE, g_ui.liveTileBrandingNone.c_str(), branding == LiveTileBranding::None, templateStyleAvailable);
            addTo(liveTileMenu, ID_LIVE_TILE_BRANDING_LOGO, g_ui.liveTileBrandingLogo.c_str(), branding == LiveTileBranding::Logo, templateStyleAvailable);
            addTo(liveTileMenu, ID_LIVE_TILE_BRANDING_NAME, g_ui.liveTileBrandingName.c_str(), branding == LiveTileBranding::Name, templateStyleAvailable);
            addTo(liveTileMenu, ID_LIVE_TILE_BRANDING_NAME_AND_LOGO, g_ui.liveTileBrandingNameAndLogo.c_str(), branding == LiveTileBranding::NameAndLogo, templateStyleAvailable);
        }

        HMENU runtimeMenu = CreatePopupMenu();
        if (runtimeMenu)
        {
            addTo(runtimeMenu, ID_LIVE_TILE_RELAUNCH_ON_SWITCH, g_ui.liveTileRelaunchOnSwitch.c_str(), g_liveTileRelaunchOnSwitch);
            addTo(runtimeMenu, ID_CLEAR_LIVE_TILE_ON_SHUTDOWN, g_ui.clearLiveTileOnShutdown.c_str(), g_clearLiveTileOnShutdown);
            if (!AppendMenuChecked(liveTileMenu, MF_POPUP, (UINT_PTR)runtimeMenu, g_ui.liveTileRuntimeTitle.c_str()))
                DestroyMenu(runtimeMenu);
        }
        else
        {
            LogWin32Failure(L"CreatePopupMenu(Live Tile Runtime)");
            addTo(liveTileMenu, ID_LIVE_TILE_RELAUNCH_ON_SWITCH, g_ui.liveTileRelaunchOnSwitch.c_str(), g_liveTileRelaunchOnSwitch);
            addTo(liveTileMenu, ID_CLEAR_LIVE_TILE_ON_SHUTDOWN, g_ui.clearLiveTileOnShutdown.c_str(), g_clearLiveTileOnShutdown);
        }

    }
    endNestedMenu(appearanceAssetsMenu, liveTileMenu, g_ui.liveTileTitle);

    AppendContentEngineMenu(appearanceAssetsMenu, ContentMenuPart::TextDelivery);
    HMENU textSizesMenu = beginNestedMenu(appearanceAssetsMenu, L"CreatePopupMenu(Text tile sizes)");
    addTo(textSizesMenu, ID_TILE_TEXT_APPLY_MEDIUM, g_ui.tileTextApplyMedium.c_str(), IniReadI(L"TileText", L"ApplyToMediumTile", 1) != 0);
    addTo(textSizesMenu, ID_TILE_TEXT_APPLY_WIDE, g_ui.tileTextApplyWide.c_str(), IniReadI(L"TileText", L"ApplyToWideTile", 1) != 0);
    addTo(textSizesMenu, ID_TILE_TEXT_APPLY_LARGE, g_ui.tileTextApplyLarge.c_str(), IniReadI(L"TileText", L"ApplyToLargeTile", 1) != 0);
    endNestedMenu(appearanceAssetsMenu, textSizesMenu, IniReadS(L"Strings", L"TrayTextOnTileSizesTitle", L"Text on tile sizes"));
    HMENU tileTextMenu = beginNestedMenu(appearanceAssetsMenu, L"CreatePopupMenu(Tile Text)");
    {
        if (CompositionRequested()) AppendMenuChecked(tileTextMenu, MF_STRING | MF_DISABLED, 0, IniReadS(L"Strings", L"TrayTextFromActiveSourcesNote", L"Text comes from the active content sources").c_str());
        HMENU textMenu = tileTextMenu;
        if (!textMenu)
        {
            LogWin32Failure(L"CreatePopupMenu(Tile Text)");
            textMenu = appearanceAssetsMenu;
        }

        auto shortTileText = [](const std::wstring& value) -> std::wstring
        {
            std::wstring text = TrimCopy(value);
            if (text.empty())
                return IniReadS(L"Strings", L"TrayEmptyValueLabel", L"(empty)");
            std::replace(text.begin(), text.end(), L'\r', L' ');
            std::replace(text.begin(), text.end(), L'\n', L' ');
            if (text.size() > 48)
                text = text.substr(0, 45) + L"...";
            return text;
        };

        bool tileTextEnabled = IniReadI(L"TileText", L"Enabled", 0) != 0;
        std::wstring tileText = TrimCopy(IniReadS(L"TileText", L"Text", L""));
        std::wstring secondaryText = TrimCopy(IniReadS(L"TileText", L"SecondaryText", L""));
        std::wstring badgeText = TrimCopy(IniReadS(L"TileText", L"BadgeText", L""));
        std::wstring textLine = FormatWide(g_ui.tileTextCurrent.c_str(), shortTileText(tileText).c_str());
        std::wstring secondaryLine = FormatWide(g_ui.tileTextSecondaryCurrent.c_str(), shortTileText(secondaryText).c_str());
        std::wstring badgeLine = FormatWide(g_ui.tileTextBadgeCurrent.c_str(), shortTileText(badgeText).c_str());

        addTo(textMenu, ID_TILE_TEXT_ENABLED, g_ui.tileTextEnabled.c_str(), tileTextEnabled);
        addTo(textMenu, ID_TILE_TEXT_EDIT, g_ui.tileTextEdit.c_str());
        addTo(textMenu, ID_TILE_TEXT_CLEAR, g_ui.tileTextClear.c_str(), false, !tileText.empty());
        AppendMenuChecked(textMenu, MF_STRING | MF_DISABLED, 0, textLine.c_str());
        addTo(textMenu, ID_TILE_TEXT_SECONDARY_EDIT, g_ui.tileTextSecondaryEdit.c_str());
        addTo(textMenu, ID_TILE_TEXT_SECONDARY_CLEAR, g_ui.tileTextSecondaryClear.c_str(), false, !secondaryText.empty());
        AppendMenuChecked(textMenu, MF_STRING | MF_DISABLED, 0, secondaryLine.c_str());
        addTo(textMenu, ID_TILE_TEXT_BADGE_EDIT, g_ui.tileTextBadgeEdit.c_str());
        addTo(textMenu, ID_TILE_TEXT_BADGE_CLEAR, g_ui.tileTextBadgeClear.c_str(), false, !badgeText.empty());
        AppendMenuChecked(textMenu, MF_STRING | MF_DISABLED, 0, badgeLine.c_str());
    }
    endNestedMenu(appearanceAssetsMenu, tileTextMenu, g_ui.tileTextTitle);

    HMENU assetsMenu = beginNestedMenu(appearanceAssetsMenu, L"CreatePopupMenu(Assets)");
    addTo(assetsMenu, ID_GENERATE_DESKTOP_ICON_DISABLED, g_ui.generateDesktopIconForDisabledEntries.c_str(), g_generateDesktopIconForDisabledEntries);
    addTo(assetsMenu, ID_DELETE_DISABLED_ASSETS, g_ui.deleteDisabledAssets.c_str(), g_deleteDisabledAssets, !g_generateDesktopIconForDisabledEntries);
    for (int i = 0; i < static_cast<int>(_countof(kAssetMenuKeys)); i++)
        addTo(assetsMenu, static_cast<UINT>(ID_A1 + i), kAssetMenuKeys[i], IniReadI(L"Assets", kAssetMenuKeys[i], 0) != 0);
    endNestedMenu(appearanceAssetsMenu, assetsMenu, g_ui.assetsTitle);

    HMENU scaleMenu = beginNestedMenu(appearanceAssetsMenu, L"CreatePopupMenu(DPI scales)");
    addTo(scaleMenu, ID_SCALE_AUTO, g_ui.generateScaleAuto.c_str(), g_generateScaleAuto);
    // Manual scale items are greyed out while Auto is active (they are ignored by GetConfiguredScales)
    bool manualScalesEnabled = !g_generateScaleAuto;
    addTo(scaleMenu, ID_SCALE_100, g_ui.generateScale100.c_str(), g_generateScale100, manualScalesEnabled);
    addTo(scaleMenu, ID_SCALE_125, g_ui.generateScale125.c_str(), g_generateScale125, manualScalesEnabled);
    addTo(scaleMenu, ID_SCALE_150, g_ui.generateScale150.c_str(), g_generateScale150, manualScalesEnabled);
    addTo(scaleMenu, ID_SCALE_200, g_ui.generateScale200.c_str(), g_generateScale200, manualScalesEnabled);
    addTo(scaleMenu, ID_SCALE_400, g_ui.generateScale400.c_str(), g_generateScale400, manualScalesEnabled);
    std::wstring currentDpiLine = FormatWide(g_ui.currentDpiScaleLabel.c_str(), CurrentDpiPercent(), CurrentAssetScale());
    AppendMenuChecked(scaleMenu, MF_STRING | MF_DISABLED, 0, currentDpiLine.c_str());
    if (g_generateScaleAuto)
        AppendMenuChecked(scaleMenu, MF_STRING | MF_DISABLED, 0, g_ui.generateScaleAutoPreservesManualToggles.c_str());
    endNestedMenu(appearanceAssetsMenu, scaleMenu, g_ui.dpiScalesTitle);

    endSection(appearanceAssetsMenu, g_ui.appearanceAssetsTitle);

    HMENU updatesMenu = beginSection(updatesTitle);
    AppendContentEngineMenu(updatesMenu, ContentMenuPart::Timing);
    addTo(updatesMenu, ID_LISTEN_WP, g_ui.listenWallpaper.c_str(), g_listenWallpaper);
    addTo(updatesMenu, ID_GENERATE_STARTUP, g_ui.generateOnStartup.c_str(), g_generateOnStartup);
    addTo(updatesMenu, ID_GENERATE_STARTUP_CHANGED_ONLY, g_ui.generateOnStartupOnlyWhenChanged.c_str(), g_generateOnStartupOnlyWhenChanged, g_generateOnStartup);
    endSection(updatesMenu, updatesTitle);
    }

    HMENU generalMenu = beginSection(g_ui.generalTitle);
    AppendProfilesMenu(generalMenu);
    addTo(generalMenu,ID_ALREADY_RUNNING_PROFILE_PROMPT,IniReadS(L"Strings",L"AlreadyRunningProfilePrompt",L"Offer a fresh profile when launched again"),IniReadI(L"Settings",L"AlreadyRunningProfilePrompt",1)!=0);
    AppendMenuWordingSettings(generalMenu);
    HMENU startupMenu = beginNestedMenu(generalMenu, L"CreatePopupMenu(Sign-in)");
    addTo(startupMenu, ID_RUN_AT_STARTUP, g_ui.runAtStartup.c_str(), startupInstalled);
    bool packagedStartupDesired = false;
    TryParseCommandLineBoolValue(IniReadS(L"Settings", L"RunAtStartupPackaged", L"0"), packagedStartupDesired);
    addTo(startupMenu, ID_RUN_AT_STARTUP_PACKAGED, IniReadS(L"Strings", L"TrayRunAtStartupPackaged", L"Run at sign-in (Windows startup task)"), packagedStartupDesired);
    addTo(startupMenu, ID_RUN_AT_STARTUP_PACKAGED_STATUS, IniReadS(L"Strings", L"TrayRunAtStartupPackagedStatus", L"Windows startup task status..."));

    endNestedMenu(generalMenu, startupMenu, g_ui.trayStartupTitle);
    HMENU interfaceMenu = beginNestedMenu(generalMenu, L"CreatePopupMenu(Interface)");
    addTo(interfaceMenu, ID_TRAYICON, g_ui.trayIcon.c_str(), g_tray);
    addTo(interfaceMenu, ID_HIDE_DISABLED, g_ui.hideDisabledEntries.c_str(), g_hideDisabled);
    addTo(interfaceMenu, ID_CONSOLE, g_ui.showConsole.c_str(), g_console);
    AppendDesktopStubPropertiesOptions(interfaceMenu);
    endNestedMenu(generalMenu, interfaceMenu, g_ui.trayInterfaceTitle);
    HMENU notificationsMenu = beginNestedMenu(generalMenu, L"CreatePopupMenu(Notifications)");
    addTo(notificationsMenu, ID_NOTIF_ENABLED, g_ui.notificationsEnabled.c_str(), g_notificationsEnabled);
    HMENU notificationApiMenu = beginNestedMenu(notificationsMenu,L"CreatePopupMenu(Notification style)");
    const auto notificationApi = IniReadS(L"Settings",L"NotificationApi",L"Auto");
    addTo(notificationApiMenu,ID_NOTIF_API_AUTO,IniReadS(L"Strings",L"NotificationApiAuto",L"Automatic (Windows notification, balloon fallback)").c_str(),IEquals(notificationApi,L"Auto"),g_notificationsEnabled);
    addTo(notificationApiMenu,ID_NOTIF_API_BALLOON,IniReadS(L"Strings",L"NotificationApiBalloon",L"Classic tray balloon (Windows 7 / ExplorerPatcher)").c_str(),IEquals(notificationApi,L"Balloon"),g_notificationsEnabled);
    addTo(notificationApiMenu,ID_NOTIF_API_TOAST,IniReadS(L"Strings",L"NotificationApiToast",L"Windows notification (progress bar when available)").c_str(),IEquals(notificationApi,L"Toast"),g_notificationsEnabled);
    endNestedMenu(notificationsMenu,notificationApiMenu,IniReadS(L"Strings",L"NotificationApiTitle",L"Notification style"));
    aip::AppendMenuSeparator(notificationsMenu);
    addTo(notificationsMenu,ID_NOTIFY_OPERATIONS,IniReadS(L"Strings",L"NotifyOnOperations",L"Notify about operations and tile source changes").c_str(),IniReadI(L"Settings",L"NotifyOnOperations",1)!=0,g_notificationsEnabled);
    addTo(notificationsMenu,ID_NOTIFICATION_CONFIRMATIONS,IniReadS(L"Strings",L"NotificationConfirmations",L"Use Yes/No notifications for confirmations when available").c_str(),IniReadI(L"Settings",L"NotificationConfirmations",1)!=0,true);
    addTo(notificationsMenu,ID_NOTIFY_PIN_PROGRESS,IniReadS(L"Strings",L"NotifyOnPinProgress",L"Show progress while pinning multiple tiles").c_str(),IniReadI(L"Settings",L"NotifyOnPinProgress",1)!=0,g_notificationsEnabled);
    addTo(notificationsMenu,ID_NOTIFY_SOURCE_ERRORS,IniReadS(L"Strings",L"NotifySourceErrors",L"Notify once when a tile source fails or recovers").c_str(),IniReadI(L"Settings",L"NotifySourceErrors",1)!=0,g_notificationsEnabled);
    addTo(notificationsMenu,ID_NOTIFY_GALLERY_CHANGES,IniReadS(L"Strings",L"NotifyGalleryChanges",L"Notify when gallery tiles are added or removed").c_str(),IniReadI(L"Settings",L"NotifyGalleryChanges",1)!=0,g_notificationsEnabled);
    const auto notificationProgressLabel = IniReadS(L"Strings",L"NotificationProgressInterval",L"Progress update interval (milliseconds)")+L": "+std::to_wstring(ReadSettingClamped(L"NotificationProgressIntervalMs",750,250,60000));
    addTo(notificationsMenu,ID_NOTIF_PROGRESS_INTERVAL,notificationProgressLabel.c_str(),false,g_notificationsEnabled&&IniReadI(L"Settings",L"NotifyOnPinProgress",1)!=0);
    aip::AppendMenuSeparator(notificationsMenu);
    HMENU legacyNotifMenu = beginNestedMenu(notificationsMenu, L"CreatePopupMenu(Legacy event alerts)");
    addTo(legacyNotifMenu, ID_NOTIFY_START, g_ui.notifyOnStart.c_str(), g_notifyOnStart, g_notificationsEnabled);
    addTo(legacyNotifMenu, ID_NOTIFY_SUCCESS, g_ui.notifyOnSuccess.c_str(), g_notifyOnSuccess, g_notificationsEnabled);
    addTo(legacyNotifMenu, ID_NOTIFY_FAILURE, g_ui.notifyOnFailure.c_str(), g_notifyOnFailure, g_notificationsEnabled);
    addTo(legacyNotifMenu, ID_NOTIFY_BUSY, g_ui.notifyOnBusy.c_str(), g_notifyOnBusy, g_notificationsEnabled);
    addTo(legacyNotifMenu, ID_NOTIFY_ALREADY_RUNNING, g_ui.notifyOnAlreadyRunning.c_str(), g_notifyOnAlreadyRunning, g_notificationsEnabled);
    addTo(legacyNotifMenu, ID_NOTIFY_SINGLE_INSTANCE_FAILURE, g_ui.notifyOnSingleInstanceFailure.c_str(), g_notifyOnSingleInstanceFailure, g_notificationsEnabled);
    endNestedMenu(notificationsMenu, legacyNotifMenu, IniReadS(L"Strings", L"NotificationsLegacyTitle", L"Legacy event alerts"));
    endNestedMenu(generalMenu, notificationsMenu, g_ui.notificationsTitle);

    endSection(generalMenu, g_ui.generalTitle);

    HMENU diagnosticsMenu = beginSection(g_ui.diagnosticsTitle);
    addTo(diagnosticsMenu, ID_SHOW_PSLOG, g_ui.showPowerShellLog.c_str());

    std::wstring psLine = g_ui.psStatusPrefix;
    {
        std::lock_guard<std::mutex> lk(g_psMutex);
        if (!g_psMsg.empty())
            psLine += g_psMsg;
        else if (g_psErr)
            psLine += g_ui.errorTitle.c_str();
        else
            psLine += g_ui.okText.c_str();
    }

    HMENU hPs = CreatePopupMenu();
    if (!hPs)
        LogWin32Failure(L"CreatePopupMenu(PowerShell status)");
    else
    {
        AppendMenuChecked(hPs, MF_STRING | MF_DISABLED, 0, psLine.c_str());
        if (!AppendMenuChecked(diagnosticsMenu, MF_POPUP, (UINT_PTR)hPs, g_ui.psStatusTitle.c_str()))
            DestroyMenu(hPs);
    }
    aip::AppendMenuSeparator(diagnosticsMenu);
    HMENU loggingMenu = beginNestedMenu(diagnosticsMenu, L"CreatePopupMenu(Logging)");
    addTo(loggingMenu, ID_LOG, g_ui.loggingEnable.c_str(), g_logging);
    addTo(loggingMenu, ID_LOGFILE, g_ui.changePath.c_str(), false, g_logging);
    addTo(loggingMenu, ID_LOG_RENAME, g_ui.renamePath.c_str(), false, g_logging);
    addTo(loggingMenu, ID_LOG_OPEN, g_ui.openInExplorer.c_str(), false, g_logging);
    addTo(loggingMenu, ID_LOG_RESET, g_ui.resetDefault.c_str(), false, g_logging);

    std::wstring pathLine = g_ui.logPathPrefix + GetLogPathCopy();
    HMENU hPath = CreatePopupMenu();
    if (!hPath)
        LogWin32Failure(L"CreatePopupMenu(log path)");
    else
    {
        AppendMenuChecked(hPath, MF_STRING | MF_DISABLED, 0, pathLine.c_str());
        if (!AppendMenuChecked(loggingMenu, MF_POPUP, (UINT_PTR)hPath, g_ui.logPathTitle.c_str()))
            DestroyMenu(hPath);
    }
    if (loggingMenu != diagnosticsMenu)
        endNestedMenu(diagnosticsMenu, loggingMenu, g_ui.loggingTitle);
    endSection(diagnosticsMenu, g_ui.diagnosticsTitle);

    HMENU advancedMenu = beginSection(g_ui.advancedTitle);
    HMENU packageMenu = beginNestedMenu(advancedMenu, L"CreatePopupMenu(Package setup)");
        if(!DesktopHostSetupHasIdentity())addTo(packageMenu,ID_SETUP_DESKTOP_HOST,
            IniReadS(L"Strings",L"DesktopHostSetup",L"Prepare Live Tile support (keep tile delivery)..."),false,!g_desktopHostSetupPending.load());
        else AppendMenuChecked(packageMenu,MF_STRING|MF_DISABLED,0,IniReadS(L"Strings",L"DesktopHostSetupReadyStatus",L"Live Tile support: ready for this profile").c_str());
        AppendMenuChecked(packageMenu,MF_STRING|MF_DISABLED,0,IniReadS(L"Strings",L"DesktopHostSetupPurpose",L"Registration Desktop needs no extra setup").c_str());
        HMENU registrationMenu = CreatePopupMenu();
        if (registrationMenu)
        {
            addTo(registrationMenu, ID_USE_PS, g_ui.usePowerShell.c_str(), UsePowerShell());
            addTo(registrationMenu, ID_COM_REGISTRATION_USE_HELPER, FormatWide(g_ui.comRegistrationHelperLabel.c_str(), StateEnabled(IniReadI(L"Settings", L"ComRegistrationUseHelper", 0) != 0)), IniReadI(L"Settings", L"ComRegistrationUseHelper", 0) != 0);
            if (!AppendMenuChecked(packageMenu, MF_POPUP, (UINT_PTR)registrationMenu, g_ui.liveTileRegistrationTitle.c_str()))
                DestroyMenu(registrationMenu);
        }
        else
        {
            LogWin32Failure(L"CreatePopupMenu(Live Tile Registration)");
            addTo(packageMenu, ID_USE_PS, g_ui.usePowerShell.c_str(), UsePowerShell());
            addTo(packageMenu, ID_COM_REGISTRATION_USE_HELPER, FormatWide(g_ui.comRegistrationHelperLabel.c_str(), StateEnabled(IniReadI(L"Settings", L"ComRegistrationUseHelper", 0) != 0)), IniReadI(L"Settings", L"ComRegistrationUseHelper", 0) != 0);
        }

        HMENU win8Menu = CreatePopupMenu();
        if (win8Menu)
        {
            addTo(win8Menu, ID_WIN8_LIVE_TILE_BROKER_APP, g_ui.win8LiveTileBrokerApp.c_str(), IniReadI(L"Settings", L"Win8LiveTileBrokerApp", 1) != 0);
            addTo(win8Menu, ID_WIN8_LIVE_TILE_BACKGROUND_TASK, g_ui.win8LiveTileBackgroundTask.c_str(), IniReadI(L"Settings", L"Win8LiveTileBackgroundTask", 0) != 0);
            addTo(win8Menu, ID_WIN8_LIVE_TILE_OOP_HELPER, g_ui.win8LiveTileOopHelper.c_str(), IniReadI(L"Settings", L"Win8LiveTileOopHelper", 0) != 0);
            if (!AppendMenuChecked(packageMenu, MF_POPUP, (UINT_PTR)win8Menu, g_ui.liveTileWindows8Title.c_str()))
                DestroyMenu(win8Menu);
        }
        else
        {
            LogWin32Failure(L"CreatePopupMenu(Live Tile Windows 8)");
            addTo(packageMenu, ID_WIN8_LIVE_TILE_BROKER_APP, g_ui.win8LiveTileBrokerApp.c_str(), IniReadI(L"Settings", L"Win8LiveTileBrokerApp", 1) != 0);
            addTo(packageMenu, ID_WIN8_LIVE_TILE_BACKGROUND_TASK, g_ui.win8LiveTileBackgroundTask.c_str(), IniReadI(L"Settings", L"Win8LiveTileBackgroundTask", 0) != 0);
            addTo(packageMenu, ID_WIN8_LIVE_TILE_OOP_HELPER, g_ui.win8LiveTileOopHelper.c_str(), IniReadI(L"Settings", L"Win8LiveTileOopHelper", 0) != 0);
        }
    HMENU manifestMenu = beginNestedMenu(packageMenu, L"CreatePopupMenu(Manifest)");
    ManifestDisplayInfo manifestInfo = CurrentManifestDisplayInfo();
    std::wstring manifestSourceLine = FormatWide(g_ui.manifestSourceLabel.c_str(), manifestInfo.existing ? g_ui.manifestSourceExisting.c_str() : g_ui.manifestSourceGenerated.c_str());
    std::wstring manifestTargetLine = FormatWide(g_ui.manifestTargetLabel.c_str(), manifestInfo.manifestTarget.c_str());
    std::wstring manifestIdentityLine = FormatWide(g_ui.manifestIdentityNameLabel.c_str(), manifestInfo.identityName.c_str());
    std::wstring manifestPublisherLine = FormatWide(g_ui.manifestPublisherLabel.c_str(), manifestInfo.publisher.c_str());
    std::wstring manifestPackageVersionLine = FormatWide(g_ui.manifestPackageVersionLabel.c_str(), manifestInfo.packageVersion.c_str());
    std::wstring manifestDisplayNameLine = FormatWide(g_ui.manifestDisplayNameLabel.c_str(), manifestInfo.displayName.c_str());
    std::wstring manifestPublisherDisplayNameLine = FormatWide(g_ui.manifestPublisherDisplayNameLabel.c_str(), manifestInfo.publisherDisplayName.c_str());
    std::wstring manifestDescriptionLine = FormatWide(g_ui.manifestDescriptionLabel.c_str(), manifestInfo.description.c_str());
    std::wstring manifestExecutableLine = FormatWide(g_ui.manifestExecutableLabel.c_str(), manifestInfo.executable.c_str());
    std::wstring manifestApplicationIdLine = FormatWide(g_ui.manifestApplicationIdLabel.c_str(), manifestInfo.applicationId.c_str());
    std::wstring manifestTargetDeviceFamilyNameLine = FormatWide(g_ui.manifestTargetDeviceFamilyNameLabel.c_str(), manifestInfo.targetDeviceFamilyName.c_str());
    std::wstring manifestMinVersionLine = FormatWide(g_ui.manifestMinVersionLabel.c_str(), manifestInfo.minVersion.c_str());
    std::wstring manifestMaxVersionTestedLine = FormatWide(g_ui.manifestMaxVersionTestedLabel.c_str(), manifestInfo.maxVersionTested.c_str());
    std::wstring manifestResourceLanguageLine = FormatWide(g_ui.manifestResourceLanguageLabel.c_str(), manifestInfo.resourceLanguage.c_str());
    std::wstring manifestPropertiesLogoLine = FormatWide(g_ui.manifestPropertiesLogoLabel.c_str(), manifestInfo.propertiesLogo.c_str());
    std::wstring manifestSquare150x150LogoLine = FormatWide(g_ui.manifestSquare150x150LogoLabel.c_str(), manifestInfo.square150x150Logo.c_str());
    std::wstring manifestSquare44x44LogoLine = FormatWide(g_ui.manifestSquare44x44LogoLabel.c_str(), manifestInfo.square44x44Logo.c_str());
    std::wstring manifestSquare30x30LogoLine = FormatWide(g_ui.manifestSquare30x30LogoLabel.c_str(), manifestInfo.square30x30Logo.c_str());
    std::wstring manifestSquare71x71LogoLine = FormatWide(g_ui.manifestSquare71x71LogoLabel.c_str(), manifestInfo.square71x71Logo.c_str());
    std::wstring manifestWide310x150LogoLine = FormatWide(g_ui.manifestWide310x150LogoLabel.c_str(), manifestInfo.wide310x150Logo.c_str());
    std::wstring manifestSquare310x310LogoLine = FormatWide(g_ui.manifestSquare310x310LogoLabel.c_str(), manifestInfo.square310x310Logo.c_str());
    std::wstring manifestBackgroundColorLine = FormatWide(g_ui.manifestBackgroundColorLabel.c_str(), manifestInfo.backgroundColor.c_str());
    std::wstring manifestShowNameOnTilesLine = FormatWide(g_ui.manifestShowNameOnTilesLabel.c_str(), manifestInfo.showNameOnTiles.c_str());
    std::wstring manifestEntryPointLine = FormatWide(g_ui.manifestEntryPointLabel.c_str(), manifestInfo.entryPoint.c_str());
    std::wstring manifestRestrictedCapabilityLine = FormatWide(g_ui.manifestRestrictedCapabilityLabel.c_str(), manifestInfo.restrictedCapability.c_str());
    std::wstring manifestSplashScreenImageLine = FormatWide(g_ui.manifestSplashScreenImageLabel.c_str(), manifestInfo.splashScreenImage.c_str());
    std::wstring manifestLiveTileBrokerExecutableLine = FormatWide(g_ui.manifestLiveTileBrokerExecutableLabel.c_str(), manifestInfo.liveTileBrokerExecutable.c_str());
    std::wstring manifestLiveTileBrokerEntryPointLine = FormatWide(g_ui.manifestLiveTileBrokerEntryPointLabel.c_str(), manifestInfo.liveTileBrokerEntryPoint.c_str());
    std::wstring manifestLiveTileOopServerNameLine = FormatWide(g_ui.manifestLiveTileOopServerNameLabel.c_str(), manifestInfo.liveTileOopServerName.c_str());
    std::wstring manifestLiveTileOopRuntimeClassIdLine = FormatWide(g_ui.manifestLiveTileOopRuntimeClassIdLabel.c_str(), manifestInfo.liveTileOopRuntimeClassId.c_str());
    std::wstring manifestLiveTileBackgroundTaskDllLine = FormatWide(g_ui.manifestLiveTileBackgroundTaskDllLabel.c_str(), manifestInfo.liveTileBackgroundTaskDll.c_str());
    std::wstring manifestLiveTileBackgroundTaskClassIdLine = FormatWide(g_ui.manifestLiveTileBackgroundTaskClassIdLabel.c_str(), manifestInfo.liveTileBackgroundTaskClassId.c_str());
    std::wstring manifestLiveTileBackgroundTaskNameLine = FormatWide(g_ui.manifestLiveTileBackgroundTaskNameLabel.c_str(), manifestInfo.liveTileBackgroundTaskName.c_str());
    addTo(manifestMenu, ID_MANIFEST_REGENERATE, g_ui.manifestRegenerateNow.c_str());
    {
        ManifestCompatibilityTarget manifestTarget = ConfiguredManifestCompatibilityTarget();
        addTo(manifestMenu, ID_MANIFEST_TARGET_WINDOWS10, g_ui.appxManifestTargetWindows10.c_str(), manifestTarget == ManifestCompatibilityTarget::Windows10);
        addTo(manifestMenu, ID_MANIFEST_TARGET_WINDOWS81, g_ui.appxManifestTargetWindows81.c_str(), manifestTarget == ManifestCompatibilityTarget::Windows81);
        addTo(manifestMenu, ID_MANIFEST_TARGET_WINDOWS8, g_ui.appxManifestTargetWindows8.c_str(), manifestTarget == ManifestCompatibilityTarget::Windows8);
    }

    HMENU manifestDetailsMenu = CreatePopupMenu();
    if (!manifestDetailsMenu)
    {
        LogWin32Failure(L"CreatePopupMenu(manifest details)");
        manifestDetailsMenu = manifestMenu;
    }
    AppendMenuChecked(manifestDetailsMenu, MF_STRING | MF_DISABLED, 0, manifestSourceLine.c_str());
    AppendMenuChecked(manifestDetailsMenu, MF_STRING | MF_DISABLED, 0, manifestTargetLine.c_str());
    HMENU manifestIdentityMenu = beginNestedMenu(manifestDetailsMenu, L"CreatePopupMenu(Manifest identity)");
    HMENU manifestDisplayMenu = beginNestedMenu(manifestDetailsMenu, L"CreatePopupMenu(Manifest display)");
    HMENU manifestAppMenu = beginNestedMenu(manifestDetailsMenu, L"CreatePopupMenu(Manifest app)");
    HMENU manifestCompatibilityMenu = beginNestedMenu(manifestDetailsMenu, L"CreatePopupMenu(Manifest compat)");
    HMENU manifestImagesMenu = beginNestedMenu(manifestDetailsMenu, L"CreatePopupMenu(Manifest images)");
    HMENU manifestHelpersMenu = beginNestedMenu(manifestDetailsMenu, L"CreatePopupMenu(Manifest helpers)");
    if(!IniReadS(L"ProfileIdentity",L"Id",L"").empty()){
        AppendMenuChecked(manifestIdentityMenu,MF_STRING|MF_DISABLED,0,manifestIdentityLine.c_str());
        AppendMenuChecked(manifestIdentityMenu,MF_STRING|MF_DISABLED,0,manifestPublisherLine.c_str());
        AppendProfilesMenu(manifestIdentityMenu);
    }else{
        addTo(manifestIdentityMenu, ID_MANIFEST_EDIT_IDENTITY_NAME, manifestIdentityLine);
        addTo(manifestIdentityMenu, ID_MANIFEST_EDIT_PUBLISHER, manifestPublisherLine);
    }
    addTo(manifestIdentityMenu, ID_MANIFEST_EDIT_PACKAGE_VERSION, manifestPackageVersionLine);
    addTo(manifestDisplayMenu, ID_MANIFEST_EDIT_DISPLAY_NAME, manifestDisplayNameLine);
    addTo(manifestDisplayMenu, ID_MANIFEST_EDIT_PUBLISHER_DISPLAY_NAME, manifestPublisherDisplayNameLine);
    addTo(manifestDisplayMenu, ID_MANIFEST_EDIT_DESCRIPTION, manifestDescriptionLine);
    addTo(manifestAppMenu, ID_MANIFEST_EDIT_EXECUTABLE, manifestExecutableLine);
    addTo(manifestAppMenu, ID_MANIFEST_EDIT_APPLICATION_ID, manifestApplicationIdLine);
    addTo(manifestCompatibilityMenu, ID_MANIFEST_EDIT_TARGET_DEVICE_FAMILY_NAME, manifestTargetDeviceFamilyNameLine);
    addTo(manifestCompatibilityMenu, ID_MANIFEST_EDIT_MIN_VERSION, manifestMinVersionLine);
    addTo(manifestCompatibilityMenu, ID_MANIFEST_EDIT_MAX_VERSION_TESTED, manifestMaxVersionTestedLine);
    addTo(manifestAppMenu, ID_MANIFEST_EDIT_RESOURCE_LANGUAGE, manifestResourceLanguageLine);
    addTo(manifestImagesMenu, ID_MANIFEST_EDIT_PROPERTIES_LOGO, manifestPropertiesLogoLine);
    addTo(manifestImagesMenu, ID_MANIFEST_EDIT_SQUARE150_LOGO, manifestSquare150x150LogoLine);
    addTo(manifestImagesMenu, ID_MANIFEST_EDIT_SQUARE44_LOGO, manifestSquare44x44LogoLine);
    addTo(manifestImagesMenu, ID_MANIFEST_EDIT_SQUARE30_LOGO, manifestSquare30x30LogoLine);
    addTo(manifestImagesMenu, ID_MANIFEST_EDIT_SQUARE71_LOGO, manifestSquare71x71LogoLine);
    addTo(manifestImagesMenu, ID_MANIFEST_EDIT_WIDE310_LOGO, manifestWide310x150LogoLine);
    addTo(manifestImagesMenu, ID_MANIFEST_EDIT_SQUARE310_LOGO, manifestSquare310x310LogoLine);
    addTo(manifestDisplayMenu, ID_MANIFEST_EDIT_BACKGROUND_COLOR, manifestBackgroundColorLine);
    addTo(manifestDisplayMenu, ID_MANIFEST_EDIT_SHOW_NAME_ON_TILES, manifestShowNameOnTilesLine);
    addTo(manifestAppMenu, ID_MANIFEST_EDIT_ENTRY_POINT, manifestEntryPointLine);
    addTo(manifestAppMenu, ID_MANIFEST_EDIT_RESTRICTED_CAPABILITY, manifestRestrictedCapabilityLine);
    addTo(manifestImagesMenu, ID_MANIFEST_EDIT_SPLASH_SCREEN_IMAGE, manifestSplashScreenImageLine);
    addTo(manifestHelpersMenu, ID_MANIFEST_EDIT_LIVE_TILE_BROKER_EXECUTABLE, manifestLiveTileBrokerExecutableLine);
    addTo(manifestHelpersMenu, ID_MANIFEST_EDIT_LIVE_TILE_BROKER_ENTRY_POINT, manifestLiveTileBrokerEntryPointLine);
    addTo(manifestHelpersMenu, ID_MANIFEST_EDIT_LIVE_TILE_OOP_SERVER_NAME, manifestLiveTileOopServerNameLine);
    addTo(manifestHelpersMenu, ID_MANIFEST_EDIT_LIVE_TILE_OOP_RUNTIME_CLASS_ID, manifestLiveTileOopRuntimeClassIdLine);
    addTo(manifestHelpersMenu, ID_MANIFEST_EDIT_LIVE_TILE_BACKGROUND_TASK_DLL, manifestLiveTileBackgroundTaskDllLine);
    addTo(manifestHelpersMenu, ID_MANIFEST_EDIT_LIVE_TILE_BACKGROUND_TASK_CLASS_ID, manifestLiveTileBackgroundTaskClassIdLine);
    addTo(manifestHelpersMenu, ID_MANIFEST_EDIT_LIVE_TILE_BACKGROUND_TASK_NAME, manifestLiveTileBackgroundTaskNameLine);
    endNestedMenu(manifestDetailsMenu, manifestIdentityMenu, L"Identity and publisher");
    endNestedMenu(manifestDetailsMenu, manifestDisplayMenu, L"Name and tile appearance");
    endNestedMenu(manifestDetailsMenu, manifestAppMenu, L"Application and permissions");
    endNestedMenu(manifestDetailsMenu, manifestCompatibilityMenu, L"Windows compatibility");
    endNestedMenu(manifestDetailsMenu, manifestImagesMenu, L"Image assets");
    endNestedMenu(manifestDetailsMenu, manifestHelpersMenu, L"Live Tile helpers");
    if (manifestDetailsMenu != manifestMenu)
    {
        if (!AppendMenuChecked(manifestMenu, MF_POPUP, (UINT_PTR)manifestDetailsMenu, g_ui.manifestDetailsTitle.c_str()))
            DestroyMenu(manifestDetailsMenu);
    }
    endNestedMenu(packageMenu, manifestMenu, g_ui.manifestTitle);
    endNestedMenu(advancedMenu, packageMenu,TileInstanceModeRequested()?IniReadS(L"Strings",L"ProfilePackageSetup",L"Profile package identity and setup"):g_ui.trayPackageTitle);
    if(!TileInstanceModeRequested()){
    HMENU cachingMenu = beginNestedMenu(advancedMenu, L"CreatePopupMenu(Caching)");
    bool cacheEnabled = GeneratedAssetCacheEnabled();
    bool cacheCanStore = cacheEnabled && GeneratedAssetCacheMaxEntries() > 0;
    bool precacheConfigured = IniReadI(L"Settings", L"GeneratedAssetPrecache", 0) != 0;
    addTo(cachingMenu, ID_GENERATED_ASSET_CACHE, g_ui.generatedAssetCache.c_str(), cacheEnabled);
    addTo(cachingMenu, ID_GENERATED_ASSET_PRECACHE, g_ui.generatedAssetPrecache.c_str(), precacheConfigured, cacheCanStore);
    std::wstring cacheMaxEntriesLine = FormatWide(g_ui.generatedAssetCacheMaxEntriesLabel.c_str(), GeneratedAssetCacheMaxEntries());
    std::wstring precacheMaxFilesLine = FormatWide(g_ui.generatedAssetPrecacheMaxFilesLabel.c_str(), GeneratedAssetPrecacheMaxFiles());
    addTo(cachingMenu, ID_GENERATED_ASSET_CACHE_MAX_ENTRIES, cacheMaxEntriesLine);
    addTo(cachingMenu, ID_GENERATED_ASSET_PRECACHE_MAX_FILES, precacheMaxFilesLine, false, cacheCanStore);
    endNestedMenu(advancedMenu, cachingMenu, g_ui.cachingTitle);
    }

    std::wstring pollLine = FormatWide(g_ui.pollIntervalLabel.c_str(), IniReadClampedI(L"Settings", L"PollIntervalMs", 2000, 250, 60000));
    std::wstring confirmLine = FormatWide(g_ui.confirmMsLabel.c_str(), IniReadClampedI(L"Settings", L"ConfirmMs", 800, 0, 10000));
    std::wstring debounceLine = FormatWide(g_ui.debounceMinMsLabel.c_str(), IniReadClampedI(L"Settings", L"DebounceMinMs", 1200, 0, 60000));
    std::wstring pollInitialBypassLine = FormatWide(g_ui.pollInitialDebounceBypassMsLabel.c_str(), IniReadClampedI(L"Settings", L"PollInitialDebounceBypassMs", 5000, 0, 60000));
    std::wstring iniCacheRefreshLine = FormatWide(g_ui.iniCacheRefreshMsLabel.c_str(), IniReadClampedI(L"Settings", L"IniCacheRefreshMs", 250, 0, 60000));
    std::wstring iniWriteLockWaitLine = FormatWide(g_ui.iniWriteLockWaitMsLabel.c_str(), IniReadClampedI(L"Settings", L"IniWriteLockWaitMs", 5000, 0, 60000));
    std::wstring wallpaperDetectionLogRepeatLine = FormatWide(g_ui.wallpaperDetectionLogRepeatMsLabel.c_str(), IniReadClampedI(L"Settings", L"WallpaperDetectionLogRepeatMs", 60000, 0, 3600000));
    std::wstring notificationTimeoutLine = FormatWide(g_ui.notificationTimeoutMsLabel.c_str(), IniReadClampedI(L"Settings", L"NotificationTimeoutMs", 4000, 1000, 60000));
    std::wstring shutdownInitialLine = FormatWide(g_ui.shutdownInitialNoticeMsLabel.c_str(), IniReadClampedI(L"Settings", L"ShutdownInitialNoticeMs", 1000, 250, 60000));
    std::wstring shutdownRepeatLine = FormatWide(g_ui.shutdownRepeatNoticeMsLabel.c_str(), IniReadClampedI(L"Settings", L"ShutdownRepeatNoticeMs", 5000, 250, 60000));
    std::wstring signalRetriesLine = FormatWide(g_ui.singleInstanceSignalRetriesLabel.c_str(), IniReadClampedI(L"Settings", L"SingleInstanceSignalRetries", 50, 0, 200));
    std::wstring signalDelayLine = FormatWide(g_ui.singleInstanceSignalDelayMsLabel.c_str(), IniReadClampedI(L"Settings", L"SingleInstanceSignalDelayMs", 100, 0, 5000));
    int comRegistrationTimeoutMs = IniReadClampedI(L"Settings", L"ComRegistrationTimeoutMs", 120000, 0, 600000);
    int powerShellTimeoutMs = IniReadClampedI(L"Settings", L"PowerShellTimeoutMs", 120000, 0, 600000);
    std::wstring comRegistrationTimeoutText = TimeoutDisplayText(comRegistrationTimeoutMs);
    std::wstring powerShellTimeoutText = TimeoutDisplayText(powerShellTimeoutMs);
    std::wstring comRegistrationTimeoutLine = FormatWide(g_ui.comRegistrationTimeoutMsLabel.c_str(), comRegistrationTimeoutText.c_str());
    std::wstring comRegistrationCancelWaitLine = FormatWide(g_ui.comRegistrationCancelWaitMsLabel.c_str(), IniReadClampedI(L"Settings", L"ComRegistrationCancelWaitMs", 5000, 0, 60000));
    std::wstring trayHideDelayLine = FormatWide(g_ui.trayIconHiddenDelayMsLabel.c_str(), IniReadClampedI(L"Settings", L"TrayIconHiddenDelayMs", 750, 0, 10000));
    std::wstring logBufferLine = FormatWide(g_ui.logBufferLinesLabel.c_str(), IniReadClampedI(L"Settings", L"LogBufferLines", 128, 1, 100000));
    std::wstring idleTrimIntervalLine = FormatWide(g_ui.idleTrimIntervalMsLabel.c_str(), LiveWallpaperOffDisplayText(IniReadClampedI(L"Settings", L"IdleTrimIntervalMs", 60000, 0, 3600000)).c_str());
    std::wstring logAppendLockWaitLine = FormatWide(g_ui.logAppendLockWaitMsLabel.c_str(), IniReadClampedI(L"Settings", L"LogAppendLockWaitMs", 1000, 0, 60000));
    std::wstring powerShellExeLine = FormatWide(g_ui.powerShellExeLabel.c_str(), ReadPowerShellExe().c_str());
    std::wstring powerShellPollLine = FormatWide(g_ui.powerShellPollMsLabel.c_str(), IniReadClampedI(L"Settings", L"PowerShellPollMs", 50, 10, 1000));
    std::wstring powerShellTimeoutLine = FormatWide(g_ui.powerShellTimeoutMsLabel.c_str(), powerShellTimeoutText.c_str());
    std::wstring powerShellTerminateWaitLine = FormatWide(g_ui.powerShellTerminateWaitMsLabel.c_str(), IniReadClampedI(L"Settings", L"PowerShellTerminateWaitMs", 5000, 0, 60000));
    std::wstring powerShellOutputLimitLine = FormatWide(g_ui.powerShellOutputMessageBoxCharsLabel.c_str(), IniReadClampedI(L"Settings", L"PowerShellOutputMessageBoxChars", 6000, 0, 60000));
    std::wstring registrationUnresolvedBlockLine = FormatWide(g_ui.registrationUnresolvedBlockMsLabel.c_str(), IniReadClampedI(L"Settings", L"RegistrationUnresolvedBlockMs", 300000, 0, 3600000));
    std::wstring savePngReplaceRetriesLine = FormatWide(g_ui.savePngReplaceRetriesLabel.c_str(), IniReadClampedI(L"Settings", L"SavePngReplaceRetries", 3, 0, 20));
    std::wstring savePngReplaceRetryDelayLine = FormatWide(g_ui.savePngReplaceRetryDelayMsLabel.c_str(), IniReadClampedI(L"Settings", L"SavePngReplaceRetryDelayMs", 75, 0, 5000));
    std::wstring singleInstanceLine = FormatWide(g_ui.singleInstanceFailureActionLabel.c_str(), ErrorActionName(CurrentSingleInstanceFailureAction()));
    std::wstring alreadyRunningLine = FormatWide(g_ui.alreadyRunningActionLabel.c_str(), AlreadyRunningActionName(CurrentAlreadyRunningAction()));
    HMENU advancedTuningMenu = beginNestedMenu(advancedMenu, L"CreatePopupMenu(Tuning and internals)");
    HMENU advancedTimingMenu = beginNestedMenu(advancedTuningMenu, L"CreatePopupMenu(Advanced timing)");
    addTo(advancedTimingMenu, ID_ADV_POLL_INTERVAL, pollLine);
    addTo(advancedTimingMenu, ID_ADV_CONFIRM_MS, confirmLine);
    addTo(advancedTimingMenu, ID_ADV_DEBOUNCE_MIN_MS, debounceLine);
    addTo(advancedTimingMenu, ID_ADV_POLL_INITIAL_BYPASS_MS, pollInitialBypassLine);
    addTo(advancedTimingMenu, ID_ADV_INI_CACHE_REFRESH_MS, iniCacheRefreshLine);
    addTo(advancedTimingMenu, ID_ADV_INI_WRITE_LOCK_WAIT_MS, iniWriteLockWaitLine);
    addTo(advancedTimingMenu, ID_ADV_WALLPAPER_DETECTION_LOG_REPEAT_MS, wallpaperDetectionLogRepeatLine);
    addTo(advancedTimingMenu, ID_ADV_NOTIFICATION_TIMEOUT_MS, notificationTimeoutLine);
    endNestedMenu(advancedTuningMenu, advancedTimingMenu, g_ui.advancedTimingTitle);

    HMENU advancedShutdownMenu = beginNestedMenu(advancedTuningMenu, L"CreatePopupMenu(Advanced shutdown)");
    addTo(advancedShutdownMenu, ID_ADV_SHUTDOWN_INITIAL_MS, shutdownInitialLine);
    addTo(advancedShutdownMenu, ID_ADV_SHUTDOWN_REPEAT_MS, shutdownRepeatLine);
    addTo(advancedShutdownMenu, ID_ADV_TRAY_ICON_HIDDEN_DELAY_MS, trayHideDelayLine);
    addTo(advancedShutdownMenu, ID_ADV_TRIM_WORKING_SET_ON_IDLE, g_ui.trimWorkingSetOnIdle.c_str(), g_trimWorkingSetOnIdle);
    addTo(advancedShutdownMenu, ID_ADV_IDLE_TRIM_INTERVAL_MS, idleTrimIntervalLine, false, g_trimWorkingSetOnIdle);
    addTo(advancedShutdownMenu, ID_ADV_COMPACT_CRT_HEAP_ON_IDLE, g_ui.compactCrtHeapOnIdle.c_str(), g_compactCrtHeapOnIdle);
    endNestedMenu(advancedTuningMenu, advancedShutdownMenu, g_ui.advancedShutdownTitle);

    const auto registrationOptionsParent=TileInstanceModeRequested()?packageMenu:advancedMenu;
    HMENU advancedRegistrationMenu = beginNestedMenu(registrationOptionsParent, L"CreatePopupMenu(Advanced registration)");
    addTo(advancedRegistrationMenu, ID_ADV_COM_REGISTRATION_TIMEOUT_MS, comRegistrationTimeoutLine);
    addTo(advancedRegistrationMenu, ID_ADV_COM_REGISTRATION_CANCEL_WAIT_MS, comRegistrationCancelWaitLine);
    addTo(advancedRegistrationMenu, ID_ADV_REGISTRATION_UNRESOLVED_BLOCK_MS, registrationUnresolvedBlockLine);
    endNestedMenu(registrationOptionsParent, advancedRegistrationMenu, g_ui.advancedRegistrationTitle);

    HMENU advancedPowerShellMenu = beginNestedMenu(registrationOptionsParent, L"CreatePopupMenu(Advanced PowerShell)");
    addTo(advancedPowerShellMenu, ID_ADV_POWER_SHELL_EXE, powerShellExeLine);
    addTo(advancedPowerShellMenu, ID_ADV_POWER_SHELL_POLL_MS, powerShellPollLine);
    addTo(advancedPowerShellMenu, ID_ADV_POWER_SHELL_TIMEOUT_MS, powerShellTimeoutLine);
    addTo(advancedPowerShellMenu, ID_ADV_POWER_SHELL_TERMINATE_WAIT_MS, powerShellTerminateWaitLine);
    addTo(advancedPowerShellMenu, ID_ADV_POWER_SHELL_OUTPUT_LIMIT, powerShellOutputLimitLine);
    endNestedMenu(registrationOptionsParent, advancedPowerShellMenu, g_ui.advancedPowerShellTitle);

    aip::AppendMenuSeparator(loggingMenu);
    addTo(loggingMenu, ID_ADV_LOG_BUFFER_LINES, logBufferLine);
    addTo(loggingMenu, ID_ADV_LOG_APPEND_LOCK_WAIT_MS, logAppendLockWaitLine);

    HMENU advancedPngSaveMenu = beginNestedMenu(advancedTuningMenu, L"CreatePopupMenu(Advanced PNG saving)");
    if(!TileInstanceModeRequested()){
    addTo(advancedPngSaveMenu, ID_ADV_SAVE_PNG_REPLACE_RETRIES, savePngReplaceRetriesLine);
    addTo(advancedPngSaveMenu, ID_ADV_SAVE_PNG_REPLACE_RETRY_DELAY_MS, savePngReplaceRetryDelayLine);
    }
    addTo(advancedPngSaveMenu, ID_ADV_KEEP_GDIPLUS_LOADED, g_ui.keepGdiPlusLoaded.c_str(), g_keepGdiPlusLoaded);
    endNestedMenu(advancedTuningMenu, advancedPngSaveMenu,TileInstanceModeRequested()?IniReadS(L"Strings",L"ProfileImageEngine",L"Image engine (profile)"):g_ui.advancedPngSaveTitle);

    HMENU advancedSingleInstanceMenu = beginNestedMenu(advancedTuningMenu, L"CreatePopupMenu(Advanced single instance)");
    addTo(advancedSingleInstanceMenu, ID_ADV_SINGLE_INSTANCE_SIGNAL_RETRIES, signalRetriesLine);
    addTo(advancedSingleInstanceMenu, ID_ADV_SINGLE_INSTANCE_SIGNAL_DELAY_MS, signalDelayLine);
    addTo(advancedSingleInstanceMenu, ID_ADV_ALREADY_RUNNING_ACTION, alreadyRunningLine);
    addTo(advancedSingleInstanceMenu, ID_ADV_SINGLE_INSTANCE_FAILURE_ACTION, singleInstanceLine);
    endNestedMenu(advancedTuningMenu, advancedSingleInstanceMenu, g_ui.advancedSingleInstanceTitle);
    endNestedMenu(advancedMenu, advancedTuningMenu, IniReadS(L"Strings", L"AdvancedTuningTitle", L"Tuning & internals"));

    endSection(advancedMenu, g_ui.advancedTitle);
    if(!showMenuAsDropdown) {
        // Internal separators from individual settings are not category boundaries.
        for(int i=GetMenuItemCount(m)-1;i>=0;--i) {
            MENUITEMINFOW item{sizeof(item)};item.fMask=MIIM_FTYPE;
            if(!GetMenuItemInfoW(m,i,TRUE,&item)||!(item.fType&MFT_SEPARATOR))continue;
            wchar_t following[512]{};GetMenuStringW(m,i+1,following,512,MF_BYPOSITION);
            if(!categoryHeaders.count(following))DeleteMenu(m,i,MF_BYPOSITION);
        }
    }
    AppendMenuChecked(m, MF_SEPARATOR, 0, nullptr);
    addTo(m, ID_EXIT, g_ui.exitText.c_str());
    ApplyMenuWording(m);
}

void Menu(HWND h)
{
    ReloadRuntimeSettingsFromIni();
    std::wstring startupReconcileError;
    if (!ReconcileDesktopStubStartupShortcutFromConfig(startupReconcileError))
        Log(L"[!] Could not synchronize the shell:startup shortcut: %s", startupReconcileError.c_str());
    EnsureIniStringDefaults();
    UpgradeRenamedStringDefaults();
    LoadUiStrings();
    if (TrayIconPresent())
    {
        DWORD tooltipError = ERROR_SUCCESS;
        if (!UpdateTrayIconTooltip(&tooltipError))
            LogWin32Failure(L"Shell_NotifyIconW(NIM_MODIFY tooltip)", tooltipError);
    }

    POINT pt; GetCursorPos(&pt);
    HMENU m = aip::CreateTrayPopupMenu();
    if (!m)
    {
        LogWin32Failure(L"CreatePopupMenu(root)");
        return;
    }
    bool showMenuAsDropdown = g_showMenuAsDropdown;

    if (g_shutdownState.IsRequested())
    {
        if (!ShutdownWorkPending())
        {
            DestroyMenu(m);
            if (!StartShutdownTeardownIfReady(h))
                PostQuitMessage(0);
            return;
        }

        std::wstring reason = FormatWide(g_ui.shutdownPendingReason.c_str(), CurrentShutdownReason().c_str());
        AppendMenuChecked(m, MF_STRING | MF_DISABLED, 0, g_ui.shutdownPendingTitle.c_str());
        AppendMenuChecked(m, MF_STRING | MF_DISABLED, 0, reason.c_str());
        if (!ShutdownTeardownStarted())
            AppendMenuChecked(m, MF_STRING, ID_CANCEL_SHUTDOWN, g_ui.cancelShutdown.c_str());
        AppendMenuChecked(m, MF_STRING, ID_FORCE_SHUTDOWN, g_ui.forceShutdown.c_str());

        SetForegroundWindow(h);
        UINT cmd = static_cast<UINT>(TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, pt.x, pt.y, 0, h, nullptr));
        DestroyMenu(m);
        AfterTrayPopupClosed(h);

        if (cmd == ID_CANCEL_SHUTDOWN)
            CancelRequestedShutdown(h);
        else if (cmd == ID_FORCE_SHUTDOWN)
            ForceShutdownNow();
        return;
    }

    bool startupInstalled = IniReadI(L"Settings", L"RunAtStartup", 0) != 0;
    std::wstring startupQueryError;
    if (!QueryDesktopStubStartupShortcutInstalled(startupInstalled, startupQueryError))
        Log(L"[!] Could not query the shell:startup shortcut: %s", startupQueryError.c_str());
    QueueDesktopStubPackagedStartupSync(true);
    PopulateDesktopStubTrayMenu(m, showMenuAsDropdown, startupInstalled);

    SetForegroundWindow(h);
    UINT cmd = static_cast<UINT>(TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,pt.x,pt.y,0,h,nullptr));
    DestroyMenu(m);
    AfterTrayPopupClosed(h);

    DispatchTrayCommand(h, cmd);
}
