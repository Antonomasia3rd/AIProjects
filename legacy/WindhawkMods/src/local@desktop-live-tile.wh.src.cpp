// ==WindhawkMod==
// @id              desktop-live-tile
// @name            Windows 8/8.1 Desktop Tile
// @description     Adds a native fileless Windows 8/8.1 Desktop tile with live wallpaper to the Windows 10 Start menu
// @version         0.2.0
// @author          Antonomasia
// @github          https://github.com/Antonomasia3rd
// @include         explorer.exe
// @include         StartMenuExperienceHost.exe
// @architecture    x86-64
// @compilerOptions -ladvapi32 -lgdi32 -lole32 -loleaut32 -lruntimeobject -luser32 -lwindowscodecs
// @license         MIT
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# Windows 8/8.1 Desktop Tile

Brings back Windows 8 / 8.1's native live-wallpaper **Desktop** tile inside the
Windows 10 Start menu (native Windows 10, or Windows 11 with ExplorerPatcher's
Windows 10 Start menu) — with **no** `.lnk` shortcut, **no** loose AppX package
registration, **no** Developer Mode requirement, and **no** WNS / `wpncore.dll`
Live Tile dependency.

## How it works

- **`StartMenuExperienceHost.exe` (`StartUI_.dll` / `StartUI.dll`):** Hooks
  Start's native `TileGroupViewModel` / `TileViewModel` and `AllAppsViewModel`
  pipelines to inject an in-memory synthetic **Desktop** tile into your chosen
  Start tile group (or first group) and a first-class **Desktop** entry into
  the **All Apps** list, intercepts clicks to dismiss Start (or toggle desktop)
  cleanly via `explorer.exe`, and paints your live desktop wallpaper onto both
  the pinned tile and the All Apps icon.
- **`explorer.exe`:** Publishes your active desktop wallpaper (via
  `IDesktopWallpaper` + WIC) into an AppContainer-readable shared memory buffer
  and handles the native dismiss-Start / show-desktop signal from Start.

## Notes

- After enabling the mod for the first time, restart `StartMenuExperienceHost.exe`
  (or sign out and back in) so the synthetic tile is injected when Start builds
  its tile groups.
- If `StartUI` symbols are unavailable on an unsupported build (or if **Inject
  native synthetic Desktop tile** is turned off), the live-wallpaper renderer
  still works as a fallback on any pinned tile matching **Tile name**.
- Hot-unload cleanly removes the injected wallpaper overlay from Start.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- injectSyntheticTile: true
  $name: Inject native synthetic Desktop tile
  $description: >-
    Injects a fileless synthetic Desktop tile directly into StartUI's tile
    group model (no .lnk shortcut or AppX package required). Restart
    StartMenuExperienceHost.exe after toggling.
- showInAllApps: true
  $name: Show Desktop in All Apps list
  $description: >-
    Injects a native fileless Desktop app entry alphabetically into Start's
    All Apps list with a live wallpaper icon and click-to-Desktop action.
    Restart StartMenuExperienceHost.exe after toggling.
- targetGroupName: ""
  $name: Target tile group name
  $description: >-
    Optional Start tile group name (for example, Essential Utilities) to place
    the pinned Desktop tile in. Leave blank to use the first group.
- tileName: Desktop
  $name: Tile name
  $description: >-
    Display label for the Desktop tile (also used to match a pinned tile if
    synthetic injection is disabled).
- tileSize: wide
  $name: Tile size
  $description: Initial size of the synthetic Desktop tile in Start grid units.
  $options:
  - wide: Wide (4x2, Windows 8/8.1 default)
  - medium: Medium (2x2)
  - small: Small (1x1)
  - large: Large (4x4)
- tileColumn: 0
  $name: Preferred column
  $description: Preferred 0-based grid column in the first Start group.
- tileRow: 0
  $name: Preferred row
  $description: Preferred 0-based grid row in the first Start group.
- clickAction: dismissStart
  $name: Click action
  $description: Action when clicking the synthetic Desktop tile.
  $options:
  - dismissStart: Dismiss Start to Desktop (Windows 8/8.1 behavior)
  - toggleDesktop: Toggle Show Desktop (Win+D)
- showLabel: true
  $name: Show bottom-left tile label
  $description: >-
    Draws the Windows 8/8.1-style white tile label over a subtle bottom scrim
    on top of the wallpaper.
- stretchMode: uniformToFill
  $name: Wallpaper fit mode
  $description: How the desktop wallpaper fills the Start tile surface.
  $options:
  - uniformToFill: Fill (crop to fill tile, like Windows 8.1)
  - uniform: Fit (preserve full wallpaper)
  - fill: Stretch
- slideshowPollSeconds: 5
  $name: Slideshow poll interval (seconds)
  $description: >-
    Fallback interval for checking wallpaper slideshow changes in explorer.exe
    (0 disables polling and relies only on WM_SETTINGCHANGE).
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

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX

// @include-dep "dependencies/WindhawkCommon/wh_hook_drain.h"
// @include-dep "dependencies/WindhawkCommon/wh_file_log.h"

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

#include <unknwn.h>
#include <sddl.h>
#include <shobjidl.h>
#include <wincodec.h>
#include <robuffer.h>
#include <winstring.h>

#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <cwctype>
#include <memory>
#include <mutex>
#include <new>
#include <string>
#include <vector>

#undef GetCurrentTime
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Storage.Streams.h>
#include <winrt/Windows.UI.h>
#include <winrt/Windows.UI.Xaml.h>
#include <winrt/Windows.UI.Xaml.Automation.h>
#include <winrt/Windows.UI.Xaml.Controls.h>
#include <winrt/Windows.UI.Xaml.Controls.Primitives.h>
#include <winrt/Windows.UI.Xaml.Input.h>
#include <winrt/Windows.UI.Xaml.Media.h>
#include <winrt/Windows.UI.Xaml.Media.Imaging.h>
#include <winrt/Windows.UI.Xaml.Shapes.h>

namespace {

using namespace winrt;
using namespace winrt::Windows::Foundation;
using namespace winrt::Windows::UI::Xaml;

constexpr wchar_t kOverlayName[] = L"WindhawkDesktopLiveTileOverlay";
constexpr wchar_t kPublisherMutexName[] =
    L"Local\\WindhawkDesktopLiveTile_PublisherMutex_v1";
constexpr wchar_t kSharedSectionName[] =
    L"Local\\WindhawkDesktopLiveTile_Wallpaper_v1";
constexpr wchar_t kUpdatedEventName[] =
    L"Local\\WindhawkDesktopLiveTile_Updated_v1";
constexpr wchar_t kShowDesktopEventName[] =
    L"Local\\WindhawkDesktopLiveTile_ShowDesktop_v1";
constexpr wchar_t kAppContainerSignalEventSddl[] =
    L"D:(A;;GA;;;SY)(A;;GA;;;BA)(A;;GA;;;OW)(A;;0x00100002;;;AC)";

// Unique synthetic TileId for the in-memory Desktop tile (never exists in StartTileData).
[[maybe_unused]] constexpr GUID kDesktopTileGuid = {
    0xD35B7000, 0x8810, 0x4D35,
    {0xB7, 0x00, 0xD3, 0x5B, 0x70, 0x00, 0x00, 0x01}};

enum class TileSizePreset {
    Small = 0,   // 1x1
    Medium = 1,  // 2x2
    Wide = 2,    // 4x2
    Large = 3,   // 4x4
};

enum class ClickAction {
    DismissStart = 0,
    ToggleDesktop = 1,
};
constexpr wchar_t kExplorerWatcherClass[] =
    L"WindhawkDesktopLiveTileExplorerWatcher_v1";

constexpr uint32_t kSharedMagic = 0x544C4457u;  // 'WDLT'
constexpr uint32_t kSharedVersion = 1u;
constexpr uint32_t kMaxBitmapWidth = 620u;
constexpr uint32_t kMaxBitmapHeight = 300u;
constexpr size_t kMaxPixelBytes =
    static_cast<size_t>(kMaxBitmapWidth) * kMaxBitmapHeight * 4u;

struct SharedWallpaperSection {
    uint32_t magic;
    uint32_t version;
    volatile LONG sequence;
    uint32_t width;
    uint32_t height;
    uint32_t generation;
    uint8_t pixels[kMaxPixelBytes];
};

enum class ProcessRole {
    Unknown,
    Explorer,
    StartMenu,
};

enum class TileStretchMode {
    UniformToFill,
    Uniform,
    Fill,
};

wh_common::HookDrainState g_hookDrain;
ProcessRole g_role = ProcessRole::Unknown;

std::mutex g_settingsMtx;
std::wstring g_tileName = L"Desktop";
std::wstring g_targetGroupName;
std::atomic<bool> g_showLabel{true};
std::atomic<int> g_stretchMode{static_cast<int>(TileStretchMode::UniformToFill)};
std::atomic<int> g_slideshowPollSeconds{5};
std::atomic<bool> g_injectSyntheticTile{true};
std::atomic<bool> g_showInAllApps{true};
std::atomic<TileSizePreset> g_tileSize{TileSizePreset::Wide};
std::atomic<int> g_tileColumn{0};
std::atomic<int> g_tileRow{0};
std::atomic<ClickAction> g_clickAction{ClickAction::DismissStart};

void DiagLog(const wchar_t* fmt, ...) {
    wchar_t buf[1024];
    va_list args;
    va_start(args, fmt);
    _vsnwprintf_s(buf, ARRAYSIZE(buf), _TRUNCATE, fmt, args);
    va_end(args);
    ModLog(L"[DesktopTile] %ls", buf);
}

std::wstring TrimWhitespace(std::wstring value) {
    auto isSpace = [](wchar_t ch) {
        return ch == L' ' || ch == L'\t' || ch == L'\r' || ch == L'\n';
    };
    while (!value.empty() && isSpace(value.front())) {
        value.erase(value.begin());
    }
    while (!value.empty() && isSpace(value.back())) {
        value.pop_back();
    }
    return value;
}

ProcessRole DetectProcessRole() {
    wchar_t path[MAX_PATH]{};
    const DWORD len = GetModuleFileNameW(nullptr, path, ARRAYSIZE(path));
    if (len == 0 || len >= ARRAYSIZE(path)) {
        return ProcessRole::Unknown;
    }
    const wchar_t* base = wcsrchr(path, L'\\');
    const wchar_t* name = base ? (base + 1) : path;
    if (_wcsicmp(name, L"explorer.exe") == 0) {
        return ProcessRole::Explorer;
    }
    if (_wcsicmp(name, L"StartMenuExperienceHost.exe") == 0) {
        return ProcessRole::StartMenu;
    }
    return ProcessRole::Unknown;
}

void LoadSettings() {
    PCWSTR tileRaw = Wh_GetStringSetting(L"tileName");
    std::wstring tileName = tileRaw ? TrimWhitespace(tileRaw) : L"";
    if (tileRaw) {
        Wh_FreeStringSetting(tileRaw);
    }
    if (tileName.empty()) {
        tileName = L"Desktop";
    }

    const bool showLabel = Wh_GetIntSetting(L"showLabel") != 0;

    PCWSTR stretchRaw = Wh_GetStringSetting(L"stretchMode");
    TileStretchMode stretch = TileStretchMode::UniformToFill;
    if (stretchRaw) {
        if (_wcsicmp(stretchRaw, L"uniform") == 0) {
            stretch = TileStretchMode::Uniform;
        } else if (_wcsicmp(stretchRaw, L"fill") == 0) {
            stretch = TileStretchMode::Fill;
        }
        Wh_FreeStringSetting(stretchRaw);
    }

    int pollSeconds = Wh_GetIntSetting(L"slideshowPollSeconds");
    if (pollSeconds < 0) {
        pollSeconds = 0;
    } else if (pollSeconds > 3600) {
        pollSeconds = 3600;
    }

    g_injectSyntheticTile.store(Wh_GetIntSetting(L"injectSyntheticTile") != 0,
                                std::memory_order_relaxed);
    g_showInAllApps.store(Wh_GetIntSetting(L"showInAllApps") != 0,
                          std::memory_order_relaxed);

    PCWSTR groupRaw = Wh_GetStringSetting(L"targetGroupName");
    std::wstring targetGroupName = groupRaw ? TrimWhitespace(groupRaw) : L"";
    if (groupRaw) {
        Wh_FreeStringSetting(groupRaw);
    }
    g_tileColumn.store((std::max)(0, Wh_GetIntSetting(L"tileColumn")),
                       std::memory_order_relaxed);
    g_tileRow.store((std::max)(0, Wh_GetIntSetting(L"tileRow")),
                    std::memory_order_relaxed);

    if (PCWSTR szRaw = Wh_GetStringSetting(L"tileSize")) {
        TileSizePreset preset = TileSizePreset::Wide;
        if (_wcsicmp(szRaw, L"small") == 0) {
            preset = TileSizePreset::Small;
        } else if (_wcsicmp(szRaw, L"medium") == 0) {
            preset = TileSizePreset::Medium;
        } else if (_wcsicmp(szRaw, L"large") == 0) {
            preset = TileSizePreset::Large;
        }
        g_tileSize.store(preset, std::memory_order_relaxed);
        Wh_FreeStringSetting(szRaw);
    }

    if (PCWSTR actRaw = Wh_GetStringSetting(L"clickAction")) {
        ClickAction act = ClickAction::DismissStart;
        if (_wcsicmp(actRaw, L"toggleDesktop") == 0) {
            act = ClickAction::ToggleDesktop;
        }
        g_clickAction.store(act, std::memory_order_relaxed);
        Wh_FreeStringSetting(actRaw);
    }

    {
        std::lock_guard<std::mutex> lk(g_settingsMtx);
        g_tileName = std::move(tileName);
        g_targetGroupName = std::move(targetGroupName);
    }
    g_showLabel.store(showLabel, std::memory_order_relaxed);
    g_stretchMode.store(static_cast<int>(stretch), std::memory_order_relaxed);
    g_slideshowPollSeconds.store(pollSeconds, std::memory_order_relaxed);
}

std::wstring GetConfiguredTileName() {
    std::lock_guard<std::mutex> lk(g_settingsMtx);
    return g_tileName;
}

[[maybe_unused]] std::wstring GetConfiguredTargetGroupName() {
    std::lock_guard<std::mutex> lk(g_settingsMtx);
    return g_targetGroupName;
}

// ============================================================================
// Explorer half: wallpaper capture & AppContainer-readable shared memory
// ============================================================================

namespace ExplorerPublisher {

HANDLE g_thread = nullptr;
std::atomic<HWND> g_watcherHwnd{nullptr};
HANDLE g_stopEvent = nullptr;
HANDLE g_mutex = nullptr;
HANDLE g_section = nullptr;
HANDLE g_updatedEvent = nullptr;
HANDLE g_showDesktopEvent = nullptr;
SharedWallpaperSection* g_view = nullptr;
uint32_t g_generation = 0;
std::wstring g_lastWallpaperPath;
FILETIME g_lastWallpaperMtime{};
COLORREF g_lastBgColor = CLR_INVALID;
bool g_lastWasSolidColor = false;

std::wstring QueryCurrentWallpaperPath(COLORREF* outBgColor) {
    if (outBgColor) {
        *outBgColor = RGB(0, 120, 215);
    }

    std::wstring result;
    bool queriedSuccessfully = false;
    // Define CLSID_DesktopWallpaper inline so we don't require -luuid under MinGW/lld.
    static constexpr CLSID kClsidDesktopWallpaper = {
        0xC2CF3110, 0x460E, 0x4FC1,
        {0xB9, 0xD0, 0x8A, 0x1C, 0x0C, 0x9C, 0xC4, 0xBD}
    };
    winrt::com_ptr<IDesktopWallpaper> desktopWallpaper;
    if (SUCCEEDED(CoCreateInstance(kClsidDesktopWallpaper, nullptr,
                                   CLSCTX_LOCAL_SERVER,
                                   IID_PPV_ARGS(desktopWallpaper.put()))) &&
        desktopWallpaper) {
        COLORREF bg = RGB(0, 120, 215);
        if (outBgColor && SUCCEEDED(desktopWallpaper->GetBackgroundColor(&bg))) {
            *outBgColor = bg;
        }

        LPWSTR wp = nullptr;
        HRESULT hr = desktopWallpaper->GetWallpaper(nullptr, &wp);
        if (hr != S_OK || !wp) {
            if (wp) {
                CoTaskMemFree(wp);
                wp = nullptr;
            }
            LPWSTR monitorId = nullptr;
            if (SUCCEEDED(desktopWallpaper->GetMonitorDevicePathAt(0, &monitorId)) &&
                monitorId) {
                hr = desktopWallpaper->GetWallpaper(monitorId, &wp);
                CoTaskMemFree(monitorId);
            }
        }
        if (SUCCEEDED(hr) && wp) {
            queriedSuccessfully = true;
            if (*wp) {
                result = wp;
            }
        }
        if (wp) {
            CoTaskMemFree(wp);
        }
    }

    if (!queriedSuccessfully) {
        wchar_t spiBuf[MAX_PATH]{};
        if (SystemParametersInfoW(SPI_GETDESKWALLPAPER, ARRAYSIZE(spiBuf),
                                  spiBuf, 0)) {
            queriedSuccessfully = true;
            if (spiBuf[0] != L'\0') {
                result = spiBuf;
            }
        }
    }

    // Match Windows 8.1 twinui!CDesktopAppSpaceElement::s_GetPropsFromWallpaper:
    // an empty wallpaper path from a successful query means Solid Color mode,
    // so do not load a stale cached TranscodedWallpaper file in that case.
    if (queriedSuccessfully && result.empty()) {
        return result;
    }

    if (result.empty() ||
        GetFileAttributesW(result.c_str()) == INVALID_FILE_ATTRIBUTES) {
        wchar_t transcoded[MAX_PATH]{};
        if (ExpandEnvironmentStringsW(
                L"%APPDATA%\\Microsoft\\Windows\\Themes\\TranscodedWallpaper",
                transcoded, ARRAYSIZE(transcoded)) > 0 &&
            GetFileAttributesW(transcoded) != INVALID_FILE_ATTRIBUTES) {
            result = transcoded;
        }
    }

    return result;
}

bool GetFileLastWriteTime(const std::wstring& path, FILETIME* outTime) {
    if (!outTime || path.empty()) {
        return false;
    }
    WIN32_FILE_ATTRIBUTE_DATA data{};
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data)) {
        return false;
    }
    *outTime = data.ftLastWriteTime;
    return true;
}

