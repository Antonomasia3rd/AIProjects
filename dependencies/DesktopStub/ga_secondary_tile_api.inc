// Explicit Start pin/unpin actions. Default/inert smoke never enters WinRT or
// creates a window. Native completion delegates post plain mailbox records;
// all WinRT state/results and owning windows are released on the UI thread.
#include "../secondary_tiles.h"
#include "../secondary_tile_anchor.h"
#include "../gallery_pin_changes.h"
#include "../secondary_tile_rename.h"
#include "../tile_instance_metadata.h"
#include "../tile_actions.h"
#include "../tile_visual_assets.inc"
#include "../winrt_activation.h"
#include <winrt/Windows.UI.StartScreen.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.UI.h>
#include <winrt/Windows.UI.Popups.h>
#include <shobjidl.h>
#include <deque>
#include <set>

static constexpr UINT WM_APP_SECONDARY_TILE_COMPLETE = WM_APP + 113;
static constexpr UINT WM_APP_SECONDARY_APPEARANCE_CHANGED = WM_APP + 115;
static constexpr UINT WM_APP_GALLERY_SETUP_READY = WM_APP + 116;
static constexpr UINT WM_APP_SECONDARY_PIN_INVENTORY = WM_APP + 117;
static constexpr UINT WM_APP_SECONDARY_NAMES_CHANGED = WM_APP + 118;
static constexpr UINT_PTR GALLERY_HISTORY_TIMER = 0x47414c53;
static void WakePollThread();
static bool RequestRefreshExistingSecondaryTileLogos(HWND owner, bool force = false);
static bool RequestSecondaryTileList(HWND owner);
static void StartNextSecondaryPin();
static void StartNextSourceTileRename();
static bool RequestRenameExistingSourceTiles(HWND owner, const aip::content::SourceTileNames& names);
static aip::content::AppearanceRefreshNotice g_secondaryAppearanceNotice;
static aip::content::SecondaryPinBatch g_secondaryPinBatch;
static aip::content::SecondaryPinBatch g_secondaryUnpinBatch;
struct RetiredGalleryPin { std::wstring profile, group; };
static std::map<std::wstring, RetiredGalleryPin> g_retiredGalleryPins;
static aip::content::SecondaryPinInventory g_secondaryPinInventory;
static aip::content::SourceTileNameNotice g_sourceTileNameNotice;
#ifdef DESKTOPSTUB_INERT_HARDWARE
static bool (*g_testSourceRenamePost)(HWND, UINT) = nullptr;
static bool (*g_testSourceRenameRequest)(HWND, const aip::content::SourceTileNames&) = nullptr;
#endif
static std::set<std::wstring> CachedSecondaryTileIds() { return g_secondaryPinInventory.Snapshot(); }
static bool SecondaryTileInventoryReady() { return g_secondaryPinInventory.Known(); }
static std::wstring SecondaryTileUiString(const wchar_t* key, const wchar_t* fallback) { return IniReadS(L"Strings", key, fallback); }
static void CompleteGallerySetup(HWND owner);
static bool RetiredGalleryPinStillRemoved(const std::wstring& id)
{
    const auto retired = g_retiredGalleryPins.find(id);
    if (retired == g_retiredGalleryPins.end()) return false;
    std::wstring profile;
    { std::lock_guard<std::mutex> lock(g_pathMutex); profile = aip::MakeAbsolutePath(g_iniPath); }
    if (profile != retired->second.profile) return false;
    aip::gallery::Configuration current; std::wstring error;
    if (!ReadGalleryConfiguration(current, error) || current.groupId != retired->second.group) return false;
    return std::none_of(current.tiles.begin(), current.tiles.end(), [&](const auto& tile) {
        return aip::gallery::NativeTileId(current.groupId, tile.id) == id;
    });
}
struct GalleryPinHistory {
    bool ready = false, pending = false;
    std::set<std::wstring> ids;
    std::wstring error;
};
static GalleryPinHistory g_galleryPinHistory;
static bool StageExplicitSourceTileNameIntents(std::wstring& text, const std::vector<aip::IniSetting>& settings, std::wstring& error)
{
    const auto document = aip::ParseIniDocument(text);
    const auto read = [&](const wchar_t* section, const wchar_t* key, const wchar_t* fallback) {
        std::wstring value; return aip::ReadIniValueFromDoc(document, section, key, value) ? value : std::wstring(fallback);
    };
    aip::content::SourceTileNames configured;
    if (!aip::content::ReadSourceTileNames(read, configured, error)) return false;
    aip::content::SourceTileNames edits;
    for (const auto& setting : settings) {
        const auto section = aip::content::Lower(aip::content::Trim(setting.section));
        if (aip::content::Lower(aip::content::Trim(setting.key)) != L"name" || section.compare(0, 5, L"tile.") != 0) continue;
        const auto found = configured.find(L"AipSource_" + section.substr(5));
        if (found != configured.end()) edits[section.substr(5)] = found->second;
    }
    if (edits.empty()) return true;
    aip::content::SourceTileNameIntents existing; std::uint64_t sequence = 0;
    if (!aip::content::ReadSourceTileNameIntents(read, existing, sequence, error)) return false;
    auto candidate = text;
    for (auto& edit : edits) {
        if (!aip::content::NormalizeTileInstanceSetting(aip::content::TileInstanceSection(edit.first), L"Name", edit.second, error) ||
            sequence == (std::numeric_limits<std::uint64_t>::max)()) {
            if (error.empty()) error = L"Source tile name intent sequence cannot advance.";
            return false;
        }
        const auto wire = std::to_wstring(++sequence) + L":" + edit.second;
        if (!aip::WriteIniValueToText(candidate, aip::content::SourceTileNameStateSection, edit.first.c_str(), wire)) return false;
    }
    if (!aip::WriteIniValueToText(candidate, aip::content::SourceTileNameStateSection, L"Sequence", std::to_wstring(sequence))) return false;
    text = std::move(candidate); return true;
}
static bool ReadCurrentSourceTileNameIntents(aip::content::SourceTileNameIntents& intents)
{
    std::uint64_t sequence = 0; std::wstring error;
    return aip::content::ReadSourceTileNameIntents(IniReadS, intents, sequence, error);
}
static bool PersistSourceTileNameRequests(const aip::content::SourceTileNames& names, aip::content::SourceTileNameIntents& accepted)
{
    std::wstring error;
    return MutateDesktopStubIniWithWait([&](std::wstring& text) {
        const auto document = aip::ParseIniDocument(text);
        const auto read = [&](const wchar_t* section, const wchar_t* key, const wchar_t* fallback) {
            std::wstring value; return aip::ReadIniValueFromDoc(document, section, key, value) ? value : std::wstring(fallback);
        };
        aip::content::SourceTileNameIntents existing; std::uint64_t sequence = 0;
        if (!aip::content::ReadSourceTileNameIntents(read, existing, sequence, error)) return false;
        aip::content::SourceTileNames configured;
        if (!aip::content::ReadSourceTileNames(read, configured, error)) return false;
        std::vector<aip::IniSetting> edits;
        for (const auto& name : names) {
            const auto configuredName = configured.find(name.first);
            if (configuredName == configured.end() || configuredName->second != name.second) continue;
            const auto found = existing.find(name.first);
            if (found == existing.end() || found->second.name != name.second) edits.push_back({aip::content::TileInstanceSection(name.first.substr(10)), L"Name", name.second});
            else accepted[name.first] = found->second;
        }
        if (!StageExplicitSourceTileNameIntents(text, edits, error)) return false;
        const auto fresh = aip::ParseIniDocument(text);
        aip::content::SourceTileNameIntents all;
        if (!aip::content::ReadSourceTileNameIntents([&](const wchar_t* section, const wchar_t* key, const wchar_t* fallback) {
            std::wstring value; return aip::ReadIniValueFromDoc(fresh, section, key, value) ? value : std::wstring(fallback);
        }, all, sequence, error)) return false;
        for (const auto& edit : edits) accepted[L"AipSource_" + edit.section.substr(5)] = all.at(L"AipSource_" + edit.section.substr(5));
        return true;
    }, CurrentIniWriteLockWaitMs());
}
static bool ClearSourceTileNameIntent(const std::wstring& id, std::uint64_t revision, const std::wstring& name)
{
    if (id.compare(0, 10, L"AipSource_") != 0 || !aip::content::ValidTileInstanceId(id.substr(10))) return false;
    return MutateDesktopStubIniWithWait([&](std::wstring& text) {
        const auto document = aip::ParseIniDocument(text);
        std::wstring wire;
        if (!aip::ReadIniValueFromDoc(document, aip::content::SourceTileNameStateSection, id.substr(10).c_str(), wire) ||
            wire != std::to_wstring(revision) + L":" + name) return true;
        return aip::WriteIniValueToText(text, aip::content::SourceTileNameStateSection, id.substr(10).c_str(), L"");
    }, CurrentIniWriteLockWaitMs());
}

static bool FindConfiguredGalleryTile(const std::wstring& id, aip::gallery::Configuration& configuration,
    aip::gallery::TileConfiguration& result)
{
    std::wstring error;
    if (!ReadGalleryConfiguration(configuration, error)) return false;
    for (const auto& tile : configuration.tiles)
        if (!id.empty() && id == aip::gallery::NativeTileId(configuration.groupId, tile.id)) { result = tile; return true; }
    return false;
}
static bool GalleryTilePinReady(const std::wstring& id)
{
    aip::gallery::Configuration configuration; aip::gallery::TileConfiguration tile;
    if (!FindConfiguredGalleryTile(id, configuration, tile) || aip::gallery::EffectiveFolder(configuration, tile).empty()) return false;
    std::wstring profile; { std::lock_guard<std::mutex> lock(g_pathMutex); profile = g_iniPath; }
    aip::gallery::Ledger ledger; std::wstring error;
    return ReadGalleryLedgerNative(aip::gallery::runtime::LedgerPath(aip::MakeAbsolutePath(profile)), ledger, error) ==
        aip::gallery::runtime::ReadResult::Ok && ledger.groupId == configuration.groupId;
}

