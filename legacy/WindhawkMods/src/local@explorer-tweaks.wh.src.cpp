// ==WindhawkMod==
// @id              explorer-tweaks
// @name            Explorer Tweaks
// @description     Pauses/blanks desktop wallpaper rendering on external or untrusted displays (e.g. public projectors) with zero flash and an instant toggle hotkey
// @version         0.1.0
// @author          Antonomasia
// @github          https://github.com/Antonomasia3rd
// @include         explorer.exe
// @compilerOptions -luser32 -lgdi32 -lcomctl32
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
## Overview

**Explorer Tweaks** blanks desktop wallpaper rendering on external or untrusted
displays (such as public projectors) inside the primary shell `explorer.exe`
process without modifying your Windows wallpaper settings or registry.

- **Windows 11 24H2/25H2+ (build 26100/26200+)**: Attaches symbol-free to
  `CWallpaperWindow`'s `Windows.UI.Composition` visual tree on `WorkerW`'s UI
  thread and covers each blanked monitor with a GPU solid-color `SpriteVisual`
  synced synchronously on display hotplug (`WM_DISPLAYCHANGE` /
  `WM_WINDOWPOSCHANGED`), settings change, and hotkey press.
- **Classic / pre-24H2 GDI fallback**: Also hooks `shell32.dll`'s
  `CWallpaperRenderer` (`PaintMonitor`, `_GetWallpaperBitmap`,
  `s_BitBltToScreen`, `OnDisplayChanged`) so classic GDI desktop painting is
  intercepted before bitmap decode or blit.

## Features

- **Zero-flash external display wallpaper blanking**: Automatically detects
  non-built-in outputs (`HDMI`, external `DisplayPort`, `VGA`, `DVI`,
  `Miracast`, etc.) via `QueryDisplayConfig` and replaces the wallpaper on
  those monitors with a clean solid color (default `#000000`).
- **Trusted displays allowlist**: Keep your real wallpaper on specific known
  external displays (e.g. a home monitor or Samsung tablet) by listing their
  friendly monitor name, GDI device name, or substring in `trustedDisplays`.
- **Instant global hotkey**: Press `Win+Alt+Shift+W` (configurable) to toggle
  external-display blanking or blank **all** displays on demand (useful when a
  projector forces Duplicate mode).
- **Non-destructive**: Never writes to `TranscodedImageCache` or Windows
  wallpaper settings. Turning the mod or hotkey off immediately restores your
  real wallpaper.

## Hotkeys

- `Win+Alt+Shift+W` (default, configurable via `toggleHotkey`; does not collide
  with Windows `Win+P` or `asus-tweaks` `Win+Shift+F/K/Esc`).

## Discovering monitor names for Trusted Displays

1. Temporarily enable **Log connected displays (diagnostic)** (`logDisplays`).
2. Press the toggle hotkey or plug in your display and check Windhawk's log for
   `[ExplorerTweaks] Display:` lines.
3. Copy the friendly name (e.g. `DELL U2720Q` or `SM-X710`) into
   **Trusted displays** (`trustedDisplays`), then turn `logDisplays` back off.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- wallpaperBlankingMode: externalOnly
  $name: Wallpaper blanking mode
  $description: >-
    Which displays have their wallpaper paused and replaced with the solid blank
    color. "External displays only" uses DisplayConfig output technology to keep
    your built-in laptop panel untouched while blanking projectors, HDMI/DP
    monitors, and Miracast displays.
  $options:
    - externalOnly: External / non-built-in displays only
    - secondaryOnly: All non-primary displays
    - allDisplays: All displays
    - disabled: Disabled (native Windows)
