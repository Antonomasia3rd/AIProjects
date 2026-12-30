// -----------------------------------------------------------------------------
// Tile generation
// -----------------------------------------------------------------------------
#include "../png_crc32.h"
// Defined by the isolated registration backend after the native Live Tile API.
static bool BuildTileRegistrationTarget(const std::wstring&, const std::wstring&, const aip::content::TileAppearance&,
    aip::tile_registration::Target&, std::wstring&);
static bool PrepareTileRegistrationPackage(const aip::tile_registration::Target&, bool, std::wstring&);
static bool WriteTileRegistrationManifest(aip::tile_registration::Target&, std::wstring&);
static bool RegisterTileRegistrationPackage(const aip::tile_registration::Target&, bool, std::wstring&);
static bool TileRegistrationReady(const aip::tile_registration::Target&, std::wstring&);

static bool ScopedTileFlag(const wchar_t* setting, bool fallback)
{
    std::wstring value;
    return aip::content::TryReadTilePolicy(L"Settings", setting, value) ? value == L"1" : fallback;
}
static bool RenderDisableFitting() { return ScopedTileFlag(L"DisableFitting", g_disableFitting); }
static bool RenderIconForDisabled() { return ScopedTileFlag(L"GenerateDesktopIconForDisabledEntries", g_generateDesktopIconForDisabledEntries); }
static bool RenderDeleteDisabled() { return ScopedTileFlag(L"DeleteDisabledAssets", g_deleteDisabledAssets); }
static bool RenderScaleAuto() { return ScopedTileFlag(L"GenerateScaleAuto", g_generateScaleAuto); }
// Compatibility.PayloadLimit of the frame being rendered, or [Settings]
// LiveTilePayloadLimit for global and legacy profiles: "Disabled" or "5KB".
// A value that does not normalize means Disabled.
static std::wstring ConfiguredLiveTilePayloadLimit()
{
    std::wstring value;
    if (g_renderContent && g_renderContent->policy.included)
        value = g_renderContent->policy.Read(L"Settings", L"LiveTilePayloadLimit", L"Disabled");
    else if (!aip::content::TryReadTilePolicy(L"Settings", L"LiveTilePayloadLimit", value))
        value = IniReadS(L"Settings", L"LiveTilePayloadLimit", L"Disabled");
    std::wstring error;
    return aip::content::NormalizeTilePolicySetting(L"Compatibility.PayloadLimit", value, error) ? value : std::wstring(L"Disabled");
}
static Bitmap* RenderDisabledTileAsset(int width, int height, int logicalWidth, int logicalHeight)
{
    if(g_renderContent&&g_renderContent->appLauncherSource){
        const auto& appearance=g_renderContent->registrationAppearance;
        return aip::app_launcher::RenderAsset(g_renderContent->launcher,width,height,
            {appearance.background==L"Color",aip::content::TileAppearanceRgb(appearance,0x202020)},RenderIconForDisabled(),logicalWidth,logicalHeight);
    }
    if (g_renderContent && g_renderContent->policy.included && !g_renderContent->artworkTopic.empty()) {
        // Keep the original Desktop icon and its historical geometry on the
        // main Desktop tile. Topic artwork is for distinct source/gallery pins.
        if (aip::content::UsesOriginalPrimaryDesktopArtwork(*g_renderContent) && RenderIconForDisabled()) {
            std::unique_ptr<Bitmap> icon(LoadEmbeddedDesktopIcon());
            return icon ? RenderDesktopIconAsset(icon.get(),width,height,logicalWidth,logicalHeight) : nullptr;
        }
        auto result = std::make_unique<Bitmap>(width, height, PixelFormat32bppARGB);
        Graphics graphics(result.get());
        if (result->GetLastStatus() != Ok || graphics.GetLastStatus() != Ok) return nullptr;
        graphics.Clear(Color(0, 0, 0, 0));
        if (!RenderIconForDisabled()) return result.release();
        const REAL side = static_cast<REAL>((std::min)(width, height)) * aip::tile_visual::TopicTileGlyphScale(
            static_cast<unsigned>(logicalWidth > 0 ? logicalWidth : width),
            static_cast<unsigned>(logicalHeight > 0 ? logicalHeight : height));
        const auto& appearance = g_renderContent->registrationAppearance;
        const bool dark = appearance.background == L"Color" && aip::tile_visual::DarkArtworkInk({true,
            aip::content::TileAppearanceRgb(appearance, 0x202020)});
        const auto ink = dark ? Color(255,20,20,20) : Color(255,255,255,255);
        if (!aip::tile_visual::DrawTileTopicGlyph(graphics, g_renderContent->artworkTopic,
            RectF((width-side)/2, (height-side)/2, side, side), ink)) return nullptr;
        return result.release();
    }
    std::unique_ptr<Bitmap> icon(LoadEmbeddedDesktopIcon());
    return icon ? RenderDesktopIconAsset(icon.get(), width, height, logicalWidth, logicalHeight) : nullptr;
}
#ifndef DESKTOPSTUB_CONTENT_QUEUE_GENERATE
#define DESKTOPSTUB_CONTENT_QUEUE_GENERATE QueueGenerate
#endif

struct Tile { const wchar_t* name; const wchar_t* file; int w,h; };
static const Tile g_tiles[] = {
    {L"StoreLogo",       L"Assets\\StoreLogo.png", 50,50},
    {L"MediumTile",      L"Assets\\MediumTile.png",150,150},
    {L"Square44x44Logo", L"Assets\\Square44x44Logo.png",44,44},
    {L"Square30x30Logo", L"Assets\\Square30x30Logo.png",30,30},
    {L"SmallTile",       L"Assets\\SmallTile.png",71,71},
    {L"WideTile",        L"Assets\\WideTile.png",310,150},
    {L"LargeTile",       L"Assets\\LargeTile.png",310,310},
    {L"SplashScreen",    L"Assets\\SplashScreen.png",620,300},
};

struct LiveTileAsset { const wchar_t* name; const wchar_t* file; int w,h; const wchar_t* binding; };
static const LiveTileAsset g_liveTileAssets[] = {
    {L"LiveMediumTile", L"Assets\\LiveMediumTile.png",150,150,L"TileMedium"},
    {L"LiveWideTile",   L"Assets\\LiveWideTile.png",310,150,L"TileWide"},
    {L"LiveLargeTile",  L"Assets\\LiveLargeTile.png",310,310,L"TileLarge"},
};

struct LiveTileUpdateAsset
{
    const wchar_t* name;
    const wchar_t* stableFile;
    const wchar_t* binding;
    std::wstring file;
    int w;
    int h;
};

struct GeneratedAssetCacheFile
{
    std::wstring cacheRelativePath;
    std::wstring activePath;
    int expectedWidth;
    int expectedHeight;
};

struct GenerationCompletionRecord
{
    unsigned long long id = 0;
    bool success = false;
};

enum class GenerationQueuePolicy
{
    // DesktopStub intentionally keeps only the newest pending generation request.
    // Wallpaper/live-tile generation is state replacement, not an audit log; future
    // baseline projects that need every task to run should implement FIFO instead.
    ReplacePending
};

static constexpr GenerationQueuePolicy GENERATION_QUEUE_POLICY = GenerationQueuePolicy::ReplacePending;

static std::atomic<unsigned long long> g_generationNextRequestId(1);
static std::mutex g_generationCompletionMutex;
static std::vector<GenerationCompletionRecord> g_generationCompletions;
static unsigned long long g_generationQueuedId = 0;
static std::vector<aip::content::Snapshot> g_generationQueuedSnapshots;
static std::map<std::wstring, std::vector<LiveTileUpdateAsset>> g_nativeQueueAssets;
static std::map<std::wstring, std::vector<LiveTileUpdateAsset>> g_secondaryTileAssets;
static std::vector<LiveTileUpdateAsset> g_primaryTileAssets;
static void RetainSecondaryTileAssets(const aip::content::Snapshot& frame, const std::vector<LiveTileUpdateAsset>& assets)
{
    if (!frame.nativeQueue||((frame.galleryFrame||frame.calendarSource||frame.mailSource)&&frame.nativeQueueReset)) {
        const auto prefix = frame.secondaryTileId + L"|";
        g_secondaryTileAssets.erase(frame.secondaryTileId);
        for (auto item = g_secondaryTileAssets.begin(); item != g_secondaryTileAssets.end();) {
            if (item->first.compare(0, prefix.size(), prefix) == 0) item = g_secondaryTileAssets.erase(item); else ++item;
        }
    }
    g_secondaryTileAssets[SecondaryDeliveryKey(frame)] = assets;
}
static void RetainPublishedLiveTileAssets(const aip::content::Snapshot& frame, const std::vector<LiveTileUpdateAsset>& assets)
{
    if (!frame.secondaryTileId.empty()) RetainSecondaryTileAssets(frame, assets);
    else if (frame.nativeQueue) {
        g_primaryTileAssets.clear();
        if (frame.nativeQueueReset) g_nativeQueueAssets.clear();
        g_nativeQueueAssets[frame.nativeQueueTag] = assets;
    } else {
        g_nativeQueueAssets.clear();
        g_primaryTileAssets = assets;
    }
}
static bool LiveTileUsesAdaptiveXml(); // Defined by ga_live_tile.inc later in the host.
static std::wstring BuildGenerationStateKey(const std::wstring& wallpaperPath);
static std::mutex g_generatedAssetPrecacheMutex;
static std::condition_variable g_generatedAssetPrecacheCv;
static std::thread g_generatedAssetPrecacheThread;
static bool g_generatedAssetPrecacheWorkerStarted = false;
static bool g_generatedAssetPrecacheStop = false;
static bool g_generatedAssetPrecacheQueued = false;
static std::wstring g_generatedAssetPrecacheWallpaper;

static void WakePollThread();
static bool GenerationWorkPending();
static bool Appx_Update_LiveTile(
    const std::wstring& exeDir,
    const ManifestDisplayInfo& manifestInfo,
    const std::vector<LiveTileUpdateAsset>& liveTileAssets,
    std::wstring& failureMessage,
    bool* skippedUnpinnedSecondary = nullptr);
static bool Appx_Update_Or_Request_LiveTile(
    const std::wstring& exeDir,
    const ManifestDisplayInfo& manifestInfo,
    const std::vector<LiveTileUpdateAsset>& liveTileAssets,
    std::wstring& failureMessage,
    bool* skippedUnpinnedSecondary = nullptr);
static bool Appx_Clear_Or_Request_LiveTile(std::wstring& failureMessage);
static std::wstring ResolveManifestAssetPath(const std::wstring& exeDir, const std::wstring& assetPath);
static std::wstring ManifestAssetPathForTile(const ManifestDisplayInfo& info, const Tile& tile);
static bool IsValidGeneratedPng(const std::wstring& path);
static bool IsValidGeneratedPngWithDimensions(const std::wstring& path, int expectedWidth, int expectedHeight);

static std::wstring FileNameFromPath(const std::wstring& path)
{
    size_t slash = path.find_last_of(L"\\/");
    return slash == std::wstring::npos ? path : path.substr(slash + 1);
}

static std::wstring InsertFileNameSuffix(const std::wstring& path, const std::wstring& suffix)
{
    size_t slash = path.find_last_of(L"\\/");
    size_t dot = path.find_last_of(L'.');
    if (dot == std::wstring::npos || (slash != std::wstring::npos && dot < slash))
        dot = path.size();

    return path.substr(0, dot) + suffix + path.substr(dot);
}

static bool StartsWithI(const std::wstring& text, const std::wstring& prefix)
{
    return text.size() >= prefix.size() && IEquals(text.substr(0, prefix.size()), prefix);
}

static bool EndsWithI(const std::wstring& text, const std::wstring& suffix)
{
    return text.size() >= suffix.size() && IEquals(text.substr(text.size() - suffix.size()), suffix);
}

static bool IsHexToken(const std::wstring& value)
{
    if (value.empty())
        return false;

    for (wchar_t ch : value)
    {
        if (!((ch >= L'0' && ch <= L'9') ||
            (ch >= L'a' && ch <= L'f') ||
            (ch >= L'A' && ch <= L'F')))
            return false;
    }
    return true;
}

static std::wstring NewUniqueSwapNonce()
{
    static std::atomic<unsigned long long> s_swapCounter{ 0 };
    LARGE_INTEGER qpc{};
    QueryPerformanceCounter(&qpc);
    unsigned long long seq = s_swapCounter.fetch_add(1, std::memory_order_relaxed) + 1;
    wchar_t token[64];
    swprintf(
        token,
        _countof(token),
        L"%lu_%016llX_%llX",
        GetCurrentProcessId(),
        static_cast<unsigned long long>(qpc.QuadPart),
        seq);
    return token;
}

static std::wstring NewLiveTileAssetToken()
{
    if (g_renderContent && (g_renderContent->nativeQueue || !g_renderContent->secondaryTileId.empty()))
        return BuildGenerationStateKey(g_renderContent->backgroundPath);
    FILETIME ft{};
    GetSystemTimeAsFileTime(&ft);
    wchar_t token[32];
    swprintf(token, _countof(token), L"%08lX%08lX", ft.dwHighDateTime, ft.dwLowDateTime);
    return token;
}

static std::wstring VersionedLiveTileAssetPath(const LiveTileAsset& asset, const std::wstring& token)
{
    return InsertFileNameSuffix(asset.file, L"." + token);
}

static bool IsVersionedLiveTileAssetFileName(const std::wstring& fileName, const wchar_t* stableAssetFile)
{
    std::wstring stableName = FileNameFromPath(stableAssetFile ? stableAssetFile : L"");
    size_t dot = stableName.find_last_of(L'.');
    if (dot == std::wstring::npos || dot == 0)
        return false;

    std::wstring stem = stableName.substr(0, dot);
    std::wstring ext = stableName.substr(dot);
    std::wstring prefix = stem + L".";
    if (!StartsWithI(fileName, prefix) || !EndsWithI(fileName, ext))
        return false;

    std::wstring token = fileName.substr(prefix.size(), fileName.size() - prefix.size() - ext.size());
    return token.size() == 16 && IsHexToken(token);
}

struct LiveTileAssetPathLess {
    bool operator()(const std::wstring& left, const std::wstring& right) const {
        return CompareStringOrdinal(left.c_str(), -1, right.c_str(), -1, TRUE) == CSTR_LESS_THAN;
    }
};
using KeptLiveTileAssetPaths = std::set<std::wstring, LiveTileAssetPathLess>;
static KeptLiveTileAssetPaths BuildKeptLiveTileAssetPaths(
    const std::wstring& exeDir, const std::vector<LiveTileUpdateAsset>& keepAssets)
{
    KeptLiveTileAssetPaths paths;
    const auto append = [&](const auto& assets) {
        for (const auto& asset : assets) paths.insert(ResolveManifestAssetPath(exeDir, asset.file));
    };
    append(keepAssets);
    for (const auto& item : g_nativeQueueAssets) append(item.second);
    append(g_primaryTileAssets);
    for (const auto& item : g_secondaryTileAssets) append(item.second);
    return paths;
}
static bool IsKeptLiveTileAssetPath(
    const std::wstring& fullPath,
    const std::wstring& exeDir,
    const std::vector<LiveTileUpdateAsset>& keepAssets,
    const KeptLiveTileAssetPaths* knownPaths = nullptr)
{
    if (knownPaths) return knownPaths->find(fullPath) != knownPaths->end();
    const auto paths = BuildKeptLiveTileAssetPaths(exeDir, keepAssets);
    return paths.find(fullPath) != paths.end();
}

static unsigned long long FileTimeToUInt64(const FILETIME& ft)
{
    ULARGE_INTEGER value{};
    value.LowPart = ft.dwLowDateTime;
    value.HighPart = ft.dwHighDateTime;
    return value.QuadPart;
}

static void DeleteOldVersionedLiveTileAssets(
    const std::wstring& exeDir,
    const std::vector<LiveTileUpdateAsset>& keepAssets)
{
    struct VersionedLiveTileCandidate
    {
        std::wstring path;
        unsigned long long writeTime;
    };

    constexpr size_t retainedVersionedAssetsPerTile = 2;
    const auto keptPaths = BuildKeptLiveTileAssetPaths(exeDir, keepAssets);

    for (const auto& asset : g_liveTileAssets)
    {
        std::wstring stablePath = ResolveManifestAssetPath(exeDir, asset.file);
        std::wstring assetDir = ParentDirectoryOfPath(stablePath);
        if (assetDir.empty())
            continue;

        std::wstring stableName = FileNameFromPath(asset.file);
        size_t dot = stableName.find_last_of(L'.');
        if (dot == std::wstring::npos || dot == 0)
            continue;

        std::wstring pattern = assetDir + L"\\" + stableName.substr(0, dot) + L".*" + stableName.substr(dot);
        WIN32_FIND_DATAW data{};
        HANDLE find = FindFirstFileW(pattern.c_str(), &data);
        if (find == INVALID_HANDLE_VALUE)
            continue;

        std::vector<VersionedLiveTileCandidate> candidates;
        do
        {
            if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
                continue;

            std::wstring fileName = data.cFileName;
            if (!IsVersionedLiveTileAssetFileName(fileName, asset.file))
                continue;

            std::wstring fullPath = assetDir + L"\\" + fileName;
            candidates.push_back({ fullPath, FileTimeToUInt64(data.ftLastWriteTime) });
        } while (FindNextFileW(find, &data));

        FindClose(find);

        std::sort(candidates.begin(), candidates.end(),
            [](const VersionedLiveTileCandidate& a, const VersionedLiveTileCandidate& b)
            {
                return a.writeTime > b.writeTime;
            });

        for (size_t i = 0; i < candidates.size(); ++i)
        {
            if (i < retainedVersionedAssetsPerTile ||
                IsKeptLiveTileAssetPath(candidates[i].path, exeDir, keepAssets, &keptPaths))
                continue;

            DeleteFileW(candidates[i].path.c_str());
        }
    }
}

static void RunVersionedLiveTileAssetCleanup(const std::wstring& exeDir, const std::vector<LiveTileUpdateAsset>& keepAssets)
{
#ifdef DESKTOPSTUB_TEST_VERSIONED_ASSET_CLEANUP
    (void)keepAssets; DESKTOPSTUB_TEST_VERSIONED_ASSET_CLEANUP(exeDir);
#else
    DeleteOldVersionedLiveTileAssets(exeDir, keepAssets);
#endif
}
struct VersionedLiveTileAssetCleanupBatch;
static thread_local VersionedLiveTileAssetCleanupBatch* g_liveTileCleanupBatch = nullptr;
struct VersionedLiveTileAssetCleanupBatch {
    VersionedLiveTileAssetCleanupBatch* previous = g_liveTileCleanupBatch;
    std::set<std::wstring, LiveTileAssetPathLess> directories;
    std::size_t* completedPasses = nullptr;
    explicit VersionedLiveTileAssetCleanupBatch(std::size_t* passes = nullptr) : completedPasses(passes) { g_liveTileCleanupBatch = this; }
    ~VersionedLiveTileAssetCleanupBatch() noexcept {
        g_liveTileCleanupBatch = previous;
        try {
            if (previous) { previous->directories.insert(directories.begin(), directories.end()); return; }
            if (directories.empty()) return;
            std::lock_guard<std::mutex> lock(g_generationMutex);
            for (const auto& directory : directories) {
                RunVersionedLiveTileAssetCleanup(directory, {});
                if (completedPasses) ++*completedPasses;
            }
        } catch (...) {} // Cleanup cannot replace the batch's delivery result.
    }
};
static void RequestVersionedLiveTileAssetCleanup(const std::wstring& exeDir, const std::vector<LiveTileUpdateAsset>& keepAssets)
{
    if (g_liveTileCleanupBatch) g_liveTileCleanupBatch->directories.insert(exeDir);
    else RunVersionedLiveTileAssetCleanup(exeDir, keepAssets);
}

static bool SecondaryLiveAssetsOnly(bool liveTileUpdateMode)
{
    return liveTileUpdateMode && g_renderContent && !g_renderContent->secondaryTileId.empty();
}

static void CopyLiveTileAssetsToStablePaths(
    const std::wstring& exeDir,
    const std::vector<LiveTileUpdateAsset>& liveTileAssets)
{
    for (const auto& asset : liveTileAssets)
    {
        if (!asset.stableFile || !*asset.stableFile)
            continue;

        std::wstring sourcePath = ResolveManifestAssetPath(exeDir, asset.file);
        std::wstring stablePath = ResolveManifestAssetPath(exeDir, asset.stableFile);
        if (IEquals(sourcePath, stablePath))
            continue;

        if (!CopyFileW(sourcePath.c_str(), stablePath.c_str(), FALSE))
        {
            const DWORD err = GetLastError();
            Log(GetUiStringsSnapshot()->failedSaveAsset.c_str(), stablePath.c_str());
            LogWin32Failure(L"CopyFileW", err);
        }
    }
}
static void CopyPrimaryLiveTileAssetsToStablePaths(const std::wstring& exeDir,
    const std::vector<LiveTileUpdateAsset>& liveTileAssets, const aip::content::Snapshot& snapshot)
{
    if (snapshot.secondaryTileId.empty()) CopyLiveTileAssetsToStablePaths(exeDir, liveTileAssets);
}

static bool GeneratedAssetCacheEnabled()
{
    return IniReadI(L"Settings", L"GeneratedAssetCache", 1) != 0;
}

static int GeneratedAssetCacheMaxEntries()
{
    return IniReadClampedI(L"Settings", L"GeneratedAssetCacheMaxEntries", 32, 0, 4096);
}