struct SecondaryAppearanceView {
    std::wstring profile, fingerprint;
    unsigned long long revision = 0;
    bool valid = false, namesValid = false;
    aip::content::SourceTileNames names;
    aip::content::SourceTileNameIntents intents, matchingIntents;
};
static std::mutex g_secondaryAppearanceViewMutex;
static std::shared_ptr<const SecondaryAppearanceView> g_secondaryAppearanceView;
#ifdef DESKTOPSTUB_INERT_HARDWARE
static std::atomic<unsigned long long> g_testSecondaryAppearanceParses{0};
#endif
static bool CurrentSecondaryAppearanceFingerprint(std::wstring& result, aip::content::SourceTileNames* names = nullptr,
    aip::content::SourceTileNameIntents* intents = nullptr)
{
    // Normal freshness and path-lock checks precede every cache hit. The
    // immutable derived view avoids copying/parsing the full INI on idle polls.
    std::wstring profile;
    { std::lock_guard<std::mutex> lock(g_pathMutex); profile = aip::MakeAbsolutePath(g_iniPath); }
    if (profile.empty()) return false;
    std::vector<IniSectionData> document;
    unsigned long long revision = 0;
    std::shared_ptr<const SecondaryAppearanceView> view;
    std::unique_lock<std::mutex> viewLock(g_secondaryAppearanceViewMutex, std::defer_lock);
    {
        aip::IniWriteMutexGuard snapshotScope(profile, CurrentIniWriteLockWaitMs());
        if (!snapshotScope.IsLocked()) return false;
        std::lock_guard<std::mutex> pathLock(g_pathMutex);
        if (!IEquals(profile, aip::MakeAbsolutePath(g_iniPath))) return false;
        std::vector<IniEntry> refreshed; bool cacheReady = false;
        ReadIniSectionCached(L"MediaActions", refreshed, &cacheReady);
        if (!cacheReady) return false;
        viewLock.lock();
        std::lock_guard<std::mutex> cacheLock(g_iniCacheMutex);
        if (!g_iniCacheLoaded || !IEquals(profile, g_iniCacheProfile)) return false;
        revision = g_iniCacheRevision;
        if (g_secondaryAppearanceView && IEquals(g_secondaryAppearanceView->profile, profile) && g_secondaryAppearanceView->revision == revision)
            view = g_secondaryAppearanceView;
        else document = g_iniCacheDoc;
    }
    if (!view) {
#ifdef DESKTOPSTUB_INERT_HARDWARE
    ++g_testSecondaryAppearanceParses;
#endif
    auto captured = std::make_shared<SecondaryAppearanceView>();
    captured->profile = profile; captured->revision = revision;
    const auto read = [&](const wchar_t* section, const wchar_t* key, const wchar_t* fallback) {
        std::wstring value;
        return aip::ReadIniValueFromDoc(document, section, key, value) ? value : std::wstring(fallback);
    };
    std::wstring error;
    std::wstring candidate;
    aip::content::TileInstanceConfiguration instances;
    bool appearanceValid = aip::content::ReadTileInstanceConfiguration(read, instances, error);
    if (appearanceValid && instances.configured) {
        candidate = L"Instances;";
        for (const auto& tile : instances.tiles) if (!tile.primary)
            candidate += aip::content::TileInstanceNativeId(tile) + L":" + aip::content::TileInstanceArtworkTopic(tile) + L":" +
                tile.appearance.background + L":" + tile.appearance.branding + L":" + tile.appearance.backgroundColor + L":"+
                tile.policy.Read(L"Settings",L"TileIconFont",L"Auto")+L";";
    } else if (appearanceValid) {appearanceValid = aip::content::ReadSecondaryAppearanceFingerprint(read, candidate, error);candidate+=L"IconFont:"+read(L"Settings",L"TileIconFont",L"Auto");}
    aip::content::SourceTileNames capturedNames;
    captured->namesValid = aip::content::ReadSourceTileNames(read, capturedNames, error);
    aip::content::SourceTileNameIntents capturedIntents; std::uint64_t sequence = 0;
    if (!aip::content::ReadSourceTileNameIntents(read, capturedIntents, sequence, error)) capturedIntents.clear();
    captured->intents = capturedIntents;
    for (auto item = capturedIntents.begin(); item != capturedIntents.end();) {
        const auto configured = capturedNames.find(item->first);
        if (configured == capturedNames.end() || configured->second != item->second.name) item = capturedIntents.erase(item); else ++item;
    }
    aip::gallery::Configuration gallery;
    const bool configuredGallery = !aip::content::Trim(read(L"Gallery",L"GroupId",L"")).empty();
    captured->valid = appearanceValid && ((instances.configured && !configuredGallery) || aip::gallery::ReadConfiguration(read, gallery, error));
    if (captured->valid && !gallery.groupId.empty()) {
        // Identity selects the existing native destinations. Account fields,
        // folders, photo order/cadence, and ordinary text never trigger COM.
        candidate += L"Gallery:" + gallery.groupId + L":" + std::to_wstring(gallery.tiles.size()) + L";";
        for (const auto& tile : gallery.tiles)
            candidate += tile.id + L":" + tile.appearance.background + L":" + tile.appearance.branding + L":" + tile.appearance.backgroundColor + L":"+tile.delivery.Read(L"Settings",L"TileIconFont",L"Auto")+L";";
    }
    captured->fingerprint = std::move(candidate); captured->names = std::move(capturedNames); captured->matchingIntents = std::move(capturedIntents);
    view = std::move(captured); g_secondaryAppearanceView = view;
    }
    viewLock.unlock();
    { std::lock_guard<std::mutex> lock(g_pathMutex); if (!IEquals(profile, aip::MakeAbsolutePath(g_iniPath))) return false; }
    if (!view->valid || (names && !view->namesValid)) return false;
    result = view->fingerprint;
    if (names) *names = view->names;
    if (intents) *intents = names ? view->matchingIntents : view->intents;
    return true;
}
static void PostSourceTileNameChanges(bool post)
{
    if (!post) return;
    const HWND mainHwnd = GetMainHwnd();
#ifdef DESKTOPSTUB_TEST_SOURCE_RENAME_POST
    const bool posted = DESKTOPSTUB_TEST_SOURCE_RENAME_POST(mainHwnd, WM_APP_SECONDARY_NAMES_CHANGED);
#elif defined(DESKTOPSTUB_INERT_HARDWARE)
    const bool posted = g_testSourceRenamePost && g_testSourceRenamePost(mainHwnd, WM_APP_SECONDARY_NAMES_CHANGED);
#else
    const bool posted = mainHwnd && PostMessageW(mainHwnd, WM_APP_SECONDARY_NAMES_CHANGED, 0, 0) != FALSE;
#endif
    if (!posted) g_sourceTileNameNotice.PostFailed();
}
static void ObserveExplicitSourceTileNameSettings(const std::vector<aip::IniSetting>& settings)
{
    aip::content::SourceTileNameIntents all, intents;
    if (!ReadCurrentSourceTileNameIntents(all)) return;
    for (const auto& setting : settings) {
        const auto section = aip::content::Lower(aip::content::Trim(setting.section));
        if (aip::content::Lower(aip::content::Trim(setting.key)) != L"name" || section.compare(0, 5, L"tile.") != 0) continue;
        const auto found = all.find(L"AipSource_" + section.substr(5));
        if (found != all.end()) intents.emplace(*found);
    }
    if (!intents.empty()) {
        // The successful explicit save already accounts for this config delta.
        // Advance its baseline as well as the durable revision so a later poll
        // cannot requeue an already handled tray edit alongside another source.
        aip::content::SourceTileNames names;
        for (const auto& intent : intents) names[intent.first] = intent.second.name;
        const bool post = g_sourceTileNameNotice.Explicit(names);
        PostSourceTileNameChanges(g_sourceTileNameNotice.ObserveIntents(intents) || post);
    }
}
static void PollSecondaryTileAppearance()
{
    const HWND mainHwnd = GetMainHwnd();
#ifndef DESKTOPSTUB_INERT_HARDWARE
    if (mainHwnd && g_secondaryPinInventory.RequestDue(GetTickCount64()) &&
        !PostMessageW(mainHwnd, WM_APP_SECONDARY_PIN_INVENTORY, 0, 0))
        g_secondaryPinInventory.Complete(false, {}, GetTickCount64());
#endif
#if defined(DESKTOPSTUB_INERT_HARDWARE) && !defined(DESKTOPSTUB_TEST_APPEARANCE_POST)
    return;
#else
    if (!mainHwnd) return;
    std::wstring fingerprint;
    aip::content::SourceTileNames names;
    aip::content::SourceTileNameIntents intents;
    if (!CurrentSecondaryAppearanceFingerprint(fingerprint, &names, &intents)) return;
    PostSourceTileNameChanges(g_sourceTileNameNotice.ObserveIntents(intents));
    PostSourceTileNameChanges(g_sourceTileNameNotice.Observe(names));
    if (!g_secondaryAppearanceNotice.Observe(fingerprint)) return;
    const HWND postHwnd = GetMainHwnd();
#ifdef DESKTOPSTUB_TEST_APPEARANCE_POST
    const bool posted = DESKTOPSTUB_TEST_APPEARANCE_POST(postHwnd, WM_APP_SECONDARY_APPEARANCE_CHANGED);
#else
    const bool posted = postHwnd && PostMessageW(postHwnd, WM_APP_SECONDARY_APPEARANCE_CHANGED, 0, 0) != FALSE;
#endif
    if (!posted) g_secondaryAppearanceNotice.PostFailed();
#endif
}