bool DecodeWallpaperToPbgra(const std::wstring& path,
                            std::vector<uint8_t>& outPixels,
                            uint32_t& outWidth,
                            uint32_t& outHeight) {
    winrt::com_ptr<IWICImagingFactory> factory;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr,
                                CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(factory.put()))) ||
        !factory) {
        return false;
    }

    winrt::com_ptr<IWICBitmapDecoder> decoder;
    if (FAILED(factory->CreateDecoderFromFilename(
            path.c_str(), nullptr, GENERIC_READ,
            WICDecodeMetadataCacheOnDemand, decoder.put())) ||
        !decoder) {
        return false;
    }

    winrt::com_ptr<IWICBitmapFrameDecode> frame;
    if (FAILED(decoder->GetFrame(0, frame.put())) || !frame) {
        return false;
    }

    UINT srcW = 0;
    UINT srcH = 0;
    if (FAILED(frame->GetSize(&srcW, &srcH)) || srcW == 0 || srcH == 0) {
        return false;
    }

    // Preserve aspect ratio within kMaxBitmapWidth x kMaxBitmapHeight.
    double scale = 1.0;
    if (srcW > kMaxBitmapWidth || srcH > kMaxBitmapHeight) {
        const double sx = static_cast<double>(kMaxBitmapWidth) / srcW;
        const double sy = static_cast<double>(kMaxBitmapHeight) / srcH;
        scale = std::min(sx, sy);
    }
    const UINT dstW = std::max<UINT>(
        1u, std::min<UINT>(kMaxBitmapWidth, static_cast<UINT>(srcW * scale + 0.5)));
    const UINT dstH = std::max<UINT>(
        1u, std::min<UINT>(kMaxBitmapHeight, static_cast<UINT>(srcH * scale + 0.5)));

    winrt::com_ptr<IWICBitmapSource> source = frame;
    if (dstW != srcW || dstH != srcH) {
        winrt::com_ptr<IWICBitmapScaler> scaler;
        if (FAILED(factory->CreateBitmapScaler(scaler.put())) || !scaler) {
            return false;
        }
        if (FAILED(scaler->Initialize(
                source.get(), dstW, dstH,
                WICBitmapInterpolationModeCubic))) {
            return false;
        }
        source = scaler;
    }

    winrt::com_ptr<IWICFormatConverter> converter;
    if (FAILED(factory->CreateFormatConverter(converter.put())) || !converter) {
        return false;
    }
    if (FAILED(converter->Initialize(
            source.get(), GUID_WICPixelFormat32bppPBGRA,
            WICBitmapDitherTypeNone, nullptr, 0.0,
            WICBitmapPaletteTypeCustom))) {
        return false;
    }

    const UINT stride = dstW * 4u;
    const size_t totalBytes = static_cast<size_t>(stride) * dstH;
    if (totalBytes > kMaxPixelBytes) {
        return false;
    }
    outPixels.resize(totalBytes);
    if (FAILED(converter->CopyPixels(nullptr, stride,
                                     static_cast<UINT>(totalBytes),
                                     outPixels.data()))) {
        return false;
    }
    outWidth = dstW;
    outHeight = dstH;
    return true;
}

void PublishPixels(const uint8_t* pixels, uint32_t width, uint32_t height) {
    if (!g_view || !pixels || width == 0 || height == 0 ||
        width > kMaxBitmapWidth || height > kMaxBitmapHeight) {
        return;
    }
    const size_t byteCount = static_cast<size_t>(width) * height * 4u;
    if (byteCount > kMaxPixelBytes) {
        return;
    }

    InterlockedIncrement(&g_view->sequence);
    MemoryBarrier();
    g_view->magic = kSharedMagic;
    g_view->version = kSharedVersion;
    g_view->width = width;
    g_view->height = height;
    g_view->generation = ++g_generation;
    memcpy(g_view->pixels, pixels, byteCount);
    MemoryBarrier();
    InterlockedIncrement(&g_view->sequence);

    if (g_updatedEvent) {
        SetEvent(g_updatedEvent);
    }
    DiagLog(L"Published wallpaper gen=%u (%ux%u)", g_generation, width, height);
}

void RefreshWallpaperIfNeeded(bool force) {
    COLORREF bgColor = RGB(0, 120, 215);
    const std::wstring wpPath = QueryCurrentWallpaperPath(&bgColor);
    FILETIME mtime{};
    const bool hasFile = !wpPath.empty() && GetFileLastWriteTime(wpPath, &mtime);

    if (hasFile) {
        const bool samePath =
            !g_lastWasSolidColor &&
            _wcsicmp(wpPath.c_str(), g_lastWallpaperPath.c_str()) == 0;
        const bool sameTime =
            mtime.dwLowDateTime == g_lastWallpaperMtime.dwLowDateTime &&
            mtime.dwHighDateTime == g_lastWallpaperMtime.dwHighDateTime;
        if (!force && samePath && sameTime) {
            return;
        }

        std::vector<uint8_t> pixels;
        uint32_t w = 0;
        uint32_t h = 0;
        if (DecodeWallpaperToPbgra(wpPath, pixels, w, h)) {
            g_lastWallpaperPath = wpPath;
            g_lastWallpaperMtime = mtime;
            g_lastWasSolidColor = false;
            PublishPixels(pixels.data(), w, h);
            return;
        }
    }

    // Solid color fallback (or unreadable image).
    if (!force && g_lastWasSolidColor && g_lastBgColor == bgColor) {
        return;
    }
    constexpr uint32_t kSolidSize = 16u;
    std::vector<uint8_t> solid(kSolidSize * kSolidSize * 4u);
    const uint8_t b = GetBValue(bgColor);
    const uint8_t g = GetGValue(bgColor);
    const uint8_t r = GetRValue(bgColor);
    for (size_t i = 0; i < solid.size(); i += 4u) {
        solid[i + 0] = b;
        solid[i + 1] = g;
        solid[i + 2] = r;
        solid[i + 3] = 0xFF;
    }
    g_lastWasSolidColor = true;
    g_lastBgColor = bgColor;
    g_lastWallpaperPath.clear();
    PublishPixels(solid.data(), kSolidSize, kSolidSize);
}

constexpr UINT_PTR kPollTimerId = 1;

LRESULT CALLBACK WatcherWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_SETTINGCHANGE:
            if (wp == SPI_SETDESKWALLPAPER || wp == 0) {
                RefreshWallpaperIfNeeded(true);
            }
            return 0;
        case WM_TIMER:
            if (wp == kPollTimerId) {
                RefreshWallpaperIfNeeded(false);
            }
            return 0;
        case WM_CLOSE:
            DestroyWindow(hwnd);
            return 0;
        case WM_DESTROY:
            KillTimer(hwnd, kPollTimerId);
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcW(hwnd, msg, wp, lp);
    }
}

void ExecuteShowDesktopAction() {
    const ClickAction action = g_clickAction.load(std::memory_order_relaxed);
    if (action == ClickAction::ToggleDesktop) {
        HWND tray = FindWindowW(L"Shell_TrayWnd", nullptr);
        if (tray) {
            PostMessageW(tray, WM_COMMAND, 407, 0);
            DiagLog(L"Explorer executed ToggleDesktop via Shell_TrayWnd");
        }
        return;
    }

    // Authentic Windows 8/8.1 behavior: dismiss Start back to the desktop
    // without minimizing open desktop windows.
    HWND fg = GetForegroundWindow();
    if (fg) {
        DWORD pid = 0;
        GetWindowThreadProcessId(fg, &pid);
        HANDLE proc = pid ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid) : nullptr;
        bool isStartFg = false;
        if (proc) {
            wchar_t path[MAX_PATH]{};
            DWORD len = MAX_PATH;
            if (QueryFullProcessImageNameW(proc, 0, path, &len)) {
                const wchar_t* base = wcsrchr(path, L'\\');
                base = base ? base + 1 : path;
                isStartFg = (_wcsicmp(base, L"StartMenuExperienceHost.exe") == 0);
            }
            CloseHandle(proc);
        }
        if (isStartFg) {
            INPUT inputs[2]{};
            inputs[0].type = INPUT_KEYBOARD;
            inputs[0].ki.wVk = VK_ESCAPE;
            inputs[1].type = INPUT_KEYBOARD;
            inputs[1].ki.wVk = VK_ESCAPE;
            inputs[1].ki.dwFlags = KEYEVENTF_KEYUP;
            SendInput(2, inputs, sizeof(INPUT));
            DiagLog(L"Explorer dismissed Start via VK_ESCAPE");
            return;
        }
    }

    // Fallback if Start wasn't foreground: focus desktop shell window.
    HWND progman = FindWindowW(L"Progman", nullptr);
    if (progman) {
        SetForegroundWindow(progman);
    }
}

DWORD WINAPI PublisherThreadProc(LPVOID) {
    const HRESULT comHr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    // Grant read/sync access to AppContainer (ALL APPLICATION PACKAGES = AC).
    PSECURITY_DESCRIPTOR sd = nullptr;
    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = FALSE;
    const wchar_t* sddl = L"D:(A;;GA;;;SY)(A;;GA;;;BA)(A;;GA;;;OW)(A;;GR;;;AC)";
    if (ConvertStringSecurityDescriptorToSecurityDescriptorW(
            sddl, SDDL_REVISION_1, &sd, nullptr)) {
        sa.lpSecurityDescriptor = sd;
    }

    g_mutex = CreateMutexW(nullptr, TRUE, kPublisherMutexName);
    if (!g_mutex || GetLastError() == ERROR_ALREADY_EXISTS) {
        if (g_mutex) {
            CloseHandle(g_mutex);
            g_mutex = nullptr;
        }
        if (sd) LocalFree(sd);
        if (SUCCEEDED(comHr)) CoUninitialize();
        return 0;
    }

    g_section = CreateFileMappingW(
        INVALID_HANDLE_VALUE, sd ? &sa : nullptr, PAGE_READWRITE, 0,
        static_cast<DWORD>(sizeof(SharedWallpaperSection)), kSharedSectionName);
    if (g_section) {
        g_view = static_cast<SharedWallpaperSection*>(MapViewOfFile(
            g_section, FILE_MAP_READ | FILE_MAP_WRITE, 0, 0,
            sizeof(SharedWallpaperSection)));
    }
    g_updatedEvent = CreateEventW(sd ? &sa : nullptr, FALSE, FALSE, kUpdatedEventName);
    {
        SECURITY_ATTRIBUTES sigSa{};
        sigSa.nLength = sizeof(sigSa);
        PSECURITY_DESCRIPTOR sigSd = nullptr;
        if (ConvertStringSecurityDescriptorToSecurityDescriptorW(
                kAppContainerSignalEventSddl, SDDL_REVISION_1, &sigSd, nullptr)) {
            sigSa.lpSecurityDescriptor = sigSd;
            g_showDesktopEvent = CreateEventW(&sigSa, FALSE, FALSE, kShowDesktopEventName);
            LocalFree(sigSd);
        } else {
            g_showDesktopEvent = CreateEventW(nullptr, FALSE, FALSE, kShowDesktopEventName);
        }
    }
    if (sd) {
        LocalFree(sd);
        sd = nullptr;
    }

    if (g_view) {
        if (InterlockedCompareExchange(&g_view->sequence, 0, 0) & 1) {
            InterlockedIncrement(&g_view->sequence);
        }
        RefreshWallpaperIfNeeded(true);
    } else {
        DiagLog(L"Explorer publisher failed to map shared memory (err=%lu)",
                GetLastError());
    }

    HMODULE selfMod = nullptr;
    GetModuleHandleExW(
        GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
            GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(&WatcherWndProc), &selfMod);
    wchar_t className[128]{};
    swprintf_s(className, L"%ls_%p", kExplorerWatcherClass,
               static_cast<void*>(selfMod));

    WNDCLASSW wc{};
    wc.lpfnWndProc = WatcherWndProc;
    wc.hInstance = selfMod ? selfMod : GetModuleHandleW(nullptr);
    wc.lpszClassName = className;
    RegisterClassW(&wc);

    // Invisible top-level window so WM_SETTINGCHANGE broadcasts reach it.
    HWND hwnd = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, className, L"",
        WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, wc.hInstance, nullptr);
    g_watcherHwnd.store(hwnd, std::memory_order_release);

    const int pollSec = g_slideshowPollSeconds.load(std::memory_order_relaxed);
    if (hwnd && pollSec > 0) {
        SetTimer(hwnd, kPollTimerId, static_cast<UINT>(pollSec) * 1000u, nullptr);
    }

    if (hwnd && WaitForSingleObject(g_stopEvent, 0) == WAIT_TIMEOUT) {
        bool running = true;
        while (running) {
            HANDLE waits[2] = {g_stopEvent, g_showDesktopEvent};
            const DWORD waitCount = g_showDesktopEvent ? 2u : 1u;
            const DWORD wr = MsgWaitForMultipleObjects(
                waitCount, waits, FALSE, INFINITE, QS_ALLINPUT);
            if (wr == WAIT_OBJECT_0) {
                break;
            }
            if (g_showDesktopEvent && wr == WAIT_OBJECT_0 + 1) {
                ExecuteShowDesktopAction();
                continue;
            }
            if (wr == WAIT_OBJECT_0 + waitCount) {
                MSG msg{};
                while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
                    if (msg.message == WM_QUIT) {
                        running = false;
                        break;
                    }
                    TranslateMessage(&msg);
                    DispatchMessageW(&msg);
                }
            } else {
                break;
            }
        }
    }

    g_watcherHwnd.store(nullptr, std::memory_order_release);
    if (hwnd && IsWindow(hwnd)) {
        DestroyWindow(hwnd);
        hwnd = nullptr;
    }
    UnregisterClassW(className, wc.hInstance);

    if (g_view) {
        UnmapViewOfFile(g_view);
        g_view = nullptr;
    }
    if (g_section) {
        CloseHandle(g_section);
        g_section = nullptr;
    }
    if (g_updatedEvent) {
        CloseHandle(g_updatedEvent);
        g_updatedEvent = nullptr;
    }
    if (g_showDesktopEvent) {
        CloseHandle(g_showDesktopEvent);
        g_showDesktopEvent = nullptr;
    }
    if (g_mutex) {
        ReleaseMutex(g_mutex);
        CloseHandle(g_mutex);
        g_mutex = nullptr;
    }
    if (SUCCEEDED(comHr)) {
        CoUninitialize();
    }
    return 0;
}

bool Start() {
    g_stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!g_stopEvent) {
        return false;
    }
    g_thread = CreateThread(nullptr, 0, PublisherThreadProc, nullptr, 0, nullptr);
    if (!g_thread) {
        CloseHandle(g_stopEvent);
        g_stopEvent = nullptr;
        return false;
    }
    return true;
}

void Stop() {
    if (g_stopEvent) {
        SetEvent(g_stopEvent);
    }
    HWND hwnd = g_watcherHwnd.load(std::memory_order_acquire);
    if (hwnd) {
        PostMessageW(hwnd, WM_CLOSE, 0, 0);
    }
    bool threadExited = true;
    if (g_thread) {
        if (WaitForSingleObject(g_thread, 4000) != WAIT_OBJECT_0) {
            g_hookDrain.PinCurrentModule(reinterpret_cast<const void*>(&Stop));
            threadExited = false;
        }
        CloseHandle(g_thread);
        g_thread = nullptr;
    }
    if (threadExited && g_stopEvent) {
        CloseHandle(g_stopEvent);
        g_stopEvent = nullptr;
    }
}

}  // namespace ExplorerPublisher