static bool GeneratedAssetPrecacheEnabled()
{
    // Precache workers have no selected content snapshot. A content frame is
    // cached only by the real generation that rendered it.
    if (CompositionRequested()) return false;
    return GeneratedAssetCacheEnabled() &&
        IniReadI(L"Settings", L"GeneratedAssetPrecache", 0) != 0 &&
        GeneratedAssetCacheMaxEntries() > 0;
}

static int GeneratedAssetPrecacheMaxFiles()
{
    return IniReadClampedI(L"Settings", L"GeneratedAssetPrecacheMaxFiles", 16, 0, 256);
}

static std::wstring GeneratedAssetCacheRoot(const std::wstring& exeDir)
{
    const auto* policy = aip::content::CurrentTileDeliveryPolicy();
    if (policy && policy->included) {
        std::wstring profile;
        { std::lock_guard<std::mutex> lock(g_pathMutex); profile = g_iniPath; }
        const auto parent = IniReadS(L"Settings", L"GeneratedAssetCacheDirectory", L"");
        return (parent.empty() ? GetExeDir() + L"\\AssetCache" : aip::MakeAbsolutePath(parent)) +
            L"\\Tiles\\" + aip::content::TilePolicyCacheOwnerKey(aip::MakeAbsolutePath(profile), policy->owner);
    }
    return exeDir + L"\\AssetCache";
}

static std::wstring GeneratedAssetCacheDir(const std::wstring& exeDir, const std::wstring& stateKey)
{
    return GeneratedAssetCacheRoot(exeDir) + L"\\" + stateKey;
}

static std::wstring GeneratedAssetCacheFilePath(const std::wstring& cacheDir, const std::wstring& relativePath)
{
    return cacheDir + L"\\" + relativePath;
}

static std::wstring ManifestGeneratedAssetCacheName(const wchar_t* tileName)
{
    return L"Assets\\" + std::wstring(tileName ? tileName : L"Asset") + L".png";
}

static std::wstring LiveGeneratedAssetCacheName(const wchar_t* tileName)
{
    return L"Assets\\" + std::wstring(tileName ? tileName : L"Asset") + L".png";
}

static void AddGeneratedAssetCacheFile(
    std::vector<GeneratedAssetCacheFile>& files,
    const std::wstring& cacheRelativePath,
    const std::wstring& activePath,
    int expectedWidth,
    int expectedHeight)
{
    if (cacheRelativePath.empty() || activePath.empty() || expectedWidth <= 0 || expectedHeight <= 0)
        return;

    for (const auto& file : files)
    {
        if (IEquals(file.cacheRelativePath, cacheRelativePath) ||
            IEquals(file.activePath, activePath))
            return;
    }
    files.push_back({ cacheRelativePath, activePath, expectedWidth, expectedHeight });
}

static bool CopyPngFileAtomically(const std::wstring& sourcePath, const std::wstring& targetPath)
{
    std::vector<BYTE> bytes;
    if (!ReadWholeFileBytes(sourcePath, bytes))
        return false;

    DWORD dirError = ERROR_SUCCESS;
    if (!EnsureParentDirectoryForFile(targetPath, &dirError))
    {
        SetLastError(dirError);
        return false;
    }

    return WriteWholeFileBytes(targetPath, bytes);
}

#include <unordered_set>

static bool DeleteDirectoryTree(const std::wstring& dir)
{
    const DWORD dirAttrs = GetFileAttributesW(dir.c_str());
    if (dirAttrs == INVALID_FILE_ATTRIBUTES)
    {
        const DWORD err = GetLastError();
        return err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND;
    }
    if ((dirAttrs & FILE_ATTRIBUTE_REPARSE_POINT) != 0)
        return RemoveDirectoryW(dir.c_str()) || GetLastError() == ERROR_FILE_NOT_FOUND || GetLastError() == ERROR_PATH_NOT_FOUND;

    bool allChildrenDeleted = true;
    DWORD firstChildError = ERROR_SUCCESS;
    auto recordChildError = [&](DWORD err)
    {
        if (err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND)
            return;
        allChildrenDeleted = false;
        if (firstChildError == ERROR_SUCCESS)
            firstChildError = err == ERROR_SUCCESS ? ERROR_GEN_FAILURE : err;
    };

    std::wstring pattern = dir + L"\\*";
    WIN32_FIND_DATAW data{};
    HANDLE find = FindFirstFileW(pattern.c_str(), &data);
    if (find != INVALID_HANDLE_VALUE)
    {
        do
        {
            std::wstring name = data.cFileName;
            if (name == L"." || name == L"..")
                continue;

            std::wstring child = dir + L"\\" + name;
            if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
            {
                if ((data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0)
                {
                    if (!RemoveDirectoryW(child.c_str()))
                        recordChildError(GetLastError());
                }
                else
                {
                    if (!DeleteDirectoryTree(child))
                        recordChildError(GetLastError());
                }
            }
            else
            {
                if (!DeleteFileW(child.c_str()))
                {
                    DWORD err = GetLastError();
                    if ((data.dwFileAttributes & FILE_ATTRIBUTE_READONLY) != 0 &&
                        SetFileAttributesW(child.c_str(), data.dwFileAttributes & ~FILE_ATTRIBUTE_READONLY) &&
                        DeleteFileW(child.c_str()))
                    {
                        err = ERROR_SUCCESS;
                    }
                    if (err != ERROR_SUCCESS)
                        recordChildError(err);
                }
            }
        } while (FindNextFileW(find, &data));

        FindClose(find);
    }
    else
    {
        const DWORD err = GetLastError();
        if (err != ERROR_FILE_NOT_FOUND && err != ERROR_PATH_NOT_FOUND)
            recordChildError(err);
    }

    if (!RemoveDirectoryW(dir.c_str()))
    {
        const DWORD err = GetLastError();
        if (err != ERROR_FILE_NOT_FOUND && err != ERROR_PATH_NOT_FOUND)
        {
            SetLastError(err);
            return false;
        }
    }

    if (!allChildrenDeleted)
    {
        SetLastError(firstChildError);
        return false;
    }
    return true;
}

static std::mutex g_assetCacheMutex;
static std::unordered_set<std::wstring> g_activeAssetCacheStagingDirs;

static std::wstring AssetCacheStagingDirKey(const std::wstring& path)
{
    size_t slash = path.find_last_of(L"\\/");
    return ToLowerCopy(slash == std::wstring::npos ? path : path.substr(slash + 1));
}

struct ScopedActiveAssetCacheStagingDir
{
    std::wstring key;

    explicit ScopedActiveAssetCacheStagingDir(const std::wstring& stagingPath)
        : key(AssetCacheStagingDirKey(stagingPath))
    {
        if (!key.empty())
        {
            std::lock_guard<std::mutex> lock(g_assetCacheMutex);
            g_activeAssetCacheStagingDirs.insert(key);
        }
    }

    ~ScopedActiveAssetCacheStagingDir()
    {
        if (!key.empty())
        {
            std::lock_guard<std::mutex> lock(g_assetCacheMutex);
            g_activeAssetCacheStagingDirs.erase(key);
        }
    }

    ScopedActiveAssetCacheStagingDir(const ScopedActiveAssetCacheStagingDir&) = delete;
    ScopedActiveAssetCacheStagingDir& operator=(const ScopedActiveAssetCacheStagingDir&) = delete;
};

struct ScopedAssetCacheProcessMutex
{
    HANDLE handle = nullptr;
    bool locked = false;

    explicit ScopedAssetCacheProcessMutex(const std::wstring& cacheDir)
    {
        std::wstring normalized;
        std::wstring mutexName;
        if (aip::named_objects::NormalizeFileIdentity(cacheDir, normalized) &&
            aip::named_objects::CurrentUserScopedName(L"AssetCache", normalized, mutexName))
        {
            handle = aip::named_objects::CreateCurrentUserScopedMutex(mutexName, FALSE);
            if (handle != nullptr)
            {
                const DWORD waitResult = WaitForSingleObject(handle, 5000);
                locked = (waitResult == WAIT_OBJECT_0 || waitResult == WAIT_ABANDONED);
            }
        }
    }

    ~ScopedAssetCacheProcessMutex()
    {
        if (locked && handle != nullptr)
            ReleaseMutex(handle);
        if (handle != nullptr)
            CloseHandle(handle);
    }

    ScopedAssetCacheProcessMutex(const ScopedAssetCacheProcessMutex&) = delete;
    ScopedAssetCacheProcessMutex& operator=(const ScopedAssetCacheProcessMutex&) = delete;
};

static void PruneGeneratedAssetCache(const std::wstring& exeDir)
{
    std::lock_guard<std::mutex> cacheLock(g_assetCacheMutex);
    int maxEntries = GeneratedAssetCacheMaxEntries();
    if (maxEntries <= 0)
        return;

    struct CacheDirCandidate
    {
        std::wstring path;
        unsigned long long writeTime;
    };

    std::wstring root = GeneratedAssetCacheRoot(exeDir);
    std::wstring pattern = root + L"\\*";
    WIN32_FIND_DATAW data{};
    HANDLE find = FindFirstFileW(pattern.c_str(), &data);
    if (find == INVALID_HANDLE_VALUE)
        return;

    FILETIME nowFt{};
    GetSystemTimeAsFileTime(&nowFt);
    const unsigned long long nowTime = FileTimeToUInt64(nowFt);
    constexpr unsigned long long kTransientGrace100Ns = 60ULL * 10000000ULL;

    std::vector<CacheDirCandidate> candidates;
    std::vector<std::wstring> staleTransientDirs;
    do
    {
        std::wstring name = data.cFileName;
        if (name == L"." || name == L".." ||
            (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
            continue;

        if (name.find(L".old.") != std::wstring::npos ||
            name.find(L".save.") != std::wstring::npos ||
            name.find(L".precache.") != std::wstring::npos)
        {
            const std::wstring lowered = ToLowerCopy(name);
            const unsigned long long writeTime = FileTimeToUInt64(data.ftLastWriteTime);
            const bool recentlyWritten = (nowTime < writeTime) || ((nowTime - writeTime) < kTransientGrace100Ns);
            if (g_activeAssetCacheStagingDirs.count(lowered) == 0 && !recentlyWritten)
                staleTransientDirs.push_back(root + L"\\" + name);
            continue;
        }

        if (name.size() != 16 || !IsHexToken(name))
            continue;

        candidates.push_back({ root + L"\\" + name, FileTimeToUInt64(data.ftLastWriteTime) });
    } while (FindNextFileW(find, &data));

    FindClose(find);

    for (const auto& staleDir : staleTransientDirs)
        DeleteDirectoryTree(staleDir);

    if (candidates.size() <= static_cast<size_t>(maxEntries))
        return;

    std::sort(candidates.begin(), candidates.end(),
        [](const CacheDirCandidate& a, const CacheDirCandidate& b)
        {
            return a.writeTime > b.writeTime;
        });

    for (size_t i = static_cast<size_t>(maxEntries); i < candidates.size(); ++i)
        DeleteDirectoryTree(candidates[i].path);
}

static bool IsStaticWallpaperAssetEnabledForTile(const wchar_t* tileName, bool liveTileUpdateMode)
{
    bool enabled = !liveTileUpdateMode && IniReadI(L"Assets", tileName, 0) != 0;
    if (!liveTileUpdateMode && g_renderContent &&
        (g_renderContent->calendarSource || g_renderContent->batterySource) &&
        IEquals(tileName, L"SmallTile") &&
        g_renderContent->textMode != aip::content::TextMode::Off)
    {
        enabled = true;
    }
    return enabled;
}

static std::vector<GeneratedAssetCacheFile> BuildGeneratedAssetCacheFileList(
    const std::wstring& exeDir,
    const ManifestDisplayInfo& manifestInfo,
    const std::vector<int>& scales,
    bool liveTileUpdateMode,
    const std::wstring& liveTileToken,
    std::vector<LiveTileUpdateAsset>& liveTileUpdateAssets)
{
    std::vector<GeneratedAssetCacheFile> files;
    liveTileUpdateAssets.clear();

    if (!SecondaryLiveAssetsOnly(liveTileUpdateMode)) for (const auto& t : g_tiles)
    {
        std::wstring manifestAssetPath = ManifestAssetPathForTile(manifestInfo, t);
        std::wstring outPath = ResolveManifestAssetPath(exeDir, manifestAssetPath);

        bool staticWallpaperAssetEnabled = IsStaticWallpaperAssetEnabledForTile(t.name, liveTileUpdateMode);
        if (!staticWallpaperAssetEnabled && !RenderIconForDisabled() &&
            !(g_renderContent && TileSnapshotUsesRegistration(*g_renderContent)))
            continue;

        std::wstring cacheName = ManifestGeneratedAssetCacheName(t.name);
        AddGeneratedAssetCacheFile(files, cacheName, outPath, t.w, t.h);

        for (int scale : scales)
            AddGeneratedAssetCacheFile(
                files,
                ScaleAssetPath(cacheName, scale),
                ScaleAssetPath(outPath, scale),
                ScalePixels(t.w, scale),
                ScalePixels(t.h, scale));
    }

    if (liveTileUpdateMode)
    {
        for (const auto& t : g_liveTileAssets)
        {
            std::wstring updateAssetPath = VersionedLiveTileAssetPath(t, liveTileToken);
            std::wstring outPath = ResolveManifestAssetPath(exeDir, updateAssetPath);
            liveTileUpdateAssets.push_back({ t.name, t.file, t.binding, updateAssetPath, t.w, t.h });
            AddGeneratedAssetCacheFile(files, LiveGeneratedAssetCacheName(t.name), outPath, t.w, t.h);
        }
    }

    return files;
}

static bool GeneratedAssetCacheFilesPresent(
    const std::wstring& cacheDir,
    const std::vector<GeneratedAssetCacheFile>& files)
{
    if (files.empty())
        return false;

    for (const auto& file : files)
    {
        if (!IsValidGeneratedPngWithDimensions(
                GeneratedAssetCacheFilePath(cacheDir, file.cacheRelativePath),
                file.expectedWidth,
                file.expectedHeight))
            return false;
    }

    return true;
}

static bool GeneratedAssetCacheComplete(
    const std::wstring& exeDir,
    const ManifestDisplayInfo& manifestInfo,
    const std::vector<int>& scales,
    bool liveTileUpdateMode,
    const std::wstring& stateKey)
{
    if (!GeneratedAssetCacheEnabled() || stateKey.empty())
        return false;

    std::vector<LiveTileUpdateAsset> unusedLiveTileAssets;
    std::vector<GeneratedAssetCacheFile> files = BuildGeneratedAssetCacheFileList(
        exeDir,
        manifestInfo,
        scales,
        liveTileUpdateMode,
        L"0000000000000000",
        unusedLiveTileAssets);

    return GeneratedAssetCacheFilesPresent(GeneratedAssetCacheDir(exeDir, stateKey), files);
}

static void DeleteDisabledAssetsForCurrentConfig(
    const std::wstring& exeDir,
    const ManifestDisplayInfo& manifestInfo,
    bool liveTileUpdateMode)
{
    if (g_renderContent && TileSnapshotUsesRegistration(*g_renderContent)) return;
    if (SecondaryLiveAssetsOnly(liveTileUpdateMode)) return;
    for (const auto& t : g_tiles)
    {
        bool staticWallpaperAssetEnabled = IsStaticWallpaperAssetEnabledForTile(t.name, liveTileUpdateMode);
        if (staticWallpaperAssetEnabled || RenderIconForDisabled())
            continue;

        if (!RenderDeleteDisabled() && !liveTileUpdateMode)
            continue;

        std::wstring manifestAssetPath = ManifestAssetPathForTile(manifestInfo, t);
        std::wstring outPath = ResolveManifestAssetPath(exeDir, manifestAssetPath);
        DeleteDisabledAssetFiles(outPath);
    }
}

static bool TryReusePublishedSecondaryLiveTileAssets(
    const std::wstring& exeDir,
    const ManifestDisplayInfo& manifestInfo,
    const std::vector<int>& scales,
    bool liveTileUpdateMode,
    const std::wstring& stateKey,
    std::vector<LiveTileUpdateAsset>& liveTileUpdateAssets)
{
    liveTileUpdateAssets.clear();
    if (!GeneratedAssetCacheEnabled() || !SecondaryLiveAssetsOnly(liveTileUpdateMode) || stateKey.size() != 16 || !IsHexToken(stateKey)) return false;
    std::vector<LiveTileUpdateAsset> candidate;
    const auto files = BuildGeneratedAssetCacheFileList(exeDir, manifestInfo, scales, true, stateKey, candidate);
    if (files.size() != std::size(g_liveTileAssets) || candidate.size() != std::size(g_liveTileAssets)) return false;
    for (const auto& file : files)
        if (!IsValidGeneratedPngWithDimensions(file.activePath, file.expectedWidth, file.expectedHeight)) return false;
    liveTileUpdateAssets = std::move(candidate);
    if (!IsQuietTileCycleLogging())
        Log(L"[i] Reusing published secondary image assets: %ls", stateKey.c_str());
    return true;
}

static bool TryRestoreGeneratedAssetCache(
    const std::wstring& exeDir,
    const ManifestDisplayInfo& manifestInfo,
    const std::vector<int>& scales,
    bool liveTileUpdateMode,
    const std::wstring& stateKey,
    std::vector<LiveTileUpdateAsset>& liveTileUpdateAssets)
{
    liveTileUpdateAssets.clear();
    if (!GeneratedAssetCacheEnabled() || stateKey.empty())
        return false;

    std::wstring liveTileToken = NewLiveTileAssetToken();
    std::vector<GeneratedAssetCacheFile> files = BuildGeneratedAssetCacheFileList(
        exeDir,
        manifestInfo,
        scales,
        liveTileUpdateMode,
        liveTileToken,
        liveTileUpdateAssets);
    if (files.empty())
    {
        liveTileUpdateAssets.clear();
        return false;
    }

    std::wstring cacheDir = GeneratedAssetCacheDir(exeDir, stateKey);
    {
        std::lock_guard<std::mutex> cacheLock(g_assetCacheMutex);
        if (!GeneratedAssetCacheFilesPresent(cacheDir, files))
        {
            liveTileUpdateAssets.clear();
            return false;
        }

        DeleteDisabledAssetsForCurrentConfig(exeDir, manifestInfo, liveTileUpdateMode);

        for (const auto& file : files)
        {
            std::wstring sourcePath = GeneratedAssetCacheFilePath(cacheDir, file.cacheRelativePath);
            if (!CopyPngFileAtomically(sourcePath, file.activePath) ||
                !IsValidGeneratedPngWithDimensions(file.activePath, file.expectedWidth, file.expectedHeight))
            {
                liveTileUpdateAssets.clear();
                return false;
            }
        }
    }

    Log(GetUiStringsSnapshot()->generatedAssetCacheHit.c_str(), stateKey.c_str());
    return true;
}

// The same decision point supports bounded fake rendering/writing in fixtures.
// Native publication and its freshness fences remain outside this helper.
template<class Reuse, class Restore, class Render>
static bool PrepareGeneratedImageAssets(Reuse reuse, Restore restore, Render render, bool& reusedAssets)
{
    reusedAssets = reuse();
    if (!reusedAssets) reusedAssets = restore();
    return reusedAssets || render();
}

static bool PublishGeneratedAssetCacheDir(
    const std::wstring& stagingCacheDir,
    const std::wstring& cacheDir,
    const wchar_t* logContext)
{
    ScopedAssetCacheProcessMutex processLock(cacheDir);
    if (!processLock.locked)
    {
        Log(L"[!] %ls: could not acquire asset cache process mutex; skipping cache publish.",
            logContext ? logContext : L"PublishGeneratedAssetCacheDir");
        DeleteDirectoryTree(stagingCacheDir);
        return false;
    }
    std::wstring retiredCacheDir;

    constexpr int kMaxPublishAttempts = 5;
    for (int attempt = 0; attempt < kMaxPublishAttempts; ++attempt)
    {
        if (GetFileAttributesW(cacheDir.c_str()) != INVALID_FILE_ATTRIBUTES)
        {
            if (!retiredCacheDir.empty())
            {
                DeleteDirectoryTree(retiredCacheDir);
                retiredCacheDir.clear();
            }

            std::wstring candidate = cacheDir + L".old." + NewUniqueSwapNonce();
            if (MoveFileExW(cacheDir.c_str(), candidate.c_str(), MOVEFILE_WRITE_THROUGH))
            {
                retiredCacheDir = std::move(candidate);
            }
            else
            {
                LogWin32Failure(L"MoveFileExW(cache retire)");
                if (!DeleteDirectoryTree(cacheDir) &&
                    GetFileAttributesW(cacheDir.c_str()) != INVALID_FILE_ATTRIBUTES)
                {
                    LogWin32Failure(L"DeleteDirectoryTree(cache retire)");
                    DeleteDirectoryTree(stagingCacheDir);
                    return false;
                }
            }
        }

        if (MoveFileExW(stagingCacheDir.c_str(), cacheDir.c_str(), MOVEFILE_WRITE_THROUGH))
        {
            if (!retiredCacheDir.empty())
                DeleteDirectoryTree(retiredCacheDir);
            return true;
        }

        const DWORD publishErr = GetLastError();
        const bool retryablePublishErr =
            publishErr == ERROR_ALREADY_EXISTS ||
            publishErr == ERROR_ACCESS_DENIED ||
            publishErr == ERROR_SHARING_VIOLATION;
        if (retryablePublishErr && attempt + 1 < kMaxPublishAttempts)
        {
            Sleep(static_cast<DWORD>(25u << attempt));
            continue;
        }

        SetLastError(publishErr);
        LogWin32Failure(logContext);
        DeleteDirectoryTree(stagingCacheDir);
        if (!retiredCacheDir.empty())
        {
            if (GetFileAttributesW(cacheDir.c_str()) == INVALID_FILE_ATTRIBUTES)
            {
                MoveFileExW(retiredCacheDir.c_str(), cacheDir.c_str(), MOVEFILE_WRITE_THROUGH);
            }
            else
            {
                DeleteDirectoryTree(retiredCacheDir);
            }
        }
        return false;
    }

    DeleteDirectoryTree(stagingCacheDir);
    return false;
}

static void SaveGeneratedAssetCache(
    const std::wstring& exeDir,
    const std::wstring& stateKey,
    const std::vector<GeneratedAssetCacheFile>& files)
{
    if (!GeneratedAssetCacheEnabled() || stateKey.empty() || files.empty())
        return;

    if (GeneratedAssetCacheMaxEntries() <= 0)
        return;

    std::wstring cacheDir = GeneratedAssetCacheDir(exeDir, stateKey);
    std::wstring stagingCacheDir = cacheDir + L".save." + NewLiveTileAssetToken();
    ScopedActiveAssetCacheStagingDir activeStagingGuard(stagingCacheDir);
    DeleteDirectoryTree(stagingCacheDir);

    bool savedAny = false;
    bool ok = true;
    for (const auto& file : files)
    {
        if (!IsValidGeneratedPngWithDimensions(file.activePath, file.expectedWidth, file.expectedHeight))
        {
            ok = false;
            continue;
        }

        std::wstring cachePath = GeneratedAssetCacheFilePath(stagingCacheDir, file.cacheRelativePath);
        if (CopyPngFileAtomically(file.activePath, cachePath))
        {
            savedAny = true;
        }
        else
        {
            ok = false;
        }
    }

    if (savedAny && ok && GeneratedAssetCacheFilesPresent(stagingCacheDir, files))
    {
        bool published = false;
        {
            std::lock_guard<std::mutex> cacheLock(g_assetCacheMutex);
            if (!PublishGeneratedAssetCacheDir(stagingCacheDir, cacheDir, L"MoveFileExW(cache publish)"))
            {
                return;
            }
            published = true;
        }

        if (published)
        {
            Log(GetUiStringsSnapshot()->generatedAssetCacheSaved.c_str(), stateKey.c_str());
            PruneGeneratedAssetCache(exeDir);
        }
        return;
    }

    DeleteDirectoryTree(stagingCacheDir);
}

static std::wstring ManifestAssetPathForTile(const ManifestDisplayInfo& info, const Tile& tile)
{
    std::wstring path;
    if (wcscmp(tile.name, L"StoreLogo") == 0)
        path = info.propertiesLogo;
    else if (wcscmp(tile.name, L"MediumTile") == 0)
        path = info.square150x150Logo;
    else if (wcscmp(tile.name, L"Square44x44Logo") == 0)
        path = info.square44x44Logo;
    else if (wcscmp(tile.name, L"Square30x30Logo") == 0)
        path = info.square30x30Logo;
    else if (wcscmp(tile.name, L"SmallTile") == 0)
        path = info.square71x71Logo;
    else if (wcscmp(tile.name, L"WideTile") == 0)
        path = info.wide310x150Logo;
    else if (wcscmp(tile.name, L"LargeTile") == 0)
        path = info.square310x310Logo;
    else if (wcscmp(tile.name, L"SplashScreen") == 0)
        path = info.splashScreenImage;

    return IsManifestRelativeAssetPath(path) ? path : tile.file;
}

static void RecordGenerationCompletion(unsigned long long id, bool success)
{
    if (id == 0)
        return;

    {
        std::lock_guard<std::mutex> lk(g_generationCompletionMutex);
        g_generationCompletions.push_back({ id, success });
        if (g_generationCompletions.size() > 64)
            g_generationCompletions.erase(g_generationCompletions.begin());
    }
    WakePollThread();
}

static bool TryGetGenerationCompletion(unsigned long long id, bool& success)
{
    std::lock_guard<std::mutex> lk(g_generationCompletionMutex);
    for (const auto& record : g_generationCompletions)
    {
        if (record.id == id)
        {
            success = record.success;
            return true;
        }
    }
    return false;
}

static uint32_t ReadPngBigEndian32(const BYTE* p)
{
    return (static_cast<uint32_t>(p[0]) << 24) |
        (static_cast<uint32_t>(p[1]) << 16) |
        (static_cast<uint32_t>(p[2]) << 8) |
        static_cast<uint32_t>(p[3]);
}

static uint32_t PngCrc32Update(uint32_t crc, const BYTE* data, size_t len)
{
    return aip::png::Crc32Update(crc, data, len);
}

static bool PngChunkTypeEquals(const BYTE* type, const char (&name)[5])
{
    return memcmp(type, name, 4) == 0;
}

static bool ReadPngExact(HANDLE h, BYTE* buffer, DWORD len)
{
    DWORD total = 0;
    while (total < len)
    {
        DWORD read = 0;
        if (!ReadFile(h, buffer + total, len - total, &read, nullptr) || read == 0)
            return false;
        total += read;
    }
    return true;
}

struct GeneratedPngInfo
{
    uint32_t width = 0;
    uint32_t height = 0;
};

static bool TryReadGeneratedPngInfo(const std::wstring& path, GeneratedPngInfo& info)
{
    info = {};

    WIN32_FILE_ATTRIBUTE_DATA data{};
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data))
        return false;
    if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
        return false;

    ULARGE_INTEGER size{};
    size.LowPart = data.nFileSizeLow;
    size.HighPart = data.nFileSizeHigh;
    if (size.QuadPart < 33)
        return false;
    if (size.QuadPart > 64ull * 1024ull * 1024ull)
        return false;

    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return false;

    bool ok = false;
    bool parseOk = true;
    unsigned long long pos = 0;

    static const BYTE pngSignature[8] = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };
    BYTE signature[sizeof(pngSignature)] = {};
    if (!ReadPngExact(h, signature, static_cast<DWORD>(sizeof(signature))) ||
        memcmp(signature, pngSignature, sizeof(pngSignature)) != 0)
    {
        CloseHandle(h);
        return false;
    }

    pos = sizeof(pngSignature);
    bool sawIhdr = false;
    bool sawIdat = false;
    bool sawIend = false;
    while (pos + 12 <= size.QuadPart)
    {
        BYTE chunkHeader[8] = {};
        if (!ReadPngExact(h, chunkHeader, sizeof(chunkHeader)))
        {
            parseOk = false;
            break;
        }
        pos += sizeof(chunkHeader);

        uint32_t chunkLen = ReadPngBigEndian32(chunkHeader);
        BYTE chunkType[4] = {};
        memcpy(chunkType, chunkHeader + 4, sizeof(chunkType));

        if (chunkLen > size.QuadPart - pos - 4)
        {
            parseOk = false;
            break;
        }

        uint32_t crc = PngCrc32Update(0xFFFFFFFFu, chunkType, sizeof(chunkType));
        BYTE ihdr[13] = {};
        if (PngChunkTypeEquals(chunkType, "IHDR"))
        {
            if (chunkLen != sizeof(ihdr) || !ReadPngExact(h, ihdr, sizeof(ihdr)))
            {
                parseOk = false;
                break;
            }
            crc = PngCrc32Update(crc, ihdr, sizeof(ihdr));
            pos += chunkLen;
        }
        else
        {
            uint32_t remaining = chunkLen;
            BYTE chunkBuffer[4096] = {};
            while (remaining > 0)
            {
                DWORD request = remaining > sizeof(chunkBuffer) ? sizeof(chunkBuffer) : remaining;
                if (!ReadPngExact(h, chunkBuffer, request))
                {
                    parseOk = false;
                    break;
                }
                crc = PngCrc32Update(crc, chunkBuffer, request);
                remaining -= request;
                pos += request;
            }
            if (!parseOk)
                break;
        }

        BYTE crcBytes[4] = {};
        if (!ReadPngExact(h, crcBytes, sizeof(crcBytes)))
        {
            parseOk = false;
            break;
        }
        pos += sizeof(crcBytes);

        uint32_t expectedCrc = ReadPngBigEndian32(crcBytes);
        if (~crc != expectedCrc)
        {
            parseOk = false;
            break;
        }

        if (PngChunkTypeEquals(chunkType, "IHDR"))
        {
            if (sawIhdr || pos != 33)
            {
                parseOk = false;
                break;
            }
            uint32_t width = ReadPngBigEndian32(ihdr);
            uint32_t height = ReadPngBigEndian32(ihdr + 4);
            if (width == 0 || height == 0)
            {
                parseOk = false;
                break;
            }
            info.width = width;
            info.height = height;
            sawIhdr = true;
        }
        else if (!sawIhdr)
        {
            parseOk = false;
            break;
        }
        else if (PngChunkTypeEquals(chunkType, "IDAT"))
        {
            if (chunkLen == 0 || sawIend)
            {
                parseOk = false;
                break;
            }
            sawIdat = true;
        }
        else if (PngChunkTypeEquals(chunkType, "IEND"))
        {
            if (chunkLen != 0 || !sawIdat)
            {
                parseOk = false;
                break;
            }
            sawIend = true;
            break;
        }
    }

    ok = parseOk && sawIhdr && sawIdat && sawIend && pos == size.QuadPart;
    CloseHandle(h);
    return ok;
}