- blankColor: "#000000"
  $name: Blank fill color (hex RGB)
  $description: >-
    Solid RGB hex color painted on blanked displays (e.g. #000000 for pure
    black, #101010 for dark gray).
- trustedDisplays: ""
  $name: Trusted displays (never blank)
  $description: >-
    Optional semicolon-separated list of monitor friendly names, GDI device
    names (e.g. \\.\DISPLAY2), or substrings that should keep their normal
    wallpaper even when external. Wildcards (* and ?) supported. Enable
    "Log connected displays" briefly to see exact monitor names.
- toggleHotkey: "Win+Alt+Shift+W"
  $name: Toggle hotkey
  $description: >-
    Global hotkey to toggle wallpaper blanking on the fly (e.g. Win+Alt+Shift+W).
    Leave empty to disable the hotkey.
- hotkeyAction: toggleAll
  $name: Hotkey action
  $description: >-
    What the toggle hotkey does: "Toggle blank all displays" is ideal when a
    projector forces Duplicate mode; "Toggle external blanking" pauses/resumes
    external-display blanking.
  $options:
    - toggleAll: Toggle blank all displays (including built-in)
    - toggleExternal: Toggle external-display blanking on/off
- logDisplays: false
  $name: Log connected displays (diagnostic)
  $description: >-
    Temporarily log each connected monitor's GDI name, friendly EDID name,
    output technology, and blanking decision. Turn off once you have copied
    any trusted display names.
- diagnostics:
  - fileLogging: false
    $name: Enable file logging
    $description: Opt-in file logging for headless diagnostics.
  - fileLogPath: ""
    $name: File log path
    $description: Target .log file path (supports environment variables like %USERPROFILE%).
  $name: Diagnostics
*/
// ==/WindhawkModSettings==

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <commctrl.h>
#include <inspectable.h>
#include <windhawk_utils.h>

// @include-dep "dependencies/WindhawkCommon/wh_hook_drain.h"
// @include-dep "dependencies/WindhawkCommon/wh_file_log.h"
// @include-dep "dependencies/WindhawkCommon/wh_hotkey_parse.h"

#include <atomic>
#include <cstdint>
#include <cwchar>
#include <cwctype>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#if defined(_M_IX86) || defined(__i386__)
#define ET_THISCALL __thiscall
#else
#define ET_THISCALL __cdecl
#endif

namespace {

wh_common::HookDrainState g_hookDrain;
wh_common::FileLogger g_fileLogger;

void LoadFileLoggerSettings() {
    wh_common::LoadWindhawkFileLoggerSettings(g_fileLogger);
}

#define ModLog(...)                                                    \
    do {                                                               \
        Wh_Log(__VA_ARGS__);                                           \
        if (g_fileLogger.IsEnabled()) {                                \
            g_fileLogger.Logf(__LINE__, __func__, __VA_ARGS__);        \
        }                                                              \
    } while (0)

enum class BlankingMode {
    Disabled,
    ExternalOnly,
    SecondaryOnly,
    AllDisplays,
};

enum class HotkeyAction {
    ToggleAll,
    ToggleExternal,
};

struct DisplayTargetInfo {
    std::wstring friendlyName;    // e.g. DELL U2720Q
    std::wstring targetDevicePath;
    DISPLAYCONFIG_VIDEO_OUTPUT_TECHNOLOGY outputTech =
        DISPLAYCONFIG_OUTPUT_TECHNOLOGY_OTHER;
    bool isInternal = false;
};

struct DisplayMetadata {
    std::wstring gdiDeviceName;   // e.g. \\.\DISPLAY1
    std::wstring friendlyName;    // e.g. DELL U2720Q
    std::wstring targetDevicePath;
    DISPLAYCONFIG_VIDEO_OUTPUT_TECHNOLOGY outputTech =
        DISPLAYCONFIG_OUTPUT_TECHNOLOGY_OTHER;
    bool isInternal = false;
    bool hasConfig = false;
    std::vector<DisplayTargetInfo> targets;
};

struct HotkeySpec {
    UINT modifiers = 0;
    UINT vk = 0;
    bool valid = false;
};

// Settings & runtime state
std::atomic<int> g_blankingMode{static_cast<int>(BlankingMode::ExternalOnly)};
std::atomic<int> g_hotkeyAction{static_cast<int>(HotkeyAction::ToggleAll)};
std::atomic<COLORREF> g_blankColor{RGB(0, 0, 0)};
std::atomic<bool> g_logDisplays{false};

// Runtime hotkey overrides
std::atomic<bool> g_manualBlankAll{false};
std::atomic<bool> g_manualPauseExternal{false};

std::mutex g_trustedMtx;
std::vector<std::wstring> g_trustedPatterns;

std::mutex g_hotkeySpecMtx;
HotkeySpec g_hotkeySpec{};

// Cached DisplayConfig metadata keyed by upper-cased GDI device name
std::mutex g_displayCacheMtx;
std::unordered_map<std::wstring, DisplayMetadata> g_displayCache;
std::unordered_map<std::wstring, std::wstring> g_displayLastLogState;
std::atomic<bool> g_displayCacheDirty{true};

// Hotkey thread
constexpr UINT_PTR kHotkeyId = 0x4554;  // 'ET'
constexpr UINT WM_ET_RELOAD_HOTKEY = WM_USER + 1;
constexpr LPCWSTR kHotkeyWndClass = L"WH_ExplorerTweaks_Hotkey_v1";

HANDLE g_stopEvent = nullptr;
HANDLE g_hotkeyThread = nullptr;
std::atomic<HWND> g_hotkeyHwnd{nullptr};
std::atomic<bool> g_workerTimedOut{false};

// Thread-local suppression state active inside CWallpaperRenderer::PaintMonitor
thread_local bool g_suppressWallpaperOnThread = false;
thread_local COLORREF g_blankColorOnThread = RGB(0, 0, 0);

// Original function pointers
using PaintMonitor_t = void(ET_THISCALL*)(void* pThis,
                                          unsigned int monitorIndex,
                                          HWND hwnd,
                                          HMONITOR hMonitor,
                                          HMONITOR hMonitor2,
                                          HDC hdc,
                                          const RECT* rcMonitor,
                                          const RECT* rc2,
                                          const RECT* rc3);

using GetWallpaperBitmap_t = bool(ET_THISCALL*)(const void* pThis,
                                                HDC hdc,
                                                const RECT* rc,
                                                int* position,
                                                HBITMAP* phbm);

using BitBltToScreen_t = void(WINAPI*)(HBITMAP hbm,
                                       HDC hdc,
                                       const RECT& rcDest,
                                       const RECT& rcSrc);

using OnDisplayChanged_t = void(ET_THISCALL*)(void* pThis);

PaintMonitor_t g_origPaintMonitor = nullptr;
GetWallpaperBitmap_t g_origGetWallpaperBitmap = nullptr;
BitBltToScreen_t g_origBitBltToScreen = nullptr;
OnDisplayChanged_t g_origOnDisplayChanged = nullptr;

// Forward declaration for 24H2+ DirectComposition sync
void RequestCompositionSync();

// ============================================================================
// String & parsing helpers
// ============================================================================

void TrimStr(std::wstring& s) {
    auto isWs = [](WCHAR c) {
        return c == L' ' || c == L'\t' || c == L'\r' || c == L'\n';
    };
    size_t a = 0;
    while (a < s.size() && isWs(s[a])) ++a;
    size_t b = s.size();
    while (b > a && isWs(s[b - 1])) --b;
    s = s.substr(a, b - a);
    if (s.size() >= 2 && s.front() == L'"' && s.back() == L'"') {
        s = s.substr(1, s.size() - 2);
        TrimStr(s);
    }
}

std::wstring ToUpperStr(const std::wstring& s) {
    std::wstring out = s;
    for (WCHAR& c : out) {
        c = static_cast<WCHAR>(towupper(c));
    }
    return out;
}

bool WildcardMatchI(LPCWSTR pat, LPCWSTR text) {
    LPCWSTR star = nullptr;
    LPCWSTR retry = nullptr;
    while (*text) {
        if (*pat == L'*') {
            star = pat++;
            retry = text;
            continue;
        }
        if (*pat == L'?' ||
            towlower(static_cast<wint_t>(*pat)) ==
                towlower(static_cast<wint_t>(*text))) {
            ++pat;
            ++text;
            continue;
        }
        if (star) {
            pat = star + 1;
            text = ++retry;
            continue;
        }
        return false;
    }
    while (*pat == L'*') ++pat;
    return !*pat;
}

bool SubstringOrWildcardMatchI(const std::wstring& pattern,
                               const std::wstring& text) {
    if (pattern.empty() || text.empty()) return false;
    if (pattern.find(L'*') != std::wstring::npos ||
        pattern.find(L'?') != std::wstring::npos) {
        return WildcardMatchI(pattern.c_str(), text.c_str());
    }
    const std::wstring upPat = ToUpperStr(pattern);
    const std::wstring upTxt = ToUpperStr(text);
    return upTxt.find(upPat) != std::wstring::npos;
}

std::vector<std::wstring> ParseSemicolonList(const std::wstring& text) {
    std::vector<std::wstring> out;
    std::wstring buf = text;
    for (WCHAR& c : buf) {
        if (c == L';') c = L'\n';
    }
    size_t pos = 0;
    while (pos <= buf.size()) {
        size_t nl = buf.find(L'\n', pos);
        std::wstring item =
            buf.substr(pos, nl == std::wstring::npos ? std::wstring::npos
                                                     : nl - pos);
        pos = (nl == std::wstring::npos) ? buf.size() + 1 : nl + 1;
        TrimStr(item);
        if (!item.empty() && item[0] != L'#') {
            out.push_back(std::move(item));
        }
    }
    return out;
}

COLORREF ParseHexColor(LPCWSTR text, COLORREF fallback) {
    if (!text) return fallback;
    std::wstring s(text);
    TrimStr(s);
    if (!s.empty() && s[0] == L'#') {
        s.erase(0, 1);
    } else if (s.size() >= 2 && s[0] == L'0' && (s[1] == L'x' || s[1] == L'X')) {
        s.erase(0, 2);
    }
    if (s.size() != 6) return fallback;
    wchar_t* end = nullptr;
    unsigned long rgb = wcstoul(s.c_str(), &end, 16);
    if (!end || *end != L'\0') return fallback;
    const BYTE r = static_cast<BYTE>((rgb >> 16) & 0xFF);
    const BYTE g = static_cast<BYTE>((rgb >> 8) & 0xFF);
    const BYTE b = static_cast<BYTE>(rgb & 0xFF);
    return RGB(r, g, b);
}

HotkeySpec ParseHotkeySpec(LPCWSTR text) {
    HotkeySpec spec{};
    if (!text || !*text) return spec;

    std::wstring raw(text);
    TrimStr(raw);
    if (raw.empty()) return spec;

    size_t pos = 0;
    while (pos <= raw.size()) {
        size_t plus = raw.find(L'+', pos);
        std::wstring tok =
            raw.substr(pos, plus == std::wstring::npos ? std::wstring::npos
                                                       : plus - pos);
        pos = (plus == std::wstring::npos) ? raw.size() + 1 : plus + 1;
        std::wstring up = wh_common::TrimUpperHotkeyToken(tok);
        if (up.empty()) continue;

        if (up == L"WIN" || up == L"LWIN" || up == L"RWIN") {
            spec.modifiers |= MOD_WIN;
        } else if (up == L"CTRL" || up == L"CONTROL") {
            spec.modifiers |= MOD_CONTROL;
        } else if (up == L"ALT") {
            spec.modifiers |= MOD_ALT;
        } else if (up == L"SHIFT") {
            spec.modifiers |= MOD_SHIFT;
        } else {
            UINT vk = 0;
            if (wh_common::ParseHotkeyKeyToken(up, vk)) {
                spec.vk = vk;
            }
        }
    }

    spec.valid = (spec.vk != 0 && spec.modifiers != 0);
    return spec;
}

// ============================================================================
// DisplayConfig & monitor classification
// ============================================================================

bool IsInternalOutputTech(DISPLAYCONFIG_VIDEO_OUTPUT_TECHNOLOGY tech) {
    switch (tech) {
        case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_INTERNAL:
        case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_DISPLAYPORT_EMBEDDED:
        case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_LVDS:
        case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_UDI_EMBEDDED:
            return true;
        default:
            return false;
    }
}

LPCWSTR OutputTechName(DISPLAYCONFIG_VIDEO_OUTPUT_TECHNOLOGY tech) {
    switch (tech) {
        case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_INTERNAL:
            return L"INTERNAL";
        case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_DISPLAYPORT_EMBEDDED:
            return L"eDP";
        case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_LVDS:
            return L"LVDS";
        case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_UDI_EMBEDDED:
            return L"UDI_EMBEDDED";
        case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_HDMI:
            return L"HDMI";
        case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_DISPLAYPORT_EXTERNAL:
            return L"DP_EXTERNAL";
        case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_DVI:
            return L"DVI";
        case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_HD15:
            return L"VGA";
        case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_MIRACAST:
            return L"MIRACAST";
        case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_INDIRECT_WIRED:
            return L"INDIRECT_WIRED";
        case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_INDIRECT_VIRTUAL:
            return L"INDIRECT_VIRTUAL";
        default:
            return L"OTHER";
    }
}

void RefreshDisplayCacheLocked() {
    g_displayCache.clear();

    UINT32 pathCount = 0;
    UINT32 modeCount = 0;
    if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &pathCount,
                                    &modeCount) != ERROR_SUCCESS ||
        pathCount == 0) {
        return;
    }

    std::vector<DISPLAYCONFIG_PATH_INFO> paths(pathCount);
    std::vector<DISPLAYCONFIG_MODE_INFO> modes(modeCount);
    if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &pathCount, paths.data(),
                           &modeCount, modes.data(), nullptr) != ERROR_SUCCESS) {
        return;
    }
    paths.resize(pathCount);

    for (const auto& path : paths) {
        DISPLAYCONFIG_SOURCE_DEVICE_NAME srcName{};
        srcName.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME;
        srcName.header.size = sizeof(srcName);
        srcName.header.adapterId = path.sourceInfo.adapterId;
        srcName.header.id = path.sourceInfo.id;
        if (DisplayConfigGetDeviceInfo(&srcName.header) != ERROR_SUCCESS) {
            continue;
        }

        std::wstring gdiName(srcName.viewGdiDeviceName);
        if (gdiName.empty()) continue;

        DisplayTargetInfo targetInfo{};
        targetInfo.outputTech = path.targetInfo.outputTechnology;
        targetInfo.isInternal = IsInternalOutputTech(targetInfo.outputTech);

        DISPLAYCONFIG_TARGET_DEVICE_NAME targetName{};
        targetName.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME;
        targetName.header.size = sizeof(targetName);
        targetName.header.adapterId = path.targetInfo.adapterId;
        targetName.header.id = path.targetInfo.id;
        if (DisplayConfigGetDeviceInfo(&targetName.header) == ERROR_SUCCESS) {
            if (targetName.flags.friendlyNameFromEdid &&
                targetName.monitorFriendlyDeviceName[0] != L'\0') {
                targetInfo.friendlyName = targetName.monitorFriendlyDeviceName;
            }
            if (targetName.monitorDevicePath[0] != L'\0') {
                targetInfo.targetDevicePath = targetName.monitorDevicePath;
            }
        }

        std::wstring key = ToUpperStr(gdiName);
        auto it = g_displayCache.find(key);
        if (it == g_displayCache.end()) {
            DisplayMetadata meta{};
            meta.gdiDeviceName = gdiName;
            meta.friendlyName = targetInfo.friendlyName;
            meta.targetDevicePath = targetInfo.targetDevicePath;
            meta.outputTech = targetInfo.outputTech;
            meta.isInternal = targetInfo.isInternal;
            meta.hasConfig = true;
            meta.targets.push_back(std::move(targetInfo));
            g_displayCache.emplace(std::move(key), std::move(meta));
        } else {
            // In Duplicate/Clone mode, multiple targets share one GDI source.
            // If ANY active target on this source is external (e.g. a cloned
            // projector), treat the source as external so blanking protects it.
            if (!targetInfo.isInternal) {
                it->second.isInternal = false;
                it->second.outputTech = targetInfo.outputTech;
                if (!targetInfo.friendlyName.empty()) {
                    it->second.friendlyName = targetInfo.friendlyName;
                }
                if (!targetInfo.targetDevicePath.empty()) {
                    it->second.targetDevicePath = targetInfo.targetDevicePath;
                }
            }
            it->second.targets.push_back(std::move(targetInfo));
        }
    }
}