static bool FindConfiguredSecondaryTileInstance(const std::wstring& supplied, aip::content::TileInstance& output)
{
    const auto key = supplied.compare(0, 10, L"AipSource_") == 0 ? supplied.substr(10) : supplied;
    aip::content::TileInstanceConfiguration instances; std::wstring error;
    if (!aip::content::ValidTileInstanceId(key) || !ReadCurrentTileInstances(instances, error) || !instances.configured) return false;
    const auto found = std::find_if(instances.tiles.begin(), instances.tiles.end(), [&](const auto& tile) { return !tile.primary && tile.id == key; });
    if (found == instances.tiles.end()) return false;
    output = *found; return true;
}
[[maybe_unused]] static std::wstring CanonicalSecondaryTileRuntimeId(std::wstring id)
{
    if (id.compare(0, std::wstring(aip::gallery::NativeTilePrefix).size(), aip::gallery::NativeTilePrefix) == 0) {
        aip::gallery::Configuration configuration; aip::gallery::TileConfiguration tile;
        return FindConfiguredGalleryTile(id, configuration, tile) ? id : std::wstring{};
    }
    const std::wstring prefix = L"AipSource_";
    const std::wstring actionPrefix = L"AipAction_";
    if (id.compare(0, actionPrefix.size(), actionPrefix) == 0) {
        auto key = id.substr(actionPrefix.size());
        std::replace(key.begin(), key.end(), L'_', L'-');
        const auto* action = aip::content::FindTileAction(key);
        if (!action) return {};
        std::wstring runtime = actionPrefix + action->id;
        std::replace(runtime.begin() + actionPrefix.size(), runtime.end(), L'-', L'_');
        return runtime;
    }
    if (id.compare(0, prefix.size(), prefix) == 0) id.erase(0, prefix.size());
    if (TileInstanceModeRequested()) {
        aip::content::TileInstance tile;
        return FindConfiguredSecondaryTileInstance(id, tile) ? aip::content::TileInstanceNativeId(tile) : std::wstring{};
    }
    const auto* descriptor = aip::content::FindSecondaryTileDescriptor(id);
    return descriptor ? prefix + descriptor->id : std::wstring{};
}
static bool IsKnownSecondaryMetadataId(const std::wstring& id)
{
    if (TileInstanceModeRequested() && id.compare(0, 10, L"AipSource_") == 0) {
        aip::content::TileInstance tile; return FindConfiguredSecondaryTileInstance(id, tile);
    }
    if (aip::tile_visual::IsKnownSecondaryArtworkId(id)) return true;
    if (id.compare(0, std::wstring(aip::gallery::NativeTilePrefix).size(), aip::gallery::NativeTilePrefix) != 0) return false;
    return !CanonicalSecondaryTileRuntimeId(id).empty();
}

