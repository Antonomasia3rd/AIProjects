// Secondary tile management shares one INI and the resident content engine.
// Construction reads configuration/status only; pin and setup require a click.
#include "../secondary_tiles.h"
#include "../tile_lifecycle.h"
#include "ga_tile_status.inc"
static bool OpenEmbeddedNotesSignIn(HWND owner, int resource);

static std::vector<std::wstring> BuildTileStatusPagesIncludingGallery(const std::vector<aip::content::Snapshot>& prepared,
    const std::vector<GalleryStatusSnapshots>& gallery, const TileStatusLabels& labels, const std::wstring& submittedQueue,
    const std::wstring* destination = nullptr)
{
    std::vector<aip::content::Snapshot> ordinary;
    for (const auto& frame : prepared) if (frame.active && !frame.galleryFrame &&
        (!destination || frame.secondaryTileId == *destination)) ordinary.push_back(frame);
    std::vector<std::wstring> pages;
    if (!ordinary.empty()) pages = BuildTileStatusPagesWithLabels(ordinary, labels);
    for (const auto& window : gallery) {
        if (std::none_of(window.frames.begin(), window.frames.end(), [](const auto& frame) { return frame.active; })) continue;
        std::vector<aip::content::Snapshot> selected;
        for (const auto& frame : window.frames) if (!destination || frame.secondaryTileId == *destination) selected.push_back(frame);
        if (selected.empty()) continue;
        auto windowLabels = labels;
        if (window.submitted) windowLabels.queue = submittedQueue;
        const auto group = BuildTileStatusPagesWithLabels(selected, windowLabels);
        pages.insert(pages.end(), group.begin(), group.end());
    }
    if (pages.empty()) pages.push_back(labels.noSnapshot);
    return pages;
}
static std::vector<std::wstring> BuildCurrentTileStatusPages(const std::wstring* destination = nullptr)
{
#ifdef DESKTOPSTUB_TEST_GALLERY_STATUS_WINDOWS
    const auto gallery = DESKTOPSTUB_TEST_GALLERY_STATUS_WINDOWS();
#else
    const auto gallery = CurrentGalleryStatusWindows();
#endif
    return BuildTileStatusPagesIncludingGallery(CurrentSecondarySnapshots(), gallery, ReadTileStatusLabels(),
        IniReadS(L"Strings", L"TileStatusSubmittedQueue", L"Last successfully submitted image queue (Windows chooses the visible image)"), destination);
}

static constexpr UINT ID_SECONDARY_TILES_ENABLED = 28000;
static constexpr UINT ID_SECONDARY_TILES_INITIALIZE = 28001;
static constexpr UINT ID_SECONDARY_TILES_STATUS = 28002;
static constexpr UINT ID_SECONDARY_SOURCE_SIGN_IN = 28003;
static constexpr UINT ID_SECONDARY_SOURCE_ACCOUNT = 28004;
static constexpr UINT ID_SECONDARY_TILE_COMMANDS = 28100;
static constexpr UINT SECONDARY_TILE_COMMAND_STRIDE = 64;

static std::wstring SecondaryTileApiId(const std::wstring& key)
{
    const auto* descriptor = aip::content::FindSecondaryTileDescriptor(key);
    return descriptor ? L"AipSource_" + std::wstring(descriptor->id) : L"";
}

static bool ReadSecondaryTileMenuText(const std::wstring& text,
    aip::content::Configuration& content, aip::content::SecondaryTileConfiguration& tiles, std::wstring& error)
{
    const auto document = aip::ParseIniDocument(text);
    const auto read = [&](const wchar_t* section, const wchar_t* key, const wchar_t* fallback) {
        std::wstring value;
        return aip::ReadIniValueFromDoc(document, section, key, value) ? value : std::wstring(fallback);
    };
    aip::content::TileInstanceConfiguration instances;
    if (!ValidateTileInstanceHostConfiguration(read, instances, error)) return false;
    if (instances.configured) {
        content = {}; tiles = {};
        for (const auto& tile : instances.tiles) if (tile.primary) { content = tile.configuration; break; }
        return true;
    }
    aip::content::TileAppearance actionAppearance;
    return aip::content::ReadConfiguration(read, content, error, ContentAsusEventsFromDocument(document)) &&
        aip::content::ReadSecondaryTileConfiguration(read, content.entries.size(), tiles, error) &&
        aip::content::ReadTileAppearance(read, L"MediaActions", actionAppearance, error);
}

