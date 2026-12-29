// ==WindhawkMod==
// @id              appsfolder-unhide-hidden-apps
// @name            AppsFolder Unhide Hidden Apps
// @description     Unhides normally hidden packaged (AppListEntry="none") and Win32 apps in shell:AppsFolder, Start Menu, and Windows Search
// @version         2.1.0
// @author          Antonomasia
// @github          https://github.com/Antonomasia3rd
// @include         explorer.exe
// @include         powershell.exe
// @include         pwsh.exe
// @include         StartMenuExperienceHost.exe
// @include         SearchHost.exe
// @include         SearchApp.exe
// @include         SearchUI.exe
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# AppsFolder Unhide Hidden Apps

Unhides normally hidden packaged (UWP/MSIX `AppListEntry="none"`) apps—such as
File Explorer UWP, Print Queue, Take A Test, and other hidden system/user apps—as
well as excluded Win32 Start Menu items in `shell:AppsFolder`, the Start Menu, and Windows Search.

## How it works

Instead of wrapping `IShellFolder` or maintaining a hardcoded list of AUMIDs,
the mod hooks the native enumeration filter seam directly:

- **`appresolver.dll`** (`TileStoreAppsFolder::AddAllPackagedAppsProperties` and
  `CShortcutInfo::IsExcludedFromAppEnumeration`) scopes packaged-app unhiding to
  `shell:AppsFolder` enumeration in `explorer.exe`, `powershell.exe`, and `pwsh.exe`,
  and exposes excluded Win32 shortcut entries.
- **`tiledatarepository.dll`** (`Windows::Internal::Tiles::TileQueryFilter::put_Capabilities`)
  clears the `VisibleInAppList` capability bit (`0x1`) so `TileStore::CreateStateRepoQueryFilter`
  does not filter out `AppListEntry="none"` primary tiles.
- **`starttiledata.dll`** (in `StartMenuExperienceHost.exe` and Windows Search
  hosts `SearchHost.exe` / `SearchApp.exe` / `SearchUI.exe`) exposes hidden
  packaged and Win32 unified tiles in the Start Menu / Start Screen and Search.

## Fast-load offset resolution

Each target DLL is resolved in three tiers to minimize startup latency:

1. **Built-in verified build table** keyed by PE `TimeDateStamp`, `SizeOfImage`,
   and CodeView RSDS PDB GUID + age (zero symbol lookup, < 1 ms).
2. **Persistent mod-storage offset cache** (`Wh_GetStringValue` / `Wh_SetStringValue`)
   keyed by the same PE/PDB identity so any new Windows Update build loads
   instantly after its first resolution.
3. **Automatic symbol fallback** via `Wh_FindFirstSymbol` using public Microsoft
   symbols, which automatically populates the persistent cache for future launches.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- unhidePackagedApps: true
  $name: Unhide hidden packaged apps
  $description: Expose packaged (UWP/MSIX) apps with AppListEntry="none" (e.g. File Explorer UWP, Print Queue, Take A Test) in shell:AppsFolder.
- unhideWin32Apps: true
  $name: Unhide hidden Win32 apps
  $description: Expose Win32 Start Menu shortcuts marked excluded from app enumeration.
- unhideInStartMenu: true
  $name: Also unhide in Start Menu / Start Screen
  $description: Apply unhiding inside StartMenuExperienceHost.exe (requires restarting StartMenuExperienceHost.exe or toggling the mod to take full effect).
- unhideInSearch: true
  $name: Also unhide in Windows Search
  $description: Apply unhiding inside SearchHost.exe, SearchApp.exe, and SearchUI.exe so hidden apps also appear in Windows Search results.
- unhideSecondaryTiles: true
  $name: Also list secondary live tiles in Start Menu
  $description: Include pinned secondary live tiles (such as DesktopStub custom tiles) in Start Menu All Apps. Disable to show only primary apps.
- diagnostics:
  - fileLogging: false
    $name: Enable file logging
    $description: Opt-in file logging for headless diagnostics (e.g. via tools/CollectWindhawkLogs.ps1).
  - fileLogPath: ""
    $name: File log path
    $description: Target .log file path (supports environment variables like %USERPROFILE%).
  $name: Diagnostics
*/
// ==/WindhawkModSettings==

// @include-dep "dependencies/WindhawkCommon/wh_hook_drain.h"
// @include-dep "dependencies/WindhawkCommon/wh_file_log.h"
// @include-dep "dependencies/WindhawkCommon/wh_pe_resolve.h"

#include <windows.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <vector>