#ifndef DESKTOPSTUB_INERT_HARDWARE
namespace secondary_ui {
using NativeTile = winrt::Windows::UI::StartScreen::SecondaryTile;
using BoolOperation = winrt::Windows::Foundation::IAsyncOperation<bool>;
using TileListOperation = winrt::Windows::Foundation::IAsyncOperation<winrt::Windows::Foundation::Collections::IVectorView<NativeTile>>;
using AsyncStatus = winrt::Windows::Foundation::AsyncStatus;
enum class Kind { Pin, Unpin, List, RefreshList, RefreshLogo, VerifyLogos, GalleryHistory, RenameList, Rename };
struct Apartment {
    HRESULT status;
    DWORD thread = GetCurrentThreadId();
    explicit Apartment(RO_INIT_TYPE type) : status(RoInitialize(type)) {}
    ~Apartment() { if (SUCCEEDED(status) && thread == GetCurrentThreadId()) RoUninitialize(); }
};
struct Completion { std::uint64_t id = 0; AsyncStatus status = AsyncStatus::Started; };
struct Mailbox {
    std::mutex mutex;
    bool accepting = true;
    std::deque<Completion> complete;
};
struct Pending {
    Kind kind = Kind::Pin;
    bool updateExisting = false;
    std::wstring id, name;
    NativeTile tile{nullptr};
    BoolOperation mutation{nullptr};
    TileListOperation list{nullptr};
    aip::tile_visual::Assets expectedLogos;
    aip::content::PublishedTileAppearance expectedAppearance;
    aip::content::SourceTileNames names;
    std::map<std::wstring, std::uint64_t> nameRevisions;
    std::uint64_t nameRevision = 0;
};
static std::shared_ptr<Apartment> apartment;
static DWORD uiThread = 0;
static HWND host = nullptr;
static std::shared_ptr<Mailbox> mailbox;
static std::map<std::uint64_t, Pending> pending;
static std::uint64_t nextId = 0;
static bool shuttingDown = false;
static bool logoRefreshAttempted = false;
static bool logoRefreshAgain = false;
static std::deque<NativeTile> logoRefreshQueue;
static bool logoEnumerationCompleted = false, logoVerificationStarted = false;
static std::map<std::wstring, aip::tile_visual::Assets> logoRefreshExpected;
static std::map<std::wstring, aip::content::PublishedTileAppearance> appearanceRefreshExpected;
static aip::content::SourceTileNames renameRequested;
static std::map<std::wstring, std::uint64_t> renameRevisions;
struct RenameTarget { NativeTile tile{nullptr}; std::wstring name; std::uint64_t revision = 0; };
static std::deque<RenameTarget> renameQueue;

static void Report(HWND owner, const std::wstring& text)
{
    Log(L"[!] Secondary tile: %ls", text.c_str());
    if (!shuttingDown)
        MessageBoxW(owner, text.c_str(), L"DesktopStub source tiles", MB_OK | MB_ICONWARNING);
}
static std::wstring ErrorText(const winrt::hresult_error& error)
{
    wchar_t code[16]{};
    swprintf_s(code, L"%08X", static_cast<unsigned>(error.code().value));
    return L"Windows could not complete the source tile request (0x" + std::wstring(code) + L"): " + std::wstring(error.message());
}
static bool EnsureUi(HWND owner, bool quiet = false)
{
    DWORD process = 0;
    const auto thread = owner ? GetWindowThreadProcessId(owner, &process) : 0;
    if (!thread || process != GetCurrentProcessId() || thread != GetCurrentThreadId() ||
        (uiThread && uiThread != thread) || shuttingDown) return false;
    if (!CurrentProcessHasPackageIdentity()) {
        if (!quiet) Report(owner, L"Source tiles require the registered, packaged DesktopStub launch. Enable Live Tile delivery and open that registered app first.");
        return false;
    }
    if (!apartment) {
        auto created = std::make_shared<Apartment>(RO_INIT_SINGLETHREADED);
        if (FAILED(created->status)) {
            if (!quiet) Report(owner, L"The source tile confirmation requires a Windows Runtime UI apartment.");
            return false;
        }
        apartment = std::move(created); uiThread = thread; host = owner;
        mailbox = std::make_shared<Mailbox>();
    }
    return true;
}
static void PostCompletion(const std::weak_ptr<Mailbox>& weak, HWND destination, std::uint64_t id, AsyncStatus status) noexcept
{
    // No WinRT results, HWND-owned state, globals or process enumeration here.
    // Shutdown closes the mailbox before canceling/releasing the UI objects.
    try {
        const auto box = weak.lock();
        if (!box || status == AsyncStatus::Started) return;
        {
            std::lock_guard<std::mutex> lock(box->mutex);
            if (!box->accepting) return;
            box->complete.push_back({id, status});
        }
        PostMessageW(destination, WM_APP_SECONDARY_TILE_COMPLETE, 0, 0);
    } catch (...) {}
}
static winrt::Windows::Foundation::Uri AssetUri(const std::wstring& relative)
{
    using namespace winrt::Windows::Foundation;
    const auto factory = aip::AcquireUncachedActivationFactory<Uri, IUriRuntimeClassFactory>();
    return factory.CreateUri(winrt::hstring(aip::tile_visual::PackageUri(relative)));
}
static aip::tile_visual::Assets ReadLogos(const NativeTile& tile)
{
    const auto text = [](const winrt::Windows::Foundation::Uri& uri) {
        return uri ? std::wstring(uri.AbsoluteUri()) : std::wstring{};
    };
    const auto visuals = tile.VisualElements();
    return {text(visuals.Square150x150Logo()), text(visuals.Wide310x150Logo()), text(visuals.Square310x310Logo()),
        text(visuals.Square70x70Logo()), text(visuals.Square44x44Logo()), text(visuals.Square30x30Logo())};
}
static void LogLogoMetadata(const std::wstring& id, const aip::tile_visual::Assets& logos)
{
    Log(L"Source tile %ls static logos: medium=%ls; wide=%ls; large=%ls; small=%ls; 44=%ls; 30=%ls",
        id.c_str(), logos.medium.c_str(), logos.wide.c_str(), logos.large.c_str(),
        logos.smallTile.c_str(), logos.logo44.c_str(), logos.logo30.c_str());
}
static void ApplyLogos(NativeTile& tile, const aip::tile_visual::Assets& logos)
{
    auto visuals = tile.VisualElements();
    aip::tile_visual::ApplyTopicLogos(visuals, logos, AssetUri);
}
static aip::content::TileAppearance ConfiguredAppearance(const std::wstring& id)
{
    if (TileInstanceModeRequested() && id.compare(0, 10, L"AipSource_") == 0) {
        aip::content::TileInstance tile;
        if (!FindConfiguredSecondaryTileInstance(id, tile)) throw winrt::hresult_error(E_INVALIDARG, L"Unknown tile instance appearance.");
        return tile.appearance;
    }
    if (id.compare(0, std::wstring(aip::gallery::NativeTilePrefix).size(), aip::gallery::NativeTilePrefix) == 0) {
        aip::gallery::Configuration gallery; aip::gallery::TileConfiguration tile;
        if (!FindConfiguredGalleryTile(id, gallery, tile)) throw winrt::hresult_error(E_INVALIDARG, L"Unknown gallery tile appearance.");
        return tile.appearance;
    }
    std::wstring section;
    if (id.compare(0, 10, L"AipAction_") == 0) {
        section = L"MediaActions";
    } else if (id.size() > 10 && id.compare(0, 10, L"AipSource_") == 0) {
        section = aip::content::SecondaryTileSection(id.substr(10));
    } else {
        throw winrt::hresult_error(E_INVALIDARG, L"Unknown tile appearance.");
    }
    aip::content::TileAppearance appearance; std::wstring error;
    if (!aip::content::ReadTileAppearance(IniReadS, section, appearance, error))
        throw winrt::hresult_error(E_INVALIDARG, winrt::hstring(error));
    return appearance;
}
static aip::content::PublishedTileAppearance ReadAppearance(const NativeTile& tile)
{
    const auto visuals = tile.VisualElements(); const auto color = visuals.BackgroundColor();
    return {(static_cast<std::uint32_t>(color.A) << 24) | (static_cast<std::uint32_t>(color.R) << 16) |
        (static_cast<std::uint32_t>(color.G) << 8) | color.B,
        visuals.ShowNameOnSquare150x150Logo(), visuals.ShowNameOnWide310x150Logo(), visuals.ShowNameOnSquare310x310Logo(),
        visuals.ForegroundText() == winrt::Windows::UI::StartScreen::ForegroundText::Dark};
}
static void ApplyAppearance(NativeTile& tile, const aip::content::PublishedTileAppearance& appearance)
{
    auto visuals = tile.VisualElements();
    aip::content::ApplyPublishedTileAppearance(visuals, appearance, [](std::uint32_t argb) {
        return winrt::Windows::UI::Color{static_cast<BYTE>(argb >> 24), static_cast<BYTE>(argb >> 16),
            static_cast<BYTE>(argb >> 8), static_cast<BYTE>(argb)};
    }, winrt::Windows::UI::StartScreen::ForegroundText::Dark, winrt::Windows::UI::StartScreen::ForegroundText::Light);
}
static bool PrepareAppearanceAssets(const std::wstring& id, aip::tile_visual::Assets& logos,
    aip::content::PublishedTileAppearance& published, std::wstring& error)
{
    aip::content::TileInstance instance;
    const bool configuredInstance=FindConfiguredSecondaryTileInstance(id, instance);
    if (configuredInstance && (instance.type == aip::content::TileInstanceType::QuickAction||instance.type==aip::content::TileInstanceType::AppLauncher)) {
        // Type changes can leave the previous RSS/game notification covering a
        // static action logo. Clear that owned queue when applying its new
        // metadata, rather than publishing a blank Live Tile over the icon.
        const auto tiles = aip::AcquireUncachedActivationFactory<NativeTile, winrt::Windows::UI::StartScreen::ISecondaryTileStatics>();
        if (tiles.Exists(id)) {
            const auto updates = aip::AcquireUncachedActivationFactory<winrt::Windows::UI::Notifications::TileUpdateManager,
                winrt::Windows::UI::Notifications::ITileUpdateManagerStatics>();
            updates.CreateTileUpdaterForSecondaryTile(id).Clear();
            ForgetSecondaryTileDelivery(id);
        }
    }
    std::optional<aip::content::TilePolicyReadScope> iconPolicy;
    if(configuredInstance)iconPolicy.emplace(instance.policy);
    const auto configured = ConfiguredAppearance(id);
    if(configuredInstance&&instance.type==aip::content::TileInstanceType::AppLauncher){
        published=aip::content::PublishTileAppearance(configured,0x202020);
        std::wstring profile;{std::lock_guard<std::mutex> lock(g_pathMutex);profile=aip::MakeAbsolutePath(g_iniPath);}
        return aip::app_launcher::EnsureAssets(instance.launcher,GetExeDir(),aip::notifications::StableId(profile+L"|"+id),
            {configured.background==L"Color",aip::content::TileAppearanceRgb(configured,0x202020)},logos,error);
    }
    const bool gallery = id.compare(0, std::wstring(aip::gallery::NativeTilePrefix).size(), aip::gallery::NativeTilePrefix) == 0;
    if(gallery&&!configuredInstance){
        const auto view=CaptureGalleryConfigurationView(error,false);
        if(view)for(const auto& tile:view->configuration.tiles)if(aip::gallery::NativeTileId(view->configuration.groupId,tile.id)==id){iconPolicy.emplace(tile.delivery);break;}
    }
    auto topicKey = gallery ? std::wstring(L"gallery") : id;
    if (TileInstanceModeRequested() && id.compare(0, 10, L"AipSource_") == 0) {
        aip::content::TileInstance tile;
        if (!FindConfiguredSecondaryTileInstance(id, tile)) { error = L"Unknown tile instance artwork."; return false; }
        topicKey = aip::content::TileInstanceArtworkTopic(tile);
    }
    const auto* topic = aip::tile_visual::FindTopic(topicKey);
    if (!topic) { error = L"Unknown tile artwork topic."; return false; }
    published = aip::content::PublishTileAppearance(configured, topic->rgb);
    return aip::tile_visual::EnsureTileTopicAssets(topicKey, GetExeDir(), logos, error,
        {configured.background == L"Color", aip::content::TileAppearanceRgb(configured, topic->rgb)});
}
static NativeTile CreatePinTile(const std::wstring& id, const std::wstring& name, const wchar_t*& step)
{
    using namespace winrt::Windows::UI::StartScreen;
    step = L"prepare-assets";
    aip::tile_visual::Assets logos;
    aip::content::PublishedTileAppearance appearance;
    std::wstring artworkError;
    if (!PrepareAppearanceAssets(id, logos, appearance, artworkError))
        throw winrt::hresult_error(E_FAIL, winrt::hstring(artworkError));
    step = L"factory-create-minimal";
    const auto factory = aip::AcquireUncachedActivationFactory<NativeTile, ISecondaryTileFactory2>();
    std::wstring profile;
    { std::lock_guard<std::mutex> lock(g_pathMutex); profile = g_iniPath; }
    std::wstring arguments = L"--ini " + aip::QuoteCommandLineArg(profile);
    aip::gallery::Configuration gallery; aip::gallery::TileConfiguration galleryTile;
    if (FindConfiguredGalleryTile(id, gallery, galleryTile)) {
        arguments += L" --open-folder " + aip::QuoteCommandLineArg(aip::gallery::EffectiveFolder(gallery, galleryTile));
    } else {
        const bool action = id.size() > 10 && id.compare(0, 10, L"AipAction_") == 0;
        const bool source = id.size() > 10 && id.compare(0, 10, L"AipSource_") == 0;
        const bool galleryPrefix = id.size() > 11 && id.compare(0, 11, L"AipGallery_") == 0;
        if (!action && !source && !galleryPrefix)
            throw winrt::hresult_error(E_INVALIDARG, L"Unknown secondary tile ID.");
        auto activationKey = id.substr(galleryPrefix ? 11u : 10u);
        if (action) std::replace(activationKey.begin(), activationKey.end(), L'_', L'-');
        arguments += (action ? L" --media-action " : L" --tile-setup ") + activationKey;
    }
    if (arguments.size() > 2048) throw winrt::hresult_error(E_INVALIDARG, L"The profile path is too long for Windows secondary tile activation arguments.");
    auto tile = factory.CreateMinimalTile(id, name, arguments, AssetUri(logos.medium), TileSize::Default);
    step = L"apply-logos";
    ApplyLogos(tile, logos);
    step = L"apply-appearance";
    ApplyAppearance(tile, appearance);
    return tile;
}
static bool UserMutationPending()
{
    return std::any_of(pending.begin(), pending.end(), [](const auto& item) {
        return item.second.kind == Kind::Pin || item.second.kind == Kind::Unpin;
    });
}
static bool AppearanceRefreshPending()
{
    return !logoRefreshQueue.empty() || std::any_of(pending.begin(), pending.end(), [](const auto& item) {
        return item.second.kind == Kind::RefreshList || item.second.kind == Kind::RefreshLogo || item.second.kind == Kind::VerifyLogos;
    });
}
static bool NameOperationPending()
{
    return std::any_of(pending.begin(), pending.end(), [](const auto& item) {
        return item.second.kind == Kind::RenameList || item.second.kind == Kind::Rename;
    });
}
static void StartNextLogoRefresh()
{
    if (shuttingDown || UserMutationPending() || NameOperationPending() || std::any_of(pending.begin(), pending.end(), [](const auto& item) {
        return item.second.kind == Kind::RefreshLogo;
    })) return;
    const auto keepApartment = apartment;
    while (!logoRefreshQueue.empty() && !shuttingDown) {
        Pending state; state.kind = Kind::RefreshLogo;
        state.tile = std::move(logoRefreshQueue.front()); logoRefreshQueue.pop_front();
        const auto request = ++nextId;
        try {
            state.id = std::wstring(state.tile.TileId());
            if (!IsKnownSecondaryMetadataId(state.id)) continue;
            aip::tile_visual::Assets logos; std::wstring error;
            if (!PrepareAppearanceAssets(state.id, logos, state.expectedAppearance, error)) {
                Log(L"[!] Source tile %ls artwork refresh skipped: %ls", state.id.c_str(), error.c_str()); continue;
            }
            state.expectedLogos = aip::tile_visual::LogoUris(logos);
            const auto before = ReadLogos(state.tile);
            LogLogoMetadata(state.id, before);
            if (aip::tile_visual::SamePublishedLogos(before, state.expectedLogos) &&
                aip::content::SamePublishedTileAppearance(ReadAppearance(state.tile), state.expectedAppearance)) continue;
            logoRefreshExpected[state.id] = state.expectedLogos;
            appearanceRefreshExpected[state.id] = state.expectedAppearance;
            // This is the existing FindAllAsync object. Preserve its ID, name,
            // arguments and current Start placement. Only configured logos,
            // background and branding are refreshed. No pin or
            // notification API is called by this migration.
            ApplyLogos(state.tile, logos);
            ApplyAppearance(state.tile, state.expectedAppearance);
            state.mutation = state.tile.UpdateAsync();
            auto inserted = pending.emplace(request, std::move(state));
            const std::weak_ptr<Mailbox> weak = mailbox; const auto destination = host;
            inserted.first->second.mutation.Completed([weak, destination, request](const auto&, AsyncStatus status) noexcept {
                PostCompletion(weak, destination, request, status);
            });
            return; // Sequential updates; completion schedules the next tile.
        } catch (const winrt::hresult_error& error) {
            const auto found = pending.find(request);
            if (found != pending.end()) { state = std::move(found->second); pending.erase(found); }
            try { if (state.mutation) state.mutation.Cancel(); } catch (...) {}
            Log(L"[!] Static source tile artwork update failed: %ls", ErrorText(error).c_str());
        } catch (...) {
            const auto found = pending.find(request);
            if (found != pending.end()) { state = std::move(found->second); pending.erase(found); }
            try { if (state.mutation) state.mutation.Cancel(); } catch (...) {}
            LogText(L"[!] Could not prepare existing source tile artwork update.");
        }
    }
    if (!shuttingDown && logoEnumerationCompleted && !logoVerificationStarted && !logoRefreshExpected.empty()) {
        logoVerificationStarted = true;
        const auto request = ++nextId;
        try {
            Pending state; state.kind = Kind::VerifyLogos;
            const auto factory = aip::AcquireUncachedActivationFactory<NativeTile, winrt::Windows::UI::StartScreen::ISecondaryTileStatics>();
            state.list = factory.FindAllAsync();
            auto inserted = pending.emplace(request, std::move(state));
            const std::weak_ptr<Mailbox> weak = mailbox; const auto destination = host;
            inserted.first->second.list.Completed([weak, destination, request](const auto&, AsyncStatus status) noexcept {
                PostCompletion(weak, destination, request, status);
            });
        } catch (...) {
            pending.erase(request);
            LogText(L"[!] Could not reread source tile logo metadata after updating existing pins.");
        }
    }
    if (!shuttingDown && logoRefreshAgain && !AppearanceRefreshPending()) {
        logoRefreshAgain = false;
        ::RequestRefreshExistingSecondaryTileLogos(host, true);
    }
}
static winrt::Windows::Foundation::Rect CenteredPinSelection(HWND owner)
{
    POINT cursor{}; GetCursorPos(&cursor);
    MONITORINFO monitor{sizeof(MONITORINFO)};
    RECT work{};
    if (GetMonitorInfoW(MonitorFromPoint(cursor, MONITOR_DEFAULTTONEAREST), &monitor)) work = monitor.rcWork;
    else if (!SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0))
        work = {0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
    // The resident window is invisible and starts with a zero-sized client at
    // (0,0). Give that owned HWND the selected monitor's coordinate space; never
    // show/activate it or reposition Windows' confirmation dialog itself.
    if (!IsWindowVisible(owner))
        SetWindowPos(owner, nullptr, work.left, work.top, work.right - work.left, work.bottom - work.top,
            SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOOWNERZORDER);
    POINT clientOrigin{}; ClientToScreen(owner, &clientOrigin);
    UINT dpi = 96;
    using GetDpi = UINT(WINAPI*)(HWND);
#pragma warning(suppress: 4191)
    const auto getDpi = reinterpret_cast<GetDpi>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow"));
    if (getDpi) dpi = getDpi(owner);
    const auto anchor = aip::content::CenteredSecondaryPinAnchor(
        {static_cast<double>(work.left), static_cast<double>(work.top), static_cast<double>(work.right), static_cast<double>(work.bottom)},
        clientOrigin.x, clientOrigin.y, dpi);
    return {anchor.x, anchor.y, anchor.width, anchor.height};
}
static bool RequestMutation(HWND owner, const std::wstring& supplied, const std::wstring& name, bool pin, bool retiredGallery = false)
{
    const auto id = !pin && retiredGallery ? (RetiredGalleryPinStillRemoved(supplied) ? supplied : std::wstring{}) : CanonicalSecondaryTileRuntimeId(supplied);
    if (id.empty() || !EnsureUi(owner)) return false;
    if (pin && id.compare(0, std::wstring(aip::gallery::NativeTilePrefix).size(), aip::gallery::NativeTilePrefix) == 0 && !GalleryTilePinReady(id)) {
        Report(owner, L"Set up this gallery and its permanent ownership history before pinning.");
        return false;
    }
    const auto keepApartment = apartment;
    if (std::any_of(pending.begin(), pending.end(), [](const auto& item) {
        return item.second.kind == Kind::Pin || item.second.kind == Kind::Unpin || item.second.kind == Kind::RefreshLogo ||
            item.second.kind == Kind::RefreshList || item.second.kind == Kind::VerifyLogos ||
            item.second.kind == Kind::RenameList || item.second.kind == Kind::Rename;
    })) {
        Report(owner, UserMutationPending() ? L"Finish or cancel the current Start tile confirmation before opening another." :
            L"Windows is finishing the current tile update. Please try this action again in a moment.");
        return false;
    }
    const auto request = ++nextId;
    Pending state; state.kind = pin ? Kind::Pin : Kind::Unpin; state.id = id; state.name = name.empty() ? id : name;
    const wchar_t* step = pin ? L"create-tile" : L"create-with-id";
    try {
        if (pin) state.tile = CreatePinTile(id, state.name, step);
        else {
            const auto factory = aip::AcquireUncachedActivationFactory<NativeTile, winrt::Windows::UI::StartScreen::ISecondaryTileFactory>();
            state.tile = factory.CreateWithId(id);
        }
        step = L"init-window";
        winrt::check_hresult(state.tile.as<IInitializeWithWindow>()->Initialize(owner));
        if (pin) {
            step = L"exists";
            const auto statics = aip::AcquireUncachedActivationFactory<NativeTile, winrt::Windows::UI::StartScreen::ISecondaryTileStatics>();
            state.updateExisting = statics.Exists(id);
            step = state.updateExisting ? L"update-async" : L"request-create";
            if (state.updateExisting) {
                state.mutation = state.tile.UpdateAsync();
            } else {
                try {
                    state.mutation = state.tile.RequestCreateForSelectionAsync(
                        CenteredPinSelection(owner), winrt::Windows::UI::Popups::Placement::Below);
                } catch (const winrt::hresult_error& selectionError) {
                    if (selectionError.code() != REGDB_E_IIDNOTREG) throw;
                    LogText(L"[!] RequestCreateForSelectionAsync returned 0x80040155; retrying RequestCreateAsync().");
                    step = L"request-create-fallback";
                    state.mutation = state.tile.RequestCreateAsync();
                }
            }
        } else {
            step = L"request-delete";
            state.mutation = state.tile.RequestDeleteAsync();
        }
        step = L"completed-handler";
        auto inserted = pending.emplace(request, std::move(state));
        const std::weak_ptr<Mailbox> weak = mailbox; const auto destination = host;
        inserted.first->second.mutation.Completed([weak, destination, request](const auto&, AsyncStatus status) noexcept {
            PostCompletion(weak, destination, request, status);
        });
        return true; // Accepted async request, never a claim that Windows pinned it.
    } catch (const winrt::hresult_error& error) {
        const auto found = pending.find(request);
        if (found != pending.end()) { state = std::move(found->second); pending.erase(found); }
        try { if (state.mutation) state.mutation.Cancel(); } catch (...) {}
        state.mutation = nullptr; state.tile = nullptr; state.list = nullptr;
        Log(L"[!] Secondary tile request step failed: %ls (id=%ls, hr=0x%08X)", step, id.c_str(), static_cast<unsigned>(error.code().value));
        Report(owner, ErrorText(error));
    } catch (...) {
        const auto found = pending.find(request);
        if (found != pending.end()) { state = std::move(found->second); pending.erase(found); }
        try { if (state.mutation) state.mutation.Cancel(); } catch (...) {}
        state.mutation = nullptr; state.tile = nullptr; state.list = nullptr;
        Report(owner, L"Could not prepare the source tile request.");
    }
    return false;
}
}
#endif