// Pure staging: add absent fields, grow Count only as required by saved mappings,
// and publish no partial text. Explicit activation fixes the primary at Content.1.
static constexpr const wchar_t* PrayerMappingRequired = L"Choose an existing content for Prayer Times; all 32 content slots are occupied.";
static bool StageSecondaryTileDefaultLayout(std::wstring& text, bool activate, std::wstring& error, int prayerMapping = 0)
{
    auto candidate = text;
    auto document = aip::ParseIniDocument(candidate);
    const auto missing = [&](const std::wstring& section, const wchar_t* key, const std::wstring& value) {
        std::wstring present;
        if (aip::ReadIniValueFromDoc(document, section.c_str(), key, present)) return true;
        if (!WriteContentProfileSetting(candidate, {section, key, value})) return false;
        document = aip::ParseIniDocument(candidate); return true;
    };
    const auto put = [&](const std::wstring& section, const wchar_t* key, const std::wstring& value) {
        return WriteContentProfileSetting(candidate, {section, key, value});
    };
    std::wstring savedCount;
    int count = 1;
    if (aip::ReadIniValueFromDoc(document, L"Content", L"Count", savedCount) &&
        !aip::content::ParseInt(savedCount, 1, aip::content::MaxEntries, count)) {
        error = L"Content.Count must be valid before adding source tiles."; return false;
    }
    if (!missing(L"Tiles", L"Enabled", L"0") || !missing(L"Content", L"Enabled", L"0") ||
        !missing(L"Content", L"CycleEnabled", L"0") || !missing(L"Content.1", L"Enabled", L"1") ||
        !missing(L"Content.1", L"Name", L"Wallpaper") || !missing(L"Content.1", L"Background", L"Wallpaper") ||
        !missing(L"Content.1", L"TextSources", L"CustomText")) {
        error = L"Could not stage the primary content defaults."; return false;
    }
    for (const auto& descriptor : aip::content::SecondaryTiles) {
        const auto section = aip::content::SecondaryTileSection(descriptor.id);
        int defaultMapping = descriptor.content;
        bool appendPrayer = false;
        std::wstring existingMapping;
        if (std::wstring(descriptor.id) == L"prayer" && !aip::ReadIniValueFromDoc(document, section.c_str(), L"Content", existingMapping)) {
            defaultMapping = 0;
            for (int slot = 2; slot <= aip::content::MaxEntries; ++slot) {
                if (slot <= count) continue;
                const auto entryName = L"Content." + std::to_wstring(slot);
                const bool occupied = std::any_of(document.begin(), document.end(), [&](const auto& entry) { return IEquals(entry.name, entryName); });
                if (!occupied) { defaultMapping = slot; break; }
            }
            if (!defaultMapping) {
                if (prayerMapping < 1 || prayerMapping > count) { error = PrayerMappingRequired; return false; }
                defaultMapping = prayerMapping; appendPrayer = true;
            }
        }
        if (!missing(section, L"Enabled", descriptor.defaultEnabled ? L"1" : L"0") || !missing(section, L"Name", descriptor.name) ||
            !missing(section, L"Content", std::to_wstring(defaultMapping)) ||
            !missing(section, L"Background", L"Transparent") || !missing(section, L"Branding", L"Name") ||
            !missing(section, L"BackgroundColor", L"Auto")) {
            error = L"Could not stage a source tile mapping."; return false;
        }
        std::wstring mapping;
        int index = descriptor.content;
        if (!aip::ReadIniValueFromDoc(document, section.c_str(), L"Content", mapping) ||
            !aip::content::ParseInt(mapping, 1, aip::content::MaxEntries, index)) {
            error = L"A source tile has an invalid content mapping."; return false;
        }
        count = std::max(count, index);
        const auto entry = L"Content." + std::to_wstring(index);
        if (!missing(entry, L"Enabled", L"1") || !missing(entry, L"Name", descriptor.name) ||
            !missing(entry, L"Background", descriptor.background) || !missing(entry, L"ImagePath", L"") ||
            !missing(entry, L"TextSources", descriptor.source) || !missing(entry, L"Text", L"") ||
            !missing(entry, L"SecondaryText", L"") || !missing(entry, L"BadgeText", L"") ||
            !missing(entry, L"RssItem", L"1") || !missing(entry, L"NotesResource", aip::content::NotesResources[descriptor.notesResource].value) ||
            !missing(entry, L"NotesDetail", L"Summary") || (activate && !put(entry, L"Enabled", L"1"))) {
            error = L"Could not stage a source tile's content defaults."; return false;
        }
        if (appendPrayer) {
            std::wstring sources; aip::ReadIniValueFromDoc(document, entry.c_str(), L"TextSources", sources);
            std::vector<std::wstring> parsed;
            if (!aip::content::ParseSources(sources, parsed)) { error = L"The chosen content has an invalid source list."; return false; }
            if (std::find(parsed.begin(), parsed.end(), L"PrayerTimes") == parsed.end()) {
                if (!sources.empty()) sources += L",";
                sources += L"PrayerTimes";
                if (!put(entry, L"TextSources", sources)) return false;
            }
        }
    }
    if (!put(L"Content", L"Count", std::to_wstring(count)) || (activate &&
        (!put(L"Content", L"Enabled", L"1") || !put(L"Tiles", L"Enabled", L"1") || !put(L"Content", L"CycleEnabled", L"0")))) {
        error = L"Could not stage the source tile mode."; return false;
    }
    aip::content::Configuration content;
    aip::content::SecondaryTileConfiguration tiles;
    if (!ReadSecondaryTileMenuText(candidate, content, tiles, error)) return false;
    text = std::move(candidate); error.clear(); return true;
}