static bool IsValidGeneratedPng(const std::wstring& path)
{
    GeneratedPngInfo info{};
    return TryReadGeneratedPngInfo(path, info);
}

static bool IsValidGeneratedPngWithDimensions(const std::wstring& path, int expectedWidth, int expectedHeight)
{
    if (expectedWidth <= 0 || expectedHeight <= 0)
        return false;

    GeneratedPngInfo info{};
    if (!TryReadGeneratedPngInfo(path, info))
        return false;

    return info.width == static_cast<uint32_t>(expectedWidth) &&
        info.height == static_cast<uint32_t>(expectedHeight);
}

static bool LooksLikeUriPath(const std::wstring& path)
{
    size_t colon = path.find(L':');
    if (colon == std::wstring::npos)
        return false;

    size_t slash = path.find_first_of(L"\\/");
    if (slash != std::wstring::npos && slash < colon)
        return false;

    return !(colon == 1 && path.size() > 2 && (path[2] == L'\\' || path[2] == L'/'));
}

static void AddUniqueManifestAsset(std::vector<std::wstring>& assets, const std::wstring& rawPath)
{
    std::wstring path = TrimCopy(rawPath);
    if (path.empty() || LooksLikeUriPath(path))
        return;

    for (const auto& existing : assets)
    {
        if (IEquals(existing, path))
            return;
    }
    assets.push_back(path);
}

static std::vector<std::wstring> CurrentManifestAssetPaths()
{
    ManifestDisplayInfo info = CurrentManifestDisplayInfo();
    std::vector<std::wstring> assets;
    AddUniqueManifestAsset(assets, info.propertiesLogo);
    AddUniqueManifestAsset(assets, info.square150x150Logo);
    AddUniqueManifestAsset(assets, info.square44x44Logo);
    AddUniqueManifestAsset(assets, info.square30x30Logo);
    AddUniqueManifestAsset(assets, info.square71x71Logo);
    AddUniqueManifestAsset(assets, info.wide310x150Logo);
    AddUniqueManifestAsset(assets, info.square310x310Logo);
    AddUniqueManifestAsset(assets, info.splashScreenImage);
    return assets;
}

static std::wstring ResolveManifestAssetPath(const std::wstring& exeDir, const std::wstring& assetPath)
{
    if (!PathIsRelativeW(assetPath.c_str()))
        return assetPath;

    if (assetPath.size() >= 1 && (assetPath[0] == L'\\' || assetPath[0] == L'/'))
        return exeDir + assetPath;

    return exeDir + L"\\" + assetPath;
}

static std::wstring FindMissingManifestAssets(const std::wstring& exeDir)
{
    std::wstring missing;
    for (const auto& assetPath : CurrentManifestAssetPaths())
    {
        std::wstring path = ResolveManifestAssetPath(exeDir, assetPath);
        if (!IsValidGeneratedPng(path))
        {
            if (!missing.empty())
                missing += L", ";
            missing += assetPath;
        }
    }
    return missing;
}

static void ClearRegistrationUnresolvedLocked()
{
    if (g_registrationUnresolvedProcess)
    {
        CloseHandle(g_registrationUnresolvedProcess);
        g_registrationUnresolvedProcess = nullptr;
    }
    g_registrationUnresolved = false;
    g_registrationUnresolvedPid = 0;
    g_registrationUnresolvedReason.clear();
    g_registrationUnresolvedSince = steady_clock::time_point{};
}

static void MarkRegistrationUnresolved(const std::wstring& reason, HANDLE processHandle, DWORD processId)
{
    HANDLE oldHandle = nullptr;
    std::wstring storedReason = reason.empty() ? L"unknown registration state" : reason;
    {
        std::lock_guard<std::mutex> lk(g_registrationUnresolvedMutex);
        oldHandle = g_registrationUnresolvedProcess;
        g_registrationUnresolved = true;
        g_registrationUnresolvedProcess = processHandle;
        g_registrationUnresolvedPid = processId;
        g_registrationUnresolvedSince = steady_clock::now();
        g_registrationUnresolvedReason = storedReason;
    }

    if (oldHandle && oldHandle != processHandle)
        CloseHandle(oldHandle);

    Log(GetUiStringsSnapshot()->registrationUnresolvedMarked.c_str(), storedReason.c_str());
}

static bool RegistrationUnresolvedRecorded()
{
    std::lock_guard<std::mutex> lk(g_registrationUnresolvedMutex);
    return g_registrationUnresolved;
}

static bool RegistrationBlockedByUnresolved(std::wstring& reason)
{
    std::wstring clearedReason;
    std::wstring expiredReason;
    bool blocked = false;

    {
        std::lock_guard<std::mutex> lk(g_registrationUnresolvedMutex);
        if (!g_registrationUnresolved)
            return false;

        bool stillUnresolved = true;
        if (g_registrationUnresolvedProcess)
        {
            DWORD waitResult = WaitForSingleObject(g_registrationUnresolvedProcess, 0);
            if (waitResult == WAIT_OBJECT_0)
            {
                clearedReason = g_registrationUnresolvedReason;
                ClearRegistrationUnresolvedLocked();
                stillUnresolved = false;
            }
            else if (waitResult == WAIT_FAILED)
            {
                clearedReason = g_registrationUnresolvedReason;
                ClearRegistrationUnresolvedLocked();
                stillUnresolved = false;
            }
        }

        if (stillUnresolved)
        {
            int blockMs = IniReadClampedI(L"Settings", L"RegistrationUnresolvedBlockMs", 300000, 0, 3600000);
            if (blockMs <= 0 || ElapsedMs(g_registrationUnresolvedSince, steady_clock::now()) >= blockMs)
            {
                expiredReason = g_registrationUnresolvedReason;
                ClearRegistrationUnresolvedLocked();
                stillUnresolved = false;
            }
        }

        if (stillUnresolved)
        {
            reason = g_registrationUnresolvedReason;
            if (g_registrationUnresolvedPid)
                reason += L" (pid=" + std::to_wstring(g_registrationUnresolvedPid) + L")";
            blocked = true;
        }
    }

    if (!clearedReason.empty())
        Log(GetUiStringsSnapshot()->registrationUnresolvedCleared.c_str(), clearedReason.c_str());
    if (!expiredReason.empty())
        Log(GetUiStringsSnapshot()->registrationUnresolvedExpired.c_str(), expiredReason.c_str());

    return blocked;
}

static bool StartupGeneratedAssetsPresent(const std::wstring& exeDir)
{
    ManifestDisplayInfo manifestInfo = CurrentManifestDisplayInfo();
    std::vector<int> scales = GetConfiguredScales();

    if (UseExperimentalLiveTileUpdate())
    {
        for (const auto& t : g_tiles)
        {
            std::wstring manifestAssetPath = ManifestAssetPathForTile(manifestInfo, t);
            std::wstring basePath = ResolveManifestAssetPath(exeDir, manifestAssetPath);

            if (!RenderIconForDisabled())
            {
                if (PathFileExistsW(basePath.c_str()))
                    return false;
                for (int scale : SUPPORTED_ASSET_SCALES)
                {
                    if (PathFileExistsW(ScaleAssetPath(basePath, scale).c_str()))
                        return false;
                }
                continue;
            }

            if (!IsValidGeneratedPngWithDimensions(basePath, t.w, t.h))
                return false;

            for (int scale : scales)
            {
                std::wstring scaledPath = ScaleAssetPath(basePath, scale);
                if (!IsValidGeneratedPngWithDimensions(scaledPath, ScalePixels(t.w, scale), ScalePixels(t.h, scale)))
                    return false;
            }
        }

        for (const auto& asset : g_liveTileAssets)
        {
            std::wstring path = ResolveManifestAssetPath(exeDir, asset.file);
            if (!IsValidGeneratedPngWithDimensions(path, asset.w, asset.h))
                return false;
        }

        return true;
    }

    for (const auto& t : g_tiles)
    {
        std::wstring manifestAssetPath = ManifestAssetPathForTile(manifestInfo, t);
        std::wstring basePath = ResolveManifestAssetPath(exeDir, manifestAssetPath);

        bool generatedByCurrentConfig =
            IniReadI(L"Assets", t.name, 0) != 0 ||
            RenderIconForDisabled();
        if (!generatedByCurrentConfig)
            continue;

        if (!IsValidGeneratedPngWithDimensions(basePath, t.w, t.h))
            return false;

        for (int scale : scales)
        {
            std::wstring scaledPath = ScaleAssetPath(basePath, scale);
            if (!IsValidGeneratedPngWithDimensions(scaledPath, ScalePixels(t.w, scale), ScalePixels(t.h, scale)))
                return false;
        }
    }
    return true;
}

static void HashWide(uint64_t& hash, const std::wstring& text)
{
    static constexpr uint64_t FNV_PRIME = 1099511628211ull;
    const BYTE* bytes = reinterpret_cast<const BYTE*>(text.data());
    size_t len = text.size() * sizeof(wchar_t);
    for (size_t i = 0; i < len; ++i)
    {
        hash ^= bytes[i];
        hash *= FNV_PRIME;
    }
    hash ^= 0xff;
    hash *= FNV_PRIME;
}

static std::wstring Hex64(uint64_t value)
{
    wchar_t buf[32];
    swprintf(buf, _countof(buf), L"%016llX", static_cast<unsigned long long>(value));
    return buf;
}

static std::wstring FileFingerprint(const std::wstring& path)
{
    WIN32_FILE_ATTRIBUTE_DATA data{};
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data))
        return path + L"|missing";

    ULARGE_INTEGER size{};
    size.LowPart = data.nFileSizeLow;
    size.HighPart = data.nFileSizeHigh;
    ULARGE_INTEGER time{};
    time.LowPart = data.ftLastWriteTime.dwLowDateTime;
    time.HighPart = data.ftLastWriteTime.dwHighDateTime;

    return path + L"|size=" + Hex64(size.QuadPart) + L"|mtime=" + Hex64(time.QuadPart);
}

static void AppendRectFingerprint(std::wstring& out, const wchar_t* name, const RECT& rect)
{
    out += name;
    out += L"=" + IntToWString(rect.left) + L"," + IntToWString(rect.top) + L"," +
        IntToWString(rect.right) + L"," + IntToWString(rect.bottom) + L";";
}