// ============================================================================
// StartMenuExperienceHost half: XAML Desktop tile overlay renderer
// ============================================================================

// Canonical COM IUnknown* identities of the synthetic Desktop TileViewModel
// (pinned Start tile) and synthetic Desktop AppItemViewModel (All Apps entry).
std::atomic<uintptr_t> g_syntheticVmIdentity{0};
std::atomic<uintptr_t> g_syntheticAppVmIdentity{0};

uintptr_t GetComIdentity(void* punk) {
    if (!punk) {
        return 0;
    }
    static constexpr IID kIidIUnknown = {
        0x00000000, 0x0000, 0x0000,
        {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
    ::IUnknown* canonical = nullptr;
    if (SUCCEEDED(reinterpret_cast<::IUnknown*>(punk)->QueryInterface(
            kIidIUnknown, reinterpret_cast<void**>(&canonical))) &&
        canonical) {
        const auto id = reinterpret_cast<uintptr_t>(canonical);
        canonical->Release();
        return id;
    }
    return reinterpret_cast<uintptr_t>(punk);
}

namespace StartSyntheticTile {
bool IsSyntheticDesktopTilePinned();
void UnpinSyntheticDesktopTile();
void PinSyntheticDesktopTile();
}  // namespace StartSyntheticTile

namespace StartTileRenderer {

using RunProc_t = void (*)(void*);

struct RunParam {
    RunProc_t proc;
    void* context;
    std::atomic<LONG> refCount{2};
    std::atomic<bool> cancelled{false};

    void Release() {
        if (refCount.fetch_sub(1, std::memory_order_acq_rel) == 1) {
            delete this;
        }
    }
};

UINT g_runMsg = 0;
std::mutex g_runMtx;

LRESULT CALLBACK CallWndProcHook(int nCode, WPARAM wp, LPARAM lp) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    if (nCode == HC_ACTION) {
        const auto* cwp = reinterpret_cast<const CWPSTRUCT*>(lp);
        if (cwp && cwp->message == g_runMsg && cwp->lParam != 0) {
            auto* param = reinterpret_cast<RunParam*>(cwp->lParam);
            if (!param->cancelled.exchange(true, std::memory_order_acq_rel)) {
                if (param->proc && !g_hookDrain.IsUnloading()) {
                    param->proc(param->context);
                }
            }
            param->Release();
        }
    }
    return CallNextHookEx(nullptr, nCode, wp, lp);
}

bool RunOnWindowThreadSync(HWND hwnd, RunProc_t proc, void* context) {
    if (!hwnd || !IsWindow(hwnd) || !proc) {
        return false;
    }
    const DWORD tid = GetWindowThreadProcessId(hwnd, nullptr);
    if (!tid) {
        return false;
    }
    if (tid == GetCurrentThreadId()) {
        proc(context);
        return true;
    }

    std::lock_guard<std::mutex> lk(g_runMtx);
    if (g_runMsg == 0) {
        g_runMsg = RegisterWindowMessageW(L"Windhawk_DesktopLiveTile_RunSync_v1");
    }
    if (g_runMsg == 0) {
        return false;
    }

    HHOOK hook = SetWindowsHookExW(WH_CALLWNDPROC, CallWndProcHook, nullptr, tid);
    if (!hook) {
        return false;
    }

    auto* param = new (std::nothrow) RunParam{proc, context};
    if (!param) {
        UnhookWindowsHookEx(hook);
        return false;
    }
    DWORD_PTR result = 0;
    const LRESULT sent = SendMessageTimeoutW(
        hwnd, g_runMsg, 0, reinterpret_cast<LPARAM>(param),
        SMTO_ABORTIFHUNG | SMTO_BLOCK, 2000, &result);
    UnhookWindowsHookEx(hook);
    if (sent == 0) {
        // If the hook never ran, claim the second ref so param does not leak.
        if (!param->cancelled.exchange(true, std::memory_order_acq_rel)) {
            param->Release();
        }
    }
    param->Release();
    return sent != 0;
}

HWND FindOwnCoreWindow() {
    struct Ctx {
        DWORD pid;
        HWND found;
    } ctx{GetCurrentProcessId(), nullptr};

    EnumWindows(
        [](HWND hwnd, LPARAM lp) -> BOOL {
            auto* c = reinterpret_cast<Ctx*>(lp);
            DWORD pid = 0;
            GetWindowThreadProcessId(hwnd, &pid);
            if (pid != c->pid) {
                return TRUE;
            }
            wchar_t cls[64]{};
            if (GetClassNameW(hwnd, cls, ARRAYSIZE(cls)) > 0 &&
                _wcsicmp(cls, L"Windows.UI.Core.CoreWindow") == 0) {
                c->found = hwnd;
                return FALSE;
            }
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&ctx));
    return ctx.found;
}

struct WallpaperSnapshot {
    uint32_t generation = 0;
    uint32_t width = 0;
    uint32_t height = 0;
    std::vector<uint8_t> pixels;
};

bool ReadSharedWallpaperGeneration(uint32_t& outGen) {
    HANDLE section = OpenFileMappingW(FILE_MAP_READ, FALSE, kSharedSectionName);
    if (!section) {
        return false;
    }
    const auto* view = static_cast<const SharedWallpaperSection*>(
        MapViewOfFile(section, FILE_MAP_READ, 0, 0, sizeof(SharedWallpaperSection)));
    if (!view) {
        CloseHandle(section);
        return false;
    }
    bool ok = false;
    for (int attempt = 0; attempt < 4; ++attempt) {
        const LONG seq1 = *static_cast<const volatile LONG*>(&view->sequence);
        if (seq1 & 1) {
            Sleep(2);
            continue;
        }
        MemoryBarrier();
        const uint32_t magic = view->magic;
        const uint32_t version = view->version;
        const uint32_t w = view->width;
        const uint32_t h = view->height;
        const uint32_t gen = view->generation;
        MemoryBarrier();
        const LONG seq2 = *static_cast<const volatile LONG*>(&view->sequence);
        if (seq1 == seq2 && magic == kSharedMagic && version == kSharedVersion &&
            w > 0 && h > 0 && w <= kMaxBitmapWidth && h <= kMaxBitmapHeight) {
            outGen = gen;
            ok = true;
            break;
        }
    }
    UnmapViewOfFile(view);
    CloseHandle(section);
    return ok;
}

bool ReadSharedWallpaper(WallpaperSnapshot& out) {
    HANDLE section = OpenFileMappingW(FILE_MAP_READ, FALSE, kSharedSectionName);
    if (!section) {
        return false;
    }
    const auto* view = static_cast<const SharedWallpaperSection*>(
        MapViewOfFile(section, FILE_MAP_READ, 0, 0, sizeof(SharedWallpaperSection)));
    if (!view) {
        CloseHandle(section);
        return false;
    }

    bool ok = false;
    for (int attempt = 0; attempt < 4; ++attempt) {
        // Must be a pure read (never lock cmpxchg) because view is PAGE_READONLY (FILE_MAP_READ).
        const LONG seq1 = *static_cast<const volatile LONG*>(&view->sequence);
        if (seq1 & 1) {
            Sleep(2);
            continue;
        }
        MemoryBarrier();
        const uint32_t magic = view->magic;
        const uint32_t version = view->version;
        const uint32_t w = view->width;
        const uint32_t h = view->height;
        const uint32_t gen = view->generation;
        if (magic != kSharedMagic || version != kSharedVersion ||
            w == 0 || h == 0 || w > kMaxBitmapWidth || h > kMaxBitmapHeight) {
            break;
        }
        const size_t bytes = static_cast<size_t>(w) * h * 4u;
        if (bytes > kMaxPixelBytes) {
            break;
        }
        std::vector<uint8_t> buf(bytes);
        memcpy(buf.data(), view->pixels, bytes);
        MemoryBarrier();
        const LONG seq2 = *static_cast<const volatile LONG*>(&view->sequence);
        if (seq1 == seq2) {
            out.generation = gen;
            out.width = w;
            out.height = h;
            out.pixels = std::move(buf);
            ok = true;
            break;
        }
    }

    UnmapViewOfFile(view);
    CloseHandle(section);
    return ok;
}

// UI-thread cached bitmap so opening Start repeatedly does not re-upload pixels.
uint32_t g_cachedBitmapGen = 0;
Media::Imaging::WriteableBitmap g_cachedBitmap{nullptr};

Media::Imaging::WriteableBitmap CreateBitmapFromSnapshot(
    const WallpaperSnapshot& snap) {
    if (snap.width == 0 || snap.height == 0 ||
        snap.pixels.size() < static_cast<size_t>(snap.width) * snap.height * 4u) {
        return nullptr;
    }
    try {
        Media::Imaging::WriteableBitmap bmp(
            static_cast<int32_t>(snap.width),
            static_cast<int32_t>(snap.height));
        const auto buf = bmp.PixelBuffer();
        winrt::com_ptr<::Windows::Storage::Streams::IBufferByteAccess> access;
        if (FAILED(winrt::get_unknown(buf)->QueryInterface(
                IID_PPV_ARGS(access.put())))) {
            return nullptr;
        }
        byte* dst = nullptr;
        if (FAILED(access->Buffer(&dst)) || !dst) {
            return nullptr;
        }
        memcpy(dst, snap.pixels.data(),
               static_cast<size_t>(snap.width) * snap.height * 4u);
        bmp.Invalidate();
        return bmp;
    } catch (...) {
        return nullptr;
    }
}

bool EnsureCachedBitmapOnUiThread() {
    WallpaperSnapshot snap;
    if (!ReadSharedWallpaper(snap)) {
        return static_cast<bool>(g_cachedBitmap);
    }
    if (snap.generation != g_cachedBitmapGen || !g_cachedBitmap) {
        auto bmp = CreateBitmapFromSnapshot(snap);
        if (!bmp) {
            return static_cast<bool>(g_cachedBitmap);
        }
        g_cachedBitmap = bmp;
        g_cachedBitmapGen = snap.generation;
    }
    return static_cast<bool>(g_cachedBitmap);
}

Media::Imaging::WriteableBitmap g_desktopIconBitmap{nullptr};
std::vector<uintptr_t> g_allAppsMenuAttached;

void DrawWin81DesktopIconPbgra(int size, std::vector<uint8_t>& outPixels) {
    outPixels.assign(static_cast<size_t>(size) * size * 4u, 0);
    auto fillRect = [&](int x0, int y0, int x1, int y1) {
        for (int y = std::max(0, y0); y < std::min(size, y1); ++y) {
            for (int x = std::max(0, x0); x < std::min(size, x1); ++x) {
                const size_t idx = (static_cast<size_t>(y) * size + x) * 4u;
                outPixels[idx + 0] = 0xFF;
                outPixels[idx + 1] = 0xFF;
                outPixels[idx + 2] = 0xFF;
                outPixels[idx + 3] = 0xFF;
            }
        }
    };
    // Exact Windows 8.1 Desktop logo proportions on a 54x40 grid
    // (matching DesktopStub/ga_desktop_icon_png.inc), centered in size x size.
    const int ox = (size - 54) / 2;
    const int oy = (size - 40) / 2;
    auto rect54x40 = [&](int x0, int y0, int x1, int y1) {
        fillRect(ox + x0, oy + y0, ox + x1, oy + y1);
    };
    // Outer frame (4px thick)
    rect54x40(0, 0, 54, 4);
    rect54x40(0, 36, 54, 40);
    rect54x40(0, 4, 4, 36);
    rect54x40(50, 4, 54, 36);
    // Back / top-right window
    rect54x40(24, 9, 41, 20);
    // Front / bottom-left L-shaped window
    rect54x40(13, 14, 22, 25);
    rect54x40(13, 22, 30, 25);
    // Bottom taskbar strip
    rect54x40(6, 30, 48, 34);
}

bool EnsureDesktopIconBitmapOnUiThread() {
    if (g_desktopIconBitmap) {
        return true;
    }
    constexpr int kIconSize = 64;
    WallpaperSnapshot snap;
    snap.width = kIconSize;
    snap.height = kIconSize;
    snap.generation = 1;
    DrawWin81DesktopIconPbgra(kIconSize, snap.pixels);
    g_desktopIconBitmap = CreateBitmapFromSnapshot(snap);
    return static_cast<bool>(g_desktopIconBitmap);
}

[[maybe_unused]] bool CopyDesktopIconImageSourceAbi(void** outLogo) {
    if (!outLogo || g_hookDrain.IsUnloading()) {
        return false;
    }
    *outLogo = nullptr;
    try {
        if (!Window::Current()) {
            return false;
        }
        if (!EnsureDesktopIconBitmapOnUiThread() || !g_desktopIconBitmap) {
            return false;
        }
        Media::ImageSource imgSrc = g_desktopIconBitmap.as<Media::ImageSource>();
        winrt::copy_to_abi(imgSrc, *outLogo);
        return *outLogo != nullptr;
    } catch (...) {
        *outLogo = nullptr;
        return false;
    }
}

void ApplyLogoToAllAppsItem(DependencyObject const& itemRoot,
                            Media::Imaging::WriteableBitmap const& bmp) {
    if (!itemRoot || !bmp) {
        return;
    }
    std::vector<DependencyObject> stack;
    stack.push_back(itemRoot);
    while (!stack.empty()) {
        DependencyObject node = stack.back();
        stack.pop_back();
        if (!node) {
            continue;
        }
        if (auto img = node.try_as<Controls::Image>()) {
            img.Source(bmp);
            img.Stretch(Media::Stretch::Uniform);
            return;
        }
        const int count = Media::VisualTreeHelper::GetChildrenCount(node);
        for (int i = 0; i < count; ++i) {
            stack.push_back(Media::VisualTreeHelper::GetChild(node, i));
        }
    }
}

[[maybe_unused]] void AttachAllAppsContextMenu(FrameworkElement const& fe) {
    if (!fe) {
        return;
    }
    const uintptr_t feId = GetComIdentity(winrt::get_unknown(fe));
    if (feId == 0) {
        return;
    }
    for (uintptr_t existing : g_allAppsMenuAttached) {
        if (existing == feId) {
            return;
        }
    }
    g_allAppsMenuAttached.push_back(feId);
    fe.ContextRequested([](UIElement const& sender,
                           Input::ContextRequestedEventArgs const& args) {
        if (g_hookDrain.IsUnloading()) {
            return;
        }
        auto feSender = sender.try_as<FrameworkElement>();
        if (!feSender) {
            return;
        }
        const uintptr_t synthAppId = g_syntheticAppVmIdentity.load(std::memory_order_acquire);
        auto dc = feSender.DataContext();
        if (synthAppId == 0 || !dc || GetComIdentity(winrt::get_unknown(dc)) != synthAppId) {
            return;
        }
        try {
            Controls::MenuFlyout flyout;
            try {
                auto res = Application::Current().Resources();
                if (res && res.HasKey(winrt::box_value(L"ContextMenuFlyoutPresenterStyle"))) {
                    if (auto st = res.Lookup(winrt::box_value(L"ContextMenuFlyoutPresenterStyle"))
                                      .try_as<Style>()) {
                        flyout.MenuFlyoutPresenterStyle(st);
                    }
                }
            } catch (...) {
            }
            Controls::MenuFlyoutItem item;
            Controls::FontIcon icon;
            icon.FontFamily(Media::FontFamily(L"Segoe MDL2 Assets"));
            if (StartSyntheticTile::IsSyntheticDesktopTilePinned()) {
                item.Text(L"Unpin from Start");
                icon.Glyph(L"\uE77A");
                item.Click([](IInspectable const&, RoutedEventArgs const&) {
                    StartSyntheticTile::UnpinSyntheticDesktopTile();
                });
            } else {
                item.Text(L"Pin to Start");
                icon.Glyph(L"\uE718");
                item.Click([](IInspectable const&, RoutedEventArgs const&) {
                    StartSyntheticTile::PinSyntheticDesktopTile();
                });
            }
            item.Icon(icon);
            flyout.Items().Append(item);
            Point pt{};
            if (args.TryGetPosition(feSender, pt)) {
                flyout.ShowAt(feSender, pt);
            } else {
                flyout.ShowAt(feSender);
            }
            args.Handled(true);
        } catch (...) {
        }
    });
}

Media::Stretch ResolveStretchMode() {
    switch (static_cast<TileStretchMode>(
        g_stretchMode.load(std::memory_order_relaxed))) {
        case TileStretchMode::Uniform:
            return Media::Stretch::Uniform;
        case TileStretchMode::Fill:
            return Media::Stretch::Fill;
        default:
            return Media::Stretch::UniformToFill;
    }
}

bool SubtreeHasNestedSelectorItem(DependencyObject const& root) {
    std::vector<DependencyObject> stack;
    const int rootCount = Media::VisualTreeHelper::GetChildrenCount(root);
    for (int i = 0; i < rootCount; ++i) {
        stack.push_back(Media::VisualTreeHelper::GetChild(root, i));
    }
    while (!stack.empty()) {
        DependencyObject node = stack.back();
        stack.pop_back();
        if (!node) {
            continue;
        }
        if (node.try_as<Controls::Primitives::SelectorItem>()) {
            return true;
        }
        const int count = Media::VisualTreeHelper::GetChildrenCount(node);
        for (int i = 0; i < count; ++i) {
            stack.push_back(Media::VisualTreeHelper::GetChild(node, i));
        }
    }
    return false;
}

bool SubtreeHasMatchingLabel(DependencyObject const& root,
                             const std::wstring& targetName) {
    std::vector<DependencyObject> stack;
    stack.push_back(root);
    while (!stack.empty()) {
        DependencyObject node = stack.back();
        stack.pop_back();
        if (!node) {
            continue;
        }
        if (auto fe = node.try_as<FrameworkElement>()) {
            if (_wcsicmp(fe.Name().c_str(), kOverlayName) == 0) {
                continue;
            }
        }
        if (auto tb = node.try_as<Controls::TextBlock>()) {
            const std::wstring text = TrimWhitespace(tb.Text().c_str());
            if (_wcsicmp(text.c_str(), targetName.c_str()) == 0) {
                return true;
            }
        }
        const int count = Media::VisualTreeHelper::GetChildrenCount(node);
        for (int i = 0; i < count; ++i) {
            stack.push_back(Media::VisualTreeHelper::GetChild(node, i));
        }
    }
    return false;
}

Controls::Panel FindOverlayHostPanel(DependencyObject const& tileRoot) {
    Controls::Grid bestPanel{nullptr};
    double bestArea = -1.0;
    std::vector<DependencyObject> queue;
    queue.push_back(tileRoot);
    size_t head = 0;
    while (head < queue.size()) {
        DependencyObject node = queue[head++];
        if (!node) {
            continue;
        }
        if (auto fe = node.try_as<FrameworkElement>()) {
            if (fe.Visibility() != Visibility::Visible) {
                continue;
            }
        }
        if (auto panel = node.try_as<Controls::Grid>()) {
            if (_wcsicmp(panel.Name().c_str(), kOverlayName) != 0) {
                const double area = panel.ActualWidth() * panel.ActualHeight();
                if (!bestPanel || area > bestArea) {
                    bestPanel = panel;
                    bestArea = area;
                }
            }
        }
        const int count = Media::VisualTreeHelper::GetChildrenCount(node);
        for (int i = 0; i < count; ++i) {
            queue.push_back(Media::VisualTreeHelper::GetChild(node, i));
        }
    }
    return bestPanel;
}

void RemoveStaleOverlaysExcept(DependencyObject const& tileRoot,
                               Controls::Panel const& keepPanel) {
    std::vector<DependencyObject> stack;
    stack.push_back(tileRoot);
    while (!stack.empty()) {
        DependencyObject node = stack.back();
        stack.pop_back();
        if (!node) {
            continue;
        }
        if (auto panel = node.try_as<Controls::Panel>()) {
            if (panel != keepPanel) {
                auto children = panel.Children();
                for (int32_t i = static_cast<int32_t>(children.Size()) - 1; i >= 0; --i) {
                    if (auto fe = children.GetAt(static_cast<uint32_t>(i)).try_as<FrameworkElement>()) {
                        if (_wcsicmp(fe.Name().c_str(), kOverlayName) == 0) {
                            children.RemoveAt(static_cast<uint32_t>(i));
                        }
                    }
                }
            }
        }
        const int count = Media::VisualTreeHelper::GetChildrenCount(node);
        for (int i = 0; i < count; ++i) {
            stack.push_back(Media::VisualTreeHelper::GetChild(node, i));
        }
    }
}

void ApplyOverlayToPanel(Controls::Panel const& hostPanel,
                         Media::Imaging::WriteableBitmap const& bmp,
                         const std::wstring& labelText) {
    if (!hostPanel || !bmp) {
        return;
    }

    // Windows 8/8.1 hides the 'Desktop' label on Small (1x1) tiles (~48x48 DIPs).
    const bool isSmallTile =
        hostPanel.ActualWidth() > 0.0 && hostPanel.ActualHeight() > 0.0 &&
        hostPanel.ActualWidth() < 75.0 && hostPanel.ActualHeight() < 75.0;
    const Visibility labelVis =
        (g_showLabel.load(std::memory_order_relaxed) && !isSmallTile)
            ? Visibility::Visible
            : Visibility::Collapsed;

    Controls::Grid existing{nullptr};
    auto children = hostPanel.Children();
    for (uint32_t i = 0; i < children.Size(); ++i) {
        if (auto grid = children.GetAt(i).try_as<Controls::Grid>()) {
            if (_wcsicmp(grid.Name().c_str(), kOverlayName) == 0) {
                existing = grid;
                break;
            }
        }
    }

    if (!existing) {
        Controls::Grid overlay;
        overlay.Name(kOverlayName);
        overlay.IsHitTestVisible(false);
        overlay.HorizontalAlignment(HorizontalAlignment::Stretch);
        overlay.VerticalAlignment(VerticalAlignment::Stretch);
        overlay.Background(Media::SolidColorBrush(
            winrt::Windows::UI::Color{0xFF, 0x1F, 0x1F, 0x1F}));
        Controls::Canvas::SetZIndex(overlay, 100);

        if (auto parentGrid = hostPanel.try_as<Controls::Grid>()) {
            const uint32_t rows = parentGrid.RowDefinitions().Size();
            const uint32_t cols = parentGrid.ColumnDefinitions().Size();
            if (rows > 1) {
                Controls::Grid::SetRow(overlay, 0);
                Controls::Grid::SetRowSpan(overlay, static_cast<int32_t>(rows));
            }
            if (cols > 1) {
                Controls::Grid::SetColumn(overlay, 0);
                Controls::Grid::SetColumnSpan(overlay, static_cast<int32_t>(cols));
            }
        }

        Shapes::Rectangle rect;
        rect.Name(L"WindhawkDesktopLiveTileRect");
        rect.IsHitTestVisible(false);
        rect.HorizontalAlignment(HorizontalAlignment::Stretch);
        rect.VerticalAlignment(VerticalAlignment::Stretch);
        Media::ImageBrush brush;
        brush.ImageSource(bmp);
        brush.Stretch(ResolveStretchMode());
        rect.Fill(brush);
        overlay.Children().Append(rect);

        Shapes::Rectangle scrim;
        scrim.Name(L"WindhawkDesktopLiveTileScrim");
        scrim.IsHitTestVisible(false);
        scrim.Height(36.0);
        scrim.VerticalAlignment(VerticalAlignment::Bottom);
        scrim.HorizontalAlignment(HorizontalAlignment::Stretch);
        scrim.Visibility(labelVis);
        Media::LinearGradientBrush grad;
        grad.StartPoint(Point{0.0f, 0.0f});
        grad.EndPoint(Point{0.0f, 1.0f});
        Media::GradientStop stop0;
        stop0.Color(winrt::Windows::UI::Color{0x00, 0x00, 0x00, 0x00});
        stop0.Offset(0.0);
        Media::GradientStop stop1;
        stop1.Color(winrt::Windows::UI::Color{0x99, 0x00, 0x00, 0x00});
        stop1.Offset(1.0);
        grad.GradientStops().Append(stop0);
        grad.GradientStops().Append(stop1);
        scrim.Fill(grad);
        overlay.Children().Append(scrim);

        Controls::TextBlock caption;
        caption.Name(L"WindhawkDesktopLiveTileCaption");
        caption.IsHitTestVisible(false);
        caption.Text(hstring(labelText));
        caption.Foreground(Media::SolidColorBrush(
            winrt::Windows::UI::Color{0xFF, 0xFF, 0xFF, 0xFF}));
        caption.FontFamily(Media::FontFamily(L"Segoe UI"));
        caption.FontSize(12.0);
        caption.VerticalAlignment(VerticalAlignment::Bottom);
        caption.HorizontalAlignment(HorizontalAlignment::Left);
        caption.Margin(Thickness{8.0, 0.0, 8.0, 6.0});
        caption.TextTrimming(TextTrimming::CharacterEllipsis);
        caption.Visibility(labelVis);
        overlay.Children().Append(caption);

        children.Append(overlay);
        return;
    }

    // Update existing overlay brush and Small/Medium/Wide/Large label visibility.
    Controls::Canvas::SetZIndex(existing, 100);
    for (uint32_t i = 0; i < existing.Children().Size(); ++i) {
        auto child = existing.Children().GetAt(i);
        if (auto rect = child.try_as<Shapes::Rectangle>()) {
            if (_wcsicmp(rect.Name().c_str(), L"WindhawkDesktopLiveTileRect") == 0) {
                Media::ImageBrush brush;
                brush.ImageSource(bmp);
                brush.Stretch(ResolveStretchMode());
                rect.Fill(brush);
            } else if (_wcsicmp(rect.Name().c_str(), L"WindhawkDesktopLiveTileScrim") == 0) {
                rect.Visibility(labelVis);
            }
        } else if (auto caption = child.try_as<Controls::TextBlock>()) {
            if (_wcsicmp(caption.Name().c_str(), L"WindhawkDesktopLiveTileCaption") == 0) {
                caption.Text(hstring(labelText));
                caption.Visibility(labelVis);
            }
        }
    }
}

void ApplyDesktopTileOnUiThread(void*) {
    if (g_hookDrain.IsUnloading()) {
        return;
    }

    if (!EnsureCachedBitmapOnUiThread() || !g_cachedBitmap) {
        return;
    }

    try {
        auto window = Window::Current();
        if (!window) {
            return;
        }
        auto root = window.Content().try_as<DependencyObject>();
        if (!root) {
            return;
        }

        const std::wstring targetName = GetConfiguredTileName();
        unsigned int applied = 0;

        std::vector<DependencyObject> stack;
        stack.push_back(root);
        while (!stack.empty()) {
            DependencyObject node = stack.back();
            stack.pop_back();
            if (!node) {
                continue;
            }

            bool matchedTile = false;
            if (auto fe = node.try_as<FrameworkElement>()) {
                if (_wcsicmp(fe.Name().c_str(), kOverlayName) == 0) {
                    continue;
                }
                const uintptr_t synthAppId =
                    g_showInAllApps.load(std::memory_order_relaxed)
                        ? g_syntheticAppVmIdentity.load(std::memory_order_acquire)
                        : 0;
                if (synthAppId != 0 &&
                    node.try_as<Controls::Primitives::SelectorItem>() &&
                    !SubtreeHasNestedSelectorItem(fe)) {
                    auto dc = fe.DataContext();
                    if (dc && GetComIdentity(winrt::get_unknown(dc)) == synthAppId) {
                        if (EnsureDesktopIconBitmapOnUiThread() && g_desktopIconBitmap) {
                            ApplyLogoToAllAppsItem(fe, g_desktopIconBitmap);
                            ++applied;
                        }
                        matchedTile = true;
                    }
                }

                const double w = fe.ActualWidth();
                const double h = fe.ActualHeight();
                // Tile containers in Windows 10 Start are GridViewItem / tile
                // elements at least 48x48 DIPs (small tile is ~48x48, medium
                // ~100x100, wide ~204x100, large ~204x204).
                if (!matchedTile && w >= 48.0 && h >= 48.0 && w <= 640.0 && h <= 640.0) {
                    const std::wstring clsName(winrt::get_class_name(node).c_str());
                    // Individual tiles are TileListViewItem / GridViewItem, so only
                    // exclude group containers here and rely on !SubtreeHasNestedSelectorItem
                    // to ensure we only overlay leaf tiles.
                    const bool isGroupOrList =
                        clsName.find(L"Group") != std::wstring::npos;
                    bool isTileContainer = false;
                    if (!isGroupOrList) {
                        isTileContainer = static_cast<bool>(
                            node.try_as<Controls::Primitives::SelectorItem>());
                        if (!isTileContainer && node.try_as<Controls::ContentControl>()) {
                            if (clsName.find(L"Tile") != std::wstring::npos ||
                                clsName.find(L"tile") != std::wstring::npos) {
                                isTileContainer = true;
                            }
                        }
                    }
                    if (isTileContainer && !SubtreeHasNestedSelectorItem(fe)) {
                        const uintptr_t synthId =
                            g_injectSyntheticTile.load(std::memory_order_relaxed)
                                ? g_syntheticVmIdentity.load(std::memory_order_acquire)
                                : 0;
                        bool isTarget = false;
                        if (synthId != 0) {
                            auto dc = fe.DataContext();
                            if (dc && GetComIdentity(winrt::get_unknown(dc)) == synthId) {
                                isTarget = true;
                            }
                        } else {
                            const std::wstring autoName = TrimWhitespace(
                                Automation::AutomationProperties::GetName(fe).c_str());
                            if (_wcsicmp(autoName.c_str(), targetName.c_str()) == 0 ||
                                SubtreeHasMatchingLabel(fe, targetName)) {
                                isTarget = true;
                            }
                        }
                        if (isTarget) {
                            if (auto hostPanel = FindOverlayHostPanel(fe)) {
                                RemoveStaleOverlaysExcept(fe, hostPanel);
                                ApplyOverlayToPanel(hostPanel, g_cachedBitmap,
                                                    targetName);
                                ++applied;
                                matchedTile = true;
                            }
                        } else {
                            RemoveStaleOverlaysExcept(fe, Controls::Panel{nullptr});
                        }
                    }
                }
            }

            if (matchedTile) {
                continue;
            }
            const int count = Media::VisualTreeHelper::GetChildrenCount(node);
            for (int i = 0; i < count; ++i) {
                stack.push_back(Media::VisualTreeHelper::GetChild(node, i));
            }
        }

        if (applied > 0) {
            DiagLog(L"Applied wallpaper gen=%u to %u '%ls' tile(s)",
                    g_cachedBitmapGen, applied, targetName.c_str());
        }
    } catch (...) {
        DiagLog(L"Exception while walking Start XAML tree");
    }
}

void RemoveDesktopTileOnUiThread(void*) {
    g_cachedBitmap = nullptr;
    g_desktopIconBitmap = nullptr;
    g_allAppsMenuAttached.clear();
    g_cachedBitmapGen = 0;
    try {
        auto window = Window::Current();
        if (!window) {
            return;
        }
        auto root = window.Content().try_as<DependencyObject>();
        if (!root) {
            return;
        }
        std::vector<DependencyObject> stack;
        stack.push_back(root);
        while (!stack.empty()) {
            DependencyObject node = stack.back();
            stack.pop_back();
            if (!node) {
                continue;
            }
            if (auto panel = node.try_as<Controls::Panel>()) {
                auto children = panel.Children();
                for (int i = static_cast<int>(children.Size()) - 1; i >= 0; --i) {
                    if (auto fe = children.GetAt(static_cast<uint32_t>(i))
                                      .try_as<FrameworkElement>()) {
                        if (_wcsicmp(fe.Name().c_str(), kOverlayName) == 0) {
                            children.RemoveAt(static_cast<uint32_t>(i));
                        }
                    }
                }
            }
            const int count = Media::VisualTreeHelper::GetChildrenCount(node);
            for (int i = 0; i < count; ++i) {
                stack.push_back(Media::VisualTreeHelper::GetChild(node, i));
            }
        }
    } catch (...) {
    }
}

HANDLE g_watcherThread = nullptr;
HANDLE g_stopEvent = nullptr;
HANDLE g_reapplyEvent = nullptr;
std::atomic<bool> g_forceOverlayReapply{false};

[[maybe_unused]] void TriggerOverlayReapply() {
    g_forceOverlayReapply.store(true, std::memory_order_release);
    if (g_reapplyEvent) {
        SetEvent(g_reapplyEvent);
    }
}

DWORD WINAPI WatcherThreadProc(LPVOID) {
    bool wasVisible = false;
    uint32_t lastAppliedGen = 0;
    HANDLE updatedEvt = nullptr;

    while (WaitForSingleObject(g_stopEvent, 0) == WAIT_TIMEOUT) {
        if (!updatedEvt) {
            updatedEvt = OpenEventW(SYNCHRONIZE, FALSE, kUpdatedEventName);
        }

        HANDLE waits[3] = {g_stopEvent, g_reapplyEvent, updatedEvt};
        const DWORD waitCount = updatedEvt ? 3u : 2u;
        const DWORD waitRes =
            WaitForMultipleObjects(waitCount, waits, FALSE, 1200);
        if (waitRes == WAIT_OBJECT_0) {
            break;
        }

        const bool reapplyFired = (waitRes == WAIT_OBJECT_0 + 1);
        if (reapplyFired) {
            // Give XAML a short window to finish swapping tile size templates.
            if (WaitForSingleObject(g_stopEvent, 120) == WAIT_OBJECT_0) {
                break;
            }
        }

        HWND coreHwnd = FindOwnCoreWindow();
        if (!coreHwnd) {
            wasVisible = false;
            continue;
        }

        const bool isVisible = IsWindowVisible(coreHwnd) != FALSE;
        const bool eventFired = (updatedEvt && waitRes == WAIT_OBJECT_0 + 2);
        const bool justOpened = isVisible && !wasVisible;
        wasVisible = isVisible;

        if (!isVisible && !eventFired && !reapplyFired) {
            continue;
        }

        uint32_t peekGen = 0;
        const bool hasSnap = ReadSharedWallpaperGeneration(peekGen);
        const bool forced = g_forceOverlayReapply.exchange(false, std::memory_order_acq_rel) || reapplyFired;
        if (hasSnap && (justOpened || eventFired || forced || peekGen != lastAppliedGen)) {
            if (RunOnWindowThreadSync(coreHwnd, ApplyDesktopTileOnUiThread, nullptr)) {
                lastAppliedGen = peekGen;
            }
            if (reapplyFired) {
                // Second pass after layout animation settles.
                if (WaitForSingleObject(g_stopEvent, 220) == WAIT_OBJECT_0) {
                    break;
                }
                RunOnWindowThreadSync(coreHwnd, ApplyDesktopTileOnUiThread, nullptr);
            }
        }
    }

    if (updatedEvt) {
        CloseHandle(updatedEvt);
    }
    return 0;
}

bool Start() {
    g_stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    g_reapplyEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!g_stopEvent || !g_reapplyEvent) {
        if (g_stopEvent) { CloseHandle(g_stopEvent); g_stopEvent = nullptr; }
        if (g_reapplyEvent) { CloseHandle(g_reapplyEvent); g_reapplyEvent = nullptr; }
        return false;
    }
    g_watcherThread =
        CreateThread(nullptr, 0, WatcherThreadProc, nullptr, 0, nullptr);
    if (!g_watcherThread) {
        CloseHandle(g_stopEvent);
        g_stopEvent = nullptr;
        CloseHandle(g_reapplyEvent);
        g_reapplyEvent = nullptr;
        return false;
    }
    return true;
}

void Stop() {
    if (g_stopEvent) {
        SetEvent(g_stopEvent);
    }
    bool watcherExited = true;
    if (g_watcherThread) {
        if (WaitForSingleObject(g_watcherThread, 4000) != WAIT_OBJECT_0) {
            g_hookDrain.PinCurrentModule(reinterpret_cast<const void*>(&Stop));
            watcherExited = false;
        }
        CloseHandle(g_watcherThread);
        g_watcherThread = nullptr;
    }
    HWND coreHwnd = FindOwnCoreWindow();
    if (coreHwnd) {
        RunOnWindowThreadSync(coreHwnd, RemoveDesktopTileOnUiThread, nullptr);
    }
    if (watcherExited) {
        if (g_reapplyEvent) {
            CloseHandle(g_reapplyEvent);
            g_reapplyEvent = nullptr;
        }
        if (g_stopEvent) {
            CloseHandle(g_stopEvent);
            g_stopEvent = nullptr;
        }
    }
}

}  // namespace StartTileRenderer