#ifdef DESKTOPSTUB_INERT_HARDWARE
static int (*g_testPrayerMappingChoice)(HWND) = nullptr;
#endif
static int ChoosePrayerContentMapping(HWND owner)
{
#ifdef DESKTOPSTUB_INERT_HARDWARE
    return g_testPrayerMappingChoice ? g_testPrayerMappingChoice(owner) : 0;
#else
    HMENU menu = CreatePopupMenu(); if (!menu) return 0;
    aip::AppendTrayMenuItem(menu, 0, SecondaryTileUiString(L"PrayerMappingPrompt", L"Choose a content; PrayerTimes is added to its existing text sources."), false, false);
    const int count = IniReadClampedI(L"Content", L"Count", 1, 1, aip::content::MaxEntries);
    for (int slot = 1; slot <= count; ++slot) aip::AppendTrayMenuItem(menu, static_cast<UINT>(slot),
        std::to_wstring(slot) + L". " + ContentMenuValue(IniReadS((L"Content." + std::to_wstring(slot)).c_str(), L"Name", L"Content")), false, true);
    POINT point{}; GetCursorPos(&point); if (owner) SetForegroundWindow(owner);
    const auto selected = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, point.x, point.y, 0, owner, nullptr);
    DestroyMenu(menu); if (owner) AfterTrayPopupClosed(owner);
    return selected >= 1 && static_cast<UINT>(selected) <= static_cast<UINT>(count) ? static_cast<int>(selected) : 0;
#endif
}