static std::wstring BuildGenerationStateKey(const std::wstring& wallpaperPath)
{
    const auto iconPreference=IniReadS(L"Settings",L"TileIconFont",L"Auto");
    std::wstring state;
    state += L"v=10;";
    state+=L"iconFont="+iconPreference+L";";
    if (const auto* policy = aip::content::CurrentTileDeliveryPolicy())
        state += aip::content::TileDeliveryPolicyKey(*policy);
    if (SecondaryLiveAssetsOnly(UseExperimentalLiveTileUpdate())) state += L"secondaryLiveOnly=1;";
    const bool bakedText = !UseExperimentalLiveTileUpdate() ||
        ConfiguredManifestCompatibilityTarget() != ManifestCompatibilityTarget::Windows10 ||
        (g_renderContent&&g_renderContent->batterySource&&!LiveTileUsesAdaptiveXml()) ||
        (g_renderContent && g_renderContent->textMode == aip::content::TextMode::Overlay);
    if (g_renderContent)
    {
        state += L"topic=" + g_renderContent->artworkTopic + L":v4;appearance=" + g_renderContent->registrationAppearance.background +
            L":" + g_renderContent->registrationAppearance.backgroundColor + L":" + g_renderContent->registrationAppearance.branding + L";";
        state += L"contentMode=" + std::to_wstring(static_cast<int>(g_renderContent->textMode)) + L";";
        if(g_renderContent->discordAccountSource)state+=aip::content::DiscordAccountPresentationKey(*g_renderContent)+L":"+FileFingerprint(g_renderContent->discordAvatarPath);
        if(g_renderContent->discordPresenceSource&&g_renderContent->textMode!=aip::content::TextMode::Off)state+=aip::content::DiscordPresencePresentationKey(*g_renderContent)+L";";
        if (g_renderContent->galleryFrame) state += L"galleryFit=" + std::to_wstring(g_renderContent->galleryContain) + L";";
        state += L"contentBackground=" + std::to_wstring(static_cast<int>(g_renderContent->backgroundId)) + L";";
        if (bakedText && !g_renderContent->rssHeadlines.empty())
            state += L"rssLayout=ReadableV2;" + aip::content::TextPresentationKey(g_renderContent->presentation) + L";";
        if (bakedText) for (const auto& headline : g_renderContent->rssHeadlines)
            state += L"rss=" + std::to_wstring(headline.primary.size()) + L":" + headline.primary + L":" + headline.secondary;
        if (bakedText && g_renderContent->textMode != aip::content::TextMode::Off) {
            if(aip::content::HasDefaultStatusHeading(*g_renderContent))state+=L"StatusHeadingClock1;";
            if(g_renderContent->smtcSource)state+=L"MediaIndicatorGeometry2;";
            if(g_renderContent->batterySource){
                state+=L"Battery1:"+std::to_wstring(g_renderContent->batteryText.rightColumnPercent)+L":"+std::to_wstring(g_renderContent->batteryText.criticalView)+L";";
                for(const auto& field:{g_renderContent->batteryText.charge,g_renderContent->batteryText.status,g_renderContent->batteryText.runtime,g_renderContent->batteryText.wear,
                    g_renderContent->batteryText.metricLabel,g_renderContent->batteryText.metricValue,g_renderContent->batteryText.details})state+=L"battery="+std::to_wstring(field.size())+L":"+field;
            }
            if(g_renderContent->gameSource)state+=L"GameRows3:"+aip::content::TextPresentationKey(g_renderContent->presentation)+L";";
            if(g_renderContent->mailSource){
                state+=L"MailNative1:"+std::to_wstring(g_renderContent->mailMessageIndex)+L":"+std::to_wstring(g_renderContent->mailIncludeLarge)+L";";
                for(const auto& row:g_renderContent->mailRows)for(const auto& field:{row.primary,row.secondary})state+=L"mail="+std::to_wstring(field.size())+L":"+field;
            }
            if (g_renderContent->presentation.Active()) state += L"textPresentation=" + aip::content::TextPresentationKey(g_renderContent->presentation) + L";";
            state += L"prayerSource=" + std::to_wstring(g_renderContent->prayerSource) + L";";
            if (g_renderContent->prayerSource) {
                for (const auto& field : {g_renderContent->prayerClock.time,g_renderContent->prayerClock.prayer,g_renderContent->prayerClock.location,
                    g_renderContent->prayerClock.minutes,g_renderContent->prayerClock.countdown,g_renderContent->prayerClock.details})
                    state += L"prayerClock=" + std::to_wstring(field.size()) + L":" + field;
                state += L"prayerTimetable=" + std::to_wstring(g_renderContent->prayerClock.showTimetable) + L";";
                state += L"prayerTimetableGap=" + std::to_wstring(g_renderContent->prayerClock.timetableGapLines) + L";";
                if (!g_renderContent->prayerClock.Available()) state += L"prayerFallbackWrap2;";
            }
            if (g_renderContent->rssSource && g_renderContent->wrapSourceText) state += L"rssFallbackWrap2;";
            state += L"wrapSourceText=" + std::to_wstring(g_renderContent->wrapSourceText) + L";";
            state += L"detailTopic=" + g_renderContent->detailTopic + L";";
            for (const auto& row : g_renderContent->detailRows)
                for (const auto& field : {row.primary, row.secondary, row.badge, row.iconTopic})
                    state += L"detail=" + std::to_wstring(field.size()) + L":" + field;
            state += L"smtc=" + std::to_wstring(g_renderContent->smtcSource) + L":" +
                std::to_wstring(static_cast<int>(g_renderContent->smtcState)) + L":" +
                std::to_wstring(static_cast<int>(g_renderContent->smtcIndicator)) + L":" +
                std::to_wstring(g_renderContent->smtcShowRepeatShuffle) + L":" +
                std::to_wstring(static_cast<int>(g_renderContent->smtcRepeat)) + L":" +
                std::to_wstring(static_cast<int>(g_renderContent->smtcShuffle)) + L":" +
                FileFingerprint(g_renderContent->smtcAppIconPath) + L";";
        }
        if (bakedText && g_renderContent->textMode != aip::content::TextMode::Off)
            for (const auto& field : {g_renderContent->text.primary, g_renderContent->text.secondary, g_renderContent->text.badge})
                state += std::to_wstring(field.size()) + L":" + field;
    }
    state += L"wallpaper=" + FileFingerprint(wallpaperPath) + L";";
    state += L"wallpaperDecodeLowMemory=" + IntToWString(IniReadI(L"Settings", L"WallpaperDecodeLowMemory", 1) ? 1 : 0) + L";";
    state += L"wallpaperDecodeMaxLongEdge=" + IntToWString(IniReadClampedI(L"Settings", L"WallpaperDecodeMaxLongEdge", 0, 0, 32768)) + L";";
    state += L"exe=" + FileFingerprint(g_exePath) + L";";
    state += L"manifest=" + FileFingerprint(GetExeDir() + L"\\AppxManifest.xml") + L";";
    state += L"method=" + std::wstring(WallpaperDetectionMethodName(CurrentWallpaperDetectionMethod())) + L";";
    state += L"methodFallback=" + IntToWString(g_wallpaperDetectionFallbackOnInvalid ? 1 : 0) + L";";
    state += L"usePowerShell=" + IntToWString(UsePowerShell() ? 1 : 0) + L";";
    state += L"liveTileUpdateMode=" + LiveTileUpdateModeIniValue(ConfiguredLiveTileUpdateMode()) + L";";
    state += L"liveTileTemplateStyle=" + LiveTileTemplateStyleIniValue(ConfiguredLiveTileTemplateStyle()) + L";";
    // Only a limit is recorded, so Disabled keeps every existing key unchanged.
    if (const auto payloadLimit = ConfiguredLiveTilePayloadLimit(); payloadLimit != L"Disabled")
        state += L"liveTilePayloadLimit=" + payloadLimit + L";";
    if (ShouldUseAdaptiveStaticTextFallback())
        state += L"adaptiveStaticText=1;";
    state += L"liveTileBranding=" + LiveTileBrandingIniValue(ConfiguredLiveTileBranding()) + L";";
    state += L"effectiveLiveTileUpdate=" + IntToWString(UseExperimentalLiveTileUpdate() ? 1 : 0) + L";";
    const bool galleryFit = g_renderContent && g_renderContent->galleryFrame;
    if(g_renderContent&&g_renderContent->capturedWallpaperFit>=0)
        state+=L"capturedFit="+IntToWString(g_renderContent->capturedWallpaperFit)+L";";
    state += L"disableFitting=" + IntToWString(!galleryFit && RenderDisableFitting() ? 1 : 0) + L";";
    state += L"fit=" + IntToWString(static_cast<int>(galleryFit ? (g_renderContent->galleryContain ? FitMode::Fit : FitMode::Fill) :
        RenderDisableFitting() ? FitMode::Fill : GetWallpaperFit())) + L";";
    state += L"desktopIconForDisabled=" + IntToWString(RenderIconForDisabled() ? 1 : 0) + L";";
    state += L"deleteDisabledAssets=" + IntToWString(RenderDeleteDisabled() ? 1 : 0) + L";";
    state += L"scaleAuto=" + IntToWString(RenderScaleAuto() ? 1 : 0) + L";";

    std::vector<int> scales = GetConfiguredScales();
    state += L"scales=";
    for (int scale : scales)
        state += IntToWString(scale) + L",";
    state += L";";

    RECT primaryRect{};
    if (GetPrimaryMonitorRect(primaryRect))
        AppendRectFingerprint(state, L"primary", primaryRect);
    RECT virtualRect{};
    if (GetVirtualDesktopRect(virtualRect))
        AppendRectFingerprint(state, L"virtual", virtualRect);

    for (const auto& t : g_tiles)
        state += std::wstring(t.name) + L"=" + IntToWString(IniReadI(L"Assets", t.name, 0) ? 1 : 0) + L";";

    state += L"tileTextEnabled=" + IntToWString(IniReadI(L"TileText", L"Enabled", 0) ? 1 : 0) + L";";
    if (bakedText) {
        state += L"tileText=" + IniReadS(L"TileText", L"Text", L"") + L";";
        state += L"tileTextSecondary=" + IniReadS(L"TileText", L"SecondaryText", L"") + L";";
        state += L"tileTextBadge=" + IniReadS(L"TileText", L"BadgeText", L"") + L";";
    }
    state += L"tileTextBackground=" + EffectiveManifestBackgroundColor() + L";";
    state += L"tileTextApplyMedium=" + IntToWString(IniReadI(L"TileText", L"ApplyToMediumTile", 1) ? 1 : 0) + L";";
    state += L"tileTextApplyWide=" + IntToWString(IniReadI(L"TileText", L"ApplyToWideTile", 1) ? 1 : 0) + L";";
    state += L"tileTextApplyLarge=" + IntToWString(IniReadI(L"TileText", L"ApplyToLargeTile", 1) ? 1 : 0) + L";";

    uint64_t hash = 14695981039346656037ull;
    HashWide(hash, state);
    return Hex64(hash);
}

static std::wstring BuildLiveTileModeReregistrationStateKey()
{
    std::wstring state;
    ManifestDisplayInfo manifestInfo = CurrentManifestDisplayInfo();

    state += L"v=2;";
    state += L"mode=" + LiveTileUpdateModeIniValue(ConfiguredLiveTileUpdateMode()) + L";";
    state += L"target=" + ManifestCompatibilityTargetIniValue(ConfiguredManifestCompatibilityTarget()) + L";";
    state += L"identity=" + manifestInfo.identityName + L";";
    state += L"appId=" + manifestInfo.applicationId + L";";
    state += L"exe=" + manifestInfo.executable + L";";
    state += L"displayName=" + manifestInfo.displayName + L";";
    state += L"desktopIconForDisabled=" + IntToWString(RenderIconForDisabled() ? 1 : 0) + L";";
    state += L"hideDisabled=" + IntToWString(g_hideDisabled ? 1 : 0) + L";";
    state += L"deleteDisabled=" + IntToWString(RenderDeleteDisabled() ? 1 : 0) + L";";

    for (const auto& t : g_tiles)
        state += std::wstring(t.name) + L"=" + IntToWString(IniReadI(L"Assets", t.name, 0) ? 1 : 0) + L";";

    uint64_t hash = 14695981039346656037ull;
    HashWide(hash, state);
    return Hex64(hash);
}

static bool LiveTileModeReregistrationStateIsCurrent()
{
    std::wstring last = IniReadS(L"State", L"LastLiveTileModeReregistrationKey", L"");
    return !last.empty() && IEquals(last, BuildLiveTileModeReregistrationStateKey());
}

static void StoreLiveTileModeReregistrationState()
{
    std::wstring key = BuildLiveTileModeReregistrationStateKey();
    if (!key.empty() && !IniWrite(L"State", L"LastLiveTileModeReregistrationKey", key.c_str()))
        return;
}

static bool LiveTileModeReregistrationPending()
{
    return IniReadI(L"State", L"LiveTileModeReregistrationPending", 0) != 0;
}

static void SetLiveTileModeReregistrationPending(bool pending)
{
    if (!IniWrite(L"State", L"LiveTileModeReregistrationPending", pending ? L"1" : L"0"))
        return;
}

static bool LiveTileWasClearedOnShutdown()
{
    return IniReadI(L"State", L"LiveTileClearedOnShutdown", 0) != 0;
}

static void SetLiveTileClearedOnShutdown(bool cleared)
{
    if (!IniWrite(L"State", L"LiveTileClearedOnShutdown", cleared ? L"1" : L"0"))
        return;
}

static bool StartupLiveTileClearedStateNeedsGeneration()
{
    return UseExperimentalLiveTileUpdate() && LiveTileWasClearedOnShutdown();
}

static bool FixedPackagedLiveTileModeNeedsUnpackagedReregistration()
{
    // Individual tiles no longer change the main package's static/live asset
    // mode. A Registration tile owns a different package entirely.
    if (TileInstanceModeRequested()) return false;
    bool shouldRunPackaged = false;
    if (!LiveTileModeHasFixedRuntime(
            ConfiguredLiveTileUpdateMode(),
            ConfiguredManifestCompatibilityTarget(),
            shouldRunPackaged))
        return false;

    if (!shouldRunPackaged)
        return false;

    return LiveTileModeReregistrationPending() || !LiveTileModeReregistrationStateIsCurrent();
}

static bool StartupGenerationCanSkip(const std::wstring& wallpaperPath)
{
    if (!g_generateOnStartupOnlyWhenChanged)
        return false;
    if (LiveTileModeReregistrationPending())
        return false;
    if (StartupLiveTileClearedStateNeedsGeneration())
        return false;

    std::wstring last = IniReadS(L"State", L"LastSuccessfulGenerationKey", L"");
    if (last.empty() || !IEquals(last, BuildGenerationStateKey(wallpaperPath)))
        return false;

    return StartupGeneratedAssetsPresent(GetExeDir());
}

static void StoreSuccessfulGenerationState(const std::wstring& wallpaperPath)
{
    std::wstring key = BuildGenerationStateKey(wallpaperPath);
    if (!key.empty() && !IniWrite(L"State", L"LastSuccessfulGenerationKey", key.c_str()))
        return;
}

static bool PrepareWallpaperRenderSource(
    Bitmap* src,
    FitMode& renderMode,
    std::unique_ptr<Bitmap>& preparedWallpaper,
    Bitmap*& renderSource)
{
    if (!src)
        return false;

    if (g_renderContent && g_renderContent->galleryFrame) {
        renderSource = src; renderMode = g_renderContent->galleryContain ? FitMode::Fit : FitMode::Fill;
        preparedWallpaper.reset(); return true; // Independent from desktop Tile/Span/disable-fitting.
    }

    // A synthetic blank source is independent of the desktop fit setting.
    // Tile/Span preparation would otherwise introduce an opaque desktop canvas.
    if (ContentHasTransparentBackground()) {
        renderSource = src;
        renderMode = FitMode::Fill;
        preparedWallpaper.reset();
        return true;
    }

    FitMode mode = RenderDisableFitting() ? FitMode::Fill : GetWallpaperFit();
    renderSource = src;
    renderMode = mode;
    preparedWallpaper.reset();

    if (mode == FitMode::Tile || mode == FitMode::Span)
    {
        preparedWallpaper.reset((mode == FitMode::Tile)
            ? BuildTiledPrimaryBitmap(src)
            : BuildSpannedPrimaryBitmap(src));
        if (preparedWallpaper)
        {
            renderSource = preparedWallpaper.get();
            renderMode = FitMode::Fill;
        }
        else
        {
            renderMode = FitMode::Fill;
        }
    }

    return true;
}

static bool SaveGeneratedAssetCacheBitmap(Bitmap* bitmap, const std::wstring& path)
{
    DWORD dirError = ERROR_SUCCESS;
    if (!EnsureParentDirectoryForFile(path, &dirError))
    {
        LogWin32Failure(GetUiStringsSnapshot()->createAssetsDirectoryOperation.c_str(), dirError);
        Log(GetUiStringsSnapshot()->failedSaveAsset.c_str(), path.c_str());
        return false;
    }

    if (SavePNG(bitmap, path.c_str()))
        return true;

    Log(GetUiStringsSnapshot()->failedSaveAsset.c_str(), path.c_str());
    return false;
}

static bool ShouldBakeTileTextIntoAssets(bool liveTileUpdateMode)
{
    if (!TileTextOverlayEnabled())
        return false;

    if (g_renderContent && g_renderContent->textMode == aip::content::TextMode::Overlay)
        return true;
    if(g_renderContent&&g_renderContent->batterySource&&!LiveTileUsesAdaptiveXml())return true;

    // Windows 10 Live Tiles can carry text in adaptive or preset-catalog XML.
    // Static/registration tiles and older Live Tiles need it baked into PNGs.
    return !liveTileUpdateMode || ConfiguredManifestCompatibilityTarget() != ManifestCompatibilityTarget::Windows10;
}

static bool GenerationHasWallpaperBackedAssets(bool liveTileUpdateMode)
{
    if (liveTileUpdateMode)
        return true;

    for (const auto& t : g_tiles)
    {
        if (IniReadI(L"Assets", t.name, 0) != 0)
            return true;
    }
    return false;
}

static void AddLongEdgeCandidate(int& maxLongEdge, int width, int height)
{
    if (width > 0)
        maxLongEdge = std::max(maxLongEdge, width);
    if (height > 0)
        maxLongEdge = std::max(maxLongEdge, height);
}

static int MaxWallpaperBackedAssetLongEdge(const std::vector<int>& scales, bool liveTileUpdateMode)
{
    int maxLongEdge = 0;

    if (!liveTileUpdateMode)
    {
        for (const auto& t : g_tiles)
        {
            if (IniReadI(L"Assets", t.name, 0) == 0)
                continue;

            AddLongEdgeCandidate(maxLongEdge, t.w, t.h);
            for (int scale : scales)
                AddLongEdgeCandidate(maxLongEdge, ScalePixels(t.w, scale), ScalePixels(t.h, scale));
        }
    }

    if (liveTileUpdateMode)
    {
        for (const auto& t : g_liveTileAssets)
            AddLongEdgeCandidate(maxLongEdge, t.w, t.h);
    }

    return maxLongEdge;
}

static int MaxWallpaperDecodeLongEdgeForGeneration(const std::vector<int>& scales, bool liveTileUpdateMode)
{
    if (!GenerationHasWallpaperBackedAssets(liveTileUpdateMode))
        return 0;

    int maxLongEdge = MaxWallpaperBackedAssetLongEdge(scales, liveTileUpdateMode);

    // A wallpaper larger than the visible desktop cannot contribute extra detail
    // to the desktop-backed tile image, but it can cost hundreds of MB when GDI+
    // decodes it at native size. Use the monitor/virtual desktop as the automatic
    // decode ceiling, while still honoring unusually large generated assets.
    if (!RenderDisableFitting() && !(g_renderContent && g_renderContent->galleryFrame))
    {
        FitMode wallpaperFit = GetWallpaperFit();
        if ((wallpaperFit == FitMode::Center || wallpaperFit == FitMode::Tile) &&
            IniReadClampedI(L"Settings", L"WallpaperDecodeMaxLongEdge", 0, 0, 32768) <= 0)
        {
            // Center/Tile currently use the source bitmap's own pixel size as part
            // of their visual result. Keep the old full-size decode for those
            // modes unless the user explicitly sets WallpaperDecodeMaxLongEdge.
            return 0;
        }

        RECT primaryRect{};
        if (GetPrimaryMonitorRect(primaryRect))
            AddLongEdgeCandidate(maxLongEdge, primaryRect.right - primaryRect.left, primaryRect.bottom - primaryRect.top);

        if (wallpaperFit == FitMode::Span)
        {
            RECT virtualRect{};
            if (GetVirtualDesktopRect(virtualRect))
                AddLongEdgeCandidate(maxLongEdge, virtualRect.right - virtualRect.left, virtualRect.bottom - virtualRect.top);
        }
    }

    if (maxLongEdge <= 0)
        maxLongEdge = 2048;
    return ClampInt(maxLongEdge, 1, 32768);
}

static void LogWallpaperBitmapLoad(const WallpaperBitmapLoadInfo& info, Bitmap* bitmap)
{
    int bitmapWidth = 0;
    int bitmapHeight = 0;
    if (!BitmapDimensionsToInt(bitmap, bitmapWidth, bitmapHeight))
    {
        LogText(GetUiStringsSnapshot()->failedLoadWallpaper);
        return;
    }

    if (bitmapWidth <= 1 && bitmapHeight <= 1)
    {
        return;
    }

    if (info.usedWic && info.memoryConstrained)
    {
        Log(GetUiStringsSnapshot()->wallpaperImageLoadedWicMemoryConstrained.c_str(),
            static_cast<unsigned long>(info.originalWidth),
            static_cast<unsigned long>(info.originalHeight),
            static_cast<unsigned long>(info.loadedWidth),
            static_cast<unsigned long>(info.loadedHeight),
            static_cast<unsigned long>(info.requestedWidth),
            static_cast<unsigned long>(info.requestedHeight),
            info.maxLongEdge);
        return;
    }

    if (info.usedWic && info.downscaled)
    {
        Log(GetUiStringsSnapshot()->wallpaperImageLoadedWicDownscaled.c_str(),
            static_cast<unsigned long>(info.originalWidth),
            static_cast<unsigned long>(info.originalHeight),
            static_cast<unsigned long>(info.loadedWidth),
            static_cast<unsigned long>(info.loadedHeight),
            info.maxLongEdge);
        return;
    }

    if (info.usedWic)
    {
        Log(GetUiStringsSnapshot()->wallpaperImageLoadedWic.c_str(),
            static_cast<unsigned long>(info.loadedWidth),
            static_cast<unsigned long>(info.loadedHeight),
            info.maxLongEdge);
        return;
    }

    if (info.attemptedWic)
    {
        Log(GetUiStringsSnapshot()->wallpaperImageLoadedGdiWicFallback.c_str(), bitmapWidth, bitmapHeight, info.maxLongEdge);
        return;
    }

    Log(GetUiStringsSnapshot()->wallpaperImageLoaded.c_str(), bitmapWidth, bitmapHeight);
}