static bool SecondaryTileExists(const std::wstring& supplied)
{
#ifdef DESKTOPSTUB_INERT_HARDWARE
    (void)supplied; return false;
#else
    return g_secondaryPinInventory.Contains(supplied); // No synchronous COM or full-set copy on poll/menu paths.
#endif
}
static void PublishSecondaryBatchProgress(bool pin)
{
    const auto& batch = pin ? g_secondaryPinBatch : g_secondaryUnpinBatch;
    const auto& progress = batch.Status();
    static std::uint64_t pinRevision = 0, unpinRevision = 0;
    auto& lastRevision = pin ? pinRevision : unpinRevision;
    if (!progress.total || progress.revision == lastRevision) return;
    lastRevision = progress.revision;
    const bool finished = !batch.Busy();
    auto status = std::to_wstring(progress.Completed()) + L" / " + std::to_wstring(progress.total);
    if (finished) status += L"; applied " + std::to_wstring(progress.applied) + L", skipped " + std::to_wstring(progress.skipped) +
        L", cancelled " + std::to_wstring(progress.cancelled) + L", failed " + std::to_wstring(progress.failed);
    else if (!batch.ActiveName().empty()) status += L" - " + batch.ActiveName();
    if (!pin && finished && (progress.failed || progress.cancelled)) status += SecondaryTileUiString(L"UnpinRemainingManually", L". Unpin remaining tiles manually from Start.");
    NotifyOperationProgress(pin ? L"pin-start-tiles" : L"unpin-gallery-tiles",
        SecondaryTileUiString(pin ? L"PinTilesProgressTitle" : L"UnpinTilesProgressTitle", pin ? L"Pinning tiles to Start" : L"Removing old gallery pins"),
        status, progress.Completed(), progress.total, finished, progress.failed != 0);
}
static void StartNextSecondaryPin()
{
#ifndef DESKTOPSTUB_INERT_HARDWARE
    if (secondary_ui::shuttingDown || secondary_ui::UserMutationPending() || secondary_ui::AppearanceRefreshPending() ||
        secondary_ui::NameOperationPending() || !secondary_ui::renameRequested.empty() || !secondary_ui::renameQueue.empty()) return;
    using Batch = aip::content::SecondaryPinBatch;
    g_secondaryUnpinBatch.AdvanceWithResult([](const auto& item) -> std::optional<Batch::Result> {
        if (!RetiredGalleryPinStillRemoved(item.first) || (g_secondaryPinInventory.Known() && !g_secondaryPinInventory.Contains(item.first))) {
            g_retiredGalleryPins.erase(item.first); return Batch::Result::Skipped;
        }
        if (secondary_ui::RequestMutation(secondary_ui::host, item.first, item.second, false, true)) return {};
        g_retiredGalleryPins.erase(item.first);
        return Batch::Result::Failed;
    });
    PublishSecondaryBatchProgress(false);
    if (g_secondaryUnpinBatch.Busy()) return;
    g_secondaryPinBatch.Advance([](const auto& item) { return secondary_ui::RequestMutation(secondary_ui::host, item.first, item.second, true); });
    PublishSecondaryBatchProgress(true);
#endif
}
static void StartNextSourceTileRename()
{
#ifndef DESKTOPSTUB_INERT_HARDWARE
    using namespace secondary_ui;
    if (shuttingDown || !apartment || UserMutationPending() || AppearanceRefreshPending() || NameOperationPending()) return;
    const auto keepApartment = apartment;
    while (!renameQueue.empty() && !shuttingDown) {
        Pending state; state.kind = Kind::Rename;
        state.tile = std::move(renameQueue.front().tile); state.name = std::move(renameQueue.front().name);
        state.nameRevision = renameQueue.front().revision; renameQueue.pop_front();
        const auto request = ++nextId;
        try {
            state.id = std::wstring(state.tile.TileId());
            aip::content::SourceTileNames configured; std::wstring configurationError;
            if (!aip::content::ReadSourceTileNames(IniReadS, configured, configurationError) || configured.find(state.id) == configured.end() ||
                configured.at(state.id) != state.name) continue;
            aip::content::SourceTileNameIntents current;
            if (!ReadCurrentSourceTileNameIntents(current)) continue;
            const auto expected = current.find(state.id);
            if (expected == current.end() || expected->second.revision != state.nameRevision || expected->second.name != state.name) continue;
            // Mutate only the existing FindAllAsync object's display name.
            // Never replace its ID, arguments, logos, notification or position.
            if (!aip::content::ApplyExplicitSourceTileName(state.tile, state.id, state.name, &configured)) {
                ClearSourceTileNameIntent(state.id, state.nameRevision, state.name); continue;
            }
            if (shuttingDown) return;
            state.mutation = state.tile.UpdateAsync();
            if (shuttingDown) { try { state.mutation.Cancel(); } catch (...) {} return; }
            auto inserted = pending.emplace(request, std::move(state));
            const std::weak_ptr<Mailbox> weak = mailbox; const auto destination = host;
            inserted.first->second.mutation.Completed([weak, destination, request](const auto&, AsyncStatus status) noexcept {
                PostCompletion(weak, destination, request, status);
            });
            return;
        } catch (...) {
            const auto found = pending.find(request);
            if (found != pending.end()) { state = std::move(found->second); pending.erase(found); }
            try { if (state.mutation) state.mutation.Cancel(); } catch (...) {}
            LogText(L"[!] Windows could not apply the explicit source tile name. The saved name is kept; use Rename again to retry.");
        }
    }
    if (shuttingDown || renameRequested.empty()) return;
    const auto request = ++nextId;
    try {
        Pending state; state.kind = Kind::RenameList; state.names.swap(renameRequested); state.nameRevisions.swap(renameRevisions);
        const auto factory = aip::AcquireUncachedActivationFactory<NativeTile, winrt::Windows::UI::StartScreen::ISecondaryTileStatics>();
        state.list = factory.FindAllAsync();
        if (shuttingDown) { try { state.list.Cancel(); } catch (...) {} return; }
        auto inserted = pending.emplace(request, std::move(state));
        const std::weak_ptr<Mailbox> weak = mailbox; const auto destination = host;
        inserted.first->second.list.Completed([weak, destination, request](const auto&, AsyncStatus status) noexcept {
            PostCompletion(weak, destination, request, status);
        });
    } catch (...) {
        pending.erase(request);
        LogText(L"[!] Windows could not find existing tiles for the explicit rename. No new tile was created.");
    }
#endif
}
static bool RequestRenameExistingSourceTiles(HWND owner, const aip::content::SourceTileNames& names)
{
    aip::content::SourceTileNameIntents accepted;
    if (names.empty() || !PersistSourceTileNameRequests(names, accepted) || accepted.empty()) return false;
    g_sourceTileNameNotice.RecordIntents(accepted);
    aip::content::SourceTileNames current;
    for (const auto& intent : accepted) current[intent.first] = intent.second.name;
#ifdef DESKTOPSTUB_TEST_SOURCE_RENAME_REQUEST
    return DESKTOPSTUB_TEST_SOURCE_RENAME_REQUEST(owner, current);
#elif defined(DESKTOPSTUB_INERT_HARDWARE)
    return g_testSourceRenameRequest && g_testSourceRenameRequest(owner, current);
#else
    if (!secondary_ui::EnsureUi(owner, true)) return false;
    for (const auto& intent : accepted) {
        secondary_ui::renameRequested[intent.first] = intent.second.name;
        secondary_ui::renameRevisions[intent.first] = intent.second.revision;
    }
    StartNextSourceTileRename(); return true;
#endif
}
static bool RequestSecondaryTilePinBatch(HWND owner, const std::vector<std::pair<std::wstring, std::wstring>>& requests)
{
#ifdef DESKTOPSTUB_INERT_HARDWARE
    (void)owner; (void)requests; return false;
#else
    if (!secondary_ui::EnsureUi(owner)) return false;
    aip::gallery::Configuration gallery; std::wstring error;
    std::set<std::wstring> galleryIds;
    if (ReadGalleryConfiguration(gallery, error)) for (const auto& tile : gallery.tiles)
        galleryIds.insert(aip::gallery::NativeTileId(gallery.groupId, tile.id));
    std::vector<std::pair<std::wstring, std::wstring>> normalized;
    for (const auto& item : requests) {
        const bool galleryId = item.first.compare(0, std::wstring(aip::gallery::NativeTilePrefix).size(), aip::gallery::NativeTilePrefix) == 0;
        const auto id = galleryId ? (galleryIds.count(item.first) ? item.first : std::wstring{}) : CanonicalSecondaryTileRuntimeId(item.first);
        if (id.empty()) return false; // Validate the complete batch before enqueueing anything.
        normalized.emplace_back(id, item.second.empty() ? id : item.second);
    }
    g_secondaryPinBatch.Enqueue(normalized); StartNextSecondaryPin(); return !normalized.empty();
#endif
}
// Only called after a successful gallery configuration commit. The explicit
// before/after snapshots authorize these exact retired native IDs; no arbitrary
// unconfigured tile ID is accepted by RequestMutation.
static bool RequestRetiredGalleryPinBatch(HWND owner, const aip::gallery::Configuration& before,
    const aip::gallery::Configuration& after)
{
    const auto change = aip::gallery::PlanPinMembershipChange(before, after);
    if (change.removedNative.empty()) return true;
#ifdef DESKTOPSTUB_INERT_HARDWARE
    (void)owner; return false;
#else
    if (!secondary_ui::EnsureUi(owner)) return false;
    std::wstring profile;
    { std::lock_guard<std::mutex> lock(g_pathMutex); profile = aip::MakeAbsolutePath(g_iniPath); }
    for (const auto& tile : change.removedNative) g_retiredGalleryPins[tile.first] = {profile, before.groupId};
    g_secondaryUnpinBatch.Enqueue(change.removedNative); StartNextSecondaryPin(); return true;
#endif
}
// Explicit redistribution only: the caller has confirmed, paused gallery work
// and drained generation before calling. Never pin/unpin, rename or move tiles.
static bool ClearGalleryQueuesForRebalance(const std::vector<std::wstring>& ids, std::wstring& error)
{
#ifdef DESKTOPSTUB_TEST_GALLERY_CLEAR_QUEUES
    return DESKTOPSTUB_TEST_GALLERY_CLEAR_QUEUES(ids, error);
#elif defined(DESKTOPSTUB_INERT_HARDWARE)
    (void)ids; error = L"Gallery queue changes are unavailable in inert validation."; return false;
#else
    if (!secondary_ui::EnsureUi(g_hwnd, true)) { error = L"Open the registered DesktopStub app before redistributing gallery photos."; return false; }
    std::set<std::wstring> unique(ids.begin(), ids.end());
    for (const auto& id : unique) if (id.compare(0, 11, L"AipGallery_") != 0 || id.size() > aip::gallery::NativeTileMaxLength) {
        error = L"The gallery history contains an invalid native tile ID."; return false;
    }
    try {
        const auto tiles = aip::AcquireUncachedActivationFactory<secondary_ui::NativeTile, winrt::Windows::UI::StartScreen::ISecondaryTileStatics>();
        const auto updates = aip::AcquireUncachedActivationFactory<winrt::Windows::UI::Notifications::TileUpdateManager,
            winrt::Windows::UI::Notifications::ITileUpdateManagerStatics>();
        for (const auto& id : unique) if (tiles.Exists(id)) {
            updates.CreateTileUpdaterForSecondaryTile(id).Clear();
            ForgetSecondaryTileDelivery(id);
        }
        error.clear(); return true;
    } catch (const winrt::hresult_error& failure) { error = secondary_ui::ErrorText(failure); }
    catch (...) { error = L"Windows could not clear every existing gallery queue. Ownership history was kept."; }
    return false;
#endif
}
static bool RequestPinSecondaryTile(HWND owner, const std::wstring& id, const std::wstring& displayName)
{
    return RequestSecondaryTilePinBatch(owner, {{id, displayName}});
}
static bool RequestUnpinSecondaryTile(HWND owner, const std::wstring& id)
{
#ifdef DESKTOPSTUB_INERT_HARDWARE
    (void)owner; (void)id; return false;
#else
    const auto runtime = CanonicalSecondaryTileRuntimeId(id);
    return secondary_ui::RequestMutation(owner, runtime, runtime, false);
#endif
}
static bool RequestSecondaryTileList(HWND owner)
{
#ifdef DESKTOPSTUB_INERT_HARDWARE
    (void)owner; return false;
#else
    using namespace secondary_ui;
    if (!EnsureUi(owner, true)) { g_secondaryPinInventory.Complete(false, {}, GetTickCount64()); return false; }
    const auto keepApartment = apartment;
    if (std::any_of(pending.begin(), pending.end(), [](const auto& item) { return item.second.kind == Kind::List || item.second.kind == Kind::RefreshList || item.second.kind == Kind::VerifyLogos; })) return true;
    const auto request = ++nextId;
    try {
        Pending state; state.kind = Kind::List;
        const auto factory = aip::AcquireUncachedActivationFactory<NativeTile, winrt::Windows::UI::StartScreen::ISecondaryTileStatics>();
        state.list = factory.FindAllAsync();
        auto inserted = pending.emplace(request, std::move(state));
        const std::weak_ptr<Mailbox> weak = mailbox; const auto destination = host;
        inserted.first->second.list.Completed([weak, destination, request](const auto&, AsyncStatus status) noexcept { PostCompletion(weak, destination, request, status); });
        return true;
    } catch (const winrt::hresult_error& error) { pending.erase(request); Log(L"[!] Pin inventory: %ls", ErrorText(error).c_str()); }
    catch (...) { pending.erase(request); LogText(L"[!] Could not refresh the cached pinned tile list."); }
    g_secondaryPinInventory.Complete(false, {}, GetTickCount64()); return false;
#endif
}
// Normal startup upgrade hook. Existing pins are refreshed in place; missing
// destinations are never pinned and current notifications are never cleared.
static bool RequestRefreshExistingSecondaryTileLogos(HWND owner, bool force)
{
#ifdef DESKTOPSTUB_INERT_HARDWARE
    (void)owner; (void)force; return false;
#else
    using namespace secondary_ui;
    if (!EnsureUi(owner, true)) return false;
    std::wstring scheduledFingerprint;
    if (CurrentSecondaryAppearanceFingerprint(scheduledFingerprint)) g_secondaryAppearanceNotice.RecordScheduled(scheduledFingerprint);
    const auto keepApartment = apartment;
    if (AppearanceRefreshPending() || UserMutationPending() || NameOperationPending()) { if (force) logoRefreshAgain = true; return true; }
    if (logoRefreshAttempted && !force) return true;
    logoEnumerationCompleted = false; logoVerificationStarted = false;
    logoRefreshExpected.clear(); appearanceRefreshExpected.clear();
    const auto request = ++nextId;
    try {
        Pending state; state.kind = Kind::RefreshList;
        const auto factory = aip::AcquireUncachedActivationFactory<NativeTile, winrt::Windows::UI::StartScreen::ISecondaryTileStatics>();
        state.list = factory.FindAllAsync();
        auto inserted = pending.emplace(request, std::move(state));
        const std::weak_ptr<Mailbox> weak = mailbox; const auto destination = host;
        inserted.first->second.list.Completed([weak, destination, request](const auto&, AsyncStatus status) noexcept {
            PostCompletion(weak, destination, request, status);
        });
        logoRefreshAttempted = true;
        return true;
    } catch (const winrt::hresult_error& error) {
        pending.erase(request); Log(L"[!] Existing source tile artwork enumeration failed: %ls", ErrorText(error).c_str());
    } catch (...) { pending.erase(request); LogText(L"[!] Could not enumerate existing source tiles for artwork refresh."); }
    return false;
#endif
}
static std::vector<std::wstring> ListKnownSecondaryTileIds()
{
    const auto ids = CachedSecondaryTileIds(); return {ids.begin(), ids.end()};
}
// Unlike the normal source menu cache, first setup must enumerate every
// gallery-prefixed pin, including IDs absent from the current configuration.
// An empty cache or failed enumeration is never evidence of empty history.
static bool RequestGalleryPinHistory(HWND owner)
{
#ifdef DESKTOPSTUB_INERT_HARDWARE
    (void)owner; return false;
#else
    using namespace secondary_ui;
    if (!EnsureUi(owner) || g_galleryPinHistory.pending || UserMutationPending()) return false;
    g_galleryPinHistory = {}; g_galleryPinHistory.pending = true;
    if (!SetTimer(host, GALLERY_HISTORY_TIMER, 15000, nullptr)) {
        g_galleryPinHistory.pending = false; g_galleryPinHistory.error = L"Windows could not start the bounded gallery history check."; return false;
    }
    const auto keepApartment = apartment;
    const auto request = ++nextId;
    try {
        Pending state; state.kind = Kind::GalleryHistory;
        const auto factory = aip::AcquireUncachedActivationFactory<NativeTile, winrt::Windows::UI::StartScreen::ISecondaryTileStatics>();
        state.list = factory.FindAllAsync();
        auto inserted = pending.emplace(request, std::move(state));
        const std::weak_ptr<Mailbox> weak = mailbox; const auto destination = host;
        inserted.first->second.list.Completed([weak, destination, request](const auto&, AsyncStatus status) noexcept {
            PostCompletion(weak, destination, request, status);
        });
        return true;
    } catch (const winrt::hresult_error& error) {
        pending.erase(request); g_galleryPinHistory.pending = false; g_galleryPinHistory.error = ErrorText(error);
    } catch (...) {
        pending.erase(request); g_galleryPinHistory.pending = false; g_galleryPinHistory.error = L"Windows could not enumerate existing gallery pins. No history was initialized.";
    }
    KillTimer(host, GALLERY_HISTORY_TIMER);
    return false;
#endif
}
static bool SecondaryTileHandleMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == WM_APP_SECONDARY_NAMES_CHANGED && window == g_hwnd) {
        const auto names = g_sourceTileNameNotice.Consume();
        if (!names.empty()) RequestRenameExistingSourceTiles(window, names);
        return true;
    }
    (void)wParam; (void)lParam;
    if (message == WM_APP_SECONDARY_PIN_INVENTORY && window == g_hwnd) {
#ifndef DESKTOPSTUB_INERT_HARDWARE
        RequestSecondaryTileList(window);
#endif
        return true;
    }