static bool SaveSecondaryTileMenuSettings(HWND owner, const std::vector<aip::IniSetting>& settings,
    bool initialize = false, bool activate = false)
{
    std::wstring error;
    const auto commit = [&](int prayerMapping) { return MutateDesktopStubIniWithWait([&](std::wstring& text) {
        auto candidate = text;
        if (initialize && !StageSecondaryTileDefaultLayout(candidate, activate, error, prayerMapping)) return false;
        for (auto setting : settings) {
            if (!NormalizeDesktopStubTypedSetting(setting.section, setting.key, setting.value, error) ||
                !WriteContentProfileSetting(candidate, setting)) {
                if (error.empty()) error = L"A tile or source setting cannot be stored in the single-line INI format.";
                return false;
            }
        }
        if (!StageExplicitSourceTileNameIntents(candidate, settings, error)) return false;
        aip::content::Configuration content;
        aip::content::SecondaryTileConfiguration tiles;
        if (!ReadSecondaryTileMenuText(candidate, content, tiles, error)) return false;
        text = std::move(candidate); return true;
    }, CurrentIniWriteLockWaitMs()); };
    bool saved = commit(0);
    if (!saved && initialize && error == PrayerMappingRequired) {
        const auto mapping = ChoosePrayerContentMapping(owner);
        if (!mapping) return false;
        error.clear(); saved = commit(mapping);
    }
    if (!saved) {
        if (error.empty()) error = L"The tile configuration could not be saved; no partial change was applied.";
        DESKTOPSTUB_CONTENT_MESSAGEBOX(owner, error.c_str(), L"Tiles", MB_OK | MB_ICONWARNING); return false;
    }
    const bool appearanceChanged = std::any_of(settings.begin(), settings.end(), [](const auto& setting) {
        const auto section = aip::content::Lower(setting.section), key = aip::content::Lower(setting.key);
        return (section.compare(0, 5, L"tile.") == 0 || section == L"mediaactions") &&
            (key == L"background" || key == L"branding" || key == L"backgroundcolor");
    });
    if (appearanceChanged) RequestRefreshExistingSecondaryTileLogos(g_hwnd, true);
    ObserveExplicitSourceTileNameSettings(settings);
    WakePollThread(); return true;
}

static void AppendTileAppearanceMenu(HMENU parent, const std::wstring& section, UINT base)
{
    aip::content::TileAppearance appearance; std::wstring error;
    aip::content::ReadTileAppearance(IniReadS, section, appearance, error);
    HMENU menu = aip::BeginTrayNestedMenu(parent);
    aip::AppendTrayMenuItem(menu, base, L"Transparent background", appearance.background == L"Transparent", true);
    aip::AppendTrayMenuItem(menu, base + 1, L"Color background", appearance.background == L"Color", true);
    aip::AppendTrayMenuItem(menu, base + 7, L"Custom background color...", false, true);
    aip::AppendTrayMenuItem(menu, base + 8, L"Use topic color for Color background", appearance.backgroundColor == L"Auto", true);
    HMENU branding = aip::BeginTrayNestedMenu(menu);
    for (UINT index = 0; index < _countof(aip::content::TileBrandingChoices); ++index)
        aip::AppendTrayMenuItem(branding, base + 2 + index, aip::content::TileBrandingChoices[index],
            appearance.branding == aip::content::TileBrandingChoices[index], true);
    aip::EndTrayNestedMenu(menu, branding, L"Branding (name and corner icon)");
    aip::EndTrayNestedMenu(parent, menu, L"Appearance");
}
static bool DispatchTileAppearanceCommand(HWND owner, UINT command, UINT base, const std::wstring& section)
{
    if (command < base || command > base + 8) return false;
    const auto action = command - base;
    if (action < 2) SaveSecondaryTileMenuSettings(owner, {{section, L"Background", action ? L"Color" : L"Transparent"}});
    else if (action < 7) SaveSecondaryTileMenuSettings(owner, {{section, L"Branding", aip::content::TileBrandingChoices[action - 2]}});
    else if (action == 7) {
        auto color = IniReadS(section.c_str(), L"BackgroundColor", L"Auto");
        if (ShowTextInputDialog(owner, L"Tile background", L"Color as #RRGGBB, or Auto for this tile's topic color", color, true) == IDOK)
            SaveSecondaryTileMenuSettings(owner, {{section, L"Background", L"Color"}, {section, L"BackgroundColor", color}});
    } else SaveSecondaryTileMenuSettings(owner, {{section, L"BackgroundColor", L"Auto"}});
    return true;
}