// ============================================================================
// StartMenuExperienceHost half (Option 3A): Native synthetic Desktop tile in
// StartUI_.dll / StartUI.dll via public Microsoft symbol hooks
// ============================================================================

namespace StartSyntheticTile {

#if defined(_M_AMD64) || defined(__x86_64__)

struct TileRect {
    float x;
    float y;
    float width;
    float height;
};

struct MsvcSharedPtr {
    void* ptr;
    void* rep;
};

using ExtractData_t = void(__fastcall*)(void* tileData, void* perFrameData, void* outData);
using TileDataDtor_t = void(__fastcall*)(void* data);
using TileGroupViewModelCtor_t = void*(__fastcall*)(
    void* self, void* tileDataCollection, void* callback, int gridState, void* perFrameData);
using CreateTile_t = void*(__fastcall*)(void* groupVm, const void* extractedTileData);
using OnTileAdded_t = void(__fastcall*)(void* groupVm, void* tileViewModel);
using TileVmOnActivated_t = void(__fastcall*)(void* tileVm, void* param);
using TileVmOnUpdated_t = void(__fastcall*)(void* tileVm, void* sender, void* args);
using TileVmUpdateModel_t = void(__fastcall*)(void* tileVm, const TileRect* rect);
using TileVmOnVerbAgg_t = void(__fastcall*)(void* tileVm, void* payload);
using GroupMoveTile_t = void(__fastcall*)(
    void* groupVm, const GUID* tileId, const TileRect* rect, bool animate);
using InitializeLayout_t = void(__fastcall*)(void* groupVm);
using ResolveGroupName_t = HSTRING(__fastcall*)(void* groupVm, void* tileDataCollection);
using AppExtract_t = MsvcSharedPtr*(__fastcall*)(MsvcSharedPtr* outSp, void* tileData);
using CreateAppItemVm_t = void*(__fastcall*)(void* factory, MsvcSharedPtr* spByVal);
using AllAppsInitialItemsAdded_t = void(__fastcall*)(void* allAppsVm, void* sender, void* items);
using AllAppsInsert_t = void(__fastcall*)(void* allAppsVm, void* appItemVm);
using AppsListItemActivate_t = void(__fastcall*)(void* pane, void* sender, void* args);
using AppItemGetLogoAbi_t = HRESULT(__fastcall*)(void* self, void** outLogo);
using LoadLibraryExW_t = HMODULE(WINAPI*)(LPCWSTR lpLibFileName, HANDLE hFile, DWORD dwFlags);

ExtractData_t g_origExtractData = nullptr;
TileDataDtor_t g_fnTileDataDtor = nullptr;
TileGroupViewModelCtor_t g_origGroupCtor = nullptr;
CreateTile_t g_fnCreateTile = nullptr;
OnTileAdded_t g_fnOnTileAdded = nullptr;
TileVmOnActivated_t g_origOnActivated = nullptr;
TileVmOnUpdated_t g_origOnUpdated = nullptr;
TileVmOnUpdated_t g_origOnLifecycleUpdated = nullptr;
TileVmUpdateModel_t g_origUpdateModel = nullptr;
TileVmOnVerbAgg_t g_origOnVerbAggregation = nullptr;
GroupMoveTile_t g_origMoveTile = nullptr;
InitializeLayout_t g_origInitializeLayout = nullptr;
ResolveGroupName_t g_origResolveGroupName = nullptr;
AppExtract_t g_origAppExtract = nullptr;
CreateAppItemVm_t g_origCreateAppItemVm = nullptr;
AllAppsInitialItemsAdded_t g_origAllAppsInitialItemsAdded = nullptr;
AllAppsInsert_t g_fnAllAppsInsert = nullptr;
AppsListItemActivate_t g_origAppsListItemActivate = nullptr;
AppItemGetLogoAbi_t g_origAppGetLogoAbi = nullptr;
using GetCollectionTileNoThrow_t = void*(__fastcall*)(void* itemVm);
using GetUnifiedTileNoThrow_t = void*(__fastcall*)(void* itemVm);
using OnVerbExecute_t = void(__fastcall*)(void* perFrameData, void* tileVerb,
                                          int verbCommandId, void* itemVm,
                                          void* targetElement, int verbSource,
                                          bool isKeyboard);
using ExecuteVerbDirectly_t = void(__fastcall*)(void* itemVm, void* verbName,
                                                void* args);
using GetOrderedSupportedTileSizesAbi_t = HRESULT(__fastcall*)(void* self,
                                                               void** outSizes);
using RemoveTileElementAt_t = void(__fastcall*)(void* groupVm, uint32_t index);
using CommitLayoutChanges_t = void(__fastcall*)(void* groupVm);
using PopulateContextMenu_t = void(__fastcall*)(void* self, int verbSource,
                                                int verbInputSource, void* target,
                                                void* verbs, void* groupNames);
using StyleContextMenu_t = void(__fastcall*)(void* self, void* items);
using LoadDefaultVisuals_t = void(__fastcall*)(void* appSpaceVm, int assetSize);
using LoadSmallLogo_t = void(__fastcall*)(void* tileVm);
using CmdVerbAggregation_t = void(__fastcall*)(void* provider, void* payload);
using CreateAppSpaceViewModel_t = void*(__fastcall*)(void* tileVm, void* tileData, void* perFrameData);

GetCollectionTileNoThrow_t g_origGetCollectionTile = nullptr;
GetUnifiedTileNoThrow_t g_origGetUnifiedTile = nullptr;
OnVerbExecute_t g_origOnVerbExecute = nullptr;
ExecuteVerbDirectly_t g_origExecuteVerbDirectly = nullptr;
GetOrderedSupportedTileSizesAbi_t g_origGetOrderedSupportedTileSizesAbi = nullptr;
RemoveTileElementAt_t g_fnRemoveTileElementAt = nullptr;
CommitLayoutChanges_t g_fnCommitLayoutChanges = nullptr;
PopulateContextMenu_t g_origPopulateContextMenu = nullptr;
StyleContextMenu_t g_origStyleContextMenu = nullptr;
LoadDefaultVisuals_t g_origLoadDefaultVisuals = nullptr;
LoadSmallLogo_t g_origLoadSmallLogo = nullptr;
CmdVerbAggregation_t g_origCmdVerbAggregation = nullptr;
CreateAppSpaceViewModel_t g_origCreateAppSpaceViewModel = nullptr;
std::atomic<uintptr_t> g_syntheticAppSpaceIdentity{0};
LoadLibraryExW_t g_origLoadLibraryExW = nullptr;

std::atomic<bool> g_hooksInstalled{false};
std::atomic<bool> g_syntheticInjected{false};
std::atomic<bool> g_syntheticAppInjected{false};
std::atomic<void*> g_stockFactory{nullptr};
std::mutex g_installMtx;
std::mutex g_pendingMtx;
void* g_pendingGroupVm = nullptr;
void* g_pendingDonorTileData = nullptr;
void* g_pendingPerFrameData = nullptr;
void* g_fallbackDonorTileData = nullptr;
void* g_allAppsDonorTileData = nullptr;
void* g_injectedGroupVm = nullptr;
void* g_savedPerFrameData = nullptr;

thread_local bool t_inGroupCtor = false;
thread_local int t_menuTargetKind = 0;  // 0=other, 1=Desktop tile, 2=Desktop All Apps
thread_local bool t_inCmdVerbAggregation = false;
thread_local bool t_inSyntheticInject = false;
thread_local bool t_inSyntheticAppInject = false;
thread_local void* t_donorTileData = nullptr;
thread_local void* t_donorPerFrameData = nullptr;
thread_local std::wstring t_currentGroupName;

bool IsDesktopTileGuid(const GUID* guid) {
    return guid && std::memcmp(guid, &kDesktopTileGuid, sizeof(GUID)) == 0;
}

bool IsSyntheticDesktopTileVm(const void* tileVm) {
    if (!tileVm) {
        return false;
    }
    const auto* guid = reinterpret_cast<const GUID*>(
        reinterpret_cast<const uint8_t*>(tileVm) + 0x118);
    return IsDesktopTileGuid(guid);
}

bool IsSyntheticDesktopTileComPtr(void* comPtr) {
    if (!comPtr) {
        return false;
    }
    const uintptr_t tileId = g_syntheticVmIdentity.load(std::memory_order_acquire);
    return tileId != 0 && GetComIdentity(comPtr) == tileId;
}

bool IsSyntheticDesktopAppComPtr(void* comPtr) {
    if (!comPtr) {
        return false;
    }
    const uintptr_t appId = g_syntheticAppVmIdentity.load(std::memory_order_acquire);
    return appId != 0 && GetComIdentity(comPtr) == appId;
}

bool IsSyntheticDesktopItemComPtr(void* comPtr) {
    if (!comPtr) {
        return false;
    }
    const uintptr_t id = GetComIdentity(comPtr);
    if (id == 0) {
        return false;
    }
    const uintptr_t tileId = g_syntheticVmIdentity.load(std::memory_order_acquire);
    const uintptr_t appId = g_syntheticAppVmIdentity.load(std::memory_order_acquire);
    return (tileId != 0 && id == tileId) || (appId != 0 && id == appId);
}

void GetConfiguredTileSize(float& w, float& h) {
    switch (g_tileSize.load(std::memory_order_relaxed)) {
        case TileSizePreset::Small:
            w = 1.0f;
            h = 1.0f;
            break;
        case TileSizePreset::Medium:
            w = 2.0f;
            h = 2.0f;
            break;
        case TileSizePreset::Large:
            w = 4.0f;
            h = 4.0f;
            break;
        case TileSizePreset::Wide:
        default:
            w = 4.0f;
            h = 2.0f;
            break;
    }
}

void SignalExplorerShowDesktop() {
    HANDLE evt = OpenEventW(EVENT_MODIFY_STATE, FALSE, kShowDesktopEventName);
    if (evt) {
        SetEvent(evt);
        CloseHandle(evt);
        DiagLog(L"Signaled explorer ShowDesktop event from synthetic Desktop tile");
    } else {
        DiagLog(L"Failed to open ShowDesktop event (err=%lu)", GetLastError());
    }
}

void __fastcall HookExtractData(void* tileData, void* perFrameData, void* outData) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    g_origExtractData(tileData, perFrameData, outData);
    if (t_inGroupCtor && !t_inSyntheticInject && !t_donorTileData &&
        tileData && perFrameData && outData &&
        reinterpret_cast<const uint8_t*>(outData)[0x2C] == 0) {
        reinterpret_cast<::IUnknown*>(tileData)->AddRef();
        reinterpret_cast<::IUnknown*>(perFrameData)->AddRef();
        t_donorTileData = tileData;
        t_donorPerFrameData = perFrameData;
    }
}