#ifndef DESKTOPSTUB_INERT_HARDWARE
    if (message == WM_TIMER && wParam == GALLERY_HISTORY_TIMER && window == secondary_ui::host) {
        KillTimer(window, GALLERY_HISTORY_TIMER);
        if (!g_galleryPinHistory.pending) return true; // An already queued timer cannot invalidate a completed enumeration.
        // Cancel and release on the owning UI thread before posting a later
        // UI notification. Late completions cannot satisfy a new setup check.
        for (auto entry = secondary_ui::pending.begin(); entry != secondary_ui::pending.end();) {
            if (entry->second.kind != secondary_ui::Kind::GalleryHistory) { ++entry; continue; }
            auto state = std::move(entry->second); entry = secondary_ui::pending.erase(entry);
            try { if (state.list) state.list.Cancel(); } catch (...) {}
        }
        g_galleryPinHistory = {}; g_galleryPinHistory.error = L"Windows did not finish checking gallery pins within 15 seconds. Try setup again; no ownership history was created.";
        PostMessageW(window, WM_APP_GALLERY_SETUP_READY, 0, 0); return true;
    }
#endif
    if (message == WM_APP_GALLERY_SETUP_READY && window == g_hwnd) {
#ifndef DESKTOPSTUB_INERT_HARDWARE
        CompleteGallerySetup(window);
#endif
        return true;
    }
    if (message == WM_APP_SECONDARY_APPEARANCE_CHANGED && window == g_hwnd) {
        if (g_secondaryAppearanceNotice.Consume()) {
#ifdef DESKTOPSTUB_TEST_APPEARANCE_REFRESH
            DESKTOPSTUB_TEST_APPEARANCE_REFRESH(window);
#elif !defined(DESKTOPSTUB_INERT_HARDWARE)
            RequestRefreshExistingSecondaryTileLogos(window, true);
#endif
        }
        return true;
    }