static bool SecondaryTilePinUiAvailable()
{
#ifdef DESKTOPSTUB_INERT_HARDWARE
    return false;
#else
    return CurrentProcessHasPackageIdentity();
#endif
}

static void AppendTilePinCommandsForState(HMENU menu, aip::content::TilePinMenuState state, UINT pin, UINT unpin, UINT retry)
{
    if (state == aip::content::TilePinMenuState::Pinned)
        aip::AppendTrayMenuItem(menu, unpin, SecondaryTileUiString(L"UnpinTile", L"Unpin from Start..."), false, true);
    else if (state == aip::content::TilePinMenuState::Unpinned)
        aip::AppendTrayMenuItem(menu, pin, SecondaryTileUiString(L"PinTile", L"Pin tile..."), false, true);
    else if (state == aip::content::TilePinMenuState::Unknown)
        aip::AppendTrayMenuItem(menu, retry, SecondaryTileUiString(L"CheckTilePinStatus", L"Check pin status..."), false, true);
    else
        aip::AppendTrayMenuItem(menu, 0, SecondaryTileUiString(L"TilePinStatusUnavailable", L"Pin status requires the registered app"), false, false);
}
static void AppendSecondaryTilePinCommands(HMENU menu, const std::wstring& id, UINT pin, UINT unpin, UINT retry, bool configured = true)
{
    AppendTilePinCommandsForState(menu, aip::content::TilePinState(SecondaryTilePinUiAvailable() && configured,
        SecondaryTileInventoryReady(), SecondaryTileExists(id)), pin, unpin, retry);
}

static void ShowSelectedTileStatus(HWND owner, const std::wstring& destination, const std::wstring& name)
{
    const auto pages = BuildCurrentTileStatusPages(&destination);
#ifdef DESKTOPSTUB_TEST_PAGED_TEXT_DIALOG
    DESKTOPSTUB_TEST_PAGED_TEXT_DIALOG(owner, name.c_str(), pages);
#else
    ShowPagedTextDialog(owner, name.c_str(), pages);
#endif
}

static void AppendSecondaryTilesMenu(HMENU menu)
{
    const bool canPin = SecondaryTilePinUiAvailable();
    aip::AppendTrayMenuItem(menu, ID_SECONDARY_TILES_INITIALIZE, SecondaryTileUiString(L"SourceTilesSetup", L"Set up source contents..."), false, true);
    aip::AppendTrayMenuItem(menu, ID_SECONDARY_TILES_STATUS, SecondaryTileUiString(L"AllTileContents", L"All tile contents..."), false, true);
    if (!canPin) aip::AppendTrayMenuItem(menu, 0, L"Pinning requires the registered app; setup remains available", false, false);
    aip::AppendMenuSeparator(menu);
    const int count = IniReadClampedI(L"Content", L"Count", 1, 1, aip::content::MaxEntries);
    for (UINT index = 0; index < aip::content::SecondaryTileCount; ++index) {
        const auto& descriptor = aip::content::SecondaryTiles[index];
        const auto section = aip::content::SecondaryTileSection(descriptor.id);
        const auto name = IniReadS(section.c_str(), L"Name", descriptor.name);
        const UINT base = ID_SECONDARY_TILE_COMMANDS + index * SECONDARY_TILE_COMMAND_STRIDE;
        HMENU child = aip::BeginTrayNestedMenu(menu);
        AppendSecondaryTilePinCommands(child, SecondaryTileApiId(descriptor.id), base + 1, base + 2, base);
        aip::AppendTrayMenuItem(child, base + 4, L"Source and sign-in settings...", false, true);
        aip::AppendTrayMenuItem(child, base + 5, L"Rename...", false, true);
        AppendTileAppearanceMenu(child, section, base + 6);
        AppendTextPresentationMenu(child,section,index+1);
        HMENU mappings = aip::BeginTrayNestedMenu(child);
        const int mapping = IniReadClampedI(section.c_str(), L"Content", descriptor.content, 1, aip::content::MaxEntries);
        for (int slot = 1; slot <= count; ++slot) {
            const auto entry = L"Content." + std::to_wstring(slot);
            aip::AppendTrayMenuItem(mappings, base + 16 + slot - 1,
                std::to_wstring(slot) + L". " + ContentMenuValue(IniReadS(entry.c_str(), L"Name", L"Content")), slot == mapping, true);
        }
        aip::EndTrayNestedMenu(child, mappings, L"Content shown by this tile");
        aip::EndTrayNestedMenu(menu, child, ContentMenuValue(name));
    }
}