void TryInjectSyntheticTile(void* groupVm, void* donorTileData, void* perFrameData) {
    if (!groupVm || !donorTileData || !perFrameData ||
        !g_origExtractData || !g_fnTileDataDtor || !g_fnCreateTile || !g_fnOnTileAdded) {
        return;
    }
    bool expected = false;
    if (!g_syntheticInjected.compare_exchange_strong(expected, true, std::memory_order_acq_rel)) {
        return;
    }

    t_inSyntheticInject = true;
    struct alignas(16) SynthTileStorage {
        uint8_t data[512]{};
        uint64_t canary = 0x574844544C495645ULL;
    };
    auto synthStorage = std::make_unique<SynthTileStorage>();
    uint8_t* synthBuf = synthStorage->data;
    bool extracted = false;
    try {
        g_origExtractData(donorTileData, perFrameData, synthBuf);
        extracted = true;
        if (synthStorage->canary != 0x574844544C495645ULL) {
            DiagLog(L"TileData canary corrupted; aborting synthetic injection");
            g_syntheticInjected.store(false, std::memory_order_release);
        } else {
            std::memcpy(synthBuf + 0x00, &kDesktopTileGuid, sizeof(GUID));

            const float col = static_cast<float>(g_tileColumn.load(std::memory_order_relaxed));
            const float row = static_cast<float>(g_tileRow.load(std::memory_order_relaxed));
            float w = 4.0f;
            float h = 2.0f;
            GetConfiguredTileSize(w, h);
            std::memcpy(synthBuf + 0x10, &col, sizeof(float));
            std::memcpy(synthBuf + 0x14, &row, sizeof(float));
            std::memcpy(synthBuf + 0x18, &w, sizeof(float));
            std::memcpy(synthBuf + 0x1C, &h, sizeof(float));
            synthBuf[0x2C] = 0;

            auto* displayNameSlot = reinterpret_cast<HSTRING*>(synthBuf + 0x38);
            if (*displayNameSlot) {
                WindowsDeleteString(*displayNameSlot);
                *displayNameSlot = nullptr;
            }
            const std::wstring tileName = GetConfiguredTileName();
            WindowsCreateString(tileName.c_str(),
                                static_cast<UINT32>(tileName.size()),
                                displayNameSlot);

            void* synthVm = g_fnCreateTile(groupVm, synthBuf);
            if (synthVm) {
                {
                    std::lock_guard<std::mutex> lk(g_pendingMtx);
                    if (g_injectedGroupVm != groupVm) {
                        if (g_injectedGroupVm) {
                            reinterpret_cast<::IUnknown*>(g_injectedGroupVm)->Release();
                        }
                        g_injectedGroupVm = groupVm;
                        reinterpret_cast<::IUnknown*>(g_injectedGroupVm)->AddRef();
                    }
                    if (g_savedPerFrameData != perFrameData) {
                        if (g_savedPerFrameData) {
                            reinterpret_cast<::IUnknown*>(g_savedPerFrameData)->Release();
                        }
                        g_savedPerFrameData = perFrameData;
                        reinterpret_cast<::IUnknown*>(g_savedPerFrameData)->AddRef();
                    }
                }
                g_syntheticVmIdentity.store(GetComIdentity(synthVm),
                                            std::memory_order_release);
                void* synthAppSpace = *reinterpret_cast<void* const*>(
                    reinterpret_cast<const uint8_t*>(synthVm) + 0x230);
                g_syntheticAppSpaceIdentity.store(
                    synthAppSpace ? GetComIdentity(synthAppSpace) : 0,
                    std::memory_order_release);
                g_fnOnTileAdded(groupVm, synthVm);
                reinterpret_cast<::IUnknown*>(synthVm)->Release();
                DiagLog(L"Injected native synthetic Desktop tile (%ls, %.0fx%.0f at %.0f,%.0f)",
                        tileName.c_str(), w, h, col, row);
            } else {
                g_syntheticInjected.store(false, std::memory_order_release);
                DiagLog(L"CreateTile returned null for synthetic Desktop tile");
            }
        }
    } catch (...) {
        g_syntheticInjected.store(false, std::memory_order_release);
        DiagLog(L"Exception during synthetic Desktop tile injection");
    }

    if (extracted) {
        g_fnTileDataDtor(synthBuf);
    }
    t_inSyntheticInject = false;
}