bool MatchesTrustedPatternLocked(const std::wstring& value) {
    if (value.empty()) return false;
    for (const auto& pat : g_trustedPatterns) {
        if (SubstringOrWildcardMatchI(pat, value)) {
            return true;
        }
    }
    return false;
}

bool IsDisplayTrusted(const DisplayMetadata& meta) {
    std::lock_guard<std::mutex> lk(g_trustedMtx);
    if (g_trustedPatterns.empty()) return false;

    if (meta.targets.size() > 1) {
        // Duplicate/Clone mode: multiple physical outputs share one GDI source.
        // Never allow a shared GDI device name (e.g. \\.\DISPLAY1) or one
        // trusted display to expose an untrusted cloned external output.
        bool hasExternal = false;
        for (const auto& t : meta.targets) {
            if (t.isInternal) continue;
            hasExternal = true;
            if (!MatchesTrustedPatternLocked(t.friendlyName) &&
                !MatchesTrustedPatternLocked(t.targetDevicePath)) {
                return false;
            }
        }
        return hasExternal;
    }

    if (meta.targets.size() == 1) {
        const auto& t = meta.targets[0];
        return MatchesTrustedPatternLocked(t.friendlyName) ||
               MatchesTrustedPatternLocked(t.targetDevicePath) ||
               MatchesTrustedPatternLocked(meta.gdiDeviceName);
    }

    return MatchesTrustedPatternLocked(meta.friendlyName) ||
           MatchesTrustedPatternLocked(meta.gdiDeviceName) ||
           MatchesTrustedPatternLocked(meta.targetDevicePath);
}

bool ShouldBlankAllDisplays() {
    if (g_manualBlankAll.load(std::memory_order_acquire)) {
        return true;
    }
    const auto mode =
        static_cast<BlankingMode>(g_blankingMode.load(std::memory_order_acquire));
    return mode == BlankingMode::AllDisplays;
}

bool ShouldBlankMonitor(HMONITOR hMon) {
    if (g_manualBlankAll.load(std::memory_order_acquire)) {
        return true;
    }

    const auto mode =
        static_cast<BlankingMode>(g_blankingMode.load(std::memory_order_acquire));
    if (mode == BlankingMode::Disabled) {
        return false;
    }
    if (mode == BlankingMode::AllDisplays) {
        return true;
    }
    if (g_manualPauseExternal.load(std::memory_order_acquire)) {
        return false;
    }
    if (!hMon) {
        return false;
    }

    MONITORINFOEXW mi{};
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(hMon, &mi)) {
        return false;
    }
    const bool isPrimary = (mi.dwFlags & MONITORINFOF_PRIMARY) != 0;

    DisplayMetadata meta{};
    meta.gdiDeviceName = mi.szDevice;
    {
        std::lock_guard<std::mutex> lk(g_displayCacheMtx);
        if (g_displayCacheDirty.exchange(false, std::memory_order_acq_rel)) {
            RefreshDisplayCacheLocked();
        }
        auto it = g_displayCache.find(ToUpperStr(meta.gdiDeviceName));
        if (it != g_displayCache.end()) {
            meta = it->second;
        }
    }

    bool shouldBlank = false;
    if (mode == BlankingMode::SecondaryOnly) {
        shouldBlank = !isPrimary;
    } else if (mode == BlankingMode::ExternalOnly) {
        if (meta.hasConfig) {
            shouldBlank = !meta.isInternal;
        } else {
            shouldBlank = !isPrimary;
        }
    }

    if (shouldBlank && IsDisplayTrusted(meta)) {
        shouldBlank = false;
    }

    if (g_logDisplays.load(std::memory_order_relaxed)) {
        const std::wstring key = ToUpperStr(meta.gdiDeviceName);
        wchar_t stateBuf[512];
        swprintf_s(stateBuf, L"%p|%s|%s|%d|%d|%d", hMon,
                   meta.friendlyName.empty() ? L"<none>"
                                             : meta.friendlyName.c_str(),
                   OutputTechName(meta.outputTech), isPrimary ? 1 : 0,
                   meta.isInternal ? 1 : 0, shouldBlank ? 1 : 0);
        bool changed = false;
        {
            std::lock_guard<std::mutex> lk(g_displayCacheMtx);
            std::wstring& last = g_displayLastLogState[key];
            if (last != stateBuf) {
                last = stateBuf;
                changed = true;
            }
        }
        if (changed) {
            ModLog(L"[ExplorerTweaks] Display: hMon=%p gdi=\"%s\" friendly=\"%s\" tech=%s primary=%d internal=%d -> %s",
                   hMon, meta.gdiDeviceName.c_str(),
                   meta.friendlyName.empty() ? L"<none>" : meta.friendlyName.c_str(),
                   OutputTechName(meta.outputTech), isPrimary ? 1 : 0,
                   meta.isInternal ? 1 : 0, shouldBlank ? L"BLANK" : L"KEEP");
        }
    }

    return shouldBlank;
}

// ============================================================================
// Windows 11 24H2/25H2+ CWallpaperWindow DirectComposition Blanking Host
// ============================================================================
// On Windows 11 24H2+ ("raised desktop", builds 26100/26200+), Progman hosts
// SHELLDLL_DefView above a child WorkerW backed by shell32.dll's
// CWallpaperWindow, which renders wallpapers via Windows.UI.Composition rather
// than GDI PaintMonitor/BitBlt. Attaching to CWallpaperWindow's root
// ContainerVisual on WorkerW's UI thread lets us place per-monitor solid-color
// SpriteVisuals on top of the wallpaper with zero flash and zero registry
// writes.

struct WrtColor {
    uint8_t A;
    uint8_t R;
    uint8_t G;
    uint8_t B;
};

struct WrtVector2 {
    float X;
    float Y;
};

struct WrtVector3 {
    float X;
    float Y;
    float Z;
};

struct WrtMatrix4x4 {
    float M[16];
};

struct WrtQuaternion {
    float X, Y, Z, W;
};

[[maybe_unused]] static const GUID kIidICompositor = {
    0xb403ca50, 0x7f8c, 0x4e83, {0x98, 0x5f, 0xcc, 0x45, 0x06, 0x00, 0x36, 0xd8}};
[[maybe_unused]] static const GUID kIidIVisual = {
    0x117e202d, 0xa859, 0x4c89, {0x87, 0x3b, 0xc2, 0xaa, 0x56, 0x67, 0x88, 0xe3}};
[[maybe_unused]] static const GUID kIidIContainerVisual = {
    0x02f6bc74, 0xed20, 0x4773, {0xaf, 0xe6, 0xd4, 0x9b, 0x4a, 0x93, 0xdb, 0x32}};
[[maybe_unused]] static const GUID kIidISpriteVisual = {
    0x08e05581, 0x1ad1, 0x4f97, {0x97, 0x57, 0x40, 0x2d, 0x76, 0xe4, 0x23, 0x3b}};
[[maybe_unused]] static const GUID kIidICompositionBrush = {
    0xab0d7608, 0x30c0, 0x40e9, {0xb5, 0x68, 0xb6, 0x0a, 0x6b, 0xd1, 0xfb, 0x46}};

struct IWrtCompositionColorBrush : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_Color(WrtColor* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Color(WrtColor value) = 0;
};