static bool EditSecondaryNotesAccount(HWND owner, int resource)
{
    const auto section = L"Notes." + std::wstring(aip::content::NotesResources[resource].value);
    const auto savedUid = IniReadS(section.c_str(), L"UID", L"");
    std::wstring uid = savedUid, token, user;
    struct SecretWiper {
        std::wstring& value;
        ~SecretWiper() {
            if (!value.empty()) SecureZeroMemory(&value[0], value.size() * sizeof(wchar_t));
            value.clear();
        }
    };
    SecretWiper wipeToken{token}, wipeUser{user};
    const auto title = std::wstring(aip::notes::SignInGames[resource].name) + L" account";
    if (ShowTextInputDialog(owner, title.c_str(), L"This game's UID (shown in the in-game profile; not the HoYoLAB account ID)", uid, true) != IDOK ||
        ShowTextInputDialog(owner, title.c_str(), L"HoYoLAB login token: both blank fields keep saved credentials; new values are stored in this INI", token, true, true) != IDOK ||
        ShowTextInputDialog(owner, title.c_str(), L"HoYoLAB account identifier: provide both login fields when replacing credentials", user, true, true) != IDOK) return false;
    if (uid.empty() || token.empty() != user.empty()) {
        DESKTOPSTUB_CONTENT_MESSAGEBOX(owner, L"Enter a game UID and either both replacement login fields or leave both blank to keep saved credentials.", L"Game account", MB_OK | MB_ICONWARNING); return false;
    }
    std::vector<aip::IniSetting> changes{{section, L"UID", uid}};
    if (aip::Trim(uid) != aip::Trim(savedUid)) changes.push_back({section, L"Server", L""});
    if (!token.empty()) {
        const bool protect = IniReadI(L"Settings", L"ProtectCredentialsWithDpapi", 0) != 0;
        changes = aip::notes::ClearAccountSettings(resource);
        changes.push_back({section, L"UID", uid});
        if (protect) {
            std::wstring protectedToken, protectedUser;
            try {
                protectedToken = aip::ProtectSecretForCurrentUser(token);
                protectedUser = aip::ProtectSecretForCurrentUser(user);
            } catch (...) {
                protectedToken.clear();
                protectedUser.clear();
            }
            if (protectedToken.empty() || protectedUser.empty()) {
                DESKTOPSTUB_CONTENT_MESSAGEBOX(owner, L"Could not protect HoYoLAB credentials with Windows DPAPI.", L"Game account", MB_OK | MB_ICONERROR); return false;
            }
            changes.push_back({section, L"LTokenProtected", protectedToken});
            changes.push_back({section, L"LTUidProtected", protectedUser});
        } else {
            changes.push_back({section, L"LToken", token});
            changes.push_back({section, L"LTUid", user});
        }
    }
    if (!SaveSecondaryTileMenuSettings(owner, changes)) return false;
    RequestContentNotesRefresh(resource); return true;
}