HSTRING __fastcall HookResolveGroupName(void* groupVm, void* tileDataCollection) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    HSTRING name = g_origResolveGroupName(groupVm, tileDataCollection);
    if (t_inGroupCtor && name) {
        UINT32 len = 0;
        if (PCWSTR buf = WindowsGetStringRawBuffer(name, &len)) {
            t_currentGroupName.assign(buf, len);
        }
    }
    return name;
}

void* __fastcall HookTileGroupViewModelCtor(
    void* self, void* tileDataCollection, void* callback,
    int gridState, void* perFrameData) {
    wh_common::ActiveHookGuard guard(g_hookDrain);

    const bool wantInject =
        g_injectSyntheticTile.load(std::memory_order_relaxed) &&
        !g_syntheticInjected.load(std::memory_order_acquire) &&
        !t_inGroupCtor;

    if (wantInject) {
        t_inGroupCtor = true;
        t_donorTileData = nullptr;
        t_donorPerFrameData = nullptr;
        t_currentGroupName.clear();
    }

    void* result = g_origGroupCtor(self, tileDataCollection, callback, gridState, perFrameData);

    if (wantInject) {
        void* donor = t_donorTileData;
        void* ownedFrameData = t_donorPerFrameData;
        const std::wstring groupName = TrimWhitespace(t_currentGroupName);
        t_inGroupCtor = false;
        t_donorTileData = nullptr;
        t_donorPerFrameData = nullptr;
        t_currentGroupName.clear();

        const std::wstring targetGroup = GetConfiguredTargetGroupName();
        const bool groupMatches =
            targetGroup.empty() ||
            (_wcsicmp(groupName.c_str(), targetGroup.c_str()) == 0);

        // Keep a fallback donor ITileData* from any group in case the target
        // group is empty or All Apps needs a donor.
        if (donor) {
            std::lock_guard<std::mutex> lk(g_pendingMtx);
            if (!g_fallbackDonorTileData) {
                reinterpret_cast<::IUnknown*>(donor)->AddRef();
                g_fallbackDonorTileData = donor;
            }
        }

        // Do NOT call OnTileAdded during TileGroupViewModel ctor: OnTileAdded
        // inserts into m_layoutResolver immediately, which causes the subsequent
        // _InitializeLayout() pass to throw E_INVALIDARG (duplicate tile ID).
        // Defer injection until _InitializeLayout() finishes on this group.
        bool stored = false;
        if (groupMatches && result && (ownedFrameData || perFrameData)) {
            std::lock_guard<std::mutex> lk(g_pendingMtx);
            void* effectiveDonor = donor ? donor : g_fallbackDonorTileData;
            if (effectiveDonor && !g_pendingDonorTileData &&
                !g_syntheticInjected.load(std::memory_order_acquire)) {
                g_pendingGroupVm = result;
                if (donor) {
                    g_pendingDonorTileData = donor;
                    stored = true;
                } else {
                    reinterpret_cast<::IUnknown*>(effectiveDonor)->AddRef();
                    g_pendingDonorTileData = effectiveDonor;
                }
                if (ownedFrameData) {
                    g_pendingPerFrameData = ownedFrameData;
                    ownedFrameData = nullptr;
                } else {
                    reinterpret_cast<::IUnknown*>(perFrameData)->AddRef();
                    g_pendingPerFrameData = perFrameData;
                }
                DiagLog(L"Selected Start group '%ls' for synthetic Desktop tile",
                        groupName.c_str());
            }
        }
        if (!stored && donor) {
            reinterpret_cast<::IUnknown*>(donor)->Release();
        }
        if (ownedFrameData) {
            reinterpret_cast<::IUnknown*>(ownedFrameData)->Release();
        }
    }

    return result;
}

void __fastcall HookInitializeLayout(void* groupVm) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    g_origInitializeLayout(groupVm);

    if (!groupVm || !g_injectSyntheticTile.load(std::memory_order_relaxed) ||
        g_syntheticInjected.load(std::memory_order_acquire)) {
        return;
    }

    void* donor = nullptr;
    void* frameData = nullptr;
    {
        std::lock_guard<std::mutex> lk(g_pendingMtx);
        if (g_pendingDonorTileData && g_pendingPerFrameData &&
            (g_pendingGroupVm == nullptr || g_pendingGroupVm == groupVm)) {
            donor = g_pendingDonorTileData;
            frameData = g_pendingPerFrameData;
            g_pendingGroupVm = nullptr;
            g_pendingDonorTileData = nullptr;
            g_pendingPerFrameData = nullptr;
        }
    }

    if (donor && frameData) {
        TryInjectSyntheticTile(groupVm, donor, frameData);
        reinterpret_cast<::IUnknown*>(donor)->Release();
        reinterpret_cast<::IUnknown*>(frameData)->Release();
    }
}

void __fastcall HookOnActivated(void* tileVm, void* param) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    if (IsSyntheticDesktopTileVm(tileVm)) {
        SignalExplorerShowDesktop();
        return;
    }
    g_origOnActivated(tileVm, param);
}

void __fastcall HookOnUpdated(void* tileVm, void* sender, void* args) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    if (IsSyntheticDesktopTileVm(tileVm)) {
        return;
    }
    g_origOnUpdated(tileVm, sender, args);
}

void __fastcall HookOnLifecycleUpdated(void* tileVm, void* sender, void* args) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    if (IsSyntheticDesktopTileVm(tileVm)) {
        return;
    }
    g_origOnLifecycleUpdated(tileVm, sender, args);
}

void __fastcall HookUpdateModel(void* tileVm, const TileRect* rect) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    if (IsSyntheticDesktopTileVm(tileVm)) {
        if (rect) {
            // Keep TileViewModel's in-memory rect in sync without writing back to donor TileData.
            std::memcpy(reinterpret_cast<uint8_t*>(tileVm) + 0x218, rect, sizeof(TileRect));
            DiagLog(L"Synthetic Desktop tile moved/resized in memory: (%.0f,%.0f %.0fx%.0f)",
                    rect->x, rect->y, rect->width, rect->height);
        }
        StartTileRenderer::TriggerOverlayReapply();
        return;
    }
    g_origUpdateModel(tileVm, rect);
}

void* __fastcall HookGetCollectionTileNoThrow(void* itemVm) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    if (IsSyntheticDesktopItemComPtr(itemVm)) {
        return nullptr;
    }
    return g_origGetCollectionTile(itemVm);
}

void* __fastcall HookGetUnifiedTileNoThrow(void* itemVm) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    if (IsSyntheticDesktopTileComPtr(itemVm)) {
        return nullptr;
    }
    if (IsSyntheticDesktopAppComPtr(itemVm)) {
        if (t_inCmdVerbAggregation) {
            return g_origGetUnifiedTile(itemVm);
        }
        return nullptr;
    }
    return g_origGetUnifiedTile(itemVm);
}

void __fastcall HookOnVerbExecute(void* perFrameData, void* tileVerb,
                                  int verbCommandId, void* itemVm,
                                  void* targetElement, int verbSource,
                                  bool isKeyboard) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    if (IsSyntheticDesktopItemComPtr(itemVm)) {
        DiagLog(L"Blocked donor shell verb (id=%d) on synthetic Desktop item", verbCommandId);
        return;
    }
    g_origOnVerbExecute(perFrameData, tileVerb, verbCommandId, itemVm,
                        targetElement, verbSource, isKeyboard);
}

void __fastcall HookExecuteVerbDirectly(void* itemVm, void* verbName, void* args) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    if (IsSyntheticDesktopItemComPtr(itemVm)) {
        DiagLog(L"Blocked direct donor verb execution on synthetic Desktop item");
        return;
    }
    g_origExecuteVerbDirectly(itemVm, verbName, args);
}

HRESULT __fastcall HookGetOrderedSupportedTileSizesAbi(void* self, void** outSizes) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    if (outSizes && IsSyntheticDesktopTileComPtr(self)) {
        try {
            auto sizes = winrt::single_threaded_vector<winrt::Windows::Foundation::Size>({
                winrt::Windows::Foundation::Size{1.0f, 1.0f},
                winrt::Windows::Foundation::Size{2.0f, 2.0f},
                winrt::Windows::Foundation::Size{4.0f, 2.0f},
                winrt::Windows::Foundation::Size{4.0f, 4.0f},
            });
            *outSizes = winrt::detach_abi(sizes);
            return S_OK;
        } catch (...) {
        }
    }
    return g_origGetOrderedSupportedTileSizesAbi(self, outSizes);
}

bool IsSyntheticDesktopTilePinned() {
    return g_syntheticVmIdentity.load(std::memory_order_acquire) != 0;
}

void UnpinSyntheticDesktopTile() {
    const uintptr_t synthId = g_syntheticVmIdentity.load(std::memory_order_acquire);
    void* groupVm = nullptr;
    {
        std::lock_guard<std::mutex> lk(g_pendingMtx);
        groupVm = g_injectedGroupVm;
        if (groupVm) {
            reinterpret_cast<::IUnknown*>(groupVm)->AddRef();
        }
    }
    if (!groupVm || synthId == 0 || !g_fnRemoveTileElementAt) {
        if (groupVm) reinterpret_cast<::IUnknown*>(groupVm)->Release();
        return;
    }
    try {
        // TileGroupViewModel::m_tiles is IVector<ITileViewModel> at +0x118.
        void* tilesVecAbi = *reinterpret_cast<void**>(
            reinterpret_cast<uint8_t*>(groupVm) + 0x118);
        if (tilesVecAbi) {
            winrt::Windows::Foundation::IInspectable vecInsp{nullptr};
            winrt::copy_from_abi(vecInsp, tilesVecAbi);
            if (auto vec = vecInsp.try_as<winrt::Windows::Foundation::Collections::IVector<winrt::Windows::Foundation::IInspectable>>()) {
                const uint32_t count = vec.Size();
                for (uint32_t i = 0; i < count; ++i) {
                    auto item = vec.GetAt(i);
                    if (item && GetComIdentity(winrt::get_unknown(item)) == synthId) {
                        g_fnRemoveTileElementAt(groupVm, i);
                        if (g_fnCommitLayoutChanges) {
                            g_fnCommitLayoutChanges(groupVm);
                        }
                        g_syntheticVmIdentity.store(0, std::memory_order_release);
    g_syntheticAppSpaceIdentity.store(0, std::memory_order_release);
                        g_syntheticInjected.store(false, std::memory_order_release);
                        DiagLog(L"Unpinned synthetic Desktop tile from Start");
                        break;
                    }
                }
            }
        }
    } catch (...) {
        DiagLog(L"Exception while unpinning synthetic Desktop tile");
    }
    reinterpret_cast<::IUnknown*>(groupVm)->Release();
}

void PinSyntheticDesktopTile() {
    if (g_syntheticVmIdentity.load(std::memory_order_acquire) != 0) {
        return;
    }
    void* groupVm = nullptr;
    void* donor = nullptr;
    void* frameData = nullptr;
    {
        std::lock_guard<std::mutex> lk(g_pendingMtx);
        groupVm = g_injectedGroupVm;
        donor = g_fallbackDonorTileData ? g_fallbackDonorTileData : g_allAppsDonorTileData;
        frameData = g_savedPerFrameData;
        if (groupVm) reinterpret_cast<::IUnknown*>(groupVm)->AddRef();
        if (donor) reinterpret_cast<::IUnknown*>(donor)->AddRef();
        if (frameData) reinterpret_cast<::IUnknown*>(frameData)->AddRef();
    }
    if (groupVm && donor && frameData) {
        TryInjectSyntheticTile(groupVm, donor, frameData);
        if (g_fnCommitLayoutChanges) {
            g_fnCommitLayoutChanges(groupVm);
        }
        StartTileRenderer::TriggerOverlayReapply();
    }
    if (groupVm) reinterpret_cast<::IUnknown*>(groupVm)->Release();
    if (donor) reinterpret_cast<::IUnknown*>(donor)->Release();
    if (frameData) reinterpret_cast<::IUnknown*>(frameData)->Release();
}

int ClassifyContextMenuTarget(void* target) {
    if (!target) {
        return 0;
    }
    if (IsSyntheticDesktopTileComPtr(target)) {
        return 1;
    }
    if (IsSyntheticDesktopAppComPtr(target)) {
        return 2;
    }
    try {
        winrt::Windows::Foundation::IInspectable insp{nullptr};
        winrt::copy_from_abi(insp, target);
        if (auto fe = insp.try_as<winrt::Windows::UI::Xaml::FrameworkElement>()) {
            if (auto dc = fe.DataContext()) {
                void* dcPtr = winrt::get_unknown(dc);
                if (IsSyntheticDesktopTileComPtr(dcPtr)) {
                    return 1;
                }
                if (IsSyntheticDesktopAppComPtr(dcPtr)) {
                    return 2;
                }
            }
        }
    } catch (...) {
    }
    return 0;
}

void __fastcall HookPopulateContextMenu(void* self, int verbSource,
                                        int verbInputSource, void* target,
                                        void* verbs, void* groupNames) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    // StartUI calls StyleContextMenu immediately *after* PopulateContextMenu
    // returns on the same thread, so keep t_menuTargetKind armed until
    // HookStyleContextMenu consumes it.
    t_menuTargetKind = ClassifyContextMenuTarget(target);
    g_origPopulateContextMenu(self, verbSource, verbInputSource, target, verbs, groupNames);
}

void __fastcall HookStyleContextMenu(void* self, void* itemsAbi) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    // Consume immediately so recursive StyleContextMenu calls for submenus
    // (such as Resize) do not duplicate the Pin/Unpin entry.
    const int menuKind = t_menuTargetKind;
    t_menuTargetKind = 0;
    if (menuKind != 0 && itemsAbi) {
        try {
            winrt::Windows::Foundation::IInspectable insp{nullptr};
            winrt::copy_from_abi(insp, itemsAbi);
            if (auto items = insp.try_as<winrt::Windows::Foundation::Collections::IVector<winrt::Windows::UI::Xaml::Controls::MenuFlyoutItemBase>>()) {
                if (menuKind == 2) {
                    items.Clear();
                }
                const bool isPinned = (g_syntheticVmIdentity.load(std::memory_order_acquire) != 0);
                winrt::Windows::UI::Xaml::Controls::MenuFlyoutItem item;
                winrt::Windows::UI::Xaml::Controls::FontIcon icon;
                icon.FontFamily(winrt::Windows::UI::Xaml::Media::FontFamily(L"Segoe MDL2 Assets"));
                if (menuKind == 1 || isPinned) {
                    item.Text(L"Unpin from Start");
                    icon.Glyph(L"\uE77A");
                    item.Click([](winrt::Windows::Foundation::IInspectable const&,
                                  winrt::Windows::UI::Xaml::RoutedEventArgs const&) {
                        UnpinSyntheticDesktopTile();
                    });
                } else {
                    item.Text(L"Pin to Start");
                    icon.Glyph(L"\uE718");
                    item.Click([](winrt::Windows::Foundation::IInspectable const&,
                                  winrt::Windows::UI::Xaml::RoutedEventArgs const&) {
                        PinSyntheticDesktopTile();
                    });
                }
                item.Icon(icon);
                items.InsertAt(0, item);
                DiagLog(L"Inserted '%ls' into Desktop context menu (kind=%d)",
                        item.Text().c_str(), menuKind);
            }
        } catch (...) {
        }
    }
    g_origStyleContextMenu(self, itemsAbi);
}