static bool RenderWallpaperToGeneratedAssetCache(
    const std::wstring& exeDir,
    const ManifestDisplayInfo& manifestInfo,
    const std::vector<int>& scales,
    bool liveTileUpdateMode,
    const std::wstring& wallpaperPath)
{
    if (!GeneratedAssetPrecacheEnabled() || !IsUsableWallpaperPath(wallpaperPath))
        return false;

    std::wstring stateKey = BuildGenerationStateKey(wallpaperPath);
    if (stateKey.empty())
        return false;
    {
        std::lock_guard<std::mutex> cacheLock(g_assetCacheMutex);
        if (GeneratedAssetCacheComplete(exeDir, manifestInfo, scales, liveTileUpdateMode, stateKey))
            return false;
    }

    ScopedGdiPlus gdi;
    if (!gdi.ok())
        return false;

    std::wstring cacheDir = GeneratedAssetCacheDir(exeDir, stateKey);
    std::wstring stagingCacheDir = cacheDir + L".precache." + NewLiveTileAssetToken();
    ScopedActiveAssetCacheStagingDir activeStagingGuard(stagingCacheDir);
    DeleteDirectoryTree(stagingCacheDir);

    WallpaperBitmapLoadInfo wallpaperLoadInfo{};
    std::unique_ptr<Bitmap> src = LoadWallpaperBitmapForRender(
        wallpaperPath,
        MaxWallpaperDecodeLongEdgeForGeneration(scales, liveTileUpdateMode),
        &wallpaperLoadInfo);
    if (!src || src->GetLastStatus() != Ok)
        return false;

    FitMode renderMode = FitMode::Fill;
    std::unique_ptr<Bitmap> preparedWallpaper;
    Bitmap* renderSource = nullptr;
    if (!PrepareWallpaperRenderSource(src.get(), renderMode, preparedWallpaper, renderSource))
        return false;

    bool ok = true;
    bool savedAny = false;
    std::unique_ptr<Bitmap> icon;

    for (const auto& t : g_tiles)
    {
        bool staticWallpaperAssetEnabled = !liveTileUpdateMode && IniReadI(L"Assets", t.name, 0) != 0;
        if (!staticWallpaperAssetEnabled)
        {
            if (!RenderIconForDisabled())
                continue;

            if (!icon)
                icon.reset(LoadEmbeddedDesktopIcon());
            if (!icon)
            {
                ok = false;
                continue;
            }

            std::wstring outPath = GeneratedAssetCacheFilePath(stagingCacheDir, ManifestGeneratedAssetCacheName(t.name));
            std::unique_ptr<Bitmap> desktopAsset(RenderDesktopIconAsset(icon.get(), t.w, t.h, t.w, t.h));
            bool saved = desktopAsset && SaveGeneratedAssetCacheBitmap(desktopAsset.get(), outPath);
            ok = saved && ok;
            savedAny = saved || savedAny;

            for (int scale : scales)
            {
                int scaledW = ScalePixels(t.w, scale);
                int scaledH = ScalePixels(t.h, scale);
                std::wstring scaledPath = GeneratedAssetCacheFilePath(
                    stagingCacheDir,
                    ScaleAssetPath(ManifestGeneratedAssetCacheName(t.name), scale));
                std::unique_ptr<Bitmap> scaledDesktopAsset(RenderDesktopIconAsset(icon.get(), scaledW, scaledH, t.w, t.h));
                bool scaledSaved = scaledDesktopAsset && SaveGeneratedAssetCacheBitmap(scaledDesktopAsset.get(), scaledPath);
                ok = scaledSaved && ok;
                savedAny = scaledSaved || savedAny;
            }
            continue;
        }

        std::wstring outPath = GeneratedAssetCacheFilePath(stagingCacheDir, ManifestGeneratedAssetCacheName(t.name));
        std::unique_ptr<Bitmap> asset(ResizeBitmapToMode(renderSource, t.w, t.h, renderMode, ContentCanvasBackgroundColor()));
        if (asset && ShouldBakeTileTextIntoAssets(liveTileUpdateMode))
            ok = ApplyTileTextOverlay(asset.get(), t.name, t.w, t.h) && ok;
        bool saved = asset && SaveGeneratedAssetCacheBitmap(asset.get(), outPath);
        ok = saved && ok;
        savedAny = saved || savedAny;

        for (int scale : scales)
        {
            int scaledW = ScalePixels(t.w, scale);
            int scaledH = ScalePixels(t.h, scale);
            std::wstring scaledPath = GeneratedAssetCacheFilePath(
                stagingCacheDir,
                ScaleAssetPath(ManifestGeneratedAssetCacheName(t.name), scale));
            std::unique_ptr<Bitmap> scaled(ResizeBitmapToMode(renderSource, scaledW, scaledH, renderMode, ContentCanvasBackgroundColor()));
            if (scaled && ShouldBakeTileTextIntoAssets(liveTileUpdateMode))
                ok = ApplyTileTextOverlay(scaled.get(), t.name, t.w, t.h) && ok;
            bool scaledSaved = scaled && SaveGeneratedAssetCacheBitmap(scaled.get(), scaledPath);
            ok = scaledSaved && ok;
            savedAny = scaledSaved || savedAny;
        }
    }

    if (liveTileUpdateMode)
    {
        for (const auto& t : g_liveTileAssets)
        {
            std::wstring outPath = GeneratedAssetCacheFilePath(stagingCacheDir, LiveGeneratedAssetCacheName(t.name));
            std::unique_ptr<Bitmap> asset(ResizeBitmapToMode(renderSource, t.w, t.h, renderMode, ContentCanvasBackgroundColor()));
            if (asset && ShouldBakeTileTextIntoAssets(liveTileUpdateMode))
                ok = ApplyTileTextOverlay(asset.get(), t.name, t.w, t.h) && ok;
            bool saved = asset && SaveGeneratedAssetCacheBitmap(asset.get(), outPath);
            ok = saved && ok;
            savedAny = saved || savedAny;
        }
    }

    if (!ok)
    {
        DeleteDirectoryTree(stagingCacheDir);
        return false;
    }

    if (savedAny)
    {
        std::vector<LiveTileUpdateAsset> unusedLiveTileAssets;
        std::vector<GeneratedAssetCacheFile> expectedFiles = BuildGeneratedAssetCacheFileList(
            exeDir,
            manifestInfo,
            scales,
            liveTileUpdateMode,
            L"0000000000000000",
            unusedLiveTileAssets);
        if (!GeneratedAssetCacheFilesPresent(stagingCacheDir, expectedFiles))
        {
            DeleteDirectoryTree(stagingCacheDir);
            return false;
        }

        {
            std::lock_guard<std::mutex> cacheLock(g_assetCacheMutex);
            if (GeneratedAssetCacheComplete(exeDir, manifestInfo, scales, liveTileUpdateMode, stateKey))
            {
                DeleteDirectoryTree(stagingCacheDir);
                return false;
            }

            if (!PublishGeneratedAssetCacheDir(stagingCacheDir, cacheDir, L"MoveFileExW(pre-cache publish)"))
            {
                return false;
            }
        }

        Log(GetUiStringsSnapshot()->generatedAssetPrecacheSaved.c_str(), stateKey.c_str());
        PruneGeneratedAssetCache(exeDir);
    }

    return savedAny;
}

static bool IsSupportedWallpaperImageName(const std::wstring& fileName)
{
    size_t dot = fileName.find_last_of(L'.');
    if (dot == std::wstring::npos)
        return false;

    std::wstring ext = ToLowerCopy(fileName.substr(dot));
    return ext == L".jpg" ||
        ext == L".jpeg" ||
        ext == L".jpe" ||
        ext == L".jfif" ||
        ext == L".png" ||
        ext == L".bmp" ||
        ext == L".dib" ||
        ext == L".gif" ||
        ext == L".tif" ||
        ext == L".tiff";
}

static std::vector<std::wstring> EnumerateSiblingWallpaperCandidates(
    const std::wstring& currentWallpaper,
    int maxFiles)
{
    std::vector<std::wstring> result;
    if (maxFiles <= 0 || !IsUsableWallpaperPath(currentWallpaper))
        return result;

    std::wstring dir = ParentDirectoryOfPath(currentWallpaper);
    if (dir.empty())
        return result;

    struct WallpaperCandidate
    {
        std::wstring name;
        std::wstring path;
    };

    std::vector<WallpaperCandidate> candidates;
    std::wstring pattern = dir + L"\\*";
    WIN32_FIND_DATAW data{};
    HANDLE find = FindFirstFileW(pattern.c_str(), &data);
    if (find == INVALID_HANDLE_VALUE)
        return result;

    do
    {
        if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
            continue;

        std::wstring name = data.cFileName;
        if (!IsSupportedWallpaperImageName(name))
            continue;

        std::wstring path = dir + L"\\" + name;
        if (!IsUsableWallpaperPath(path))
            continue;

        candidates.push_back({ name, path });
    } while (FindNextFileW(find, &data));

    FindClose(find);

    if (candidates.size() <= 1)
        return result;

    std::sort(candidates.begin(), candidates.end(),
        [](const WallpaperCandidate& a, const WallpaperCandidate& b)
        {
            return StrCmpLogicalW(a.name.c_str(), b.name.c_str()) < 0;
        });

    size_t start = 0;
    bool foundCurrent = false;
    for (size_t i = 0; i < candidates.size(); ++i)
    {
        if (IEquals(candidates[i].path, currentWallpaper))
        {
            start = i;
            foundCurrent = true;
            break;
        }
    }

    size_t offsetStart = foundCurrent ? 1 : 0;
    for (size_t offset = offsetStart;
        offset < candidates.size() && result.size() < static_cast<size_t>(maxFiles);
        ++offset)
    {
        size_t index = foundCurrent
            ? ((start + offset) % candidates.size())
            : offset;
        if (!IEquals(candidates[index].path, currentWallpaper))
            result.push_back(candidates[index].path);
    }

    return result;
}

static void RunGeneratedAssetPrecache(const std::wstring& currentWallpaper)
{
    if (CompositionRequested())
        return;
    ReloadRuntimeSettingsFromIni();
    if (!GeneratedAssetPrecacheEnabled() || g_shutdownState.IsRequested())
        return;

    int maxFiles = GeneratedAssetPrecacheMaxFiles();
    if (maxFiles <= 0)
        return;

    std::vector<std::wstring> candidates = EnumerateSiblingWallpaperCandidates(currentWallpaper, maxFiles);
    if (candidates.empty())
        return;

    std::wstring exeDir = GetExeDir();
    ManifestDisplayInfo manifestInfo = CurrentManifestDisplayInfo();
    bool liveTileUpdateMode = UseExperimentalLiveTileUpdate();
    std::vector<int> scales = GetConfiguredScales();

    for (const auto& candidate : candidates)
    {
        if (CompositionRequested() || g_shutdownState.IsRequested() || GenerationWorkPending())
            return;

        RenderWallpaperToGeneratedAssetCache(exeDir, manifestInfo, scales, liveTileUpdateMode, candidate);
    }

    TrimIdleWorkingSetIfConfigured();
}

static void GeneratedAssetPrecacheThread()
{
    for (;;)
    {
        std::wstring wallpaper;
        {
            std::unique_lock<std::mutex> lk(g_generatedAssetPrecacheMutex);
            g_generatedAssetPrecacheCv.wait(lk, []
            {
                return g_generatedAssetPrecacheStop || g_generatedAssetPrecacheQueued;
            });

            if (g_generatedAssetPrecacheStop)
                break;

            wallpaper = std::move(g_generatedAssetPrecacheWallpaper);
            g_generatedAssetPrecacheQueued = false;
        }

        try
        {
            RunGeneratedAssetPrecache(wallpaper);
        }
        catch (const std::exception& ex)
        {
            // Pre-caching is opportunistic; foreground generation remains authoritative.
            Log(GetUiStringsSnapshot()->generatedAssetPrecacheFailed.c_str(), ExceptionTextToWide(ex).c_str());
        }
        catch (...)
        {
            // Pre-caching is opportunistic; foreground generation remains authoritative.
            Log(GetUiStringsSnapshot()->generatedAssetPrecacheFailed.c_str(), UnknownExceptionText().c_str());
        }
    }
}

static void QueueGeneratedAssetPrecache(const std::wstring& wallpaper)
{
    if (!GeneratedAssetPrecacheEnabled() || wallpaper.empty() || g_shutdownState.IsRequested())
        return;

    {
        std::lock_guard<std::mutex> lk(g_generatedAssetPrecacheMutex);
        if (g_generatedAssetPrecacheStop)
            return;

        if (!g_generatedAssetPrecacheWorkerStarted)
        {
            try
            {
                g_generatedAssetPrecacheThread = std::thread(GeneratedAssetPrecacheThread);
                g_generatedAssetPrecacheWorkerStarted = true;
            }
            catch (...)
            {
                g_generatedAssetPrecacheWorkerStarted = false;
                g_generatedAssetPrecacheQueued = false;
                g_generatedAssetPrecacheWallpaper.clear();
                return;
            }
        }

        g_generatedAssetPrecacheWallpaper = wallpaper;
        g_generatedAssetPrecacheQueued = true;
    }

    g_generatedAssetPrecacheCv.notify_one();
}

static void JoinGeneratedAssetPrecache()
{
    std::thread worker;
    {
        std::lock_guard<std::mutex> lk(g_generatedAssetPrecacheMutex);
        g_generatedAssetPrecacheStop = true;
        worker = std::move(g_generatedAssetPrecacheThread);
    }
    g_generatedAssetPrecacheCv.notify_one();

    if (worker.joinable())
        worker.join();
}

static bool OfferDowngradeReinstallIfHigherVersionInstalled(const std::wstring& manifestPath, std::wstring& failureMessage)
{
#ifdef DESKTOPSTUB_INERT_HARDWARE
    (void)manifestPath;
    (void)failureMessage;
    return false;
#else
    std::wstring psOut;
    {
        std::lock_guard<std::mutex> lk(g_psMutex);
        psOut = g_psOut;
    }
    if (!ContainsPowerShellErrorCode(psOut, L"0x80073D06", L"80073D06"))
        return false;
    const HWND hostHwnd = g_shutdownWindow.load();
    if (!g_running.load() || g_shutdownState.IsRequested() || !hostHwnd || !IsWindow(hostHwnd))
        return false;

    const DWORD dialogThreadId = GetCurrentThreadId();
    std::atomic<bool> promptDone{false};
    std::thread shutdownWatcher;
    struct WatcherJoinGuard
    {
        std::atomic<bool>& done;
        std::thread& thread;
        ~WatcherJoinGuard()
        {
            done = true;
            if (thread.joinable())
                thread.join();
        }
    } watcherGuard{promptDone, shutdownWatcher};
    const auto ui = GetUiStringsSnapshot();
    const std::wstring productName = (ui && !ui->notificationTitle.empty()) ? ui->notificationTitle : ProductRuntimeBaseName();
    auto expandProductToken = [&](std::wstring text) -> std::wstring
    {
        const std::wstring token = L"{Product}";
        for (size_t pos = text.find(token); pos != std::wstring::npos; pos = text.find(token, pos + productName.size()))
            text.replace(pos, token.size(), productName);
        for (size_t pos = text.find(L"\\r\\n"); pos != std::wstring::npos; pos = text.find(L"\\r\\n", pos + 2))
            text.replace(pos, 4, L"\r\n");
        for (size_t pos = text.find(L"\\n"); pos != std::wstring::npos; pos = text.find(L"\\n", pos + 2))
            text.replace(pos, 2, L"\r\n");
        return text;
    };
    const std::wstring defaultDowngradeMessage =
        L"AppX registration failed with error 0x80073D06 because a higher version of this {Product} package is already installed.\r\n\r\n"
        L"This happens when downgrading {Product} or switching to an older build.\r\n\r\n"
        L"Do you want to uninstall the currently installed higher-version package for this user and re-register this version now?";
    const std::wstring downgradeMessage = expandProductToken(
        (ui && !ui->appxDowngradePromptMessage.empty()) ? ui->appxDowngradePromptMessage : defaultDowngradeMessage);
    const std::wstring downgradeTitle = expandProductToken(
        (ui && !ui->appxDowngradePromptTitle.empty()) ? ui->appxDowngradePromptTitle : L"{Product} Registration (0x80073D06)");

    try
    {
        shutdownWatcher = std::thread([dialogThreadId, &promptDone, expectedTitle = downgradeTitle]()
        {
            while (!promptDone.load())
            {
                if (!g_running.load() || g_shutdownState.IsRequested())
                {
                    EnumThreadWindows(dialogThreadId, [](HWND wnd, LPARAM lp) -> BOOL
                    {
                        if (!IsWindowVisible(wnd))
                            return TRUE;
                        wchar_t cls[32] = {};
                        if (GetClassNameW(wnd, cls, 32) <= 0 || wcscmp(cls, L"#32770") != 0)
                            return TRUE;
                        const auto* targetTitle = reinterpret_cast<const std::wstring*>(lp);
                        wchar_t titleBuf[256] = {};
                        const int titleLen = GetWindowTextW(wnd, titleBuf, 256);
                        if (targetTitle && titleLen > 0 && *targetTitle == titleBuf)
                            PostMessageW(wnd, WM_COMMAND, MAKEWPARAM(IDNO, BN_CLICKED), 0);
                        return TRUE;
                    }, reinterpret_cast<LPARAM>(&expectedTitle));
                }
                Sleep(50);
            }
        });
    }
    catch (...) {}
    int choice = MessageBoxW(
        nullptr,
        downgradeMessage.c_str(),
        downgradeTitle.c_str(),
        MB_YESNO | MB_ICONWARNING | MB_TOPMOST | MB_SETFOREGROUND);
    if (choice != IDYES || !g_running.load() || g_shutdownState.IsRequested())
        return false;

    std::wstring quotedManifest = aip::PowerShellSingleQuotedString(manifestPath);
    std::wstring reinstallPs =
        L"$m = [xml](Get-Content -LiteralPath " + quotedManifest + L" -Raw -ErrorAction Stop); "
        L"$pkgName = $m.Package.Identity.Name; "
        L"if ($pkgName) { Get-AppxPackage -Name $pkgName -ErrorAction SilentlyContinue | Remove-AppxPackage -ErrorAction Stop }; " +
        aip::BuildAppxRegistrationScript({manifestPath, true}, aip::PowerShellSingleQuotedString);
    if (PS_Run(reinstallPs))
    {
        failureMessage.clear();
        return true;
    }
    {
        std::lock_guard<std::mutex> lk(g_psMutex);
        failureMessage = g_psMsg.empty() ? GetUiStringsSnapshot()->powerShellRegistrationFailed : g_psMsg;
    }
    return false;
#endif
}

static bool RegisterAppxManifest(const std::wstring& manifestPath, std::wstring& failureMessage)
{
    failureMessage.clear();

    auto setPowerShellFailureMessage = [&]()
    {
        std::lock_guard<std::mutex> lk(g_psMutex);
        failureMessage = g_psMsg.empty() ? GetUiStringsSnapshot()->powerShellRegistrationFailed : g_psMsg;
    };

    std::wstring unresolvedReason;
    if (RegistrationBlockedByUnresolved(unresolvedReason))
    {
        Log(GetUiStringsSnapshot()->registrationBlockedUnresolved.c_str(), unresolvedReason.c_str());
        failureMessage = unresolvedReason;
        return false;
    }

    if (!UsePowerShell())
    {
        AppxRegistrationResult comResult = Appx_Register_COM(manifestPath);
        if (comResult == AppxRegistrationResult::Success)
            return true;

        if (comResult == AppxRegistrationResult::TimeoutUncertain)
        {
            LogText(GetUiStringsSnapshot()->comRegistrationFallbackSkippedAfterTimeout);
            if (!RegistrationUnresolvedRecorded())
                MarkRegistrationUnresolved(GetUiStringsSnapshot()->comRegistrationFallbackSkippedAfterTimeout, nullptr, 0);
            failureMessage = GetUiStringsSnapshot()->comRegistrationFallbackSkippedAfterTimeout;
            return false;
        }

        LogText(GetUiStringsSnapshot()->comRegistrationFailed);
        std::wstring ps = aip::BuildAppxRegistrationScript({manifestPath, true}, aip::PowerShellSingleQuotedString);
        bool ok = PS_Run(ps);
        if (!ok)
        {
            setPowerShellFailureMessage();
            ok = OfferDowngradeReinstallIfHigherVersionInstalled(manifestPath, failureMessage);
        }
        return ok;
    }

    std::wstring ps = aip::BuildAppxRegistrationScript({manifestPath, true}, aip::PowerShellSingleQuotedString);
    bool ok = PS_Run(ps);
    if (!ok)
    {
        setPowerShellFailureMessage();
        ok = OfferDowngradeReinstallIfHigherVersionInstalled(manifestPath, failureMessage);
    }
    return ok;
}


static std::wstring CleanGenerationReasonForSentence(const wchar_t* reason)
{
    std::wstring text = TrimCopy(reason ? reason : L"");
    if (text.empty())
        text = GetUiStringsSnapshot()->unspecifiedReason;

    if (text.rfind(L"[i]", 0) == 0 || text.rfind(L"[!]", 0) == 0)
        text = TrimCopy(text.substr(3));

    while (!text.empty())
    {
        wchar_t ch = text.back();
        if (ch == L'.' || ch == L'!' || ch == L'?' || ch == L':' || iswspace(ch) != 0)
            text.pop_back();
        else
            break;
    }

    return text.empty() ? GetUiStringsSnapshot()->unspecifiedReason : text;
}