// Explicit activation/setup route. Cookie import is confined to the dedicated
// embedded HoYoLAB view after the user's explicit import action.
static bool OpenSecondaryTileSetup(HWND owner, const std::wstring& key)
{
    const auto* descriptor = aip::content::FindSecondaryTileDescriptor(key);
    if (!descriptor) return false;
    HMENU menu = CreatePopupMenu(); if (!menu) return false;
    if (std::wstring(descriptor->source) == L"Notes") {
        aip::AppendTrayMenuItem(menu, ID_SECONDARY_SOURCE_SIGN_IN, L"Sign in to HoYoLAB inside this app...", false, true);
        aip::AppendTrayMenuItem(menu, ID_SECONDARY_SOURCE_ACCOUNT, L"Set up this game account...", false, true);
        aip::AppendTrayMenuItem(menu, ID_NOTES_SETTINGS + 64 + descriptor->notesResource, L"Import saved login cookie JSON...", false, true);
        for (UINT field = 0; field < _countof(g_notesAccountKeys); ++field)
            aip::AppendTrayMenuItem(menu, ID_NOTES_SETTINGS + 16 + descriptor->notesResource * 8 + field, g_notesAccountKeys[field], false, true);
        aip::AppendTrayMenuItem(menu, ID_NOTES_SETTINGS + 16 + descriptor->notesResource * 8 + 6, L"Refresh this game", false, true);
        aip::AppendTrayMenuItem(menu, ID_NOTES_SETTINGS + 16 + descriptor->notesResource * 8 + 7, L"Clear this account", false, true);
    } else if (std::wstring(descriptor->id) == L"rss") {
        aip::AppendTrayMenuItem(menu, ID_RSS_FEED_URL, L"Set feed URL...", false, true);
        aip::AppendTrayMenuItem(menu, ID_RSS_FEED_UPDATE_INTERVAL, L"Refresh interval", false, true);
        aip::AppendTrayMenuItem(menu, ID_RSS_FEED_MAX_ITEMS, L"Number of headlines", false, true);
    } else if (std::wstring(descriptor->id) == L"discord") {
        for (UINT option = 0; option < _countof(g_discordOptions); ++option)
            aip::AppendTrayMenuItem(menu, ID_DISCORD_SETTINGS + option, g_discordOptions[option].label, false, true);
        aip::AppendTrayMenuItem(menu, ID_DISCORD_SETTINGS + 80, L"Create an advanced profile...", false, true);
        HMENU advanced = aip::BeginTrayNestedMenu(menu);
        const auto options = aip::discord::ProfileOptions();
        for (UINT option = 0; option < options.size(); ++option)
            aip::AppendTrayMenuItem(advanced, ID_DISCORD_PROFILE_OPTION + option, options[option].label, false, true);
        aip::EndTrayNestedMenu(menu, advanced, L"Advanced profile options");
    } else if (std::wstring(descriptor->id) == L"prayer") {
        AppendPrayerSettingsMenu(menu);
    } else {
        aip::AppendTrayMenuItem(menu, 0, L"Now playing uses Windows' current media session", false, false);
        AppendSmtcDisplaySettingsMenu(menu);
        aip::AppendTrayMenuItem(menu, ID_SECONDARY_TILES_STATUS, L"Tile status and setup information...", false, true);
    }
    POINT point{}; GetCursorPos(&point); if (owner) SetForegroundWindow(owner);
    const UINT command = static_cast<UINT>(TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, point.x, point.y, 0, owner, nullptr));
    DestroyMenu(menu); if (owner) AfterTrayPopupClosed(owner);
    if (command == ID_SECONDARY_SOURCE_SIGN_IN) {
        OpenEmbeddedNotesSignIn(owner, descriptor->notesResource);
    } else if (command == ID_SECONDARY_SOURCE_ACCOUNT) EditSecondaryNotesAccount(owner, descriptor->notesResource);
    else if (command == ID_SECONDARY_TILES_STATUS) ShowSelectedTileStatus(owner, SecondaryTileApiId(descriptor->id), IniReadS(aip::content::SecondaryTileSection(descriptor->id).c_str(), L"Name", descriptor->name));
    else if (command) DispatchTrayCommand(owner, command);
    return true;
}