void* __fastcall HookCreateAppSpaceViewModel(void* tileVm, void* tileData,
                                             void* perFrameData) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    // TileViewModel::OnRealizing lazily creates AppSpaceViewModel after CreateTile.
    // Let StartUI construct a valid AppSpaceViewModel (some bindings assume non-null),
    // but suppress LoadDefaultVisuals during construction and capture its COM identity
    // so subsequent LoadDefaultVisuals calls on Desktop never touch donor ITileData.
    if (t_inSyntheticInject || IsSyntheticDesktopTileComPtr(tileVm)) {
        const bool prev = t_inSyntheticInject;
        t_inSyntheticInject = true;
        void* appSpace = g_origCreateAppSpaceViewModel(tileVm, tileData, perFrameData);
        t_inSyntheticInject = prev;
        if (appSpace) {
            g_syntheticAppSpaceIdentity.store(GetComIdentity(appSpace),
                                              std::memory_order_release);
        }
        return appSpace;
    }
    return g_origCreateAppSpaceViewModel(tileVm, tileData, perFrameData);
}

void __fastcall HookLoadDefaultVisuals(void* appSpaceVm, int assetSize) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    if (t_inSyntheticInject) {
        return;
    }
    const uintptr_t synthAppSpaceId =
        g_syntheticAppSpaceIdentity.load(std::memory_order_acquire);
    if (synthAppSpaceId != 0 && appSpaceVm &&
        GetComIdentity(appSpaceVm) == synthAppSpaceId) {
        return;
    }
    g_origLoadDefaultVisuals(appSpaceVm, assetSize);
}

void __fastcall HookLoadSmallLogo(void* tileVm) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    if (t_inSyntheticInject || IsSyntheticDesktopTileVm(tileVm)) {
        return;
    }
    g_origLoadSmallLogo(tileVm);
}

void __fastcall HookCmdVerbAggregation(void* provider, void* payload) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    const bool prev = t_inCmdVerbAggregation;
    t_inCmdVerbAggregation = true;
    g_origCmdVerbAggregation(provider, payload);
    t_inCmdVerbAggregation = prev;
}

void __fastcall HookOnVerbAggregationEvent(void* tileVm, void* payload) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    if (IsSyntheticDesktopTileVm(tileVm)) {
        return;
    }
    g_origOnVerbAggregation(tileVm, payload);
}

void __fastcall HookMoveTile(void* groupVm, const GUID* tileId,
                             const TileRect* rect, bool animate) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    if (IsDesktopTileGuid(tileId)) {
        return;
    }
    g_origMoveTile(groupVm, tileId, rect, animate);
}

MsvcSharedPtr* __fastcall HookAppExtract(MsvcSharedPtr* outSp, void* tileData) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    MsvcSharedPtr* res = g_origAppExtract(outSp, tileData);
    if (!t_inSyntheticAppInject && tileData &&
        g_showInAllApps.load(std::memory_order_relaxed)) {
        std::lock_guard<std::mutex> lk(g_pendingMtx);
        if (!g_allAppsDonorTileData) {
            reinterpret_cast<::IUnknown*>(tileData)->AddRef();
            g_allAppsDonorTileData = tileData;
        }
    }
    return res;
}

void* __fastcall HookCreateAppItemViewModel(void* factory, MsvcSharedPtr* spByVal) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    if (factory && !g_stockFactory.load(std::memory_order_acquire)) {
        g_stockFactory.store(factory, std::memory_order_release);
    }
    return g_origCreateAppItemVm(factory, spByVal);
}

void TryInjectSyntheticAllAppsEntry(void* allAppsVm) {
    if (!allAppsVm || !g_showInAllApps.load(std::memory_order_relaxed) ||
        !g_origAppExtract || !g_origCreateAppItemVm || !g_fnAllAppsInsert) {
        return;
    }

    void* factory = g_stockFactory.load(std::memory_order_acquire);
    void* donor = nullptr;
    {
        std::lock_guard<std::mutex> lk(g_pendingMtx);
        donor = g_allAppsDonorTileData ? g_allAppsDonorTileData : g_fallbackDonorTileData;
        if (donor) {
            reinterpret_cast<::IUnknown*>(donor)->AddRef();
        }
    }
    if (!factory || !donor) {
        if (donor) {
            reinterpret_cast<::IUnknown*>(donor)->Release();
        }
        return;
    }

    bool expected = false;
    if (!g_syntheticAppInjected.compare_exchange_strong(
            expected, true, std::memory_order_acq_rel)) {
        reinterpret_cast<::IUnknown*>(donor)->Release();
        return;
    }

    t_inSyntheticAppInject = true;
    try {
        const std::wstring tileName = GetConfiguredTileName();
        MsvcSharedPtr sp{};
        g_origAppExtract(&sp, donor);
        if (sp.ptr) {
            auto* entry = reinterpret_cast<uint8_t*>(sp.ptr);
            auto replaceHstring = [&](size_t offset) {
                auto* slot = reinterpret_cast<HSTRING*>(entry + offset);
                if (*slot) {
                    WindowsDeleteString(*slot);
                    *slot = nullptr;
                }
                WindowsCreateString(tileName.c_str(),
                                    static_cast<UINT32>(tileName.size()),
                                    slot);
            };
            // AppItemEntryData: +0x40 = DisplayName, +0x50 = SortName.
            replaceHstring(0x40);
            replaceHstring(0x50);

            // CreateAppItemViewModel takes std::shared_ptr by value and
            // releases sp.rep before returning.
            void* synthAppVm = g_origCreateAppItemVm(factory, &sp);
            if (synthAppVm) {
                g_syntheticAppVmIdentity.store(GetComIdentity(synthAppVm),
                                               std::memory_order_release);
                g_fnAllAppsInsert(allAppsVm, synthAppVm);
                reinterpret_cast<::IUnknown*>(synthAppVm)->Release();
                DiagLog(L"Injected synthetic '%ls' entry into All Apps", tileName.c_str());
            } else {
                g_syntheticAppInjected.store(false, std::memory_order_release);
                DiagLog(L"CreateAppItemViewModel returned null for synthetic Desktop entry");
            }
        } else {
            g_syntheticAppInjected.store(false, std::memory_order_release);
        }
    } catch (...) {
        g_syntheticAppInjected.store(false, std::memory_order_release);
        DiagLog(L"Exception during synthetic All Apps Desktop entry injection");
    }
    t_inSyntheticAppInject = false;
    reinterpret_cast<::IUnknown*>(donor)->Release();
}

void __fastcall HookAllAppsInitialItemsAdded(void* allAppsVm, void* sender, void* items) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    g_origAllAppsInitialItemsAdded(allAppsVm, sender, items);
    TryInjectSyntheticAllAppsEntry(allAppsVm);
}

void __fastcall HookAppsListItemActivate(void* pane, void* sender, void* args) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    const uintptr_t synthAppId = g_syntheticAppVmIdentity.load(std::memory_order_acquire);
    if (synthAppId != 0 && args) {
        try {
            if (GetComIdentity(args) == synthAppId) {
                SignalExplorerShowDesktop();
                return;
            }
            winrt::Windows::Foundation::IInspectable insp{nullptr};
            winrt::copy_from_abi(insp, args);
            if (auto clickArgs = insp.try_as<Controls::ItemClickEventArgs>()) {
                if (auto clicked = clickArgs.ClickedItem()) {
                    if (GetComIdentity(winrt::get_unknown(clicked)) == synthAppId) {
                        SignalExplorerShowDesktop();
                        return;
                    }
                }
            }
        } catch (...) {
        }
    }
    g_origAppsListItemActivate(pane, sender, args);
}

HRESULT __fastcall HookAppGetLogoAbi(void* self, void** outLogo) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    const uintptr_t synthAppId = g_syntheticAppVmIdentity.load(std::memory_order_acquire);
    if (synthAppId != 0 && self && outLogo && GetComIdentity(self) == synthAppId) {
        if (StartTileRenderer::CopyDesktopIconImageSourceAbi(outLogo)) {
            return S_OK;
        }
    }
    return g_origAppGetLogoAbi(self, outLogo);
}

HMODULE FindStartUiModule() {
    if (HMODULE mod = GetModuleHandleW(L"StartUI_.dll")) {
        return mod;
    }
    return GetModuleHandleW(L"StartUI.dll");
}

bool InstallStartUiHooks(HMODULE startUiMod, bool applyNow) {
    if (!startUiMod) {
        return false;
    }
    std::lock_guard<std::mutex> lk(g_installMtx);
    if (g_hookDrain.IsUnloading() || g_hooksInstalled.load(std::memory_order_acquire)) {
        return true;
    }

    struct SymEntry {
        const wchar_t* decorated;
        void* addr;
    };
    SymEntry syms[] = {
        {L"?ExtractData@TileDataExtractor@StartUI@@YAXPE$AAUITileData@2@PE$AAUIPerFrameData@2@PEAUTileData@12@@Z", nullptr},
        {L"??1TileData@TileDataExtractor@StartUI@@QEAA@XZ", nullptr},
        {L"??0TileGroupViewModel@StartUI@@QE$AAA@PE$AAUITileDataCollection@1@PE$AAUITileGroupViewModelCallback@1@W4TileGridState@TileGridCommon@1@PE$AAUIPerFrameData@1@@Z", nullptr},
        {L"?CreateTile@TileGroupViewModel@StartUI@@AE$AAAPE$AAUITileViewModel@2@AEBUTileData@TileDataExtractor@2@@Z", nullptr},
        {L"?OnTileAdded@TileGroupViewModel@StartUI@@AE$AAAXPE$AAUITileViewModel@2@@Z", nullptr},
        {L"?OnActivated@TileViewModel@StartUI@@AE$AAAXPE$AAVObject@Platform@@@Z", nullptr},
        {L"?OnUpdated@TileViewModel@StartUI@@AE$AAAXPE$AAUITileData@2@0@Z", nullptr},
        {L"?OnLifecycleUpdated@TileViewModel@StartUI@@AE$AAAXPE$AAUITileData@2@0@Z", nullptr},
        {L"?UpdateModel@TileViewModel@StartUI@@AE$AAAXAEBVRect@Foundation@Windows@@@Z", nullptr},
        {L"?OnVerbAggregationEvent@TileViewModel@StartUI@@AE$AAAXPE$AAUBaseEventPayload@2@@Z", nullptr},
        {L"?_MoveTile@TileGroupViewModel@StartUI@@AE$AAAXVGuid@Platform@@VRect@Foundation@Windows@@_N@Z", nullptr},
        {L"?_InitializeLayout@TileGroupViewModel@StartUI@@AE$AAAXXZ", nullptr},
        {L"?ResolveGroupName@TileGroupViewModel@StartUI@@AE$AAAPE$AAVString@Platform@@PE$AAUITileDataCollection@2@@Z", nullptr},
        {L"?Extract@AppItemViewModel@StartUI@@SA?AV?$shared_ptr@UAppItemEntryData@StartUI@@@std@@PE$AAUITileData@2@@Z", nullptr},
        {L"?CreateAppItemViewModel@StockObjectFactory@StartUI@@UEAAPE$AAUIAppItemViewModel@2@V?$shared_ptr@UAppItemEntryData@StartUI@@@std@@@Z", nullptr},
        {L"?InitialItemsAdded@AllAppsViewModel@StartUI@@QE$AAAXPE$AAVObject@Platform@@PE$AAU?$IVector@PE$AAUIAppItemViewModel@StartUI@@@Collections@Foundation@Windows@@@Z", nullptr},
        {L"?Insert@AllAppsViewModel@StartUI@@AE$AAAXPE$AAUIAppItemViewModel@2@@Z", nullptr},
        {L"?AppsList_ItemActivate@AllAppsPane@StartUI@@AE$AAAXPE$AAVObject@Platform@@0@Z", nullptr},
        {L"?__abi_StartUI_IAppItemViewModel____abi_get_Logo@?QIAppItemViewModel@StartUI@@AppItemViewModel@2@UE$AAAJPEAPE$AAVImageSource@Media@Xaml@UI@Windows@@@Z", nullptr},
        {L"?GetCollectionTileNoThrow@CommandingVerbProvider@StartUI@@CAPE$AAUICollectionTile@UnifiedTile@Shell@WindowsInternal@@PE$AAUIItemViewModel@2@@Z", nullptr},
        {L"?GetUnifiedTileNoThrow@CommandingVerbProvider@StartUI@@CAPE$AAUIUnifiedTile@UnifiedTile@Shell@WindowsInternal@@PE$AAUIItemViewModel@2@@Z", nullptr},
        {L"?OnVerbExecute@CommandingVerbProvider@StartUI@@CAXPE$AAUIPerFrameData@2@PE$AAVTileVerb@UnifiedTile@Shell@WindowsInternal@@W4VerbCommandId@2@PE$AAUIItemViewModel@2@PE$AAVFrameworkElement@Xaml@UI@Windows@@W4VerbSource@2@_N@Z", nullptr},
        {L"?ExecuteVerbDirectly@CommandingVerbProvider@StartUI@@SAXPE$AAUIItemViewModel@2@PE$AAVString@Platform@@1@Z", nullptr},
        {L"?__abi_StartUI_ITileViewModel____abi_GetOrderedSupportedTileSizes@?QITileViewModel@StartUI@@TileViewModel@2@UE$AAAJPEAPE$AAU?$IVector@VSize@Foundation@Windows@@@Collections@Foundation@Windows@@@Z", nullptr},
        {L"?_RemoveTileElementAt@TileGroupViewModel@StartUI@@AE$AAAXI@Z", nullptr},
        {L"?_CommitLayoutChanges@TileGroupViewModel@StartUI@@AE$AAAXXZ", nullptr},
        {L"?PopulateContextMenu@ContextMenuBehavior@StartUI@@AE$AAAXW4VerbSource@2@W4VerbInputSource@2@PE$AAVObject@Platform@@PE$AAU?$IVector@PE$AAUVerbDelegateCommandPayload@StartUI@@@Collections@Foundation@Windows@@PE$AAU?$IMap@W4VerbGroupId@StartUI@@PE$AAVString@Platform@@@89Windows@@@Z", nullptr},
        {L"?StyleContextMenu@ContextMenuBehavior@StartUI@@AE$AAAXPE$AAU?$IVector@PE$AAVMenuFlyoutItemBase@Controls@Xaml@UI@Windows@@@Collections@Foundation@Windows@@@Z", nullptr},
        {L"?LoadDefaultVisuals@AppSpaceViewModel@StartUI@@AE$AAAXW4TileAssetImageSize@2@@Z", nullptr},
        {L"?LoadSmallLogo@TileViewModel@StartUI@@IE$AAAXXZ", nullptr},
        {L"?OnVerbAggregationEvent@?QICommandingVerbProvider@StartUI@@CommandingVerbProvider@2@UE$AAAXPE$AAUBaseEventPayload@2@@Z", nullptr},
        {L"?CreateAppSpaceViewModel@AppSpaceViewModelFactory@StartUI@@SAPE$AAUIAppSpaceViewModel@2@PE$AAUITileViewModel@2@PE$AAUITileData@2@PE$AAUIPerFrameData@2@@Z", nullptr},
    };
    constexpr size_t kSymCount = sizeof(syms) / sizeof(syms[0]);
    size_t foundCount = 0;

    WH_FIND_SYMBOL_OPTIONS opts{};
    opts.optionsSize = sizeof(opts);
    opts.noUndecoratedSymbols = TRUE;
    WH_FIND_SYMBOL sym{};
    HANDLE search = Wh_FindFirstSymbol(startUiMod, &opts, &sym);
    if (!search) {
        DiagLog(L"Wh_FindFirstSymbol failed for StartUI module (symbols unavailable)");
        return false;
    }

    do {
        PCWSTR dec = (sym.symbolDecorated && *sym.symbolDecorated)
                         ? sym.symbolDecorated
                         : sym.symbol;
        if (!dec) {
            continue;
        }
        for (size_t i = 0; i < kSymCount; ++i) {
            if (!syms[i].addr && wcscmp(dec, syms[i].decorated) == 0) {
                syms[i].addr = sym.address;
                ++foundCount;
                break;
            }
        }
    } while (foundCount < kSymCount && Wh_FindNextSymbol(search, &sym));
    Wh_FindCloseSymbol(search);

    if (!syms[0].addr || !syms[1].addr || !syms[2].addr ||
        !syms[3].addr || !syms[4].addr || !syms[5].addr || !syms[11].addr) {
        DiagLog(L"Missing required StartUI symbols (found %u/%u); falling back to pinned-tile overlay only",
                static_cast<unsigned>(foundCount), static_cast<unsigned>(kSymCount));
        return false;
    }

    g_fnTileDataDtor = reinterpret_cast<TileDataDtor_t>(syms[1].addr);
    g_fnCreateTile = reinterpret_cast<CreateTile_t>(syms[3].addr);
    g_fnOnTileAdded = reinterpret_cast<OnTileAdded_t>(syms[4].addr);

    std::vector<void*> queuedHooks;
    auto queueHook = [&](void* target, void* hook, void** orig) -> bool {
        if (!Wh_SetFunctionHook(target, hook, orig)) {
            return false;
        }
        queuedHooks.push_back(target);
        return true;
    };

    if (!queueHook(syms[0].addr, reinterpret_cast<void*>(HookExtractData),
                   reinterpret_cast<void**>(&g_origExtractData)) ||
        !queueHook(syms[2].addr, reinterpret_cast<void*>(HookTileGroupViewModelCtor),
                   reinterpret_cast<void**>(&g_origGroupCtor)) ||
        !queueHook(syms[5].addr, reinterpret_cast<void*>(HookOnActivated),
                   reinterpret_cast<void**>(&g_origOnActivated)) ||
        !queueHook(syms[11].addr, reinterpret_cast<void*>(HookInitializeLayout),
                   reinterpret_cast<void**>(&g_origInitializeLayout))) {
        for (void* t : queuedHooks) {
            Wh_RemoveFunctionHook(t);
        }
        DiagLog(L"Failed to queue required StartUI hooks; rolled back partial hooks");
        return false;
    }

    if (syms[6].addr) {
        Wh_SetFunctionHook(syms[6].addr, reinterpret_cast<void*>(HookOnUpdated),
                           reinterpret_cast<void**>(&g_origOnUpdated));
    }
    if (syms[7].addr) {
        Wh_SetFunctionHook(syms[7].addr, reinterpret_cast<void*>(HookOnLifecycleUpdated),
                           reinterpret_cast<void**>(&g_origOnLifecycleUpdated));
    }
    if (syms[8].addr) {
        Wh_SetFunctionHook(syms[8].addr, reinterpret_cast<void*>(HookUpdateModel),
                           reinterpret_cast<void**>(&g_origUpdateModel));
    }
    if (syms[9].addr) {
        Wh_SetFunctionHook(syms[9].addr, reinterpret_cast<void*>(HookOnVerbAggregationEvent),
                           reinterpret_cast<void**>(&g_origOnVerbAggregation));
    }
    if (syms[10].addr) {
        Wh_SetFunctionHook(syms[10].addr, reinterpret_cast<void*>(HookMoveTile),
                           reinterpret_cast<void**>(&g_origMoveTile));
    }

    if (syms[12].addr) {
        Wh_SetFunctionHook(syms[12].addr, reinterpret_cast<void*>(HookResolveGroupName),
                           reinterpret_cast<void**>(&g_origResolveGroupName));
    }

    // Optional All Apps synthetic Desktop entry hooks (v0.2.0).
    if (g_showInAllApps.load(std::memory_order_relaxed) &&
        syms[13].addr && syms[14].addr && syms[15].addr && syms[16].addr && syms[17].addr) {
        g_fnAllAppsInsert = reinterpret_cast<AllAppsInsert_t>(syms[16].addr);
        Wh_SetFunctionHook(syms[13].addr, reinterpret_cast<void*>(HookAppExtract),
                           reinterpret_cast<void**>(&g_origAppExtract));
        Wh_SetFunctionHook(syms[14].addr, reinterpret_cast<void*>(HookCreateAppItemViewModel),
                           reinterpret_cast<void**>(&g_origCreateAppItemVm));
        Wh_SetFunctionHook(syms[15].addr, reinterpret_cast<void*>(HookAllAppsInitialItemsAdded),
                           reinterpret_cast<void**>(&g_origAllAppsInitialItemsAdded));
        Wh_SetFunctionHook(syms[17].addr, reinterpret_cast<void*>(HookAppsListItemActivate),
                           reinterpret_cast<void**>(&g_origAppsListItemActivate));
        if (syms[18].addr) {
            Wh_SetFunctionHook(syms[18].addr, reinterpret_cast<void*>(HookAppGetLogoAbi),
                               reinterpret_cast<void**>(&g_origAppGetLogoAbi));
        }
    }

    // Context-menu isolation & full 4-size resize support (Win8/8.1 parity).
    if (syms[19].addr) {
        Wh_SetFunctionHook(syms[19].addr, reinterpret_cast<void*>(HookGetCollectionTileNoThrow),
                           reinterpret_cast<void**>(&g_origGetCollectionTile));
    }
    if (syms[20].addr) {
        Wh_SetFunctionHook(syms[20].addr, reinterpret_cast<void*>(HookGetUnifiedTileNoThrow),
                           reinterpret_cast<void**>(&g_origGetUnifiedTile));
    }
    if (syms[21].addr) {
        Wh_SetFunctionHook(syms[21].addr, reinterpret_cast<void*>(HookOnVerbExecute),
                           reinterpret_cast<void**>(&g_origOnVerbExecute));
    }
    if (syms[22].addr) {
        Wh_SetFunctionHook(syms[22].addr, reinterpret_cast<void*>(HookExecuteVerbDirectly),
                           reinterpret_cast<void**>(&g_origExecuteVerbDirectly));
    }
    if (syms[23].addr) {
        Wh_SetFunctionHook(syms[23].addr, reinterpret_cast<void*>(HookGetOrderedSupportedTileSizesAbi),
                           reinterpret_cast<void**>(&g_origGetOrderedSupportedTileSizesAbi));
    }
    if (syms[24].addr) {
        g_fnRemoveTileElementAt = reinterpret_cast<RemoveTileElementAt_t>(syms[24].addr);
    }
    if (syms[25].addr) {
        g_fnCommitLayoutChanges = reinterpret_cast<CommitLayoutChanges_t>(syms[25].addr);
    }
    if (syms[26].addr) {
        Wh_SetFunctionHook(syms[26].addr, reinterpret_cast<void*>(HookPopulateContextMenu),
                           reinterpret_cast<void**>(&g_origPopulateContextMenu));
    }
    if (syms[27].addr) {
        Wh_SetFunctionHook(syms[27].addr, reinterpret_cast<void*>(HookStyleContextMenu),
                           reinterpret_cast<void**>(&g_origStyleContextMenu));
    }
    if (syms[28].addr) {
        Wh_SetFunctionHook(syms[28].addr, reinterpret_cast<void*>(HookLoadDefaultVisuals),
                           reinterpret_cast<void**>(&g_origLoadDefaultVisuals));
    }
    if (syms[29].addr) {
        Wh_SetFunctionHook(syms[29].addr, reinterpret_cast<void*>(HookLoadSmallLogo),
                           reinterpret_cast<void**>(&g_origLoadSmallLogo));
    }
    if (syms[30].addr) {
        Wh_SetFunctionHook(syms[30].addr, reinterpret_cast<void*>(HookCmdVerbAggregation),
                           reinterpret_cast<void**>(&g_origCmdVerbAggregation));
    }
    if (syms[31].addr) {
        Wh_SetFunctionHook(syms[31].addr, reinterpret_cast<void*>(HookCreateAppSpaceViewModel),
                           reinterpret_cast<void**>(&g_origCreateAppSpaceViewModel));
    }

    if (applyNow) {
        Wh_ApplyHookOperations();
    }

    g_hooksInstalled.store(true, std::memory_order_release);
    DiagLog(L"Installed StartUI synthetic Desktop tile hooks (%u/%u symbols)",
            static_cast<unsigned>(foundCount), static_cast<unsigned>(kSymCount));
    return true;
}