#ifdef DESKTOPSTUB_INERT_HARDWARE
    (void)window; (void)message; return false;
#else
    using namespace secondary_ui;
    if (message != WM_APP_SECONDARY_TILE_COMPLETE || window != host || GetCurrentThreadId() != uiThread || !mailbox) return false;
    const auto keepApartment = apartment;
    std::deque<Completion> ready;
    { std::lock_guard<std::mutex> lock(mailbox->mutex); ready.swap(mailbox->complete); }
    for (const auto& completion : ready) {
        const auto found = pending.find(completion.id);
        if (found == pending.end()) continue;
        // A synchronous COM accessor may pump window messages. Keep this
        // operation and apartment local before reading any completed result so
        // shutdown cannot invalidate a reference into the pending map.
        auto state = std::move(found->second); pending.erase(found);
        auto batchResult = aip::content::SecondaryPinBatch::Result::Failed;
        try {
            if (completion.status != AsyncStatus::Completed && completion.status != AsyncStatus::Error && completion.status != AsyncStatus::Canceled)
                throw winrt::hresult_error(E_UNEXPECTED, L"Windows returned an unknown secondary tile completion state.");
            if (completion.status == AsyncStatus::Canceled)
                throw winrt::hresult_error(HRESULT_FROM_WIN32(ERROR_CANCELLED));
            if (state.kind == Kind::GalleryHistory) {
                std::set<std::wstring> history;
                for (const auto& tile : state.list.GetResults()) {
                    const auto id = std::wstring(tile.TileId());
                    if (id.compare(0, std::wstring(aip::gallery::NativeTilePrefix).size(), aip::gallery::NativeTilePrefix) == 0)
                        history.insert(id);
                }
                g_galleryPinHistory.ids = std::move(history);
                g_galleryPinHistory.ready = true; g_galleryPinHistory.error.clear();
            } else if (state.kind == Kind::RenameList) {
                std::set<std::wstring> foundIds;
                for (const auto& tile : state.list.GetResults()) {
                    const auto id = std::wstring(tile.TileId());
                    const auto wanted = state.names.find(id);
                    if (shuttingDown) return true;
                    if (wanted != state.names.end() && foundIds.insert(id).second)
                        renameQueue.push_back({tile, wanted->second, state.nameRevisions.at(id)});
                }
                // A missing source remains unpinned. Its next explicit pin
                // already uses the configured Name, so no sticky work remains.
                for (const auto& wanted : state.names) if (!foundIds.count(wanted.first))
                    ClearSourceTileNameIntent(wanted.first, state.nameRevisions.at(wanted.first), wanted.second);
            } else if (state.kind == Kind::List || state.kind == Kind::RefreshList || state.kind == Kind::VerifyLogos) {
                std::set<std::wstring> result, allIds;
                for (const auto& tile : state.list.GetResults()) {
                    const auto id = std::wstring(tile.TileId());
                    allIds.insert(id); // Includes historic galleries absent from the current configuration.
                    if (state.kind == Kind::List) continue; // Ordinary pin reconciliation needs no profile parsing or artwork inspection.
                    if (!IsKnownSecondaryMetadataId(id) || !result.insert(id).second) continue;
                    if (state.kind == Kind::RefreshList) logoRefreshQueue.push_back(tile);
                    if (state.kind == Kind::VerifyLogos) {
                        const auto expected = logoRefreshExpected.find(id);
                        if (expected != logoRefreshExpected.end()) {
                            const auto actual = ReadLogos(tile);
                            const auto appearance = appearanceRefreshExpected.find(id);
                            const bool matches = aip::tile_visual::SamePublishedLogos(actual, expected->second) &&
                                appearance != appearanceRefreshExpected.end() &&
                                aip::content::SamePublishedTileAppearance(ReadAppearance(tile), appearance->second);
                            LogLogoMetadata(id, actual);
                            Log(L"%ls Source tile %ls topic logo metadata %ls after update.",
                                matches ? L"[+]" : L"[!]", id.c_str(),
                                matches ? L"verified with configured background/branding" : L"did not match the requested appearance");
                        }
                    }
                }
                if (state.kind == Kind::RefreshList) logoEnumerationCompleted = true;
                if (state.kind == Kind::VerifyLogos) for (const auto& expected : logoRefreshExpected)
                    if (!result.count(expected.first)) Log(L"Source tile %ls is no longer pinned; metadata refresh did not recreate it.", expected.first.c_str());
                g_secondaryPinInventory.Complete(true, allIds, GetTickCount64());
                if (g_verboseTileLogs.load())
                    LogText(L"Pinned source tile list refreshed.");
            } else {
                const bool accepted = state.mutation.GetResults(); // Terminal only, no blocking wait/get.
                batchResult = accepted ? aip::content::SecondaryPinBatch::Result::Applied :
                    (state.updateExisting ? aip::content::SecondaryPinBatch::Result::Failed : aip::content::SecondaryPinBatch::Result::Cancelled);
                if (accepted) {
                    if (state.kind == Kind::RefreshLogo) {
                        Log(L"Source tile %ls topic artwork metadata published: %ls", state.id.c_str(), state.expectedLogos.medium.c_str());
                    } else if (state.kind == Kind::Rename) {
                        ForgetSecondaryTileDelivery(state.id);
                        ClearSourceTileNameIntent(state.id, state.nameRevision, state.name);
                        Log(L"Source tile %ls: explicit display name updated in place.", state.id.c_str());
                    } else {
                        g_secondaryPinInventory.Mutation(state.id, state.kind == Kind::Pin);
                        ForgetSecondaryTileDelivery(state.id);
                        Log(L"Source tile %ls: %ls", state.id.c_str(), state.kind == Kind::Pin ?
                            (state.updateExisting ? L"updated after the requested metadata change" : L"pinned after Windows confirmation") : L"unpinned after Windows confirmation");
                    }
                } else Log(L"Source tile %ls: Windows did not apply the requested tile change.", state.id.c_str());
            }
        } catch (const winrt::hresult_error& error) {
            // Completion runs with UI-owned proxies alive. Do not enter a
            // nested modal loop which could dispatch shutdown before release.
            if (error.code() != HRESULT_FROM_WIN32(ERROR_CANCELLED)) Log(L"[!] Secondary tile: %ls", ErrorText(error).c_str());
            else LogText(L"Source tile request cancelled.");
            if (error.code() == HRESULT_FROM_WIN32(ERROR_CANCELLED)) batchResult = aip::content::SecondaryPinBatch::Result::Cancelled;
            if (state.kind == Kind::GalleryHistory) g_galleryPinHistory.error = ErrorText(error);
            if (state.kind == Kind::List || state.kind == Kind::RefreshList || state.kind == Kind::VerifyLogos)
                g_secondaryPinInventory.Complete(false, {}, GetTickCount64());
        } catch (...) {
            LogText(L"[!] Secondary tile: could not retrieve the completed request.");
            if (state.kind == Kind::List || state.kind == Kind::RefreshList || state.kind == Kind::VerifyLogos)
                g_secondaryPinInventory.Complete(false, {}, GetTickCount64());
        }
        state.mutation = nullptr; state.tile = nullptr; state.list = nullptr;
        if (state.kind == Kind::Pin) g_secondaryPinBatch.Complete(state.id, batchResult);
        if (state.kind == Kind::Unpin) { g_secondaryUnpinBatch.Complete(state.id, batchResult); g_retiredGalleryPins.erase(state.id); }
        if (state.kind == Kind::GalleryHistory) {
            KillTimer(window, GALLERY_HISTORY_TIMER);
            g_galleryPinHistory.pending = false;
            if (!g_galleryPinHistory.ready && g_galleryPinHistory.error.empty())
                g_galleryPinHistory.error = L"Windows could not confirm gallery pin history. No configuration was saved.";
            PostMessageW(window, WM_APP_GALLERY_SETUP_READY, 0, 0);
        }
        StartNextSourceTileRename();
        StartNextLogoRefresh();
        StartNextSecondaryPin();
        WakePollThread();
    }
    return true;