static bool IsPrimaryRetirementGenerationFrame(const aip::content::Snapshot& frame)
{
    return frame.active && frame.secondaryTileId.empty() && !frame.galleryFrame && !frame.nativeQueue &&
        frame.backgroundId == aip::content::BackgroundId::Transparent && frame.textMode == aip::content::TextMode::Off &&
        frame.text.primary.empty() && frame.text.secondary.empty() && frame.text.badge.empty() &&
        frame.rssHeadlines.empty() && frame.detailRows.empty() && !frame.smtcSource && !frame.prayerSource &&
        !frame.discordPresenceSource && frame.discordPresenceRows.empty();
}
static const aip::content::TileInstance* FindCurrentGenerationTileInstance(const aip::content::TileInstanceConfiguration& instances,
    const aip::content::Snapshot& frame)
{
    const auto found = std::find_if(instances.tiles.begin(), instances.tiles.end(), [&](const auto& tile) {
        return frame.secondaryTileId.empty() ? tile.primary : !tile.primary && aip::content::TileInstanceNativeId(tile) == frame.secondaryTileId;
    });
    return found == instances.tiles.end() ? nullptr : &*found;
}
static bool CurrentGenerationTargetAllows(const aip::content::Snapshot& frame,
    const aip::content::TileInstanceConfiguration* instances, const aip::content::Configuration& composition,
    const aip::content::SecondaryTileConfiguration& secondary, bool renderOnly = false)
{
    if(!frame.mainHostSetupPolicyKey.empty()&&(!instances||frame.galleryFrame))return false;
    if (frame.galleryFrame) return true; // Receipt/epoch checks remain at the gallery boundary.
    if (instances) {
        if (!instances->configured) return false;
        const auto* tile = FindCurrentGenerationTileInstance(*instances, frame);
        if(!frame.mainHostSetupPolicyKey.empty()){
            if(!g_desktopHostSetupPending.load()||!frame.active||!tile||!tile->primary||tile->type!=aip::content::TileInstanceType::Wallpaper||
                !frame.secondaryTileId.empty()||frame.nativeQueue||!frame.policy.included||
                frame.mainHostSetupPolicyKey!=aip::content::TileDeliveryPolicyKey(tile->policy))return false;
            auto expected=tile->policy;expected.values[L"settings.primaryregistration"]=L"Main";
            if(aip::content::TileDeliveryPolicyKey(frame.policy)!=aip::content::TileDeliveryPolicyKey(expected))return false;
        }else if (tile && frame.policy.included && aip::content::TileDeliveryPolicyKey(frame.policy) !=
            aip::content::TileDeliveryPolicyKey(tile->policy)) return false;
        if (tile && TileSnapshotUsesRegistration(frame)) return (tile->primary&&!TileSnapshotUsesSeparateRegistration(frame)) || renderOnly || TileRegistrationReadyForId(tile->id);
        if (frame.secondaryTileId.empty()) return tile || IsPrimaryRetirementGenerationFrame(frame);
        if (!tile) return false;
        if (renderOnly) return true;
#ifdef DESKTOPSTUB_TEST_SECONDARY_EXISTS
        return DESKTOPSTUB_TEST_SECONDARY_EXISTS(frame.secondaryTileId);
#else
        return SecondaryTileExists(frame.secondaryTileId); // Cached inventory only; no metadata COM.
#endif
    }
    if (frame.secondaryTileId.empty()) return true;
    if (!secondary.enabled) return false;
    return std::any_of(secondary.tiles.begin(), secondary.tiles.end(), [&](const auto& tile) {
        return tile.enabled && L"AipSource_" + tile.id == frame.secondaryTileId && tile.content >= 1 &&
            static_cast<std::size_t>(tile.content) <= composition.entries.size() &&
            composition.entries[static_cast<std::size_t>(tile.content - 1)].enabled;
    });
}
#ifdef DESKTOPSTUB_INERT_HARDWARE
// The real Generate admission path can be exercised without progressing into
// image writes, registration, notification transport, or other integrations.
static bool (*g_testGenerateAfterAdmission)(const aip::content::Snapshot&) = nullptr;
static void (*g_testGenerationBeforeQueueLock)() = nullptr;
#endif
static void ApplyDateTimeRegistrationVisuals(const aip::content::Snapshot& frame,aip::tile_registration::Target& target)
{
    if(frame.textMode==aip::content::TextMode::Off)return;
    if(frame.clockSource&&!frame.dateTime.location.empty()){
        // Static tiles have no binding displayName. Let Windows render the
        // same location footer through the manifest, rather than dropping it
        // or burning a second label into the clock image. Keep the existing
        // manifest display-name bound and never split a UTF-16 surrogate pair.
        auto label=frame.dateTime.location.substr(0,128);
        if(!label.empty()&&label.back()>=0xd800&&label.back()<=0xdbff)label.pop_back();
        target.displayName=std::move(label);
    }
    const bool nativeCalendar=aip::content::DateTimeNativeBranding(frame)&&frame.calendarSource;
    target.hideMediumName=nativeCalendar;
    target.hideLargeName=nativeCalendar&&!frame.calendarEvents.empty();
}
bool Generate(const wchar_t* wp, const wchar_t* reason = nullptr, bool renderOnly = false,
    const aip::content::Snapshot* suppliedContent = nullptr)
{
    GalleryGenerationGuard galleryGuard(suppliedContent, renderOnly);
    auto generationStart = steady_clock::now();
    std::unique_lock<std::mutex> opLock(g_generationMutex, std::defer_lock);
    if (!opLock.try_lock())
    {
        LogText(GetUiStringsSnapshot()->generationRequestBusy);
        if (g_notifyOnBusy)
            NotifyTrayBalloon(GetUiStringsSnapshot()->notificationTitle, GetUiStringsSnapshot()->notificationGenerationBusy, NIIF_WARNING);
        return false;
    }

    std::wstring refreshFailure;
    if (!RefreshGenerationConfiguration(&refreshFailure))
    {
        Log(L"[!] Tile update skipped: %s", refreshFailure.empty() ? L"the current configuration could not be read." : refreshFailure.c_str());
        return false;
    }
    if (!renderOnly) ReloadRuntimeSettingsFromIni();

    std::wstring configurationError;
    const bool instanceMode = TileInstanceModeRequested();
    if (!instanceMode && !ValidateDesktopStubDisplayProfile(false, configurationError))
    {
        Log(L"[!] Tile update skipped: %s", configurationError.c_str());
        return false;
    }
    const bool composedContent = CompositionRequested();
    ContentRenderScope contentScope(suppliedContent);
    aip::content::TileInstanceConfiguration currentInstances;
    aip::content::Configuration currentContentConfiguration;
    aip::content::SecondaryTileConfiguration currentSecondaryConfiguration;
    if (composedContent)
    {
        // A live INI edit can arrive before the poller clears its old frame.
        // Validate one current document before accepting that published frame.
        bool current = false;
        if (instanceMode) {
            current = ReadCurrentTileInstances(currentInstances, configurationError);
            currentContentConfiguration.enabled = true;
            if (current) {
                const auto* tile = FindCurrentGenerationTileInstance(currentInstances, contentScope.snapshot);
                if (tile && tile->error.empty()) currentContentConfiguration = tile->configuration;
            }
        } else current = ReadContentConfiguration(currentContentConfiguration, configurationError, &currentSecondaryConfiguration) && currentContentConfiguration.enabled;
        if (!current)
        {
            Log(L"[!] Tile update skipped: %s", configurationError.empty()
                ? L"the content configuration changed before this frame was ready." : configurationError.c_str());
            return false;
        }
    }
    if (suppliedContent && suppliedContent->galleryFrame && !ContentGalleryFrameCurrent(*suppliedContent))
    {
        Log(L"[!] Tile update skipped (%s, tag=%s): gallery frame became stale before rendering.",
            suppliedContent->secondaryTileId.c_str(), suppliedContent->nativeQueueTag.c_str());
        return false;
    }
    if(suppliedContent&&suppliedContent->calendarSource&&suppliedContent->nativeQueue&&!CalendarQueueFrameCurrent(*suppliedContent))return false;
    if(suppliedContent&&suppliedContent->mailSource&&suppliedContent->nativeQueue&&!MailQueueFrameCurrent(*suppliedContent))return false;
    if (suppliedContent && suppliedContent->nativeQueue && !suppliedContent->galleryFrame && !suppliedContent->calendarSource && !suppliedContent->mailSource &&
        (!ContentNativeQueueAvailable(currentContentConfiguration) ||
            suppliedContent->nativeQueueLayout != ContentNativeQueueLayout(currentContentConfiguration))) return false;
    if ((instanceMode || suppliedContent) && !CurrentGenerationTargetAllows(contentScope.snapshot,
        instanceMode ? &currentInstances : nullptr, currentContentConfiguration, currentSecondaryConfiguration, renderOnly)) return false;
    if (composedContent && !contentScope.snapshot.active)
    {
        Log(L"[!] Tile update skipped: no current content frame is available. Check the tile contents configuration.");
        return false;
    }
    if (contentScope.snapshot.active)
        wp = contentScope.snapshot.backgroundPath.c_str();

    if (!wp || !*wp)
    {
        LogText(GetUiStringsSnapshot()->emptyWallpaper);
        if (g_notifyOnFailure)
            NotifyTrayBalloon(GetUiStringsSnapshot()->notificationTitle, GetUiStringsSnapshot()->wallpaperNotFound, NIIF_WARNING);
        return false;
    }

    QuietTileCycleLogScope quietTileLogs(suppliedContent != nullptr && !g_verboseTileLogs.load());
    std::wstring why = CleanGenerationReasonForSentence(reason);
    if (!IsQuietTileCycleLogging())
    {
        Log(GetUiStringsSnapshot()->startingWallpaperGeneration.c_str(), why.c_str());
        Log(L"[i] Tile target: %ls", contentScope.snapshot.secondaryTileId.empty() ? L"primary" : contentScope.snapshot.secondaryTileId.c_str());
        Log(GetUiStringsSnapshot()->wallpaperSource.c_str(), wp);
    }

    if (g_notifyOnStart)
        NotifyTrayBalloon(GetUiStringsSnapshot()->notificationTitle, GetUiStringsSnapshot()->notificationGenerationStarted, NIIF_INFO);

    std::wstring exeDir = GetExeDir();
    ManifestDisplayInfo manifestInfo = CurrentManifestDisplayInfo();
    const bool separateRegistration = TileSnapshotUsesSeparateRegistration(contentScope.snapshot);
    aip::tile_registration::Target registrationTarget;
    if (separateRegistration) {
        if (ConfiguredManifestCompatibilityTarget() != ManifestCompatibilityTarget::Windows10) {
            Log(L"[!] Separate Registration tiles require the Windows 10 manifest target."); return false;
        }
        std::wstring registrationError;
        if (!renderOnly && (!BuildTileRegistrationTarget(contentScope.snapshot.policy.owner, contentScope.snapshot.name,
                contentScope.snapshot.registrationAppearance, registrationTarget, registrationError) ||
            !PrepareTileRegistrationPackage(registrationTarget, false, registrationError))) {
            Log(L"[!] Registration tile: %ls", registrationError.c_str()); return false;
        }
        // Static packages own their generated paths. They must never overwrite
        // the main package's assets or another tile's images.
        if (!renderOnly) exeDir = registrationTarget.root;
        ApplyDateTimeRegistrationVisuals(contentScope.snapshot,registrationTarget);
        manifestInfo.propertiesLogo = L"Assets\\StoreLogo.png";
        manifestInfo.square150x150Logo = L"Assets\\MediumTile.png";
        manifestInfo.square44x44Logo = L"Assets\\Square44x44Logo.png";
        manifestInfo.square30x30Logo = L"Assets\\Square30x30Logo.png";
        manifestInfo.square71x71Logo = L"Assets\\SmallTile.png";
        manifestInfo.wide310x150Logo = L"Assets\\WideTile.png";
        manifestInfo.square310x310Logo = L"Assets\\LargeTile.png";
        manifestInfo.splashScreenImage = L"Assets\\SplashScreen.png";
    }
    bool liveTileUpdateMode = UseExperimentalLiveTileUpdate();
    bool liveTileModeReregistrationPending = !separateRegistration && LiveTileModeReregistrationPending();
    // A recovered explicit setup is a retry prompt, not permission for the
    // ordinary poller to consume an older pending-registration marker.
    if(!renderOnly&&liveTileModeReregistrationPending&&g_desktopHostSetupRecovered&&!g_desktopHostSetupPending.load())return false;
    bool useLiveTileUpdateForThisRun = liveTileUpdateMode && !liveTileModeReregistrationPending;
    // A frozen native batch cannot consume its reset-bearing first slot as a
    // registration-only frame, then send later slots into an uncleared queue.
    if (suppliedContent && suppliedContent->nativeQueue && !useLiveTileUpdateForThisRun) return false;
    if (!renderOnly && !separateRegistration && suppliedContent && !suppliedContent->secondaryTileId.empty() &&
        (!useLiveTileUpdateForThisRun || !ContentDirectLiveDeliveryAvailable())) return false;
    if (!useLiveTileUpdateForThisRun) {
        contentScope.snapshot.nativeQueue = false;
        // Gallery tags/reset flags are also immutable durable receipt fields.
        // A static gallery writes no notification queue, but still needs that
        // receipt unchanged for its final stale-frame check and acknowledgement.
        if (!contentScope.snapshot.galleryFrame) {
            contentScope.snapshot.nativeQueueTag.clear();
            contentScope.snapshot.nativeQueueReset = false;
        }
    }
#ifdef DESKTOPSTUB_INERT_HARDWARE
    if (g_testGenerateAfterAdmission) return g_testGenerateAfterAdmission(contentScope.snapshot);
#endif
    bool assetsOk = true;
    bool restoredFromGeneratedAssetCache = false;
    std::vector<LiveTileUpdateAsset> liveTileUpdateAssets;
    std::vector<GeneratedAssetCacheFile> generatedAssetCacheFiles;
    std::vector<int> scales = GetConfiguredScales();
    {
        std::wstring scaleList;
        for (size_t i = 0; i < scales.size(); ++i)
        {
            if (i > 0) scaleList += L", ";
            scaleList += IntToWString(scales[i]) + L"%";
        }
        if (!IsQuietTileCycleLogging())
            Log(GetUiStringsSnapshot()->activeScales.c_str(), scaleList.c_str());
    }
    std::vector<std::wstring> loggedAssetDirs;
    auto logAssetDirIfNeeded = [&](const std::wstring& assetDir)
    {
        bool directoryAlreadyLogged = false;
        for (const auto& loggedDir : loggedAssetDirs)
        {
            if (IEquals(loggedDir, assetDir))
            {
                directoryAlreadyLogged = true;
                break;
            }
        }
        if (!directoryAlreadyLogged)
        {
            loggedAssetDirs.push_back(assetDir);
            Log(GetUiStringsSnapshot()->assetsDirectoryReady.c_str(), assetDir.c_str());
        }
    };

    std::wstring generationStateKey = BuildGenerationStateKey(wp);
    const auto renderAssets = [&]() -> bool
    {
        ScopedGdiPlus gdi;
        if (!gdi.ok())
            return false;

        WallpaperBitmapLoadInfo wallpaperLoadInfo{};
        std::unique_ptr<Bitmap> src = LoadWallpaperBitmapForRender(
            wp,
            MaxWallpaperDecodeLongEdgeForGeneration(scales, liveTileUpdateMode),
            &wallpaperLoadInfo);
        if (!src || src->GetLastStatus() != Ok)
        {
            LogText(GetUiStringsSnapshot()->failedLoadWallpaper);
            if (g_notifyOnFailure)
                NotifyTrayBalloon(GetUiStringsSnapshot()->notificationTitle, GetUiStringsSnapshot()->failedLoadWallpaper, NIIF_ERROR);
            return false;
        }
        LogWallpaperBitmapLoad(wallpaperLoadInfo, src.get());

        FitMode renderMode = FitMode::Fill;
        std::unique_ptr<Bitmap> preparedWallpaper;
        Bitmap* renderSource = nullptr;
        PrepareWallpaperRenderSource(src.get(), renderMode, preparedWallpaper, renderSource);
        const auto renderUi = GetUiStringsSnapshot();
        Log(renderUi->renderModeSummary.c_str(), FitModeToString(renderMode, *renderUi));

        if (!SecondaryLiveAssetsOnly(liveTileUpdateMode)) for (auto& t : g_tiles)
        {
        std::wstring manifestAssetPath = ManifestAssetPathForTile(manifestInfo, t);
        std::wstring outPath = ResolveManifestAssetPath(exeDir, manifestAssetPath);
        DWORD assetDirError = ERROR_SUCCESS;
        if (!EnsureParentDirectoryForFile(outPath, &assetDirError))
        {
            assetsOk = false;
            LogWin32Failure(GetUiStringsSnapshot()->createAssetsDirectoryOperation.c_str(), assetDirError);
            Log(GetUiStringsSnapshot()->failedSaveAsset.c_str(), outPath.c_str());
            continue;
        }
        logAssetDirIfNeeded(ParentDirectoryOfPath(outPath));

        bool staticWallpaperAssetEnabled = IsStaticWallpaperAssetEnabledForTile(t.name, liveTileUpdateMode);
        if (separateRegistration && contentScope.snapshot.textMode == aip::content::TextMode::Off &&
            !contentScope.snapshot.artworkTopic.empty() && contentScope.snapshot.backgroundId == aip::content::BackgroundId::Transparent)
            staticWallpaperAssetEnabled = false;
        if (!staticWallpaperAssetEnabled)
        {
            if (!RenderIconForDisabled() && !separateRegistration)
            {
                Log((liveTileUpdateMode ? GetUiStringsSnapshot()->skippingStaticAssetLiveTileMode : GetUiStringsSnapshot()->skippingAssetDisabled).c_str(), t.name);
                if ((RenderDeleteDisabled() || liveTileUpdateMode) && !DeleteDisabledAssetFiles(outPath))
                    assetsOk = false;
                continue;
            }

            // Render the Desktop icon into full-size transparent asset
            // canvases using Windows 8-style tile logo sizing and placement.
            {
                std::unique_ptr<Bitmap> desktopAsset(RenderDisabledTileAsset(t.w, t.h, t.w, t.h));
                bool ok = desktopAsset && SavePNG(desktopAsset.get(), outPath.c_str());
                if (ok)
                {
                    Log(GetUiStringsSnapshot()->generatedDesktopIconAsset.c_str(), outPath.c_str());
                    AddGeneratedAssetCacheFile(generatedAssetCacheFiles, ManifestGeneratedAssetCacheName(t.name), outPath, t.w, t.h);
                }
                else
                {
                    Log(GetUiStringsSnapshot()->failedSaveAsset.c_str(), outPath.c_str());
                }

                for (int scale : scales)
                {
                    int scaledW = ScalePixels(t.w, scale);
                    int scaledH = ScalePixels(t.h, scale);
                    std::wstring scaledPath = ScaleAssetPath(outPath, scale);
                    std::unique_ptr<Bitmap> scaledDesktopAsset(RenderDisabledTileAsset(scaledW, scaledH, t.w, t.h));
                    bool scaledOk = scaledDesktopAsset && SavePNG(scaledDesktopAsset.get(), scaledPath.c_str());
                    if (scaledOk)
                    {
                        Log(GetUiStringsSnapshot()->savedScaledAsset.c_str(), scaledPath.c_str(), scale);
                        AddGeneratedAssetCacheFile(
                            generatedAssetCacheFiles,
                            ScaleAssetPath(ManifestGeneratedAssetCacheName(t.name), scale),
                            scaledPath,
                            scaledW,
                            scaledH);
                    }
                    else
                    {
                        Log(GetUiStringsSnapshot()->failedSaveScaledAsset.c_str(), scaledPath.c_str(), scale);
                    }
                    ok = ok && scaledOk;
                }

                if (!ok) assetsOk = false;
            }
            continue;
        }

        std::unique_ptr<Bitmap> o(ResizeBitmapToMode(renderSource, t.w, t.h, renderMode, ContentCanvasBackgroundColor()));
        bool saved = false;
        if (o)
        {
            if (ShouldBakeTileTextIntoAssets(liveTileUpdateMode) && !ApplyTileTextOverlay(o.get(), t.name, t.w, t.h))
                assetsOk = false;
            saved = SavePNG(o.get(), outPath.c_str());
            if (saved)
            {
                Log(GetUiStringsSnapshot()->savedAsset.c_str(), outPath.c_str());
                AddGeneratedAssetCacheFile(generatedAssetCacheFiles, ManifestGeneratedAssetCacheName(t.name), outPath, t.w, t.h);
            }
            else
            {
                Log(GetUiStringsSnapshot()->failedSaveAsset.c_str(), outPath.c_str());
            }
        }

        for (int scale : scales)
        {
            int scaledW = ScalePixels(t.w, scale);
            int scaledH = ScalePixels(t.h, scale);
            std::unique_ptr<Bitmap> scaled(ResizeBitmapToMode(renderSource, scaledW, scaledH, renderMode, ContentCanvasBackgroundColor()));
            std::wstring scaledPath = ScaleAssetPath(outPath, scale);
            if (scaled)
            {
                if (ShouldBakeTileTextIntoAssets(liveTileUpdateMode) && !ApplyTileTextOverlay(scaled.get(), t.name, t.w, t.h))
                    assetsOk = false;
                bool scaledSaved = SavePNG(scaled.get(), scaledPath.c_str());
                if (scaledSaved)
                {
                    Log(GetUiStringsSnapshot()->savedScaledAsset.c_str(), scaledPath.c_str(), scale);
                    AddGeneratedAssetCacheFile(
                        generatedAssetCacheFiles,
                        ScaleAssetPath(ManifestGeneratedAssetCacheName(t.name), scale),
                        scaledPath,
                        scaledW,
                        scaledH);
                }
                else
                {
                    Log(GetUiStringsSnapshot()->failedSaveScaledAsset.c_str(), scaledPath.c_str(), scale);
                }
                saved = scaledSaved && saved;
            }
            else
            {
                Log(GetUiStringsSnapshot()->failedSaveScaledAsset.c_str(), scaledPath.c_str(), scale);
                saved = false;
            }
        }

        if (!saved)
            assetsOk = false;
    }

        if (liveTileUpdateMode)
        {
            std::wstring liveTileToken = NewLiveTileAssetToken();
            for (const auto& t : g_liveTileAssets)
            {
                std::wstring updateAssetPath = VersionedLiveTileAssetPath(t, liveTileToken);
                std::wstring outPath = ResolveManifestAssetPath(exeDir, updateAssetPath);
                DWORD assetDirError = ERROR_SUCCESS;
                if (!EnsureParentDirectoryForFile(outPath, &assetDirError))
                {
                    assetsOk = false;
                    LogWin32Failure(GetUiStringsSnapshot()->createAssetsDirectoryOperation.c_str(), assetDirError);
                    Log(GetUiStringsSnapshot()->failedSaveAsset.c_str(), outPath.c_str());
                    continue;
                }
                logAssetDirIfNeeded(ParentDirectoryOfPath(outPath));

                std::unique_ptr<Bitmap> o(ResizeBitmapToMode(renderSource, t.w, t.h, renderMode, ContentCanvasBackgroundColor()));
                bool saved = false;
                if (o)
                {
                    if (ShouldBakeTileTextIntoAssets(liveTileUpdateMode) && !ApplyTileTextOverlay(o.get(), t.name, t.w, t.h))
                        assetsOk = false;
                    saved = SavePNG(o.get(), outPath.c_str());
                    if (saved)
                        Log(GetUiStringsSnapshot()->savedAsset.c_str(), outPath.c_str());
                    else
                        Log(GetUiStringsSnapshot()->failedSaveAsset.c_str(), outPath.c_str());
                }
                else
                {
                    Log(GetUiStringsSnapshot()->failedSaveAsset.c_str(), outPath.c_str());
                }

                if (!saved)
                    assetsOk = false;
                else
                {
                    liveTileUpdateAssets.push_back({ t.name, t.file, t.binding, updateAssetPath, t.w, t.h });
                    AddGeneratedAssetCacheFile(generatedAssetCacheFiles, LiveGeneratedAssetCacheName(t.name), outPath, t.w, t.h);
                }
            }
        }
        return true;
    };
    if (!PrepareGeneratedImageAssets(
        [&] { return TryReusePublishedSecondaryLiveTileAssets(exeDir, manifestInfo, scales, liveTileUpdateMode, generationStateKey, liveTileUpdateAssets); },
        [&] { return TryRestoreGeneratedAssetCache(exeDir, manifestInfo, scales, liveTileUpdateMode, generationStateKey, liveTileUpdateAssets); },
        renderAssets, restoredFromGeneratedAssetCache)) return false;

    auto assetsDone = steady_clock::now();
    if (!IsQuietTileCycleLogging())
        Log(GetUiStringsSnapshot()->timingLog.c_str(), GetUiStringsSnapshot()->timingAssetGeneration.c_str(), ElapsedMs(generationStart, assetsDone));

    if (!assetsOk)
    {
        auto generationDone = steady_clock::now();
        LogText(useLiveTileUpdateForThisRun
            ? GetUiStringsSnapshot()->skippingLiveTileUpdateDueToAssetFailure
            : GetUiStringsSnapshot()->skippingRegistrationDueToAssetFailure);
        Log(GetUiStringsSnapshot()->timingLog.c_str(),
            useLiveTileUpdateForThisRun ? GetUiStringsSnapshot()->timingLiveTileUpdate.c_str() : GetUiStringsSnapshot()->timingAppRegistration.c_str(),
            0);
        Log(GetUiStringsSnapshot()->timingLog.c_str(), GetUiStringsSnapshot()->timingGenerationTotal.c_str(), ElapsedMs(generationStart, generationDone));
        LogText(GetUiStringsSnapshot()->assetGenerationFailed);
        if (g_notifyOnFailure)
            NotifyTrayBalloon(GetUiStringsSnapshot()->notificationTitle, GetUiStringsSnapshot()->notificationGenerationFailed, NIIF_ERROR);
        return false;
    }

    if (renderOnly)
    {
        // Offline rendering terminates before manifest registration, package
        // activation, native TileUpdater operations and their state markers.
        if (liveTileUpdateMode) CopyPrimaryLiveTileAssetsToStablePaths(exeDir, liveTileUpdateAssets, contentScope.snapshot);
        if (!restoredFromGeneratedAssetCache)
            SaveGeneratedAssetCache(exeDir, generationStateKey, generatedAssetCacheFiles);
        return true;
    }

    // Rendering/cache work can be expensive. Fence a stale gallery reset again
    // immediately before any target delivery or manifest/helper work.
    if (contentScope.snapshot.galleryFrame && !ContentGalleryFrameCurrent(contentScope.snapshot))
    {
        Log(L"[!] Tile update skipped (%s, tag=%s): gallery frame became stale before delivery.",
            contentScope.snapshot.secondaryTileId.c_str(), contentScope.snapshot.nativeQueueTag.c_str());
        return false;
    }
    if(contentScope.snapshot.galleryFrame)PrepareGalleryImageActivation(contentScope.snapshot);

    if (!IsQuietTileCycleLogging() || liveTileModeReregistrationPending || !useLiveTileUpdateForThisRun)
        LogText(liveTileModeReregistrationPending
            ? GetUiStringsSnapshot()->reRegisteringManifestForLiveTileModeChange
            : (useLiveTileUpdateForThisRun ? GetUiStringsSnapshot()->updatingLiveTile : GetUiStringsSnapshot()->reRegisteringManifest));

    std::wstring manifestPath;
    bool manifestCreated = false;
    DWORD manifestError = ERROR_SUCCESS;
    std::wstring registrationError;
    bool manifestReady = separateRegistration ? WriteTileRegistrationManifest(registrationTarget, registrationError) :
        EnsureAppxManifest(manifestPath, manifestCreated, manifestError);
    if (separateRegistration) manifestPath = registrationTarget.manifestPath;
    if (manifestCreated)
        Log(GetUiStringsSnapshot()->appxManifestCreated.c_str(), manifestPath.c_str());
    if (!manifestReady)
    {
        Log(GetUiStringsSnapshot()->appxManifestCreateFailed.c_str(), manifestPath.c_str());
        LogWin32Failure(L"Create AppxManifest.xml", manifestError);
    }
    else if (!IsQuietTileCycleLogging())
    {
        Log(GetUiStringsSnapshot()->manifestPath.c_str(), manifestPath.c_str());
    }

    bool appUpdateOk = false;
    std::wstring appUpdateFailureMessage;
    bool appUpdateFailureIsLiveTile = false;
    bool deferLiveTileUpdateUntilPackagedRelaunch = false;
    bool skippedUnpinnedSecondary = false;

    if (!manifestReady)
    {
        appUpdateOk = false;
        appUpdateFailureMessage = FormatWide(GetUiStringsSnapshot()->appxManifestCreateFailed.c_str(), manifestPath.c_str());
    }
    else if (separateRegistration)
    {
        appUpdateOk = RegisterTileRegistrationPackage(registrationTarget, false, appUpdateFailureMessage);
    }
    else if (liveTileModeReregistrationPending)
    {
        bool nativeLiveTileClearOk = true;
        std::wstring nativeLiveTileClearFailure;
        if (!liveTileUpdateMode)
        {
            LogText(GetUiStringsSnapshot()->liveTileClearForRegistration);
            nativeLiveTileClearOk = Appx_Clear_Or_Request_LiveTile(nativeLiveTileClearFailure);
            if (nativeLiveTileClearOk)
                LogText(GetUiStringsSnapshot()->liveTileClearForRegistrationSuccess);
            else
                Log(GetUiStringsSnapshot()->liveTileClearForRegistrationFailed.c_str(),
                    nativeLiveTileClearFailure.empty() ? GetUiStringsSnapshot()->unknownError.c_str() : nativeLiveTileClearFailure.c_str());
        }

        bool registrationOk = false;
        if (nativeLiveTileClearOk)
        {
            registrationOk = RegisterAppxManifest(manifestPath, appUpdateFailureMessage);
        }
        else
        {
            appUpdateFailureMessage = nativeLiveTileClearFailure.empty()
                ? GetUiStringsSnapshot()->liveTileClearForRegistrationFailedUnknown
                : nativeLiveTileClearFailure;
            appUpdateFailureIsLiveTile = true;
        }

        appUpdateOk = registrationOk;
        if (registrationOk)
        {
            SetLiveTileModeReregistrationPending(false);
            StoreLiveTileModeReregistrationState();
            LogText(GetUiStringsSnapshot()->liveTileModeReregistrationComplete);

            if (liveTileUpdateMode)
            {
                deferLiveTileUpdateUntilPackagedRelaunch =
                    (g_relaunchAfterExit.load() == 1 || g_desktopHostSetupPending.load()) &&
                    !CurrentProcessHasPackageIdentity() &&
                    ConfiguredManifestCompatibilityTarget() == ManifestCompatibilityTarget::Windows10;

                if (deferLiveTileUpdateUntilPackagedRelaunch)
                {
                    LogText(GetUiStringsSnapshot()->liveTileDeferredUntilPackagedRelaunch);
                }
                else
                {
                    appUpdateOk = Appx_Update_Or_Request_LiveTile(exeDir, manifestInfo, liveTileUpdateAssets, appUpdateFailureMessage, &skippedUnpinnedSecondary);
                    if (!appUpdateOk)
                    {
                        appUpdateFailureIsLiveTile = true;
                        if (appUpdateFailureMessage.empty())
                            appUpdateFailureMessage = GetUiStringsSnapshot()->liveTileUpdateFailed;
                    }
                }
            }
        }
    }
    else if (useLiveTileUpdateForThisRun)
    {
        if (contentScope.snapshot.galleryFrame && !ContentGalleryFrameCurrent(contentScope.snapshot))
        {
            Log(L"[!] Tile update skipped (%s, tag=%s): gallery frame became stale before live tile update.",
                contentScope.snapshot.secondaryTileId.c_str(), contentScope.snapshot.nativeQueueTag.c_str());
            return false;
        }
        appUpdateOk = Appx_Update_Or_Request_LiveTile(exeDir, manifestInfo, liveTileUpdateAssets, appUpdateFailureMessage, &skippedUnpinnedSecondary);
        appUpdateFailureIsLiveTile = !appUpdateOk;
        if (!appUpdateOk && appUpdateFailureMessage.empty())
            appUpdateFailureMessage = GetUiStringsSnapshot()->liveTileUpdateFailed;
    }
    else
    {
        appUpdateOk = RegisterAppxManifest(manifestPath, appUpdateFailureMessage);
        if (appUpdateOk)
            StoreLiveTileModeReregistrationState();
    }

    bool ok = assetsOk && appUpdateOk;
    auto registrationDone = steady_clock::now();
    if (!IsQuietTileCycleLogging())
    {
        Log(GetUiStringsSnapshot()->timingLog.c_str(),
            useLiveTileUpdateForThisRun ? GetUiStringsSnapshot()->timingLiveTileUpdate.c_str() : GetUiStringsSnapshot()->timingAppRegistration.c_str(),
            ElapsedMs(assetsDone, registrationDone));
        Log(GetUiStringsSnapshot()->timingLog.c_str(), GetUiStringsSnapshot()->timingGenerationTotal.c_str(), ElapsedMs(generationStart, registrationDone));
    }
    std::wstring missingManifestAssets;
    if (!separateRegistration && !appUpdateOk && !appUpdateFailureIsLiveTile)
    {
        missingManifestAssets = FindMissingManifestAssets(exeDir);
        if (!missingManifestAssets.empty())
            Log(GetUiStringsSnapshot()->missingManifestAssets.c_str(), missingManifestAssets.c_str());
    }

    if (ok && skippedUnpinnedSecondary)
    {
        WakePollThread();
    }
    else if (ok)
    {
        if (liveTileUpdateMode)
        {
            RetainPublishedLiveTileAssets(contentScope.snapshot, liveTileUpdateAssets);
            CopyPrimaryLiveTileAssetsToStablePaths(exeDir, liveTileUpdateAssets, contentScope.snapshot);
            RequestVersionedLiveTileAssetCleanup(exeDir, liveTileUpdateAssets);
        }
        if (!restoredFromGeneratedAssetCache)
            SaveGeneratedAssetCache(exeDir, generationStateKey, generatedAssetCacheFiles);
        if (!deferLiveTileUpdateUntilPackagedRelaunch)
        {
            if (!separateRegistration && contentScope.snapshot.secondaryTileId.empty()) StoreSuccessfulGenerationState(wp);
            SetLiveTileClearedOnShutdown(false);
        }
        if (contentScope.snapshot.galleryFrame) {
            ContentAcknowledgeGalleryFrame(contentScope.snapshot); galleryGuard.delivered = true;
        } else AcknowledgeContentQueueFrame(contentScope.snapshot);
        AcknowledgeSecondaryFrame(contentScope.snapshot);
        if (!IsQuietTileCycleLogging())
            LogText(liveTileUpdateMode ? GetUiStringsSnapshot()->assetGenerationLiveTileFinished : GetUiStringsSnapshot()->assetGenerationFinished);
        if (g_notifyOnSuccess)
            NotifyTrayBalloon(GetUiStringsSnapshot()->notificationTitle, GetUiStringsSnapshot()->notificationGenerationSuccess, NIIF_INFO);
    }
    else
    {
        if (!assetsOk)
            LogText(GetUiStringsSnapshot()->assetGenerationFailed);
        if (!appUpdateOk)
            LogText(appUpdateFailureIsLiveTile ? GetUiStringsSnapshot()->liveTileUpdateFailed : GetUiStringsSnapshot()->appRegistrationFailed);
        if (g_notifyOnFailure)
        {
            std::wstring failMsg = appUpdateFailureMessage.empty()
                ? GetUiStringsSnapshot()->notificationGenerationFailed
                : appUpdateFailureMessage;
            if (!missingManifestAssets.empty() &&
                (appUpdateFailureMessage.empty() ||
                    failMsg == GetUiStringsSnapshot()->notificationGenerationFailed ||
                    failMsg == GetUiStringsSnapshot()->appRegistrationFailed ||
                    failMsg == GetUiStringsSnapshot()->powerShellRegistrationFailed ||
                    failMsg == GetUiStringsSnapshot()->liveTileUpdateFailed))
            {
                failMsg = GetUiStringsSnapshot()->notificationMissingManifestAssets;
            }
            NotifyTrayBalloon(GetUiStringsSnapshot()->notificationTitle, failMsg, NIIF_ERROR);
        }
    }

    return ok;
}