static bool DispatchSecondaryTilesCommand(HWND owner, UINT command)
{
    if (command == ID_SECONDARY_TILES_INITIALIZE) {
        if (DESKTOPSTUB_CONTENT_MESSAGEBOX(owner, SecondaryTileUiString(L"SourceTilesSetupPrompt", L"Prepare the source contents? Missing fields are added; existing layout fields and login details are kept. Pin a tile to update it; Windows Start controls whether its Live Tile is shown.").c_str(), L"Source tiles", MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) == IDYES)
            SaveSecondaryTileMenuSettings(owner, {}, true, false);
        return true;
    }
    if (command == ID_SECONDARY_TILES_ENABLED) return true; // Retired UI command; pin membership determines updates.
    if (command == ID_SECONDARY_TILES_STATUS) {
        const auto pages = BuildCurrentTileStatusPages();
#ifdef DESKTOPSTUB_TEST_PAGED_TEXT_DIALOG
        DESKTOPSTUB_TEST_PAGED_TEXT_DIALOG(owner, L"Tiles", pages);
#else
        ShowPagedTextDialog(owner, L"Tiles", pages);
#endif
        return true;
    }
    if (command < ID_SECONDARY_TILE_COMMANDS || command >= ID_SECONDARY_TILE_COMMANDS + aip::content::SecondaryTileCount * SECONDARY_TILE_COMMAND_STRIDE) return false;
    const UINT index = (command - ID_SECONDARY_TILE_COMMANDS) / SECONDARY_TILE_COMMAND_STRIDE;
    const UINT action = (command - ID_SECONDARY_TILE_COMMANDS) % SECONDARY_TILE_COMMAND_STRIDE;
    const auto& descriptor = aip::content::SecondaryTiles[index];
    const auto section = aip::content::SecondaryTileSection(descriptor.id);
    if (DispatchTileAppearanceCommand(owner, command, ID_SECONDARY_TILE_COMMANDS + index * SECONDARY_TILE_COMMAND_STRIDE + 6, section)) return true;
    if (action == 0) { RequestSecondaryTileList(owner); return true; } // Explicit inventory retry; no pin mutation.
    if (action == 1) {
        if (SaveSecondaryTileMenuSettings(owner, {}, true, false))
            RequestPinSecondaryTile(owner, SecondaryTileApiId(descriptor.id), IniReadS(section.c_str(), L"Name", descriptor.name));
        return true;
    }
    if (action == 2) { RequestUnpinSecondaryTile(owner, SecondaryTileApiId(descriptor.id)); return true; }
    if (action == 3) { ShowSelectedTileStatus(owner, SecondaryTileApiId(descriptor.id), IniReadS(section.c_str(), L"Name", descriptor.name)); return true; }
    if (action == 4) return OpenSecondaryTileSetup(owner, descriptor.id);
    if (action == 5) {
        auto name = IniReadS(section.c_str(), L"Name", descriptor.name);
        if (ShowTextInputDialog(owner, L"Tile name", L"Name shown for this source tile", name, true) == IDOK)
            SaveSecondaryTileMenuSettings(owner, {{section, L"Name", name}});
        return true;
    }
    if (action >= 16 && action < 16 + aip::content::MaxEntries) {
        const auto content = std::to_wstring(action - 16 + 1);
        SaveSecondaryTileMenuSettings(owner, {{section, L"Content", content}}); return true;
    }
    return false;
}

#include "ga_notes_signin.inc"