#endif
}
static void ShutdownSecondaryTileUi()
{
    for (const bool pin : {true,false}) {
        const auto& batch=pin?g_secondaryPinBatch:g_secondaryUnpinBatch;
        if (!batch.Busy()) continue;
        const auto& progress=batch.Status();
        NotifyOperationProgress(pin?L"pin-start-tiles":L"unpin-gallery-tiles",
            SecondaryTileUiString(pin?L"PinTilesProgressTitle":L"UnpinTilesProgressTitle",pin?L"Pinning tiles to Start":L"Removing old gallery pins"),
            SecondaryTileUiString(L"TileBatchStopped",L"Stopped before all requests finished. Unfinished requests were not counted as applied."),
            progress.Completed(),progress.total,true,true);
    }
    g_secondaryPinBatch.Clear();
    g_secondaryUnpinBatch.Clear(); g_retiredGalleryPins.clear();
    g_sourceTileNameNotice.Clear();
    g_galleryPinHistory = {};
#ifndef DESKTOPSTUB_INERT_HARDWARE
    using namespace secondary_ui;
    shuttingDown = true;
    if (!apartment || GetCurrentThreadId() != uiThread) return;
    KillTimer(host, GALLERY_HISTORY_TIMER);
    if (mailbox) { std::lock_guard<std::mutex> lock(mailbox->mutex); mailbox->accepting = false; mailbox->complete.clear(); }
    for (auto& item : pending) {
        try { if (item.second.mutation) item.second.mutation.Cancel(); if (item.second.list) item.second.list.Cancel(); } catch (...) {}
    }
    pending.clear(); logoRefreshQueue.clear(); logoRefreshExpected.clear(); appearanceRefreshExpected.clear();
    renameRequested.clear(); renameRevisions.clear(); renameQueue.clear(); mailbox.reset();
    apartment.reset(); uiThread = 0; host = nullptr;
#endif
}