void TrayRemove();

static void WakePollThread()
{
    {
        std::lock_guard<std::mutex> lock(g_pollWakeMutex);
        g_pollWakeGeneration.fetch_add(1, std::memory_order_relaxed);
    }
    g_pollWakeCv.notify_all();
}

static void PollSleepFor(milliseconds duration)
{
    unsigned long observedWake = g_pollWakeGeneration.load(std::memory_order_relaxed);
    std::unique_lock<std::mutex> lk(g_pollWakeMutex);
    g_pollWakeCv.wait_for(lk, duration, [observedWake]
    {
        return g_pollWakeGeneration.load(std::memory_order_relaxed) != observedWake ||
            !g_running.load();
    });
}

static std::wstring CurrentGenerationReason()
{
    if (g_generationActive)
    {
        std::lock_guard<std::mutex> lk(g_generationStateMutex);
        if (!g_generationActiveReason.empty())
            return g_generationActiveReason;
    }

    {
        std::lock_guard<std::mutex> lk(g_generationQueueMutex);
        if (g_generationQueued && !g_generationQueuedReason.empty())
            return g_generationQueuedReason;
    }

    std::lock_guard<std::mutex> lk(g_generationStateMutex);
    return g_generationActiveReason.empty() ? GetUiStringsSnapshot()->unspecifiedReason : g_generationActiveReason;
}

static bool GenerationWorkPending()
{
    std::lock_guard<std::mutex> lk(g_generationQueueMutex);
    return g_generationQueued || g_generationActive;
}

static std::atomic<bool> g_shutdownTeardownActive{ false };
static std::atomic<bool> g_shutdownTeardownDone{ false };
static std::wstring g_shutdownTeardownStage;
static std::function<void()> g_shutdownTeardownRunner;
static std::thread g_shutdownTeardownThread;

static void SetShutdownTeardownStage(const std::wstring& stage)
{
    std::lock_guard<std::mutex> lk(g_generationStateMutex);
    g_shutdownTeardownStage = stage;
}

static bool ShutdownTeardownStarted()
{
    return g_shutdownTeardownActive.load() || g_shutdownTeardownDone.load();
}

static bool ShutdownWorkPending()
{
    return GenerationWorkPending() || g_shutdownTeardownActive.load();
}

static std::wstring CurrentShutdownReason()
{
    if (GenerationWorkPending())
        return CurrentGenerationReason();
    if (g_shutdownTeardownActive.load())
    {
        std::lock_guard<std::mutex> lk(g_generationStateMutex);
        if (!g_shutdownTeardownStage.empty())
            return g_shutdownTeardownStage;
    }
    return GetUiStringsSnapshot()->unspecifiedReason;
}

static std::wstring ForceShutdownSkippedCleanupSummary()
{
    return L"generation/registration worker completion, asset pre-cache worker completion, poll-thread stop/join, normal GDI+ shutdown, and normal single-instance mutex release";
}

static std::wstring ForceShutdownCleanupDownsideSummary()
{
    return L"in-progress tile PNGs, AppxManifest.xml, or AppX registration may be incomplete; a temporary .tmp PNG can remain next to an asset; Windows will reclaim process handles/GDI+ memory, but normal cleanup logs may be missing";
}

static bool RecordForceShutdownPendingCleanup()
{
    std::wstring reason = ShutdownWorkPending() ? CurrentShutdownReason() : GetUiStringsSnapshot()->unspecifiedReason;
    std::wstring skipped = ForceShutdownSkippedCleanupSummary();
    std::wstring downside = ForceShutdownCleanupDownsideSummary();

    bool ok = true;
    ok = WriteIniValueWithWait(L"State", L"ForceShutdownPendingCleanup", L"1", 250) && ok;
    ok = WriteIniValueWithWait(L"State", L"ForceShutdownReason", reason.c_str(), 250) && ok;
    ok = WriteIniValueWithWait(L"State", L"ForceShutdownSkippedCleanup", skipped.c_str(), 250) && ok;
    ok = WriteIniValueWithWait(L"State", L"ForceShutdownDownside", downside.c_str(), 250) && ok;
    return ok;
}

static bool ConsumePreviousForceShutdownCleanupWarning(std::wstring& warning)
{
    warning.clear();
    if (IniReadI(L"State", L"ForceShutdownPendingCleanup", 0) == 0)
        return false;

    std::wstring reason = IniReadS(L"State", L"ForceShutdownReason", L"");
    if (TrimCopy(reason).empty())
        reason = GetUiStringsSnapshot()->unspecifiedReason;

    std::wstring skipped = IniReadS(L"State", L"ForceShutdownSkippedCleanup", L"");
    if (TrimCopy(skipped).empty())
        skipped = ForceShutdownSkippedCleanupSummary();

    std::wstring downside = IniReadS(L"State", L"ForceShutdownDownside", L"");
    if (TrimCopy(downside).empty())
        downside = ForceShutdownCleanupDownsideSummary();

    warning = FormatWide(GetUiStringsSnapshot()->previousForceShutdownCleanupWarning.c_str(), reason.c_str(), skipped.c_str(), downside.c_str());

    bool cleared = true;
    cleared = IniWrite(L"State", L"ForceShutdownPendingCleanup", L"0") && cleared;
    cleared = IniWrite(L"State", L"ForceShutdownReason", L"") && cleared;
    cleared = IniWrite(L"State", L"ForceShutdownSkippedCleanup", L"") && cleared;
    cleared = IniWrite(L"State", L"ForceShutdownDownside", L"") && cleared;
    if (!cleared)
        LogText(L"[!] Failed to clear one or more force-shutdown cleanup state values; the warning may reappear on next startup.");
    return true;
}

static void NotifyShutdownDelayed()
{
    std::wstring reason = CurrentShutdownReason();
    NotifyTrayBalloon(
        GetUiStringsSnapshot()->notificationTitle,
        FormatWide(GetUiStringsSnapshot()->shutdownDelayedNotification.c_str(), reason.c_str()),
        NIIF_WARNING,
        true);
}

static void MaybeCompleteRequestedShutdown()
{
    const HWND shutdownHwnd = g_shutdownWindow.load();
    if (g_shutdownState.IsRequested() && !GenerationWorkPending() && shutdownHwnd)
    {
        if (!PostMessageW(shutdownHwnd, WM_APP_SHUTDOWN_READY, 0, 0))
            LogWin32Failure(L"PostMessageW(WM_APP_SHUTDOWN_READY)");
    }
}

static void MarkGenerationActive(bool active, const std::wstring& reason = L"")
{
    {
        std::lock_guard<std::mutex> lk(g_generationStateMutex);
        g_generationActiveReason = active ? reason : L"";
    }
    g_generationActive = active;
}

static bool SetShutdownNoticeTimer(HWND h, int delayMs, const wchar_t* operation)
{
    if (!h)
        return false;

    SetLastError(ERROR_SUCCESS);
    if (!SetTimer(h, SHUTDOWN_NOTICE_TIMER_ID, static_cast<UINT>(ClampInt(delayMs, 250, 60000)), nullptr))
    {
        LogWin32Failure(operation);
        return false;
    }
    return true;
}

static bool StartShutdownTeardownIfReady(HWND h)
{
    if (!g_shutdownState.IsRequested() || GenerationWorkPending() || g_shutdownTeardownDone.load())
        return false;
    if (g_shutdownTeardownActive.load())
        return true;
    if (!h || !g_shutdownTeardownRunner)
        return false;
    auto runner = g_shutdownTeardownRunner;
    g_shutdownTeardownActive.store(true);
    SetShutdownTeardownStage(L"stopping background services");
    SetShutdownNoticeTimer(h, g_shutdownInitialNoticeMs.load(), L"SetTimer(SHUTDOWN_NOTICE_TIMER_ID teardown)");
    if (g_shutdownTeardownThread.joinable())
        g_shutdownTeardownThread.join();
    g_shutdownTeardownThread = std::thread([runner = std::move(runner)]() {
        const HRESULT hrCom = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        try { runner(); } catch (...) {}
        if (SUCCEEDED(hrCom)) CoUninitialize();
        SetShutdownTeardownStage(L"");
        g_shutdownTeardownDone.store(true);
        g_shutdownTeardownActive.store(false);
        const HWND shutdownHwnd = g_shutdownWindow.load();
        if (shutdownHwnd && !PostMessageW(shutdownHwnd, WM_APP_SHUTDOWN_READY, 0, 0))
            LogWin32Failure(L"PostMessageW(WM_APP_SHUTDOWN_READY teardown)");
    });
    return true;
}