std::atomic<bool> g_deferredInstallQueued{false};
std::atomic<LONG> g_deferredInstallInFlight{0};

DWORD WINAPI DeferredStartUiHookInstallProc(LPVOID param) {
    HMODULE mod = reinterpret_cast<HMODULE>(param);
    struct Guard {
        HMODULE pinnedMod;
        ~Guard() {
            if (pinnedMod) {
                FreeLibrary(pinnedMod);
            }
            g_deferredInstallQueued.store(false, std::memory_order_release);
            g_deferredInstallInFlight.fetch_sub(1, std::memory_order_acq_rel);
        }
    } guard{mod};
    if (mod && !g_hookDrain.IsUnloading()) {
        InstallStartUiHooks(mod, true);
    }
    return 0;
}

void DrainDeferredHookInstall() {
    const ULONGLONG deadline = GetTickCount64() + 2000;
    while (g_deferredInstallInFlight.load(std::memory_order_acquire) > 0 &&
           GetTickCount64() < deadline) {
        Sleep(1);
    }
    if (g_deferredInstallInFlight.load(std::memory_order_acquire) > 0) {
        g_hookDrain.PinCurrentModule(
            reinterpret_cast<const void*>(&DrainDeferredHookInstall));
        DiagLog(L"Timed out waiting for deferred StartUI hook install worker; pinning module");
    }
}

HMODULE WINAPI HookLoadLibraryExW(LPCWSTR lpLibFileName, HANDLE hFile, DWORD dwFlags) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    HMODULE mod = g_origLoadLibraryExW(lpLibFileName, hFile, dwFlags);
    if (mod && lpLibFileName && !g_hookDrain.IsUnloading() &&
        !g_hooksInstalled.load(std::memory_order_acquire)) {
        const wchar_t* base = wcsrchr(lpLibFileName, L'\\');
        base = base ? base + 1 : lpLibFileName;
        if (_wcsicmp(base, L"StartUI_.dll") == 0 || _wcsicmp(base, L"StartUI.dll") == 0) {
            bool expected = false;
            if (g_deferredInstallQueued.compare_exchange_strong(
                    expected, true, std::memory_order_acq_rel)) {
                HMODULE pinnedMod = nullptr;
                if (!GetModuleHandleExW(
                        GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                        reinterpret_cast<LPCWSTR>(mod), &pinnedMod) || !pinnedMod) {
                    g_deferredInstallQueued.store(false, std::memory_order_release);
                    return mod;
                }
                g_deferredInstallInFlight.fetch_add(1, std::memory_order_acq_rel);
                if (g_hookDrain.IsUnloading()) {
                    FreeLibrary(pinnedMod);
                    g_deferredInstallQueued.store(false, std::memory_order_release);
                    g_deferredInstallInFlight.fetch_sub(1, std::memory_order_acq_rel);
                } else if (!QueueUserWorkItem(DeferredStartUiHookInstallProc, pinnedMod, WT_EXECUTEDEFAULT)) {
                    FreeLibrary(pinnedMod);
                    g_deferredInstallQueued.store(false, std::memory_order_release);
                    g_deferredInstallInFlight.fetch_sub(1, std::memory_order_acq_rel);
                }
            }
        }
    }
    return mod;
}

void Init() {
    if (!g_injectSyntheticTile.load(std::memory_order_relaxed) &&
        !g_showInAllApps.load(std::memory_order_relaxed)) {
        return;
    }
    if (HMODULE mod = FindStartUiModule()) {
        InstallStartUiHooks(mod, false);
        return;
    }
    HMODULE kb = GetModuleHandleW(L"kernelbase.dll");
    if (!kb) {
        kb = GetModuleHandleW(L"kernel32.dll");
    }
    if (kb) {
        if (auto* pfn = reinterpret_cast<void*>(GetProcAddress(kb, "LoadLibraryExW"))) {
            Wh_SetFunctionHook(pfn, reinterpret_cast<void*>(HookLoadLibraryExW),
                               reinterpret_cast<void**>(&g_origLoadLibraryExW));
        }
    }
}

void ReleasePendingDonor() {
    g_syntheticVmIdentity.store(0, std::memory_order_release);
    g_syntheticAppSpaceIdentity.store(0, std::memory_order_release);
    g_syntheticAppVmIdentity.store(0, std::memory_order_release);
    g_stockFactory.store(nullptr, std::memory_order_release);
    void* donor = nullptr;
    void* frameData = nullptr;
    void* fallbackDonor = nullptr;
    void* allAppsDonor = nullptr;
    void* injectedGroup = nullptr;
    void* savedFrame = nullptr;
    {
        std::lock_guard<std::mutex> lk(g_pendingMtx);
        donor = g_pendingDonorTileData;
        frameData = g_pendingPerFrameData;
        fallbackDonor = g_fallbackDonorTileData;
        allAppsDonor = g_allAppsDonorTileData;
        injectedGroup = g_injectedGroupVm;
        savedFrame = g_savedPerFrameData;
        g_pendingGroupVm = nullptr;
        g_pendingDonorTileData = nullptr;
        g_pendingPerFrameData = nullptr;
        g_fallbackDonorTileData = nullptr;
        g_allAppsDonorTileData = nullptr;
        g_injectedGroupVm = nullptr;
        g_savedPerFrameData = nullptr;
    }
    if (injectedGroup) {
        reinterpret_cast<::IUnknown*>(injectedGroup)->Release();
    }
    if (savedFrame) {
        reinterpret_cast<::IUnknown*>(savedFrame)->Release();
    }
    if (donor) {
        reinterpret_cast<::IUnknown*>(donor)->Release();
    }
    if (frameData) {
        reinterpret_cast<::IUnknown*>(frameData)->Release();
    }
    if (fallbackDonor) {
        reinterpret_cast<::IUnknown*>(fallbackDonor)->Release();
    }
    if (allAppsDonor) {
        reinterpret_cast<::IUnknown*>(allAppsDonor)->Release();
    }
}

#else

bool IsSyntheticDesktopTilePinned() { return false; }
void UnpinSyntheticDesktopTile() {}
void PinSyntheticDesktopTile() {}
void DrainDeferredHookInstall() {}
void ReleasePendingDonor() {}

void Init() {
    DiagLog(L"Synthetic StartUI tile hooks use x64 ABI/offsets; falling back to pinned-tile overlay on this architecture");
}

#endif

}  // namespace StartSyntheticTile


}  // namespace

// ---------------------------------------------------------------------------
// Windhawk Lifecycle
// ---------------------------------------------------------------------------

BOOL Wh_ModInit() {
    LoadFileLoggerSettings();
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModInit: file logging active");
    g_hookDrain.Reset();
    LoadSettings();
    g_role = DetectProcessRole();

    if (g_role == ProcessRole::Explorer) {
        return ExplorerPublisher::Start() ? TRUE : FALSE;
    }
    if (g_role == ProcessRole::StartMenu) {
        StartSyntheticTile::Init();
        if (!StartTileRenderer::Start()) {
            StartSyntheticTile::ReleasePendingDonor();
            return FALSE;
        }
        return TRUE;
    }
    return FALSE;
}

void Wh_ModBeforeUninit() {
    g_hookDrain.BeginUnloading();
    if (g_role == ProcessRole::Explorer) {
        ExplorerPublisher::Stop();
    } else if (g_role == ProcessRole::StartMenu) {
        StartTileRenderer::Stop();
    }
    g_hookDrain.DrainAndPin(L"Wh_ModBeforeUninit", 2000,
                            reinterpret_cast<const void*>(&Wh_ModBeforeUninit));
}

void Wh_ModUninit() {
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModUninit");
    g_hookDrain.BeginUnloading();
    if (g_role == ProcessRole::Explorer) {
        ExplorerPublisher::Stop();
    } else if (g_role == ProcessRole::StartMenu) {
        StartTileRenderer::Stop();
    }
    const bool drained = g_hookDrain.DrainAndPin(
        L"Wh_ModUninit", 2000,
        reinterpret_cast<const void*>(&Wh_ModUninit));
    if (g_role == ProcessRole::StartMenu) {
        StartSyntheticTile::DrainDeferredHookInstall();
        if (drained && !g_hookDrain.IsModulePinned()) {
            HWND coreHwnd = StartTileRenderer::FindOwnCoreWindow();
            if (coreHwnd) {
                if (!StartTileRenderer::RunOnWindowThreadSync(
                        coreHwnd,
                        [](void*) { StartSyntheticTile::ReleasePendingDonor(); },
                        nullptr)) {
                    g_hookDrain.PinCurrentModule(
                        reinterpret_cast<const void*>(&Wh_ModUninit));
                    DiagLog(L"Timed out releasing StartUI donor objects on UI thread; pinning module");
                }
            } else {
                StartSyntheticTile::ReleasePendingDonor();
            }
        }
        if (winrt::get_module_lock() != 0) {
            g_hookDrain.PinCurrentModule(
                reinterpret_cast<const void*>(&Wh_ModUninit));
            DiagLog(L"WinRT module lock non-zero (%lu) during uninit; pinning module",
                    static_cast<unsigned long>(winrt::get_module_lock()));
        }
    }
}

BOOL Wh_ModSettingsChanged(BOOL* bReload) {
    LoadFileLoggerSettings();
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModSettingsChanged: reloaded file logger settings");
    if (bReload) {
        *bReload = TRUE;
    }
    return TRUE;
}