namespace {

static wh_common::FileLogger g_fileLogger;

static void LoadFileLoggerSettings() {
    wh_common::LoadWindhawkFileLoggerSettings(g_fileLogger);
}

#define ModLog(...)                                                    \
    do {                                                               \
        Wh_Log(__VA_ARGS__);                                           \
        if (g_fileLogger.IsEnabled()) {                                \
            g_fileLogger.Logf(__LINE__, __func__, __VA_ARGS__);        \
        }                                                              \
    } while (0)

// ---------------------------------------------------------------------------
// Settings & Process Role
// ---------------------------------------------------------------------------

struct ModSettings {
    std::atomic<bool> unhidePackagedApps{true};
    std::atomic<bool> unhideWin32Apps{true};
    std::atomic<bool> unhideInStartMenu{true};
    std::atomic<bool> unhideInSearch{true};
    std::atomic<bool> unhideSecondaryTiles{true};
};

enum class ProcessRole {
    AppsFolderHost,
    StartMenuHost,
    SearchHost,
};

ModSettings g_settings;
ProcessRole g_processRole = ProcessRole::AppsFolderHost;

wh_common::HookDrainState g_hookDrain;
thread_local int t_inAppsFolderEnum = 0;
std::atomic<uint32_t> g_putCapsInterceptCount{0};
std::atomic<uint32_t> g_startTileInterceptCount{0};
std::atomic<uint32_t> g_win32InterceptCount{0};
std::atomic<bool> g_didInitialRevisionReset{false};

HMODULE g_loadedAppResolver = nullptr;
HMODULE g_loadedTileDataRepo = nullptr;
HMODULE g_loadedStartTileData = nullptr;

constexpr uint32_t kTileCapabilityVisibleInAppList = 0x1u;

void LoadModSettings() {
    g_settings.unhidePackagedApps.store(
        Wh_GetIntSetting(L"unhidePackagedApps") != 0,
        std::memory_order_release);
    g_settings.unhideWin32Apps.store(
        Wh_GetIntSetting(L"unhideWin32Apps") != 0,
        std::memory_order_release);
    g_settings.unhideInStartMenu.store(
        Wh_GetIntSetting(L"unhideInStartMenu") != 0,
        std::memory_order_release);
    g_settings.unhideInSearch.store(
        Wh_GetIntSetting(L"unhideInSearch") != 0,
        std::memory_order_release);
    g_settings.unhideSecondaryTiles.store(
        Wh_GetIntSetting(L"unhideSecondaryTiles") != 0,
        std::memory_order_release);
}

ProcessRole DetectProcessRole() {
    wchar_t path[MAX_PATH] = {};
    const DWORD len = GetModuleFileNameW(nullptr, path, ARRAYSIZE(path));
    if (len == 0 || len >= ARRAYSIZE(path)) {
        return ProcessRole::AppsFolderHost;
    }
    const wchar_t* baseName = std::wcsrchr(path, L'\\');
    baseName = baseName ? (baseName + 1) : path;
    if (_wcsicmp(baseName, L"StartMenuExperienceHost.exe") == 0) {
        return ProcessRole::StartMenuHost;
    }
    if (_wcsicmp(baseName, L"SearchHost.exe") == 0 ||
        _wcsicmp(baseName, L"SearchApp.exe") == 0 ||
        _wcsicmp(baseName, L"SearchUI.exe") == 0) {
        return ProcessRole::SearchHost;
    }
    return ProcessRole::AppsFolderHost;
}

PCWSTR ProcessRoleName(ProcessRole role) {
    switch (role) {
        case ProcessRole::StartMenuHost:
            return L"StartMenu";
        case ProcessRole::SearchHost:
            return L"Search";
        case ProcessRole::AppsFolderHost:
        default:
            return L"AppsFolder";
    }
}

bool IsUnifiedTileUnhideEnabled() {
    if (g_processRole == ProcessRole::StartMenuHost) {
        return g_settings.unhideInStartMenu.load(std::memory_order_acquire);
    }
    if (g_processRole == ProcessRole::SearchHost) {
        return g_settings.unhideInSearch.load(std::memory_order_acquire);
    }
    return false;
}

// ---------------------------------------------------------------------------
// PE + CodeView RSDS Identity & Fast-Load Cache Helpers
// ---------------------------------------------------------------------------

struct ModuleIdentity {
    uint32_t timeDateStamp = 0;
    uint32_t sizeOfImage = 0;
    GUID pdbGuid = {};
    uint32_t pdbAge = 0;
    bool hasPdb = false;
    bool valid = false;
};

struct CodeViewRsdsHeader {
    uint32_t signature;  // 'SDSR' (0x53445352)
    GUID guid;
    uint32_t age;
};

bool ReadModuleIdentity(HMODULE module, ModuleIdentity& out) {
    out = {};
    wh_common::pe::PeImageView view;
    if (!view.Init(module)) {
        return false;
    }

    out.timeDateStamp = view.nt->FileHeader.TimeDateStamp;
    out.sizeOfImage = static_cast<uint32_t>(view.imageSize);
    out.valid = true;

    uint32_t debugRva = 0;
    uint32_t debugSize = 0;
    if (view.GetDataDirectory(IMAGE_DIRECTORY_ENTRY_DEBUG, debugRva, debugSize) &&
        debugSize >= sizeof(IMAGE_DEBUG_DIRECTORY)) {
        const size_t count = debugSize / sizeof(IMAGE_DEBUG_DIRECTORY);
        const auto* dirs =
            reinterpret_cast<const IMAGE_DEBUG_DIRECTORY*>(view.base + debugRva);
        for (size_t i = 0; i < count; ++i) {
            if (dirs[i].Type != IMAGE_DEBUG_TYPE_CODEVIEW ||
                dirs[i].SizeOfData < sizeof(CodeViewRsdsHeader) ||
                dirs[i].AddressOfRawData == 0 ||
                !view.IsRvaInBounds(dirs[i].AddressOfRawData,
                                    sizeof(CodeViewRsdsHeader))) {
                continue;
            }
            const auto* cv = reinterpret_cast<const CodeViewRsdsHeader*>(
                view.base + dirs[i].AddressOfRawData);
            if (cv->signature == 0x53445352u) {
                out.pdbGuid = cv->guid;
                out.pdbAge = cv->age;
                out.hasPdb = true;
                break;
            }
        }
    }

    return true;
}

[[maybe_unused]] bool IdentityMatches(const ModuleIdentity& a,
                     uint32_t timeDateStamp,
                     uint32_t sizeOfImage,
                     const GUID& pdbGuid,
                     uint32_t pdbAge) {
    return a.valid &&
           a.hasPdb &&
           a.timeDateStamp == timeDateStamp &&
           a.sizeOfImage == sizeOfImage &&
           a.pdbAge == pdbAge &&
           std::memcmp(&a.pdbGuid, &pdbGuid, sizeof(GUID)) == 0;
}

void FormatIdentityKey(const ModuleIdentity& id, wchar_t* buf, size_t bufChars) {
    const auto* g = reinterpret_cast<const uint8_t*>(&id.pdbGuid);
    swprintf(
        buf,
        bufChars,
        L"%08X:%08X:%08X%04X%04X%02X%02X%02X%02X%02X%02X%02X%02X:%X",
        id.timeDateStamp,
        id.sizeOfImage,
        static_cast<unsigned>(id.pdbGuid.Data1),
        static_cast<unsigned>(id.pdbGuid.Data2),
        static_cast<unsigned>(id.pdbGuid.Data3),
        static_cast<unsigned>(g[8]),
        static_cast<unsigned>(g[9]),
        static_cast<unsigned>(g[10]),
        static_cast<unsigned>(g[11]),
        static_cast<unsigned>(g[12]),
        static_cast<unsigned>(g[13]),
        static_cast<unsigned>(g[14]),
        static_cast<unsigned>(g[15]),
        id.pdbAge);
}

bool IsExecutableRva(HMODULE module, uint32_t rva) {
    if (rva == 0) {
        return false;
    }
    wh_common::pe::PeImageView view;
    if (!view.Init(module) || !view.IsRvaInBounds(rva, 1)) {
        return false;
    }
    for (WORD i = 0; i < view.numSections; ++i) {
        const auto& sec = view.sections[i];
        const uint32_t start = sec.VirtualAddress;
        const uint32_t size =
            sec.Misc.VirtualSize ? sec.Misc.VirtualSize : sec.SizeOfRawData;
        if (rva >= start && rva < start + size) {
            return (sec.Characteristics & IMAGE_SCN_MEM_EXECUTE) != 0;
        }
    }
    return false;
}

struct SymbolTarget {
    PCWSTR decoratedExact;
    PCWSTR undecoratedSubstring;
    void* hookFn;
    void** origFn;
    bool optional;
    uint32_t resolvedRva;
};

bool TryLoadCachedRvas(PCWSTR cacheKey,
                       HMODULE module,
                       const ModuleIdentity& id,
                       const SymbolTarget* targets,
                       uint32_t* outRvas,
                       size_t count) {
    if (!id.valid || !id.hasPdb || !targets || !outRvas || count == 0) {
        return false;
    }

    wchar_t stored[256] = {};
    const size_t storedLen =
        Wh_GetStringValue(cacheKey, stored, ARRAYSIZE(stored));
    if (storedLen == 0 || storedLen >= ARRAYSIZE(stored)) {
        return false;
    }

    wchar_t expectedPrefix[128] = {};
    FormatIdentityKey(id, expectedPrefix, ARRAYSIZE(expectedPrefix));
    const size_t prefixLen = std::wcslen(expectedPrefix);
    if (std::wcsncmp(stored, expectedPrefix, prefixLen) != 0 ||
        stored[prefixLen] != L'|') {
        return false;
    }

    const wchar_t* cursor = stored + prefixLen + 1;
    for (size_t i = 0; i < count; ++i) {
        wchar_t* endPtr = nullptr;
        const unsigned long val = std::wcstoul(cursor, &endPtr, 16);
        if (endPtr == cursor) {
            return false;
        }
        if (val == 0) {
            if (!targets[i].optional) {
                return false;
            }
        } else if (!IsExecutableRva(module, static_cast<uint32_t>(val))) {
            return false;
        }
        outRvas[i] = static_cast<uint32_t>(val);
        if (i + 1 < count) {
            if (*endPtr != L',') {
                return false;
            }
            cursor = endPtr + 1;
        } else if (*endPtr != L'\0') {
            return false;
        }
    }

    return true;
}

void SaveCachedRvas(PCWSTR cacheKey,
                    const ModuleIdentity& id,
                    const uint32_t* rvas,
                    size_t count) {
    if (!id.valid || !id.hasPdb || !rvas || count == 0) {
        return;
    }

    wchar_t buf[256] = {};
    FormatIdentityKey(id, buf, ARRAYSIZE(buf));
    size_t pos = std::wcslen(buf);
    if (pos + 2 >= ARRAYSIZE(buf)) {
        return;
    }
    buf[pos++] = L'|';
    buf[pos] = L'\0';

    for (size_t i = 0; i < count; ++i) {
        const int written = swprintf(
            buf + pos,
            ARRAYSIZE(buf) - pos,
            i + 1 < count ? L"%X," : L"%X",
            rvas[i]);
        if (written <= 0 || pos + static_cast<size_t>(written) >= ARRAYSIZE(buf)) {
            return;
        }
        pos += static_cast<size_t>(written);
    }

    Wh_SetStringValue(cacheKey, buf);
}

// ---------------------------------------------------------------------------
// Built-in Verified Fast-Load Profiles (Windows 11 10.0.26100.9974 x64)
// ---------------------------------------------------------------------------

#if defined(_M_AMD64) || defined(__x86_64__)
struct AppResolverProfile {
    uint32_t timeDateStamp;
    uint32_t sizeOfImage;
    GUID pdbGuid;
    uint32_t pdbAge;
    uint32_t rvaAddAllPackagedAppsProperties;
    uint32_t rvaIsExcludedFromAppEnumeration;
};

constexpr AppResolverProfile kAppResolverProfiles[] = {
    {
        0x288FAD7Fu,
        0x000C8000u,
        {0xB5E80A8Fu, 0xE224u, 0xCEB0u,
         {0x60u, 0xCDu, 0x23u, 0x42u, 0xA0u, 0x84u, 0x7Fu, 0xAAu}},
        1u,
        0x0004FEF0u,
        0x000630A0u,
    },
};

struct TileDataRepoProfile {
    uint32_t timeDateStamp;
    uint32_t sizeOfImage;
    GUID pdbGuid;
    uint32_t pdbAge;
    uint32_t rvaPutCapabilities;
};

constexpr TileDataRepoProfile kTileDataRepoProfiles[] = {
    {
        0x8892038Fu,
        0x0009D000u,
        {0xBDD9982Au, 0xADC0u, 0xE232u,
         {0x60u, 0x00u, 0x70u, 0xF7u, 0x94u, 0x4Eu, 0xC4u, 0x4Eu}},
        1u,
        0x00017170u,
    },
};

struct StartTileDataProfile {
    uint32_t timeDateStamp;
    uint32_t sizeOfImage;
    GUID pdbGuid;
    uint32_t pdbAge;
    uint32_t rvaPackagedGetIsVisibleInAppList;
    uint32_t rvaWin32GetIsVisibleInAppList;
    uint32_t rvaPutPackagedPrimaryTileFilters;
    uint32_t rvaStateRepoDeserializeCachedHeader;
    uint32_t rvaTileStoreDeserializeCachedHeader;
};

constexpr StartTileDataProfile kStartTileDataProfiles[] = {
    {
        0xD5C758B8u,
        0x0055E000u,
        {0x9062B84Eu, 0x9AD5u, 0xBB41u,
         {0xB0u, 0x5Fu, 0x50u, 0x49u, 0x5Cu, 0xD7u, 0x5Du, 0xC7u}},
        1u,
        0x00013410u,
        0x00014480u,
        0x0013E780u,
        0x003A65A0u,
        0x0013D8F0u,
    },
};
#endif

// ---------------------------------------------------------------------------
// Generic Symbol Resolution Helper (captures exact in-module RVAs for cache)
// ---------------------------------------------------------------------------

bool ContainsSubstring(PCWSTR haystack, PCWSTR needle) {
    return haystack && needle && std::wcsstr(haystack, needle) != nullptr;
}

bool ResolveSymbolsByPdb(HMODULE module,
                         SymbolTarget* targets,
                         size_t count) {
    WH_FIND_SYMBOL_OPTIONS options = {};
    options.optionsSize = sizeof(options);
    options.symbolServer = nullptr;
    options.noUndecoratedSymbols = FALSE;

    WH_FIND_SYMBOL data = {};
    HANDLE search = Wh_FindFirstSymbol(module, &options, &data);
    if (!search) {
        return false;
    }

    std::vector<uint32_t> fallbackRvas(count, 0);
    const uintptr_t base = reinterpret_cast<uintptr_t>(module);
    do {
        const PCWSTR undec = data.symbol;
        const PCWSTR dec = data.symbolDecorated;
        if (ContainsSubstring(undec, L"[thunk]") ||
            ContainsSubstring(undec, L"adjustor") ||
            ContainsSubstring(undec, L"::`1'::") ||
            ContainsSubstring(undec, L"dtor$") ||
            ContainsSubstring(undec, L"catch$") ||
            ContainsSubstring(undec, L"<lambda") ||
            ContainsSubstring(dec, L"?dtor$") ||
            ContainsSubstring(dec, L"?catch$") ||
            ContainsSubstring(dec, L"??_E") ||
            ContainsSubstring(dec, L"??_G")) {
            continue;
        }
        const uintptr_t addr = reinterpret_cast<uintptr_t>(data.address);
        if (addr <= base) {
            continue;
        }
        const uint32_t rva = static_cast<uint32_t>(addr - base);

        for (size_t i = 0; i < count; ++i) {
            if (targets[i].resolvedRva != 0) {
                continue;
            }
            const bool decMatch =
                targets[i].decoratedExact && dec &&
                std::wcscmp(dec, targets[i].decoratedExact) == 0;
            if (decMatch) {
                if (IsExecutableRva(module, rva)) {
                    targets[i].resolvedRva = rva;
                }
                continue;
            }
            if (fallbackRvas[i] == 0) {
                const bool undecMatch =
                    targets[i].undecoratedSubstring && undec &&
                    ContainsSubstring(undec, targets[i].undecoratedSubstring);
                if (undecMatch && IsExecutableRva(module, rva)) {
                    fallbackRvas[i] = rva;
                }
            }
        }
    } while (Wh_FindNextSymbol(search, &data));

    Wh_FindCloseSymbol(search);

    for (size_t i = 0; i < count; ++i) {
        if (targets[i].resolvedRva == 0 && fallbackRvas[i] != 0) {
            targets[i].resolvedRva = fallbackRvas[i];
        }
        if (!targets[i].optional && targets[i].resolvedRva == 0) {
            return false;
        }
    }
    return true;
}

bool InstallHooksFromRvas(HMODULE module,
                          SymbolTarget* targets,
                          size_t count) {
    const uintptr_t base = reinterpret_cast<uintptr_t>(module);
    for (size_t i = 0; i < count; ++i) {
        if (targets[i].resolvedRva == 0) {
            if (!targets[i].optional) {
                return false;
            }
            continue;
        }
        void* addr = reinterpret_cast<void*>(base + targets[i].resolvedRva);
        if (!Wh_SetFunctionHook(addr, targets[i].hookFn, targets[i].origFn)) {
            ModLog(L"Wh_SetFunctionHook failed at RVA 0x%08X", targets[i].resolvedRva);
            if (!targets[i].optional) {
                return false;
            }
        }
    }
    return true;
}

// ---------------------------------------------------------------------------
// Hook Implementations
// ---------------------------------------------------------------------------

using AddAllPackagedAppsProperties_t = HRESULT(WINAPI*)(void* objectCollection);
using IsExcludedFromAppEnumeration_t = bool(STDMETHODCALLTYPE*)(void* self);
using TileQueryFilter_put_Capabilities_t =
    HRESULT(STDMETHODCALLTYPE*)(void* self, uint32_t capabilities);
using UnifiedTile_get_IsVisibleInAppList_t =
    HRESULT(STDMETHODCALLTYPE*)(void* self, uint8_t* isVisible);
using UnifiedTileManagerOptions_put_PackagedPrimaryTileFilters_t =
    HRESULT(STDMETHODCALLTYPE*)(void* self, uint32_t filters);
#if defined(_M_AMD64) || defined(__x86_64__)
using Transformer_DeserializeCachedHeader_t = HRESULT(STDMETHODCALLTYPE*)(
    void* self,
    const GUID* guid1,
    const GUID* guid2,
    void** dataUniquePtr,
    size_t dataSize);
#endif

// WindowsInternal::Shell::UnifiedTile::IPackagedAppTileInfo
// Verified from StartTileData.dll!FillArrayWithIid<IPackagedAppTileInfo>
constexpr GUID kIidIPackagedAppTileInfo = {
    0xCC78193Au,
    0x77BCu,
    0x4E50u,
    {0xB4u, 0x8Au, 0x0Eu, 0xA6u, 0x6Bu, 0xB5u, 0x1Fu, 0xD3u}};
constexpr uint32_t kPackagedTileFilterAll = 0x0Fu;

AddAllPackagedAppsProperties_t AddAllPackagedAppsProperties_Original = nullptr;
IsExcludedFromAppEnumeration_t IsExcludedFromAppEnumeration_Original = nullptr;
TileQueryFilter_put_Capabilities_t TileQueryFilter_put_Capabilities_Original =
    nullptr;
UnifiedTile_get_IsVisibleInAppList_t
    PackagedUnifiedTile_get_IsVisibleInAppList_Original = nullptr;
UnifiedTile_get_IsVisibleInAppList_t
    Win32UnifiedTile_get_IsVisibleInAppList_Original = nullptr;
UnifiedTileManagerOptions_put_PackagedPrimaryTileFilters_t
    UnifiedTileManagerOptions_put_PackagedPrimaryTileFilters_Original = nullptr;
#if defined(_M_AMD64) || defined(__x86_64__)
Transformer_DeserializeCachedHeader_t
    StateRepositoryTransformer_DeserializeCachedHeader_Original = nullptr;
Transformer_DeserializeCachedHeader_t
    TileStoreTransformer_DeserializeCachedHeader_Original = nullptr;
#endif

HRESULT WINAPI AddAllPackagedAppsProperties_Hook(void* objectCollection) {
    wh_common::ActiveHookGuard drainGuard(g_hookDrain);
    if (drainGuard.IsUnloading()) {
        return AddAllPackagedAppsProperties_Original(objectCollection);
    }

    struct ScopedEnumCounter {
        ScopedEnumCounter() {
            ++t_inAppsFolderEnum;
        }
        ~ScopedEnumCounter() {
            --t_inAppsFolderEnum;
        }
    } enumScope;

    return AddAllPackagedAppsProperties_Original(objectCollection);
}

bool STDMETHODCALLTYPE IsExcludedFromAppEnumeration_Hook(void* self) {
    wh_common::ActiveHookGuard drainGuard(g_hookDrain);
    if (drainGuard.IsUnloading()) {
        return IsExcludedFromAppEnumeration_Original(self);
    }

    const bool orig = IsExcludedFromAppEnumeration_Original(self);
    const bool roleAllowed =
        (g_processRole != ProcessRole::SearchHost) ||
        g_settings.unhideInSearch.load(std::memory_order_acquire);
    if (orig && roleAllowed &&
        g_settings.unhideWin32Apps.load(std::memory_order_acquire)) {
        const uint32_t n =
            g_win32InterceptCount.fetch_add(1, std::memory_order_relaxed) + 1;
        if (n <= 5 || (n % 50) == 0) {
            ModLog(L"[%s] Unhid excluded Win32 shortcut (count=%u)",
                   ProcessRoleName(g_processRole), n);
        }
        return false;
    }
    return orig;
}

HRESULT STDMETHODCALLTYPE TileQueryFilter_put_Capabilities_Hook(
    void* self,
    uint32_t capabilities) {
    wh_common::ActiveHookGuard drainGuard(g_hookDrain);
    if (drainGuard.IsUnloading()) {
        return TileQueryFilter_put_Capabilities_Original(self, capabilities);
    }

    const bool shouldUnhide =
        g_settings.unhidePackagedApps.load(std::memory_order_acquire) &&
        (((g_processRole == ProcessRole::AppsFolderHost) &&
          (t_inAppsFolderEnum > 0)) ||
         IsUnifiedTileUnhideEnabled());

    if (shouldUnhide && (capabilities & kTileCapabilityVisibleInAppList) != 0) {
        const uint32_t patched = capabilities & ~kTileCapabilityVisibleInAppList;
        const uint32_t n =
            g_putCapsInterceptCount.fetch_add(1, std::memory_order_relaxed) + 1;
        if (n <= 5 || (n % 25) == 0) {
            ModLog(
                L"[%s] TileQueryFilter::put_Capabilities(0x%X -> 0x%X) (count=%u)",
                ProcessRoleName(g_processRole),
                capabilities,
                patched,
                n);
        }
        capabilities = patched;
    }

    return TileQueryFilter_put_Capabilities_Original(self, capabilities);
}

bool IsSecondaryPackagedTile(void* tileInterface) {
    if (!tileInterface) {
        return false;
    }

    IUnknown* unk = static_cast<IUnknown*>(tileInterface);
    void* rawPackagedInfo = nullptr;
    if (FAILED(unk->QueryInterface(kIidIPackagedAppTileInfo,
                                   &rawPackagedInfo)) ||
        !rawPackagedInfo) {
        return false;
    }

    using GetIsSecondaryTile_t = HRESULT(STDMETHODCALLTYPE*)(void*, uint8_t*);
    void** vtable = *reinterpret_cast<void***>(rawPackagedInfo);
    uint8_t isSecondary = 0;
    const HRESULT hr =
        reinterpret_cast<GetIsSecondaryTile_t>(vtable[8])(rawPackagedInfo,
                                                          &isSecondary);
    static_cast<IUnknown*>(rawPackagedInfo)->Release();
    return SUCCEEDED(hr) && isSecondary != 0;
}

HRESULT STDMETHODCALLTYPE PackagedUnifiedTile_get_IsVisibleInAppList_Hook(
    void* self,
    uint8_t* isVisible) {
    wh_common::ActiveHookGuard drainGuard(g_hookDrain);
    if (drainGuard.IsUnloading()) {
        return PackagedUnifiedTile_get_IsVisibleInAppList_Original(self,
                                                                   isVisible);
    }

    const HRESULT hr =
        PackagedUnifiedTile_get_IsVisibleInAppList_Original(self, isVisible);
    if (SUCCEEDED(hr) && isVisible && *isVisible == 0 &&
        g_settings.unhidePackagedApps.load(std::memory_order_acquire) &&
        IsUnifiedTileUnhideEnabled()) {
        const bool includeSecondary =
            g_settings.unhideSecondaryTiles.load(std::memory_order_acquire);
        if (includeSecondary || !IsSecondaryPackagedTile(self)) {
            *isVisible = 1;
            const uint32_t n = g_startTileInterceptCount.fetch_add(
                                   1, std::memory_order_relaxed) +
                               1;
            if (n <= 5 || (n % 100) == 0) {
                ModLog(L"[%s] PackagedUnifiedTile unhid (count=%u)",
                       ProcessRoleName(g_processRole), n);
            }
        }
    }
    return hr;
}

HRESULT STDMETHODCALLTYPE
UnifiedTileManagerOptions_put_PackagedPrimaryTileFilters_Hook(
    void* self,
    uint32_t filters) {
    wh_common::ActiveHookGuard drainGuard(g_hookDrain);
    if (drainGuard.IsUnloading()) {
        return UnifiedTileManagerOptions_put_PackagedPrimaryTileFilters_Original(
            self, filters);
    }

    if (g_settings.unhidePackagedApps.load(std::memory_order_acquire) &&
        IsUnifiedTileUnhideEnabled() &&
        filters != 0 && filters != kPackagedTileFilterAll) {
        ModLog(
            L"[%s] UnifiedTileManagerOptions::put_PackagedPrimaryTileFilters(0x%X -> 0x%X)",
            ProcessRoleName(g_processRole),
            filters,
            kPackagedTileFilterAll);
        filters = kPackagedTileFilterAll;
    }

    return UnifiedTileManagerOptions_put_PackagedPrimaryTileFilters_Original(
        self, filters);
}

#if defined(_M_AMD64) || defined(__x86_64__)
HRESULT STDMETHODCALLTYPE DeserializeCachedHeaderCommon(
    PCWSTR tag,
    Transformer_DeserializeCachedHeader_t original,
    void* self,
    const GUID* guid1,
    const GUID* guid2,
    void** dataUniquePtr,
    size_t dataSize) {
    wh_common::ActiveHookGuard drainGuard(g_hookDrain);
    if (!drainGuard.IsUnloading() &&
        g_settings.unhidePackagedApps.load(std::memory_order_acquire) &&
        IsUnifiedTileUnhideEnabled() &&
        dataSize == 16 && dataUniquePtr && *dataUniquePtr) {
        auto* cachedRevision = reinterpret_cast<int64_t*>(
            static_cast<uint8_t*>(*dataUniquePtr) + 8);
        if (*cachedRevision >= 0 &&
            !g_didInitialRevisionReset.exchange(true,
                                                std::memory_order_acq_rel)) {
            ModLog(L"[%s] %s::DeserializeCachedHeader(rev %I64d -> -1)",
                   ProcessRoleName(g_processRole), tag,
                   static_cast<long long>(*cachedRevision));
            *cachedRevision = -1;
        }
    }
    return original(self, guid1, guid2, dataUniquePtr, dataSize);
}

HRESULT STDMETHODCALLTYPE
StateRepositoryTransformer_DeserializeCachedHeader_Hook(
    void* self,
    const GUID* guid1,
    const GUID* guid2,
    void** dataUniquePtr,
    size_t dataSize) {
    return DeserializeCachedHeaderCommon(
        L"StateRepositoryTransformer",
        StateRepositoryTransformer_DeserializeCachedHeader_Original, self,
        guid1, guid2, dataUniquePtr, dataSize);
}

HRESULT STDMETHODCALLTYPE TileStoreTransformer_DeserializeCachedHeader_Hook(
    void* self,
    const GUID* guid1,
    const GUID* guid2,
    void** dataUniquePtr,
    size_t dataSize) {
    return DeserializeCachedHeaderCommon(
        L"TileStoreTransformer",
        TileStoreTransformer_DeserializeCachedHeader_Original, self, guid1,
        guid2, dataUniquePtr, dataSize);
}
#endif

HRESULT STDMETHODCALLTYPE Win32UnifiedTile_get_IsVisibleInAppList_Hook(
    void* self,
    uint8_t* isVisible) {
    wh_common::ActiveHookGuard drainGuard(g_hookDrain);
    if (drainGuard.IsUnloading()) {
        return Win32UnifiedTile_get_IsVisibleInAppList_Original(self,
                                                                isVisible);
    }

    const HRESULT hr =
        Win32UnifiedTile_get_IsVisibleInAppList_Original(self, isVisible);
    if (SUCCEEDED(hr) && isVisible && *isVisible == 0 &&
        g_settings.unhideWin32Apps.load(std::memory_order_acquire) &&
        IsUnifiedTileUnhideEnabled()) {
        *isVisible = 1;
        const uint32_t n =
            g_startTileInterceptCount.fetch_add(1, std::memory_order_relaxed) +
            1;
        if (n <= 5 || (n % 100) == 0) {
            ModLog(L"[%s] Win32UnifiedTile unhid (count=%u)",
                   ProcessRoleName(g_processRole), n);
        }
    }
    return hr;
}

// ---------------------------------------------------------------------------
// Module Loading & 3-Tier Fast-Load Hook Installation
// ---------------------------------------------------------------------------

HMODULE EnsureSystemModule(PCWSTR dllName, HMODULE& outOwnedHandle) {
    HMODULE mod = GetModuleHandleW(dllName);
    if (mod) {
        return mod;
    }
    mod = LoadLibraryExW(dllName, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (mod) {
        outOwnedHandle = mod;
    }
    return mod;
}

bool HookAppResolver() {
    HMODULE mod = EnsureSystemModule(L"appresolver.dll", g_loadedAppResolver);
    if (!mod) {
        ModLog(L"Failed to load appresolver.dll (err=%lu)", GetLastError());
        return false;
    }

    ModuleIdentity id;
    ReadModuleIdentity(mod, id);

    SymbolTarget targets[] = {
        {
            L"?AddAllPackagedAppsProperties@TileStoreAppsFolder@@YAJPEAUIObjectCollection@@@Z",
            L"TileStoreAppsFolder::AddAllPackagedAppsProperties(",
            reinterpret_cast<void*>(AddAllPackagedAppsProperties_Hook),
            reinterpret_cast<void**>(&AddAllPackagedAppsProperties_Original),
            false,
            0,
        },
        {
            L"?IsExcludedFromAppEnumeration@CShortcutInfo@@UEAA_NXZ",
            L"CShortcutInfo::IsExcludedFromAppEnumeration(",
            reinterpret_cast<void*>(IsExcludedFromAppEnumeration_Hook),
            reinterpret_cast<void**>(&IsExcludedFromAppEnumeration_Original),
            true,
            0,
        },
    };

#if defined(_M_AMD64) || defined(__x86_64__)
    constexpr PCWSTR kCacheKey = L"cache_appresolver_x64";
    for (const auto& p : kAppResolverProfiles) {
        if (IdentityMatches(id, p.timeDateStamp, p.sizeOfImage, p.pdbGuid,
                            p.pdbAge)) {
            targets[0].resolvedRva = p.rvaAddAllPackagedAppsProperties;
            targets[1].resolvedRva = p.rvaIsExcludedFromAppEnumeration;
            ModLog(L"appresolver.dll matched built-in fast-load profile");
            return InstallHooksFromRvas(mod, targets, ARRAYSIZE(targets));
        }
    }
#elif defined(_M_ARM64) || defined(__aarch64__)
    constexpr PCWSTR kCacheKey = L"cache_appresolver_arm64";
#else
    constexpr PCWSTR kCacheKey = L"cache_appresolver_x86";
#endif

    uint32_t cached[ARRAYSIZE(targets)] = {};
    if (TryLoadCachedRvas(kCacheKey, mod, id, targets, cached,
                          ARRAYSIZE(cached))) {
        for (size_t i = 0; i < ARRAYSIZE(targets); ++i) {
            targets[i].resolvedRva = cached[i];
        }
        ModLog(L"appresolver.dll matched persistent offset cache");
        return InstallHooksFromRvas(mod, targets, ARRAYSIZE(targets));
    }

    ModLog(L"appresolver.dll resolving via public symbols (will cache RVAs)");
    if (!ResolveSymbolsByPdb(mod, targets, ARRAYSIZE(targets))) {
        ModLog(L"appresolver.dll symbol resolution failed");
        return false;
    }

    const uint32_t toSave[] = {
        targets[0].resolvedRva,
        targets[1].resolvedRva,
    };
    SaveCachedRvas(kCacheKey, id, toSave, ARRAYSIZE(toSave));

    return InstallHooksFromRvas(mod, targets, ARRAYSIZE(targets));
}

bool HookTileDataRepository() {
    HMODULE mod =
        EnsureSystemModule(L"tiledatarepository.dll", g_loadedTileDataRepo);
    if (!mod) {
        ModLog(L"Failed to load tiledatarepository.dll (err=%lu)",
               GetLastError());
        return false;
    }

    ModuleIdentity id;
    ReadModuleIdentity(mod, id);

    SymbolTarget targets[] = {
        {
            L"?put_Capabilities@TileQueryFilter@Tiles@Internal@Windows@@UEAAJW4TileCapabilities@234@@Z",
            L"TileQueryFilter::put_Capabilities(",
            reinterpret_cast<void*>(TileQueryFilter_put_Capabilities_Hook),
            reinterpret_cast<void**>(&TileQueryFilter_put_Capabilities_Original),
            false,
            0,
        },
    };

#if defined(_M_AMD64) || defined(__x86_64__)
    constexpr PCWSTR kCacheKey = L"cache_tiledatarepository_x64";
    for (const auto& p : kTileDataRepoProfiles) {
        if (IdentityMatches(id, p.timeDateStamp, p.sizeOfImage, p.pdbGuid,
                            p.pdbAge)) {
            targets[0].resolvedRva = p.rvaPutCapabilities;
            ModLog(L"tiledatarepository.dll matched built-in fast-load profile");
            return InstallHooksFromRvas(mod, targets, ARRAYSIZE(targets));
        }
    }
#elif defined(_M_ARM64) || defined(__aarch64__)
    constexpr PCWSTR kCacheKey = L"cache_tiledatarepository_arm64";
#else
    constexpr PCWSTR kCacheKey = L"cache_tiledatarepository_x86";
#endif

    uint32_t cached[ARRAYSIZE(targets)] = {};
    if (TryLoadCachedRvas(kCacheKey, mod, id, targets, cached,
                          ARRAYSIZE(cached))) {
        targets[0].resolvedRva = cached[0];
        ModLog(L"tiledatarepository.dll matched persistent offset cache");
        return InstallHooksFromRvas(mod, targets, ARRAYSIZE(targets));
    }

    ModLog(
        L"tiledatarepository.dll resolving via public symbols (will cache RVAs)");
    if (!ResolveSymbolsByPdb(mod, targets, ARRAYSIZE(targets))) {
        ModLog(L"tiledatarepository.dll symbol resolution failed");
        return false;
    }

    if (targets[0].resolvedRva) {
        const uint32_t toSave[] = {targets[0].resolvedRva};
        SaveCachedRvas(kCacheKey, id, toSave, ARRAYSIZE(toSave));
    }

    return InstallHooksFromRvas(mod, targets, ARRAYSIZE(targets));
}

bool HookStartTileData() {
    HMODULE mod =
        EnsureSystemModule(L"starttiledata.dll", g_loadedStartTileData);
    if (!mod) {
        ModLog(L"Failed to load starttiledata.dll (err=%lu)", GetLastError());
        return false;
    }

    ModuleIdentity id;
    ReadModuleIdentity(mod, id);

    SymbolTarget targets[] = {
        {
            L"?get_IsVisibleInAppList@PackagedUnifiedTile@UnifiedTile@Shell@WindowsInternal@@UEAAJPEAE@Z",
            L"PackagedUnifiedTile::get_IsVisibleInAppList(",
            reinterpret_cast<void*>(
                PackagedUnifiedTile_get_IsVisibleInAppList_Hook),
            reinterpret_cast<void**>(
                &PackagedUnifiedTile_get_IsVisibleInAppList_Original),
            false,
            0,
        },
        {
            L"?get_IsVisibleInAppList@Win32UnifiedTile@UnifiedTile@Shell@WindowsInternal@@UEAAJPEAE@Z",
            L"Win32UnifiedTile::get_IsVisibleInAppList(",
            reinterpret_cast<void*>(
                Win32UnifiedTile_get_IsVisibleInAppList_Hook),
            reinterpret_cast<void**>(
                &Win32UnifiedTile_get_IsVisibleInAppList_Original),
            true,
            0,
        },
        {
            L"?put_PackagedPrimaryTileFilters@UnifiedTileManagerOptions@UnifiedTile@Shell@WindowsInternal@@UEAAJW4PackagedTileEnumerationFilters@234@@Z",
            L"UnifiedTileManagerOptions::put_PackagedPrimaryTileFilters(",
            reinterpret_cast<void*>(
                UnifiedTileManagerOptions_put_PackagedPrimaryTileFilters_Hook),
            reinterpret_cast<void**>(
                &UnifiedTileManagerOptions_put_PackagedPrimaryTileFilters_Original),
            true,
            0,
        },
#if defined(_M_AMD64) || defined(__x86_64__)
        {
            L"?DeserializeCachedHeader@StateRepositoryTransformer@DataStoreCache@@UEAAJU_GUID@@0V?$unique_ptr@$$BY0A@EU?$default_delete@$$BY0A@E@std@@@std@@_K@Z",
            L"StateRepositoryTransformer::DeserializeCachedHeader(",
            reinterpret_cast<void*>(
                StateRepositoryTransformer_DeserializeCachedHeader_Hook),
            reinterpret_cast<void**>(
                &StateRepositoryTransformer_DeserializeCachedHeader_Original),
            true,
            0,
        },
        {
            L"?DeserializeCachedHeader@TileStoreTransformer@DataStoreCache@@UEAAJU_GUID@@0V?$unique_ptr@$$BY0A@EU?$default_delete@$$BY0A@E@std@@@std@@_K@Z",
            L"TileStoreTransformer::DeserializeCachedHeader(",
            reinterpret_cast<void*>(
                TileStoreTransformer_DeserializeCachedHeader_Hook),
            reinterpret_cast<void**>(
                &TileStoreTransformer_DeserializeCachedHeader_Original),
            true,
            0,
        },
#endif
    };

#if defined(_M_AMD64) || defined(__x86_64__)
    constexpr PCWSTR kCacheKey = L"cache_starttiledata_v3_x64";
    for (const auto& p : kStartTileDataProfiles) {
        if (IdentityMatches(id, p.timeDateStamp, p.sizeOfImage, p.pdbGuid,
                            p.pdbAge)) {
            targets[0].resolvedRva = p.rvaPackagedGetIsVisibleInAppList;
            targets[1].resolvedRva = p.rvaWin32GetIsVisibleInAppList;
            targets[2].resolvedRva = p.rvaPutPackagedPrimaryTileFilters;
            targets[3].resolvedRva = p.rvaStateRepoDeserializeCachedHeader;
            targets[4].resolvedRva = p.rvaTileStoreDeserializeCachedHeader;
            ModLog(L"starttiledata.dll matched built-in fast-load profile");
            return InstallHooksFromRvas(mod, targets, ARRAYSIZE(targets));
        }
    }
#elif defined(_M_ARM64) || defined(__aarch64__)
    constexpr PCWSTR kCacheKey = L"cache_starttiledata_v3_arm64";
#else
    constexpr PCWSTR kCacheKey = L"cache_starttiledata_v3_x86";
#endif

    uint32_t cached[ARRAYSIZE(targets)] = {};
    if (TryLoadCachedRvas(kCacheKey, mod, id, targets, cached,
                          ARRAYSIZE(cached))) {
        for (size_t i = 0; i < ARRAYSIZE(targets); ++i) {
            targets[i].resolvedRva = cached[i];
        }
        ModLog(L"starttiledata.dll matched persistent offset cache");
        return InstallHooksFromRvas(mod, targets, ARRAYSIZE(targets));
    }

    ModLog(L"starttiledata.dll resolving via public symbols (will cache RVAs)");
    if (!ResolveSymbolsByPdb(mod, targets, ARRAYSIZE(targets))) {
        ModLog(L"starttiledata.dll symbol resolution failed");
        return false;
    }

    uint32_t toSave[ARRAYSIZE(targets)] = {};
    for (size_t i = 0; i < ARRAYSIZE(targets); ++i) {
        toSave[i] = targets[i].resolvedRva;
    }
    SaveCachedRvas(kCacheKey, id, toSave, ARRAYSIZE(toSave));

    return InstallHooksFromRvas(mod, targets, ARRAYSIZE(targets));
}

}  // namespace

// ---------------------------------------------------------------------------
// Windhawk Lifecycle
// ---------------------------------------------------------------------------

BOOL Wh_ModInit() {
    LoadFileLoggerSettings();
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModInit: file logging active");

    g_hookDrain.Reset();
    g_putCapsInterceptCount.store(0, std::memory_order_release);
    g_startTileInterceptCount.store(0, std::memory_order_release);
    g_win32InterceptCount.store(0, std::memory_order_release);
    g_didInitialRevisionReset.store(false, std::memory_order_release);

    LoadModSettings();
    g_processRole = DetectProcessRole();

    ModLog(L"Init v2.1.0 (role=%s, packaged=%d, win32=%d, startMenu=%d, search=%d, secondary=%d)",
           ProcessRoleName(g_processRole),
           g_settings.unhidePackagedApps.load(std::memory_order_acquire) ? 1 : 0,
           g_settings.unhideWin32Apps.load(std::memory_order_acquire) ? 1 : 0,
           g_settings.unhideInStartMenu.load(std::memory_order_acquire) ? 1 : 0,
           g_settings.unhideInSearch.load(std::memory_order_acquire) ? 1 : 0,
           g_settings.unhideSecondaryTiles.load(std::memory_order_acquire) ? 1 : 0);

    bool ok = false;
    if (g_processRole == ProcessRole::StartMenuHost) {
        const bool tileRepoOk = HookTileDataRepository();
        const bool startTileOk = HookStartTileData();
        ok = tileRepoOk || startTileOk;
        ModLog(L"StartMenuExperienceHost hooks ready (tileRepo=%d, startTile=%d)",
               tileRepoOk ? 1 : 0,
               startTileOk ? 1 : 0);
    } else if (g_processRole == ProcessRole::SearchHost) {
        const bool appResolverOk = HookAppResolver();
        const bool tileRepoOk = HookTileDataRepository();
        const bool startTileOk = HookStartTileData();
        ok = appResolverOk || tileRepoOk || startTileOk;
        ModLog(L"Search host hooks ready (appResolver=%d, tileRepo=%d, startTile=%d)",
               appResolverOk ? 1 : 0,
               tileRepoOk ? 1 : 0,
               startTileOk ? 1 : 0);
    } else {
        const bool appResolverOk = HookAppResolver();
        const bool tileRepoOk = HookTileDataRepository();
        ok = appResolverOk && tileRepoOk;
        ModLog(L"AppsFolder hooks ready (appResolver=%d, tileRepo=%d)",
               appResolverOk ? 1 : 0,
               tileRepoOk ? 1 : 0);
    }

    if (!ok) {
        ModLog(L"Required hook installation failed; aborting init");
        if (g_loadedStartTileData) {
            FreeLibrary(g_loadedStartTileData);
            g_loadedStartTileData = nullptr;
        }
        if (g_loadedTileDataRepo) {
            FreeLibrary(g_loadedTileDataRepo);
            g_loadedTileDataRepo = nullptr;
        }
        if (g_loadedAppResolver) {
            FreeLibrary(g_loadedAppResolver);
            g_loadedAppResolver = nullptr;
        }
        return FALSE;
    }

    return TRUE;
}

void Wh_ModBeforeUninit() {
    g_hookDrain.BeginUnloading();
}

void Wh_ModSettingsChanged() {
    LoadFileLoggerSettings();
    LoadModSettings();
    ModLog(L"Settings reloaded (packaged=%d, win32=%d, startMenu=%d, search=%d, secondary=%d)",
           g_settings.unhidePackagedApps.load(std::memory_order_acquire) ? 1 : 0,
           g_settings.unhideWin32Apps.load(std::memory_order_acquire) ? 1 : 0,
           g_settings.unhideInStartMenu.load(std::memory_order_acquire) ? 1 : 0,
           g_settings.unhideInSearch.load(std::memory_order_acquire) ? 1 : 0,
           g_settings.unhideSecondaryTiles.load(std::memory_order_acquire) ? 1 : 0);
}

void Wh_ModUninit() {
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModUninit");
    g_hookDrain.BeginUnloading();

    const bool drained =
        g_hookDrain.DrainAndPin(L"Uninit") && !g_hookDrain.IsModulePinned();

    if (drained) {
        if (g_loadedStartTileData) {
            FreeLibrary(g_loadedStartTileData);
            g_loadedStartTileData = nullptr;
        }
        if (g_loadedTileDataRepo) {
            FreeLibrary(g_loadedTileDataRepo);
            g_loadedTileDataRepo = nullptr;
        }
        if (g_loadedAppResolver) {
            FreeLibrary(g_loadedAppResolver);
            g_loadedAppResolver = nullptr;
        }
        ModLog(L"Uninit complete");
    } else {
        ModLog(L"Uninit: pinned module while active hook calls remain");
    }
}