static void RequestGracefulShutdown(HWND h)
{
    CaptureContentLogicalCapsState();
    if (g_shutdownState.IsRequested())
        return;

    g_shutdownState.Request();
    WakePollThread();
    LogText(GetUiStringsSnapshot()->shutdownRequested);

    if (GenerationWorkPending())
    {
        NotifyShutdownDelayed();
        if (h)
            SetShutdownNoticeTimer(h, g_shutdownInitialNoticeMs.load(), L"SetTimer(SHUTDOWN_NOTICE_TIMER_ID initial)");
        return;
    }

    if (StartShutdownTeardownIfReady(h))
        return;

    PostQuitMessage(0);
}

static void CancelRequestedShutdown(HWND h)
{
    if (!g_shutdownState.IsRequested() || ShutdownTeardownStarted())
        return;

    g_shutdownState.Cancel();
    WakePollThread();
    if (h)
        KillTimer(h, SHUTDOWN_NOTICE_TIMER_ID);
    LogText(GetUiStringsSnapshot()->shutdownCancelled);
}

static void ForceShutdownNow()
{
    LogText(GetUiStringsSnapshot()->forceShutdownRequested);
    if (!RecordForceShutdownPendingCleanup())
        LogText(L"[!] Force shutdown cleanup state could not be recorded before process exit.");
    TrayRemove();
    ExitProcess(0);
}

struct FrozenGenerationBatchResult {
    bool success=true;
    std::size_t attempted=0,completed=0;
};
static std::wstring FrozenGenerationDestination(const aip::content::Snapshot& frame)
{
    // Native queue slots share one Windows destination. Static packages own a
    // distinct destination even when their primary notification ID is empty.
    const bool registration=TileSnapshotUsesRegistration(frame);
    return (registration?L"registration|":L"native|")+std::to_wstring(frame.secondaryTileId.size())+L":"+frame.secondaryTileId+
        (registration?L"|"+frame.policy.owner:L"");
}
static FrozenGenerationBatchResult RunFrozenGenerationBatch(const std::vector<aip::content::Snapshot>& snapshots,
    const std::function<bool(const aip::content::Snapshot&)>& generate)
{
    FrozenGenerationBatchResult result;
    std::set<std::wstring> failedDestinations;
    GalleryBatchFailureGuard remainder{snapshots};
    for(std::size_t index=0;index<snapshots.size();++index){
        if(g_shutdownState.IsRequested()){result.success=false;break;}
        const auto& snapshot=snapshots[index];
        const auto destination=FrozenGenerationDestination(snapshot);
        if(failedDestinations.count(destination)){
            // A failed reset/slot cannot authorize later slots of that same
            // queue. Retire their existing receipts without invoking delivery.
            if(snapshot.galleryFrame)ContentFailGalleryFrame(snapshot);
            remainder.next=index+1;continue;
        }
        // Generate owns the attempted frame's GalleryGenerationGuard; this
        // remainder guard continues to own only frames not yet attempted.
        remainder.next=index+1;++result.attempted;
        bool completed=false;
        try{completed=generate&&generate(snapshot);}
        catch(const std::exception& ex){
            const auto message=ExceptionTextToWide(ex);Log(GetUiStringsSnapshot()->generationUnhandledException.c_str(),message.c_str());
            if(g_notifyOnFailure)NotifyTrayBalloon(GetUiStringsSnapshot()->notificationTitle,GetUiStringsSnapshot()->notificationGenerationFailed,NIIF_ERROR);
        }
        catch(...){
            const auto message=UnknownExceptionText();Log(GetUiStringsSnapshot()->generationUnhandledException.c_str(),message.c_str());
            if(g_notifyOnFailure)NotifyTrayBalloon(GetUiStringsSnapshot()->notificationTitle,GetUiStringsSnapshot()->notificationGenerationFailed,NIIF_ERROR);
        }
        if(completed)++result.completed;
        else{
            result.success=false;
            if(failedDestinations.insert(destination).second){
                Log(L"[!] Tile batch destination failed: %s",destination.c_str());
            }
        }
    }
    return result;
}
static void GenerationWorkerThread()
{
    for (;;)
    {
        std::wstring wallpaper;
        std::wstring reason;
        unsigned long long requestId = 0;
        std::vector<aip::content::Snapshot> snapshots;

        {
            std::unique_lock<std::mutex> lk(g_generationQueueMutex);
            g_generationQueueCv.wait(lk, [] { return g_generationWorkerStop || g_generationQueued; });

            if (!g_generationQueued && g_generationWorkerStop)
                break;

            wallpaper = std::move(g_generationQueuedWallpaper);
            reason = std::move(g_generationQueuedReason);
            requestId = g_generationQueuedId;
            snapshots = std::move(g_generationQueuedSnapshots);
            MarkGenerationActive(true, reason);
            g_generationQueued = false;
            g_generationQueuedId = 0;
        }

        bool ok = false;
        const auto batchStart = steady_clock::now();
        std::size_t attemptedFrames = 0, completedFrames = 0, cleanupPasses = 0;
        try
        {
            if (snapshots.empty()) ok = Generate(wallpaper.c_str(), reason.c_str());
            else {
                VersionedLiveTileAssetCleanupBatch cleanup(&cleanupPasses);
                const auto batch=RunFrozenGenerationBatch(snapshots,[&](const auto& snapshot){
                    return Generate(snapshot.backgroundPath.c_str(),reason.c_str(),false,&snapshot);
                });
                ok=batch.success;attemptedFrames=batch.attempted;completedFrames=batch.completed;
            }
        }
        catch (const std::exception& ex)
        {
            std::wstring message = ExceptionTextToWide(ex);
            Log(GetUiStringsSnapshot()->generationUnhandledException.c_str(), message.c_str());
            if (g_notifyOnFailure)
                NotifyTrayBalloon(GetUiStringsSnapshot()->notificationTitle, GetUiStringsSnapshot()->notificationGenerationFailed, NIIF_ERROR);
        }
        catch (...)
        {
            std::wstring message = UnknownExceptionText();
            Log(GetUiStringsSnapshot()->generationUnhandledException.c_str(), message.c_str());
            if (g_notifyOnFailure)
                NotifyTrayBalloon(GetUiStringsSnapshot()->notificationTitle, GetUiStringsSnapshot()->notificationGenerationFailed, NIIF_ERROR);
        }
        if (!snapshots.empty() && (!ok || g_verboseTileLogs.load())) Log(L"[i] Tile batch: frames=%zu attempted=%zu completed=%zu skipped=%zu cleanup=%zu success=%d elapsedMs=%lld",
            snapshots.size(), attemptedFrames, completedFrames,
            snapshots.size() > attemptedFrames ? snapshots.size() - attemptedFrames : static_cast<std::size_t>(0),
            cleanupPasses, ok ? 1 : 0,
            static_cast<long long>(ElapsedMs(batchStart, steady_clock::now())));
        RecordGenerationCompletion(requestId, ok);
        const HWND setupHwnd=g_shutdownWindow.load();if(g_desktopHostSetupPending.load()&&setupHwnd)PostMessageW(setupHwnd,WM_APP_DESKTOP_HOST_SETUP_COMPLETE,0,0);
        if (ok) g_contentQueueRetryAfter = 0;
        else if (!snapshots.empty() || ContentQueueHasAcknowledgedFrames())
            g_contentQueueRetryAfter = GetTickCount64() + 10000;
        MarkGenerationActive(false);
        if (ok && !GenerationWorkPending())
            QueueGeneratedAssetPrecache(wallpaper);
        if (!GenerationWorkPending())
            TrimIdleWorkingSetIfConfigured();
        MaybeCompleteRequestedShutdown();
    }
}

static unsigned long long QueueGenerate(std::wstring wallpaper, std::wstring reason,
    std::vector<aip::content::Snapshot> snapshots = {})
{
    if(g_desktopHostSetupPending.load()&&!g_desktopHostSetupQueueAdmission)return 0;
    std::vector<aip::content::Snapshot> submission;
    for (const auto& snapshot : snapshots) if (snapshot.galleryFrame) submission.push_back(snapshot);
    GalleryBatchFailureGuard submissionGuard{submission};
    if (g_shutdownState.IsRequested())
        return 0;
    if (snapshots.empty() && UseExperimentalLiveTileUpdate() && !LiveTileModeReregistrationPending())
    {
        snapshots = PrepareSecondaryBatch(CurrentSecondarySnapshots(), true);
        if (snapshots.empty()) snapshots = PrepareContentQueueBatch(CurrentContentQueueSnapshots(), true);
    }
    if (submission.empty()) for (const auto& snapshot : snapshots) if (snapshot.galleryFrame) submission.push_back(snapshot);

    unsigned long long requestId = g_generationNextRequestId.fetch_add(1, std::memory_order_relaxed);
    if (requestId == 0)
        requestId = g_generationNextRequestId.fetch_add(1, std::memory_order_relaxed);
    static_assert(GENERATION_QUEUE_POLICY == GenerationQueuePolicy::ReplacePending,
        "QueueGenerate currently implements only the DesktopStub replace-pending policy.");

    unsigned long long droppedRequestId = 0;
    std::vector<aip::content::Snapshot> droppedSnapshots;
    bool threadStartFailed = false;
    std::wstring threadStartError;
#ifdef DESKTOPSTUB_INERT_HARDWARE
    if(g_testGenerationBeforeQueueLock)g_testGenerationBeforeQueueLock();
#endif
    {
        std::lock_guard<std::mutex> lk(g_generationQueueMutex);
        // Repeat the fence under the same lock that replaces pending work. A
        // poll call may have passed the fast check before explicit setup began.
        if(g_desktopHostSetupPending.load()&&!g_desktopHostSetupQueueAdmission)return 0;
        if (g_generationWorkerStop || g_shutdownState.IsRequested())
            return 0;

        if (!g_generationWorkerStarted)
        {
            try
            {
                g_generationWorker = std::thread(GenerationWorkerThread);
                g_generationWorkerStarted = true;
            }
            catch (const std::exception& ex)
            {
                g_generationWorkerStarted = false;
                threadStartFailed = true;
                threadStartError = ExceptionTextToWide(ex);
            }
            catch (...)
            {
                g_generationWorkerStarted = false;
                threadStartFailed = true;
                threadStartError = UnknownExceptionText();
            }
        }

        if (!threadStartFailed)
        {
            if (g_generationQueued && g_generationQueuedId != 0) {
                droppedRequestId = g_generationQueuedId;
                droppedSnapshots = std::move(g_generationQueuedSnapshots);
            }
            g_generationQueuedWallpaper = std::move(wallpaper);
            g_generationQueuedReason = std::move(reason);
            g_generationQueuedSnapshots = std::move(snapshots);
            g_generationQueuedId = requestId;
            g_generationQueued = true;
        }
    }

    if (threadStartFailed)
    {
        RecordGenerationCompletion(requestId, false);
        Log(GetUiStringsSnapshot()->generationThreadStartFailed.c_str(), threadStartError.c_str());
        if (g_notifyOnFailure)
            NotifyTrayBalloon(GetUiStringsSnapshot()->notificationTitle, GetUiStringsSnapshot()->notificationGenerationFailed, NIIF_ERROR);
        MaybeCompleteRequestedShutdown();
        return 0;
    }

    if (droppedRequestId != 0)
        RecordGenerationCompletion(droppedRequestId, false);
    for (const auto& old : droppedSnapshots) if (old.galleryFrame && !std::any_of(submission.begin(), submission.end(), [&](const auto& current) {
        return current.secondaryTileId == old.secondaryTileId && current.galleryEpoch == old.galleryEpoch && current.galleryTicket == old.galleryTicket;
    })) ContentFailGalleryFrame(old);
    submissionGuard.next = submission.size();
    g_generationQueueCv.notify_one();
    return requestId;
}
static unsigned long long QueueGenerateContentBatch(std::vector<aip::content::Snapshot> snapshots, std::wstring reason)
{
    if (snapshots.empty()) return 0;
    auto background = snapshots.front().backgroundPath;
    return QueueGenerate(std::move(background), std::move(reason), std::move(snapshots));
}
static unsigned long long QueueGenerateSecondaryBatch(std::vector<aip::content::Snapshot> snapshots, std::wstring reason)
{
    return QueueGenerateContentBatch(std::move(snapshots), std::move(reason));
}

static bool QueueLiveTileModeReregistration()
{
    SetLiveTileModeReregistrationPending(true);

    std::wstring wp = CurrentGenerationBackground();
    if (wp.empty())
    {
        LogText(CompositionRequested()
            ? L"[!] Live Tile mode changed; re-registration is pending until a tile content background is available."
            : GetUiStringsSnapshot()->liveTileModeReregistrationQueuedNoWallpaper);
        return false;
    }

    LogText(GetUiStringsSnapshot()->liveTileModeReregistrationQueued);
    return DESKTOPSTUB_CONTENT_QUEUE_GENERATE(wp, GetUiStringsSnapshot()->liveTileModeChanged) != 0;
}

static void JoinQueuedGenerations()
{
    std::thread worker;
    {
        std::lock_guard<std::mutex> lk(g_generationQueueMutex);
        g_generationWorkerStop = true;
        worker = std::move(g_generationWorker);
    }

    g_generationQueueCv.notify_one();

    if (worker.joinable())
        worker.join();
}

// -----------------------------------------------------------------------------
// -----------------------------------------------------------------------------
// Poll thread
// -----------------------------------------------------------------------------
void PollThread()
{
    try
    {
    std::wstring last;
    FitMode lastFit = FitMode::Fill;
    int lastDpiScale = 100;
    bool baselineReady = false;
    bool contentWasActive = false;
    auto lastGen = steady_clock::now() - milliseconds(ClampInt(g_pollInitialDebounceBypassMs.load(), 0, 60000));
    bool emptyWallpaperAlreadyReported = false;
    bool pendingPollGeneration = false;
    unsigned long long pendingPollGenerationId = 0;
    auto lastIdleTrim = steady_clock::now();
    std::wstring pendingWallpaper;
    FitMode pendingFit = FitMode::Fill;
    int pendingDpiScale = 100;

    while (g_running)
    {
        int poll = IniReadClampedI(L"Settings", L"PollIntervalMs", 2000, 250, 60000);
        int confirm = IniReadClampedI(L"Settings", L"ConfirmMs", 800, 0, 10000);
        int deb = IniReadClampedI(L"Settings", L"DebounceMinMs", 1200, 0, 60000);
        ReloadRuntimeSettingsFromIni();
        QueueDesktopStubPackagedStartupSync();
        PollSecondaryTileAppearance();
        RefreshGallerySource();

        if (CompositionRequested())
        {
            contentWasActive = true;
            ContentEngineTick();
            baselineReady = false;
            pendingPollGeneration = false;
            PollSleepFor(milliseconds(1000));
            continue;
        }
        if (contentWasActive)
        {
            // Reset the composed-frame cache and restore wallpaper immediately;
            // merely adopting the wallpaper poll baseline would leave RSS visible.
            ContentEngineTick();
            PublishContentSnapshot({});
            const auto wallpaper = GetWallpaper();
            if (!wallpaper.empty()) QueueGenerate(wallpaper, L"Wallpaper source selected");
            contentWasActive = false;
        }

        if (CommandLineShouldSkipMonitor())
        {
            // Keep source/profile changes responsive without ongoing desktop
            // wallpaper/fit/DPI observation. An explicit source transition
            // above can still restore wallpaper once.
            PollSleepFor(milliseconds(poll));
            continue;
        }

        if (pendingPollGeneration)
        {
            bool generationSucceeded = false;
            if (TryGetGenerationCompletion(pendingPollGenerationId, generationSucceeded))
            {
                // Treat a completed poll-triggered generation attempt as the new
                // observation baseline even when the AppX/Live Tile side fails.
                // Otherwise a persistent post-generation failure (for example,
                // Live Tile mode selected while this instance is unpackaged) makes
                // the poller see the same wallpaper as "changed" forever and it
                // re-runs generation every debounce interval.
                last = pendingWallpaper;
                lastFit = pendingFit;
                lastDpiScale = pendingDpiScale;
                emptyWallpaperAlreadyReported = false;

                if (!generationSucceeded)
                    LogText(GetUiStringsSnapshot()->pollBaselineUpdatedAfterFailedGeneration);

                pendingPollGeneration = false;
                pendingPollGenerationId = 0;
                pendingWallpaper.clear();
            }
        }

        if (!pendingPollGeneration && !GenerationWorkPending())
        {
            int idleTrimIntervalMs = IniReadClampedI(L"Settings", L"IdleTrimIntervalMs", 60000, 0, 3600000);
            if (idleTrimIntervalMs > 0)
            {
                auto now = steady_clock::now();
                if (duration_cast<milliseconds>(now - lastIdleTrim).count() >= idleTrimIntervalMs)
                {
                    TrimIdleWorkingSetIfConfigured();
                    lastIdleTrim = steady_clock::now();
                }
            }
            else
            {
                lastIdleTrim = steady_clock::now();
            }
        }

        if (g_shutdownState.IsRequested())
        {
            PollSleepFor(milliseconds(poll));
            continue;
        }

        bool wallpaperListening = g_listenWallpaper;
        bool fitListening = g_listenFit && !g_disableFitting;
        bool dpiListening = g_generateScaleAuto;
        if (!wallpaperListening && !fitListening && !dpiListening)
        {
            baselineReady = false;
            PollSleepFor(milliseconds(poll));
            continue;
        }

        if (pendingPollGeneration)
        {
            PollSleepFor(milliseconds(poll));
            continue;
        }

        if (!baselineReady)
        {
            last = GetWallpaper();
            lastFit = GetWallpaperFit();
            lastDpiScale = CurrentAssetScale();
            baselineReady = true;
            PollSleepFor(milliseconds(poll));
            continue;
        }

        std::wstring cur = GetWallpaper();
        FitMode curFit = GetWallpaperFit();
        int curDpiScale = CurrentAssetScale();

        bool wallpaperChanged = (cur != last);
        bool fitChanged = (fitListening && curFit != lastFit);
        bool dpiScaleChanged = (dpiListening && curDpiScale != lastDpiScale);

        if ((wallpaperListening && wallpaperChanged) ||
            fitChanged ||
            dpiScaleChanged)
        {
            PollSleepFor(milliseconds(confirm));
            if (!g_running || g_shutdownState.IsRequested())
                continue;

            std::wstring cur2 = GetWallpaper();
            FitMode fit2 = GetWallpaperFit();
            int dpiScale2 = CurrentAssetScale();

            bool wallpaperChanged2 = (cur2 != last);
            bool fitChanged2 = (fitListening && fit2 != lastFit);
            bool dpiScaleChanged2 = (dpiListening && dpiScale2 != lastDpiScale);

            if ((wallpaperListening && wallpaperChanged2) ||
                fitChanged2 ||
                dpiScaleChanged2)
            {
                auto now = steady_clock::now();

                if (duration_cast<milliseconds>(now - lastGen).count() >= deb)
                {
                    std::wstring generationWallpaper = cur2;
                    bool wallpaperChangeConfirmed = wallpaperListening && wallpaperChanged2;
                    bool onlyNonWallpaperChange = !wallpaperChangeConfirmed && (fitChanged2 || dpiScaleChanged2);
                    if (generationWallpaper.empty() && onlyNonWallpaperChange && IsUsableWallpaperPath(last))
                    {
                        generationWallpaper = last;
                        Log(GetUiStringsSnapshot()->wallpaperDetectionEmptyUsingLast.c_str(), generationWallpaper.c_str());
                    }

                    if (generationWallpaper.empty())
                    {
                        if (!emptyWallpaperAlreadyReported)
                            LogText(GetUiStringsSnapshot()->wallpaperDetectionEmptyDuringPoll);
                        emptyWallpaperAlreadyReported = true;
                        lastGen = now;
                        continue;
                    }

                    const auto ui = GetUiStringsSnapshot();
                    const wchar_t* reason = ui->changeDetected.c_str();
                    if (dpiScaleChanged2 && !wallpaperChangeConfirmed && !fitChanged2)
                        reason = ui->dpiScaleChangeDetected.c_str();
                    else if (wallpaperChangeConfirmed && fitChanged2)
                        reason = ui->wallpaperAndFitChangeDetected.c_str();
                    else if (wallpaperChangeConfirmed)
                        reason = ui->wallpaperChangeDetected.c_str();
                    else if (fitChanged2)
                        reason = ui->fitModeChangeDetected.c_str();

                    LogText(ui->changeConfirmed);

                    unsigned long long requestId = QueueGenerate(generationWallpaper, reason);
                    if (requestId != 0)
                    {
                        pendingPollGeneration = true;
                        pendingPollGenerationId = requestId;
                        pendingWallpaper = generationWallpaper;
                        pendingFit = fit2;
                        pendingDpiScale = dpiScale2;
                        emptyWallpaperAlreadyReported = false;
                    }
                    lastGen = steady_clock::now();
                }
            }
        }
        PollSleepFor(milliseconds(poll));
    }
    }
    catch (const std::exception& ex)
    {
        std::wstring message = ExceptionTextToWide(ex);
        Log(GetUiStringsSnapshot()->pollThreadUnhandledException.c_str(), message.c_str());
    }
    catch (...)
    {
        std::wstring message = UnknownExceptionText();
        Log(GetUiStringsSnapshot()->pollThreadUnhandledException.c_str(), message.c_str());
    }
}