struct IWrtVisual : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_AnchorPoint(WrtVector2* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_AnchorPoint(WrtVector2 value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_BackfaceVisibility(int32_t* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_BackfaceVisibility(int32_t value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_BorderMode(int32_t* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_BorderMode(int32_t value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_CenterPoint(WrtVector3* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_CenterPoint(WrtVector3 value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Clip(IInspectable** value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Clip(IInspectable* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_CompositeMode(int32_t* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_CompositeMode(int32_t value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_IsVisible(unsigned char* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_IsVisible(unsigned char value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Offset(WrtVector3* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Offset(WrtVector3 value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Opacity(float* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Opacity(float value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Orientation(WrtQuaternion* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Orientation(WrtQuaternion value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Parent(IInspectable** value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_RotationAngle(float* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_RotationAngle(float value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_RotationAngleInDegrees(float* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_RotationAngleInDegrees(float value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_RotationAxis(WrtVector3* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_RotationAxis(WrtVector3 value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Scale(WrtVector3* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Scale(WrtVector3 value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Size(WrtVector2* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Size(WrtVector2 value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_TransformMatrix(WrtMatrix4x4* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_TransformMatrix(WrtMatrix4x4 value) = 0;
};

struct IWrtVisualCollection : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_Count(int32_t* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE InsertAbove(IWrtVisual* newChild, IWrtVisual* sibling) = 0;
    virtual HRESULT STDMETHODCALLTYPE InsertAtBottom(IWrtVisual* newChild) = 0;
    virtual HRESULT STDMETHODCALLTYPE InsertAtTop(IWrtVisual* newChild) = 0;
    virtual HRESULT STDMETHODCALLTYPE InsertBelow(IWrtVisual* newChild, IWrtVisual* sibling) = 0;
    virtual HRESULT STDMETHODCALLTYPE Remove(IWrtVisual* child) = 0;
    virtual HRESULT STDMETHODCALLTYPE RemoveAll() = 0;
};

struct IWrtContainerVisual : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_Children(IWrtVisualCollection** value) = 0;
};

struct IWrtSpriteVisual : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE get_Brush(IInspectable** value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Brush(IInspectable* value) = 0;
};

struct IWrtCompositor : public IInspectable {
    virtual HRESULT STDMETHODCALLTYPE CreateColorKeyFrameAnimation(IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateColorBrush(IWrtCompositionColorBrush** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateColorBrushWithColor(WrtColor color, IWrtCompositionColorBrush** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateContainerVisual(IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateCubicBezierEasingFunction(WrtVector2 c1, WrtVector2 c2, IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateEffectFactory(IInspectable* effect, IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateEffectFactoryWithProperties(
        IInspectable* effect, IInspectable* animatableProps, IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateExpressionAnimation(IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateExpressionAnimationWithExpression(IInspectable* expr, IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateInsetClip(IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateInsetClipWithInsets(float l, float t, float r, float b, IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateLinearEasingFunction(IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreatePropertySet(IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateQuaternionKeyFrameAnimation(IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateScalarKeyFrameAnimation(IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateScopedBatch(int32_t batchType, IInspectable** out) = 0;
    virtual HRESULT STDMETHODCALLTYPE CreateSpriteVisual(IWrtSpriteVisual** out) = 0;
};

bool IsReadableMemory(const void* ptr, size_t bytes) {
    if (!ptr || reinterpret_cast<uintptr_t>(ptr) < 0x10000u) return false;
    MEMORY_BASIC_INFORMATION mbi{};
    if (VirtualQuery(ptr, &mbi, sizeof(mbi)) == 0) return false;
    if (mbi.State != MEM_COMMIT) return false;
    const DWORD prot = mbi.Protect & 0xFFu;
    if (prot == PAGE_NOACCESS || (mbi.Protect & PAGE_GUARD)) return false;
    uintptr_t start = reinterpret_cast<uintptr_t>(ptr);
    uintptr_t regionEnd =
        reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
    return start + bytes <= regionEnd;
}

bool IsPointerInModule(const void* ptr, HMODULE mod) {
    if (!ptr || !mod) return false;
    auto base = reinterpret_cast<uintptr_t>(mod);
    auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (!IsReadableMemory(dos, sizeof(IMAGE_DOS_HEADER)) ||
        dos->e_magic != IMAGE_DOS_SIGNATURE) {
        return false;
    }
    auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    if (!IsReadableMemory(nt, sizeof(IMAGE_NT_HEADERS)) ||
        nt->Signature != IMAGE_NT_SIGNATURE) {
        return false;
    }
    uintptr_t addr = reinterpret_cast<uintptr_t>(ptr);
    return addr >= base && addr < base + nt->OptionalHeader.SizeOfImage;
}

[[maybe_unused]] bool IsValidComVtable(const void* vtbl) {
    if (!vtbl || reinterpret_cast<uintptr_t>(vtbl) < 0x10000u) return false;
    MEMORY_BASIC_INFORMATION vtblMbi{};
    if (VirtualQuery(vtbl, &vtblMbi, sizeof(vtblMbi)) == 0) return false;
    if (vtblMbi.State != MEM_COMMIT || vtblMbi.Type != MEM_IMAGE) return false;
    if (vtblMbi.Protect & PAGE_GUARD) return false;
    const DWORD vtblProt = vtblMbi.Protect & 0xFFu;
    if (vtblProt != PAGE_READONLY && vtblProt != PAGE_EXECUTE_READ) {
        return false;
    }
    uintptr_t vtblStart = reinterpret_cast<uintptr_t>(vtbl);
    uintptr_t vtblRegionEnd =
        reinterpret_cast<uintptr_t>(vtblMbi.BaseAddress) + vtblMbi.RegionSize;
    if (vtblStart + 3 * sizeof(void*) > vtblRegionEnd) return false;

    HMODULE vtblModule = nullptr;
    if (!GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(vtbl), &vtblModule) ||
        !vtblModule) {
        return false;
    }

    const auto* entries = reinterpret_cast<const void* const*>(vtbl);
    for (size_t i = 0; i < 3; ++i) {
        const void* fn = entries[i];
        if (!fn || reinterpret_cast<uintptr_t>(fn) < 0x10000u) return false;
        MEMORY_BASIC_INFORMATION fnMbi{};
        if (VirtualQuery(fn, &fnMbi, sizeof(fnMbi)) == 0) return false;
        if (fnMbi.State != MEM_COMMIT || fnMbi.Type != MEM_IMAGE) return false;
        if (fnMbi.Protect & PAGE_GUARD) return false;
        const DWORD fnProt = fnMbi.Protect & 0xFFu;
        if (fnProt != PAGE_EXECUTE_READ &&
            fnProt != PAGE_EXECUTE_READWRITE &&
            fnProt != PAGE_EXECUTE) {
            return false;
        }
        if (!IsPointerInModule(fn, vtblModule)) return false;
    }
    return true;
}

class WallpaperCompositionHost {
public:
    static constexpr UINT_PTR kSubclassId = 0x45544331u;  // 'ETC1'

    bool Init() {
        m_wmSync = RegisterWindowMessageW(L"WH_ExplorerTweaks_CompSync_v1");
        m_wmAttach = RegisterWindowMessageW(L"WH_ExplorerTweaks_CompAttach_v1");
        m_wmDetach = RegisterWindowMessageW(L"WH_ExplorerTweaks_CompDetach_v1");
        if (!m_wmSync || !m_wmAttach || !m_wmDetach) return false;

        m_stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (!m_stopEvent) return false;

        m_pinned.store(false, std::memory_order_release);
        m_shuttingDown.store(false, std::memory_order_release);
        {
            std::lock_guard<std::mutex> lk(m_attachMtx);
            m_attachThread = CreateThread(
                nullptr, 0, &AttachThreadProc, this, 0, nullptr);
            if (!m_attachThread) {
                CloseHandle(m_stopEvent);
                m_stopEvent = nullptr;
                return false;
            }
        }
        return true;
    }

    void RequestSync() {
        HWND hwnd = m_workerHwnd.load(std::memory_order_acquire);
        if (hwnd && m_wmSync && IsWindow(hwnd)) {
            PostMessageW(hwnd, m_wmSync, 0, 0);
            return;
        }
        MaybeScheduleReattach();
    }

    void MaybeScheduleReattach() {
        if (m_shuttingDown.load(std::memory_order_acquire) ||
            g_hookDrain.IsUnloading() || !m_stopEvent) {
            return;
        }
        std::lock_guard<std::mutex> lk(m_attachMtx);
        if (m_shuttingDown.load(std::memory_order_acquire) ||
            m_workerHwnd.load(std::memory_order_acquire) != nullptr) {
            return;
        }
        if (m_attachThread) {
            if (WaitForSingleObject(m_attachThread, 0) != WAIT_OBJECT_0) {
                return;
            }
            CloseHandle(m_attachThread);
            m_attachThread = nullptr;
        }
        m_attachThread = CreateThread(
            nullptr, 0, &AttachThreadProc, this, 0, nullptr);
    }

    bool IsAttached() const {
        return m_workerHwnd.load(std::memory_order_acquire) != nullptr;
    }

    void Shutdown() {
        m_shuttingDown.store(true, std::memory_order_release);
        if (m_stopEvent) {
            SetEvent(m_stopEvent);
        }
        bool pinnedDll = false;
        HANDLE threadToJoin = nullptr;
        {
            std::lock_guard<std::mutex> lk(m_attachMtx);
            threadToJoin = m_attachThread;
            m_attachThread = nullptr;
        }
        if (threadToJoin) {
            DWORD waitRes = WaitForSingleObject(threadToJoin, 3000);
            if (waitRes != WAIT_OBJECT_0) {
                pinnedDll = true;
                ModLog(L"[ExplorerTweaks] Composition attach thread did not exit cleanly (wait=%lu); pinning module",
                       waitRes);
            }
            CloseHandle(threadToJoin);
        }

        HWND hwnd = m_workerHwnd.exchange(nullptr, std::memory_order_acq_rel);
        if (hwnd && IsWindow(hwnd)) {
            LRESULT sendRes = SendMessageTimeoutW(
                hwnd, m_wmDetach, 0, 0,
                SMTO_ABORTIFHUNG | SMTO_NORMAL, 2000, nullptr);
            if (sendRes == 0 ||
                !m_detached.load(std::memory_order_acquire)) {
                pinnedDll = true;
                ModLog(L"[ExplorerTweaks] Composition detach failed or timed out (res=%ld detached=%d); pinning module",
                       static_cast<long>(sendRes),
                       m_detached.load(std::memory_order_acquire) ? 1 : 0);
            }
        }

        if (pinnedDll) {
            m_pinned.store(true, std::memory_order_release);
            g_workerTimedOut.store(true, std::memory_order_release);
            g_hookDrain.PinCurrentModule(
                reinterpret_cast<const void*>(&WorkerWSubclassProc));
            return;
        }

        s_instance = nullptr;
        if (m_stopEvent) {
            CloseHandle(m_stopEvent);
            m_stopEvent = nullptr;
        }
    }

private:
    struct BlankVisualEntry {
        IWrtSpriteVisual* sprite = nullptr;
        IWrtVisual* visual = nullptr;
    };

    struct MonitorRectItem {
        HMONITOR hMon = nullptr;
        RECT rcScreen{};
    };

    static WallpaperCompositionHost* s_instance;

    static BOOL CALLBACK CollectMonitorsProc(HMONITOR hMon,
                                             HDC /*hdc*/,
                                             LPRECT lprcMonitor,
                                             LPARAM lp) {
        auto* list = reinterpret_cast<std::vector<MonitorRectItem>*>(lp);
        if (list && lprcMonitor) {
            list->push_back(MonitorRectItem{hMon, *lprcMonitor});
        }
        return TRUE;
    }

    static HWND FindCWallpaperWindowHwnd() {
        HWND progman = FindWindowW(L"Progman", nullptr);
        if (!progman) return nullptr;
        HMODULE shell32 = GetModuleHandleW(L"shell32.dll");
        if (!shell32) return nullptr;
        DWORD selfPid = GetCurrentProcessId();

        constexpr int kMaxWorkerWProbes = 64;
        HWND child = nullptr;
        for (int probed = 0;
             probed < kMaxWorkerWProbes &&
             (child = FindWindowExW(progman, child, L"WorkerW", nullptr)) !=
                 nullptr;
             ++probed) {
            if (!IsWindow(child)) continue;
            DWORD pid = 0;
            GetWindowThreadProcessId(child, &pid);
            if (pid != selfPid) continue;
            auto* pObj = reinterpret_cast<const BYTE*>(
                GetWindowLongPtrW(child, 0));
            if (!pObj) continue;
            struct CWallpaperWindowHeader {
                const void* vtbl;
                HWND storedHwnd;
            };
            CWallpaperWindowHeader hdr{};
            SIZE_T bytesRead = 0;
            if (!ReadProcessMemory(GetCurrentProcess(), pObj, &hdr,
                                   sizeof(hdr), &bytesRead) ||
                bytesRead != sizeof(hdr)) {
                continue;
            }
            if (!IsPointerInModule(hdr.vtbl, shell32)) continue;
            if (hdr.storedHwnd != child || !IsWindow(child)) continue;
            return child;
        }
        return nullptr;
    }

    static DWORD WINAPI AttachThreadProc(LPVOID param) {
        auto* self = static_cast<WallpaperCompositionHost*>(param);
        for (int attempt = 0; attempt < 60; ++attempt) {
            if (WaitForSingleObject(self->m_stopEvent, 0) == WAIT_OBJECT_0) {
                return 0;
            }
            HWND worker = FindCWallpaperWindowHwnd();
            if (worker && self->AttachOnWorkerThread(worker)) {
                return 0;
            }
            if (WaitForSingleObject(self->m_stopEvent, 500) == WAIT_OBJECT_0) {
                return 0;
            }
        }
        ModLog(L"[ExplorerTweaks] CWallpaperWindow not found (pre-24H2 or classic desktop); using GDI fallback");
        return 0;
    }

    bool AttachOnWorkerThread(HWND worker) {
        DWORD tid = GetWindowThreadProcessId(worker, nullptr);
        if (!tid) return false;
        s_instance = this;
        m_pendingAttachHwnd = worker;
        m_attachSucceeded.store(false, std::memory_order_release);
        m_detached.store(false, std::memory_order_release);

        HHOOK hook = SetWindowsHookExW(
            WH_CALLWNDPROC, &OneShotAttachHookProc, nullptr, tid);
        if (!hook) {
            ModLog(L"[ExplorerTweaks] SetWindowsHookExW failed err=%lu",
                   GetLastError());
            return false;
        }
        SendMessageTimeoutW(
            worker, m_wmAttach, 0, 0,
            SMTO_ABORTIFHUNG | SMTO_NORMAL, 2000, nullptr);
        UnhookWindowsHookEx(hook);
        return m_attachSucceeded.load(std::memory_order_acquire);
    }

    static LRESULT CALLBACK OneShotAttachHookProc(
        int code, WPARAM wParam, LPARAM lParam) {
        if (code == HC_ACTION && lParam && s_instance) {
            const auto* cwp = reinterpret_cast<const CWPSTRUCT*>(lParam);
            if (cwp->hwnd == s_instance->m_pendingAttachHwnd &&
                cwp->message == s_instance->m_wmAttach) {
                s_instance->OnUiThreadAttach(cwp->hwnd);
            }
        }
        return CallNextHookEx(nullptr, code, wParam, lParam);
    }

    static LRESULT CALLBACK WorkerWSubclassProc(
        HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam,
        UINT_PTR subclassId, DWORD_PTR refData) {
        auto* self = reinterpret_cast<WallpaperCompositionHost*>(refData);
        if (self) {
            if (msg == self->m_wmSync) {
                self->OnUiThreadSync(hwnd);
                return 0;
            }
            if (msg == self->m_wmDetach) {
                self->OnUiThreadDetach();
                RemoveWindowSubclass(hwnd, &WorkerWSubclassProc, subclassId);
                self->m_detached.store(true, std::memory_order_release);
                return 0;
            }
            if (msg == WM_NCDESTROY) {
                self->OnUiThreadDetach();
                RemoveWindowSubclass(hwnd, &WorkerWSubclassProc, subclassId);
                self->m_detached.store(true, std::memory_order_release);
                self->MaybeScheduleReattach();
                return DefSubclassProc(hwnd, msg, wParam, lParam);
            }
            if (msg == WM_DISPLAYCHANGE || msg == WM_WINDOWPOSCHANGED ||
                msg == WM_SIZE || msg == WM_SETTINGCHANGE) {
                LRESULT lr = DefSubclassProc(hwnd, msg, wParam, lParam);
                g_displayCacheDirty.store(true, std::memory_order_release);
                self->OnUiThreadSync(hwnd);
                return lr;
            }
        }
        return DefSubclassProc(hwnd, msg, wParam, lParam);
    }

    bool ExtractWallpaperComposition(HWND worker) {
#if defined(_M_X64) || defined(__x86_64__) || defined(_M_ARM64) || defined(__aarch64__)
        if (!worker || !IsWindow(worker)) return false;
        const auto* pObj =
            reinterpret_cast<const BYTE*>(GetWindowLongPtrW(worker, 0));
        if (!IsReadableMemory(pObj, 0x90 + sizeof(void*))) return false;

        // Verified Win11 24H2/25H2 CWallpaperWindow layout:
        //   +0x38 -> Composition* -> +0x10 -> ICompositor*
        //   +0x50 -> root SpriteVisual / ContainerVisual
        const void* pComp =
            *reinterpret_cast<const void* const*>(pObj + 0x38);
        if (IsReadableMemory(pComp, 0x20)) {
            const auto* compBytes = reinterpret_cast<const BYTE*>(pComp);
            const void* inner =
                *reinterpret_cast<const void* const*>(compBytes + 0x10);
            if (IsReadableMemory(inner, sizeof(void*))) {
                const void* vtbl =
                    *reinterpret_cast<const void* const*>(inner);
                if (IsValidComVtable(vtbl)) {
                    auto* unk = const_cast<IUnknown*>(
                        reinterpret_cast<const IUnknown*>(inner));
                    IWrtCompositor* comp = nullptr;
                    if (SUCCEEDED(unk->QueryInterface(
                            kIidICompositor,
                            reinterpret_cast<void**>(&comp))) &&
                        comp) {
                        m_compositor = comp;
                    }
                }
            }
        }
        if (!m_compositor) return false;

        const void* rawRoot =
            *reinterpret_cast<const void* const*>(pObj + 0x50);
        if (IsReadableMemory(rawRoot, sizeof(void*))) {
            const void* vtbl = *reinterpret_cast<const void* const*>(rawRoot);
            if (IsValidComVtable(vtbl)) {
                auto* unk = const_cast<IUnknown*>(
                    reinterpret_cast<const IUnknown*>(rawRoot));
                IWrtSpriteVisual* sprite = nullptr;
                IWrtContainerVisual* container = nullptr;
                if (SUCCEEDED(unk->QueryInterface(
                        kIidISpriteVisual,
                        reinterpret_cast<void**>(&sprite))) &&
                    sprite) {
                    bool ok = SUCCEEDED(sprite->QueryInterface(
                                  kIidIContainerVisual,
                                  reinterpret_cast<void**>(&container))) &&
                              container != nullptr;
                    sprite->Release();
                    if (ok) {
                        m_rootContainer = container;
                    }
                }
            }
        }
        return m_rootContainer != nullptr;
#else
        (void)worker;
        return false;
#endif
    }

    bool EnsureBlankBrush() {
        if (m_blankBrush && m_blankBrushAsBrush) return true;
        if (!m_compositor) return false;

        const COLORREF c = g_blankColor.load(std::memory_order_acquire);
        const WrtColor wc{255, GetRValue(c), GetGValue(c), GetBValue(c)};
        HRESULT hr = m_compositor->CreateColorBrushWithColor(wc, &m_blankBrush);
        if (FAILED(hr) || !m_blankBrush) return false;

        hr = m_blankBrush->QueryInterface(
            kIidICompositionBrush,
            reinterpret_cast<void**>(&m_blankBrushAsBrush));
        if (FAILED(hr) || !m_blankBrushAsBrush) {
            m_blankBrush->Release();
            m_blankBrush = nullptr;
            return false;
        }
        return true;
    }

    void ClearBlankVisuals() {
        if (m_blankVisuals.empty()) return;
        IWrtVisualCollection* children = nullptr;
        if (m_rootContainer) {
            m_rootContainer->get_Children(&children);
        }
        for (auto& entry : m_blankVisuals) {
            if (children && entry.visual) {
                children->Remove(entry.visual);
            }
            if (entry.visual) entry.visual->Release();
            if (entry.sprite) entry.sprite->Release();
        }
        m_blankVisuals.clear();
        if (children) children->Release();
    }

    bool EnsurePoolSize(size_t count) {
        if (!m_compositor || !EnsureBlankBrush()) return false;
        while (m_blankVisuals.size() < count) {
            IWrtSpriteVisual* sprite = nullptr;
            if (FAILED(m_compositor->CreateSpriteVisual(&sprite)) || !sprite) {
                return false;
            }
            IWrtVisual* visual = nullptr;
            if (FAILED(sprite->QueryInterface(
                    kIidIVisual, reinterpret_cast<void**>(&visual))) ||
                !visual) {
                sprite->Release();
                return false;
            }
            if (FAILED(sprite->put_Brush(m_blankBrushAsBrush))) {
                visual->Release();
                sprite->Release();
                return false;
            }
            m_blankVisuals.push_back(BlankVisualEntry{sprite, visual});
        }
        return true;
    }

    void OnUiThreadAttach(HWND worker) {
        if (m_attached || !worker || !IsWindow(worker)) return;
        if (!ExtractWallpaperComposition(worker)) {
            ModLog(L"[ExplorerTweaks] Could not verify CWallpaperWindow composition fields on hwnd=%p",
                   worker);
            ReleaseComObjects();
            return;
        }
        if (!EnsureBlankBrush()) {
            ModLog(L"[ExplorerTweaks] CreateColorBrushWithColor failed on hwnd=%p",
                   worker);
            ReleaseComObjects();
            return;
        }
        if (!SetWindowSubclass(worker, &WorkerWSubclassProc, kSubclassId,
                               reinterpret_cast<DWORD_PTR>(this))) {
            ModLog(L"[ExplorerTweaks] SetWindowSubclass failed on hwnd=%p",
                   worker);
            ReleaseComObjects();
            return;
        }
        m_attached = true;
        m_attachSucceeded.store(true, std::memory_order_release);
        m_workerHwnd.store(worker, std::memory_order_release);
        ModLog(L"[ExplorerTweaks] Attached to 24H2+ CWallpaperWindow Composition host (hwnd=%p)",
               worker);
        OnUiThreadSync(worker);
    }

    void OnUiThreadSync(HWND worker) {
        if (!m_attached || !m_rootContainer || !m_compositor ||
            !EnsureBlankBrush()) {
            return;
        }

        const COLORREF c = g_blankColor.load(std::memory_order_acquire);
        m_blankBrush->put_Color(
            WrtColor{255, GetRValue(c), GetGValue(c), GetBValue(c)});

        struct TargetRect {
            float x = 0.0f;
            float y = 0.0f;
            float w = 0.0f;
            float h = 0.0f;
        };
        std::vector<TargetRect> targets;

        if (ShouldBlankAllDisplays()) {
            // Cover CWallpaperWindow's full virtual canvas so even during
            // display topology switches there is zero uncovered wallpaper.
            targets.push_back(TargetRect{0.0f, 0.0f, 32767.0f, 32767.0f});
        } else {
            std::vector<MonitorRectItem> monitors;
            EnumDisplayMonitors(nullptr, nullptr, &CollectMonitorsProc,
                                reinterpret_cast<LPARAM>(&monitors));
            for (const auto& m : monitors) {
                if (!ShouldBlankMonitor(m.hMon)) continue;
                RECT rcClient = m.rcScreen;
                MapWindowPoints(HWND_DESKTOP, worker,
                                reinterpret_cast<LPPOINT>(&rcClient), 2);
                const float w = static_cast<float>(rcClient.right - rcClient.left);
                const float h = static_cast<float>(rcClient.bottom - rcClient.top);
                if (w > 0.0f && h > 0.0f) {
                    targets.push_back(TargetRect{
                        static_cast<float>(rcClient.left),
                        static_cast<float>(rcClient.top),
                        w,
                        h,
                    });
                }
            }
        }

        IWrtVisualCollection* children = nullptr;
        if (FAILED(m_rootContainer->get_Children(&children)) || !children) {
            return;
        }

        if (targets.empty()) {
            for (auto& entry : m_blankVisuals) {
                if (entry.visual) {
                    entry.visual->put_IsVisible(0);
                    children->Remove(entry.visual);
                }
            }
            children->Release();
            if (m_lastBlankCount != 0) {
                m_lastBlankCount = 0;
                ModLog(L"[ExplorerTweaks] Composition blank visuals: cleared (all displays native)");
            }
            return;
        }

        if (!EnsurePoolSize(targets.size())) {
            children->Release();
            return;
        }

        // Hide and detach any surplus pooled visuals
        for (size_t i = targets.size(); i < m_blankVisuals.size(); ++i) {
            if (m_blankVisuals[i].visual) {
                m_blankVisuals[i].visual->put_IsVisible(0);
                children->Remove(m_blankVisuals[i].visual);
            }
        }

        // Position each active blank visual and ensure it sits at the top of
        // CWallpaperWindow's visual tree above the wallpaper surface.
        for (size_t i = 0; i < targets.size(); ++i) {
            IWrtVisual* v = m_blankVisuals[i].visual;
            if (!v) continue;
            v->put_Offset(WrtVector3{targets[i].x, targets[i].y, 0.0f});
            v->put_Size(WrtVector2{targets[i].w, targets[i].h});
            v->put_Opacity(1.0f);
            v->put_IsVisible(1);
            children->Remove(v);
            children->InsertAtTop(v);
        }

        children->Release();
        if (m_lastBlankCount != targets.size()) {
            m_lastBlankCount = targets.size();
            ModLog(L"[ExplorerTweaks] Composition blank visuals active: %u region(s)",
                   static_cast<unsigned>(targets.size()));
        }
    }

    void OnUiThreadDetach() {
        ClearBlankVisuals();
        ReleaseComObjects();
        m_attached = false;
        m_lastBlankCount = 0;
        m_workerHwnd.store(nullptr, std::memory_order_release);
    }

    void ReleaseComObjects() {
        auto rel = [](auto*& p) {
            if (p) {
                p->Release();
                p = nullptr;
            }
        };
        rel(m_blankBrushAsBrush);
        rel(m_blankBrush);
        rel(m_rootContainer);
        rel(m_compositor);
    }

    UINT m_wmSync = 0;
    UINT m_wmAttach = 0;
    UINT m_wmDetach = 0;
    HANDLE m_stopEvent = nullptr;
    std::mutex m_attachMtx;
    HANDLE m_attachThread = nullptr;
    std::atomic<bool> m_shuttingDown{false};
    HWND m_pendingAttachHwnd = nullptr;
    std::atomic<HWND> m_workerHwnd{nullptr};
    bool m_attached = false;
    size_t m_lastBlankCount = 0;
    std::atomic<bool> m_attachSucceeded{false};
    std::atomic<bool> m_detached{false};
    std::atomic<bool> m_pinned{false};

    IWrtCompositor* m_compositor = nullptr;
    IWrtContainerVisual* m_rootContainer = nullptr;
    IWrtCompositionColorBrush* m_blankBrush = nullptr;
    IInspectable* m_blankBrushAsBrush = nullptr;
    std::vector<BlankVisualEntry> m_blankVisuals;
};

WallpaperCompositionHost* WallpaperCompositionHost::s_instance = nullptr;
WallpaperCompositionHost g_compHost;

void RequestCompositionSync() {
    g_compHost.RequestSync();
}

// ============================================================================
// Desktop repaint trigger (thread-safe, zero registry writes)
// ============================================================================

BOOL CALLBACK RepaintWorkerWProc(HWND hwnd, LPARAM /*lp*/) {
    WCHAR cls[32]{};
    if (GetClassNameW(hwnd, cls, ARRAYSIZE(cls)) > 0 &&
        (wcscmp(cls, L"WorkerW") == 0 || wcscmp(cls, L"Progman") == 0)) {
        InvalidateRect(hwnd, nullptr, TRUE);
        RedrawWindow(hwnd, nullptr, nullptr,
                     RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
    }
    return TRUE;
}

void TriggerDesktopWallpaperRepaint() {
    g_displayCacheDirty.store(true, std::memory_order_release);
    RequestCompositionSync();
    if (!g_compHost.IsAttached()) {
        EnumWindows(RepaintWorkerWProc, 0);
    }
}

// ============================================================================
// CWallpaperRenderer hooks (pre-24H2 GDI fallback + display-change trigger)
// ============================================================================

void FillSolidRect(HDC hdc, const RECT* rc, COLORREF color) {
    if (!hdc || !rc) return;
    if (rc->right <= rc->left || rc->bottom <= rc->top) return;
    HBRUSH brush = CreateSolidBrush(color);
    if (brush) {
        FillRect(hdc, rc, brush);
        DeleteObject(brush);
    }
}

void ET_THISCALL PaintMonitor_Hook(void* pThis,
                                   unsigned int monitorIndex,
                                   HWND hwnd,
                                   HMONITOR hMonitor,
                                   HMONITOR hMonitor2,
                                   HDC hdc,
                                   const RECT* rcMonitor,
                                   const RECT* rc2,
                                   const RECT* rc3) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    if (g_hookDrain.IsUnloading() || !g_origPaintMonitor) {
        if (g_origPaintMonitor) {
            g_origPaintMonitor(pThis, monitorIndex, hwnd, hMonitor, hMonitor2,
                               hdc, rcMonitor, rc2, rc3);
        }
        return;
    }

    HMONITOR targetMon = hMonitor ? hMonitor : hMonitor2;
    const bool blank = ShouldBlankMonitor(targetMon);
    if (!blank) {
        g_origPaintMonitor(pThis, monitorIndex, hwnd, hMonitor, hMonitor2, hdc,
                           rcMonitor, rc2, rc3);
        return;
    }

    const COLORREF color = g_blankColor.load(std::memory_order_acquire);
    const bool prevSuppress = g_suppressWallpaperOnThread;
    const COLORREF prevColor = g_blankColorOnThread;
    g_suppressWallpaperOnThread = true;
    g_blankColorOnThread = color;

    g_origPaintMonitor(pThis, monitorIndex, hwnd, hMonitor, hMonitor2, hdc,
                       rcMonitor, rc2, rc3);

    g_suppressWallpaperOnThread = prevSuppress;
    g_blankColorOnThread = prevColor;

    // Ensure the exact configured blank color covers the monitor rect on GDI DCs.
    if (hdc) {
        const RECT* fillRc = rcMonitor ? rcMonitor : (rc2 ? rc2 : rc3);
        FillSolidRect(hdc, fillRc, color);
    }
}

bool ET_THISCALL GetWallpaperBitmap_Hook(const void* pThis,
                                         HDC hdc,
                                         const RECT* rc,
                                         int* position,
                                         HBITMAP* phbm) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    if (!g_hookDrain.IsUnloading() && g_suppressWallpaperOnThread) {
        if (phbm) {
            *phbm = nullptr;
        }
        return false;
    }
    return g_origGetWallpaperBitmap
               ? g_origGetWallpaperBitmap(pThis, hdc, rc, position, phbm)
               : false;
}

void WINAPI BitBltToScreen_Hook(HBITMAP hbm,
                                HDC hdc,
                                const RECT& rcDest,
                                const RECT& rcSrc) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    if (!g_hookDrain.IsUnloading() && g_suppressWallpaperOnThread) {
        FillSolidRect(hdc, &rcDest, g_blankColorOnThread);
        return;
    }
    if (g_origBitBltToScreen) {
        g_origBitBltToScreen(hbm, hdc, rcDest, rcSrc);
    }
}

void ET_THISCALL OnDisplayChanged_Hook(void* pThis) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    g_displayCacheDirty.store(true, std::memory_order_release);
    if (g_origOnDisplayChanged) {
        g_origOnDisplayChanged(pThis);
    }
    if (!g_hookDrain.IsUnloading()) {
        RequestCompositionSync();
    }
}

// ============================================================================
// Global hotkey thread
// ============================================================================

void ApplyHotkeyRegistration(HWND hwnd) {
    UnregisterHotKey(hwnd, static_cast<int>(kHotkeyId));
    HotkeySpec spec{};
    {
        std::lock_guard<std::mutex> lk(g_hotkeySpecMtx);
        spec = g_hotkeySpec;
    }
    if (!spec.valid) {
        return;
    }
    if (RegisterHotKey(hwnd, static_cast<int>(kHotkeyId),
                       spec.modifiers | MOD_NOREPEAT, spec.vk)) {
        ModLog(L"[ExplorerTweaks] Registered toggle hotkey (mod=0x%X vk=0x%X)",
               spec.modifiers, spec.vk);
    } else {
        ModLog(L"[ExplorerTweaks] RegisterHotKey failed (mod=0x%X vk=0x%X err=%lu)",
               spec.modifiers, spec.vk, GetLastError());
    }
}

LRESULT CALLBACK HotkeyWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_ET_RELOAD_HOTKEY) {
        ApplyHotkeyRegistration(hwnd);
        return 0;
    }
    if (msg == WM_HOTKEY && wp == kHotkeyId) {
        const auto action = static_cast<HotkeyAction>(
            g_hotkeyAction.load(std::memory_order_acquire));
        if (action == HotkeyAction::ToggleAll) {
            const bool nowBlankAll =
                !g_manualBlankAll.load(std::memory_order_acquire);
            g_manualBlankAll.store(nowBlankAll, std::memory_order_release);
            ModLog(L"[ExplorerTweaks] Hotkey: blank all displays -> %s",
                   nowBlankAll ? L"ON" : L"OFF");
        } else {
            const bool nowPaused =
                !g_manualPauseExternal.load(std::memory_order_acquire);
            g_manualPauseExternal.store(nowPaused, std::memory_order_release);
            ModLog(L"[ExplorerTweaks] Hotkey: external wallpaper blanking -> %s",
                   nowPaused ? L"PAUSED" : L"ACTIVE");
        }
        TriggerDesktopWallpaperRepaint();
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

HINSTANCE GetModInstance() {
    HMODULE mod = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                           GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       reinterpret_cast<LPCWSTR>(&GetModInstance), &mod);
    return mod ? mod : GetModuleHandleW(nullptr);
}

DWORD WINAPI HotkeyThreadProc(LPVOID) {
    HINSTANCE inst = GetModInstance();
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = HotkeyWndProc;
    wc.hInstance = inst;
    wc.lpszClassName = kHotkeyWndClass;
    ATOM clsAtom = RegisterClassExW(&wc);
    if (!clsAtom && GetLastError() == ERROR_CLASS_ALREADY_EXISTS) {
        UnregisterClassW(kHotkeyWndClass, inst);
        clsAtom = RegisterClassExW(&wc);
    }

    HWND hwnd = clsAtom ? CreateWindowExW(0, kHotkeyWndClass, nullptr, 0, 0, 0,
                                          0, 0, HWND_MESSAGE, nullptr, inst,
                                          nullptr)
                        : nullptr;
    g_hotkeyHwnd.store(hwnd, std::memory_order_release);

    if (hwnd) {
        ApplyHotkeyRegistration(hwnd);
    } else {
        ModLog(L"[ExplorerTweaks] Failed to create hotkey window (err=%lu)",
               GetLastError());
    }

    HANDLE handles[] = {g_stopEvent};
    for (;;) {
        DWORD wait = MsgWaitForMultipleObjectsEx(
            ARRAYSIZE(handles), handles, INFINITE, QS_ALLINPUT,
            MWMO_INPUTAVAILABLE);
        if (wait == WAIT_OBJECT_0) {
            break;
        }
        if (wait == WAIT_OBJECT_0 + ARRAYSIZE(handles)) {
            MSG msg;
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
                if (msg.message == WM_QUIT) {
                    goto exit_thread;
                }
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
    }

exit_thread:
    if (HWND h = g_hotkeyHwnd.exchange(nullptr, std::memory_order_acq_rel)) {
        UnregisterHotKey(h, static_cast<int>(kHotkeyId));
        DestroyWindow(h);
    }
    if (clsAtom) {
        UnregisterClassW(kHotkeyWndClass, inst);
    }
    return 0;
}

// ============================================================================
// Settings & explorer instance detection
// ============================================================================

void LoadSettings() {
    LoadFileLoggerSettings();

    LPCWSTR rawMode = Wh_GetStringSetting(L"wallpaperBlankingMode");
    BlankingMode mode = BlankingMode::ExternalOnly;
    if (rawMode) {
        if (_wcsicmp(rawMode, L"disabled") == 0) {
            mode = BlankingMode::Disabled;
        } else if (_wcsicmp(rawMode, L"secondaryOnly") == 0) {
            mode = BlankingMode::SecondaryOnly;
        } else if (_wcsicmp(rawMode, L"allDisplays") == 0) {
            mode = BlankingMode::AllDisplays;
        }
        Wh_FreeStringSetting(rawMode);
    }
    g_blankingMode.store(static_cast<int>(mode), std::memory_order_release);

    LPCWSTR rawColor = Wh_GetStringSetting(L"blankColor");
    g_blankColor.store(ParseHexColor(rawColor, RGB(0, 0, 0)),
                       std::memory_order_release);
    if (rawColor) Wh_FreeStringSetting(rawColor);

    LPCWSTR rawTrusted = Wh_GetStringSetting(L"trustedDisplays");
    std::vector<std::wstring> trusted =
        rawTrusted ? ParseSemicolonList(rawTrusted) : std::vector<std::wstring>{};
    if (rawTrusted) Wh_FreeStringSetting(rawTrusted);
    {
        std::lock_guard<std::mutex> lk(g_trustedMtx);
        g_trustedPatterns = std::move(trusted);
    }

    LPCWSTR rawAction = Wh_GetStringSetting(L"hotkeyAction");
    HotkeyAction action = HotkeyAction::ToggleAll;
    if (rawAction) {
        if (_wcsicmp(rawAction, L"toggleExternal") == 0) {
            action = HotkeyAction::ToggleExternal;
        }
        Wh_FreeStringSetting(rawAction);
    }
    g_hotkeyAction.store(static_cast<int>(action), std::memory_order_release);

    LPCWSTR rawHotkey = Wh_GetStringSetting(L"toggleHotkey");
    HotkeySpec spec = ParseHotkeySpec(rawHotkey);
    if (rawHotkey) Wh_FreeStringSetting(rawHotkey);
    {
        std::lock_guard<std::mutex> lk(g_hotkeySpecMtx);
        g_hotkeySpec = spec;
    }

    g_logDisplays.store(Wh_GetIntSetting(L"logDisplays") != 0,
                        std::memory_order_relaxed);
    g_displayCacheDirty.store(true, std::memory_order_release);
    {
        std::lock_guard<std::mutex> lk(g_displayCacheMtx);
        g_displayLastLogState.clear();
    }
}

bool IsShellExplorerProcess() {
    HWND tray = FindWindowW(L"Shell_TrayWnd", nullptr);
    if (tray) {
        DWORD trayPid = 0;
        GetWindowThreadProcessId(tray, &trayPid);
        if (trayPid != 0 && trayPid != GetCurrentProcessId()) {
            return false;
        }
        return true;
    }

    LPCWSTR cmd = GetCommandLineW();
    if (cmd) {
        std::wstring lowerCmd(cmd);
        for (WCHAR& c : lowerCmd) c = static_cast<WCHAR>(towlower(c));
        if (lowerCmd.find(L"/factory") != std::wstring::npos ||
            lowerCmd.find(L"/separate") != std::wstring::npos) {
            return false;
        }
    }
    return true;
}

bool InstallShell32WallpaperHooks() {
    HMODULE shell32 = GetModuleHandleW(L"shell32.dll");
    if (!shell32) {
        shell32 = LoadLibraryExW(L"shell32.dll", nullptr,
                                 LOAD_LIBRARY_SEARCH_SYSTEM32);
    }
    if (!shell32) {
        ModLog(L"[ExplorerTweaks] shell32.dll not loaded (err=%lu)",
               GetLastError());
        return false;
    }

    WindhawkUtils::SYMBOL_HOOK hooks[] = {
        {
            {
                LR"(public: void __cdecl CWallpaperRenderer::PaintMonitor(unsigned int,struct HWND__ *,struct HMONITOR__ *,struct HMONITOR__ *,struct HDC__ *,struct tagRECT const *,struct tagRECT const *,struct tagRECT const *))",
                LR"(public: void __cdecl CWallpaperRenderer::PaintMonitor(unsigned int,struct HWND__ * __ptr64,struct HMONITOR__ * __ptr64,struct HMONITOR__ * __ptr64,struct HDC__ * __ptr64,struct tagRECT const * __ptr64,struct tagRECT const * __ptr64,struct tagRECT const * __ptr64) __ptr64)",
                LR"(public: void __thiscall CWallpaperRenderer::PaintMonitor(unsigned int,struct HWND__ *,struct HMONITOR__ *,struct HMONITOR__ *,struct HDC__ *,struct tagRECT const *,struct tagRECT const *,struct tagRECT const *))",
            },
            &g_origPaintMonitor,
            PaintMonitor_Hook,
            true,
        },
        {
            {
                LR"(private: bool __cdecl CWallpaperRenderer::_GetWallpaperBitmap(struct HDC__ *,struct tagRECT const *,enum DESKTOP_WALLPAPER_POSITION *,struct HBITMAP__ * *)const )",
                LR"(private: bool __cdecl CWallpaperRenderer::_GetWallpaperBitmap(struct HDC__ *,struct tagRECT const *,enum DESKTOP_WALLPAPER_POSITION *,struct HBITMAP__ * *)const)",
                LR"(private: bool __cdecl CWallpaperRenderer::_GetWallpaperBitmap(struct HDC__ * __ptr64,struct tagRECT const * __ptr64,enum DESKTOP_WALLPAPER_POSITION * __ptr64,struct HBITMAP__ * __ptr64 * __ptr64)const __ptr64)",
                LR"(private: bool __thiscall CWallpaperRenderer::_GetWallpaperBitmap(struct HDC__ *,struct tagRECT const *,enum DESKTOP_WALLPAPER_POSITION *,struct HBITMAP__ * *)const )",
                LR"(private: bool __thiscall CWallpaperRenderer::_GetWallpaperBitmap(struct HDC__ *,struct tagRECT const *,enum DESKTOP_WALLPAPER_POSITION *,struct HBITMAP__ * *)const)",
            },
            &g_origGetWallpaperBitmap,
            GetWallpaperBitmap_Hook,
            true,
        },
        {
            {
                LR"(public: static void __cdecl CWallpaperRenderer::s_BitBltToScreen(struct HBITMAP__ *,struct HDC__ *,struct tagRECT const &,struct tagRECT const &))",
                LR"(public: static void __cdecl CWallpaperRenderer::s_BitBltToScreen(struct HBITMAP__ * __ptr64,struct HDC__ * __ptr64,struct tagRECT const & __ptr64,struct tagRECT const & __ptr64))",
                LR"(public: static void __stdcall CWallpaperRenderer::s_BitBltToScreen(struct HBITMAP__ *,struct HDC__ *,struct tagRECT const &,struct tagRECT const &))",
            },
            &g_origBitBltToScreen,
            BitBltToScreen_Hook,
            true,
        },
        {
            {
                LR"(public: void __cdecl CWallpaperRenderer::OnDisplayChanged(void))",
                LR"(public: void __cdecl CWallpaperRenderer::OnDisplayChanged(void) __ptr64)",
                LR"(public: void __thiscall CWallpaperRenderer::OnDisplayChanged(void))",
            },
            &g_origOnDisplayChanged,
            OnDisplayChanged_Hook,
            true,
        },
    };

    if (!WindhawkUtils::HookSymbols(shell32, hooks, ARRAYSIZE(hooks))) {
        ModLog(L"[ExplorerTweaks] WindhawkUtils::HookSymbols failed for shell32.dll (continuing with 24H2+ Composition host)");
        return false;
    }

    ModLog(L"[ExplorerTweaks] Hooked shell32.dll (PaintMonitor=%d, GetWallpaperBitmap=%d, BitBltToScreen=%d, OnDisplayChanged=%d)",
           g_origPaintMonitor ? 1 : 0, g_origGetWallpaperBitmap ? 1 : 0,
           g_origBitBltToScreen ? 1 : 0, g_origOnDisplayChanged ? 1 : 0);
    return true;
}

void StopHotkeyThread() {
    if (g_stopEvent) {
        SetEvent(g_stopEvent);
    }
    if (g_hotkeyThread) {
        const DWORD waitResult = WaitForSingleObject(g_hotkeyThread, 5000);
        if (waitResult != WAIT_OBJECT_0) {
            g_workerTimedOut.store(true, std::memory_order_release);
            ModLog(L"[ExplorerTweaks] Hotkey thread did not exit in time (wait=%lu); pinning module",
                   waitResult);
        }
        CloseHandle(g_hotkeyThread);
        g_hotkeyThread = nullptr;
    }
}

}  // namespace

BOOL Wh_ModInit() {
    g_hookDrain.Reset();
    g_workerTimedOut.store(false, std::memory_order_release);
    g_manualBlankAll.store(false, std::memory_order_release);
    g_manualPauseExternal.store(false, std::memory_order_release);

    if (!IsShellExplorerProcess()) {
        return FALSE;
    }

    LoadSettings();
    InstallShell32WallpaperHooks();
    g_compHost.Init();

    g_stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (g_stopEvent) {
        g_hotkeyThread =
            CreateThread(nullptr, 0, HotkeyThreadProc, nullptr, 0, nullptr);
        if (!g_hotkeyThread) {
            ModLog(L"[ExplorerTweaks] CreateThread(Hotkey) failed (err=%lu)",
                   GetLastError());
            CloseHandle(g_stopEvent);
            g_stopEvent = nullptr;
        }
    }

    ModLog(L"[ExplorerTweaks] v0.1.0 initialized in explorer.exe (PID %lu)",
           GetCurrentProcessId());
    return TRUE;
}

void Wh_ModAfterInit() {
    if (!g_hookDrain.IsUnloading()) {
        TriggerDesktopWallpaperRepaint();
    }
}

void Wh_ModSettingsChanged() {
    if (g_hookDrain.IsUnloading()) {
        return;
    }
    LoadSettings();
    if (HWND h = g_hotkeyHwnd.load(std::memory_order_acquire)) {
        PostMessageW(h, WM_ET_RELOAD_HOTKEY, 0, 0);
    }
    TriggerDesktopWallpaperRepaint();
}

void Wh_ModBeforeUninit() {
    g_workerTimedOut.store(false, std::memory_order_release);
    g_hookDrain.BeginUnloading();
    StopHotkeyThread();
    g_compHost.Shutdown();
    g_hookDrain.DrainAndPin(L"Wh_ModBeforeUninit", 2000,
                            reinterpret_cast<const void*>(&Wh_ModBeforeUninit));
}

void Wh_ModUninit() {
    g_hookDrain.BeginUnloading();
    StopHotkeyThread();
    g_compHost.Shutdown();

    const bool drained =
        g_hookDrain.DrainAndPin(L"Wh_ModUninit", 2000,
                                reinterpret_cast<const void*>(&Wh_ModUninit));
    if (g_workerTimedOut.load(std::memory_order_acquire) || !drained) {
        g_hookDrain.PinCurrentModule(reinterpret_cast<const void*>(&Wh_ModUninit));
        return;
    }

    if (g_stopEvent) {
        CloseHandle(g_stopEvent);
        g_stopEvent = nullptr;
    }

    g_origPaintMonitor = nullptr;
    g_origGetWallpaperBitmap = nullptr;
    g_origBitBltToScreen = nullptr;
    g_origOnDisplayChanged = nullptr;

    {
        std::lock_guard<std::mutex> lk(g_displayCacheMtx);
        g_displayCache.clear();
    }
    {
        std::lock_guard<std::mutex> lk(g_trustedMtx);
        g_trustedPatterns.clear();
    }

    // Repaint desktop so native wallpaper returns immediately on classic GDI fallback.
    EnumWindows(RepaintWorkerWProc, 0);
}
